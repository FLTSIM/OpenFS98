/* MAIN.DLL slice 28: the routines MAIN's own G3D programs call.
 *
 * Retail's command blocks (.data+0x2386..+0x34fa) hold G3D opcode 0x8c, which
 * calls an absolute code address out of the program with G3D's registers.
 * Fifteen routines are named that way, 53 times. The interpreter's popa
 * at 206e25f0 discards callback ecx and edx before it fetches the next opcode.
 *
 *   +0x73d7, +0x73fb   a cloud layer's faces, if +0x741f said it shows
 *   +0x7bc2            the puffs' fade flags at .data+0x1eb4
 *   +0x889c, +0x88e2   the ground's nine tiles, for the first and second layer
 *   +0x8d47, +0x8d5e   two colours into GLOBAL +0xc94 and +0xc9c
 *   +0x8f34..+0x8fb8   GLOBAL +0xe88 and +0xd4c set aside and put back
 *   +0xa04a            a bare ret
 *
 * The hand-rolled stack alignment around each call is left out, as in slice 15.
 *
 * Retail details, reproduced:
 *   - +0x88e2 loads di from .data+0x1aae before reading GLOBAL +0xe76 through
 *     edi, so the read lands at G's upper half, that di, plus 0xe76.
 *   - +0x8d47 writes through the edi it was called with; +0x8d5e loads G first.
 *   - +0x9230 goes on using ecx and edx across G3D +0x40, which leaves them
 *     alone (retail's is `mov eax, ...; ret` between pushes and pops).
 *   - +0x9818 picks its row from .data+0x3474, which +0x9d57 has just set. */

#define native_ebp main_ebp
#define BP  ((uint16_t)native_ebp)
#define SI  ((uint16_t)esi)
#define DI  ((uint16_t)edi)
#define SET_BP(v) SET16(native_ebp, v)
#define SET_SI(v) SET16(esi, v)
#define SET_DI(v) SET16(edi, v)
#define SET_BH(v) SETHI(ebx, v)

/* Retail enters with eax holding the target; AX-only callbacks keep its high half. */
#if defined(FS98_RETAIL_ABI)
#define NATIVE_ADAPTER(name, args, push_args, pop_args)                       \
    static void name##_body args __attribute__((used, noinline));           \
    void name(void);                                                        \
    __asm__(".text\n\t.p2align 4\n"                                         \
            "_" #name ":\n\t"                                               \
            "movl %eax, _main_eax\n\tmovl %ebx, _main_ebx\n\t"               \
            "movl %esi, _main_esi\n\tmovl %edi, _main_edi\n\t"               \
            "movl %ebp, _main_ebp\n\t"                                      \
            push_args "call _" #name "_body\n\t" pop_args                    \
            "movl _main_eax, %eax\n\tmovl _main_ebx, %ebx\n\t"               \
            "movl _main_esi, %esi\n\tmovl _main_edi, %edi\n\t"               \
            "movl _main_ebp, %ebp\n\tret\n");                                \
    static void name##_body args

#define NATIVE(name) NATIVE_ADAPTER(name, (void), "", "")
#define NATIVE_KEEP_FLAGS(name) NATIVE_ADAPTER(name, (void), "pushfl\n\t", "popfl\n\t")
#define NATIVE_DEST(name) NATIVE_ADAPTER(name, (uint8_t *destination),        \
                                          "pushl %edi\n\t", "leal 4(%esp), %esp\n\t")
#else
#define NATIVE(name) static void FS98_STDCALL name(uint8_t *destination __attribute__((unused)))
#define NATIVE_KEEP_FLAGS(name) NATIVE(name)
#define NATIVE_DEST(name) static void FS98_STDCALL name(uint8_t *destination)
#endif

struct face_position {
    uint32_t x, y, z;
};

static void face_put(uint32_t buffer, uint32_t off, struct face_position position)
{
    M32(buffer + off) = position.x;
    M32(buffer + off + 4) = position.y;
    M32(buffer + off + 8) = position.z;
}

static void face_add(uint32_t buffer, uint32_t off, struct face_position offset)
{
    M32(buffer + off) += offset.x;
    M32(buffer + off + 4) += offset.y;
    M32(buffer + off + 8) += offset.z;
}

static struct face_position face_vector(uint32_t address)
{
    return (struct face_position){ M32(address), M32(address + 4), M32(address + 8) };
}

