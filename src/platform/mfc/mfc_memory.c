/* The CD's allocator and two leaf functions (Story 2.3a, docs/modules/mfc42.md). Addresses are those of cd/mfc42.dll. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "mfc_crt.h"
#include "mfc_memory.h"
#include <stddef.h>
#include "fs98mfc_layout.h"
#include "mfc_state.h"

typedef int new_handler_fn(uint32_t size);   /* cdecl */
#define NEW_HANDLER_UNREAD 0xffffffffu          /* the constant at 5f498204 */

/* 5f401303, 5f41a46e. We raise nothing ourselves: the CD's handler throws. */
fs98_addr fs98mfc_823_new(uint32_t size)
{
    uint32_t handler = NEW_HANDLER_UNREAD;

    for (;;) {
        fs98_addr block = fs98_handle(malloc(size));

        if (block)
            return block;
        if (handler == NEW_HANDLER_UNREAD) {
            fs98_addr state = fs98mfc_1169_module_thread_state();
            handler = M32(state + offsetof(struct fs98mfc_module_thread_state, new_handler));
        }
        if (!handler || !fs98_call(handler, new_handler_fn)(size))
            return 0;
    }
}

void fs98mfc_825_delete(fs98_addr block)        /* 5f40132c */
{
    free(fs98_ptr(block));
}

int fs98mfc_1187_is_valid_address(fs98_addr address, uint32_t size, int writable)     /* 5f45a571 */
{
    return address && !IsBadReadPtr(fs98_ptr(address), size) && (!writable || !IsBadWritePtr(fs98_ptr(address), size));
}

void fs98mfc_4317_normalize_rect(fs98_addr self)        /* 5f470715: left, top, right, bottom */
{
    int32_t low = (int32_t)M32(self), high = (int32_t)M32(self + 8);

    if (low > high) {
        M32(self) = high;
        M32(self + 8) = low;
    }
    low = (int32_t)M32(self + 4);
    high = (int32_t)M32(self + 12);
    if (low > high) {
        M32(self + 4) = high;
        M32(self + 12) = low;
    }
}
