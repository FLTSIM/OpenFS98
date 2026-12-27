/* CObArray and CUIntArray as the CD's mfc42.dll has them (Story 2.3b, docs/modules/mfc42.md); addresses are its own. The two
 * classes have the same code with their own vtable and class record. No index is checked, as in retail; a failed allocation throws
 * from #823 with the array as it was, but for a given grow-by, which is stored first. The destructors' cleanups cover a free() alone
 * and are left out; so is the one of #2225, whose constructor cannot throw. */
#include <stddef.h>
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "mfc_crt.h"
#include "mfc_memory.h"
#include "mfc_object.h"
#include "mfc_private.h"

#define ARRAY(self, field) M32((self) + offsetof(struct fs98mfc_array, field))

static void construct(fs98_addr self, fs98_addr vtable)
{
    M32(self) = vtable;
    ARRAY(self, data) = 0;
    ARRAY(self, grow) = 0;
    ARRAY(self, max) = 0;
    ARRAY(self, count) = 0;
}

fs98_addr fs98mfc_414_obarray(fs98_addr self)    /* 5f45c959 */
{
    construct(self, fs98mfc_cd + FS98MFC_PRIVATE_obarray_vtable);
    return self;
}

fs98_addr fs98mfc_559_uintarray(fs98_addr self)    /* 5f4159fb */
{
    construct(self, fs98mfc_cd + FS98MFC_PRIVATE_uintarray_vtable);
    return self;
}

static void destroy(fs98_addr self, fs98_addr vtable)
{
    M32(self) = vtable;
    fs98mfc_825_delete(ARRAY(self, data));
    M32(self) = fs98mfc_cd + FS98MFC_PRIVATE_object_vtable;
}

void fs98mfc_713_obarray_destroy(fs98_addr self)    /* 5f45c970 */
{
    destroy(self, fs98mfc_cd + FS98MFC_PRIVATE_obarray_vtable);
}

void fs98mfc_812_uintarray_destroy(fs98_addr self)    /* 5f416e64 */
{
    destroy(self, fs98mfc_cd + FS98MFC_PRIVATE_uintarray_vtable);
}

/* 5f45c9a7 and 5f45d18e: a grow-by of -1 keeps the old one, 0 means an eighth of the size held to 4..0x400 */
static void set_size(fs98_addr self, int32_t size, int32_t grow)
{
    fs98_addr data;
    int32_t count, step, max;

    if (grow != -1)
        ARRAY(self, grow) = grow;
    if (!size) {
        fs98mfc_825_delete(ARRAY(self, data));
        ARRAY(self, data) = 0;
        ARRAY(self, max) = 0;
        ARRAY(self, count) = 0;
    } else if (!ARRAY(self, data)) {
        data = fs98mfc_823_new((uint32_t)size << 2);
        ARRAY(self, data) = data;
        memset(fs98_ptr(data), 0, (uint32_t)size << 2);
        ARRAY(self, max) = size;
        ARRAY(self, count) = size;
    } else if (size <= (int32_t)ARRAY(self, max)) {
        count = ARRAY(self, count);
        if (size > count)
            memset(fs98_ptr(ARRAY(self, data) + ((uint32_t)count << 2)), 0, (uint32_t)(size - count) << 2);
        ARRAY(self, count) = size;
    } else {
        step = ARRAY(self, grow);
        if (!step) {
            step = (int32_t)ARRAY(self, count) / 8;
            step = step < 4 ? 4 : step > 0x400 ? 0x400 : step;
        }
        max = (int32_t)((uint32_t)step + ARRAY(self, max));
        if (size >= max)
            max = size;
        data = fs98mfc_823_new((uint32_t)max << 2);
        memcpy(fs98_ptr(data), fs98_ptr(ARRAY(self, data)), ARRAY(self, count) << 2);
        count = ARRAY(self, count);
        memset(fs98_ptr(data + ((uint32_t)count << 2)), 0, (uint32_t)(size - count) << 2);
        fs98mfc_825_delete(ARRAY(self, data));
        ARRAY(self, data) = data;
        ARRAY(self, count) = size;
        ARRAY(self, max) = max;
    }
}

void fs98mfc_6141_obarray_set_size(fs98_addr self, int32_t size, int32_t grow)    /* 5f45c9a7 */
{
    set_size(self, size, grow);
}

void fs98mfc_6144_uintarray_set_size(fs98_addr self, int32_t size, int32_t grow)    /* 5f45d18e */
{
    set_size(self, size, grow);
}

void fs98mfc_5859_obarray_set_at_grow(fs98_addr self, int32_t index, uint32_t element)    /* 5f45cb73 */
{
    if (index >= (int32_t)ARRAY(self, count))
        fs98mfc_6141_obarray_set_size(self, (int32_t)((uint32_t)index + 1), -1);
    M32(ARRAY(self, data) + ((uint32_t)index << 2)) = element;
}

void fs98mfc_5862_uintarray_set_at_grow(fs98_addr self, int32_t index, uint32_t element)    /* 5f45d35a */
{
    if (index >= (int32_t)ARRAY(self, count))
        fs98mfc_6144_uintarray_set_size(self, (int32_t)((uint32_t)index + 1), -1);
    M32(ARRAY(self, data) + ((uint32_t)index << 2)) = element;
}

fs98_addr fs98mfc_2225_create_obarray(void)    /* 5f473e4b */
{
    fs98_addr self = fs98mfc_823_new(sizeof(struct fs98mfc_array));

    if (self)
        fs98mfc_414_obarray(self);
    return self;
}

fs98_addr fs98mfc_73e7d_obarray_base(void)    /* 5f473e7d */
{
    return fs98mfc_cd + FS98MFC_PRIVATE_object_class;
}

fs98_addr fs98mfc_3662_obarray_class(void)    /* 5f473e83 */
{
    return fs98mfc_cd + FS98MFC_PRIVATE_obarray_class;
}

fs98_addr fs98mfc_73efd_uintarray_base(void)    /* 5f473efd */
{
    return fs98mfc_cd + FS98MFC_PRIVATE_object_class;
}

fs98_addr fs98mfc_3735_uintarray_class(void)    /* 5f473f03 */
{
    return fs98mfc_cd + FS98MFC_PRIVATE_uintarray_class;
}

/* The vector deleting destructors. Flag 2: an array of objects behind their number, destroyed from the last (5f414822), the block
 * then freed whatever flag 1 says. Else one object, freed with flag 1. */
static fs98_addr delete_arrays(fs98_addr self, uint32_t flags, void (*one)(fs98_addr))
{
    int32_t n;

    if (flags & 2) {
        for (n = M32(self - 4); --n >= 0;)
            one(self + (uint32_t)n * sizeof(struct fs98mfc_array));
        fs98mfc_825_delete(self - 4);
    } else {
        one(self);
        if (flags & 1)
            fs98mfc_825_delete(self);
    }
    return self;
}

fs98_addr fs98mfc_8e0e7_delete_obarray(fs98_addr self, uint32_t flags)    /* 5f48e0e7 */
{
    return delete_arrays(self, flags, fs98mfc_713_obarray_destroy);
}

fs98_addr fs98mfc_8e4b0_delete_uintarray(fs98_addr self, uint32_t flags)    /* 5f48e4b0 */
{
    return delete_arrays(self, flags, fs98mfc_812_uintarray_destroy);
}
