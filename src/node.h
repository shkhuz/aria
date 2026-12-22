#ifndef NODE_H 
#define NODE_H

#include "types.h"
#include "core.h"
#include "srcfile.h"

typedef enum {
    IFBR_IF,
    IFBR_ELSEIF,
    IFBR_ELSE,
} IfBrKind;

typedef enum {
    #define WRAP(KIND) KIND,
    #define EXTRA(...)
    #include "nodekind.def"
    #undef WRAP
    #undef EXTRA
} NodeKind;

#define WRAP(KIND)
#define EXTRA(...) enum { __VA_ARGS__ };
#include "nodekind.def"
#undef WRAP
#undef EXTRA

extern const char* nodekind_strs[];

struct Node {
    NodeKind kind;
    Span span;
    int lhs, rhs;
};

#endif
