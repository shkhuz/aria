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

static void print_node(ParseCtx* p, NodeIndex node) {
    if (node == 0) {
        printf("nil");
        return;
    }

    Node* n = nd(p->src, node);
    switch (n->kind) {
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

    printf("([%d]", node);
    switch (n->kind) {
        case ND_ADD: {
            printf("add ");
            print_node(p, n->lhs);
            printf(", ");
            print_node(p, n->rhs);
            printf(")");
        } break;

        case ND_BLOCK: {
            int count = listget(p->src->nextra, n->lhs + 0);
            int value = listget(p->src->nextra, n->lhs + 1);

            printf("block ");
            indent++;
            for (int i = 0; i < count; i++) {
                print_node(p, listget(p->src->nextra, n->lhs + 2 + i));
            }
            format();
            printf("(yield ");
            print_node(p, value);
            printf(")");
            indent--;
            printf(")");
        } break;

        case ND_CIV: {
            printf("civ ");
            print_node(p, n->lhs);
            printf(")");
        } break;

        case ND_EXPRSTMT: {
            printf("exprstmt ");
            print_node(p, n->lhs);
            printf(")");
        } break;

        case ND_FIELD: {
            printf("field ");
            print_token(p, n->lhs);
            printf(" : ");
            print_node(p, n->rhs);
            printf(")");
        } break;

        case ND_FNDECL: {
            int param_count = listget(p->src->nextra, n->lhs + 0);
            int returntype = listget(p->src->nextra, n->lhs + 1);
            int body = listget(p->src->nextra, n->lhs + 2);

            printf("fndecl ");  
            print_token(p, n->rhs);
            printf(" (");
            for (int i = 0; i < param_count; i++) {
                if (i != 0) printf(", ");
                print_node(p, listget(p->src->nextra, n->lhs + 3 + i));
            }
            printf(") : ");
            print_node(p, returntype);

            printf(" ");
            print_node(p, body);

            printf(")");
        } break;

        case ND_IF: {
            NodeIndex ifbr = nex(p->src, node, 0);
            NodeIndex elsebr = nex(p->src, node, 1);
            Index count = nex(p->src, node, 2);
            
            printf("if last=%d", last_ifbr(p, node));
            indent++;
            print_node(p, ifbr);
            for (Index i = 0; i < count; i++) {
                print_node(p, nex(p->src, node, 3 + i));
            }
            if (elsebr) print_node(p, elsebr);
            indent--;
            printf(")");
        } break;

        case ND_IFBR: {
            IfBrKind kind = (IfBrKind)nex(p->src, node, 0);
            NodeIndex cond = nex(p->src, node, 1);
            NodeIndex body = nex(p->src, node, 2);

            switch(kind) {
                case IFBR_IF:     printf("ifbr "); break;
                case IFBR_ELSEIF: printf("elseifbr "); break;
                case IFBR_ELSE:   printf("elsebr "); break;
            }

            if (kind != IFBR_ELSE) {
                print_node(p, cond);
                printf(" ");
            }
            print_node(p, body);
            printf(")");
        } break;

        case ND_IMPORT: {
            printf("import ");
            print_token(p, n->rhs);
            printf(", idx=%d)", n->lhs);
        } break;

        case ND_INTLIT: {
            printf("intlit ");
            print_token(p, n->lhs);
            printf(")");
        } break;

        case ND_PARAM: {
            printf("param ");
            print_token(p, n->lhs);
            printf(": ");
            print_node(p, n->rhs);
            printf(")");
        } break;

        case ND_STRLIT: {
            printf("strlit ");
            print_token(p, n->lhs);
            printf(")");
        } break;

        case ND_STRUCT: {
            printf("struct ");
            indent++;
            for (int i = 0; i < n->rhs; i++) {
                print_node(p, listget(p->src->nextra, n->lhs + i));
            }
            indent--;
            printf(")");
        } break;

        case ND_SUB: {
            printf("sub ");
            print_node(p, n->lhs);
            printf(", ");
            print_node(p, n->rhs);
            printf(")");
        } break;

        case ND_SYM: {
            printf("sym ");
            print_token(p, n->lhs);
            printf(")");
        } break;

        case ND_VARDECL: {
            int civ =  listget(p->src->nextra, n->lhs + 0);
            int kw =   listget(p->src->nextra, n->lhs + 1);
            int type = listget(p->src->nextra, n->lhs + 2);
            int init = listget(p->src->nextra, n->lhs + 3);
            printf("vardecl ");
            if (civ) printf("civ ");
            print_token(p, kw);
            printf(" ");
            print_token(p, n->rhs);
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
    }
}

void dbg_nodes(ParseCtx* p) {
    for (int i = 0; i < (int)listlen(p->src->tokens); i++) {
        printf(
            "  at tokens[%2d] -> %s\n", 
            i, 
            span_tostring(tk(p->src, i)->span, p->src)
        );
    }

    for (int i = 0; i < (int)listlen(p->src->nodes); i++) {
        Node* n = &listget(p->src->nodes, i);
        printf("  at nodes[%2d] -> k=%s, lhs=%d, rhs=%d\n", i, nodekind_strs[n->kind], n->lhs, n->rhs);
    }
    for (int i = 0; i < (int)listlen(p->src->nextra); i++) {
        printf("  at nextra[%2d] -> %d\n", i, listget(p->src->nextra, i));
    }

    Node* r = &listget(p->src->nodes, 1);
    for (int i = 0; i < r->rhs; i++) {
        print_node(p, listget(p->src->nextra, r->lhs + i));
    }
    printf("\n");
}
