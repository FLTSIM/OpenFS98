/* The CD's module, thread and module-thread states, their constructors, factories and destructors, and the collections they hold
 * (Story 2.4a, docs/modules/mfc42.md); addresses are those of cd/mfc42.dll. The states are the CD copy's: every vtable, class record
 * and code address stored is its own, and only the factories passed to #3030 and #3028 are ours. The destructors with cleanups keep
 * them; the factories' cleanups free the block when a constructor throws, which none can. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "mfc_crt.h"
#include "mfc_memory.h"
#include "mfc_private.h"
#include "mfc_state.h"
#include "mfc_tls.h"
#ifdef FS98_RETAIL_ABI
#include "../../world/world_unwind.h"
#endif

#define OFFSET(type, field) offsetof(struct fs98mfc_##type, field)
#define FIELD(address, type, field) M32((address) + OFFSET(type, field))
#define MAP_SIZE 0x1cu                  /* a CMapPtrToPtr and a CPtrList alike: vtable, ..., count at +0xc, blocks, block size */
#define COUNT(collection) M32((collection) + 0xc)
#define BLOCKS(collection) M32((collection) + 0x14)

typedef void __attribute__((thiscall)) delete_fn(fs98_addr self, uint32_t flags);
typedef int __attribute__((thiscall)) destroy_window_fn(fs98_addr self);

/* virtual calls: `slot` is the byte offset in the vtable */
#define VIRTUAL(object, slot, fn) fs98_call(M32(M32(object) + (slot)), fn)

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

/* --- the collections --- */
fs98_addr fs98mfc_394_map(fs98_addr self, uint32_t block_size)     /* 5f40170a */
{
    M32(self + 4) = 0;
    M32(self + 0xc) = 0;
    M32(self + 0x10) = 0;
    M32(self + 0x14) = 0;
    M32(self) = FS98MFC_CD(map_vtable);
    M32(self + 8) = 0x11;                       /* the hash table's size */
    M32(self + 0x18) = block_size;
    return self;
}

fs98_addr fs98mfc_501_list(fs98_addr self, uint32_t block_size)    /* 5f401731 */
{
    M32(self + 0xc) = 0;
    M32(self + 0x10) = 0;
    M32(self + 8) = 0;
    M32(self + 4) = 0;
    M32(self + 0x14) = 0;
    M32(self) = FS98MFC_CD(ptrlist_vtable);
    M32(self + 0x18) = block_size;
    return self;
}

void fs98mfc_2841_free_chain(fs98_addr block)        /* 5f401429: CPlex::FreeDataChain */
{
    while (block) {
        fs98_addr next = M32(block);

        fs98mfc_825_delete(block);
        block = next;
    }
}

void fs98mfc_5590_map_remove_all(fs98_addr self)     /* 5f409347 */
{
    if (M32(self + 4)) {
        fs98mfc_825_delete(M32(self + 4));
        M32(self + 4) = 0;
    }
    M32(self + 0xc) = 0;
    M32(self + 0x10) = 0;
    fs98mfc_2841_free_chain(BLOCKS(self));
    BLOCKS(self) = 0;
}

/* 5f409374: GetNextAssoc. A position of -1 is the first; a node is {next, key, value}. */
void fs98mfc_3435_map_next(fs98_addr self, fs98_addr position, fs98_addr key, fs98_addr value)
{
    fs98_addr node = M32(position), next = 0;
    uint32_t size = M32(self + 8), table = M32(self + 4), bucket;

    if (node == 0xffffffffu) {
        node = 0;
        for (bucket = 0; bucket < size && !(node = M32(table + bucket * 4)); bucket++)
            ;
    }
    next = M32(node);
    if (!next) {
        for (bucket = (M32(node + 4) >> 4) % size + 1; bucket < size && !(next = M32(table + bucket * 4)); bucket++)
            ;
    }
    M32(position) = next;
    M32(key) = M32(node + 4);
    M32(value) = M32(node + 8);
}

void fs98mfc_5600_list_remove_all(fs98_addr self)    /* 5f410c0f */
{
    COUNT(self) = 0;
    M32(self + 0x10) = 0;
    M32(self + 8) = 0;
    M32(self + 4) = 0;
    fs98mfc_2841_free_chain(BLOCKS(self));
    BLOCKS(self) = 0;
}

