#ifndef COMPILE_H
#define COMPILE_H

#include "core.h"
#include "msg.h"
#include "token.h"
#include "node.h"
#include "parse.h"

// Context used for the whole compilation pipeline.
// Srcfile is per file.

typedef struct CompileCtx {
    DefineList(msgs, Msg);
    bool parsing_error;
    bool sema_error;
    bool print_msg_to_stderr;
    bool did_msg;

    DefineList(srcfiles, Srcfile*);
    Arena permarena;
    Arena parsearena;
    Arena semaarena;
    stri interner;
} CompileCtx;

typedef struct {
    u32 k;
    TokenKind v;
} StrTokenMap;

extern DefineList(keywords, StrTokenMap);
extern DefineList(directives, StrTokenMap);

int read_srcfile(
    CompileCtx* c, 
    const char* path, 
    Span span,
    Srcfile* spansrc
);
int compilectx_init_stream(CompileCtx* c, const char* stream);
int compilectx_init_path(CompileCtx* c, const char* path);

void compile(CompileCtx* c);

void compile_register_msg(CompileCtx* c, Msg msg);
void compile_terminate(CompileCtx* c);

// Common function (can be used by all files)
static inline Token* tk(Srcfile* src, TokenIndex idx) {
    return &listget(src->tokens, idx);
}

static inline Node* nd(Srcfile* src, NodeIndex idx) {
    return &listget(src->nodes, idx);
}

// Returns an Index that depends what kind of object it's
// returning (token/node/other).
// Use this function--don't index into nextra manually! 
// It is not guaranteed that nextra is contiguous in memory.
static inline Index nex(Srcfile* src, NodeIndex idx, NextraIndex at) {
    return listget(src->nextra, nd(src, idx)->lhs + at);
}

NodeIndex last_ifbr(ParseCtx* p, NodeIndex n);

#endif
