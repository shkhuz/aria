#include "sema.h"
#include "srcfile.h"
#include "msg.h"
#include "token.h"
#include "node.h"
#include "compile.h"

#define msg_with_span(kind, msg, span) _msg_with_span(kind, msg, span, src)
#define msg_addl_fat(m, msg, span) _msg_addl_fat(m, msg, span, src)

static IpIndex resolve_decl(SemaCtx* s, Srcfile* src, DeclIndex decl);

static void msg_emit(SemaCtx* s, Msg* msg) {
    _msg_emit(msg, s->compilectx);
    if (msg->kind == MSG_ERROR) {
        s->error = true;
    }
}

static void push_scope(SemaCtx* s) {
    listpush(s->scopes, (Scope){
        .symstart = listlen(s->syms),
    });
}

static void pop_scope(SemaCtx* s) {
    Scope sc = listpop(s->scopes);
    _listhdr(s->syms)->len = sc.symstart;
}

static void prelude_decl(SemaCtx* s, const char* name, IpIndex ipval) {
    listpush(s->decls, (Decl){
        .nameid = stri_intern_cstr(&s->compilectx->stri, name),
        .node = ND_NONE,
        .ownerns = NS_PRELUDE, 
        .state = DECL_RESOLVED,
        .ipval = ipval
    });
}

static void init_prelude(SemaCtx* s) {
    assert(listlen(s->namespaces) == NS_PRELUDE);
    assert(listlen(s->decls) == 1);
    listpush(s->namespaces, (Namespace){
        .parent = NS_NONE,
        .declstart = 1,
        .decllen = 0
    });
    prelude_decl(s, "bool", IP_TYPE_BOOL);
    prelude_decl(s, "void", IP_TYPE_VOID);
    listget(s->namespaces, NS_PRELUDE).decllen = listlen(s->decls)-1;
}

SemaCtx semactx_new(CompileCtx* compilectx) {
    SemaCtx s = (SemaCtx){};
    s.compilectx = compilectx;
    s.error = false;

    ip_init(&s.compilectx->semaarena, &s.ip);
    listinit(&s.compilectx->semaarena, s.namespaces);
    listinit(&s.compilectx->semaarena, s.decls);
    listinit(&s.compilectx->semaarena, s.syms);
    listinit(&s.compilectx->semaarena, s.scopes);
    listinit(&s.compilectx->semaarena, s.worklist);

    // NS_NONE
    listpush(s.namespaces, (Namespace){0});
    // DECL_NONE
    listpush(s.decls, (Decl){0});
    init_prelude(&s);
    return s;
}

static void push_sym(SemaCtx* s, Sym sym) {
    listpush(s->syms, sym);
}

static Sym* lookup_sym(SemaCtx* s, u32 nameid) {
    for (usize i = listlen(s->syms); i --> 0;) {
        if (listget(s->syms, i).nameid == nameid) return &listget(s->syms, i);
    }
    return NULL;
}

static u32 collect_ns(SemaCtx* s, Srcfile* src, u32 parent, NodeIndex container) {
    u32 ns = (u32)listlen(s->namespaces);
    u32 declstart = (u32)listlen(s->decls);

    listpush(s->namespaces, (Namespace){
        .parent = parent,
        .declstart = declstart,
        .decllen = 0
    });

    Node* node = nd(src, container);
    for (u32 i = 0; i < node->rhs; i++) {
        NodeIndex child = nex(src, container, i);
        Node* childnode = nd(src, child);
        if (childnode->kind == ND_VARDECL || 
            childnode->kind == ND_FNDECL) {
            Decl d = (Decl){
                .nameid = nd(src, child)->rhs,
                .node = child,
                .ownerns = ns,
                .state = DECL_UNRESOLVED
            };
            listpush(s->decls, d);
        }
    }
    
    listget(s->namespaces, ns).decllen = (u32)listlen(s->decls)-declstart;
    return ns;
}

static DeclIndex lookup_decl(SemaCtx* s, NsIndex ns, u32 nameid) {
    while (ns != NS_NONE) {
        Namespace* pns = &listget(s->namespaces, ns);
        for (u32 i = pns->declstart + pns->decllen; i --> pns->declstart;) {
            Decl* d = &listget(s->decls, i);
            if (d->nameid == nameid) return i;
        }
        ns = pns->parent;
    }
    return DECL_NONE;
}

static IpIndex resolve_ident(SemaCtx* s, Srcfile* src, NsIndex ns, u32 nameid, NodeIndex node) {
    // TODO: sym lookup
    DeclIndex decl = lookup_decl(s, ns, nameid);
    if (decl == DECL_NONE) {
        Msg msg = msg_with_span(
            MSG_ERROR,
            "undefined symbol",
            nd(src, node)->span
        );
        msg_emit(s, &msg);
        return IP_NONE;
    }
    return resolve_decl(s, src, decl);
}

static IpIndex resolve_type(SemaCtx* s, Srcfile* src, NsIndex ns, NodeIndex node) {
    // TODO: put this in resolve_node
    IpIndex ipval = IP_NONE;
    Node* n = nd(src, node);
    switch (n->kind) {
        case ND_SYM: {
            ipval = resolve_ident(s, src, ns, tk(src, n->lhs)->extra, node);
        } break;
    }

    // TODO: check if it's a type
    return ipval;
}

static IpIndex resolve_decl(SemaCtx* s, Srcfile* src, DeclIndex decl) {
    Decl* d = &listget(s->decls, decl);
    if (d->state == DECL_RESOLVED) return d->ipval;
    if (d->state == DECL_RESOLVING) {
        Msg msg = msg_with_span(
            MSG_ERROR,
            "circular dependency",
            nd(src, d->node)->span
        );
        msg_emit(s, &msg);
        return 0;
    }

    d->state = DECL_RESOLVING;
    NsIndex ns = d->ownerns;
    NodeIndex n = d->node;
    Node* node = nd(src, n);

    switch (node->kind) {
        case ND_FNDECL: {
            u32 paramcount = nex(src, n, FNDECL_PARAMCOUNT);
            NodeIndex returntype = nex(src, n, FNDECL_RETURNTYPE);
            NodeIndex body = nex(src, n, FNDECL_BODY);

            IpIndex ptypevals[32];
            IpIndex returntypeval = IP_NONE;
            u32 paramciv = 0;

            for (u32 i = 0; i < paramcount; i++) {
                NodeIndex param = nex(src, n, FNDECL_PARAMS+i);
                NodeIndex ptype = nex(src, param, PARAM_TYPE);
                ptypevals[i] = resolve_type(s, src, ns, ptype);
                if (nex(src, param, PARAM_CIV)) paramciv |= 1 << i;
            }
            returntypeval = resolve_type(s, src, ns, returntype);

            return ip_type_fn(&s->ip, returntypeval, paramcount, paramciv, ptypevals);
        } break;
    }
}

void sema(SemaCtx* s) {
    Srcfile* rootsrc = listget(s->compilectx->srcfiles, 0);
    Node* rootnode = nd(rootsrc, 1);
    u32 rootns = collect_ns(s, rootsrc, NS_PRELUDE, 1);

    Namespace* ns = &listget(s->namespaces, rootns);
    for (u32 i = 0; i < ns->decllen; i++) {
        u32 declidx = ns->declstart+i;
        Decl* d = &listget(s->decls, declidx);

        if (nd(rootsrc, d->node)->kind == ND_FNDECL /* TODO: add export check*/) {
            IpIndex fndecl = resolve_decl(s, rootsrc, declidx);  
        }
    }

}
