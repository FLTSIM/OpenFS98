/* CString as the CD's mfc42.dll has it (Story 2.3a, docs/modules/mfc42.md); addresses are its own. All storage is the CD copy's: its
 * MSVCRT heap, its empty string by address, its locks and module state (mfc_private.h). The calls to MSVCRT and KERNEL32 are the CD's,
 * in the CD's order. The CD's bodies with temporaries have unwind cleanups; those that can only destroy an empty string are left out. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "mfc_crt.h"
#include "mfc_cstring.h"
#include "mfc_memory.h"
#include "mfc_private.h"
#ifdef FS98_RETAIL_ABI
#include "../../world/world_unwind.h"
#endif

#define HEADER ((uint32_t)sizeof(struct fs98mfc_string_data))
#define REFS(data) M32((data) - HEADER + offsetof(struct fs98mfc_string_data, references))
#define LENGTH(data) M32((data) - HEADER + offsetof(struct fs98mfc_string_data, length))
#define ROOM(data) M32((data) - HEADER + offsetof(struct fs98mfc_string_data, room))
#define EMPTY_HEADER M32(fs98mfc_cd + FS98MFC_PRIVATE_empty_data)
#define EMPTY_TEXT M32(fs98mfc_1158_empty_string())

static int32_t text_length(fs98_addr text)
{
    return text ? lstrlenA(fs98_ptr(text)) : 0;
}

static void copy(fs98_addr to, fs98_addr from, uint32_t length)
{
    memcpy(fs98_ptr(to), fs98_ptr(from), length);
}

static int32_t increment(fs98_addr header)
{
    return kernel_increment(fs98_ptr(header));
}

static int32_t decrement(fs98_addr header)
{
    return kernel_decrement(fs98_ptr(header));
}

fs98_addr fs98mfc_1158_empty_string(void)       /* 5f40141d */
{
    return fs98mfc_cd + FS98MFC_PRIVATE_empty_string;
}

/* 5f401754. The resources are searched in the application's module, the chain's libraries of the program and one more library; with
 * the module state's flag at +0x15 the module comes after them; the chain's system libraries come last, under the same lock. */
static int find_and_load(fs98_addr module, uint32_t block, uint32_t id, fs98_addr buffer, int32_t room)
{
    if (!FindResourceA(fs98_ptr(module), (const char *)(uintptr_t)block, (const char *)6 /* RT_STRING */))
        return 0;
    return LoadStringA(fs98_ptr(module), id, fs98_ptr(buffer), room);
}

extern __declspec(dllimport) fs98_addr __stdcall fs98_mfc42cd_anchor(void);   /* #1168, AfxGetModuleState */
#define MODULE_STATE(field) M32(state + offsetof(struct fs98mfc_module_state, field))
#define LIBRARY(field) M32(library + offsetof(struct fs98mfc_dyn_link_library, field))

int fs98mfc_1194_load_string(uint32_t id, fs98_addr buffer, int32_t room)
{
    uint32_t block = (uint16_t)((id >> 4) + 1);
    fs98_addr state = fs98_mfc42cd_anchor(), library, module;
    int late = M8(state + offsetof(struct fs98mfc_module_state, resources_late));
    int got;

    if (!late) {
        module = M32(fs98_mfc42cd_anchor() + offsetof(struct fs98mfc_module_state, resources));
        if ((got = find_and_load(module, block, id, buffer, room)) != 0)
            return got;
    }
    fs98_call(fs98mfc_cd + FS98MFC_PRIVATE_lock, mfc_lock_fn)(0);
    for (library = MODULE_STATE(libraries); library; library = LIBRARY(next))
        if (!LIBRARY(is_system) && (module = LIBRARY(resources)) != 0 && (got = find_and_load(module, block, id, buffer, room)) != 0) {
            fs98_call(fs98mfc_cd + FS98MFC_PRIVATE_unlock, mfc_lock_fn)(0);
            return got;
        }
    fs98_call(fs98mfc_cd + FS98MFC_PRIVATE_unlock, mfc_lock_fn)(0);
    module = MODULE_STATE(localised);
    if (module && (got = find_and_load(module, block, id, buffer, room)) != 0)
        return got;
    if (M8(state + offsetof(struct fs98mfc_module_state, resources_late))) {
        module = M32(fs98_mfc42cd_anchor() + offsetof(struct fs98mfc_module_state, resources));
        if ((got = find_and_load(module, block, id, buffer, room)) != 0)
            return got;
    }
    fs98_call(fs98mfc_cd + FS98MFC_PRIVATE_lock, mfc_lock_fn)(0);
    for (library = MODULE_STATE(libraries); library; library = LIBRARY(next))
        if (LIBRARY(is_system) && (module = LIBRARY(resources)) != 0 && (got = find_and_load(module, block, id, buffer, room)) != 0) {
            fs98_call(fs98mfc_cd + FS98MFC_PRIVATE_unlock, mfc_lock_fn)(0);
            return got;
        }
    fs98_call(fs98mfc_cd + FS98MFC_PRIVATE_unlock, mfc_lock_fn)(0);
    M8(buffer) = 0;
    return 0;
}

