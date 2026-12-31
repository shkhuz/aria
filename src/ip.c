#include "ip.h"
#include "sema.h"
#include "compile.h"

static inline u32 hashinit() { return 2166136261u; }
static inline u32 hashu32(u32 h, u32 v) {
    h ^= v;
    return h * 16777619u;
}

static void ip_predef(Ip* ip, IpIndex target, IpKey key) {
    IpIndex actual = ip_intern(ip, &key);
    assert(actual == target);
}

void ip_init(Arena* arena, Ip* ip) {
    map_init(arena, &ip->map);
    listinit(arena, ip->items);
    listinit(arena, ip->extra);
    ip->tostr = NULL;

    // Reserve 0 for IP_NONE
    listpush(ip->items, (IpItem){.tag = IP_TAG_NONE, .data = 0});

    ip_predef(ip, IP_TYPE_BOOL,      (IpKey){.tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_BOOL});
    ip_predef(ip, IP_TYPE_NULL,      (IpKey){.tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_NULL});
    ip_predef(ip, IP_TYPE_TYPE,      (IpKey){.tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_TYPE});
    ip_predef(ip, IP_TYPE_UNDEFINED, (IpKey){.tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_UNDEFINED});
    ip_predef(ip, IP_TYPE_VOID,      (IpKey){.tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_VOID});
    
    ip_predef(ip, IP_FALSE,          (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_FALSE});
    ip_predef(ip, IP_TRUE,           (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_TRUE});
    ip_predef(ip, IP_NULL,           (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_NULL});
    ip_predef(ip, IP_UNDEFINED,      (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_UNDEFINED});
    ip_predef(ip, IP_VOID,           (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_VOID});
    ip_predef(ip, IP_GENERIC_POISON, (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_GENERIC_POISON});
}

static bool key_eql(const Map* m, const void* key, u32 existingid) {
    const Ip* ip = containerof(m, Ip, map);
    const IpKey* k = key;
    IpItem ent = listget(ip->items, existingid);
    u32 d = ent.data;
    if (k->tag != ent.tag) return false;

    switch (k->tag) {
        case IP_TAG_NONE: return true;
        case IP_TAG_TYPE_SIMPLE: return k->type_simple == (TypeSimple)d; 
        case IP_TAG_VAL_SIMPLE: return k->val_simple == (ValSimple)d; 
        case IP_TAG_TYPE_FN: {
            if (k->type_fn.returntype != listget(ip->extra, d+0)) return false;
            u32 len = k->type_fn.paramcount;
            if (len != listget(ip->extra, d+1)) return false;
            if (k->type_fn.paramciv != listget(ip->extra, d+2)) return false;
            return memcmp(k->type_fn.params, &listget(ip->extra, d+3), len*sizeof(IpIndex)) == 0;
        } break;
        case IP_TAG_FN_DECL: {
            if (k->fn_decl.nameid != listget(ip->extra, d+0)) return false;
            if (k->fn_decl.node != listget(ip->extra, d+1)) return false;
            if (k->fn_decl.ownerns != listget(ip->extra, d+2)) return false;
            if (k->fn_decl.type != listget(ip->extra, d+3)) return false;
        } break;
    }
    return true;
}

static u32 hash_key(Ip* ip, const IpKey* key) {
    u32 h = hashu32(hashinit(), (u32)key->tag);
    switch (key->tag) {
        case IP_TAG_NONE: {} break;
        case IP_TAG_TYPE_SIMPLE: {
            h = hashu32(h, (u32)key->type_simple); 
        } break;
        case IP_TAG_VAL_SIMPLE: {
            h = hashu32(h, (u32)key->val_simple); 
        } break;
        case IP_TAG_TYPE_FN: {
            h = hashu32(h, key->type_fn.returntype);
            h = hashu32(h, key->type_fn.paramcount);
            h = hashu32(h, key->type_fn.paramciv);
            for (u32 i = 0; i < key->type_fn.paramcount; i++) {
                h = hashu32(h, key->type_fn.params[i]);
            }
        } break;
        case IP_TAG_FN_DECL: {
            h = hashu32(h, key->fn_decl.nameid);
            h = hashu32(h, key->fn_decl.node);
            h = hashu32(h, key->fn_decl.ownerns);
            h = hashu32(h, key->fn_decl.type);
        } break;
    }
    return h;
}

IpIndex ip_intern(Ip* ip, const IpKey* key) {
    u32 hash = hash_key(ip, key);
    u32 found = map_get(&ip->map, hash, key, key_eql);
    if (found != MAP_INVALID_ID) return found;
    
    u32 data = 0;
    switch (key->tag) {
        case IP_TAG_NONE: return IP_NONE;
        case IP_TAG_TYPE_SIMPLE: {
            data = key->type_simple; 
        } break;
        case IP_TAG_VAL_SIMPLE: {
            data = key->val_simple; 
        } break;
        case IP_TAG_TYPE_FN: {
            data = listlen(ip->extra);
            listpush(ip->extra, key->type_fn.returntype);
            listpush(ip->extra, key->type_fn.paramcount);
            listpush(ip->extra, key->type_fn.paramciv);
            for (u32 i = 0; i < key->type_fn.paramcount; i++) {
                listpush(ip->extra, key->type_fn.params[i]); 
            }
        } break;
        case IP_TAG_FN_DECL: {
            data = listlen(ip->extra);
            listpush(ip->extra, key->fn_decl.nameid);
            listpush(ip->extra, key->fn_decl.node);
            listpush(ip->extra, key->fn_decl.ownerns);
            listpush(ip->extra, key->fn_decl.type);
        } break;
    }

    u32 newid = listlen(ip->items);
    listpush(ip->items, (IpItem){ .tag = key->tag, .data = data });
    map_put(&ip->map, hash, newid);
    return newid;
}

