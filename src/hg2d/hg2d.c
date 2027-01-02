/* HG2D, module 13. Software/device services and dispatch are implemented.
 * Keep the retail .data layout for whole-image differential testing.
 * See docs/modules/hg2d.md. */
#include <windows.h>
#include "../../include/fs98/image_end.h"
/* Keep the existing preprocessor order for HG2D's device and raster entries. */
#pragma push_macro("FS98_RETAIL_ABI")
#include "../../include/fs98/g3d.h"
#include "../../include/fs98/divide.h"
#pragma pop_macro("FS98_RETAIL_ABI")
#include <stdint.h>

#define STDCALL __attribute__((stdcall))
#define DATA_SIZE 0x28cd0
#define POOL 0x5f60u
#define POOL_END 0x8800u

uint8_t hg2d_image[DATA_SIZE] __attribute__((aligned(4))) = {
#include "hg2d_image.inc"
};
#define WORD(offset) (*(uint32_t *)(hg2d_image + (offset)))
#define ADDRESS(pointer) ((uint32_t)(uintptr_t)(pointer))
#define POINTER(value) ((void *)(uintptr_t)(value))
#define LINKAGE_ADDRESS ADDRESS(hg2d_image + 0x38)
typedef uint32_t (STDCALL *call_one)(uint32_t);
typedef uint32_t (STDCALL *call_four)(uint32_t, uint32_t, uint32_t, uint32_t);
#define HOST_FREE (*(call_one *)((uintptr_t)WORD(4) + 0x214))
#define HOST_ALLOC (*(call_four *)((uintptr_t)WORD(4) + 0x20c))

/* .text+0x5ec20. Only the pixels word marks a record occupied. */
static uint32_t *texture_slot(void)
{
    uint32_t offset;
    for (offset = POOL; offset < POOL_END; offset += 0x34)
        if (WORD(offset) == 0)
            return (uint32_t *)(hg2d_image + offset);
    return NULL;
}

/* .text+0x5ebf0, +0x6c: low byte of each palette word, in place. */
static uint32_t STDCALL texture_remap(uint8_t *pixels)
{
    uint32_t index;
    for (index = 0; index < 0x10000; index++)
        pixels[index] = hg2d_image[0x34c0 + pixels[index] * 2];
    return ADDRESS(pixels);
}

/* .text+0x5ec50, +0xac. */
static __attribute__((used)) uint32_t STDCALL texture_create(const uint32_t *descriptor, uint32_t flags)
{
    uint32_t *texture;
    if (descriptor[1] != 0x100 || descriptor[0] != 1 || flags != 0)
        return 0;
    texture = texture_slot();
    if (!texture)
        return 0;
    texture[0] = descriptor[6];
    if (texture[0] == 0)
        HOST_ALLOC(4, 0x10000, ADDRESS(texture), 0);
    return texture[0] ? ADDRESS(texture) : 0;
}

/* .text+0x5ecb0, +0xa8. Third argument controls the record's second byte. */
static uint32_t STDCALL texture_load(const uint32_t *name, uint32_t selector, uint32_t flags)
{
    uint32_t *texture = texture_slot();
    call_four load;
    if (!texture)
        return 0;
    HOST_ALLOC(4, 0x10000, ADDRESS(texture), 0);
    if (!texture[0])
        return 0;
    load = *(call_four *)((uintptr_t)WORD(0x1c) + 0x1c);
    if (!load(texture[0], ADDRESS(name), selector, 0)) {
        HOST_FREE(ADDRESS(texture));
        texture[0] = 0;
        return 0;
    }
    texture_remap(POINTER(texture[0]));
    if (*name == 0x65646973) /* "side" prefix */
        texture[1] |= 0x100000;
    else
        texture[1] &= ~0x100000u;
    texture[1] = (texture[1] & ~0xff00u) | (flags ? 0xff00u : 0);
    return ADDRESS(texture);
}

static int texture_inside(uint32_t handle)
{
    /* Retail checks the range only, including misaligned handles.
     * RETAIL BUG (kept): HG2D-1 -- no record-alignment test; every caller (free, pixels, update, mip build)
     * accepts an in-range unaligned handle. */
    return handle >= ADDRESS(hg2d_image + POOL) && handle < ADDRESS(hg2d_image + POOL_END);
}

