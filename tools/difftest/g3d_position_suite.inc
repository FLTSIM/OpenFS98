/* Companion lane (-DG3D_POSITION_LANE, story 1.9g2n): G3D's geographic position routines and the two opcodes that read
 * the eye-in-object basis, called directly on the CD (int3 traps at its instruction addresses) and on an observed
 * rebuilt build (_g3dpos notes at the counterparts).  One execution runs one side at one placement
 * (`position:retail:0`, `position:ours:1`, ...); every record is a keyed line of raw fields, and a frozen inventory and
 * the keyed comparison (p19g2n/helpers/position_compare.py) decide.  Nothing here knows an expected value.
 * The default g3ddiff never includes this file. */

enum position_kind {
    POS_REL, POS_UNPACK, POS_DIST, POS_EYE, POS_TURN, POS_TURN_TWICE, POS_BOX, POS_TBOX, POS_BUILD, POS_QUEUE, POS_TILE,
    POS_REL_TURN,  /* relative, then the turned basis: the cache relative clears is the one the basis reads */
    POS_OBJECT, POS_SCALE, POS_SPHERE, POS_EYE_OFFSETS, POS_CHECK,
    POS_TILE_GRID, POS_TILE_OP,  /* the tile callers of eye_from_offsets: eb106 (reads CX) and ea9d0 (discards it) */
    POS_AGAIN                    /* op_object_again (0x83): the tests and eye again at the scale dword at +8 */
};

struct position_vector {
    char name[40];
    uint8_t kind;
    uint16_t cw;                     /* control word the lane sets for the call */
    uint64_t eye[3], other[3];       /* lat, lon, alt: the eye (G+5b0) and the record, reference or offsets */
    uint64_t ref[3];                 /* reference G+560 (eye kinds) */
    uint16_t flags, depth, heading, unpack;   /* 917e (bit 0), 9180 (bit 1); 9196; 9198; fd8be */
    uint32_t basis[5];               /* preset 9182, 9186, 918a, 918e, 9192 */
    uint16_t words[12];              /* program words, or queue words (range, radius) */
    uint32_t repeat;                 /* calls (unpack), or the between-calls change (turn twice) */
    double k;                        /* a synthetic fd8c0 (0: the CD's own) */
};

/* the range-boundary vectors' geometry and measured distance word (see their comment) */
#define CHECK_LAT 0x000001230000ull
#define CHECK_LON 0ull
#define CHECK_ALT 0ull
#define CHECK_D4D 0x0123u   /* G+d4d for CHECK_LAT: CHECK_LAT >> 16 */

#define POS_ME(x) ((x) & 0xffffffffffffull)
#define POSITION_MAX_VECTORS 160   /* g2n's 97 plus the g2o object/placement vectors; position_add() refuses to overflow */
static struct position_vector position_vectors[POSITION_MAX_VECTORS];
static unsigned position_count;

static struct position_vector *position_add(const char *name, uint8_t kind)
{
    struct position_vector *v;

    if (position_count >= POSITION_MAX_VECTORS) {
        printf("G3D position: vector table full at %s (%u vectors)\n", name, position_count);
        fflush(stdout);
        exit(3);
    }
    v = &position_vectors[position_count++];

    memset(v, 0, sizeof *v);
    snprintf(v->name, sizeof v->name, "%s", name);
    v->kind = kind;
    v->cw = 0x037f;
    v->repeat = 1;
    return v;
}