/* A neighbour's texel: the corner pair to move, when it is higher, or the
 * quad's edge flag to clear, when it is not lower.  Nothing at all below the
 * threshold. */
static void face_neighbour(uint32_t buffer, uint8_t dl, uint8_t dh, uint32_t off, uint32_t flag)
{
    uint32_t saved = ebx;

    SET_BL((uint8_t)(BL + dl));
    SET_BH((uint8_t)((ebx >> 8) + dh));
    ebx = (uint16_t)ebx;
    ebx += M32(V(0x20803490));
    SET_AL(M8(ebx));
    if (AL >= M8(V(0x208033b8))) {
        SET_AL((uint8_t)(AL - M8(V(0x208033b8))));
        SET_AH(0);
        if (AX >= 3)
            SET_AX(3);
        if (AX >= DI) {
            M16(flag) = 0;
        } else {
            struct face_position offset;

            native_ebp = M32(V(0x20803402) + (uint32_t)AX * 4);
            offset = face_vector(native_ebp);
            eax = offset.x;
            face_add(buffer, off, offset);
            face_add(buffer, off + 0x10, offset);
        }
    }
    ebx = saved;
}

/* .text+0x9230: the column at (bh, bl), when its texel reaches the threshold:
 * a quad from G3D +0x40, moved by the texel's height and by its neighbours',
 * to G3D +0x1c.  It leaves esi on the quad and di on the height. */
static void face_column(struct face_position position)
{
    uint32_t s_ebp, s_eax, s_ebx, twice, buffer;
    struct face_position offset;
    uint8_t al = M8(V(0x208033b8));

    ebx = (uint16_t)ebx;
    esi = M32(V(0x20803490));
    if (M8(ebx + esi) < al)
        return;
    s_ebp = native_ebp;
    s_eax = eax;
    s_ebx = ebx;
    SET_AL((uint8_t)(M8(ebx + esi) - al));
    SET_AH(0);
    if (AX >= 3)
        SET_AX(3);
    SET_DI(AX);
    twice = (uint32_t)AX * 2;
    native_ebp = twice * 2;
    eax = G;
    if (M16(eax + 0xe86) != 0)
        native_ebp += 0x10;
    SET_AX(BX & 0x101);
    SET_AL((uint8_t)(AL + AL));
    SET_AL(AL | AH);
    eax = AL;
    native_ebp += eax;
    SET_AL(M8(V(0x2080349c) + native_ebp));
    M8(V(0x20803502)) = AL;
    native_ebp = M32(V(0x20803402) + twice * 2);
    M16(V(0x2080344c)) = 1;
    M16(V(0x2080344e)) = 1;
    M16(V(0x20803450)) = 1;
    M16(V(0x20803452)) = 1;
    M16(V(0x20803454)) = 1;
    /* RETAIL BUG (kept): MAIN-19 (docs/retail-bugs.md). +0x9230 goes on using ecx and edx across G3D +0x40. */
    buffer = CALL(G3D, 0x40, f0)();
    esi = buffer;

    face_put(buffer, 0, position);
    face_put(buffer, 0x70, position);
    face_put(buffer, 0x80, position);
    face_put(buffer, 0xc0, position);
    face_put(buffer, 0x640, position);
    face_put(buffer, 0x650, position);
    face_put(buffer, 0x660, position);
    face_put(buffer, 0x670, position);
    face_put(buffer, 0x680, position);
    position.x += M32(V(0x208033ba));
    position.y += M32(V(0x208033be));
    position.z += M32(V(0x208033c2));
    face_put(buffer, 0x10, position);
    face_put(buffer, 0x20, position);
    face_put(buffer, 0x90, position);
    face_put(buffer, 0xd0, position);
    position.x += M32(V(0x208033d2));
    position.y += M32(V(0x208033d6));
    position.z += M32(V(0x208033da));
    face_put(buffer, 0x30, position);
    face_put(buffer, 0x40, position);
    face_put(buffer, 0xa0, position);
    face_put(buffer, 0xe0, position);
    position.x -= M32(V(0x208033ba));
    position.y -= M32(V(0x208033be));
    position.z -= M32(V(0x208033c2));
    face_put(buffer, 0x50, position);
    face_put(buffer, 0x60, position);
    face_put(buffer, 0xb0, position);
    face_put(buffer, 0xf0, position);
    face_put(buffer, 0x690, position);
    face_put(buffer, 0x6a0, position);
    face_put(buffer, 0x6b0, position);
    face_put(buffer, 0x6c0, position);

    offset = face_vector(native_ebp);
    face_add(buffer, 0x80, offset);
    face_add(buffer, 0x90, offset);
    face_add(buffer, 0xa0, offset);
    face_add(buffer, 0xb0, offset);
    face_add(buffer, 0x640, offset);
    face_add(buffer, 0x650, offset);
    face_add(buffer, 0x660, offset);
    face_add(buffer, 0x670, offset);
    face_add(buffer, 0x680, offset);
    face_add(buffer, 0x690, offset);
    face_add(buffer, 0x6a0, offset);
    face_add(buffer, 0x6b0, offset);
    face_add(buffer, 0x6c0, offset);

    eax = M32(V(0x20803458) + ((uint32_t)DI << 2)) - M32(G + 0xce0);
    if ((int32_t)eax >= 0)
        M16(V(0x20803454)) = 0;

    face_neighbour(buffer, 0, 0xff, 0, V(0x2080344e));
    face_neighbour(buffer, 1, 0, 0x20, V(0x20803450));
    face_neighbour(buffer, 0, 1, 0x40, V(0x2080344c));
    face_neighbour(buffer, 0xff, 0, 0x60, V(0x20803452));

    CALL(G3D, 0x1c, f1)(V(0x20803500));
    ebx = s_ebx;
    eax = s_eax;
    native_ebp = s_ebp;
}

