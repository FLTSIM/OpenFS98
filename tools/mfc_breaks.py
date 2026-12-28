#!/usr/bin/env python3
"""Break tools/difftest/mfctest.c, a test-only MFC42.DLL, one edit at a time: mfcdiff must count differences on every one. The
`order-` rows edit mfcdiff.c instead, so that both sides change alike, but only when ours runs first. The REAL_BREAKS rows run mode
`real` (mfctest.c built with -DFS98MFC_REAL); the runner starts itself again under `xvfb-run`, for a display of its own. The test DLL
runs mode `base`. The SOURCE_BREAKS rows edit a copy of src/platform/mfc, build the real DLL from it and run all operations: at
least one for every ordinal of ours, and each names the operation and the comparison that must see it.

    python3 -B tools/mfc_breaks.py [N] [name...]

Needs bin/mfc-diff/mfcdiff.exe, cd/mfc42.dll and xvfb-run. Before the breaks, the DLL without an edit must give 0 differences with all its ordinals
called, and six builds that do not reach or run what they claim must fail the run. A break counts only if the harness exits 1 with a non-zero
`N differ` and names the area the break is in (`DIFFER ... <area>:`).
"""
import sys
sys.dont_write_bytecode = True
import os
import re
import shutil
import subprocess
from pathlib import Path
import break_select
import break_verdict as bv
import module_flags

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / 'bin/mfc-diff'
SOURCE = ROOT / 'tools/difftest/mfctest.c'
HARNESS = ROOT / 'tools/difftest/mfcdiff.c'
SELECT = break_select.Sel('mfc_breaks.py', '[N] [name...]')

RESULT = '    return result;\n}\n\n'


def after(function, code):
    """run `code` between the CD copy's return and ours"""
    return function, RESULT, '    ' + code + '\n' + RESULT


STRING = '(M32(self) - 12)'
COPY = '((void (*)(uint32_t, uint32_t, uint32_t))M32(%s + 0xd0150))(self, self, 4);'        # through a copy's import slot of memmove
# (name, area, (function, old, new)); the edit is made in that function only. Without a function it is made in mfcdiff.c
BREAKS = [
    ('result-return', 'result', after('fs98mfc_4083_is_kind_of', 'result = !result;')),
    ('result-hidden', 'result', after('fs98mfc_924_cstring_plus_text', 'result = string;')),
    ('result-hidden-text', 'heap', after('fs98mfc_924_cstring_plus_text', 'if (M32(M32(to) - 8)) M32(M32(to)) ^= 1;')),
    ('object-field', 'object', after('fs98mfc_567_wnd', 'M32(self + 0x20) = 1;')),
    ('heap-references', 'heap', after('fs98mfc_537_cstring_text', 'if (M32(M32(self) - 8)) M32(' + STRING + ')++;')),
    ('heap-byte', 'heap', after('fs98mfc_860_cstring_assign_text', 'if (M32(M32(self) - 8)) *(uint8_t *)M32(self) ^= 0x20;')),
    ('heap-missing-free', 'heap', ('fs98mfc_800_cstring_delete', '    CALL(800', '    if (M32(' + STRING + ') == 1) { M32(' + STRING + ')--; return; }\n    CALL(800')),
    ('state-data', 'state', after('fs98mfc_1168_module_state', 'M32(CD_IMAGE + 0xce000) ^= 1;')),
    ('state-module', 'state', after('fs98mfc_1168_module_state', '((struct fs98mfc_module_state *)result)->version ^= 1;')),
    ('state-thread', 'state', after('fs98mfc_1168_module_state',
                                    'M32(CALL(3030, uint32_t (THISCALL *)(uint32_t, uint32_t))(CD_IMAGE + 0xcbe98, CD_IMAGE + 0x9571) + 0x40) ^= 1;')),
    ('state-static', 'state', after('fs98mfc_567_wnd', 'static volatile uint32_t calls; calls++;')),
    ('state-runtime', 'state', after('fs98mfc_567_wnd', 'M32(M32(CD_IMAGE + 0xd0004)) ^= 1;')),       # _adjust_fdiv
    ('calls-self-copy', 'calls', after('fs98mfc_567_wnd', COPY % 'CD_IMAGE')),
    ('calls-extra', 'calls', after('fs98mfc_567_wnd', 'lstrlenA("");')),
    ('calls-argument', 'calls', ('fs98mfc_860_cstring_assign_text', '    uint32_t result', '    static char copy[1100]; uint32_t i;\n'
                                 '    if (text) { for (i = 0; (copy[i] = ((char *)text)[i]) != 0; i++) ; text = (uint32_t)copy; }\n    uint32_t result')),
    ('isolation-data', 'isolation', after('fs98mfc_1168_module_state', 'M32(fs98mfc_aid[0] + 0xce000) ^= 1;')),
    ('isolation-allocation', 'isolation', after('fs98mfc_1168_module_state', 'M32(fs98mfc_aid[1]) ^= 1;')),
    ('isolation-slot', 'isolation', after('fs98mfc_567_wnd', COPY % 'fs98mfc_aid[0]')),
    ('isolation-pointer', 'object', after('fs98mfc_567_wnd', 'M32(self + 0xc) = fs98mfc_aid[1];')),
    ('pointer-wrong-copy', 'object', after('fs98mfc_540_cstring', 'M32(self) = M32(fs98mfc_aid[0] + FS98MFC_CD_EMPTY_STRING);')),
    ('pointer-other-allocation', 'object', after('fs98mfc_860_cstring_assign_text', 'if (text && *(char *)text) M32(self) = text;')),
    ('pointer-inner', 'object', after('fs98mfc_537_cstring_text', 'if (M32(M32(self) - 8)) M32(self) += 4;')),
    ('pointer-handle', 'heap', after('fs98mfc_2864_wnd_from_handle', 'if (result) M32(result + 0x20) += 4;')),
    ('abi-esi', 'abi', after('fs98mfc_1168_module_state', '__asm__ volatile("incl %esi");')),
    ('abi-stack', 'abi', ('fs98mfc_export_4083', 'uint32_t record) {', 'uint32_t record, uint32_t extra) { (void)extra;')),
    ('fault-missing', 'fault', ('fs98mfc_540_cstring', '    uint32_t result', '    if (self - fs98mfc_aid[2] < 0x1000) return self;\n    uint32_t result')),
    ('fault-other', 'fault', ('fs98mfc_540_cstring', '    uint32_t result', '    (void)M32(self);\n    uint32_t result')),
    ('order-thread-state', 'order', (None, 'state.last_error = 0;', 'state.last_error = s_order;')),
    ('order-size', 'order', (None, 'return note("nnp", flags, n, p);', 'find_block(s_active, p)->size += s_order; return note("nnp", flags, n, p);')),
    ('order-fault', 'order', (None, 's_call->fault = record->ExceptionCode;', 's_call->fault = record->ExceptionCode + s_order;')),
    ('order-access', 'order', (None, 'record->ExceptionInformation[0];', 'record->ExceptionInformation[0] + s_order * 8;')),
]


# the record of #470's throw, changed in a copy of its ThrowInfo; `change` alters `type`, the copy of the CException entry that
# World's check reads (the third of five: CResourceException, CSimpleException, CException, CObject, void *)
def amended(change):
    return ('amend_throw', '    (void)record;\n',
            '    uint32_t *info = (void *)fs98mfc_aid[3], *types = info + 4, *type = info + 12;\n'
            '    const uint32_t *from = (void *)record->ExceptionInformation[2], *list = (void *)from[3]; uint32_t i;\n'
            '    for (i = 0; i < 4; i++) info[i] = from[i];\n'
            '    for (i = 0; i <= list[0] && i < 8; i++) types[i] = list[i];\n'
            '    for (i = 0; i < 7; i++) type[i] = ((uint32_t *)list[3])[i];\n'
            '    ' + change + '\n'
            '    types[3] = (uint32_t)type; info[3] = (uint32_t)types; record->ExceptionInformation[2] = (uint32_t)info;\n')


