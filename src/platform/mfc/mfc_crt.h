/* The imports the CD's bodies call, each from the same DLL: no built-in or mingw function may stand in (compile with -fno-builtin). */
#ifndef FS98MFC_CRT_H
#define FS98MFC_CRT_H

#include <stdarg.h>
#include <stdint.h>

#define CRT __declspec(dllimport) __cdecl
CRT void *malloc(uint32_t size);
CRT void free(void *block);
CRT char *_strdup(const char *text);
CRT uint8_t *_mbsrchr(const uint8_t *text, unsigned int c);
CRT void *memset(void *to, int value, uint32_t size);
CRT void *memcpy(void *to, const void *from, uint32_t size);
CRT int vsprintf(char *to, const char *format, va_list args);
CRT int atoi(const char *text);
CRT int _ismbcdigit(unsigned int c);
CRT uint32_t _mbclen(const uint8_t *c);
CRT uint8_t *_mbsinc(const uint8_t *c);
CRT uint8_t *_mbschr(const uint8_t *text, unsigned int c);
CRT uint8_t *_mbsstr(const uint8_t *text, const uint8_t *found);
CRT uint8_t *_mbspbrk(const uint8_t *text, const uint8_t *set);
CRT uint32_t wcslen(const uint16_t *text);
#undef CRT
__declspec(dllimport) void __stdcall _CxxThrowException(void *object, const void *info) __attribute__((noreturn));

/* windows.h would make these two instructions in line; the CD's code calls KERNEL32 */
__declspec(dllimport) int32_t __stdcall kernel_increment(volatile int32_t *value) __asm__("InterlockedIncrement@4");
__declspec(dllimport) int32_t __stdcall kernel_decrement(volatile int32_t *value) __asm__("InterlockedDecrement@4");

#endif
