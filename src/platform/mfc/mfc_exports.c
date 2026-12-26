/* The retail boundary of the replaced ordinals (Story 2.3a): `this` in ecx, the callee removes its arguments, but #823, #825,
 * #2817 and #2818 are cdecl; a hidden result comes first on the stack and returns in eax. Each counts its calls in a count build
 * (-DFS98MFC_COUNT), which also writes the reach file and lists the internals for tools/difftest/mfcdiff.c. */
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "fs98mfc_count.h"
#include "mfc_cstring.h"
#include "mfc_memory.h"

#ifdef FS98_RETAIL_ABI
#include <stdarg.h>

#define THISCALL __attribute__((thiscall))

#ifdef FS98MFC_COUNT
#include "mfc_reach.h"
uint32_t fs98mfc_calls[FS98MFC_ORDINALS];
const uint16_t fs98mfc_replaced[] = {535, 537, 540, 800, 823, 825, 858, 860, 924, 925, 939, 940, 941, 1187, 2614, 2763, 2764, 2784,
                                     2817, 2818, 2915, 4129, 4160, 4277, 4278, 4317, 5572, 5710, 0};
/* one atomic count, so that two threads neither lose a call nor both write the first one */
#define ENTER(ordinal) do { if (__atomic_add_fetch(&fs98mfc_calls[ordinal], 1, __ATOMIC_SEQ_CST) == 1) fs98mfc_reach_line(ordinal); } while (0)
#else
#define ENTER(ordinal) MFC_ENTRY(ordinal)
#endif

fs98_addr THISCALL fs98mfc_export_535(fs98_addr self, fs98_addr source) { ENTER(535); return fs98mfc_535_cstring_copy(self, source); }
fs98_addr THISCALL fs98mfc_export_537(fs98_addr self, fs98_addr text) { ENTER(537); return fs98mfc_537_cstring_text(self, text); }
fs98_addr THISCALL fs98mfc_export_540(fs98_addr self) { ENTER(540); return fs98mfc_540_cstring(self); }
void THISCALL fs98mfc_export_800(fs98_addr self) { ENTER(800); fs98mfc_800_cstring_delete(self); }
fs98_addr fs98mfc_export_823(uint32_t size) { ENTER(823); return fs98mfc_823_new(size); }
void fs98mfc_export_825(fs98_addr block) { ENTER(825); fs98mfc_825_delete(block); }
fs98_addr THISCALL fs98mfc_export_858(fs98_addr self, fs98_addr source) { ENTER(858); return fs98mfc_858_assign(self, source); }
fs98_addr THISCALL fs98mfc_export_860(fs98_addr self, fs98_addr text) { ENTER(860); return fs98mfc_860_assign_text(self, text); }
fs98_addr __stdcall fs98mfc_export_924(fs98_addr result, fs98_addr string, fs98_addr text) { ENTER(924); return fs98mfc_924_plus_text(result, string, text); }
fs98_addr __stdcall fs98mfc_export_925(fs98_addr result, uint32_t c, fs98_addr string) { ENTER(925); return fs98mfc_925_char_plus(result, c, string); }
fs98_addr THISCALL fs98mfc_export_939(fs98_addr self, fs98_addr source) { ENTER(939); return fs98mfc_939_append(self, source); }
fs98_addr THISCALL fs98mfc_export_940(fs98_addr self, uint32_t c) { ENTER(940); return fs98mfc_940_append_char(self, c); }
fs98_addr THISCALL fs98mfc_export_941(fs98_addr self, fs98_addr text) { ENTER(941); return fs98mfc_941_append_text(self, text); }
int __stdcall fs98mfc_export_1187(fs98_addr address, uint32_t size, int writable) { ENTER(1187); return fs98mfc_1187_is_valid_address(address, size, writable); }
void THISCALL fs98mfc_export_2614(fs98_addr self) { ENTER(2614); fs98mfc_2614_empty(self); }
int THISCALL fs98mfc_export_2763(fs98_addr self, uint32_t c) { ENTER(2763); return fs98mfc_2763_find_char(self, c); }
int THISCALL fs98mfc_export_2764(fs98_addr self, fs98_addr text) { ENTER(2764); return fs98mfc_2764_find_text(self, text); }
int THISCALL fs98mfc_export_2784(fs98_addr self, fs98_addr set) { ENTER(2784); return fs98mfc_2784_find_one_of(self, set); }

