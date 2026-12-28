/* The MFC 4.21 layouts FS98's own code relies on (Story 2.2). Fields hold 32-bit addresses in the arena and handles, never
 * host pointers. Only what a retail file shows is named; `unknown_*` is storage nobody here has read.
 *
 * Every number stands in one assert, `_Static_assert(... == NUMBER, "KIND CLASS")`, and tools/check_mfc_layout.py reads that
 * number again from the retail files at the addresses of docs/modules/mfc42-layout-witnesses.md. */
#ifndef FS98MFC_LAYOUT_H
#define FS98MFC_LAYOUT_H

#include <stddef.h>
#include <stdint.h>

/* --- objects --- */
struct fs98mfc_object {
    uint32_t vtable;
};

struct fs98mfc_string {
    uint32_t text;              /* a CString is the address of its text; struct fs98mfc_string_data lies before it */
};

struct fs98mfc_string_data {    /* the text, `room` bytes and a 0, follows */
    int32_t references;         /* below 0: locked, never shared */
    int32_t length;
    int32_t room;
};

struct fs98mfc_gdi_object {     /* its subclasses add nothing */
    struct fs98mfc_object object;
    uint32_t handle;
};

struct fs98mfc_exception {
    struct fs98mfc_object object;
    uint32_t unknown_04;
};

struct fs98mfc_file_exception {
    struct fs98mfc_exception exception;
    int32_t cause;
    int32_t os_error;
    struct fs98mfc_string file_name;
};

struct fs98mfc_file {
    struct fs98mfc_object object;
    uint32_t unknown_04[3];
};

struct fs98mfc_dc {
    struct fs98mfc_object object;
    uint32_t output;
    uint32_t attribute;
    uint32_t unknown_0c;
};

struct fs98mfc_client_dc {
    struct fs98mfc_dc dc;
    uint32_t unknown_10;
};

struct fs98mfc_paint_dc {
    struct fs98mfc_dc dc;
    uint32_t unknown_10[17];
};

struct fs98mfc_array {          /* CObArray and CUIntArray */
    struct fs98mfc_object object;
    uint32_t data;
    int32_t count;
    int32_t max;
    int32_t grow;               /* 0: an eighth of the size */
};

struct fs98mfc_wnd {            /* the control classes but CCheckListBox add nothing */
    struct fs98mfc_object object;
    uint32_t unknown_04[7];
    uint32_t window;
    uint32_t unknown_24[7];
};

struct fs98mfc_check_list_box {
    struct fs98mfc_wnd wnd;
    uint32_t unknown_40[2];
};

struct fs98mfc_dialog {
    struct fs98mfc_wnd wnd;
    uint32_t unknown_40[8];
};

struct fs98mfc_win_thread {
    struct fs98mfc_object object;
    uint32_t unknown_04[6];
    uint32_t module_state;      /* CCmdTarget's: of the module that made it */
    uint32_t main_window;
    uint32_t active_window;     /* wins over main_window */
    uint32_t auto_delete;
    uint32_t handle;            /* of the thread, closed with the object */
    uint32_t thread_id;
    uint32_t message[7];        /* the current MSG */
    uint32_t unknown_50[2];
    uint32_t library_release;   /* a function that AfxWinTerm calls with (1, 0) */
    uint32_t unknown_5c;
    uint32_t cursor_position[2];
    uint32_t last_message;
};

struct fs98mfc_win_app {
    struct fs98mfc_win_thread thread;
    uint32_t instance;
    uint32_t previous_instance;
    uint32_t command_line;
    int32_t show_command;
    uint32_t app_name;          /* these strings are _strdup's, freed with the object */
    uint32_t registry_key;
    uint32_t document_manager;
    uint32_t prompt_context;
    uint32_t exe_name;
    uint32_t help_path;
    uint32_t profile;
    uint32_t device_mode;       /* two global handles */
    uint32_t device_names;
    uint32_t unknown_a0;
    int32_t wait_count;
    uint32_t wait_cursor;       /* the cursor to put back */
    uint32_t recent_files;
    uint32_t command_info;
    uint16_t app_atom;
    uint16_t system_atom;
    uint32_t preview_pages;
    uint32_t unknown_bc;
    uint32_t unload;            /* a function that ExitInstance calls */
};

