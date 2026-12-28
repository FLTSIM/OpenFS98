/* CCmdTarget: construction, the message-map search and the call by signature, and the slot bodies of its vtable (Story 2.4b,
 * docs/modules/mfc42.md); addresses are those of cd/mfc42.dll. The maps, class records and vtables are the CD copy's. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "fs98mfc_layout.h"
#include "mfc_crt.h"
#include "mfc_memory.h"
#include "mfc_object.h"
#include "mfc_private.h"
#include "mfc_state.h"
#include "mfc_tls.h"
#include "mfc_cmdtarget.h"
#include "mfc_cleanups.h"

#define FIELD(address, type, field) M32((address) + offsetof(struct fs98mfc_##type, field))
#define VIRTUAL(object, slot, fn) fs98_call(M32(M32(object) + (slot)), fn)

__declspec(dllimport) void __cdecl fs98_msvcrt_terminate(void);    /* ?terminate@@YAXXZ, by the .def of the build */
extern __declspec(dllimport) char fs98_mfc42cd_567[];     /* CWnd::CWnd (2.5a's), thiscall: taken as an address */

typedef void __attribute__((thiscall)) delete_fn(fs98_addr self, uint32_t flags);
typedef void __attribute__((thiscall)) self_fn(fs98_addr self);
typedef fs98_addr __attribute__((thiscall)) getter_fn(fs98_addr self);
typedef fs98_addr base_map_fn(void);
typedef uint32_t __stdcall release_fn(fs98_addr self);
typedef uint32_t __attribute__((thiscall)) creator_fn(fs98_addr self, fs98_addr target, uint32_t id, fs98_addr extra, fs98_addr info);
/* the handlers, by the arguments their signature passes */
typedef uint32_t __attribute__((thiscall)) handler0_fn(fs98_addr self);
typedef uint32_t __attribute__((thiscall)) handler1_fn(fs98_addr self, uint32_t a);
typedef uint32_t __attribute__((thiscall)) handler2_fn(fs98_addr self, uint32_t a, uint32_t b);
typedef uint32_t __attribute__((thiscall)) handler3_fn(fs98_addr self, uint32_t a, uint32_t b, uint32_t c);

#ifdef FS98_RETAIL_ABI
static void clean_to_object(struct fs98_world_unwind *frame)
{
    M32(((struct cleanups *)frame)->self) = FS98MFC_CD(object_vtable);
}
#endif

/* 5f401441, 5f490924 */
__attribute__((noinline)) fs98_addr fs98mfc_290_cmd_target(fs98_addr self)
{
    fs98_addr state;

    M32(self) = FS98MFC_CD(cmd_target_vtable);
    {
        CLEANUPS(frame, clean_to_object, self, 0);
        state = fs98mfc_1168_module_state();
        LEAVE(frame);
    }
    FIELD(self, cmd_target, module_state) = state;
    FIELD(self, cmd_target, references) = 1;
    M32(self + 8) = 0;
    M32(self + 0xc) = 0;
    FIELD(self, cmd_target, dispatch) = 0;
    M32(self + 0x14) = 1;
    M32(self + 0x18) = 0;
    return self;
}

/* 5f4013c5, 5f490936 */
__attribute__((noinline)) void fs98mfc_614_cmd_target_destroy(fs98_addr self)
{
    fs98_addr dispatch = self + offsetof(struct fs98mfc_cmd_target, dispatch);

    M32(self) = FS98MFC_CD(cmd_target_vtable);
    {
        CLEANUPS(frame, clean_to_object, self, 0);
        if (M32(dispatch))
            VIRTUAL(dispatch, 0x1c, self_fn)(dispatch);
        LEAVE(frame);
    }
    FIELD(self, cmd_target, module_state) = 0;
    M32(self) = FS98MFC_CD(object_vtable);
}

#ifdef FS98_RETAIL_ABI
/* 5f45a41d, 5f45a447: a C++ exception out of one of the remaining destructors ends the program */
static EXCEPTION_DISPOSITION __cdecl terminate_filter(EXCEPTION_RECORD *record, void *frame, CONTEXT *context, void *dispatcher)
{
    (void)frame; (void)context; (void)dispatcher;
    if (record->ExceptionCode == 0xe06d7363 && !(record->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)))
        fs98_msvcrt_terminate();
    return ExceptionContinueSearch;
}

static __attribute__((noinline)) void destroy_targets(fs98_addr self, int32_t count)     /* 5f45a3dd */
{
    struct fs98_world_unwind frame;

    world_unwind_enter(&frame, NULL);
    frame.handler = terminate_filter;
    while (--count >= 0)
        fs98mfc_614_cmd_target_destroy(self + (uint32_t)count * sizeof(struct fs98mfc_cmd_target));
    world_unwind_leave(&frame);
}