void fs98mfc_2851_list_free_node(fs98_addr self, fs98_addr node)     /* 5f410d92 */
{
    M32(node) = M32(self + 0x10);
    COUNT(self)--;
    M32(self + 0x10) = node;
    if (!COUNT(self))
        fs98mfc_5600_list_remove_all(self);
}

fs98_addr fs98mfc_5621_list_remove_head(fs98_addr self)      /* 5f416204, 5f420475: a node is {next, previous, data} */
{
    fs98_addr node = M32(self + 4), next = M32(node), data = M32(node + 8);

    M32(self + 4) = next;
    if (next)
        M32(next + 4) = 0;
    else
        M32(self + 8) = 0;
    fs98mfc_2851_list_free_node(self, node);
    return data;
}

void fs98mfc_773_list_destroy(fs98_addr self)        /* 5f410c2f */
{
    M32(self) = FS98MFC_CD(ptrlist_vtable);
    fs98mfc_5600_list_remove_all(self);
    M32(self) = FS98MFC_CD(object_vtable);
}

void fs98mfc_696_map_destroy(fs98_addr self)         /* 5f413ab0 */
{
    M32(self) = FS98MFC_CD(map_vtable);
    fs98mfc_5590_map_remove_all(self);
    M32(self) = FS98MFC_CD(object_vtable);
}

/* 5f4092e2: a handle map's temporary objects lose their handle (two of them with +0x40 at 2) and are deleted */
void fs98mfc_2420_delete_temporaries(fs98_addr self)
{
    fs98_addr map = self + MAP_SIZE;
    uint32_t position = COUNT(map) ? 0xffffffffu : 0, key, value;

    while (position) {
        uint32_t handle;

        fs98mfc_3435_map_next(map, fs98_handle(&position), fs98_handle(&key), fs98_handle(&value));
        handle = value + M32(self + 0x3c);
        M32(handle) = 0;
        if (M32(self + 0x40) == 2)
            M32(handle + 4) = 0;
        if (value)
            VIRTUAL(value, 4, delete_fn)(value, 1);
    }
    fs98mfc_5590_map_remove_all(map);
}

#ifdef FS98_RETAIL_ABI
static void clean_handle_map(struct fs98_world_unwind *frame)
{
    struct cleanups *cleanups = (struct cleanups *)frame;

    if (cleanups->state >= 1)
        fs98mfc_696_map_destroy(cleanups->self + MAP_SIZE);
    fs98mfc_696_map_destroy(cleanups->self);
}
#endif

__attribute__((noinline)) void fs98mfc_413ae3_handle_map_destroy(fs98_addr self)        /* 5f413ae3 */
{
    CLEANUPS(frame, clean_handle_map, self, 1);
    fs98mfc_2420_delete_temporaries(self);
    STATE(frame, 0);
    fs98mfc_696_map_destroy(self + MAP_SIZE);
    LEAVE(frame);
    fs98mfc_696_map_destroy(self);
}

/* --- the states --- */
fs98_addr fs98mfc_262_thread_state(fs98_addr self)      /* 5f4095c2 */
{
    M32(self + 0xd4) = 0xffffffffu;
    M32(self + 0x104) = 0xffffffffu;
    M32(self) = FS98MFC_CD(thread_state_vtable);
    return self;
}

fs98_addr fs98mfc_2202_create_thread_state(void)        /* 5f409571 */
{
    fs98_addr self = fs98mfc_824_alloc_zeroed(sizeof(struct fs98mfc_thread_state));

    return self ? fs98mfc_262_thread_state(self) : 0;
}

fs98_addr fs98mfc_271_module_thread_state(fs98_addr self)       /* 5f4097bf */
{
    M32(self) = FS98MFC_CD(notrack_vtable);
    M32(self + 8) = 0;
    M32(self + 0xc) = 0;
    fs98mfc_394_map(self + OFFSET(module_thread_state, window_map), 10);
    fs98mfc_394_map(self + OFFSET(module_thread_state, menu_map), 10);
    fs98mfc_501_list(self + OFFSET(module_thread_state, tooltip_list), 10);
    M32(self) = FS98MFC_CD(module_thread_state_vtable);
    M32(self + 0xc) = 0x58;
    FIELD(self, module_thread_state, new_handler) = FS98MFC_CD(new_handler);
    return self;
}

