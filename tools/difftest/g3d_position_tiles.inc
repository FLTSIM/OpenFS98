/* The g2r2 vectors (story 1.9g2r2), included by g3d_position_suite.inc: the ground tile opcode (0x3d, 0x206ea8b2) with
 * its modes, names and corners, on the grids' point table and view.  The modes' built-in programs (0x206fe47a, fe4ac
 * and the tables at 0x206fde61 and 0x206ff4d2) are replaced by programs that call back into the harness. */

/* Where a mode's program is planted: one for each of the 16 entries of mode 0x33's table. */
static uint32_t position_optile_program(unsigned index)
{
    return program_address(position_pc + 0x200 + 0x20 * index);
}

static struct position_vector *position_add_optile(const char *name, uint8_t mode, uint8_t kind)
{
    struct position_vector *v = position_add_grid(name, POS_OPTILE);

    /* kind and edge flags, mode, the sizes' two dwords, the height's, the texture origins, the seed */
    static const uint16_t words[11] = { 0, 0, 0x200, 0, 0x200, 0, 0, 0, 0x123, 0x456, 0x789 };

    memcpy(v->op.words, words, sizeof words);
    v->op.words[0] = (uint16_t)(0x5a00 | kind), v->op.words[1] = mode;
    v->op.names = 1, v->op.nest = NEST_RECORD;
    v->op.map917c = mode == 0x22;          /* mode 0x22 does nothing with 0x206f917c clear */
    v->op.eye[0] = -672, v->op.eye[1] = 10, v->op.eye[2] = -1200;     /* every corner in view */
    return v;
}

static void position_setup_optile(const struct position_vector *v)
{
    const struct position_optile *o = &v->op;
    uint8_t *image = cur->image, *g = global;
    static const int8_t yaws[4][4] = { {1, 0, 0, 1}, {-1, 0, 0, -1}, {0, 1, -1, 0}, {0, -1, 1, 0} };
    uint16_t view[9] = { 0 };

    w16(position_pc, 0x3d);
    position_words(position_pc + 2, o->words, 11);
    w16(g + 0x39c, o->names), w16(g + 0x11bc, 1), w16(g + 0x12a4, 0x12a4);
    w16(g + 0x248, o->season), w16(g + 0x566, o->south ? 0x8000 : 0);
    w32(g + 0x320, 0x10000);
    for (unsigned i = 0; i < 3; i++)     /* the eye's 48-bit offsets: x, y, z */
        position_put48(g + 0x2fe + 0xc * i, (uint64_t)((int64_t)o->eye[i] * 0x10000 + (i == 1 ? v->words[0] : 0)));
    view[0] = (uint16_t)(0x4000 * yaws[o->yaw][0]), view[6] = (uint16_t)(0x4000 * yaws[o->yaw][1]);
    view[4] = 0x4000;
    view[2] = (uint16_t)(0x4000 * yaws[o->yaw][2]), view[8] = (uint16_t)(0x4000 * yaws[o->yaw][3]);
    position_words(g + 0xce8, view, 9);
    w16(g + 0xd42, 0), w16(image + 0x159, 0);
    w16(image + 0x1d9, o->ground[0]), w16(image + 0x1db, o->ground[1]), w16(image + 0x1dd, 0);
    w16(image + 0x17c, o->map917c);
    w32(image + 0x19c, 0x11223344);                          /* a context, which modes 0x11 and 0x55 take away */
    for (unsigned i = 0; i < 16; i++) {
        position_nested_program(position_pc + 0x200 + 0x20 * i, o->nest);
        w32(image + 0x4e61 + 4 * i, position_optile_program(i));
        if (i < 4)
            w32(image + 0x64d2 + 4 * i, position_optile_program(i));
    }
    position_nested_program(image + 0x547a, o->nest);        /* 0x206fe47a, modes 0x11 and 0x55 */
    position_nested_program(image + 0x54ac, o->nest);        /* 0x206fe4ac, mode 0x22 */
}

