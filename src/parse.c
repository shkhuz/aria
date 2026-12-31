#include "parse.h"
#include "srcfile.h"
#include "msg.h"
#include "token.h"
#include "node.h"
#include "compile.h"

static NodeIndex parse_astnode_root(ParseCtx* p);
static NodeIndex parse_block(ParseCtx* p);
static NodeIndex parse_expr(ParseCtx* p);

#define msg_with_span(kind, msg, span) _msg_with_span(kind, msg, span, p->src)
#define msg_addl_fat(m, msg, span) _msg_addl_fat(m, msg, span, p->src)

#define current(p) (tk(p->src, p->current))
#define currentspan(p) (tkspan(p->src, p->current))
#define prev(p) (tk(p->src, p->current-1))
#define prevspan(p) (tkspan(p->src, p->current-1))
#define next(p) (tk(p->src, p->current+1))
#define nextspan(p) (tkspan(p->src, p->current+1))

static inline Span tkspan(Srcfile* src, TokenIndex idx) {
    return listget(src->tokens, idx).span;
}

static inline Span ndspan(Srcfile* src, NodeIndex idx) {
    return listget(src->nodes, idx).span;
}

ParseCtx parsectx_new(
    struct Srcfile* src,
    struct CompileCtx* compilectx, 
    jmp_buf* error_handler_pos
) {
    ParseCtx p = (ParseCtx){};
    p.src = src;
    listinit(&compilectx->parsearena, p.src->nodes);
    listinit(&compilectx->parsearena, p.src->nextra);
    // Index 0 is a placeholder node.
    // Used to signify index 0 as empty/error.
    listpush(p.src->nodes, (Node){});
    // Index 1 is used for root node.
    // lhs & rhs are filled in at the end of parsing.
    listpush(p.src->nodes, (Node){
        ND_ROOT,
        (Span){},
        0,
        0
    });
    // Index 0 is error/empty token.
    p.current = 1;
    p.compilectx = compilectx;
    p.error = false;
    p.error_handler_pos = error_handler_pos;
    listinit(&compilectx->parsearena, p.sextra);
    return p;
}

static void msg_emit(ParseCtx* p, Msg* msg) {
    _msg_emit(msg, p->compilectx);
    if (msg->kind == MSG_ERROR) {
        p->error = true;
        longjmp(*p->error_handler_pos, 1);
    }
}

static void msg_emit_non_fatal(ParseCtx* p, Msg* msg) {
    _msg_emit(msg, p->compilectx);
    if (msg->kind == MSG_ERROR) {
        p->error = true;
    }
}

static inline TokenIndex goto_next_token(ParseCtx* p) {
    if (p->current < listlen(p->src->tokens)) {
        return p->current++;
    }
    assert(0);
    return 0;
}

static inline TokenIndex goto_prev_token(ParseCtx* p) {
    if (p->current > 0) {
        return p->current--;
    }
    assert(0);
    return 0;
}

static void check_eof(ParseCtx* p, TokenIndex pair) {
    if (current(p)->kind == TK_EOF) {
        Msg msg = msg_with_span(
            MSG_ERROR,
            "unexpected end of file",
            tkspan(p->src, pair)
        );
        msg_addl_fat(&msg, "while searching for:", tkspan(p->src, pair));
        msg_emit(p, &msg);
    }
}

static bool match(ParseCtx* p, TokenKind kind) {
    if (current(p)->kind == kind) {
        goto_next_token(p);
        return true;
    }
    return false;
}

static TokenIndex expect(ParseCtx* p, TokenKind kind, const char* msgstr) {
    if (!match(p, kind)) {
        Msg msg = msg_with_span(
            MSG_ERROR,
            msgstr,
            currentspan(p)
        );
        // if (kind == TK_IDENT) {
        //     for (int i = 0; i < KEYWORDS_LEN; i++) {
        //         if (token_lexeme_eqlto(current(p), p->src, keywords[i].k)) {
        //             msg_addl_thin(
        //                 &msg, 
        //                 format_string("`%s` is a keyword", keywords[i].k)
        //             );
        //             break;
        //         }
        //     }
        // }
        msg_emit(p, &msg);
        return -1;
    }
    return p->current-1;
}

