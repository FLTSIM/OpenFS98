/* Transform and writer fixtures run after the random corpus. The reservations
 * are shared across the pair, and fixture-relative addresses are used in
 * witnesses. */
enum transform_fixture {
    TRANSFORM_STREAM, TRANSFORM_OVERFLOW, TRANSFORM_NORMALISE, TRANSFORM_ROTATE16,
    TRANSFORM_ROTATE32, TRANSFORM_FOUR_CODE, TRANSFORM_TABLE_CODE,
    TRANSFORM_DEFINE, TRANSFORM_COLOUR, TRANSFORM_GROUND, TRANSFORM_SHADE, TRANSFORM_LIGHT
};

static const struct transform_case {
    const char *name;
    enum transform_fixture fixture;
    unsigned variants;
} transform_cases[] = {
    {"stream-decode", TRANSFORM_STREAM, 2},
    {"relative-overflow", TRANSFORM_OVERFLOW, 6},
    {"norm-boundaries", TRANSFORM_NORMALISE, 9},
    {"rotate16-order", TRANSFORM_ROTATE16, 4},
    {"rotate32-order", TRANSFORM_ROTATE32, 6},
    {"four-plane-code", TRANSFORM_FOUR_CODE, 8},
    {"table-code", TRANSFORM_TABLE_CODE, 4},
    {"define-signed", TRANSFORM_DEFINE, 2},
    {"colour-overlap", TRANSFORM_COLOUR, 4},
    {"ground-stride", TRANSFORM_GROUND, 7},
    {"shaded-stride", TRANSFORM_SHADE, 8},
    {"light-point", TRANSFORM_LIGHT, 3},
};

struct transform_observation {
    uint32_t pc, marker, shift, code, reductions, admitted, remaining, cursor, destination;
    uint32_t xyz[3], half[3], record[8], decoy[4], regs[7];
};

enum {
    GROUND_ENTRY = 0x206e3e65, GROUND_LOOP = 0x206e3e8c,
    SHADE_ENTRY = 0x206e6e26, SHADE_DEC = 0x206e6e73, SHADE_BRANCH = 0x206e6e74
};

static struct flat_trap transform_traps[] = {
    {0x206e13dc, 0, 0, 0, 0}, {0x206e13e4, 0, 0, 0, 0},
    {0x206e13f2, 0, 0, 0, 0}, {0x206e1403, 0, 0, 0, 0},
    {0x206e114f, 0, 0, 0, 0}, {0x206e1535, 0, 0, 0, 0},
    {0x206e118b, 0, 0, 0, 0}, {0x206e11c7, 0, 0, 0, 0},
    {0x206e3a4b, 0, 0, 0, 0}, {0x206e3be2, 0, 0, 0, 0}, {0x206e3c17, 0, 0, 0, 0},
    {0x206f5014, 0, 0, 0, 0}, {0x206f502d, 0, 0, 0, 0}, {0x206f5065, 0, 0, 0, 0},
    {0x206f5141, 0, 0, 0, 0}, {0x206f5147, 0, 0, 0, 0},
    {0x206e3e77, 0, 0, 0, 0}, {0x206e6e3f, 0, 0, 0, 0}, {0x206e6caa, 0, 0, 0, 0},
    {GROUND_ENTRY, 0, 0, 0, 0},
    {GROUND_LOOP, 0, 0, 0, 0},
    {SHADE_ENTRY, 0, 0, 0, 0},
    {SHADE_DEC, 0, 0, 0, 0},
    {SHADE_BRANCH, 0, 0, 0, 0},
};
static struct flat_trap *transform_pending;
static struct transform_observation *transform_edge;
static uint32_t transform_initial_esp, transform_zero_program, transform_zero_table;
static unsigned transform_stop_count;

static struct surface_trace *transform_trace;
static uint8_t *transform_guard;

/* Image words by image offset, fixture words by fixture offset: no load address
 * reaches a record, checkpoint or witness. */
static uint32_t fixture_offset(const struct side *side, uint32_t value)
{
    if (transform_guard && value >= (uint32_t)(uintptr_t)transform_guard &&
        value < (uint32_t)(uintptr_t)transform_guard + 0x106000)
        return 0xe0000000u | (value - (uint32_t)(uintptr_t)transform_guard);
    return as_offset(side, value);
}

