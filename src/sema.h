#ifndef SEMA_H
#define SEMA_H

#include "types.h"
#include "core.h"
#include "ip.h"

struct CompileCtx;
struct Srcfile;
struct Token;

#define REF_IP_BIT (1u << 31)
static inline Ref ref_from_ip(IpIndex ip) { return ip | REF_IP_BIT; }
static inline Ref ref_from_inst(u32 inst) { return inst; }
static inline bool ref_is_ip(Ref ref) { return (ref & REF_IP_BIT) != 0; }
static inline IpIndex ref_to_ip(Ref ref) { assert(ref_is_ip(ref)); return ref & ~REF_IP_BIT; }

enum {
    NS_NONE = 0,
    NS_PRELUDE = 1,
};

enum {
    DECL_NONE = 0
};

enum {
    REF_NONE = REF_IP_BIT | IP_NONE,
};

typedef struct ResolveFrame {
    struct ResolveFrame* prev;
    u32 decl;
} ResolveFrame;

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

typedef struct SemaCtx {
    struct CompileCtx* compilectx;
    bool error;
    ResolveFrame* resolve_top;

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
