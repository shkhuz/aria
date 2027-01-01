#ifndef NODE_H 
#define NODE_H

#include "types.h"
#include "core.h"
#include "srcfile.h"

typedef enum {
    IFBR_IF,
    IFBR_ELSEIF,
    IFBR_ELSE,
} IfBrTag;

typedef enum {
    #define WRAP(TAG) TAG,
    #define EXTRA(...)
    #include "nodetag.def"
    #undef WRAP
    #undef EXTRA
} NodeTag;

#define WRAP(TAG)
#define EXTRA(...) enum { __VA_ARGS__ };
#include "nodetag.def"
#undef WRAP
#undef EXTRA

extern const char* nodetag_strs[];

struct Node {
    NodeTag tag;
    Span span;
    u32 lhs, rhs;
};

#endif