static TokenIndex expect_lparen(ParseCtx* p) {
    return expect(p, TK_LPAREN, "expected `(`");
}

static TokenIndex expect_rparen(ParseCtx* p) {
    return expect(p, TK_RPAREN, "expected `)`");
}

static TokenIndex expect_lbrace(ParseCtx* p) {
    return expect(p, TK_LBRACE, "expected `{`");
}

static inline TokenIndex expect_colon(ParseCtx* p) {
    return expect(p, TK_COLON, "expected `:`");
}

static inline TokenIndex expect_semicolon(ParseCtx* p) {
    return expect(p, TK_SEMICOLON, "expected `;`");
}

static inline TokenIndex expect_comma(ParseCtx* p) {
    return expect(p, TK_COMMA, "expected `,`");
}

static void flush_sextra(ParseCtx* p, usize marker) {
    if (!p->sextra) return;
    for (usize i = 0; i < listlen(p->sextra)-marker; i++) {
        listpush(p->src->nextra, listget(p->sextra, marker + i));
    }
    _listhdr(p->sextra)->len = marker;
}

static void check_nestedif_nobraces(
    ParseCtx* p,
    NodeIndex check,
    NodeKind parent
) {
    Node* n = nd(p->src, check);
    // TODO: add while, for, etc
    if (n->kind == ND_IF) {
        char* name = NULL;
        switch (parent) {
            case ND_IFBR:  name = "`if` branch"; break;
            case ND_FOR:  name = "`for` loop"; break;
            case ND_WHILE: name = "`while` loop"; break;
            default: assert(0);
        }
        Msg msg = msg_with_span(
            MSG_ERROR,
            format_string("%s cannot contain bare nested control flow", name),
            n->span
        );
        msg_addl_thin(&msg, "enclose with `{}` to remove ambiguity");
        msg_emit(p, &msg);
    }
}

static inline TokenIndex expect_capture_ident(ParseCtx* p) {
    return expect(p, TK_IDENT, "expected capture identifier");
}

static NodeIndex parse_ifbr(
    ParseCtx* p, 
    TokenIndex kw, 
    IfBrKind brkind
) {
    NodeIndex cond = 0;
    TokenIndex capture = 0;
    if (brkind != IFBR_ELSE) {
        expect_lparen(p);
        cond = parse_expr(p);
        expect_rparen(p);
    } 
    if (current(p)->kind == TK_IDENT && 
        next(p)->kind == TK_COLON) {
        capture = goto_next_token(p);
        goto_next_token(p);
    }

    NodeIndex body = parse_expr(p);
    check_nestedif_nobraces(p, body, ND_IFBR);
    listpush(p->src->nodes, (Node){
        ND_IFBR,
        span_from_two(tkspan(p->src, kw), prevspan(p)),
        listlen(p->src->nextra),
        kw
    });  
    listpush(p->src->nextra, (Index)brkind);
    listpush(p->src->nextra, cond);
    listpush(p->src->nextra, capture);
    listpush(p->src->nextra, body);
    return listlastidx(p->src->nodes);
}

