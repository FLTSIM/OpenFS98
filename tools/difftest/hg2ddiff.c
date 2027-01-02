/* HG2D services against retail, independently of the PANELS model.
 * Scalar returns are checked against each DLL's Linkage before normalization.
 * Compare eax, host/FE/COM calls, entire .data after each operation, and
 * pixel bytes whenever touched. Deterministic boundary cases precede scripts.
 * In-range unaligned handles are intentionally tested with zero pixels/hw;
 * arbitrary malformed COM pointers and out-of-range accounting indices are
 * outside this suite. Usage: hg2ddiff [scenario_count] [suite] [scripts]. */
#include "../../src/hg2d/hg2d_scale.h"
#include "argcount.h"
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "regslots.h"

#define STDCALL __attribute__((stdcall))
#define DATA_SIZE 0x28cd0u
#define POOL 0x5f60u
#define ADDRESS(pointer) ((uint32_t)(uintptr_t)(pointer))
#define WORD(image, offset) (*(uint32_t *)((image) + (offset)))
#define CHECK(condition) do { if (!(condition)) { printf("fixture failed at %s:%d, scenario %u side %u step %u\n", __FILE__, __LINE__, scenario, side, step); exit(2); } } while (0)

static uint8_t *images[2], initial[2][DATA_SIZE];
#define STATE_CAPACITY 512
#define DESTROY_WITH_HANDLE 1u
static uint8_t states[STATE_CAPACITY][DATA_SIZE], normalized[DATA_SIZE];
static uint32_t results[STATE_CAPACITY], events[STATE_CAPACITY], pixel_addresses[STATE_CAPACITY];
static uint8_t pixel_states[STATE_CAPACITY][0x10000], saved_arena[220][0x10000], saved_supplied[0x10000];
static uint8_t *touched;
static uint8_t arena[220][0x10000], supplied[0x10000];
static uint32_t side, step, scenario, random_state, block_count, alloc_count;
static uint32_t fail_every, load_success, event_hash, operations;
static uint32_t allocations, failures, loads, releases, full_pools, unaligned;
static uint32_t polygon_compare, shaded_map_compare, resource_compare;
static uint32_t mip_build_compare;
static uint8_t mip_build_heap[0x18000], mip_build_states[STATE_CAPACITY][0x18000];
static uint8_t normalized_global[0x2000];
static uint8_t global[0x2000], global_states[STATE_CAPACITY][0x2000];
static uint32_t carries[STATE_CAPACITY], check_carry, palette_calls, notifications;
static uint32_t layout_entry[2], util_linkage;
uint32_t returned_flags;
static const char *active_suite;
static uint32_t host[0x320 / 4], fe[0x20 / 4], object[1], vtable[3];

enum scalar_branch {
    DESTROY_INVALID_LINKAGE, DESTROY_INVALID_HANDLE, UPDATE_INVALID,
    UPDATE_BYTE, UPDATE_REMAP, COLOUR_REMAP, PALETTE_LAYOUT,
    CARRY_REFRESH_CLEAR, CARRY_REFRESH_SET, CARRY_FORCE_CLEAR, CARRY_FORCE_SET,
    CARRY_SELECT_CLEAR, CARRY_SELECT_SET, HAZE_STILL, HAZE_MOVING,
    FLUSH_CLEAN, FLUSH_DIRTY, FAN_REJECTED, FAN_ACCEPTED, SCALAR_BRANCH_COUNT
};
static uint32_t scalar_counts[SCALAR_BRANCH_COUNT][2];

static uint32_t linkage_address(void)
{
    return ADDRESS(images[side] + 0x38);
}

static void scalar_expect(const char *service, uint32_t actual, uint32_t expected)
{
    if (actual == expected) return;
    if (!side) {
        printf("fixture failed: %s scenario %u step %u, %s %08x expected %08x\n",
               active_suite, scenario, step, service, actual, expected);
        exit(2);
    }
    printf("%s scenario %u step %u differs: %s %08x expected %08x\n",
           active_suite, scenario, step, service, actual, expected);
    exit(1);
}

static void report_scalar_counts(const char *suite, int textures_and_colours)
{
    static const struct {
        const char *suite, *branch;
    } cases[SCALAR_BRANCH_COUNT] = {
        {"textures", "destroy-invalid-linkage"}, {"textures", "destroy-invalid-handle"},
        {"textures", "update-invalid"}, {"textures", "update-byte"}, {"textures", "update-remap"},
        {"palette", "colour-remap"}, {"palette", "layout"},
        {"palette", "carry-refresh-0"}, {"palette", "carry-refresh-1"},
        {"palette", "carry-force-0"}, {"palette", "carry-force-1"},
        {"palette", "carry-select-0"}, {"palette", "carry-select-1"},
        {"initialization", "haze-still"}, {"initialization", "haze-moving"},
        {"drawing", "flush-clean"}, {"drawing", "flush-dirty"},
        {"fans", "fan-rejected"}, {"fans", "fan-accepted"}
    };
    for (uint32_t i = 0; i < SCALAR_BRANCH_COUNT; i++) {
        uint32_t retail = scalar_counts[i][0], ours = scalar_counts[i][1];
        if (strcmp(suite, "all") && strcmp(suite, cases[i].suite) &&
            !(textures_and_colours && i <= UPDATE_REMAP) &&
            !((textures_and_colours || !strcmp(suite, "colours")) &&
              i >= COLOUR_REMAP && i <= PALETTE_LAYOUT))
            continue;
        printf("scalar coverage %s: %u/%u\n", cases[i].branch, retail, ours);
        CHECK(retail == ours && retail > 0);
    }
}


/* eax comes from a scripted caller. Three arguments allow +0xa8 too. */
uint32_t invoke(uint32_t function, uint32_t first, uint32_t second,
                uint32_t third, uint32_t eax, uint32_t count);
__asm__(".text\n_invoke:\n\t"
        "pushl %ebp\n\tmovl %esp,%ebp\n\t"
        "pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\t"
        "movl 28(%ebp),%ecx\n\t"
        "cmpl $3,%ecx\n\tjne 1f\n\tpushl 20(%ebp)\n"
        "1:\n\tcmpl $2,%ecx\n\tjb 2f\n\tpushl 16(%ebp)\n"
        "2:\n\ttestl %ecx,%ecx\n\tjz 3f\n\tpushl 12(%ebp)\n"
        "3:\n\tmovl 24(%ebp),%eax\n\t"
        "call *8(%ebp)\n\tpushfl\n\tpopl _returned_flags\n\t"
        "popl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret\n");

