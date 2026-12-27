/* The retail boundary of the replaced ordinals (Story 2.3a): `this` in ecx, the callee removes its arguments, but #823, #825,
 * #2817 and #2818 are cdecl; a hidden result comes first on the stack and returns in eax. Each counts its calls in a count build
 * (-DFS98MFC_COUNT), which also writes the reach file and lists the internals for tools/difftest/mfcdiff.c. */
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "fs98mfc_count.h"
#include "mfc_cstring.h"
#include "mfc_memory.h"
#include "mfc_object.h"
#include "mfc_state.h"
#include "mfc_tls.h"

#ifdef FS98_RETAIL_ABI
#include <stdarg.h>

#define THISCALL __attribute__((thiscall))

#ifdef FS98MFC_COUNT
#include "mfc_reach.h"
uint32_t fs98mfc_calls[FS98MFC_ORDINALS];
const uint16_t fs98mfc_replaced[] = {535, 537, 540, 800, 823, 825, 858, 860, 924, 925, 939, 940, 941, 1187, 2614, 2763, 2764, 2784,
                                     2817, 2818, 2915, 4129, 4160, 4277, 4278, 4317, 5572, 5710,
                                     350, 414, 559, 713, 812, 3663, 4083, 5651, 5859, 5862, 6141, 6144, 1168, 0};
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

/* Story 2.3b */
fs98_addr THISCALL fs98mfc_export_350(fs98_addr self) { ENTER(350); return fs98mfc_350_exception(self); }
fs98_addr THISCALL fs98mfc_export_414(fs98_addr self) { ENTER(414); return fs98mfc_414_obarray(self); }
fs98_addr THISCALL fs98mfc_export_559(fs98_addr self) { ENTER(559); return fs98mfc_559_uintarray(self); }
void THISCALL fs98mfc_export_713(fs98_addr self) { ENTER(713); fs98mfc_713_obarray_destroy(self); }
void THISCALL fs98mfc_export_812(fs98_addr self) { ENTER(812); fs98mfc_812_uintarray_destroy(self); }
fs98_addr THISCALL fs98mfc_export_3663(fs98_addr self) { ENTER(3663); (void)self; return fs98mfc_3663_get_runtime_class(); }
int THISCALL fs98mfc_export_4083(fs98_addr self, fs98_addr record) { ENTER(4083); return fs98mfc_4083_is_kind_of(self, record); }
int THISCALL fs98mfc_export_5651(fs98_addr self, uint32_t type, uint32_t message) { ENTER(5651); return fs98mfc_5651_report_error(self, type, message); }
void THISCALL fs98mfc_export_5859(fs98_addr self, int32_t index, uint32_t element) { ENTER(5859); fs98mfc_5859_obarray_set_at_grow(self, index, element); }
void THISCALL fs98mfc_export_5862(fs98_addr self, int32_t index, uint32_t element) { ENTER(5862); fs98mfc_5862_uintarray_set_at_grow(self, index, element); }
void THISCALL fs98mfc_export_6141(fs98_addr self, int32_t size, int32_t grow) { ENTER(6141); fs98mfc_6141_obarray_set_size(self, size, grow); }
void THISCALL fs98mfc_export_6144(fs98_addr self, int32_t size, int32_t grow) { ENTER(6144); fs98mfc_6144_uintarray_set_size(self, size, grow); }

/* Story 2.4a */
fs98_addr __stdcall fs98mfc_export_1168(void) { ENTER(1168); return fs98mfc_1168_module_state(); }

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

