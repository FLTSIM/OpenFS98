/* The CD's thread-local storage and its locks (Story 2.4a, docs/modules/mfc42.md). */
#ifndef FS98MFC_TLS_H
#define FS98MFC_TLS_H

#include <stdint.h>
#include "fs98/abi.h"

typedef fs98_addr mfc_factory_fn(void);

uint32_t fs98mfc_1118_init_locks(void);
void __stdcall fs98mfc_1196_lock(uint32_t number);
void __stdcall fs98mfc_1569_unlock(uint32_t number);
void fs98mfc_1265_throw_memory(void) __attribute__((noreturn));
fs98_addr fs98mfc_824_alloc_zeroed(uint32_t size);
void fs98mfc_826_local_delete(fs98_addr block);
fs98_addr fs98mfc_546_slot_data(fs98_addr self);
uint32_t fs98mfc_1599_alloc_slot(fs98_addr self);
void fs98mfc_6184_set_value(fs98_addr self, int32_t slot, fs98_addr value);
void fs98mfc_1000_add_head(fs98_addr list, fs98_addr item);
void fs98mfc_2854_free_slot_values(fs98_addr self, int32_t slot);
void fs98mfc_805_holder_destroy(fs98_addr self);
/* #3030: this thread's object of the slot in `holder`, made by `factory` on first use */
fs98_addr fs98mfc_3030_thread_local(fs98_addr holder, mfc_factory_fn *factory);
/* #3028: the object in `cell`, made by `factory` under lock 0x10 on first use */
fs98_addr __attribute__((thiscall)) fs98mfc_3028_process_local(fs98_addr cell, mfc_factory_fn *factory);

#endif
