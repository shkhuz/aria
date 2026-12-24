#ifndef SEMA_H
#define SEMA_H

#include "types.h"
#include "core.h"

struct CompileCtx;
struct Srcfile;
struct Token;

typedef struct {
    struct Srcfile* src;
    struct CompileCtx* compilectx;
    bool error;
} SemaCtx;

SemaCtx semactx_new(
    struct Srcfile* src,
    struct CompileCtx* compilectx
);
void sema(SemaCtx* s);

#endif