/* .text+0x9772: a row of columns along bh, walking the position back first. */
static void face_row_down(struct face_position position)
{
    uint16_t s_bx = BX;

    M16(V(0x20803444)) = 1;
    M16(V(0x20803446)) = 0;
    SET_BP(0x10);
    position.x -= M32(V(0x2080341e));
    position.y -= M32(V(0x20803422));
    position.z -= M32(V(0x20803426));
    SET_BH((uint8_t)((ebx >> 8) - 0x10));
    do {
        face_column(position);
        position.x += M32(V(0x208033d2));
        position.y += M32(V(0x208033d6));
        position.z += M32(V(0x208033da));
        SET_BH((uint8_t)((ebx >> 8) + 1));
        SET_BP(BP - 1);
    } while ((int16_t)BP > 0);
    SET_BX(s_bx);
}

/* .text+0x97c5: and forward, one more. */
static void face_row_up(struct face_position position)
{
    uint16_t s_bx = BX;

    M16(V(0x20803444)) = 0;
    M16(V(0x20803446)) = 1;
    SET_BP(0x10);
    position.x += M32(V(0x2080341e));
    position.y += M32(V(0x20803422));
    position.z += M32(V(0x20803426));
    SET_BH((uint8_t)((ebx >> 8) + 0x10));
    do {
        face_column(position);
        position.x -= M32(V(0x208033d2));
        position.y -= M32(V(0x208033d6));
        position.z -= M32(V(0x208033da));
        SET_BH((uint8_t)((ebx >> 8) - 1));
        SET_BP(BP - 1);
    } while ((int16_t)BP >= 0);
    SET_BX(s_bx);
}

/* One step of +0x9818's edge arithmetic: `x * 0x346c`, doubled, less the
 * original, by 0x3468. */
static uint32_t face_scale(uint32_t value)
{
    int64_t p = (int64_t)(int32_t)value * (int32_t)M32(V(0x2080346c));

    return (uint32_t)((uint64_t)p >> 31);
}

/* .text+0x9818: layer ax's faces, when +0x9d57 finds its map.  The map stays
 * locked over the walk. */
