#include "ip.h"
#include "sema.h"
#include "compile.h"

const char* iptag_strs[] = {
    #define WRAP(TAG) #TAG,
    #include "iptag.def"
    #undef WRAP
};

static inline u32 hashinit() { return 2166136261u; }
static inline u32 hashu32(u32 h, u32 v) {
    h ^= v;
    return h * 16777619u;
}

static inline u32 type_int_pack_data(bool signd, u32 bits) {
    // TODO: allow u0/i0 too
    assert(bits >= 1 && bits <= 65535);
    return (((u32)(signd != 0)) << 16) | (bits & 0xFFFF);
}

static inline bool type_int_is_signed(u32 packed) {
    return (packed & (1u<<16)) != 0;
}

static inline u32 type_int_get_bits(u32 packed) {
    return (packed & 0xFFFF);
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
    ip_predef(ip, IP_TYPE_CIVINT,    (IpKey){.tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_CIVINT});
    ip_predef(ip, IP_TYPE_GENERIC_POISON, (IpKey){.tag = IP_TAG_TYPE_SIMPLE, .type_simple = TYPESIMPLE_GENERIC_POISON});
    
    ip_predef(ip, IP_FALSE,          (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_FALSE});
    ip_predef(ip, IP_TRUE,           (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_TRUE});
    ip_predef(ip, IP_NULL,           (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_NULL});
    ip_predef(ip, IP_UNDEFINED,      (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_UNDEFINED});
    ip_predef(ip, IP_VOID,           (IpKey){.tag = IP_TAG_VAL_SIMPLE, .val_simple = VALSIMPLE_VOID});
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
        case IP_TAG_TYPE_INT: return k->data == d;
        case IP_TAG_TYPE_FN: {
            if (k->type_fn.returntype != listget(ip->extra, d+0)) return false;
            u32 len = k->type_fn.paramcount;
            if (len != listget(ip->extra, d+1)) return false;
            if (k->type_fn.paramciv != listget(ip->extra, d+2)) return false;
            return memcmp(k->type_fn.params, &listget(ip->extra, d+3), len*sizeof(IpIndex)) == 0;
        } break;
        case IP_TAG_INT_POS: 
        case IP_TAG_INT_NEG: {
            IpIndex type = listget(ip->extra, d+0);
            u32 lo = listget(ip->extra, d+1);
            u32 hi = listget(ip->extra, d+2);
            u64 val = (((u64)hi)<<32) | (u64)lo;
            return k->intval.type == type && k->intval.val == val;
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
        case IP_TAG_TYPE_INT: {
            h = hashu32(h, key->data);
        } break;
        case IP_TAG_TYPE_FN: {
            h = hashu32(h, key->type_fn.returntype);
            h = hashu32(h, key->type_fn.paramcount);
            h = hashu32(h, key->type_fn.paramciv);
            for (u32 i = 0; i < key->type_fn.paramcount; i++) {
                h = hashu32(h, key->type_fn.params[i]);
            }
        } break;
        case IP_TAG_INT_POS:
        case IP_TAG_INT_NEG: {
            h = hashu32(h, key->intval.type);
            h = hashu32(h, key->intval.val & 0xFFFFFFFFu);
            h = hashu32(h, key->intval.val >> 32);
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
        case IP_TAG_TYPE_INT: {
            data = key->data;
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
        case IP_TAG_INT_POS:
        case IP_TAG_INT_NEG: {
            data = listlen(ip->extra);
            listpush(ip->extra, key->intval.type);
            listpush(ip->extra, key->intval.val & 0xFFFFFFFFu);
            listpush(ip->extra, key->intval.val >> 32);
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
    IpItem item = listget(ip->items, ipval);
    u32 d = item.data;
    switch (item.tag) {
        case IP_TAG_NONE:                   return IP_NONE;

        case IP_TAG_TYPE_SIMPLE:            
        case IP_TAG_TYPE_INT: 
        case IP_TAG_TYPE_FN:                return IP_TYPE_TYPE;

        case IP_TAG_VAL_SIMPLE: {
            switch ((ValSimple)d) {
                case VALSIMPLE_FALSE:
                case VALSIMPLE_TRUE:        return IP_TYPE_BOOL;
                case VALSIMPLE_NULL:        return IP_TYPE_NULL;
                case VALSIMPLE_UNDEFINED:   return IP_TYPE_UNDEFINED;
                case VALSIMPLE_VOID:        return IP_TYPE_VOID;
            }
        } break;

        case IP_TAG_INT_POS:
        case IP_TAG_INT_NEG: {
            return listget(ip->extra, d+0);
        } break;

        case IP_TAG_FN_DECL: {
            return listget(ip->extra, d+3);
        } break;
    }
}

static void ip_tostring_rec(Ip* ip, SemaCtx* s, IpIndex ipval) {
    IpItem item = listget(ip->items, ipval);
    u32 d = item.data;
    switch (item.tag) {
        case IP_TAG_NONE: bufstrxpush(ip->tostr, "<none>"); break;

        case IP_TAG_TYPE_SIMPLE: {
            switch ((TypeSimple)d) {
                case TYPESIMPLE_BOOL:       bufstrxpush(ip->tostr, "bool"); break;
                case TYPESIMPLE_NULL:       bufstrxpush(ip->tostr, "@typeof(null)"); break;
                case TYPESIMPLE_TYPE:       bufstrxpush(ip->tostr, "type"); break;
                case TYPESIMPLE_UNDEFINED:  bufstrxpush(ip->tostr, "@typeof(undefined)"); break;
                case TYPESIMPLE_VOID:       bufstrxpush(ip->tostr, "void"); break;
                case TYPESIMPLE_CIVINT:     bufstrxpush(ip->tostr, "civint"); break;
                case TYPESIMPLE_GENERIC_POISON: bufstrxpush(ip->tostr, "<generic poison>"); break;
            }
        } break;

        case IP_TAG_VAL_SIMPLE: {
            switch ((ValSimple)d) {
                case VALSIMPLE_FALSE:       bufstrxpush(ip->tostr, "false"); break;
                case VALSIMPLE_TRUE:        bufstrxpush(ip->tostr, "true"); break;
                case VALSIMPLE_NULL:        bufstrxpush(ip->tostr, "null"); break;
                case VALSIMPLE_UNDEFINED:   bufstrxpush(ip->tostr, "undefined"); break;
                case VALSIMPLE_VOID:        bufstrxpush(ip->tostr, "{}"); break;
            }
        } break;

        case IP_TAG_TYPE_INT: {
            bufpush(ip->tostr, type_int_is_signed(d) ? 'i' : 'u');
            char buf[256];
            if (inttostr(false, type_int_get_bits(d), buf, 256) == 0) assert(0);
            bufstrxpush(ip->tostr, buf);
        } break;

        case IP_TAG_TYPE_FN: {
            IpIndex returntype = listget(ip->extra, d+0);
            u32 paramcount = listget(ip->extra, d+1);
            u32 paramciv = listget(ip->extra, d+2);
            bufstrxpush(ip->tostr, "fn(");
            for (u32 i = 0; i < paramcount; i++) {
                if (((paramciv>>i) & 1) == 1) bufstrxpush(ip->tostr, "civ ");
                ip_tostring_rec(ip, s, listget(ip->extra, d+3+i));
                if (i+1 != paramcount) bufstrxpush(ip->tostr, ", ");
            }
            bufstrxpush(ip->tostr, ") ");
            ip_tostring_rec(ip, s, returntype);
        } break;

        case IP_TAG_INT_POS:
        case IP_TAG_INT_NEG: {
            u32 lo = listget(ip->extra, d+1);
            u32 hi = listget(ip->extra, d+2);
            // TODO: remove limit for bigints
            char buf[256];
            if (inttostr(item.tag == IP_TAG_INT_NEG, (((u64)hi)<<32) | (u64)lo, buf, 256) == 0) assert(0);
            bufstrxpush(ip->tostr, buf);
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

void ip_dump(Ip* ip, SemaCtx* s) {
    for (u32 i = 0; i < listlen(ip->items); i++) {
        IpItem item = listget(ip->items, i);
        u32 d = item.data;
        printf("[%4u] %-12s %30s %10u", i, &iptag_strs[item.tag][7], ip_tostring(ip, s, i), d);
        switch (item.tag) {
            case IP_TAG_TYPE_FN: {
                printf(" ret=%u plen=%u pciv=%u", listget(ip->extra, d+0), listget(ip->extra, d+1), listget(ip->extra, d+2));
            } break;
            case IP_TAG_INT_POS:
            case IP_TAG_INT_NEG: {
                printf(" ty=%u lo=%u hi=%u", listget(ip->extra, d+0), listget(ip->extra, d+1), listget(ip->extra, d+2));
            } break;
            case IP_TAG_FN_DECL: {
                printf(" ns=%u ty=%u", listget(ip->extra, d+2), listget(ip->extra, d+3));
            } break;
        }
        printf("\n");
    }
    for (u32 i = 0; i < listlen(ip->extra); i++) {
        printf("[%4u] %15u\n", i, listget(ip->extra, i));
    }
}

IpIndex ip_type_simple(Ip* ip, TypeSimple tag) {
    return ip_intern(ip, &(IpKey){
        .tag = IP_TAG_TYPE_SIMPLE,
        .type_simple = tag
    });
}

IpIndex ip_type_int(Ip* ip, bool signd, u32 bits) {
    return ip_intern(ip, &(IpKey){
        .tag = IP_TAG_TYPE_INT,
        .data = type_int_pack_data(signd, bits)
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

IpIndex ip_int(Ip* ip, IpIndex type, bool neg, u64 val) {
    return ip_intern(ip, &(IpKey){
        .tag = (neg && val != 0) ? IP_TAG_INT_NEG : IP_TAG_INT_POS,
        .intval = {
            .type = type,
            .val = val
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
        }
    });
}
