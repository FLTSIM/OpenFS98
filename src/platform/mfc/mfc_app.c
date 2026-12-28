/* CWinApp and CWinThread objects, AfxWinInit, AfxWinMain, AfxWinTerm and the message-filter hook (Story 2.4c,
 * docs/modules/mfc42.md); addresses are those of cd/mfc42.dll. The vtables, class record, cells and the hook procedure handed to
 * Windows are the CD copy's; only the factories passed to #3030 and #3028 are ours. */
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
#include "mfc_cstring.h"
#include "mfc_app.h"
#include "mfc_cleanups.h"

#define AT(type, field) offsetof(struct fs98mfc_##type, field)
#define FIELD(address, type, field) M32((address) + AT(type, field))
#define THREAD(address, field) FIELD(address, win_thread, field)
#define APP(address, field) FIELD(address, win_app, field)
#define ATOM(address, field) M16((address) + AT(win_app, field))
#define STATE_AT(state, field) FIELD(state, module_state, field)
#define CSTR(address) ((char *)fs98_ptr(address))
#define CD_CELL(name) M32(FS98MFC_CD(name))

extern __declspec(dllimport) char fs98_mfc42cd_2864[];     /* CWnd::FromHandle (2.5a's), stdcall: taken as an address */

/* the CD copy's loader cells: ADVAPI32's functions */
typedef LONG __stdcall create_key_fn(fs98_addr key, fs98_addr sub, DWORD reserved, fs98_addr cls, DWORD options, DWORD access,
                                     void *security, void *result, void *disposition);
typedef LONG __stdcall open_key_fn(fs98_addr key, const char *sub, DWORD options, DWORD access, void *result);
typedef LONG __stdcall close_key_fn(fs98_addr key);
typedef LONG __stdcall set_value_fn(fs98_addr key, fs98_addr name, DWORD reserved, DWORD type, const void *data, DWORD size);

/* virtual calls: `slot` is the byte offset in the vtable */
#define VIRTUAL(object, slot, fn) fs98_call(M32(M32(object) + (slot)), fn)
typedef void __attribute__((thiscall)) delete_fn(fs98_addr self, uint32_t flags);
typedef uint32_t __attribute__((thiscall)) self_fn(fs98_addr self);
typedef uint32_t __attribute__((thiscall)) one_fn(fs98_addr self, uint32_t a);
typedef uint32_t __attribute__((thiscall)) two_fn(fs98_addr self, uint32_t a, uint32_t b);
typedef void __stdcall release_library_fn(uint32_t force, uint32_t revoke);
typedef void __stdcall instance_fn(uint32_t a);
typedef void __stdcall void_fn(void);

/* --- the current thread and its window --- */
fs98_addr fs98mfc_1175_current_thread(void)      /* 5f401114: the module-thread state's, else the application */
{
    fs98_addr thread = FIELD(fs98mfc_1169_module_thread_state(), module_thread_state, thread);

    return thread ? thread : STATE_AT(fs98mfc_1168_module_state(), app);
}

fs98_addr fs98mfc_4029fb_main_window(void)      /* 5f4029fb: AfxGetMainWnd */
{
    fs98_addr thread;

    if (!fs98mfc_1175_current_thread())
        return 0;
    thread = fs98mfc_1175_current_thread();
    return VIRTUAL(thread, 0x7c, self_fn)(thread);
}

fs98_addr fs98mfc_3346_get_main_window(fs98_addr self)      /* 5f402a15 */
{
    fs98_addr window = THREAD(self, active_window);

    if (!window)
        window = THREAD(self, main_window);
    if (!window)
        window = ((fs98_addr __stdcall (*)(fs98_addr))(void *)fs98_mfc42cd_2864)(fs98_handle(GetActiveWindow()));
    return window;
}