static void position_build_vectors(void)
{
    static const struct { const char *name; uint64_t eye, rec; uint8_t axis; } rel[] = {
        {"rel-lon-borrow-cx", 0x000012340000ull, 0x000000000001ull, 1},
        {"rel-lon-borrow-dx", 0x000100000000ull, 0x000000000001ull, 1},
        {"rel-lon-sign", 0x000000001000ull, 0x000000002000ull, 1},
        {"rel-lon-max", 0x7fffffffffffull, 0x800000000000ull, 1},
        {"rel-lon-wrap", 0x000000000000ull, 0x800000000000ull, 1},
        {"rel-alt-borrow", 0x000100000000ull, 0x000000000001ull, 2},
        {"rel-alt-word", 0x123400000000ull, 0x000000010000ull, 2},
        {"rel-lat-borrow", 0x000100000000ull, 0x000000000001ull, 0},
        {"rel-lat-sign", 0x000000000000ull, 0x000000000001ull, 0},
    };
    static const uint16_t cws[3] = { 0x007f, 0x027f, 0x037f };
    struct position_vector *v;

    position_count = 0;
    for (unsigned i = 0; i < sizeof rel / sizeof *rel; i++) {
        v = position_add(rel[i].name, POS_REL);
        v->eye[0] = 0x00002d000000ull, v->eye[1] = 0x000001000000ull, v->eye[2] = 0x000000123456ull;
        v->other[0] = v->eye[0] - 0x1234, v->other[1] = v->eye[1] + 0x5678, v->other[2] = v->eye[2] - 0x99;
        v->eye[rel[i].axis] = rel[i].eye;
        v->other[rel[i].axis] = rel[i].rec;
        v->flags = 3;                                  /* both cache flags set: relative clears them */
        v->basis[0] = 0x11112222, v->basis[3] = 0x33334444;
    }
    for (unsigned i = 0; i < 2; i++) {
        v = position_add(i ? "rel-then-turned-heading" : "rel-then-turned", POS_REL_TURN);
        v->eye[0] = 0x00002d001234ull, v->eye[1] = 0x000001003000ull, v->eye[2] = 0x000000123456ull;
        v->ref[0] = 0x00002cff0000ull, v->ref[1] = 0x000000ff0000ull, v->ref[2] = 0x000000100000ull;
        v->other[0] = 0x00002d000000ull, v->other[1] = 0x000001001000ull, v->other[2] = 0x000000123000ull;
        v->flags = 3, v->depth = (uint16_t)i, v->heading = 0x1234;
        v->basis[0] = 0x01020304, v->basis[1] = 0x05060708, v->basis[2] = 0x090a0b0c, v->basis[3] = 0x0d0e0f10,
        v->basis[4] = 0x11121314;
    }
    v = position_add("rel-mixed", POS_REL);
    v->eye[0] = 0x0000a0b0c0d0ull, v->eye[1] = 0xfffff0e0d0c0ull, v->eye[2] = 0x000000400000ull;
    v->other[0] = 0x0000a0b0bfd0ull, v->other[1] = 0xfffff0e1d0c0ull, v->other[2] = 0x0000003ff000ull;
    for (unsigned bits = 0; bits < 3; bits++) {
        static const char *const names[3] = { "unpack-bit0", "unpack-bit1", "unpack-alternating" };
        static const uint16_t unpack[3] = { 0x0000, 0x0001, 0x5555 };

        v = position_add(names[bits], POS_UNPACK);
        v->eye[0] = 0x00002d000000ull, v->eye[1] = 0x000001000000ull, v->eye[2] = 0x000000123456ull;
        v->other[0] = 0x00002cff0000ull, v->other[1] = 0x000001010101ull, v->other[2] = 0x000000100000ull;
        v->unpack = unpack[bits];
        v->repeat = bits == 2 ? 3 : 1;
    }
    for (unsigned c = 0; c < 3; c++) {
        static const char *const fmt[4] = { "dist-zero-%04x", "dist-tie-synthetic-%04x", "dist-wrap-%04x",
                                            "dist-real-%04x" };
        char name[40];

        for (unsigned f = 0; f < 4; f++) {
            snprintf(name, sizeof name, fmt[f], cws[c]);
            v = position_add(name, POS_DIST);
            v->cw = cws[c];
            if (f == 1) {
                v->other[1] = 7, v->k = 1.0 / 131072.0;    /* 7 << 16 times 2^-17: 3.5, a tie */
            } else if (f == 2) {
                v->other[1] = 0x7fffffffffffull, v->other[2] = 0x7fff00000000ull;   /* d above 2^32 */
            } else if (f == 3) {
                v->other[0] = POS_ME(-0x123456789aull), v->other[1] = 0x0000fedcba98ull, v->other[2] = 0x000012345671ull;
            }
        }
    }
    v = position_add("dist-indefinite-synthetic", POS_DIST);
    v->other[1] = 0x7fffffffffffull, v->k = 1e300;
    for (unsigned f = 0; f < 3; f++) {
        static const char *const names[3] = { "eye-fresh", "eye-cached", "eye-negative" };

        v = position_add(names[f], POS_EYE);
        v->eye[0] = 0x00002d001234ull, v->eye[1] = 0x000001003000ull, v->eye[2] = 0x000000123456ull;
        v->ref[0] = 0x00002cff0000ull, v->ref[1] = 0x000000ff0000ull, v->ref[2] = 0x000000100000ull;
        v->other[0] = 0x000000001111ull, v->other[1] = 0x000000002222ull, v->other[2] = 0x000000003333ull;
        v->flags = f == 1;
        v->basis[0] = 0x01020304, v->basis[1] = 0x05060708, v->basis[2] = 0x090a0b0c, v->basis[3] = 0x0d0e0f10,
        v->basis[4] = 0x11121314;
        if (f == 2)
            v->ref[0] = 0x00002e000000ull, v->ref[1] = 0x000002000000ull, v->ref[2] = 0x000000200000ull;
    }
    for (unsigned h = 0; h < 2; h++)
        for (unsigned d = 0; d < 3; d++)
            for (unsigned t = 0; t < 2; t++)
                for (unsigned e = 0; e < 2; e++) {
                    char name[40];

                    snprintf(name, sizeof name, "turn-e%u-t%u-d%u-h%u", e, t, d, h);
                    v = position_add(name, POS_TURN);
                    v->eye[0] = 0x00002d001234ull, v->eye[1] = 0x000001003000ull, v->eye[2] = 0x000000123456ull;
                    v->ref[0] = 0x00002cff0000ull, v->ref[1] = 0x000000ff0000ull, v->ref[2] = 0x000000100000ull;
                    v->other[1] = 0x000000002222ull;
                    v->flags = (uint16_t)(e | t << 1);
                    v->depth = (uint16_t)d;
                    v->heading = h ? 0x2345 : 0;
                    v->basis[0] = 0x01020304, v->basis[1] = 0x05060708, v->basis[2] = 0x090a0b0c;
                    v->basis[3] = 0x0d0e0f10, v->basis[4] = 0x11121314;
                }
    for (unsigned h = 0; h < 2; h++) {   /* times_heading at 0x8000 by 0x7fffffff and 0x80000000 */
        v = position_add(h ? "turn-heading-8000-min" : "turn-heading-8000-max", POS_TURN);
        v->flags = 1;                    /* the unturned basis cached, 9180 clear */
        v->depth = 1;
        v->heading = 0x8000;
        v->basis[1] = h ? 0x80000000u : 0x7fffffffu;
        v->basis[4] = h ? 0x7fffffffu : 0x80000000u;
    }
    v = position_add("turn-stale-eye", POS_TURN_TWICE);
    v->eye[0] = 0x00002d001234ull, v->eye[1] = 0x000001003000ull, v->eye[2] = 0x000000123456ull;
    v->ref[1] = 0x000000ff0000ull;
    v->depth = 1, v->heading = 0x1000, v->repeat = 2;   /* GLOBAL eye moved between calls, 917e kept */
    v = position_add("turn-recleared", POS_TURN_TWICE);
    v->eye[0] = 0x00002d001234ull, v->eye[1] = 0x000001003000ull, v->eye[2] = 0x000000123456ull;
    v->ref[1] = 0x000000ff0000ull;
    v->depth = 2, v->heading = 0x7000, v->repeat = 1;   /* 9180 cleared between calls */
    {
        /* 0x73: x 9184, y 918c, z 9190 against signed (low, high) pairs */
        static const struct { const char *name; int16_t x, y, z; } box[] = {
            {"box-low-edges", -5, 10, -300}, {"box-high-edges", 5, 20, 300}, {"box-x-below", -6, 15, 0},
            {"box-x-above", 6, 15, 0}, {"box-y-below", 0, 9, 0}, {"box-y-above", 0, 21, 0},
            {"box-z-below", 0, 15, -301}, {"box-z-above", 0, 15, 301},
        };

        for (unsigned i = 0; i < sizeof box / sizeof *box; i++) {
            v = position_add(box[i].name, POS_BOX);
            v->flags = 3, v->depth = 1;
            v->basis[0] = (uint32_t)(uint16_t)box[i].x << 16 | 0x8000;
            v->basis[2] = (uint32_t)(uint16_t)box[i].y << 16 | 0x4000;
            v->basis[3] = (uint32_t)(uint16_t)box[i].z << 16 | 0x0001;
            v->words[0] = 0x73, v->words[1] = 0x0040;
            v->words[2] = (uint16_t)-5, v->words[3] = 5, v->words[4] = 10, v->words[5] = 20;
            v->words[6] = (uint16_t)-300, v->words[7] = 300;
        }
    }
    {
        /* 0x1b: eye 9188/918c/9194 less the centre (+4..), turned by the negated angles (+0x10..), against the
         * extents (+0xa..) */
        static const struct { const char *name; uint32_t x, y, z; uint16_t centre[3], extent[3], angle[3]; } tbox[] = {
            {"tbox-inside", 0x00100000, 0x00200000, 0x00300000, {0x10, 0x20, 0x30}, {8, 8, 8}, {0, 0, 0}},
            {"tbox-angle-8000", 0x00140000, 0x00200000, 0x00300000, {0x10, 0x20, 0x30}, {16, 16, 16}, {0x8000, 0, 0}},
            /* x turns to 3.fff0: rounded 4 meets the half extent of 8 (outside), truncated 3 would not */
            {"tbox-round-edge", 0x00140000, 0x00200000, 0x00300000, {0x10, 0x20, 0x30}, {8, 16, 16}, {0x8000, 0, 0}},
            {"tbox-extent-fffe", 0x7fff0000, 0x00200000, 0x00300000, {0x10, 0x20, 0x30}, {0xfffe, 0xfffe, 0xfffe},
             {0x1234, 0x2345, 0x3456}},
            {"tbox-round-negative", 0xfffc8000, 0x00200000, 0x00300000, {0, 0x20, 0x30}, {9, 4, 4}, {0, 0x4000, 0}},
            {"tbox-round-carry", 0x0003c000, 0x0020c000, 0x00308000, {0, 0x20, 0x30}, {8, 2, 2}, {0x0100, 0, 0x0100}},
            {"tbox-outside", 0x00500000, 0x00200000, 0x00300000, {0x10, 0x20, 0x30}, {8, 8, 8}, {0, 0x2000, 0}},
        };

        /* rounding and half-extent edges: x 4 or 5 whole units off the centre, turned by small angles, against an
         * extent of 8 (inside while the rounded x is below 4) */
        for (unsigned i = 0; i < 8; i++) {
            char name[40];

            snprintf(name, sizeof name, "tbox-edge-%u", i);
            v = position_add(name, POS_TBOX);
            v->flags = 1;
            v->basis[1] = (i < 6 ? 0x00140000u : 0x00150000u) + 0x8000u * (i & 1);
            v->basis[2] = 0x00210000, v->basis[4] = 0x002f0000;
            v->words[0] = 0x1b, v->words[1] = 0x0060;
            v->words[2] = 0x10, v->words[3] = 0x20, v->words[4] = 0x30;
            v->words[5] = 8, v->words[6] = 0x40, v->words[7] = 0x40;
            v->words[8] = (uint16_t)(0x0600 + 0x0200 * i), v->words[9] = 0x0300, v->words[10] = (uint16_t)(0x0100 * i);
        }
        for (unsigned i = 0; i < sizeof tbox / sizeof *tbox; i++) {
            v = position_add(tbox[i].name, POS_TBOX);
            v->flags = 1;
            v->basis[1] = tbox[i].x, v->basis[2] = tbox[i].y, v->basis[4] = tbox[i].z;
            v->words[0] = 0x1b, v->words[1] = 0x0060;
            for (unsigned j = 0; j < 3; j++) {
                v->words[2 + j] = tbox[i].centre[j];
                v->words[5 + j] = tbox[i].extent[j];
                v->words[8 + j] = tbox[i].angle[j];
            }
        }
    }
    for (unsigned i = 0; i < 8; i++) {
        static const char *const names[8] = { "build-already-turned", "build-turned-fresh-eye", "build-depth0",
                                              "build-depth0-cached", "build-heading0", "build-heading0-cached",
                                              "build-turned", "build-turned-cached" };
        static const uint16_t flags[8] = { 3, 2, 0, 1, 0, 1, 0, 1 };
        static const uint16_t depth[8] = { 1, 1, 0, 0, 1, 1, 2, 1 };
        static const uint16_t heading[8] = { 0x1000, 0x1000, 0x1000, 0x1000, 0, 0, 0x3000, 0x0800 };

        v = position_add(names[i], POS_BUILD);
        v->eye[0] = 0x00002d001234ull, v->eye[1] = 0x000001003000ull, v->eye[2] = 0x000000123456ull;
        v->ref[1] = 0x000000ff0000ull;
        v->flags = flags[i], v->depth = depth[i], v->heading = heading[i];
        v->basis[0] = 0x01020304, v->basis[1] = 0x05060708, v->basis[2] = 0x090a0b0c, v->basis[3] = 0x0d0e0f10,
        v->basis[4] = 0x11121314;
        v->words[0] = 0x49, v->words[1] = (uint16_t)(i & 1 ? 0x8001 : 0x0012), v->words[2] = 0x0102;
        for (unsigned j = 3; j < 9; j++)
            v->words[j] = (uint16_t)(0x0101 * j);
    }
    {
        /* +0x38 with a 0x3c model: (range word, radius word, record) for each refusal exit and the queued one */
        static const struct { const char *name; uint16_t range, radius; uint64_t lon; } queue[] = {
            {"queue-far", 1, 0, 0x7f0000000000ull},
            {"queue-range", 1, 0, 0x000040000000ull},
            {"queue-sphere-ranged", 0x7fff, 0x0001, 0x000000100000ull},
            {"queue-sphere-unranged", 0, 0x0001, 0x000000100000ull},
            {"queue-queued", 0, 0, 0x000000100000ull},
        };

        for (unsigned i = 0; i < sizeof queue / sizeof *queue; i++) {
            v = position_add(queue[i].name, POS_QUEUE);
            v->eye[0] = 0x00002d000000ull, v->eye[1] = 0x000001000000ull, v->eye[2] = 0x000000123456ull;
            /* latitude and altitude one above the eye: relative's EDX (their top words) is ffff:ffff */
            v->other[0] = 0x00002d000001ull, v->other[1] = 0x000001000000ull + queue[i].lon;
            v->other[2] = 0x000000123457ull;
            v->words[0] = queue[i].range, v->words[1] = queue[i].radius;
        }
    }
    for (unsigned i = 0; i < 2; i++) {
        v = position_add(i ? "tile-eye-cached" : "tile-eye-fresh", POS_TILE);
        v->eye[0] = 0x00002d001234ull, v->eye[1] = 0x000001003000ull, v->eye[2] = 0x000000123456ull;
        v->ref[1] = 0x000000ff0000ull;
        v->flags = (uint16_t)i, v->depth = 1, v->heading = 0x2000;
    }
    {
        /* POS_OBJECT: the queue entry's three 48-bit offsets and its distance, at several offsets into the queue */
        static const struct { const char *name; uint64_t lon, alt, lat; uint32_t dist; uint16_t off; } obj[] = {
            {"object-from-zero", 0x000012340000ull, 0x000056780000ull, 0x00009abc0000ull, 0x12345678, 0},
            {"object-from-borrow", 0x000000000001ull, 0x000100000000ull, 0x800000000000ull, 0x7fffffff, 0x2c},
            {"object-from-sign", 0x000000001000ull, 0xfffff0000000ull, 0x000000002000ull, 0, 0x58},
        };

        for (unsigned i = 0; i < sizeof obj / sizeof *obj; i++) {
            v = position_add(obj[i].name, POS_OBJECT);
            v->other[1] = obj[i].lon, v->other[2] = obj[i].alt, v->other[0] = obj[i].lat;
            v->basis[0] = obj[i].dist;
            v->words[0] = obj[i].off;
        }
    }
    {
        /* POS_SPHERE: every outcome 0/1/2 including the b >= +-r edges.  The view rows are the diagonal
         * (0x4000,0,0 / 0,0x4000,0 / 0,0,0x4000), so x = -ox/2, y = -oy/2, z = -oz/2; r = 0x100*0xb504f334>>32 = 0xb5. */
        static const struct { const char *name; int32_t ox, oy, oz; uint16_t radius; } sph[] = {
            {"sphere-out-z", 0, 0, 0x200, 0x100},       /* z = -0x100 behind */
            {"sphere-out-x", -0x400, 0, 0, 0x100},      /* x = 0x200 far */
            {"sphere-part-x", -0x160, 0, 0, 0x100},     /* x = 0xb0 in [-r, r) */
            {"sphere-part-x-neg", 0x160, 0, 0, 0x100},  /* x = -0xb0 */
            {"sphere-whole", 0, 0, -0x400, 0x100},      /* z = 0x200, x = y = 0 */
            {"sphere-edge-r", -0x16a, 0, 0, 0x100},     /* x = r exactly -> out */
            {"sphere-edge-neg-r", 0x16a, 0, 0, 0x100},  /* x = -r exactly -> part */
        };

        for (unsigned i = 0; i < sizeof sph / sizeof *sph; i++) {
            v = position_add(sph[i].name, POS_SPHERE);
            v->other[1] = (uint64_t)(int64_t)sph[i].ox << 16;
            v->other[2] = (uint64_t)(int64_t)sph[i].oy << 16;
            v->other[0] = (uint64_t)(int64_t)sph[i].oz << 16;
            v->words[0] = sph[i].radius;
            v->words[1] = 0x4000, v->words[2] = 0, v->words[3] = 0;    /* x row */
            v->words[4] = 0, v->words[5] = 0x4000, v->words[6] = 0;    /* y row */
            v->words[7] = 0, v->words[8] = 0, v->words[9] = 0x4000;    /* z row */
        }
    }
    {
        /* POS_EYE_OFFSETS: 48-bit borrow into CX/DX and sign change, at the scale G+320 */
        static const struct { const char *name; uint64_t lon, alt, lat; uint32_t scale; } eo[] = {
            {"eyeoffs-plain", 0x000012340000ull, 0x000056780000ull, 0x00009abc0000ull, 0x10000},
            {"eyeoffs-borrow", 0x000000000001ull, 0x000100000000ull, 0x800000000000ull, 0x10000},
            {"eyeoffs-sign", 0x000000001000ull, 0xfffff0000000ull, 0x000000002000ull, 0x12345678},
            {"eyeoffs-zero", 0, 0, 0, 0x10000},
            {"eyeoffs-overflow", 0x7fffffffffffull, 0x7fffffffffffull, 0x7fffffffffffull, 0xffffffff},
        };

        for (unsigned i = 0; i < sizeof eo / sizeof *eo; i++) {
            v = position_add(eo[i].name, POS_EYE_OFFSETS);
            v->other[1] = eo[i].lon, v->other[2] = eo[i].alt, v->other[0] = eo[i].lat;
            v->basis[0] = eo[i].scale;
        }
    }
    {
        /* POS_SCALE: the bsr-zero quirk (all three offset dwords zero), a shift, the +0xd42 >= 8 view branch, and the
         * +0x14 range/radius paths.  words[4] = shift at +8, words[1] = target, words[2] = range, words[3] = radius. */
        static const struct { const char *name; uint32_t lo, mid, hi; uint16_t shift, range, radius, view, d4f; } sc[] = {
            {"objscale-bsr-zero", 0, 0, 0, 0xfffb, 0, 0, 0, 0},
            {"objscale-shift", 0x12345678, 0x9abcdef0, 0x0fedcba9, 0x10, 0, 0, 0, 0},
            {"objscale-view", 0x12345678, 0x9abcdef0, 0x0fedcba9, 0x08, 0, 0, 1, 0},
            {"objscale-range", 0x12345678, 0x9abcdef0, 0x0fedcba9, 0x10, 0x0001, 0, 0, 0},
            {"objscale-radius", 0x12345678, 0x9abcdef0, 0x0fedcba9, 0x10, 0, 0x0001, 0, 0},
            {"objscale-target", 0x12345678, 0x9abcdef0, 0x0fedcba9, 0x10, 0, 0, 0, 1},
        };

        for (unsigned i = 0; i < sizeof sc / sizeof *sc; i++) {
            v = position_add(sc[i].name, POS_SCALE);
            v->basis[1] = sc[i].lo, v->basis[2] = sc[i].mid, v->basis[3] = sc[i].hi;
            v->basis[0] = 0x1234;
            v->basis[4] = sc[i].view;
            v->words[4] = sc[i].shift, v->words[1] = 0x0000, v->words[2] = sc[i].range, v->words[3] = sc[i].radius;
            v->flags = (uint16_t)(sc[i].d4f << 8);
        }
    }
    {
        /* POS_CHECK: 0x3a (var, unpack 0) and 0x3c (packed, unpack 1), one-shot word at +8 (words[4]) 0 vs nonzero,
         * the range (words[2]/d4f) and radius (words[3]) paths. */
        static const struct { const char *name; uint16_t unpack, oneshot, range, radius; } chk[] = {
            {"check-var-relative", 0, 0, 0, 0},
            {"check-var-oneshot", 0, 0x0003, 0, 0},
            {"check-var-range", 0, 0, 0x0001, 0},
            {"check-var-radius", 0, 0, 0, 0x0001},
            {"check-packed-relative", 1, 0, 0, 0},
            {"check-packed-oneshot", 1, 0x0003, 0, 0},
            {"check-packed-range", 1, 0, 0x0001, 0},
            {"check-packed-radius", 1, 0, 0, 0x0001},
        };

        for (unsigned i = 0; i < sizeof chk / sizeof *chk; i++) {
            v = position_add(chk[i].name, POS_CHECK);
            v->unpack = chk[i].unpack;
            v->other[0] = 0x00002d000000ull, v->other[1] = 0x000001000000ull, v->other[2] = 0x000000123456ull;
            v->words[4] = chk[i].oneshot;
            v->words[1] = 0x0000, v->words[2] = chk[i].range, v->words[3] = chk[i].radius;
            v->flags = 0;
        }
    }
    {
        /* POS_CHECK at the range boundary (var form only: the packed form unpacks a different geometry, and the range
         * test is one shared statement in the candidate / one site in the baseline).  The routine runs object_distance
         * on the vector's own record, so the range word is made equal to the result.  G+d4c is the low dword of the
         * distance, which for other[0] = CHECK_LAT is CHECK_LAT >> 8 (measured on the CD): G+d4d = 0x0123, G+d4f = 0,
         * so the range test is reached.  The retail `cmp ax,[d4d]; jb` falls through at range == d4d and takes the
         * target one below it; a `<=` takes the target at the boundary too, which only the PC after the handler
         * (i9126) shows. */
        static const struct { const char *name; uint16_t unpack, range; } cb[] = {
            {"check-var-bound", 0, CHECK_D4D},
            {"check-var-below", 0, CHECK_D4D - 1},
        };

        for (unsigned i = 0; i < sizeof cb / sizeof *cb; i++) {
            v = position_add(cb[i].name, POS_CHECK);
            v->unpack = cb[i].unpack;
            v->other[0] = CHECK_LAT, v->other[1] = CHECK_LON, v->other[2] = CHECK_ALT;
            v->words[4] = 0;
            v->words[1] = 0x0000, v->words[2] = cb[i].range, v->words[3] = 0;
            v->flags = 0;
        }
    }
    {
        /* POS_AGAIN: op_object_again writes G+0x320 from the dword at +8 (words[4], words[5]) and then runs the
         * object tests.  again-reject leaves through the range test (words[2] != 0 with G+d4f != 0 preset, so the
         * distance is not recomputed and +0x320 still holds what the handler wrote); again-eye reaches the eye
         * (the offsets at G+0x2ff.. and the scale read by eye_from_offsets). */
        static const struct { const char *name; uint16_t range, d4f; } ag[] = {
            {"again-reject", 0x0001, 1},
            {"again-eye", 0, 0},
        };

        for (unsigned i = 0; i < sizeof ag / sizeof *ag; i++) {
            v = position_add(ag[i].name, POS_AGAIN);
            v->basis[1] = 0x12345678, v->basis[2] = 0x9abcdef0, v->basis[3] = 0x0fedcba9;
            v->basis[0] = 0x1234;
            v->basis[4] = 0;
            v->words[1] = 0x0000, v->words[2] = ag[i].range, v->words[3] = 0;
            v->words[4] = 0x2345, v->words[5] = 0x0001;       /* the scale dword at +8 */
            v->flags = (uint16_t)(ag[i].d4f << 8);
        }
    }
    {
        /* POS_TILE_GRID: tile_scatter_grid, the tile caller of eye_from_offsets at eb106 that reads CX.  The mode
         * (words[0]) is 0, so the scale (basis[0]) is used times 16.  Overflowing offsets leave CX != 0 and skip
         * grid_cells; small ones leave CX == 0 and run it: the detail mask is 0, so every cell seeds the generator at
         * 0x206fdc06 and returns before the building code, and that state (recorded for this kind) shows the cells ran. */
        static const struct { const char *name; uint64_t lon, alt, lat; uint32_t scale; uint16_t mode; } tg[] = {
            {"tile-grid-overflow", 0x7fffffffffffull, 0x7fffffffffffull, 0x7fffffffffffull, 0x10000, 0},
            {"tile-grid-cells", 0x000000120000ull, 0x000000030000ull, 0x000000050000ull, 0x10000, 0},
        };

        for (unsigned i = 0; i < sizeof tg / sizeof *tg; i++) {
            v = position_add(tg[i].name, POS_TILE_GRID);
            v->other[1] = tg[i].lon, v->other[2] = tg[i].alt, v->other[0] = tg[i].lat;
            v->basis[0] = tg[i].scale;
            v->words[0] = tg[i].mode;
        }
    }
    {
        /* POS_TILE_OP: op_tile, the tile caller of eye_from_offsets at ea9d0 that discards CX.  The program's eleven
         * operand words live at position_pc+2..+0x16; word[1] (0x206fdc1e) = 0x22 so the mode-22 branch is taken and
         * the low byte is nonzero (no early return); word[9] (0x206f91e1) = 0 so the detail loop breaks at once. */
        static const struct { const char *name; uint64_t lon, alt, lat; uint32_t scale; } to[] = {
            {"tile-op", 0x000012340000ull, 0x000056780000ull, 0x00009abc0000ull, 0x10000},
        };

        for (unsigned i = 0; i < sizeof to / sizeof *to; i++) {
            v = position_add(to[i].name, POS_TILE_OP);
            v->other[1] = to[i].lon, v->other[2] = to[i].alt, v->other[0] = to[i].lat;
            v->basis[0] = to[i].scale;
            v->words[0] = 0x0000, v->words[1] = 0x0022, v->words[2] = 0x0300, v->words[3] = 0x0000;
            v->words[4] = 0x0300, v->words[5] = 0x0000, v->words[6] = 0x0000, v->words[7] = 0x0000;
            v->words[8] = 0x0000, v->words[9] = 0x0000, v->words[10] = 0x0000;
        }
    }
}

