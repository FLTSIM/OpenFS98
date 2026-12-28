/* Retail's unwind funclets as cleanup frames (world_unwind.h). */
#ifndef FS98MFC_CLEANUPS_H
#define FS98MFC_CLEANUPS_H

#ifdef FS98_RETAIL_ABI
#include "../../world/world_unwind.h"
#endif

#ifdef FS98_RETAIL_ABI
__declspec(dllimport) void __cdecl fs98_msvcrt_terminate(void);    /* ?terminate@@YAXXZ, by the .def of the build */

/* 5f45a41d, 5f45a447, and __CxxFrameHandler over a funclet: a second C++ exception during a clean-up ends the program */
static __attribute__((unused)) EXCEPTION_DISPOSITION __cdecl terminate_filter(EXCEPTION_RECORD *record, void *frame, CONTEXT *context, void *dispatcher)
{
    (void)frame; (void)context; (void)dispatcher;
    if (record->ExceptionCode == 0xe06d7363 && !(record->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)))
        fs98_msvcrt_terminate();
    return ExceptionContinueSearch;
}
/* a frame around the clean-up's calls; world_unwind_leave() takes it off */
static __attribute__((always_inline)) inline void terminate_enter(struct fs98_world_unwind *frame)
{
    world_unwind_enter(frame, NULL);
    frame->handler = terminate_filter;
}
#endif

/* A destructor's cleanups, run while an exception passes: `state` counts what is left, as retail's. */
#ifdef FS98_RETAIL_ABI
struct cleanups { struct fs98_world_unwind unwind; fs98_addr self; int state; };
#define CLEANUPS(frame, function, object, first)                                            \
    struct cleanups frame = {.self = (object), .state = (first)};                           \
    world_unwind_enter(&frame.unwind, function)
#define STATE(frame, value) ((frame).state = (value))
#define LEAVE(frame) world_unwind_leave(&(frame).unwind)
#else
#define CLEANUPS(frame, function, object, first) ((void)0)
#define STATE(frame, value) ((void)0)
#define LEAVE(frame) ((void)0)
#endif

#endif