void fs98mfc_export_2817(fs98_addr self, uint32_t id, ...)
{
    va_list args;

    ENTER(2817);
    va_start(args, id);
    fs98mfc_2817_format_resource(self, id, fs98_handle(args));
    va_end(args);
}

void fs98mfc_export_2818(fs98_addr self, fs98_addr format, ...)
{
    va_list args;

    ENTER(2818);
    va_start(args, format);
    fs98mfc_2818_format(self, format, fs98_handle(args));
    va_end(args);
}

fs98_addr THISCALL fs98mfc_export_2915(fs98_addr self, int32_t length) { ENTER(2915); return fs98mfc_2915_get_buffer(self, length); }
fs98_addr THISCALL fs98mfc_export_4129(fs98_addr self, fs98_addr result, int32_t count) { ENTER(4129); return fs98mfc_4129_left(self, result, count); }
int THISCALL fs98mfc_export_4160(fs98_addr self, uint32_t id) { ENTER(4160); return fs98mfc_4160_load_string(self, id); }
fs98_addr THISCALL fs98mfc_export_4277(fs98_addr self, fs98_addr result, int32_t first) { ENTER(4277); return fs98mfc_4277_mid(self, result, first); }
fs98_addr THISCALL fs98mfc_export_4278(fs98_addr self, fs98_addr result, int32_t first, int32_t count) { ENTER(4278); return fs98mfc_4278_mid_count(self, result, first, count); }
void THISCALL fs98mfc_export_4317(fs98_addr self) { ENTER(4317); fs98mfc_4317_normalize_rect(self); }
void THISCALL fs98mfc_export_5572(fs98_addr self, int32_t length) { ENTER(5572); fs98mfc_5572_release_buffer(self, length); }
fs98_addr THISCALL fs98mfc_export_5710(fs98_addr self, fs98_addr result, int32_t count) { ENTER(5710); return fs98mfc_5710_right(self, result, count); }

#ifdef FS98MFC_COUNT
/* The internals as the CD's are called, for the harness alone: they are no exports, and the reach check does not scan them. */
static fs98_addr internal_1158(void) { return fs98mfc_1158_empty_string(); }
static int __stdcall internal_1194(uint32_t id, fs98_addr buffer, int32_t room) { return fs98mfc_1194_load_string(id, buffer, room); }
static void THISCALL internal_1584(fs98_addr self, int32_t length) { fs98mfc_1584_alloc_before_write(self, length); }
static void THISCALL internal_1585(fs98_addr self, int32_t length) { fs98mfc_1585_alloc_buffer(self, length); }
static void THISCALL internal_1589(fs98_addr self, fs98_addr to, int32_t length, int32_t start, int32_t extra) { fs98mfc_1589_alloc_copy(self, to, length, start, extra); }
static void THISCALL internal_1636(fs98_addr self, int32_t length, fs98_addr text) { fs98mfc_1636_assign_copy(self, length, text); }
static void THISCALL internal_2027(fs98_addr self, int32_t n1, fs98_addr text1, int32_t n2, fs98_addr text2) { fs98mfc_2027_concat_copy(self, n1, text1, n2, text2); }
static void THISCALL internal_2028(fs98_addr self, int32_t length, fs98_addr text) { fs98mfc_2028_concat_in_place(self, length, text); }
static void THISCALL internal_2068(fs98_addr self) { fs98mfc_2068_copy_before_write(self); }
static void THISCALL internal_2827(fs98_addr self, fs98_addr format, fs98_addr args) { fs98mfc_2827_format_v(self, format, args); }
static void THISCALL internal_5513(fs98_addr self) { fs98mfc_5513_release(self); }
static void __stdcall internal_5514(fs98_addr header) { fs98mfc_5514_release_data(header); }

const struct fs98mfc_internal fs98mfc_internals[] = {
#define ROW(ordinal) {ordinal, (void *)internal_##ordinal}
    ROW(1158), ROW(1194), ROW(1584), ROW(1585), ROW(1589), ROW(1636), ROW(2027), ROW(2028), ROW(2068), ROW(2827), ROW(5513), ROW(5514), {0, 0}};
#endif
#endif
