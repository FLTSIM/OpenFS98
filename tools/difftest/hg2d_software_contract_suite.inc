/* Directed witnesses run apart from the N-scenario operation and fault totals. */
#define SOFTWARE_SCRATCH_SENTINEL 0x13579bdfu

static uint32_t software_writes[2];

static void software_preserved(void)
{
    scalar_expect("active close EBX", draw_registers[1], 0xb0b0b0b0);
    scalar_expect("active close ESI", draw_registers[4], 0xe0e0e0e0);
    scalar_expect("active close EDI", draw_registers[5], 0xf0f0f0f0);
}

static void software_scratch(uint32_t offset, uint32_t depth)
{
    uint32_t scratch = WORD(images[side], offset);
    scalar_expect("software scratch write", scratch, draw_entry_sp - depth);
    software_writes[side] += scratch != SOFTWARE_SCRATCH_SENTINEL;
}

static void software_drawing(void)
{
    static const uint32_t flags[] = {0x813, 0x0c6};
    static const uint32_t nop_registers[] = {
        0xaabbccdd, 0xb0b0b0b0, 0xc0c0c0c0, 0xd0d0d0d0,
        0xe0e0e0e0, 0xf0f0f0f0, 0xbebebebe,
    };
    draw_reset();
    for (uint32_t seed = 0; seed < 2; seed++) {
        draw_entry_flags = flags[seed];
        DRAW(0x20, 4, 5, 0, 0);
        draw_entry_flags = 0;
        for (uint32_t reg = 0; reg < 7; reg++)
            scalar_expect("software no-op register", draw_registers[reg], nop_registers[reg]);
    }
}

static void software_primitives(void)
{
    draw_reset();
    GLOBAL_HALF(0xdce) = 1;
    WORD(global, 0x2ec) = 0x695a;
    DRAW(0x1c, 2, 2, 0, 0);
    DRAW(0x2c, 4, 6, 2, 0);
    DRAW(0x30, 8, 2, 4, 0);
    DRAW(0x34, 2, 5, 5, 5);
    DRAW(0x38, 2u << 16, 6u << 16, 5u << 16, 6u << 16);
    DRAW(0x3c, 2, 7, 3, 3);
}

static void software_gouraud(void)
{
    matrix_reset();
    GLOBAL_HALF(0xdce) = 1;
    gouraud_submit(4, 4, 1, 0x1000);
    gouraud_submit(12, 4, 1, 0x1000);
    drawing(0x78, draw_surface(), 0, 0, 0, 0, 0);
}

static void software_blit(void)
{
    draw_reset();
    memset(blit_record, 0, sizeof blit_record);
    blit_record[0x88 / 4] = surface[2];
    blit_record[0x90 / 4] = surface[4];
    HALF(images[side], 0x34ca) = 5;
    images[side][0x94e + 5] = 0x67;
    blit_call(0x1007, 4, 7, 0, 0, 0, 0, affine_pixels);
    scalar_expect("solid blit pixel", *(uint8_t *)(uintptr_t)(row_storage[23] + 4), 0x67);
}

static void software_disc(void)
{
    draw_reset();
    memset(disc_record, 0, sizeof disc_record);
    disc_record[7] = ADDRESS(disc_view);
    memcpy(disc_record + 32, surface, sizeof surface);
    disc_view[0] = disc_view[1] = 32;
    disc_view[2] = (uint32_t)-24;
    disc_view[3] = 24;
    WORD(global, 0x3c0) = 0x695a;
    disc_submit(0, 16, 12);
    scalar_expect("disc center pixel", *(uint8_t *)(uintptr_t)(row_storage[28] + 16), 0x5a);
}

static void software_vertex(void)
{
    matrix_reset();
    GLOBAL_HALF(0xc90) = 0;
    draw_entry_ecx = 0x12345678;
    polygon_submit(3, 4, 1);
    scalar_expect("software vertex ECX", draw_registers[2], draw_entry_ecx);
    draw_entry_ecx = 0xc0c0c0c0;
}