static void faces_draw(void)
{
    uint32_t i, first_z, edge_x;
    uint16_t longitude_low, longitude_mid, longitude_high;
    struct cloud_texel texel;
    struct face_position position;

    edi = G;
    if (M16(edi + 0xdce) != 0)
        return;
    {
        uint16_t which = AX;

        CALL(HG2D, 0x88, f2)(0xa200, V(0x208035de));
        M8(V(0x208033b8)) = M8(V(0x208035df));
        M8(V(0x208033b9)) = M8(V(0x208035df));
        texel = clouds_9d57(which);
        eax = texel.value;
    }
    if (AH == 0)
        return;
    M8(V(0x2080343d)) = texel.u;
    M8(V(0x20803441)) = texel.v;
    M16(V(0x20803436)) = texel.map_index;
    edi = G;
    eax = CALL(HG2D, 0xb4, f1)(M32(edi + 0xc8c));
    M32(V(0x20803490)) = eax;
    if (M16(V(0x20803474)) == 2) {
        M8(V(0x2080343c)) = M8(V(0x20801ec7));
        M8(V(0x20803440)) = M8(V(0x20801ecb));
        SET_AX(M16(edi + 0xe72));
        SET_BX(M16(edi + 0xe74));
        M16(V(0x2080348e)) = BX;
        SET_BX(BX >> 1);
        SET_AX(AX - BX);
        M16(V(0x2080348a)) = AX;
        M32(V(0x208034cc)) = 0x320;
    } else {
        M8(V(0x2080343c)) = M8(V(0x20801ebf));
        M8(V(0x20803440)) = M8(V(0x20801ec3));
        SET_AX(M16(edi + 0xe6a));
        SET_BX(M16(edi + 0xe6c));
        M16(V(0x2080348e)) = BX;
        SET_BX(BX >> 1);
        SET_AX(AX - BX);
        M16(V(0x2080348a)) = AX;
        M32(V(0x208034cc)) = 0x258;
    }

    ebx = M32(V(0x20803470));
    eax = (uint32_t)((int32_t)(int16_t)M16(V(0x20803438)) * (int32_t)M32(V(0x20803498)));
    eax += M32(ebx + 4);
    M32(V(0x2080347a)) = eax;
    M16(V(0x20803480)) = M16(ebx + 0xa);
    M32(V(0x20803482)) = M32(ebx + 0xc);

    edi = G;
    ebx = edi + 0x5b0;
    CALL(UTIL, 0x44, f3)(V(0x20803494), ebx, V(0x208033b0));
    longitude_low = M16(V(0x208033b2));
    longitude_mid = M16(V(0x208033b4));
    longitude_high = M16(V(0x208033b6));
    SET_BX(M16(V(0x2080343a)));
    if ((int16_t)BX < 0) {
        do {
            uint32_t c = (uint32_t)M16(V(0x20803480)) - longitude_low;

            M16(V(0x20803480)) = (uint16_t)c;
            c = (uint32_t)M16(V(0x20803482)) - longitude_mid - ((c >> 16) != 0);
            M16(V(0x20803482)) = (uint16_t)c;
            M16(V(0x20803484)) = (uint16_t)(M16(V(0x20803484)) - longitude_high - ((c >> 16) != 0));
            SET_BX(BX + 1);
        } while (BX != 0);
    } else if (BX != 0) {
        do {
            uint32_t c = (uint32_t)M16(V(0x20803480)) + longitude_low;

            M16(V(0x20803480)) = (uint16_t)c;
            c = (uint32_t)M16(V(0x20803482)) + longitude_mid + (c >> 16);
            M16(V(0x20803482)) = (uint16_t)c;
            M16(V(0x20803484)) = (uint16_t)(M16(V(0x20803484)) + longitude_high + (c >> 16));
            SET_BX(BX - 1);
        } while (BX != 0);
    }

    SET_AX(0);
    SET_AL(M8(V(0x2080343d)));
    M16(V(0x208034f0)) = AX;
    SET_AL(M8(V(0x20803441)));
    M16(V(0x208034f4)) = AX;
    CALL(G3D, 0x1c, f1)(V(0x208034bc));
    edi = G;
    SET_AX(M16(edi + 0xce2));
    M16(V(0x20803456)) = AX;
    esi = CALL(G3D, 0x40, f0)();
    eax = M32(esi);
    ebx = M32(esi + 4);
    first_z = M32(esi + 8);
    edge_x = M32(esi + 0x10) - eax;
    edi = M32(esi + 0x14) - ebx;
    native_ebp = M32(esi + 0x18) - first_z;
    M32(V(0x208033ba)) = edge_x;
    M32(V(0x208033be)) = edi;
    M32(V(0x208033c2)) = native_ebp;
    M32(V(0x20803412)) = edge_x << 4;
    M32(V(0x20803416)) = edi << 4;
    M32(V(0x2080341a)) = native_ebp << 4;
    edge_x = M32(esi + 0x30) - eax;
    edi = M32(esi + 0x34) - ebx;
    native_ebp = M32(esi + 0x38) - first_z;
    M32(V(0x208033d2)) = edge_x;
    M32(V(0x208033d6)) = edi;
    M32(V(0x208033da)) = native_ebp;
    M32(V(0x2080341e)) = edge_x << 4;
    M32(V(0x20803422)) = edi << 4;
    M32(V(0x20803426)) = native_ebp << 4;
    edge_x = M32(esi + 0x20) - eax;
    edi = M32(esi + 0x24) - ebx;
    native_ebp = M32(esi + 0x28) - first_z;
    M32(V(0x208033c6)) = edge_x;
    M32(V(0x208033ca)) = edi;
    M32(V(0x208033ce)) = native_ebp;

    SET_AX(M16(V(0x208034cc)));
    SET_BX(M16(V(0x2080348e)));
    {
        uint32_t p = (uint32_t)AX * BX;

        ebx = p;
    }
    for (i = 0; i < 3; i++) {
        uint32_t at = 4 * i, v, q, scaled;
        int64_t p;

        p = (int64_t)(int32_t)M32(V(0x208033c6) + at) * (int32_t)ebx;
        v = (uint32_t)((uint64_t)p >> 16);
        M32(V(0x208033f6) + at) = v;
        M32(V(0x208033ea) + at) = v;
        M32(V(0x208033de) + at) = v;
        M32(V(0x208033c6) + at) = v;
        scaled = face_scale(v);
        eax = v - scaled;
        M32(V(0x208033c6) + at) = scaled;
        q = idiv32((int64_t)(int32_t)eax, (int32_t)M32(V(0x20803468)));
        M32(V(0x208033ea) + at) -= q;
        M32(V(0x208033de) + at) -= q << 1;
        eax = q << 1;
    }
    M32(V(0x20803464)) = ebx;
    M32(V(0x20803460)) = ebx;
    M32(V(0x2080345c)) = ebx;
    M32(V(0x20803458)) = ebx;
    {
        uint32_t q, scaled;

        scaled = face_scale(ebx);
        eax = M32(V(0x20803458)) - scaled;
        M32(V(0x20803458)) = scaled;
        q = idiv32((int64_t)(int32_t)eax, (int32_t)M32(V(0x20803468)));
        M32(V(0x20803460)) -= q;
        M32(V(0x2080345c)) -= q << 1;
        eax = q << 1;
    }

    edge_x = M32(esi + 0x40);
    edi = M32(esi + 0x44);
    native_ebp = M32(esi + 0x48);
    M32(V(0x2080342a)) = edge_x;
    M32(V(0x2080342e)) = edi;
    M32(V(0x20803432)) = native_ebp;

    M16(V(0x2080344a)) = 0;
    M16(V(0x20803448)) = 1;
    SET_BP(0x10);
    position.x = M32(V(0x2080342a)) - M32(V(0x20803412));
    position.y = M32(V(0x2080342e)) - M32(V(0x20803416));
    position.z = M32(V(0x20803432)) - M32(V(0x2080341a));
    SET_BX(M16(V(0x20803436)));
    SET_BL((uint8_t)(BL - 0x10));
    do {
        uint16_t bp = BP;

        face_row_down(position);
        face_row_up(position);
        position.x += M32(V(0x208033ba));
        position.y += M32(V(0x208033be));
        position.z += M32(V(0x208033c2));
        SET_BL((uint8_t)(BL + 1));
        SET_BP(bp - 1);
    } while ((int16_t)BP > 0);

    M16(V(0x2080344a)) = 1;
    M16(V(0x20803448)) = 0;
    SET_BP(0x10);
    position.x = M32(V(0x2080342a)) + M32(V(0x20803412));
    position.y = M32(V(0x2080342e)) + M32(V(0x20803416));
    position.z = M32(V(0x20803432)) + M32(V(0x2080341a));
    SET_BX(M16(V(0x20803436)));
    SET_BL((uint8_t)(BL + 0x10));
    do {
        uint16_t bp = BP;

        face_row_down(position);
        face_row_up(position);
        position.x -= M32(V(0x208033ba));
        position.y -= M32(V(0x208033be));
        position.z -= M32(V(0x208033c2));
        SET_BL((uint8_t)(BL - 1));
        SET_BP(bp - 1);
    } while ((int16_t)BP >= 0);

    eax = M32(V(0x20803490));
    if (eax != 0) {
        edi = G;
        eax = CALL(HG2D, 0xb8, f2)(M32(edi + 0xc8c), 0);
        M32(V(0x20803490)) = 0;
    }
}