REAL_BREAKS = [
    ('window-set-text-skipped', 'window', ('fs98mfc_6199_set_window_text', '    CALL(6199', '    return;\n    CALL(6199')),
    ('window-message-dropped', 'window', ('fs98mfc_6374_window_proc', '    uint32_t result', '    if (message == WM_SETTEXT) return 1;\n    uint32_t result')),
    ('window-id', 'window', ('fs98mfc_2124_wnd_create', '    uint32_t result', '    id ^= 1;\n    uint32_t result')),
    ('window-not-destroyed', 'window', ('fs98mfc_2446_destroy_window', '    uint32_t result', '    if (self) return 1;\n    uint32_t result')),
    ('throw-flag', 'throw', amended('type[0] ^= 1;')),
    ('throw-size', 'throw', amended('type[5] = 8;')),
    ('throw-displacement', 'throw', amended('type[2] = 4;')),
    ('throw-magic', 'throw', ('amend_throw', '    (void)record;\n', '    record->ExceptionInformation[0] = 0x19930521;\n')),
    ('throw-missing', 'throw', ('fs98mfc_470_paint_dc', '    frame.handler', '    if (wnd) return self;\n    frame.handler')),
    # these edit the harness: both sides alike, so that only what is expected of each side can see it
    ('window-title-not-set', 'window', (None, 'return note("n", SetWindowTextA(real_of(window), text));', 'return note("n", 1);')),
    ('window-title-not-read', 'window', (None, 'int length = GetWindowTextA(real_of(window), to, room);', 'int length = 0; if (room) *to = 0;')),
    # our #6374 is reached, with another message
    ('window-reach-message', 'window', (None, 'result = SendMessageA(real_of(window), message, wparam, lparam);',
                                        'result = SendMessageA(real_of(window), message + (message == WM_PROBE), wparam, lparam);\n'
                                        '    if (message == WM_PROBE) result = wparam * 31 + lparam;')),
    # posted by both sides: the same message with another payload, and ours to the other side's window
    ('window-post-payload', 'calls', (None, 'note("hnv", window, hash(text)); ',
                                      'note("hnv", window, hash(text)); PostMessageA(real_of(window), WM_USER + 1, 5 + s_active, 0); ')),
    ('window-post-other-side', 'isolation', (None, 'note("hnv", window, hash(text)); ',
                                             'note("hnv", window, hash(text)); PostMessageA(s_active == OURS ? FindWindowA(s_window_classes[RETAIL], "parent") : real_of(window), WM_USER + 1, 5, 0); ')),
    # by both sides, to a window that belongs to neither
    ('window-post-stray', 'isolation', (None, '    side->real_filter = NULL;\n}\n\nstatic void compare_seen',
                                        '    side->real_filter = NULL;\n    static HWND stray;\n'
                                        '    if (!stray) stray = CreateWindowExA(0, "STATIC", "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);\n'
                                        '    PostMessageA(stray, WM_USER + 1, 5, 0);\n}\n\nstatic void compare_seen')),
]


