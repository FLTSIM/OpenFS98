/* Typed G3D entries, its native callback, and HG2D's drawing slots. */
#ifndef FS98_G3D_H
#define FS98_G3D_H

#include "abi.h"

#if !defined(FS98_RETAIL_ABI)
typedef void (FS98_STDCALL *fs98_g3d_normalise)(fs98_addr vertex);
typedef fs98_addr (*fs98_g3d_next_instruction)(fs98_addr program);
typedef uint32_t (*fs98_g3d_run_program)(fs98_addr program, fs98_addr destination);
typedef uint32_t (*fs98_g3d_run_in_context)(fs98_addr program, fs98_addr context,
                                            fs98_addr destination);
#endif

typedef uint32_t (FS98_STDCALL *fs98_g3d_get_point_table)(void);
typedef uint32_t (FS98_STDCALL *fs98_g3d_scale)(uint32_t depth);
typedef void (FS98_STDCALL *fs98_g3d_native_callback)(uint8_t *destination);
typedef uint32_t (FS98_STDCALL *fs98_hg2d_flat_vertex)(uint32_t record, uint32_t x,
                                                       uint32_t y, uint32_t depth);
typedef void (FS98_STDCALL *fs98_hg2d_fixed_line)(fs98_addr surface, uint32_t x,
                                                 uint32_t y, uint32_t end_x, uint32_t end_y);

typedef void (FS98_STDCALL *fs98_hg2d_text)(fs98_addr surface, uint32_t x,
                                          uint32_t y, uint32_t depth,
                                          fs98_addr text, uint32_t flags);

typedef void (FS98_STDCALL *fs98_hg2d_flat_close)(fs98_addr surface);

typedef uint32_t (FS98_STDCALL *fs98_hg2d_depth_point)(uint32_t record, uint32_t x,
                                                       uint32_t y, uint32_t depth);

typedef void (FS98_STDCALL *fs98_hg2d_shaded_vertex)(fs98_addr record, uint32_t x,
                                                   uint32_t y, uint32_t depth, uint32_t shade);
typedef void (FS98_STDCALL *fs98_hg2d_shaded_close)(fs98_addr surface);

typedef void (FS98_STDCALL *fs98_hg2d_textured_vertex)(fs98_addr record, uint32_t x,
                                                     uint32_t y, uint32_t depth,
                                                     uint32_t u, uint32_t v);
typedef void (FS98_STDCALL *fs98_hg2d_textured_close)(fs98_addr surface);

typedef void (FS98_STDCALL *fs98_hg2d_shaded_textured_vertex)(fs98_addr record, uint32_t x,
                                                            uint32_t y, uint32_t depth,
                                                            uint32_t u, uint32_t v, uint32_t shade);
typedef void (FS98_STDCALL *fs98_hg2d_shaded_textured_close)(fs98_addr surface);

#endif
