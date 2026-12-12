/* Typed edges shared by ABI-off DEMO, CONTROLS and the I/O providers. */
#ifndef FS98_DEMO_H
#define FS98_DEMO_H

#include "fs98/abi.h"

#if !defined(FS98_RETAIL_ABI)
/* DEMO Linkage +0x04 returns 1 on success and 0 on an invalid binding. */
typedef uint32_t demo_init_entry(void);

typedef uint32_t controls_dispatch_scalar(uint32_t id, uint32_t value);
typedef uint32_t controls_dispatch_continuation(uint32_t id, uint32_t value);
typedef void demo_record_pilot_event(uint32_t which, uint32_t value, fs98_addr caller_global);

#define FS98_CONTROLS_CONTINUATION_EXPORT "OpenFS98ControlsContinuationV1"

/* HOST and UTIL supply these results at the typed probe boundary until
 * their retail register contracts can be migrated. */
typedef struct {
    uint32_t status;
    uint32_t count_continuation;
    uint32_t data_continuation;
} demo_io_result;

typedef demo_io_result demo_host_io(uint32_t file, fs98_addr buffer, uint32_t size, fs98_addr count);
typedef demo_io_result demo_util_alert(uint32_t count, uint32_t tag, fs98_addr text,
                                     uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e);
#endif

#endif