/* 2.3b's */
static int THISCALL internal_4045(fs98_addr record, fs98_addr base) { return fs98mfc_4045_is_derived_from(record, base); }
static fs98_addr internal_bde4(void) { return fs98mfc_bde4_no_base(); }
static fs98_addr THISCALL internal_219d7(fs98_addr self, uint32_t flags) { return fs98mfc_219d7_delete_object(self, flags); }
static void internal_1635(void) { fs98mfc_1635_assert_valid(); }
static void __stdcall internal_2596(uint32_t context) { fs98mfc_2596_dump(context); }
static fs98_addr THISCALL internal_219fd(fs98_addr self, uint32_t flags) { return fs98mfc_219fd_delete_exception(self, flags); }
static void __stdcall internal_827(fs98_addr block) { fs98mfc_827_operator_delete(block); }
static int __stdcall internal_3126(fs98_addr text, uint32_t room, fs98_addr help) { return fs98mfc_3126_get_error_message(text, room, help); }
static fs98_addr internal_73d21(void) { return fs98mfc_73d21_exception_base(); }
static fs98_addr internal_3613(void) { return fs98mfc_3613_exception_class(); }
static fs98_addr internal_2225(void) { return fs98mfc_2225_create_obarray(); }
static fs98_addr internal_73e7d(void) { return fs98mfc_73e7d_obarray_base(); }
static fs98_addr internal_3662(void) { return fs98mfc_3662_obarray_class(); }
static fs98_addr internal_73efd(void) { return fs98mfc_73efd_uintarray_base(); }
static fs98_addr internal_3735(void) { return fs98mfc_3735_uintarray_class(); }
static fs98_addr THISCALL internal_8e0e7(fs98_addr self, uint32_t flags) { return fs98mfc_8e0e7_delete_obarray(self, flags); }
static fs98_addr THISCALL internal_8e4b0(fs98_addr self, uint32_t flags) { return fs98mfc_8e4b0_delete_uintarray(self, flags); }
static void THISCALL internal_664(fs98_addr self) { fs98mfc_664_exception_destroy(self); }
static void THISCALL internal_714(fs98_addr self) { fs98mfc_714_object_destroy(self); }
static int __stdcall internal_1199(uint32_t id, uint32_t type, uint32_t help) { return fs98mfc_1199_message_box(id, type, help); }

/* 2.4a's */
static void internal_1265(void) { fs98mfc_1265_throw_memory(); }
static int internal_1201(uint32_t size) { return fs98mfc_1201_new_handler(size); }
static void __stdcall internal_826(fs98_addr block) { fs98mfc_826_local_delete(block); }
static fs98_addr __stdcall internal_824(uint32_t size) { return fs98mfc_824_alloc_zeroed(size); }
static fs98_addr __stdcall internal_1243(fs98_addr state) { return fs98mfc_1243_set_module_state(state); }
static fs98_addr __stdcall internal_1244(fs98_addr handler) { return fs98mfc_1244_set_new_handler(handler); }
static void __stdcall internal_1196(uint32_t number) { fs98mfc_1196_lock(number); }
static void __stdcall internal_1569(uint32_t number) { fs98mfc_1569_unlock(number); }
static void THISCALL internal_599(fs98_addr self) { fs98mfc_599_restore_module_state(self); }
static fs98_addr THISCALL internal_3030(fs98_addr self, mfc_factory_fn *factory) { return fs98mfc_3030_thread_local(self, factory); }
static void THISCALL internal_6184(fs98_addr self, int32_t slot, fs98_addr value) { fs98mfc_6184_set_value(self, slot, value); }
static void THISCALL internal_1000(fs98_addr self, fs98_addr item) { fs98mfc_1000_add_head(self, item); }
static fs98_addr THISCALL internal_546(fs98_addr self) { return fs98mfc_546_slot_data(self); }
static uint32_t THISCALL internal_1599(fs98_addr self) { return fs98mfc_1599_alloc_slot(self); }
static void THISCALL internal_2854(fs98_addr self, int32_t slot) { fs98mfc_2854_free_slot_values(self, slot); }
static void THISCALL internal_805(fs98_addr self) { fs98mfc_805_holder_destroy(self); }
static void THISCALL internal_2841(fs98_addr self) { fs98mfc_2841_free_chain(self); }
static fs98_addr THISCALL internal_394(fs98_addr self, uint32_t block) { return fs98mfc_394_map(self, block); }
static fs98_addr THISCALL internal_501(fs98_addr self, uint32_t block) { return fs98mfc_501_list(self, block); }
static void THISCALL internal_5590(fs98_addr self) { fs98mfc_5590_map_remove_all(self); }
static void THISCALL internal_3435(fs98_addr self, fs98_addr position, fs98_addr key, fs98_addr value) { fs98mfc_3435_map_next(self, position, key, value); }
static void THISCALL internal_2420(fs98_addr self) { fs98mfc_2420_delete_temporaries(self); }
static void THISCALL internal_13ae3(fs98_addr self) { fs98mfc_413ae3_handle_map_destroy(self); }
static void THISCALL internal_696(fs98_addr self) { fs98mfc_696_map_destroy(self); }
static void THISCALL internal_773(fs98_addr self) { fs98mfc_773_list_destroy(self); }
static void THISCALL internal_5600(fs98_addr self) { fs98mfc_5600_list_remove_all(self); }
static void THISCALL internal_2851(fs98_addr self, fs98_addr node) { fs98mfc_2851_list_free_node(self, node); }
static fs98_addr THISCALL internal_5621(fs98_addr self) { return fs98mfc_5621_list_remove_head(self); }
static fs98_addr THISCALL internal_262(fs98_addr self) { return fs98mfc_262_thread_state(self); }
static fs98_addr THISCALL internal_271(fs98_addr self) { return fs98mfc_271_module_thread_state(self); }
static fs98_addr THISCALL internal_270(fs98_addr self, uint32_t is_dll, fs98_addr procedure, uint32_t version, uint32_t late) { return fs98mfc_270_base_module_state(self, is_dll, procedure, version, late); }
static fs98_addr THISCALL internal_269(fs98_addr self, uint32_t is_dll, fs98_addr procedure, uint32_t version) { return fs98mfc_269_module_state(self, is_dll, procedure, version); }
static void THISCALL internal_595(fs98_addr self) { fs98mfc_595_thread_state_destroy(self); }
static void THISCALL internal_600(fs98_addr self) { fs98mfc_600_module_state_destroy(self); }
static void THISCALL internal_601(fs98_addr self) { fs98mfc_601_module_thread_state_destroy(self); }
static void THISCALL internal_13b9c(fs98_addr self) { fs98mfc_413b9c_no_track_destroy(self); }
static void THISCALL internal_712(fs98_addr self) { fs98mfc_413b9c_no_track_destroy(self); }
#define DELETING_ROW(name, body) static fs98_addr THISCALL name(fs98_addr self, uint32_t flags) { return body(self, flags); }
DELETING_ROW(internal_13b81, fs98mfc_delete_thread_data)
DELETING_ROW(internal_21cce, fs98mfc_delete_no_track)
DELETING_ROW(internal_13924, fs98mfc_delete_thread_state)
DELETING_ROW(internal_139c3, fs98mfc_delete_module_thread_state)
DELETING_ROW(internal_143c1, fs98mfc_delete_module_state)
DELETING_ROW(internal_74165, fs98mfc_delete_base_module_state)
DELETING_ROW(internal_17349, fs98mfc_delete_list)
DELETING_ROW(internal_8decb, fs98mfc_delete_map)