/* .text+0x73d7 */
NATIVE(native_73d7)
{
    if (M16(V(0x20801ff5)) != 0) {
        SET_AX(1);
        faces_draw();
    }
    edi = G;
    M16(edi + 0xc90) = 0;
}

/* .text+0x73fb */
NATIVE(native_73fb)
{
    if (M16(V(0x20801ff7)) != 0) {
        SET_AX(2);
        faces_draw();
    }
    edi = G;
    M16(edi + 0xc90) = 0;
}

/* .text+0x7bc2 */
NATIVE(native_7bc2)
{
    edi = G;
    eax = M32(edi + 0xd4c);
    if (eax < M32(V(0x20801e52))) {
        SET_AX(M16(edi + 0xe7a));
        if (AX >= M16(edi + 0x574)) {
            SET_AX(AX - M16(edi + 0xe80));
            if (AX <= M16(edi + 0x574)) {
                M16(V(0x20801eb4)) |= 0x8007;
                return;
            }
        }
    }
    eax = M32(edi + 0xd4c);
    if (eax < M32(V(0x20801e4e))) {
        M16(V(0x20801eb4)) &= 0xfff9;
        M16(V(0x20801eb4)) |= 4;
        return;
    }
    eax = M32(edi + 0xd4c);
    if (eax < M32(V(0x20801e4a))) {
        M16(V(0x20801eb4)) &= 0xfff9;
        M16(V(0x20801eb4)) |= 2;
    }
}

