/* What the CD's copy has that no ordinal of the 240 gives (Story 2.2 Ask First 3): offsets from its loaded base, valid only for the
 * one file whose sha256 mfc_private.c checks at load. Each row names the slice that removes it; tools/check_mfc42.py fails the build
 * when a FUNCTION row's slice is done. */
#ifndef FS98MFC_PRIVATE_H
#define FS98MFC_PRIVATE_H

#include <stdint.h>
#include "fs98/abi.h"
#include "fs98mfc_layout.h"

#define FS98MFC_PRIVATE_TABLE(X) \
    X(FUNCTION, thread_state, 0x10fd, "2.4a")   /* #1169, cdecl; the state exists from start-up on */ \
    X(FUNCTION, lock, 0x1271, "2.4a")           /* #1196, stdcall, the lock's number */ \
    X(FUNCTION, unlock, 0x12e2, "2.4a")         /* #1569, stdcall, the lock's number */ \
    X(STORAGE, empty_data, 0xc86c0, "2.8b")     /* holds the address of the empty string's header */ \
    X(STORAGE, empty_string, 0xc86c4, "2.8b")   /* the empty CString */ \
    X(STORAGE, empty_text, 0xcbe90, "2.8b")     /* the empty C text */ \
    X(STORAGE, object_vtable, 0x980c4, "2.8a")  /* the vtables and class records that the code of 2.3b writes and returns */ \
    X(STORAGE, object_class, 0x98000, "2.8a") \
    X(STORAGE, exception_vtable, 0x980a4, "2.8a") \
    X(STORAGE, exception_class, 0x98020, "2.8a") \
    X(STORAGE, obarray_vtable, 0x985f4, "2.8a") \
    X(STORAGE, obarray_class, 0xc8440, "2.8a") \
    X(STORAGE, uintarray_vtable, 0x9865c, "2.8a") \
    X(STORAGE, uintarray_class, 0x98630, "2.8a")

#define FS98MFC_PRIVATE_ENUM(kind, name, offset, owner) FS98MFC_PRIVATE_##name = offset,
enum { FS98MFC_PRIVATE_TABLE(FS98MFC_PRIVATE_ENUM) };
_Static_assert((int)FS98MFC_PRIVATE_empty_data == FS98MFC_CD_EMPTY_DATA && (int)FS98MFC_PRIVATE_empty_string == FS98MFC_CD_EMPTY_STRING
               && (int)FS98MFC_PRIVATE_empty_text == FS98MFC_CD_EMPTY_TEXT, "the table and the layouts name the same places");

typedef fs98_addr mfc_thread_state_fn(void);
typedef void __stdcall mfc_lock_fn(uint32_t number);

extern fs98_addr fs98mfc_cd;    /* the CD copy's base, set once at load */

int fs98mfc_private_load(void); /* 0: MFC42CD.DLL is not the file the table was read from */

#endif
