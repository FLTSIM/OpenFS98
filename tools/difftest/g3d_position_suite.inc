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
    POS_AGAIN,                   /* op_object_again (0x83): the tests and eye again at the scale dword at +8 */
    /* g2p: the turned calls (0x33, 0x3b, 0x46), the shadows (0x40, 0x82, 0x41, 0x4a) and the ground projection.  These
     * kinds record typed values with a validity mask, never the modeled registers (position_live) */
    POS_TURNED_CALL, POS_TURNED_VAR, POS_MOVED_CALL, POS_SHADOW, POS_OWN_SHADOW, POS_OBJECT_SHADOW, POS_SHADOW_RUN,
    POS_GROUND,
    /* g2q1: the strips and the sized lights, a program of their opcodes one handler at a time; edge_lights by itself */
    POS_STRIP, POS_EDGE,
    /* g2q2: 0x49 run to its end (POS_BUILD stops at its call), and a scattered building's stub */
    POS_BUILDING, POS_SCATTERED,
    /* g2r1: the cell walk, 0x15, a ground tile, and one grid or tile cell */
    POS_WALK, POS_GRID, POS_GTILE, POS_CELL,
    POS_OPTILE                   /* g2r2: a ground tile's opcode (0x3d), its mode and nested program */
};

/* What a g2p vector's nested program does. */
enum position_nested {
    NEST_RECORD,          /* 0x8c into the harness (the registers and the state at a native callback), 0x22 */
    NEST_AGAIN,           /* 0x46 -- a turned call in a turned call -- to a program that records, then 0x22 */
    NEST_STOP,            /* 0x22 at once */
    NEST_INVALID_ENTRY,   /* an opcode past 0x93 first */
    NEST_INVALID_LATER,   /* 0x1f (GLOBAL +0x394, which persists), then one */
    NEST_SCRIBBLE,        /* a callback that writes over what the caller restores, and over what it does not */
    NEST_SWAP,            /* the same, and GLOBAL moved: the caller reads the pointer again */
    NEST_COFACTORS,       /* 0x8c to 0x206eb5dc, which keeps the turned eye over its pop, then NEST_RECORD */
    NEST_DASHES,          /* g2q1: the strip's own dash program */
    NEST_MOVE,            /* g2q2: a callback that moves GLOBAL to a copy, whose drawing state is set */
    NEST_COPY,            /* g2q2: a callback that keeps EBX, ECX, EDX and EBP at GLOBAL's end */
    NEST_BUILT_IN,        /* g2q2: the building's own colours or template */
    NEST_ORIGIN           /* g2r2: 0x8c to 0x206ea7d0, the texture's origin, then NEST_RECORD */
};

/* The g2p kinds' inputs. */
struct position_turned {
    uint8_t nested;
    uint8_t overlap;                 /* the record or the variables are GLOBAL's own angles; 2: GLOBAL lies in the image,
                                      * the eye's x on the high dword of turn_pair's product at 0x206fd1d0 */
    uint8_t context;                 /* 0x206f91b7 set: the variable is an offset from it; 2: an unmapped variable */
    uint16_t angle[3], next[3], var[3];   /* pitch, bank, heading; the words after them in GLOBAL; 0x46's variables */
    uint16_t move[3], shift;         /* 0x46's operand (the point for 0x4a and POS_GROUND); 0x206f9159 */
    uint16_t map, shadow, scaled, scale;  /* GLOBAL +0xdca; 0x206f91bd, 0x206fd8dd, 0x206fd8e7 */
    uint16_t sun[3], height;         /* GLOBAL +0xb2a, +0xb2e, +0xb32; +0xb34 */
    uint16_t view[9], light[9];      /* GLOBAL +0xce8, +0xcfa */
    uint32_t eye[3], vector[3];      /* GLOBAL +0xcdc; 0x206fd8ff */
    uint16_t g11b4, ge8a, g116e;     /* the gates */
    uint32_t g390, g28c;
    uint64_t ground;                 /* 0x206f916a */
};

/* The g2q1 kinds' inputs. */
struct position_strip {
    uint16_t words[24];              /* the instructions; POS_EDGE: the two indices and the steps */
    uint8_t on_cells;                /* the program lies on the strip cells, at this offset from 0x20710aa0 */
    uint8_t dashes;                  /* NEST_*: what replaces the program at 0x20710ab8; NEST_DASHES: nothing */
    uint32_t stop;                   /* the trap the run is stopped at, and must reach */
    uint32_t table;                  /* the point table's image offset, or the image's own */
    uint16_t width, sign, joint, mode, count, last[3];   /* the cells aa4, ab2, aa8, aa2, aca, abe */
    uint32_t eye[3], colour, scale[4];   /* GLOBAL +0xcdc, +0x3c0; the view block */
    uint16_t view[3], shift, away, gate, sun, ambient;    /* the matrix's diagonal; 0x206f9159; GLOBAL +0xd4d, +0x1172, +0xb2e */
    uint8_t high;                    /* 0x206fd19f, the light's size word's high byte */
    uint8_t moved;                   /* GLOBAL changes under the segment: 1, by the first table point; 2, by the line colour */
    uint32_t vertices[2][3];         /* POS_EDGE: the two table points */
};

/* The g2q2 kinds' inputs beside the strip kinds', whose words hold the instruction. */
struct position_building {
    uint8_t kind;                    /* the kind whose template is recorded */
    uint8_t colours, run;            /* NEST_*: what replaces the colours' built-in program, and the template's opcodes */
    uint8_t ours_only;               /* never run on the CD */
    uint16_t map, sun[3], size;      /* GLOBAL +0xdca, +0xb2a, +0xb2e, +0xb32, +0x2b0 */
    uint32_t distance, context;      /* GLOBAL +0xd4c; 0x206f919c */
    uint32_t entry, target;          /* POS_SCATTERED: the stub; what replaces 0x49's entry of 0x206fdb9c, 1 the recorder */
};

/* The g2r1 kinds' inputs beside the strips' GLOBAL and view. */
struct position_grid {
    uint16_t cols, rows, dx, dz, x0, z0, range;     /* 0x206fd922.., the origin, 0x206fd92a and 92c */
    uint16_t height, map, textured, capacity, origin[2], cell[2], arrivals;
    uint32_t size[2];                /* the tile's: 0x206fdc1f and fdc23 as dwords */
    uint8_t edges, shift, nest, flat, tile;
};

/* The g2r2 kind's inputs, beside the grids': the operand's eleven words and what op_tile reads besides. */
struct position_optile {
    uint16_t words[11], map917c, names, season, ground[2];
    int32_t eye[3];                  /* world units */
    uint8_t south, yaw, nest;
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
    struct position_turned turned;   /* g2p kinds only */
    struct position_strip strip;     /* g2q1 and g2q2 kinds only */
    struct position_building building;   /* g2q2 kinds only */
    struct position_optile op;           /* the g2r2 kind only */
    struct position_grid grid;       /* g2r1 kinds only */
};

/* the range-boundary vectors' geometry and measured distance word (see their comment) */
#define CHECK_LAT 0x000001230000ull
#define CHECK_LON 0ull
#define CHECK_ALT 0ull
#define CHECK_D4D 0x0123u   /* G+d4d for CHECK_LAT: CHECK_LAT >> 16 */

#define POS_ME(x) ((x) & 0xffffffffffffull)
#define POSITION_MAX_VECTORS 1500  /* g2n's 97, g2o's 36, g2p's 191, the later slices'; position_add() refuses to overflow */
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

/* A g2p vector with everything it needs to reach its nested program; each case then changes what it tests. */
static struct position_vector *position_add_turned(const char *name, uint8_t kind)
{
    static const struct position_turned plain = {
        .angle = {0x1200, 0x2300, 0x3400}, .move = {0x0123, 0xfedc, 0x0456}, .shift = 3, .scale = 0x0180,
        .sun = {0x1234, 0xc100, 0x2345}, .height = 0x8765,
        .view = {0x6000, 0x1000, 0xe000, 0xf000, 0x5800, 0x2000, 0x1800, 0xe800, 0x5000},
        .light = {0x5a00, 0xf200, 0x1a00, 0x0c00, 0x6100, 0xe400, 0xe900, 0x1700, 0x5500},
        .eye = {0x00123456, 0xffe54321, 0x0076abcd}, .vector = {0x12345678, 0xd2345678, 0x3a5b7c9d},
        .g11b4 = 1, .ge8a = 0x0100, .g390 = 2, .g28c = 1, .ground = 0x000000001234ull,
    };
    struct position_vector *v = position_add(name, kind);

    v->turned = plain;
    v->eye[0] = 0x00002d000000ull, v->eye[1] = 0x000001000000ull, v->eye[2] = 0x000000123456ull;
    v->ref[0] = 0x00002cff0000ull, v->ref[1] = 0x000000ff0000ull, v->ref[2] = 0x000000100000ull;
    v->other[0] = 0x00002d123456ull, v->other[1] = 0x000001234567ull, v->other[2] = 0x000000345678ull;
    v->depth = 1, v->heading = 0x0777;
    if (kind == POS_SHADOW_RUN)    /* a light that ends below -0x400 whatever the angles do to it */
        v->turned.angle[0] = v->turned.angle[1] = v->turned.angle[2] = 0, v->turned.move[1] = 0xa000;
    return v;
}

