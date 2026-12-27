/* The g2q2 vectors (story 1.9g2q2), included by g3d_position_suite.inc: a building (0x49) and the scattered buildings'
 * stubs, each run to its end.
 *
 * The view is the identity with the eye at the origin, so the plain building, 200 by 160 and 60 high (four times over) at
 * z = 1000, is in sight.  The eye in the object is preset (0x206f917e and 0x206f9180 set) unless a vector says otherwise:
 * its words 0x206f9184, 0x206f918c and 0x206f9190 are the high halves of basis[0], [2] and [3].  A size at the view's scale
 * is (size * scale * GLOBAL +0x2b0 * 4) / GLOBAL +0xd4c. */
enum { BUILD_X = 3, BUILD_BASE, BUILD_Z, BUILD_HEIGHT, BUILD_WIDTH, BUILD_DEPTH };   /* the instruction's words */

static struct position_vector *position_add_building(const char *name, unsigned kind, unsigned colour)
{
    static const struct position_strip plain = {
        .words = {0x49, 0, 0x931c, 0, (uint16_t)-50, 1000, 60, 200, 160}, .dashes = NEST_DASHES,
        .colour = 0xf003, .scale = {0x140, 0xa0, 0xf0, 0x78}, .view = {0x4000, 0x4000, 0x4000}, .ambient = 0x2000,
    };
    struct position_vector *v = position_add(name, POS_BUILDING);

    v->strip = plain;
    v->strip.words[1] = (uint16_t)(colour > 7 ? 0x8000 | kind : kind << 3 | colour);
    v->building = (struct position_building){
        .kind = (uint8_t)kind, .colours = NEST_BUILT_IN, .run = NEST_BUILT_IN, .sun = {0x4000, 0xd000, 0xc800}, .size = 0x100,
        .distance = 1000 << 8, .context = 0x919c919c,
    };
    v->flags = 3;
    v->basis[0] = 0x40000000, v->basis[2] = 0x40000000, v->basis[3] = 0x40000000;
    v->eye[0] = 0x00002d000000ull, v->eye[1] = 0x000001000000ull, v->eye[2] = 0x000000123456ull;
    v->ref[0] = 0x00002cff0000ull, v->ref[1] = 0x000000ff0000ull, v->ref[2] = 0x000000100000ull;
    v->other[0] = 0x00002d123456ull, v->other[1] = 0x000001234567ull, v->other[2] = 0x000000345678ull;
    return v;
}