/* 5f402eb2: the CD copy's is the one handed to Windows */
int32_t __stdcall fs98mfc_402eb2_message_filter(int32_t code, uint32_t wparam, fs98_addr message)
{
    fs98_addr state = fs98mfc_1168_module_state(), thread;

    if (!M8(state + AT(module_state, is_dll)) && (code >= 0 || code == 0x8001)) {
        thread = fs98mfc_1175_current_thread();
        if (thread)
            return VIRTUAL(thread, 0x78, two_fn)(thread, code, message);
    }
    thread = fs98mfc_3030_thread_local(FS98MFC_CD(thread_state_slot), fs98mfc_2202_create_thread_state);
    return CallNextHookEx(fs98_ptr(FIELD(thread, thread_state, message_hook)), code, wparam, message);
}

/* --- files and paths --- */
/* 5f4044ec: AfxGetFileTitle's part after the last separator; with no buffer, the room it needs */
int fs98mfc_1160_file_title(fs98_addr path, fs98_addr title, int32_t room)
{
    fs98_addr p = path, found = path;

    while (M8(p)) {
        uint8_t c = M8(p);

        if (c == '\\' || c == '/' || c == ':')
            found = fs98_handle(_mbsinc(fs98_ptr(p)));
        p = fs98_handle(_mbsinc(fs98_ptr(p)));
    }
    if (!title)
        return lstrlenA(CSTR(found)) + 1;
    lstrcpynA(CSTR(title), CSTR(found), room);
    return 0;
}

static int separator(uint8_t c)
{
    return c == '\\' || c == '/';
}

static fs98_addr next_char(fs98_addr p)
{
    return fs98_handle(_mbsinc(fs98_ptr(p)));
}

/* 5f40c7c3: the root of `path`, a drive's or a share's, into a CString */
void fs98mfc_1174_root(fs98_addr path, fs98_addr root)
{
    fs98_addr buffer = fs98mfc_2915_get_buffer(root, 0x104), p = buffer;
    uint8_t c;

    memset(fs98_ptr(buffer), 0, 0x104);
    lstrcpynA(CSTR(buffer), CSTR(path), 0x104);
    c = M8(buffer);
    while (c) {                         /* two separators in a row: a share */
        if (separator(c) && separator(M8(p + 1)))
            break;
        p = next_char(p);
        c = M8(p);
    }
    if (M8(p)) {
        p += 2;
        for (c = M8(p); c && !separator(c); c = M8(p))          /* the server */
            p = next_char(p);
        if (M8(p))
            p = next_char(p);
        for (c = M8(p); c && !separator(c); c = M8(p))          /* the share */
            p = next_char(p);
    } else {
        c = M8(buffer);
        p = buffer;
        while (c && !separator(c)) {
            p = next_char(p);
            c = M8(p);
        }
    }
    if (M8(p))
        M8(p + 1) = 0;
    fs98mfc_5572_release_buffer(root, -1);
}

#ifdef FS98_RETAIL_ABI
static void clean_string(struct fs98_world_unwind *frame)
{
    fs98mfc_800_cstring_delete(((struct cleanups *)frame)->self);
}
#endif

/* 5f40c72a: AfxFullPath */
__attribute__((noinline)) int fs98mfc_1152_full_path(fs98_addr out, fs98_addr path)
{
    char *part;
    DWORD longest, flags;
    fs98_addr root = 0;

    if (!GetFullPathNameA(CSTR(path), 0x104, CSTR(out), &part)) {
        lstrcpynA(CSTR(out), CSTR(path), 0x104);
        return 0;
    }
    fs98mfc_540_cstring(fs98_handle(&root));
    {
        CLEANUPS(frame, clean_string, fs98_handle(&root), 0);
        fs98mfc_1174_root(out, fs98_handle(&root));
        if (!GetVolumeInformationA(CSTR(root), NULL, 0, NULL, &longest, &flags, NULL, 0)) {
            LEAVE(frame);
            fs98mfc_800_cstring_delete(fs98_handle(&root));
            return 0;
        }
        if (!(flags & FS_CASE_IS_PRESERVED))
            CharUpperA(CSTR(out));
        if (!(flags & FS_UNICODE_STORED_ON_DISK)) {
            WIN32_FIND_DATAA found;
            HANDLE search = FindFirstFileA(CSTR(path), &found);

            if (search != INVALID_HANDLE_VALUE) {
                FindClose(search);
                lstrcpyA(part, found.cFileName);
            }
        }
        LEAVE(frame);
    }
    fs98mfc_800_cstring_delete(fs98_handle(&root));
    return 1;
}