static void record_transform_phase(uint32_t phase, const uint32_t *regs)
{
    if (!transform_trace)
        return;
    struct surface_trace *trace = transform_trace;

    if (trace->count == sizeof trace->events / sizeof *trace->events) {
        trace->overflow = 1;
        return;
    }
    /* The writers' PC adds at 0x206e3a44/3bdb are sampled on the instruction after them,
     * where the model has also finished the add. */
    if (phase == 0x206e3a4b)
        phase = 0x206e3a44;
    if (phase == 0x206e3be2)
        phase = 0x206e3bdb;
    struct flat_event *entry = &trace->events[trace->count++];
    entry->type = phase;
    uint32_t *values = entry->values;

    /* Image addresses and the GLOBAL pointer can appear in these residues.
     * Relative tags preserve comparisons while eliminating load addresses. */
    if (phase == 0x206e13e4 || phase == 0x206e13f2 || phase == 0x206e1403)
        entry->type = 0x206e13dc;
    if (phase == 0x206e11c7)
        entry->type = 0x206e118b;
    if (entry->type == 0x206e118b) {
        values[0] = regs[0] & 0xff;
        values[1] = regs[3]; values[2] = regs[1];
        values[3] = regs[2]; values[4] = regs[4];
    } else if (phase == 0x206e3a44 || phase == 0x206e3bdb || phase == 0x206e3c17 ||
               phase == 0x206f5014 || phase == 0x206f502d || phase == 0x206f5065 ||
               phase == 0x206f5141 || phase == 0x206f5147) {
        /* Retail registers are sampled before the named instruction. Only the
         * registers each checkpoint pins are kept. */
        values[3] = fixture_offset(cur, r32(cur->image + 0x126));
        if (phase != 0x206f5141 && phase != 0x206f5147)
            values[0] = fixture_offset(cur, regs[4]);
        if (phase == 0x206e3a44 || phase == 0x206e3bdb || phase == 0x206f5014 || phase == 0x206f502d)
            values[1] = fixture_offset(cur, regs[5]);
        if (phase == 0x206e3a44)
            values[2] = regs[0] & 0xff;
        if (phase == 0x206e3c17) {
            values[1] = fixture_offset(cur, regs[3]);
            values[2] = regs[0];
        }
        if (phase == 0x206f5141 || phase == 0x206f5147)
            values[0] = fixture_offset(cur, regs[4]);
    } else if (phase == 0x206e3e77 || phase == 0x206e6e3f || phase == 0x206e6caa) {
        values[0] = (uint16_t)regs[0];
        values[1] = (uint16_t)regs[3];
        values[2] = (uint16_t)regs[2];
    } else {
        for (unsigned i = 0; i < 7; ++i)
            values[i] = fixture_offset(cur, regs[i]);
        values[7] = cur->image[0x122];
    }
}

static void observe_transform_phase(uint32_t phase)
{
    uint32_t regs[7];

    for (unsigned i = 0; i < 7; ++i)
        regs[i] = *flat_regs[i];
    record_transform_phase(phase, regs);
}

static void record_transform_edge(uint32_t count, uint32_t cursor, uint32_t destination)
{
    ++transform_stop_count;
    transform_edge->remaining = count;
    transform_edge->cursor = cursor - transform_zero_program;
    transform_edge->destination = destination - transform_zero_table;
}

static void observe_transform_edge(uint32_t count, uint32_t cursor, uint32_t destination)
{
    if (transform_edge) {
        record_transform_edge(count, cursor, destination);
        fault_land();
    }
}

