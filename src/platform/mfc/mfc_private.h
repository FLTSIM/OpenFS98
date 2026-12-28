/* What the CD's copy has that no ordinal of the 240 gives (Story 2.2 Ask First 3): offsets from its loaded base, valid only for the
 * one file whose sha256 mfc_private.c checks at load. Each row names the slice that removes it; tools/check_mfc42.py fails the build
 * when a FUNCTION row's slice is done. */
#ifndef FS98MFC_PRIVATE_H
#define FS98MFC_PRIVATE_H

#include <stdint.h>
#include "fs98/abi.h"
#include "fs98mfc_layout.h"

#define FS98MFC_PRIVATE_TABLE(X) \
    X(STORAGE, empty_data, 0xc86c0, "2.8b")     /* holds the address of the empty string's header */ \
    X(STORAGE, empty_string, 0xc86c4, "2.8b")   /* the empty CString */ \
    X(STORAGE, empty_text, 0xcbe90, "2.8b")     /* the empty C text */ \
    X(STORAGE, object_vtable, 0x980c4, "2.8a")  /* the vtables and class records that the code of 2.3b writes and returns */ \
    X(STORAGE, object_class, 0x98000, "2.8a") \
    X(STORAGE, exception_vtable, 0x980a4, "2.8a") \
    X(STORAGE, exception_class, 0x98020, "2.8a") \
    X(STORAGE, obarray_vtable, 0x985f4, "2.8a") \
    X(STORAGE, obarray_class, 0xc8440, "2.8a") \
    X(STORAGE, uintarray_vtable, 0x9865c, "2.8a") \
    X(STORAGE, uintarray_class, 0x98630, "2.8a") \
    X(STORAGE, memory_object, 0xcbd38, "2.8b")   /* the memory exception #1265 throws */ \
    X(STORAGE, thread_state_slot, 0xcbe98, "2.8b")   /* the slot numbers of the two states (Story 2.4a) */ \
    X(STORAGE, module_state_slot, 0xcbe9c, "2.8b") \
    X(STORAGE, slot_data_pointer, 0xcbea0, "2.8b")   /* the slot data, once constructed at slot_data */ \
    X(STORAGE, slot_data, 0xcbea8, "2.8b") \
    X(STORAGE, locks_started, 0xcda40, "2.8b") \
    X(STORAGE, lock_sections, 0xcda48, "2.8b")   /* 17 critical sections */ \
    X(STORAGE, no_locks, 0xcdbe0, "2.8b")   /* set on Win32s alone */ \
    X(STORAGE, lock_guard, 0xcdbe8, "2.8b") \
    X(STORAGE, lock_ready, 0xcdc00, "2.8b") \
    X(STORAGE, ptrlist_class, 0x986b8, "2.8a")   /* the vtables, class records and code the states of 2.4a store */ \
    X(STORAGE, ptrlist_vtable, 0x986e4, "2.8a") \
    X(STORAGE, map_class, 0x98720, "2.8a") \
    X(STORAGE, map_vtable, 0x9874c, "2.8a") \
    X(STORAGE, thread_state_vtable, 0x988ac, "2.8a") \
    X(STORAGE, notrack_vtable, 0x988b4, "2.8a") \
    X(STORAGE, base_module_state_vtable, 0x988bc, "2.8a") \
    X(STORAGE, module_thread_state_vtable, 0x988c4, "2.8a") \
    X(STORAGE, module_state_vtable, 0x988cc, "2.8a") \
    X(STORAGE, thread_data_vtable, 0x988d4, "2.8a") \
    X(STORAGE, memory_throw_info, 0xafcf0, "2.8a") \
    X(STORAGE, new_handler, 0x5efea, "2.8a")   /* #1201 */ \
    X(STORAGE, window_procedure, 0x21cf, "2.8a")   /* #1579 */ \
    X(STORAGE, message_cache, 0xcbee8, "2.8b")   /* 0x1800 bytes, cleared when an extension DLL goes (Story 2.4b) */ \
    X(STORAGE, cmd_target_vtable, 0x9dc3c, "2.8a")   /* the vtables, class records and maps of 2.4b */ \
    X(STORAGE, dll_library_vtable, 0xa833c, "2.8a") \
    X(STORAGE, empty_map, 0x9db30, "2.8a") \
    X(STORAGE, dll_library_class, 0xa82f8, "2.8a") \
    X(STORAGE, dispatch_map, 0x9db50, "2.8a") \
    X(STORAGE, event_sink_map, 0x9db80, "2.8a") \
    X(STORAGE, interface_map, 0x9dbb8, "2.8a") \
    X(STORAGE, command_map, 0x9dbe0, "2.8a") \
    X(STORAGE, connection_map, 0x9dbf0, "2.8a") \
    X(STORAGE, cmd_target_class, 0x9dc10, "2.8a") \
    X(STORAGE, reg_create_key, 0xc9070, "2.8b")   /* ADVAPI32's cells of the CD copy's loader (Story 2.4c) */ \
    X(STORAGE, reg_open_key, 0xc9080, "2.8b") \
    X(STORAGE, reg_close_key, 0xc9084, "2.8b") \
    X(STORAGE, reg_set_value, 0xc9090, "2.8b") \
    X(STORAGE, no_document_manager, 0xc9438, "2.8b")   /* the application's cells */ \
    X(STORAGE, wait_cursor_handle, 0xcda0c, "2.8b") \
    X(STORAGE, static_doc_manager, 0xcdc70, "2.8b") \
    X(STORAGE, static_object, 0xcdc74, "2.8b")   /* deleted with the application */ \
    X(STORAGE, filter_state_cell, 0xcdc78, "2.8b")   /* what the message filter's installer makes */ \
    X(STORAGE, filter_data_cell, 0xcdc7c, "2.8b") \
    X(STORAGE, filter_state_vtable, 0x98e7c, "2.8a")   /* the vtables, class record and hook procedure of 2.4c */ \
    X(STORAGE, thread_vtable, 0x9f964, "2.8a") \
    X(STORAGE, filter_data_vtable, 0x9f9ec, "2.8a") \
    X(STORAGE, app_class, 0x9fa98, "2.8a") \
    X(STORAGE, app_vtable, 0x9fac4, "2.8a") \
    X(STORAGE, message_filter, 0x2eb2, "2.8a")

#define FS98MFC_PRIVATE_ENUM(kind, name, offset, owner) FS98MFC_PRIVATE_##name = offset,
enum { FS98MFC_PRIVATE_TABLE(FS98MFC_PRIVATE_ENUM) };
_Static_assert((int)FS98MFC_PRIVATE_empty_data == FS98MFC_CD_EMPTY_DATA && (int)FS98MFC_PRIVATE_empty_string == FS98MFC_CD_EMPTY_STRING
               && (int)FS98MFC_PRIVATE_empty_text == FS98MFC_CD_EMPTY_TEXT, "the table and the layouts name the same places");

extern fs98_addr fs98mfc_cd;    /* the CD copy's base, set once at load */

int fs98mfc_private_load(void); /* 0: MFC42CD.DLL is not the file the table was read from */

#define FS98MFC_CD(name) (fs98mfc_cd + FS98MFC_PRIVATE_##name)

#endif