#define POSITION_TRAP(address) {address, 0, 0, 0, 0}
static struct flat_trap position_traps[] = {
    POSITION_TRAP(0x206e686c), POSITION_TRAP(0x206e690b), POSITION_TRAP(0x206e6916), POSITION_TRAP(0x206e6937),
    POSITION_TRAP(0x206e6942), POSITION_TRAP(0x206e6949), POSITION_TRAP(0x206e694a), POSITION_TRAP(0x206e69bf),
    POSITION_TRAP(0x206e69cb), POSITION_TRAP(0x206e69cd), POSITION_TRAP(0x206e6a51), POSITION_TRAP(0x206e6a75),
    POSITION_TRAP(0x206e6a94), POSITION_TRAP(0x206e6a9e), POSITION_TRAP(0x206e6aa7), POSITION_TRAP(0x206e6aa8),
    POSITION_TRAP(0x206e6b93), POSITION_TRAP(0x206e6bcf), POSITION_TRAP(0x206e6bd5), POSITION_TRAP(0x206e6bde),
    POSITION_TRAP(0x206f1fb1), POSITION_TRAP(0x206f2005), POSITION_TRAP(0x206f200c), POSITION_TRAP(0x206f200e),
    POSITION_TRAP(0x206f2126), POSITION_TRAP(0x206f2135), POSITION_TRAP(0x206e5eec), POSITION_TRAP(0x206e5f35),
    POSITION_TRAP(0x206e997e), POSITION_TRAP(0x206e99db), POSITION_TRAP(0x206eb553),
    /* g2o object placement and visibility: entries, interiors, and the mirror call sites */
    POSITION_TRAP(0x206e6189), POSITION_TRAP(0x206e6286), POSITION_TRAP(0x206e62a1), POSITION_TRAP(0x206e62c3),
    POSITION_TRAP(0x206e62f4), POSITION_TRAP(0x206e6318), POSITION_TRAP(0x206e631f), POSITION_TRAP(0x206e6334),
    POSITION_TRAP(0x206e634e), POSITION_TRAP(0x206e639f), POSITION_TRAP(0x206e63a1), POSITION_TRAP(0x206e63df),
    POSITION_TRAP(0x206e63ee), POSITION_TRAP(0x206e6409), POSITION_TRAP(0x206e642a), POSITION_TRAP(0x206e643b),
    POSITION_TRAP(0x206e645c), POSITION_TRAP(0x206e646d), POSITION_TRAP(0x206e648e), POSITION_TRAP(0x206e1774),
    POSITION_TRAP(0x206e17d2), POSITION_TRAP(0x206e1802), POSITION_TRAP(0x206e1832), POSITION_TRAP(0x206e1871),
    POSITION_TRAP(0x206e1876), POSITION_TRAP(0x206e187a), POSITION_TRAP(0x206e6606), POSITION_TRAP(0x206e666b),
    POSITION_TRAP(0x206e6715), POSITION_TRAP(0x206e6731), POSITION_TRAP(0x206e6775), POSITION_TRAP(0x206e6260),
    POSITION_TRAP(0x206e6bdf), POSITION_TRAP(0x206e6494), POSITION_TRAP(0x206e6c28), POSITION_TRAP(0x206e64ed),
    POSITION_TRAP(0x206e658a), POSITION_TRAP(0x206e632a), POSITION_TRAP(0x206e655f), POSITION_TRAP(0x206e65db),
    POSITION_TRAP(0x206e5f71), POSITION_TRAP(0x206ea9d5), POSITION_TRAP(0x206eb10b),
    /* UTIL +0x2c, +0x48, +0x4c entries, filled in at setup: keyed by the CD call site their arguments name */
    POSITION_TRAP(0), POSITION_TRAP(0), POSITION_TRAP(0),
};
#define POSITION_TRAPS (sizeof position_traps / sizeof *position_traps)
#define POSITION_UTIL (POSITION_TRAPS - 3)