static void position_build_optiles(void)
{
    static const uint8_t modes[] = { 0x00, 0x66, 0x22, 0x11, 0x55, 0x33, 0x44 };
    struct position_vector *v;
    char name[40];

    {   /* each detail limit and the magnitude below it, both signs (the magnitude is the one's complement) */
        static const uint16_t limits[] = { 0x36, 0x54, 0x70, 0x90, 0xa0 };

        for (unsigned i = 0; i < 5; i++)
            for (unsigned negative = 0; negative < 2; negative++)
                for (unsigned at = 0; at < 2; at++) {
                    uint16_t limit = (uint16_t)(limits[i] - !at);

                    snprintf(name, sizeof name, "dt-%x-%c-%u", limits[i], negative ? 'n' : 'p', at);
                    v = position_add_optile(name, 0, 1);
                    v->op.words[8] = negative ? (uint16_t)-(int)((limit + 1) << 5) : (uint16_t)((limit << 5) + (at ? 0 : 31));
                }
    }
    {   /* the 48-bit height: each borrow and each carry */
        /* y, low: GLOBAL +0x30a's 48 bits before the add, y * 0x10000 + low.  low is kept in v->words[0] (unused by
         * this kind): a new field would grow the vectors and move the harness's GLOBAL, whose address some records hold */
        static const struct { const char *name; uint16_t ground[2], height[2]; int32_t y; uint16_t low; } heights[] = {
            {"h-borrow-low", {1, 0}, {0, 0}, 0, 0}, {"h-borrow-mid", {0, 1}, {0, 0}, 0, 0},
            {"h-borrow-stops", {1, 0}, {0, 1}, 0, 0}, {"h-carry-low", {0, 0}, {0xffff, 0}, 1, 1},
            {"h-carry-all", {0, 0}, {1, 0}, -1, 0xffff}, {"h-carry-mid", {0, 0}, {0, 0xffff}, 1, 0},
        };

        for (unsigned i = 0; i < sizeof heights / sizeof *heights; i++) {
            v = position_add_optile(heights[i].name, 0x66, 1);
            memcpy(v->op.ground, heights[i].ground, 4);
            v->op.words[6] = heights[i].height[0], v->op.words[7] = heights[i].height[1];
            v->op.eye[1] = heights[i].y, v->words[0] = heights[i].low;
        }
    }
    for (unsigned m = 0; m < sizeof modes; m++)
        for (unsigned map = 0; map < 2; map++) {
            snprintf(name, sizeof name, "m%02x-%s", modes[m], map ? "set" : "clear");
            v = position_add_optile(name, modes[m], 1);
            v->op.map917c = (uint16_t)map;
        }
    {   /* the kinds' limits and hex digits 9 and a: the texture's name */
        static const uint8_t kinds[] = { 0x0e, 0x0f, 0x7f, 0x80, 0x8f, 0x90, 0x19, 0x1a, 0x9a, 0xa9 };

        for (unsigned i = 0; i < sizeof kinds; i++) {
            snprintf(name, sizeof name, "tx-%02x", kinds[i]);
            position_add_optile(name, 0x66, kinds[i]);
        }
    }
    for (unsigned m = 0x33; m <= 0x44; m += 0x11)      /* kinds 6 and 7 add to the index; 5 and 8 do not */
        for (uint8_t kind = 5; kind <= 8; kind++) {
            snprintf(name, sizeof name, "m%02x-k%02x", m, kind);
            position_add_optile(name, (uint8_t)m, kind);
        }
    for (unsigned kind = 0xd; kind <= 0xe; kind++)     /* by season, north and south */
        for (unsigned season = 0; season < 4; season++)
            for (unsigned south = 0; south < 2; south++) {
                snprintf(name, sizeof name, "m22-%02x-s%u-%c", kind, season, south ? 's' : 'n');
                v = position_add_optile(name, 0x22, (uint8_t)kind);
                v->op.season = (uint16_t)season, v->op.south = (uint8_t)south;
            }
    {   /* kinds 0x80 and up read past the height table; a season whose index wraps; no names, so no program */
        static const uint8_t kinds[] = { 0x80, 0x8e, 0xc1, 0xf3, 0x7c, 0x15 };

        for (unsigned i = 0; i < sizeof kinds; i++) {
            snprintf(name, sizeof name, "m22-h%02x", kinds[i]);
            position_add_optile(name, 0x22, kinds[i]);
        }
        position_add_optile("m22-wrap", 0x22, 0x0d)->op.season = 0x8001;
        v = position_add_optile("m22-noname", 0x22, 2);
        v->op.names = 0;
        for (unsigned i = 0; i < 2; i++) {          /* the season a table ignores when its first dword is 1 */
            snprintf(name, sizeof name, "m22-name-%u", i);
            position_add_optile(name, 0x22, (uint8_t)(i ? 0x0b : 0x00))->op.season = 2;
        }
    }
    for (unsigned lit = 0x88; lit <= 0x89; lit++)
        for (unsigned map = 0; map < 2; map++)
            for (unsigned m = 0x11; m <= 0x55; m += 0x44) {
                snprintf(name, sizeof name, "m%02x-k%02x-%s", m, lit, map ? "set" : "clear");
                v = position_add_optile(name, (uint8_t)m, (uint8_t)lit);
                v->op.map917c = (uint16_t)map;
            }
    {   /* which corner brings the running AND to 0 (nv: none of them is itself in view), or none */
        static const struct { const char *name; uint8_t yaw; int32_t eye[3]; } corners[] = {
            {"c0", 0, {-672, 10, -1200}}, {"c1", 0, {-1152, 10, -1200}}, {"nv1", 3, {48, 10, -48}},
            {"c2", 0, {-1200, 10, -1200}}, {"nv2", 0, {-192, 10, 240}}, {"c3", 1, {-1200, 10, 720}},
            {"nv3", 1, {-240, 10, -240}}, {"out", 0, {-1200, 10, -672}},
        };
        static const uint8_t drawn[] = { 0x11, 0x33, 0x44 };

        for (unsigned m = 0; m < sizeof drawn; m++)
            for (unsigned i = 0; i < sizeof corners / sizeof *corners; i++) {
                snprintf(name, sizeof name, "m%02x-%s", drawn[m], corners[i].name);
                v = position_add_optile(name, drawn[m], 1);
                v->op.yaw = corners[i].yaw;
                memcpy(v->op.eye, corners[i].eye, sizeof corners[i].eye);
            }
    }
    {   /* what each of the four programs does besides recording */
        static const struct { const char *name; uint8_t nest; } nests[] = {
            {"origin", NEST_ORIGIN}, {"stop", NEST_STOP}, {"invalid", NEST_INVALID_ENTRY}, {"later", NEST_INVALID_LATER},
        };
        static const uint8_t drawn[] = { 0x11, 0x33, 0x44, 0x22 };

        for (unsigned m = 0; m < sizeof drawn; m++)
            for (unsigned i = 0; i < sizeof nests / sizeof *nests; i++) {
                snprintf(name, sizeof name, "m%02x-%s", drawn[m], nests[i].name);
                v = position_add_optile(name, drawn[m], 1);
                v->op.nest = nests[i].nest;
            }
    }
    {   /* which kinds scatter after the tile (with 0x206f917c clear the scatter only marks 0x206f931c and fdc37) */
        static const uint8_t kinds[] = { 0x80, 0x81, 0x82, 0x83, 0x8d, 0x8e };

        for (unsigned i = 0; i < sizeof kinds; i++)
            for (unsigned m = 0x11; m <= 0x44; m += 0x33) {
                snprintf(name, sizeof name, "m%02x-after-%02x", m, kinds[i]);
                position_add_optile(name, (uint8_t)m, kinds[i]);
            }
    }
}
