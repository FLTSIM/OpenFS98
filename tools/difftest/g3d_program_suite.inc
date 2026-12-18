/* Tagged interpreter tests. The CD and the rebuilt module supply their own
 * observations. Software breakpoints read the CD context before executing
 * each instruction; the observed build reports modeled registers separately. */

enum program_fixture_kind {
    ENTRY_INVALID, ENTRY_STOP, STREAM_LENGTH, COUNTDOWN, MODEL_ENTRY,
    RELATIVE_CALL, ABSOLUTE_CALL, VARIABLE_CALL, MAP_CALL, NATIVE_CALL,
    VARIABLE_STORE, VARIABLE_MOVE, RANGE, MASK, CASE_TABLE, SCALE,
    SCALAR, COLOUR_IMPORT, AREA, POINT_REJECT, INSIDE, SIZE_BRANCH, COMPILE, JUMP, JUMP_RAW, VARIABLE_ORDER
};

struct program_fixture {
    const char *name;
    enum program_fixture_kind kind;
    uint16_t opcode, operand;
};

static const struct program_fixture program_fixtures[] = {
    {"invalid-0094", ENTRY_INVALID, 0x94, 0},
    {"invalid-ffff", ENTRY_INVALID, 0xffff, 0},
    {"invalid-0193", ENTRY_INVALID, 0x193, 0},
    {"admit-93", STREAM_LENGTH, 0x93, 4},
    {"stream-end", ENTRY_STOP, 0, 2},
    {"stream-return-22", ENTRY_STOP, 0x22, 0},
    {"stream-return-7c", ENTRY_STOP, 0x7c, 0},
    {"jump-raw-16", JUMP_RAW, 0x16, 0},
    {"jump-raw-0d", JUMP_RAW, 0x0d, 0},
    {"jump-16", JUMP, 0x16, 0},
    {"jump-0d", JUMP, 0x0d, 0},
    {"stream-skip-02", STREAM_LENGTH, 2, 2},
    {"stream-skip-43", STREAM_LENGTH, 0x43, 2},
    {"stream-skip-64", STREAM_LENGTH, 0x64, 2},
    {"stream-skip-85", STREAM_LENGTH, 0x85, 2},
    {"stream-skip-76", STREAM_LENGTH, 0x76, 2},
    {"stream-skip-86", STREAM_LENGTH, 0x86, 3},
    {"stream-skip-88", STREAM_LENGTH, 0x88, 4},
    {"stream-skip-54", STREAM_LENGTH, 0x54, 6},
    {"stream-skip-61", STREAM_LENGTH, 0x61, 6},
    {"bare-01", STREAM_LENGTH, 1, 0},
    {"bare-59", STREAM_LENGTH, 0x59, 0},
    {"bare-4b", STREAM_LENGTH, 0x4b, 0},
    {"countdown-one", COUNTDOWN, 4, 1},
    {"countdown-zero", COUNTDOWN, 4, 0},
    {"model-counted", MODEL_ENTRY, 0x20, 0x76},
    {"model-uncounted", MODEL_ENTRY, 0x24, 0x76},
    {"model-stock", MODEL_ENTRY, 0x28, 0x76},
    {"model-counted-invalid", MODEL_ENTRY, 0x20, 0x75},
    {"model-uncounted-invalid", MODEL_ENTRY, 0x24, 0x75},
    {"model-stock-invalid", MODEL_ENTRY, 0x28, 0x75},
    {"relative-back", RELATIVE_CALL, 0x23, 0x22},
    {"relative-long", RELATIVE_CALL, 0x8a, 0x7c},
    {"absolute-child", ABSOLUTE_CALL, 0x5c, 0},
    {"variable-child", VARIABLE_CALL, 0x5b, 0x94},
    {"map-first-reject", MAP_CALL, 0x3f, 0},
    {"map-second-reject", MAP_CALL, 0x3f, 1},
    {"map-child", MAP_CALL, 0x3f, 2},
    {"native-boundary", NATIVE_CALL, 0x8c, 0},
    {"native-stop", NATIVE_CALL, 0x8c, 1},
    {"native-reentry", NATIVE_CALL, 0x8c, 2},
    {"variable-context", VARIABLE_STORE, 0x26, 0},
    {"variable-fallback", VARIABLE_STORE, 0x26, 1},
    {"variable-pc-alias", VARIABLE_STORE, 0x26, 2},
    {"variable-forced-table", VARIABLE_STORE, 0x7e, 3},
    {"variable-keep-context", VARIABLE_STORE, 0x48, 4},
    {"variable-end-context", VARIABLE_STORE, 0x48, 5},
    {"move-to-table", VARIABLE_MOVE, 0x4d, 0},
    {"move-from-table", VARIABLE_MOVE, 0x4e, 0},
    {"move-table", VARIABLE_MOVE, 0x4f, 0},
    {"move-table-high-source", VARIABLE_MOVE, 0x4f, 1},
    /* ordered lookup/read/store: every access to the variable table page, the cell page and the scratch page, in order */
    {"order-26-table", VARIABLE_ORDER, 0x26, 0},
    {"order-26-context", VARIABLE_ORDER, 0x26, 1},
    {"order-26-fallback", VARIABLE_ORDER, 0x26, 2},
    {"order-7e", VARIABLE_ORDER, 0x7e, 3},
    {"order-4d", VARIABLE_ORDER, 0x4d, 4},
    {"order-4e", VARIABLE_ORDER, 0x4e, 5},
    {"order-4f", VARIABLE_ORDER, 0x4f, 6},
    {"range-low", RANGE, 0x24, 0},
    {"range-high", RANGE, 0x24, 1},
    {"range-reject-first", RANGE, 0x21, 2},
    {"range-reject-second", RANGE, 0x21, 3},
    {"range-reject-third", RANGE, 0x21, 4},
    {"range-two", RANGE, 0x1c, 0},
    {"mask-nonzero", MASK, 0x39, 1},
    {"mask-zero", MASK, 0x39, 0},
    {"case-default", CASE_TABLE, 3, 2},
    {"case-negative", CASE_TABLE, 3, 1},
    {"scale-31", SCALE, 0x47, 31},
    {"scale-32", SCALE, 0x47, 32},
    {"scale-33", SCALE, 0x47, 33},
    {"scale-8000", SCALE, 0x47, 0x8000},
    {"scale-ffff", SCALE, 0x47, 0xffff},
    {"drawing-reset", SCALAR, 0x17, 1},
    {"unsigned-1f", SCALAR, 0x1f, 0x8001},
    {"unsigned-14", SCALAR, 0x14, 0x8001},
    {"signed-51", SCALAR, 0x51, 0x8001},
    {"signed-52", SCALAR, 0x52, 0x8001},
    {"mask-81", SCALAR, 0x81, 0xff00},
    {"step-87", SCALAR, 0x87, 0x1234},
    {"latch-7d", SCALAR, 0x7d, 0},
    {"level-tie", SCALAR, 0x71, 0x8000},
    {"mirror", SCALAR, 0x5e, 2},
    {"dword-8d", SCALAR, 0x8d, 0x1357},
    {"dword-8f", SCALAR, 0x8f, 0x1357},
    {"word-92", SCALAR, 0x92, 0x1357},
    {"word-93", SCALAR, 0x93, 0x1357},
    {"colour-zero", COLOUR_IMPORT, 0x1e, 0},
    {"colour-zero-low", COLOUR_IMPORT, 0x1e, 0x100},
    {"colour-lookup", COLOUR_IMPORT, 0x1e, 0x1ab},
    {"rgb-dispatch", COLOUR_IMPORT, 0x2e, 0x3127},
    {"ramp-colour", COLOUR_IMPORT, 0x50, 0x9234},
    {"ramp-direct", COLOUR_IMPORT, 0x53, 0x0025},
    {"ramp-variable", COLOUR_IMPORT, 0x66, 3},
    {"weather-record", COLOUR_IMPORT, 0x57, 0x9027},
    {"area-address", AREA, 0x55, 0x7135},
    {"reject-index", POINT_REJECT, 0x62, 0x1001},
    {"inside-exchange", INSIDE, 0x70, 1},
    {"size-complement", SIZE_BRANCH, 0x5f, 3},
    {"size-equality", SIZE_BRANCH, 0x6d, 3},
    /* the host's divide repair before SHLD, with the real divisor field: signs differ, signs agree, INT_MIN / -1 */
    {"size-repair-negative", SIZE_BRANCH, 0x5f, 0x100},
    {"size-repair-positive", SIZE_BRANCH, 0x6d, 0x101},
    {"size-repair-minimum", SIZE_BRANCH, 0x5f, 0x102},
    {"compile-enabled", COMPILE, 0x38, 0x10},
    {"compile-disabled", COMPILE, 0x38, 0},
    /* 0x38 in a child called by 0x23: child marker after the (rewritten) opcode, parent marker after the return */
    {"compile-nested-enabled", COMPILE, 0x38, 0x110},
    {"compile-nested-disabled", COMPILE, 0x38, 0x100},
};