/* .text+0x5d6e0: hardware texture release, also updates shared accounting. */
static uint32_t texture_release(uint32_t *texture)
{
    /* RETAIL BUG (kept): HG2D-2 -- the release clears record +0x1c, zeroes eight scratch dwords at 0x2079a820,
     * decrements the per-level count in the table at 0x2079a800, subtracts from 0x207ba9ec, and discards the
     * COM Release result. */
    uint32_t result = texture[3], index;
    if (result) {
        uint32_t *object = POINTER(result);
        uint32_t *vtable = POINTER(object[0]);
        for (index = 0; index < 8; index++)
            WORD(0x8820 + index * 4) = 0;
        ((call_one)(uintptr_t)vtable[2])(result);
        index = texture[7];
        WORD(0x8800 + index * 4)--;
        result = WORD(0x289ec) - (1u << (((8u - index) * 2) & 31));
        WORD(0x289ec) = result;
    }
    texture[3] = texture[2] = texture[7] = 0;
    return result;
}

/* .text+0x5edc0, +0xb4: mark accessed and return pixels. */
static __attribute__((used)) uint32_t STDCALL texture_pixels(uint32_t handle)
{
    uint32_t *texture = POINTER(handle);
    if (!texture_inside(handle))
        return 0;
    /* RETAIL BUG (kept): HG2D-2 -- the accessed bit is set even for an empty record (texture[0] is 0). */
    texture[1] |= 0x10000;
    return texture[0];
}


#include "../../include/fs98/retail_abi.h"
#include "hg2d_palette.inc"
#include "hg2d_draw.inc"
#include "hg2d_mip_build.inc"
#include "hg2d_mip.inc"
#include "hg2d_projective.inc"
#include "hg2d_mip_dither.inc"
#include "hg2d_matrix.inc"
#include "hg2d_polygon.inc"
#include "hg2d_fill.inc"
#include "hg2d_textured.inc"
#include "hg2d_perspective.inc"
#include "hg2d_affine.inc"
#include "hg2d_perspective_fill.inc"
#include "hg2d_gouraud.inc"
#include "hg2d_blit.inc"
#include "hg2d_disc.inc"
#include "hg2d_fan.inc"
#include "hg2d_resource.inc"
#include "hg2d_init.inc"
#include "hg2d_device_palette.inc"
#include "hg2d_device_pixels.inc"
#include "hg2d_device_states.inc"
#include "hg2d_device_shutdown.inc"
#include "hg2d_device_config.inc"
#include "hg2d_device_formats.inc"
#include "hg2d_device_select_format.inc"
#include "hg2d_device_flush.inc"
#include "hg2d_device_colour.inc"
#include "hg2d_device_create.inc"
#include "hg2d_device_surfaces.inc"
#include "hg2d_device_reduce.inc"
#include "hg2d_device_upload.inc"
#include "hg2d_device_prepare.inc"
#include "hg2d_device_texture.inc"
#include "hg2d_device_batch.inc"
#include "hg2d_device_points.inc"
#include "hg2d_device_commit.inc"
#include "hg2d_device_lines.inc"
#include "hg2d_scale.h"
#include "hg2d_device_vertices.inc"
#include "hg2d_device_projected.inc"
/* PE export names stay undecorated in both builds. With the ABI off,
 * resolve each name directly to its stdcall C symbol on Win32. */
#if defined(_WIN32)
#if defined(__i386__) && !defined(FS98_RETAIL_ABI)
#define DEVICE_EXPORT(name, bytes) " -export:hg2d_device_" #name "=hg2d_device_" #name "@" #bytes
#else
#define DEVICE_EXPORT(name, bytes) " -export:hg2d_device_" #name
#endif
__asm__(".section .drectve\n.ascii \""
    DEVICE_EXPORT(point, 12)
    DEVICE_EXPORT(depth_point, 16)
    DEVICE_EXPORT(commit, 4)
    DEVICE_EXPORT(nop, 12)
    DEVICE_EXPORT(fixed_line, 20)
    DEVICE_EXPORT(horizontal, 16)
    DEVICE_EXPORT(vertical, 16)
    DEVICE_EXPORT(line, 20)
    DEVICE_EXPORT(frame, 20)
    DEVICE_EXPORT(palette_vertex, 20)
    DEVICE_EXPORT(uv_vertex, 24)
    DEVICE_EXPORT(intensity_vertex, 28)
    DEVICE_EXPORT(projected_vertex, 16)
    " \"\n.text\n");
#undef DEVICE_EXPORT
#endif
#include "hg2d_device_text.inc"
#include "hg2d_device_disc.inc"
#include "../../include/fs98/left.h"
#include "hg2d_device_scene.inc"

/* What these slots leave is retail's: see include/fs98/keep.h.  +0x24 has its third argument
 * in ecx throughout. */