void fs98mfc_1585_alloc_buffer(fs98_addr self, int32_t length)        /* 5f4033a5 */
{
    fs98_addr data;

    if (!length) {
        M32(self) = EMPTY_TEXT;
        return;
    }
    data = fs98mfc_823_new(length + HEADER + 1);
    M32(data) = 1;
    M8(data + HEADER + length) = 0;
    M32(data + offsetof(struct fs98mfc_string_data, length)) = length;
    M32(data + offsetof(struct fs98mfc_string_data, room)) = length;
    M32(self) = data + HEADER;
}

void fs98mfc_5513_release(fs98_addr self)       /* 5f402c46 */
{
    fs98_addr header = M32(self) - HEADER;

    if (header == EMPTY_HEADER)
        return;
    if (decrement(header) <= 0)
        fs98mfc_825_delete(M32(self) - HEADER);
    M32(self) = EMPTY_TEXT;
}

void fs98mfc_5514_release_data(fs98_addr header)        /* 5f402896 */
{
    if (header != EMPTY_HEADER && decrement(header) <= 0)
        fs98mfc_825_delete(header);
}

void fs98mfc_2068_copy_before_write(fs98_addr self)     /* 5f4028e3 */
{
    fs98_addr data = M32(self);

    if ((int32_t)REFS(data) <= 1)
        return;
    fs98mfc_5513_release(self);                 /* the old data stays: it had other references */
    fs98mfc_1585_alloc_buffer(self, LENGTH(data));
    copy(M32(self), data, LENGTH(data) + 1);
}

/* 5f40368a: releases before it allocates, so a failed allocation leaves the empty string */
void fs98mfc_1584_alloc_before_write(fs98_addr self, int32_t length)
{
    fs98_addr data = M32(self);

    if ((int32_t)REFS(data) > 1 || length > (int32_t)ROOM(data)) {
        fs98mfc_5513_release(self);
        fs98mfc_1585_alloc_buffer(self, length);
    }
}

void fs98mfc_1636_assign_copy(fs98_addr self, int32_t length, fs98_addr text)        /* 5f40365d */
{
    fs98mfc_1584_alloc_before_write(self, length);
    copy(M32(self), text, length);
    LENGTH(M32(self)) = length;
    M8(M32(self) + length) = 0;
}

void fs98mfc_2027_concat_copy(fs98_addr self, int32_t length1, fs98_addr text1, int32_t length2, fs98_addr text2)     /* 5f40e7a9 */
{
    if (!(length1 + length2))
        return;
    fs98mfc_1585_alloc_buffer(self, length1 + length2);
    copy(M32(self), text1, length1);
    copy(M32(self) + length1, text2, length2);
}

void fs98mfc_2028_concat_in_place(fs98_addr self, int32_t length, fs98_addr text)     /* 5f40e7e8 */
{
    fs98_addr data;

    if (!length)
        return;
    data = M32(self);
    if ((int32_t)REFS(data) > 1 || (int32_t)(length + LENGTH(data)) > (int32_t)ROOM(data)) {
        fs98mfc_2027_concat_copy(self, LENGTH(data), data, length, text);
        fs98mfc_5514_release_data(data - HEADER);
        return;
    }
    copy(data + LENGTH(data), text, length);
    LENGTH(M32(self)) += length;
    M8(M32(self) + LENGTH(M32(self))) = 0;
}

void fs98mfc_1589_alloc_copy(fs98_addr self, fs98_addr to, int32_t length, int32_t start, int32_t extra)     /* 5f40f803 */
{
    if (!(length + extra)) {
        M32(to) = EMPTY_TEXT;
        return;
    }
    fs98mfc_1585_alloc_buffer(to, length + extra);
    copy(M32(to), M32(self) + start, length);
}

/* --- the ordinals --- */