struct fs98mfc_cmd_target {
    struct fs98mfc_object object;
    int32_t references;
    uint32_t unknown_08[2];
    uint32_t dispatch;          /* the vtable of an embedded dispatch object, or 0 */
    uint32_t unknown_14[2];
    uint32_t module_state;      /* of the module that made it */
};

struct fs98mfc_dyn_link_library {   /* a node of the module state's chain */
    struct fs98mfc_cmd_target target;
    uint32_t module;
    uint32_t resources;
    uint32_t first_class;
    uint32_t unknown_2c;
    uint32_t first_factory;
    uint32_t unknown_34;
    uint32_t is_system;
    uint32_t next;
};

_Static_assert(sizeof(struct fs98mfc_object) == 4, "size CObject");
_Static_assert(sizeof(struct fs98mfc_string) == 4, "size CString");
_Static_assert(offsetof(struct fs98mfc_string, text) == 0, "field CString");
_Static_assert(sizeof(struct fs98mfc_string_data) == 0xc, "size String data");
_Static_assert(offsetof(struct fs98mfc_string_data, references) == 0, "field String data");
_Static_assert(offsetof(struct fs98mfc_string_data, length) == 4, "field String data");
_Static_assert(offsetof(struct fs98mfc_string_data, room) == 8, "field String data");
_Static_assert(sizeof(struct fs98mfc_gdi_object) == 8, "size CGdiObject");
_Static_assert(sizeof(struct fs98mfc_gdi_object) == 8, "size CPen");
_Static_assert(sizeof(struct fs98mfc_gdi_object) == 8, "size CBrush");
_Static_assert(sizeof(struct fs98mfc_gdi_object) == 8, "size CFont");
_Static_assert(sizeof(struct fs98mfc_gdi_object) == 8, "size CBitmap");
_Static_assert(sizeof(struct fs98mfc_gdi_object) == 8, "size CPalette");
_Static_assert(offsetof(struct fs98mfc_gdi_object, handle) == 4, "field CGdiObject");
_Static_assert(sizeof(struct fs98mfc_exception) == 8, "size CException");
_Static_assert(sizeof(struct fs98mfc_file_exception) == 0x14, "size CFileException");
_Static_assert(offsetof(struct fs98mfc_file_exception, cause) == 8, "field CFileException");
_Static_assert(offsetof(struct fs98mfc_file_exception, os_error) == 0xc, "field CFileException");
_Static_assert(offsetof(struct fs98mfc_file_exception, file_name) == 0x10, "field CFileException");
_Static_assert(sizeof(struct fs98mfc_file) == 0x10, "size CFile");
_Static_assert(sizeof(struct fs98mfc_dc) == 0x10, "size CDC");
_Static_assert(sizeof(struct fs98mfc_client_dc) == 0x14, "size CClientDC");
_Static_assert(sizeof(struct fs98mfc_paint_dc) == 0x54, "size CPaintDC");
_Static_assert(offsetof(struct fs98mfc_dc, output) == 4, "field CDC");
_Static_assert(offsetof(struct fs98mfc_dc, attribute) == 8, "field CDC");
_Static_assert(sizeof(struct fs98mfc_array) == 0x14, "size CObArray");
_Static_assert(sizeof(struct fs98mfc_array) == 0x14, "size CUIntArray");
_Static_assert(offsetof(struct fs98mfc_array, data) == 4, "field CObArray");
_Static_assert(offsetof(struct fs98mfc_array, data) == 4, "field CUIntArray");
_Static_assert(offsetof(struct fs98mfc_array, count) == 8, "field CObArray");
_Static_assert(offsetof(struct fs98mfc_array, count) == 8, "field CUIntArray");
_Static_assert(offsetof(struct fs98mfc_array, max) == 0xc, "field CObArray");
_Static_assert(offsetof(struct fs98mfc_array, max) == 0xc, "field CUIntArray");
_Static_assert(offsetof(struct fs98mfc_array, grow) == 0x10, "field CObArray");
_Static_assert(offsetof(struct fs98mfc_array, grow) == 0x10, "field CUIntArray");
_Static_assert(sizeof(struct fs98mfc_wnd) == 0x40, "size CWnd");
_Static_assert(sizeof(struct fs98mfc_wnd) == 0x40, "size CStatic");
_Static_assert(sizeof(struct fs98mfc_wnd) == 0x40, "size CButton");
_Static_assert(sizeof(struct fs98mfc_wnd) == 0x40, "size CEdit");
_Static_assert(sizeof(struct fs98mfc_wnd) == 0x40, "size CListBox");
_Static_assert(sizeof(struct fs98mfc_wnd) == 0x40, "size CComboBox");
_Static_assert(sizeof(struct fs98mfc_wnd) == 0x40, "size CScrollBar");
_Static_assert(sizeof(struct fs98mfc_wnd) == 0x40, "size CSpinButtonCtrl");
_Static_assert(sizeof(struct fs98mfc_wnd) == 0x40, "size CRichEditCtrl");
_Static_assert(offsetof(struct fs98mfc_wnd, window) == 0x20, "field CWnd");
_Static_assert(sizeof(struct fs98mfc_check_list_box) == 0x48, "size CCheckListBox");
_Static_assert(sizeof(struct fs98mfc_dialog) == 0x60, "size CDialog");
_Static_assert(sizeof(struct fs98mfc_win_thread) == 0x6c, "size CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, module_state) == 0x1c, "field CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, main_window) == 0x20, "field CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, active_window) == 0x24, "field CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, auto_delete) == 0x28, "field CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, handle) == 0x2c, "field CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, thread_id) == 0x30, "field CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, message) == 0x34, "field CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, library_release) == 0x58, "field CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, cursor_position) == 0x60, "field CWinThread");
_Static_assert(offsetof(struct fs98mfc_win_thread, last_message) == 0x68, "field CWinThread");
_Static_assert(sizeof(struct fs98mfc_win_app) == 0xc4, "size CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, instance) == 0x6c, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, previous_instance) == 0x70, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, command_line) == 0x74, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, show_command) == 0x78, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, app_name) == 0x7c, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, registry_key) == 0x80, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, document_manager) == 0x84, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, prompt_context) == 0x88, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, exe_name) == 0x8c, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, help_path) == 0x90, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, profile) == 0x94, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, device_mode) == 0x98, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, device_names) == 0x9c, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, wait_count) == 0xa4, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, wait_cursor) == 0xa8, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, recent_files) == 0xac, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, command_info) == 0xb0, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, app_atom) == 0xb4, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, system_atom) == 0xb6, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, preview_pages) == 0xb8, "field CWinApp");
_Static_assert(offsetof(struct fs98mfc_win_app, unload) == 0xc0, "field CWinApp");
_Static_assert(sizeof(struct fs98mfc_dyn_link_library) == 0x40, "size CDynLinkLibrary");
_Static_assert(sizeof(struct fs98mfc_cmd_target) == 0x20, "size CCmdTarget");
_Static_assert(offsetof(struct fs98mfc_cmd_target, references) == 4, "field CCmdTarget");
_Static_assert(offsetof(struct fs98mfc_cmd_target, dispatch) == 0x10, "field CCmdTarget");
_Static_assert(offsetof(struct fs98mfc_cmd_target, module_state) == 0x1c, "field CCmdTarget");
_Static_assert(offsetof(struct fs98mfc_dyn_link_library, module) == 0x20, "field CDynLinkLibrary");
_Static_assert(offsetof(struct fs98mfc_dyn_link_library, first_class) == 0x28, "field CDynLinkLibrary");
_Static_assert(offsetof(struct fs98mfc_dyn_link_library, first_factory) == 0x30, "field CDynLinkLibrary");

/* --- the module state: only the fields FS98 touches; of 0x1090 bytes --- */
struct fs98mfc_module_state {
    uint32_t unknown_00;
    uint32_t app;               /* the current CWinApp */
    uint32_t instance;
    uint32_t resources;
    uint32_t app_name;          /* the application's */
    uint8_t is_dll;
    uint8_t resources_late;     /* the module's own resources are searched after the libraries' */
    uint8_t unknown_16[6];
    uint32_t saved_classes;     /* where an extension DLL's DllMain parks the head of `classes` */
    uint32_t classes;
    uint32_t unknown_24;
    uint32_t saved_factories;   /* the same for `factories` */
    uint32_t factories;
    uint32_t unknown_30[3];
    char unregister_list[0x1000];   /* window class names, each ended by a newline */
    uint32_t window_procedure;
    uint32_t version;
    uint32_t unknown_1044;
    uint32_t libraries;         /* the first fs98mfc_dyn_link_library */
    uint32_t unknown_104c;
    uint32_t localised;         /* one more resource module */
    uint32_t unknown_1054[3];
    uint32_t occupancy;         /* a CObject, deleted with the state */
    uint32_t unknown_1064[9];
    uint32_t thread_values;     /* a CMapPtrToPtr of what #805 does not free */
    uint32_t thread_state_slot;
};
_Static_assert(offsetof(struct fs98mfc_module_state, app) == 4, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, instance) == 8, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, resources) == 0xc, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, app_name) == 0x10, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, is_dll) == 0x14, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, unregister_list) == 0x3c, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, saved_classes) == 0x1c, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, classes) == 0x20, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, saved_factories) == 0x28, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, factories) == 0x2c, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, version) == 0x1040, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, window_procedure) == 0x103c, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, occupancy) == 0x1060, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, thread_values) == 0x1088, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, thread_state_slot) == 0x108c, "field Module state");
_Static_assert(sizeof(struct fs98mfc_module_state) == 0x1090, "size Module state");

