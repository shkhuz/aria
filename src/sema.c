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

static void push_scope(SemaCtx* s, ScopeKind kind) {
    listpush(s->scopes, (Scope){
        .symstart = listlen(s->syms),
        .kind = kind,
    });
}

static void pop_scope(SemaCtx* s) {
    usize len = listpop(s->scopes).symstart;
    _listhdr(s->syms)->len = len;
}

SemaCtx semactx_new(
    struct Srcfile* src,
    struct CompileCtx* compilectx
) {
    SemaCtx s = (SemaCtx){};
    s.src = src;
    s.compilectx = compilectx;
    listinit(&s.compilectx->semaarena, s.scopes);
    listinit(&s.compilectx->semaarena, s.syms);
    push_scope(&s, SCOPE_CONT);
    return s;
}

static bool push_sym(SemaCtx* s, Sym sym) {
    usize start = listlast(s->scopes)->symstart;
    for (usize i = listlen(s->syms); i --> start;) {
        if (listget(s->syms, i).nameid == sym.nameid) {
            slice name = stri_lookup(&s->compilectx->interner, sym.nameid);
            Msg msg = msg_with_span(
                MSG_ERROR,
                format_string("redeclaration of `%.*s`", name.len, name.ptr),
                nd(s->src, sym.decl)->span
            );
            msg_addl_fat(
                &msg,
                "previous declaration here",
                nd(s->src, listget(s->syms, i).decl)->span
            );
            msg_emit(s, &msg);
            return false;
        }
    }

    listpush(s->syms, sym);
    return true;
}

static Sym* lookup_sym(SemaCtx* s, u32 nameid) {
    bool crossed_fn = false;
    usize end = listlen(s->syms);

    for (usize sc = listlen(s->scopes); sc --> 0;) {
        Scope scope = listget(s->scopes, sc);
        for (usize i = end; i --> scope.symstart;) {
            Sym* sym = &listget(s->syms, i);
            if (sym->nameid != nameid) continue;
            if (crossed_fn && sym->is_local) continue;
            return sym;
        }

        end = scope.symstart;
        if (scope.kind == SCOPE_FN) crossed_fn = true;
    }
    return NULL;
}

void sema(SemaCtx* s) {
    Node* r = nd(s->src, 1);
    for (int i = 0; i < r->rhs; i++) {
        NodeIndex n = nex(s->src, 1, i);
        Node* node = nd(s->src, n);
        switch (node->kind) {
            case ND_VARDECL: {
                Sym sym = (Sym){
                    .nameid = tk(s->src, node->rhs)->extra,
                    .decl = n,
                    .is_local = false
                };
                push_sym(s, sym);
            } break;
        }
    }
}
