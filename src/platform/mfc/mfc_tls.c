/* Thread-local and process-local storage as the CD's mfc42.dll has it (Story 2.4a, docs/modules/mfc42.md); addresses are its own.
 * All storage and every lock is the CD copy's (mfc_private.h): we keep none. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "mfc_crt.h"
#include "mfc_private.h"
#include "mfc_tls.h"

#define LOCK_COUNT_BYTES 24u                    /* sizeof(CRITICAL_SECTION) */
#define FIELD(address, type, field) M32((address) + offsetof(struct fs98mfc_##type, field))
#define SLOTS(data) FIELD(data, slot_data, slots)
#define SLOT_DATA M32(FS98MFC_CD(slot_data_pointer))

typedef void __attribute__((thiscall)) delete_fn(fs98_addr self, uint32_t flags);

static CRITICAL_SECTION *section(uint32_t address)
{
    return fs98_ptr(address);
}

/* 5f45a505: the CD's own exception object, which World's catch knows */
void fs98mfc_1265_throw_memory(void)
{
    uint32_t object = FS98MFC_CD(memory_object);

    _CxxThrowException(&object, fs98_ptr(FS98MFC_CD(memory_throw_info)));
}

/* 5f40a6c7, 5f41c55e: the lock array has no locks on Win32s */
uint32_t fs98mfc_1118_init_locks(void)
{
    if (!M32(FS98MFC_CD(locks_started))) {
        uint32_t version;

        M32(FS98MFC_CD(locks_started)) = 1;
        version = GetVersion();
        M32(FS98MFC_CD(no_locks)) = (uint8_t)version < 4 && version & 0x80000000u;
        if (!M32(FS98MFC_CD(no_locks)))
            InitializeCriticalSection(section(FS98MFC_CD(lock_guard)));
    }
    return M32(FS98MFC_CD(locks_started));
}

/* 5f401271, 5f41a464 */
void __stdcall fs98mfc_1196_lock(uint32_t number)
{
    uint32_t ready;

    if (!M32(FS98MFC_CD(locks_started)))
        fs98mfc_1118_init_locks();
    if (M32(FS98MFC_CD(no_locks)))
        return;
    ready = FS98MFC_CD(lock_ready) + number * 4;
    if (!M32(ready)) {
        EnterCriticalSection(section(FS98MFC_CD(lock_guard)));
        if (!M32(ready)) {
            InitializeCriticalSection(section(FS98MFC_CD(lock_sections) + number * LOCK_COUNT_BYTES));
            M32(ready)++;
        }
        LeaveCriticalSection(section(FS98MFC_CD(lock_guard)));
    }
    EnterCriticalSection(section(FS98MFC_CD(lock_sections) + number * LOCK_COUNT_BYTES));
}

void __stdcall fs98mfc_1569_unlock(uint32_t number)          /* 5f4012e2 */
{
    if (!M32(FS98MFC_CD(no_locks)))
        LeaveCriticalSection(section(FS98MFC_CD(lock_sections) + number * LOCK_COUNT_BYTES));
}

fs98_addr fs98mfc_824_alloc_zeroed(uint32_t size)     /* 5f4095a5 */
{
    fs98_addr block = fs98_handle(LocalAlloc(LPTR, size));

    if (!block)
        fs98mfc_1265_throw_memory();
    return block;
}

void fs98mfc_826_local_delete(fs98_addr block)        /* 5f4139af */
{
    if (block)
        LocalFree(fs98_ptr(block));
}

fs98_addr fs98mfc_546_slot_data(fs98_addr self)       /* 5f40a70a */
{
    uint32_t index;

    FIELD(self, slot_data, threads) = 0;
    FIELD(self, slot_data, next_offset) = 0;
    FIELD(self, slot_data, next_offset) = offsetof(struct fs98mfc_thread_data, next);
    FIELD(self, slot_data, slots_allocated) = 0;
    FIELD(self, slot_data, slot_rover) = 1;
    FIELD(self, slot_data, slot_count) = 0;
    FIELD(self, slot_data, slots) = 0;
    index = TlsAlloc();
    FIELD(self, slot_data, tls_index) = index;
    if (index == TLS_OUT_OF_INDEXES)
        fs98mfc_1265_throw_memory();
    InitializeCriticalSection(section(self + offsetof(struct fs98mfc_slot_data, section)));
    return self;
}

