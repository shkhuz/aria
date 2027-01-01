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

    prelude_decl(s, "true", IP_TRUE);
    prelude_decl(s, "false", IP_FALSE);
    prelude_decl(s, "bool", IP_TYPE_BOOL);
    prelude_decl(s, "null", IP_NULL);
    prelude_decl(s, "undefined", IP_UNDEFINED);
    prelude_decl(s, "void", IP_TYPE_VOID);

    listget(s->namespaces, NS_PRELUDE).decllen = listlen(s->decls)-1;
}

SemaCtx semactx_new(CompileCtx* compilectx) {
    SemaCtx s = (SemaCtx){};
    s.compilectx = compilectx;
    s.error = false;
    s.resolve_top = NULL;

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

static bool parse_intlit(Slice s, u64* outval) {
    u64 base = 10;
    usize i = 0;
    if (s.len >= 2 && s.ptr[0] == '0') {
        if (s.ptr[1] == 'x' || s.ptr[1] == 'X') { base = 16; i = 2; }
        else if (s.ptr[1] == 'b' || s.ptr[1] == 'B') { base = 2; i = 2; }
        else if (s.ptr[1] == 'o' || s.ptr[1] == 'O') { base = 8; i = 2; }
    }

    u64 val = 0;
    for (; i < s.len; i++) {
        char c = s.ptr[i];
        if (c == '_') continue;
        u64 digit;
        if (c >= '0' && c <= '9')      digit = (u64)(c - '0');
        else if (c >= 'a' && c <= 'f') digit = (u64)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') digit = (u64)(c - 'A' + 10);
        else assert(0);
        if (digit >= base) assert(0);

        if (val > (UINT64_MAX-digit)/base) return false;
        val = val * base + digit;
    }
    *outval = val;
    return true;
}

// static void push_sym(SemaCtx* s, Sym sym) {
//     listpush(s->syms, sym);
// }

// static Sym* lookup_sym(SemaCtx* s, u32 nameid) {
//     for (usize i = listlen(s->syms); i --> 0;) {
//         if (listget(s->syms, i).nameid == nameid) return &listget(s->syms, i);
//     }
//     return NULL;
// }

static u32 collect(SemaCtx* s, Srcfile* src, u32 parent, NodeIndex container) {
    u32 ns = (u32)listlen(s->namespaces);
    u32 declstart = (u32)listlen(s->decls);

    listpush(s->namespaces, (Namespace){
        .parent = parent,
        .declstart = declstart,
        .decllen = 0
    });

    Node* node = nd(src, container);
    assert(node->tag == ND_ROOT || node->tag == ND_STRUCT);
    for (u32 i = 0; i < node->rhs; i++) {
        NodeIndex child = nex(src, container, i);
        Node* childnode = nd(src, child);
        if (childnode->tag == ND_VARDECL || 
            childnode->tag == ND_FNDECL) {
            Decl d = (Decl){
                .nameid = tk(src, childnode->rhs)->extra,
                .node = child,
                .ownerns = ns,
                .state = DECL_UNRESOLVED
            };
            listpush(s->decls, d);
        }
        else assert(0 && "container has non-fn-var decl");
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

static bool/*success*/ check_if_ident_type_int(SemaCtx* s, Srcfile* src, NsIndex ns, u32 nameid, NodeIndex node, IpIndex* out) {
    Slice sl = stri_lookup(&s->compilectx->stri, nameid);
    if (sl.len < 2) return false;

    bool signd = (sl.ptr[0] == 'i');
    if (!signd && sl.ptr[0] != 'u') return false;
    if (sl.ptr[1] < '0' || sl.ptr[1] > '9') return false;

    u32 bits = 0;
    for (u32 i = 1; i < sl.len; i++) {
        if (sl.ptr[i] < '0' || sl.ptr[i] > '9') return false;
        u8 d = (u8)(sl.ptr[i] - '0');
        if (d > 9) return IP_NONE;
        bits = bits * 10 + d;
        if (bits > 65535) {
            Msg msg = msg_with_span(
                MSG_ERROR,
                "integer bit-width exceeds maximum of 65535",
                nd(src, node)->span
            );
            msg_emit(s, &msg);
            return true;
        }
    }
    *out = ip_type_int(&s->ip, signd, bits);
    return true;
}

// TODO: maybe change name to sema_ident (returns Ref)?
static Ref resolve_ident(SemaCtx* s, Srcfile* src, NsIndex ns, u32 nameid, NodeIndex node) {
    // TODO: sym lookup
    DeclIndex decl = lookup_decl(s, ns, nameid);
    if (decl == DECL_NONE) {
        IpIndex tyint = IP_NONE;
        bool success = check_if_ident_type_int(s, src, ns, nameid, node, &tyint);
        if (success) return ref_from_ip(tyint);
        Msg msg = msg_with_span(
            MSG_ERROR,
            "undefined symbol",
            nd(src, node)->span
        );
        msg_emit(s, &msg);
        return REF_NONE;
    }
    return ref_from_ip(resolve_decl(s, src, decl));
}

static Ref sema_expr(SemaCtx* s, Srcfile* src, NsIndex ns, bool civ, NodeIndex node) {
    Ref ref = REF_NONE;
    Node* n = nd(src, node);

    switch (n->tag) {
        case ND_SYM: {
            ref = resolve_ident(s, src, ns, tk(src, n->lhs)->extra, node);
        } break;

        case ND_INTLIT: {
            u64 val;
            Token* t = tk(src, n->lhs);
            const char* start = &src->handle.contents[t->span.start];
            if (parse_intlit((Slice){.ptr = start, .len = t->span.end-t->span.start}, &val)) {
                ref = ref_from_ip(ip_int(&s->ip, IP_TYPE_CIVINT, false, val));
            } else {
                Msg msg = msg_with_span(
                    MSG_ERROR,
                    "integer literal exceeds 64-bit maximum",
                    n->span
                );
                msg_emit(s, &msg);
            }
        } break;
    }

    if (civ && !ref_is_ip(ref)) {
        Msg msg = msg_with_span(
            MSG_ERROR,
            "expression must be civable",
            nd(src, node)->span
        );
        msg_emit(s, &msg);
        return REF_NONE;
    }
    return ref;
}

static IpIndex resolve_type(SemaCtx* s, Srcfile* src, NsIndex ns, NodeIndex node) {
    Ref ref = sema_expr(s, src, ns, true, node);
    if (ref == REF_NONE) return IP_NONE;

    IpIndex ipval = ref_to_ip(ref);
    if (ipval != IP_NONE && ip_typeof(&s->ip, ipval) != IP_TYPE_TYPE) {
        Msg msg = msg_with_span(
            MSG_ERROR,
            format_string("expected type, got value of type `%s`", ip_tostring(&s->ip, s, ip_typeof(&s->ip, ipval))),
            nd(src, node)->span
        );
        msg_emit(s, &msg);
        return IP_NONE;
    }
    return ipval;
}

static IpIndex resolve_decl(SemaCtx* s, Srcfile* src, DeclIndex decl) {
    Decl* d = &listget(s->decls, decl);
    if (d->state == DECL_RESOLVED) return d->ipval;
    if (d->state == DECL_RESOLVING) {

#define RESOLVE_CHAIN_CAP 32
        u32 chain[RESOLVE_CHAIN_CAP];
        u32 len = 0;
        for (const ResolveFrame* f = s->resolve_top; f && len < RESOLVE_CHAIN_CAP; f = f->prev) {
            chain[len++] = f->decl;
            if (f->decl == decl) break;
        }

        const char* str = "circular dependency";
        if (len > 0 && chain[len-1] != decl) {
            str = "circular dependency (cycles truncated)";
        } else if (len > 0) len--;

        Msg msg = msg_with_span(
            MSG_ERROR,
            str,
            nd(src, d->node)->span
        );
        for (u32 i = len; i --> 0;) {
            Decl* fd = &listget(s->decls, chain[i]);
            msg_addl_fat(
                &msg,
                "which depends on",
                nd(src, fd->node)->span
            );
        }
        msg_addl_fat(
            &msg, 
            "which completes the cycle back to",
            nd(src, d->node)->span
        );
        msg_emit(s, &msg);
        return IP_NONE;
    }

    d->state = DECL_RESOLVING;
    ResolveFrame frame = {
        .prev = s->resolve_top,
        .decl = decl
    };
    s->resolve_top = &frame;
    NsIndex ns = d->ownerns;
    NodeIndex n = d->node;
    Node* node = nd(src, n);

    IpIndex ipval = IP_NONE;
    switch (node->tag) {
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
            IpIndex type = ip_type_fn(&s->ip, returntypeval, paramcount, paramciv, ptypevals);
            ipval = ip_fn_decl(&s->ip, tk(src, node->rhs)->extra, n, ns, type);
        } break;

        case ND_VARDECL: {
            NodeIndex typenode = nex(src, n, VARDECL_TYPE);
            NodeIndex initnode = nex(src, n, VARDECL_INIT);
            
            IpIndex type = IP_NONE;
            if (typenode != ND_NONE) {
                type = resolve_type(s, src, ns, typenode); 
            }

            IpIndex init = IP_NONE;
            if (initnode != ND_NONE) {
                init = sema_expr(s, src, ns, true, initnode);
            }
            ipval = init;
        } break;
    }

    s->resolve_top = frame.prev;
    d->ipval = ipval;
    d->state = DECL_RESOLVED;
    return ipval;
}

void sema(SemaCtx* s) {
    Srcfile* rootsrc = listget(s->compilectx->srcfiles, 0);
    Node* rootnode = nd(rootsrc, 1);
    u32 rootns = collect(s, rootsrc, NS_PRELUDE, 1);

    Namespace* ns = &listget(s->namespaces, rootns);
    for (u32 i = 0; i < ns->decllen; i++) {
        u32 declidx = ns->declstart+i;
        Decl* d = &listget(s->decls, declidx);

        if (nd(rootsrc, d->node)->tag == ND_FNDECL /* TODO: add export check*/) {
            IpIndex fndecl = resolve_decl(s, rootsrc, declidx);  
        }
    }

    // ip_dump(&s->ip, s);
}