static void clean_targets(struct fs98_world_unwind *frame)      /* the CRT's vector iterator goes on with the rest */
{
    struct cleanups *cleanups = (struct cleanups *)frame;

    destroy_targets(cleanups->self, cleanups->state);
}
#endif

/* 5f48dc31: bit 1 is an array with its count before it, bit 0 frees */
__attribute__((noinline)) fs98_addr fs98mfc_delete_cmd_target(fs98_addr self, uint32_t flags)
{
    if (flags & 2) {
        int32_t i = (int32_t)M32(self - 4);

        {
            CLEANUPS(frame, clean_targets, self, i);
            while (--i >= 0) {
                STATE(frame, i);
                fs98mfc_614_cmd_target_destroy(self + (uint32_t)i * sizeof(struct fs98mfc_cmd_target));
            }
            LEAVE(frame);
        }
        fs98mfc_825_delete(self - 4);
    } else {
        fs98mfc_614_cmd_target_destroy(self);
        if (flags & 1)
            fs98mfc_825_delete(self);
    }
    return self;
}

#ifdef FS98_RETAIL_ABI
static void clean_block(struct fs98_world_unwind *frame)
{
    fs98mfc_827_operator_delete(((struct cleanups *)frame)->self);
}
#endif

/* 5f402f6e, 5f48fa37: `new CWnd` */
__attribute__((noinline)) fs98_addr fs98mfc_2237_new_wnd(void)
{
    fs98_addr block = fs98mfc_823_new(sizeof(struct fs98mfc_wnd)), wnd;

    {
        CLEANUPS(frame, clean_block, block, 0);
        wnd = block ? fs98_call(fs98_handle(fs98_mfc42cd_567), getter_fn)(block) : 0;
        LEAVE(frame);
    }
    return wnd;
}

/* 5f40278f: the first entry of the map's list for this message and code whose range holds the id */
fs98_addr fs98mfc_1145_find_entry(fs98_addr entries, uint32_t message, uint32_t code, uint32_t id)
{
    for (; FIELD(entries, message_entry, signature); entries += sizeof(struct fs98mfc_message_entry))
        if (message == FIELD(entries, message_entry, message) && code == FIELD(entries, message_entry, code)
            && id >= FIELD(entries, message_entry, id) && id <= FIELD(entries, message_entry, last_id))
            return entries;
    return 0;
}

/* 5f4037f3, 5f41af71-5f41aff7: with `info`, the handler is only named. An unknown signature does nothing. */
uint32_t fs98mfc_4037f3_dispatch(fs98_addr target, uint32_t id, uint32_t code, fs98_addr handler, fs98_addr extra, uint32_t signature, fs98_addr info)
{
    uint32_t done;

    (void)code;
    if (info) {
        M32(info) = target;
        M32(info + 4) = handler;
        return 1;
    }
    switch (signature) {
    case 0x02:
        return fs98_call(handler, handler1_fn)(target, id);
    case 0x0c:
        fs98_call(handler, handler0_fn)(target);
        return 1;
    case 0x0d:
        fs98_call(handler, handler1_fn)(target, id);
        return 1;
    case 0x23:
        return fs98_call(handler, handler0_fn)(target);
    case 0x26:
    case 0x27:
    case 0x28:
    case 0x29: {        /* extra+0 is read first, then extra+4 (5f403853, 5f41afa3, 5f41afb6, 5f41afcc) */
        uint32_t first = M32(extra), second = M32(extra + 4);

        done = signature < 0x28 ? fs98_call(handler, handler2_fn)(target, second, first)
                                : fs98_call(handler, handler3_fn)(target, id, second, first);
        return signature & 1 ? done : 1;
    }
    case 0x2c:          /* an update-UI handler: did it ask for the routing to go on? */
    case 0x2d:
        if (signature == 0x2c)
            fs98_call(handler, handler1_fn)(target, extra);
        else
            fs98_call(handler, handler2_fn)(target, extra, id);
        done = !M32(extra + 0x1c);
        M32(extra + 0x1c) = 0;
        return done;
    case 0x2e:
        fs98_call(handler, handler1_fn)(target, extra);
        return 1;
    case 0x2f:
        return fs98_call(handler, handler1_fn)(target, extra);
    default:
        return 0;
    }
}

