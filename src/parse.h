#ifndef PARSE_H
#define PARSE_H

#include "types.h"
#include "core.h"

struct CompileCtx;
struct Srcfile;
struct Token;

typedef struct {
    struct Srcfile* src;
    usize current;
    struct CompileCtx* compilectx;
    bool error;
    jmp_buf* error_handler_pos;
    // LIFO scratchpad for nextra.
    // Used to temporarily store child indices 
    // until the end of parsing of a node.
    DefineList(sextra, Index);

    // dbg/pretty-printer state
    // Holds "is last in parent block" info per depth
    // of node. eg. top level -> struct -> function -> for loop
    // is depth 4. It assigns a state to print "| " or "  " 
    // if the parent node is last or not in it's list.
    // Note: islastnode[0] is not used--at depth=0 the top-level
    // decls don't print a connector ("| ") so we skip it and leave
    // an empty bool instead of doing islastnode[depth-1] everytime.
    bool islastnode[256];
} ParseCtx;

ParseCtx parsectx_new(
    struct Srcfile* src,
    struct CompileCtx* compile_ctx,
    jmp_buf* error_handler_pos
);
void parse(ParseCtx* p);

#endif
