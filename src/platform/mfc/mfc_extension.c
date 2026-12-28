/* Extension DLLs (their chain in the module state), AfxMessageBox, and what goes with a module when it is unloaded: its libraries,
 * its thread values and the message cache (Story 2.4b, docs/modules/mfc42.md); addresses are those of cd/mfc42.dll. All of it is
 * the CD copy's storage. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "fs98mfc_layout.h"
#include "mfc_crt.h"
#include "mfc_memory.h"
#include "mfc_private.h"
#include "mfc_state.h"
#include "mfc_tls.h"
#include "mfc_cmdtarget.h"
#include "mfc_extension.h"
#include "mfc_cleanups.h"

#define FIELD(address, type, field) M32((address) + offsetof(struct fs98mfc_##type, field))
#define STATE_AT(state, field) ((state) + offsetof(struct fs98mfc_module_state, field))
#define SLOT_DATA M32(FS98MFC_CD(slot_data_pointer))
#define SECTION(data) ((CRITICAL_SECTION *)fs98_ptr((data) + offsetof(struct fs98mfc_slot_data, section)))

typedef void __attribute__((thiscall)) delete_fn(fs98_addr self, uint32_t flags);
typedef int __attribute__((thiscall)) message_box_fn(fs98_addr self, fs98_addr text, uint32_t type, uint32_t help);

#define VIRTUAL(object, slot, fn) fs98_call(M32(M32(object) + (slot)), fn)

/* 5f40ab6f: AFX_CLASSINIT adds a class record to the module's list; the object is not touched */
fs98_addr fs98mfc_266_class_init(fs98_addr self, fs98_addr record)
{
    fs98_addr state = fs98mfc_1168_module_state();

    fs98mfc_1196_lock(0);
    fs98mfc_1000_add_head(STATE_AT(state, classes), record);
    fs98mfc_1569_unlock(0);
    return self;
}

#ifdef FS98_RETAIL_ABI
static void clean_library(struct fs98_world_unwind *frame)
{
    fs98mfc_614_cmd_target_destroy(((struct cleanups *)frame)->self);
}
#endif

/* 5f40b6f6, 5f496b3f */
__attribute__((noinline)) fs98_addr fs98mfc_342_dll_library(fs98_addr self, fs98_addr extension, uint32_t is_system)
{
    fs98mfc_290_cmd_target(self);
    FIELD(self, dyn_link_library, first_class) = 0;
    M32(self + 0x2c) = 0;
    FIELD(self, dyn_link_library, first_factory) = 0;
    M32(self + 0x34) = 0;
    M32(self) = FS98MFC_CD(dll_library_vtable);
    M32(self + 0x34) = 0x20;
    M32(self + 0x2c) = 0x14;
    FIELD(self, dyn_link_library, module) = FIELD(extension, extension_module, module);
    FIELD(self, dyn_link_library, resources) = FIELD(extension, extension_module, resources);
    FIELD(self, dyn_link_library, first_class) = FIELD(extension, extension_module, first_class);
    FIELD(self, dyn_link_library, first_factory) = FIELD(extension, extension_module, first_factory);
    {
        CLEANUPS(frame, clean_library, self, 0);
        FIELD(self, dyn_link_library, is_system) = is_system;
        fs98mfc_1196_lock(0);
        fs98mfc_1000_add_head(STATE_AT(FIELD(self, cmd_target, module_state), libraries), self);
        fs98mfc_1569_unlock(0);
        LEAVE(frame);
    }
    return self;
}

/* 5f40b462, 5f41c636. An extension DLL's DllMain parks the class and factory lists; one set up before only takes its slots. */
int fs98mfc_1182_init_extension(fs98_addr extension, fs98_addr module)
{
    fs98_addr state;

    if (FIELD(extension, extension_module, initialized)) {
        fs98mfc_1183_own_slots(module);
        return 1;
    }
    FIELD(extension, extension_module, initialized) = 1;
    FIELD(extension, extension_module, module) = module;
    FIELD(extension, extension_module, resources) = module;
    state = fs98mfc_1168_module_state();
    FIELD(extension, extension_module, first_class) = M32(STATE_AT(state, classes));
    M32(STATE_AT(state, classes)) = M32(STATE_AT(state, saved_classes));
    FIELD(extension, extension_module, first_factory) = M32(STATE_AT(state, factories));
    M32(STATE_AT(state, factories)) = M32(STATE_AT(state, saved_factories));
    return 1;
}

int fs98mfc_1200_message_box(fs98_addr text, uint32_t type, uint32_t help)      /* 5f416cdf */
{
    fs98_addr app = M32(STATE_AT(fs98mfc_1168_module_state(), app));

    return VIRTUAL(app, FS98MFC_WIN_APP_DO_MESSAGE_BOX, message_box_fn)(app, text, type, help);
}

/* 5f413ed5, 5f41f597-5f41f5be: `all` deletes every library of the chain, else this module's. The block stays marked set up. */
void fs98mfc_1253_term_extension(fs98_addr extension, uint32_t all)
{
    fs98_addr state, library, next;

    if (!FIELD(extension, extension_module, initialized))
        return;
    state = fs98mfc_1168_module_state();
    fs98mfc_1196_lock(0);
    for (library = M32(STATE_AT(state, libraries)); library; library = next) {
        next = FIELD(library, dyn_link_library, next);
        if (all || FIELD(library, dyn_link_library, module) == FIELD(extension, extension_module, module))
            VIRTUAL(library, 4, delete_fn)(library, 1);
    }
    fs98mfc_1569_unlock(0);
    fs98mfc_1254_delete_module_values(FIELD(extension, extension_module, module), 1);
    fs98mfc_1235_clear_message_cache();
}