/* --- the module-thread state (#1169): +4, +0x14 are CObjects and the lists from +0x30 are CMapPtrToPtr, CMapPtrToPtr, CPtrList --- */
struct fs98mfc_module_thread_state {
    uint32_t unknown_00;
    uint32_t thread;            /* the current CWinThread */
    uint32_t unknown_08[3];
    uint32_t handle_maps[5];    /* CHandleMap *, made on first use */
    uint32_t new_handler;       /* what #823 calls when malloc fails; the CD's throws */
    uint32_t unknown_2c;
    uint32_t window_map[7];
    uint32_t menu_map[7];
    uint32_t tooltip_list[7];
};
_Static_assert(sizeof(struct fs98mfc_module_thread_state) == 0x84, "size Module-thread state");
_Static_assert(offsetof(struct fs98mfc_module_thread_state, thread) == 0x4, "field Module-thread state");
_Static_assert(offsetof(struct fs98mfc_module_thread_state, handle_maps) == 0x14, "field Module-thread state");
_Static_assert(offsetof(struct fs98mfc_module_thread_state, new_handler) == 0x28, "field Module-thread state");
_Static_assert(offsetof(struct fs98mfc_module_thread_state, window_map) == 0x30, "field Module-thread state");
_Static_assert(offsetof(struct fs98mfc_module_thread_state, menu_map) == 0x4c, "field Module-thread state");
_Static_assert(offsetof(struct fs98mfc_module_thread_state, tooltip_list) == 0x68, "field Module-thread state");

