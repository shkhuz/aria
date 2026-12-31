#ifndef IP_H
#define IP_H

#include "types.h"
#include "core.h"

struct SemaCtx;

// Predefined Ip-interned values
enum {
    IP_NONE = 0,

    IP_TYPE_BOOL,
    IP_TYPE_NULL,
    IP_TYPE_TYPE,
    IP_TYPE_UNDEFINED,
    IP_TYPE_VOID,

    IP_FALSE,
    IP_TRUE,
    IP_NULL,
    IP_UNDEFINED,
    IP_VOID,
    IP_GENERIC_POISON,
};

typedef enum {
    IP_TAG_NONE = 0,

    // data = enum TypeSimple
    IP_TAG_TYPE_SIMPLE,

    // data = enum ValSimple
    IP_TAG_VAL_SIMPLE,

    // data = index in extra
    //   0.  returntype
    //   1.  params_count
    //   2.. params
    IP_TAG_TYPE_FN,

    // data = index in extra
    //   0.  nameid 
    //   1.  node ID
    //   2.  owner ns ID
    //   3.  type (points to IP_TAG_TYPE_FN)
    IP_TAG_FN_DECL,
} IpTag;

typedef enum {
    TYPESIMPLE_BOOL,
    TYPESIMPLE_NULL,
    TYPESIMPLE_TYPE,
    TYPESIMPLE_UNDEFINED,
    TYPESIMPLE_VOID,
} TypeSimple;

typedef enum {
    VALSIMPLE_FALSE,
    VALSIMPLE_TRUE,
    VALSIMPLE_NULL,
    VALSIMPLE_UNDEFINED,
    VALSIMPLE_VOID,
    VALSIMPLE_GENERIC_POISON,
} ValSimple;

typedef struct {
    IpTag tag;
    union {
        TypeSimple type_simple;
        ValSimple val_simple;

        struct { 
            IpIndex returntype; 
            u32 paramcount; 
            u32 paramciv; 
            IpIndex* params; 
        } type_fn;

        struct {
            u32 nameid;
            NodeIndex node;
            u32 ownerns;
            IpIndex type;
        } fn_decl;
    };
} IpKey;

typedef struct {
    IpTag tag;
    u32 data;
} IpItem;

typedef struct {
    Map map;
    DefineList(items, IpItem);
    DefineList(extra, u32);
    // Buffer to temporarily hold tostring() before putting
    // it into an arena.
    char* tostr;
} Ip;

void ip_init(Arena* arena, Ip* ip);
IpIndex ip_intern(Ip* ip, const IpKey* key);
IpIndex ip_typeof(Ip* ip, IpIndex ipval);
char* ip_tostring(Ip* ip, struct SemaCtx* s, IpIndex ipval);

IpIndex ip_type_simple(Ip* ip, TypeSimple kind);
IpIndex ip_type_fn(Ip* ip, IpIndex returntype, u32 paramcount, u32 paramciv, IpIndex* params);
IpIndex ip_fn_decl(Ip* ip, u32 nameid, NodeIndex node, NsIndex ownerns, IpIndex type);

#endif