static NodeIndex parse_atom_expr(ParseCtx* p) {
    if (match(p, TK_IDENT)) {
        listpush(p->src->nodes, (Node){
            ND_SYM,
            prevspan(p),
            p->current-1,
            0
        });
        return listlastidx(p->src->nodes);
    } else if (match(p, TK_INTLIT)) {
        listpush(p->src->nodes, (Node){
            ND_INTLIT,
            prevspan(p),
            p->current-1,
            0
        });
        return listlastidx(p->src->nodes);
    } else if (match(p, TK_STRLIT)) {
        listpush(p->src->nodes, (Node){
            ND_STRLIT,
            prevspan(p),
            p->current-1,
            0
        });
        return listlastidx(p->src->nodes);
    } else if (match(p, TK_KW_CIV)) {
        TokenIndex keyword = p->current-1;
        NodeIndex child = parse_expr(p);
        listpush(p->src->nodes, (Node){
            ND_CIV,
            span_from_two(
                tkspan(p->src, keyword), 
                ndspan(p->src, child)
            ),
            child,
            0
        });
        return listlastidx(p->src->nodes);
    } else if (match(p, TK_KW_STRUCT)) {
        TokenIndex keyword = p->current-1;
        if (match(p, TK_LPAREN)) {
            TokenIndex path = expect(
                p, 
                TK_STRLIT, 
                "expected a string literal path"
            );
            TokenIndex rparen = expect_rparen(p);

            if (token_lexeme_eqlto(path, p->src, "\"\"")) {
                Msg msg = msg_with_span(
                    MSG_ERROR,
                    "empty path",
                    tkspan(p->src, path)
                );
                msg_emit_non_fatal(p, &msg);
                return 0;
            }

            Slice data = stri_lookup(
                &p->compilectx->stri, 
                tk(p->src, path)->extra
            );
            
            char path_wc[1024];
            if (data.ptr[0] == '/') {
                memcpy(path_wc, data.ptr, data.len);
                path_wc[data.len] = '\0';
            } else {
                const char* this_path = p->src->handle.path;
                const char* last_fslash = strrchr(this_path, '/');
                int start = 0;
                if (last_fslash) {
                    start = last_fslash - this_path + 1;
                    memcpy(path_wc, this_path, start);
                }
                memcpy(
                    &path_wc[start],
                    data.ptr,
                    data.len
                );
                path_wc[start + data.len] = '\0';
            }

            int src = read_srcfile(
                p->compilectx,
                path_wc,
                tkspan(p->src, path),
                p->src
            );
            listpush(p->src->nodes, (Node){
                ND_IMPORT,
                span_from_two(
                    tkspan(p->src, keyword), 
                    tkspan(p->src, rparen)
                ),
                src,
                path
            });
            return listlastidx(p->src->nodes);
        } else if (match(p, TK_LBRACE)) {
            TokenIndex lbrace = p->current-1;
            usize marker = listlen(p->sextra);
            while (!match(p, TK_RBRACE)) {
                check_eof(p, lbrace);
                NodeIndex child = parse_astnode_root(p);
                listpush(p->sextra, child);
            }

            listpush(p->src->nodes, (Node){
                ND_STRUCT,
                span_from_two(
                    tkspan(p->src, keyword), 
                    prevspan(p)
                ),
                listlen(p->src->nextra),
                listlen(p->sextra) - marker
            });
            flush_sextra(p, marker);

            return listlastidx(p->src->nodes);
        }
    } else if (match(p, TK_KW_IF)) {
        NodeIndex ifbr = parse_ifbr(p, p->current-1, IFBR_IF);
        NodeIndex elsebr = 0;

        usize marker = listlen(p->sextra);
        while (match(p, TK_KW_ELSE)) {
            if (match(p, TK_KW_IF)) {
                listpush(p->sextra, parse_ifbr(p, p->current-1, IFBR_ELSEIF));
            } else {
                elsebr = parse_ifbr(p, p->current-1, IFBR_ELSE);
                break;
            }
        }

        NodeIndex lastbr = ifbr;
        if (elsebr) lastbr = elsebr;
        else if (listlen(p->sextra)-marker > 0) 
            lastbr = listget(p->sextra, listlen(p->sextra)-1);
        listpush(p->src->nodes, (Node){
            ND_IF,
            span_from_two(
                ndspan(p->src, ifbr),
                ndspan(p->src, lastbr)
            ),
            listlen(p->src->nextra),
            0
        });

        listpush(p->src->nextra, ifbr);
        listpush(p->src->nextra, elsebr);
        listpush(p->src->nextra, listlen(p->sextra)-marker);
        flush_sextra(p, marker);
        return listlastidx(p->src->nodes);
    } else if (match(p, TK_KW_FOR)) {
        TokenIndex kw = p->current-1;
        expect_lparen(p);
        NodeIndex start = parse_expr(p);
        NodeIndex end = 0;
        if (match(p, TK_DOTDOT)) {
            end = parse_expr(p); 
        }
        expect_rparen(p);

        TokenIndex capture = 0;
        TokenIndex star = 0;
        if ((current(p)->kind == TK_IDENT &&
             next(p)->kind == TK_COLON) ||
            (current(p)->kind == TK_STAR &&
             next(p)->kind == TK_IDENT &&
             tk(p->src, p->current+2)->kind == TK_COLON)) {
            if (current(p)->kind == TK_STAR)
                star = goto_next_token(p);
            capture = goto_next_token(p);
            goto_next_token(p);
        }

        NodeIndex mainbody = parse_expr(p);
        check_nestedif_nobraces(p, mainbody, ND_FOR);
        NodeIndex elsebody = 0;
        if (match(p, TK_KW_ELSE)) {
            elsebody = parse_expr(p);
            check_nestedif_nobraces(p, elsebody, ND_FOR);
        }

        listpush(p->src->nodes, (Node){
            ND_FOR,
            span_from_two(
                tkspan(p->src, kw), 
                elsebody ? ndspan(p->src, elsebody) : ndspan(p->src, mainbody)
            ),
            listlen(p->src->nextra),
            kw
        });

        listpush(p->src->nextra, start);
        listpush(p->src->nextra, end);
        listpush(p->src->nextra, capture);
        listpush(p->src->nextra, star);
        listpush(p->src->nextra, mainbody);
        listpush(p->src->nextra, elsebody);
        return listlastidx(p->src->nodes);
    } else if (match(p, TK_KW_WHILE)) {
        TokenIndex kw = p->current-1;
        expect_lparen(p);
        NodeIndex cond = parse_expr(p);
        expect_rparen(p);

        TokenIndex capture = 0;
        if (current(p)->kind == TK_IDENT && 
            next(p)->kind == TK_COLON) {
            capture = goto_next_token(p);
            goto_next_token(p);
        }

        NodeIndex mainbody = parse_expr(p);
        check_nestedif_nobraces(p, mainbody, ND_WHILE);
        NodeIndex elsebody = 0;
        if (match(p, TK_KW_ELSE)) {
            elsebody = parse_expr(p);
            check_nestedif_nobraces(p, elsebody, ND_WHILE);
        }

        listpush(p->src->nodes, (Node){
            ND_WHILE,
            span_from_two(
                tkspan(p->src, kw), 
                elsebody ? ndspan(p->src, elsebody) : ndspan(p->src, mainbody)
            ),
            listlen(p->src->nextra),
            kw
        });

        listpush(p->src->nextra, cond);
        listpush(p->src->nextra, capture);
        listpush(p->src->nextra, mainbody);
        listpush(p->src->nextra, elsebody);
        return listlastidx(p->src->nodes);
    } else if (current(p)->kind == TK_LBRACE) {
        return parse_block(p);
    } 

    Msg msg = msg_with_span(
        MSG_ERROR,
        current(p)->kind == TK_SEMICOLON
            ? "unexpected `;`"
            : "expected expression",
        currentspan(p)
    );
    msg_emit(p, &msg);
    return 0;
}

