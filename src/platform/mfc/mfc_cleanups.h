/* Retail's unwind funclets as cleanup frames (world_unwind.h). */
#ifndef FS98MFC_CLEANUPS_H
#define FS98MFC_CLEANUPS_H

#ifdef FS98_RETAIL_ABI
#include "../../world/world_unwind.h"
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