static void position_build_turned(void)
{
    static const struct { const char *name; uint8_t kind; uint16_t map, shadow; } calls[] = {
        {"call33", POS_TURNED_CALL, 0, 0}, {"call3b", POS_TURNED_VAR, 0, 0}, {"call3b-map", POS_TURNED_VAR, 1, 0},
        {"call46", POS_MOVED_CALL, 0, 0}, {"shadow46", POS_MOVED_CALL, 1, 1},
    };
    static const struct { const char *name; uint8_t kind; uint16_t map, shadow; } runs[] = {
        {"call33", POS_TURNED_CALL, 0, 0}, {"call3b", POS_TURNED_VAR, 0, 0}, {"call46", POS_MOVED_CALL, 0, 0},
        {"shadow46", POS_MOVED_CALL, 1, 1}, {"shadow41", POS_OBJECT_SHADOW, 0, 0},
        {"shadow4a", POS_SHADOW_RUN, 0, 0},
    };
    static const char *const nests[] = { "record", "again", "stop", "invalid-entry", "invalid-later", "scribble",
                                         "swap" };   /* NEST_COFACTORS has one vector of its own */
    static const uint16_t shifts[] = { 0, 3, 16, 17, 31, 32, 33 };
    struct position_vector *v;
    char name[40];

    for (unsigned c = 0; c < sizeof calls / sizeof *calls; c++) {
        /* every combination of zero and nonzero angles, then zero words with nonzero next words (retail tests the
         * dword), one at a time and all three */
        for (unsigned bits = 0; bits < 12; bits++) {
            snprintf(name, sizeof name, bits < 8 ? "%s-angles-%u" : "%s-next-%u", calls[c].name, bits < 8 ? bits : bits - 8);
            v = position_add_turned(name, calls[c].kind);
            v->turned.map = calls[c].map, v->turned.shadow = calls[c].shadow;
            for (unsigned i = 0; i < 3; i++) {
                if (bits < 8 && !(bits >> i & 1))
                    v->turned.angle[i] = 0;
                if (bits >= 8) {
                    v->turned.angle[i] = 0;
                    v->turned.next[i] = bits - 8 == i || bits == 11 ? (uint16_t)(0x0101 * (i + 1)) : 0;
                }
            }
        }
    }
    for (unsigned r = 0; r < sizeof runs / sizeof *runs; r++)
        for (unsigned n = 0; n < sizeof nests / sizeof *nests; n++) {
            snprintf(name, sizeof name, "%s-nest-%s", runs[r].name, nests[n]);
            v = position_add_turned(name, runs[r].kind);
            v->turned.map = runs[r].map, v->turned.shadow = runs[r].shadow;
            v->turned.nested = (uint8_t)n;
        }
    for (unsigned s = 0; s < 2; s++)
        for (unsigned i = 0; i < sizeof shifts / sizeof *shifts; i++) {
            snprintf(name, sizeof name, "%s-shift-%u", s ? "shadow46" : "call46", shifts[i]);
            v = position_add_turned(name, POS_MOVED_CALL);
            v->turned.shadow = v->turned.map = (uint16_t)s;
            v->turned.shift = shifts[i];
        }
    for (unsigned s = 0; s < 2; s++) {   /* 0x46: the variables added, and the variables that are the angles themselves */
        for (unsigned i = 0; i < 2; i++) {
            snprintf(name, sizeof name, "%s-%s", s ? "shadow46" : "call46", i ? "overlap" : "variables");
            v = position_add_turned(name, POS_MOVED_CALL);
            v->turned.shadow = v->turned.map = (uint16_t)s;
            v->turned.overlap = (uint8_t)i;
            v->turned.var[0] = 0x0111, v->turned.var[1] = 0xf222, v->turned.var[2] = 0x0333;
        }
        /* pitch and heading words that cancel their variables: the OR of the words is 0 with nonzero next words */
        v = position_add_turned(s ? "shadow46-cancel" : "call46-cancel", POS_MOVED_CALL);
        v->turned.shadow = v->turned.map = (uint16_t)s;
        for (unsigned i = 0; i < 3; i++)
            v->turned.var[i] = (uint16_t)-v->turned.angle[i], v->turned.next[i] = 0x0055;
    }
    /* a record four bytes below the angles: retail's 0x3b reads each word after the store before it, 0x41 and 0x4a
     * read all three first */
    for (unsigned i = 0; i < 4; i++) {
        static const char *const names[4] = { "call3b-overlap", "call3b-map-overlap", "shadow41-overlap",
                                              "shadow4a-overlap" };
        static const uint8_t kinds[4] = { POS_TURNED_VAR, POS_TURNED_VAR, POS_OBJECT_SHADOW, POS_SHADOW_RUN };

        v = position_add_turned(names[i], kinds[i]);
        v->turned.overlap = 1;
        v->turned.map = i == 1;
        v->turned.angle[0] = 0x0100, v->turned.angle[1] = 0x0200, v->turned.angle[2] = 0x0300;
    }
    for (unsigned i = 0; i < 2; i++) {
        v = position_add_turned(i ? "call3b-unmapped" : "call3b-context", POS_TURNED_VAR);
        v->turned.context = (uint8_t)(i + 1);
    }
    for (unsigned s = 0; s < 2; s++)     /* the doubled sums past a word both ways, at a turn of an eighth */
        for (unsigned i = 0; i < 2; i++) {
            snprintf(name, sizeof name, "%s-saturate-%s", s ? "shadow46" : "call33", i ? "low" : "high");
            v = position_add_turned(name, s ? POS_MOVED_CALL : POS_TURNED_CALL);
            v->turned.shadow = v->turned.map = (uint16_t)s;
            v->turned.angle[0] = 0x2000, v->turned.angle[1] = 0xe000, v->turned.angle[2] = 0x2000;
            for (unsigned j = 0; j < 9; j++)
                v->turned.view[j] = v->turned.light[j] = i ? 0x8000 : 0x7fff;
        }
    for (unsigned s = 0; s < 2; s++) {
        uint8_t kind = s ? POS_MOVED_CALL : POS_OBJECT_SHADOW;
        static const struct { const char *name; uint32_t vector[3]; uint16_t angle; } vec[] = {
            {"zero", {0, 0, 0}, 0x1200},                                  /* as retail's never-seeded vector is */
            {"magnitude", {0x80000000u, 0x80000000u, 0x80000000u}, 0x4000},
            {"magnitude-back", {0x80000000u, 0x7fffffffu, 0x80000001u}, 0xc000},
            {"wrap", {0x7fffffffu, 0x7fffffffu, 0x80000000u}, 0xe000},
        };

        for (unsigned i = 0; i < sizeof vec / sizeof *vec; i++) {
            snprintf(name, sizeof name, "%s-vector-%s", s ? "shadow46" : "shadow41", vec[i].name);
            v = position_add_turned(name, kind);
            v->turned.shadow = v->turned.map = (uint16_t)s;
            for (unsigned j = 0; j < 3; j++)
                v->turned.vector[j] = vec[i].vector[j], v->turned.angle[j] = vec[i].angle;
        }
        /* nothing puts the vector back: a second call turns what the first left */
        v = position_add_turned(s ? "shadow46-vector-twice" : "shadow41-vector-twice", kind);
        v->turned.shadow = v->turned.map = (uint16_t)s;
        v->repeat = 2;
    }
    for (unsigned bits = 0; bits < 8; bits++) {
        snprintf(name, sizeof name, "ground-state-%u", bits);
        v = position_add_turned(name, POS_GROUND);
        v->turned.map = bits & 1, v->turned.shadow = bits >> 1 & 1, v->turned.scaled = bits >> 2 & 1;
    }
    {
        static const struct { const char *name; uint16_t point[3], sun[3], shadow, scaled; } ground[] = {
            {"ground-sun-zero", {0x0100, 0x0200, 0x0300}, {0x1000, 0, 0xf000}, 0, 0},     /* the repaired divide */
            {"ground-sun-zero-rise", {0x0100, 0xfe00, 0x0300}, {0x1000, 0, 0xf000}, 0, 0},
            {"ground-clamp-high-low", {0x7000, 0x7fff, 0x9000}, {0x7fff, 0xff00, 0x8000}, 0, 0},
            {"ground-clamp-low-high", {0x9000, 0x7fff, 0x7000}, {0x8000, 0xff00, 0x7fff}, 0, 0},
            {"ground-clamp-edge", {0x7fff, 0, 0x8001}, {0x1000, 0xc000, 0x1000}, 0, 0},
            {"ground-below-edge", {0x8000, 0, 0x8000}, {0x1000, 0xc000, 0x1000}, 0, 0},   /* -0x8000 comes to -0x7fff */
            {"ground-zero", {0, 0, 0}, {0x1000, 0xc000, 0x1000}, 1, 1},                   /* a zero result, compared */
            {"ground-truncate", {0x0100, 0x0101, 0xff00}, {0x0333, 0xc001, 0xfccd}, 0, 1},
        };

        for (unsigned i = 0; i < sizeof ground / sizeof *ground; i++) {
            v = position_add_turned(ground[i].name, POS_GROUND);
            v->turned.map = 1, v->turned.shadow = ground[i].shadow, v->turned.scaled = ground[i].scaled;
            for (unsigned j = 0; j < 3; j++)
                v->turned.move[j] = ground[i].point[j], v->turned.sun[j] = ground[i].sun[j];
        }
    }
    {
        /* 0x40, and 0x82 where own is set.  alt less ground is the height: its dword at bit 8 over 8 plus 0x100 stops
         * past 0x1fff (0xf800; 0xf7f8 is stored and then stopped by the second test), its word at bit 8 within 0x2400
         * of 0x7fff stops too (0x5c00; 0x5bff goes on) */
        static const struct { const char *name; uint8_t own; uint16_t scaled, g11b4, height; uint16_t sun_y;
                              uint64_t lat, lon, alt, ground; } shadow[] = {
            {"shadow40-plain", 0, 0, 1, 0x8765, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x345678, 0x1234},
            {"shadow40-gate-global", 0, 0, 0, 0x8765, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x345678, 0x1234},
            {"shadow40-gate-height", 0, 0, 1, 0, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x345678, 0x1234},
            {"shadow40-gates-passed", 0, 1, 0, 0, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x345678, 0x1234},
            {"shadow40-sun-zero", 0, 0, 1, 1, 0, 0x00002d123456ull, 0x000001234567ull, 0x345678, 0x1234},
            {"shadow40-sun-zero-below", 0, 0, 1, 1, 0, 0x00002d123456ull, 0x000001234567ull, 0x1234, 0x345678},
            {"shadow40-lat-borrow", 0, 0, 1, 1, 0x3f00, 0x000100000001ull, 0x000001234567ull, 0x345678, 0x1234},
            {"shadow40-lon-borrow", 0, 0, 1, 1, 0x3f00, 0x00002d123456ull, 0x000100000001ull, 0x345678, 0x1234},
            {"shadow40-lon-wrap", 0, 0, 1, 1, 0x3f00, 0, 0, 0x345678, 0x1234},
            {"shadow40-alt-borrow", 0, 0, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x000000010000ull, 1},
            {"shadow40-low-dword", 0, 0, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x001200345678ull, 0x1234},
            {"shadow40-low-sign", 0, 0, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x000090000000ull, 0},
            {"shadow40-far-1fff", 0, 1, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0xf7f800, 0},
            {"shadow40-far-2000", 0, 1, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0xf80000, 0},
            {"shadow40-fade-2400", 0, 1, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x5bff00, 0},
            {"shadow40-fade-23ff", 0, 1, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x5c0000, 0},
            {"shadow82-plain", 1, 0, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x345678, 0x1234},
            {"shadow82-scaled", 1, 1, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x345678, 0x1234},
            {"shadow82-stopped", 1, 1, 1, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x5c0000, 0},
            {"shadow82-gate", 1, 0, 0, 1, 0xc100, 0x00002d123456ull, 0x000001234567ull, 0x345678, 0x1234},
        };

        for (unsigned i = 0; i < sizeof shadow / sizeof *shadow; i++) {
            v = position_add_turned(shadow[i].name, shadow[i].own ? POS_OWN_SHADOW : POS_SHADOW);
            v->turned.scaled = shadow[i].scaled, v->turned.g11b4 = shadow[i].g11b4;
            v->turned.height = shadow[i].height, v->turned.sun[1] = shadow[i].sun_y;
            v->other[0] = shadow[i].lat, v->other[1] = shadow[i].lon, v->other[2] = shadow[i].alt;
            v->turned.ground = shadow[i].ground;
        }
    }
    for (unsigned i = 0; i < 8; i++) {
        static const char *const names[8] = { "shadow41-gate-global", "shadow41-gate-height", "shadow41-gate-fa",
                                              "shadow41-gate-fb", "shadow4a-gate-390", "shadow4a-gate-28c",
                                              "shadow4a-gate-116e", "shadow4a-gate-116e-high" };

        v = position_add_turned(names[i], i < 4 ? POS_OBJECT_SHADOW : POS_SHADOW_RUN);
        switch (i) {
        case 0: v->turned.g11b4 = 0; break;
        case 1: v->turned.height = 0; break;
        case 2: v->turned.ge8a = 0xfa; break;
        case 3: v->turned.ge8a = 0xfb; break;
        case 4: v->turned.g390 = 1; break;
        case 5: v->turned.g28c = 0; break;
        case 6: v->turned.g116e = 2; break;
        case 7: v->turned.g116e = 4; break;
        }
    }
    for (unsigned i = 0; i < 3; i++) {   /* the light through a matrix of no turn: y - 1 at -0x401, equal at -0x400 */
        static const char *const names[3] = { "shadow4a-sun-fbff", "shadow4a-sun-fc00", "shadow4a-turned" };

        v = position_add_turned(names[i], POS_SHADOW_RUN);
        if (i < 2)      /* the program that must not run would leave its marks (NEST_SCRIBBLE) */
            v->turned.move[1] = i ? 0xfc00 : 0xfbff, v->turned.nested = i ? NEST_SCRIBBLE : NEST_RECORD;
        else
            v->turned.angle[0] = 0x0300, v->turned.angle[1] = 0x0500, v->turned.angle[2] = 0x3400;
    }
}