static void position_build_buildings(void)
{
    struct position_vector *v;
    char name[40];

    for (unsigned map = 0; map < 2; map++)           /* every kind with every colour, off the map and on it */
        for (unsigned kind = 0; kind < 4; kind++)
            for (unsigned colour = 0; colour < 9; colour++) {
                snprintf(name, sizeof name, "build%u-%c-%s", kind, colour > 7 ? 'f' : '0' + colour, map ? "on" : "off");
                v = position_add_building(name, kind, colour);
                v->building.map = (uint16_t)map;
            }
    {   /* the stubs of 0x206fdbac and 0x206fdbd8 */
        static const struct { uint16_t stub; uint8_t kind; } stubs[] = {
            {0xb448, 0}, {0xb456, 0}, {0xb464, 0}, {0xb472, 0}, {0xb480, 0}, {0xb48e, 1}, {0xb49c, 3}, {0xb4aa, 0}, {0xb4b8, 0},
            {0xb4c6, 3}, {0xb4d4, 3}, {0xb4e2, 0}, {0xb4f0, 0}, {0xb4fe, 0}, {0xb50c, 0}, {0xb51a, 0}, {0xb528, 0}, {0xb536, 3},
            {0xb544, 0},
        };

        for (unsigned i = 0; i < sizeof stubs / sizeof *stubs; i++) {
            snprintf(name, sizeof name, "scattered-%x", stubs[i].stub);
            v = position_add_building(name, stubs[i].kind, 0);
            v->kind = POS_SCATTERED, v->building.entry = 0x206e0000u | stubs[i].stub;
            v->building.map = i == 1;
        }
    }
    {   /* 0x206fdb9c: the recorder in one kind's place, the CD's own of another kind, and a stub, whose address is not
         * one of its four */
        for (unsigned kind = 0; kind < 4; kind++) {
            snprintf(name, sizeof name, "recorder-%u", kind);
            v = position_add_building(name, kind, kind == 3 ? 8 : kind);
            v->building.target = 1, v->flags = kind & 1 ? 3 : 0;
        }
        v = position_add_building("entry-other", 0, 5);
        v->building.target = 0x206e98d6, v->building.kind = 3;
        v = position_add_building("entry-stub", 2, 5);
        v->building.target = 0x206eb48e, v->building.kind = 1;
        v->building.colours = NEST_COPY, v->building.run = NEST_COPY;
        v->flags = 0, v->depth = 1, v->heading = 0x0777, v->basis[4] = 0x9192a1a1;   /* what the eye's routine leaves */
    }
    {   /* what the eye's routine leaves for the call: computed or kept, turned or not, by a depth and a heading or none */
        static const struct { const char *name; uint16_t flags, depth, heading; } eyes[] = {
            {"eye-computed", 0, 1, 0x0777}, {"eye-computed-flat", 0, 0, 0x0777}, {"eye-computed-ahead", 0, 1, 0},
            {"eye-computed-turned", 2, 1, 0x0777}, {"eye-kept", 1, 1, 0x0777}, {"eye-kept-flat", 1, 0, 0x0777},
            {"eye-kept-ahead", 1, 1, 0},
        };

        for (unsigned i = 0; i < sizeof eyes / sizeof *eyes; i++) {
            v = position_add_building(eyes[i].name, i & 2 ? 3 : 0, 4);
            v->flags = eyes[i].flags, v->depth = eyes[i].depth, v->heading = eyes[i].heading;
            v->basis[4] = 0x9192a1a1;
        }
    }
    {   /* the eye on each face of the building, and one past it.  Kind 1 off the map is never run on the CD with the eye
         * inside: retail returns to a wild address (G3D-14) */
        static const struct { const char *name; int x, y, z; } faces[] = {
            {"in-east", 100, 0, 1000}, {"out-east", 101, 0, 1000}, {"in-west", -100, 0, 1000}, {"out-west", -101, 0, 1000},
            {"in-top", 0, 190, 1000}, {"out-top", 0, 191, 1000}, {"in-base", 0, -50, 1000}, {"out-base", 0, -51, 1000},
            {"in-north", 0, 0, 1080}, {"out-north", 0, 0, 1081}, {"in-south", 0, 0, 920}, {"out-south", 0, 0, 919},
        };

        for (unsigned kind = 0; kind < 4; kind++)
            for (unsigned i = kind == 1; i < sizeof faces / sizeof *faces; i += kind == 1 ? 2 : 1) {
                snprintf(name, sizeof name, "face%u-%s", kind, faces[i].name);
                v = position_add_building(name, kind, 1);
                v->basis[0] = (uint32_t)faces[i].x << 16, v->basis[2] = (uint32_t)faces[i].y << 16;
                v->basis[3] = (uint32_t)faces[i].z << 16;
            }
        for (unsigned i = 0; i < 2; i++) {
            v = position_add_building(i ? "inside1-off" : "inside1-on", 1, 1);
            v->basis[0] = 0, v->basis[2] = 0, v->basis[3] = 1000u << 16;
            v->building.map = !i, v->building.ours_only = (uint8_t)i;
        }
        for (unsigned i = 0; i < 2; i++) {   /* the east or the top bound past a word's sign: nothing is inside */
            v = position_add_building(i ? "face-wrap-top" : "face-wrap-east", 0, 1);
            v->basis[0] = v->basis[2] = 0, v->basis[3] = 1000u << 16;
            v->strip.words[i ? BUILD_BASE : BUILD_X] = i ? 0 : 0x7ff0, v->basis[i ? 2 : 0] = i ? 10u << 16 : 0x7ff00000u;
            if (i)
                v->strip.words[BUILD_HEIGHT] = 0x2000;
        }
    }
    {   /* the detail: the mean half width against the height, with 0x6d at the tie; then its opcode near and far */
        static const struct { const char *name; uint16_t height, width; uint32_t distance; } details[] = {
            {"detail-below", 9, 80, 1000 << 8}, {"detail-tie", 10, 80, 1000 << 8}, {"detail-above", 11, 80, 1000 << 8},
            {"detail-tie-far", 10, 80, 0x4000000}, {"detail-above-far", 11, 80, 0x4000000}, {"detail-high", 0x2000, 80, 1000 << 8},
            {"detail-height-wraps", 0x4000, 80, 1000 << 8}, {"detail-wide", 0x1fff, 0xffff, 1000 << 8},
        };

        for (unsigned kind = 0; kind < 4; kind += 3)
            for (unsigned i = 0; i < sizeof details / sizeof *details; i++) {
                snprintf(name, sizeof name, "%s-%u", details[i].name, kind);
                v = position_add_building(name, kind, 2);
                v->strip.words[BUILD_HEIGHT] = details[i].height, v->building.distance = details[i].distance;
                v->strip.words[BUILD_WIDTH] = v->strip.words[BUILD_DEPTH] = details[i].width;
            }
    }
    {   /* sizes round the cuts: a half below 0x10 doubled, a wall's half length at 0x1e, the sums past a word */
        static const uint16_t sizes[] = { 0, 1, 0xf, 0x10, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x78, 0x7c, 0x7fff, 0x8000, 0xffff };
        static const uint16_t heights[] = { 0, 1, 2, 3, 0x3fff, 0x4000, 0x7fff, 0xffff };
        enum { SIZES = sizeof sizes / sizeof *sizes };

        for (unsigned kind = 0; kind < 4; kind++)
            for (unsigned i = 0; i < SIZES; i++) {
                snprintf(name, sizeof name, "size%u-%x-%x", kind, sizes[i], sizes[(i + 4) % SIZES]);
                v = position_add_building(name, kind, 5 + i % 3);
                v->strip.words[BUILD_WIDTH] = sizes[i], v->strip.words[BUILD_DEPTH] = sizes[(i + 4) % SIZES];
                if (i & 1)
                    v->strip.words[BUILD_HEIGHT] = heights[(i / 2 + kind) % 8];
                v->building.distance = 1000 << 4;       /* near: the lengths are not cut to the size on the screen */
            }
    }
    {   /* the texture limits: a size on the screen, doubled, of 0, 2, 4 or 6, by the width alone (colours 4 and 7) and by
         * the height too (5 and 6), each against walls that are longer; a doubled size past a word; and the repaired divide */
        for (unsigned colour = 4; colour < 8; colour++)
            for (unsigned size = 0; size < 4; size++) {
                snprintf(name, sizeof name, "limit-%u-%u", colour, 2 * size);
                v = position_add_building(name, colour & 1 ? 3 : 0, colour);
                v->building.size = 1, v->building.distance = 0x1000;
                v->strip.scale[0] = 0x1000 / 4 * size / (colour & 1 ? 48 : 90) + (size != 0);
                v->strip.scale[2] = 0x1000 / 4 * size / 190 + (size != 0);
            }
        v = position_add_building("limit-wraps", 0, 5);
        v->building.size = 0xffff, v->building.distance = 0x4d2;
        v = position_add_building("limit-divide", 2, 6);
        v->building.distance = 0;
        v = position_add_building("limit-negative", 3, 6);
        v->strip.scale[0] = 0xffec, v->strip.scale[2] = 0xfff0, v->building.distance = 0xffff0000u;
    }
    {   /* the light: each wall lit and unlit, by the ambient light from none to all */
        static const struct { const char *name; uint16_t x, z; } suns[] = {
            {"east", 0x7fff, 0}, {"west", 0x8000, 0}, {"north", 0, 0x7fff}, {"south", 0, 0x8001}, {"corner", 0xa57e, 0x5a82},
            {"level", 1, 0xffff},
        };
        static const uint16_t ambients[] = { 0, 0x2000, 0x7fff, 0xffff };

        for (unsigned i = 0; i < sizeof suns / sizeof *suns; i++)
            for (unsigned a = 0; a < 4; a++)
                for (unsigned kind = 0; kind < 4; kind += 3) {
                    snprintf(name, sizeof name, "sun-%s-%x-%u", suns[i].name, ambients[a], kind);
                    v = position_add_building(name, kind, 3);
                    v->building.sun[0] = suns[i].x, v->building.sun[2] = suns[i].z, v->strip.ambient = ambients[a];
                }
    }
    {   /* a program of the lane's in the colours' or the template's place */
        static const struct { const char *name; uint8_t nested; } nests[] = {
            {"record", NEST_RECORD}, {"stop", NEST_STOP}, {"invalid-entry", NEST_INVALID_ENTRY},
            {"invalid-later", NEST_INVALID_LATER}, {"move", NEST_MOVE},
        };

        static const uint8_t kinds[] = { 0, 2, 3, 0, 2 };    /* not 1: where a computed eye lies is not chosen here */

        for (unsigned n = 0; n < sizeof nests / sizeof *nests; n++) {
            for (unsigned i = 0; i < 2; i++) {   /* the eye kept: the high half of 0x49's own EDI; computed: GLOBAL's */
                snprintf(name, sizeof name, "colours-%s-%s", nests[n].name, i ? "computed" : "kept");
                v = position_add_building(name, kinds[n], 7);
                v->building.colours = nests[n].nested, v->flags = i ? 0 : 3;
                v->building.run = nests[n].nested == NEST_MOVE ? NEST_RECORD : NEST_BUILT_IN;
            }
            for (unsigned kind = 0; kind < 4; kind++) {
                snprintf(name, sizeof name, "template%u-%s", kind, nests[n].name);
                v = position_add_building(name, kind, kind == 3 ? 8 : 0);
                v->building.run = nests[n].nested;
            }
        }
        /* the registers kept by a callback, with the eye's routine leaving each of ECX and EDX its own way */
        for (unsigned i = 0; i < 8; i++) {
            snprintf(name, sizeof name, "%s%u-copy", i < 4 ? "colours" : "template", i & 3);
            v = position_add_building(name, i < 4 ? kinds[i] : i & 3, i < 4 ? 7 : i == 6 ? 6 : 4 + (i & 1));
            if (i >= 4)         /* EBX's upper half is the last scale's: the height's with colours 5 and 6 */
                v->strip.scale[0] = 0x10140, v->strip.scale[2] = 0x200f0;
            *(i < 4 ? &v->building.colours : &v->building.run) = NEST_COPY;
            v->flags = i & 3, v->depth = 1, v->heading = 0x0777, v->basis[4] = 0x9192a1a1;
            v->building.map = i == 5;       /* kind 1: the eye may be inside (G3D-14) */
        }
        v = position_add_building("scattered-copy", 1, 0);
        v->kind = POS_SCATTERED, v->building.entry = 0x206eb48e;
        v->building.colours = NEST_COPY, v->building.run = NEST_COPY;
        v = position_add_building("template-map-record", 2, 0);
        v->building.map = 1, v->building.run = NEST_RECORD;
        v = position_add_building("scattered-record", 1, 0);
        v->kind = POS_SCATTERED, v->building.entry = 0x206eb48e;
        v->building.colours = NEST_RECORD, v->building.run = NEST_RECORD;
    }
}
