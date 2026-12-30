#include "core.h"
#include "token.h"
#include "dbg.h"
#include "node.h"
#include "compile.h"

void print_tokens(Srcfile* src) {
    listloop(src->tokens, i) {
        Token* t = tk(src, i);
        printf(
            "%15s '%s' %d,%d, extra=%d\n", 
            tokenkind_strs[t->kind], 
            span_tostring(t->span, src),
            t->span.start,
            t->span.end,
            t->extra
        );
    }
}

static void print_token(ParseCtx* p, TokenIndex idx) {
    Span span = tk(p->src, idx)->span;
    printf(
        "%.*s",
        (int)(span.end - span.start),
        &p->src->handle.contents[span.start]
    );
}

static void print_prefix(ParseCtx* p, int depth, bool islast) {
    for (int i = 1; i < depth; i++) {
        printf(p->islastnode[i] ? "   " : "│  ");
    }
    if (depth > 0) printf(islast ? "└─ " : "├─ ");
}

static void print_node(
    ParseCtx* p, 
    NodeIndex n,
    // role in parent
    const char* role,
    int depth,
    bool islast
) {
    print_prefix(p, depth, islast);
    if (role) printf("%s: ", role);
    if (n == 0) {
        printf("nil\n");
        return;
    }

    if (depth > 0) p->islastnode[depth] = islast;
    // current depth
    int cd = depth+1;
    Node* pn = nd(p->src, n);

    printf("[%d] ", n);
    switch (pn->kind) {
        case ND_NONE: 
        case ND_LEN: {
            assert(0);
        } break;

        case ND_ADD: {
            printf("add\n");
            print_node(p, pn->lhs, "lhs", cd, false);
            print_node(p, pn->rhs, "rhs", cd, true);
        } break;

        case ND_BLOCK: {
            Index count = nex(p->src, n, BLOCK_CHILDRENCOUNT);
            NodeIndex yield = nex(p->src, n, BLOCK_YIELD);

            printf("block count=%d\n", count);
            for (NextraIndex i = 0; i < count; i++) {
                bool ischildlast = (i+1 == count) && !yield;
                print_node(
                    p, 
                    nex(p->src, n, BLOCK_CHILDREN+i), 
                    NULL,
                    cd,
                    ischildlast
                );
            }
            if (yield) {
                print_node(p, yield, "yield", cd, true);
            }
        } break;

        case ND_CIV: {
            printf("civ\n");
            print_node(p, pn->lhs, NULL, cd, true);
        } break;

        case ND_EXPRSTMT: {
            printf("exprstmt\n");
            print_node(p, pn->lhs, NULL, cd, true);
        } break;

        case ND_FIELD: {
            printf("field ");
            print_token(p, pn->lhs);
            printf("\n");
            print_node(p, pn->rhs, "type", cd, true);
        } break;

        case ND_FNDECL: {
            Index paramcount = nex(p->src, n, FNDECL_PARAMCOUNT);
            NodeIndex returntype = nex(p->src, n, FNDECL_RETURNTYPE);
            NodeIndex body = nex(p->src, n, FNDECL_BODY);

            printf("fndecl ");
            print_token(p, pn->rhs);
            printf("\n");

            for (NextraIndex i = 0; i < paramcount; i++) {
                print_node(
                    p, 
                    nex(p->src, n, FNDECL_PARAMS+i), 
                    "param",
                    cd,
                    false
                );
            }

            print_node(p, returntype, "returntype", cd, false);
            print_node(p, body, "body", cd, true);
        } break;

        case ND_FOR: {
            NodeIndex start = nex(p->src, n, FOR_START);
            NodeIndex end = nex(p->src, n, FOR_END);
            TokenIndex capture = nex(p->src, n, FOR_CAPTURE);
            TokenIndex star = nex(p->src, n, FOR_STAR);
            NodeIndex mainbody = nex(p->src, n, FOR_MAINBODY);
            NodeIndex elsebody = nex(p->src, n, FOR_ELSEBODY);

            printf("for");
            if (capture) {
                if (star) printf("*");
                printf(" capture="); 
                print_token(p, capture);
            }
            printf("\n");

            print_node(p, start, "start", cd, false);
            if (end) print_node(p, end, "end", cd, false);
            print_node(p, mainbody, "body", cd, !elsebody);
            if (elsebody) {
                print_node(p, elsebody, "else", cd, true);
            }
        } break;

        case ND_IF: {
            NodeIndex mainbr = nex(p->src, n, IF_MAINBR);
            NodeIndex elsebr = nex(p->src, n, IF_ELSEBR);
            Index elseifcount = nex(p->src, n, IF_ELSEIFCOUNT);

            printf("if\n");
            print_node(p, mainbr, NULL, cd, 
                elseifcount == 0 && elsebr == 0);
            for (Index i = 0; i < elseifcount; i++) {
                bool isthislast = (i+1 == elseifcount) && !elsebr;
                print_node(
                    p, 
                    nex(p->src, n, IF_ELSEIFS+i),
                    NULL,
                    cd, 
                    isthislast
                );
            }
            if (elsebr) {
                print_node(p, elsebr, NULL, cd, true);
            }
        } break;

        case ND_IFBR: {
            IfBrKind kind = (IfBrKind)nex(p->src, n, IFBR_KIND);
            NodeIndex cond = nex(p->src, n, IFBR_COND);
            TokenIndex capture = nex(p->src, n, IFBR_CAPTURE);
            NodeIndex body = nex(p->src, n, IFBR_BODY);

            switch (kind) {
                case IFBR_IF:       printf("ifbr"); break;
                case IFBR_ELSEIF:   printf("elseifbr"); break;
                case IFBR_ELSE:     printf("else"); break;
            }
            if (capture) {
                printf(" capture="); 
                print_token(p, capture);
            }
            printf("\n");

            if (kind != IFBR_ELSE) print_node(p, cond, "cond", cd, false);
            print_node(p, body, "body", cd, true);
        } break;

        case ND_IMPORT: {
            printf("import path=");
            print_token(p, pn->rhs);
            printf(" idx=%d\n", pn->lhs);
        } break;

        case ND_INTLIT: {
            printf("intlit ");
            print_token(p, pn->lhs);
            printf("\n");
        } break;

        case ND_PARAM: {
            TokenIndex civ = nex(p->src, n, PARAM_CIV);
            NodeIndex type = nex(p->src, n, PARAM_TYPE);

            printf("param ");
            print_token(p, pn->rhs);
            if (civ) printf(" civ=true");
            printf("\n");
            print_node(p, type, "type", cd, true);
        } break;

        case ND_ROOT: {
            assert(0);
        } break;

        case ND_STRLIT: {
            printf("strlit ");
            print_token(p, pn->lhs);
            printf("\n");
        } break;

        case ND_STRUCT: {
            printf("struct count=%d\n", pn->rhs);
            for (NextraIndex i = 0; i < pn->rhs; i++) {
                print_node(
                    p,
                    nex(p->src, n, i),
                    NULL,
                    cd,
                    i+1 == pn->rhs
                );
            }
        } break;

        case ND_SUB: {
            printf("sub\n");
            print_node(p, pn->lhs, "lhs", cd, false);
            print_node(p, pn->rhs, "rhs", cd, true);
        } break;

        case ND_SYM: {
            printf("sym ");
            print_token(p, pn->lhs);
            printf("\n");
        } break;

        case ND_VARDECL: {
            TokenIndex civ = nex(p->src, n, VARDECL_CIV);
            TokenIndex kw = nex(p->src, n, VARDECL_KW);
            NodeIndex type = nex(p->src, n, VARDECL_TYPE);
            NodeIndex init = nex(p->src, n, VARDECL_INIT);

            printf("vardecl ");
            print_token(p, pn->rhs);
            printf(" kw=");
            print_token(p, kw);
            if (civ) printf(" civ=true");
            printf("\n");

            if (type) print_node(p, type, "type", cd, !init);
            if (init) print_node(p, init, "init", cd, true);
        } break;

        case ND_WHILE: {
            NodeIndex cond = nex(p->src, n, WHILE_COND);
            TokenIndex capture = nex(p->src, n, WHILE_CAPTURE);
            NodeIndex mainbody = nex(p->src, n, WHILE_MAINBODY);
            NodeIndex elsebody = nex(p->src, n, WHILE_ELSEBODY);

            printf("while");
            if (capture) {
                printf(" capture=");
                print_token(p, capture);
            }
            printf("\n");

            print_node(p, cond, "cond", cd, false);
            print_node(p, mainbody, "body", cd, !elsebody);
            if (elsebody)
                print_node(p, elsebody, "else", cd, true);
        } break;
    }
}

void print_nodes(ParseCtx* p) {
    // for (int i = 0; i < (int)listlen(p->src->tokens); i++) {
    //     printf(
    //         "  at tokens[%2d] -> %s\n", 
    //         i, 
    //         span_tostring(tk(p->src, i)->span, p->src)
    //     );
    // }

    // for (int i = 0; i < (int)listlen(p->src->nodes); i++) {
    //     Node* n = &listget(p->src->nodes, i);
    //     printf("  at nodes[%2d] -> k=%s, lhs=%d, rhs=%d\n", i, nodekind_strs[n->kind], n->lhs, n->rhs);
    // }

    // for (int i = 0; i < (int)listlen(p->src->nextra); i++) {
    //     printf("  at nextra[%2d] -> %d\n", i, listget(p->src->nextra, i));
    // }

    Node* r = nd(p->src, 1);
    for (u32 i = 0; i < r->rhs; i++) {
        print_node(
            p, 
            nex(p->src, 1, i), 
            NULL, 
            0, 
            i+1 == r->rhs
        );
    }
    printf("\n");
}