void fs98mfc_1089_add_recent_file(fs98_addr self, fs98_addr path)      /* 5f40d08b */
{
    fs98_addr list = APP(self, recent_files);

    if (list) {
        char full[0x104];

        fs98mfc_1152_full_path(fs98_handle(full), path);
        list = APP(self, recent_files);
        VIRTUAL(list, 4, one_fn)(list, fs98_handle(full));
    }
}

/* --- CWinThread --- */
void fs98mfc_2020_thread_init(fs98_addr self)        /* 5f40b424 */
{
    THREAD(self, main_window) = 0;
    THREAD(self, active_window) = 0;
    THREAD(self, handle) = 0;
    THREAD(self, thread_id) = 0;
    M32(self + AT(win_thread, message) + 4) = 0;
    THREAD(self, last_message) = 0;
    GetCursorPos(fs98_ptr(self + AT(win_thread, cursor_position)));
    M32(self + 0x5c) = 0;
    THREAD(self, library_release) = 0;
    THREAD(self, auto_delete) = 1;
}

#ifdef FS98_RETAIL_ABI
static void clean_cmd_target(struct fs98_world_unwind *frame)
{
    struct fs98_world_unwind guard;

    terminate_enter(&guard);
    fs98mfc_614_cmd_target_destroy(((struct cleanups *)frame)->self);
    world_unwind_leave(&guard);
}

static void clean_thread(struct fs98_world_unwind *frame)
{
    struct fs98_world_unwind guard;

    terminate_enter(&guard);
    fs98mfc_817_thread_destroy(((struct cleanups *)frame)->self);
    world_unwind_leave(&guard);
}

static void clean_filter(struct fs98_world_unwind *frame)
{
    M32(((struct cleanups *)frame)->self) = FS98MFC_CD(notrack_vtable);
}
#endif

/* 5f40b3e7 */
__attribute__((noinline)) fs98_addr fs98mfc_565_win_thread(fs98_addr self)
{
    fs98mfc_290_cmd_target(self);
    {
        CLEANUPS(frame, clean_cmd_target, self, 0);
        M32(self) = FS98MFC_CD(thread_vtable);
        M32(self + 0x50) = 0;
        M32(self + 0x54) = 0;
        fs98mfc_2020_thread_init(self);
        LEAVE(frame);
    }
    return self;
}

/* 5f4137f2 */
__attribute__((noinline)) void fs98mfc_817_thread_destroy(fs98_addr self)
{
    fs98_addr handle;

    M32(self) = FS98MFC_CD(thread_vtable);
    handle = THREAD(self, handle);
    {
        CLEANUPS(frame, clean_cmd_target, self, 0);
        fs98_addr state;

        if (handle)
            CloseHandle(fs98_ptr(handle));
        state = fs98mfc_1169_module_thread_state();
        if (FIELD(state, module_thread_state, thread) == self)
            FIELD(state, module_thread_state, thread) = 0;
        LEAVE(frame);
    }
    fs98mfc_614_cmd_target_destroy(self);
}

void fs98mfc_2396_thread_delete(fs98_addr self)      /* 5f4184dc */
{
    if (THREAD(self, auto_delete) && self)
        VIRTUAL(self, 4, delete_fn)(self, 1);
}