static const struct position_vector *position_vector;
static uint8_t *position_memory, *position_base, *position_g, *position_record, *position_pc, *position_model;
static unsigned position_placement, position_records, position_faults;
static struct { char trap[8]; unsigned count; } position_seen[64];   /* occurrences per trap within a vector */
static unsigned position_seen_count;
static struct flat_trap *position_pending;
static uint32_t *position_modeled[7];   /* ours: eax ebx ecx edx esi edi ebp */
static uint8_t *position_st0;
static uint32_t *position_vertex;

static uint32_t position_value(uint32_t value)
{
    /* an address in a side's data image as the CD's own (0x206f9000 + offset); everything else raw */
    uint32_t offset = value - program_address(cur->image);

    return offset < IMAGE_SIZE ? 0x206f9000u + offset : value;
}

static void position_bytes(const char *field, const uint8_t *p, unsigned n)
{
    printf(" %s=", field);
    for (unsigned i = 0; i < n; i++)
        printf("%02x", p[i]);
}

static uint16_t position_cw(void)
{
    uint16_t cw;

    __asm__ __volatile__("fnstcw %0" : "=m"(cw));
    return cw;
}

/* One record: the seven registers, the control word, the image and GLOBAL cells the routines read and write. */
static void position_record_regs(const char *trap, const uint32_t r[7], uint32_t esp, uint16_t cw,
                                 const uint8_t *st0, const uint32_t *stack)
{
    static const char *const names[7] = { "eax", "ebx", "ecx", "edx", "esi", "edi", "ebp" };
    unsigned index;

    for (index = 0; index < position_seen_count; index++)
        if (!strcmp(position_seen[index].trap, trap))
            break;
    if (index == position_seen_count) {
        if (index == sizeof position_seen / sizeof *position_seen) {
            position_faults++;
            return;
        }
        snprintf(position_seen[index].trap, sizeof position_seen[index].trap, "%s", trap);
        position_seen[index].count = 0;
        position_seen_count++;
    }
#ifdef G3D_POSITION_NEGATIVE   /* the lane's own negative controls (p19g2n lane_negatives.sh): never in the lane */
    if (G3D_POSITION_NEGATIVE == 1 && position_records == 7) {   /* a dropped key */
        position_seen[index].count++;
        position_records++;
        return;
    }
    if (G3D_POSITION_NEGATIVE == 3 && position_records == 7)     /* an extra key */
        printf("G3D position %s %u %s extra 0: eax=00000000\n", position_vector->name, position_placement, cur->name);
#endif
    printf("G3D position %s %u %s %s %u:", position_vector->name, position_placement, cur->name, trap,
           position_seen[index].count++);
    for (unsigned i = 0; i < 7; i++)
        printf(" %s=%08x", names[i], position_value(r[i]));
    printf(" cw=%04x", cw);
    if (st0)
        position_bytes("st0", st0, 10);
    if (stack) {
        printf(" s1=%08x s2=%08x s3=%08x esp3=%u", position_value(stack[0]), position_value(stack[1]),
               position_value(stack[2]), esp & 3);
    }
    position_bytes("i917e", cur->image + 0x17e, 0x1c);
    position_bytes("i91f5", cur->image + 0x1f5, 0xa);
    position_bytes("i9126", cur->image + 0x126, 4);
    position_bytes("ifd1c0", cur->image + 0x41c0, 0x18);
    position_bytes("ifd890", cur->image + 0x4890, 0x38);
    position_bytes("i207087f2", cur->image + 0xf7f2, 0x18);
    position_bytes("g2fc", position_g + 0x2fc, 0x20);
    position_bytes("gd4c", position_g + 0xd4c, 4);
    position_bytes("g5b0", position_g + 0x5b0, 0x18);
    if (position_vector && position_vector->kind >= POS_OBJECT) {
        position_bytes("g320", position_g + 0x320, 4);
        position_bytes("gcdc", position_g + 0xcdc, 0xc);
        position_bytes("ge04", position_g + 0xe04, 2);
        position_bytes("g1c", position_g + 0x1c, 4);
        position_bytes("g1280", position_g + 0x1280, 6);
        position_bytes("i9159", cur->image + 0x159, 2);
        position_bytes("i917c", cur->image + 0x17c, 2);
        position_bytes("id21c", cur->image + 0x121c, 4);
    }
    if (position_vector && position_vector->kind == POS_TILE_GRID) {
        position_bytes("ifdc06", cur->image + 0x4c06, 4);     /* the cells' generator */
        position_bytes("ifdc61", cur->image + 0x4c61, 0xc);   /* the offsets kept for the cells */
    }
    printf("\n");
    position_records++;
#ifdef G3D_POSITION_NEGATIVE
    if (G3D_POSITION_NEGATIVE == 2 && position_records == 8) {   /* a duplicated key */
        position_seen[index].count--;
        position_record_regs(trap, r, esp, cw, st0, stack);
    }
#endif
}

