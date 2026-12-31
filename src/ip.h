#ifndef IP_H
#define IP_H

#include "types.h"
#include "core.h"

// Predefined Ip-interned values
enum {
    IP_NONE = 0,

    IP_TYPE_BOOL,
    IP_TYPE_VOID,
};

typedef enum {
    IP_TAG_NONE = 0,

    // data = enum TypeSimple
    IP_TAG_TYPE_SIMPLE,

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
    TYPESIMPLE_VOID,
    TYPESIMPLE_NULL,
    TYPESIMPLE_GENERIC_POISON,
} TypeSimple;

typedef struct {
    IpTag tag;
    union {
        TypeSimple type_simple;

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
} Ip;

void ip_init(Arena* arena, Ip* ip);
IpIndex ip_intern(Ip* ip, const IpKey* key);

IpIndex ip_type_simple(Ip* ip, TypeSimple kind);
IpIndex ip_type_fn(Ip* ip, IpIndex returntype, u32 paramcount, u32 paramciv, IpIndex* params);

#endif