/* --- CWinApp --- */
__attribute__((noinline)) fs98_addr fs98mfc_561_win_app(fs98_addr self, fs98_addr name)     /* 5f40b308 */
{
    fs98mfc_565_win_thread(self);
    {
        CLEANUPS(frame, clean_thread, self, 0);
        fs98_addr module, current;

        M32(self) = FS98MFC_CD(app_vtable);
        APP(self, app_name) = name ? fs98_handle(_strdup(CSTR(name))) : 0;
        module = FIELD(self, cmd_target, module_state);
        current = fs98mfc_3030_thread_local(module + AT(module_state, thread_state_slot), fs98mfc_2204_create_module_thread_state);
        FIELD(current, module_thread_state, thread) = self;
        THREAD(self, handle) = fs98_handle(GetCurrentThread());
        THREAD(self, thread_id) = GetCurrentThreadId();
        STATE_AT(module, app) = self;
        APP(self, instance) = 0;
        APP(self, help_path) = 0;
        APP(self, profile) = 0;
        APP(self, registry_key) = 0;
        APP(self, exe_name) = 0;
        APP(self, recent_files) = 0;
        APP(self, document_manager) = 0;
        ATOM(self, system_atom) = 0;
        ATOM(self, app_atom) = 0;
        APP(self, command_line) = 0;
        APP(self, command_info) = 0;
        APP(self, wait_count) = 0;
        APP(self, wait_cursor) = 0;
        APP(self, device_mode) = 0;
        APP(self, device_names) = 0;
        APP(self, preview_pages) = 0;
        APP(self, unload) = 0;
        APP(self, prompt_context) = 0;
        M32(self + 0xbc) = 0x200;
        LEAVE(frame);
    }
    return self;
}

__attribute__((noinline)) void fs98mfc_815_win_app_destroy(fs98_addr self)       /* 5f413cb4 */
{
    fs98_addr object, state;

    M32(self) = FS98MFC_CD(app_vtable);
    object = APP(self, document_manager);
    {
        CLEANUPS(frame, clean_thread, self, 0);
        uint16_t atom;

        if (object)
            VIRTUAL(object, 4, delete_fn)(object, 1);
        object = APP(self, recent_files);
        if (object)
            VIRTUAL(object, 0x14, delete_fn)(object, 1);
        state = fs98mfc_1168_module_state();
        if (!M8(state + AT(module_state, is_dll))) {
            object = CD_CELL(static_object);
            if (object) {
                VIRTUAL(object, 4, delete_fn)(object, 1);
                CD_CELL(static_object) = 0;
            }
            object = CD_CELL(static_doc_manager);
            if (object) {
                VIRTUAL(object, 4, delete_fn)(object, 1);
                CD_CELL(static_doc_manager) = 0;
            }
        }
        object = APP(self, device_mode);
        if (object)
            fs98mfc_1178_global_free(object);
        object = APP(self, device_names);
        if (object)
            fs98mfc_1178_global_free(object);
        atom = ATOM(self, app_atom);
        if (atom)
            GlobalDeleteAtom(atom);
        atom = ATOM(self, system_atom);
        if (atom)
            GlobalDeleteAtom(atom);
        object = APP(self, command_info);
        if (object)
            VIRTUAL(object, 4, delete_fn)(object, 1);
        state = FIELD(self, cmd_target, module_state);
        {
            fs98_addr named = STATE_AT(state, app_name);

            if (named == APP(self, app_name))
                STATE_AT(state, app_name) = 0;
        }
        if (STATE_AT(state, app) == self)
            STATE_AT(state, app) = 0;
        free(CSTR(APP(self, app_name)));
        free(CSTR(APP(self, registry_key)));
        free(CSTR(APP(self, exe_name)));
        free(CSTR(APP(self, help_path)));
        free(CSTR(APP(self, profile)));
        LEAVE(frame);
    }
    fs98mfc_817_thread_destroy(self);
}

int fs98mfc_3922_init_application(fs98_addr self)      /* 5f40b932 */
{
    fs98_addr manager = CD_CELL(static_doc_manager);

    if (manager) {
        if (!APP(self, document_manager))
            APP(self, document_manager) = manager;
        CD_CELL(static_doc_manager) = 0;
    }
    manager = APP(self, document_manager);
    if (manager)
        VIRTUAL(manager, 0x14, one_fn)(manager, 0);
    else
        CD_CELL(no_document_manager) = 0;
    return 1;
}

