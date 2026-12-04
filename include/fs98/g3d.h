/* G3D's typed scalar entries and the external callback used by opcode 0x8c. */
#ifndef FS98_G3D_H
#define FS98_G3D_H

#include "abi.h"

typedef uint32_t (FS98_STDCALL *fs98_g3d_get_point_table)(void);
typedef uint32_t (FS98_STDCALL *fs98_g3d_scale)(uint32_t depth);
typedef void (FS98_STDCALL *fs98_g3d_native_callback)(uint8_t *destination);

#endif
