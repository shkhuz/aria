#ifndef SEMA_H
#define SEMA_H

#include "types.h"
#include "core.h"

struct CompileCtx;
struct Srcfile;
struct Token;

typedef enum {
    // block scope
    SCOPE_BLK,
    // function scope
    SCOPE_FN,
    // container scope
    SCOPE_CONT,
} ScopeKind;

typedef struct {
    u32 nameid;
    TokenIndex decl;
    bool is_local;
} Sym;

typedef struct {
    usize symstart;
    ScopeKind kind;
} Scope;

typedef struct {
    struct Srcfile* src;
    struct CompileCtx* compilectx;
    bool error;

    DefineList(syms, Sym);
    DefineList(scopes, Scope);
} SemaCtx;

SemaCtx semactx_new(
    struct Srcfile* src,
    struct CompileCtx* compilectx
);
void sema(SemaCtx* s);

#endif