static void software_projective_case(uint32_t plane, uint32_t fog)
{
    matrix_reset();
    projective_fog_mode = fog;
    projective_case(1, 0);
    projective_fog_mode = 0;
    GLOBAL_HALF(0x2f4) = !plane;
    memset(matrix_pixels, 0xa5, sizeof matrix_pixels);
    WORD(images[side], 0x4164) = SOFTWARE_SCRATCH_SENTINEL;
}

static void software_matrix_ordinary(void)
{
    software_projective_case(0, 0);
    projective_point(4, 4); projective_point(12, 5); projective_point(4, 8);
    projective_finish();
    software_scratch(0x4164, 64);
}

static void software_matrix_flat(void)
{
    software_projective_case(0, 0);
    projective_point(4, 4); projective_point(12, 4);
    projective_finish();
    software_scratch(0x4164, 68);
}

static void software_fog_shortcut(void)
{
    software_projective_case(0, 1);
    WORD(global, 0xce0) = 0u - 16384;
    GLOBAL_HALF(0xe88) = 2048;
    GLOBAL_HALF(0xcfc) = GLOBAL_HALF(0xd02) = 0;
    WORD(global, 0xd10) = 0;
    projective_fog_mode = 1;
    projective_point(4, 4); projective_point(12, 4);
    projective_finish();
    projective_fog_mode = 0;
    scalar_expect("fog shortcut row", images[side][0x41c5], 15);
    scalar_expect("fog shortcut scratch", WORD(images[side], 0x4164), SOFTWARE_SCRATCH_SENTINEL);
}

static void software_plane_walk(void)
{
    software_projective_case(1, 0);
    projective_point(4, 4); projective_point(12, 5); projective_point(4, 8);
    projective_finish();
    software_scratch(0x4164, 60);
}

static void software_plane_walk_flat(void)
{
    software_projective_case(1, 0);
    projective_point(4, 4); projective_point(12, 4);
    projective_finish();
    software_scratch(0x4164, 64);
}

static void software_plane_scan(void)
{
    software_projective_case(1, 0);
    projective_point(4, 4); projective_point(12, 4);
    projective_point(12, 8); projective_point(4, 8);
    /* Stop after the first scan row. Its vertical pair follows the flat edge. */
    WORD(images[side], 0x8cc) = 4u << 16;
    projective_finish();
    software_scratch(0x4164, 64);
}

static void software_plane_scan_pair(void)
{
    uint32_t *edges;
    software_projective_case(1, 1);
    WORD(global, 0xce0) = 0u - 16384;
    GLOBAL_HALF(0xe88) = 2048;
    GLOBAL_HALF(0xcfc) = (uint16_t)-4;
    GLOBAL_HALF(0xd02) = 0;
    WORD(global, 0xd10) = 52 * 32;

    /* The first pair (4, 12) writes at depth 68. The second pair (48, 56)
     * gets projective divisors +1 and -1, so both fog rows are 15 and
     * the shortcut leaves the first pair's scratch write intact. */
    projective_point(56, 4); projective_point(4, 8);
    projective_point(12, 4); projective_point(56, 8);
    edges = (uint32_t *)(images[side] + 0x104);
    edges[2] = 4u << 16;
    edges[6] = 12u << 16;
    edges[10] = 48u << 16;
    WORD(images[side], 0x8cc) = 4u << 16;
    projective_fog_mode = 1;
    projective_finish();
    projective_fog_mode = 0;
    scalar_expect("second pair left fog row", images[side][0x41bd], 15);
    scalar_expect("second pair right fog row", images[side][0x41c5], 15);
    software_scratch(0x4164, 68);
}

static void software_plane_scan_flat(void)
{
    software_projective_case(1, 0);
    projective_point(4, 4); projective_point(12, 4);
    projective_point(12, 8); projective_point(4, 8);
    projective_finish();
    software_scratch(0x4164, 72);
}