/* 5f40a74b, 5f41c57e-5f41c5db. Slot 0 is never given out. */
uint32_t fs98mfc_1599_alloc_slot(fs98_addr self)
{
    CRITICAL_SECTION *lock = section(self + offsetof(struct fs98mfc_slot_data, section));
    int32_t allocated, slot;

    EnterCriticalSection(lock);
    allocated = FIELD(self, slot_data, slots_allocated);
    slot = FIELD(self, slot_data, slot_rover);
    if (slot >= allocated || M8(SLOTS(self) + slot * 8) & 1) {
        for (slot = 1; slot < allocated && M8(SLOTS(self) + slot * 8) & 1; slot++)
            ;
        if (slot >= allocated) {
            fs98_addr old = SLOTS(self), slots;
            HGLOBAL handle;

            allocated += 0x20;
            if (!old) {
                handle = GlobalAlloc(GMEM_MOVEABLE | GMEM_SHARE, (uint32_t)allocated * 8);
            } else {
                HGLOBAL previous = GlobalHandle(fs98_ptr(old));

                GlobalUnlock(previous);
                handle = GlobalReAlloc(previous, (uint32_t)allocated * 8, GMEM_MOVEABLE | GMEM_SHARE);
            }
            if (!handle) {
                GlobalLock(GlobalHandle(fs98_ptr(SLOTS(self))));
                LeaveCriticalSection(lock);
                fs98mfc_1265_throw_memory();
            }
            slots = fs98_handle(GlobalLock(handle));
            memset(fs98_ptr(slots + FIELD(self, slot_data, slots_allocated) * 8), 0,
                   ((uint32_t)allocated - FIELD(self, slot_data, slots_allocated)) * 8);
            FIELD(self, slot_data, slots_allocated) = allocated;
            SLOTS(self) = slots;
        }
    }
    if (slot >= (int32_t)FIELD(self, slot_data, slot_count))
        FIELD(self, slot_data, slot_count) = slot + 1;
    M32(SLOTS(self) + slot * 8) |= 1;
    FIELD(self, slot_data, slot_rover) = slot + 1;
    LeaveCriticalSection(lock);
    return slot;
}

void fs98mfc_1000_add_head(fs98_addr list, fs98_addr item)     /* 5f4096a2: a CSimpleList is the head, then the offset of next */
{
    M32(item + M32(list + 4)) = M32(list);
    M32(list) = item;
}

/* 5f4095d9. A thread's record grows to the table's highest slot, and only for a value that is not null or when it is new.
 * RETAIL BUG (kept): MFC-3: with a record already there, a null value for a slot at or past its count is written past the array. */
void fs98mfc_6184_set_value(fs98_addr self, int32_t slot, fs98_addr value)
{
    fs98_addr data = fs98_handle(TlsGetValue(FIELD(self, slot_data, tls_index)));

    if (!data || (slot >= (int32_t)FIELD(data, thread_data, count) && value)) {
        fs98_addr values;

        if (!data) {
            data = fs98mfc_824_alloc_zeroed(sizeof(struct fs98mfc_thread_data));
            if (data)
                FIELD(data, thread_data, object.vtable) = FS98MFC_CD(thread_data_vtable);
            FIELD(data, thread_data, count) = 0;
            FIELD(data, thread_data, values) = 0;
            fs98mfc_1000_add_head(self + offsetof(struct fs98mfc_slot_data, threads), data);
        }
        values = FIELD(data, thread_data, values);
        if (!values)
            values = fs98_handle(LocalAlloc(LMEM_FIXED, FIELD(self, slot_data, slot_count) << 2));
        else
            values = fs98_handle(LocalReAlloc(fs98_ptr(values), FIELD(self, slot_data, slot_count) << 2, LMEM_MOVEABLE));
        FIELD(data, thread_data, values) = values;
        if (!values)
            fs98mfc_1265_throw_memory();
        memset(fs98_ptr(values + FIELD(data, thread_data, count) * 4), 0,
               (FIELD(self, slot_data, slot_count) - FIELD(data, thread_data, count)) << 2);
        FIELD(data, thread_data, count) = FIELD(self, slot_data, slot_count);
        TlsSetValue(FIELD(self, slot_data, tls_index), fs98_ptr(data));
    }
    M32(FIELD(data, thread_data, values) + slot * 4) = value;
}

/* 5f414160: every thread's value of the slot is deleted, and the slot is free again */
void fs98mfc_2854_free_slot_values(fs98_addr self, int32_t slot)
{
    CRITICAL_SECTION *lock = section(self + offsetof(struct fs98mfc_slot_data, section));
    fs98_addr data;

    EnterCriticalSection(lock);
    for (data = FIELD(self, slot_data, threads); data; data = FIELD(data, thread_data, next)) {
        fs98_addr value;

        if (slot >= (int32_t)FIELD(data, thread_data, count))
            continue;
        value = M32(FIELD(data, thread_data, values) + slot * 4);
        if (value)
            fs98_call(M32(M32(value)), delete_fn)(value, 1);
        M32(FIELD(data, thread_data, values) + slot * 4) = 0;
    }
    M32(SLOTS(self) + slot * 8) &= ~1u;
    LeaveCriticalSection(lock);
}