/* --- the thread state (#1176) --- */
struct fs98mfc_thread_state {
    uint32_t unknown_00;
    uint32_t module_state;      /* the current one, or 0 */
    uint32_t unknown_08;
    uint32_t help_path;         /* freed with the state */
    uint32_t unknown_10[7];
    uint32_t cbt_hook;
    uint32_t message_hook;
    uint32_t unknown_34[38];
    uint32_t tooltip;           /* a CWnd, destroyed with the state */
    uint32_t unknown_d0[18];
};
_Static_assert(sizeof(struct fs98mfc_thread_state) == 0x118, "size Thread state");
_Static_assert(offsetof(struct fs98mfc_thread_state, module_state) == 4, "field Thread state");
_Static_assert(offsetof(struct fs98mfc_thread_state, help_path) == 0xc, "field Thread state");
_Static_assert(offsetof(struct fs98mfc_thread_state, cbt_hook) == 0x2c, "field Thread state");
_Static_assert(offsetof(struct fs98mfc_thread_state, message_hook) == 0x30, "field Thread state");
_Static_assert(offsetof(struct fs98mfc_thread_state, tooltip) == 0xcc, "field Thread state");

/* --- thread-local storage: one record per thread and slot table, and the table (CThreadSlotData) --- */
struct fs98mfc_thread_data {
    struct fs98mfc_object object;
    uint32_t next;
    int32_t count;              /* of values */
    uint32_t values;
};
_Static_assert(sizeof(struct fs98mfc_thread_data) == 0x10, "size Thread data");
_Static_assert(offsetof(struct fs98mfc_thread_data, next) == 4, "field Thread data");
_Static_assert(offsetof(struct fs98mfc_thread_data, count) == 8, "field Thread data");
_Static_assert(offsetof(struct fs98mfc_thread_data, values) == 0xc, "field Thread data");