static void software_fallback(uint32_t slot)
{
    software_projective_case(1, 0);
    WORD(global, 0xcb6) = 0x10000;
    projective_point(4, 4); projective_point(12, 5); projective_point(4, 8);
    drawing(slot, draw_surface(), 0, 0, 0, 0, 0);
    scalar_expect("fallback EAX", draw_registers[0], draw_surface());
    scalar_expect("fallback EBX", draw_registers[1], 0xe0e0e0e0);
    scalar_expect("fallback ECX", draw_registers[2], draw_entry_ecx);
    scalar_expect("fallback EDX", draw_registers[3], 0xd0d0d0d0);
    scalar_expect("fallback ESI", draw_registers[4], 0xf0f0f0f0);
    scalar_expect("fallback EDI", draw_registers[5], draw_entry_sp - 4);
    scalar_expect("fallback EBP", draw_registers[6], 0xbebebebe);
    software_scratch(0x4164, 28 + 60);
}

static void software_affine_fallback(void) { software_fallback(0x4c); }
static void software_shaded_fallback(void) { software_fallback(0x54); }

static void software_optimized(int flat)
{
    affine_texture[0] = ADDRESS(affine_pixels);
    affine_backend = 16;
    affine_case(8);
    affine_backend = 0;
    WORD(images[side], 0x5e04) = SOFTWARE_SCRATCH_SENTINEL;
    affine_vertex(4, 4);
    if (flat) {
        affine_vertex(12, 4);
    } else {
        affine_vertex(12, 5); affine_vertex(4, 8);
    }
    affine_finish();
    software_preserved();
    software_scratch(0x5e04, flat ? 44 : 40);
}

static void software_optimized_ordinary(void)
{
    matrix_reset();
    software_optimized(0);
}

static void software_optimized_flat(void)
{
    matrix_reset();
    software_optimized(1);
}

static void software_hg2d_5(void)
{
    uint32_t saved_stack;
    matrix_reset();
    memset(images[side] + 0x4e00, 0, 0x2000);
    memset(images[side] + 0x4de0, 0, 32);
    for (uint32_t index = 0; index < 256; index++)
        images[side][0xd70 + index] = (uint8_t)index;
    shaded_map_compare = 1;

    software_optimized(1);
    saved_stack = WORD(images[side], 0x5e04);
    perspective_texture[0] = ADDRESS(perspective_pixels);
    for (uint32_t index = 0; index < 4; index++) {
        perspective_fill_case(0, 0);
        WORD(global, 0x1298) = 0;
        memset(perspective_pixels, 4 + index, sizeof perspective_pixels);
        perspective_fill_vertex(4, 9, 0, 0, 0x86000000, 1);
        perspective_fill_vertex(7, 9, 0, 0, 0x86000000, 1);
        perspective_fill_finish();
        software_preserved();
        scalar_expect("HG2D-5 retains affine scratch", WORD(images[side], 0x5e04), saved_stack);
        for (uint32_t x = 4; x <= 7; x++)
            scalar_expect("HG2D-5 shaded pixel", *(uint8_t *)(uintptr_t)(row_storage[25] + x),
                          (saved_stack >> (8 * index)) & 0xff);
    }
    shaded_map_compare = 0;
}

