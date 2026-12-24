/* A test-only MFC42.DLL: the ordinals of mfcdiff's table are "ours", each a plain function that hands the call to the CD's copy, behind an
 * adapter as the slices will write them (docs/modules/mfc42.md). It shows that the harness reaches ours; tools/mfc_breaks.py breaks
 * it, one edit at a time. Nothing here is built into bin/MFC42.DLL. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include "../../src/platform/mfc/fs98mfc_layout.h"
#include "../../src/platform/mfc/fs98mfc_count.h"

#define THISCALL __attribute__((thiscall))
#define CD(ordinal) extern __declspec(dllimport) uint8_t fs98_mfc42cd_##ordinal[]
#define CALL(ordinal, type) ((type)(uint32_t)fs98_mfc42cd_##ordinal)
CD(537); CD(540); CD(567); CD(800); CD(818); CD(860); CD(924); CD(941); CD(1168); CD(2864); CD(3030); CD(4083);

uint32_t fs98mfc_calls[FS98MFC_ORDINALS];
const uint16_t fs98mfc_replaced[] = {537, 540, 567, 800, 818, 860, 924, 941, 1168, 2864, 4083, 0};
uint32_t fs98mfc_aid[3];        /* filled by the harness: retail's image, an allocation of retail's, our side's no-access page */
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
