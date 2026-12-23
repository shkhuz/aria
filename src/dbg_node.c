#include "core.h"
#include "token.h"
#include "dbg.h"
#include "node.h"
#include "compile.h"

static int indent;

void dbg_print_tokens(Srcfile* src) {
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

static void format() {
    printf("\n");
    for (int i = 0; i < indent; i++) {
        printf("    ");
    }
}

static void print_node(ParseCtx* p, NodeIndex n) {
    if (n == 0) {
        printf("nil");
        return;
    }

    Node* pn = nd(p->src, n);
    switch (pn->kind) {
        case ND_BLOCK:
        case ND_EXPRSTMT:
        case ND_FIELD:
        case ND_FNDECL:
        case ND_IFBR:
        case ND_VARDECL:
            format();
            break;
        default: break;
    }

    printf("(%d", n);
    switch (pn->kind) {
        case ND_ADD: {
            printf("add ");
            print_node(p, pn->lhs);
            printf(", ");
            print_node(p, pn->rhs);
            printf(")");
        } break;

        case ND_BLOCK: {
            Index count = nex(p->src, n, BLOCK_CHILDRENCOUNT);
            NodeIndex yield = nex(p->src, n, BLOCK_YIELD);

            printf("block");
            indent++;
            for (Index i = 0; i < count; i++) {
                print_node(p, nex(p->src, n, BLOCK_CHILDREN+i));
            }

            if (yield) {
                format();
                printf("(yield ");
                print_node(p, yield);
                printf(")");
            }
            indent--;
            printf(")");
        } break;

        case ND_CIV: {
            printf("civ ");
            print_node(p, pn->lhs);
            printf(")");
        } break;

        case ND_EXPRSTMT: {
            printf("exprstmt ");
            print_node(p, pn->lhs);
            printf(")");
        } break;

        case ND_FIELD: {
            printf("field ");
            print_token(p, pn->lhs);
            printf(" : ");
            print_node(p, pn->rhs);
            printf(")");
        } break;

        case ND_FNDECL: {
            Index paramcount = nex(p->src, n, FNDECL_PARAMCOUNT);
            NodeIndex returntype = nex(p->src, n, FNDECL_RETURNTYPE);
            NodeIndex body = nex(p->src, n, FNDECL_BODY);

            printf("fndecl ");  
            print_token(p, pn->rhs);
            printf(" (");
            for (int i = 0; i < paramcount; i++) {
                if (i != 0) printf(", ");
                print_node(p, nex(p->src, n, FNDECL_PARAMS+i));
            }
            printf(") : ");
            print_node(p, returntype);

            printf(" ");
            print_node(p, body);

            printf(")");
        } break;

        case ND_FOR: {
            NodeIndex start = nex(p->src, n, FOR_START);
            NodeIndex end = nex(p->src, n, FOR_END);
            TokenIndex loopvar = nex(p->src, n, FOR_LOOPVAR);
            TokenIndex idxvar = nex(p->src, n, FOR_IDXVAR);
            TokenIndex star = nex(p->src, n, FOR_STAR);
            NodeIndex mainbody = nex(p->src, n, FOR_MAINBODY);
            NodeIndex elsebody = nex(p->src, n, FOR_ELSEBODY);

            printf("for (");
            print_node(p, start);
            printf(" end=");
            print_node(p, end);
            printf(" loopvar(");
            if (star) printf("*");
            print_token(p, loopvar);
            printf(") ");
            if (idxvar) {
                printf("idxvar(");
                print_token(p, idxvar);
                printf(") ");
            }

            indent++;
            printf("mainbody=");
            print_node(p, mainbody);
            if (elsebody) {
                // format();
                printf(" elsebody=");
                print_node(p, elsebody);
            }
            indent--;
        } break;

        case ND_IF: {
            NodeIndex mainbr = nex(p->src, n, IF_MAINBR);
            NodeIndex elsebr = nex(p->src, n, IF_ELSEBR);
            Index elseifcount = nex(p->src, n, IF_ELSEIFCOUNT);
            
            printf("if last=%d", last_ifbr(p, n));
            indent++;
            print_node(p, mainbr);
            for (Index i = 0; i < elseifcount; i++) {
                print_node(p, nex(p->src, n, IF_ELSEIFS+i));
            }
            if (elsebr) print_node(p, elsebr);
            indent--;
            printf(")");
        } break;

        case ND_IFBR: {
            IfBrKind kind = (IfBrKind)nex(p->src, n, IFBR_KIND);
            NodeIndex cond = nex(p->src, n, IFBR_COND);
            NodeIndex capture = nex(p->src, n, IFBR_CAPTURE);
            NodeIndex body = nex(p->src, n, IFBR_BODY);

            switch(kind) {
                case IFBR_IF:     printf("ifbr "); break;
                case IFBR_ELSEIF: printf("elseifbr "); break;
                case IFBR_ELSE:   printf("elsebr "); break;
            }

            if (kind != IFBR_ELSE) {
                print_node(p, cond);
                printf(" ");
            }
            if (capture) {
                printf("capture(");
                print_token(p, capture);
                printf(") ");
            }
            print_node(p, body);
            printf(")");
        } break;

        case ND_IMPORT: {
            printf("import ");
            print_token(p, pn->rhs);
            printf(", idx=%d)", pn->lhs);
        } break;

        case ND_INTLIT: {
            printf("intlit ");
            print_token(p, pn->lhs);
            printf(")");
        } break;

        case ND_PARAM: {
            printf("param ");
            print_token(p, pn->lhs);
            printf(": ");
            print_node(p, pn->rhs);
            printf(")");
        } break;

        case ND_STRLIT: {
            printf("strlit ");
            print_token(p, pn->lhs);
            printf(")");
        } break;

        case ND_STRUCT: {
            printf("struct ");
            indent++;
            for (ExtraIndex i = 0; i < pn->rhs; i++) {
                print_node(p, nex(p->src, n, i));
            }
            indent--;
            printf(")");
        } break;

        case ND_SUB: {
            printf("sub ");
            print_node(p, pn->lhs);
            printf(", ");
            print_node(p, pn->rhs);
            printf(")");
        } break;

        case ND_SYM: {
            printf("sym ");
            print_token(p, pn->lhs);
            printf(")");
        } break;

        case ND_VARDECL: {
            NodeIndex civ = nex(p->src, n, VARDECL_CIV);
            TokenIndex kw = nex(p->src, n, VARDECL_KW);
            NodeIndex type = nex(p->src, n, VARDECL_TYPE);
            NodeIndex init = nex(p->src, n, VARDECL_INIT);

            printf("vardecl ");
            if (civ) printf("civ ");
            print_token(p, kw);
            printf(" ");
            print_token(p, pn->rhs);
            if (type) {
                printf(" : ");
                print_node(p, type);
            }
            if (init) {
                printf(" = ");
                print_node(p, init);
            }
            printf(")");
        } break;

        case ND_WHILE: {
            NodeIndex cond = nex(p->src, n, WHILE_COND);
            TokenIndex capture = nex(p->src, n, WHILE_CAPTURE);
            NodeIndex mainbody = nex(p->src, n, WHILE_MAINBODY);
            NodeIndex elsebody = nex(p->src, n, WHILE_ELSEBODY);

            printf("while (");
            print_node(p, cond);
            printf(" ");
            if (capture) {
                printf("capture(");
                print_token(p, capture);
                printf(") ");
            }

            indent++;
            printf("mainbody=");
            print_node(p, mainbody);
            if (elsebody) {
                // format();
                printf(" elsebody=");
                print_node(p, elsebody);
            }
            indent--;
        } break;
    }
}

void dbg_nodes(ParseCtx* p) {
    // for (int i = 0; i < (int)listlen(p->src->tokens); i++) {
    //     printf(
    //         "  at tokens[%2d] -> %s\n", 
    //         i, 
    //         span_tostring(tk(p->src, i)->span, p->src)
    //     );
    // }

    for (int i = 0; i < (int)listlen(p->src->nodes); i++) {
        Node* n = &listget(p->src->nodes, i);
        printf("  at nodes[%2d] -> k=%s, lhs=%d, rhs=%d\n", i, nodekind_strs[n->kind], n->lhs, n->rhs);
    }

    // for (int i = 0; i < (int)listlen(p->src->nextra); i++) {
    //     printf("  at nextra[%2d] -> %d\n", i, listget(p->src->nextra, i));
    // }

    Node* r = &listget(p->src->nodes, 1);
    for (int i = 0; i < r->rhs; i++) {
        print_node(p, listget(p->src->nextra, r->lhs + i));
    }
    printf("\n");
}