/* 5f40561a, 5f41b73f. RETAIL BUG (kept): MFC-1: a locked source is copied up to its first NUL, not by its length. */
fs98_addr fs98mfc_535_cstring_copy(fs98_addr self, fs98_addr source)
{
    fs98_addr data = M32(source);

    if ((int32_t)REFS(data) < 0) {
        M32(self) = EMPTY_TEXT;
        fs98mfc_860_assign_text(self, M32(source));
    } else {
        M32(self) = data;
        increment(data - HEADER);
    }
    return self;
}

fs98_addr fs98mfc_537_cstring_text(fs98_addr self, fs98_addr text)    /* 5f40bac1 */
{
    int32_t length;

    M32(self) = EMPTY_TEXT;
    if (text && !(text >> 16)) {                /* a resource's number */
        fs98mfc_4160_load_string(self, (uint16_t)text);
    } else if ((length = text_length(text)) != 0) {
        fs98mfc_1585_alloc_buffer(self, length);
        copy(M32(self), text, length);
    }
    return self;
}

fs98_addr fs98mfc_540_cstring(fs98_addr self)   /* 5f40140d */
{
    M32(self) = EMPTY_TEXT;
    return self;
}

void fs98mfc_800_cstring_delete(fs98_addr self)     /* 5f401a9d: does not reset the string */
{
    fs98_addr header = M32(self) - HEADER;

    if (header != EMPTY_HEADER && decrement(header) <= 0)
        fs98mfc_825_delete(M32(self) - HEADER);
}

fs98_addr fs98mfc_858_assign(fs98_addr self, fs98_addr source)        /* 5f401649 */
{
    fs98_addr data = M32(self), from = M32(source);

    if (data == from)
        return self;
    if (((int32_t)REFS(data) < 0 && data - HEADER != EMPTY_HEADER) || (int32_t)REFS(from) < 0) {
        fs98mfc_1636_assign_copy(self, LENGTH(from), from);
    } else {
        fs98mfc_5513_release(self);
        M32(self) = M32(source);
        increment(M32(source) - HEADER);
    }
    return self;
}

fs98_addr fs98mfc_860_assign_text(fs98_addr self, fs98_addr text)     /* 5f403636 */
{
    fs98mfc_1636_assign_copy(self, text_length(text), text);
    return self;
}

fs98_addr fs98mfc_924_plus_text(fs98_addr result, fs98_addr string, fs98_addr text)       /* 5f416463 */
{
    uint32_t temp;
    fs98_addr t = fs98_handle(&temp);
    int32_t length;

    fs98mfc_540_cstring(t);
    length = text_length(text);
    fs98mfc_2027_concat_copy(t, LENGTH(M32(string)), M32(string), length, text);
    fs98mfc_535_cstring_copy(result, t);
    fs98mfc_800_cstring_delete(t);
    return result;
}

fs98_addr fs98mfc_925_char_plus(fs98_addr result, uint32_t c, fs98_addr string)       /* 5f45a69a */
{
    uint32_t temp, character = c;
    fs98_addr t = fs98_handle(&temp);

    fs98mfc_540_cstring(t);
    fs98mfc_2027_concat_copy(t, 1, fs98_handle(&character), LENGTH(M32(string)), M32(string));
    fs98mfc_535_cstring_copy(result, t);
    fs98mfc_800_cstring_delete(t);
    return result;
}

fs98_addr fs98mfc_939_append(fs98_addr self, fs98_addr source)        /* 5f40f319 */
{
    fs98_addr from = M32(source);

    fs98mfc_2028_concat_in_place(self, LENGTH(from), from);
    return self;
}

fs98_addr fs98mfc_940_append_char(fs98_addr self, uint32_t c)         /* 5f4601d9: a NUL counts */
{
    uint32_t character = c;

    fs98mfc_2028_concat_in_place(self, 1, fs98_handle(&character));
    return self;
}

fs98_addr fs98mfc_941_append_text(fs98_addr self, fs98_addr text)     /* 5f40e82b */
{
    fs98mfc_2028_concat_in_place(self, text_length(text), text);
    return self;
}

void fs98mfc_2614_empty(fs98_addr self)         /* 5f4036ff, 5f41aea8 */
{
    fs98_addr data = M32(self);

    if (!LENGTH(data))
        return;
    if ((int32_t)REFS(data) >= 0)
        fs98mfc_5513_release(self);
    else
        fs98mfc_860_assign_text(self, fs98mfc_cd + FS98MFC_PRIVATE_empty_text);
}

static int found_at(fs98_addr self, const uint8_t *found)
{
    return found ? (int)(fs98_handle(found) - M32(self)) : -1;
}

int fs98mfc_2763_find_char(fs98_addr self, uint32_t c)        /* 5f4086b8 */
{
    return found_at(self, _mbschr(fs98_ptr(M32(self)), (uint8_t)c));
}

