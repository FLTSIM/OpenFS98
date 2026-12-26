/* A test-only MFC42.DLL: the ordinals of mfcdiff's table are "ours", each a plain function that hands the call to the CD's copy, behind an
 * adapter as the slices will write them (docs/modules/mfc42.md). It shows that the harness reaches ours; tools/mfc_breaks.py breaks
 * it, one edit at a time. Nothing here is built into bin/MFC42.DLL. With -DFS98MFC_REAL the ordinals of mode `real` are ours instead. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include "../../src/platform/mfc/fs98mfc_layout.h"
#include "../../src/platform/mfc/fs98mfc_count.h"

#define THISCALL __attribute__((thiscall))
#define CD(ordinal) extern __declspec(dllimport) uint8_t fs98_mfc42cd_##ordinal[]
#define CALL(ordinal, type) ((type)(uint32_t)fs98_mfc42cd_##ordinal)
CD(537); CD(540); CD(567); CD(800); CD(818); CD(860); CD(924); CD(941); CD(1168); CD(2864); CD(3030); CD(4083); CD(470); CD(2124); CD(2446); CD(3874); CD(6199); CD(6374);

uint32_t fs98mfc_calls[FS98MFC_ORDINALS];
#ifdef FS98MFC_REAL
const uint16_t fs98mfc_replaced[] = {470, 2124, 2446, 3874, 6199, 6374, 0};
#else
const uint16_t fs98mfc_replaced[] = {537, 540, 567, 800, 818, 860, 924, 941, 1168, 2864, 4083, 0};
#endif
uint32_t fs98mfc_aid[5];        /* from the harness: retail's image and an allocation, our side's no-access page, scratch, #6374's record */
#define CD_IMAGE ((uint32_t)fs98_mfc42cd_1168 - 0x1083)
#define M32(address) (*(volatile uint32_t *)(address))

/* --- ours, `self` first --- */
static uint32_t fs98mfc_540_cstring(uint32_t self)
{
    uint32_t result = CALL(540, uint32_t (THISCALL *)(uint32_t))(self);
    return result;
}

static uint32_t fs98mfc_537_cstring_text(uint32_t self, uint32_t text)
{
    uint32_t result = CALL(537, uint32_t (THISCALL *)(uint32_t, uint32_t))(self, text);
    return result;
}

static uint32_t fs98mfc_860_cstring_assign_text(uint32_t self, uint32_t text)
{
    uint32_t result = CALL(860, uint32_t (THISCALL *)(uint32_t, uint32_t))(self, text);
    return result;
}

static uint32_t fs98mfc_941_cstring_append_text(uint32_t self, uint32_t text)
{
    uint32_t result = CALL(941, uint32_t (THISCALL *)(uint32_t, uint32_t))(self, text);
    return result;
}

static void fs98mfc_800_cstring_delete(uint32_t self)
{
    CALL(800, void (THISCALL *)(uint32_t))(self);
}

static uint32_t fs98mfc_924_cstring_plus_text(uint32_t to, uint32_t string, uint32_t text)
{
    uint32_t result = CALL(924, uint32_t (__stdcall *)(uint32_t, uint32_t, uint32_t))(to, string, text);
    return result;
}

static uint32_t fs98mfc_567_wnd(uint32_t self)
{
    uint32_t result = CALL(567, uint32_t (THISCALL *)(uint32_t))(self);
    return result;
}

static void fs98mfc_818_wnd_delete(uint32_t self)
{
    CALL(818, void (THISCALL *)(uint32_t))(self);
}

static uint32_t fs98mfc_1168_module_state(void)
{
    uint32_t result = CALL(1168, uint32_t (__stdcall *)(void))();
    return result;
}

static uint32_t fs98mfc_4083_is_kind_of(uint32_t self, uint32_t record)
{
    uint32_t result = CALL(4083, uint32_t (THISCALL *)(uint32_t, uint32_t))(self, record);
    return result;
}

static uint32_t fs98mfc_2864_wnd_from_handle(uint32_t window)
{
    uint32_t result = CALL(2864, uint32_t (__stdcall *)(uint32_t))(window);
    return result;
}