#define PROGRAM_TRAP(address) {address, 0, 0, 0, 0}
static struct flat_trap program_traps[] = {
    PROGRAM_TRAP(0x206e25d1), PROGRAM_TRAP(0x206e25ee),
    PROGRAM_TRAP(0x206e25f0), PROGRAM_TRAP(0x206e25f1),
    PROGRAM_TRAP(0x206e25f6), PROGRAM_TRAP(0x206e2600),
    PROGRAM_TRAP(0x206e260c), PROGRAM_TRAP(0x206e260d), PROGRAM_TRAP(0x206e261a),
    PROGRAM_TRAP(0x206e37a0), PROGRAM_TRAP(0x206e37a2),
#ifdef G3D_NATIVE_PC
    PROGRAM_TRAP(0x206e37a8),
#endif
    PROGRAM_TRAP(0x206e37af),
    PROGRAM_TRAP(0x206e7205), PROGRAM_TRAP(0x206e721d), PROGRAM_TRAP(0x206e7237),
    /* the size divide's numerator at the cdq (0x206f1f2d): a trap on the idiv itself (1f2e) would be stepped over by
     * the host's repair of a faulting divide and never re-armed */
    PROGRAM_TRAP(0x206f1f2d), PROGRAM_TRAP(0x206f1f34), PROGRAM_TRAP(0x206f1f8b),
    /* variables: the store and PC edge of 0x26, 0x7e's context clear/restore, the moves' PC edges, 0x89's context
     * store, the unmapped fallback's entry and return */
    PROGRAM_TRAP(0x206f1ad5), PROGRAM_TRAP(0x206f1ad8), PROGRAM_TRAP(0x206f1ae5), PROGRAM_TRAP(0x206f1b1e),
    PROGRAM_TRAP(0x206f1baa), PROGRAM_TRAP(0x206f1bfc), PROGRAM_TRAP(0x206f1c20), PROGRAM_TRAP(0x206f1c42), PROGRAM_TRAP(0x206f1c56),
    PROGRAM_TRAP(0x206f1c5c), PROGRAM_TRAP(0x206f1c63),
    PROGRAM_TRAP(0x206e2695), PROGRAM_TRAP(0x206e26a5), PROGRAM_TRAP(0x206e26b3),
    PROGRAM_TRAP(0x206e26c5),
    /* range: each operand's resolved address (EBX) before its unsafe word load (24: 1c9c; 1c: 1ce3/1d1a; 21: 1d61/1d98/
     * 1dcf); 39: the mask read (ESI at the lods, 1e18) before the resolved word (EBX at the AND, 1e1a) */
    PROGRAM_TRAP(0x206f1c9c), PROGRAM_TRAP(0x206f1ce3), PROGRAM_TRAP(0x206f1d1a), PROGRAM_TRAP(0x206f1d61),
    PROGRAM_TRAP(0x206f1d98), PROGRAM_TRAP(0x206f1dcf), PROGRAM_TRAP(0x206f1e18), PROGRAM_TRAP(0x206f1e1a),
};

enum {
    PROGRAM_IMAGE_PC = 0x126, PROGRAM_IMAGE_CONTEXT = 0x1b7,
    PROGRAM_IMAGE_STOP = 0x4204, PROGRAM_IMAGE_DISPATCH = 0x4220,
    PROGRAM_IMAGE_VARIABLES = 0x6950, PROGRAM_GUARD = 0x44000
};

struct program_snapshot {
    uint32_t regs[7], flags, esp, pc, stop, draw, scale, context;
    uint32_t marker, child, countdown, eye, reload, value, extra, scratch;
    uint32_t event_count, dispatch_count, restore_bad, bounded, guard_hits, register_bad;
    char imports[512];
};

static struct flat_trap *program_pending;
static uint8_t *program_memory, *program_globals, *program_initial_g;
static const struct program_fixture *program_fixture;
static unsigned program_placement, program_events, program_dispatches, program_bounded;
static unsigned program_occurrence[sizeof program_traps / sizeof *program_traps];
static uint32_t program_allowed[24];
static unsigned program_allowed_count;
static unsigned program_report;
static uint32_t program_native_pc;
static uint32_t program_native_input[8];
static uint32_t program_native_call __attribute__((used)), program_native_child __attribute__((used));
static unsigned program_native_count;
static uint32_t program_ecx_stack[32], program_eax_stack[32], program_entry_esi;
static unsigned program_register_bad;
static unsigned program_ecx_depth, program_restore_bad, program_guard_hits;
static uint8_t *program_guard, *program_decoy_pages[2], *program_edge;
static uint32_t program_edge_hit;
static uint32_t program_high_source, program_move_source;
/* The size divide as each side reports it: CD at 1f2e (EAX, the divisor field) and 1f34 (EAX, EDX); the observed
 * build passes (numerator, divisor) and (quotient, remainder). */
static uint32_t program_size_numerator, program_size_divisor, program_size_quotient, program_size_remainder;
/* Dispatch trail: each dispatch's PC (25ee ESI) relative to the entry, in order. */
static uint32_t program_trail[24];
static unsigned program_trail_count;

/* Watched pages: every access to them is logged in order (role, R/W, offset from the role's origin); the page is
 * opened for the one instruction and closed again on the single step after it. */
struct program_watch {
    uint8_t *page;
    uint32_t origin;
    char role;
    DWORD protection;
};
static struct program_watch program_watches[4];
static unsigned program_watch_count, program_watch_armed;
static struct program_watch *program_watch_pending[2];
static char program_access_log[320];
static uint32_t program_pc;   /* the running fixture's opcode address (role P of the access log) */
static unsigned program_access_length;

/* kind: R read, W write, A an address resolved (a checkpoint before the access that consumes it) */
static void program_access(char role, char kind, uint32_t offset)
{
    int n = snprintf(program_access_log + program_access_length, sizeof program_access_log - program_access_length,
                     "%s%c%c%s%x", program_access_length ? " " : "", role, kind,
                     (int32_t)offset < 0 ? "-" : "+", (int32_t)offset < 0 ? 0u - offset : offset);

    if (n > 0 && program_access_length + (unsigned)n < sizeof program_access_log)
        program_access_length += (unsigned)n;
    else
        program_access_length = sizeof program_access_log;   /* overflow: never equal to an expectation */
}

static void program_watch_page(const void *cell, uint32_t origin, char role)
{
    struct program_watch *w = &program_watches[program_watch_count++];

    w->page = (uint8_t *)((uintptr_t)cell & ~(uintptr_t)0xfff);
    w->origin = origin;
    w->role = role;
}

static void program_watch_arm(int arm)
{
    for (unsigned i = 0; i < program_watch_count; i++) {
        DWORD old;

        if (arm)
            VirtualProtect(program_watches[i].page, 0x1000, PAGE_NOACCESS, &program_watches[i].protection);
        else
            VirtualProtect(program_watches[i].page, 0x1000, program_watches[i].protection, &old);
    }
    program_watch_armed = arm;
}

/* Source number 0xf1ec indexes each side's variable table (image + 0x6950) at 0x3f100 above it as an unsigned word (a page
 * committed here) and 0x3100 into the image as a sign-extended one (a zero stretch of the data, set in the fixture):
 * both reads are safe and tell the two apart. */
static uint8_t *program_decoy_cell(const struct side *side)
{
    return side->image + 0x6950 + 4u * 0xf1ecu;
}