IpIndex ip_typeof(Ip* ip, IpIndex ipval) {
    switch (ipval) {
        case IP_NONE:           return IP_NONE;

        case IP_TYPE_BOOL:
        case IP_TYPE_NULL:
        case IP_TYPE_TYPE:
        case IP_TYPE_UNDEFINED:
        case IP_TYPE_VOID:      return IP_TYPE_TYPE;

        case IP_FALSE:
        case IP_TRUE:           return IP_TYPE_BOOL;
        case IP_NULL:           return IP_TYPE_NULL;
        case IP_UNDEFINED:      return IP_TYPE_UNDEFINED;
        case IP_VOID:           return IP_TYPE_VOID;
        case IP_GENERIC_POISON: return IP_GENERIC_POISON;
    }
}

static void ip_tostring_rec(Ip* ip, SemaCtx* s, IpIndex ipval) {
    IpItem item = listget(ip->items, ipval);
    u32 d = item.data;
    switch (item.tag) {
        case IP_TAG_NONE: bufstrxpush(ip->tostr, "<none>"); break;

        case IP_TAG_TYPE_SIMPLE: {
            switch ((TypeSimple)item.data) {
                case TYPESIMPLE_BOOL:          bufstrxpush(ip->tostr, "bool"); break;
                case TYPESIMPLE_NULL:          bufstrxpush(ip->tostr, "@typeof(null)"); break;
                case TYPESIMPLE_TYPE:          bufstrxpush(ip->tostr, "type"); break;
                case TYPESIMPLE_UNDEFINED:     bufstrxpush(ip->tostr, "@typeof(undefined)"); break;
                case TYPESIMPLE_VOID:          bufstrxpush(ip->tostr, "void"); break;
            }
        } break;

        case IP_TAG_VAL_SIMPLE: {
            switch ((ValSimple)item.data) {
                case VALSIMPLE_FALSE:              bufstrxpush(ip->tostr, "false"); break;
                case VALSIMPLE_TRUE:               bufstrxpush(ip->tostr, "true"); break;
                case VALSIMPLE_NULL:               bufstrxpush(ip->tostr, "null"); break;
                case VALSIMPLE_UNDEFINED:          bufstrxpush(ip->tostr, "undefined"); break;
                case VALSIMPLE_VOID:               bufstrxpush(ip->tostr, "{}"); break;
                case VALSIMPLE_GENERIC_POISON:     bufstrxpush(ip->tostr, "<generic poison>"); break;
            }
        } break;

        case IP_TAG_TYPE_FN: {
            bufstrxpush(ip->tostr, "fn(");
            u32 len = listget(ip->extra, d+1);
            for (u32 i = 0; i < len; i++) {
                ip_tostring_rec(ip, s, listget(ip->extra, d+2+i));
                if (i+1 != len) bufstrxpush(ip->tostr, ", ");
            }
            ip_tostring_rec(ip, s, listget(ip->extra, d+0));
            bufstrxpush(ip->tostr, ")");
        } break;

        case IP_TAG_FN_DECL: {
            bufslicexpush(ip->tostr, stri_lookup(&s->compilectx->stri, listget(ip->extra, d+0)));
        } break;
    }
}

char* ip_tostring(Ip* ip, struct SemaCtx* s, IpIndex ipval) {
    bufclear(ip->tostr);
    ip_tostring_rec(ip, s, ipval);
    bufpush(ip->tostr, '\0');
    return ip->tostr;
}

IpIndex ip_type_simple(Ip* ip, TypeSimple kind) {
    return ip_intern(ip, &(IpKey){
        .tag = IP_TAG_TYPE_SIMPLE,
        .type_simple = kind
    });
}

IpIndex ip_type_fn(Ip* ip, IpIndex returntype, u32 paramcount, u32 paramciv, IpIndex* params) {
    return ip_intern(ip, &(IpKey){
        .tag = IP_TAG_TYPE_FN,
        .type_fn = {
            .returntype = returntype,
            .paramcount = paramcount,
            .paramciv = paramciv,
            .params = params
        }
    });
}

IpIndex ip_fn_decl(Ip* ip, u32 nameid, NodeIndex node, NsIndex ownerns, IpIndex type) {
    return ip_intern(ip, &(IpKey){
        .tag = IP_TAG_FN_DECL,
        .fn_decl = {
            .nameid = nameid,
            .node = node,
            .ownerns = ownerns,
            .type = type
        },
    });
}