/* 5f41aef1-5f41af6c, code -3: the interface maps give the offset of the control container for this id and interface */
static uint32_t find_interface(fs98_addr self, uint32_t id, fs98_addr extra)
{
    fs98_addr iid = M32(extra + 0x30), map, entry;
    uint32_t found = 0;

    for (map = VIRTUAL(self, 0x34, getter_fn)(self); map && !found; map = fs98_call(M32(map), base_map_fn)())
        for (entry = M32(map + 4); M32(entry + 4) && M32(entry + 8) && !found; entry += 0xc) {
            fs98_addr other = M32(entry);

            if (id == M32(entry + 4) && (!iid ? !other : other && !memcmp(fs98_ptr(iid), fs98_ptr(other), 0x10))) {
                found = 1;
                M32(extra + 4) = M32(entry + 8);
            }
        }
    return found;
}

/* 5f40376f, 5f41aed0: `code` is the notification with its message above it (none: WM_COMMAND), or -1, -2, -3 */
uint32_t fs98mfc_4424_on_cmd_msg(fs98_addr self, uint32_t id, uint32_t code, fs98_addr extra, fs98_addr info)
{
    uint32_t message = 0;
    fs98_addr map, entry;

    if (code == 0xfffffffeu) {
        fs98_addr creator = M32(fs98mfc_1168_module_state() + 0x1054);

        return VIRTUAL(creator, 4, creator_fn)(creator, self, id, extra, info);
    }
    if (code == 0xfffffffdu)
        return find_interface(self, id, extra);
    if (code != 0xffffffffu) {
        message = code >> 16;
        code &= 0xffff;
    }
    if (!message)
        message = WM_COMMAND;
    for (map = VIRTUAL(self, 0x30, getter_fn)(self); map; map = fs98_call(FIELD(map, message_map, base_map), base_map_fn)()) {
        entry = fs98mfc_1145_find_entry(FIELD(map, message_map, entries), message, code, id);
        if (entry)
            return fs98mfc_4037f3_dispatch(self, id, code, FIELD(entry, message_entry, handler), extra,
                                           FIELD(entry, message_entry, signature), info);
    }
    return 0;
}

/* 5f474195: a type library cache loses a reference; the last releases its two interfaces */
void fs98mfc_6309_release_cache(fs98_addr self)
{
    fs98_addr interface;

    if (kernel_decrement((volatile int32_t *)fs98_ptr(self + 0x20)))
        return;
    if ((interface = M32(self + 0x1c)) != 0) {
        VIRTUAL(interface, 8, release_fn)(interface);
        M32(self + 0x1c) = 0;
    }
    if ((interface = M32(self + 8)) != 0) {
        VIRTUAL(interface, 8, release_fn)(interface);
        M32(self + 8) = 0;
    }
}

/* 5f46188a: the vtable is read once */
void fs98mfc_4622_on_final_release(fs98_addr self)
{
    fs98_addr vtable, cache;

    fs98mfc_1196_lock(0xd);
    vtable = M32(self);
    cache = fs98_call(M32(vtable + 0x28), getter_fn)(self);
    if (cache)
        fs98mfc_6309_release_cache(cache);
    fs98mfc_1569_unlock(0xd);
    if (self)
        fs98_call(M32(vtable + 4), delete_fn)(self, 1);
}

fs98_addr fs98mfc_2976_connection_map(void) { return FS98MFC_CD(connection_map); }     /* 5f4618d2 */
fs98_addr fs98mfc_2985_command_map(void) { return FS98MFC_CD(command_map); }           /* 5f4618bf */
fs98_addr fs98mfc_3081_dispatch_map(void) { return FS98MFC_CD(dispatch_map); }         /* 5f46187b */
fs98_addr fs98mfc_3136_event_sink_map(void) { return FS98MFC_CD(event_sink_map); }     /* 5f461884 */
fs98_addr fs98mfc_3262_interface_map(void) { return FS98MFC_CD(interface_map); }       /* 5f40d11f */
fs98_addr fs98mfc_3353_empty_map(void) { return FS98MFC_CD(empty_map); }              /* 5f403cfa */
fs98_addr fs98mfc_3609_dll_library_class(void) { return FS98MFC_CD(dll_library_class); }   /* 5f4784bd */
fs98_addr fs98mfc_cmd_target_class(void) { return FS98MFC_CD(cmd_target_class); }      /* 5f4754fc */
fs98_addr fs98mfc_base_class(void) { return FS98MFC_CD(object_class); }                /* 5f40bdde */
uint32_t fs98mfc_zero(void) { return 0; }
uint32_t fs98mfc_one(void) { return 1; }
uint32_t fs98mfc_3830_get_type_lib(void) { return 0x80029c4au; }                       /* TYPE_E_CANTLOADLIBRARY */
