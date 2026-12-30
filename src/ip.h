#ifndef IP_H
#define IP_H

#include "types.h"
#include "core.h"

#define IP_NONE (IpIndex)0

typedef enum {
    IP_TAG_NONE = 0,

    // data = enum TypeSimple
    IP_TAG_TYPE_SIMPLE,
    // data = index in extra
    //   0.  returntype
    //   1.  params_count
    //   2.. params
    IP_TAG_TYPE_FN,
} IpTag;

typedef enum {
    TYPESIMPLE_BOOL,
    TYPESIMPLE_VOID,
    TYPESIMPLE_NULL,
} TypeSimple;

typedef struct {
    IpTag tag;
    union {
        TypeSimple type_simple;
        struct { IpIndex returntype; u32 params_count; IpIndex* params; } type_fn;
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

#endif
