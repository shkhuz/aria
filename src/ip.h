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
    IP_TYPE_CIVINT,
    IP_TYPE_GENERIC_POISON,

    IP_FALSE,
    IP_TRUE,
    IP_NULL,
    IP_UNDEFINED,
    IP_VOID,
};

typedef enum {
    #define WRAP(TAG) TAG,
    #include "iptag.def"
    #undef WRAP
} IpTag;

extern const char* iptag_strs[];

typedef enum {
    TYPESIMPLE_BOOL,
    TYPESIMPLE_NULL,
    TYPESIMPLE_TYPE,
    TYPESIMPLE_UNDEFINED,
    TYPESIMPLE_VOID,
    // Type of integer literal
    // before coercion.
    TYPESIMPLE_CIVINT,
    TYPESIMPLE_GENERIC_POISON,
} TypeSimple;

typedef enum {
    VALSIMPLE_FALSE,
    VALSIMPLE_TRUE,
    VALSIMPLE_NULL,
    // TODO: remove undefined from `ValSimple`
    // because we need to store data for 
    // the type of the undefined value, which cannot
    // be dont for val_simple.
    VALSIMPLE_UNDEFINED,
    VALSIMPLE_VOID,
} ValSimple;

typedef struct {
    IpTag tag;
    union {
        u32 data;
        TypeSimple type_simple;
        ValSimple val_simple;

        struct { 
            IpIndex returntype; 
            u32 paramcount; 
            u32 paramciv; 
            IpIndex* params; 
        } type_fn;

        struct {
            IpIndex type;
            // Sign is stored as the tag itself.
            u64 val;
        } intval;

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
    // Buffer to temporarily hold converted string 
    // until the next call to ip_tostring().
    char* tostr;
} Ip;

void ip_init(Arena* arena, Ip* ip);
IpIndex ip_intern(Ip* ip, const IpKey* key);
IpIndex ip_typeof(Ip* ip, IpIndex ipval);
char* ip_tostring(Ip* ip, struct SemaCtx* s, IpIndex ipval);
void ip_dump(Ip* ip, struct SemaCtx* s);

IpIndex ip_type_simple(Ip* ip, TypeSimple tag);
IpIndex ip_type_int(Ip* ip, bool signd, u32 bits);
IpIndex ip_type_fn(Ip* ip, IpIndex returntype, u32 paramcount, u32 paramciv, IpIndex* params);

IpIndex ip_int(Ip* ip, IpIndex type, bool neg, u64 val);
IpIndex ip_fn_decl(Ip* ip, u32 nameid, NodeIndex node, NsIndex ownerns, IpIndex type);


#endif
