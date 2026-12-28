/* Our MFC42.DLL at work (docs/modules/mfc42.md): each ordinal of a finished slice is ours, every other the CD copy's address, the retail DLLs bind through them,
 * and a string, a window and a throw work. Run from a folder with MFC42.DLL, MFC42CD.DLL, SIMSUI.DLL and English\ (tools/ofs
 * mfc42fwd-run). Exit 1 if a check fails. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define THISCALL __attribute__((thiscall))
#define ORDINALS 240
#define OURS 76                 /* the ordinals of the finished slices: 2.3a, 2.3b, 2.4a, 2.4b and 2.4c */
#define THROW_MSVC 0xe06d7363u

static HMODULE s_ours, s_cd;
static int s_failures;

static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    fflush(stdout);
    s_failures += !ok;
}

static void *ordinal(HMODULE module, uint32_t number)
{
    return (void *)GetProcAddress(module, (const char *)number);
}

static void *directory(HMODULE module, int index)
{
    uint8_t *base = (uint8_t *)module;
    IMAGE_NT_HEADERS *headers = (void *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    return base + headers->OptionalHeader.DataDirectory[index].VirtualAddress;
}

static void check_addresses(void)
{
    IMAGE_EXPORT_DIRECTORY *exports = directory(s_ours, IMAGE_DIRECTORY_ENTRY_EXPORT);
    uint32_t *addresses = (void *)((uint8_t *)s_ours + exports->AddressOfFunctions);
    uint32_t i, count = 0, ours = 0, wrong = 0;

    for (i = 0; i < exports->NumberOfFunctions; i++)
        if (addresses[i]) {
            void *address = ordinal(s_ours, exports->Base + i);
            int inside = (uint8_t *)address >= (uint8_t *)s_ours && (uint8_t *)address < (uint8_t *)s_ours + 0x100000;
            count++;
            ours += inside;
            wrong += !address || (!inside && address != ordinal(s_cd, exports->Base + i));
        }
    printf("      %lu ordinals: %lu the CD copy's, %lu ours, %lu neither\n", (unsigned long)count, (unsigned long)(count - ours - wrong),
           (unsigned long)ours, (unsigned long)wrong);
    check(count == ORDINALS && ours == OURS && !wrong, "164 addresses, data included, are the CD copy's and 76 are ours");
    check(!ordinal(s_ours, 257) && ordinal(s_cd, 257), "an ordinal FS98 does not import is absent");
}

static void check_bindings(const char *name)
{
    HMODULE module = LoadLibraryA(name);
    IMAGE_IMPORT_DESCRIPTOR *import;
    uint32_t count = 0, wrong = 0;
    char what[80];

    if (module)
        for (import = directory(module, IMAGE_DIRECTORY_ENTRY_IMPORT); import->Name; import++) {
            uint32_t *names = (void *)((uint8_t *)module + import->OriginalFirstThunk);
            void **slots = (void *)((uint8_t *)module + import->FirstThunk);
            if (lstrcmpiA((char *)module + import->Name, "MFC42.DLL"))
                continue;
            for (; *names; names++, slots++, count++)
                wrong += !(*names >> 31) || *slots != ordinal(s_ours, *names & 0xffff);
        }
    snprintf(what, sizeof what, "%s: %lu MFC42 imports, %lu not our DLL's export", name, (unsigned long)count, (unsigned long)wrong);
    check(module && count && !wrong, what);
    check(module && FreeLibrary(module), "it unloads");
}

static void check_window(void)
{
    void *window[16] = {0};         /* a CWnd is 0x40 bytes, its HWND at +0x20 */
    void *string = NULL;
    RECT rect = {0, 0, 50, 50};
    HWND handle;
    int made;

    ((void *(THISCALL *)(void *))ordinal(s_ours, 540))(&string);
    made = ((int (THISCALL *)(void *, uint32_t))ordinal(s_ours, 4160))(&string, 0xf108);
    check(made && *(char *)string, "CString::LoadString finds the CD copy's resource 0xf108");

    ((void *(THISCALL *)(void *))ordinal(s_ours, 567))(window);
    made = ((int (THISCALL *)(void *, const char *, const char *, uint32_t, const RECT *, void *, uint32_t, void *))ordinal(s_ours, 2124))(
        window, "STATIC", "x", WS_POPUP, &rect, NULL, 0, NULL);
    handle = window[8];
    check(made && IsWindow(handle), "CWnd::Create makes a window");
    check(((void *(__stdcall *)(HWND))ordinal(s_ours, 2864))(handle) == window, "CWnd::FromHandle returns its object");
    ((void (THISCALL *)(void *, const char *))ordinal(s_ours, 6199))(window, "title");
    ((void (THISCALL *)(void *, void *))ordinal(s_ours, 3874))(window, &string);
    check(!strcmp(string, "title"), "SetWindowText and GetWindowText");
    made = ((int (THISCALL *)(void *))ordinal(s_ours, 2446))(window);
    check(made && !window[8] && !IsWindow(handle), "CWnd::DestroyWindow");
    ((void (THISCALL *)(void *))ordinal(s_ours, 800))(&string);
}

static void *s_previous;
static void *s_jump[5];
static uint32_t s_code;
static char s_types[256];

static EXCEPTION_DISPOSITION __cdecl catch_throw(EXCEPTION_RECORD *record, void *frame, CONTEXT *context, void *dispatcher)
{
    (void)context; (void)dispatcher;
    if (record->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND))
        return ExceptionContinueSearch;
    s_code = record->ExceptionCode;
    if (s_code == THROW_MSVC && record->NumberParameters == 3) {
        uint32_t *types = (uint32_t *)((uint32_t *)record->ExceptionInformation[2])[3];     /* ThrowInfo's catchable types */
        uint32_t i;
        for (i = 0; i < types[0]; i++) {
            strncat(s_types, (char *)((uint32_t *)types[1 + i])[1] + 8, sizeof s_types - strlen(s_types) - 2);
            strcat(s_types, " ");
        }
    }
    RtlUnwind(frame, 0, record, 0);
    __asm__ volatile("movl %0, %%fs:0" : : "r"(s_previous) : "memory");
    __builtin_longjmp(s_jump, 1);
}