static void position_build_round1(void)
{
    struct position_vector *v = position_add_turned("call33-cofactors", POS_TURNED_CALL);

    v->turned.nested = NEST_COFACTORS;
    v = position_add_turned("call33-scratch-overlap", POS_TURNED_CALL);
    v->turned.overlap = 2;
}

#include "g3d_position_strips.inc"
#include "g3d_position_buildings.inc"
static void position_build_grids(void);
static void position_build_optiles(void);
static void position_setup_grid(const struct position_vector *v);
static void position_grid_state(void);
static int position_grid_stops(uint32_t at);
void position_walk(void);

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
    position_build_turned();
    position_build_round1();
    position_build_strips();
    position_build_buildings();
    position_build_grids();
    position_build_optiles();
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
    /* g2p (recorded for the g2p kinds only): the turned calls and their stages, the shadows, the ground projection and
     * the interpreter's entry */
    POSITION_TRAP(0x206eefe0), POSITION_TRAP(0x206ef013), POSITION_TRAP(0x206ef03b), POSITION_TRAP(0x206efdf4),
    POSITION_TRAP(0x206efe2c), POSITION_TRAP(0x206efe72), POSITION_TRAP(0x206efe9a), POSITION_TRAP(0x206efe9b),
    POSITION_TRAP(0x206effb0), POSITION_TRAP(0x206effef), POSITION_TRAP(0x206ef162), POSITION_TRAP(0x206ef1e0),
    POSITION_TRAP(0x206ef25e), POSITION_TRAP(0x206ef32e), POSITION_TRAP(0x206ef3f1), POSITION_TRAP(0x206ef4b4),
    POSITION_TRAP(0x206ef577), POSITION_TRAP(0x206ef63a), POSITION_TRAP(0x206ef6fd), POSITION_TRAP(0x206ef7c0),
    POSITION_TRAP(0x206ef9d1), POSITION_TRAP(0x206efbe2), POSITION_TRAP(0x206efdf3), POSITION_TRAP(0x206ef3b5),
    POSITION_TRAP(0x206ef478), POSITION_TRAP(0x206ef53b), POSITION_TRAP(0x206ef5fe), POSITION_TRAP(0x206ef6c1),
    POSITION_TRAP(0x206ef784), POSITION_TRAP(0x206ef8c3), POSITION_TRAP(0x206efad4), POSITION_TRAP(0x206efce5),
    POSITION_TRAP(0x206ef024), POSITION_TRAP(0x206ef029), POSITION_TRAP(0x206efe83), POSITION_TRAP(0x206efe88),
    POSITION_TRAP(0x206effd8), POSITION_TRAP(0x206effdd), POSITION_TRAP(0x206e7581), POSITION_TRAP(0x206e7586),
    POSITION_TRAP(0x206e7faa), POSITION_TRAP(0x206e7faf), POSITION_TRAP(0x206e8917), POSITION_TRAP(0x206e891c),
    POSITION_TRAP(0x206e25c0), POSITION_TRAP(0x206e7047), POSITION_TRAP(0x206e706d), POSITION_TRAP(0x206e708f),
    POSITION_TRAP(0x206e70be), POSITION_TRAP(0x206e70da), POSITION_TRAP(0x206e70f3), POSITION_TRAP(0x206e70f5),
    POSITION_TRAP(0x206e71d4), POSITION_TRAP(0x206e897f), POSITION_TRAP(0x206e89b3), POSITION_TRAP(0x206e723f),
    POSITION_TRAP(0x206e7296), POSITION_TRAP(0x206e72f4), POSITION_TRAP(0x206e7310), POSITION_TRAP(0x206e7334),
    POSITION_TRAP(0x206e736c), POSITION_TRAP(0x206e7390), POSITION_TRAP(0x206e73c2), POSITION_TRAP(0x206e73e2),
    POSITION_TRAP(0x206e73f8), POSITION_TRAP(0x206e7400), POSITION_TRAP(0x206e8bda), POSITION_TRAP(0x206e8c09),
    POSITION_TRAP(0x206e8c0e), POSITION_TRAP(0x206e8c21), POSITION_TRAP(0x206e747f), POSITION_TRAP(0x206e74fc),
    POSITION_TRAP(0x206e755a), POSITION_TRAP(0x206e75cb), POSITION_TRAP(0x206e75d3), POSITION_TRAP(0x206e7693),
    POSITION_TRAP(0x206e787b), POSITION_TRAP(0x206e7a63), POSITION_TRAP(0x206e7c4b), POSITION_TRAP(0x206e77ed),
    POSITION_TRAP(0x206e79d5), POSITION_TRAP(0x206e7bbd), POSITION_TRAP(0x206e7dce), POSITION_TRAP(0x206e7e6a),
    POSITION_TRAP(0x206e7f8d), POSITION_TRAP(0x206e802f), POSITION_TRAP(0x206e8030), POSITION_TRAP(0x206e80ea),
    POSITION_TRAP(0x206e82ee), POSITION_TRAP(0x206e84f2), POSITION_TRAP(0x206e86f6), POSITION_TRAP(0x206e81e0),
    POSITION_TRAP(0x206e83e4), POSITION_TRAP(0x206e85e8), POSITION_TRAP(0x206e87d1), POSITION_TRAP(0x206e8869),
    POSITION_TRAP(0x206e88d4), POSITION_TRAP(0x206e8905), POSITION_TRAP(0x206e8922), POSITION_TRAP(0x206e8977),
    /* g2q1: the strips, their marks and the sized lights */
    POSITION_TRAP(0x206f4820), POSITION_TRAP(0x206f4882), POSITION_TRAP(0x206f4888), POSITION_TRAP(0x206f48be),
    POSITION_TRAP(0x206f48f0), POSITION_TRAP(0x206f495b), POSITION_TRAP(0x206f4983), POSITION_TRAP(0x206f49f5),
    POSITION_TRAP(0x206f4a34), POSITION_TRAP(0x206f4a7e), POSITION_TRAP(0x206f4ab3), POSITION_TRAP(0x206f4ab9),
    POSITION_TRAP(0x206f4ac8), POSITION_TRAP(0x206f4b1c), POSITION_TRAP(0x206f4b26), POSITION_TRAP(0x206f4c0c),
    POSITION_TRAP(0x206f4cb8), POSITION_TRAP(0x206f4d27), POSITION_TRAP(0x206f4d45), POSITION_TRAP(0x206f4dee),
    POSITION_TRAP(0x206f4df9), POSITION_TRAP(0x206f4e09), POSITION_TRAP(0x206f4e0e), POSITION_TRAP(0x206f4e3c),
    POSITION_TRAP(0x206f4ea3), POSITION_TRAP(0x206f4ea8), POSITION_TRAP(0x206f4ede), POSITION_TRAP(0x206f4efc),
    POSITION_TRAP(0x206f4f06), POSITION_TRAP(0x206f4f75), POSITION_TRAP(0x206f4fab), POSITION_TRAP(0x206f4fb4),
    POSITION_TRAP(0x206f4fe8), POSITION_TRAP(0x206f4ff0), POSITION_TRAP(0x206f50b2), POSITION_TRAP(0x206f50c9),
    POSITION_TRAP(0x206f50d6), POSITION_TRAP(0x206f50db), POSITION_TRAP(0x206f50e8), POSITION_TRAP(0x206f50f6),
    POSITION_TRAP(0x206f5141), POSITION_TRAP(0x206f5147),
    /* g2q2: the kinds, the colours, the bodies and the templates' runs */
    POSITION_TRAP(0x206e97d6), POSITION_TRAP(0x206e9801), POSITION_TRAP(0x206e9815), POSITION_TRAP(0x206e9850),
    POSITION_TRAP(0x206e9855), POSITION_TRAP(0x206e9887), POSITION_TRAP(0x206e9888), POSITION_TRAP(0x206e98a2),
    POSITION_TRAP(0x206e98bc), POSITION_TRAP(0x206e98d6), POSITION_TRAP(0x206f5200), POSITION_TRAP(0x206f5a30),
    POSITION_TRAP(0x206f6290), POSITION_TRAP(0x206f6b00), POSITION_TRAP(0x206f5a0c), POSITION_TRAP(0x206f5a11),
    POSITION_TRAP(0x206f626c), POSITION_TRAP(0x206f6271), POSITION_TRAP(0x206f6adc), POSITION_TRAP(0x206f6ae1),
    POSITION_TRAP(0x206f7930), POSITION_TRAP(0x206f7935),
    /* g2r1: the skip, the vertex loop, the tile's count, and the cells' and vertices' addresses before they are read */
    POSITION_TRAP(0x206e93dc), POSITION_TRAP(0x206e948e), POSITION_TRAP(0x206ea68c), POSITION_TRAP(0x206e9573),
    POSITION_TRAP(0x206e9674), POSITION_TRAP(0x206e9f0c), POSITION_TRAP(0x206ea067), POSITION_TRAP(0x206ea3b4),
    POSITION_TRAP(0x206ea460),
    /* g2r2: 0x3d after its operand, the texture's name, round each of the four nested runs, and the kind after the tile */
    POSITION_TRAP(0x206ea98b), POSITION_TRAP(0x206ea9f1), POSITION_TRAP(0x206eaaff), POSITION_TRAP(0x206eab20),
    POSITION_TRAP(0x206eab6f), POSITION_TRAP(0x206eab8c), POSITION_TRAP(0x206eabd2), POSITION_TRAP(0x206eabef),
    POSITION_TRAP(0x206eadfb), POSITION_TRAP(0x206eae16), POSITION_TRAP(0x206eae82),
    /* UTIL +0x2c, +0x48, +0x4c entries, filled in at setup: keyed by the CD call site their arguments name */
    POSITION_TRAP(0), POSITION_TRAP(0), POSITION_TRAP(0),
    /* UTIL +0x40 and WINDOW +0x2c, for the g2p kinds */
    POSITION_TRAP(0), POSITION_TRAP(0),
    /* UTIL +0x3c and +0x1c and HG2D +0x84, for the g2q1 kinds */
    POSITION_TRAP(0), POSITION_TRAP(0), POSITION_TRAP(0),
};
#define POSITION_TRAPS (sizeof position_traps / sizeof *position_traps)
#define POSITION_UTIL (POSITION_TRAPS - 8)

/* The live registers at each g2p trap: what the CD's code goes on to read there, as a mask of dwords (bit n: register
 * n of eax ebx ecx edx esi edi ebp) and one of words.  Our notes name the typed values they pass in those places; the
 * mask of what a note passed is recorded beside them, so a value that was never captured is not a zero that was. */