struct fs98mfc_slot_data {      /* its size has no witness: the CD copy's static one */
    uint32_t tls_index;
    int32_t slots_allocated;
    int32_t slot_rover;
    int32_t slot_count;         /* one past the highest slot ever given out */
    uint32_t slots;             /* 8 bytes each: flags, the owning module */
    uint32_t threads;           /* a CSimpleList of thread records: the head */
    uint32_t next_offset;       /* and where a record keeps the next one */
    uint32_t section[6];        /* a CRITICAL_SECTION */
};
_Static_assert(offsetof(struct fs98mfc_slot_data, tls_index) == 0, "field Slot data");
_Static_assert(offsetof(struct fs98mfc_slot_data, slots_allocated) == 4, "field Slot data");
_Static_assert(offsetof(struct fs98mfc_slot_data, slot_rover) == 8, "field Slot data");
_Static_assert(offsetof(struct fs98mfc_slot_data, slot_count) == 0xc, "field Slot data");
_Static_assert(offsetof(struct fs98mfc_slot_data, slots) == 0x10, "field Slot data");
_Static_assert(offsetof(struct fs98mfc_slot_data, threads) == 0x14, "field Slot data");
_Static_assert(offsetof(struct fs98mfc_slot_data, next_offset) == 0x18, "field Slot data");
_Static_assert(offsetof(struct fs98mfc_slot_data, section) == 0x1c, "field Slot data");

_Static_assert(offsetof(struct fs98mfc_module_state, resources_late) == 0x15, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, libraries) == 0x1048, "field Module state");
_Static_assert(offsetof(struct fs98mfc_module_state, localised) == 0x1050, "field Module state");
_Static_assert(offsetof(struct fs98mfc_dyn_link_library, resources) == 0x24, "field CDynLinkLibrary");
_Static_assert(offsetof(struct fs98mfc_dyn_link_library, is_system) == 0x38, "field CDynLinkLibrary");
_Static_assert(offsetof(struct fs98mfc_dyn_link_library, next) == 0x3c, "field CDynLinkLibrary");