/* .text+0x8c75: one tile to G3D +0x1c. */
static void tile_draw(uint16_t x_high, uint16_t y_high)
{
    M16(V(0x2080206c)) = AX;
    M16(V(0x2080206e)) = x_high;
    M16(V(0x20802074)) = BX;
    M16(V(0x20802076)) = y_high;
    M16(V(0x2080207c)) = SI;
    M16(V(0x2080207e)) = DI;
    edi = G;
    SET_AX(M16(edi + 0xb50));
    M16(V(0x20802a9e)) = AX;
    M32(V(0x20801a72)) = V(0x20802a8e);
    eax = CALL(G3D, 0x1c, f1)(M32(V(0x20801a72)));
}

/* .text+0x8935: the nine tiles round the point, or, from an angle of 0xe001
 * up, one block. */
static void tiles_draw(uint16_t x_high, uint16_t y_high)
{
    static const struct { int8_t x, y; } at[9] = {
        { 0, 0 }, { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 },
        { 1, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 },
    };
    uint32_t i;

    M16(V(0x2080205c)) = DI;
    edi = G;
    if (M16(edi + 0xdce) != 0)
        return;
    y_high = (uint16_t)(y_high + 0x80);
    M16(V(0x20802052)) = AX;
    M16(V(0x20802054)) = x_high;
    M16(V(0x20802056)) = BX;
    M16(V(0x20802058)) = y_high;
    M16(V(0x2080205a)) = SI;
    if (BP >= 0xe001) {
        M16(V(0x2080206c)) = AX;
        M16(V(0x2080206e)) = x_high;
        M16(V(0x20802074)) = BX;
        M16(V(0x20802076)) = y_high;
        M16(V(0x2080207c)) = SI;
        SET_DI(M16(V(0x2080205c)));
        M16(V(0x2080207e)) = DI;
        M32(V(0x20801a72)) = V(0x20802a3c);
        eax = CALL(G3D, 0x1c, f1)(M32(V(0x20801a72)));
        return;
    }
    SET_BP(BP >> 1);
    M16(V(0x2080205e)) = BP;
    M32(V(0x2080203d)) = 0x1000000;
    M16(V(0x2080203b)) = 0;
    CALL(UTIL, 0x48, f3)(V(0x20802039), edi + 0x560, V(0x20802041));
    M16(V(0x20802060)) = M16(V(0x20802045));
    M16(V(0x20802062)) = M16(V(0x20802047));
    {
        uint32_t half = M32(V(0x20802060)) >> 1;
        uint32_t c = (uint32_t)M16(V(0x20802052)) + (uint16_t)half;

        M16(V(0x20802052)) = (uint16_t)c;
        M16(V(0x20802054)) = (uint16_t)(M16(V(0x20802054)) + (half >> 16) + (c >> 16));
    }
    for (i = 0; i < 9; i++) {
        uint32_t x = (uint32_t)M16(V(0x20802054)) << 16 | M16(V(0x20802052));
        uint32_t y = (uint32_t)M16(V(0x20802058)) << 16 | M16(V(0x20802056));
        uint32_t dx = (uint32_t)M16(V(0x20802062)) << 16 | M16(V(0x20802060));
        uint32_t dy = (uint32_t)M16(V(0x20802066)) << 16 | M16(V(0x20802064));

        x += at[i].x * dx;
        y += at[i].y * dy;
        SET_AX(x);
        SET_BX(y);
        SET_SI(M16(V(0x2080205a)));
        SET_DI(M16(V(0x2080205c)));
        tile_draw(x >> 16, y >> 16);
    }
}

