#include "ip.h"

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

    // Reserve 0 for IP_NONE
    listpush(ip->items, (IpItem){0});

    ip_predef(ip, IP_TYPE_BOOL, (IpKey){.tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_BOOL});
    ip_predef(ip, IP_TYPE_VOID, (IpKey){.tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_VOID});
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