/* 5f413bd0: the profile is saved unless a shell command 5 (or a DLL's application) */
uint32_t fs98mfc_2725_exit_instance(fs98_addr self)
{
    fs98_addr command = APP(self, command_info), unload;

    if (!command || M32(command + 0x10) != 5)
        if (!M8(fs98mfc_1168_module_state() + AT(module_state, is_dll)))
            fs98mfc_5750_save_profile(self);
    unload = APP(self, unload);
    if (unload)
        fs98_call(unload, void_fn)();
    return M32(self + AT(win_thread, message) + 8);       /* the last message's wParam */
}

/* 5f413c06 */
void fs98mfc_5750_save_profile(fs98_addr self)
{
    fs98_addr files = APP(self, recent_files);

    if (files)
        VIRTUAL(files, 0x10, self_fn)(files);
    if (APP(self, preview_pages)) {
        fs98_addr app = STATE_AT(fs98mfc_1168_module_state(), app);

        fs98mfc_6402_write_profile_int(self, fs98_handle("Settings"), fs98_handle("PreviewPages"), APP(app, preview_pages));
    }
}

void fs98mfc_2554_wait_cursor(fs98_addr self, int32_t change)       /* 5f40611d */
{
    fs98mfc_1196_lock(2);
    APP(self, wait_count) += change;
    if ((int32_t)APP(self, wait_count) > 0) {
        HCURSOR previous = SetCursor(fs98_ptr(CD_CELL(wait_cursor_handle)));

        if (change > 0 && APP(self, wait_count) == 1)
            APP(self, wait_cursor) = fs98_handle(previous);
    } else {
        fs98_addr previous = APP(self, wait_cursor);

        APP(self, wait_count) = 0;
        SetCursor(fs98_ptr(previous));
    }
    fs98mfc_1569_unlock(2);
}

fs98_addr fs98mfc_3738_app_class(void)       /* 5f475803 */
{
    return FS98MFC_CD(app_class);
}

uint32_t fs98mfc_3953_one(void)      /* 5f47573b */
{
    return 1;
}

uint32_t fs98mfc_4486_dde_command(fs98_addr self, fs98_addr command)     /* 5f46ab4d */
{
    fs98_addr manager = APP(self, document_manager);

    return manager ? VIRTUAL(manager, 0x38, one_fn)(manager, command) : 0;
}

uint32_t fs98mfc_5199_open_document(fs98_addr self, fs98_addr name)      /* 5f40c9cf */
{
    fs98_addr manager = APP(self, document_manager);

    return VIRTUAL(manager, 0x24, one_fn)(manager, name);
}

uint32_t fs98mfc_5731_save_all(fs98_addr self)      /* 5f4134f0 */
{
    fs98_addr manager = APP(self, document_manager);

    return manager ? VIRTUAL(manager, 0x28, self_fn)(manager) : 1;
}

void fs98mfc_6375_win_help(fs98_addr self, uint32_t data, uint32_t command)       /* 5f461a9a */
{
    fs98_addr window = fs98mfc_4029fb_main_window(), handle;

    APP(self, prompt_context) = 0;
    handle = FIELD(window, wnd, window);
    PostMessageA(fs98_ptr(handle), 0x36a, 0, 0);
    VIRTUAL(window, 0x74, two_fn)(window, data, command);
}