#define LIVE_A 1u
#define LIVE_B 2u
#define LIVE_C 4u
#define LIVE_D 8u
#define LIVE_S 16u
#define LIVE_I 32u
#define LIVE_P 64u
#define LIVE_POINT (LIVE_A | LIVE_B | LIVE_D)
#define LIVE_OPERANDS (LIVE_A | LIVE_B | LIVE_C | LIVE_D | LIVE_S)
static const struct { uint32_t address; uint8_t dwords, words; } position_live[] = {
    {0x206eefe0, LIVE_S, 0}, {0x206ef013, 0, 0}, {0x206ef03b, 0, 0}, {0x206efdf4, LIVE_S, 0}, {0x206efe2c, LIVE_B, 0},
    {0x206efe72, 0, 0}, {0x206efe9a, 0, 0}, {0x206efe9b, LIVE_S, 0}, {0x206effb0, LIVE_I, 0}, {0x206effef, 0, 0},
    {0x206ef162, LIVE_A, 0}, {0x206eb5e1, 0, 0} /* 0x206ef162 as 0x206eb5dc calls it: eax is not a target there */, {0x206ef1e0, 0, 0}, {0x206ef25e, 0, 0}, {0x206ef32e, LIVE_I, 0}, {0x206ef3f1, LIVE_I, 0},
    {0x206ef4b4, LIVE_I, 0}, {0x206ef577, LIVE_I, 0}, {0x206ef63a, LIVE_I, 0}, {0x206ef6fd, LIVE_I, 0},
    {0x206ef7c0, LIVE_I, 0}, {0x206ef9d1, LIVE_I, 0}, {0x206efbe2, LIVE_I, 0}, {0x206efdf3, 0, 0}, {0x206ef3b5, 0, 0},
    {0x206ef478, 0, 0}, {0x206ef53b, 0, 0}, {0x206ef5fe, 0, 0}, {0x206ef6c1, 0, 0}, {0x206ef784, 0, 0},
    {0x206ef8c3, 0, 0}, {0x206efad4, 0, 0}, {0x206efce5, 0, 0}, {0x206ef024, LIVE_I, 0}, {0x206ef029, 0, 0},
    {0x206efe83, LIVE_I, 0}, {0x206efe88, 0, 0}, {0x206effd8, LIVE_I, 0}, {0x206effdd, 0, 0}, {0x206e7581, LIVE_I, 0},
    {0x206e7586, 0, 0}, {0x206e7faa, LIVE_I, 0}, {0x206e7faf, 0, 0}, {0x206e8917, LIVE_I, 0}, {0x206e891c, 0, 0},
    {0x206e25c0, LIVE_I, 0}, {0x206e7047, 0, LIVE_POINT}, {0x206e706d, 0, LIVE_POINT},
    {0x206e708f, LIVE_A | LIVE_C, 0}, {0x206e70be, LIVE_A | LIVE_P, 0}, {0x206e70da, 0, LIVE_C | LIVE_P},
    {0x206e70f3, 0, LIVE_POINT}, {0x206e70f5, 0, LIVE_POINT}, {0x206e71d4, 0, LIVE_POINT},
    {0x206e897f, 0, LIVE_POINT}, {0x206e89b3, 0, LIVE_POINT}, {0x206e723f, LIVE_S, 0}, {0x206e7296, LIVE_B, 0},
    {0x206e72f4, 0, 0}, {0x206e7310, LIVE_A, 0}, {0x206e7334, LIVE_A, 0}, {0x206e736c, 0, 0}, {0x206e7390, 0, 0},
    {0x206e73c2, 0, LIVE_A}, {0x206e73e2, 0, LIVE_A}, {0x206e73f8, 0, 0}, {0x206e7400, 0, 0}, {0x206e8bda, LIVE_S, 0},
    {0x206e8c09, LIVE_S, 0}, {0x206e8c0e, 0, 0}, {0x206e8c21, 0, 0}, {0x206e747f, LIVE_S, 0}, {0x206e74fc, LIVE_B, 0},
    {0x206e755a, 0, 0}, {0x206e75cb, 0, 0}, {0x206e75d3, 0, 0}, {0x206e7693, 0, 0}, {0x206e787b, 0, 0},
    {0x206e7a63, 0, 0}, {0x206e7c4b, 0, 0}, {0x206e77ed, 0, 0}, {0x206e79d5, 0, 0}, {0x206e7bbd, 0, 0},
    {0x206e7dce, LIVE_S, 0}, {0x206e7e6a, 0, LIVE_POINT}, {0x206e7f8d, 0, 0}, {0x206e802f, 0, 0}, {0x206e8030, 0, 0},
    {0x206e80ea, LIVE_I, 0}, {0x206e82ee, LIVE_I, 0}, {0x206e84f2, LIVE_I, 0}, {0x206e86f6, 0, 0}, {0x206e81e0, 0, 0},
    {0x206e83e4, 0, 0}, {0x206e85e8, 0, 0}, {0x206e87d1, LIVE_S, 0}, {0x206e8869, LIVE_B, 0},
    {0x206e88d4, 0, LIVE_POINT}, {0x206e8905, 0, LIVE_B}, {0x206e8922, 0, 0}, {0x206e8977, 0, 0},
    /* g2q1.  4b1c: table_line's two indices.  4dee, 4ea3, 50b2, 50c9 and 50e8: a divide's operands.  4fab: the point in
     * registers, which ours passes by value where the CD's routine reads the image, and the count over the call. */
    {0x206f4820, LIVE_S, 0}, {0x206f4882, 0, LIVE_A}, {0x206f4888, LIVE_S, 0}, {0x206f48be, 0, 0}, {0x206f48f0, 0, 0},
    {0x206f495b, 0, LIVE_A}, {0x206f4983, 0, LIVE_A}, {0x206f49f5, 0, 0}, {0x206f4a34, LIVE_A, 0},
    {0x206f4a7e, LIVE_A, 0}, {0x206f4ab3, LIVE_A | LIVE_D, 0}, {0x206f4ab9, LIVE_A, 0}, {0x206f4ac8, 0, 0},
    {0x206f4b1c, LIVE_A | LIVE_B, 0}, {0x206f4b26, 0, 0}, {0x206f4c0c, 0, 0}, {0x206f4cb8, 0, 0}, {0x206f4d27, 0, 0},
    {0x206f4d45, 0, 0}, {0x206f4dee, 0, LIVE_POINT}, {0x206f4df9, 0, 0}, {0x206f4e09, LIVE_C | LIVE_I, 0},
    {0x206f4e0e, 0, 0}, {0x206f4e3c, 0, 0}, {0x206f4ea3, 0, LIVE_POINT}, {0x206f4ea8, 0, LIVE_A}, {0x206f4ede, LIVE_S, 0},
    {0x206f4efc, 0, 0}, {0x206f4f06, 0, LIVE_A | LIVE_B | LIVE_C}, {0x206f4f75, LIVE_C, 0},
    {0x206f4fab, LIVE_POINT | LIVE_C, 0}, {0x206f4fb4, LIVE_S, 0}, {0x206f4fe8, 0, 0}, {0x206f4ff0, LIVE_S, 0},
    {0x206f50b2, 0, LIVE_A | LIVE_D | LIVE_P}, {0x206f50c9, 0, LIVE_A | LIVE_D | LIVE_P},
    {0x206f50d6, LIVE_S, LIVE_B | LIVE_C}, {0x206f50db, 0, LIVE_P}, {0x206f50e8, 0, LIVE_A | LIVE_D | LIVE_P},
    {0x206f50f6, 0, LIVE_A}, {0x206f5141, 0, 0}, {0x206f5147, 0, 0},
    /* g2q2.  The operands by value where the CD has them in registers, and the EDI that goes to a program. */
    {0x206e9888, LIVE_I, LIVE_OPERANDS}, {0x206e98a2, LIVE_I, LIVE_OPERANDS}, {0x206e98bc, LIVE_I, LIVE_OPERANDS},
    {0x206e98d6, LIVE_I, LIVE_OPERANDS}, {0x206e97d6, LIVE_I, LIVE_OPERANDS}, {0x206e9801, 0, 0}, {0x206e9815, 0, 0},
    {0x206e9850, LIVE_I, 0}, {0x206e9855, 0, 0}, {0x206e9887, 0, 0},
    {0x206f5200, 0, LIVE_OPERANDS | LIVE_I}, {0x206f5a30, 0, LIVE_OPERANDS | LIVE_I},
    {0x206f6290, 0, LIVE_OPERANDS | LIVE_I}, {0x206f6b00, 0, LIVE_OPERANDS | LIVE_I},
    {0x206f5a0c, LIVE_I, 0}, {0x206f5a11, 0, 0}, {0x206f626c, LIVE_I, 0}, {0x206f6271, 0, 0},
    {0x206f6adc, LIVE_I, 0}, {0x206f6ae1, 0, 0}, {0x206f7930, LIVE_I, 0}, {0x206f7935, 0, 0},
    /* g2r1 */
    {0x206e93dc, LIVE_S, 0}, {0x206e948e, LIVE_S | LIVE_I, LIVE_A | LIVE_D}, {0x206ea68c, 0, LIVE_A},
    {0x206e9573, LIVE_A, 0}, {0x206e9674, LIVE_A, 0}, {0x206e9f0c, LIVE_A, 0}, {0x206ea067, LIVE_A, 0},
    {0x206ea3b4, LIVE_A, 0}, {0x206ea460, LIVE_A, 0},
    /* g2r2: the name's address; the registers the four programs enter with (EDI the last corner tested, or GLOBAL);
     * the kind (AL only) */
    {0x206ea98b, 0, 0}, {0x206ea9f1, LIVE_A, 0},
    {0x206eaaff, LIVE_B | LIVE_C | LIVE_D | LIVE_I | LIVE_P, 0}, {0x206eab20, 0, 0},
    {0x206eab6f, LIVE_B | LIVE_C | LIVE_D | LIVE_I | LIVE_P, 0}, {0x206eab8c, 0, 0},
    {0x206eabd2, LIVE_B | LIVE_C | LIVE_D | LIVE_I | LIVE_P, 0}, {0x206eabef, 0, 0},
    {0x206eadfb, LIVE_B | LIVE_C | LIVE_D | LIVE_I | LIVE_P, 0}, {0x206eae16, 0, 0},
    {0x206eae82, 0, LIVE_A},
};

static const struct position_vector *position_vector;
static uint8_t *position_memory, *position_base, *position_g, *position_record, *position_pc, *position_model;
static uint8_t *position_active;        /* the GLOBAL a vector starts with: position_g, or in the image (overlap 2) */
static unsigned position_placement, position_records, position_faults;
static struct { char trap[8]; unsigned count; } position_seen[160];   /* occurrences per trap within a vector */
static unsigned position_seen_count;
static struct flat_trap *position_pending;
static uint32_t *position_modeled[7];   /* ours: eax ebx ecx edx esi edi ebp */
static uint8_t *position_st0;
static uint32_t *position_vertex;
static uint32_t *position_captured;     /* ours: position_vertex holds a g2p call's typed return */

#define POSITION_G2 0x8000u          /* the second GLOBAL, NEST_SWAP's */
#define POSITION_TYPED 0x100u        /* a g2p record: the live registers and their validity */
#define POSITION_FOUR 0x200u         /* four stack arguments */

/* Whether register `index` at a trap holds an address.  Every other value is compared raw: a wrong number that happens to
 * lie in the image must not pass for an address.  At the inherited traps, the registers that hold an image address in the
 * CD's runs; at the g2p ones the counter, the destination, records and call targets. */