int fs98mfc_2764_find_text(fs98_addr self, fs98_addr text)    /* 5f45a7f1 */
{
    return found_at(self, _mbsstr(fs98_ptr(M32(self)), fs98_ptr(text)));
}

int fs98mfc_2784_find_one_of(fs98_addr self, fs98_addr set)   /* 5f460247 */
{
    return found_at(self, _mbspbrk(fs98_ptr(M32(self)), fs98_ptr(set)));
}

fs98_addr fs98mfc_2915_get_buffer(fs98_addr self, int32_t length)     /* 5f402845 */
{
    fs98_addr data = M32(self);

    if ((int32_t)REFS(data) > 1 || length > (int32_t)ROOM(data)) {
        int32_t old = LENGTH(data);

        if (length < old)
            length = old;
        fs98mfc_1585_alloc_buffer(self, length);
        copy(M32(self), data, old + 1);
        LENGTH(M32(self)) = old;
        fs98mfc_5514_release_data(data - HEADER);
    }
    return M32(self);
}

void fs98mfc_5572_release_buffer(fs98_addr self, int32_t length)      /* 5f4028bb */
{
    fs98mfc_2068_copy_before_write(self);
    if (length == -1)
        length = lstrlenA(fs98_ptr(M32(self)));
    LENGTH(M32(self)) = length;
    M8(M32(self) + length) = 0;
}

/* The common end of #4129, #4278 and #5710: `count` characters from `start` in a temporary, copied to the result. */
static fs98_addr substring(fs98_addr self, fs98_addr result, int32_t count, int32_t start)
{
    uint32_t temp;
    fs98_addr t = fs98_handle(&temp);

    fs98mfc_540_cstring(t);
    fs98mfc_1589_alloc_copy(self, t, count, start, 0);
    fs98mfc_535_cstring_copy(result, t);
    fs98mfc_800_cstring_delete(t);
    return result;
}

fs98_addr fs98mfc_4129_left(fs98_addr self, fs98_addr result, int32_t count)          /* 5f40f83e */
{
    if (count < 0)
        count = 0;
    else if (count > (int32_t)LENGTH(M32(self)))
        count = LENGTH(M32(self));
    return substring(self, result, count, 0);
}

fs98_addr fs98mfc_4278_mid_count(fs98_addr self, fs98_addr result, int32_t first, int32_t count)     /* 5f40f772 */
{
    int32_t length;

    if (first < 0)
        first = 0;
    if (count < 0)
        count = 0;
    length = LENGTH(M32(self));
    if ((int32_t)((uint32_t)first + count) > length)
        count = length - first;
    if (first > length)
        count = 0;
    return substring(self, result, count, first);
}

fs98_addr fs98mfc_4277_mid(fs98_addr self, fs98_addr result, int32_t first)          /* 5f40f74f */
{
    fs98mfc_4278_mid_count(self, result, first, LENGTH(M32(self)) - first);
    return result;
}

fs98_addr fs98mfc_5710_right(fs98_addr self, fs98_addr result, int32_t count)        /* 5f45a6fc */
{
    if (count < 0)
        count = 0;
    else if (count > (int32_t)LENGTH(M32(self)))
        count = LENGTH(M32(self));
    return substring(self, result, count, LENGTH(M32(self)) - count);
}

/* 5f409d3b, 5f41c472 */
int fs98mfc_4160_load_string(fs98_addr self, uint32_t id)
{
    uint8_t buffer[0x100];
    int32_t got = fs98mfc_1194_load_string(id, fs98_handle(buffer), sizeof buffer);
    int32_t room = sizeof buffer;

    if (sizeof buffer - got > 2) {
        fs98mfc_860_assign_text(self, fs98_handle(buffer));
        return got > 0;
    }
    do {
        room += sizeof buffer;
        got = fs98mfc_1194_load_string(id, fs98mfc_2915_get_buffer(self, room - 1), room);
    } while (room - got <= 2);
    fs98mfc_5572_release_buffer(self, -1);
    return got > 0;
}

/* 5f401dfe. The length is estimated from the format and the arguments, then vsprintf writes into a buffer of that size.
 * RETAIL BUG (kept): MFC-2: %e %f %g %G count 128 bytes, so a large one overruns the block; %E counts
 * none and its argument is not stepped over, so a later %s takes its words. A precision also cuts the count below the width. */