static LONG WINAPI transform_breakpoint(EXCEPTION_POINTERS *exception)
{
    if (!in_g3d || cur != &retail)
        return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT *context = exception->ContextRecord;
    uint32_t address = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;
    DWORD code = exception->ExceptionRecord->ExceptionCode;

    if (code == EXCEPTION_SINGLE_STEP && transform_pending) {
        uint32_t previous = transform_pending->address;
        *(uint8_t *)(uintptr_t)previous = 0xcc;
        context->EFlags &= ~0x100u;
        transform_pending = NULL;
        if (transform_edge && (previous == GROUND_LOOP || previous == SHADE_BRANCH)) {
            uint32_t target = previous == GROUND_LOOP ? GROUND_ENTRY : SHADE_ENTRY;

            if (context->Eip != target || context->Esp != transform_initial_esp)
                transform_stop_count++;
            record_transform_edge(context->Ecx, context->Esi, context->Edi);
            context->Eip = (DWORD)(uintptr_t)fault_land;
            context->Esp = saved_esp - 64;
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    for (unsigned i = 0; i < sizeof transform_traps / sizeof *transform_traps; ++i) {
        struct flat_trap *trap = &transform_traps[i];

        if (address != trap->address)
            continue;
        if (address != GROUND_ENTRY && address != SHADE_ENTRY && address != GROUND_LOOP &&
            address != SHADE_DEC && address != SHADE_BRANCH) {
            const uint32_t regs[] = {context->Eax, context->Ecx, context->Edx, context->Ebx,
                                     context->Esi, context->Edi, context->Ebp};
            record_transform_phase(address, regs);
        }
        if (transform_edge && (address == GROUND_ENTRY || address == SHADE_ENTRY))
            transform_initial_esp = context->Esp;
        if (transform_edge && (address == GROUND_LOOP || address == SHADE_DEC) &&
            context->Ecx != 0)
            transform_stop_count++;
        *(uint8_t *)(uintptr_t)address = trap->original;
        transform_pending = trap;
        context->Eip = address;
        context->EFlags |= 0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void transform_xyz(uint8_t *out, uint16_t x, uint16_t y, uint16_t z)
{
    w16(out, x);
    w16(out + 2, y);
    w16(out + 4, z);
}

static void transform_emit_marker(uint8_t *at, uint32_t marker)
{
    w16(at, 0x8f);
    w32(at + 2, marker);
    w16(at + 6, 0);
}

static void transform_call_internal(struct side *side, uint32_t entry, uint32_t destination)
{
    cur = side;
    call_target = entry;
    call_nargs = 0;
    memcpy(regs_in, directed_registers, sizeof regs_in);
    regs_in[5] = destination;
    if (side == &ours) {
        static const char *const names[] = {
            "_g3d_eax", "_g3d_ebx", "_g3d_ecx", "_g3d_edx",
            "_g3d_esi", "_g3d_edi", "_g3d_ebp",
        };

        for (unsigned i = 0; i < 7; i++) {
            uint32_t *reg = ours_coff_symbol(names[i]);

            if (!reg)
                exit(2);
            *reg = regs_in[i];
        }
    }
    faulted = 0;
    in_g3d = 1;
    if (__builtin_setjmp(fault_jb) == 0)
        call_regs();
    in_g3d = 0;
    if (!faulted && side == &ours) {
        const unsigned order[] = {0, 3, 1, 2, 4, 5, 6};

        for (unsigned i = 0; i < 7; i++)
            regs_out[i] = *flat_regs[order[i]];
    }
}

static unsigned transform_seed_program(struct side *side, const struct transform_case *test,
                                       unsigned variant, uint8_t *program, uint8_t *table,
                                       uint8_t **record)
{
    uint8_t *image = side->image;
    unsigned end = 0;

    switch (test->fixture) {
    case TRANSFORM_STREAM:
    case TRANSFORM_OVERFLOW:
    case TRANSFORM_ROTATE16: {
        uint16_t words[] = {5, 7, 19};

        w16(global + 0xd42, (uint16_t)(variant & 3));
        if (test->fixture == TRANSFORM_STREAM && variant) {
            image[0x156] = 3;
            w16(image + 0x157, 13);
            words[1] = 19;
            end = 6;
        } else {
            end = 8;
        }
        if (test->fixture == TRANSFORM_OVERFLOW) {
            unsigned axis = variant / 2;

            words[axis] = variant & 1 ? 0xffff : 1;
            w32(global + 0xcdc + axis * 4, variant & 1 ? 0x7fffffffu : 0x80000001u);
            w16(image + 0x159, 0x0100);
        }
        if (test->fixture == TRANSFORM_ROTATE16) {
            static const uint16_t coefficients[] = {
                0x1612, 0x8321, 0x4961, 0xdefb, 0x7313, 0x0321, 0x43e9, 0x96a5, 0x3f73,
            };

            for (unsigned i = 0; i < 9; i++)
                w16(global + 0xce8 + i * 2, coefficients[i]);
            w16(image + 0x159, variant & 1 ? 3 : 0x0100);
        }
        w16(program, 6);
        transform_xyz(program + 2, words[0], words[1], words[2]);
        break;
    }
    case TRANSFORM_ROTATE32:
    case TRANSFORM_DEFINE: {
        uint16_t index = test->fixture == TRANSFORM_DEFINE ? 0xffff : 1;

        *record = test->fixture == TRANSFORM_DEFINE ? table - 16 : table + 16;
        if (test->fixture == TRANSFORM_ROTATE32) {
            static const uint16_t shifts[] = {0, 31, 32, 33, 0, 0};

            for (unsigned i = 0; i < 9; i++)
                w16(global + 0xce8 + i * 2, (uint16_t)(0x1347u + 0x2219u * i));
            w16(global + 0xd42, shifts[variant]);
            w16(image + 0x159, variant == 3 ? 3 : 0x0100);
            w32(global + 0xcdc, 1);
            w32(global + 0xce0, 3);
            w32(global + 0xce4, 7);
            if (variant == 4 || variant == 5) {
                *record = variant == 4 ? image + 0x420c : global + 0xcea;
                w32(image + 0x12a, (uint32_t)(uintptr_t)(*record - 16));
            }
        }
        w16(program, 0x0e);
        w16(program + 2, index);
        transform_xyz(program + 4, 5, 7, 19);
        end = 10;
        if (test->fixture == TRANSFORM_ROTATE32) {
            /* Submit the stored point: both ends of an indexed line. */
            w16(program + end, 0x0f);
            w16(program + end + 2, 1);
            w16(program + end + 4, 0x10);
            w16(program + end + 6, 1);
            end += 8;
        }
        if (test->fixture == TRANSFORM_DEFINE) {
            w32(*record, 0x2000);
            w32(*record + 4, 0x0400);
            w32(*record + 8, 0x80000);
            w32(*record + 12, 0x4a55ff13);
        }
        if (test->fixture == TRANSFORM_DEFINE && variant) {
            image[0x125] = 1;
            w16(program + end, 0x0f);
            w16(program + end + 2, index);
            end += 4;
        }
        break;
    }
    case TRANSFORM_COLOUR: {
        uint16_t index = variant == 3 ? 0x8001 : 1;

        if (variant == 0)
            *record = image + 0xc4;
        else if (variant == 1)
            *record = image + 0xe8;
        else if (variant == 2)
            *record = image + 0x116;
        else
            *record = table + 16;
        w32(image + 0x12a, (uint32_t)(uintptr_t)*record - (uint32_t)index * 16);
        w32(image + 0x46c4, 0xd4e58823);
        w16(program, 0x11);
        w16(program + 2, index);
        w16(program + 4, 0x3471);
        transform_xyz(program + 6, 5, 7, 19);
        end = 12;
        if (variant == 3) {
            /* The unsigned point consumer uses the same high index. */
            w16(program + end, 0x80);
            w16(program + end + 2, index);
            end += 4;
        }
        break;
    }
    case TRANSFORM_FOUR_CODE: {
        static const int32_t axes[] = {-21, -20, -19, 19, 20, 21, 0, 0};
        uint32_t depth = variant < 6 ? 20 : variant == 6 ? 0 : (uint32_t)-20;

        w32(table + 16, (uint32_t)axes[variant]);
        w32(table + 20, 0);
        w32(table + 24, depth);
        w32(table + 32, 21);
        w32(table + 36, 0);
        w32(table + 40, depth);
        /* An indexed line between the two points decides admission on the
         * common code bits; then 0x62 reduces the same codes. */
        w16(program, 0x0f);
        w16(program + 2, 1);
        w16(program + 4, 0x10);
        w16(program + 6, 2);
        w16(program + 8, 0x62);
        w16(program + 10, 24);
        w16(program + 12, 2);
        w16(program + 14, 0x1001);
        w16(program + 16, 2);
        end = 18;
        transform_emit_marker(program + 32, 0x8b620024);
        break;
    }
    case TRANSFORM_GROUND:
    case TRANSFORM_SHADE: {
        unsigned shade = test->fixture == TRANSFORM_SHADE;
        unsigned stride = shade ? 12 : 6;
        unsigned count = variant == 0 ? 1 : 2;

        *record = table + 16;
        w16(image + 0x1bb, 0x1234);
        w16(global + 0xb2a, 0x6000);
        w16(global + 0xb2e, 0xd100);
        w16(global + 0xb32, 0x9000);
        if (variant >= 2)
            w16(global + 0xdca, 0x0100);
        if (variant == 3 || variant == 5) {
            w16(image + 0x1bd, 0x0100);
            w16(global + 0xcfa, 0x4000);
            w16(global + 0xd02, 0x4000);
            w16(global + 0xd0a, 0x4000);
        }
        if (variant == 4 || variant == 5)
            w16(image + 0x48dd, 0x0100);
        w16(program, shade ? 0x29 : 0x1a);
        w16(program + 2, 1);
        w16(program + 4, (uint16_t)count);
        for (unsigned i = 0; i < count; i++) {
            transform_xyz(program + 6 + stride * i, (uint16_t)(3 + 2 * i), 9,
                          (uint16_t)(27 + 3 * i));
            if (shade)
                transform_xyz(program + 12 + stride * i, i ? 0xc043 : 0x5043,
                              (uint16_t)(0x1732 + 0x2013 * i), i ? 0x3fc1 : 0x7011);
        }
        end = 6 + stride * count;
        if (shade && variant == 6) {
            *record = program + 2;
            w16(program + 4, 1);
            w32(image + 0x12a, (uint32_t)(uintptr_t)(*record - 16));
            end = 18;
        }
        if (variant == (shade ? 7u : 6u))
            w16(program + 4, 0);
        if (shade)
            transform_emit_marker(program + end + 8 * (variant == 0 || variant == 6 ? 1 : count),
                                  0x8b290006);
        break;
    }
    case TRANSFORM_LIGHT:
        w16(program, 0x28);
        w16(program + 2, (uint16_t)(variant << 8));
        transform_xyz(program + 4, 11, 13, 29);
        end = 10;
        break;
    default:
        break;
    }
    return end;
}

static void transform_print(const struct transform_case *test, unsigned variant,
                            const struct side *side, const struct transform_observation *value,
                            int bad)
{
    printf("G3D transform %s variant %u %s: pc %u marker %08x shift %02x code %04x reduction %04x admitted %x",
           test->name, variant, side->name, value->pc, value->marker, value->shift,
           value->code, value->reductions, value->admitted);
    printf(" xyz %08x/%08x/%08x half %08x/%08x/%08x",
           value->xyz[0], value->xyz[1], value->xyz[2],
           value->half[0], value->half[1], value->half[2]);
    printf(" record %08x/%08x/%08x/%08x next %08x/%08x/%08x/%08x",
           value->record[0], value->record[1], value->record[2], value->record[3],
           value->record[4], value->record[5], value->record[6], value->record[7]);
    printf(" decoy %08x/%08x/%08x/%08x eax %08x ecx %08x edx %08x remaining %08x cursor %u destination %u x %08x y %08x z %08x metadata %08x shade %04x %s\n",
           value->decoy[0], value->decoy[1], value->decoy[2], value->decoy[3],
           value->regs[0], value->regs[2], value->regs[3], value->remaining, value->cursor,
           value->destination, value->record[0], value->record[1], value->record[2], value->record[3],
           value->record[7] >> 16, bad ? "DIFF" : "PASS");
}

static unsigned check_transforms(unsigned *faults, const char *focus)
{
    static const uint32_t norm[][3] = {
        {0, 0, 0}, {0, UINT32_MAX, UINT32_MAX}, {4, 0, 0}, {8, 0, 0}, {16, 0, 0},
        {0x08000001, 0, 0}, {0, 0x10000000, 0}, {0, 0, 0x20000003}, {0, 0, 0x80000000},
    };
    static const uint32_t table_code[][2] = {{0, 0}, {0, 0x80000000}, {31, 32}, {32, 32}};
    const struct textured_vector seed = {"transform", TEX_GRID, 0, {{0}}};
    uint8_t *guard = VirtualAlloc(NULL, 0x106000, MEM_RESERVE, PAGE_NOACCESS);
    uint8_t *table, *program;
    void *table_code_entry = ours_coff_symbol("_g3dtoc");
    unsigned cases = 0, differences = 0;
    void (**edge_observer)(uint32_t, uint32_t, uint32_t) = ours_coff_symbol("_g3dtfb");
    void (**phase_observer)(uint32_t) = ours_coff_symbol("_g3dtrb");
    struct surface_trace *traces = NULL;
    void *handler = NULL;

    if (edge_observer && phase_observer) {
        traces = calloc(2, sizeof *traces);
        if (!traces)
            exit(2);
        bind_flat_registers();
        *phase_observer = observe_transform_phase;
    }
    if (edge_observer) {
        handler = AddVectoredExceptionHandler(1, transform_breakpoint);
        if (!handler)
            exit(2);
        surface_trap_page(transform_traps, sizeof transform_traps / sizeof *transform_traps, 1);
        *edge_observer = observe_transform_edge;
    }

    if (!guard || !VirtualAlloc(guard + 0x1000, 0x4000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x101000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x103000, 0x1000, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    transform_guard = guard;
    table = guard + 0x1100;
    program = guard + 0x103f80;
    if (table_code_entry)
        bind_flat_registers();
    for (unsigned i = 0; i < sizeof transform_cases / sizeof *transform_cases; ++i) {
        const struct transform_case *test = &transform_cases[i];
        unsigned case_difference = 0;

        if (focus && strcmp(focus, test->name))
            continue;
        cases++;
        /* Pad the one fixture whose 0x62 reads point index 0x1001: a full-width read lands in readable 0xc7 bytes. */
        if (test->fixture == TRANSFORM_FOUR_CODE)
            VirtualAlloc(guard + 0x11000, 0x1000, MEM_COMMIT, PAGE_READWRITE);
        else
            VirtualFree(guard + 0x11000, 0x1000, MEM_DECOMMIT);
        for (unsigned variant = 0; variant < test->variants; ++variant) {
            struct transform_observation expected = {0};
            uint32_t marker = 0x8b000000u | (i << 8) | variant;
            int zero_edge = (test->fixture == TRANSFORM_GROUND && variant == 6) ||
                            (test->fixture == TRANSFORM_SHADE && variant == 7);

            if (zero_edge && !edge_observer)
                continue;

            for (unsigned j = 0; j < 2; ++j) {
                struct transform_observation seen = {0};
                struct side *side = j ? &ours : &retail;
                uint8_t *image = side->image;
                uint8_t *record = table + 16;
                unsigned end = 0;

                if (traces) {
                    transform_trace = &traces[j];
                    memset(transform_trace, 0, sizeof *transform_trace);
                }
                memset(program, 0, 128);
                memset(guard + 0x1000, 0xb3, 0x4000);
                memset(guard + 0x101000, 0xc7, 0x1000);
                if (test->fixture == TRANSFORM_FOUR_CODE)
                    memset(guard + 0x11000, 0xc7, 0x1000);
                seed_textured_fixture(side, &seed, table, NULL);
                w32(global + 0xce0, 0);
                w32(global + 0x2ec, 0x6900);
                w32(global + 0x1198, (uint32_t)(uintptr_t)(global + 0x100));
                w32(global + 0x100, 19);
                w32(global + 0x104, 37);
                w32(global + 0x108, (uint32_t)-13);
                w32(global + 0x10c, 52);
                image[0x11c] = 0x6d;
                image[0x122] = 0x5a;
                if (test->fixture == TRANSFORM_NORMALISE) {
                    memcpy(record, norm[variant], sizeof norm[0]);
                    call_directed(side, 0x3c, 1, (uint32_t)(uintptr_t)record);
                    memcpy(seen.regs, regs_out, sizeof seen.regs);
                } else if (test->fixture == TRANSFORM_TABLE_CODE) {
                    if (!table_code_entry) {
                        printf("G3D transform table-code missing rebuilt symbol\n");
                        exit(2);
                    }
                    w32(record, table_code[variant][0]);
                    w32(record + 4, 0);
                    w32(record + 8, table_code[variant][1]);
                    uint32_t entry = j ? (uint32_t)(uintptr_t)table_code_entry : 0x206e187f;

                    transform_call_internal(side, entry, (uint32_t)(uintptr_t)record);
                    memcpy(seen.regs, regs_out, sizeof seen.regs);
                } else {
                    end = transform_seed_program(side, test, variant, program, table, &record);
                    transform_emit_marker(program + end, marker);
                    transform_stop_count = 0;
                    if (zero_edge) {
                        transform_zero_program = (uint32_t)(uintptr_t)program;
                        transform_zero_table = (uint32_t)(uintptr_t)record;
                        transform_edge = &seen;
                    }
                    call_directed(side, 0x1c, 1, (uint32_t)(uintptr_t)program);
                    transform_edge = NULL;
                    seen.marker = r32(global + 0x1298);
                    seen.pc = r32(image + 0x126) - (uint32_t)(uintptr_t)program;
                }
                transform_trace = NULL;
                if ((traces && traces[j].overflow) || faulted || (!zero_edge && esp_after != saved_esp) ||
                    (zero_edge && (transform_stop_count != 1 || transform_pending)) ||
                    program[127] != 0 ||
                    table[-32] != 0xb3 || table[96] != 0xb3) {
                    printf("G3D transform %s variant %u %s fault or guard\n",
                           test->name, variant, side->name);
                    ++*faults;
                    break;
                }
                seen.code = image[0x11c] | (uint32_t)image[0x11e] << 8;
                seen.shift = image[0x122];
                seen.reductions = r16(image + 0xf7f0);
                seen.admitted = (uint32_t)side->length; /* import bytes: line admission and submission */
                for (unsigned axis = 0; axis < 3; axis++) {
                    seen.xyz[axis] = r32(image + 0xc0 + axis * 4);
                    seen.half[axis] = r16(image + 0x12e + axis * 2);
                }
                for (unsigned field = 0; field < 8; field++)
                    /* Overlapping records can expose the image's table pointer. */
                    seen.record[field] = fixture_offset(side, r32(record + field * 4));
                for (unsigned field = 0; field < 4; field++)
                    seen.decoy[field] = fixture_offset(side, r32(table + 0xffff0 + field * 4));
                int bad = !zero_edge && end && seen.marker != marker &&
                          !(test->fixture == TRANSFORM_FOUR_CODE && seen.marker == 0x8b620024) &&
                          !(test->fixture == TRANSFORM_SHADE && seen.marker == 0x8b290006);

                if (zero_edge)
                    bad |= seen.pc != 0 || seen.marker != 0;
                if (!j)
                    expected = seen;
                else {
                    bad |= memcmp(&seen, &expected, sizeof seen) ||
                           retail.length != ours.length || matching_length() != retail.length;
                    if (traces)
                        bad |= compare_directed_trace("transform", test->name, variant, &traces[0], &traces[1]);
                }
                transform_print(test, variant, side, &seen, bad);
                if (side->length)
                    printf("G3D transform %s variant %u %s imports: %.*s\n",
                           test->name, variant, side->name, (int)side->length, side->transcript);
                case_difference |= bad;
            }
            if (*faults)
                break;
        }
        differences += !!case_difference;
        if (*faults)
            break;
    }
    if (edge_observer) {
        *edge_observer = NULL;
        surface_trap_page(transform_traps, sizeof transform_traps / sizeof *transform_traps, 0);
        RemoveVectoredExceptionHandler(handler);
    }
    if (phase_observer)
        *phase_observer = NULL;
    free(traces);
    VirtualFree(guard, 0, MEM_RELEASE);
    printf("G3D transform directed: %u cases, %u differ, %u faults\n",
           cases, differences, *faults);
    return differences;
}