# (name, file of src/platform/mfc, (function, old, new), (operation, comparison)): the edit made in that function only, and the
# operation of mfcdiff and the comparison in it that must see it
SOURCE_BREAKS = [
    ('535-locked-length', 'mfc_cstring.c', ('fs98mfc_535_cstring_copy', 'fs98mfc_860_assign_text(self, M32(source));', 'fs98mfc_1636_assign_copy(self, LENGTH(M32(source)), M32(source));'), ('#535 locked a\\0b', 'heap')),
    ('537-resource-number', 'mfc_cstring.c', ('fs98mfc_537_cstring_text', '(uint16_t)text', '(uint16_t)text + 1'), ('#537 CString(resource)', 'object')),
    ('540-own-empty-string', 'mfc_cstring.c', ('fs98mfc_540_cstring', 'M32(self) = EMPTY_TEXT;', 'static uint8_t own[16]; M32(self) = fs98_handle(own + 12);'), ('#540 CString()', 'object')),
    ('800-missing-free', 'mfc_cstring.c', ('fs98mfc_800_cstring_delete', 'decrement(header) <= 0', 'decrement(header) < 0'), ('#800 ~CString', 'heap')),
    ('823-allocation-size', 'mfc_memory.c', ('fs98mfc_823_new', 'malloc(size)', 'malloc(size + 4)'), ('#823 new', 'heap')),
    ('825-missing-free', 'mfc_memory.c', ('fs98mfc_825_delete', 'free(fs98_ptr(block));', '(void)block;'), ('#825 delete', 'heap')),
    ('858-reference-count', 'mfc_cstring.c', ('fs98mfc_858_assign', 'increment(M32(source) - HEADER);', ''), ('#858 CString = CString', 'heap')),
    ('860-wrong-length', 'mfc_cstring.c', ('fs98mfc_860_assign_text', 'text_length(text), text', 'text_length(text) + 1, text'), ('#860 CString = text', 'object')),
    ('924-wrong-result', 'mfc_cstring.c', ('fs98mfc_924_plus_text', 'return result;', 'return string;'), ('#924 CString + text', 'result')),
    ('925-wrong-length', 'mfc_cstring.c', ('fs98mfc_925_char_plus', '1, fs98_handle(&character)', '2, fs98_handle(&character)'), ('#925 char + CString', 'heap')),
    ('939-wrong-length', 'mfc_cstring.c', ('fs98mfc_939_append', 'LENGTH(from), from', 'LENGTH(from) + 1, from'), ('#939 CString += CString', 'object')),
    ('940-wrong-length', 'mfc_cstring.c', ('fs98mfc_940_append_char', '1, fs98_handle(&character)', '2, fs98_handle(&character)'), ('#940 CString += char', 'heap')),
    ('941-extra-free', 'mfc_cstring.c', ('fs98mfc_941_append_text', 'return self;', 'fs98mfc_825_delete(0); return self;'), ('#941 CString += text', 'calls')),
    ('1187-wrong-result', 'mfc_memory.c', ('fs98mfc_1187_is_valid_address', '!writable ||', 'writable ||'), ('#1187 AfxIsValidAddress', 'result')),
    ('2614-locked', 'mfc_cstring.c', ('fs98mfc_2614_empty', 'fs98mfc_860_assign_text(self, fs98mfc_cd + FS98MFC_PRIVATE_empty_text);', 'M32(self) = EMPTY_TEXT;'), ('#2614 Empty', 'object')),
    ('2763-wrong-result', 'mfc_cstring.c', ('fs98mfc_2763_find_char', 'return found_at', 'return 1 + found_at'), ('#2763 Find(char)', 'result')),
    ('2764-wrong-result', 'mfc_cstring.c', ('fs98mfc_2764_find_text', 'return found_at', 'return 1 + found_at'), ('#2764 Find(text)', 'result')),
    ('2784-wrong-result', 'mfc_cstring.c', ('fs98mfc_2784_find_one_of', 'return found_at', 'return 1 + found_at'), ('#2784 FindOneOf', 'result')),
    ('2784-pops-wrong', 'mfc_exports.c', ('fs98mfc_export_2784', 'fs98_addr set) {', 'fs98_addr set, uint32_t extra) { (void)extra;'), ('#2784 FindOneOf', 'abi')),
    ('2763-register', 'mfc_exports.c', ('fs98mfc_export_2763', 'ENTER(2763);', 'ENTER(2763); __asm__ volatile("incl %esi");'), ('#2763 Find(char)', 'abi')),
    ('2817-no-cleanup', 'mfc_cstring.c', ('delete_format', 'fs98mfc_800_cstring_delete(fs98_handle(&((struct format_frame *)frame)->temp));', '(void)frame;'), ('#2817 out of memory in Format', 'heap')),
    ('2818-result-emptied', 'mfc_cstring.c', ('fs98mfc_2818_format', 'format, args);', 'format, args); fs98mfc_2614_empty(self);'), ('#2818 Format', 'object')),
    ('2915-release-first', 'mfc_cstring.c', ('fs98mfc_2915_get_buffer', 'fs98mfc_1585_alloc_buffer(self, length);', 'fs98mfc_5514_release_data(data - HEADER); fs98mfc_1585_alloc_buffer(self, length);'), ('#2915 GetBuffer', 'heap')),
    ('4129-clamp', 'mfc_cstring.c', ('fs98mfc_4129_left', 'count = 0;', 'count = 1;'), ('#4129 Left', 'object')),
    ('4160-long-resource', 'mfc_cstring.c', ('fs98mfc_4160_load_string', '> 2)', '> 3)'), ('#4160 LoadString', 'object')),
    ('4277-wrong-start', 'mfc_cstring.c', ('fs98mfc_4277_mid', 'result, first,', 'result, first + 1,'), ('#4277 Mid', 'object')),
    ('4278-wrong-count', 'mfc_cstring.c', ('fs98mfc_4278_mid_count', 'count = length - first;', 'count = length - first - 1;'), ('#4278 Mid(count)', 'object')),
    ('4317-no-swap', 'mfc_memory.c', ('fs98mfc_4317_normalize_rect', 'M32(self) = high;', ''), ('#4317 NormalizeRect', 'object')),
    ('5572-no-terminator', 'mfc_cstring.c', ('fs98mfc_5572_release_buffer', 'M8(M32(self) + length) = 0;', ''), ('#5572 ReleaseBuffer', 'heap')),
    ('5710-wrong-start', 'mfc_cstring.c', ('fs98mfc_5710_right', 'count, LENGTH(M32(self)) - count', 'count, LENGTH(M32(self)) - count - (count < (int32_t)LENGTH(M32(self)))'), ('#5710 Right', 'heap')),
    ('missing-lock', 'mfc_cstring.c', ('fs98mfc_1194_load_string', 'fs98mfc_1196_lock(0);\n    for (library = MODULE_STATE(libraries); library; library = LIBRARY(next))\n        if (!LIBRARY', 'for (library = MODULE_STATE(libraries); library; library = LIBRARY(next))\n        if (!LIBRARY'), ('#4160 LoadString', 'calls')),
    ('format-estimate', 'mfc_cstring.c', ('fs98mfc_2827_format_v', 'item = 2;', 'item = 3;'), ('internal #2827', 'heap')),
    # Story 2.3b
    ('350-field', 'mfc_exception.c', ('fs98mfc_350_exception', 'M32(self + 4) = 1;', 'M32(self + 4) = 0;'), ('#350 CException()', 'object')),
    ('414-vtable', 'mfc_array.c', ('fs98mfc_414_obarray', 'obarray_vtable', 'uintarray_vtable'), ('#414 CObArray()', 'object')),
    ('559-vtable', 'mfc_array.c', ('fs98mfc_559_uintarray', 'uintarray_vtable', 'obarray_vtable'), ('#559 CUIntArray()', 'object')),
    ('713-missing-free', 'mfc_array.c', ('fs98mfc_713_obarray_destroy', 'destroy(self, fs98mfc_cd + FS98MFC_PRIVATE_obarray_vtable);', 'M32(self) = fs98mfc_cd + FS98MFC_PRIVATE_object_vtable;'), ('#713 ~CObArray', 'heap')),
    ('812-vtable', 'mfc_array.c', ('fs98mfc_812_uintarray_destroy', 'uintarray_vtable);', 'uintarray_vtable); M32(self) = fs98mfc_cd + FS98MFC_PRIVATE_uintarray_vtable;'), ('#812 ~CUIntArray', 'object')),
    ('3663-record', 'mfc_object.c', ('fs98mfc_3663_get_runtime_class', 'object_class', 'exception_class'), ('#3663 GetRuntimeClass', 'result')),
    ('4083-result', 'mfc_object.c', ('fs98mfc_4083_is_kind_of', 'return fs98mfc_4045', 'return !fs98mfc_4045'), ('#4083 match', 'result')),
    ('4083-miss-result', 'mfc_object.c', ('fs98mfc_4045_is_derived_from', 'return 0;', 'return 2;'), ('#4083 miss', 'result')),
    ('5651-default-id', 'mfc_exception.c', ('fs98mfc_5651_report_error', 'message : DEFAULT_MESSAGE', 'message : DEFAULT_MESSAGE + 1'), ('#5651 message FALSE', 'calls')),
    ('5651-slot', 'mfc_exception.c', ('fs98mfc_5651_report_error', 'FS98MFC_EXCEPTION_GET_ERROR_MESSAGE', '(FS98MFC_EXCEPTION_GET_ERROR_MESSAGE - 4)'), ('#5651 message TRUE', 'calls')),
    ('1199-slot', 'mfc_exception.c', ('fs98mfc_1199_message_box', 'FS98MFC_WIN_APP_DO_MESSAGE_BOX', '(FS98MFC_WIN_APP_DO_MESSAGE_BOX + 4)'), ('internal #1199', 'calls')),
    ('1199-help', 'mfc_exception.c', ('fs98mfc_1199_message_box', 'help = id;', 'help = id + 1;'), ('internal #1199', 'calls')),
    ('1199-no-cleanup', 'mfc_exception.c', ('delete_message', 'fs98mfc_800_cstring_delete(fs98_handle(&((struct message_frame *)frame)->temp));', '(void)frame;'), ('#5651 the box throws', 'heap')),
    ('5859-element', 'mfc_array.c', ('fs98mfc_5859_obarray_set_at_grow', '= element;', '= element ^ 1;'), ('#5859 SetAtGrow within', 'heap')),
    ('5862-element', 'mfc_array.c', ('fs98mfc_5862_uintarray_set_at_grow', '= element;', '= element ^ 1;'), ('#5862 SetAtGrow past', 'heap')),
    ('6141-grow-by', 'mfc_array.c', ('fs98mfc_6141_obarray_set_size', 'set_size(self, size, grow);', 'set_size(self, size, -1);'), ('#6141 past room, given', 'object')),
    ('6144-count', 'mfc_array.c', ('fs98mfc_6144_uintarray_set_size', 'set_size(self, size, grow);', 'set_size(self, size + (size != 0), grow);'), ('#6144 within room', 'object')),
    ('size-no-zeroing-first', 'mfc_array.c', ('set_size', 'memset(fs98_ptr(data), 0, (uint32_t)size << 2);', ''), ('#6141 first', 'heap')),
    ('size-no-zeroing-grown', 'mfc_array.c', ('set_size', 'memset(fs98_ptr(data + ((uint32_t)count << 2)), 0, (uint32_t)(size - count) << 2);', ''), ('#6144 past room, default', 'heap')),
    ('size-step-four', 'mfc_array.c', ('set_size', 'step < 4 ? 4', 'step < 4 ? 5'), ('#6141 step 4', 'heap')),
    ('size-step-most', 'mfc_array.c', ('set_size', '0x400 ? 0x400', '0x400 ? 0x401'), ('#6144 step 0x400', 'heap')),
    ('size-missing-free', 'mfc_array.c', ('set_size', 'fs98mfc_825_delete(ARRAY(self, data));\n        ARRAY(self, data) = data;', 'ARRAY(self, data) = data;'), ('#6141 past room, default', 'heap')),
    ('size-grow-by-late', 'mfc_array.c', ('set_size', 'max = size;\n        data = fs98mfc_823_new((uint32_t)max << 2);', 'max = size;\n        step = ARRAY(self, grow); ARRAY(self, grow) = 0; data = fs98mfc_823_new((uint32_t)max << 2); ARRAY(self, grow) = step;'), ('#6141 no memory, grow, given', 'object')),
    ('vector-destroy-order', 'mfc_array.c', ('delete_arrays', 'for (n = M32(self - 4); --n >= 0;)\n            one(self + (uint32_t)n * sizeof(struct fs98mfc_array));', 'for (n = 0; n < (int32_t)M32(self - 4); n++)\n            one(self + (uint32_t)n * sizeof(struct fs98mfc_array));'), ('internal 48e0e7 array', 'calls')),
    # Story 2.4a
    ('271-handler-offset', 'mfc_state.c', ('fs98mfc_271_module_thread_state', 'FIELD(self, module_thread_state, new_handler) =', 'M32(self + 0x2c) ='), ('internal #271', 'heap')),
    ('1243-wrong-offset', 'mfc_state.c', ('fs98mfc_1243_set_module_state', 'FIELD(thread, thread_state, module_state) = state;', 'M32(thread + 8) = state;'), ('internal #1243', 'state')),
    ('1176-own-slot', 'mfc_state.c', ('fs98mfc_1176_thread_state', 'return ', 'static uint32_t own; return fs98mfc_3030_thread_local(fs98_handle(&own), fs98mfc_2202_create_thread_state); return '), ('internal #1176 takes its slot', 'state')),
    ('1196-other-lock', 'mfc_tls.c', ('fs98mfc_1196_lock', 'EnterCriticalSection(section(FS98MFC_CD(lock_sections) + number * LOCK_COUNT_BYTES));\n}', 'EnterCriticalSection(section(FS98MFC_CD(lock_sections) + (number ^ 1) * LOCK_COUNT_BYTES));\n}'), ('internal #1196 again', 'calls')),
    ('2854-no-lock', 'mfc_tls.c', ('fs98mfc_2854_free_slot_values', 'EnterCriticalSection(lock);', ''), ('internal #2854', 'calls')),
    ('1599-no-release', 'mfc_tls.c', ('fs98mfc_1599_alloc_slot', 'slot_rover) = slot + 1;\n    LeaveCriticalSection(lock);', 'slot_rover) = slot + 1;'), ('internal #1599 next slot', 'calls')),
    ('1599-grow-step', 'mfc_tls.c', ('fs98mfc_1599_alloc_slot', 'allocated += 0x20;', 'allocated += 0x21;'), ('internal #1599 grows', 'calls')),
    ('1599-flag', 'mfc_tls.c', ('fs98mfc_1599_alloc_slot', 'GlobalAlloc(GMEM_MOVEABLE | GMEM_SHARE', 'GlobalAlloc(GMEM_MOVEABLE'), ('internal #1599 first block', 'calls')),
    ('824-flag', 'mfc_tls.c', ('fs98mfc_824_alloc_zeroed', 'LPTR', 'LMEM_FIXED'), ('internal #824', 'calls')),
    ('2202-size', 'mfc_state.c', ('fs98mfc_2202_create_thread_state', 'sizeof(struct fs98mfc_thread_state)', 'sizeof(struct fs98mfc_thread_state) + 4'), ('internal #2202', 'calls')),
    ('2188-own-procedure', 'mfc_state.c', ('fs98mfc_2188_create_module_state', 'FS98MFC_CD(window_procedure)', 'fs98_handle((void *)fs98mfc_2188_create_module_state)'), ('internal #2188', 'heap')),
    ('271-own-handler', 'mfc_state.c', ('fs98mfc_271_module_thread_state', 'FS98MFC_CD(new_handler)', 'fs98_handle((void *)fs98mfc_1201_new_handler)'), ('internal #2204', 'heap')),
    ('3028-lost-unlock', 'mfc_tls.c', (None, '"5:  pushl $0x10\\n    call _fs98mfc_1569_unlock@4\\n', '"5:  '), ('internal #3028 CException', 'calls')),
    ('3030-zero-not-stored', 'mfc_tls.c', ('fs98mfc_3030_thread_local', 'fs98mfc_6184_set_value(SLOT_DATA, M32(holder), value);', 'if (value) fs98mfc_6184_set_value(SLOT_DATA, M32(holder), value);'), ('internal #3030 zero past the count', 'heap')),
    ('6184-mfc3-fixed', 'mfc_tls.c', ('fs98mfc_6184_set_value', 'M32(FIELD(data, thread_data, values) + slot * 4) = value;', 'if (slot < (int32_t)FIELD(data, thread_data, count)) M32(FIELD(data, thread_data, values) + slot * 4) = value;'), ('internal #6184 null past the count (MFC-3)', 'heap')),
    ('1118-win32s-bound', 'mfc_tls.c', ('fs98mfc_1118_init_locks', '< 4', '< 3'), ('internal #1118 Win32s', 'state')),
    ('595-no-cleanup', 'mfc_state.c', ('clean_thread_state', 'M32(((struct cleanups *)frame)->self) = FS98MFC_CD(notrack_vtable);', '(void)frame;'), ('internal #595 throwing tooltip', 'heap')),
    ('600-no-cleanup', 'mfc_state.c', ('clean_module_state', 'fs98mfc_805_holder_destroy(cleanups->self + OFFSET(module_state, thread_state_slot));', ';'), ('internal #600 throwing delete', 'calls')),
    ('601-no-cleanup', 'mfc_state.c', ('clean_module_thread_state', 'fs98mfc_773_list_destroy(self + OFFSET(module_thread_state, tooltip_list));', ';'), ('internal #601 throwing delete', 'calls')),
    ('13ae3-no-cleanup', 'mfc_state.c', ('clean_handle_map', 'fs98mfc_696_map_destroy(cleanups->self + MAP_SIZE);', ';'), ('internal 413ae3 throwing delete', 'calls')),
    ('3028-rethrow-magic', 'mfc_tls.c', (None, '"5:  pushl $0x10\\n    call _fs98mfc_1569_unlock@4\\n    pushl $0\\n    pushl $0\\n    call __CxxThrowException@8\\n"', '"5:  pushl $0x10\\n    call _fs98mfc_1569_unlock@4\\n    pushl $7f\\n    pushl $3\\n    pushl $1\\n    pushl $0xe06d7363\\n    call _RaiseException@16\\n"\n    ".section .rdata,\\"dr\\"\\n7:  .long 0x19930521, 0, 0\\n    .text\\n"'), ('internal #3028 CException', 'throw')),
    ('1244-not-stored', 'mfc_state.c', ('fs98mfc_1244_set_new_handler', 'FIELD(state, module_thread_state, new_handler) = handler;', '(void)handler;'), ('internal #1244', 'heap')),
    # Story 2.4b
    ('266-other-list', 'mfc_extension.c', ('fs98mfc_266_class_init', 'STATE_AT(state, classes)', 'STATE_AT(state, factories)'), ('#266 AFX_CLASSINIT', 'heap')),
    ('342-no-lock', 'mfc_extension.c', ('fs98mfc_342_dll_library', 'fs98mfc_1196_lock(0);', ''), ('#342 CDynLinkLibrary', 'calls')),
    ('342-wrong-field', 'mfc_extension.c', ('fs98mfc_342_dll_library', 'FIELD(self, dyn_link_library, is_system) = is_system;', 'M32(self + 0x34) = is_system;'), ('#342 CDynLinkLibrary', 'heap')),
    ('1182-no-park', 'mfc_extension.c', ('fs98mfc_1182_init_extension', 'M32(STATE_AT(state, factories)) = M32(STATE_AT(state, saved_factories));', 'M32(STATE_AT(state, factories)) = M32(STATE_AT(state, saved_classes));'), ('#1182 a new block', 'state')),
    ('1182-no-slots', 'mfc_extension.c', ('fs98mfc_1182_init_extension', 'fs98mfc_1183_own_slots(module);', ''), ('#1182 set up before', 'calls')),
    ('1200-argument-order', 'mfc_extension.c', ('fs98mfc_1200_message_box', '(app, text, type, help)', '(app, text, help, type)'), ('#1200 AfxMessageBox', 'calls')),
    ('1253-all-ignored', 'mfc_extension.c', ('fs98mfc_1253_term_extension', 'all || ', ''), ('#1253 all', 'calls')),
    ('1253-no-lock', 'mfc_extension.c', ('fs98mfc_1253_term_extension', 'fs98mfc_1196_lock(0);', ''), ("#1253 its module's", 'calls')),
    ('1253-keeps-cache', 'mfc_extension.c', ('fs98mfc_1253_term_extension', 'fs98mfc_1235_clear_message_cache();', ''), ('#1253 all', 'state')),
    ('2976-wrong-map', 'mfc_cmdtarget.c', ('fs98mfc_2976_connection_map', 'FS98MFC_CD(connection_map)', 'FS98MFC_CD(command_map)'), ('#2976', 'result')),
    ('2985-wrong-map', 'mfc_cmdtarget.c', ('fs98mfc_2985_command_map', 'FS98MFC_CD(command_map)', 'FS98MFC_CD(connection_map)'), ('#2985', 'result')),
    ('3081-wrong-map', 'mfc_cmdtarget.c', ('fs98mfc_3081_dispatch_map', 'FS98MFC_CD(dispatch_map)', 'FS98MFC_CD(event_sink_map)'), ('#3081', 'result')),
    ('3136-wrong-map', 'mfc_cmdtarget.c', ('fs98mfc_3136_event_sink_map', 'FS98MFC_CD(event_sink_map)', 'FS98MFC_CD(dispatch_map)'), ('#3136', 'result')),
    ('3262-wrong-map', 'mfc_cmdtarget.c', ('fs98mfc_3262_interface_map', 'FS98MFC_CD(interface_map)', 'FS98MFC_CD(dispatch_map)'), ('#3262', 'result')),
    ('2982-wrong-constant', 'mfc_exports.c', ('fs98mfc_export_2982', 'return fs98mfc_zero();', 'return fs98mfc_one();'), ('#2982', 'result')),
    ('3079-wrong-constant', 'mfc_exports.c', ('fs98mfc_export_3079', 'return fs98mfc_zero();', 'return fs98mfc_one();'), ('#3079', 'result')),
    ('3147-wrong-constant', 'mfc_exports.c', ('fs98mfc_export_3147', 'return fs98mfc_zero();', 'return fs98mfc_one();'), ('#3147', 'result')),
    ('3259-wrong-constant', 'mfc_exports.c', ('fs98mfc_export_3259', 'return fs98mfc_zero();', 'return fs98mfc_one();'), ('#3259', 'result')),
    ('3825-wrong-constant', 'mfc_exports.c', ('fs98mfc_export_3825', 'return fs98mfc_zero();', 'return fs98mfc_one();'), ('#3825', 'result')),
    ('3831-wrong-constant', 'mfc_exports.c', ('fs98mfc_export_3831', 'return fs98mfc_zero();', 'return fs98mfc_one();'), ('#3831', 'result')),
    ('4080-wrong-constant', 'mfc_exports.c', ('fs98mfc_export_4080', 'return fs98mfc_one();', 'return fs98mfc_zero();'), ('#4080', 'result')),
    ('4465-wrong-constant', 'mfc_exports.c', ('fs98mfc_export_4465', 'return fs98mfc_one();', 'return fs98mfc_zero();'), ('#4465', 'result')),
    ('3830-wrong-constant', 'mfc_cmdtarget.c', ('fs98mfc_3830_get_type_lib', '0x80029c4au', '0x80029c4bu'), ('#3830', 'result')),
    ('4424-wrong-slot', 'mfc_cmdtarget.c', ('fs98mfc_4424_on_cmd_msg', 'VIRTUAL(self, 0x30, getter_fn)', 'VIRTUAL(self, 0x34, getter_fn)'), ('#4424 sig 0c', 'calls')),
    ('4424-no-base-map', 'mfc_cmdtarget.c', ('fs98mfc_4424_on_cmd_msg', 'map = fs98_call(FIELD(map, message_map, base_map), base_map_fn)()', 'map = 0'), ('#4424 base map', 'calls')),
    ('4424-no-command-message', 'mfc_cmdtarget.c', ('fs98mfc_4424_on_cmd_msg', 'message = WM_COMMAND;', 'message = WM_COMMAND + 1;'), ('#4424 sig 02', 'calls')),
    ('4424-creator-offset', 'mfc_cmdtarget.c', ('fs98mfc_4424_on_cmd_msg', '+ 0x1054', '+ 0x1050'), ('#4424 code -2', 'calls')),
    ('1145-last-id', 'mfc_cmdtarget.c', ('fs98mfc_1145_find_entry', 'id <= FIELD', 'id < FIELD'), ('#4424 sig 0c', 'calls')),
    ('4037f3-28-arguments', 'mfc_cmdtarget.c', ('fs98mfc_4037f3_dispatch', 'handler3_fn)(target, id, second, first)', 'handler3_fn)(target, id, first, second)'), ('#4424 sig 28', 'calls')),
    ('4037f3-27-result', 'mfc_cmdtarget.c', ('fs98mfc_4037f3_dispatch', 'return signature & 1 ? done : 1;', 'return 1;'), ('#4424 sig 27', 'result')),
    ('4037f3-read-order', 'mfc_cmdtarget.c', ('fs98mfc_4037f3_dispatch', 'first = M32(extra), second = M32(extra + 4);', 'second = M32(extra + 4), first = M32(extra);'), ('internal 4037f3 extra unreadable', 'fault')),
    ('48dc31-no-terminate', 'mfc_cleanups.h', ('terminate_filter', '== 0xe06d7363', '== 0xe06d7364'), ('internal 48dc31 second throw', 'result')),
    ('4037f3-unknown-runs', 'mfc_cmdtarget.c', ('fs98mfc_4037f3_dispatch', 'default:\n        return 0;', 'default:\n        return 1;'), ('#4424 unknown signature', 'result')),
    ('4037f3-update-kept', 'mfc_cmdtarget.c', ('fs98mfc_4037f3_dispatch', 'M32(extra + 0x1c) = 0;', ''), ('#4424 sig 2c', 'heap')),
    ('4037f3-info-member', 'mfc_cmdtarget.c', ('fs98mfc_4037f3_dispatch', 'M32(info + 4) = handler;', 'M32(info + 4) = signature;'), ('#4424 handler info', 'heap')),
    ('4424-iid-short', 'mfc_cmdtarget.c', ('find_interface', '0x10)', '0xc)'), ('#4424 code -3 by iid', 'heap')),
    ('4424-interface-offset', 'mfc_cmdtarget.c', ('find_interface', 'M32(extra + 4) = M32(entry + 8);', 'M32(extra + 4) = M32(entry + 4);'), ('#4424 code -3', 'heap')),
    ('4622-no-lock', 'mfc_cmdtarget.c', ('fs98mfc_4622_on_final_release', 'fs98mfc_1196_lock(0xd);', ''), ('#4622 OnFinalRelease', 'calls')),
    ('4622-wrong-slot', 'mfc_cmdtarget.c', ('fs98mfc_4622_on_final_release', 'M32(vtable + 4)', 'M32(vtable + 0x28)'), ('#4622 OnFinalRelease', 'calls')),
    ('6309-one-interface', 'mfc_cmdtarget.c', ('fs98mfc_6309_release_cache', 'M32(self + 8) = 0;', ''), ('internal #6309 last', 'heap')),
    ('290-wrong-field', 'mfc_cmdtarget.c', ('fs98mfc_290_cmd_target', 'M32(self + 0x14) = 1;', 'M32(self + 0x14) = 0;'), ('internal #290', 'heap')),
    ('614-dispatch-kept', 'mfc_cmdtarget.c', ('fs98mfc_614_cmd_target_destroy', 'VIRTUAL(dispatch, 0x1c, self_fn)(dispatch);', ';'), ('internal #614 dispatch', 'calls')),
    ('48dc31-array-one-short', 'mfc_cmdtarget.c', ('fs98mfc_delete_cmd_target', 'while (--i >= 0) {', 'while (--i > 0) {'), ('internal 48dc31 array', 'calls')),
    ('2237-size', 'mfc_cmdtarget.c', ('fs98mfc_2237_new_wnd', 'sizeof(struct fs98mfc_wnd)', 'sizeof(struct fs98mfc_wnd) + 4'), ('internal #2237', 'calls')),
    ('655-not-unlinked', 'mfc_extension.c', ('fs98mfc_655_dll_library_destroy', 'fs98mfc_5589_list_remove(STATE_AT(FIELD(self, cmd_target, module_state), libraries), self);', ''), ('internal #655', 'heap')),
    ('5589-head', 'mfc_extension.c', ('fs98mfc_5589_list_remove', 'if (node == item) {', 'if (0) {'), ('internal #5589 head', 'result')),
    ('5589-unlink', 'mfc_extension.c', ('fs98mfc_5589_list_remove', 'M32(node + M32(list + 4)) = M32(item + M32(list + 4));', 'M32(node + M32(list + 4)) = 0;'), ('internal #5589 later', 'heap')),
    ('2427-tls-kept', 'mfc_extension.c', ('fs98mfc_2427_delete_record_values', 'TlsSetValue(FIELD(self, slot_data, tls_index), NULL);', ''), ('internal #2428 all', 'calls')),
    ('2427-other-module', 'mfc_extension.c', ('fs98mfc_2427_delete_record_values', '!module || ', ''), ('internal #2427 every module', 'calls')),
    ('2428-no-lock', 'mfc_extension.c', ('fs98mfc_2428_delete_values', 'EnterCriticalSection(lock);', ''), ('internal #2428 all', 'calls')),
    ('1637-takes-owned', 'mfc_extension.c', ('fs98mfc_1637_assign_module', '!M32(entry + 4) && ', ''), ('internal #1637', 'state')),
    ('1235-size', 'mfc_extension.c', ('fs98mfc_1235_clear_message_cache', '0x1800', '0x17fc'), ('internal #1235', 'calls')),
    # Story 2.4c
    ('561-wrong-default', 'mfc_app.c', ('fs98mfc_561_win_app', 'M32(self + 0xbc) = 0x200;', 'M32(self + 0xbc) = 0x100;'), ('#561 CWinApp(name)', 'heap')),
    ('815-missing-free', 'mfc_app.c', ('fs98mfc_815_win_app_destroy', 'free(CSTR(APP(self, profile)));', ''), ('#815 all members', 'calls')),
    ('815-missing-delete', 'mfc_app.c', ('fs98mfc_815_win_app_destroy', 'VIRTUAL(object, 0x14, delete_fn)(object, 1);', ';'), ('#815 all members', 'calls')),
    ('815-dll-statics', 'mfc_app.c', ('fs98mfc_815_win_app_destroy', 'if (!M8(state + AT(module_state, is_dll))) {', 'if (1) {'), ("#815 a DLL's", 'calls')),
    ('815-funclet', 'mfc_app.c', ('fs98mfc_815_win_app_destroy', 'CLEANUPS(frame, clean_thread, self, 0);', 'CLEANUPS(frame, clean_cmd_target, self, 0);'), ('#815 a member throws', 'calls')),
    ('1089-no-full-path', 'mfc_app.c', ('fs98mfc_1089_add_recent_file', 'fs98mfc_1152_full_path(fs98_handle(full), path);', 'lstrcpyA(full, CSTR(path));'), ('#1089 AddToRecentFileList', 'calls')),
    ('1576-exit-code', 'mfc_app.c', ('fs98mfc_1576_win_main', 'result = fs98_call(M32(vtable + 0x70), self_fn)(app);', 'fs98_call(M32(vtable + 0x70), self_fn)(app);'), ('#1576 InitInstance fails', 'result')),
    ('2396-wrong-flags', 'mfc_app.c', ('fs98mfc_2396_thread_delete', '(self, 1);', '(self, 0);'), ('#2396 CWinThread::Delete', 'calls')),
    ('2554-saves-later', 'mfc_app.c', ('fs98mfc_2554_wait_cursor', 'APP(self, wait_count) == 1', 'APP(self, wait_count) == 2'), ('#2554 DoWaitCursor', 'heap')),
    ('2725-exit-code', 'mfc_app.c', ('fs98mfc_2725_exit_instance', 'AT(win_thread, message) + 8', 'AT(win_thread, message) + 4'), ('#2725 ExitInstance', 'result')),
    ('2725-shell-command', 'mfc_app.c', ('fs98mfc_2725_exit_instance', '!= 5', '!= 4'), ('#2725 shell command 5', 'calls')),
    ('3346-wrong-window', 'mfc_app.c', ('fs98mfc_3346_get_main_window', 'window = THREAD(self, active_window);', 'window = THREAD(self, main_window);'), ('#3346 GetMainWnd', 'result')),
    ('3738-wrong-record', 'mfc_app.c', ('fs98mfc_3738_app_class', 'FS98MFC_CD(app_class)', 'FS98MFC_CD(app_vtable)'), ('#3738 GetRuntimeClass', 'result')),
    ('3922-wrong-result', 'mfc_app.c', ('fs98mfc_3922_init_application', 'return 1;', 'return 0;'), ('#3922 InitApplication', 'result')),
    ('4486-wrong-default', 'mfc_app.c', ('fs98mfc_4486_dde_command', ': 0;', ': 1;'), ('#4486 OnDDECommand', 'result')),
    ('5199-wrong-argument', 'mfc_app.c', ('fs98mfc_5199_open_document', '(manager, name)', '(manager, name + 1)'), ('#5199 OpenDocumentFile', 'calls')),
    ('5731-wrong-default', 'mfc_app.c', ('fs98mfc_5731_save_all', ': 1;', ': 0;'), ('#5731 SaveAllModified', 'result')),
    ('6375-wrong-message', 'mfc_app.c', ('fs98mfc_6375_win_help', '0x36a', '0x36b'), ('#6375 WinHelp', 'calls')),
    ('1175-app-wins', 'mfc_app.c', ('fs98mfc_1175_current_thread', 'return thread ? thread :', 'return !thread ? thread :'), ('5f401114 current thread', 'result')),
    ('29fb-wrong-slot', 'mfc_app.c', ('fs98mfc_4029fb_main_window', '0x7c', '0x58'), ('5f4029fb main window', 'calls')),
    ('2eb2-argument-order', 'mfc_app.c', ('fs98mfc_402eb2_message_filter', '(thread, code, message)', '(thread, message, code)'), ("5f402eb2 the thread's", 'calls')),
    ('2eb2-in-a-dll', 'mfc_app.c', ('fs98mfc_402eb2_message_filter', '!M8(state + AT(module_state, is_dll)) && ', ''), ('5f402eb2 passed on', 'calls')),
    ('1160-no-colon', 'mfc_app.c', ('fs98mfc_1160_file_title', "c == ':'", "c == ';'"), ('5f4044ec file title', 'heap')),
    ('1174-root-not-cut', 'mfc_app.c', ('fs98mfc_1174_root', 'M8(p + 1) = 0;', ';'), ('5f40c7c3 root', 'heap')),
    ('1152-case', 'mfc_app.c', ('fs98mfc_1152_full_path', 'FS_CASE_IS_PRESERVED', 'FS_CASE_SENSITIVE'), ('5f40c72a full path', 'calls')),
    ('1152-funclet', 'mfc_app.c', ('clean_string', 'fs98mfc_800_cstring_delete(((struct cleanups *)frame)->self);', ';'), ('5f40c72a the volume throws', 'calls')),
    ('2890-wrong-key', 'mfc_app.c', ('fs98mfc_2890_registry_key', 'name = APP(self, profile);', ';'), ('5f409e97 registry key', 'calls')),
    ('3761-wrong-access', 'mfc_app.c', ('fs98mfc_3761_section_key', '0x2001f', '0x20019'), ('5f409e51 section key', 'calls')),
    ('6402-wrong-type', 'mfc_app.c', ('fs98mfc_6402_write_profile_int', 'REG_DWORD', 'REG_BINARY'), ('5f418c1b write profile int', 'calls')),
    ('565-wrong-vtable', 'mfc_app.c', ('fs98mfc_565_win_thread', 'FS98MFC_CD(thread_vtable)', 'FS98MFC_CD(app_vtable)'), ('5f40b3e7 CWinThread()', 'heap')),
    ('2020-wrong-default', 'mfc_app.c', ('fs98mfc_2020_thread_init', 'auto_delete) = 1;', 'auto_delete) = 2;'), ('5f40b424 thread init', 'heap')),
    ('1575-error-mode', 'mfc_app.c', ('fs98mfc_1575_win_init', '| 0x8001', '| 0x8000'), ('5f40b4a4 AfxWinInit', 'calls')),
    ('5923-help-string', 'mfc_app.c', ('fs98mfc_5923_set_handles', '".HLP"', '".HLX"'), ('5f40b507 set handles', 'heap')),
    ('5923-profile-string', 'mfc_app.c', ('fs98mfc_5923_set_handles', '".INI"', '".INX"'), ('5f40b507 set handles', 'heap')),
    ('1184-hooks-a-dll', 'mfc_app.c', ('fs98mfc_1184_install_filter', 'if (M8(fs98mfc_1168_module_state() + AT(module_state, is_dll)))', 'if (0)'), ('5f40b8ae a DLL', 'calls')),
    ('1184-wrong-procedure', 'mfc_app.c', ('fs98mfc_1184_install_filter', 'FS98MFC_CD(message_filter)', 'FS98MFC_CD(filter_data_vtable)'), ('5f40b8ae install filter', 'calls')),
    ('2191-size', 'mfc_app.c', ('fs98mfc_2191_create_filter_state', '0x30', '0x2c'), ('5f40b906 filter state', 'calls')),
    ('2201-wrong-vtable', 'mfc_app.c', ('fs98mfc_2201_create_filter_data', 'FS98MFC_CD(filter_data_vtable)', 'FS98MFC_CD(notrack_vtable)'), ('5f40b91c filter data', 'heap')),
    ('817-handle-kept', 'mfc_app.c', ('fs98mfc_817_thread_destroy', 'CloseHandle(fs98_ptr(handle));', ';'), ('5f4137f2 its own thread', 'calls')),
    ('586-vtable-kept', 'mfc_app.c', ('fs98mfc_586_filter_data_destroy', 'M32(self) = FS98MFC_CD(notrack_vtable);', ';'), ('5f413b3f filter data gone', 'heap')),
    ('585-library-kept', 'mfc_app.c', ('fs98mfc_585_filter_state_destroy', 'FreeLibrary(fs98_ptr(library));', ';'), ('5f414200 filter state gone', 'calls')),
    ('5750-wrong-entry', 'mfc_app.c', ('fs98mfc_5750_save_profile', '"PreviewPages"', '"PreviewPage"'), ('#2725 registry', 'calls')),
    ('5750-own-pages', 'mfc_app.c', ('fs98mfc_5750_save_profile', 'APP(app, preview_pages)', 'APP(self, preview_pages)'), ('#2725 ExitInstance', 'calls')),
    ('1577-hook-kept', 'mfc_app.c', ('fs98mfc_1577_win_term', 'FIELD(thread, thread_state, cbt_hook) = 0;', ';'), ('5f413c27 AfxWinTerm', 'state')),
    ('1178-one-unlock-less', 'mfc_app.c', ('fs98mfc_1178_global_free', 'locks; locks--', 'locks > 1; locks--'), ('5f4188f1 free a global', 'calls')),
    ('2442-wrong-answer', 'mfc_app.c', ('fs98mfc_2442_delete_temporary', 'return mine;', 'return !mine;'), ('5f422183 delete temporary', 'result')),
    ('3953-wrong-result', 'mfc_app.c', ('fs98mfc_3953_one', 'return 1;', 'return 2;'), ('5f47573b returns 1', 'result')),
    ('815-no-terminate', 'mfc_app.c', ('clean_thread', 'terminate_enter(&guard);', 'world_unwind_enter(&guard, NULL);'), ('#815 second throw', 'result')),
    ('2eb2-copies-message', 'mfc_app.c', ('fs98mfc_402eb2_message_filter', 'return VIRTUAL(thread, 0x78, two_fn)(thread, code, message);', '{ MSG copy = *(MSG *)fs98_ptr(message); return VIRTUAL(thread, 0x78, two_fn)(thread, code, fs98_handle(&copy)); }'), ("5f402eb2 the thread's", 'calls')),
    ('1577-no-unhook', 'mfc_app.c', ('fs98mfc_1577_win_term', 'UnhookWindowsHookEx(fs98_ptr(hook));\n            FIELD(thread, thread_state, message_hook)', 'FIELD(thread, thread_state, message_hook)'), ('#1576 AfxWinMain', 'calls')),
    ('6402-wrong-data', 'mfc_app.c', ('fs98mfc_6402_write_profile_int', 'entry, 0, REG_DWORD, &value, 4)', 'entry, 0, REG_DWORD, &self, 4)'), ('#2725 registry', 'calls')),
    ('5923-first-dot', 'mfc_app.c', ('fs98mfc_5923_set_handles', "_mbsrchr((const uint8_t *)name.path, '.')", "_mbschr((const uint8_t *)name.path, '.')"), ('5f40b507 set handles', 'heap')),
    ('2554-no-restore', 'mfc_app.c', ('fs98mfc_2554_wait_cursor', 'SetCursor(fs98_ptr(previous));', '(void)previous;'), ('#2554 DoWaitCursor', 'calls')),
    ('586-no-release', 'mfc_app.c', ('fs98mfc_586_filter_data_destroy', 'fs98_call(release, void_fn)();', ';'), ('5f413b3f filter data gone', 'calls')),
]