/* --- profile and registry --- */
/* 5f409e97: HKCU\Software\<key>\<profile>, opened and made */
fs98_addr fs98mfc_2890_registry_key(fs98_addr self)
{
    fs98_addr software = 0, company = 0, application = 0;
    DWORD made;

    if (!((open_key_fn *)fs98_ptr(CD_CELL(reg_open_key)))(0x80000001u, "Software", 0, 0x2001f, &software)) {
        fs98_addr name = APP(self, registry_key);

        if (!((create_key_fn *)fs98_ptr(CD_CELL(reg_create_key)))(software, name, 0, 0, 0, 0x2001f, NULL, &company, &made)) {
            name = APP(self, profile);
            ((create_key_fn *)fs98_ptr(CD_CELL(reg_create_key)))(company, name, 0, 0, 0, 0x2001f, NULL, &application, &made);
        }
    }
    if (software)
        ((close_key_fn *)fs98_ptr(CD_CELL(reg_close_key)))(software);
    if (company)
        ((close_key_fn *)fs98_ptr(CD_CELL(reg_close_key)))(company);
    return application;
}

/* 5f409e51 */
fs98_addr fs98mfc_3761_section_key(fs98_addr self, fs98_addr section)
{
    fs98_addr key, result = 0;
    DWORD made;

    key = fs98mfc_2890_registry_key(self);
    if (!key)
        return 0;
    ((create_key_fn *)fs98_ptr(CD_CELL(reg_create_key)))(key, section, 0, 0, 0, 0x2001f, NULL, &result, &made);
    ((close_key_fn *)fs98_ptr(CD_CELL(reg_close_key)))(key);
    return result;
}

/* 5f418c1b: the registry if the application has a registry key, else the profile file */
int fs98mfc_6402_write_profile_int(fs98_addr self, fs98_addr section, fs98_addr entry, uint32_t value)
{
    char text[0x10];
    fs98_addr profile;

    if (APP(self, registry_key)) {
        fs98_addr key = fs98mfc_3761_section_key(self, section);
        LONG failed;

        if (!key)
            return 0;
        failed = ((set_value_fn *)fs98_ptr(CD_CELL(reg_set_value)))(key, entry, 0, REG_DWORD, &value, 4);
        ((close_key_fn *)fs98_ptr(CD_CELL(reg_close_key)))(key);
        return !failed;
    }
    wsprintfA(text, "%d", value);
    profile = APP(self, profile);
    return WritePrivateProfileStringA(CSTR(section), CSTR(entry), text, CSTR(profile));
}

/* --- start-up and exit --- */
/* 5f40b507: the handles and names of the application. No test for a path without a '.', as retail. */
void fs98mfc_5923_set_handles(fs98_addr self)
{
    struct { char path[0x104], title[0x104]; } name;      /* one after the other, as in retail's frame */
    char resource[0x100];
    fs98_addr state = FIELD(self, cmd_target, module_state), value;
    uint8_t *dot;

    value = APP(self, instance);
    STATE_AT(state, instance) = value;
    value = APP(self, instance);
    STATE_AT(state, resources) = value;
    GetModuleFileNameA(fs98_ptr(APP(self, instance)), name.path, 0x104);
    dot = _mbsrchr((const uint8_t *)name.path, '.');
    *dot = 0;
    fs98mfc_1160_file_title(fs98_handle(name.path), fs98_handle(name.title), 0x104);
    if (!APP(self, exe_name))
        APP(self, exe_name) = fs98_handle(_strdup(name.title));
    if (!APP(self, app_name)) {
        const char *source = resource;

        if (!fs98mfc_1194_load_string(0xe000, fs98_handle(resource), 0x100))
            source = CSTR(APP(self, exe_name));
        APP(self, app_name) = fs98_handle(_strdup(source));
    }
    value = APP(self, app_name);
    STATE_AT(state, app_name) = value;
    if (!APP(self, help_path)) {
        lstrcpyA((char *)dot, ".HLP");
        APP(self, help_path) = fs98_handle(_strdup(name.path));
        *dot = 0;
    }
    if (!APP(self, profile)) {
        lstrcatA(name.title, ".INI");
        APP(self, profile) = fs98_handle(_strdup(name.title));
    }
}

fs98_addr fs98mfc_2191_create_filter_state(void)     /* 5f40b906 */
{
    fs98_addr self = fs98mfc_824_alloc_zeroed(0x30);

    if (self)
        M32(self) = FS98MFC_CD(filter_state_vtable);
    return self;
}