/* The UTIL entries: the CD site whose call this is, from the slot and its arguments. */
static const char *position_util_site(unsigned slot, const uint32_t *stack)
{
    if (slot == 0)
        return "6b19";
    if (slot == 2)
        return "f20a2";
    return position_value(stack[2]) == 0x206fd898u ? "6a34" : "68e9";
}

static void position_util_event(unsigned slot, CONTEXT *c)
{
    const uint32_t *stack = (const uint32_t *)(uintptr_t)(c->Esp + 4);
    uint32_t r[7] = { c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp };
    uint32_t words[3] = { stack[0], stack[1], stack[2] };
    char site[16];

    uint32_t back = *(const uint32_t *)(uintptr_t)c->Esp;

    if (back - (uint32_t)(uintptr_t)cur->lo >= (uint32_t)(cur->hi - cur->lo))
        return;         /* UTIL's own nested calls (+0x4c calls +0x2c): not a G3D call site */
    if (cur == &ours)   /* the import bridge loads EAX/ECX/EDX; the rest of the model stays in its cells */
        r[1] = *position_modeled[1], r[4] = *position_modeled[4], r[5] = *position_modeled[5],
        r[6] = *position_modeled[6];
    if (slot == 0)      /* push bx after sub esp,2: only the word is the heading */
        words[0] &= 0xffff;
    snprintf(site, sizeof site, "%s", position_util_site(slot, stack));
    position_record_regs(site, r, c->Esp, (uint16_t)c->FloatSave.ControlWord, NULL, words);
}