static uint32_t random_word(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

static void event(uint32_t value)
{
    event_hash = (event_hash ^ value) * 16777619u;
}

static uint32_t STDCALL host_alloc(uint32_t flags, uint32_t size, uint32_t *out, uint32_t tag)
{
    uint32_t index;
    event(1); event(flags); event(size); event(tag);
    event(ADDRESS(out) - ADDRESS(images[side]));
    CHECK(flags == 4 && size == 0x10000 && tag == 0);
    alloc_count++;
    if (fail_every && alloc_count % fail_every == 0) {
        failures++;
        event(0xffffffff);
        return 0xffffffff; /* Leave *out alone, as the host does. */
    }
    CHECK(block_count < 220);
    for (index = 0; index < size; index++)
        arena[block_count][index] = (uint8_t)(index + block_count + scenario);
    touched = arena[block_count];
    *out = ADDRESS(arena[block_count++]);
    allocations++;
    return 0;
}

static uint32_t STDCALL host_free(uint32_t *out)
{
    event(2); event(*out); event(ADDRESS(out) - ADDRESS(images[side]));
    *out = 0;
    return 0x777;
}

static uint32_t STDCALL fe_load(uint8_t *out, const uint32_t *name, uint32_t selector, uint32_t flags)
{
    uint32_t index;
    event(3); event(ADDRESS(out)); event(*name); event(selector); event(flags);
    CHECK(flags == 0);
    loads++;
    for (index = 0; index < 0x10000; index++)
        out[index] = (uint8_t)(index * 7 + selector);
    return load_success;
}

static uint32_t STDCALL com_release(uint32_t instance)
{
    CHECK(instance == ADDRESS(object));
    event(4); releases++;
    return 17;
}

static uint32_t pool_handle(uint32_t offset)
{
    return ADDRESS(images[side] + POOL) + offset;
}

static uint32_t normalize_result(uint32_t result)
{
    uint32_t base = ADDRESS(images[side]);
    if (result >= base && result < base + DATA_SIZE)
        return result - base + 0x20792000;
    return result;
}

static uint32_t device_flush_compare, device_points_compare, device_linkage_compare;
static uint32_t device_linkage_map[18][2];
static uint32_t device_linkage_value(uint32_t value)
{
    uint32_t index;
    if (!value) return 0;
    for (index = 0; index < 0xc0; index += 4)
        if (value == WORD(initial[side], 0x38 + index)) return WORD(initial[0], 0x38 + index);
    for (index = 0; index < 18; index++)
        if (value == device_linkage_map[index][side]) return device_linkage_map[index][0];
    return value;
}

static void compare(uint32_t result)
{
    uint32_t index;
    CHECK(step < STATE_CAPACITY);
    memcpy(normalized, images[side], DATA_SIZE);
/* The shaded-span fixture deliberately fills its entire 32-row lookup
     * window. Two normally relocated words in its upper half are then bytes,
     * and must be compared literally rather than normalized as pointers. */
#define HG2D_DATA_POINTER(at, target) if (!(shaded_map_compare && (at) >= 0x4e00 && (at) < 0x6e00)) WORD(normalized, at) -= ADDRESS(images[side]) - 0x20792000u;
#include "../../src/hg2d/hg2d_pointers.inc"
#undef HG2D_DATA_POINTER
    if (resource_compare) {
        WORD(normalized, 0xd58) = normalize_result(WORD(normalized, 0xd58));
        WORD(normalized, 0x4d68) = normalize_result(WORD(normalized, 0x4d68));
        WORD(normalized, 0x4d6c) = normalize_result(WORD(normalized, 0x4d6c));
    }
    if (device_points_compare) WORD(normalized, 0x8848) = normalize_result(WORD(normalized, 0x8848));
    if (device_flush_compare) WORD(normalized, 0x885c) = normalize_result(WORD(normalized, 0x885c));
    if (device_linkage_compare) for (index = 0; index < 0xc0; index += 4) {
        WORD(normalized, 0x28880 + index) = device_linkage_value(WORD(normalized, 0x28880 + index));
        WORD(normalized, 0x28c00 + index) = device_linkage_value(WORD(normalized, 0x28c00 + index));
    }
    memcpy(normalized_global, global, sizeof global);
    if (mip_build_compare) WORD(normalized_global, 0xc8c) = normalize_result(WORD(normalized_global, 0xc8c));
    if (resource_compare) {
        WORD(normalized_global, 0xc10) = normalize_result(WORD(normalized_global, 0xc10));
        WORD(normalized_global, 0xc14) = normalize_result(WORD(normalized_global, 0xc14));
    }
    if (polygon_compare) {
        WORD(normalized_global, 0xc14) -= ADDRESS(images[side]) - 0x20792000u;
        if (WORD(normalized, 0x4030))
            WORD(normalized, 0x4030) -= ADDRESS(images[side]) - 0x20792000u;
        if (polygon_compare == 2)
            WORD(normalized, 0x1d88) -= ADDRESS(images[side]) - 0x20792000u;
    }
    /* Service pointers differ by implementation; import links share stubs. */
    memset(normalized + 0x38, 0, 0xc0);
    if (mip_build_compare) {
        if (!side) memcpy(mip_build_states[step], mip_build_heap, sizeof mip_build_heap);
        else if (memcmp(mip_build_states[step], mip_build_heap, sizeof mip_build_heap)) {
            printf("%s scenario %u step %u differs: mip heap\n", active_suite, scenario, step);
            ExitProcess(1);
        }
    }
    if (side == 0) {
        memcpy(states[step], normalized, DATA_SIZE);
        memcpy(global_states[step], normalized_global, sizeof global);
        carries[step] = check_carry ? returned_flags & 1 : 0;
        results[step] = result;
        events[step] = event_hash;
        pixel_addresses[step] = ADDRESS(touched);
        if (touched) memcpy(pixel_states[step], touched, 0x10000);
    } else if (results[step] != result || events[step] != event_hash ||
               pixel_addresses[step] != ADDRESS(touched) ||
               (touched && memcmp(pixel_states[step], touched, 0x10000)) ||
               memcmp(states[step], normalized, DATA_SIZE) ||
               memcmp(global_states[step], normalized_global, sizeof global) ||
               carries[step] != (check_carry ? returned_flags & 1 : 0)) {
        printf("%s scenario %u step %u differs: eax %08x/%08x events %08x/%08x\n",
               active_suite, scenario, step, results[step], result, events[step], event_hash);
        for (index = 0; index < DATA_SIZE; index++)
            if (states[step][index] != normalized[index]) {
                printf("first data byte +%x: %02x/%02x\n", index, states[step][index], normalized[index]);
                break;
            }
        if (touched)
            for (index = 0; index < 0x10000; index++)
                if (pixel_states[step][index] != touched[index]) {
                    printf("first pixel byte +%x: %02x/%02x\n", index, pixel_states[step][index], touched[index]);
                    break;
                }
        if (check_carry) printf("carry %u/%u\n", carries[step], returned_flags & 1);
        for (index = 0; index < sizeof global; index++)
            if (global_states[step][index] != normalized_global[index]) {
                printf("first GLOBAL byte +%x: %02x/%02x\n", index, global_states[step][index], normalized_global[index]);
                break;
            }
        exit(1);
    }
    step++;
    operations++;
}

/* Every call through a slot goes through the register thunk, which seeds eax, ecx and edx: the fixtures' expectations of a
 * kept register use hg2d_in, what the last call was given.  Both sides of a scenario have run when side 0 comes again. */
static HMODULE hg2d_modules[2];
static uint32_t hg2d_in[3];
static void hg2d_entered(struct regs_call *entered, uint32_t offset)
{
    (void)offset;
    memcpy(hg2d_in, entered->in, sizeof hg2d_in);
    entered->saved[0] = ADDRESS(active_suite);     /* the comparison can come after the next suite has started */
}
static uint32_t hg2d_thunk(uint32_t slot, uint32_t target)
{
    static struct { uint32_t target, thunk; } bound[2][0xc0 / 4];
    static uint32_t last;
    if (side == 0 && last == 1) regs_compare();
    last = side;
    if (bound[side][slot / 4].target != target) {       /* binding reads the DLL's symbols */
        bound[side][slot / 4].thunk = regs_bind("HG2D", 0, slot, (int)side, hg2d_modules[side], target);
        bound[side][slot / 4].target = target;
    }
    return bound[side][slot / 4].thunk;
}
/* An address in a module's own data: retail's value is not ours', so the two are compared as offsets (hg2d_rule). */
/* The five spots (user, 2026-12-28) where the same value inside retail's image on both sides is equal: fixture words and one computed number. */
static const struct { uint32_t offset, reg; const char *suite; } spots[] = {
    { 0x78, 0, "gouraud" }, { 0xb4, 1, "textures" }, { 0xb8, 1, "textures" }, { 0xb8, 2, "textures" }, { 0xb0, 0, "textures" }
};
#define SPOTS (sizeof spots / sizeof *spots)
static uint32_t spot_used[SPOTS];
static int spot(uint32_t offset, uint32_t reg, const char *suite)
{
    int i;
    for (i = 0; i < (int)SPOTS; i++)
        if (spots[i].offset == offset && spots[i].reg == reg && !strcmp(spots[i].suite, suite)) return i;
    return -1;
}
static uint32_t hg2d_scrap(const struct regs_call *retail, uint32_t offset)
{
    uint32_t bits = 0, k;
    for (k = 0; k < 3; k++)
        if (retail->out[k] != retail->in[k] &&
            (retail->out[k] - ADDRESS(images[0]) < DATA_SIZE ||
             (regs_retails(retail->out[k]) && spot(offset, k, (const char *)(uintptr_t)retail->saved[0]) >= 0))) bits |= 1u << k;
    return bits;
}
/* A register of a later slice (a value row in regs_values.txt) is not held to the offset either. */
static uint32_t hg2d_pinned(uint32_t offset)
{
    uint32_t i;
    for (i = 0; i < REGS_ROWS; i++)
        if (!strcmp(regs_rows[i].module, "HG2D") && regs_rows[i].id == offset) return regs_pinned[1][i];
    return 0;
}
static int hg2d_rule(const struct regs_call *retail, const struct regs_call *ours, uint32_t offset)
{
    const uint32_t bits = hg2d_scrap(retail, offset) & ~hg2d_pinned(offset);
    uint32_t k;
    for (k = 0; k < 3; k++) {
        const int at = spot(offset, k, (const char *)(uintptr_t)retail->saved[0]);

        if (!(bits >> k & 1)) continue;
        if (at >= 0 && ours->out[k] == retail->out[k]) { spot_used[at]++; continue; }
        if (ours->out[k] - ADDRESS(images[1]) != retail->out[k] - ADDRESS(images[0])) return 1;
    }
    return 0;
}

static uint32_t call(uint32_t slot, uint32_t first, uint32_t second, uint32_t third)
{
    uint32_t result, compared, count = 2, seed = 0xaabbccdd;
    uint32_t linkage = linkage_address();
    uint32_t valid_handle = first >= pool_handle(0) && first < pool_handle(0x28a0);
    /* Two-argument destroy uses third to select the PANELS handle-seeded caller. */
    uint32_t handle_seed = slot == 0xb0 && third == DESTROY_WITH_HANDLE;
    uint16_t remapped_word = 0;
    check_carry = slot == 0x60 || slot == 0x64 || slot == 0x7c;
    if (slot == 0xa8 || slot == 0x70) count = 3;
    if (slot == 0xb4 || slot == 0x6c || slot == 0x7c) count = 1;
    if (slot == 0x04 || slot == 0x58 || slot == 0x5c || slot == 0x60 || slot == 0x64) count = 0;
    if (slot == 0x88 || slot == 0xb8 || slot == 0xb0) seed = handle_seed ? first : linkage;
    if (slot == 0x88)
        remapped_word = (uint16_t)((first & 0xff) | (images[side][0x34c0 + ((first >> 8) & 0xff) * 2] << 8));
    touched = NULL;
    if (slot == 0x6c)
        touched = (uint8_t *)(uintptr_t)first;
    else if (slot == 0xb8 && (second & 2) && valid_handle)
        touched = (uint8_t *)(uintptr_t)*(uint32_t *)(uintptr_t)first;
    {
        /* A handle in eax is this side's own address, which the register cover cannot be given: that call goes straight. */
        const uint32_t target = WORD(images[side], 0x38 + slot);
        const uint32_t thunk = handle_seed ? target : hg2d_thunk(slot, target);
        result = invoke(thunk, first, second, third, seed, count);
    }
    compared = result;
    if (slot == 0xb0) {
        if (!valid_handle) {
            scalar_counts[handle_seed ? DESTROY_INVALID_HANDLE : DESTROY_INVALID_LINKAGE][side]++;
            if (!handle_seed) scalar_expect("invalid destroy", result, hg2d_in[0]);
        }
        if (handle_seed || !valid_handle) compared = 0;
    } else if (slot == 0xb8) {
        if (!valid_handle) {
            scalar_counts[UPDATE_INVALID][side]++;
            scalar_expect("invalid update", result, hg2d_in[0]);
            compared = 0;
        } else if (second & 2) {
            scalar_counts[UPDATE_REMAP][side]++;
        } else {
            scalar_counts[UPDATE_BYTE][side]++;
            scalar_expect("update byte merge", result, (hg2d_in[0] & ~0xffu) | (second & 0xff));
            compared = (uint8_t)result;
        }
    } else if (slot == 0x88) {
        scalar_counts[COLOUR_REMAP][side]++;
        /* Retail keeps the caller's upper half; ours still takes the Linkage's (+0x88 eax, Story 1.9j5c, regs_values.txt). */
        scalar_expect("remap word merge", result, ((side ? linkage : hg2d_in[0]) & 0xffff0000u) | remapped_word);
        scalar_expect("stored remap word", *(uint16_t *)(uintptr_t)second, remapped_word);
        compared = (uint16_t)result;
    } else if (slot == 0xa8 || slot == 0xac || slot == 0x7c) {
        compared = normalize_result(result);
    }
    if (check_carry) {
        enum scalar_branch clear = slot == 0x60 ? CARRY_REFRESH_CLEAR :
                                   slot == 0x64 ? CARRY_FORCE_CLEAR : CARRY_SELECT_CLEAR;
        scalar_counts[clear + (returned_flags & 1)][side]++;
    }
    compare(compared);
    return result;
}

static void texture_range_probes(void)
{
    call(0xb0, pool_handle(0xffffffff), 0, 0);
    call(0xb0, pool_handle(0x28a0), 0, DESTROY_WITH_HANDLE);
    call(0xb4, pool_handle(0x28a0), 0, 0);
    call(0xb8, pool_handle(0x28a0), 3, 0);
}

static void run_textures(uint32_t count)
{
    uint32_t index, descriptor[8] = {1, 0x100, 0, 0, 0, 0, 0, 0};
    uint32_t name, handle, choice;
    memcpy(images[side], initial[side], DATA_SIZE);
    WORD(images[side], 4) = ADDRESS(host);
    WORD(images[side], 0x1c) = ADDRESS(fe);
    block_count = alloc_count = step = 0;
    event_hash = 2166136261u;
    random_state = scenario * 2654435761u + 0x12345;
    if (!random_state) random_state = 1;
    memset(images[side] + POOL, 0, 0x28a0);
    for (index = 0; index < sizeof supplied; index++)
        supplied[index] = (uint8_t)index;
    for (index = 0; index < 256; index++)
        *(uint16_t *)(images[side] + 0x34c0 + index * 2) = (uint16_t)(index * 13 + scenario);
    fail_every = 0;
    load_success = 1;
    if (scenario % 16 == 0) {
        descriptor[6] = ADDRESS(supplied);
        for (index = 0; index < 201; index++) {
            handle = call(0xac, ADDRESS(descriptor), 0, 0);
            CHECK(index < 200 ? handle == pool_handle(index * 0x34) : handle == 0);
        }
        full_pools++;
        call(0xa8, ADDRESS(descriptor), 0, 0); /* Full pool before FE/alloc. */
        call(0xb0, pool_handle(199 * 0x34), 1, 0);
        CHECK(call(0xac, ADDRESS(descriptor), 0, 0) == pool_handle(199 * 0x34));
        if (scenario == 0 && count < 64) {
            /* Short runs need both update paths even if the scripts miss them. */
            texture_range_probes();
            call(0xb8, pool_handle(0), 1, 0);
            CHECK(call(0xb8, pool_handle(0), 2, 0) == ADDRESS(supplied));
        }
        return;
    }
    /* Range boundaries, empty/double-free, unaligned handle accepted. */
    texture_range_probes();
    call(0xb4, pool_handle(1), 0, 0);
    CHECK(WORD(images[side], POOL + 5) == 0x10000);
    call(0xb0, pool_handle(1), 1, DESTROY_WITH_HANDLE);
    unaligned++;
    call(0x6c, ADDRESS(supplied), 0, 0);
    for (index = 0; index < sizeof supplied; index++)
        CHECK(supplied[index] == (uint8_t)((uint8_t)index * 13 + scenario));
    /* Reused free records keep stale metadata, including the flags to clear. */
    for (index = 0; index < 200; index++) {
        uint32_t field;
        for (field = 1; field < 13; field++)
            if (field != 3)
                WORD(images[side], POOL + index * 0x34 + field * 4) = random_word();
    }
    for (index = 0; index < 16; index++)
        WORD(images[side], 0x8800 + index * 4) = random_word();
    WORD(images[side], 0x289ec) = random_word();
    fail_every = 2 + scenario % 5;
    for (index = 0; index < 40; index++) {
        choice = random_word() % 6;
        handle = pool_handle((random_word() % 8) * 0x34);
        if (choice == 0) {
            descriptor[0] = random_word() % 4 ? 1 : 0;
            descriptor[1] = random_word() % 4 ? 0x100 : 0xff;
            descriptor[6] = random_word() % 2 ? ADDRESS(supplied) : 0;
            call(0xac, ADDRESS(descriptor), random_word() % 4 ? 0 : 1, 0);
        } else if (choice == 1) {
            name = random_word() % 2 ? 0x65646973 : 0x74736574;
            load_success = random_word() % 2;
            call(0xa8, ADDRESS(&name), random_word(), random_word() % 2);
        } else if (choice == 2) {
            uint32_t offset = handle - ADDRESS(images[side]);
            /* Exercise hardware release on occupied and empty records. */
            WORD(images[side], offset + 12) = ADDRESS(object);
            WORD(images[side], offset + 28) = random_word() % 9;
            call(0xb0, handle, random_word() & 1, 0);
        } else if (choice == 3) {
            call(0xb4, handle, 0, 0);
        } else if (choice == 4) {
            uint32_t flags = random_word();
            if (!WORD(images[side], handle - ADDRESS(images[side]))) flags &= ~2u;
            call(0xb8, handle, flags, 0);
        } else {
            call(0xb0, handle, random_word() & 1, 0);
        }
    }
    /* Check retained pixels as well as each operation's modified block. */
    if (side == 0) {
        memcpy(saved_arena, arena, block_count * 0x10000);
        memcpy(saved_supplied, supplied, sizeof supplied);
    } else {
        CHECK(!memcmp(saved_arena, arena, block_count * 0x10000));
        CHECK(!memcmp(saved_supplied, supplied, sizeof supplied));
    }
    touched = NULL;
    compare(0);
}

#include "hg2d_palette_suite.inc"
#include "hg2d_device_palette_suite.inc"
#include "hg2d_draw_suite.inc"
#include "hg2d_device_pixels_suite.inc"
#include "hg2d_device_states_suite.inc"
#include "hg2d_device_shutdown_suite.inc"
#include "hg2d_device_config_suite.inc"
#include "hg2d_device_formats_suite.inc"
#include "hg2d_device_select_format_suite.inc"
#include "hg2d_device_flush_suite.inc"
#include "hg2d_device_colour_suite.inc"
#include "hg2d_device_create_suite.inc"
#include "hg2d_device_surfaces_suite.inc"
#include "hg2d_device_reduce_suite.inc"
#include "hg2d_device_upload_suite.inc"
#include "hg2d_device_prepare_suite.inc"
enum device_branch {
    POINT_LOOKUP, POINT_NO_LOOKUP,
    VERTEX_FOG_DISABLED, VERTEX_HIGH_THRESHOLD, VERTEX_ZERO_SCENE,
    PALETTE_FOG_ARITHMETIC, UV_FOG_ARITHMETIC, VERTEX_SHIFT_UPPER, VERTEX_WIDE_DIVISOR_REMAINDER,
    PROJECTED_FOG_DISABLED, PROJECTED_HIGH_THRESHOLD, PROJECTED_ZERO_SCENE,
    PROJECTED_FOG_ARITHMETIC, PROJECTED_ECX_UV, PROJECTED_ECX_DIFFUSE,
    PROJECTED_ECX_GLOBAL, PROJECTED_ECX_DISTANCE, PROJECTED_ECX_MAXIMUM,
    PROJECTED_ECX_FAR_MAXIMUM, PROJECTED_ECX_NEGATIVE_DISTANCE,
    PROJECTED_ECX_THRESHOLD_EQUAL,
    DEVICE_BRANCH_COUNT
};
static uint32_t device_counts[DEVICE_BRANCH_COUNT][2];

static void report_device_counts(enum device_branch first, enum device_branch end)
{
    static const char *const names[DEVICE_BRANCH_COUNT] = {
        "depth-point-lookup", "depth-point-no-lookup",
        "vertex-fog-disabled", "vertex-high-threshold", "vertex-zero-scene",
        "palette-fog-arithmetic", "uv-fog-arithmetic", "vertex-shift-upper", "vertex-wide-divisor-remainder",
        "projected-fog-disabled", "projected-high-threshold", "projected-zero-scene",
        "projected-near-fog-arithmetic", "projected-ecx-uv", "projected-ecx-diffuse",
        "projected-ecx-global", "projected-ecx-distance", "projected-ecx-maximum",
        "projected-ecx-far-maximum", "projected-ecx-negative-distance",
        "projected-ecx-threshold-equal"
    };

    for (enum device_branch branch = first; branch < end; branch++) {
        uint32_t retail = device_counts[branch][0], ours = device_counts[branch][1];
        printf("device coverage %s: %u/%u\n", names[branch], retail, ours);
        CHECK(retail == ours && retail > 0);
    }
}

static void compare_device_register(uint32_t index, uint32_t value)
{
    if (!side) register_states[step][index] = value;
    else scalar_expect("device register", value, register_states[step][index]);
}

static uint32_t device_scale_calls, device_scale_depth;
uint32_t device_scale_ecx, device_scale_edx;

uint32_t STDCALL device_scale_stub_body(uint32_t depth)
{
    hg2d_scale_result result = hg2d_scale(depth, GLOBAL_HALF(0xd42), WORD(global, 0x320));

    device_scale_calls++;
    device_scale_depth = depth;
    event(0xd144); event(depth);
    device_scale_ecx = result.shift;
    device_scale_edx = result.remainder;
    return result.quotient;
}

void device_scale_stub(void);
__asm__(".text\n_device_scale_stub:\n\tpushl 4(%esp)\n\tcall _device_scale_stub_body@4\n\t"
    "movl _device_scale_ecx,%ecx\n\tmovl _device_scale_edx,%edx\n\tret $4\n");

static uint32_t device_scale_input(uint32_t depth, uint16_t d42, uint32_t divisor)
{
    GLOBAL_HALF(0xd42) = d42;
    WORD(global, 0x320) = divisor;
    return depth;
}

/* Preserve quotient boundaries with shift zero and a positive divisor.
 * The divisor-six rows also leave a nonzero remainder. */
static uint32_t device_scale_fixture(uint32_t index)
{
    static const struct {
        uint32_t depth;
        uint16_t d42;
        uint32_t divisor;
    } vectors[] = {
        {0, 24, 2}, {4, 24, 6}, {766, 24, 6}, {769, 24, 6},
        {76798, 24, 6}, {76801, 0xfff8, 6}, {76804, 24, 6},
        {0x1fff00, 24, 2}, {0x1fff000, 24, 2}, {0xc34fff, 24, 2},
        {0xc35000, 24, 2}, {0xc35001, 24, 2},
        {INT32_MAX, 24, 2}, {0x80000000, 24, 2}, {0xffffffff, 0xfff8, 2}
    };
    const uint32_t count = sizeof vectors / sizeof vectors[0];
    index %= count;
    return device_scale_input(vectors[index].depth, vectors[index].d42, vectors[index].divisor);
}

static void compare_device_scale_call(void)
{
    static uint32_t calls[STATE_CAPACITY], depths[STATE_CAPACITY];
    if (!side) {
        calls[step] = device_scale_calls;
        depths[step] = device_scale_depth;
    } else {
        scalar_expect("G3D +0x44 call count", device_scale_calls, calls[step]);
        scalar_expect("G3D +0x44 depth", device_scale_depth, depths[step]);
    }
}

#include "hg2d_device_points_suite.inc"
#include "hg2d_device_commit_suite.inc"
#include "hg2d_device_lines_suite.inc"
#include "hg2d_device_vertices_suite.inc"
#include "hg2d_device_projected_suite.inc"
#include "hg2d_device_text_suite.inc"
#include "hg2d_device_disc_suite.inc"
#include "hg2d_device_scene_suite.inc"
#include "hg2d_polygon_suite.inc"
#include "hg2d_fill_suite.inc"
#include "hg2d_resource_suite.inc"
#include "hg2d_init_suite.inc"
#include "hg2d_matrix_suite.inc"
#include "hg2d_projective_suite.inc"
#include "hg2d_mip_build_suite.inc"
#include "hg2d_textured_suite.inc"
#include "hg2d_perspective_suite.inc"
#include "hg2d_affine_suite.inc"
#include "hg2d_perspective_fill_suite.inc"
#include "hg2d_gouraud_suite.inc"
#include "hg2d_blit_suite.inc"
#include "hg2d_disc_suite.inc"
#include "hg2d_fan_suite.inc"
#include "hg2d_software_contract_suite.inc"

static LONG WINAPI fault(EXCEPTION_POINTERS *exception)
{
    printf("fault scenario %u side %u step %u at %p code %lx\n", scenario, side, step,
           exception->ExceptionRecord->ExceptionAddress, exception->ExceptionRecord->ExceptionCode);
    ExitProcess(2);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main(int argc, char **argv)
{
    uint32_t count = argc > 1 ? (uint32_t)arg_count(argv[1]) : 20000;
    HMODULE modules[2], util;
    const char *suite = argc > 2 ? argv[2] : "all";
    int textures_and_colours = !strcmp(suite, "textures,colours");
    int scripts_only = argc >= 4 && !strcmp(argv[3], "scripts");
    if (scripts_only && (textures_and_colours || !strcmp(suite, "colours"))) {
        fprintf(stderr, "hg2ddiff: %s requires the colour vectors and cannot run in scripts mode\n", suite);
        return 2;
    }
    CHECK(textures_and_colours || !strcmp(suite, "all") || !strcmp(suite, "textures") || !strcmp(suite, "palette") || !strcmp(suite, "colours") || !strcmp(suite, "drawing") || !strcmp(suite, "polygons") || !strcmp(suite, "fills") || !strcmp(suite, "textured") || !strcmp(suite, "affine") || !strcmp(suite, "gouraud") || !strcmp(suite, "blits") || !strcmp(suite, "lifecycle") || !strcmp(suite, "optimized") || !strcmp(suite, "perspective") || !strcmp(suite, "discs") || !strcmp(suite, "perspective_fill") || !strcmp(suite, "matrix_vertices") || !strcmp(suite, "matrix_fills") || !strcmp(suite, "projective") || !strcmp(suite, "projective_keyed") || !strcmp(suite, "projective_fog") || !strcmp(suite, "projective_key_fog") || !strcmp(suite, "projective_dither") || !strcmp(suite, "projective_dither_fog") || !strcmp(suite, "projective_dither_key") || !strcmp(suite, "projective_dither_key_fog") || !strcmp(suite, "projective_plane") || !strcmp(suite, "projective_mip") || !strcmp(suite, "projective_mip_fog") || !strcmp(suite, "projective_mip_dither") || !strcmp(suite, "projective_mip_dither_fog") || !strcmp(suite, "resources") || !strcmp(suite, "initialization") || !strcmp(suite, "projective_mip_build") || !strcmp(suite, "fans") || !strcmp(suite, "device_palettes") || !strcmp(suite, "device_pixels") || !strcmp(suite, "device_states") || !strcmp(suite, "device_shutdown") || !strcmp(suite, "device_config") || !strcmp(suite, "device_formats") || !strcmp(suite, "device_select_format") || !strcmp(suite, "device_flush") || !strcmp(suite, "device_colour") || !strcmp(suite, "device_create") || !strcmp(suite, "device_surfaces") || !strcmp(suite, "device_reduce") || !strcmp(suite, "device_upload") || !strcmp(suite, "device_prepare") || !strcmp(suite, "device_texture") || !strcmp(suite, "device_batch") || !strcmp(suite, "device_points") || !strcmp(suite, "device_commit") || !strcmp(suite, "device_lines") || !strcmp(suite, "device_vertices") || !strcmp(suite, "device_projected") || !strcmp(suite, "device_text") || !strcmp(suite, "device_disc") || !strcmp(suite, "device_scene") || !strcmp(suite, "device_selection"));
    SetUnhandledExceptionFilter(fault);
    CHECK(AddVectoredExceptionHandler(1, draw_exception));
    {
        DWORD previous_protection;
        uint8_t *allocation = VirtualAlloc(NULL, CANVAS_SIZE + 0x2000, MEM_RESERVE | MEM_COMMIT, PAGE_NOACCESS);
        CHECK(allocation);
        canvas = allocation + 0x1000;
        CHECK(VirtualProtect(canvas, CANVAS_SIZE, PAGE_READWRITE, &previous_protection));
    }
    modules[0] = LoadLibraryA("HG2D_retail.dll");
    modules[1] = LoadLibraryA("HG2D_ours.dll");
    CHECK(count > 0 && modules[0] && modules[1] && modules[0] != modules[1]);
    CHECK(ADDRESS(modules[0]) == 0x20730000);
    hg2d_modules[0] = modules[0]; hg2d_modules[1] = modules[1];
    regs_scrap = hg2d_scrap;
    regs_rule = hg2d_rule;
    regs_on_entry = hg2d_entered;

    util = LoadLibraryA("UTIL_retail.dll");
    CHECK(util);
    util_linkage = ADDRESS(GetProcAddress(util, "Linkage"));
    CHECK(util_linkage);
    layout_entry[0] = 0x20731c42;
    layout_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_palette_layout"));
    CHECK(layout_entry[1]);
    for (side = 0; side < 2; side++) {
        images[side] = (uint8_t *)GetProcAddress(modules[side], "ImportTable");
        CHECK(images[side] && (uint8_t *)GetProcAddress(modules[side], "Linkage") == images[side] + 0x38);
        CHECK(WORD(images[side], 0x38) == 13);
        CHECK(WORD(images[side], 0) == 1 && WORD(images[side], 8) == 2 &&
              WORD(images[side], 0x10) == 4 && WORD(images[side], 0x18) == 18 &&
              WORD(images[side], 0x20) == 20 && WORD(images[side], 0x28) == 14 &&
              WORD(images[side], 0x30) == 0);
        memcpy(initial[side], images[side], DATA_SIZE);
    }
    device_format_entry[0] = 0x2078e7d0; device_convert_entry[0] = 0x2078e890;
    device_format_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_format"));
    device_convert_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_convert"));
    CHECK(device_format_entry[1] && device_convert_entry[1]);
    device_states_entry[0] = 0x2078c400; device_state_entry[0] = 0x2078c680; device_draw_state_entry[0] = 0x2078cc80;
    device_states_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_states"));
    device_state_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_state"));
    device_draw_state_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_draw_state"));
    CHECK(device_states_entry[1] && device_state_entry[1] && device_draw_state_entry[1]);
    device_shutdown_entry[0] = 0x2078c370;
    device_shutdown_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_shutdown"));
    CHECK(device_shutdown_entry[1]);
    device_formats_entry[0] = 0x2078fb00;
    device_formats_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_formats"));
    CHECK(device_formats_entry[1]);
    device_select_format_entry[0] = 0x2078bd30;
    device_select_format_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_select_format"));
    CHECK(device_select_format_entry[1]);
    device_flush_entry[0] = 0x2078c800;
    device_flush_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_flush"));
    CHECK(device_flush_entry[1]);
    device_colour_entry[0] = 0x2078cd50;
    device_colour_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_colour"));
    CHECK(device_colour_entry[1]);
    device_create_entry[0] = 0x2078c030;
    device_create_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_create"));
    CHECK(device_create_entry[1]);
    device_surface_entry[0] = 0x2078e550; device_allocate_entry[0] = 0x2078e640; device_reuse_entry[0] = 0x2078e400;
    device_surface_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_surface"));
    device_allocate_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_allocate"));
    device_reuse_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_reuse"));
    CHECK(device_surface_entry[1] && device_allocate_entry[1] && device_reuse_entry[1]);
    device_reduce_entry[0] = 0x2078ebd0;
    device_reduce_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_reduce"));
    CHECK(device_reduce_entry[1]);
    device_upload_entry[0] = 0x2078f460;
    device_upload_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_upload"));
    CHECK(device_upload_entry[1]);
    device_prepare_entry[0] = 0x2078f600;
    device_prepare_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_prepare"));
    CHECK(device_prepare_entry[1]);
    device_texture_entry[0] = 0x2078f7d0;
    device_texture_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_texture"));
    CHECK(device_texture_entry[1]);
    device_batch_entry[0] = 0x2078cce0;
    device_batch_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_batch"));
    CHECK(device_batch_entry[1]);
    device_point_entry[0][0] = 0x2078ced0; device_point_entry[1][0] = 0x2078cf90;
    device_point_entry[0][1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_point"));
    device_point_entry[1][1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_depth_point"));
    CHECK(device_point_entry[0][1] && device_point_entry[1][1]);
    device_projected_vertex_entry[0] = 0x2078d370;
    device_projected_vertex_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_projected_vertex"));
    device_dispatch_entry[0] = 0x2078c6b0; device_begin_entry[0] = 0x2078b8c0; device_end_entry[0] = 0x2078ba10;
    device_dispatch_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_dispatch"));
    device_begin_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_begin"));
    device_end_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_end"));
    device_select_entry[0] = 0x2078b760;
    device_select_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_select"));
    CHECK(device_dispatch_entry[1] && device_begin_entry[1] && device_end_entry[1] && device_select_entry[1]);
    device_scene_map(modules[1]);
    device_disc_entry[0] = 0x2078ded0;
    device_disc_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_disc"));
    CHECK(device_disc_entry[1]);
    device_text_entry[0] = 0x2078e2e0;
    device_text_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_text"));
    CHECK(device_projected_vertex_entry[1] && device_text_entry[1]);
    if (!strcmp(suite, "device_text") || !strcmp(suite, "all"))
        for (side = 0; side < 2; side++) device_text_imports(modules[side]);
    device_palette_vertex_entry[0] = 0x2078dcd0;
    device_palette_vertex_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_palette_vertex"));
    device_uv_vertex_entry[0] = 0x2078d7a0;
    device_uv_vertex_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_uv_vertex"));
    device_intensity_vertex_entry[0] = 0x2078da60;
    device_intensity_vertex_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_intensity_vertex"));
    CHECK(device_uv_vertex_entry[1] && device_intensity_vertex_entry[1]);
    CHECK(device_palette_vertex_entry[1]);
    device_commit_entry[0] = 0x2078da30; device_nop_entry[0] = 0x2078d060;
    device_commit_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_commit"));
    device_nop_entry[1] = ADDRESS(GetProcAddress(modules[1], "hg2d_device_nop"));
    CHECK(device_commit_entry[1] && device_nop_entry[1]);
    {
        const char *names[] = {"hg2d_device_fixed_line","hg2d_device_horizontal","hg2d_device_vertical","hg2d_device_line","hg2d_device_frame"};
        uint32_t entries[] = {0x2078d0e0,0x2078d070,0x2078d090,0x2078d0b0,0x2078d2b0};
        for (uint32_t index = 0; index < 5; index++) {
            device_line_entry[index][0] = entries[index]; device_line_entry[index][1] = ADDRESS(GetProcAddress(modules[1], names[index]));
            CHECK(device_line_entry[index][1]);
        }
    }
    {
        const char *names[] = {"hg2d_device_blend", "hg2d_device_mipmap", "hg2d_device_filter", "hg2d_device_fog"};
        uint32_t entries[] = {0x2078bdf0, 0x2078bf80, 0x2078bf10, 0x2078be50};
        for (uint32_t index = 0; index < 4; index++) {
            device_config_entry[index][0] = entries[index];
            device_config_entry[index][1] = ADDRESS(GetProcAddress(modules[1], names[index]));
            CHECK(device_config_entry[index][1]);
        }
    }
    for (side = 0; side < 2; side++) init_imports(modules[side]);
    regs_images(images[0], images[1], DATA_SIZE);
    host[0x20c / 4] = ADDRESS(regs_stub((const void *)host_alloc, 0));
    host[0x214 / 4] = ADDRESS(regs_stub((const void *)host_free, 0));
    fe[0x1c / 4] = ADDRESS(regs_stub((const void *)fe_load, 0));
    vtable[2] = ADDRESS(com_release);
    object[0] = ADDRESS(vtable);
    host[0x290 / 4] = ADDRESS(regs_stub((const void *)host_realize, 0));
    active_suite = "lifecycle";
    for (side = 0; side < 2; side++) {
        draw_reset();
        CHECK(drawing(0x08,0,0,0,0,0,0) == hg2d_in[0]);
    }
    printf("hg2ddiff lifecycle: register-preserving teardown, 0 differ\n");
    run_software_contracts(suite, modules[0]);
    operations = 0;
    if (textures_and_colours || !strcmp(suite, "all") || !strcmp(suite, "textures")) {
        active_suite = "textures";
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_textures(count);
        printf("hg2ddiff textures: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
        printf("per side: allocations %u, failures %u, FE loads %u, COM releases %u, full pools %u, unaligned %u\n",
               allocations / 2, failures / 2, loads / 2, releases / 2, full_pools / 2, unaligned / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "palette")) {
        active_suite = "palette";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_palette();
        printf("hg2ddiff palette: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
        printf("per side: %u realizations, %u CHAIN notifications\n", palette_calls / 2, notifications / 2);
    }
    if (!scripts_only && (textures_and_colours || !strcmp(suite, "all") ||
                          !strcmp(suite, "palette") || !strcmp(suite, "colours")))
        run_colour_vectors();
    if (!strcmp(suite, "all") || !strcmp(suite, "resources")) {
        active_suite = "resources";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_resources();
        printf("hg2ddiff resources: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "initialization")) {
        init_chain_list = ADDRESS(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 32));
        CHECK(init_chain_list);
        active_suite = "initialization";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_initialization();
        HeapFree(GetProcessHeap(), 0, (void *)(uintptr_t)init_chain_list);
        printf("hg2ddiff initialization: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_palettes")) {
        active_suite = "device_palettes";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_palettes();
        printf("hg2ddiff device_palettes: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_pixels")) {
        active_suite = "device_pixels";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_pixels();
        printf("hg2ddiff device_pixels: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_states")) {
        active_suite = "device_states";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_states();
        printf("hg2ddiff device_states: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_shutdown")) {
        active_suite = "device_shutdown";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_shutdown();
        printf("hg2ddiff device_shutdown: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_config")) {
        active_suite = "device_config";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_config();
        printf("hg2ddiff device_config: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_formats")) {
        active_suite = "device_formats";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_formats();
        printf("hg2ddiff device_formats: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_select_format")) {
        active_suite = "device_select_format";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_select_format();
        printf("hg2ddiff device_select_format: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_flush")) {
        active_suite = "device_flush";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_flush();
        printf("hg2ddiff device_flush: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_colour")) {
        active_suite = "device_colour";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_colour();
        printf("hg2ddiff device_colour: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_create")) {
        active_suite = "device_create";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_create();
        printf("hg2ddiff device_create: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_surfaces")) {
        active_suite = "device_surfaces";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_surfaces();
        printf("hg2ddiff device_surfaces: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_reduce")) {
        active_suite = "device_reduce";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_reduce();
        printf("hg2ddiff device_reduce: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_upload")) {
        active_suite = "device_upload";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_upload();
        printf("hg2ddiff device_upload: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_prepare")) {
        active_suite = "device_prepare";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_prepare();
        printf("hg2ddiff device_prepare: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_texture")) {
        active_suite = "device_texture";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_texture();
        printf("hg2ddiff device_texture: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_batch")) {
        active_suite = "device_batch";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_batch();
        printf("hg2ddiff device_batch: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_points")) {
        active_suite = "device_points";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_points();
        report_device_counts(POINT_LOOKUP, VERTEX_FOG_DISABLED);
        printf("hg2ddiff device_points: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_commit")) {
        active_suite = "device_commit";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_commit();
        printf("hg2ddiff device_commit: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_selection")) {
        active_suite = "device_selection"; operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_selection();
        printf("hg2ddiff device_selection: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_scene")) {
        active_suite = "device_scene"; operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_scene();
        printf("hg2ddiff device_scene: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_disc")) {
        active_suite = "device_disc"; operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_disc();
        printf("hg2ddiff device_disc: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_projected")) {
        active_suite = "device_projected"; operations = draw_div_repairs = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_projected();
        report_device_counts(PROJECTED_FOG_DISABLED, DEVICE_BRANCH_COUNT);
        printf("hg2ddiff device_projected: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
        printf("retail projected vertex divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_text")) {
        active_suite = "device_text"; operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_text();
        printf("hg2ddiff device_text: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_vertices")) {
        active_suite = "device_vertices"; operations = draw_div_repairs = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_vertices();
        report_device_counts(VERTEX_FOG_DISABLED, PROJECTED_FOG_DISABLED);
        printf("hg2ddiff device_vertices: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
        printf("retail device vertex signed DIV repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "device_lines")) {
        active_suite = "device_lines"; operations = draw_div_repairs = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_device_lines();
        printf("hg2ddiff device_lines: %u scenarios, %u operations, 0 differ\n", count, operations / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "drawing")) {
        active_suite = "drawing";
        operations = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_drawing();
        printf("hg2ddiff drawing: %u scenarios, %u operations, %u matching faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "polygons")) {
        active_suite = "polygons";
        scenario = 0;
        for (side = 0; side < 2; side++) check_matrix_vertex_ecx();
        puts("software matrix-edge ECX: 1/1");
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_polygons();
        printf("hg2ddiff polygons: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "fills")) {
        active_suite = "fills";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_fills();
        printf("hg2ddiff fills: %u scenarios, %u operations, %u matching faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "matrix_vertices")) {
        active_suite = "matrix_vertices";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_matrix_vertices();
        printf("hg2ddiff matrix_vertices: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "matrix_fills")) {
        active_suite = "matrix_fills";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_matrix_fills();
        printf("hg2ddiff matrix_fills: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective")) {
        active_suite = "projective";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_projective();
        printf("hg2ddiff projective: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_keyed")) {
        active_suite = "projective_keyed";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_projective_keyed();
        printf("hg2ddiff projective_keyed: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_fog")) {
        active_suite = "projective_fog";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_projective_fog();
        printf("hg2ddiff projective_fog: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_key_fog")) {
        active_suite = "projective_key_fog";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 2; phase++)
                for (side = 0; side < 2; side++) run_projective_key_fog(phase);
        printf("hg2ddiff projective_key_fog: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_dither")) {
        active_suite = "projective_dither";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 2; phase++)
                for (side = 0; side < 2; side++) run_projective_dither(phase);
        printf("hg2ddiff projective_dither: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_dither_fog")) {
        active_suite = "projective_dither_fog";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 2; phase++)
                for (side = 0; side < 2; side++) run_projective_dither_fog(phase);
        printf("hg2ddiff projective_dither_fog: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_dither_key")) {
        active_suite = "projective_dither_key";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 2; phase++)
                for (side = 0; side < 2; side++) run_projective_dither_key(phase);
        printf("hg2ddiff projective_dither_key: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_dither_key_fog")) {
        active_suite = "projective_dither_key_fog";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 3; phase++)
                for (side = 0; side < 2; side++) run_projective_dither_key_fog(phase);
        printf("hg2ddiff projective_dither_key_fog: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_plane")) {
        active_suite = "projective_plane";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 4; phase++)
                for (side = 0; side < 2; side++) run_projective_plane(phase);
        printf("hg2ddiff projective_plane: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_mip")) {
        active_suite = "projective_mip";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 2; phase++)
                for (side = 0; side < 2; side++) run_projective_mip(phase);
        printf("hg2ddiff projective_mip: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_mip_fog")) {
        active_suite = "projective_mip_fog";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 2; phase++)
                for (side = 0; side < 2; side++) run_projective_mip_fog(phase);
        printf("hg2ddiff projective_mip_fog: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_mip_dither")) {
        active_suite = "projective_mip_dither";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 3; phase++)
                for (side = 0; side < 2; side++) run_projective_mip_dither(phase);
        printf("hg2ddiff projective_mip_dither: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_mip_dither_fog")) {
        active_suite = "projective_mip_dither_fog";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t phase = 0; phase < 3; phase++)
                for (side = 0; side < 2; side++) run_projective_mip_dither_fog(phase);
        printf("hg2ddiff projective_mip_dither_fog: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "projective_mip_build")) {
        active_suite = "projective_mip_build";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_projective_mip_build();
        printf("hg2ddiff projective_mip_build: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "textured")) {
        active_suite = "textured";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_textured();
        printf("hg2ddiff textured: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "affine")) {
        active_suite = "affine";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_affine();
        printf("hg2ddiff affine: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "gouraud")) {
        active_suite = "gouraud";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_gouraud();
        printf("hg2ddiff gouraud: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "blits")) {
        active_suite = "blits";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_blits();
        printf("hg2ddiff blits: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "discs")) {
        active_suite = "discs";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_discs();
        printf("hg2ddiff discs: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "perspective")) {
        active_suite = "perspective";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_perspective();
        printf("hg2ddiff perspective: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "perspective_fill")) {
        active_suite = "perspective_fill";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_perspective_fill();
        printf("hg2ddiff perspective_fill: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
        printf("retail host divide repairs: %u\n", draw_div_repairs);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "fans")) {
        active_suite = "fans";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (uint32_t rounding = 0; rounding < 4; rounding++)
                for (side = 0; side < 2; side++) run_fans(rounding);
        printf("hg2ddiff fans: %u scenarios, %u operations, %u faults, 0 differ\n", count, operations / 2, draw_faults / 2);
    }
    if (!strcmp(suite, "all") || !strcmp(suite, "optimized")) {
        DWORD old_protection;
        CHECK(VirtualProtect((uint8_t *)modules[0] + 0x1000, 0x5f266, PAGE_EXECUTE_READWRITE, &old_protection));
        active_suite = "optimized";
        operations = draw_div_repairs = draw_faults = 0;
        for (scenario = 0; scenario < count; scenario++)
            for (side = 0; side < 2; side++) run_optimized();
        printf("hg2ddiff optimized: %u scenarios, %u operations, %u faults, 0 differ\n",
               count, operations / 2, draw_faults / 2);
    }
    report_scalar_counts(suite, textures_and_colours);
    regs_compare();
    {
        uint32_t i, unused = 0;
        for (i = 0; i < SPOTS; i++) {
            printf("hg2d spot +%02x %s %s: used %u\n", spots[i].offset, regs_names[spots[i].reg], spots[i].suite, spot_used[i]);
            unused += !spot_used[i] && !strcmp(suite, "all");
        }
        /* One suite alone does not call every slot: only the whole run requires it (and hgunion.py, a split one). */
        if (unused) printf("registers: %u spots never used\n", unused);
        return regs_report_for(strcmp(suite, "all") ? "one-suite" : __BASE_FILE__) != 0 || unused != 0;
    }
}