fs98_addr fs98mfc_2201_create_filter_data(void)      /* 5f40b91c */
{
    fs98_addr self = fs98mfc_824_alloc_zeroed(4);

    if (self)
        M32(self) = FS98MFC_CD(filter_data_vtable);
    return self;
}

void fs98mfc_1184_install_filter(void)       /* 5f40b8ae: nothing in a DLL */
{
    fs98_addr thread, object;
    DWORD id;

    if (M8(fs98mfc_1168_module_state() + AT(module_state, is_dll)))
        return;
    thread = fs98mfc_1176_thread_state();
    id = GetCurrentThreadId();
    FIELD(thread, thread_state, message_hook) =
        fs98_handle(SetWindowsHookExA(WH_MSGFILTER, (HOOKPROC)fs98_ptr(FS98MFC_CD(message_filter)), NULL, id));
    object = fs98mfc_3028_process_local(FS98MFC_CD(filter_state_cell), fs98mfc_2191_create_filter_state);
    if (M32(object + 0x14)) {
        fs98_addr instance = STATE_AT(fs98mfc_1168_module_state(), instance);

        fs98_call(M32(object + 0x14), instance_fn)(instance);
    }
    fs98mfc_3030_thread_local(FS98MFC_CD(filter_data_cell), fs98mfc_2201_create_filter_data);
}

int fs98mfc_1575_win_init(fs98_addr instance, fs98_addr previous, fs98_addr command_line, int32_t show)     /* 5f40b4a4 */
{
    fs98_addr state, app;

    SetErrorMode(SetErrorMode(0) | 0x8001);
    state = fs98mfc_1168_module_state();
    STATE_AT(state, instance) = instance;
    STATE_AT(state, resources) = instance;
    app = STATE_AT(fs98mfc_1168_module_state(), app);
    if (app) {
        APP(app, instance) = instance;
        APP(app, previous_instance) = previous;
        APP(app, command_line) = command_line;
        APP(app, show_command) = show;
        fs98mfc_5923_set_handles(app);
    }
    if (!M8(fs98mfc_1168_module_state() + AT(module_state, is_dll)))
        fs98mfc_1184_install_filter();
    return 1;
}

int fs98mfc_2442_delete_temporary(fs98_addr self)     /* 5f422183: a window of this module state is destroyed and deleted */
{
    fs98_addr state = fs98mfc_1168_module_state(), vtable;
    int mine = state == FIELD(self, cmd_target, module_state);

    if (mine) {
        vtable = M32(self);
        fs98_call(M32(vtable + 0x60), self_fn)(self);
        if (self)
            fs98_call(M32(vtable + 4), delete_fn)(self, 1);
    }
    return mine;
}

void fs98mfc_1577_win_term(void)     /* 5f413c27 */
{
    fs98_addr state = fs98mfc_1168_module_state(), list, app, thread, window;

    fs98mfc_1196_lock(1);
    list = state + AT(module_state, unregister_list);
    {
        fs98_addr name = list;

        while (M8(name)) {
            fs98_addr end = fs98_handle(_mbschr(fs98_ptr(name), '\n')), instance;

            M8(end) = 0;
            instance = STATE_AT(fs98mfc_1168_module_state(), instance);
            UnregisterClassA(CSTR(name), fs98_ptr(instance));
            name = end + 1;
        }
    }
    M8(list) = 0;
    fs98mfc_1569_unlock(1);
    app = STATE_AT(fs98mfc_1168_module_state(), app);
    if (app) {
        fs98_addr release = THREAD(app, library_release);

        if (release)
            fs98_call(release, release_library_fn)(1, 0);
    }
    thread = fs98mfc_1176_thread_state();
    window = FIELD(thread, thread_state, tooltip);
    if (window && fs98mfc_2442_delete_temporary(window))
        FIELD(thread, thread_state, tooltip) = 0;
    if (!M8(fs98mfc_1168_module_state() + AT(module_state, is_dll))) {
        fs98_addr hook = FIELD(thread, thread_state, message_hook);

        if (hook) {
            UnhookWindowsHookEx(fs98_ptr(hook));
            FIELD(thread, thread_state, message_hook) = 0;
        }
        hook = FIELD(thread, thread_state, cbt_hook);
        if (hook) {
            UnhookWindowsHookEx(fs98_ptr(hook));
            FIELD(thread, thread_state, cbt_hook) = 0;
        }
    }
}