static NodeIndex parse_binary_addsub(ParseCtx* p) {
    NodeIndex left = parse_atom_expr(p);
    while (match(p, TK_PLUS) || match(p, TK_MINUS)) {
        TokenIndex op = p->current-1;
        NodeKind kind;
        switch (tk(p->src, op)->kind) {
            case TK_PLUS:  kind = ND_ADD; break;
            case TK_MINUS: kind = ND_SUB; break;
            default: assert(0); break;
        }
        NodeIndex right = parse_atom_expr(p);
        listpush(p->src->nodes, (Node){
            kind,
            span_from_two(
                ndspan(p->src, left),
                ndspan(p->src, right)
            ),
            left,
            right,
        });
        left = listlastidx(p->src->nodes);
    }
    return left;
}

static NodeIndex parse_expr(ParseCtx* p) {
    return parse_binary_addsub(p);
}

static NodeIndex parse_vardecl(ParseCtx* p, TokenIndex civ) {
    TokenIndex kw = p->current-1;
    TokenIndex ident = expect(p, TK_IDENT, "expected variable name");
    NodeIndex type = 0;
    if (match(p, TK_COLON)) {
        type = parse_expr(p);
    }
    NodeIndex init = 0;
    if (match(p, TK_EQUAL)) {
        init = parse_expr(p);
    }
    expect_semicolon(p);
    if (type == 0 && init == 0) {
        Msg msg = msg_with_span(
            MSG_ERROR,
            "variable without type or initializer",
            tkspan(p->src, ident)
        );
        msg_emit(p, &msg);
    }

    listpush(p->src->nodes, (Node){
        ND_VARDECL,
        span_from_two(
            tkspan(p->src, civ ? civ : kw), 
            ndspan(p->src, init == 0 ? type : init)
        ),
        listlen(p->src->nextra),
        ident
    });
    listpush(p->src->nextra, civ);
    listpush(p->src->nextra, kw);
    listpush(p->src->nextra, type);
    listpush(p->src->nextra, init);
    return listlastidx(p->src->nodes);
}