fs98_addr fs98mfc_2204_create_module_thread_state(void)     /* 5f40978b */
{
    fs98_addr self = fs98mfc_824_alloc_zeroed(sizeof(struct fs98mfc_module_thread_state));

    return self ? fs98mfc_271_module_thread_state(self) : 0;
}

fs98_addr fs98mfc_270_base_module_state(fs98_addr self, uint32_t is_dll, fs98_addr window_procedure, uint32_t version, uint32_t late)  /* 5f40aa0f */
{
    fs98_addr values = self + 0x1064;

    M32(self + 0x20) = 0;
    M32(self + 0x24) = 0;
    M32(self + 0x2c) = 0;
    M32(self + 0x30) = 0;
    M32(self + 0x1048) = 0;
    M32(self + 0x104c) = 0;
    M32(self + 0x1058) = 0;
    M32(self + 0x105c) = 0;
    M32(self + 0x1068) = 0xffffffffu;
    M32(values + 8) = 0;
    M32(values + 0x1c) = 0;
    M32(values + 0x20) = 0;
    M32(self) = FS98MFC_CD(base_module_state_vtable);
    M32(self + 0x30) = 0x20;
    M32(self + 0x24) = 0x14;
    M8(self + OFFSET(module_state, is_dll)) = is_dll;
    M16(self + 0x18) = 0;
    FIELD(self, module_state, window_procedure) = window_procedure;
    FIELD(self, module_state, version) = version;
    M8(self + OFFSET(module_state, resources_late)) = late;
    M32(self + 0x38) = 1;
    M32(self + 0x105c) = 0x18;
    M32(self + 0x104c) = 0x3c;
    return self;
}

fs98_addr fs98mfc_269_module_state(fs98_addr self, uint32_t is_dll, fs98_addr window_procedure, uint32_t version)      /* 5f40b7cc */
{
    fs98_addr values = self + 0x1064;

    M32(self + 0x20) = 0;
    M32(self + 0x24) = 0;
    M32(self + 0x2c) = 0;
    M32(self + 0x30) = 0;
    M32(self + 0x1048) = 0;
    M32(self + 0x104c) = 0;
    M32(self + 0x1058) = 0;
    M32(self + 0x105c) = 0;
    M32(self + 0x1068) = 0xffffffffu;
    M32(values + 8) = 0;
    M32(values + 0x1c) = 0;
    M32(values + 0x20) = 0;
    M32(self) = FS98MFC_CD(base_module_state_vtable);
    if (self)
        fs98mfc_270_base_module_state(self, is_dll, window_procedure, version, 0);
    return self;
}

fs98_addr fs98mfc_2188_create_module_state(void)        /* 5f40b780 */
{
    fs98_addr self = fs98mfc_824_alloc_zeroed(sizeof(struct fs98mfc_module_state));

    if (self) {
        fs98mfc_269_module_state(self, 1, FS98MFC_CD(window_procedure), 0x421);
        M32(self) = FS98MFC_CD(module_state_vtable);
    }
    return self;
}

#ifdef FS98_RETAIL_ABI
static void clean_thread_state(struct fs98_world_unwind *frame)
{
    M32(((struct cleanups *)frame)->self) = FS98MFC_CD(notrack_vtable);
}
#endif

/* 5f41393f, 5f41f46c, 5f41f487. The CD's #595 calls free itself, not #825. */
__attribute__((noinline)) void fs98mfc_595_thread_state_destroy(fs98_addr self)
{
    fs98_addr tooltip;

    M32(self) = FS98MFC_CD(thread_state_vtable);
    {
        CLEANUPS(frame, clean_thread_state, self, 0);
        tooltip = FIELD(self, thread_state, tooltip);
        if (tooltip) {
            VIRTUAL(tooltip, 0x60, destroy_window_fn)(tooltip);
            tooltip = FIELD(self, thread_state, tooltip);
            if (tooltip)
                VIRTUAL(tooltip, 4, delete_fn)(tooltip, 1);
        }
        if (FIELD(self, thread_state, message_hook))
            UnhookWindowsHookEx(fs98_ptr(FIELD(self, thread_state, message_hook)));
        if (FIELD(self, thread_state, cbt_hook))
            UnhookWindowsHookEx(fs98_ptr(FIELD(self, thread_state, cbt_hook)));
        if (FIELD(self, thread_state, help_path))
            free(fs98_ptr(FIELD(self, thread_state, help_path)));
        LEAVE(frame);
    }
    M32(self) = FS98MFC_CD(notrack_vtable);
}