def source_run(name, edits, n):
    """the count build from an edited copy of src/platform/mfc, in a folder of its own, under all of mfcdiff's operations"""
    tree = OUTPUT / 'breaks' / name
    mfc = tree / 'src/platform/mfc'
    shutil.rmtree(tree, ignore_errors=True)
    shutil.copytree(ROOT / 'src/platform/mfc', mfc)
    (tree / 'src/world').symlink_to(ROOT / 'src/world')
    for file, edit in edits:
        (mfc / file).write_text(edited((mfc / file).read_text(), edit))
    (tree / 'mfc42.def').write_text(preprocessed('-include', 'fs98/retail_abi.h', '-DFS98MFC_COUNT', source=mfc / 'mfc42.def'))
    (tree / 'cd.def').write_text('LIBRARY MFC42CD.DLL\nEXPORTS\n    fs98_mfc42cd_anchor@0 @1168 NONAME\n    fs98_mfc42cd_567 @567 NONAME\n    fs98_mfc42cd_2864 @2864 NONAME\n')
    subprocess.run(['i686-w64-mingw32-dlltool', '-d', 'cd.def', '-l', 'libcd.a'], cwd=tree, check=True)
    (tree / 'term.def').write_text('LIBRARY msvcrt.dll\nEXPORTS\n    fs98_msvcrt_terminate == ?terminate@@YAXXZ\n')
    subprocess.run(['i686-w64-mingw32-dlltool', '-d', 'term.def', '-l', 'libterm.a'], cwd=tree, check=True)
    subprocess.run(['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-O2', '-fno-builtin', '-fno-tree-loop-distribute-patterns',
                    '-DFS98MFC_COUNT', '-I' + str(ROOT / 'include'), '-shared', '-nostdlib', '-Wl,--entry=_DllMain@12',
                    '-Wl,--disable-dynamicbase', '-Wl,--image-base=0x5f300000', '-o', 'MFC42.DLL', *sorted(str(p) for p in mfc.glob('*.c')),
                    'mfc42.def', 'libcd.a', 'libterm.a', '-lmsvcrt', '-lkernel32', '-luser32', '-lgcc'], cwd=tree, check=True)
    for copy in ('MFC42CD.DLL', 'MFC42RT.DLL'):
        shutil.copyfile(ROOT / 'cd/mfc42.dll', tree / copy)
    shutil.copyfile(ROOT / 'cd/MSVCRT.DLL', tree / 'MSVCRTCD.DLL')      # for the second throw of #815, in a child
    for f in ['mfcdiff.exe'] + ['res%d.dll' % i for i in range(4)]:
        shutil.copyfile(OUTPUT / f, tree / f)
    env = {**os.environ, 'WINEDEBUG': '-all', 'WINEDLLOVERRIDES': 'winedbg.exe=d'}
    env.pop('DISPLAY', None)
    return harness_run(tree, [str(n)], env)