static NodeIndex parse_fndecl(ParseCtx* p) {
    TokenIndex keyword = p->current-1;
    TokenIndex ident = expect(p, TK_IDENT, "expected function name");
    TokenIndex lparen = expect_lparen(p);

    usize marker = listlen(p->sextra);
    while (!match(p, TK_RPAREN)) {
        check_eof(p, lparen);
        TokenIndex civ = 0;
        if (match(p, TK_KW_CIV)) civ = p->current-1;
        TokenIndex pident = expect(
            p, 
            TK_IDENT, 
            "expected parameter name"
        );
        expect_colon(p);
        NodeIndex ptype = parse_expr(p);
        listpush(p->src->nodes, (Node){
            ND_PARAM,
            span_from_two(
                tkspan(p->src, pident), 
                ndspan(p->src, ptype)
            ),
            listlen(p->src->nextra),
            pident,
        });
        listpush(p->src->nextra, civ);
        listpush(p->src->nextra, ptype);

        listpush(p->sextra, listlastidx(p->src->nodes));
        if (current(p)->kind != TK_RPAREN) {
            expect_comma(p);
        }
    }

    NodeIndex returntype = parse_expr(p);
    if (current(p)->kind != TK_LBRACE 
            && nd(p->src, returntype)->kind == ND_BLOCK) {
        Msg msg = msg_with_span(
            MSG_ERROR,
            "expected `{` for function body",
            currentspan(p)
        );
        msg_addl_fat(
            &msg, 
            "perhaps you forgot the return type?", 
            span_only_firstchar(ndspan(p->src, returntype))
        );
        msg_emit(p, &msg);
    }

    NodeIndex body = parse_block(p);
    listpush(p->src->nodes, (Node){
        ND_FNDECL,
        span_from_two(tkspan(p->src, keyword), prevspan(p)),
        listlen(p->src->nextra),
        ident 
    });
    u32 paramcount = listlen(p->sextra)-marker;
    if (paramcount > 32) {
        Msg msg = msg_with_span(
            MSG_ERROR,
            "parameter count exceeds 32",
            tkspan(p->src, ident)
        );
        msg_addl_thin(&msg, "consider using a tuple");
        msg_emit(p, &msg);
    }
    listpush(p->src->nextra, paramcount);
    listpush(p->src->nextra, returntype);
    listpush(p->src->nextra, body);
    flush_sextra(p, marker);
    return listlastidx(p->src->nodes);
}

static NodeIndex parse_astnode_root(ParseCtx* p) {
    if (match(p, TK_KW_CIV)) {
        if (match(p, TK_KW_IMM) || match(p, TK_KW_MUT)) {
            return parse_vardecl(p, p->current-2);
        } else {
            Msg msg = msg_with_span(
                MSG_ERROR,
                "expected `imm` or `mut` after `civ`",
                currentspan(p)
            );
            msg_emit(p, &msg);
        }
    } else if (match(p, TK_KW_IMM) || match(p, TK_KW_MUT)) {
        return parse_vardecl(p, 0);
    } else if (match(p, TK_KW_FN)) {
        return parse_fndecl(p); 
    } else if (match(p, TK_IDENT)) {
        TokenIndex ident = p->current-1;
        if (match(p, TK_COLON)) {
            NodeIndex type = parse_expr(p);
            if (current(p)->kind != TK_RBRACE) {
                expect_comma(p);
            }

            listpush(p->src->nodes, (Node){
                ND_FIELD,
                span_from_two(
                    tkspan(p->src, ident), 
                    ndspan(p->src, type)
                ),
                ident,
                type
            });
            return listlastidx(p->src->nodes);
        } else {
            Msg msg = msg_with_span(
                MSG_ERROR,
                "expected `:` for field declaration",
                currentspan(p)
            );
            msg_emit(p, &msg);
            // Not needed because we fatally exit.
            // But just for completeness.
            goto_prev_token(p);
        }
    } else {
        Msg msg = msg_with_span(
            MSG_ERROR,
            "expected top-level declaration",
            currentspan(p)
        );
        msg_emit(p, &msg);
    }
    return 0;
}