static void position_event(uint32_t at, const uint32_t r[7], uint16_t cw, const uint8_t *st0)
{
    char trap[16];

    snprintf(trap, sizeof trap, "%x", at >> 16 == 0x206e ? at & 0xffff : at & 0xfffff);
    position_record_regs(trap, r, 0, cw, st0, NULL);
}

/* The observed build's notes: modeled registers, in the program observer's order. */
static void position_model_event(uint32_t at, uint32_t a, uint32_t c, uint32_t d,
                                 uint32_t b, uint32_t s, uint32_t i, uint32_t p)
{
    const uint32_t r[7] = { a, b, c, d, s, i, p };

    position_event(at, r, position_cw(), at == 0x206e69bf ? position_st0 : NULL);
    if (at == 0x206e99db)   /* the building code is g2q's: stop at its call */
        fault_land();
}

static LONG WINAPI position_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *c = exception->ContextRecord;
    DWORD code = exception->ExceptionRecord->ExceptionCode;
    uint32_t at = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;

    if (!position_vector)
        return EXCEPTION_CONTINUE_SEARCH;
    if (code == EXCEPTION_SINGLE_STEP && position_pending) {
        *(uint8_t *)(uintptr_t)position_pending->address = 0xcc;
        position_pending = NULL;
        c->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    for (unsigned index = 0; index < POSITION_TRAPS; index++) {
        struct flat_trap *trap = &position_traps[index];

        if (at != trap->address)
            continue;
        if (index >= POSITION_UTIL) {
            position_util_event(index - POSITION_UTIL, c);
        } else {
            const uint32_t r[7] = { c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp };

            position_event(at, r, (uint16_t)c->FloatSave.ControlWord,
                           at == 0x206e69bf ? (const uint8_t *)c->FloatSave.RegisterArea : NULL);
            if (at == 0x206e99db) {
                c->Eip = (DWORD)(uintptr_t)fault_land;
                c->Esp = saved_esp - 64;
                return EXCEPTION_CONTINUE_EXECUTION;
            }
        }
        *(uint8_t *)(uintptr_t)at = trap->original;
        position_pending = trap;
        c->Eip = at;
        c->EFlags |= 0x100;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void position_put48(uint8_t *p, uint64_t value)
{
    w16(p, (uint32_t)value);
    w32(p + 2, (uint32_t)(value >> 16));
}

static void position_put_point(uint8_t *record, const uint64_t v[3])
{
    position_put48(record + 2, v[0]);
    position_put48(record + 0xa, v[1]);
    position_put48(record + 0x12, v[2]);
}

static void position_setup(const struct position_vector *v)
{
    uint8_t *image = cur->image;

    memcpy(image, cur->pristine, IMAGE_SIZE);
    memset(position_base, 0, 0x10000);
    position_g = position_base + 0x1000;
    position_record = position_base + 0x4000;
    position_pc = position_base + 0x5000;
    position_model = position_base + 0x7000;
    w32(image + 0xc, program_address(position_g));
    position_put_point(position_g + 0x5b0, v->eye);
    position_put_point(position_g + 0x560, v->ref);
    w16(image + 0x17e, v->flags & 1);
    w16(image + 0x180, v->flags >> 1 & 1);
    for (unsigned i = 0; i < 5; i++)
        w32(image + 0x182 + 4 * i, v->basis[i]);
    w16(image + 0x196, v->depth);
    w16(image + 0x198, v->heading);
    w16(image + 0x48be, v->unpack);
    if (v->k != 0)
        memcpy(image + 0x48c0, &v->k, 8);
    switch (v->kind) {
    case POS_REL:
    case POS_REL_TURN:
        position_put_point(position_record, v->other);
        break;
    case POS_UNPACK:   /* packed: lat word/dword at +0, lon at +6, alt at +0xc; read as a record when the bit says */
        position_put48(position_record, v->other[0]);
        position_put48(position_record + 6, v->other[1]);
        position_put48(position_record + 0xc, v->other[2]);
        position_put48(position_record + 0x12, v->other[2] + 0x10);
        break;
    case POS_DIST:
    case POS_EYE:
    case POS_TURN:
    case POS_TURN_TWICE:
    case POS_BUILD:
    case POS_TILE:
        position_put48(position_g + 0x2fe, v->other[1]);
        position_put48(position_g + 0x30a, v->other[2]);
        position_put48(position_g + 0x316, v->other[0]);
        w16(position_g + 0x2fc, 0x5a5a);
        break;
    case POS_BOX:
    case POS_TBOX:
        for (unsigned i = 0; i < 12; i++)
            w16(position_pc + 2 * i, v->words[i]);
        break;
    case POS_QUEUE: {
        uint8_t *queue = position_base + 0x6000, *list = position_base + 0x6100, *entries = position_base + 0x6200;

        w32(image + 0x487c, program_address(queue));
        w32(image + 0x4864, 4);                       /* the capacity for GLOBAL +0xb60 = 0 */
        w32(queue, 4), w32(queue + 4, 0), w32(queue + 8, program_address(list));
        w32(queue + 0x10, program_address(entries));
        w16(position_model, 0x76);
        w16(position_model + 2, 0x3c);
        w16(position_model + 6, v->words[0]);
        w16(position_model + 8, v->words[1]);
        position_put48(position_model + 0xc, v->other[0]);   /* packed at +0xa of the instruction */
        position_put48(position_model + 0x12, v->other[1]);
        position_put48(position_model + 0x18, v->other[2]);
        w16(position_g + 0xcec, 0x4000);              /* a view row that puts the object behind the eye */
        w16(position_g + 0xcf2, 0x0100);
        break;
    }
    case POS_OBJECT: {
        uint8_t *queue = position_base + 0x6000, *entries = position_base + 0x6200;

        w32(image + 0x487c, program_address(queue));
        w32(queue, 4), w32(queue + 4, 0), w32(queue + 8, program_address(queue + 0x100));
        w32(queue + 0x10, program_address(entries));
        position_put48(entries + v->words[0] + 0xe, v->other[1]);   /* longitude at +0xe/+0x10 */
        position_put48(entries + v->words[0] + 0x16, v->other[2]);  /* altitude at +0x16/+0x18 */
        position_put48(entries + v->words[0] + 0x1e, v->other[0]);  /* latitude at +0x1e/+0x20 */
        w32(entries + v->words[0] + 4, v->basis[0]);                /* distance at +4 */
        break;
    }
    case POS_SCALE:
    case POS_AGAIN:
        for (unsigned i = 0; i < 6; i++)
            w16(position_pc + 2 * i, v->words[i]);   /* target +2, range +4, radius +6, shift +8 */
        w16(position_g + 0xd44, (uint16_t)v->basis[0]);
        w32(position_g + 0x2ff, v->basis[1]);
        w32(position_g + 0x30b, v->basis[2]);
        w32(position_g + 0x317, v->basis[3]);
        w32(position_g + 0x1198, program_address(position_base + 0x3000));
        w32(position_base + 0x3000 + 0x14, v->basis[4]);   /* view +0x14 */
        w16(position_g + 0xd4d, (uint16_t)v->flags);       /* range against the distance's top word */
        position_g[0xd4f] = (uint8_t)(v->flags >> 8);
        break;
    case POS_SPHERE:
        position_put48(position_g + 0x2fe, v->other[1]);
        position_put48(position_g + 0x30a, v->other[2]);
        position_put48(position_g + 0x316, v->other[0]);
        w16(position_g + 0x2fc, 0x5a5a);
        w16(position_g + 0xce8, v->words[1]);    /* the view rows: x m0/m1/m2 */
        w16(position_g + 0xcee, v->words[2]);
        w16(position_g + 0xcf4, v->words[3]);
        w16(position_g + 0xcea, v->words[4]);    /* y m0/m1/m2 */
        w16(position_g + 0xcf0, v->words[5]);
        w16(position_g + 0xcf6, v->words[6]);
        w16(position_g + 0xcec, v->words[7]);    /* z m0/m1/m2 */
        w16(position_g + 0xcf2, v->words[8]);
        w16(position_g + 0xcf8, v->words[9]);
        break;
    case POS_EYE_OFFSETS:
        position_put48(position_g + 0x2fe, v->other[1]);
        position_put48(position_g + 0x30a, v->other[2]);
        position_put48(position_g + 0x316, v->other[0]);
        w16(position_g + 0x2fc, 0x5a5a);
        w32(position_g + 0x320, v->basis[0]);              /* the scale */
        break;
    case POS_CHECK:
        for (unsigned i = 0; i < 6; i++)
            w16(position_pc + 2 * i, v->words[i]);   /* +2 target, +4 range, +6 radius, +8 one-shot, +0xa index/pos */
        if (v->unpack) {
            position_put48(position_pc + 0xa, v->other[0]);   /* the packed position at +0xa (0x3c) */
            position_put48(position_pc + 0x10, v->other[1]);
            position_put48(position_pc + 0x16, v->other[2]);
        } else {
            w32(image + 0x6950 + (uint32_t)(int32_t)(int16_t)v->words[5] * 4, program_address(position_record));
        }
        position_put_point(position_record, v->other);
        {
            uint8_t *queue = position_base + 0x6000, *entries = position_base + 0x6200;

            w32(image + 0x487c, program_address(queue));
            w32(queue, 4), w32(queue + 4, 0), w32(queue + 8, program_address(queue + 0x100));
            w32(queue + 0x10, program_address(entries));
            position_put48(entries + v->words[4] + 0xe, v->other[1]);
            position_put48(entries + v->words[4] + 0x16, v->other[2]);
            position_put48(entries + v->words[4] + 0x1e, v->other[0]);
            w32(entries + v->words[4] + 4, v->basis[0]);
        }
        w16(position_g + 0xd4d, (uint16_t)v->flags);
        position_g[0xd4f] = (uint8_t)(v->flags >> 8);
        break;
    case POS_TILE_GRID:
        position_put48(position_g + 0x2fe, v->other[1]);
        position_put48(position_g + 0x30a, v->other[2]);
        position_put48(position_g + 0x316, v->other[0]);
        w16(position_g + 0x2fc, 0x5a5a);
        w32(position_g + 0x320, v->basis[0]);              /* the scale; tile_scatter_grid replaces it */
        w16(image + 0x4c1c, v->words[0]);                  /* the mode at 0x206fdc1c */
        w16(image + 0x4c6d, 0);                            /* the detail mask: no cell builds */
        break;
    case POS_TILE_OP:
        for (unsigned i = 0; i < 11; i++)
            w16(position_pc + 2 * (i + 1), v->words[i]);   /* the eleven operand words at +2..+0x16 */
        position_put48(position_g + 0x2fe, v->other[1]);
        position_put48(position_g + 0x30a, v->other[2]);
        position_put48(position_g + 0x316, v->other[0]);
        w16(position_g + 0x2fc, 0x5a5a);
        w32(position_g + 0x320, v->basis[0]);              /* the scale */
        w16(image + 0x4c4b, 1);                            /* the detail table's first word: break the loop */
        w16(image + 0x1d9, 0), w16(image + 0x1db, 0), w16(image + 0x1dd, 0);   /* the ground height words */
        w16(image + 0x17c, 0);                             /* 0x206f917c off: tile_mode_22 is trivial */
        break;
    }
    if (v->kind == POS_BUILD) {
        for (unsigned i = 0; i < 12; i++)
            w16(position_pc + 2 * i, v->words[i]);
    }
}

static const uint32_t position_cd[] = {
    [POS_REL] = 0x206e686c, [POS_UNPACK] = 0x206e6816, [POS_DIST] = 0x206e694a, [POS_EYE] = 0x206e69cd,
    [POS_TURN] = 0x206e6aa8, [POS_TURN_TWICE] = 0x206e6aa8, [POS_BOX] = 0x206f1fb0, [POS_TBOX] = 0x206f200d,
    [POS_BUILD] = 0x206e997d, [POS_QUEUE] = 0, [POS_TILE] = 0x206eb552, [POS_REL_TURN] = 0x206e686c,
    [POS_OBJECT] = 0x206e6189, [POS_SCALE] = 0x206e6606, [POS_SPHERE] = 0x206e1774,
    [POS_EYE_OFFSETS] = 0x206e63ee, [POS_CHECK] = 0x206e64ed,
    [POS_TILE_GRID] = 0x206eaffe, [POS_TILE_OP] = 0x206ea8b2, [POS_AGAIN] = 0x206e6c28,
};

/* Poisoned high halves for every register a routine may leave (0x49 is called with them). */
static const uint32_t position_registers[7] = {
    0xa1a10000, 0xb2b20000, 0xc3c30000, 0xd4d40000, 0xe5e50000, 0xf6f60000, 0x97970000
};

static void position_call(const struct position_vector *v, unsigned call)
{
    struct position_vector step;

    if (v->kind == POS_REL_TURN) {   /* call 0 the relative routine, call 1 the turned basis */
        step = *v;
        step.kind = call ? POS_TURN : POS_REL;
        v = &step;
    }
    uint32_t (*call_ours)(uint32_t, uint32_t) = ours_coff_symbol("_g3dpcl");
    void (*(*lookup)(uint32_t))(void) = ours_coff_symbol("_g3drte");
    uint16_t cw = v->cw;

    memcpy(regs_in, position_registers, sizeof regs_in);
    for (unsigned i = 0; i < 7; i++)
        regs_in[i] |= 0x0101u * (call + 1) * (i + 1);
    call_nargs = 0;
    if (v->kind == POS_REL || v->kind == POS_UNPACK)
        regs_in[0] = program_address(position_record);
    if (v->kind == POS_OBJECT || v->kind == POS_SPHERE)
        regs_in[0] = v->words[0];   /* the queue offset, or the sphere radius */
    if (v->kind == POS_BOX || v->kind == POS_TBOX || v->kind == POS_BUILD ||
        v->kind == POS_SCALE || v->kind == POS_CHECK || v->kind == POS_TILE_OP || v->kind == POS_AGAIN)
        regs_in[4] = program_address(position_pc);
    if (v->kind == POS_QUEUE) {
        call_target = r32(cur->link + 0x38);
        call_nargs = 2;
        call_args[0] = program_address(position_model);
        call_args[1] = 0x6b657931u;
    } else if (v->kind == POS_CHECK) {
        call_target = v->unpack ? 0x206e658a : 0x206e64ed;
    } else {
        call_target = position_cd[v->kind];
    }
    w32(cur->image + 0x126, program_address(position_pc));
    faulted = 0;
    in_g3d = 1;
    __asm__ __volatile__("fldcw %0" : : "m"(cw));
    if (__builtin_setjmp(fault_jb) == 0) {
        if (cur == &retail || v->kind == POS_QUEUE) {
            call_regs();
        } else {
            for (unsigned i = 0; i < 7; i++)
                *position_modeled[i] = regs_in[i];
            if (v->kind == POS_BOX || v->kind == POS_TBOX || v->kind == POS_BUILD ||
                v->kind == POS_SCALE || v->kind == POS_CHECK || v->kind == POS_AGAIN)
                lookup(call_target)();
            else
                call_ours(v->kind, regs_in[0]);
            for (unsigned i = 0; i < 7; i++)
                regs_out[i] = *position_modeled[i];
        }
    } else if (v->kind == POS_BUILD) {
        faulted = 0;   /* the controlled stop at the building call */
        memset(regs_out, 0, sizeof regs_out);   /* 99db holds the registers */
    } else {
        faulted = 1;
    }
    {
        uint16_t restore = 0x037f;

#if defined(G3D_POSITION_NEGATIVE) && G3D_POSITION_NEGATIVE == 5   /* the control word left as the vector set it */
        restore = cw;
#endif
        __asm__ __volatile__("fldcw %0" : : "m"(restore));
    }
    in_g3d = 0;
}

static void position_run(const struct position_vector *v)
{
    unsigned calls = v->kind == POS_UNPACK ? v->repeat : v->kind == POS_TURN_TWICE || v->kind == POS_REL_TURN ? 2 : 1;

    position_vector = v;
    position_seen_count = 0;
    position_setup(v);
    printf("G3D position-vector %s %u %s: kind %u cw %04x calls %u record %08x pc %08x g %08x\n", v->name,
           position_placement, cur->name, v->kind, v->cw, calls, program_address(position_record),
           program_address(position_pc), program_address(position_g));
    for (unsigned call = 0; call < calls && !faulted; call++) {
        if (call && v->kind == POS_TURN_TWICE) {
            if (v->repeat == 2)
                position_put48(position_g + 0x5ba, v->eye[1] + 0x00010000ull);   /* the eye moves: 917e stays */
            else
                w16(cur->image + 0x180, 0);
        }
        if (position_vertex)
            memset(position_vertex, 0, 12);
        position_call(v, call);
        if (faulted) {
            printf("G3D position %s %u %s fault\n", v->name, position_placement, cur->name);
            position_faults++;
            break;
        }
        {
            /* the end: the registers at the return, and the basis each routine answers with -- the candidate's
             * returned vertex where it returns one, the image's words otherwise */
            const uint8_t *image = cur->image;
            uint32_t x = r32(image + 0x186), y = r32(image + 0x18a), z = r32(image + 0x192);

            if (v->kind == POS_TURN || v->kind == POS_TURN_TWICE || v->kind == POS_TILE || v->kind == POS_BUILD ||
                v->kind == POS_REL_TURN)
                x = r32(image + 0x182), z = r32(image + 0x18e);
            if (cur == &ours && position_vertex && (position_vertex[0] | position_vertex[1] | position_vertex[2]))
                x = position_vertex[0], y = position_vertex[1], z = position_vertex[2];
            position_record_regs("end", regs_out, 0, position_cw(), NULL, NULL);
            printf("G3D position-end %s %u %s %u: vertex %08x %08x %08x\n", v->name, position_placement, cur->name,
                   call, x, y, z);
        }
    }
    position_vector = NULL;
}

static unsigned check_positions(const char *which)
{
    void (**observer)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                      uint32_t, uint32_t, uint32_t) = ours_coff_symbol("_g3dpos");
    static const char *const regs[7] = { "_g3d_eax", "_g3d_ebx", "_g3d_ecx", "_g3d_edx", "_g3d_esi", "_g3d_edi",
                                         "_g3d_ebp" };
    void *handler;
    struct side *side;

    if (!strncmp(which, "retail:", 7))
        side = &retail, which += 7;
    else if (!strncmp(which, "ours:", 5))
        side = &ours, which += 5;
    else
        return 1;
    if ((*which != '0' && *which != '1') || which[1])
        return 1;
    position_placement = (unsigned)(*which - '0');
    for (unsigned i = 0; i < 7; i++)
        position_modeled[i] = ours_coff_symbol(regs[i]);
    position_st0 = ours_coff_symbol("_g3dpst");
    position_vertex = ours_coff_symbol("_g3dpvx");
    if (!observer || !position_st0 || !position_vertex || !ours_coff_symbol("_g3dpcl") || !ours_coff_symbol("_g3drte") ||
        !position_modeled[6]) {
        printf("G3D position: the observed build's _g3dpos notes are missing\n");
        return 1;
    }
    position_memory = VirtualAlloc(NULL, 0x20000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!position_memory || ((uintptr_t)position_memory & 0xffff))
        return 1;
    position_base = position_memory + position_placement * 0x10000;
#if defined(G3D_POSITION_NEGATIVE) && G3D_POSITION_NEGATIVE == 4   /* placements that do not move */
    position_base = position_memory;
#endif
    position_traps[POSITION_UTIL].address = r32(util_link + 0x2c);
    position_traps[POSITION_UTIL + 1].address = r32(util_link + 0x48);
    position_traps[POSITION_UTIL + 2].address = r32(util_link + 0x4c);
    position_build_vectors();
    handler = AddVectoredExceptionHandler(1, position_breakpoint);
    surface_trap_page(position_traps, POSITION_TRAPS, 1);
    *observer = position_model_event;
    cur = side;
    printf("G3D position-layout %s %u: memory %08x base %08x image %08x\n", side->name, position_placement,
           program_address(position_memory), program_address(position_base), program_address(side->image));
    for (unsigned i = 0; i < position_count; i++)
        position_run(&position_vectors[i]);
    *observer = NULL;
    surface_trap_page(position_traps, POSITION_TRAPS, 0);
    RemoveVectoredExceptionHandler(handler);
    printf("G3D position directed: %s %u: %u vectors, %u records, %u faults\n", side->name, position_placement,
           position_count, position_records, position_faults);
    printf("G3D position cw: %04x\n", position_cw());
    VirtualFree(position_memory, 0, MEM_RELEASE);
    return position_faults ? 2 : 0;
}