static int program_decoys(void)
{
    program_high_source = 0xf1ec;
    for (unsigned index = 0; index < 2; index++) {
        const struct side *side = index ? &ours : &retail;
        uint8_t *base = (uint8_t *)((uintptr_t)program_decoy_cell(side) & ~(uintptr_t)0xffff);

        uint8_t *cell = program_decoy_cell(side);

        if (cell >= program_memory && cell < program_memory + PROGRAM_GUARD)
            continue;   /* inside the fixture arena already */
        program_decoy_pages[index] = VirtualAlloc(base, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (program_decoy_pages[index] != base)
            return 0;
    }
    return 1;
}

static int program_uses_edge(const struct program_fixture *f)
{
    return (f->kind == MAP_CALL && f->operand < 2) || (f->kind == RANGE && f->operand >= 2);
}

/* Where an edge fixture's opcode sits before the guarded page: a map call's displacement, or the rejecting range
 * operand's high bound (+8, +0xe, +0x14 for the first, second, third operand), starts the page. */
static unsigned program_edge_offset(const struct program_fixture *f)
{
    return f->kind == MAP_CALL ? 0xffe : 0x1000 - (8 + 6 * (f->operand - 2));
}

/* The variable cells of the ordered-access and predicate fixtures: their own page, away from GLOBAL's. */
#define PROGRAM_CELLS 0x3c000u

/* The size cases: view scale word, operand, factor (GLOBAL +0x2b0), divisor (GLOBAL +0xd4c), threshold. */
static const struct { uint16_t scale, operand, factor; uint32_t divisor; uint16_t threshold; } program_size_cases[] = {
    {0xfffe, 3, 1, 1, 0},           /* operand 3: the two inherited cases (threshold by opcode) */
    {0x4000, 0xa000, 1, 0, 0x20},   /* numerator a0000000, divisor 0: signs differ */
    {0x0010, 3, 1, 0, 0x20},        /* numerator 000000c0, divisor 0: signs agree */
    {0x4000, 0x8000, 1, 0xffffffffu, 0x20},   /* 80000000 / -1 */
};

static const void *program_size_case(const struct program_fixture *f)
{
    return &program_size_cases[f->operand >= 0x100 ? f->operand - 0xff : 0];
}

static uint32_t program_address(const void *p)
{
    return (uint32_t)(uintptr_t)p;
}

/* A resolved variable address by role: a watched page (T, C, F) or the guard (G), offset from the role's origin. */
static void program_access_resolved(uint32_t address)
{
    for (unsigned i = 0; i < program_watch_count; i++)
        if (address - program_address(program_watches[i].page) < 0x1000) {
            program_access(program_watches[i].role, 'A', address - program_watches[i].origin);
            return;
        }
    if (program_guard && address - program_address(program_guard) < 0x1000)
        program_access('G', 'A', address - program_address(program_guard));
    else
        program_access('U', 'A', 0);   /* anywhere else: never equal to an expectation */
}

static void program_allow(const void *pc)
{
    if (program_allowed_count == sizeof program_allowed / sizeof *program_allowed)
        exit(2);
    program_allowed[program_allowed_count++] = program_address(pc);
}

static void program_word(uint8_t *pc, uint16_t opcode)
{
    w16(pc, opcode);
    program_allow(pc);
}

static int program_event(uint32_t at, uint32_t a, uint32_t c, uint32_t d,
                         uint32_t b, uint32_t s, uint32_t i, uint32_t p,
                         uint32_t esp, uint32_t flags)
{
    uint32_t live = r32(cur->image + PROGRAM_IMAGE_PC);
    uint32_t stop = r32(cur->image + PROGRAM_IMAGE_STOP);
    unsigned occurrence = 0;

    for (unsigned index = 0; index < sizeof program_traps / sizeof *program_traps; index++)
        if (program_traps[index].address == at)
            occurrence = program_occurrence[index]++;
    if (program_report)
        printf("G3D program-edge %s %u %s %08x %u: pc %08x stop %08x "
               "eax %08x ecx %08x edx %08x ebx %08x esi %08x edi %08x ebp %08x "
               "esp %08x flags %08x\n", program_fixture->name, program_placement, cur->name,
               at, occurrence, live, stop, a, c, d, b, s, i, p, esp, flags);

    /* the CD reports these in hardware (EBX resolved, ESI at the mask lods), the observed build passes them in EAX */
    if (at == 0x206f1c9c || at == 0x206f1ce3 || at == 0x206f1d1a || at == 0x206f1d61 || at == 0x206f1d98 ||
        at == 0x206f1dcf || at == 0x206f1e1a)
        program_access_resolved(cur == &retail ? b : a);
    if (at == 0x206f1c20 && program_fixture->kind == VARIABLE_MOVE && program_fixture->operand == 1) {
        uint32_t offset = (cur == &retail ? i : a) - program_address(program_memory + 0x31000 + 0x40 * program_placement);

        program_move_source = offset;
        if (offset != 0x100 && offset != 0x120) {
            program_bounded = 2;
            return 1;
        }
    }
    if (at == 0x206f1e18)
        program_access('P', 'R', (cur == &retail ? s : a) - program_pc);
    if (++program_events > 128) {
        program_bounded = 2;
        return 1;
    }
    if (at == 0x206e25d1 || at == 0x206e2600 || at == 0x206e25ee) {
        uint32_t pc = at == 0x206e25d1 ? a : at == 0x206e2600 ? c : s;
        unsigned index;

        for (index = 0; index < program_allowed_count; index++)
            if (program_allowed[index] == pc)
                break;
        if (index == program_allowed_count) {
            program_bounded = 2;
            return 1;
        }
        if (at == 0x206e25ee && ++program_dispatches > 24) {
            program_bounded = 2;
            return 1;
        }
    }
    if (at == 0x206f1f2d || at == 0x206f1f2e) {   /* CD at the cdq, the observed build at the idiv */
        program_size_numerator = a;
        program_size_divisor = cur == &retail ? r32(program_globals + 0xd4c) : c;
    }
    if (at == 0x206f1f34) {
        program_size_quotient = a;
        program_size_remainder = cur == &retail ? d : c;
    }
    if (at == 0x206e25ee && program_trail_count < 24)
        program_trail[program_trail_count++] = s;
    /* ECX restored at 25f1 is the ECX the dispatch at 25ee started with, nested or not. */
    if (at == 0x206e25d1 && !program_ecx_depth)
        program_entry_esi = s;
    if (at == 0x206e25ee && program_ecx_depth < 32) {
        program_eax_stack[program_ecx_depth] = a;
        program_ecx_stack[program_ecx_depth++] = c;
    }
    if (at == 0x206e25f1 && program_ecx_depth) {
        /* restored EAX is the dispatch target; the outermost restore also returns the invocation ESI */
        program_register_bad += program_eax_stack[program_ecx_depth - 1] != a ||
                                (program_ecx_depth == 1 && s != program_entry_esi);
        program_restore_bad += program_ecx_stack[--program_ecx_depth] != c;
    }
    if (at == 0x206e25f1 && program_fixture->kind == STREAM_LENGTH && program_fixture->operand == 0) {
        program_bounded = 1;
        return 1;
    }
    return 0;
}

static void program_model_event(uint32_t at, uint32_t a, uint32_t c, uint32_t d,
                                uint32_t b, uint32_t s, uint32_t i, uint32_t p)
{
    if (program_event(at, a, c, d, b, s, i, p, 0, 0))
        fault_land();
}

static LONG WINAPI program_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *c = exception->ContextRecord;
    DWORD code = exception->ExceptionRecord->ExceptionCode;
    uint32_t at = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;

    if (code == EXCEPTION_ACCESS_VIOLATION && program_edge && in_g3d && exception->ExceptionRecord->NumberParameters > 1 &&
        exception->ExceptionRecord->ExceptionInformation[1] - (uintptr_t)(program_edge + 0x1000) < 0x1000) {
        DWORD old;

        if (!program_edge_hit)   /* the first byte touched past the page boundary, by role: displacement or next fetch */
            program_edge_hit = (uint32_t)exception->ExceptionRecord->ExceptionInformation[1];
        VirtualProtect(program_edge + 0x1000, 0x1000, PAGE_READWRITE, &old);
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code == EXCEPTION_ACCESS_VIOLATION && program_watch_armed && in_g3d &&
        exception->ExceptionRecord->NumberParameters > 1) {
        uintptr_t address = exception->ExceptionRecord->ExceptionInformation[1];

        for (unsigned i = 0; i < program_watch_count; i++) {
            struct program_watch *w = &program_watches[i];
            DWORD old;

            if (address - (uintptr_t)w->page >= 0x1000)
                continue;
            program_access(w->role, exception->ExceptionRecord->ExceptionInformation[0] == 1 ? 'W' : 'R',
                           (uint32_t)address - w->origin);
            VirtualProtect(w->page, 0x1000, w->protection, &old);
            program_watch_pending[program_watch_pending[0] != NULL] = w;
            c->EFlags |= 0x100;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    if (code == EXCEPTION_SINGLE_STEP && program_watch_pending[0]) {
        for (unsigned i = 0; i < 2; i++) {
            DWORD old;

            if (program_watch_pending[i] && program_watch_armed)
                VirtualProtect(program_watch_pending[i]->page, 0x1000, PAGE_NOACCESS, &old);
            program_watch_pending[i] = NULL;
        }
        if (program_pending && cur == &retail) {
            *(uint8_t *)(uintptr_t)program_pending->address = 0xcc;
            program_pending = NULL;
        }
        c->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code == EXCEPTION_ACCESS_VIOLATION && program_guard && in_g3d && exception->ExceptionRecord->NumberParameters > 1 &&
        exception->ExceptionRecord->ExceptionInformation[1] - (uintptr_t)program_guard < 0x1000) {
        DWORD old;

        ++program_guard_hits;   /* a forbidden lookup reached the guarded address: record it and carry on */
        program_access('G', exception->ExceptionRecord->ExceptionInformation[0] == 1 ? 'W' : 'R',
                       (uint32_t)exception->ExceptionRecord->ExceptionInformation[1] - program_address(program_guard));
        VirtualProtect(program_guard, 0x1000, PAGE_READWRITE, &old);
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (!in_g3d || cur != &retail)
        return EXCEPTION_CONTINUE_SEARCH;
    if (code == EXCEPTION_SINGLE_STEP && program_pending) {
        *(uint8_t *)(uintptr_t)program_pending->address = 0xcc;
        program_pending = NULL;
        c->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    for (unsigned index = 0; index < sizeof program_traps / sizeof *program_traps; index++) {
        struct flat_trap *trap = &program_traps[index];
        if (at != trap->address)
            continue;
        if (program_event(at, c->Eax, c->Ecx, c->Edx, c->Ebx, c->Esi, c->Edi, c->Ebp, c->Esp, c->EFlags)) {
            c->Eip = (DWORD)(uintptr_t)fault_land;
            c->Esp = saved_esp - 64;
        } else {
            *(uint8_t *)(uintptr_t)at = trap->original;
            program_pending = trap;
            c->Eip = at;
            c->EFlags |= 0x100;
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

/* The callback records hardware inputs and can re-enter the running module
 * without using the outer harness call_regs bookkeeping. */
void program_native_entry(void);
static void __attribute__((used)) program_native_body(const uint32_t *r)
{
    ++program_native_count;
    memcpy(program_native_input, r, sizeof program_native_input);
    if (program_fixture->kind == MAP_CALL) {
        uint8_t *next_g = program_initial_g + 0x2000;

        w32(cur->image + 0xc, program_address(next_g));
        w16(next_g + 0xdca, 7);
        w16(next_g + 0x832, 0x17ef);
        program_globals = next_g;
    } else {
        w32(cur->image + PROGRAM_IMAGE_PC, program_native_pc);
        if (program_fixture->operand == 1)
            w32(cur->image + PROGRAM_IMAGE_STOP, 0x72a16400);
    }
}

#define PROGRAM_NATIVE_ASM ".text\n_program_native_entry:\n\t" \
    "pusha\n\tpushl %esp\n\tcall _program_native_body\n\taddl $4, %esp\n\tpopa\n\t" \
    "cmpl $0, _program_native_call\n\tjz 1f\n\t" \
    "pushl _program_native_child\n\tcall *_program_native_call\n\t" \
    "1:\n\tmovl $0x6b548301, %ecx\n\tmovl $0x4f53325a, %edx\n\tret\n"
__asm__(PROGRAM_NATIVE_ASM);

static void program_native(uint8_t *pc)
{
    program_word(pc, 0x8c);
    w32(pc + 2, program_address(program_native_entry));
}

static void program_marker(uint8_t *pc, uint16_t marker)
{
    program_word(pc, 0x93);
    w16(pc + 2, marker);
    program_word(pc + 4, 0x22);
}

static void program_prepare(const struct program_fixture *f, uint8_t *pc, uint32_t *slot)
{
    uint8_t *g = program_initial_g;
    uint8_t *child = pc + 0x40;
    uint8_t *data = program_memory + 0x31000;
    uint8_t *cells = program_memory + PROGRAM_CELLS;

    w32(cur->image + PROGRAM_IMAGE_STOP, 0x9b894a17);
    w16(cur->image + 0x159, 0x7bcd);
    w16(cur->image + 0x46c8, 0x2361);
    w32(cur->image + PROGRAM_IMAGE_CONTEXT, 0);
    w16(g + 0xc90, 0x3523);
    w16(g + 0x832, 0x1b65);
    w16(g + 0xdca, 2);
    w32(g + 0x5b4, 0x0765ab23);
    w32(g + 0x5bc, 0xf0461234);
    w32(g + 0x5c4, 0xf38bca12);
    w32(g + 0x1198, program_address(data + 0x80));
    program_word(pc, f->opcode);
    w16(pc + 2, f->operand);
    program_native_call = 0;

    switch (f->kind) {
    case ENTRY_INVALID:
        program_word(pc + 4, 0x22);
        if (f->opcode == 0x193)
            program_allow(pc);   /* a mutant that fetches the low byte runs 93 here */
        break;
    case ENTRY_STOP:
        break;
    case STREAM_LENGTH:
        if (f->operand) {
            program_word(pc + f->operand, 0x94);
            if (f->opcode == 0x86)
                program_allow(pc + 2);  /* the wrong-length branch ends at an invalid word */
        }
        break;
    case COUNTDOWN:
        w32(cur->image + 0x46d0, f->operand);
        program_word(pc + 2, 0x22);
        break;
    case MODEL_ENTRY: {
        uint8_t *aligned = (void *)(uintptr_t)((program_address(pc) + 2) & ~1u);

        *slot = f->opcode;
        memset(pc, 0xff, 10);
        *pc = (uint8_t)f->operand;
        cur->image[0x15b] = 0x4d;
        cur->image[0x15c] = 0x7a;
        program_marker(aligned, 0x5391);
        program_allow(aligned + 1);
        break;
    }
    case RELATIVE_CALL:
        if (f->opcode == 0x23) {
            child = pc - 0x40;
            w16(pc + 2, 0xffc0);
            program_marker(pc + 4, 0x31a1);
        } else {
            child = pc + 0x10020;
            w32(pc + 2, 0x10020);
            program_marker(pc + 6, 0x31a2);
            program_word(pc + 0x20, 0x92);
            w16(pc + 0x22, 0x53c0);
            program_word(pc + 0x24, 0x22);
        }
        program_word(child, 0x92);
        w16(child + 2, 0x45c0);
        program_word(child + 4, f->operand);
        break;
    case ABSOLUTE_CALL:
        child = pc + 0x42;
        w32(pc + 2, program_address(child));
        program_allow(pc + 4);
        program_marker(pc + 6, 0x31a3);
        program_word(child, 0x92);
        w16(child + 2, 0x45c1);
        program_word(child + 4, 0);
        break;
    case VARIABLE_CALL:
        *slot = 0x18;
        w16(pc + 2, 0xfffd);
        w32(context + 29, program_address(child));
        program_marker(pc + 4, 0x31a4);
        program_allow(pc + 6);
        program_word(child, 0x92);
        w16(child + 2, 0x45c2);
        program_word(child + 4, f->operand);
        break;
    case MAP_CALL:
        w16(g + 0x11b2, f->operand != 0);
        w16(g + 0xb34, f->operand == 2);
        w16(pc + 2, 0x40);
        program_marker(pc + 4, 0x31a5);
        program_native(child);
        program_word(child + 6, 0x22);
        break;
    case NATIVE_CALL:
        program_native(pc);
        program_native_pc = program_address(pc + 0x20);
        program_marker(pc + 6, 0x31a6);
        program_marker(pc + 0x26, 0x53d0);
        if (f->operand == 2) {
            program_native_call = r32(cur->link + 0x1c);
            program_native_child = program_address(child);
            program_word(child, 0x92);
            w16(child + 2, 0x45c3);
            program_word(child + 4, 0x22);
            program_marker(child + 10, 0x53d1);
        }
        break;
    case VARIABLE_STORE:
        w32(cur->image + PROGRAM_IMAGE_CONTEXT, program_address(context + 32));
        w32(cur->image + PROGRAM_IMAGE_VARIABLES + 12, program_address(g + 0x400));
        if (f->operand == 0)
            w16(pc + 2, 0xfffd);
        else if (f->operand == 1) {
            w32(cur->image + PROGRAM_IMAGE_CONTEXT, 0);
            w32(cur->image + PROGRAM_IMAGE_VARIABLES + 12, program_address(g));
            w16(pc + 2, 3);
        } else if (f->operand == 2) {
            w32(cur->image + PROGRAM_IMAGE_CONTEXT, program_address(cur->image + PROGRAM_IMAGE_PC));
            w16(pc + 2, 0);
        } else if (f->opcode == 0x7e) {
            w16(pc + 2, 3);
        } else {
            w16(pc + 2, f->operand == 4);
        }
        if (f->opcode == 0x48) {
            program_word(pc + 4, 0x22);
        } else {
            w16(pc + 4, 0x8fa7);
            program_word(pc + 6, 0x22);
        }
        break;
    case VARIABLE_MOVE:
        w32(cur->image + PROGRAM_IMAGE_CONTEXT, program_address(context + 32));
        w32(cur->image + PROGRAM_IMAGE_VARIABLES + 12, program_address(g + 0x400));
        w32(cur->image + PROGRAM_IMAGE_VARIABLES + 16, program_address(g + 0x402));
        w16(context + 35, 0x23d5);
        w16(context + 36, 0x7fa3);
        w16(g + 0x400, 0xeca1);
        w16(g + 0x402, 0x913e);
        w16(pc + 2, f->opcode == 0x4e ? 3 : 4);
        w16(pc + 4, f->opcode == 0x4d ? 4 : 3);
        program_word(pc + 6, 0x22);
        if (f->opcode == 0x4f && f->operand == 1) {
            /* The unsigned and sign-extended indices resolve to distinct decoys, both in the fixture arena. */
            data += 0x40 * program_placement;
            w16(pc + 4, program_high_source);
            w32(program_decoy_cell(cur), program_address(data + 0x100));
            w32(cur->image + 0x3100, program_address(data + 0x120));
            w16(data + 0x100, 0xaa11);
            w16(data + 0x120, 0xbb22);
        }
        break;
    case JUMP_RAW:
        /* The wrapper reads its operand through ESI and adds to live PC (0x0d) or to ESI (0x16): make them unequal. */
        w16(pc + 2, 0x7000);
        w16(pc + 0x102, 0x40);
        w32(cur->image + PROGRAM_IMAGE_PC, program_address(pc));
        break;
    case JUMP:
        w16(pc + 2, 0x40);
        program_marker(pc + 0x40, 0x9071);
        program_allow(pc + 0x42);   /* a jump counted from the operand lands on the marker word */
        break;
    case RANGE:
    case MASK:
    case CASE_TABLE:
        for (unsigned index = 0; index < 3; index++) {
            w32(cur->image + PROGRAM_IMAGE_VARIABLES + 4 * index, program_address(cells + 2 * index));
            w16(cells + 2 * index, 0xfff5);
        }
        program_watch_page(cur->image + PROGRAM_IMAGE_VARIABLES, program_address(cur->image + PROGRAM_IMAGE_VARIABLES), 'T');
        program_watch_page(cells, program_address(cells), 'C');
        if (f->kind == CASE_TABLE) {
            w16(pc + 2, 2);
            w16(pc + 4, 0);
            w16(cells, f->operand);
            program_word(pc + 6, 0x22);
            w16(pc + 10, 0xffc0);
            w16(pc + 12, 0x30);
            w16(pc + 0x10006, 0x40);
            w16(pc + 0x20006, 0x50);
            program_marker(pc - 0x40, 0x9060);
            program_marker(pc + 0x30, 0x9061);
            program_marker(pc + 0x40, 0x9062);
            program_marker(pc + 0x50, 0x9063);
        } else if (f->kind == MASK) {
            w16(pc + 2, 0x20);
            w16(pc + 4, 0);
            w16(pc + 6, f->operand ? 0x86 : 2);   /* a short-skip word, so a wrong length fetches on cleanly */
            program_marker(pc + 8, 0x9051);
            program_marker(pc + 0x20, 0x9052);
            program_allow(pc + 6);
            program_allow(pc + 9);
        } else {
            unsigned count = f->opcode == 0x24 ? 1 : f->opcode == 0x1c ? 2 : 3;

            w16(pc + 2, 0x40);
            for (unsigned index = 0; index < count; index++) {
                w16(pc + 4 + 6 * index, index);
                w16(pc + 6 + 6 * index, f->operand == 2 + index ? 0xfff6 : 0xfff5);
                w16(pc + 8 + 6 * index, f->operand == 1 ? 0xfff5 : 0x24);
            }
            program_marker(pc + 4 + 6 * count, 0x9041);
            program_marker(pc + 0x40, 0x9042);
            /* every lookup after the rejecting operand resolves to the guard: it must never happen */
            for (unsigned index = f->operand >= 2 ? f->operand - 1 : 3; index < 3; index++)
                w32(cur->image + PROGRAM_IMAGE_VARIABLES + 4 * index, program_address(program_guard));
        }
        break;
    case SCALE:
        w16(g + 0xd44, 0x2358);
        w32(g + 0x300, 0x5369);
        w32(g + 0x30c, 0xf7b01234);
        w32(g + 0x318, 0x829b);
        program_word(pc + 4, 0x22);
        break;
    case SCALAR:
        w16(g + 0xcb6, 0x435a);
        w16(g + 0xcbe, 1);
        w16(g + 0xcd0, 0x9678);
        w16(g + 0x574, 0x8000);
        w16(cur->image + 0x4720, 0x8000);
        w32(g + 0xcdc, 0x8911);
        if (f->opcode == 0x8f || f->opcode == 0x8d) {
            w16(pc + 4, 0x38ac);
            program_word(pc + 6, 0x22);
        } else
            program_word(pc + (f->opcode == 0x7d ? 2 : 4), 0x22);
        break;
    case COLOUR_IMPORT:
        w32(cur->image + PROGRAM_IMAGE_VARIABLES + 12, program_address(g + 0x400));
        w16(g + 0x400, 0x9234);
        if (f->opcode == 0x57) {
            w32(pc + 4, 0x10932d30);
            w16(pc + 8, 0x14bc);
            program_word(pc + 10, 0x22);
        } else if (f->opcode == 0x2e) {
            w16(pc + 4, 0x3749);
            program_word(pc + 6, 0x22);
        } else
            program_word(pc + 4, 0x22);
        break;
    case AREA:
        g[0x366] = 1;
        w16(g + 0xcde, 16);
        w16(g + 0xce6, 1);
        w16(pc + 4, 2);
        w16(pc + 6, 8);
        program_word(pc + 10, 0x22);
        break;
    case POINT_REJECT:
        w32(cur->image + 0x12a, program_address(data));
        w32(data + 0x10, 0x30001);
        w32(data + 0x18, 0x1000000);
        w32(data + 0x10010, 0x30002);
        w32(data + 0x10018, 0x1000000);
        w16(pc + 2, 0x20);
        w16(pc + 4, 1);
        w16(pc + 6, f->operand);
        program_word(pc + 8, 0x22);
        program_word(pc + 0x20, 0x22);
        break;
    case INSIDE:
        w16(pc + 2, 0x20);
        w16(pc + 4, f->operand);
        w16(pc + 6, 3);
        w16(pc + 8, 4);
        program_marker(pc + 10, 0x9361);
        program_marker(pc + 0x20, 0x9362);
        break;
    case SIZE_BRANCH: {
        const struct { uint16_t scale, operand, factor; uint32_t divisor; uint16_t threshold; } *size = program_size_case(f);

        w16(data + 0x80 + (f->opcode == 0x5f ? 8 : 0), size->scale);
        w16(g + 0x2b0, size->factor);
        w32(g + 0xd4c, size->divisor);
        w16(pc + 2, 0x20);
        w16(pc + 4, size->operand);
        w16(pc + 6, size->threshold ? size->threshold : f->opcode == 0x5f ? 18 : 12);
        program_marker(pc + 8, 0x3931);
        program_marker(pc + 0x20, 0x3932);
        break;
    }
    case COMPILE:
        g[0x12a4] = (uint8_t)f->operand;
        if (f->operand & 0x100) {   /* parent: 23 -> child; parent marker; child: 38, child marker */
            program_word(pc, 0x23);
            w16(pc + 2, 0x40);
            program_marker(pc + 4, 0x31a7);
            program_word(pc + 0x40, 0x38);
            program_word(pc + 0x42, 0x92);
            w16(pc + 0x44, 0x45c4);
            program_word(pc + 0x46, 0x22);
        } else
            program_marker(pc + 2, 0x83b2);
        break;
    case VARIABLE_ORDER: {
        uint8_t *table = cur->image + PROGRAM_IMAGE_VARIABLES;

        memset(cells, 0, 0x200);
        w16(cells + 0x10, 0x1d10);
        w16(cells + 0x20, 0x5a21);
        w16(cells + 0x103, 0x6b32);
        w32(table + 12, program_address(f->operand == 2 ? g : cells + 0x10));
        w32(table + 16, program_address(cells + 0x20));
        w32(cur->image + PROGRAM_IMAGE_CONTEXT,
            f->operand == 1 || (f->operand >= 3 && f->operand != 6) ? program_address(cells + 0x100) : 0);
        if (f->operand <= 3) {
            w16(pc + 2, f->operand == 1 ? 0xfffd : 3);
            w16(pc + 4, 0x8fa7);
        } else {
            w16(pc + 2, f->opcode == 0x4e ? 3 : 4);
            w16(pc + 4, f->opcode == 0x4e ? 4 : 3);
            if (f->opcode == 0x4f) {
                w16(pc + 2, 3);
                w16(pc + 4, 4);
            }
        }
        program_word(pc + 6, 0x22);
        program_watch_page(table, program_address(table), 'T');
        program_watch_page(cells, program_address(cells), 'C');
        if (f->operand == 2)
            program_watch_page(cur->image + 0xf7e0, program_address(cur->image + 0xf7e0), 'F');
        break;
    }
    }
}

static uint32_t program_parity(uint32_t value)
{
    uint32_t low = value & 0xff;

    low ^= low >> 4;
    low ^= low >> 2;
    low ^= low >> 1;
    return (~low & 1u) << 2;
}

static uint32_t program_status_flags(uint32_t value, uint32_t sign)
{
    return program_parity(value) | (value == 0 ? 0x40u : 0u) | (value & sign ? 0x80u : 0u);
}

static uint32_t program_cmp_flags(uint32_t a, uint32_t b, uint32_t sign)
{
    uint32_t result = (a - b) & (2u * sign - 1u);

    return program_status_flags(result, sign) | (a < b) | ((a ^ b ^ result) & 0x10u) |
           (((a ^ b) & (a ^ result) & sign) != 0 ? 0x800u : 0u);
}

static uint32_t program_add_flags(uint32_t a, uint32_t b)
{
    uint32_t result = a + b;

    return program_status_flags(result, 0x80000000u) | (result < a) | ((a ^ b ^ result) & 0x10u) |
           ((~(a ^ b) & (a ^ result) & 0x80000000u) != 0 ? 0x800u : 0u);
}

static void program_execute(const struct program_fixture *f, uint8_t *pc)
{
    uint32_t slot = 0x1c;

    memset(program_memory, 0xff, PROGRAM_GUARD);
    memset(context, 0, CONTEXT_SIZE);
    program_initial_g = program_memory + 0x36000;
    program_globals = program_initial_g;
    memset(program_initial_g, 0, 0x4000);
    memset(program_memory + 0x31000, 0, 0x200);
    memset(program_memory + 0x41000, 0, 0x20);
    memcpy(cur->image, cur->pristine, IMAGE_SIZE);
    cur->length = 0;
    memset(cur->transcript, 0, 512);
    w32(cur->image + 0xc, program_address(program_initial_g));
    memset(program_occurrence, 0, sizeof program_occurrence);
    program_allowed_count = program_events = program_dispatches = program_bounded = 0;
    program_native_count = program_ecx_depth = program_restore_bad = program_guard_hits = program_register_bad = 0;
    program_size_numerator = program_size_divisor = program_size_quotient = program_size_remainder = 0;
    program_trail_count = program_watch_count = program_access_length = 0;
    program_move_source = UINT32_MAX;
    program_access_log[0] = 0;
    memset(program_memory + PROGRAM_CELLS, 0, 0x200);
    memset(program_native_input, 0, sizeof program_native_input);
    {
        DWORD old;

        VirtualProtect(program_guard, 0x1000, PAGE_NOACCESS, &old);
    }
    {
        DWORD old;

        VirtualProtect(program_edge + 0x1000, 0x1000, PAGE_READWRITE, &old);
        memset(program_edge, 0, 0x2000);
        program_edge_hit = 0;
    }
    program_prepare(f, pc, &slot);
    if (program_uses_edge(f)) {
        DWORD old;

        VirtualProtect(program_edge + 0x1000, 0x1000, PAGE_NOACCESS, &old);
    }

    call_target = r32(cur->link + slot);
    call_nargs = slot == 0x18 ? 2 : 1;
    if (f->kind == JUMP_RAW) {   /* the dispatch table's own entry, called raw with ESI unequal to live PC */
        call_target = r32(cur->image + PROGRAM_IMAGE_DISPATCH + f->opcode * 8u);
        call_nargs = 0;
    }
    call_args[0] = program_address(pc);
    call_args[1] = program_address(context + 32);
    memcpy(regs_in, directed_registers, sizeof regs_in);
    regs_in[5] = program_address(program_memory + 0x32010);
    if (f->kind == JUMP_RAW)
        regs_in[4] = program_address(pc + 0x100);
    flags_seed = 0x8d7;
    faulted = 0;
    program_watch_arm(1);
    in_g3d = 1;
    if (__builtin_setjmp(fault_jb) == 0) {
        if (f->kind == JUMP_RAW && cur == &ours) {
            void (*(*lookup)(uint32_t))(void) = ours_coff_symbol("_g3drte");
            uint32_t *modeled_esi = ours_coff_symbol("_g3d_esi");

            *modeled_esi = program_address(pc + 0x100);
            lookup(call_target)();
        } else
            call_regs();
    }
    in_g3d = 0;
    program_watch_arm(0);
    flags_seed = 0;
}

static void program_readback(const struct program_fixture *f, uint8_t *pc, struct program_snapshot *result)
{
    const uint8_t *g = program_globals;
    const uint8_t *image = cur->image;

    memset(result, 0, sizeof *result);
    memcpy(result->regs, regs_out, sizeof regs_out);
    result->flags = flags_after;
    result->esp = esp_after - saved_esp;
    result->pc = r32(image + PROGRAM_IMAGE_PC) - program_address(pc);
    result->stop = r32(image + PROGRAM_IMAGE_STOP);
    result->draw = r16(g + 0xc90);
    result->scale = r16(image + 0x159);
    result->context = r32(image + PROGRAM_IMAGE_CONTEXT);
    if (result->context - program_address(image) < IMAGE_SIZE)
        result->context = result->context - program_address(image) + 0x206f9000u;
    result->marker = r16(g + 0x326);
    result->child = r16(g + 0x324);
    result->countdown = r32(image + 0x46d0);
    result->eye = r16(g + 0xe06);
    result->reload = r16(image + 0x15d);
    result->event_count = program_events;
    result->dispatch_count = program_dispatches;
    result->restore_bad = program_restore_bad;
    result->register_bad = program_register_bad;
    result->bounded = program_bounded == 2;
    result->guard_hits = program_guard_hits;
    result->scratch = r16(image + 0xf7e0);
    result->value = r16(g + 0x400);
    result->extra = r16(g + 0x402);
    if (f->kind == MAP_CALL) {
        result->value = r16(g + 0xdca);
        result->extra = r16(g + 0x832);
    } else if (f->kind == VARIABLE_STORE) {
        result->extra = r16(context + 29);
    } else if (f->kind == VARIABLE_MOVE) {
        result->extra = f->opcode == 0x4e ? r16(context + 35) : r16(g + 0x402);
    } else if (f->kind == SCALE) {
        result->value = r32(g + 0x320);
        result->extra = r32(g + 0xcdc);
    } else if (f->kind == SCALAR) {
        switch (f->opcode) {
        case 0x17: result->value = r16(g + 0xc90); break;
        case 0x1f: result->value = r32(g + 0x394); break;
        case 0x14: case 0x52: result->value = r32(g + 0x3c0); break;
        case 0x51: result->value = r32(g + 0x2ec); break;
        case 0x81: result->value = r16(g + 0xcce); break;
        case 0x87: result->value = r16(g + 0xcbe); break;
        case 0x7d: result->value = r16(image + 0xf4); break;
        case 0x71: result->value = r16(image + 0x4724); break;
        case 0x5e: result->value = r32(g + 0xcdc); break;
        case 0x8d: result->value = r32(image + 0x19c); break;
        case 0x8f: result->value = r32(g + 0x1298); break;
        case 0x92: result->value = r16(g + 0x324); break;
        case 0x93: result->value = r16(g + 0x326); break;
        }
    } else if (f->kind == COLOUR_IMPORT) {
        result->value = r32(g + 0x3c0);
        result->extra = r32(image + 0x48eb);
        if (f->opcode == 0x2e)
            result->value = g[0xcc4] | ((uint32_t)g[0xcc5] << 8) | ((uint32_t)g[0xcc6] << 16);
        if (f->opcode == 0x1e)
            result->value = r16(g + 0xca0);
    } else if (f->kind == AREA) {
        result->value = r16(g + 0x11ec);
    } else if (f->kind == POINT_REJECT) {
        result->value = r32(image + 0xc0);
        result->extra = r16(image + 0xf7f0);
    } else if (f->kind == INSIDE) {
        result->value = r32(image + 0x47ad) - program_address(pc);
    } else if (f->kind == VARIABLE_ORDER) {
        const uint8_t *cells = program_memory + PROGRAM_CELLS;

        result->value = f->operand == 2 ? r16(image + 0xf7e0) : f->operand == 1 || f->operand == 5 ? r16(cells + 0x103 - (f->operand == 1 ? 6 : 0))
                        : f->operand == 4 ? r16(cells + 0x20) : r16(cells + 0x10);
    } else if (f->kind == COMPILE) {
        result->value = r16(pc + (f->operand & 0x100 ? 0x40 : 0));
        result->extra = r16(image + 0x46c8);
    }
    if (cur->length)
        printf("G3D program-imports %s %u %s: %.*s\n", f->name, program_placement, cur->name,
               (int)cur->length, cur->transcript);
    if (cur->length >= sizeof result->imports)
        exit(2);
    memcpy(result->imports, cur->transcript, cur->length);
}

static uint32_t program_text_hash(const char *text)
{
    return fnv((const uint8_t *)text, (uint32_t)strlen(text));
}

/* The CD's ordered accesses (206f1c70.., 206f1aaa.., 206f1b60..): per variable operand the table entry (T, offset
 * 4 * index from the table) and then the cell (C), stopping at the rejecting operand; the moves' own orders. */
static void program_expected_access(const struct program_fixture *f, char *out, size_t size)
{
    static const char *const order[] = {
        "TR+c CW+10", "CW+fd", "TR+c FW+0", "TR+c CW+10", "TR+10 CR+103 CW+20", "TR+10 CR+20 CW+103",
        "TR+10 CR+20 TR+c CW+10",
    };
    unsigned count = 1, length = 0;

    out[0] = 0;
    if (f->kind == VARIABLE_ORDER) {
        snprintf(out, size, "%s", order[f->operand]);
        return;
    }
    if (f->kind == RANGE)
        count = f->operand >= 2 ? f->operand - 1 : f->opcode == 0x24 ? 1 : f->opcode == 0x1c ? 2 : 3;
    if (f->kind == MASK) {   /* lookup, mask operand read (1e18), resolved address (1e1a), then the word */
        snprintf(out, size, "TR+0 PR+6 CA+0 CR+0");
        return;
    }
    for (unsigned k = 0; k < count; k++)   /* range: the resolved address precedes each word load */
        length += (unsigned)snprintf(out + length, size - length, f->kind == RANGE ? "%sTR+%x CA+%x CR+%x" : "%sTR+%x CR+%x",
                                     k ? " " : "", 4 * k, 2 * k, 2 * k);
}

static unsigned program_expected(const struct program_fixture *f, uint8_t *pc,
                                 const struct program_snapshot *result)
{
    const uint32_t start = program_address(pc);
    const uint32_t g = program_address(program_initial_g);
    unsigned differences = 0;
    uint32_t expected_a = 1;
    uint32_t expected_c = g;
    uint32_t expected_d = call_nargs == 2 ? call_args[1] : start;
    uint32_t flag_operand = 1, flag_mask = 0x8c5;
    uint32_t expected_flags, terminal = 0;

#define PIN_PROGRAM(field, observed, expected) do {                                 \
        uint32_t want = (expected), got = (observed);                                \
        printf("G3D program-pin %s %u %s %s: %08x %08x\n", f->name,                  \
               program_placement, cur->name, field, want, got);                     \
        differences += want != got;                                                 \
    } while (0)

    if (f->kind != JUMP_RAW)   /* a raw wrapper call never reaches the interpreter's stop clear */
        PIN_PROGRAM("stop", result->stop, f->kind == MODEL_ENTRY && f->operand != 0x76 ? 0x9b894a17u : 0u);
    PIN_PROGRAM("restored-ecx", result->restore_bad, 0);
    PIN_PROGRAM("restored-eax-esi", result->register_bad, 0);
    PIN_PROGRAM("bounded", result->bounded, 0);
    switch (f->kind) {
    case ENTRY_INVALID:
        expected_a = (start & 0xffff0000u) | f->opcode;
        terminal = 1;
        flag_operand = f->opcode;
        PIN_PROGRAM("pc", result->pc, 0);
        break;
    case ENTRY_STOP:
        PIN_PROGRAM("pc", result->pc, f->operand);
        PIN_PROGRAM("drawing", result->draw, 0);
        break;
    case JUMP_RAW:
        /* 0x16 lands at ESI+0x40, 0x0d at live PC+0x40: the live PC differs from ESI by 0x100 */
        PIN_PROGRAM("pc", result->pc, f->opcode == 0x16 ? 0x140 : 0x40);
        return differences;
    case JUMP:
        expected_c = start + 0x44;
        PIN_PROGRAM("marker", result->marker, 0x9071);
        break;
    case STREAM_LENGTH:
        PIN_PROGRAM("pc", result->pc, f->operand);
        if (!f->operand)
            return differences;
        expected_a = 0x94;
        expected_c = start + f->operand;
        terminal = 1;
        flag_operand = 0x94;
        break;
    case COUNTDOWN:
        expected_c = start + 2;
        PIN_PROGRAM("countdown", result->countdown, f->operand ? 100 : UINT32_MAX);
        break;
    case MODEL_ENTRY:
        PIN_PROGRAM("eye", result->eye, (uint16_t)(0x0765ab23u >> 9));
        if (f->opcode != 0x28)
            PIN_PROGRAM("reload", result->reload, f->opcode == 0x20 ? 0x4d7au : 0u);
        if (f->operand == 0x76) {
            expected_d = (start + 2) & ~1u;
            expected_c = expected_d + 4;
            PIN_PROGRAM("marker", result->marker, 0x5391);
        } else {
            expected_a = 0xf38bca12;
            expected_c = regs_in[2];
            expected_d = regs_in[3];
            terminal = 2;
            flag_operand = f->operand;
            PIN_PROGRAM("marker", result->marker, 0);
        }
        break;
    case RELATIVE_CALL:
        expected_c = start + (f->opcode == 0x23 ? 8 : 10);
        PIN_PROGRAM("marker", result->marker, f->opcode == 0x23 ? 0x31a1 : 0x31a2);
        PIN_PROGRAM("child", result->child, 0x45c0);
        break;
    case ABSOLUTE_CALL:
        expected_c = start + 10;
        PIN_PROGRAM("marker", result->marker, 0x31a3);
        PIN_PROGRAM("child", result->child, 0x45c1);
        break;
    case VARIABLE_CALL:
        expected_c = start + 8;
        PIN_PROGRAM("marker", result->marker, 0x31a4);
        PIN_PROGRAM("child", result->child, 0x45c2);
        PIN_PROGRAM("scale", result->scale, 0);
        break;
    case MAP_CALL:
        if (f->operand < 2)
            PIN_PROGRAM("first-edge-touch", program_edge_hit - start, 4);   /* the next fetch, never the displacement */
        expected_c = start + 8;
        PIN_PROGRAM("marker", result->marker, 0x31a5);
        PIN_PROGRAM("depth", result->value, f->operand == 2 ? 6 : 2);
        PIN_PROGRAM("restore", result->extra, 0x1b65);
        PIN_PROGRAM("callbacks", program_native_count, f->operand == 2);
        if (f->operand == 2)
            PIN_PROGRAM("destination", program_native_input[0], g);
        break;
    case NATIVE_CALL:
        expected_c = f->operand == 1 ? g : start + 10;
        if (f->operand == 1)
            expected_a = flag_operand = 0x72a16400;
        PIN_PROGRAM("marker", result->marker, f->operand == 1 ? 0 : 0x31a6);
        PIN_PROGRAM("child", result->child, f->operand == 2 ? 0x45c3 : 0);
        PIN_PROGRAM("destination", program_native_input[0], regs_in[5]);
        PIN_PROGRAM("native-ecx", program_native_input[6], g);
        PIN_PROGRAM("native-edx", program_native_input[5], start);
        PIN_PROGRAM("callback-target", program_native_input[7], program_address(program_native_entry));
        PIN_PROGRAM("callbacks", program_native_count, 1);
        break;
    case VARIABLE_STORE:
        expected_c = start + (f->opcode == 0x48 ? 4 : 6);
        if (f->operand == 0)
            PIN_PROGRAM("context-word", result->extra, 0x8fa7);
        if (f->operand == 1)
            PIN_PROGRAM("scratch", result->scratch, 0x8fa7);
        if (f->operand == 2)
            PIN_PROGRAM("pc", result->pc, 6);
        if (f->operand == 3) {
            PIN_PROGRAM("table-word", result->value, 0x8fa7);
            PIN_PROGRAM("context", result->context, program_address(context + 32));
        }
        if (f->operand == 4 || f->operand == 5)
            PIN_PROGRAM("context", result->context, f->operand == 4 ? program_address(context + 32) : 0);
        break;
    case VARIABLE_ORDER:
        expected_c = start + 6;
        PIN_PROGRAM("destination-word", result->value,
                    f->operand <= 3 ? 0x8fa7u : f->operand == 4 ? 0x6b32u : 0x5a21u);
        PIN_PROGRAM("context", result->context, f->operand == 1 || f->operand == 3 || f->operand == 4 || f->operand == 5
                    ? program_address(program_memory + PROGRAM_CELLS + 0x100) : 0u);
        break;
    case VARIABLE_MOVE:
        expected_c = start + 6;
        if (f->operand == 1) {
            uint8_t *decoys = program_memory + 0x31000 + 0x40 * program_placement;

            PIN_PROGRAM("unsigned-decoy", r32(program_decoy_cell(cur)), program_address(decoys + 0x100));
            PIN_PROGRAM("signed-decoy", r32(cur->image + 0x3100), program_address(decoys + 0x120));
            PIN_PROGRAM("source-offset", program_move_source, 0x100);
            for (unsigned trap = 0; trap < sizeof program_traps / sizeof *program_traps; trap++)
                if (program_traps[trap].address == 0x206f1c20)
                    PIN_PROGRAM("source-reads", program_occurrence[trap], 1);
        }
        PIN_PROGRAM("destination-word", result->extra,
                    f->opcode == 0x4d ? 0x7fa3 : f->opcode == 0x4f && f->operand == 1 ? 0xaa11 : 0xeca1);
        break;
    case RANGE: {
        uint32_t delta = f->operand >= 2 ? 0x40 : f->opcode == 0x24 ? 10 : 16;

        expected_c = start + delta + 4;
        PIN_PROGRAM("marker", result->marker, f->operand >= 2 ? 0x9042 : 0x9041);
        PIN_PROGRAM("guarded-read", result->guard_hits, 0);
        if (f->operand >= 2)   /* a low-bound rejection never reads its high bound: the first guarded touch is the branch target */
            PIN_PROGRAM("first-edge-touch", program_edge_hit - start, 0x40);
        break;
    }
    case MASK:
        expected_c = start + (f->operand ? 8 : 0x20) + 4;
        PIN_PROGRAM("marker", result->marker, f->operand ? 0x9051 : 0x9052);
        break;
    case CASE_TABLE:
        expected_c = start + (f->operand == 2 ? 0x50 : 0xffffffc0u) + 4;
        PIN_PROGRAM("marker", result->marker, f->operand == 2 ? 0x9063 : 0x9060);
        break;
    case SCALE: {
        unsigned count = (32u - f->operand) & 31u;

        expected_c = start + 4;
        PIN_PROGRAM("factor", result->value, 1u << count);
        PIN_PROGRAM("scaled-x", result->extra, (int16_t)f->operand < 32 ? 0x5369u << count : 0x5369u);
        break;
    }
    case SCALAR: {
        uint32_t value = f->operand;

        expected_c = start + 4;
        switch (f->opcode) {
        case 0x17: value = 0x435a; break;
        case 0x51: case 0x52: value = (uint32_t)(int32_t)(int16_t)f->operand; break;
        case 0x81: value &= 0x9678; break;
        case 0x87: value = 2; break;
        case 0x7d: value = 1; expected_c = start + 2; break;
        case 0x71: value = 1; break;
        case 0x5e: value = 0u - 0x8911; break;
        case 0x8d: case 0x8f: value |= 0x38ac0000; expected_c = start + 6; break;
        }
        PIN_PROGRAM("value", result->value, value);
        break;
    }
    case COLOUR_IMPORT: {
        uint32_t dispatch_word = r32(cur->image + PROGRAM_IMAGE_DISPATCH + 8 * f->opcode);

        expected_c = start + 4;
        if (f->opcode == 0x2e) {
            uint32_t colour = (dispatch_word >> 8) & 0xffu;

            PIN_PROGRAM("rgb", result->value, colour * 0x10101u);
            expected_c = start + 6;
        } else if (f->opcode == 0x50 || f->opcode == 0x66) {
            PIN_PROGRAM("surface-colour", result->value,
                        f->opcode == 0x50 ? ((dispatch_word & 0xffff0000u) | f->operand) : 0x9234u);
        } else if (f->opcode == 0x53) {
            PIN_PROGRAM("ramp", result->extra, 0xffff2500);
        } else if (f->opcode == 0x57) {
            PIN_PROGRAM("record", strstr(result->imports, "2790302d9310bc14") != NULL, 1);
            expected_c = start + 10;
        } else {
            PIN_PROGRAM("mapped-call", strstr(result->imports, " colour(") != NULL, f->operand != 0);
        }
        break;
    }
    case AREA:
        expected_c = start + 10;
        PIN_PROGRAM("colour", result->value, 0x7135);
        break;
    case POINT_REJECT:
        expected_c = start + 8;
        PIN_PROGRAM("point-x", result->value, 0x30001);
        break;
    case INSIDE:
        expected_c = start + 14;
        PIN_PROGRAM("exchange", result->value, 10);
        PIN_PROGRAM("marker", result->marker, 0x9361);
        break;
    case SIZE_BRANCH: {
        const struct { uint16_t scale, operand, factor; uint32_t divisor; uint16_t threshold; } *size = program_size_case(f);
        uint16_t magnitude = (int16_t)size->scale < 0 ? (uint16_t)~size->scale : size->scale;
        uint32_t product = (uint32_t)magnitude * size->operand;
        uint32_t numerator = (((uint32_t)(uint16_t)product * size->factor) + (((product >> 16) * size->factor) << 16)) << 2;
        uint32_t quotient, remainder;
        uint16_t threshold = size->threshold ? size->threshold : f->opcode == 0x5f ? 18 : 12;
        int taken;

        if (size->divisor == 0 || (numerator == 0x80000000u && size->divisor == 0xffffffffu)) {
            /* the host filter at 0x4119a0: saturate by the operands' signs, remainder 7fffffff */
            quotient = ((int32_t)numerator < 0) != ((int32_t)size->divisor < 0) ? 0x80000001u : 0x7fffffffu;
            remainder = 0x7fffffffu;
        } else {
            quotient = (uint32_t)((int32_t)numerator / (int32_t)size->divisor);
            remainder = (uint32_t)((int32_t)numerator % (int32_t)size->divisor);
        }
        taken = (quotient >> 16) == 0 && (uint16_t)quotient < threshold;
        expected_c = start + (taken ? 0x20 : 8) + 4;
        PIN_PROGRAM("numerator", program_size_numerator, numerator);
        PIN_PROGRAM("divisor", program_size_divisor, size->divisor);
        PIN_PROGRAM("quotient", program_size_quotient, quotient);
        PIN_PROGRAM("remainder", program_size_remainder, remainder);
        PIN_PROGRAM("marker", result->marker, taken ? 0x3932 : 0x3931);
        break;
    }
    case COMPILE:
        expected_c = start + (f->operand & 0x100 ? 8 : 6);
        PIN_PROGRAM("program-word", result->value, f->operand & 0x10 ? 2 : 0x38);
        PIN_PROGRAM("modifier", result->extra, f->operand & 0x10 ? 0 : 0xffffu);
        if (f->operand & 0x100) {
            /* in order: parent call, child 38 (fetched again as its rewritten opcode when enabled), child marker,
             * child return, parent marker, parent return */
            static const uint32_t enabled[] = {0, 0x40, 0x40, 0x42, 0x46, 4, 8}, disabled[] = {0, 0x40, 0x42, 0x46, 4, 8};
            const uint32_t *trail = f->operand & 0x10 ? enabled : disabled;
            unsigned count = f->operand & 0x10 ? 7 : 6, same = program_trail_count == count;

            for (unsigned i = 0; same && i < count; i++)
                same = program_trail[i] - start == trail[i];
            PIN_PROGRAM("trail", same, 1);
            PIN_PROGRAM("child", result->child, 0x45c4);
            PIN_PROGRAM("marker", result->marker, 0x31a7);
        } else
            PIN_PROGRAM("marker", result->marker, 0x83b2);
        break;
    }

    if (f->kind == VARIABLE_ORDER || f->kind == RANGE || f->kind == MASK || f->kind == CASE_TABLE) {
        char expected[160];

        program_expected_access(f, expected, sizeof expected);
        printf("G3D program-access %s %u %s: %s\n", f->name, program_placement, cur->name, program_access_log);
        PIN_PROGRAM("access", program_text_hash(program_access_log), program_text_hash(expected));
    }
    if (cur == &ours) {
        expected_flags = program_add_flags(saved_esp - 4 * call_nargs - 24, 4);
        flag_mask = 0x8d5;
    } else if (terminal == 1) {
        expected_flags = program_cmp_flags(flag_operand, 0x93, 0x8000);
        flag_mask = 0x8d5;
    } else if (terminal == 2) {
        expected_flags = program_cmp_flags(flag_operand, 0x76, 0x80);
        flag_mask = 0x8d5;
    } else {
        expected_flags = program_status_flags(flag_operand, 0x80000000u);
    }
    PIN_PROGRAM("eax", result->regs[0], expected_a);
    PIN_PROGRAM("ecx", result->regs[2], expected_c);
    PIN_PROGRAM("edx", result->regs[3], expected_d);
    PIN_PROGRAM("nonvolatiles", result->regs[1] == regs_in[1] &&
                memcmp(result->regs + 4, regs_in + 4, 3 * sizeof(uint32_t)) == 0, 1);
    PIN_PROGRAM("esp", result->esp, 0);
    PIN_PROGRAM("flags", result->flags & flag_mask, expected_flags & flag_mask);
    return differences;
#undef PIN_PROGRAM
}

static unsigned check_programs(unsigned *faults, const char *focus)
{
    void (**observer)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                      uint32_t, uint32_t, uint32_t) = ours_coff_symbol("_g3dprg");
    const unsigned trap_count = sizeof program_traps / sizeof *program_traps;
    unsigned cases = 0, differs = 0;
    uint8_t *guard;
    void *handler;

    if (!observer) {
        *faults = 1;
        return 0;
    }
    guard = VirtualAlloc(NULL, PROGRAM_GUARD + 0x2000, MEM_RESERVE, PAGE_NOACCESS);
    if (!guard || !(program_memory = VirtualAlloc(guard + 0x1000, PROGRAM_GUARD, MEM_COMMIT, PAGE_READWRITE)) ||
        !(program_guard = VirtualAlloc(NULL, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_NOACCESS)) ||
        !(program_edge = VirtualAlloc(NULL, 0x2000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) ||
        !program_decoys() ||
        !(handler = AddVectoredExceptionHandler(1, program_breakpoint))) {
        printf("G3D program setup failed: reserve %p memory %p guard %p decoys %p/%p error %lu\n", (void *)guard,
               (void *)program_memory, (void *)program_guard, (void *)program_decoy_pages[0],
               (void *)program_decoy_pages[1], GetLastError());
        *faults = 1;
        return 0;
    }
    program_report = 1;
    surface_trap_page(program_traps, trap_count, 1);
    *observer = program_model_event;
    for (unsigned index = 0; index < sizeof program_fixtures / sizeof *program_fixtures; index++) {
        const struct program_fixture *f = program_fixtures + index;

        if (focus && strcmp(focus, f->name))
            continue;
        program_fixture = f;
        cases++;
        for (program_placement = 0; program_placement < 2; program_placement++) {
            uint8_t *pc = program_memory + 0x300 + program_placement * 0x10000;
            struct program_snapshot result;
            unsigned bad = 0;

            if (f->kind == MODEL_ENTRY)
                pc += program_placement;
            if (program_uses_edge(f))   /* the operand the CD must not read starts a guarded page: opcode and earlier words stay readable */
                pc = program_edge + program_edge_offset(f);
            program_pc = program_address(pc);
            printf("G3D program-layout %s %u: pc %08x context %08x memory %08x retail %08x ours %08x\n",
                   f->name, program_placement, program_address(pc), program_address(context),
                   program_address(program_memory), program_address(retail.image), program_address(ours.image));
            for (unsigned side = 0; side < 2; side++) {
                cur = side ? &ours : &retail;
                program_execute(f, pc);
                if (faulted || program_pending) {
                    printf("G3D program %s variant %u %s fault or guard\n", f->name, program_placement, cur->name);
                    ++*faults;
                    break;
                }
                program_readback(f, pc, &result);
                unsigned delta = program_expected(f, pc, &result);

                printf("G3D program-case %s %u %s: %u differ, %u dispatches\n",
                       f->name, program_placement, cur->name, delta, result.dispatch_count);
                bad |= delta != 0;
            }
            differs += bad;
            if (*faults)
                break;
        }
        if (*faults)
            break;
    }
    *observer = NULL;
    surface_trap_page(program_traps, trap_count, 0);
    RemoveVectoredExceptionHandler(handler);
    VirtualFree(guard, 0, MEM_RELEASE);
    VirtualFree(program_guard, 0, MEM_RELEASE);
    VirtualFree(program_edge, 0, MEM_RELEASE);
    program_edge = NULL;
    for (unsigned index = 0; index < 2; index++)
        if (program_decoy_pages[index])
            VirtualFree(program_decoy_pages[index], 0, MEM_RELEASE);
    program_guard = NULL;
    if (!cases)
        ++*faults;
    printf("G3D program directed: %u cases, %u differ, %u faults\n", cases, differs, *faults);
    return differs;
}