static NodeIndex parse_block(ParseCtx* p) {
    TokenIndex lbrace = expect_lbrace(p);
    usize marker = listlen(p->sextra);
    NodeIndex value = 0;

    while (!match(p, TK_RBRACE)) {
        check_eof(p, lbrace);
        NodeIndex child = 0;
        if (current(p)->kind == TK_KW_CIV &&
            (next(p)->kind == TK_KW_IMM || next(p)->kind == TK_KW_MUT)) {
            p->current += 2;
            child = parse_vardecl(p, p->current-2); 
        } else if (match(p, TK_KW_IMM) || match(p, TK_KW_MUT)) {
            child = parse_vardecl(p, 0); 
        } else if (match(p, TK_KW_YIELD)) {
            value = parse_expr(p);
            expect_semicolon(p);
            if (!match(p, TK_RBRACE)) {
                Msg msg = msg_with_span(
                    MSG_ERROR,
                    "expected `}`",
                    currentspan(p)
                );
                msg_addl_thin(&msg, "`yield` must be last in a block");
                msg_emit(p, &msg);
            }
            break;
        } else if (match(p, TK_KW_FN)) {
            Msg msg = msg_with_span(
                MSG_ERROR,
                "nested functions are prohibited",
                prev(p)->span
            );
            msg_emit(p, &msg);
        } else {
            NodeIndex n = parse_expr(p);
            // The type of AST that warrants skipping the semicolon 
            // should have a child of kind ND_BLOCK or itself be ND_BLOCK.
            // Nodes having child at the end:
            // - ND_CIV
            // - ND_IF
            // - ...
            Node* pn = nd(p->src, n);
            NodeIndex lastexpr = 0;
            switch (pn->kind) {
                case ND_BLOCK: {
                    lastexpr = n;
                } break;

                case ND_CIV: {
                    lastexpr = pn->lhs;
                } break;

                case ND_IF: {
                    lastexpr = nex(p->src, last_ifbr(p, n), IFBR_BODY);
                } break;

                case ND_FOR: {
                    NodeIndex mainbody = nex(p->src, n, FOR_MAINBODY);
                    NodeIndex elsebody = nex(p->src, n, FOR_ELSEBODY);
                    lastexpr = elsebody ? elsebody : mainbody;
                } break;

                case ND_WHILE: {
                    NodeIndex mainbody = nex(p->src, n, WHILE_MAINBODY);
                    NodeIndex elsebody = nex(p->src, n, WHILE_ELSEBODY);
                    lastexpr = elsebody ? elsebody : mainbody;
                } break;

                default: break;
            }

            if (nd(p->src, lastexpr)->kind == ND_BLOCK) {
            } else if (current(p)->kind == TK_COLON) {
                expect(
                    p, 
                    TK_SEMICOLON, 
                    "field cannot be declared in a block"
                );
            } else {
                expect_semicolon(p);
            }

            listpush(p->src->nodes, (Node){
                ND_EXPRSTMT,
                ndspan(p->src, n),
                n,
                0
            });
            child = listlastidx(p->src->nodes);
        }

        listpush(p->sextra, child);
    }

    listpush(p->src->nodes, (Node){
        ND_BLOCK,
        span_from_two(tkspan(p->src, lbrace), prevspan(p)),
        listlen(p->src->nextra),
        0
    });
    listpush(p->src->nextra, listlen(p->sextra)-marker);
    listpush(p->src->nextra, value);
    flush_sextra(p, marker);
    return listlastidx(p->src->nodes);
}

void parse(ParseCtx* p) {
    usize marker = listlen(p->sextra);
    while (current(p)->kind != TK_EOF) {
        NodeIndex child = parse_astnode_root(p);
        listpush(p->sextra, child);
    }

    Node* root = nd(p->src, 1);
    root->lhs = listlen(p->src->nextra);
    root->rhs = listlen(p->sextra) - marker;
    flush_sextra(p, marker);
}