#include "../../include/fs98/keep.h"
#if defined(FS98_RETAIL_ABI)
FS98_ENTRY(draw_depth_point_entry, "_draw_depth_point@16", 16, 0, "", "movl 12(%esp), %ecx\n\t")
FS98_KEEP_ECX_EDX(palette_select_entry, "_palette_select", 4)
void palette_select_entry(void);
#endif
FS98_KEEP_EDX(colour_convert_entry, "_colour_convert@12", 12)
FS98_KEEP_EDX(colour_remap_entry, "_colour_remap@8", 8)
FS98_KEEP_ECX_EDX(texture_create_entry, "_texture_create@8", 8)    /* +0xac: a rejected descriptor keeps both */
void draw_depth_point_entry(void);
void colour_convert_entry(void);
void colour_remap_entry(void);
void texture_create_entry(void);

/* Story 1.9j5b1: +0x18, +0xb0, +0xb4 and +0xb8 leave retail's eax, ecx and edx: see include/fs98/left.h.  r starts as the caller's,
 * so what a path does not write is kept.  Both builds share the bodies; r is NULL without the adapters. */
/* .text+0x5ed60.  After a release retail leaves ecx = (8 - level) * 2 and edx = -1 << ecx; after the free, what the host left. */
static uint32_t texture_destroy_at(uint32_t handle, uint32_t flags, uint32_t *r)
{
    uint32_t *texture = POINTER(handle), result, level;
    /* RETAIL BUG (kept): HG2D-2 -- G3D passes Linkage in eax and reads the result. */
    if (!texture_inside(handle))
        return LINKAGE_ADDRESS;
    result = texture[3];
    if (result) {
        level = texture[7];
        result = texture_release(texture);
#if defined(FS98_RETAIL_ABI)
        r[LEFT_ECX] = (8u - level) * 2;
        r[LEFT_EDX] = 0xffffffffu << (r[LEFT_ECX] & 31);
#else
        (void)level;
#endif
    }
    if (texture[0] && !(flags & 1)) {
#if defined(FS98_RETAIL_ABI)
        r[LEFT_EAX] = WORD(4);
        result = fs98_left_call(r, HOST_FREE, 1, ADDRESS(texture));
#else
        result = HOST_FREE(ADDRESS(texture));
#endif
    }
    /* RETAIL BUG (kept): HG2D-2 -- free clears only the first four dwords of the record. */
    texture[0] = texture[1] = texture[2] = texture[3] = 0;
    (void)r;
    return result;
}

/* .text+0x5edf0: `caller` is eax, whose upper bytes a path without a remap keeps. */
static uint32_t texture_update_at(uint32_t handle, uint32_t flags, uint32_t caller)
{
    uint32_t *texture = POINTER(handle), result;
    /* RETAIL BUG (kept): HG2D-2 -- MAIN passes Linkage in eax. */
    if (!texture_inside(handle))
        return caller;
    texture[1] &= ~0x10000u;
    result = (caller & ~0xffu) | (flags & 0xff);
    if (flags & 3) {
        if (flags & 2)
            result = texture_remap(POINTER(texture[0]));
        texture[1] = (texture[1] & ~0x40000u) | 0x20000;
    }
    return result;
}

#if defined(FS98_RETAIL_ABI)
static void STDCALL __attribute__((used)) draw_flush_left(uint32_t *r)
{
    /* ecx and edx of the dirty path are whatever the C realize leaves, not yet retail's (+0x5c, Story 1.9j5c). */
    uint32_t dirty = HALF(0x36c0), left[3] = { r[LEFT_ECX], r[LEFT_EDX], r[LEFT_EAX] };
    fs98_left_call(left, (const void *)draw_flush, 0);
    if (dirty) {
        r[LEFT_ECX] = left[LEFT_ECX];
        r[LEFT_EDX] = left[LEFT_EDX];
        r[LEFT_EAX] = left[LEFT_EAX];
    }
}

static void STDCALL __attribute__((used)) texture_destroy_left(uint32_t handle, uint32_t flags, uint32_t *r)
{
    uint32_t result;
    if (!texture_inside(handle))
        return;
    result = texture_destroy_at(handle, flags, r);
    r[LEFT_EAX] = result;
}

static void STDCALL __attribute__((used)) texture_pixels_left(uint32_t handle, uint32_t *r)
{
    r[LEFT_EAX] = texture_pixels(handle);
    if (texture_inside(handle))
        r[LEFT_ECX] = ((const uint32_t *)POINTER(handle))[1];
}