static int position_address(const char *trap, unsigned index, int live)
{
    static const struct { const char *trap; uint8_t registers; } inherited[] = {
        {"5eec", LIVE_A}, {"686c", LIVE_A | LIVE_S}, {"68e9", LIVE_S}, {"690b", LIVE_S}, {"6916", LIVE_S},
        {"6937", LIVE_S}, {"6942", LIVE_S}, {"6949", LIVE_S}, {"end", LIVE_I},
    };

    if (live && position_vector->kind >= POS_STRIP)
        return index == 4 || index == 5 || (index == 0 && !strcmp(trap, "ea9f1"));
    if (live)
        return index == 1 || index == 4 || index == 5 || (index == 0 && !strcmp(trap, "ef162"));
    for (unsigned i = 0; i < sizeof inherited / sizeof *inherited; i++)
        if (!strcmp(trap, inherited[i].trap))
            return inherited[i].registers >> index & 1;
    return 0;
}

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

static int position_typed_kind(void)
{
    return position_vector && position_vector->kind >= POS_TURNED_CALL;
}

/* An image pointer cell, as the CD's address: a side's own image would show otherwise. */
static void position_pointer(const char *field, uint32_t offset)
{
    printf(" %s=%08x", field, position_value(r32(cur->image + offset)));
}

/* The state the g2p routines read, write, keep and put back.  Either GLOBAL: a nested program can move it. */
static void position_turned_state(void)
{
    static const struct { const char *name; uint16_t at, bytes; } globals[] = {
        {"5c8", 0x5c8, 0xe}, {"b28", 0xb28, 0xe}, {"cdc", 0xcdc, 0xc}, {"ce8", 0xce8, 0x24}, {"dca", 0xdca, 2},
        {"832", 0x832, 2}, {"3a8", 0x3a8, 2}, {"394", 0x394, 4},
    };
    static const struct { const char *name; uint32_t at; uint8_t bytes; } images[] = {
        {"i912e", 0x12e, 6}, {"i91bd", 0x1bd, 2}, {"i91bf", 0x1bf, 0x18}, {"i91f3", 0x1f3, 0x20}, {"ifd204", 0x4204, 4},
        {"ifd8dd", 0x48dd, 0x2e},
    };
    char field[8];

    position_pointer("p9126", 0x126);
    position_pointer("p91b7", 0x1b7);
    position_pointer("p900c", 0xc);
    for (unsigned g = 0; g < 2; g++)
        for (unsigned i = 0; i < sizeof globals / sizeof *globals; i++) {
            snprintf(field, sizeof field, "%c%s", g ? 'h' : 'g', globals[i].name);
            /* +0xdca of a GLOBAL in the image is half a pointer of the opcode table, a side's own */
            position_bytes(field, (g || globals[i].at == 0xdca ? position_g : position_active) + g * POSITION_G2 +
                           globals[i].at, globals[i].bytes);
        }
    for (unsigned i = 0; i < sizeof images / sizeof *images; i++)
        position_bytes(images[i].name, cur->image + images[i].at, images[i].bytes);
}

static unsigned position_path;          /* g2q1: 1 once a segment was drawn as a line, 2 as a quad, until the next segment */
static int position_stopped;
static uint8_t position_image_before[IMAGE_SIZE], position_global_before[sizeof global];

/* The state the strip and light routines read and write: their cells, the point table, the line colour and shade, and what
 * HG2D was given so far (the stubs' transcript). */
static void position_strip_state(void)
{
    static const struct { const char *name; uint16_t at, bytes; } globals[] = {
        {"2ec", 0x2ec, 0xa}, {"394", 0x394, 4}, {"3c0", 0x3c0, 4}, {"cc2", 0xcc2, 2}, {"cc8", 0xcc8, 2}, {"1206", 0x1206, 2},
    };
    static const struct { const char *name; uint32_t at; uint8_t bytes; } images[] = {
        {"i90c0", 0xc0, 0x18}, {"i90f8", 0xf8, 0xc}, {"i911c", 0x11c, 0xa}, {"ifd19e", 0x419e, 2}, {"ifd1b8", 0x41b8, 8},
        {"ifd1d8", 0x41d8, 4}, {"ifd200", 0x4200, 2}, {"ifd204", 0x4204, 4}, {"ifd210", 0x4210, 0xc},
        {"id0aa0", 0x17aa0, 0x2c},
    };
    char field[8];

    printf(" path=%u", position_path);
    /* every other byte that is not what the setup left, wherever it is (the counter is p9126) */
    printf(" wimage=0");
    for (unsigned i = 0; i < IMAGE_SIZE; i++)
        if (cur->image[i] != position_image_before[i] && i - 0x126 >= 4 && i - 0x17aa0 >= 0x2c)
            printf("%05x%02x", i, cur->image[i]);
    printf(" wglobal=0");
    for (unsigned i = 0; i < sizeof global; i++)
        if (position_g[i] != position_global_before[i])
            printf("%04x%02x", i, position_g[i]);
    printf(" wwindow=0");
    for (unsigned i = 0; i < sizeof window_rec; i++)
        if (window_rec[i] != (i ? 0x5b : 0xdb))
            printf("%04x%02x", i, window_rec[i]);
    position_pointer("p9126", 0x126);
    for (unsigned i = 0; i < sizeof globals / sizeof *globals; i++) {
        snprintf(field, sizeof field, "g%s", globals[i].name);
        position_bytes(field, position_g + globals[i].at, globals[i].bytes);
    }
    for (unsigned i = 0; i < sizeof images / sizeof *images; i++)
        position_bytes(images[i].name, cur->image + images[i].at, images[i].bytes);
    /* on the linkage, what follows its first two points is a side's own pointers */
    position_bytes("table", (const uint8_t *)(uintptr_t)r32(cur->image + 0x12a), position_vector->strip.moved == 1 ? 0x20 : 0x60);
    printf(" draws=%08x drawn=%08x", cur->length, fnv((const uint8_t *)cur->transcript, cur->length));
}

static unsigned position_run_now;       /* g2q2: 1 in the colours' program, 2 in the template's, until the next instruction */
static uint8_t *position_moved, position_moved_before[sizeof global];   /* NEST_MOVE's copy of GLOBAL, as it was made */
static uint8_t position_template[0x370];
#define POSITION_TEMPLATES 0x17ad0u     /* 0x20710ad0: 0x200 for each box, 0x370 for the octagon */

/* The state the building routines read and write: the drawing state, GLOBAL's marks, the colours, the template that is
 * filled in, whatever else changed, and what HG2D was given. */
static void position_building_state(void)
{
    static const struct { const char *name; uint16_t at, bytes; } globals[] = {
        {"832", 0x832, 2}, {"c90", 0xc90, 2}, {"ca0", 0xca0, 2}, {"1174", 0x1174, 2},
    };
    static const struct { const char *name; uint32_t at; uint8_t bytes; } images[] = {
        {"i90f6", 0xf6, 2}, {"i9125", 0x125, 1}, {"i919c", 0x19c, 4}, {"i931a", 0x31a, 4},
    };
    unsigned kind = position_vector->building.kind;
    char field[8];

    printf(" run=%u wimage=0", position_run_now);
    for (unsigned i = 0; i < IMAGE_SIZE; i++)
        if (cur->image[i] != position_image_before[i] && i - 0x126 >= 4 && i - 0xc >= 4 &&
            i - (POSITION_TEMPLATES + 0x200 * kind) >= (kind == 3 ? 0x370u : 0x200u))
            printf("%05x%02x", i, cur->image[i]);
    printf(" wglobal=0");
    for (unsigned i = 0; i < sizeof global; i++)
        if (position_g[i] != position_global_before[i])
            printf("%04x%02x", i, position_g[i]);
    printf(" wmoved=0");
    for (unsigned i = 0; position_moved && i < sizeof global; i++)
        if (position_moved[i] != position_moved_before[i])
            printf("%04x%02x", i, position_moved[i]);
    printf(" wwindow=0");
    for (unsigned i = 0; i < sizeof window_rec; i++)
        if (window_rec[i] != (i ? 0x5b : 0xdb))
            printf("%04x%02x", i, window_rec[i]);
    position_pointer("p9126", 0x126);
    position_pointer("p900c", 0xc);
    for (unsigned i = 0; i < sizeof globals / sizeof *globals; i++) {
        snprintf(field, sizeof field, "g%s", globals[i].name);
        position_bytes(field, position_g + globals[i].at, globals[i].bytes);
    }
    for (unsigned i = 0; i < sizeof images / sizeof *images; i++)
        position_bytes(images[i].name, cur->image + images[i].at, images[i].bytes);
    memcpy(position_template, cur->image + POSITION_TEMPLATES + 0x200 * kind, sizeof position_template);
    for (unsigned i = 0; i + 4 <= sizeof position_template; i++)    /* the address in each 0x89 is a side's own */
        if (r32(retail.pristine + POSITION_TEMPLATES + 0x200 * kind + i) == 0x206f931a)
            w32(position_template + i, position_value(r32(position_template + i)));
    position_bytes("template", position_template, kind == 3 ? 0x370 : 0x200);
    printf(" draws=%08x drawn=%08x", cur->length, fnv((const uint8_t *)cur->transcript, cur->length));
}

/* One record: the seven registers, the control word, the image and GLOBAL cells the routines read and write.  At a g2p
 * trap the live registers only (position_live), with `valid`, the mask of those the note passed: the CD passes all. */
static void position_record_live(const char *trap, const uint32_t r[7], uint32_t esp, uint16_t cw,
                                 const uint8_t *st0, const uint32_t *stack, uint32_t dwords, uint32_t words,
                                 uint32_t valid)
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
    if (valid & POSITION_TYPED) {
        printf(" valid=%02x", valid & 0x7f);
        for (unsigned i = 0; i < 7; i++)
            if ((dwords | words) >> i & 1)
                printf(" l%s=%08x", names[i], !(dwords >> i & 1) ? r[i] & 0xffff :
                       position_address(trap, i, 1) ? position_value(r[i]) : r[i]);
    } else {
        for (unsigned i = 0; i < 7; i++)
            printf(" %s=%08x", names[i], position_address(trap, i, 0) ? position_value(r[i]) : r[i]);
    }
    printf(" cw=%04x", cw);
    if (st0)
        position_bytes("st0", st0, 10);
    if (stack) {
        /* pointers, but for the angle words, which are below any image */
        printf(" s1=%08x s2=%08x s3=%08x esp3=%u", position_value(stack[0]), position_value(stack[1]),
               position_value(stack[2]), esp & 3);
        if (valid & POSITION_FOUR)
            printf(" s4=%08x", position_value(stack[3]));
    }
    position_bytes("i917e", cur->image + 0x17e, 0x1c);
    position_bytes("i91f5", cur->image + 0x1f5, 0xa);
    if (!position_typed_kind())     /* 0x82 points the counter into the image: position_turned_state() */
        position_bytes("i9126", cur->image + 0x126, 4);
    position_bytes("ifd1c0", cur->image + 0x41c0, 0x18);
    position_bytes("ifd890", cur->image + 0x4890, 0x38);
    position_bytes("i207087f2", cur->image + 0xf7f2, 0x18);
    position_bytes("g2fc", position_g + 0x2fc, 0x20);
    position_bytes("gd4c", position_g + 0xd4c, 4);
    position_bytes("g5b0", position_g + 0x5b0, 0x18);
    if (position_vector && position_vector->kind >= POS_WALK) {
        position_grid_state();
    } else if (position_vector && position_vector->kind >= POS_BUILDING) {
        position_building_state();
    } else if (position_vector && position_vector->kind >= POS_STRIP) {
        position_strip_state();
    } else if (position_typed_kind()) {
        position_turned_state();
    } else if (position_vector && position_vector->kind >= POS_OBJECT) {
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
        position_record_live(trap, r, esp, cw, st0, stack, dwords, words, valid);
    }
#endif
}

