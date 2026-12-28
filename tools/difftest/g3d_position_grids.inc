/* The g2r1 vectors (story 1.9g2r1), included by g3d_position_suite.inc: the cell walk (0x206e8d73), a ground grid (0x15),
 * a textured or flat ground tile (0x206ea5a6) and single cells (0x206e9508, 0x206e9e2f), on the strips' GLOBAL and view.
 *
 * The point table and the tile's vertex block are one buffer of their own (the lane's memory stays where the earlier
 * slices' vectors have it), with 64K below it for the cells' addresses past index 0x7ff and 128K from it on. */
static uint8_t *position_grid_block;

static struct position_vector *position_add_grid(const char *name, uint8_t kind)
{
    static const struct position_strip plain = {
        .dashes = NEST_DASHES, .colour = 0xf003, .scale = {0x140, 0xa0, 0xf0, 0x78}, .view = {0x4000, 0x4000, 0x4000},
        .ambient = 0x2000,
    };
    struct position_vector *v = position_add(name, kind);

    v->strip = plain;
    v->grid = (struct position_grid){ .cols = 2, .rows = 2, .dx = 100, .dz = 100, .z0 = 900, .range = 0x1388,
                                      .size = {0x200, 0x200}, .capacity = 0x400, .textured = 1, .height = 40 };
    v->strip.eye[1] = 200u << 16;           /* above the ground: the cells face the eye */
    return v;
}