#ifdef FS98_RETAIL_ABI
static void clean_module_state(struct fs98_world_unwind *frame)
{
    struct cleanups *cleanups = (struct cleanups *)frame;

    if (cleanups->state >= 1)
        fs98mfc_805_holder_destroy(cleanups->self + OFFSET(module_state, thread_state_slot));
    M32(cleanups->self) = FS98MFC_CD(notrack_vtable);
}
#endif

/* 5f414100, 5f41f5c7-5f41f62d */
__attribute__((noinline)) void fs98mfc_600_module_state_destroy(fs98_addr self)
{
    fs98_addr object, map;

    M32(self) = FS98MFC_CD(base_module_state_vtable);
    {
        CLEANUPS(frame, clean_module_state, self, 1);
        object = FIELD(self, module_state, occupancy);
        if (object)
            VIRTUAL(object, 0, delete_fn)(object, 1);
        map = FIELD(self, module_state, thread_values);
        if (map) {
            uint32_t position = COUNT(map) ? 0xffffffffu : 0, key, value;

            while (position) {
                fs98mfc_3435_map_next(map, fs98_handle(&position), fs98_handle(&key), fs98_handle(&value));
                if (value != self + 0x1064)
                    fs98mfc_825_delete(value);
            }
            map = FIELD(self, module_state, thread_values);
            if (map)
                VIRTUAL(map, 4, delete_fn)(map, 1);
        }
        STATE(frame, 0);
        fs98mfc_805_holder_destroy(self + OFFSET(module_state, thread_state_slot));
        LEAVE(frame);
    }
    M32(self) = FS98MFC_CD(notrack_vtable);
}

#ifdef FS98_RETAIL_ABI
static void clean_module_thread_state(struct fs98_world_unwind *frame)
{
    struct cleanups *cleanups = (struct cleanups *)frame;
    fs98_addr self = cleanups->self;

    if (cleanups->state >= 3)
        fs98mfc_773_list_destroy(self + OFFSET(module_thread_state, tooltip_list));
    if (cleanups->state >= 2)
        fs98mfc_696_map_destroy(self + OFFSET(module_thread_state, menu_map));
    if (cleanups->state >= 1)
        fs98mfc_696_map_destroy(self + OFFSET(module_thread_state, window_map));
    M32(self) = FS98MFC_CD(notrack_vtable);
}
#endif

/* 5f4139de, 5f41f48f, 5f41f4a2 */
__attribute__((noinline)) void fs98mfc_601_module_thread_state_destroy(fs98_addr self)
{
    fs98_addr list = self + OFFSET(module_thread_state, tooltip_list);
    uint32_t i;

    M32(self) = FS98MFC_CD(module_thread_state_vtable);
    {
        CLEANUPS(frame, clean_module_thread_state, self, 3);
        for (i = 0; i < 5; i++) {
            fs98_addr map = M32(self + OFFSET(module_thread_state, handle_maps) + i * 4);

            if (map) {
                fs98mfc_413ae3_handle_map_destroy(map);
                fs98mfc_825_delete(map);
            }
        }
        while (COUNT(list))
            fs98mfc_825_delete(fs98mfc_5621_list_remove_head(list));
        STATE(frame, 2);
        fs98mfc_773_list_destroy(list);
        STATE(frame, 1);
        fs98mfc_696_map_destroy(self + OFFSET(module_thread_state, menu_map));
        STATE(frame, 0);
        fs98mfc_696_map_destroy(self + OFFSET(module_thread_state, window_map));
        LEAVE(frame);
    }
    M32(self) = FS98MFC_CD(notrack_vtable);
}