int fs98mfc_1576_win_main(fs98_addr instance, fs98_addr previous, fs98_addr command_line, int32_t show)     /* 5f40b84a */
{
    int result = -1;
    fs98_addr app = STATE_AT(fs98mfc_1168_module_state(), app);

    if (fs98mfc_1575_win_init(instance, previous, command_line, show)) {
        fs98_addr vtable = M32(app);

        if (fs98_call(M32(vtable + 0x8c), self_fn)(app)) {            /* InitApplication */
            if (fs98_call(M32(vtable + 0x58), self_fn)(app))          /* InitInstance */
                result = fs98_call(M32(vtable + 0x5c), self_fn)(app);           /* Run */
            else {
                fs98_addr window = THREAD(app, main_window);

                if (window)
                    VIRTUAL(window, FS98MFC_WND_DESTROY_WINDOW, self_fn)(window);
                result = fs98_call(M32(vtable + 0x70), self_fn)(app);           /* ExitInstance */
            }
        }
    }
    fs98mfc_1577_win_term();
    return result;
}

/* --- the two objects the hook installer makes, and the global handles --- */
__attribute__((noinline)) void fs98mfc_585_filter_state_destroy(fs98_addr self)      /* 5f414200 */
{
    fs98_addr release, library;

    M32(self) = FS98MFC_CD(filter_state_vtable);
    {
        CLEANUPS(frame, clean_filter, self, 0);
        release = M32(self + 0x10);
        if (release)
            fs98_call(release, instance_fn)(0);
        library = M32(self + 8);
        if (library)
            FreeLibrary(fs98_ptr(library));
        LEAVE(frame);
    }
    M32(self) = FS98MFC_CD(notrack_vtable);
}

__attribute__((noinline)) void fs98mfc_586_filter_data_destroy(fs98_addr self)       /* 5f413b3f */
{
    fs98_addr state;

    M32(self) = FS98MFC_CD(filter_data_vtable);
    state = CD_CELL(filter_state_cell);
    {
        CLEANUPS(frame, clean_filter, self, 0);
        if (state) {
            fs98_addr release = M32(state + 0x18);

            if (release)
                fs98_call(release, void_fn)();
        }
        LEAVE(frame);
    }
    M32(self) = FS98MFC_CD(notrack_vtable);
}

/* 5f4188f1: a global handle unlocked as often as it is locked, then freed */
uint32_t fs98mfc_1178_global_free(fs98_addr handle)
{
    uint32_t locks;

    if (!handle)
        return 0;
    for (locks = GlobalFlags(fs98_ptr(handle)) & 0xff; locks; locks--)
        GlobalUnlock(fs98_ptr(handle));
    return fs98_handle(GlobalFree(fs98_ptr(handle)));
}

/* --- deleting destructors: bit 0 of `flags` frees --- */
#define DELETING(name, destroy, release)                        \
    fs98_addr name(fs98_addr self, uint32_t flags)              \
    {                                                           \
        destroy(self);                                          \
        if (flags & 1)                                          \
            release(self);                                      \
        return self;                                            \
    }
DELETING(fs98mfc_delete_filter_data, fs98mfc_586_filter_data_destroy, fs98mfc_826_local_delete)
DELETING(fs98mfc_delete_filter_state, fs98mfc_585_filter_state_destroy, fs98mfc_826_local_delete)
DELETING(fs98mfc_delete_win_thread, fs98mfc_817_thread_destroy, fs98mfc_825_delete)
DELETING(fs98mfc_delete_win_app, fs98mfc_815_win_app_destroy, fs98mfc_825_delete)
