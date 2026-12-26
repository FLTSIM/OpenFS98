/* CString (Story 2.3a): the ordinals and the internal functions under them. A string is one dword that holds the address of its text;
 * struct fs98mfc_string_data lies before the text. `self` is that dword's address. */
#ifndef FS98MFC_CSTRING_H
#define FS98MFC_CSTRING_H

#include <stdint.h>
#include "fs98/abi.h"

/* internals, named by their ordinals in the CD's DLL */
fs98_addr fs98mfc_1158_empty_string(void);
int fs98mfc_1194_load_string(uint32_t id, fs98_addr buffer, int32_t room);
void fs98mfc_1584_alloc_before_write(fs98_addr self, int32_t length);
void fs98mfc_1585_alloc_buffer(fs98_addr self, int32_t length);
void fs98mfc_1589_alloc_copy(fs98_addr self, fs98_addr to, int32_t length, int32_t start, int32_t extra);
void fs98mfc_1636_assign_copy(fs98_addr self, int32_t length, fs98_addr text);
void fs98mfc_2027_concat_copy(fs98_addr self, int32_t length1, fs98_addr text1, int32_t length2, fs98_addr text2);
void fs98mfc_2028_concat_in_place(fs98_addr self, int32_t length, fs98_addr text);
void fs98mfc_2068_copy_before_write(fs98_addr self);
void fs98mfc_2827_format_v(fs98_addr self, fs98_addr format, fs98_addr args);
void fs98mfc_5513_release(fs98_addr self);
void fs98mfc_5514_release_data(fs98_addr header);

/* ordinals */
fs98_addr fs98mfc_535_cstring_copy(fs98_addr self, fs98_addr source);
fs98_addr fs98mfc_537_cstring_text(fs98_addr self, fs98_addr text);
fs98_addr fs98mfc_540_cstring(fs98_addr self);
void fs98mfc_800_cstring_delete(fs98_addr self);
fs98_addr fs98mfc_858_assign(fs98_addr self, fs98_addr source);
fs98_addr fs98mfc_860_assign_text(fs98_addr self, fs98_addr text);
fs98_addr fs98mfc_924_plus_text(fs98_addr result, fs98_addr string, fs98_addr text);
fs98_addr fs98mfc_925_char_plus(fs98_addr result, uint32_t c, fs98_addr string);
fs98_addr fs98mfc_939_append(fs98_addr self, fs98_addr source);
fs98_addr fs98mfc_940_append_char(fs98_addr self, uint32_t c);
fs98_addr fs98mfc_941_append_text(fs98_addr self, fs98_addr text);
void fs98mfc_2614_empty(fs98_addr self);
int fs98mfc_2763_find_char(fs98_addr self, uint32_t c);
int fs98mfc_2764_find_text(fs98_addr self, fs98_addr text);
int fs98mfc_2784_find_one_of(fs98_addr self, fs98_addr set);
void fs98mfc_2817_format_resource(fs98_addr self, uint32_t id, fs98_addr args);
void fs98mfc_2818_format(fs98_addr self, fs98_addr format, fs98_addr args);
fs98_addr fs98mfc_2915_get_buffer(fs98_addr self, int32_t length);
fs98_addr fs98mfc_4129_left(fs98_addr self, fs98_addr result, int32_t count);
int fs98mfc_4160_load_string(fs98_addr self, uint32_t id);
fs98_addr fs98mfc_4277_mid(fs98_addr self, fs98_addr result, int32_t first);
fs98_addr fs98mfc_4278_mid_count(fs98_addr self, fs98_addr result, int32_t first, int32_t count);
void fs98mfc_5572_release_buffer(fs98_addr self, int32_t length);
fs98_addr fs98mfc_5710_right(fs98_addr self, fs98_addr result, int32_t count);

#endif