/* The paths of the second argument's low two bits. */
static void STDCALL __attribute__((used)) texture_update_left(uint32_t handle, uint32_t flags, uint32_t *r)
{
    const uint32_t *texture = POINTER(handle);
    if (!texture_inside(handle))
        return;
    r[LEFT_EDX] = texture[1] & ~0x10000u;       /* as retail stores it before the second write */
    r[LEFT_EAX] = texture_update_at(handle, flags, r[LEFT_EAX]);
    if (flags & 3) {
        r[LEFT_ECX] = texture[1];
        if (flags & 2)
            r[LEFT_EDX] = ((const uint8_t *)POINTER(texture[0]))[0xffff];
    }
}
FS98_LEFT(draw_flush_abi, draw_flush_left, 0, 4);
FS98_LEFT(texture_destroy_abi, texture_destroy_left, 2, 12);
FS98_LEFT(texture_pixels_abi, texture_pixels_left, 1, 8);
FS98_LEFT(texture_update_abi, texture_update_left, 2, 12);
void draw_flush_abi(void);
void texture_destroy_abi(void);
void texture_pixels_abi(void);
void texture_update_abi(void);
#define HG2D_LEFT(entry, function) entry
#else
static uint32_t STDCALL texture_destroy(uint32_t handle, uint32_t flags)
{
    return texture_destroy_at(handle, flags, NULL);
}

static uint32_t STDCALL texture_update(uint32_t handle, uint32_t flags)
{
    return texture_update_at(handle, flags, LINKAGE_ADDRESS);
}
#define HG2D_LEFT(entry, function) function
#endif

__asm__(".globl _ImportTable\n.set _ImportTable, _hg2d_image\n"
        ".globl _Linkage\n.set _Linkage, _hg2d_image + 0x38\n");

/* +0x08, 0x2073104a: retail's teardown is a register-preserving no-op. */
void module_deinit(void);
__asm__(".text\n_module_deinit:\n\tpushl %ebx\n\tpushl %esi\n\tpushl %edi\n\t"
        "popl %edi\n\tpopl %esi\n\tpopl %ebx\n\tret\n");

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    FS98_IMAGE_END_IN(hg2d_image);  /* not FS98_IMAGE_END: a helper function would add an FDE to this TU's .eh_frame */
    FS98_IMAGE_END_IN(device_guids);  /* the owner of rdata=0x61050 (tools/data_images.txt); the 12 tail arrays follow, tails=hg2d */
    FS98_IMAGE_END_IN(projective_mip_fog_tails);
    FS98_IMAGE_END_IN(projective_mip_tails);
    FS98_IMAGE_END_IN(projective_tails);
    FS98_IMAGE_END_IN(projective_key_fog_tails);
    FS98_IMAGE_END_IN(projective_fog_tails);
    FS98_IMAGE_END_IN(projective_key_tails);
    FS98_IMAGE_END_IN(projective_mip_dither_fog_tails);
    FS98_IMAGE_END_IN(projective_mip_dither_tails);
    FS98_IMAGE_END_IN(projective_dither_key_fog_tails);
    FS98_IMAGE_END_IN(projective_dither_key_tails);
    FS98_IMAGE_END_IN(projective_dither_tails);
    FS98_IMAGE_END_IN(projective_dither_fog_tails);
    (void)instance;
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
#define HG2D_DATA_POINTER(at, target) WORD(at) = ADDRESS(hg2d_image + (target));
#include "hg2d_pointers.inc"
#undef HG2D_DATA_POINTER
        WORD(0x38 + 0x04) = ADDRESS(module_init);
        WORD(0x38 + 0x08) = ADDRESS(module_deinit);
        WORD(0x38 + 0x18) = ADDRESS(HG2D_LEFT(draw_flush_abi, draw_flush));
#if defined(FS98_RETAIL_ABI)
#define SOFTWARE_ENTRY(name) name
#else
#define SOFTWARE_ENTRY(name) name##_body
#endif
        WORD(0x38 + 0x1c) = ADDRESS(SOFTWARE_ENTRY(draw_point));
        WORD(0x38 + 0x20) = ADDRESS(draw_nop);
#if defined(FS98_RETAIL_ABI)
        WORD(0x38 + 0x24) = ADDRESS(FS98_KEPT(draw_depth_point_entry, draw_depth_point));
#else
        WORD(0x38 + 0x24) = ADDRESS(draw_depth_point_native);
#endif
#if defined(FS98_RETAIL_ABI)
        WORD(0x38 + 0x28) = ADDRESS(draw_text);
#else
        WORD(0x38 + 0x28) = ADDRESS(draw_text_native);
