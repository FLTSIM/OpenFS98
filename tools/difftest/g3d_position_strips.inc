/* The g2q1 vectors (story 1.9g2q1), included by g3d_position_suite.inc: the strips (0x69..0x6c, 0x6e, 0x6f, 0x78, 0x79),
 * their dashes and edge lights, and the sized lights (0x28).
 *
 * The view is the identity, so a table point is the point less the eye.  In the plain strip the eye is 64 over the
 * segment and the half width 16: the near box reaches 64, a distance is z + 32, and the width over the squared distance
 * is 6 up to z = 3312 (a quad), 2 up to 5760 (a line) and below 2 after that (nothing). */
static struct position_vector *position_add_strip(const char *name, unsigned opcode, int z0, int z1)
{
    static const struct position_strip plain = {
        .dashes = NEST_DASHES, .width = 16, .count = 0x1234, .eye = {0, 64 << 16, 0}, .colour = 0xf003,
        .scale = {0x140, 0xa0, 0xf0, 0x78}, .view = {0x4000, 0x4000, 0x4000}, .sun = 0x1234, .ambient = 0x0101,
    };
    struct position_vector *v = position_add(name, POS_STRIP);
    struct position_strip *t = &v->strip;

    *t = plain;
    t->last[2] = (uint16_t)z0;
    t->words[0] = (uint16_t)opcode;
    if (opcode == 0x78 || opcode == 0x79)
        t->words[1] = 24, t->words[4] = (uint16_t)z1;
    else
        t->words[3] = (uint16_t)z1;
    return v;
}

static struct position_vector *position_add_light(const char *name, unsigned size, int x, int y, int z)
{
    struct position_vector *v = position_add_strip(name, 0x28, 0, 0);
    struct position_strip *t = &v->strip;

    t->eye[1] = 0;
    t->words[1] = (uint16_t)size, t->words[2] = (uint16_t)x, t->words[3] = (uint16_t)y, t->words[4] = (uint16_t)z;
    return v;
}

