#ifndef MSG_H
#define MSG_H

#include "srcfile.h"

typedef struct {
    usize line;
    usize col;
} SrcLoc;

typedef struct {
    SrcLoc srcloc;
    bool exists;
} OptionalSrcLoc;

typedef enum {
    MSG_ERROR,
    MSG_WARNING,
    MSG_NOTE,
} MsgKind;

typedef struct {
    const char* msg;
    Span span;
    Srcfile* src;
} SubMsgFat;

typedef struct {
    const char* msg;
} SubMsgThin;

typedef struct {
    MsgKind kind;
    const char* msg;
    Srcfile* src;
    Span span;
    SubMsgFat* addl_fat;
    SubMsgThin* addl_thin;
} Msg;

void msg_init(bool colors);
Msg _msg_with_span(MsgKind kind, const char* msg, Span span, Srcfile* src);
Msg msg_with_no_span(MsgKind kind, const char* msg);
void _msg_addl_fat(Msg* m, const char* msg, Span span, Srcfile* src);
void msg_addl_thin(Msg* m, const char* msg);
SrcLoc compute_srcloc_from_span(Span span, Srcfile* src);
struct CompileCtx;
void _msg_emit_no_register(Msg* msg, struct CompileCtx* compile_ctx);
// This function is not to be used directly. The module in which it is called
// will define a helper function named `msg_emit` (without the underscore)
// and that makes sure that the necessary flags are set for the module
// to know what occured.
// For example: the `lex` module will define a function named `msg_emit` and
// it's job is to set the `error` flag inside the `LexCtx` if an error has
// occured.
// Exception: `main.c` and some others use this directly because they do not
// have the flags stored in their ctx.
// Also registers the message in the given `CompileCtx`.
void _msg_emit(Msg* msg, struct CompileCtx* compile_ctx);

#endif