#endif
        WORD(0x38 + 0x2c) = ADDRESS(SOFTWARE_ENTRY(draw_horizontal));
        WORD(0x38 + 0x30) = ADDRESS(SOFTWARE_ENTRY(draw_vertical));
        WORD(0x38 + 0x34) = ADDRESS(SOFTWARE_ENTRY(draw_line));
#if defined(FS98_RETAIL_ABI)
        WORD(0x38 + 0x38) = ADDRESS(SOFTWARE_ENTRY(draw_fixed_line));
#else
        WORD(0x38 + 0x38) = ADDRESS(draw_fixed_line_native);
#endif
        WORD(0x38 + 0x3c) = ADDRESS(SOFTWARE_ENTRY(draw_frame));
#if defined(FS98_RETAIL_ABI)
        WORD(0x38 + 0x40) = ADDRESS(polygon_close);
        WORD(0x38 + 0x44) = ADDRESS(polygon_vertex);
#else
        WORD(0x38 + 0x40) = ADDRESS(polygon_close_native);
        WORD(0x38 + 0x44) = ADDRESS(polygon_vertex_native);
#endif
#undef SOFTWARE_ENTRY
#if defined(FS98_RETAIL_ABI)
        WORD(0x38 + 0x48) = ADDRESS(textured_vertex);
        WORD(0x38 + 0x4c) = ADDRESS(affine_close);
#else
        WORD(0x38 + 0x48) = ADDRESS(textured_vertex_native);
        WORD(0x38 + 0x4c) = ADDRESS(affine_close_native);
#endif
#if defined(FS98_RETAIL_ABI)
        WORD(0x38 + 0x50) = ADDRESS(perspective_vertex);
        WORD(0x38 + 0x54) = ADDRESS(perspective_close);
#else
        WORD(0x38 + 0x50) = ADDRESS(perspective_vertex_native);
        WORD(0x38 + 0x54) = ADDRESS(perspective_close_native);
#endif
        WORD(0x38 + 0x58) = ADDRESS(resource_palette_default);
        WORD(0x38 + 0x68) = ADDRESS(resource_palette_load);
        WORD(0x38 + 0x5c) = ADDRESS(palette_realize);
#if defined(FS98_RETAIL_ABI)
        WORD(0x38 + 0x60) = ADDRESS(palette_refresh_entry);
        WORD(0x38 + 0x64) = ADDRESS(palette_force);
        WORD(0x38 + 0x7c) = ADDRESS(FS98_KEPT(palette_select_entry, palette_select));
#else
        WORD(0x38 + 0x60) = ADDRESS(palette_refresh_body);
        WORD(0x38 + 0x64) = ADDRESS(palette_force_body);
        WORD(0x38 + 0x7c) = ADDRESS(palette_select_body);
#endif
        WORD(0x38 + 0x70) = ADDRESS(FS98_KEPT(colour_convert_entry, colour_convert));
#if defined(FS98_RETAIL_ABI)
        WORD(0x38 + 0x74) = ADDRESS(gouraud_vertex);
        WORD(0x38 + 0x78) = ADDRESS(gouraud_close);
#else
        WORD(0x38 + 0x74) = ADDRESS(gouraud_vertex_native);
        WORD(0x38 + 0x78) = ADDRESS(gouraud_close_native);
#endif
        WORD(0x38 + 0x80) = ADDRESS(blit_span);
        WORD(0x38 + 0x84) = ADDRESS(disc);
        WORD(0x38 + 0x88) = ADDRESS(FS98_KEPT(colour_remap_entry, colour_remap));
        WORD(0x38 + 0x6c) = ADDRESS(texture_remap);
        WORD(0x38 + 0x9c) = ADDRESS(hg2d_device_begin);
        WORD(0x38 + 0xa0) = ADDRESS(hg2d_device_end);
        WORD(0x38 + 0xbc) = ADDRESS(hg2d_device_select);
        WORD(0x38 + 0xa4) = ADDRESS(fan_draw);
        WORD(0x38 + 0xa8) = ADDRESS(texture_load);
        WORD(0x38 + 0xac) = ADDRESS(FS98_KEPT(texture_create_entry, texture_create));
        WORD(0x38 + 0xb0) = ADDRESS(HG2D_LEFT(texture_destroy_abi, texture_destroy));
        WORD(0x38 + 0xb4) = ADDRESS(HG2D_LEFT(texture_pixels_abi, texture_pixels));
        WORD(0x38 + 0xb8) = ADDRESS(HG2D_LEFT(texture_update_abi, texture_update));
    }
    return TRUE;
}