/* 5f413e85, 5f496b51 */
__attribute__((noinline)) void fs98mfc_655_dll_library_destroy(fs98_addr self)
{
    M32(self) = FS98MFC_CD(dll_library_vtable);
    {
        CLEANUPS(frame, clean_library, self, 0);
        fs98mfc_1196_lock(0);
        fs98mfc_5589_list_remove(STATE_AT(FIELD(self, cmd_target, module_state), libraries), self);
        fs98mfc_1569_unlock(0);
        LEAVE(frame);
    }
    fs98mfc_614_cmd_target_destroy(self);
}

fs98_addr fs98mfc_delete_dll_library(fs98_addr self, uint32_t flags)     /* 5f413e69 */
{
    fs98mfc_655_dll_library_destroy(self);
    if (flags & 1)
        fs98mfc_825_delete(self);
    return self;
}

/* 5f410c62, 5f41e282: a CSimpleList is the head, then the offset of next */
int fs98mfc_5589_list_remove(fs98_addr list, fs98_addr item)
{
    fs98_addr node = M32(list);
    uint32_t next;

    if (!node)
        return 0;
    if (node == item) {
        M32(list) = M32(item + M32(list + 4));
        return 1;
    }
    next = M32(list + 4);
    while (M32(node + next) != item) {
        node = M32(node + next);
        if (!node)
            return 0;
    }
    M32(node + M32(list + 4)) = M32(item + M32(list + 4));
    return 1;
}

/* 5f41389a: a record's values of `module` (0: of every module) are deleted; a record with nothing left of another is freed. The
 * last TlsSetValue clears the calling thread's, whichever thread the record was. RETAIL BUG (kept): MFC-4 */
void fs98mfc_2427_delete_record_values(fs98_addr self, fs98_addr record, fs98_addr module)
{
    int empty = 1;
    int32_t i = 1;

    if ((int32_t)FIELD(record, thread_data, count) > 1)
        do {
            if (!module || M32(FIELD(self, slot_data, slots) + (uint32_t)i * 8 + 4) == module) {
                fs98_addr value = M32(FIELD(record, thread_data, values) + (uint32_t)i * 4);

                if (value)
                    VIRTUAL(value, 0, delete_fn)(value, 1);
                M32(FIELD(record, thread_data, values) + (uint32_t)i * 4) = 0;
            } else if (M32(FIELD(record, thread_data, values) + (uint32_t)i * 4))
                empty = 0;
        } while (++i < (int32_t)FIELD(record, thread_data, count));
    if (!empty)
        return;
    fs98mfc_5589_list_remove(self + offsetof(struct fs98mfc_slot_data, threads), record);
    LocalFree(fs98_ptr(FIELD(record, thread_data, values)));
    if (record)
        VIRTUAL(record, 0, delete_fn)(record, 1);
    TlsSetValue(FIELD(self, slot_data, tls_index), NULL);
}

/* 5f413841: every thread's record, or the calling thread's */
void fs98mfc_2428_delete_values(fs98_addr self, fs98_addr module, uint32_t all)
{
    CRITICAL_SECTION *lock = SECTION(self);
    fs98_addr record, next;

    EnterCriticalSection(lock);
    if (all) {
        for (record = FIELD(self, slot_data, threads); record; record = next) {
            next = FIELD(record, thread_data, next);
            fs98mfc_2427_delete_record_values(self, record, module);
        }
    } else {
        record = fs98_handle(TlsGetValue(FIELD(self, slot_data, tls_index)));
        if (record)
            fs98mfc_2427_delete_record_values(self, record, module);
    }
    LeaveCriticalSection(lock);
}

void fs98mfc_1254_delete_module_values(fs98_addr module, uint32_t all)      /* 5f413f17 */
{
    if (SLOT_DATA)
        fs98mfc_2428_delete_values(SLOT_DATA, module, all);
}

void fs98mfc_1235_clear_message_cache(void)     /* 5f413f31 */
{
    memset(fs98_ptr(FS98MFC_CD(message_cache)), 0, 0x1800);
}

void fs98mfc_1183_own_slots(fs98_addr module)       /* 5f47420b */
{
    if (SLOT_DATA)
        fs98mfc_1637_assign_module(SLOT_DATA, module);
}

/* 5f4741ca: the slots in use that no module owns get this one */
void fs98mfc_1637_assign_module(fs98_addr self, fs98_addr module)
{
    CRITICAL_SECTION *lock = SECTION(self);
    int32_t i;

    EnterCriticalSection(lock);
    for (i = 1; i < (int32_t)FIELD(self, slot_data, slot_count); i++) {
        fs98_addr entry = FIELD(self, slot_data, slots) + (uint32_t)i * 8;

        if (!M32(entry + 4) && M8(entry) & 1)
            M32(entry + 4) = module;
    }
    LeaveCriticalSection(lock);
}