void fs98mfc_413b9c_no_track_destroy(fs98_addr self)     /* 5f413b9c, #712 */
{
    M32(self) = FS98MFC_CD(notrack_vtable);
}

/* --- deleting destructors: bit 0 of `flags` frees, bit 1 is an array with its count before it --- */
#define DELETING(name, destroy)                                 \
    fs98_addr name(fs98_addr self, uint32_t flags)              \
    {                                                           \
        destroy(self);                                          \
        if (flags & 1)                                          \
            fs98mfc_826_local_delete(self);                     \
        return self;                                            \
    }
DELETING(fs98mfc_delete_thread_data, fs98mfc_413b9c_no_track_destroy)
DELETING(fs98mfc_delete_no_track, fs98mfc_413b9c_no_track_destroy)
DELETING(fs98mfc_delete_thread_state, fs98mfc_595_thread_state_destroy)
DELETING(fs98mfc_delete_module_thread_state, fs98mfc_601_module_thread_state_destroy)
DELETING(fs98mfc_delete_module_state, fs98mfc_600_module_state_destroy)
DELETING(fs98mfc_delete_base_module_state, fs98mfc_600_module_state_destroy)

static fs98_addr delete_collection(fs98_addr self, uint32_t flags, void (*destroy)(fs98_addr))
{
    if (flags & 2) {
        uint32_t i = M32(self - 4);

        while ((int32_t)--i >= 0)
            destroy(self + i * MAP_SIZE);
        fs98mfc_825_delete(self - 4);
    } else {
        destroy(self);
        if (flags & 1)
            fs98mfc_825_delete(self);
    }
    return self;
}

fs98_addr fs98mfc_delete_list(fs98_addr self, uint32_t flags)        /* 5f417349, 5f420ab4 */
{
    return delete_collection(self, flags, fs98mfc_773_list_destroy);
}

fs98_addr fs98mfc_delete_map(fs98_addr self, uint32_t flags)         /* 5f48decb */
{
    return delete_collection(self, flags, fs98mfc_696_map_destroy);
}

fs98_addr fs98mfc_3643_map_class(void)       /* 5f47402a */
{
    return FS98MFC_CD(map_class);
}

fs98_addr fs98mfc_3702_list_class(void)      /* 5f473fc3 */
{
    return FS98MFC_CD(ptrlist_class);
}

int fs98mfc_1201_new_handler(uint32_t size)     /* 5f45efea */
{
    (void)size;
    fs98mfc_1265_throw_memory();
}

/* --- the states' accessors --- */
fs98_addr fs98mfc_1176_thread_state(void)        /* 5f4014dc */
{
    return fs98mfc_3030_thread_local(FS98MFC_CD(thread_state_slot), fs98mfc_2202_create_thread_state);
}

/* 5f401083 */
fs98_addr fs98mfc_1168_module_state(void)
{
    fs98_addr state = FIELD(fs98mfc_1176_thread_state(), thread_state, module_state);

    return state ? state : fs98mfc_3028_process_local(FS98MFC_CD(module_state_slot), fs98mfc_2188_create_module_state);
}

fs98_addr fs98mfc_1169_module_thread_state(void)     /* 5f4010fd */
{
    return fs98mfc_3030_thread_local(fs98mfc_1168_module_state() + OFFSET(module_state, thread_state_slot),
                                     fs98mfc_2204_create_module_thread_state);
}

fs98_addr fs98mfc_1243_set_module_state(fs98_addr state)     /* 5f401253 */
{
    fs98_addr thread = fs98mfc_1176_thread_state(), old = FIELD(thread, thread_state, module_state);

    FIELD(thread, thread_state, module_state) = state;
    return old;
}

void fs98mfc_599_restore_module_state(fs98_addr kept)        /* 5f401338: `kept` holds what #1243 returned */
{
    fs98_addr thread = fs98mfc_1176_thread_state();

    FIELD(thread, thread_state, module_state) = M32(kept);
}

fs98_addr fs98mfc_1244_set_new_handler(fs98_addr handler)        /* 5f4015fd */
{
    fs98_addr state = fs98mfc_1169_module_thread_state(), old = FIELD(state, module_thread_state, new_handler);

    FIELD(state, module_thread_state, new_handler) = handler;
    return old;
}
