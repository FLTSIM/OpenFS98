#ifndef MAIN_NATIVE_WITNESS_H
#define MAIN_NATIVE_WITNESS_H

/* Offsets in each callback's MAIN or GLOBAL image, in native table order. */
static inline void seed_native_effect(uint8_t *main_image, uint8_t *global)
{
    *(uint32_t *)(main_image + 0x1e52) = UINT32_MAX;
    *(uint16_t *)(main_image + 0x1eb4) = 0;
    *(uint16_t *)(main_image + 0x2a76) = 0;
    *(uint32_t *)(main_image + 0x1ec6) = 0x13579bdf;
    *(uint32_t *)(main_image + 0x1eca) = 0x2468ace0;
    *(uint16_t *)(global + 0xe86) = 1;
    *(uint16_t *)(global + 0xe88) = 0x4567;
    *(uint32_t *)(global + 0xd4c) = 0x23456789;
    *(uint16_t *)(main_image + 0x2017) = 0x1234;
    *(uint32_t *)(main_image + 0x2019) = 0x10203040;
}

/* G3D +0x1c clears GLOBAL+0xc90 at entry. Set it in bytecode so the
 * cloud callbacks, which clear it again, have an observable effect. */
static inline uint8_t *native_program(unsigned which, uint8_t *global, uint8_t *program)
{
    if (which < 2) {
        *(uint16_t *)(global + 0xcb6) = 1;
        *(uint16_t *)program = 0x17;
        *(uint16_t *)(program + 2) = 1;
        program += 4;
    }
    return program;
}

static inline int native_effect(unsigned which, const uint8_t *main_image, const uint8_t *global)
{
    switch (which) {
    case 0: case 1: return *(const uint16_t *)(global + 0xc90) == 0;
    case 2: return *(const uint16_t *)(main_image + 0x1eb4) == 0x8007;
    case 3: return *(const uint16_t *)(main_image + 0x2a76) == 0x4000;
    case 4: return *(const uint16_t *)(main_image + 0x2a76) == 0x7fff;
    case 6: return *(const uint32_t *)(global + 0xc94) == 0x13579bdf &&
                   *(const uint32_t *)(global + 0xc9c) == 0x2468ace0;
    case 7: return *(const uint16_t *)(global + 0xe88) == 0x1fff;
    case 8: case 12: return *(const uint16_t *)(global + 0xe88) == 0x7fff;
    case 9: return *(const uint32_t *)(global + 0xd4c) == UINT32_MAX;
    case 10: return *(const uint32_t *)(global + 0xd4c) == 0;
    case 11: return *(const uint32_t *)(global + 0xd4c) == 0x10203040;
    case 13: return *(const uint16_t *)(global + 0xe88) == 0x1234;
    default: return 0;
    }
}

#endif