/* .text+0x889c */
NATIVE(native_889c)
{
    uint16_t x_high, y_high;

    edi = G;
    SET_AX(M16(edi + 0xb3c));
    x_high = M16(edi + 0xb3e);
    SET_BX(M16(edi + 0xb44));
    y_high = M16(edi + 0xb46);
    SET_BP(M16(edi + 0xe6e));
    SET_SI(M16(V(0x20801a94)));
    SET_DI(M16(V(0x20801a96)));
    M16(V(0x20802a76)) = 0x4000;
    tiles_draw(x_high, y_high);
}

/* .text+0x88e2 */
/* RETAIL BUG (kept): MAIN-19 (docs/retail-bugs.md). +0x88e2 loads di before reading GLOBAL +0xe76 through edi, so the read lands at G's upper half, that di, plus 0xe76. */
NATIVE(native_88e2)
{
    uint32_t c;
    uint16_t x_high, y_high;

    edi = G;
    SET_AX(M16(edi + 0xb3c));
    x_high = M16(edi + 0xb3e);
    SET_BX(M16(edi + 0xb44));
    y_high = M16(edi + 0xb46);
    SET_SI(M16(V(0x20801aac)));
    SET_DI(M16(V(0x20801aae)));
    SET_BP(M16(edi + 0xe76));
    y_high = (uint16_t)(y_high + 0xc0);
    c = (uint32_t)AX + 0x8000;
    SET_AX(c);
    x_high = (uint16_t)(x_high + (c >> 16));
    M16(V(0x20802a76)) = 0x7fff;
    tiles_draw(x_high, y_high);
}

/* .text+0x8d47: through the caller's edi. */
/* RETAIL BUG (kept): MAIN-19 (docs/retail-bugs.md). +0x8d47 writes through the edi it was called with. */
NATIVE_DEST(native_8d47)
{
    uint32_t dest = ADDR(destination);

    eax = M32(V(0x20801ebe));
    M32(dest + 0xc94) = eax;
    eax = M32(V(0x20801ec2));
    M32(dest + 0xc9c) = eax;
}

/* .text+0x8d5e */
NATIVE(native_8d5e)
{
    edi = G;
    eax = M32(V(0x20801ec6));
    M32(edi + 0xc94) = eax;
    eax = M32(V(0x20801eca));
    M32(edi + 0xc9c) = eax;
}

/* .text+0x8f34 */
NATIVE_KEEP_FLAGS(native_8f34)
{
    edi = G;
    SET_AX(M16(edi + 0xe88));
    M16(V(0x20802017)) = AX;
    M16(edi + 0xe88) = 0x1fff;
}

/* .text+0x8f51 */
NATIVE_KEEP_FLAGS(native_8f51)
{
    edi = G;
    SET_AX(M16(edi + 0xe88));
    M16(V(0x20802017)) = AX;
    M16(edi + 0xe88) = 0x7fff;
}

/* .text+0x8f73: GLOBAL +0xd4c for eax; the old value into .data+0x2019. */
static void timer_swap(void)
{
    uint32_t old;

    edi = G;
    old = M32(edi + 0xd4c);
    M32(edi + 0xd4c) = eax;
    eax = old;
    M32(V(0x20802019)) = eax;
}

/* .text+0x8f6e */
NATIVE(native_8f6e)
{
    eax = 0xffffffffu;
    timer_swap();
}

/* .text+0x8f85 */
NATIVE(native_8f85)
{
    eax = 0;
    timer_swap();
}

/* .text+0x8f89 */
NATIVE(native_8f89)
{
    eax = M32(V(0x20802019));
    timer_swap();
}

