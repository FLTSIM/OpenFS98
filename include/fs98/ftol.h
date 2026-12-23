#ifndef FS98_FTOL_H
#define FS98_FTOL_H
#include <stdint.h>

/* The number MSVCRT's _ftol (0x78001ebf) gives with exceptions masked: truncated, and the integer
 * indefinite out of range or for NaN. The exception flags are not part of it (AD-20). */
static inline int64_t fs98_ftol(long double value)
{
    if (!(value >= -9223372036854775808.0L && value < 9223372036854775808.0L)) return INT64_MIN;
    return (int64_t)value;
}
#endif