def edited(text, edit):
    function, old, new = edit
    if function is None:
        if text.count(old) != 1:
            raise SystemExit('mfc_breaks: %r is not once in the harness' % old)
        return text.replace(old, new)
    start = re.search(r'^\S.*\b%s\(.*(?:;|\n\{|\{ .*)$' % function, text, re.M)
    end = text.find('\n}\n', start.start()) + 4 if '{ ' not in start[0] else start.end()
    body = text[start.start():end]
    if body.count(old) != 1:
        raise SystemExit('mfc_breaks: %r is not once in %s' % (old, function))
    return text[:start.start()] + body.replace(old, new) + text[end:]


def preprocessed(*defines, source=None):
    return subprocess.run(['i686-w64-mingw32-gcc', '-E', '-P', '-x', 'assembler-with-cpp', '-I' + str(ROOT / 'include'), *defines,
                           str(source or ROOT / 'src/platform/mfc/mfc42.def')], check=True, capture_output=True, text=True).stdout


def definition(ordinals):
    """src/platform/mfc/mfc42.def, all forwards, with these rows ours; stdcall names carry their argument bytes"""
    text = preprocessed()
    for ordinal in ordinals:
        name = 'fs98mfc_export_%d%s' % (ordinal, {924: '@12', 1168: '@0', 2864: '@4'}.get(ordinal, ''))
        text, n = re.subn(r'(?m)^    fwd%d = .*$' % ordinal, '    %s @%d NONAME' % (name, ordinal), text)
        if n != 1:
            raise SystemExit('mfc_breaks: no row for #%d' % ordinal)
    return text + '\n    fs98mfc_calls @7000 NONAME DATA\n    fs98mfc_replaced @7001 NONAME DATA\n    fs98mfc_aid @7002 NONAME DATA\n'