void fs98mfc_2827_format_v(fs98_addr self, fs98_addr format, fs98_addr args)
{
    int32_t total = 0;
    fs98_addr s = format, cursor = args;

#define NEXT() (s = fs98_handle(_mbsinc(fs98_ptr(s))))
#define ARGUMENT() (cursor += 4, M32(cursor - 4))
    for (; M8(s); NEXT()) {
        int32_t width = 0, precision = 0, item = 0, modifier = 0, size;
        uint8_t c;

        if (M8(s) != '%' || (NEXT(), M8(s) == '%')) {
            total += _mbclen(fs98_ptr(s));
            continue;
        }
        for (c = M8(s); c; NEXT(), c = M8(s)) {
            if (c == '#')
                total += 2;
            else if (c == '*')
                width = ARGUMENT();
            else if (c != '-' && c != '+' && c != '0' && c != ' ')
                break;
        }
        if (!width) {
            width = atoi(fs98_ptr(s));
            while ((c = M8(s)) != 0 && _ismbcdigit((int8_t)c))
                NEXT();
        }
        if (M8(s) == '.') {
            NEXT();
            if (M8(s) == '*') {
                precision = ARGUMENT();
                NEXT();
            } else {
                precision = atoi(fs98_ptr(s));
                while ((c = M8(s)) != 0 && _ismbcdigit((int8_t)c))
                    NEXT();
            }
        }
        switch ((int8_t)M8(s)) {
        case 'h': modifier = 0x10000; NEXT(); break;
        case 'l': modifier = 0x20000; NEXT(); break;
        case 'F': case 'L': case 'N': NEXT(); break;
        }
        switch ((int8_t)M8(s) | modifier) {
        case 's': case 's' | 0x10000: case 'S' | 0x10000: {
            fs98_addr text = ARGUMENT();
            item = !text ? 6 : (item = lstrlenA(fs98_ptr(text))) < 1 ? 1 : item;
            break;
        }
        case 'S': case 's' | 0x20000: case 'S' | 0x20000: {
            fs98_addr text = ARGUMENT();
            item = !text ? 6 : (item = wcslen(fs98_ptr(text))) < 1 ? 1 : item;
            break;
        }
        case 'c': case 'C': case 'c' | 0x10000: case 'C' | 0x10000: case 'c' | 0x20000: case 'C' | 0x20000:
            item = 2;
            cursor += 4;
            break;
        }
        if (item) {
            if (item <= width)
                item = width;
            if (precision && item >= precision)
                item = precision;
            total += item;
            continue;
        }
        switch ((int8_t)M8(s)) {
        case 'd': case 'i': case 'o': case 'p': case 'u': case 'x': case 'X':
            cursor += 4;
            size = 0x20;
            break;
        case 'e': case 'f': case 'g': case 'G':
            cursor += 8;
            size = 0x80;
            break;
        case 'n':
            cursor += 4;
            continue;
        default:
            continue;
        }
        total += (int32_t)((uint32_t)precision + width) < size ? size : (int32_t)((uint32_t)precision + width);
    }
#undef NEXT
#undef ARGUMENT
    fs98mfc_2915_get_buffer(self, total);
    vsprintf(fs98_ptr(M32(self)), fs98_ptr(format), (va_list)fs98_ptr(args));
    fs98mfc_5572_release_buffer(self, -1);
}

void fs98mfc_2818_format(fs98_addr self, fs98_addr format, fs98_addr args)        /* 5f401deb */
{
    fs98mfc_2827_format_v(self, format, args);
}

/* 5f45a811, funclet 5f48f799. The loaded format is a string of its own when the formatting allocates, so this one cleanup is kept.
 * The owner stays out of line: its frame is what Windows unwinds. */
#ifdef FS98_RETAIL_ABI
struct format_frame { struct fs98_world_unwind unwind; uint32_t temp; };

static void delete_format(struct fs98_world_unwind *frame)
{
    fs98mfc_800_cstring_delete(fs98_handle(&((struct format_frame *)frame)->temp));
}
#endif

__attribute__((noinline)) void fs98mfc_2817_format_resource(fs98_addr self, uint32_t id, fs98_addr args)
{
#ifdef FS98_RETAIL_ABI
    struct format_frame frame;
#else
    struct { uint32_t temp; } frame;
#endif
    fs98_addr t = fs98_handle(&frame.temp);

    fs98mfc_540_cstring(t);
#ifdef FS98_RETAIL_ABI
    world_unwind_enter(&frame.unwind, delete_format);
#endif
    fs98mfc_4160_load_string(t, id);
    fs98mfc_2827_format_v(self, frame.temp, args);
#ifdef FS98_RETAIL_ABI
    world_unwind_leave(&frame.unwind);
#endif
    fs98mfc_800_cstring_delete(t);
}