/* .text+0x8f90 */
NATIVE(native_8f90)
{
    edi = G;
    SET_AX(M16(edi + 0xe88));
    M16(V(0x20802017)) = AX;
    if (M16(edi + 0xe86) != 0)
        M16(edi + 0xe88) = 0x7fff;
}

/* .text+0x8fb8 */
NATIVE_KEEP_FLAGS(native_8fb8)
{
    edi = G;
    SET_AX(M16(V(0x20802017)));
    M16(edi + 0xe88) = AX;
}

/* .text+0xa04a */
NATIVE(native_a04a)
{
}

/* The blocks' pointers, by the .data offset of each (retail's values are in
 * retail_callbacks). */
#if defined(FS98_RETAIL_ABI)
#define NATIVE_CELL(at, name) { at, name, NULL }
#else
#define NATIVE_CELL(at, name) { at, name }
#endif
static const struct {
    uint32_t at;
#if defined(FS98_RETAIL_ABI)
    void (*plain)(void);
    void (*destination)(uint8_t *);
#else
    fs98_g3d_native_callback callback;
#endif
} native_pointers[] = {
    NATIVE_CELL(0x2386, native_73d7),
    NATIVE_CELL(0x23aa, native_73d7),
    NATIVE_CELL(0x2466, native_73d7),
    NATIVE_CELL(0x2716, native_73d7),
    NATIVE_CELL(0x23ce, native_73fb),
    NATIVE_CELL(0x23f2, native_73fb),
    NATIVE_CELL(0x2822, native_73fb),
    NATIVE_CELL(0x290a, native_73fb),
    NATIVE_CELL(0x313a, native_7bc2),
    NATIVE_CELL(0x3160, native_7bc2),
    NATIVE_CELL(0x3186, native_7bc2),
    NATIVE_CELL(0x31ac, native_7bc2),
    NATIVE_CELL(0x31d2, native_7bc2),
    NATIVE_CELL(0x31f8, native_7bc2),
    NATIVE_CELL(0x321e, native_7bc2),
    NATIVE_CELL(0x3244, native_7bc2),
    NATIVE_CELL(0x326a, native_7bc2),
    NATIVE_CELL(0x3290, native_7bc2),
    NATIVE_CELL(0x32b6, native_7bc2),
    NATIVE_CELL(0x32dc, native_7bc2),
    NATIVE_CELL(0x3302, native_7bc2),
    NATIVE_CELL(0x3328, native_7bc2),
    NATIVE_CELL(0x334e, native_7bc2),
    NATIVE_CELL(0x3374, native_7bc2),
    NATIVE_CELL(0x262c, native_889c),
    NATIVE_CELL(0x282e, native_88e2),
    NATIVE_CELL(0x2916, native_88e2),
    NATIVE_CELL(0x243c, native_8d47),
    NATIVE_CELL(0x2674, native_8d47),
    NATIVE_CELL(0x26e4, native_8d47),
    NATIVE_CELL(0x278e, native_8d47),
    NATIVE_CELL(0x27f4, native_8d5e),
    NATIVE_CELL(0x2876, native_8d5e),
    NATIVE_CELL(0x28e8, native_8d5e),
    NATIVE_CELL(0x295e, native_8d5e),
    NATIVE_CELL(0x2692, native_8f34),
    NATIVE_CELL(0x2702, native_8f34),
    NATIVE_CELL(0x2894, native_8f34),
    NATIVE_CELL(0x297c, native_8f34),
    NATIVE_CELL(0x2812, native_8f51),
    NATIVE_CELL(0x24a8, native_8f6e),
    NATIVE_CELL(0x2990, native_8f85),
    NATIVE_CELL(0x24ce, native_8f89),
    NATIVE_CELL(0x29ca, native_8f89),
    NATIVE_CELL(0x29ea, native_8f89),
    NATIVE_CELL(0x307c, native_8f90),
    NATIVE_CELL(0x269c, native_8fb8),
    NATIVE_CELL(0x270c, native_8fb8),
    NATIVE_CELL(0x281c, native_8fb8),
    NATIVE_CELL(0x289e, native_8fb8),
    NATIVE_CELL(0x2986, native_8fb8),
    NATIVE_CELL(0x3088, native_8fb8),
    NATIVE_CELL(0x34fa, native_a04a),
};

#undef NATIVE_CELL
#undef BP
#undef SI
#undef DI