def replaced(text, real=False):
    lists = re.findall(r'fs98mfc_replaced\[\] = \{(.*), 0\}', text)      # mode real's first
    return [int(n) for n in lists[0 if real else 1].split(',')]


def run(name, text, ordinals, n, harness=None, real=False):
    """build the DLL, and the harness if it is an edited one, in a folder of their own and run them there"""
    tree = OUTPUT / 'breaks' / name
    tree.mkdir(parents=True, exist_ok=True)
    for old in tree.glob('*.DLL'):
        old.unlink()
    (tree / 'mfctest.c').write_text(text.replace('"../../src/', '"%s/src/' % ROOT))
    (tree / 'mfctest.def').write_text(definition(ordinals))
    wanted = sorted({int(x) for x in re.findall(r'\bCD\((\d+)\);', text)})
    (tree / 'cd.def').write_text('LIBRARY MFC42CD.DLL\nEXPORTS\n' + ''.join('    fs98_mfc42cd_%d @%d NONAME\n' % (x, x) for x in wanted))
    subprocess.run(['i686-w64-mingw32-dlltool', '-d', 'cd.def', '-l', 'libcd.a'], cwd=tree, check=True)
    subprocess.run(['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-DFS98MFC_COUNT',
                    *(['-DFS98MFC_REAL'] if real else []), '-shared', '-nostdlib',
                    '-Wl,--entry=_DllMain@12', '-Wl,--disable-dynamicbase', '-Wl,--image-base=0x5f300000', '-o', 'MFC42.DLL', 'mfctest.c', 'mfctest.def',
                    'libcd.a', '-lkernel32'], cwd=tree, check=True)
    for copy in ('MFC42CD.DLL', 'MFC42RT.DLL'):
        shutil.copyfile(ROOT / 'cd/mfc42.dll', tree / copy)
    if harness:
        (tree / 'mfcdiff.c').write_text(harness.replace('"../../src/', '"%s/src/' % ROOT)
                                        .replace('"mfcdiff_23a.inc"', '"%s/tools/difftest/mfcdiff_23a.inc"' % ROOT)
                                        .replace('"mfcdiff_23b.inc"', '"%s/tools/difftest/mfcdiff_23b.inc"' % ROOT)
                                        .replace('"mfcdiff_24a.inc"', '"%s/tools/difftest/mfcdiff_24a.inc"' % ROOT)
                                        .replace('"mfcdiff_24b.inc"', '"%s/tools/difftest/mfcdiff_24b.inc"' % ROOT)
                                        .replace('"mfcdiff_24c.inc"', '"%s/tools/difftest/mfcdiff_24c.inc"' % ROOT))
        subprocess.run(['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-O2', '-o', 'mfcdiff.exe', 'mfcdiff.c'], cwd=tree, check=True)
    else:
        shutil.copyfile(OUTPUT / 'mfcdiff.exe', tree / 'mfcdiff.exe')
    env = {**os.environ, 'WINEDEBUG': '-all', 'WINEDLLOVERRIDES': 'winedbg.exe=d'}     # a crash must end, not wait for a debugger
    if not real:
        env.pop('DISPLAY', None)
    return harness_run(tree, ['real-base' if real else 'base', str(n)], env)


