#include "sema.h"
#include "srcfile.h"
#include "msg.h"
#include "token.h"
#include "node.h"
#include "compile.h"

#define msg_with_span(kind, msg, span) _msg_with_span(kind, msg, span, s->src)
#define msg_addl_fat(m, msg, span) _msg_addl_fat(m, msg, span, s->src)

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

SemaCtx semactx_new(struct CompileCtx* compilectx) {
    SemaCtx s = (SemaCtx){};
    s.compilectx = compilectx;
    s.error = false;

    ip_init(&s.compilectx->semaarena, &s.ip);
    listinit(&s.compilectx->semaarena, s.namespaces);
    listinit(&s.compilectx->semaarena, s.decls);
    listinit(&s.compilectx->semaarena, s.syms);
    listinit(&s.compilectx->semaarena, s.scopes);
    listinit(&s.compilectx->semaarena, s.worklist);
    s.currentns = 0;

    // NS_NONE
    listpush(s.namespaces, (Namespace){0});
    // DECL_NONE
    listpush(s.decls, (Decl){0});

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

// static u32 create_ns(SemaCtx* s, u32 parent, NodeIndex container) {
//     u32 ns = (u32)listlen(s->namespaces);
//     u32 declstart = (u32)listlen(s->decls);

//     listpush(s->namespaces, (Namespace){
//         .parent = parent,
//         .declstart = declstart,
//         .decllen = 0
//     });

//     Node* node = nd(s->src, container);
//     for (u32 i = 0; i < node->rhs; i++) {
//         NodeIndex child = nex(s->src, container, i);
//         Node* childnode = nd(s->src, child);
//         if (childnode->kind == ND_VARDECL || 
//             childnode->kind == ND_FNDECL) {
//             Decl d = (Decl){
//                 .nameid = nd(s->src, child)->rhs,
//                 .node = child,
//                 .ownerns = ns,
//                 .state = DECL_UNRESOLVED
//             };
//             listpush(s->decls, d);
//         }
//     }
    
//     listget(s->namespaces, ns).decllen = (u32)listlen(s->decls)-declstart;
//     return ns;
// }

// static IpIndex resolve_decl(SemaCtx* s, u32 declidx) {
//     Decl* d = &listget(s->decls, declidx);
//     if (d->state == DECL_RESOLVED) return d->spindex;
//     if (d->state == DECL_RESOLVING) {
//         Msg msg = msg_with_span(
//             MSG_ERROR,
//             "circular dependency",
//             nd(s->src, d->node)->span
//         );
//         msg_emit(s, &msg);
//         return 0;
//     }

//     d->state = DECL_RESOLVING;
//     Node* node = nd(s->src, d->node);

//     switch (node->kind) {
//         case ND_FNDECL: {
            
//         } break;
//     }
// }

void sema(SemaCtx* s) {
    // u32 rootns = create_ns(s, 0, 1);
    // Namespace* ns = &listget(s->namespaces, rootns);
    // for (u32 i = 0; i < ns->decllen; i++) {
    //     u32 declidx = ns->declstart+i;
    //     Decl* d = &listget(s->decls, declidx);

    //     if (nd(s->src, d->node)->kind == ND_FNDECL /* TODO: add export check*/) {
    //         IpIndex fndecl = resolve_decl(s, declidx);  
    //     }
    // }

    Srcfile* rootfile = listget(s->compilectx->srcfiles, 0);
    Node* root = nd(rootfile, 1);
    
    IpIndex returntype = ip_intern(&s->ip, &(IpKey){ .tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_VOID });
    IpIndex params = ip_intern(&s->ip, &(IpKey){ .tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_BOOL });
    IpIndex fn = ip_intern(&s->ip, &(IpKey){
        .tag = IP_TAG_TYPE_FN,
        .type_fn = { 
            .returntype = returntype,  
            .params_count = 1,
            .params_civ = 0,
            .params = &params
        },
    });
    IpIndex fn2 = ip_intern(&s->ip, &(IpKey){
        .tag = IP_TAG_TYPE_FN,
        .type_fn = { 
            .returntype = returntype,  
            .params_count = 1,
            .params_civ = 0,
            .params = &params
        },
    });

    printf("%d, %d\n", fn, fn2);
}