static void position_record_regs(const char *trap, const uint32_t r[7], uint32_t esp, uint16_t cw,
                                 const uint8_t *st0, const uint32_t *stack)
{
    position_record_live(trap, r, esp, cw, st0, stack, 0, 0, 0);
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

static uint32_t *position_import_site;   /* ours: the CD address of the import call being made */

/* An import of a g2p routine, keyed by its call instruction: the CD's own return address, or the site our note set. */
static void position_import_event(unsigned slot, CONTEXT *c, uint32_t back)
{
    const uint32_t *stack = (const uint32_t *)(uintptr_t)(c->Esp + 4);
    static const uint32_t none[7];
    uint32_t words[4] = { stack[0], stack[1], stack[2], slot == 4 ? stack[3] : 0 }, at;
    char site[16];

    if (cur == &ours) {
        at = *position_import_site;
        *position_import_site = 0;       /* a call nobody announced is not the last one's */
    } else {
        at = back - (slot == 7 ? 6 : 3); /* call [eax+n], three bytes, or six past n = 0x7f; the CD's image is at its own address */
    }
    if (slot == 0 || slot == 4)          /* word arguments, pushed after sub esp,2 */
        words[0] &= 0xffff;
    if (slot == 4)
        words[1] &= 0xffff, words[2] &= 0xffff;
    if (slot == 5 || slot == 6)          /* two arguments, one argument */
        words[2] = 0, words[1] = slot == 5 ? words[1] : 0;
    if (slot == 7)                       /* a pointer and three words */
        words[1] &= 0xffff, words[2] &= 0xffff, words[3] = stack[3] & 0xffff;
    snprintf(site, sizeof site, "%x", at & 0xfffff);
    position_record_live(site, none, c->Esp, (uint16_t)c->FloatSave.ControlWord, NULL, words, 0, 0,
                         POSITION_TYPED | (slot == 4 || slot == 7 ? POSITION_FOUR : 0));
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
    if (slot > 2 || (slot == 0 && position_typed_kind() && position_vector->kind < POS_BUILDING)) {
        if (position_typed_kind() && position_vector->kind < POS_BUILDING)   /* a template's own calls are other slices' */
            position_import_event(slot, c, back);
        return;
    }
    if (cur == &ours)   /* the import bridge loads EAX/ECX/EDX; the rest of the model stays in its cells */
        r[1] = *position_modeled[1], r[4] = *position_modeled[4], r[5] = *position_modeled[5],
        r[6] = *position_modeled[6];
    if (slot == 0)      /* push bx after sub esp,2: only the word is the heading */
        words[0] &= 0xffff;
    snprintf(site, sizeof site, "%s", position_util_site(slot, stack));
    position_record_regs(site, r, c->Esp, (uint16_t)c->FloatSave.ControlWord, NULL, words);
}

static void position_event(uint32_t at, const uint32_t r[7], uint32_t esp, uint16_t cw, const uint8_t *st0, uint32_t valid)
{
    char trap[16];
    int strip = position_vector->kind == POS_STRIP || position_vector->kind == POS_EDGE;

    for (unsigned i = 0; i < sizeof position_live / sizeof *position_live; i++)
        if (at == position_live[i].address) {
            uint32_t dwords = position_live[i].dwords | (strip && at == 0x206e25c0 ? LIVE_C : 0);   /* the dashes' count */
            if (!position_typed_kind())
                return;        /* an inherited vector's path through a g2p routine: its keys stay as they were */
            if (cur == &retail && at == 0x206ef162 && *(const uint32_t *)(uintptr_t)esp == 0x206eb5e1) {
                position_event(0x206eb5e1, r, esp, cw, st0, valid);
                return;
            }
            if (cur == &retail)
                valid = dwords | position_live[i].words;
            valid &= dwords | position_live[i].words;     /* a note may pass more than this kind records */
            if (at == 0x206f48f0 || at == 0x206f4b1c || at == 0x206f4b26)
                position_path = at == 0x206f48f0 ? 0 : at == 0x206f4b1c ? 1 : 2;
            if (at == 0x206e9850)
                position_run_now = 1;
            if (at == 0x206f5a0c || at == 0x206f626c || at == 0x206f6adc || at == 0x206f7930)
                position_run_now = 2;
            snprintf(trap, sizeof trap, "%x", at & 0xfffff);
            position_record_live(trap, r, 0, cw, NULL, NULL, dwords, position_live[i].words, valid | POSITION_TYPED);
            return;
        }
    snprintf(trap, sizeof trap, "%x", at >> 16 == 0x206e ? at & 0xffff : at & 0xfffff);
    position_record_regs(trap, r, 0, cw, st0, NULL);
}

/* The observed build's notes: modeled registers, in the program observer's order. */
static void position_model_event(uint32_t at, uint32_t a, uint32_t c, uint32_t d,
                                 uint32_t b, uint32_t s, uint32_t i, uint32_t p)
{
    const uint32_t r[7] = { a, b, c, d, s, i, p };

    position_event(at, r, 0, position_cw(), at == 0x206e69bf ? position_st0 : NULL, 0);
    if (at == 0x206e99db && position_vector->kind == POS_BUILD)   /* these vectors stop at the call */
        fault_land();
}

/* The g2p notes: the typed values that stand for the live registers, and the mask of those passed. */
static void position_turned_event(uint32_t at, uint32_t valid, const uint32_t r[7])
{
    position_event(at, r, 0, position_cw(), NULL, valid & 0x7f);
    if (position_grid_stops(at)) {
        position_stopped = 1;
        fault_land();
    }
}

/* The native callback of a nested program's 0x8c: the CD calls it out of the program, ours through native_thunk. */
void position_native(void);
__asm__(".text\n_position_native:\n\tpushal\n\tmovl %esp, %eax\n\tpushl %eax\n\tcld\n\t"
        "call _position_native_event\n\taddl $4, %esp\n\tpopal\n\tret\n");
void position_native_event(const uint32_t *pushed);
void __attribute__((used)) position_native_event(const uint32_t *pushed)
{
    /* what the turned calls and shadows put back, then what a nested program changes for good */
    static const uint16_t kept[] = { 0x5c8, 0x5cc, 0x5d0, 0xb28, 0xb2c, 0xb30, 0xcdc, 0xce0, 0xce4, 0xce8, 0xcec, 0xcf0,
                                     0xcf4, 0xcf8, 0xcfc, 0xd00, 0xd04, 0xd08, 0x394 };
    const uint32_t r[7] = { pushed[7], pushed[4], position_value(pushed[6]), position_value(pushed[5]), pushed[1], pushed[0],
                            pushed[2] };        /* ECX and EDX may be a program's address */
    uint8_t nested = position_vector->turned.nested, *g = position_g;

    /* the target in eax (the harness's own address, the same in every run), the counter in esi, GLOBAL in edi */
    if (position_vector->kind >= POS_BUILDING)      /* and the four that a building's colours or template leave there */
        position_record_live("native", r, 0, position_cw(), NULL, NULL, 0x7f, 0, POSITION_TYPED | 0x7f);
    else
        position_record_live("native", r, 0, position_cw(), NULL, NULL, LIVE_A | LIVE_S | LIVE_I, 0,
                             POSITION_TYPED | LIVE_A | LIVE_S | LIVE_I);
    if (position_vector->kind == POS_STRIP)      /* all that a callback in the dash program could read, compared by itself */
        printf("G3D position-callback %s %u %s: eax=%08x ebx=%08x ecx=%08x edx=%08x esi=%08x edi=%08x ebp=%08x\n",
               position_vector->name, position_placement, cur->name, r[0], r[1], r[2], r[3], position_value(r[4]),
               position_value(r[5]), r[6]);
    if (position_vector->kind >= POS_BUILDING) {
        nested = position_run_now == 1 ? position_vector->building.colours : position_vector->building.run;
        if (nested == NEST_COPY)
            for (unsigned i = 0; i < 4; i++)
                w32(g + sizeof global - 0x10 * position_run_now + 4 * i, r[i < 3 ? i + 1 : 6]);
        if (nested == NEST_MOVE) {
            position_moved = position_base + 0x2000;
            memcpy(position_moved, g, sizeof global);
            w16(position_moved + 0xc90, 0x5c90), w16(position_moved + 0xca0, 0x5ca0), w16(position_moved + 0x1174, 0x5174);
            memcpy(position_moved_before, position_moved, sizeof global);
            w32(cur->image + 0xc, program_address(position_moved));
        }
        return;
    }
    if (nested != NEST_SCRIBBLE && nested != NEST_SWAP)
        return;
    for (unsigned i = 0; i < sizeof kept / sizeof *kept; i++)
        w32(g + kept[i], 0xa5000000u + 0x010203u * (i + 1));
    w16(g + 0xb34, 0x4321), w16(g + 0x832, 0x5678), w16(g + 0x3a8, 0x1111);
    w16(cur->image + 0x198, 0x2222), w16(cur->image + 0x180, 0x3333);
    w16(cur->image + 0x196, r16(cur->image + 0x196) + 3);    /* counted down, not put back */
    w16(cur->image + 0x1bd, r16(cur->image + 0x1bd) + 5);
    w16(cur->image + 0x48dd, r16(cur->image + 0x48dd) + 7);
    w16(g + 0xdca, r16(g + 0xdca) + 9);
    if (nested == NEST_SWAP)
        w32(cur->image + 0xc, program_address(g + POSITION_G2));
}

/* Outside the image, in 0x206fdb9c's place: the registers a building's routine is called with. */
void position_recorder(void);
__asm__(".text\n_position_recorder:\n\tpushal\n\tmovl %esp, %eax\n\tpushl %eax\n\tcld\n\t"
        "call _position_recorder_event\n\taddl $4, %esp\n\tpopal\n\tret\n");
void position_recorder_event(const uint32_t *pushed);
void __attribute__((used)) position_recorder_event(const uint32_t *pushed)
{
    const uint32_t r[7] = { pushed[7], pushed[4], pushed[6], pushed[5], pushed[1], pushed[0], pushed[2] };

    position_record_live("recorder", r, 0, position_cw(), NULL, NULL, 0x7f, 0, POSITION_TYPED | 0x7f);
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

            position_event(at, r, c->Esp, (uint16_t)c->FloatSave.ControlWord,
                           at == 0x206e69bf ? (const uint8_t *)c->FloatSave.RegisterArea : NULL, 0);
            if ((at == 0x206e99db && position_vector->kind == POS_BUILD) || position_grid_stops(at)) {
                position_stopped = 1;
                c->Eip = (DWORD)(uintptr_t)fault_land;
                c->Esp = saved_esp - 64;
                return EXCEPTION_CONTINUE_EXECUTION;
            }
        }
        if (position_pending)            /* a repaired divide goes on at the next trap, without a single step */
            *(uint8_t *)(uintptr_t)position_pending->address = 0xcc;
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

static void position_words(uint8_t *at, const uint16_t *words, unsigned count)
{
    for (unsigned i = 0; i < count; i++)
        w16(at + 2 * i, words[i]);
}

/* A nested program at `at`; an inner one, for NEST_AGAIN, 0x80 on. */
static void position_nested_program(uint8_t *at, uint8_t nested)
{
    static const uint16_t again[] = { 0x46, 0x80, 0x0011, 0x0022, 0xffcd, 0x0900, 0, 0xf700, 0, 0x0500, 0 };
    uint32_t callback = (uint32_t)(uintptr_t)position_native;

    switch (nested) {
    case NEST_AGAIN:
        position_words(at, again, 11);
        w16(at + 0x16, 0x22);
        position_nested_program(at + 0x80, NEST_RECORD);
        break;
    case NEST_ORIGIN:
        w16(at, 0x8c);
        w32(at + 2, 0x206ea7d0);
        position_nested_program(at + 6, NEST_RECORD);
        break;
    case NEST_COFACTORS:
        w16(at, 0x8c);
        w32(at + 2, 0x206eb5dc);
        position_nested_program(at + 6, NEST_RECORD);
        break;
    case NEST_STOP:
        w16(at, 0x22);
        break;
    case NEST_INVALID_ENTRY:
        w16(at, 0x94);
        break;
    case NEST_INVALID_LATER:
        w16(at, 0x1f), w16(at + 2, 0x7777), w16(at + 4, 0xffff);
        break;
    default:
        w16(at, 0x8c);
        w32(at + 2, callback);
        w16(at + 6, 0x22);
        break;
    }
}

/* The g2p kinds: the instruction at the counter, its record and variables, and all the state the routines use. */
static void position_setup_turned(const struct position_vector *v)
{
    const struct position_turned *t = &v->turned;
    uint8_t *image = cur->image, *g = position_g, *pc = position_pc, *vars = image + 0x6950;
    uint32_t record = program_address(position_record);

    memset(g + POSITION_G2, 0x3c, 0x1000);
    for (unsigned i = 0; i < 3; i++) {
        w16(g + 0x5c8 + 4 * i, i ? t->next[i - 1] : 0x0c0c), w16(g + 0x5ca + 4 * i, 0x0707 * (i + 1));
        w16(g + 0xb28 + 4 * i, 0x1111 * (i + 1)), w16(g + 0xb2a + 4 * i, t->sun[i]);
        w32(g + 0xcdc + 4 * i, t->eye[i]);
        w32(image + 0x48ff + 4 * i, t->vector[i]);
    }
    w16(g + 0x5d4, t->next[2]);
    w16(g + 0xb34, t->height);
    position_words(g + 0xce8, t->view, 9);
    position_words(g + 0xcfa, t->light, 9);
    w16(g + 0xdca, t->map), w16(g + 0x832, 0x0832), w16(g + 0x3a8, 0x03a8), w32(g + 0x394, 0x00000394);
    w16(g + 0x11b4, t->g11b4), w16(g + 0xe8a, t->ge8a), w16(g + 0x116e, t->g116e);
    w32(g + 0x390, t->g390), w32(g + 0x28c, t->g28c);
    w16(image + 0x159, t->shift), w16(image + 0x1bd, t->shadow);
    w16(image + 0x48dd, t->scaled), w16(image + 0x48e7, t->scale);
    position_put48(image + 0x16a, t->ground);
    w32(image + 0x1b7, t->context == 1 ? record - 0x40 : 0);
    position_nested_program(pc + 0x100, t->nested);

    /* variable 5 is the record (0x40 with offset 0x40 in a context), 6..8 are 0x46's variables, 9 is not mapped */
    if (v->kind == POS_SHADOW || v->kind == POS_OWN_SHADOW) {
        position_put_point(position_record, v->other);
    } else {
        for (unsigned i = 0; i < 3; i++)
            w16(position_record + 2 + 4 * i, t->angle[i]);
    }
    if (t->overlap == 2) {
        uint8_t *in_image = image + 0x41d4 - 0xcdc;

        memcpy(in_image + 0x5c8, g + 0x5c8, 0xe);
        memcpy(in_image + 0xb28, g + 0xb28, 0xc);
        memcpy(in_image + 0xcdc, g + 0xcdc, 0x1e);
        w32(image + 0xc, program_address(in_image));
        position_active = in_image;
    } else if (t->overlap) {             /* the record at GLOBAL +0x5c4: its second and third words are the first two angles */
        record = program_address(g + 0x5c4);
        w16(g + 0x5c6, t->angle[0]), w16(g + 0x5ca, t->angle[1]), w16(g + 0x5ce, t->angle[2]);
    }
    w32(vars + 4 * 5, record);
    for (unsigned i = 0; i < 3; i++) {
        w16(position_record + 0x20 + 4 * i, t->var[i]);
        w32(vars + 4 * (6 + i), program_address(t->overlap ? g + 0x5ca + 4 * i : position_record + 0x20 + 4 * i));
    }
    w32(vars + 4 * 9, program_address(g));
    for (unsigned i = 0; i < 3; i++)     /* the scratch words an unmapped variable names */
        w16(image + 0xf7e2 + 4 * i, 0x0600 + 0x0123 * i);
    switch (v->kind) {
    case POS_TURNED_CALL:
        w16(pc, 0x33), w16(pc + 2, 0x100);
        position_words(pc + 4, t->angle, 3);
        break;
    case POS_TURNED_VAR:
        w16(pc, 0x3b), w16(pc + 2, 0x100), w16(pc + 4, t->context == 1 ? 0x40 : t->context == 2 ? 9 : 5);
        break;
    case POS_MOVED_CALL:
        w16(pc, 0x46), w16(pc + 2, 0x100);
        position_words(pc + 4, t->move, 3);
        for (unsigned i = 0; i < 3; i++)
            w16(pc + 0xa + 4 * i, t->angle[i]), w16(pc + 0xc + 4 * i, t->var[i] ? 6 + i : 0);
        break;
    case POS_SHADOW:
        w16(pc, 0x40), w16(pc + 2, 5);
        break;
    case POS_OWN_SHADOW:                 /* the record follows the opcode */
        w16(pc, 0x82);
        position_put_point(pc + 2, v->other);
        break;
    case POS_OBJECT_SHADOW:
        w16(pc, 0x41), w16(pc + 2, 0x100), w16(pc + 4, 5);
        break;
    case POS_SHADOW_RUN:
        w16(pc, 0x4a), w16(pc + 2, 0x100), w16(pc + 4, 5);
        position_words(pc + 6, t->move, 3);
        break;
    }
}

/* The g2q1 kinds.  GLOBAL is the harness's own here: its HG2D stubs count the polygon's vertices there. */
static void position_setup_strip(const struct position_vector *v)
{
    const struct position_strip *t = &v->strip;
    uint8_t *image = cur->image, *cells = image + 0x17aa0, *g;

    memset(global, 0, sizeof global);
    memset(window_rec, 0x5b, sizeof window_rec);
    window_rec[0] = 0xdb;           /* bit 7 set: a polygon or a line clears it */
    g = position_g = position_active = global;
    cur->length = 0;
    position_path = 0;
    w32(image + 0xc, program_address(g));
    w32(image + 0x161, program_address(window_rec));
    w32(g + 0x1194, program_address(window_rec)), w32(g + 0x1198, program_address(view_block));
    for (unsigned i = 0; i < 4; i++)
        w32(view_block + 4 * i, t->scale[i]);
    /* the scratch these routines write, so that a written 0 shows too */
    memset(image + 0xc0, 0x5a, 0x18), memset(image + 0xf8, 0x5a, 0x24), image[0x122] = 0x5a;
    memset(image + 0x41b8, 0x5a, 8), memset(image + 0x41d8, 0x5a, 4);
    w16(image + 0x4200, 0x5a5a), memset(image + 0x4210, 0x5a, 0xc);
    w32(g + 0x394, 0x5a5a5a5a);
    w32(g + 0x320, 0x10000), w32(g + 0x2f4, 0xbeef0001), w32(g + 0x2ec, 0x02ec02ec);
    w16(g + 0xce8, t->view[0]), w16(g + 0xcf0, t->view[1]), w16(g + 0xcf8, t->view[2]);
    for (unsigned i = 0; i < 3; i++)
        w32(g + 0xcdc + 4 * i, t->eye[i]), w16(cells + 0x1e + 2 * i, t->last[i]);
    w16(g + 0xd4d, t->away), w16(g + 0x1172, t->gate), w32(g + 0x3c0, t->colour);
    w16(g + 0xb2e, t->sun), w16(g + 0xcc8, 0x0cc8), w16(g + 0xcc2, 0x0cc2);
    w16(image + 0x1bb, t->ambient), w16(image + 0x159, t->shift);
    image[0x419f] = t->high;
    w16(cells + 2, t->mode), w16(cells + 4, t->width), w16(cells + 6, 0x0aa6), w16(cells + 8, t->joint);
    w16(cells + 0x12, t->sign), w32(cells + 0x14, 0x0ab40ab4), w16(cells + 0x2a, t->count);
    if (t->table)
        w32(image + 0x12a, program_address(image + t->table));
    if (t->dashes != NEST_DASHES)
        position_nested_program(cells + 0x18, t->dashes);
    /* a program of its own bytes at 0x20710ab8 runs on into 0x20710abe, the last point's x: the vector makes that 0x22 */
    for (unsigned i = 0; i < 3; i++)
        w16(cells + 0x1e + 2 * i, t->last[i]);
    if (v->kind == POS_EDGE) {
        uint8_t *table = image + (t->table ? t->table : r32(image + 0x12a) - program_address(image));

        for (unsigned i = 0; i < 3; i++) {
            w32(table + (uint16_t)(t->words[0] << 4) + 4 * i, t->vertices[0][i]);
            w32(table + ((uint32_t)t->words[1] << 4) + 4 * i, t->vertices[1][i]);
        }
        return;
    }
    if (t->on_cells)
        position_pc = cells + t->on_cells;
    position_words(position_pc, t->words, t->on_cells ? 5 : 24);
}

/* The g2q2 kinds, on the strips' GLOBAL and view. */
static void position_setup_building(const struct position_vector *v)
{
    const struct position_building *t = &v->building;
    uint8_t *image = cur->image, *g = global, *program = image + POSITION_TEMPLATES + 0x200 * t->kind + 4;
    uint8_t *textures = position_base + 0x6000;

    position_setup_strip(v);
    position_run_now = 0;
    position_moved = NULL;
    position_put_point(g + 0x5b0, v->eye);
    position_put_point(g + 0x560, v->ref);
    position_put48(g + 0x2fe, v->other[1]), position_put48(g + 0x30a, v->other[2]), position_put48(g + 0x316, v->other[0]);
    w16(g + 0x2b0, t->size), w32(g + 0xd4c, t->distance), w16(g + 0xdca, t->map);
    for (unsigned i = 0; i < 3; i++)
        w16(g + 0xb2a + 4 * i, t->sun[i]);
    /* the texture cache: the eight colours' textures, each with a handle of its own, for the context 0 that they run in */
    w16(g + 0x11bc, 1), w16(g + 0x3a8, 1);
    w16(textures, 8), w16(textures + 4, 6 + 8 * 0x1c);
    for (unsigned i = 0; i < 8; i++) {
        memcpy(textures + 6 + 0x1c * i, image + r32(retail.pristine + 0x4b7c + 4 * i) - 0x206f9000 + 0x1a, 13);
        w32(textures + 6 + 0x1c * i + 0x14, 0x7e000001 + i);
    }
    w32(image + 0x68b0, 0x1c), w32(image + 0x68b4, program_address(textures));
    /* the variables the programs test are GLOBAL's, as G3D's start puts them; 0x342 is the texture switch, +0x39e */
    for (unsigned i = 0; i < VAR_ENTRIES; i++) {
        uint32_t at = r32(retail.pristine + VAR_TABLE + 4 * i);

        if (at != 0 && at < GLOBAL_SIZE)
            w32(image + VAR_TABLE + 4 * i, program_address(g) + at);
    }
    w16(g + 0x39e, 1);
    /* what is cleared or set, set or marked before */
    w16(g + 0x832, 0x0832), w16(g + 0xc90, 0x0c90), w16(g + 0xca0, 0x0ca0), w16(g + 0x1174, 0x0174);
    image[0x125] = 0x5a, w16(image + 0xf6, 0x5a5a), w16(image + 0x31a, 0x5a5a), w16(image + 0x31c, 0x5a5a);
    w32(image + 0x19c, t->context);
    if (t->colours != NEST_BUILT_IN) {
        position_nested_program(position_pc + 0x100, t->colours);
        for (unsigned i = 0; i < 8; i++)
            w32(image + 0x4b7c + 4 * i, program_address(position_pc + 0x100));
    }
    if (t->run == NEST_STOP || t->run == NEST_INVALID_ENTRY) {
        position_nested_program(program, t->run);
    } else if (t->run != NEST_BUILT_IN) {      /* a jump over what the building fills in, to bytes it leaves alone */
        unsigned past = t->kind == 3 ? 0x7a : 0x4a;

        w16(program, 0x16), w16(program + 2, past);
        position_nested_program(program + past, t->run);
    }
    if (t->target != 0)             /* the instruction's kind, whose template need not be the one recorded */
        w32(image + 0x4b9c + 4 * (v->strip.words[1] & 0x8000 ? v->strip.words[1] & 3 : v->strip.words[1] >> 3 & 3), t->target == 1 ? (uint32_t)(uintptr_t)position_recorder : t->target);
}

#include "g3d_position_grids.inc"
#include "g3d_position_tiles.inc"

/* The handler of the instruction at the counter. */
static uint32_t position_strip_handler(void)
{
    switch (r16((const uint8_t *)(uintptr_t)r32(cur->image + 0x126))) {
    case 0x69: case 0x6b: return 0x206f4820;
    case 0x6a: case 0x6c: return 0x206f4888;
    case 0x6e: return 0x206f4ed8;
    case 0x6f: return 0x206f4ede;
    case 0x78: case 0x79: return 0x206f4fb4;
    case 0x28: return 0x206f4ff0;
    }
    printf("G3D position: %s runs off its program\n", position_vector->name);
    fflush(stdout);
    exit(3);
}

/* GLOBAL in a place that the segment writes over.  1: the point table on the linkage, whose first point's shift byte, 1, is
 * the second byte of GLOBAL's pointer.  2: GLOBAL in the image, its +0x2ec the pointer itself, its +0x3c0 the harness's. */
static void position_move_global(unsigned moved)
{
    uint8_t *image = cur->image;

    if (moved == 1) {
        uint8_t *before = position_base + 0x2000, *after = position_base + 0x0100;

        memcpy(before, global, 0x1300), memcpy(after, global, 0x1300);
        w32(after + 0xce0, r32(global + 0xce0) * 3);
        memset(image, 0, 0xc), memset(image + 0x10, 0, 0x10);   /* pointers that nothing here calls through */
        w32(image + 0x12a, program_address(image));
        w32(image + 0xc, program_address(before));
        position_g = position_active = before;
    } else if (moved == 2) {
        uint8_t *in_image = image - 0x2e0;

        w16(in_image + 0xcc8, 0x0cc8), w16(in_image + 0xcc2, 0x0cc2), w16(in_image + 0xd4d, 0x3a98);
        w32(in_image + 0x3c0, program_address(global));
        w32(image + 0xc, program_address(in_image));
    }
}

static void position_setup(const struct position_vector *v)
{
    uint8_t *image = cur->image;

    memcpy(image, cur->pristine, IMAGE_SIZE);
    memset(position_base, 0, 0x10000);
    position_g = position_active = position_base + 0x1000;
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
    if (v->kind >= POS_STRIP) {
        if (v->kind >= POS_WALK)
            position_setup_grid(v);
        else if (v->kind >= POS_BUILDING)
            position_setup_building(v);
        else
            position_setup_strip(v);
        if (v->kind == POS_OPTILE)
            position_setup_optile(v);
        position_move_global(v->strip.moved);
        memcpy(position_image_before, image, IMAGE_SIZE);
        memcpy(position_global_before, position_g, sizeof global);
        return;
    }
    if (v->kind >= POS_TURNED_CALL) {
        position_setup_turned(v);
        return;
    }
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
    [POS_TURNED_CALL] = 0x206eefe0, [POS_TURNED_VAR] = 0x206efdf4, [POS_MOVED_CALL] = 0x206efe9b,
    [POS_SHADOW] = 0x206e723f, [POS_OWN_SHADOW] = 0x206e8bda, [POS_OBJECT_SHADOW] = 0x206e747f,
    [POS_SHADOW_RUN] = 0x206e87d1, [POS_GROUND] = 0x206e7047,
    [POS_STRIP] = 0, [POS_EDGE] = 0x206f4f06, [POS_BUILDING] = 0x206e997d, [POS_SCATTERED] = 0,
    [POS_WALK] = 0x206e8d73, [POS_GRID] = 0x206e90c1, [POS_GTILE] = 0x206ea5a6, [POS_CELL] = 0,
    [POS_OPTILE] = 0x206ea8b2,
};

/* Poisoned high halves for every register a routine may leave (0x49 is called with them). */
static const uint32_t position_registers[7] = {
    0xa1a10000, 0xb2b20000, 0xc3c30000, 0xd4d40000, 0xe5e50000, 0xf6f60000, 0x97970000
};

static int position_uncalled;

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
    if (v->kind >= POS_TURNED_CALL && v->kind != POS_GROUND)
        regs_in[4] = program_address(position_pc);
    if (v->kind == POS_GROUND)
        regs_in[0] = 0xa1a10000u | v->turned.move[0], regs_in[1] = 0xb2b20000u | v->turned.move[1],
        regs_in[3] = 0xd4d40000u | v->turned.move[2];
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
    if (v->kind != POS_STRIP || call == 0)      /* a strip's next instruction is where the last one left the counter */
        w32(cur->image + 0x126, program_address(position_pc));
    if (v->kind == POS_STRIP)
        call_target = position_strip_handler(), regs_in[4] = r32(cur->image + 0x126);
    if (v->kind == POS_SCATTERED) {             /* as 0x206eb17d has them: x, z, height, base, width, depth */
        static const uint8_t from[6] = { 3, 5, 6, 4, 7, 8 };

        for (unsigned i = 0; i < 6; i++)
            regs_in[i] = position_registers[i] | v->strip.words[from[i]];
        call_target = v->building.entry;
    }
    if (v->kind == POS_EDGE)
        regs_in[0] = 0xa1a10000u | v->strip.words[0], regs_in[1] = 0xb2b20000u | v->strip.words[1],
        regs_in[2] = 0xc3c30000u | v->strip.words[2];
    if (v->kind == POS_WALK)
        regs_in[0] = (uint32_t)(uintptr_t)position_walk;
    if (v->kind == POS_CELL) {
        call_target = v->grid.tile ? 0x206e9e2f : 0x206e9508;
        regs_in[0] = v->grid.tile;
        regs_in[1] = 0xb2b20000u | v->grid.cell[0], regs_in[2] = 0xc3c30000u | v->grid.cell[1];
    }
    position_arrivals = 0;
    position_stopped = 0;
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
                v->kind == POS_SCALE || v->kind == POS_CHECK || v->kind == POS_AGAIN ||
                (v->kind >= POS_TURNED_CALL && v->kind != POS_GROUND && v->kind != POS_EDGE &&
                 v->kind != POS_WALK && v->kind != POS_GTILE && v->kind != POS_CELL))
                lookup(call_target)();
            else if (call_ours(v->kind, regs_in[0]) != 0 && v->kind >= POS_TURNED_CALL)
                position_uncalled = 1;     /* a kind the observed build does not know: never a silent no-op */
            for (unsigned i = 0; i < 7; i++)
                regs_out[i] = *position_modeled[i];
        }
    } else if (v->kind == POS_BUILD || (v->strip.stop && position_stopped)) {
        faulted = 0;   /* the controlled stop at the building call */
        memset(regs_out, 0, sizeof regs_out);   /* 99db holds the registers */
    } else {
        faulted = 1;
    }
    if (v->strip.stop && !position_stopped)
        faulted = 1;   /* a vector that must stop ran past */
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
    unsigned calls = v->kind == POS_UNPACK ? v->repeat : v->kind == POS_TURN_TWICE || v->kind == POS_REL_TURN ? 2 :
                     v->kind >= POS_TURNED_CALL ? v->repeat : 1;

    position_vector = v;
    if (v->building.ours_only && cur == &retail) {
        printf("G3D position-not-run %s %u %s\n", v->name, position_placement, cur->name);
        position_vector = NULL;
        return;
    }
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
        if (position_uncalled)
            faulted = 1;
        if (faulted) {
            printf("G3D position %s %u %s fault\n", v->name, position_placement, cur->name);
            position_faults++;
            break;
        }
        if (v->kind >= POS_TURNED_CALL) {
            /* the end: the state, and for the ground projection the returned point -- the CD's AX, BX and DX, or the
             * three words our call returned, each with a bit that says it was captured, zero included */
            static const uint32_t none[7];
            uint32_t point[3] = { regs_out[0], regs_out[1], regs_out[3] };

            if (cur == &ours)
                memcpy(point, position_vertex, sizeof point);
            position_record_live("end", none, 0, position_cw(), NULL, NULL, 0, 0, POSITION_TYPED);
            if (v->kind == POS_GROUND) {
                int captured = cur == &retail || *position_captured;

                printf("G3D position-end %s %u %s %u: vertex %08x %08x %08x\n", v->name, position_placement, cur->name,
                       call, captured << 16 | (point[0] & 0xffff), captured << 16 | (point[1] & 0xffff),
                       captured << 16 | (point[2] & 0xffff));
                *position_captured = 0;
            }
        } else {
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
    void (**turned)(uint32_t, uint32_t, const uint32_t *) = ours_coff_symbol("_g3dptv");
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
    position_captured = ours_coff_symbol("_g3dpvv");
    position_import_site = ours_coff_symbol("_g3dpus");
    if (!observer || !turned || !position_captured || !position_import_site || !position_st0 || !position_vertex || !ours_coff_symbol("_g3dpcl") || !ours_coff_symbol("_g3drte") ||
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
    position_traps[POSITION_UTIL + 3].address = r32(util_link + 0x40);
    position_traps[POSITION_UTIL + 4].address = r32(window_link + 0x2c);
    position_traps[POSITION_UTIL + 5].address = r32(util_link + 0x3c);
    position_traps[POSITION_UTIL + 6].address = r32(util_link + 0x1c);
    position_traps[POSITION_UTIL + 7].address = *(uint32_t *)(hg2d + 0x84);
    position_build_vectors();
    handler = AddVectoredExceptionHandler(1, position_breakpoint);
    surface_trap_page(position_traps, POSITION_TRAPS, 1);
    *observer = position_model_event;
    *turned = position_turned_event;
    cur = side;
    printf("G3D position-layout %s %u: memory %08x base %08x image %08x\n", side->name, position_placement,
           program_address(position_memory), program_address(position_base), program_address(side->image));
    for (unsigned i = 0; i < position_count; i++)
        position_run(&position_vectors[i]);
    *observer = NULL;
    *turned = NULL;
    surface_trap_page(position_traps, POSITION_TRAPS, 0);
    RemoveVectoredExceptionHandler(handler);
    printf("G3D position directed: %s %u: %u vectors, %u records, %u faults\n", side->name, position_placement,
           position_count, position_records, position_faults);
    printf("G3D position cw: %04x\n", position_cw());
    VirtualFree(position_memory, 0, MEM_RELEASE);
    return position_faults ? 2 : 0;
}