const struct fs98mfc_internal fs98mfc_internals[] = {
#define ROW(ordinal) {ordinal, (void *)internal_##ordinal}
    ROW(1158), ROW(1194), ROW(1584), ROW(1585), ROW(1589), ROW(1636), ROW(2027), ROW(2028), ROW(2068), ROW(2827), ROW(5513), ROW(5514),
#define AT(offset) {0x##offset, (void *)internal_##offset}          /* no ordinal: its offset in the CD's DLL */
    ROW(4045), AT(bde4), AT(219d7), ROW(1635), ROW(2596), AT(219fd), ROW(827), ROW(3126), AT(73d21), ROW(3613), ROW(2225),
    AT(73e7d), ROW(3662), AT(73efd), ROW(3735), AT(8e0e7), AT(8e4b0), ROW(664), ROW(714), ROW(1199),
    {3028, (void *)fs98mfc_3028_process_local},
    ROW(3030), ROW(1243), ROW(1196), ROW(1569), ROW(599), ROW(2841), ROW(1244), ROW(394), ROW(501), ROW(2420), ROW(5590), ROW(3435), ROW(824),
    ROW(262), ROW(6184), ROW(1000), ROW(271), ROW(546), ROW(1599), ROW(270), ROW(269), ROW(5600), ROW(773), ROW(2851), AT(13924), ROW(595),
    ROW(826), AT(139c3), ROW(601), ROW(696), AT(13ae3), AT(13b81), AT(13b9c), ROW(805), ROW(600), ROW(2854), AT(143c1), ROW(5621),
    AT(17349), AT(21cce), ROW(1265), ROW(1201), AT(74165), AT(8decb), ROW(712),
    {1118, (void *)fs98mfc_1118_init_locks}, {1169, (void *)fs98mfc_1169_module_thread_state}, {1176, (void *)fs98mfc_1176_thread_state},
    {2202, (void *)fs98mfc_2202_create_thread_state}, {2204, (void *)fs98mfc_2204_create_module_thread_state},
    {2188, (void *)fs98mfc_2188_create_module_state}, {3643, (void *)fs98mfc_3643_map_class}, {3702, (void *)fs98mfc_3702_list_class},
    {0, 0}};
#endif
#endif