/* --- records in the modules' data ---
 * AFX_CLASSINIT has no struct: #266 neither reads nor writes the object, so no size follows from the CD's DLL. */
struct fs98mfc_extension_module {
    int32_t initialized;
    uint32_t module;
    uint32_t resources;
    uint32_t first_class;
    uint32_t first_factory;
};

struct fs98mfc_message_map {
    uint32_t base_map;          /* a function that returns the base class's map */
    uint32_t entries;
};

struct fs98mfc_message_entry {  /* the last one has signature 0 */
    uint32_t message;
    uint32_t code;
    uint32_t id;
    uint32_t last_id;
    uint32_t signature;
    uint32_t handler;
};

struct fs98mfc_runtime_class {
    uint32_t name;
    int32_t object_size;
    uint32_t schema;
    uint32_t create;
    uint32_t base_class;        /* a function that returns the base class's record */
    uint32_t next;
};

/* The records of a C++ throw. Their sizes in layouts.md (0x10, 0x1c) have no witness, so none is asserted. */
struct fs98mfc_throw_info {
    uint32_t unknown_00[3];
    uint32_t types;
};

struct fs98mfc_type_list {
    int32_t count;
    uint32_t types[];
};

struct fs98mfc_catchable_type {
    uint32_t flags;
    uint32_t type_name;
    int32_t displacement;
    int32_t virtual_base;
    int32_t virtual_displacement;
    uint32_t object_size;
};

struct fs98mfc_type_name {
    uint32_t unknown_00[2];
    char text[];
};

_Static_assert(sizeof(struct fs98mfc_extension_module) == 0x14, "size AFX_EXTENSION_MODULE");
_Static_assert(offsetof(struct fs98mfc_extension_module, initialized) == 0, "field AFX_EXTENSION_MODULE");
_Static_assert(offsetof(struct fs98mfc_extension_module, module) == 4, "field AFX_EXTENSION_MODULE");
_Static_assert(offsetof(struct fs98mfc_extension_module, resources) == 8, "field AFX_EXTENSION_MODULE");
_Static_assert(offsetof(struct fs98mfc_extension_module, first_class) == 0xc, "field AFX_EXTENSION_MODULE");
_Static_assert(offsetof(struct fs98mfc_extension_module, first_factory) == 0x10, "field AFX_EXTENSION_MODULE");
_Static_assert(sizeof(struct fs98mfc_message_map) == 8, "size Message map");
_Static_assert(offsetof(struct fs98mfc_message_map, base_map) == 0, "field Message map");
_Static_assert(offsetof(struct fs98mfc_message_map, entries) == 4, "field Message map");
_Static_assert(sizeof(struct fs98mfc_message_entry) == 0x18, "size Message-map entry");
_Static_assert(offsetof(struct fs98mfc_message_entry, message) == 0, "field Message-map entry");
_Static_assert(offsetof(struct fs98mfc_message_entry, code) == 4, "field Message-map entry");
_Static_assert(offsetof(struct fs98mfc_message_entry, id) == 8, "field Message-map entry");
_Static_assert(offsetof(struct fs98mfc_message_entry, last_id) == 0xc, "field Message-map entry");
_Static_assert(offsetof(struct fs98mfc_message_entry, signature) == 0x10, "field Message-map entry");
_Static_assert(offsetof(struct fs98mfc_message_entry, handler) == 0x14, "field Message-map entry");
_Static_assert(sizeof(struct fs98mfc_runtime_class) == 0x18, "size CRuntimeClass");
_Static_assert(offsetof(struct fs98mfc_runtime_class, name) == 0, "field CRuntimeClass");
_Static_assert(offsetof(struct fs98mfc_runtime_class, object_size) == 4, "field CRuntimeClass");
_Static_assert(offsetof(struct fs98mfc_runtime_class, schema) == 8, "field CRuntimeClass");
_Static_assert(offsetof(struct fs98mfc_runtime_class, create) == 0xc, "field CRuntimeClass");
_Static_assert(offsetof(struct fs98mfc_runtime_class, base_class) == 0x10, "field CRuntimeClass");
_Static_assert(offsetof(struct fs98mfc_runtime_class, next) == 0x14, "field CRuntimeClass");
_Static_assert(offsetof(struct fs98mfc_throw_info, types) == 0xc, "field ThrowInfo");
_Static_assert(offsetof(struct fs98mfc_type_list, count) == 0, "field List of types");
_Static_assert(offsetof(struct fs98mfc_type_list, types) == 4, "field List of types");
_Static_assert(offsetof(struct fs98mfc_catchable_type, flags) == 0, "field Catchable type");
_Static_assert(offsetof(struct fs98mfc_catchable_type, type_name) == 4, "field Catchable type");
_Static_assert(offsetof(struct fs98mfc_catchable_type, displacement) == 8, "field Catchable type");
_Static_assert(offsetof(struct fs98mfc_catchable_type, virtual_base) == 0xc, "field Catchable type");
_Static_assert(offsetof(struct fs98mfc_catchable_type, virtual_displacement) == 0x10, "field Catchable type");
_Static_assert(offsetof(struct fs98mfc_catchable_type, object_size) == 0x14, "field Catchable type");
_Static_assert(offsetof(struct fs98mfc_type_name, text) == 8, "field Type name record");

