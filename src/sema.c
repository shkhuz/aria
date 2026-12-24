#include "sema.h"
#include "srcfile.h"
#include "msg.h"
#include "token.h"
#include "node.h"
#include "compile.h"

SemaCtx semactx_new(
    struct Srcfile* src,
    struct CompileCtx* compilectx
) {
    SemaCtx s = (SemaCtx){};
    s.src = src;
    s.compilectx = compilectx;
    return s;
}

void sema(SemaCtx* s) {
    
}
