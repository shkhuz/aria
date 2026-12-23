#ifndef TOKEN_H
#define TOKEN_H

#include "types.h"
#include "core.h"
#include "srcfile.h"

#define FOREACH_TOKENKIND(WRAP)\
    WRAP(TK_NONE)\
    WRAP(TK_COLON)\
    WRAP(TK_COMMA)\
    WRAP(TK_DOT)\
    WRAP(TK_DOTDOT)\
    WRAP(TK_DT_CAST)\
    WRAP(TK_EOF)\
    WRAP(TK_EQUAL)\
    WRAP(TK_IDENT)\
    WRAP(TK_INTLIT)\
    WRAP(TK_KW_AS)\
    WRAP(TK_KW_CIV)\
    WRAP(TK_KW_ELSE)\
    WRAP(TK_KW_FOR)\
    WRAP(TK_KW_FN)\
    WRAP(TK_KW_IF)\
    WRAP(TK_KW_IMM)\
    WRAP(TK_KW_MUT)\
    WRAP(TK_KW_STRUCT)\
    WRAP(TK_KW_WHILE)\
    WRAP(TK_KW_YIELD)\
    WRAP(TK_LBRACE)\
    WRAP(TK_LPAREN)\
    WRAP(TK_MINUS)\
    WRAP(TK_PLUS)\
    WRAP(TK_RBRACE)\
    WRAP(TK_RPAREN)\
    WRAP(TK_SEMICOLON)\
    WRAP(TK_STAR)\
    WRAP(TK_STRLIT)\
    WRAP(TK_LEN)

typedef enum {
    FOREACH_TOKENKIND(ENUM_GEN)
} TokenKind;
extern const char* tokenkind_strs[];

struct Token {
    TokenKind kind;
    Span span;
    int extra;
};

Token token_new(TokenKind kind, Span span);
bool token_lexeme_eqlto(
    TokenIndex token,
    Srcfile* src, 
    const char* string
);
// bool token_lexeme_eql(
//     Token* a, 
//     Token* b, 
//     Srcfile* src
// );
// char* token_tostring(Token* token, Srcfile* src);
// char*  tokenkind_tostring(TokenKind kind);

#endif