#ifdef FS98MFC_REAL
static uint32_t fs98mfc_2124_wnd_create(uint32_t self, uint32_t class_name, uint32_t name, uint32_t style, uint32_t rect, uint32_t parent, uint32_t id, uint32_t context)
{
    uint32_t result = CALL(2124, uint32_t (THISCALL *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(
                          self, class_name, name, style, rect, parent, id, context);
    return result;
}

static void fs98mfc_6199_set_window_text(uint32_t self, uint32_t text)
{
    CALL(6199, void (THISCALL *)(uint32_t, uint32_t))(self, text);
}

static void fs98mfc_3874_get_window_text(uint32_t self, uint32_t string)
{
    CALL(3874, void (THISCALL *)(uint32_t, uint32_t))(self, string);
}

static uint32_t fs98mfc_2446_destroy_window(uint32_t self)
{
    uint32_t result = CALL(2446, uint32_t (THISCALL *)(uint32_t))(self);
    return result;
}

static uint32_t fs98mfc_6374_window_proc(uint32_t self, uint32_t message, uint32_t wparam, uint32_t lparam)
{
    uint32_t *got = (uint32_t *)fs98mfc_aid[4];     /* in the harness's memory: a count, then receiver and message */

    if (got[0] < 8) {
        got[1 + 2 * got[0]] = self;
        got[2 + 2 * got[0]] = message;
        got[0]++;
    }
    uint32_t result = CALL(6374, uint32_t (THISCALL *)(uint32_t, uint32_t, uint32_t, uint32_t))(self, message, wparam, lparam);
    return result;
}

/* A handler around #470's call sees the exception record before the frame that catches it: the breaks of a throw change it there */
static void amend_throw(EXCEPTION_RECORD *record)
{
    (void)record;
}

static EXCEPTION_DISPOSITION __cdecl amend(EXCEPTION_RECORD *record, void *frame, CONTEXT *context, void *dispatcher)
{
    (void)frame;
    (void)context;
    (void)dispatcher;
    if (record->ExceptionCode == 0xe06d7363 && !(record->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)))
        amend_throw(record);
    return ExceptionContinueSearch;
}

static uint32_t fs98mfc_470_paint_dc(uint32_t self, uint32_t wnd)
{
    struct { void *previous, *handler; } frame;
    uint32_t result;

    frame.handler = (void *)amend;
    __asm__ volatile("movl %%fs:0, %0" : "=r"(frame.previous));
    __asm__ volatile("movl %0, %%fs:0" : : "r"(&frame) : "memory");
    result = CALL(470, uint32_t (THISCALL *)(uint32_t, uint32_t))(self, wnd);
    __asm__ volatile("movl %0, %%fs:0" : : "r"(frame.previous) : "memory");
    return result;
}

uint32_t THISCALL fs98mfc_export_2124(uint32_t self, uint32_t class_name, uint32_t name, uint32_t style, uint32_t rect, uint32_t parent, uint32_t id,
                                      uint32_t context)
{
    MFC_ENTRY(2124);
    return fs98mfc_2124_wnd_create(self, class_name, name, style, rect, parent, id, context);
}
void THISCALL fs98mfc_export_6199(uint32_t self, uint32_t text) { MFC_ENTRY(6199); fs98mfc_6199_set_window_text(self, text); }
void THISCALL fs98mfc_export_3874(uint32_t self, uint32_t string) { MFC_ENTRY(3874); fs98mfc_3874_get_window_text(self, string); }
uint32_t THISCALL fs98mfc_export_2446(uint32_t self) { MFC_ENTRY(2446); return fs98mfc_2446_destroy_window(self); }
uint32_t THISCALL fs98mfc_export_6374(uint32_t self, uint32_t message, uint32_t wparam, uint32_t lparam)
{
    MFC_ENTRY(6374);
    return fs98mfc_6374_window_proc(self, message, wparam, lparam);
}
uint32_t THISCALL fs98mfc_export_470(uint32_t self, uint32_t wnd) { MFC_ENTRY(470); return fs98mfc_470_paint_dc(self, wnd); }
#endif

/* --- the exports --- */
uint32_t THISCALL fs98mfc_export_540(uint32_t self) { MFC_ENTRY(540); return fs98mfc_540_cstring(self); }
uint32_t THISCALL fs98mfc_export_537(uint32_t self, uint32_t text) { MFC_ENTRY(537); return fs98mfc_537_cstring_text(self, text); }
uint32_t THISCALL fs98mfc_export_860(uint32_t self, uint32_t text) { MFC_ENTRY(860); return fs98mfc_860_cstring_assign_text(self, text); }
uint32_t THISCALL fs98mfc_export_941(uint32_t self, uint32_t text) { MFC_ENTRY(941); return fs98mfc_941_cstring_append_text(self, text); }
void THISCALL fs98mfc_export_800(uint32_t self) { MFC_ENTRY(800); fs98mfc_800_cstring_delete(self); }
uint32_t __stdcall fs98mfc_export_924(uint32_t to, uint32_t string, uint32_t text) { MFC_ENTRY(924); return fs98mfc_924_cstring_plus_text(to, string, text); }
uint32_t THISCALL fs98mfc_export_567(uint32_t self) { MFC_ENTRY(567); return fs98mfc_567_wnd(self); }
void THISCALL fs98mfc_export_818(uint32_t self) { MFC_ENTRY(818); fs98mfc_818_wnd_delete(self); }
uint32_t __stdcall fs98mfc_export_1168(void) { MFC_ENTRY(1168); return fs98mfc_1168_module_state(); }
uint32_t THISCALL fs98mfc_export_4083(uint32_t self, uint32_t record) { MFC_ENTRY(4083); return fs98mfc_4083_is_kind_of(self, record); }
uint32_t __stdcall fs98mfc_export_2864(uint32_t window) { MFC_ENTRY(2864); return fs98mfc_2864_wnd_from_handle(window); }

int __stdcall DllMain(void *instance, uint32_t reason, void *reserved)
{
    (void)instance;
    (void)reason;
    (void)reserved;
    (void)fs98_mfc42cd_3030;            /* the thread state's accessor, for one of the breaks */
    return 1;
}