static void __attribute__((noinline)) check_throw(void)
{
    struct { void *previous, *handler; } catcher;
    uint8_t dc[0x54];
    void *window[16] = {0};
    volatile int returned = 0;

    ((void *(THISCALL *)(void *))ordinal(s_ours, 567))(window);
    __asm__ volatile("movl %%fs:0, %0" : "=r"(s_previous));
    if (!__builtin_setjmp(s_jump)) {
        catcher.previous = s_previous;
        catcher.handler = catch_throw;
        __asm__ volatile("movl %0, %%fs:0" : : "r"(&catcher) : "memory");
        ((void *(THISCALL *)(void *, void *))ordinal(s_ours, 470))(dc, window);     /* CPaintDC on no window: BeginPaint fails */
        __asm__ volatile("movl %0, %%fs:0" : : "r"(s_previous) : "memory");
        returned = 1;
    }
    printf("      code %08lx types %s\n", (unsigned long)s_code, s_types);
    check(!returned && s_code == THROW_MSVC && strstr(s_types, ".PAVCException@@"), "a throw arrives with its types");
}

int main(void)
{
    static const char *const s_retail[] = {"SIMSUI.DLL", "English\\Alerts.DLL", "English\\Flights.DLL", "English\\Help.DLL",
        "English\\mpdialog.dll", "English\\Options.DLL", "English\\Sim.DLL", "English\\Views.DLL", "English\\World.DLL"};
    uint32_t i;

    s_ours = LoadLibraryA("MFC42.DLL");
    s_cd = GetModuleHandleA("MFC42CD.DLL");
    printf("      MFC42.DLL %p, MFC42CD.DLL %p\n", (void *)s_ours, (void *)s_cd);
    check((uint32_t)s_ours == 0x5f300000 && (uint32_t)s_cd == 0x5f400000, "ours and the CD's are loaded, each at its base");
    if (s_ours && s_cd) {
        check_addresses();
        for (i = 0; i < sizeof s_retail / sizeof *s_retail; i++)
            check_bindings(s_retail[i]);
        check_window();
        check_throw();
    }
    printf("mfc42fwd: %d failures\n", s_failures);
    return s_failures != 0;
}