def harness_run(tree, args, env):
    done = subprocess.run(['setarch', '-R', 'wine', 'mfcdiff.exe', *args], cwd=tree, capture_output=True, text=True,
                          errors='replace', timeout=900, env=env)
    (tree / 'result.log').write_text(done.stdout + done.stderr)
    return done


def main():
    n = SELECT.number()
    n = 200 if n is None else n
    selected = SELECT.resolve([b[0] for b in BREAKS + REAL_BREAKS + SOURCE_BREAKS])
    if not os.environ.get('MFC_BREAKS_DISPLAY'):    # mode real opens windows: never on the user's display
        os.environ['MFC_BREAKS_DISPLAY'] = '1'
        sys.stdout.flush()
        os.execvp('xvfb-run', ['xvfb-run', '-a', '-n', '180', sys.executable, '-B', __file__, *sys.argv[1:]])
    lane = bv.lane('mfc')
    text, harness = SOURCE.read_text(), HARNESS.read_text()
    ordinals = replaced(text)
    real_ordinals = replaced(text, True)

    def unbroken():
        done = run('unbroken', text, ordinals, n)
        # 15 comparisons for a seed in each order, and start-up
        if (not lane.clean(done.returncode, done.stdout, done.stderr) or 'reach: %d replaced ordinals, 0 bad\n' % len(ordinals) not in done.stdout
                or 'mfcdiff: %d scenarios, 0 differ\n' % (30 * n + 1) not in done.stdout):
            raise SystemExit('unbroken: exit %d\n%s%s' % (done.returncode, done.stdout, done.stderr))
        print('unbroken: 0 differ, %d ordinals ours and called' % len(ordinals))

    def unbroken_source():
        done = source_run('unbroken-source', [], n)
        if (not lane.clean(done.returncode, done.stdout, done.stderr) or 'reach: 76 replaced ordinals, 0 bad\n' not in done.stdout
                or ', 0 differ\n' not in done.stdout.split('mfcdiff: ')[-1]):
            raise SystemExit('unbroken source: exit %d\n%s%s' % (done.returncode, done.stdout, done.stderr))
        print('unbroken source: 0 differ, 76 ordinals ours and called')

    def unbroken_real():
        done = run('unbroken-real', text, real_ordinals, n, real=True)
        # for a seed in each order six steps of one window and #470, and start-up
        if (not lane.clean(done.returncode, done.stdout, done.stderr) or 'reach: %d replaced ordinals, 0 bad\n' % len(real_ordinals) not in done.stdout
                or 'mfcdiff: %d scenarios, 0 differ\n' % (14 * n + 1) not in done.stdout):
            raise SystemExit('unbroken real: exit %d\n%s%s' % (done.returncode, done.stdout, done.stderr))
        print('unbroken real: 0 differ, %d ordinals ours and called' % len(real_ordinals))

    unbroken()
    unbroken_real()
    unbroken_source()
    # reach: an ordinal no operation calls, one that is still a forward though the DLL lists it, one that is counted at load and not when
    # it is called; and an operation that lost its last step
    never = text.replace('fs98mfc_replaced[] = {', 'fs98mfc_replaced[] = {939, ') + 'uint32_t THISCALL fs98mfc_export_939(uint32_t self, uint32_t other) { MFC_ENTRY(939); return self + other; }\n'
    loaded = edited(text, ('fs98mfc_export_860', 'MFC_ENTRY(860); ', '')).replace('    (void)reserved;\n', '    (void)reserved;\n    MFC_ENTRY(860);\n')
    short = edited(harness, (None, 'window, 4, {5, 5, 6, 6}', 'window, 3, {5, 5, 6}'))
    for name, source, rows, words, other in (
            ('never-called', never, ordinals + [939], '#939 is replaced and was never called', None),
            ('still-forwarded', text, [o for o in ordinals if o != 860], '#860 is listed as ours, but its address is not in our DLL', None),
            ('counted-at-load', loaded, ordinals, '#860 was called and did not count itself', None),
            ('missing-step', text, ordinals, 'comparisons in the two orders, not', short)):
        done = run(name, source, rows, n, other)
        if done.returncode != 2 or words not in done.stderr or 'mfcdiff:' in done.stdout:
            raise SystemExit('%s: not refused, exit %d\n%s%s' % (name, done.returncode, done.stdout, done.stderr))
        print('%s: the run fails: %s' % (name, words))
    # reach, on our sources: an ordinal gone from the export table and from the DLL's own list alike, and a row of the internals' table
    # that leads into the CD's DLL
    removed = [('mfc_exports.c', (None, '{535, 537,', '{537,')),
               ('mfc42.def', (None, '    fs98mfc_export_535 @535 NONAME\n', '    fwd535 = "MFC42CD.#535" @535 NONAME\n'))]
    at_the_cd = [('mfc_exports.c', (None, 'ROW(1158), ', '{1158, (void *)0x5f40141d}, '))]
    for name, edits, words in (('removed-from-both', removed, '#535 of this slice is not listed once and in our code'),
                               ('row-at-the-cd', at_the_cd, 'internal #1158 has not one row that leads into our code')):
        done = source_run(name, edits, n)
        if done.returncode != 2 or words not in done.stderr or 'mfcdiff:' in done.stdout:
            raise SystemExit('%s: not refused, exit %d\n%s%s' % (name, done.returncode, done.stdout, done.stderr))
        print('%s: the run fails: %s' % (name, words))
    caught = 0
    for real, name, area, edit in [(False, *b) for b in BREAKS] + [(True, *b) for b in REAL_BREAKS]:
        if name not in selected:
            continue
        done = run(name, text if edit[0] is None else edited(text, edit), real_ordinals if real else ordinals, n,
                   edited(harness, edit) if edit[0] is None else None, real)
        word = lane.word(done.returncode, done.stdout, done.stderr)
        if word == 'caught' and not re.search(r'^DIFFER .* %s: ' % area, done.stdout, re.M):
            word = 'MISSED (differs, but not in %s)' % area
        caught += word == 'caught'
        count = re.search(r'^mfcdiff: .*$', done.stdout, re.M)
        print('%s: %s (%s)' % (name, word, count[0] if count else (done.stderr.strip().splitlines() or ['no output'])[-1]), flush=True)
    for name, file, edit, (operation, area) in SOURCE_BREAKS:
        if name not in selected:
            continue
        done = source_run(name, [(file, edit)], n)
        word = lane.word(done.returncode, done.stdout, done.stderr)
        if word == 'caught' and not re.search(r'^%s +\d+ compared, [1-9]\d* differ(?: \w+)*? %s\b' % (re.escape(operation), area), done.stdout, re.M):
            word = 'MISSED (differs, but not in %s of %s)' % (area, operation)
        caught += word == 'caught'
        count = re.search(r'^mfcdiff: .*$', done.stdout, re.M)
        print('%s: %s by %s: %s (%s)' % (name, word, operation, area, count[0] if count else (done.stderr.strip().splitlines() or ['no output'])[-1]), flush=True)
    unbroken()
    unbroken_real()
    unbroken_source()
    print('%d/%d caught' % (caught, len(selected)))
    return bv.runner_exit(caught, len(selected))


if __name__ == '__main__':
    sys.exit(main())