static void position_setup_grid(const struct position_vector *v)
{
    const struct position_grid *t = &v->grid;
    uint8_t *image = cur->image, *g = global, *block;

    if (!position_grid_block) {
        uint8_t *memory = VirtualAlloc(NULL, 0x30000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

        if (!memory) {
            printf("G3D position: no memory for the grids\n");
            exit(3);
        }
        position_grid_block = memory + 0x10000 + position_placement * 0x100;
#if defined(G3D_POSITION_NEGATIVE) && G3D_POSITION_NEGATIVE == 4   /* the point table too: a tile's scatter records it */
        position_grid_block = memory + 0x10000;
#endif
    }
    block = position_grid_block;
    memset(block - 0x10000, 0, 0x2ff00);
    position_setup_strip(v);
    position_run_now = 0;
    position_moved = NULL;
    w32(image + 0x12a, program_address(block));
    w32(image + 0x4c16, program_address(block));                /* 0x206fdc16 */
    w16(image + 0x4922, t->cols), w16(image + 0x4924, t->rows);
    w16(image + 0x4926, t->dx), w16(image + 0x4928, t->dz);
    w16(image + 0x492a, t->range), w16(image + 0x492c, t->range);
    w16(image + 0x492e, (uint16_t)(t->cols + 1)), w16(image + 0x4930, (uint16_t)(t->rows + 1));
    w32(image + 0x4932, (uint32_t)(int32_t)(int16_t)(uint16_t)(t->cols + 1) << 4);
    w16(image + 0x1ef, t->x0), w16(image + 0x1f1, t->z0);
    w16(g + 0x832, 0x0832), w16(g + 0xc90, 0x0c90), w16(g + 0xc94, 0x0c94), w16(g + 0xc9c, 0x0c9c);
    w16(g + 0xdca, t->map), w16(g + 0x3a8, 1), w16(g + 0x39e, t->textured), w16(g + 0x11bc, 1);
    image[0x125] = 0x5a, w16(image + 0xf6, 0x5a5a);
    switch (v->kind) {
    case POS_GRID: {
        uint16_t head[9] = { 0x15, t->cols, t->rows, t->dx, t->dz, t->x0, t->z0, 0, t->height };
        unsigned vertices = (t->cols + 1u) * (t->rows + 1u);

        position_words(position_pc, head, 9);
        for (unsigned i = 0; i < 64; i++) {      /* a texture word and a height for each vertex; no more are read */
            w16(position_pc + 18 + 4 * i, (uint16_t)(0x0305 * i + 0x1122));
            w16(position_pc + 20 + 4 * i, t->flat ? 0 : (uint16_t)((i * 7) % (vertices > 1 ? 23 : 2)));
        }
        break;
    }
    case POS_GTILE:
    case POS_CELL:
    case POS_OPTILE:
        w16(image + 0x4c1f, (uint16_t)t->size[0]), w16(image + 0x4c21, (uint16_t)(t->size[0] >> 16));
        w16(image + 0x4c23, (uint16_t)t->size[1]), w16(image + 0x4c25, (uint16_t)(t->size[1] >> 16));
        w16(image + 0x4c31, t->textured);
        image[0x4c1d] = t->edges, image[0x4c57] = t->shift;
        w16(image + 0x1e1, t->origin[0]), w16(image + 0x1e9, t->origin[1]);
        w16(image + 0x4c0e, t->origin[0]), w16(image + 0x4c10, t->origin[1]);
        w16(image + 0x4c1a, t->capacity);
        w16(image + 0x4c12, 0x4000), w16(image + 0x4c14, 0x6912), w16(image + 0x4bfa, t->height);
        w32(image + 0x4940, 0x00110001), w32(image + 0x4944, 0x00120002);
        for (unsigned i = 0; i < 256; i++)       /* the corner heights (0x206fdcf1), indexed by byte */
            w16(image + 0x4cf1 + i, (uint16_t)((i * 0x1357u) & 0x3fff));
        break;
    default:
        break;
    }
}

static unsigned position_arrivals;

static int position_grid_stops(uint32_t at)
{
    return position_vector->strip.stop == at &&
           (position_vector->kind < POS_WALK || ++position_arrivals > position_vector->grid.arrivals);
}

/* The state the walk, grid and tile routines write: whatever changed in the image and GLOBAL (the walk's saved words, the
 * cells' cells and the vertex copies among them), the point table or vertex block, and what HG2D was given. */
/* g2r2: the texture's name and the two lit words modes 0x33 and 0x44 keep are pointers into a side's own image, so as the
 * CD's addresses and not among the bytes */
static void position_optile_name(void)
{
    if (position_vector->kind == POS_OPTILE)
    {
        position_pointer("pdc2d", 0x4c2d), position_pointer("pdce9", 0x4ce9), position_pointer("pdced", 0x4ced);
    }
}

static void position_grid_state(void)
{
    printf(" wimage=0");
    for (unsigned i = 0; i < IMAGE_SIZE; i++)
        if (cur->image[i] != position_image_before[i] && i - 0x126 >= 4 &&
            (position_vector->kind != POS_OPTILE || (i - 0x4c2d >= 4 && i - 0x4ce9 >= 8)))
            printf("%05x%02x", i, cur->image[i]);
    printf(" wglobal=0");
    for (unsigned i = 0; i < sizeof global; i++)
        if (position_g[i] != position_global_before[i])
            printf("%04x%02x", i, position_g[i]);
    position_pointer("p9126", 0x126);
    printf(" block=%08x", fnv(position_grid_block, 0x8000));
    printf(" draws=%08x drawn=%08x", cur->length, fnv((const uint8_t *)cur->transcript, cur->length));
    position_optile_name();
}

/* A walk's cell: BX the column, CX the row.  With `nest`, the first cell starts another walk, on a 2 x 1 grid. */
void position_walk(void);
__asm__(".text\n_position_walk:\n\tpushal\n\tmovl %esp, %eax\n\tpushl %eax\n\tcld\n\t"
        "call _position_walk_event\n\taddl $4, %esp\n\tpopal\n\tret\n");
void position_walk_event(const uint32_t *pushed);
void __attribute__((used)) position_walk_event(const uint32_t *pushed)
{
    static unsigned inner;
    uint32_t r[7] = { 0 };

    r[1] = cur == &retail ? pushed[4] : *position_modeled[1];
    r[2] = cur == &retail ? pushed[6] : *position_modeled[2];
    position_record_live("walk", r, 0, position_cw(), NULL, NULL, 0, LIVE_B | LIVE_C, POSITION_TYPED | LIVE_B | LIVE_C);
    if (!position_vector->grid.nest || inner++)
        return;
    {
        uint8_t *image = cur->image;
        uint16_t cols = r16(image + 0x4922), rows = r16(image + 0x4924);

        w16(image + 0x4922, 2), w16(image + 0x4924, 1);
        if (cur == &retail) {
            uint32_t a = (uint32_t)(uintptr_t)position_walk, b;

            __asm__ __volatile__("pushal\n\tcall *%1\n\tpopal" : "+a"(a), "=b"(b) : "1"(0x206e8d73) : "memory", "cc");
        } else {
            uint32_t (*call_ours)(uint32_t, uint32_t) = ours_coff_symbol("_g3dpcl");

            call_ours(POS_WALK, (uint32_t)(uintptr_t)position_walk);
        }
        w16(image + 0x4922, cols), w16(image + 0x4924, rows);
    }
    inner = 0;
    position_record_live("nested", r, 0, position_cw(), NULL, NULL, 0, 0, POSITION_TYPED);
}

static void position_build_grids(void)
{
    struct position_vector *v;
    char name[40];

    {   /* the walk: the eye in each of the nine regions round a 3 x 3 grid (cells -1, 1 and 3 each way) */
        static const int at[3] = { -150, 150, 350 };

        for (unsigned z = 0; z < 3; z++)
            for (unsigned x = 0; x < 3; x++) {
                snprintf(name, sizeof name, "walk-%u%u", x, z);
                v = position_add_grid(name, POS_WALK);
                v->grid.cols = v->grid.rows = 3, v->grid.z0 = 0;
                v->strip.eye[0] = (uint32_t)at[x] << 16, v->strip.eye[2] = (uint32_t)at[z] << 16;
            }
    }
    {   /* less than one cell before the origin; one cell; a cut range; the two repaired divides; a walk within a walk */
        static const struct { const char *name; uint16_t cols, rows, dx, dz, range; int x, z; uint8_t nest; } walks[] = {
            {"walk-before", 3, 3, 100, 100, 0x1388, -50, -99, 0}, {"walk-one", 1, 1, 100, 100, 0x1388, 50, 50, 0},
            {"walk-cut", 5, 5, 100, 100, 1, 250, 250, 0}, {"walk-cut-0", 5, 4, 100, 100, 0, 150, 350, 0},
            {"walk-divide-0", 3, 3, 0, 0, 0x1388, 150, -150, 0}, {"walk-divide-over", 3, 3, 0xffff, 0xffff, 0x1388, -32768, -32768, 0},
            {"walk-nested", 3, 2, 100, 100, 0x1388, 150, 50, 1},
        };

        for (unsigned i = 0; i < sizeof walks / sizeof *walks; i++) {
            v = position_add_grid(walks[i].name, POS_WALK);
            v->grid.cols = walks[i].cols, v->grid.rows = walks[i].rows, v->grid.dx = walks[i].dx, v->grid.dz = walks[i].dz;
            v->grid.range = walks[i].range, v->grid.nest = walks[i].nest, v->grid.z0 = 0;
            v->strip.eye[0] = (uint32_t)walks[i].x << 16, v->strip.eye[2] = (uint32_t)walks[i].z << 16;
        }
    }
    {   /* 0x15 in view and behind the eye; each floor limit on it and one past (x0 0, width 200, z0 900, depth 200, top 40) */
        static const struct { const char *name; int x, y, z; uint8_t flat; } eyes[] = {
            {"grid-in", 0, 200, 0, 0}, {"grid-out", 0, 200, 20000, 0}, {"grid-flat", 100, 200, 0, 1},
            {"floor-x0", 0, 30, 1000, 0}, {"floor-x0-out", -1, 30, 1000, 0}, {"floor-x1", 200, 30, 1000, 0},
            {"floor-x1-out", 201, 30, 1000, 0}, {"floor-z0", 100, 30, 900, 0}, {"floor-z0-out", 100, 30, 899, 0},
            {"floor-z1", 100, 30, 1100, 0}, {"floor-z1-out", 100, 30, 1101, 0}, {"floor-top", 100, 40, 1000, 0},
            {"floor-top-out", 100, 41, 1000, 0}, {"eye-over-cell", 50, 0, 950, 1},
        };

        for (unsigned i = 0; i < sizeof eyes / sizeof *eyes; i++) {
            v = position_add_grid(eyes[i].name, POS_GRID);
            v->grid.flat = eyes[i].flat;
            v->strip.eye[0] = (uint32_t)eyes[i].x << 16, v->strip.eye[1] = (uint32_t)eyes[i].y << 16;
            v->strip.eye[2] = (uint32_t)eyes[i].z << 16;
        }
    }
    {   /* the facing sums on a level grid, both parities: the eye's height 0, one 65536th under, over, and with a low half
         * that carries into the high dword */
        static const uint32_t heights[] = { 0, 0xffffffffu, 1, 0xffff, 0xffff0001u };

        for (unsigned i = 0; i < sizeof heights / sizeof *heights; i++)
            for (unsigned h = 0; h < 2; h++) {
                snprintf(name, sizeof name, "facing-%u-%u", i, h);
                v = position_add_grid(name, POS_GRID);
                v->grid.flat = !h, v->grid.cols = v->grid.rows = 2;
                v->strip.eye[0] = 0x00320001u, v->strip.eye[1] = heights[i], v->strip.eye[2] = 0x03b60001u;
            }
    }
    {   /* (a) the skip from 0x1fff and 0x2000 vertices; (b) a cell size of 0, stopped after 20 arrivals */
        for (unsigned i = 0; i < 2; i++) {
            v = position_add_grid(i ? "skip-2000" : "skip-1fff", POS_GRID);
            v->grid.cols = (uint16_t)(0x1ffe + i), v->grid.rows = 0, v->strip.stop = 0x206e93dc;
            v->strip.eye[2] = 20000u << 16;
            v = position_add_grid(i ? "loop-dz-0" : "loop-dx-0", POS_GRID);
            *(i ? &v->grid.dz : &v->grid.dx) = 0, v->strip.stop = 0x206e948e, v->grid.arrivals = 20;
        }
    }
    {   /* (c) 0x10000 vertices pass the check; 0x3ff, 0x400 and 0x401 against a capacity of 0x400; a repaired divide */
        static const struct { const char *name; uint32_t x, z; uint16_t capacity; uint32_t stop; } counts[] = {
            {"count-10000", 0xff00, 0xff00, 0x400, 0x206ea68c}, {"count-3ff", 0x2000, 0x1e00, 0x400, 0},
            {"count-400", 0x1f00, 0x1f00, 0x400, 0}, {"count-401", 0x2800, 0x1800, 0x400, 0},
            {"count-repaired-x", 0x01000000, 0x200, 0x400, 0}, {"count-repaired-z", 0x200, 0x01000000, 0x400, 0},
            {"count-wrap", 0xff00, 0xff00, 0x400, 0},     /* 0x10000 again, seen from past its box: nothing is written */
        };

        for (unsigned i = 0; i < sizeof counts / sizeof *counts; i++) {
            v = position_add_grid(counts[i].name, POS_GTILE);
            v->grid.size[0] = counts[i].x, v->grid.size[1] = counts[i].z, v->grid.capacity = counts[i].capacity;
            v->strip.stop = counts[i].stop, v->strip.eye[2] = 0x7fff0000u;
        }
    }
    for (unsigned map = 0; map < 2; map++)          /* flat (a capacity of 4) off and on the map, seen */
        for (unsigned textured = 0; textured < 2; textured++) {
            snprintf(name, sizeof name, "tile-flat-%u%u", map, textured);
            v = position_add_grid(name, POS_GTILE);
            v->grid.capacity = 4, v->grid.map = (uint16_t)map, v->grid.textured = (uint16_t)textured;
            v->grid.size[0] = 0x300, v->grid.size[1] = 0x200;
            v->strip.eye[2] = (uint32_t)-900 << 16;
        }
    for (unsigned textured = 0; textured < 2; textured++)   /* drawn: seen from each side of it, and from below */
        for (unsigned i = 0; i < 4; i++) {
            static const int eyes[4][3] = { {0, 200, -900}, {-700, 100, -700}, {700, 100, -700}, {0, -100, -900} };

            snprintf(name, sizeof name, "tile-%c-%u", textured ? 't' : 's', i);
            v = position_add_grid(name, POS_GTILE);
            v->grid.textured = (uint16_t)textured, v->grid.edges = i == 3 ? 0xff : 0;
            v->grid.size[0] = 0x200, v->grid.size[1] = 0x300;
            v->strip.eye[0] = (uint32_t)eyes[i][0] << 16, v->strip.eye[1] = (uint32_t)eyes[i][1] << 16;
            v->strip.eye[2] = (uint32_t)eyes[i][2] << 16;
        }
    for (unsigned edges = 0; edges < 256; edges++) {    /* every edge byte on one cell, out of view */
        snprintf(name, sizeof name, "whole-11-%02x", edges);
        v = position_add_grid(name, POS_GTILE);
        v->grid.size[0] = v->grid.size[1] = 0x100, v->grid.edges = (uint8_t)edges, v->strip.eye[2] = 0x70000000u;
    }
    {   /* and both nibbles on one row, one column and more of each */
        static const uint8_t edges[] = { 0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 3, 0xc, 0x30, 0xc0, 0xf, 0xf0, 0xff };
        static const uint32_t sizes[3][2] = { {0x100, 0x400}, {0x400, 0x100}, {0x300, 0x300} };

        for (unsigned s = 0; s < 3; s++)
            for (unsigned i = 0; i < sizeof edges; i++) {
                snprintf(name, sizeof name, "whole-%u-%02x", s, edges[i]);
                v = position_add_grid(name, POS_GTILE);
                v->grid.size[0] = sizes[s][0], v->grid.size[1] = sizes[s][1], v->grid.edges = edges[i];
                v->strip.eye[2] = 0x70000000u;
            }
    }
    for (unsigned shift = 0; shift < 6; shift++)    /* the diagonal's parity: each shift, the origins either sign */
        for (unsigned sign = 0; sign < 2; sign++) {
            snprintf(name, sizeof name, "detail-shift-%u-%u", shift, sign);
            v = position_add_grid(name, POS_GTILE);
            v->grid.shift = (uint8_t)shift, v->grid.edges = 0xff;
            v->grid.origin[0] = (uint16_t)(sign ? -(1 << shift) : 1 << shift), v->grid.origin[1] = sign ? 0xffc0 : 0x0040;
            v->strip.eye[2] = (uint32_t)-900 << 16;
        }
    {   /* a cell's and a vertex's address at the index where the two widths part, stopped before the read */
        static const uint16_t indices[] = { 0x7ff, 0x800, 0x1000 };
        static const struct { const char *name; uint8_t tile; uint16_t col, row; uint32_t stop; } cells[] = {
            {"cell-even", 0, 1, 0, 0x206e9674}, {"cell-odd", 0, 0, 0, 0x206e9573},
            {"tcell-even", 1, 1, 0, 0x206ea067}, {"tcell-odd", 1, 0, 0, 0x206e9f0c},
            {"vertex", 1, 1, 0, 0x206ea3b4},
        };

        for (unsigned c = 0; c < sizeof cells / sizeof *cells; c++)
            for (unsigned i = 0; i < 3; i++) {
                snprintf(name, sizeof name, "%s-%x", cells[c].name, indices[i]);
                v = position_add_grid(name, POS_CELL);
                v->grid.tile = cells[c].tile, v->strip.stop = cells[c].stop, v->grid.shift = 0;
                /* the index is row * (columns + 1) + column: the column's parity picks the case */
                v->grid.cell[0] = cells[c].col, v->grid.cell[1] = 1;
                v->grid.cols = (uint16_t)(indices[i] - cells[c].col - 1);
                v->strip.eye[0] = v->strip.eye[2] = 0, v->strip.eye[1] = 0;
            }
    }
}
