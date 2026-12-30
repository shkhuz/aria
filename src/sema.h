#ifndef SEMA_H
#define SEMA_H

#include "types.h"
#include "core.h"
#include "ip.h"

struct CompileCtx;
struct Srcfile;
struct Token;

typedef struct {
    u32 nameid;
    TokenIndex decl;
} Sym;

typedef struct {
    usize symstart;
} Scope;

typedef enum {
    DECL_UNRESOLVED,
    DECL_RESOLVING,
    DECL_RESOLVED
} DeclState;

typedef struct {
    u32 nameid;
    NodeIndex node;
    u32 ownerns;
    DeclState state;
    IpIndex spindex;
} Decl;

typedef struct {
    u32 parent;
    u32 declstart;
    u32 decllen;
} Namespace;

typedef struct {
    struct Srcfile* src;
    struct CompileCtx* compilectx;
    bool error;

    Ip ip;
    DefineList(namespaces, Namespace);
    DefineList(decls, Decl);
    DefineList(syms, Sym);
    DefineList(scopes, Scope);
    DefineList(worklist, u32);
    u32 currentns;
} SemaCtx;

SemaCtx semactx_new(
    struct Srcfile* src,
    struct CompileCtx* compilectx
);
void sema(SemaCtx* s);

#endif
