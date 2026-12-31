#ifndef SEMA_H
#define SEMA_H

#include "types.h"
#include "core.h"
#include "ip.h"

struct CompileCtx;
struct Srcfile;
struct Token;

enum {
    NS_NONE = 0,
    NS_PRELUDE = 1,
};

enum {
    DECL_NONE = 0
};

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
    IpIndex ipval;
} Decl;

typedef struct {
    u32 parent;
    u32 declstart;
    u32 decllen;
} Namespace;

typedef struct {
    struct CompileCtx* compilectx;
    bool error;

    Ip ip;
    DefineList(namespaces, Namespace);
    DefineList(decls, Decl);
    DefineList(syms, Sym);
    DefineList(scopes, Scope);
    DefineList(worklist, u32);
} SemaCtx;

SemaCtx semactx_new(struct CompileCtx* compilectx);
void sema(SemaCtx* s);

#endif