static void position_build_strips(void)
{
    enum { CLOSE = 3000, MID = 4000, THIN = 5761 };
    struct position_vector *v;
    char name[40];

    {   /* 0x69, 0x6b and 0x6e: the width's sign and magnitude, the shade for a high and a low sun */
        static const struct { const char *name; uint16_t opcode, width, sun; } starts[] = {
            {"start-plain", 0x69, 0x0010, 0x1234}, {"start-negative", 0x6b, 0xfff0, 0x9234},
            {"start-8000", 0x6e, 0x8000, 0x8000}, {"start-zero", 0x69, 0x0000, 0xffff},
        };

        for (unsigned i = 0; i < sizeof starts / sizeof *starts; i++) {
            v = position_add_strip(starts[i].name, starts[i].opcode, 0, 0);
            v->strip.words[1] = starts[i].width, v->strip.sun = starts[i].sun, v->strip.joint = 7;
            v->strip.words[2] = 0x1111, v->strip.words[3] = 0xa222, v->strip.words[4] = 0x3333;
        }
    }
    {   /* the ratio's limits, from either end, and the paths they choose */
        static const struct { const char *name; uint16_t opcode; int z0, z1; } spans[] = {
            {"ratio-6", 0x6a, 3312, 4312}, {"ratio-5", 0x6c, 3313, 4313}, {"ratio-2", 0x78, 5760, 6760},
            {"ratio-1", 0x79, THIN, 6761}, {"ratio-6-next", 0x6a, 4312, 3312}, {"ratio-5-next", 0x6a, 4313, 3313},
            {"distance-above", 0x6a, MID, MID + 100}, {"distance-below", 0x6a, MID, MID - 100},
            {"first-16", 0x6a, 0x16, 6000}, {"first-17", 0x6a, 0x17, 6000}, {"next-16", 0x6a, 6000, 0x16},
            {"next-17", 0x6a, 6000, 0x17}, {"skip", 0x6a, -100, -400}, {"one-behind", 0x6a, 400, -400},
        };

        for (unsigned i = 0; i < sizeof spans / sizeof *spans; i++) {
            v = position_add_strip(spans[i].name, spans[i].opcode, spans[i].z0, spans[i].z1);
            if (i >= 8 && i < 12) {          /* the eye level with the ends, and a box that reaches 4 */
                unsigned next = spans[i].opcode == 0x78 ? 3 : 2;

                v->strip.width = 1, v->strip.last[1] = v->strip.words[next] = 64;
            }
        }
        v = position_add_strip("distance-equal", 0x6a, MID, MID);
        v->strip.last[0] = (uint16_t)-900, v->strip.words[1] = 900;
        v = position_add_strip("ratio-overflow", 0x6a, 32, 100);    /* the reach is 2^32: 0 */
        v->strip.width = 0x4000, v->strip.eye[1] = 0x20000000, v->strip.last[1] = v->strip.words[2] = 0x2000;
        v->strip.gate = 1;
        v = position_add_strip("ratio-negative", 0x6a, 31968, 32000);
        v->strip.width = 1, v->strip.eye[1] = 0xffc00000u;
        v = position_add_strip("ratio-wide", 0x6a, 31000, 32000);   /* the width zero extended */
        v->strip.width = 0xffff, v->strip.eye[1] = 0x00010000, v->strip.gate = 1;
    }
    {   /* the word at GLOBAL +0xd4d: the line from 0x3a98 on, whatever the width makes of a near segment */
        static const uint16_t tops[] = { 0x3a97, 0x3a98, 0x3a99, 0xffff };

        for (unsigned i = 0; i < 4; i++) {
            snprintf(name, sizeof name, "far-%x", tops[i]);
            v = position_add_strip(name, 0x6a, CLOSE, CLOSE + 2000);
            v->strip.away = tops[i], v->strip.last[1] = 5, v->strip.words[2] = (uint16_t)-300;
        }
    }
    {   /* the near box, 64 past either end in x and z: on each limit and one 65536th off it.  A z span behind the eye is
         * looked at backwards */
        static const struct { const char *name; int x0, x1, z0, z1; uint32_t x, z; uint16_t view; } boxes[] = {
            {"box-z-low", 0, 0, 64, 900, 0, 0, 0x4000}, {"box-z-low-out", 0, 0, 64, 900, 0, ~0u, 0x4000},
            {"box-z-high", 0, 0, -900, -64, 0, 0, 0xc000}, {"box-z-high-out", 0, 0, -900, -64, 0, 1, 0xc000},
            {"box-z-swap", 0, 0, 900, 64, 0, 0, 0x4000}, {"box-z-swap-out", 0, 0, 900, 64, 0, ~0u, 0x4000},
            {"box-x-low", 64, 200, -10, 900, 0, 0, 0x4000}, {"box-x-low-out", 64, 200, -10, 900, ~0u, 0, 0x4000},
            {"box-x-high", -200, -64, -10, 900, 0, 0, 0x4000}, {"box-x-high-out", -200, -64, -10, 900, 1, 0, 0x4000},
            {"box-x-swap", -64, -200, -10, 900, 0, 0, 0x4000}, {"box-x-swap-out", -64, -200, -10, 900, 1, 0, 0x4000},
        };

        for (unsigned i = 0; i < sizeof boxes / sizeof *boxes; i++) {
            v = position_add_strip(boxes[i].name, 0x6a, boxes[i].z0, boxes[i].z1);
            v->strip.last[0] = (uint16_t)boxes[i].x0, v->strip.words[1] = (uint16_t)boxes[i].x1;
            v->strip.eye[0] = boxes[i].x, v->strip.eye[2] = boxes[i].z, v->strip.view[2] = boxes[i].view;
        }
    }
    {   /* half widths whose reach wraps or is negative; none runs its dashes, for which some are a count of 0 */
        static const uint16_t widths[] = { 0x7fff, 0x8000, 0xffff, 0x2000 };

        for (unsigned i = 0; i < 4; i++) {
            snprintf(name, sizeof name, "width-%x", widths[i]);
            v = position_add_strip(name, 0x6a, -2, 300);
            v->strip.width = widths[i], v->strip.gate = 1;
        }
    }
    {   /* the marks: each gate by itself, and the dash counts */
        static const struct { const char *name; uint16_t gate, sign; uint32_t colour; } gates[] = {
            {"marks-gate-1", 1, 0, 0xf003}, {"marks-gate-2", 2, 0, 0xf003}, {"marks-negative", 0, 0x8000, 0xf003},
            {"marks-f00e", 0, 0, 0xf00e}, {"marks-1f00e", 0, 0, 0x1f00e},
        };

        for (unsigned i = 0; i < sizeof gates / sizeof *gates; i++) {
            v = position_add_strip(gates[i].name, 0x6a, 20, 1100);
            v->strip.gate = gates[i].gate, v->strip.sign = gates[i].sign, v->strip.colour = gates[i].colour;
        }
        for (unsigned i = 0; i < 2; i++) {   /* a count of 0 by either way to the dashes, stopped at its store */
            v = position_add_strip(i ? "dash-zero-quad" : "dash-zero-far", 0x6a, CLOSE, CLOSE + 2000);
            v->strip.width = 0x0800, v->strip.away = i ? 0 : 0x3a98, v->strip.stop = 0x206f4df9;
        }
    }
    {   /* the dash program's entry, its record of the state, and its ways out, after a quad and after a line */
        static const struct { const char *name; uint8_t nested; } nests[] = {
            {"record", NEST_RECORD}, {"stop", NEST_STOP}, {"invalid-entry", NEST_INVALID_ENTRY},
            {"invalid-later", NEST_INVALID_LATER}, {"dashes", NEST_DASHES},
        };

        for (unsigned line = 0; line < 2; line++)
            for (unsigned i = 0; i < sizeof nests / sizeof *nests; i++) {
                snprintf(name, sizeof name, "%s-%s", line ? "line" : "quad", nests[i].name);
                v = position_add_strip(name, 0x78, line ? MID : 100, line ? MID + 1500 : 1600);
                v->strip.dashes = nests[i].nested, v->strip.joint = 1;
                v->strip.last[0] = 0x22;     /* the word past NEST_RECORD's callback */
                v->strip.last[1] = 7, v->strip.words[2] = (uint16_t)-40, v->strip.words[3] = 11;
            }
    }
    {   /* the record again where the drawing before the program ends otherwise: cut by the view's edge, all outside it (the
         * quad's ends past two edges, so that only the cut shows it), a width of 0 for the divide, and differences from the
         * eye past a dword's sign.  line-rejected is past 0x3a98, or strip-far-3a98 would leave it without a record. */
        static const struct { const char *name; uint16_t away, width; int x0, y0, z0, x1, y1, z1; uint32_t eye; } ends[] = {
            {"line-clipped", 0x3a98, 16, -20000, 0, MID, 20, 0, MID + 1500, 0},
            {"line-rejected", 0x3a99, 16, -20000, 0, MID, -20000, 0, MID + 1500, 0},
            {"quad-clipped", 0, 16, -5000, 0, 100, 0, 0, 1600, 0}, {"quad-rejected", 0, 16, -5000, 0, 50, 0, 5000, 60, 0},
            {"line-zero", 0x3a98, 0x0800, 0, 0, MID, 0, 0, MID + 1500, 0}, {"quad-zero", 0, 0x0800, 0, 0, 100, 0, 0, 1600, 0},
            {"line-overflow", 0x3a98, 16, 0x6000, 0x6100, 0x7000, 0x6200, 0x6000, 0x7010, 0x80010000u},
        };

        for (unsigned i = 0; i < sizeof ends / sizeof *ends; i++) {
            struct position_strip *t = &(v = position_add_strip(ends[i].name, 0x6a, ends[i].z0, ends[i].z1))->strip;

            t->dashes = NEST_RECORD, t->away = ends[i].away, t->width = ends[i].width;
            t->last[0] = (uint16_t)ends[i].x0, t->last[1] = (uint16_t)ends[i].y0;
            t->words[1] = (uint16_t)ends[i].x1, t->words[2] = (uint16_t)ends[i].y1;
            if (ends[i].eye != 0)
                t->eye[0] = t->eye[1] = t->eye[2] = ends[i].eye;
        }
    }
    {   /* a light, then three segments in a row: a quad without the joint, a quad with it, and a line */
        static const uint16_t run[24] = {
            0x69, 0x0010, 0xffe0, 3, 40,  0x6a, 200, 5, 900,  0x78, 0x0018, 700, 9, 1900,  0x6c, 900, 2, 7000,
            0x6a, 0, 0, 0, 0, 0,
        };

        for (unsigned i = 0; i < 2; i++) {
            v = position_add_strip(i ? "run-shifted" : "run", 0x69, 0, 0);
            memcpy(v->strip.words, run, sizeof run);
            v->strip.shift = i ? 2 : 0;
            v->repeat = 4;
        }
    }
    {   /* 0x6f: 2 steps draw nothing, 3 are the first that do; a line and a divisor of 0 draw nothing either */
        static const struct { const char *name; uint16_t width; int z0, z1; } lights[] = {
            {"lights-2", 16, 100, 227}, {"lights-3", 16, 100, 228}, {"lights-9", 16, 100, 612},
            {"lights-line", 16, MID, 5000}, {"lights-zero", 0x4000, 100, 612},
        };

        for (unsigned i = 0; i < sizeof lights / sizeof *lights; i++) {
            v = position_add_strip(lights[i].name, 0x6f, lights[i].z0, lights[i].z1);
            v->strip.width = lights[i].width, v->strip.words[1] = i == 2 ? 30 : 0;
            v->strip.last[1] = 1, v->strip.words[2] = 1;
        }
    }
    for (unsigned i = 0; i < 2; i++) {       /* the program on the cells the operands are stored to */
        v = position_add_strip(i ? "overlap-78" : "overlap-6a", i ? 0x78 : 0x6a, 0, 0);
        v->strip.on_cells = i ? 2 : 4, v->strip.stop = i ? 0x206f4fe8 : 0x206f48be;
        for (unsigned j = 1; j < 5; j++)
            v->strip.words[j] = (uint16_t)(0x0111 * j);
    }
    {   /* GLOBAL's pointer written over by the segment: the near box and the distances use the new one, +0xd4d the old */
        v = position_add_strip("global-by-table", 0x6a, MID, MID + 1500);
        v->strip.moved = 1, v->strip.stop = 0x206f4ab9;
        v = position_add_strip("global-by-colour", 0x6a, 100, 1600);
        v->strip.moved = 2;
    }
    {   /* edge_lights by itself: the first index loses its high bits, the last keeps them */
        static const struct { const char *name; uint16_t first, last, steps; uint32_t table, from[3], to[3]; } edges[] = {
            {"edge-3", 0, 3, 3, 0, {0xffff0000u, 0x00010000, 0x00640000}, {0x00140000, 0x00030001, 0x00c80002}},
            {"edge-back", 1, 2, 5, 0, {0x00140000, 0x00100000, 0x02000000}, {0xffec0003u, 0xfff00001u, 0x00800001}},
            {"edge-wide", 0x1001, 0x1002, 4, 0x31e, {0, 0, 0x00500000}, {0x00080000, 0x00040000, 0x00a00000}},
        };

        for (unsigned i = 0; i < sizeof edges / sizeof *edges; i++) {
            v = position_add_strip(edges[i].name, 0, 0, 0);
            v->kind = POS_EDGE, v->strip.table = edges[i].table;
            v->strip.words[0] = edges[i].first, v->strip.words[1] = edges[i].last, v->strip.words[2] = edges[i].steps;
            memcpy(v->strip.vertices[0], edges[i].from, 12), memcpy(v->strip.vertices[1], edges[i].to, 12);
        }
    }
    {   /* 0x28.  At z = 100 the distance is 100 and 0xc80 over it 32: the size words 0x302 and 0x308 give 0x60 and 0x61 */
        static const struct { const char *name; uint16_t size; int x, y, z; uint8_t high; } lights[] = {
            {"light-size-0", 0x00ff, 10, 5, 100, 0}, {"light-size-1", 0x01ff, 10, 5, 100, 0},
            {"light-size-2", 0x0200, 10, 5, 100, 0}, {"light-size-ff", 0xff33, -10, 5, 100, 0},
            {"light-x-in", 0x0400, 199, 0, 100, 0}, {"light-x-out", 0x0400, 200, 0, 100, 0},
            {"light-x-low-in", 0x0400, -200, 0, 100, 0}, {"light-x-low-out", 0x0400, -201, 0, 100, 0},
            {"light-y-in", 0x0400, 0, 199, 100, 0}, {"light-y-out", 0x0400, 0, 200, 100, 0},
            {"light-y-low-in", 0x0400, 0, -200, 100, 0}, {"light-y-low-out", 0x0400, 0, -201, 100, 0},
            {"light-cap-60", 0x0200, 0, 0, 100, 3}, {"light-cap-61", 0x0800, 0, 0, 100, 3},
            {"light-cap-8000", 0x0200, 0, 0, 1, 0x0b},
        };

        for (unsigned i = 0; i < sizeof lights / sizeof *lights; i++) {
            v = position_add_light(lights[i].name, lights[i].size, lights[i].x, lights[i].y, lights[i].z);
            v->strip.high = lights[i].high;
        }
        v = position_add_light("light-divides", 0x0400, 199, -199, 100);    /* both quotients past a word */
        v->strip.scale[0] = 0x7fff, v->strip.scale[2] = 0x7ffe;
        /* the high words equal: x is taken four times over, and z would give a distance one less */
        v = position_add_light("light-tie", 0x0400, 100, 2, 100);
        v->strip.eye[0] = 0x4000, v->strip.eye[2] = 0xc000;
        v = position_add_light("light-distance-0", 0x0400, 0, 0, 0);        /* 0.6 off, a depth of 1 by a view of 2 */
        v->strip.eye[2] = 0xffff6666u, v->strip.view[2] = 0x7fff;
        v = position_add_light("light-behind", 0x0400, 10, 5, -100);        /* z below the eye's, seen by a view turned round */
        v->strip.view[2] = 0xc000;
        v = position_add_light("light-far", 0x0400, -30000, 12000, 32000);  /* the sums past a dword's sign */
        v->strip.eye[0] = 0x3a980000, v->strip.eye[1] = 0xb1e00000u;
    }
}
