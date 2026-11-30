#ifndef HG2D_SCALE_H
#define HG2D_SCALE_H

#include "../../include/fs98/divide.h"

typedef struct {
    uint32_t quotient;
    uint32_t shift;
    uint32_t remainder;
} hg2d_scale_result;

/* G3D +0x44, 206e3709-206e3724. The shift uses five bits, but ECX keeps the full count. */
static inline hg2d_scale_result hg2d_scale(uint32_t depth, uint16_t d42, uint32_t divisor)
{
    hg2d_scale_result result;
    uint64_t numerator;

    result.shift = (uint32_t)d42 + 8;
    numerator = ((uint64_t)(int64_t)(int32_t)depth << 1) << (result.shift & 31);
    result.quotient = fs98_idiv32((uint32_t)(numerator >> 32), (uint32_t)numerator,
                                  divisor, &result.remainder);
    return result;
}

#endif