void fs98mfc_805_holder_destroy(fs98_addr self)     /* 5f413faf: a CThreadLocalObject */
{
    if (M32(self) && SLOT_DATA)
        fs98mfc_2854_free_slot_values(SLOT_DATA, M32(self));
    M32(self) = 0;
}

/* 5f401000, 5f41a438. No lock: the slot is taken on the first call, the object made by this thread's first. */
fs98_addr fs98mfc_3030_thread_local(fs98_addr holder, mfc_factory_fn *factory)
{
    fs98_addr data, value = 0;
    int32_t slot;

    if (!M32(holder)) {
        data = SLOT_DATA;
        if (!data) {
            data = fs98mfc_546_slot_data(FS98MFC_CD(slot_data));
            SLOT_DATA = data;
        }
        M32(holder) = fs98mfc_1599_alloc_slot(data);
    }
    slot = M32(holder);
    data = fs98_handle(TlsGetValue(FIELD(SLOT_DATA, slot_data, tls_index)));
    if (data && slot < (int32_t)FIELD(data, thread_data, count))
        value = M32(FIELD(data, thread_data, values) + slot * 4);
    if (!value) {
        value = factory();
        fs98mfc_6184_set_value(SLOT_DATA, M32(holder), value);
    }
    return value;
}

#ifdef FS98_RETAIL_ABI
/* 5f4010ab, 5f41a43f, 5f41a455. The one typed catch: only a CException unlocks, anything else leaves lock 0x10 held. The whole frame
 * is retail's, in asm, so that no other layout can be chosen: __CxxFrameHandler reads the state at ebp-4, the saved esp at ebp-0x10
 * and the catch block runs on this ebp. The type descriptor matches by its name. */
__asm__(
    ".globl _fs98mfc_3028_process_local\n"
    ".section .text\n"
    "_fs98mfc_3028_process_local:\n"
    "    pushl %ebp\n    movl %esp, %ebp\n    pushl $-1\n    pushl $2f\n    movl %fs:0, %eax\n    pushl %eax\n    movl %esp, %fs:0\n"
    "    subl $12, %esp\n    pushl %ebx\n    pushl %esi\n    pushl %edi\n    movl %ecx, %esi\n    movl %esp, -0x10(%ebp)\n    movl %esi, -0x14(%ebp)\n"
    "    cmpl $0, (%esi)\n    je 3f\n"
    "1:  movl (%esi), %eax\n    movl -0xc(%ebp), %ecx\n    popl %edi\n    popl %esi\n    movl %ecx, %fs:0\n    popl %ebx\n    leave\n    ret $4\n"
    "3:  pushl $0x10\n    call _fs98mfc_1196_lock@4\n    andl $0, -4(%ebp)\n"
    "    cmpl $0, (%esi)\n    jne 4f\n    call *8(%ebp)\n    movl %eax, (%esi)\n"
    "4:  orl $-1, -4(%ebp)\n    pushl $0x10\n    call _fs98mfc_1569_unlock@4\n    jmp 1b\n"
    /* the catch block: unlock, throw on */
    "5:  pushl $0x10\n    call _fs98mfc_1569_unlock@4\n    pushl $0\n    pushl $0\n    call __CxxThrowException@8\n"
    "    movl $6f, %eax\n    ret\n"
    "6:  movl -0x14(%ebp), %esi\n    jmp 4b\n"
    "2:  movl $7f, %eax\n    jmp ___CxxFrameHandler\n"
    ".section .rdata,\"dr\"\n    .balign 4\n"
    "7:  .long 0x19930520, 2, 8f, 1, 9f, 0, 0\n"                   /* FuncInfo: two unwind entries, one try */
    "8:  .long -1, 0, -1, 0\n"
    "9:  .long 0, 0, 1, 1, 10f\n"
    "10: .long 0, 11f, -24, 5b\n"
    "11: .long 0, 0\n    .asciz \".PAVCException@@\"\n"
    ".text\n");
#else
/* a build without SEH has no catch */
fs98_addr __attribute__((thiscall)) fs98mfc_3028_process_local(fs98_addr cell, mfc_factory_fn *factory)
{
    if (!M32(cell)) {
        fs98mfc_1196_lock(0x10);
        if (!M32(cell))
            M32(cell) = factory();
        fs98mfc_1569_unlock(0x10);
    }
    return M32(cell);
}
#endif