/* --- vtables: number of slots, and the byte offsets of the slots FS98 calls or overrides by number --- */
enum {
    FS98MFC_SLOTS_EXCEPTION = 7,
    FS98MFC_SLOTS_FILE_EXCEPTION = 7,
    FS98MFC_SLOTS_FILE = 23,
    FS98MFC_SLOTS_DC = 31,
    FS98MFC_SLOTS_WND = 48,
    FS98MFC_SLOTS_STATIC = 48,
    FS98MFC_SLOTS_EDIT = 48,
    FS98MFC_SLOTS_SCROLL_BAR = 48,
    FS98MFC_SLOTS_SPIN_BUTTON = 48,
    FS98MFC_SLOTS_RICH_EDIT = 48,
    FS98MFC_SLOTS_BUTTON = 49,
    FS98MFC_SLOTS_COMBO_BOX = 52,
    FS98MFC_SLOTS_LIST_BOX = 54,
    FS98MFC_SLOTS_CHECK_LIST_BOX = 55,
    FS98MFC_SLOTS_DIALOG = 54,
    FS98MFC_SLOTS_WIN_APP = 41,

    FS98MFC_WND_DELETE = 0x4,
    FS98MFC_WND_DESTROY_WINDOW = 0x60,
    FS98MFC_DIALOG_ON_OK = 0xcc,
    FS98MFC_DIALOG_ON_CANCEL = 0xd0,
    FS98MFC_DC_RESTORE = 0x28,
    FS98MFC_DC_SELECT_STOCK_OBJECT = 0x2c,
    FS98MFC_DC_SELECT_FONT = 0x30,
    FS98MFC_DC_SET_BACK_COLOUR = 0x34,
    FS98MFC_DC_SET_TEXT_COLOUR = 0x38,
    FS98MFC_DC_DRAW_TEXT = 0x70,
    FS98MFC_FILE_POSITION = 0x14,
    FS98MFC_FILE_SEEK = 0x30,
    FS98MFC_FILE_READ = 0x3c,
    FS98MFC_WIN_APP_CALLED_BY_EXE = 0x70,
    FS98MFC_WIN_APP_DO_MESSAGE_BOX = 0x94,
    FS98MFC_EXCEPTION_GET_ERROR_MESSAGE = 0x14
};
_Static_assert(FS98MFC_SLOTS_EXCEPTION == 7, "slots CException");
_Static_assert(FS98MFC_SLOTS_FILE_EXCEPTION == 7, "slots CFileException");
_Static_assert(FS98MFC_SLOTS_FILE == 23, "slots CFile");
_Static_assert(FS98MFC_SLOTS_DC == 31, "slots CDC");
_Static_assert(FS98MFC_SLOTS_WND == 48, "slots CWnd");
_Static_assert(FS98MFC_SLOTS_STATIC == 48, "slots CStatic");
_Static_assert(FS98MFC_SLOTS_EDIT == 48, "slots CEdit");
_Static_assert(FS98MFC_SLOTS_SCROLL_BAR == 48, "slots CScrollBar");
_Static_assert(FS98MFC_SLOTS_SPIN_BUTTON == 48, "slots CSpinButtonCtrl");
_Static_assert(FS98MFC_SLOTS_RICH_EDIT == 48, "slots CRichEditCtrl");
_Static_assert(FS98MFC_SLOTS_BUTTON == 49, "slots CButton");
_Static_assert(FS98MFC_SLOTS_COMBO_BOX == 52, "slots CComboBox");
_Static_assert(FS98MFC_SLOTS_LIST_BOX == 54, "slots CListBox");
_Static_assert(FS98MFC_SLOTS_CHECK_LIST_BOX == 55, "slots CCheckListBox");
_Static_assert(FS98MFC_SLOTS_DIALOG == 54, "slots CDialog");
_Static_assert(FS98MFC_SLOTS_WIN_APP == 41, "slots CWinApp");
_Static_assert(FS98MFC_WND_DELETE == 0x4, "slot CWnd");
_Static_assert(FS98MFC_WND_DESTROY_WINDOW == 0x60, "slot CWnd");
_Static_assert(FS98MFC_DIALOG_ON_OK == 0xcc, "slot CDialog");
_Static_assert(FS98MFC_DIALOG_ON_CANCEL == 0xd0, "slot CDialog");
_Static_assert(FS98MFC_DC_RESTORE == 0x28, "slot CDC");
_Static_assert(FS98MFC_DC_SELECT_STOCK_OBJECT == 0x2c, "slot CDC");
_Static_assert(FS98MFC_DC_SELECT_FONT == 0x30, "slot CDC");
_Static_assert(FS98MFC_DC_SET_BACK_COLOUR == 0x34, "slot CDC");
_Static_assert(FS98MFC_DC_SET_TEXT_COLOUR == 0x38, "slot CDC");
_Static_assert(FS98MFC_DC_DRAW_TEXT == 0x70, "slot CDC");
_Static_assert(FS98MFC_FILE_POSITION == 0x14, "slot CFile");
_Static_assert(FS98MFC_FILE_SEEK == 0x30, "slot CFile");
_Static_assert(FS98MFC_FILE_READ == 0x3c, "slot CFile");
_Static_assert(FS98MFC_WIN_APP_CALLED_BY_EXE == 0x70, "slot CWinApp");
_Static_assert(FS98MFC_WIN_APP_DO_MESSAGE_BOX == 0x94, "slot CWinApp");
_Static_assert(FS98MFC_EXCEPTION_GET_ERROR_MESSAGE == 0x14, "slot CException");

/* --- offsets in the CD's image --- */
enum {
    FS98MFC_CD_EMPTY_DATA = 0xc86c0,    /* holds the address of the shared empty string's data, which nothing frees */
    FS98MFC_CD_EMPTY_STRING = 0xc86c4,  /* a CString with the empty text */
    FS98MFC_CD_EMPTY_TEXT = 0xcbe90     /* an empty C text */
};
_Static_assert(FS98MFC_CD_EMPTY_DATA == 0xc86c0, "image Empty string");
_Static_assert(FS98MFC_CD_EMPTY_STRING == 0xc86c4, "image Empty string");
_Static_assert(FS98MFC_CD_EMPTY_TEXT == 0xcbe90, "image Empty string");

#endif