static void run_software_contracts(const char *suite, HMODULE retail)
{
    static const struct {
        const char *suite;
        const char *name;
        void (*run)(void);
        int patches_retail;
        uint8_t expected_calls[SOFTWARE_LINKAGE_SLOTS];
    } vectors[] = {
        {"drawing", "nop-flags-registers-cleanup", software_drawing, 0, {[0x20 / 4] = 2}},
        {"drawing", "software-primitives", software_primitives, 0,
         {[0x1c / 4] = 1, [0x2c / 4] = 1, [0x30 / 4] = 1,
          [0x34 / 4] = 1, [0x38 / 4] = 1, [0x3c / 4] = 1}},
        {"gouraud", "gouraud-flat-span", software_gouraud, 0, {[0x74 / 4] = 2, [0x78 / 4] = 1}},
        {"blits", "solid-blit-nine-arguments", software_blit, 0, {[0x80 / 4] = 1}},
        {"discs", "disc-radius-zero", software_disc, 0, {[0x84 / 4] = 1}},
        {"polygons", "vertex-ecx-upper", software_vertex, 0, {[0x44 / 4] = 1}},
        {"projective", "matrix-ordinary-64", software_matrix_ordinary, 0, {[0x40 / 4] = 1, [0x44 / 4] = 3}},
        {"projective", "matrix-flat-68", software_matrix_flat, 0, {[0x40 / 4] = 1, [0x44 / 4] = 2}},
        {"projective_fog", "fog-row-15-retains-scratch", software_fog_shortcut, 0,
         {[0x40 / 4] = 1, [0x44 / 4] = 2}},
        {"projective_plane", "plane-walker-60", software_plane_walk, 0, {[0x40 / 4] = 1, [0x44 / 4] = 3}},
        {"projective_plane", "plane-walker-flat-64", software_plane_walk_flat, 0,
         {[0x40 / 4] = 1, [0x44 / 4] = 2}},
        {"projective_plane", "plane-scanner-64", software_plane_scan, 0, {[0x40 / 4] = 1, [0x44 / 4] = 4}},
        {"projective_plane", "plane-scanner-pair-68", software_plane_scan_pair, 0,
         {[0x40 / 4] = 1, [0x44 / 4] = 4}},
        {"projective_plane", "plane-scanner-flat-72", software_plane_scan_flat, 0,
         {[0x40 / 4] = 1, [0x44 / 4] = 4}},
        {"affine", "affine-fallback-rotation-and-scratch", software_affine_fallback, 0,
         {[0x44 / 4] = 3, [0x4c / 4] = 1}},
        {"perspective_fill", "shaded-fallback-rotation-and-scratch", software_shaded_fallback, 0,
         {[0x44 / 4] = 3, [0x54 / 4] = 1}},
        {"optimized", "optimized-ordinary-40", software_optimized_ordinary, 1, {[0x48 / 4] = 3, [0x4c / 4] = 1}},
        {"optimized", "optimized-flat-44", software_optimized_flat, 1, {[0x48 / 4] = 2, [0x4c / 4] = 1}},
        {"perspective_fill", "affine-to-shaded-row-16", software_hg2d_5, 1,
         {[0x48 / 4] = 2, [0x4c / 4] = 1, [0x50 / 4] = 8, [0x54 / 4] = 4}},
    };
    for (uint32_t index = 0; index < sizeof vectors / sizeof vectors[0]; index++) {
        DWORD old_protection;
        if (strcmp(suite, "all") && strcmp(suite, vectors[index].suite)) continue;
        if (vectors[index].patches_retail)
            CHECK(VirtualProtect((uint8_t *)retail + 0x1000, 0x5f266, PAGE_EXECUTE_READWRITE, &old_protection));
        active_suite = vectors[index].name;
        operations = 0;
        software_writes[0] = software_writes[1] = 0;
        memset(software_calls, 0, sizeof software_calls);
        software_contract_active = 1;
        for (side = 0; side < 2; side++) {
            vectors[index].run();
            for (uint32_t slot = 0; slot < SOFTWARE_LINKAGE_SLOTS; slot++)
                software_expect_slot("call count", slot * 4, software_calls[side][slot],
                                     vectors[index].expected_calls[slot]);
        }
        software_contract_active = 0;
        /* compare_runs.py matches the entire coverage line. */
        printf("software coverage %s: 1/1 (%u operations per side)\n", vectors[index].name, operations / 2);
        printf("software calls %s:", vectors[index].name);
        for (uint32_t slot = 0; slot < SOFTWARE_LINKAGE_SLOTS; slot++)
            if (software_calls[0][slot])
                printf(" +0x%02x=%u/%u", slot * 4, software_calls[0][slot], software_calls[1][slot]);
        printf("\n");
        if (software_writes[0] || software_writes[1])
            printf("software scratch %s: %u/%u writes observed at close\n",
                   vectors[index].name, software_writes[0], software_writes[1]);
    }
    polygon_compare = 0;
}
