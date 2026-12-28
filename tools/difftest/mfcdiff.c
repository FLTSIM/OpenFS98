/* One MFC ordinal in the CD's MFC42.DLL and in ours, everything compared (Story 2.2, docs/modules/mfc42.md).
 *
 *   mfcdiff.exe [real|real-base|base] [seeds] [first seed]     base, real-base: Story 2.2's operations alone, for the test DLL of
 *                                                             tools/mfc_breaks.py
 *
 * Run from a folder with MFC42.DLL (ours, the count build), MFC42CD.DLL (the CD's, behind ours), MFC42RT.DLL (the CD's again:
 * retail) and res0.dll .. res3.dll (tools/difftest/mfcdiff_res.py). Story 2.3a's operations are in mfcdiff_23a.inc, 2.3b's in mfcdiff_23b.inc,
 * 2.4a's, 2.4b's and 2.4c's in mfcdiff_24a.inc, mfcdiff_24b.inc and mfcdiff_24c.inc.
 * Each copy's import slots are replaced before its DllMain, so its whole life runs on the stubs below: their state, and an
 * arena that holds every allocation, exist once per side. Every seed runs each operation of s_ops retail first, then ours first.
 *
 * After each call: result, call log, faults, registers, `.data` and the arena of the two sides must mean the same, and the
 * side that did not run must be byte for byte as before, like the writable data of our own DLL after either side's call. An address is compared by what it points at (enum kind, same_value()).
 * With `real` (needs a display) the window calls of USER32 are the real ones, each behind a stub that logs it and gives MFC
 * virtual window and hook handles; the windows themselves are observed without sending messages (observe()).
 * Exit 0: no difference; 1: `N differ`; 2: the harness, its table or a control is wrong, which is never a result. */
#include <windows.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"   /* a row of the operations names what it uses */
#include "../../src/platform/mfc/fs98mfc_layout.h"
#include "../../src/platform/mfc/fs98mfc_count.h"
#include "../../src/world/world_exceptions.h"

#define CHECK(ok) do { if (!(ok)) give_up(__LINE__, #ok); } while (0)
#define ARENA_SIZE 0x100000u
#define PAGE 0x1000u
#define MAX_BLOCKS 512
#define MAX_HANDLES 64
#define MAX_CALLS 1024
#define WINDOWS 8u
#define TEST_AID 7002u            /* a test DLL may export room for the addresses a deliberate break needs */
#define MAX_DATA 0x8000u
#define FILL_GUARD 0xfd
#define FILL_NEW 0xcd
#define FILL_FREED 0xdd
#define GUARD_BYTES 8u
#define CPP_THROW 0xe06d7363u
#define WM_PROBE (WM_USER + 7)
#define WND_VTABLE 0x98d7cu      /* CWnd's, an image offset */
#define SLOT_WINDOW_PROC 40      /* +0xa0 */
#define MAX_SEEN 96

enum { RETAIL, OURS };
/* how a dword is compared. BY_MEANING: an address in the side's image or arena by where it leads, anything else as bytes */
enum kind { BY_MEANING, AS_BYTES, AS_HANDLE };
/* what a difference is reported as */
enum area { RESULT, OBJECT, HEAP, STATE, CALLS, ISOLATION, ABI, FAULT, ORDER, WINDOW, THROW, AREAS };
static const char *const s_areas[] = {"result", "object", "heap", "state", "calls", "isolation", "abi", "fault", "order", "window", "throw"};

struct block { uint32_t offset, size; uint8_t live, area; };
struct call_entry { const char *name; char kinds[8]; uint32_t values[7]; };    /* the arguments, then the result */

/* what the stubs keep for one side, and what a scenario puts back */
struct state {
    uint32_t filter_hook, filter_procedure, cursor;     /* the message filter's hook, beside the CBT hook; the cursor shown */
    uint32_t used, block_count, handle_count, tls_count, last_error, error_mode, atom_count, adjust_fdiv, thread, tls[2][64];    /* tls: of each thread */
    uint32_t handles[MAX_HANDLES];
    struct block blocks[MAX_BLOCKS];
    /* real windows: the HWND behind a handle, MFC's one hook and its window procedure, the parent and the CWnd of the scenario */
    uint32_t real[MAX_HANDLES], hook, hook_procedure, procedure, parent_handle, parent_object, window_object;
};
struct seen { uint32_t count, values[MAX_SEEN]; };
struct side {
    HMODULE module;
    uint32_t base, size, data, data_size;
    uint8_t *arena;
    uint32_t startup_blocks;
    struct state state;
    struct call_entry calls[MAX_CALLS];
    uint32_t call_count, foreign;       /* foreign: calls that came from the other side's code */
    uint8_t kinds[ARENA_SIZE / 4];      /* enum kind of each arena dword */
    uint8_t first[MAX_DATA];            /* .data before DllMain */
    uint8_t relocated[MAX_DATA / 4];
    struct seen seen;                   /* what can be seen of the side's windows after its call */
    HHOOK real_hook, real_filter;
    uint32_t vtable;                    /* real mode: CWnd's vtable with this side's address of #6374 */
};
struct snapshot { struct state state; uint8_t data[MAX_DATA], arena[ARENA_SIZE], kinds[ARENA_SIZE / 4]; };

struct call {       /* offsets used by mfc_call below */
    uint32_t function, self, count, arguments[24];
    uint32_t eax, esp, ebx, esi, edi, ebp, flags;       /* 0x6c */
    uint32_t saved_esp;                                 /* 0x88 */
    uint32_t fault, access, address;
    /* a C++ throw: its magic, the address it threw, its ThrowInfo, and what World's record check makes of it */
    uint32_t magic, thrown, info, accepted, world_object;
    uint32_t fail_at;                   /* which malloc of the call returns 0; none */
    uint32_t raw_object;                /* the record's second parameter as raised */
    uint32_t bare;                      /* rethrows without object and ThrowInfo raised during the call */
    uint32_t rethrown[4];               /* the last one as raised: its parameter count, then the three parameters */
    uint32_t fail_import;               /* enum failing: the import whose next call fails */
};

static struct side s_sides[2];
static HMODULE s_ours;
static uint32_t s_ours_size;
static int s_active;                    /* the side that runs now */
static struct snapshot s_start[2];       /* after start-up: every scenario begins here */
static uint32_t s_seed, s_random, s_digest, s_order, s_step;
static const char *s_name = "start-up";
static uint32_t s_differ, s_scenarios, s_found, s_printed[AREAS];
static int s_quiet, s_real, s_creating;
static uint32_t s_got[1 + 2 * 8];  /* the receivers and messages the test DLL's #6374 got: a count, then pairs */
static char s_title[2][128];       /* the title each side's window was last given */
static uint32_t s_scratch_record[32];   /* a test DLL's room for a changed throw record: it has no memory of its own that it may write */

static void __attribute__((noreturn)) finish(int code)
{
    fflush(stdout);
    fflush(stderr);
    TerminateProcess(GetCurrentProcess(), code);        /* no DLL_PROCESS_DETACH: shutdown is not compared */
    for (;;)
        ;
}

static void __attribute__((noreturn)) give_up(int line, const char *what)
{
    fprintf(stderr, "fixture failed at mfcdiff.c:%d, %s seed=%lx order=%lu step=%lu side=%d: %s\n", line, s_name, (unsigned long)s_seed,
            (unsigned long)s_order, (unsigned long)s_step, s_active, what);
    finish(2);
}

static uint32_t rnd(uint32_t limit)
{
    s_random = s_random * 1103515245u + 12345u;
    return (s_random >> 8) % limit;
}

/* --- differences --- */
static uint32_t s_found_areas;         /* a bit for each area of the running step's differences */
static void __attribute__((format(printf, 2, 3))) differ(enum area area, const char *format, ...)
{
    va_list list;

    s_found++;
    s_found_areas |= 1u << area;
    if (s_quiet || s_printed[area]++ >= 5)
        return;
    printf("DIFFER %s seed=%lx order=%lu step=%lu %s: ", s_name, (unsigned long)s_seed, (unsigned long)s_order, (unsigned long)s_step, s_areas[area]);
    va_start(list, format);
    vprintf(format, list);
    va_end(list);
    printf("\n");
}

/* --- what an address means --- */
struct meaning { uint32_t what, number, offset; };
enum { BYTES, IMAGE, OUR_DLL, BLOCK, NO_ACCESS, A_HANDLE, WRONG_SIDE };
static const char *const s_meanings[] = {"", "image+", "our DLL+", "block ", "no-access page+", "handle ", "WRONG SIDE "};

static int in_side(const struct side *side, uint32_t v)
{
    return v - side->base < side->size || v - (uint32_t)side->arena < ARENA_SIZE + PAGE;
}

static struct meaning meaning(int k, uint32_t v, enum kind kind)
{
    const struct side *side = &s_sides[k];
    struct meaning m = {BYTES, 0, v};
    uint32_t offset = v - (uint32_t)side->arena, low = 0, high = side->state.block_count, i;

    if (kind == AS_BYTES)
        return m;
    if (kind == AS_HANDLE) {
        for (i = 0; i < side->state.handle_count; i++)
            if (side->state.handles[i] == v)
                return (struct meaning){A_HANDLE, i, 0};
        for (i = 0; i < s_sides[!k].state.handle_count; i++)
            if (s_sides[!k].state.handles[i] == v)
                return (struct meaning){WRONG_SIDE, 0, v};
        return m;
    }
    if (v - side->base < side->size)
        return (struct meaning){IMAGE, 0, v - side->base};
    if (k == OURS && v - (uint32_t)s_ours < s_ours_size)
        return (struct meaning){OUR_DLL, 0, v - (uint32_t)s_ours};
    if (in_side(&s_sides[!k], v))
        return (struct meaning){WRONG_SIDE, 0, v};
    if (offset >= ARENA_SIZE + PAGE)
        return m;
    if (offset >= ARENA_SIZE)
        return (struct meaning){NO_ACCESS, 0, offset - ARENA_SIZE};
    while (low < high) {                /* the last block that starts at or before it */
        i = (low + high) / 2;
        if (side->state.blocks[i].offset <= offset)
            low = i + 1;
        else
            high = i;
    }
    if (!low)
        return (struct meaning){BLOCK, 0xffffffffu, offset};
    return (struct meaning){BLOCK, low - 1, offset - side->state.blocks[low - 1].offset};
}

static void digest(uint32_t v)
{
    s_digest = (s_digest ^ v) * 16777619u;
}

static int same_value(uint32_t retail, uint32_t ours, enum kind kind)
{
    struct meaning r = meaning(RETAIL, retail, kind), o = meaning(OURS, ours, kind);

    digest(r.what);
    digest(r.number);
    digest(r.offset);
    return r.what != WRONG_SIDE && r.what == o.what && r.number == o.number && r.offset == o.offset;
}

static const char *text_of(int k, uint32_t v, enum kind kind)
{
    static char buffers[2][64];
    struct meaning m = meaning(k, v, kind);

    if (m.what == BLOCK || m.what == A_HANDLE)
        snprintf(buffers[k], sizeof buffers[k], "%s%lu+%#lx", s_meanings[m.what], (unsigned long)m.number, (unsigned long)m.offset);
    else
        snprintf(buffers[k], sizeof buffers[k], "%s%#lx", s_meanings[m.what], (unsigned long)m.offset);
    return buffers[k];
}

/* --- the arena: every allocation of a side, numbered in order, never reused within a scenario --- */
static void declare(int k, uint32_t address, uint32_t size, enum kind kind)
{
    uint32_t offset = address - (uint32_t)s_sides[k].arena;

    CHECK(offset < ARENA_SIZE && size <= ARENA_SIZE - offset);
    memset(s_sides[k].kinds + offset / 4, kind, (size + 3) / 4);
}

static uint32_t allocate(int k, uint32_t size, enum area area)
{
    struct side *side = &s_sides[k];
    struct block *block = &side->state.blocks[side->state.block_count];
    uint32_t room = ((size + 7) & ~7u) + GUARD_BYTES;

    CHECK(side->state.block_count < MAX_BLOCKS && size < ARENA_SIZE && room <= ARENA_SIZE - side->state.used);
    side->state.block_count++;
    *block = (struct block){side->state.used, size, 1, area};
    side->state.used += room;
    memset(side->arena + block->offset, FILL_GUARD, room);
    memset(side->arena + block->offset, FILL_NEW, size);
    memset(side->kinds + block->offset / 4, BY_MEANING, room / 4);
    return (uint32_t)side->arena + block->offset;
}

static struct block *find_block(int k, uint32_t address)
{
    struct meaning m = meaning(k, address, BY_MEANING);
    return m.what == BLOCK && m.number != 0xffffffffu && !m.offset ? &s_sides[k].state.blocks[m.number] : NULL;
}

static void release(int k, uint32_t address)
{
    struct block *block = find_block(k, address);

    if (!address)
        return;
    if (!block || !block->live) {       /* not this side's to free: the real heap's behaviour is undefined, so it is only noted */
        s_sides[k].foreign++;
        return;
    }
    block->live = 0;
    memset(s_sides[k].arena + block->offset, FILL_FREED, block->size);
    declare(k, address, block->size, AS_BYTES);
}

static uint32_t s_live[2];             /* live allocations after start-up */
static uint32_t live_blocks(int k)
{
    uint32_t i, n = 0;

    for (i = 0; i < s_sides[k].state.block_count; i++)
        n += s_sides[k].state.blocks[i].live;
    return n;
}

/* Handles differ in value between the sides, so that one compared as a number is seen. MFC's handle maps hash the value: (h >> 4) % the
 * table's size, so the two values are a multiple of 16 * 2*3*5*7*11*13*17 apart and fall into the same place for every size in use. */
static uint32_t new_handle(int k)
{
    struct state *state = &s_sides[k].state;
    uint32_t handle = 0x00a10004u + (k == OURS ? 16u * 510510u : 0) + state->handle_count * 4;

    CHECK(state->handle_count < MAX_HANDLES);
    state->handles[state->handle_count++] = handle;
    return handle;
}

/* --- the import slots: each has a few bytes of code that note the slot, then jump to a stub --- */
struct slot { const char *dll, *name; int side; };
static struct slot s_slots[2048];
static uint32_t s_slot_count;
static uint32_t s_slot;                 /* the slot the running stub was called through */

/* Every call that reaches a stub is logged: `kinds` has a letter for each argument (n number, p address, h handle), then one for the
 * result (also v, none). */
static uint32_t note_as(const char *name, const char *kinds, va_list list)
{
    struct side *side = &s_sides[s_active];
    struct call_entry *entry = &side->calls[side->call_count];
    int i;

    CHECK(side->call_count < MAX_CALLS && strlen(kinds) < sizeof entry->kinds);
    side->call_count++;
    entry->name = name;
    strcpy(entry->kinds, kinds);
    for (i = 0; kinds[i] && kinds[i] != 'v'; i++)
        entry->values[i] = va_arg(list, uint32_t);
    return i ? entry->values[i - 1] : 0;
}

static uint32_t note(const char *kinds, ...)
{
    const struct slot *slot = &s_slots[s_slot];
    va_list list;
    uint32_t last;

    s_sides[s_active].foreign += slot->side != s_active;
    va_start(list, kinds);
    last = note_as(slot->name, kinds, list);
    va_end(list);
    return last;
}

/* what reaches a procedure of the harness */
static void note_message(const char *name, const char *kinds, ...)
{
    va_list list;

    va_start(list, kinds);
    note_as(name, kinds, list);
    va_end(list);
}
#define U(x) ((uint32_t)(x))

/* the C runtime */
static uint32_t s_mallocs[2], s_failed[2], s_handler_ran[2], s_fail_at;
enum failing { FAIL_NONE, FAIL_LOCAL_ALLOC, FAIL_LOCAL_REALLOC, FAIL_GLOBAL_ALLOC, FAIL_TLS_ALLOC };
static uint32_t s_fail_import, s_version[2] = {0x05650004, 0x05650004};      /* Windows NT 4 */
static int failing(enum failing which)
{
    if (s_fail_import != which)
        return 0;
    s_fail_import = FAIL_NONE;
    return 1;
}
static uint32_t __cdecl stub_malloc(uint32_t n)
{
    if (++s_mallocs[s_active] == s_fail_at) {
        s_failed[s_active]++;
        return note("np", n, 0);
    }
    return note("np", n, allocate(s_active, n, HEAP));
}
static void __cdecl stub_free(uint32_t p) { note("pv", p); release(s_active, p); }
static uint32_t __cdecl stub_realloc(uint32_t p, uint32_t n)
{
    uint32_t q = allocate(s_active, n, HEAP);
    struct block *block = find_block(s_active, p);

    CHECK(!p || (block && block->live));
    if (p)
        memcpy((void *)q, (void *)p, block->size < n ? block->size : n);
    note("pnp", p, n, q);
    release(s_active, p);
    return q;
}
static uint32_t __cdecl stub_dllonexit(uint32_t function, uint32_t *begin, uint32_t *end)       /* the module's own table grows on its own heap */
{
    uint32_t n = *end - *begin, table = stub_realloc(*begin, n + 4);

    *(uint32_t *)(table + n) = function;
    *begin = table;
    *end = table + n + 4;
    return function;
}
/* an address on the caller's stack says nothing by its value */
static uint32_t place(const void *p)
{
    NT_TIB *thread;

    __asm__("movl %%fs:0x18,%0" : "=r"(thread));        /* NtCurrentTeb() does not compile without a warning here */
    return U(p) >= U(thread->StackLimit) && U(p) < U(thread->StackBase) ? 0x57ac0000 : U(p);
}
static void *__cdecl stub_memset(void *to, int value, uint32_t n) { note("pnnv", place(to), value, n); return memset(to, value, n); }
static int __cdecl stub_memcmp(const void *a, const void *b, uint32_t n) { int d = memcmp(a, b, n); note("ppnn", place(a), place(b), n, (d > 0) - (d < 0)); return d; }
static uint32_t __cdecl stub_strlen(const char *text) { return note("pn", place(text), strlen(text)); }
/* the real ones read the runtime's code page tables, which both sides would share: here every character is one byte */
static char *__cdecl stub_mbsrchr(const char *text, uint32_t c) { char *found = strrchr(text, c); note("pnn", place(text), c, found ? found - text : -1); return found; }
static char *__cdecl stub_mbsinc(const char *text) { note("pv", place(text)); return (char *)text + 1; }
static void __cdecl __attribute__((used)) note_move(const void *to, const void *from, uint32_t n) __asm__("_note_move");
static void __cdecl note_move(const void *to, const void *from, uint32_t n) { note("ppnv", place(to), place(from), n); }
/* memcpy and memmove: the CD's 1997 MSVCRT leaves 7 in ecx, whatever the length (AGENTS.md) */
__asm__(".globl _stub_memmove\n_stub_memmove:\n\tpushl %edx\n\tpushl 16(%esp)\n\tpushl 16(%esp)\n\tpushl 16(%esp)\n\tcall _note_move\n\taddl $12,%esp\n\tpopl %edx\n"
        "\tpushl %esi\n\tpushl %edi\n\tmovl 12(%esp),%edi\n\tmovl 16(%esp),%esi\n\tmovl 20(%esp),%ecx\n"
        "\tcmpl %esi,%edi\n\tja 1f\n\trep movsb\n\tjmp 2f\n1:\tleal -1(%esi,%ecx),%esi\n\tleal -1(%edi,%ecx),%edi\n\tstd\n\trep movsb\n\tcld\n"
        "2:\tmovl 12(%esp),%eax\n\tmovl $7,%ecx\n\tpopl %edi\n\tpopl %esi\n\tret\n");
void stub_memmove(void);

/* KERNEL32 */
static uint32_t WINAPI stub_local_alloc(uint32_t flags, uint32_t n)
{
    uint32_t p;

    if (failing(FAIL_LOCAL_ALLOC))
        return note("nnp", flags, n, 0);
    p = allocate(s_active, n, HEAP);

    CHECK(!(flags & LMEM_MOVEABLE));    /* start-up asks for fixed memory only */
    if (flags & LMEM_ZEROINIT)
        memset((void *)p, 0, n);
    return note("nnp", flags, n, p);
}
static uint32_t WINAPI stub_local_realloc(uint32_t p, uint32_t n, uint32_t flags)
{
    uint32_t q;
    struct block *block = find_block(s_active, p);

    CHECK(block && block->live && flags == LMEM_MOVEABLE);
    if (failing(FAIL_LOCAL_REALLOC))
        return note("pnnp", p, n, flags, 0);
    q = allocate(s_active, n, HEAP);
    memcpy((void *)q, (void *)p, block->size < n ? block->size : n);
    release(s_active, p);
    return note("pnnp", p, n, flags, q);
}
static uint32_t WINAPI stub_local_free(uint32_t p) { release(s_active, p); return note("pn", p, 0); }
/* a movable block's handle is a block of its own that holds the address */
static uint32_t WINAPI stub_global_alloc(uint32_t flags, uint32_t n)
{
    uint32_t p, h;

    CHECK(flags & GMEM_MOVEABLE);
    if (failing(FAIL_GLOBAL_ALLOC))
        return note("nnp", flags, n, 0);
    h = allocate(s_active, 4, HEAP);
    p = *(uint32_t *)h = allocate(s_active, n, HEAP);
    if (flags & GMEM_ZEROINIT)
        memset((void *)p, 0, n);
    return note("nnp", flags, n, h);
}
static uint32_t WINAPI stub_global_lock(uint32_t h) { return note("pp", h, h ? *(uint32_t *)h : 0); }
static uint32_t WINAPI stub_global_handle(uint32_t p)     /* the live 4-byte block that holds the address */
{
    const struct state *state = &s_sides[s_active].state;
    uint32_t i, h = 0;

    for (i = 0; p && !h && i < state->block_count; i++)
        if (state->blocks[i].live && state->blocks[i].size == 4 && *(uint32_t *)(s_sides[s_active].arena + state->blocks[i].offset) == p)
            h = (uint32_t)s_sides[s_active].arena + state->blocks[i].offset;
    return note("pp", p, h);
}
static uint32_t WINAPI stub_global_realloc(uint32_t h, uint32_t n, uint32_t flags)
{
    struct block *block = find_block(s_active, h), *data;
    uint32_t q;

    CHECK(block && block->live && flags & GMEM_MOVEABLE);
    data = find_block(s_active, *(uint32_t *)h);
    CHECK(data && data->live);
    q = allocate(s_active, n, HEAP);
    memcpy((void *)q, (void *)*(uint32_t *)h, data->size < n ? data->size : n);
    release(s_active, *(uint32_t *)h);
    *(uint32_t *)h = q;
    return note("pnnp", h, n, flags, h);
}
static uint32_t WINAPI stub_global_unlock(uint32_t h) { return note("pn", h, 0); }
static uint32_t WINAPI stub_tls_alloc(void)
{
    CHECK(s_sides[s_active].state.tls_count < 64);
    return note("n", failing(FAIL_TLS_ALLOC) ? TLS_OUT_OF_INDEXES : s_sides[s_active].state.tls_count++);
}
static uint32_t *tls_slot(uint32_t i) { CHECK(i < 64); return &s_sides[s_active].state.tls[s_sides[s_active].state.thread][i]; }
static uint32_t WINAPI stub_tls_get(uint32_t i) { s_sides[s_active].state.last_error = 0; return note("np", i, *tls_slot(i)); }
static uint32_t WINAPI stub_tls_set(uint32_t i, uint32_t v) { *tls_slot(i) = v; return note("npn", i, v, 1); }
/* a section is six dwords in the module's own data: only the count of entries is used */
static void WINAPI stub_section_init(uint32_t *section) { memset(section, 0, 24); note("pv", U(section)); }
static void WINAPI stub_section_enter(uint32_t *section) { section[2]++; note("pv", U(section)); }
static void WINAPI stub_section_leave(uint32_t *section) { section[2]--; note("pv", U(section)); }
static uint32_t WINAPI stub_increment(int32_t *p) { return note("pn", U(p), ++*p); }
static uint32_t WINAPI stub_decrement(int32_t *p) { return note("pn", U(p), --*p); }
static uint32_t WINAPI stub_lstrlen(const char *text) { return note("pn", place(text), text ? strlen(text) : 0); }
static uint32_t hash(const char *text)          /* for a text on the caller's stack, whose place says nothing */
{
    uint32_t h = 2166136261u;

    while (text && *text)
        h = (h ^ (uint8_t)*text++) * 16777619u;
    return h;
}
static uint32_t WINAPI stub_lstrcat(char *to, const char *from) { strcat(to, from); note("nnv", hash(to), hash(from)); return U(to); }
static uint32_t WINAPI stub_system_directory(char *to, uint32_t room) { CHECK(room > 20); strcpy(to, "C:\\WINDOWS\\SYSTEM"); return note("nn", room, 17); }
static uint32_t WINAPI stub_lstrcpy(char *to, const char *from) { strcpy(to, from); note("nv", hash(from)); return U(to); }
static uint32_t WINAPI stub_lstrcpyn(char *to, const char *from, int32_t room) { lstrcpynA(to, from, room); note("nnv", hash(from), room); return U(to); }
static uint32_t WINAPI stub_find_resource(HMODULE module, char *name, char *type) { return note("pnnp", U(module), U(name), U(type), U(FindResourceA(module, name, type))); }
static uint32_t WINAPI stub_load_string(HINSTANCE module, uint32_t id, char *to, int32_t room)
{
    uint32_t length = LoadStringA(module, id, to, room);
    return note("pnnnn", U(module), id, hash(to), room, length);
}
static uint32_t __cdecl stub_strdup(const char *text)
{
    uint32_t p = allocate(s_active, strlen(text) + 1, HEAP);

    strcpy((char *)p, text);
    declare(s_active, p, strlen(text) + 1, AS_BYTES);
    return note("np", hash(text), p);
}
/* what 2.4c's imports answer: both sides hear the same */
static struct {
    uint32_t path_ok, volume_ok, volume_flags, find_ok, global_locks, profile_ok, active_window;
    char full[0x104];
    void (*thrower)(void);              /* GetVolumeInformationA throws instead */
    const char *module_path;            /* GetModuleFileNameA's answer for an instance, when set */
} s_env;
static uint32_t WINAPI stub_module_name(uint32_t module, char *to, uint32_t room)       /* the same file name for both copies */
{
    const char *name = module && s_env.module_path ? s_env.module_path : module ? "C:\\FS98\\MFC42.DLL" : "C:\\FS98\\FLTSIM98.EXE";
    CHECK(room > strlen(name));
    strcpy(to, name);
    return note("pnn", module, room, strlen(name));
}
static uint32_t WINAPI stub_load_library(const char *name) { return note("nn", hash(name), lstrcmpiA(name, "MSVCRT.DLL") ? 0 : 0x78000000); }  /* MFC42LOC.DLL: none */
static uint32_t WINAPI stub_error_mode(uint32_t mode)
{
    uint32_t old = s_sides[s_active].state.error_mode;
    s_sides[s_active].state.error_mode = mode;
    return note("nn", mode, old);
}
static uint32_t WINAPI stub_version(void) { return note("n", s_version[s_active]); }
static uint32_t WINAPI stub_unhook_unreal(uint32_t hook) { return note("nn", hook, 1); }
static uint32_t WINAPI stub_process_version(uint32_t process) { return note("nn", process, 0x00040000); }
static uint32_t WINAPI stub_thread(void) { return note("n", 0xfffffffe); }
static uint32_t WINAPI stub_thread_id(void) { return note("n", 0x44); }
static uint32_t WINAPI stub_oem_page(void) { return note("n", 437); }
static uint32_t WINAPI stub_page_info(uint32_t page, CPINFO *info)
{
    memset(info, 0, sizeof *info);
    info->MaxCharSize = 1;
    info->DefaultChar[0] = '?';
    return note("nn", page, 1);
}

/* USER32 and GDI32, as far as start-up asks: a screen of 1024x768 at 96 dpi */
static uint32_t WINAPI stub_register_message(const char *name) { return note("nn", hash(name), 0xc000 + s_sides[s_active].state.atom_count++); }
static uint32_t WINAPI stub_metrics(uint32_t i) { return note("nn", i, i == 0 ? 1024 : i == 1 ? 768 : 10 + i); }
static uint32_t WINAPI stub_colour(uint32_t i) { return note("nn", i, 0x010101 * i); }
static uint32_t WINAPI stub_brush(uint32_t i) { return note("nh", i, new_handle(s_active)); }
static uint32_t WINAPI stub_cursor(uint32_t instance, uint32_t name) { return note("pnh", instance, name, new_handle(s_active)); }
static uint32_t WINAPI stub_get_dc(uint32_t window) { return note("hh", window, new_handle(s_active)); }
static uint32_t WINAPI stub_release_dc(uint32_t window, uint32_t dc) { return note("hhn", window, dc, 1); }
static uint32_t WINAPI stub_cursor_position(POINT *point) { point->x = point->y = 100; return note("n", 1); }
/* the windows of the handle operations: the second half are children of the first */
static uint32_t s_first_window;
static uint32_t window_handle(int k, uint32_t i) { return s_sides[k].state.handles[s_first_window + i]; }
static uint32_t WINAPI stub_parent(uint32_t window)
{
    uint32_t i;

    for (i = 0; i < WINDOWS && window != window_handle(s_active, i); i++)
        ;
    return note("hh", window, i < WINDOWS && i >= WINDOWS / 2 ? window_handle(s_active, i - WINDOWS / 2) : 0);
}
static uint32_t WINAPI stub_caps(uint32_t dc, uint32_t i) { return note("hnn", dc, i, 96); }

/* --- real windows ---
 * MFC sees virtual window handles (new_handle(), as for the stubbed ones), so that its maps and objects are alike on both sides.
 * Every USER32 import reached translates them, and so do the two ways user32 calls MFC: the hook and the window procedure. */
static const char *const s_window_classes[2] = {"fs98mfcR", "fs98mfcO"};
static LRESULT CALLBACK hook_thunk(int code, WPARAM wparam, LPARAM lparam);
static LRESULT CALLBACK filter_thunk(int code, WPARAM wparam, LPARAM lparam)        /* the message filter's: no window to translate */
{
    CHECK(s_sides[s_active].state.filter_procedure);
    return ((LRESULT (CALLBACK *)(int, WPARAM, LPARAM))s_sides[s_active].state.filter_procedure)(code, wparam, lparam);
}
static LRESULT CALLBACK procedure_thunk(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static HWND real_of(uint32_t handle)
{
    struct state *state = &s_sides[s_active].state;
    uint32_t i;

    for (i = 0; i < state->handle_count; i++)
        if (handle && state->handles[i] == handle && state->real[i])
            return (HWND)state->real[i];
    for (i = 0; i < s_sides[!s_active].state.handle_count; i++)
        if (handle && s_sides[!s_active].state.handles[i] == handle)
            s_sides[s_active].foreign++;
    return (HWND)handle;                /* none, or nothing user32 knows */
}

static uint32_t handle_index(int k, HWND window)     /* or MAX_HANDLES */
{
    const struct state *state = &s_sides[k].state;
    uint32_t i;

    for (i = state->handle_count; window && i--;)
        if (state->real[i] == U(window))
            return i;
    return MAX_HANDLES;
}

/* the running side's handle of a window; a new one only while that side creates it */
static uint32_t virtual_of(HWND window)
{
    struct state *state = &s_sides[s_active].state;
    uint32_t i = handle_index(s_active, window), handle;

    if (!window)
        return 0;
    if (i < MAX_HANDLES)
        return state->handles[i];
    if (handle_index(!s_active, window) < MAX_HANDLES) {
        s_sides[s_active].foreign++;
        return s_sides[!s_active].state.handles[handle_index(!s_active, window)];
    }
    CHECK(s_creating);
    handle = new_handle(s_active);
    state->real[state->handle_count - 1] = U(window);
    return handle;
}

static uint32_t WINAPI stub_create_window(uint32_t extended, const char *class_name, const char *name, uint32_t style, int x, int y, int width, int height,
                                          uint32_t parent, uint32_t menu, uint32_t instance, void *parameter)
{
    HWND window;
    uint32_t handle;

    CHECK(class_name);
    note("nnnnnnv", extended, strcmp(class_name, s_window_classes[s_active]) ? hash(class_name) : 1, hash(name), style, x, y);
    s_creating = 1;
    window = CreateWindowExA(extended, class_name, name, style, x, y, width, height, real_of(parent), (HMENU)menu, (HINSTANCE)instance, parameter);
    handle = virtual_of(window);
    s_creating = 0;
    return note("nnhnpph", width, height, parent, menu, instance, place(parameter), handle);
}
static uint32_t WINAPI stub_destroy_window(uint32_t window) { note("hv", window); return note("n", DestroyWindow(real_of(window))); }
static uint32_t WINAPI stub_is_window(uint32_t window) { return note("hn", window, IsWindow(real_of(window))); }
static uint32_t WINAPI stub_get_parent(uint32_t window) { uint32_t parent = virtual_of(GetParent(real_of(window))); return note("hh", window, parent); }
static uint32_t WINAPI stub_set_window_text(uint32_t window, const char *text) { note("hnv", window, hash(text)); return note("n", SetWindowTextA(real_of(window), text)); }
static uint32_t WINAPI stub_get_window_text_length(uint32_t window) { return note("hn", window, GetWindowTextLengthA(real_of(window))); }
static uint32_t WINAPI stub_get_window_text(uint32_t window, char *to, int room)
{
    int length = GetWindowTextA(real_of(window), to, room);
    return note("hpnnn", window, place(to), room, hash(to), length);
}
static uint32_t WINAPI stub_get_window_long(uint32_t window, int which)
{
    uint32_t value = GetWindowLongA(real_of(window), which);

    if (which == GWL_WNDPROC && value == U(procedure_thunk))
        value = s_sides[s_active].state.procedure;
    return note("hnp", window, which, value);
}
static uint32_t WINAPI stub_set_window_long(uint32_t window, int which, uint32_t value)
{
    struct side *side = &s_sides[s_active];
    uint32_t real = value, old;

    note("hnpv", window, which, value);
    if (which == GWL_WNDPROC && value - side->base < side->size) {      /* MFC's procedure: user32 calls it through the thunk */
        CHECK(!side->state.procedure || side->state.procedure == value);
        side->state.procedure = value;
        real = U(procedure_thunk);
    }
    old = SetWindowLongA(real_of(window), which, real);
    if (which == GWL_WNDPROC && old == U(procedure_thunk))
        old = side->state.procedure;
    return note("p", old);
}
static uint32_t WINAPI stub_call_window_procedure(uint32_t procedure, uint32_t window, uint32_t message, uint32_t wparam, uint32_t lparam)
{
    note("phnnpv", procedure, window, message, wparam, place((void *)lparam));
    return note("n", CallWindowProcA((WNDPROC)procedure, real_of(window), message, wparam, lparam));
}
static uint32_t WINAPI stub_default_window_procedure(uint32_t window, uint32_t message, uint32_t wparam, uint32_t lparam)
{
    note("hnnpv", window, message, wparam, place((void *)lparam));
    return note("n", DefWindowProcA(real_of(window), message, wparam, lparam));
}
static uint32_t WINAPI stub_set_hook(int id, uint32_t procedure, uint32_t module, uint32_t thread)
{
    struct side *side = &s_sides[s_active];

    if (id == WH_MSGFILTER) {
        CHECK(!side->state.filter_hook && !side->real_filter);
        side->state.filter_hook = new_handle(s_active);
        side->state.filter_procedure = procedure;
        CHECK((side->real_filter = SetWindowsHookExA(id, filter_thunk, NULL, GetCurrentThreadId())) != NULL);
        return note("npnnh", id, procedure, module, thread, side->state.filter_hook);
    }
    CHECK(id == WH_CBT && !side->state.hook && !side->real_hook);
    side->state.hook = new_handle(s_active);
    side->state.hook_procedure = procedure;
    side->real_hook = SetWindowsHookExA(id, hook_thunk, NULL, GetCurrentThreadId());
    CHECK(side->real_hook);
    return note("npnnh", id, procedure, module, thread, side->state.hook);
}
static uint32_t WINAPI stub_unhook(uint32_t hook)
{
    struct side *side = &s_sides[s_active];
    uint32_t ok = hook && hook == side->state.hook;

    if (hook && hook == side->state.filter_hook) {
        CHECK(UnhookWindowsHookEx(side->real_filter));
        side->real_filter = NULL;
        side->state.filter_hook = side->state.filter_procedure = 0;
        return note("hn", hook, 1);
    }
    if (ok) {
        CHECK(UnhookWindowsHookEx(side->real_hook));
        side->real_hook = NULL;
        side->state.hook = side->state.hook_procedure = 0;
    }
    return note("hn", hook, ok);
}
/* the CBT codes whose first argument is a window */
static int window_code(int code)
{
    return code == HCBT_CREATEWND || code == HCBT_DESTROYWND || code == HCBT_ACTIVATE || code == HCBT_SETFOCUS || code == HCBT_MOVESIZE
           || code == HCBT_MINMAX;
}
static uint32_t WINAPI stub_next_hook(uint32_t hook, int code, uint32_t wparam, uint32_t lparam)
{
    uint32_t window = window_code(code);

    note(window ? "hnhpv" : "hnnpv", hook, code, wparam, place((void *)lparam));
    return note("n", CallNextHookEx(NULL, code, window ? (WPARAM)real_of(wparam) : wparam, lparam));
}
static uint32_t WINAPI stub_begin_paint(uint32_t window, PAINTSTRUCT *paint)
{
    HDC dc = BeginPaint(real_of(window), paint);

    CHECK(!dc);                         /* only the failing case is compared */
    return note("hpn", window, place(paint), 0);
}

static LRESULT CALLBACK hook_thunk(int code, WPARAM wparam, LPARAM lparam)
{
    typedef LRESULT (CALLBACK *procedure)(int, WPARAM, LPARAM);
    struct state *state = &s_sides[s_active].state;
    CBT_CREATEWNDA *create = (void *)lparam;
    HWND parent;
    LRESULT result;

    CHECK(state->hook_procedure);
    if (code != HCBT_CREATEWND)
        return ((procedure)state->hook_procedure)(code, window_code(code) ? virtual_of((HWND)wparam) : wparam, lparam);
    parent = create->lpcs->hwndParent;
    create->lpcs->hwndParent = (HWND)virtual_of(parent);
    result = ((procedure)state->hook_procedure)(code, virtual_of((HWND)wparam), lparam);
    create->lpcs->hwndParent = parent;
    return result;
}

static LRESULT CALLBACK procedure_thunk(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    CHECK(s_sides[s_active].state.procedure);
    return CallWindowProcA((WNDPROC)s_sides[s_active].state.procedure, (HWND)virtual_of(window), message, wparam, lparam);
}

/* the procedure of the harness's window classes: what reaches it is part of what can be seen of a window */
static int s_logging;
static LRESULT CALLBACK class_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (s_logging) {
        uint32_t value = 0;

        if (message == WM_SETTEXT)
            value = hash((const char *)lparam);
        else if (message == WM_SIZE || message == WM_MOVE || message == WM_PROBE)
            value = lparam;
        if (message == WM_PARENTNOTIFY)
            note_message("parent notify", "hnhv", virtual_of(window), wparam, virtual_of((HWND)lparam));
        else
            note_message("class procedure", "hnnnv", virtual_of(window), message, wparam, value);
    }
    if (message == WM_PROBE)
        return wparam * 31 + lparam;
    return DefWindowProcA(window, message, wparam, lparam);
}

/* the call of a message step: the message goes to MFC's procedure and from there to #6374, through the vtable */
static uint32_t __stdcall send_message(uint32_t window, uint32_t message, uint32_t wparam, uint32_t lparam)
{
    uint32_t result, i;

    s_got[0] = 0;
    result = SendMessageA(real_of(window), message, wparam, lparam);
    if (s_active == OURS && U(GetProcAddress(s_ours, (const char *)6374)) - U(s_ours) < s_ours_size) {
        for (i = 0; i < s_got[0]; i++)
            if (s_got[1 + 2 * i] == s_sides[OURS].state.window_object && s_got[2 + 2 * i] == message)
                break;
        if (i == s_got[0])
            differ(WINDOW, "our #6374 did not get message %#lx for its window while it was sent", (unsigned long)message);
    }
    return result;
}

/* --- the stubs of the new imports --- */
static uint8_t *__cdecl stub_mbschr(const uint8_t *text, uint32_t c) { char *f = strchr((const char *)text, (uint8_t)c); note("pnn", place(text), c, f ? f - (const char *)text : -1); return (uint8_t *)f; }
static uint8_t *__cdecl stub_mbsstr(const uint8_t *text, const uint8_t *s) { char *f = strstr((const char *)text, (const char *)s); note("ppn", place(text), place(s), f ? f - (const char *)text : -1); return (uint8_t *)f; }
static uint8_t *__cdecl stub_mbspbrk(const uint8_t *text, const uint8_t *s) { char *f = strpbrk((const char *)text, (const char *)s); note("ppn", place(text), place(s), f ? f - (const char *)text : -1); return (uint8_t *)f; }
static uint32_t __cdecl stub_mbclen(const uint8_t *c) { note("pn", place(c), 1); return 1; }
static int __cdecl stub_ismbcdigit(uint32_t c) { return note("nn", c, c >= '0' && c <= '9'); }
static int __cdecl stub_atoi(const char *text) { return note("pn", place(text), atoi(text)); }
static uint32_t __cdecl stub_wcslen(const uint16_t *text) { uint32_t n = 0; while (text[n]) n++; return note("pn", place(text), n); }
static int (__cdecl *s_vsprintf)(char *, const char *, void *);       /* MSVCRT's own */
static int __cdecl stub_vsprintf(char *to, const char *format, void *args)
{
    uint32_t h = hash(format);          /* before: `to` may be where the format was */
    int n = s_vsprintf(to, format, args);

    note("ppnnn", place(to), place(args), h, hash(to), n);
    return n;
}
static int WINAPI stub_bad_read(const void *p, uint32_t n) { int bad = IsBadReadPtr(p, n); return note("pnn", place(p), n, bad); }
static int WINAPI stub_bad_write(void *p, uint32_t n) { int bad = IsBadWritePtr(p, n); return note("pnn", place(p), n, bad); }

/* 2.4c's imports, answered from s_env */
static uint32_t WINAPI stub_set_filter_unreal(int id, uint32_t procedure, uint32_t module, uint32_t thread)
{
    return note("npnnn", id, procedure, module, thread, 0x5f0000f4u);
}
static uint32_t WINAPI stub_next_unreal(uint32_t hook, int code, uint32_t wparam, uint32_t lparam)
{
    return note("pnnpn", hook, code, wparam, lparam, 0x1234u + code);
}
static uint32_t WINAPI stub_free_library(uint32_t library) { return note("pn", library, 1); }
static uint32_t WINAPI stub_find_close(uint32_t search) { return note("nn", search, 1); }
static uint32_t WINAPI stub_find_first(const char *name, WIN32_FIND_DATAA *found)
{
    strcpy(found->cFileName, "Found.Name");
    note("nn", hash(name), s_env.find_ok);
    return s_env.find_ok ? 0x77 : ~0u;
}
static uint32_t WINAPI stub_volume(const char *root, char *name, uint32_t name_room, DWORD *serial, DWORD *longest, DWORD *flags, char *system, uint32_t system_room)
{
    note("nnnn", hash(root), name_room + system_room, U(name) | U(serial) | U(system), s_env.volume_ok);
    if (s_env.thrower)
        s_env.thrower();
    if (s_env.volume_ok) {
        *longest = 255;
        *flags = s_env.volume_flags;
    }
    return s_env.volume_ok;
}
static uint32_t WINAPI stub_full_path(const char *path, uint32_t room, char *to, char **part)
{
    char *slash;

    note("nnn", hash(path), room, s_env.path_ok);
    if (!s_env.path_ok)
        return 0;
    strcpy(to, s_env.full);
    slash = strrchr(to, '\\');
    *part = slash ? slash + 1 : to;
    return strlen(to);
}
static uint32_t WINAPI stub_global_flags(uint32_t handle) { return note("pn", handle, 0x0300u | s_env.global_locks); }
static uint32_t WINAPI stub_global_free(uint32_t handle) { return note("pn", handle, 0x6f); }
static uint32_t WINAPI stub_delete_atom(uint32_t atom) { return note("nn", atom, 0); }
static uint32_t WINAPI stub_close_handle(uint32_t handle) { return note("pn", handle, 1); }
static uint32_t WINAPI stub_write_profile(const char *section, const char *entry, const char *value, const char *file)
{
    return note("nnnnn", hash(section), hash(entry), hash(value), file ? hash(file) : 0, s_env.profile_ok);
}
static uint32_t WINAPI stub_upper(char *text)
{
    note("nv", hash(text));
    for (char *p = text; *p; p++)
        *p = *p >= 'a' && *p <= 'z' ? *p - 32 : *p;
    return U(text);
}
static uint32_t WINAPI stub_post(uint32_t window, uint32_t message, uint32_t wparam, uint32_t lparam) { return note("hnnnn", window, message, wparam, lparam, 1); }
static uint32_t WINAPI stub_set_cursor(uint32_t cursor)
{
    uint32_t previous = s_sides[s_active].state.cursor;

    s_sides[s_active].state.cursor = cursor;
    return note("pp", cursor, previous);
}
static uint32_t WINAPI stub_active_window(void)
{
    return note("n", s_env.active_window ? 0x00660000u + s_env.active_window : 0);        /* FromHandle keys a number */
}
static int __cdecl stub_wsprintf(char *to, const char *format, uint32_t value)
{
    int length = sprintf(to, format, value);

    note("nnn", hash(format), value, length);
    return length;
}
static uint32_t WINAPI stub_unregister(const char *name, uint32_t instance) { return note("npn", hash(name), instance, 1); }
struct stub { const char *name; void *function; };
static const struct stub s_real_stubs[] = {
    {"CreateWindowExA", stub_create_window}, {"DestroyWindow", stub_destroy_window}, {"IsWindow", stub_is_window}, {"GetParent", stub_get_parent},
    {"SetWindowTextA", stub_set_window_text}, {"GetWindowTextA", stub_get_window_text}, {"GetWindowTextLengthA", stub_get_window_text_length},
    {"GetWindowLongA", stub_get_window_long}, {"SetWindowLongA", stub_set_window_long}, {"CallWindowProcA", stub_call_window_procedure},
    {"DefWindowProcA", stub_default_window_procedure}, {"SetWindowsHookExA", stub_set_hook}, {"UnhookWindowsHookEx", stub_unhook},
    {"CallNextHookEx", stub_next_hook}, {"BeginPaint", stub_begin_paint},
};
static int s_second_throw;          /* this process is mfcdiff_24b.inc's child: terminate is what it is here for */
static void __cdecl __attribute__((noreturn)) stub_terminate(void)
{
    if (s_second_throw)
        TerminateProcess(GetCurrentProcess(), 77);         /* no DLL goes: the stubs are not for that */
    fprintf(stderr, "unexpected import terminate in %s, seed=%lx side=%d\n", s_name, (unsigned long)s_seed, s_active);
    finish(2);
}

/* every import a compared call or the start-up reaches; another one stops the run ("unexpected import") */
static const struct stub s_stubs[] = {
    {"malloc", stub_malloc}, {"free", stub_free}, {"realloc", stub_realloc}, {"__dllonexit", stub_dllonexit},
    {"memmove", stub_memmove}, {"memcpy", stub_memmove}, {"memset", stub_memset}, {"memcmp", stub_memcmp}, {"strlen", stub_strlen},
    {"_mbsrchr", stub_mbsrchr}, {"_mbsinc", stub_mbsinc}, {"_mbschr", stub_mbschr}, {"_mbsstr", stub_mbsstr}, {"_mbspbrk", stub_mbspbrk},
    {"_mbclen", stub_mbclen}, {"_ismbcdigit", stub_ismbcdigit}, {"atoi", stub_atoi}, {"wcslen", stub_wcslen}, {"vsprintf", stub_vsprintf},
    {"IsBadReadPtr", stub_bad_read}, {"IsBadWritePtr", stub_bad_write},
    {"LocalAlloc", stub_local_alloc}, {"LocalFree", stub_local_free}, {"LocalReAlloc", stub_local_realloc}, {"GlobalAlloc", stub_global_alloc}, {"GlobalLock", stub_global_lock},
    {"GlobalUnlock", stub_global_unlock}, {"GlobalHandle", stub_global_handle}, {"GlobalReAlloc", stub_global_realloc},
    {"UnhookWindowsHookEx", stub_unhook_unreal}, {"TlsAlloc", stub_tls_alloc}, {"TlsGetValue", stub_tls_get}, {"TlsSetValue", stub_tls_set},
    {"InitializeCriticalSection", stub_section_init}, {"EnterCriticalSection", stub_section_enter}, {"LeaveCriticalSection", stub_section_leave},
    {"InterlockedIncrement", stub_increment}, {"InterlockedDecrement", stub_decrement}, {"lstrlenA", stub_lstrlen},
    {"lstrcatA", stub_lstrcat}, {"lstrcpyA", stub_lstrcpy}, {"lstrcpynA", stub_lstrcpyn}, {"FindResourceA", stub_find_resource}, {"LoadStringA", stub_load_string}, {"_strdup", stub_strdup}, {"GetSystemDirectoryA", stub_system_directory}, {"GetModuleFileNameA", stub_module_name}, {"LoadLibraryA", stub_load_library}, {"SetErrorMode", stub_error_mode},
    {"GetCurrentThread", stub_thread}, {"GetCurrentThreadId", stub_thread_id},
    {"GetOEMCP", stub_oem_page}, {"GetCPInfo", stub_page_info}, {"GetVersion", stub_version}, {"GetProcessVersion", stub_process_version}, {"RegisterWindowMessageA", stub_register_message},
    {"RegisterClipboardFormatA", stub_register_message}, {"GetSystemMetrics", stub_metrics}, {"GetSysColor", stub_colour}, {"GetSysColorBrush", stub_brush},
    {"LoadCursorA", stub_cursor}, {"GetDC", stub_get_dc}, {"ReleaseDC", stub_release_dc}, {"GetDeviceCaps", stub_caps},
    {"GetCursorPos", stub_cursor_position}, {"GetParent", stub_parent}, {"?terminate@@YAXXZ", stub_terminate},
    {"SetWindowsHookExA", stub_set_filter_unreal}, {"CallNextHookEx", stub_next_unreal}, {"FreeLibrary", stub_free_library},   /* 2.4c's */
    {"FindClose", stub_find_close}, {"FindFirstFileA", stub_find_first}, {"GetVolumeInformationA", stub_volume}, {"GetFullPathNameA", stub_full_path},
    {"GlobalFlags", stub_global_flags}, {"GlobalFree", stub_global_free}, {"GlobalDeleteAtom", stub_delete_atom}, {"CloseHandle", stub_close_handle},
    {"WritePrivateProfileStringA", stub_write_profile}, {"CharUpperA", stub_upper}, {"PostMessageA", stub_post}, {"SetCursor", stub_set_cursor},
    {"GetActiveWindow", stub_active_window}, {"wsprintfA", stub_wsprintf}, {"UnregisterClassA", stub_unregister},
};
/* what our DLL's load check and reach file import: real, and nothing of it is logged */
static const char *const s_ours_own[] = {"GetModuleHandleA", "GetModuleFileNameA", "CreateFileA", "ReadFile", "CloseHandle",
                                         "GetEnvironmentVariableA", "WriteFile", "GetLastError", "SetLastError", "FatalAppExitA"};

/* left as they are: compiler support, which touches only the caller's registers and stack */
static const char *const s_pure[] = {"??1type_info@@UAE@XZ", "_initterm", "_EH_prolog", "__CxxFrameHandler", "_except_handler3"};

static void __cdecl __attribute__((noreturn, used)) unexpected_import(void)
{
    fprintf(stderr, "unexpected import %s in %s, seed=%lx side=%d\n", s_slots[s_slot].name, s_name, (unsigned long)s_seed, s_active);
    finish(2);
}

static void *directory(HMODULE module, int index)
{
    uint8_t *base = (uint8_t *)module;
    IMAGE_NT_HEADERS *headers = (void *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    uint32_t rva = headers->OptionalHeader.DataDirectory[index].VirtualAddress;
    return rva ? base + rva : NULL;
}

static void replace_imports(HMODULE module, int k, int our_dll)      /* our_dll 2: after its load check, the two calls of 2.4c alone */
{
    static uint8_t *code;
    static uint32_t length;
    IMAGE_IMPORT_DESCRIPTOR *import = directory(module, IMAGE_DIRECTORY_ENTRY_IMPORT);
    uint32_t i;
    DWORD old;

    if (!code)
        CHECK((code = VirtualAlloc(NULL, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)) != NULL);
    for (; import && import->Name; import++) {
        const char *dll = (const char *)module + import->Name;
        uint32_t *names = (void *)((uint8_t *)module + import->OriginalFirstThunk), *slots = (void *)((uint8_t *)module + import->FirstThunk);

        if (!lstrcmpiA(dll, "MFC42CD.DLL"))     /* ours calls the CD copy behind it */
            continue;
        for (; *names; names++, slots++) {
            void *function = unexpected_import;
            const char *name = *names >> 31 ? "(by ordinal)" : (const char *)module + *names + 2;

            if (!strcmp(name, "_adjust_fdiv")) {    /* the runtime's one variable that is imported: each side has its own */
                CHECK(VirtualProtect(slots, 4, PAGE_READWRITE, &old));
                *slots = U(&s_sides[k].state.adjust_fdiv);
                continue;
            }
            for (i = 0; i < sizeof s_pure / sizeof *s_pure && strcmp(name, s_pure[i]); i++)
                ;
            if (i < sizeof s_pure / sizeof *s_pure || !strcmp(name, "_CxxThrowException")
                || !strcmp(name, "RaiseException"))      /* imported by a break alone, to raise a record of its own */
                continue;
            for (i = 0; our_dll && i < sizeof s_ours_own / sizeof *s_ours_own && strcmp(name, s_ours_own[i]); i++)
                ;
            if (our_dll == 1 && i < sizeof s_ours_own / sizeof *s_ours_own)
                continue;
            if (our_dll == 2 && strcmp(name, "CloseHandle") && strcmp(name, "GetModuleFileNameA"))
                continue;
            for (i = 0; i < sizeof s_stubs / sizeof *s_stubs; i++)
                if (!strcmp(name, s_stubs[i].name))
                    function = s_stubs[i].function;
            for (i = 0; s_real && i < sizeof s_real_stubs / sizeof *s_real_stubs; i++)
                if (!strcmp(name, s_real_stubs[i].name))
                    function = s_real_stubs[i].function;
            CHECK(s_slot_count < sizeof s_slots / sizeof *s_slots && length + 15 <= 0x10000);
            s_slots[s_slot_count] = (struct slot){dll, name, k};
            code[length] = 0xc7;                /* mov dword [s_slot], number */
            code[length + 1] = 0x05;
            *(uint32_t *)(code + length + 2) = U(&s_slot);
            *(uint32_t *)(code + length + 6) = s_slot_count++;
            code[length + 10] = 0xe9;           /* jmp function */
            *(uint32_t *)(code + length + 11) = U(function) - U(code + length + 15);
            CHECK(VirtualProtect(slots, 4, PAGE_READWRITE, &old));
            *slots = U(code + length);
            length += 15;
        }
    }
}

/* --- loading --- */
struct load_note { ULONG flags; void *full; struct { USHORT length, maximum; WCHAR *text; } *base; void *module; ULONG size; };

static void take_module(int k, HMODULE module)
{
    struct side *side = &s_sides[k];
    IMAGE_NT_HEADERS *headers = (void *)((uint8_t *)module + ((IMAGE_DOS_HEADER *)module)->e_lfanew);
    IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(headers);
    IMAGE_BASE_RELOCATION *page = directory(module, IMAGE_DIRECTORY_ENTRY_BASERELOC);
    uint8_t *end = (uint8_t *)page + headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size;
    uint32_t i;

    side->module = module;
    side->base = U(module);
    side->size = headers->OptionalHeader.SizeOfImage;
    for (i = 0; i < headers->FileHeader.NumberOfSections; i++)
        if (!memcmp(section[i].Name, ".data", 6)) {
            side->data = side->base + section[i].VirtualAddress;
            side->data_size = (section[i].Misc.VirtualSize + 3) & ~3u;
        }
    CHECK(side->data && side->data_size <= MAX_DATA);
    memcpy(side->first, (void *)side->data, side->data_size);
    for (; (uint8_t *)page < end && page->SizeOfBlock > 8; page = (void *)((uint8_t *)page + page->SizeOfBlock))
        for (i = 0; i < (page->SizeOfBlock - 8) / 2; i++) {
            uint16_t entry = ((uint16_t *)(page + 1))[i];
            uint32_t offset = side->base + page->VirtualAddress + (entry & 0xfff) - side->data;
            if (entry >> 12 == IMAGE_REL_BASED_HIGHLOW && offset < side->data_size) {
                CHECK(!(offset & 3));
                side->relocated[offset / 4] = 1;
            }
        }
    replace_imports(module, k, 0);
}

static void CALLBACK loaded(ULONG reason, const struct load_note *what, void *context)
{
    (void)context;
    if (reason != 1)
        return;
    if (!lstrcmpiW(what->base->text, L"MFC42RT.DLL"))
        take_module(RETAIL, what->module);
    else if (!lstrcmpiW(what->base->text, L"MFC42CD.DLL"))
        take_module(OURS, what->module);
    else if (!lstrcmpiW(what->base->text, L"MFC42.DLL"))
        replace_imports(what->module, OURS, 1);
}

static LONG CALLBACK count_rethrows(EXCEPTION_POINTERS *what);

static void load(void)
{
    typedef LONG (WINAPI *register_function)(ULONG, void *, void *, void **);
    register_function register_note = (register_function)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrRegisterDllNotification");
    void *cookie;
    DWORD old;
    int k;

    CHECK(register_note && !register_note(0, (void *)loaded, NULL, &cookie) && AddVectoredExceptionHandler(1, count_rethrows));
    for (k = 0; k < 2; k++) {           /* addresses whose bytes are not text */
        s_sides[k].arena = VirtualAlloc((void *)(k == RETAIL ? 0x0a000000 : 0x0b000000), ARENA_SIZE + PAGE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        CHECK(s_sides[k].arena && VirtualProtect(s_sides[k].arena + ARENA_SIZE, PAGE, PAGE_NOACCESS, &old));
        s_sides[k].state.tls_count = 1;
    }
    s_active = OURS;
    s_ours = LoadLibraryA("MFC42.DLL");
    s_active = RETAIL;
    CHECK(LoadLibraryA("MFC42RT.DLL") && s_ours && s_sides[OURS].module && s_sides[RETAIL].module);
    replace_imports(s_ours, OURS, 2);
    s_ours_size = ((IMAGE_NT_HEADERS *)((uint8_t *)s_ours + ((IMAGE_DOS_HEADER *)s_ours)->e_lfanew))->OptionalHeader.SizeOfImage;
    CHECK(s_sides[OURS].base == 0x5f400000);    /* so that "CTL_" reads as an address in it; `setarch -R` keeps the place free */
    CHECK(s_sides[RETAIL].base != s_sides[OURS].base && s_sides[RETAIL].data_size == s_sides[OURS].data_size);
    for (k = 0; k < 2; k++) {
        s_sides[k].startup_blocks = s_sides[k].state.block_count;
        CHECK(s_sides[k].startup_blocks);
    }
}

/* --- snapshots and the comparison --- */
static void take(struct snapshot *shot, int k)
{
    const struct side *side = &s_sides[k];

    shot->state = side->state;
    memcpy(shot->data, (void *)side->data, side->data_size);
    memcpy(shot->arena, side->arena, side->state.used);
    memcpy(shot->kinds, side->kinds, side->state.used / 4);
}

static void put_back(const struct snapshot *shot, int k)
{
    struct side *side = &s_sides[k];

    side->state = shot->state;
    memcpy((void *)side->data, shot->data, side->data_size);
    memcpy(side->arena, shot->arena, shot->state.used);
    memcpy(side->kinds, shot->kinds, shot->state.used / 4);
}

static int unchanged(const struct snapshot *shot, int k)
{
    const struct side *side = &s_sides[k];

    return !memcmp(&shot->state, &side->state, sizeof shot->state) && !memcmp(shot->data, (void *)side->data, side->data_size)
           && !memcmp(shot->arena, side->arena, shot->state.used);
}

/* The writable data of our own DLL, but for the reach counters: nothing in it may change, by a call of either side. MFC's state is the
 * CD copy's (docs/modules/mfc42.md). */
static struct { uint32_t address, size; } s_own[8];
static uint32_t s_own_count;
static uint8_t s_own_start[0x10000];

static void own_range(uint32_t from, uint32_t to)
{
    if (from >= to)
        return;
    CHECK(s_own_count < sizeof s_own / sizeof *s_own);
    s_own[s_own_count].address = from;
    s_own[s_own_count++].size = to - from;
}

static void take_own(void)
{
    IMAGE_NT_HEADERS *headers = (void *)((uint8_t *)s_ours + ((IMAGE_DOS_HEADER *)s_ours)->e_lfanew);
    IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(headers);
    uint32_t i, used = 0, calls = U(GetProcAddress(s_ours, (const char *)FS98MFC_EXPORT_CALLS)), calls_end = calls + FS98MFC_ORDINALS * 4;

    for (i = 0; i < headers->FileHeader.NumberOfSections; i++) {
        uint32_t from = U(s_ours) + section[i].VirtualAddress, to = from + section[i].Misc.VirtualSize;
        if (!(section[i].Characteristics & IMAGE_SCN_MEM_WRITE))
            continue;
        if (calls >= from && calls < to) {
            own_range(from, calls);
            own_range(calls_end, to);
        } else
            own_range(from, to);
    }
    for (i = 0; i < s_own_count; used += s_own[i++].size) {
        CHECK(s_own[i].size <= sizeof s_own_start - used);
        memcpy(s_own_start + used, (void *)s_own[i].address, s_own[i].size);
    }
}

static void compare_own(int k)
{
    uint32_t i, j, used = 0;

    for (i = 0; i < s_own_count; used += s_own[i++].size) {
        uint8_t *now = (uint8_t *)s_own[i].address;
        if (!memcmp(now, s_own_start + used, s_own[i].size))
            continue;
        for (j = 0; now[j] == s_own_start[used + j]; j++)
            ;
        differ(k == OURS ? STATE : ISOLATION, "our DLL's own data at +%#lx, changed by a call of %s", (unsigned long)(U(now + j) - U(s_ours)), k == OURS ? "ours" : "retail");
        memcpy(now, s_own_start + used, s_own[i].size);
    }
}

/* handles that start-up keeps in .data (image offsets): two brushes and two cursors, `5f40b03f` and `5f40af65` */
static const uint32_t s_data_handles[] = {0xcd9f0, 0xcd9f4, 0xcda0c, 0xcda10};

/* .data: every dword that changed on either side since `shots` were compared (all of them without shots) */
static void compare_data(const struct snapshot *shots)
{
    const struct side *r = &s_sides[RETAIL], *o = &s_sides[OURS];
    uint32_t i, j;

    for (i = 0; i < r->data_size; i += 4) {
        uint32_t retail = *(uint32_t *)(r->data + i), ours = *(uint32_t *)(o->data + i);
        enum kind kind = BY_MEANING;

        if (shots && retail == *(uint32_t *)(shots[RETAIL].data + i) && ours == *(uint32_t *)(shots[OURS].data + i))
            continue;
        CHECK(r->relocated[i / 4] == o->relocated[i / 4]);
        for (j = 0; j < sizeof s_data_handles / sizeof *s_data_handles; j++)
            if (s_data_handles[j] == r->data - r->base + i)
                kind = AS_HANDLE;
        /* a relocated dword is an address, changed or not; another that no one has touched is bytes */
        if (kind == BY_MEANING && !r->relocated[i / 4] && retail == *(uint32_t *)(r->first + i) && ours == *(uint32_t *)(o->first + i))
            kind = AS_BYTES;
        digest(i);
        if (!same_value(retail, ours, kind))
            differ(STATE, ".data at image+%#lx: %s != %s", (unsigned long)(r->data - r->base + i), text_of(RETAIL, retail, kind), text_of(OURS, ours, kind));
    }
}

static void compare_arena(const struct snapshot *shots)
{
    const struct side *r = &s_sides[RETAIL], *o = &s_sides[OURS];
    uint32_t i, number, used = r->state.used < o->state.used ? r->state.used : o->state.used;

    digest(r->state.block_count);
    if (r->state.block_count != o->state.block_count)
        differ(HEAP, "%lu allocations != %lu", (unsigned long)r->state.block_count, (unsigned long)o->state.block_count);
    for (i = 0; i < r->state.block_count && i < o->state.block_count; i++) {
        const struct block *a = &r->state.blocks[i], *b = &o->state.blocks[i];
        digest(a->size);
        digest(a->live);
        if (a->size != b->size || a->live != b->live)
            differ(HEAP, "block %lu: %#lx bytes %s != %#lx bytes %s", (unsigned long)i, (unsigned long)a->size, a->live ? "live" : "freed", (unsigned long)b->size,
                   b->live ? "live" : "freed");
    }
    for (i = 0, number = 0; i < used; i += 4) {
        uint32_t retail = *(uint32_t *)(r->arena + i), ours = *(uint32_t *)(o->arena + i);

        if (shots && i < shots[RETAIL].state.used && i < shots[OURS].state.used && retail == *(uint32_t *)(shots[RETAIL].arena + i)
            && ours == *(uint32_t *)(shots[OURS].arena + i) && r->kinds[i / 4] == shots[RETAIL].kinds[i / 4] && o->kinds[i / 4] == shots[OURS].kinds[i / 4])
            continue;
        while (number + 1 < r->state.block_count && r->state.blocks[number + 1].offset <= i)
            number++;
        digest(i);
        if (r->kinds[i / 4] != o->kinds[i / 4] || !same_value(retail, ours, r->kinds[i / 4]))
            differ(number < r->startup_blocks ? STATE : (enum area)r->state.blocks[number].area, "block %lu+%#lx: %s != %s%s", (unsigned long)number,
                   (unsigned long)(i - r->state.blocks[number].offset), text_of(RETAIL, retail, r->kinds[i / 4]), text_of(OURS, ours, o->kinds[i / 4]),
                   r->kinds[i / 4] == o->kinds[i / 4] ? "" : " (declared alike on one side only)");
    }
}

static enum kind kind_of(char letter)
{
    return letter == 'n' ? AS_BYTES : letter == 'h' ? AS_HANDLE : BY_MEANING;
}

static void compare_calls(void)
{
    const struct side *r = &s_sides[RETAIL], *o = &s_sides[OURS];
    uint32_t i, j;

    digest(r->call_count);
    if (r->call_count != o->call_count)
        differ(CALLS, "%lu calls != %lu", (unsigned long)r->call_count, (unsigned long)o->call_count);
    for (i = 0; i < r->call_count && i < o->call_count; i++) {
        const struct call_entry *a = &r->calls[i], *b = &o->calls[i];
        digest(U(a->name));
        if (strcmp(a->name, b->name) || strcmp(a->kinds, b->kinds)) {
            differ(CALLS, "call %lu: %s != %s", (unsigned long)i, a->name, b->name);
            return;
        }
        for (j = 0; a->kinds[j] && a->kinds[j] != 'v'; j++)
            if (!same_value(a->values[j], b->values[j], kind_of(a->kinds[j])))
                differ(CALLS, "call %lu, %s, value %lu: %s != %s", (unsigned long)i, a->name, (unsigned long)j, text_of(RETAIL, a->values[j], kind_of(a->kinds[j])),
                       text_of(OURS, b->values[j], kind_of(a->kinds[j])));
    }
}

static void compare_state(void)
{
    const struct state *r = &s_sides[RETAIL].state, *o = &s_sides[OURS].state;
    uint32_t i;

    digest(r->tls_count);
    digest(r->last_error);
    digest(r->error_mode);
    digest(r->atom_count);
    digest(r->handle_count);
    digest(r->adjust_fdiv);
    if (r->adjust_fdiv != o->adjust_fdiv)
        differ(STATE, "the runtime's _adjust_fdiv: %lu != %lu", (unsigned long)r->adjust_fdiv, (unsigned long)o->adjust_fdiv);
    if (r->tls_count != o->tls_count || r->last_error != o->last_error || r->error_mode != o->error_mode || r->atom_count != o->atom_count
        || r->handle_count != o->handle_count)
        differ(STATE, "thread slots, last error, error mode, messages or handles: %lu %lu %lu %lu %lu != %lu %lu %lu %lu %lu", (unsigned long)r->tls_count,
               (unsigned long)r->last_error, (unsigned long)r->error_mode, (unsigned long)r->atom_count, (unsigned long)r->handle_count, (unsigned long)o->tls_count,
               (unsigned long)o->last_error, (unsigned long)o->error_mode, (unsigned long)o->atom_count, (unsigned long)o->handle_count);
    if (s_real && (!same_value(r->filter_hook, o->filter_hook, AS_HANDLE) || !same_value(r->filter_procedure, o->filter_procedure, BY_MEANING)))
        differ(STATE, "the message filter");
    if (s_real && (!same_value(r->hook, o->hook, AS_HANDLE) || !same_value(r->hook_procedure, o->hook_procedure, BY_MEANING)
                   || !same_value(r->procedure, o->procedure, BY_MEANING)))
        differ(STATE, "the hook or the window procedure");
    for (i = 0; i < 128; i++)
        if (!same_value((&r->tls[0][0])[i], (&o->tls[0][0])[i], BY_MEANING))
            differ(STATE, "thread %lu slot %lu: %s != %s", (unsigned long)i / 64, (unsigned long)i % 64, text_of(RETAIL, (&r->tls[0][0])[i], BY_MEANING),
                   text_of(OURS, (&o->tls[0][0])[i], BY_MEANING));
}

/* --- one call, its registers and its faults --- */
#define EBX_IN 0x1b1b1b1bu
#define ESI_IN 0x51515151u
#define EDI_IN 0xd1d1d1d1u
#define EBP_IN 0xb9b9b9b9u
void mfc_call(struct call *call) __asm__("_mfc_call");
struct call *s_call __asm__("_s_call");
struct call *s_call;

/* A runtime puts the caught record back before a handler outside its catch block sees a bare rethrow, so it is seen as raised here */
static LONG CALLBACK count_rethrows(EXCEPTION_POINTERS *what)
{
    const EXCEPTION_RECORD *record = what->ExceptionRecord;

    if (s_call && record->ExceptionCode == CPP_THROW && record->NumberParameters >= 3 && !record->ExceptionInformation[1]
        && !record->ExceptionInformation[2]) {
        s_call->bare++;
        s_call->rethrown[0] = record->NumberParameters;
        memcpy(s_call->rethrown + 1, record->ExceptionInformation, 3 * sizeof *s_call->rethrown);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

/* the frame that catches is at saved_esp; an address no handler below it took is an outcome */
static EXCEPTION_DISPOSITION __cdecl __attribute__((used)) call_fault(EXCEPTION_RECORD *record, void *frame, CONTEXT *context, void *dispatcher) __asm__("_call_fault");
static EXCEPTION_DISPOSITION __cdecl call_fault(EXCEPTION_RECORD *record, void *frame, CONTEXT *context, void *dispatcher)
{
    (void)context;
    (void)dispatcher;
    if (record->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND))
        return ExceptionContinueSearch;
    s_call->fault = record->ExceptionCode;
    if (record->NumberParameters >= 2 && record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
        s_call->access = record->ExceptionInformation[0];
        s_call->address = record->ExceptionInformation[1];
    }
    if (record->ExceptionCode == CPP_THROW && record->NumberParameters >= 3) {
        void *object = NULL;

        /* the three raw parameters first: a bare rethrow has neither object nor ThrowInfo to read */
        s_call->magic = *record->ExceptionInformation;
        s_call->raw_object = record->ExceptionInformation[1];
        s_call->info = record->ExceptionInformation[2];
        if (s_call->info) {
            s_call->thrown = *(uint32_t *)s_call->raw_object;
            s_call->accepted = world_exception_pointer(record, &object);
            s_call->world_object = U(object);
        }
    }
    RtlUnwind(frame, NULL, record, NULL);
    __asm__ volatile("jmp _mfc_call_return");
    __builtin_unreachable();
}

__asm__(".globl _mfc_call\n_mfc_call:\n"
        "\tpushl %ebp\n\tpushl %ebx\n\tpushl %esi\n\tpushl %edi\n\tmovl 20(%esp),%eax\n\tmovl %eax,_s_call\n"
        "\tpushl $_call_fault\n\tpushl %fs:0\n\tmovl %esp,%fs:0\n\tmovl %esp,0x88(%eax)\n"
        "\tmovl 8(%eax),%ecx\n1:\ttestl %ecx,%ecx\n\tje 2f\n\tpushl 8(%eax,%ecx,4)\n\tdecl %ecx\n\tjmp 1b\n"
        "2:\tmovl 4(%eax),%ecx\n\tmovl $0x1b1b1b1b,%ebx\n\tmovl $0x51515151,%esi\n\tmovl $0xd1d1d1d1,%edi\n\tmovl $0xb9b9b9b9,%ebp\n\tcld\n"
        "\tcall *(%eax)\n"
        /* esp may be wrong here, so nothing is pushed or popped until it is back */
        "\tmovl %ecx,s_scratch\n\tmovl _s_call,%ecx\n\tmovl %eax,0x6c(%ecx)\n\tmovl %esp,0x70(%ecx)\n\tmovl %ebx,0x74(%ecx)\n\tmovl %esi,0x78(%ecx)\n"
        "\tmovl %edi,0x7c(%ecx)\n\tmovl %ebp,0x80(%ecx)\n\tmovl 0x88(%ecx),%esp\n\tpushfl\n\tpopl 0x84(%ecx)\n"
        "_mfc_call_return:\n\tcld\n\tmovl _s_call,%ecx\n\tmovl 0x88(%ecx),%esp\n\tpopl %fs:0\n\taddl $4,%esp\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret\n"
        ".lcomm s_scratch,4\n");
_Static_assert(offsetof(struct call, eax) == 0x6c && offsetof(struct call, flags) == 0x84 && offsetof(struct call, saved_esp) == 0x88, "mfc_call");

/* --- the operations ---
 * A row of s_ops is one kind of call. set_up() builds the fixture and the call for the side it is given; it runs once per side from
 * the same random numbers. Everything else is generic: what is a CString in the fixture is named in `strings`, its data is
 * declared as numbers and text, and afterwards the harness frees the strings and the fixture, so that a leak shows. */
enum { SELF = 1, FIRST = 2, SECOND = 4 };       /* the object, the first argument, the second */
struct op {
    const char *name;
    uint32_t ordinal, popped;           /* popped: argument bytes the callee removes */
    char result;                        /* a letter of note() */
    uint8_t faults, strings;            /* faults: the call must end in one */
    void (*set_up)(int k, struct call *call);
    uint32_t steps, stays[4];           /* calls in a row on the same state, and the allocations each leaves by design */
    const struct op *sub;               /* real: the steps are different calls, one row each, and stays[0] is the row's */
    void *shim;                         /* called instead of the export; `ordinal` is the one it has to reach */
    uint32_t internal;                  /* or an internal function, by its ordinal or, without one, its offset */
    void (*seen)(const struct call *call);      /* what retail must have done; such a row's blocks stay, live or not */
    uint8_t pointers;                   /* the blocks the call makes hold addresses */
    uint8_t raw_throw;                  /* a throw is compared as raised: it need not pass World's check */
};

static uint32_t s_held[2][2], s_held_count[2];          /* the string data the fixture made */

static uint32_t object(int k, uint32_t size)
{
    uint32_t p = allocate(k, size, OBJECT);

    memset((void *)p, 0x80 | rnd(128), size);           /* no address of either side */
    return p;
}

static uint32_t some_length(void)
{
    static const uint16_t lengths[] = {0, 1, 2, 3, 4, 7, 8, 40, 200, 1000};
    return rnd(2) ? rnd(24) : lengths[rnd(sizeof lengths / sizeof *lengths)];
}

static void fill_text(uint32_t p, uint32_t length)
{
    uint32_t i;

    for (i = 0; i < length; i++)
        ((uint8_t *)p)[i] = 1 + rnd(255);
    ((uint8_t *)p)[length] = 0;
}

static uint32_t text(int k)                             /* or none */
{
    uint32_t length = some_length(), p;

    if (!rnd(8))
        return 0;
    p = allocate(k, length + 1, OBJECT);
    declare(k, p, length + 1, AS_BYTES);
    fill_text(p, length);
    return p;
}

/* a CString: the shared empty one, or one with its own data: owned once, shared or locked, with or without room to spare */
static uint32_t string(int k)
{
    static const int32_t references[] = {1, 1, 2, 3, -1};
    uint32_t p = object(k, sizeof(struct fs98mfc_string)), mode = rnd(6), length, room, data;

    if (mode == 5) {
        *(uint32_t *)p = *(uint32_t *)(s_sides[k].base + FS98MFC_CD_EMPTY_STRING);
        return p;
    }
    length = 1 + some_length();
    room = length + (rnd(2) ? rnd(64) : 0);
    data = allocate(k, sizeof(struct fs98mfc_string_data) + room + 1, HEAP);
    declare(k, data, sizeof(struct fs98mfc_string_data) + room + 1, AS_BYTES);
    *(struct fs98mfc_string_data *)data = (struct fs98mfc_string_data){references[mode], length, room};
    *(uint32_t *)p = data + sizeof(struct fs98mfc_string_data);
    fill_text(*(uint32_t *)p, length);
    CHECK(s_held_count[k] < 2);
    s_held[k][s_held_count[k]++] = data;
    return p;
}

/* the live allocation that holds a CString's data, or 0: the shared empty string has none */
static uint32_t string_data(int k, uint32_t string)
{
    uint32_t data = *(uint32_t *)string - sizeof(struct fs98mfc_string_data);
    struct block *block = find_block(k, data);

    return block && block->live ? data : 0;
}

static uint32_t string_of(const struct call *call, uint32_t which)
{
    return which == SELF ? call->self : which == FIRST ? call->arguments[0] : call->arguments[1];
}

static void string_new(int k, struct call *call)
{
    call->self = object(k, sizeof(struct fs98mfc_string));
}

static void string_from_text(int k, struct call *call)
{
    string_new(k, call);
    call->arguments[0] = text(k);
}

static void string_only(int k, struct call *call)
{
    call->self = string(k);
}

static void string_and_text(int k, struct call *call)
{
    call->self = string(k);
    call->arguments[0] = text(k);
}

static void string_plus_text(int k, struct call *call)  /* the hidden result comes first on the stack */
{
    call->arguments[0] = object(k, sizeof(struct fs98mfc_string));
    call->arguments[1] = string(k);
    call->arguments[2] = text(k);
}

static void string_no_access(int k, struct call *call)
{
    call->self = (uint32_t)s_sides[k].arena + ARENA_SIZE + rnd(PAGE / 4) * 4;
}

static const struct { uint32_t vtable, record; } s_classes[] = {        /* image offsets: docs/modules/mfc42-layout-witnesses.md */
    {0x98d7c, 0x98d40}, {0x9c49c, 0x9c470}, {0x9af4c, 0x9adb8}, {0x9ae7c, 0x9ada0}, {0x9b1e4, 0x9ae00}, {0x9b01c, 0x9add0},     /* CWnd and children */
    {0xa83bc, 0x9c2e8}, {0x9fac4, 0x9fa98}, {0x9826c, 0x98248}, {0x982cc, 0x98528}, {0x980a4, 0x98020}, {0x9d88c, 0x9d6f0},
};
#define CLASSES (sizeof s_classes / sizeof *s_classes)
#define WND_CLASSES 6

static void wnd_new(int k, struct call *call)
{
    call->self = object(k, sizeof(struct fs98mfc_wnd));
}

/* a CWnd without a window. Its +0x3c may lead to an object, whose +0x28 may lead back and is then cleared (`5f41a4b0`) */
static void wnd_only(int k, struct call *call)
{
    uint32_t other = object(k, 0x40), linked = rnd(3);
    uint32_t *wnd = (uint32_t *)(call->self = object(k, sizeof(struct fs98mfc_wnd)));

    wnd[0] = s_sides[k].base + s_classes[rnd(WND_CLASSES)].vtable;
    wnd[0x10 / 4] = 0;
    ((struct fs98mfc_wnd *)wnd)->window = 0;
    wnd[0x38 / 4] = 0;
    wnd[0x3c / 4] = linked ? other : 0;
    ((uint32_t *)other)[0x28 / 4] = linked == 2 ? call->self : 0;
}

static void nothing(int k, struct call *call)
{
    (void)k;
    (void)call;
}

static void object_and_class(int k, struct call *call)
{
    uint32_t record = rnd(CLASSES + 2);

    call->self = object(k, sizeof(struct fs98mfc_object));
    *(uint32_t *)call->self = s_sides[k].base + s_classes[rnd(CLASSES)].vtable;
    call->arguments[0] = record < CLASSES ? s_sides[k].base + s_classes[record].record : record == CLASSES ? s_sides[k].base + 0x98000 : 0;    /* CObject; none */
}

static void window(int k, struct call *call)            /* one, the same again, another, none */
{
    uint32_t first = rnd(WINDOWS), second = (first + 1 + rnd(WINDOWS - 1)) % WINDOWS;

    call->arguments[0] = s_step == 3 ? 0 : window_handle(k, s_step == 2 ? second : first);
}

static uint32_t internal_function(uint32_t ordinal, int k);
#include "mfcdiff_23a.inc"
#include "mfcdiff_23b.inc"
#include "mfcdiff_24a.inc"
#include "mfcdiff_24b.inc"
#include "mfcdiff_24c.inc"

static const struct op s_ops[] = {
    {"#540 CString()", 540, 0, 'p', 0, SELF, string_new, 1, {0}, NULL, NULL},
    {"#540 CString() no access", 540, 0, 'v', 1, 0, string_no_access, 1, {0}, NULL, NULL},
    {"#537 CString(text)", 537, 4, 'p', 0, SELF, string_from_text, 1, {0}, NULL, NULL},
    {"#860 CString = text", 860, 4, 'p', 0, SELF, string_and_text, 1, {0}, NULL, NULL},
    {"#941 CString += text", 941, 4, 'p', 0, SELF, string_and_text, 1, {0}, NULL, NULL},
    {"#800 ~CString", 800, 0, 'v', 0, 0, string_only, 1, {0}, NULL, NULL},
    {"#924 CString + text", 924, 12, 'p', 0, FIRST | SECOND, string_plus_text, 1, {0}, NULL, NULL},
    {"#567 CWnd()", 567, 0, 'p', 0, 0, wnd_new, 1, {0}, NULL, NULL},
    {"#818 ~CWnd", 818, 0, 'v', 0, 0, wnd_only, 1, {0}, NULL, NULL},
    {"#1168 AfxGetModuleState", 1168, 0, 'p', 0, 0, nothing, 1, {0}, NULL, NULL},
    {"#4083 IsKindOf", 4083, 4, 'n', 0, 0, object_and_class, 1, {0}, NULL, NULL},
    {"#2864 CWnd::FromHandle", 2864, 4, 'p', 0, 0, window, 4, {5, 5, 6, 6}, NULL, NULL},
    ROWS_23A,
    ROWS_23B,
    ROWS_24A,
    ROWS_24B,
    ROWS_24C
};
#define BASE_OPS 12u
#define OPS (sizeof s_ops / sizeof *s_ops)
/* --- real: one window's life, and a constructor that fails --- */
static uint32_t cwnd(int k)                             /* lives through the scenario, so clean_up() leaves it */
{
    return allocate(k, sizeof(struct fs98mfc_wnd), STATE);
}

/* a window title: never empty, and by its first letter and its range of lengths never the one before it */
static uint32_t new_title(int k, char mark, uint32_t shortest)
{
    uint32_t length = shortest + rnd(20), p = allocate(k, length + 1, OBJECT);

    declare(k, p, length + 1, AS_BYTES);
    fill_text(p, length);
    *(char *)p = mark;
    memcpy(s_title[k], (void *)p, length + 1);
    return p;
}

static void window_create(int k, struct call *call)
{
    uint32_t self = cwnd(k), rect = object(k, 16), i;
    uint32_t values[4];

    s_active = k;
    ((void (__attribute__((thiscall)) *)(uint32_t))(void *)GetProcAddress(k == OURS ? s_ours : s_sides[RETAIL].module, (const char *)567))(self);
    *(uint32_t *)self = s_sides[k].vtable;
    declare(k, self + offsetof(struct fs98mfc_wnd, window), 4, AS_HANDLE);
    s_sides[k].state.window_object = self;
    values[0] = rnd(40);
    values[1] = rnd(40);
    values[2] = values[0] + 1 + rnd(200);
    values[3] = values[1] + 1 + rnd(100);
    for (i = 0; i < 4; i++)
        ((uint32_t *)rect)[i] = values[i];
    declare(k, rect, 16, AS_BYTES);
    call->self = self;
    call->arguments[0] = U(s_window_classes[k]);
    call->arguments[1] = new_title(k, 'c', 1);
    call->arguments[2] = WS_CHILD | (rnd(2) ? WS_VISIBLE : 0) | (rnd(2) ? WS_BORDER : 0) | (rnd(2) ? WS_DISABLED : 0) | (rnd(2) ? WS_TABSTOP : 0);
    call->arguments[3] = rect;
    call->arguments[4] = s_sides[k].state.parent_object;
    call->arguments[5] = 1 + rnd(0xfffe);
    call->arguments[6] = 0;
}

/* the window handle that MFC's permanent map keeps as a key: in the block `after` blocks past the CWnd, at +8 */
static void declare_window_key(int k)
{
    const struct state *state = &s_sides[k].state;
    struct meaning m = meaning(k, state->window_object, BY_MEANING);

    CHECK(m.what == BLOCK);
    if (m.number + 7 < state->block_count)
        declare(k, (uint32_t)s_sides[k].arena + state->blocks[m.number + 7].offset + 8, 4, AS_HANDLE);
}

static void window_set_text(int k, struct call *call)
{
    call->self = s_sides[k].state.window_object;
    call->arguments[0] = new_title(k, 's', 30);
}

static void window_get_text(int k, struct call *call)
{
    call->self = s_sides[k].state.window_object;
    call->arguments[0] = object(k, sizeof(struct fs98mfc_string));
    *(uint32_t *)call->arguments[0] = *(uint32_t *)(s_sides[k].base + FS98MFC_CD_EMPTY_STRING);
}

static uint32_t window_of(int k)
{
    return ((struct fs98mfc_wnd *)s_sides[k].state.window_object)->window;
}

static void message_text(int k, struct call *call)
{
    call->arguments[0] = window_of(k);
    call->arguments[1] = WM_SETTEXT;
    call->arguments[2] = 0;
    call->arguments[3] = new_title(k, 'm', 60);
}

static void message_probe(int k, struct call *call)
{
    call->arguments[0] = window_of(k);
    call->arguments[1] = WM_PROBE;
    call->arguments[2] = rnd(1000);
    call->arguments[3] = rnd(1000);
}

static void window_destroy(int k, struct call *call)
{
    call->self = s_sides[k].state.window_object;
}

static void paint_no_window(int k, struct call *call)   /* #470 on a CWnd without a window: BeginPaint fails */
{
    call->self = object(k, sizeof(struct fs98mfc_paint_dc));
    call->arguments[0] = object(k, sizeof(struct fs98mfc_wnd));
    ((struct fs98mfc_wnd *)call->arguments[0])->window = 0;
}

/* the allocations each step leaves, measured on retail: the CWnd and what MFC keeps for its maps and thread */
static const struct op s_window_steps[] = {
    {"#2124 CWnd::Create", 2124, 28, 'n', 0, 0, window_create, 1, {5}, NULL, NULL},
    {"#6199 SetWindowText", 6199, 4, 'v', 0, 0, window_set_text, 1, {5}, NULL, NULL},
    {"#3874 GetWindowText", 3874, 4, 'v', 0, FIRST, window_get_text, 1, {5}, NULL, NULL},
    {"#6374 WM_SETTEXT", 6374, 16, 'n', 0, 0, message_text, 1, {5}, NULL, send_message},
    {"#6374 WM_USER+7", 6374, 16, 'n', 0, 0, message_probe, 1, {5}, NULL, send_message},
    {"#2446 DestroyWindow", 2446, 0, 'n', 0, 0, window_destroy, 1, {3}, NULL, NULL},
};
#define BASE_REAL_OPS 2u
static const struct op s_real_ops[] = {
    {"window: create to destroy", 0, 0, 'v', 0, 0, NULL, 6, {0}, s_window_steps, NULL},
    {"#470 CPaintDC() failing", 470, 4, 'p', 1, 0, paint_no_window, 1, {0}, NULL, NULL},
    ROWS_24C_REAL
};
static const uint8_t s_real_expected[] = {6, 1, EXPECTED_24C_REAL};
_Static_assert(sizeof s_real_ops / sizeof *s_real_ops == sizeof s_real_expected, "an operation without its expected count");

/* comparisons for each seed and order, written down apart from the rows above, whose `steps` drives the loop */
static const uint8_t s_expected[] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 4, EXPECTED_23A, EXPECTED_23B, EXPECTED_24A, EXPECTED_24B, EXPECTED_24C};
_Static_assert(OPS == sizeof s_expected, "an operation without its expected count");

/* handles that a call puts into its own allocations: the step that makes the allocation, its number since start-up, the offset */
static const struct { uint32_t ordinal, step, block, offset; } s_handle_fields[] = {
    {2864, 0, 3, offsetof(struct fs98mfc_wnd, window)}, {2864, 0, 5, 0x8},      /* the CWnd, and the key of its entry in the map */
    {2864, 2, 6, offsetof(struct fs98mfc_wnd, window)}, {2864, 2, 5, 0x14},
};

/* --- one call on both sides --- */
static uint8_t s_missed[FS98MFC_ORDINALS];     /* a call of ours that did not count itself */
/* the side's hook is installed only while the side runs */
static void enter_windows(int k)
{
    struct side *side = &s_sides[k];

    if (side->state.hook && !side->real_hook)
        CHECK((side->real_hook = SetWindowsHookExA(WH_CBT, hook_thunk, NULL, GetCurrentThreadId())) != NULL);
    if (side->state.filter_hook && !side->real_filter)
        CHECK((side->real_filter = SetWindowsHookExA(WH_MSGFILTER, filter_thunk, NULL, GetCurrentThreadId())) != NULL);
    s_logging = 1;
}

/* what can be seen of the side's windows, without sending a message: nothing of MFC's runs for it */
static void observe(int k, struct seen *seen)
{
    const struct state *state = &s_sides[k].state;
    HWND parent = NULL;
    uint32_t i;

#define SEE(v) do { CHECK(seen->count < MAX_SEEN); seen->values[seen->count++] = (v); } while (0)
    seen->count = 0;
    for (i = 0; i < state->handle_count; i++)
        if (state->handles[i] == state->parent_handle)
            parent = (HWND)state->real[i];
    CHECK(parent && IsWindow(parent));
    for (i = 0; i < state->handle_count; i++) {
        HWND window = (HWND)state->real[i];
        WCHAR text[256];
        char class_name[32];
        RECT rect, outer;
        uint32_t procedure, j, h = 2166136261u;
        int length;

        if (!window || !IsWindow(window))
            continue;
        SEE(i);
        length = InternalGetWindowText(window, text, 256);
        for (j = 0; j < (uint32_t)length; j++)
            h = (h ^ text[j]) * 16777619u;
        SEE(length);
        SEE(h);
        SEE(GetWindowLongA(window, GWL_STYLE));
        SEE(GetWindowLongA(window, GWL_EXSTYLE));
        SEE(GetWindowLongA(window, GWL_ID));
        CHECK(GetClassNameA(window, class_name, sizeof class_name));
        SEE(!strcmp(class_name, s_window_classes[k]));
        procedure = GetWindowLongA(window, GWL_WNDPROC);
        SEE(procedure == U(procedure_thunk) ? 1 : procedure == U(class_procedure) ? 2 : 3);
        CHECK(GetWindowRect(window, &rect) && GetWindowRect(parent, &outer));
        SEE(rect.left - outer.left);
        SEE(rect.top - outer.top);
        SEE(rect.right - rect.left);
        SEE(rect.bottom - rect.top);
        SEE(GetParent(window) == parent ? 1 : GetParent(window) ? 2 : 0);
    }
#undef SEE
}

/* a posted message: where it goes, translated, and both parameters as what the message makes of them */
static void note_posted(int k, const MSG *message)
{
    uint32_t id = message->message, to = 0, wparam = message->wParam, lparam = message->lParam;
    char kinds[] = "hnnnv";

    if (message->hwnd && handle_index(!k, message->hwnd) < MAX_HANDLES) {
        differ(ISOLATION, "%s posted message %#lx to the other side's window", k == OURS ? "ours" : "retail", (unsigned long)id);
        to = s_sides[!k].state.handles[handle_index(!k, message->hwnd)];
    } else if (message->hwnd && handle_index(k, message->hwnd) < MAX_HANDLES)
        to = virtual_of(message->hwnd);
    else if (message->hwnd)
        differ(ISOLATION, "%s posted message %#lx to a window of neither side", k == OURS ? "ours" : "retail", (unsigned long)id);
    if (id == WM_ACTIVATE || id == WM_COMMAND || (id == WM_PARENTNOTIFY && (LOWORD(wparam) == WM_CREATE || LOWORD(wparam) == WM_DESTROY))) {
        kinds[3] = 'h';
        lparam = lparam ? virtual_of((HWND)lparam) : 0;
    } else if (id == WM_SETFOCUS || id == WM_KILLFOCUS) {
        kinds[2] = 'h';
        wparam = wparam ? virtual_of((HWND)wparam) : 0;
    }
    note_message("posted", kinds, to, id, wparam, lparam);
}

/* after the call: what was posted, what can be seen, and the handles of windows that are gone */
static void leave_windows(int k)
{
    struct side *side = &s_sides[k];
    MSG message;
    uint32_t i;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE))
        note_posted(k, &message);
    s_logging = 0;
    observe(k, &side->seen);
    for (i = 0; i < side->state.handle_count; i++)
        if (side->state.real[i] && !IsWindow((HWND)side->state.real[i]))
            side->state.real[i] = 0;
    if (side->real_hook)
        CHECK(UnhookWindowsHookEx(side->real_hook));
    side->real_hook = NULL;
    if (side->real_filter)
        CHECK(UnhookWindowsHookEx(side->real_filter));
    side->real_filter = NULL;
}

static void compare_seen(void)
{
    const struct seen *r = &s_sides[RETAIL].seen, *o = &s_sides[OURS].seen;
    uint32_t i;

    digest(r->count);
    for (i = 0; i < r->count; i++)
        digest(r->values[i]);
    if (r->count != o->count)
        differ(WINDOW, "%lu values seen != %lu", (unsigned long)r->count, (unsigned long)o->count);
    for (i = 0; i < r->count && i < o->count; i++)
        if (r->values[i] != o->values[i]) {
            differ(WINDOW, "value %lu seen: %#lx != %#lx", (unsigned long)i, (unsigned long)r->values[i], (unsigned long)o->values[i]);
            return;
        }
}

/* a thrown C++ object: the magic, every type record, what World's check gives, and the object's bytes */
static void compare_throw(const struct call *r, const struct call *o)
{
    const uint32_t *a = (const void *)r->info, *b = (const void *)o->info, *types_a, *types_b;
    uint32_t i, j, size;

    digest(r->magic);
    if (r->magic != o->magic)
        differ(THROW, "magic %#lx != %#lx", (unsigned long)r->magic, (unsigned long)o->magic);
    if (!r->info || !o->info) {
        differ(THROW, "ThrowInfo %#lx != %#lx", (unsigned long)r->info, (unsigned long)o->info);
        return;
    }
    if (!same_value(r->thrown, o->thrown, BY_MEANING))
        differ(THROW, "thrown %s != %s", text_of(RETAIL, r->thrown, BY_MEANING), text_of(OURS, o->thrown, BY_MEANING));
    CHECK(r->accepted && r->world_object == r->thrown);        /* retail's passes World's record check */
    digest(o->accepted);
    if (!o->accepted || !same_value(r->world_object, o->world_object, BY_MEANING))
        differ(THROW, "World's record check: accepted %lu object %s != accepted %lu object %s", (unsigned long)r->accepted,
               text_of(RETAIL, r->world_object, BY_MEANING), (unsigned long)o->accepted, text_of(OURS, o->world_object, BY_MEANING));
    for (i = 0; i < 3; i++)             /* attributes, destructor, forward compatibility */
        if (!same_value(a[i], b[i], i ? BY_MEANING : AS_BYTES))
            differ(THROW, "ThrowInfo word %lu: %#lx != %#lx", (unsigned long)i, (unsigned long)a[i], (unsigned long)b[i]);
    types_a = (const void *)a[3];
    types_b = (const void *)b[3];
    digest(types_a[0]);
    if (types_a[0] != types_b[0])
        differ(THROW, "%lu catchable types != %lu", (unsigned long)types_a[0], (unsigned long)types_b[0]);
    for (i = 1; i <= types_a[0] && i <= types_b[0]; i++) {
        const uint32_t *x = (const void *)types_a[i], *y = (const void *)types_b[i];
        const uint32_t *type_x = (const void *)x[1], *type_y = (const void *)y[1];

        for (j = 0; j < 7; j++)         /* flags, type, member, vbtable and vbase displacement, size, copy constructor */
            if (j != 1 && !same_value(x[j], y[j], j == 6 ? BY_MEANING : AS_BYTES))
                differ(THROW, "catchable type %lu word %lu: %#lx != %#lx", (unsigned long)i, (unsigned long)j, (unsigned long)x[j], (unsigned long)y[j]);
        digest(hash((const char *)(type_x + 2)));
        if (!same_value(type_x[0], type_y[0], BY_MEANING) || strcmp((const char *)(type_x + 2), (const char *)(type_y + 2)))
            differ(THROW, "catchable type %lu: %s != %s", (unsigned long)i, (const char *)(type_x + 2), (const char *)(type_y + 2));
    }
    size = ((const uint32_t *)types_a[1])[5];
    CHECK(size && size <= 0x100);
    for (i = 0; i < size; i += 4)
        if (!same_value(((const uint32_t *)r->thrown)[i / 4], ((const uint32_t *)o->thrown)[i / 4], BY_MEANING))
            differ(THROW, "thrown object +%#lx: %s != %s", (unsigned long)i, text_of(RETAIL, ((const uint32_t *)r->thrown)[i / 4], BY_MEANING),
                   text_of(OURS, ((const uint32_t *)o->thrown)[i / 4], BY_MEANING));
}

/* the record's three parameters and what the object pointer leads to */
static void compare_raw_throw(const struct call *r, const struct call *o)
{
    digest(r->magic);
    if (r->magic != o->magic || !same_value(r->raw_object, o->raw_object, BY_MEANING) || !same_value(r->info, o->info, BY_MEANING)
        || r->accepted != o->accepted || !same_value(r->thrown, o->thrown, BY_MEANING))
        differ(THROW, "record {%#lx, %#lx, %#lx} payload %#lx != {%#lx, %#lx, %#lx} payload %#lx", (unsigned long)r->magic,
               (unsigned long)r->raw_object, (unsigned long)r->info, (unsigned long)r->thrown, (unsigned long)o->magic, (unsigned long)o->raw_object,
               (unsigned long)o->info, (unsigned long)o->thrown);
}

/* an internal of retail's is at its place in the image; ours is in the count build's table */
static uint8_t s_internal_ran[sizeof s_internal_offsets / sizeof *s_internal_offsets];
static uint32_t internal_function(uint32_t ordinal, int k)
{
    const struct fs98mfc_internal *table = (const void *)GetProcAddress(s_ours, (const char *)FS98MFC_EXPORT_INTERNALS);
    uint32_t i;

    for (i = 0; i < sizeof s_internal_ran && s_internal_offsets[i].ordinal != ordinal; i++)
        ;
    CHECK(i < sizeof s_internal_ran && table);
    if (k == RETAIL)
        return s_sides[RETAIL].base + s_internal_offsets[i].offset;
    for (; table->ordinal && table->ordinal != ordinal; table++)
        ;
    CHECK(table->ordinal);
    return U(table->function);
}

static void declare_window_key(int k);
static void run_side(const struct op *op, int k, struct call *call)
{
    const uint32_t *entered = (void *)GetProcAddress(s_ours, (const char *)FS98MFC_EXPORT_CALLS);
    uint32_t which, data, i, block_count, before = entered ? entered[op->ordinal] : 0;

    s_active = k;
    s_sides[k].call_count = s_sides[k].foreign = 0;
    if (op->shim)
        call->function = U(op->shim);
    else if (op->internal)
        call->function = internal_function(op->internal, k);
    else
        call->function = U(GetProcAddress(k == OURS ? s_ours : s_sides[RETAIL].module, (const char *)op->ordinal));
    CHECK(call->function);
    if (!call->count)                   /* a cdecl's set_up says how many */
        call->count = op->popped / 4;
    if (s_real)
        enter_windows(k);
    block_count = s_sides[k].state.block_count;
    s_mallocs[k] = s_failed[k] = s_handler_ran[k] = 0;
    s_fail_at = call->fail_at;
    s_fail_import = call->fail_import;
    mfc_call(call);
    s_fail_at = 0;
    CHECK(!call->fail_import || !s_fail_import);      /* the failing import was called */
    s_fail_import = FAIL_NONE;
    for (i = 0; k == OURS && i < sizeof s_internal_ran; i++)      /* reached: ours was called */
        s_internal_ran[i] |= op->internal == s_internal_offsets[i].ordinal;
    if (s_real)
        leave_windows(k);
    for (i = block_count; op->seen && !op->pointers && i < s_sides[k].state.block_count; i++)
        if (s_sides[k].state.blocks[i].area == HEAP)      /* a string's or a new block: no address in it */
            declare(k, U(s_sides[k].arena) + s_sides[k].state.blocks[i].offset, s_sides[k].state.blocks[i].size, AS_BYTES);
    if (k == OURS && op->ordinal && U(GetProcAddress(s_ours, (const char *)op->ordinal)) - U(s_ours) < s_ours_size && (!entered || entered[op->ordinal] == before))
        s_missed[op->ordinal] = 1;
    if (!call->fault)                   /* a string's data is three numbers and text, and random text can read as an address */
        for (which = SELF; which <= SECOND; which *= 2)
            if (op->strings & which && (data = string_data(k, string_of(call, which))) != 0)
                declare(k, data, find_block(k, data)->size, AS_BYTES);
    if (s_real && op->ordinal == 2124)
        declare_window_key(k);
    for (i = 0; !s_real && i < sizeof s_handle_fields / sizeof *s_handle_fields; i++) {
        const struct block *block = &s_sides[k].state.blocks[s_sides[k].startup_blocks + s_handle_fields[i].block];
        if (op->ordinal == s_handle_fields[i].ordinal && s_step == s_handle_fields[i].step
            && s_sides[k].startup_blocks + s_handle_fields[i].block < s_sides[k].state.block_count && s_handle_fields[i].offset < block->size)
            declare(k, (uint32_t)s_sides[k].arena + block->offset + s_handle_fields[i].offset, 4, AS_HANDLE);
    }
}

static void clean_up(const struct op *op, int k, const struct call *call)
{
    struct state *state = &s_sides[k].state;
    uint32_t which, data, i;

    s_active = k;
    if (!call->fault)
        for (which = SELF; which <= SECOND; which *= 2)
            if (op->strings & which && (data = string_data(k, string_of(call, which))) != 0)
                release(k, data);
    for (i = 0; i < s_held_count[k]; i++)       /* a shared string's other holders: the call took away one reference only */
        if (find_block(k, s_held[k][i])->live)
            release(k, s_held[k][i]);
    for (i = s_sides[k].startup_blocks; i < state->block_count; i++)
        if (state->blocks[i].live && state->blocks[i].area == OBJECT)
            release(k, (uint32_t)s_sides[k].arena + state->blocks[i].offset);
}

static uint32_t wrong_registers(const struct op *op, const struct call *call)
{
    if (call->fault)
        return 0;
    return (call->esp != call->saved_esp - 4 * call->count + op->popped) | (call->ebx != EBX_IN) << 1 | (call->esi != ESI_IN) << 2 | (call->edi != EDI_IN) << 3
           | (call->ebp != EBP_IN) << 4 | (call->flags >> 10 & 1) << 5;
}

/* That retail did the thing at all: else two sides that both did nothing would compare alike. `seen` holds 13 values for each window,
 * the parent first: handle, text length and hash, style, extended style, id, own class, procedure, rectangle, parent. */
/* each side on its own: the window shows the title it was last given, the whole of it, and #3874 gives that title back */
static void compare_titles(const struct op *op, const struct call *calls)
{
    int k;

    for (k = 0; k < 2; k++) {
        const struct seen *seen = &s_sides[k].seen;
        const char *side = k == OURS ? "ours" : "retail";
        WCHAR wide[128];
        uint32_t i, h = 2166136261u;
        int length = MultiByteToWideChar(CP_ACP, 0, s_title[k], -1, wide, 128) - 1;

        CHECK(length > 0);
        for (i = 0; i < (uint32_t)length; i++)
            h = (h ^ wide[i]) * 16777619u;
        if (seen->count != 26 || seen->values[14] != (uint32_t)length || seen->values[15] != h)
            differ(WINDOW, "%s: the window's title is not the %d letters it was given", side, length);
        if (op->ordinal == 3874 && !calls[k].fault && strcmp(*(char **)calls[k].arguments[0], s_title[k]))
            differ(WINDOW, "%s: #3874 does not give the title back", side);
    }
}

static void witness(const struct op *op, const struct call *call)
{
    const struct seen *seen = &s_sides[RETAIL].seen;
    const uint32_t *child = seen->values + 13;

    if (op->ordinal == 470) {
        CHECK(call->fault == CPP_THROW && call->magic == 0x19930520);
        return;
    }
    if (op->ordinal == 2446) {
        CHECK(call->eax == 1 && seen->count == 13);
        return;
    }
    CHECK(seen->count == 26 && child[6] == 1 && child[7] == 1 && child[12] == 1);        /* one child, subclassed by MFC */
    if (op->ordinal == 2124)
    {
        CHECK(call->eax == 1 && child[5] == call->arguments[5]);
    }
    else if (op->ordinal == 6199 || op->ordinal == 3874)
        return;                         /* what they did is the title: compare_titles() */
    else if (call->arguments[1] == WM_SETTEXT)
        CHECK(call->eax == 1);
    else
        CHECK(call->eax == call->arguments[2] * 31 + call->arguments[3]);
}

/* returns the digest of what retail did */
static uint32_t compare_step(const struct op *op, int first, uint32_t random)
{
    static struct seen others[2];
    static struct snapshot shot;
    struct call calls[2];
    const struct call *r = &calls[RETAIL], *o = &calls[OURS];
    enum kind result = kind_of(op->result);
    int k, second = !first;

    s_digest = 2166136261u;
    memset(calls, 0, sizeof calls);
    memset(&s_want, 0, sizeof s_want);
    for (k = 0; k < 2; k++) {
        s_active = k;
        s_random = random;
        s_held_count[k] = 0;
        op->set_up(k, &calls[k]);
    }
    for (k = 0; k < 2; k++) {
        int side = k ? second : first, other = !side;

        take(&shot, other);
        if (s_real)
            observe(other, &others[0]);
        run_side(op, side, &calls[side]);
        if (s_real)
            observe(other, &others[1]);
        if (!unchanged(&shot, other) || (s_real && memcmp(&others[0], &others[1], sizeof others[0])))
            differ(ISOLATION, "a call of %s changed the other side", side == OURS ? "ours" : "retail");
        compare_own(side);
    }

    s_active = RETAIL;
    CHECK(!s_sides[RETAIL].foreign && !wrong_registers(op, r) && !r->fault == !op->faults);     /* else the table is wrong */
    s_active = OURS;
    if (s_sides[OURS].foreign)
        differ(ISOLATION, "%lu calls from the other side's code, or frees of what is not live here", (unsigned long)s_sides[OURS].foreign);
    if (wrong_registers(op, o))
        differ(ABI, "registers %#lx (1 esp, 2 ebx, 4 esi, 8 edi, 0x10 ebp, 0x20 direction flag)", (unsigned long)wrong_registers(op, o));
    digest(r->fault);
    digest(r->access);
    digest(r->bare);
    if (r->bare != o->bare)
        differ(THROW, "%lu bare rethrows != %lu", (unsigned long)r->bare, (unsigned long)o->bare);
    for (k = 0; k < 4; k++) {
        digest(r->rethrown[k]);
        if (r->rethrown[k] != o->rethrown[k])
            differ(THROW, "bare rethrow word %d: %#lx != %#lx", k, (unsigned long)r->rethrown[k], (unsigned long)o->rethrown[k]);
    }
    if (r->fault == CPP_THROW || o->fault == CPP_THROW) {
        if (r->fault != o->fault)
            differ(THROW, "%lx != %lx", (unsigned long)r->fault, (unsigned long)o->fault);
        else if (op->raw_throw)
            compare_raw_throw(r, o);
        else
            compare_throw(r, o);
    } else if (r->fault != o->fault || r->access != o->access || !same_value(r->address, o->address, BY_MEANING))
        differ(FAULT, "%lx access %lu at %s != %lx access %lu at %s", (unsigned long)r->fault, (unsigned long)r->access, text_of(RETAIL, r->address, BY_MEANING),
               (unsigned long)o->fault, (unsigned long)o->access, text_of(OURS, o->address, BY_MEANING));
    else if (op->result != 'v' && !same_value(r->eax, o->eax, result))
        differ(RESULT, "%s != %s", text_of(RETAIL, r->eax, result), text_of(OURS, o->eax, result));
    compare_calls();
    compare_state();
    compare_data(s_start);
    compare_arena(s_start);
    if (op->seen) {
        s_active = RETAIL;
        op->seen(r);
        s_active = OURS;
    }
    if (s_real && op->internal != 1184) {      /* the filter's row makes no window: its `seen` is its witness */
        s_active = RETAIL;
        witness(op, r);
        s_active = OURS;
        compare_seen();
        if (op->ordinal != 470 && op->ordinal != 2446)
            compare_titles(op, calls);
    }

    for (k = 0; k < 2; k++) {
        uint32_t before = k == RETAIL ? s_live[RETAIL] : s_live[OURS], stays, kept;
        if (op->seen)       /* compare_arena() has seen what stays and what goes; put_back() undoes it */
            continue;
        clean_up(op, k, &calls[k]);
        stays = live_blocks(k) - before;
        kept = op->stays[s_real ? 0 : s_step];
        if (k == RETAIL && stays != kept)
            fprintf(stderr, "%s: retail leaves %lu allocations, not %lu\n", op->name, (unsigned long)stays, (unsigned long)kept);
        CHECK(k == OURS || stays == kept);
        if (stays != kept)
            differ(HEAP, "%lu allocations stay, not %lu", (unsigned long)stays, (unsigned long)kept);
    }
    return s_digest;
}

/* --- controls: what the comparison must see, tried on the live state before anything is judged by it --- */
static uint32_t differences_in_data(void)
{
    uint32_t before = s_found;

    compare_data(NULL);
    return s_found - before;
}

static void controls(void)
{
    static const uint32_t relocated[] = {FS98MFC_CD_EMPTY_DATA, FS98MFC_CD_EMPTY_STRING};
    static struct snapshot shot;
    struct side *r = &s_sides[RETAIL], *o = &s_sides[OURS];
    uint32_t i, text_at = 0xcb758 - (o->data - o->base), *text = (uint32_t *)(o->data + text_at);
    uint32_t block_r = U(r->arena) + r->state.blocks[1].offset, block_o = U(o->arena) + o->state.blocks[1].offset;

    s_quiet = 1;
    for (i = 0; i < 2; i++) {           /* pointers no one has touched, at different bases */
        uint32_t offset = relocated[i] - (o->data - o->base), *ours = (uint32_t *)(o->data + offset), retail = *(uint32_t *)(r->data + offset);
        CHECK(o->relocated[offset / 4] && *ours == *(uint32_t *)(o->first + offset) && *ours != retail && *ours - o->base == retail - r->base);
        CHECK(differences_in_data() == 0);
        *ours += 4;
        CHECK(differences_in_data() == 1);
        *ours -= 4;
    }
    CHECK(!memcmp(text, "CTL_", 4) && !o->relocated[text_at / 4] && in_side(o, *text));         /* text that reads as an address */
    *(char *)text = 'c';
    CHECK(differences_in_data() == 1);
    *(char *)text = 'C';
    CHECK(differences_in_data() == 0);
    /* addresses and handles by meaning: the same, off by 4, another, the wrong side's */
    CHECK(same_value(block_r, block_o, BY_MEANING) && !same_value(block_r, block_o + 4, BY_MEANING) && same_value(block_r + 4, block_o + 4, BY_MEANING));
    CHECK(!same_value(block_r, U(o->arena) + o->state.blocks[2].offset, BY_MEANING) && !same_value(block_r, block_r, BY_MEANING));
    CHECK(same_value(r->base + 0x1000, o->base + 0x1000, BY_MEANING) && !same_value(r->base + 0x1000, r->base + 0x1000, BY_MEANING));
    CHECK(same_value(r->state.handles[1], o->state.handles[1], AS_HANDLE) && !same_value(r->state.handles[1], o->state.handles[2], AS_HANDLE));
    CHECK(!same_value(r->state.handles[1], r->state.handles[1], AS_HANDLE) && !same_value(r->state.handles[1], o->state.handles[1], BY_MEANING));
    /* a write into the side that does not run: its .data, an allocation, its thread slots */
    for (i = 0; i < 3; i++) {
        uint8_t *place = i == 0 ? (uint8_t *)r->data + 0x40 : i == 1 ? (uint8_t *)block_r : (uint8_t *)&r->state.tls[0][1];
        take(&shot, RETAIL);
        CHECK(unchanged(&shot, RETAIL));
        *place ^= 1;
        CHECK(!unchanged(&shot, RETAIL));
        *place ^= 1;
    }
    s_quiet = 0;
    s_found = 0;
    printf("controls: untouched pointers, text that reads as one, addresses, handles, writes into the other side: all told apart\n");
}

/* --- reach: the ordinals that are ours, ran --- */
/* the finished slices' ordinals, as the specs name them: not the DLL's own list, which could lose one with its export */
static const uint16_t s_must_be_ours[] = {535, 537, 540, 800, 823, 825, 858, 860, 924, 925, 939, 940, 941, 1187, 2614, 2763, 2764, 2784,
                                          2817, 2818, 2915, 4129, 4160, 4277, 4278, 4317, 5572, 5710,
                                          350, 414, 559, 713, 812, 3663, 4083, 5651, 5859, 5862, 6141, 6144,
                                          1168, 266, 342, 1182, 1200, 1253, 2976, 2982, 2985, 3079, 3081, 3136, 3147, 3259, 3262, 3825, 3830,
                                          3831, 4080, 4424, 4465, 4622,
                                          561, 815, 1089, 1576, 2396, 2554, 2725, 3346, 3738, 3922, 4486, 5199, 5731, 6375};

static int in_our_code(uint32_t address)
{
    IMAGE_NT_HEADERS *headers = (void *)((uint8_t *)s_ours + ((IMAGE_DOS_HEADER *)s_ours)->e_lfanew);
    IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(headers);
    uint32_t i;

    for (i = 0; i < headers->FileHeader.NumberOfSections; i++)
        if (section[i].Characteristics & IMAGE_SCN_MEM_EXECUTE && address - U(s_ours) - section[i].VirtualAddress < section[i].Misc.VirtualSize)
            return 1;
    return 0;
}

/* the whole of 2.3 before anything runs: those ordinals in our code and listed, and one table row for each internal, in our code */
static void check_ours(void)
{
    const uint16_t *replaced = (void *)GetProcAddress(s_ours, (const char *)FS98MFC_EXPORT_REPLACED);
    const struct fs98mfc_internal *table = (const void *)GetProcAddress(s_ours, (const char *)FS98MFC_EXPORT_INTERNALS);
    uint32_t i, j, rows, listed, bad = 0, count = sizeof s_must_be_ours / sizeof *s_must_be_ours;

    CHECK(replaced && table);
    for (i = 0; i < count; i++) {
        for (j = 0, listed = 0; replaced[j]; j++)
            listed += replaced[j] == s_must_be_ours[i];
        if (listed != 1 || !in_our_code(U(GetProcAddress(s_ours, (const char *)(uint32_t)s_must_be_ours[i])))) {
            fprintf(stderr, "reach: #%u of this slice is not listed once and in our code\n", s_must_be_ours[i]);
            bad++;
        }
    }
    for (j = 0; replaced[j]; j++)
        ;
    for (rows = 0; table[rows].ordinal; rows++)
        ;
    if (j != count || rows != sizeof s_internal_ran) {
        fprintf(stderr, "reach: %lu ordinals listed and %lu internals, not %lu and %lu\n", (unsigned long)j, (unsigned long)rows,
                (unsigned long)count, (unsigned long)sizeof s_internal_ran);
        bad++;
    }
    for (i = 0; i < sizeof s_internal_ran; i++) {
        for (j = 0, listed = 0; j < rows; j++)
            listed += table[j].ordinal == s_internal_offsets[i].ordinal && in_our_code(U(table[j].function));
        if (listed != 1) {
            fprintf(stderr, "reach: internal #%u has not one row that leads into our code\n", s_internal_offsets[i].ordinal);
            bad++;
        }
    }
    if (bad)
        finish(2);
}
static uint32_t check_reach(const uint8_t *declared)       /* NULL: every replaced ordinal */
{
    const uint32_t *calls = (void *)GetProcAddress(s_ours, (const char *)FS98MFC_EXPORT_CALLS);
    const uint16_t *replaced = (void *)GetProcAddress(s_ours, (const char *)FS98MFC_EXPORT_REPLACED);
    uint32_t i, j, count = 0, bad = 0;

    for (i = 1; i < FS98MFC_ORDINALS; i++) {
        uint32_t address = U(GetProcAddress(s_ours, (const char *)i)), listed = 0;
        for (j = 0; replaced && replaced[j]; j++)
            listed |= replaced[j] == i;
        if (!listed && (!address || address == U(GetProcAddress(s_sides[OURS].module, (const char *)i))))
            continue;                   /* a forward */
        if (declared && !declared[i])
            continue;
        count++;
        if (s_missed[i]) {
            fprintf(stderr, "reach: #%lu was called and did not count itself\n", (unsigned long)i);
            bad++;
        }
        if (!listed || !calls || address - U(s_ours) >= s_ours_size || !calls[i]) {
            fprintf(stderr, "reach: #%lu %s\n", (unsigned long)i, !listed || !calls ? "is not the CD's, and the DLL does not list it"
                    : address - U(s_ours) >= s_ours_size ? "is listed as ours, but its address is not in our DLL" : "is replaced and was never called");
            bad++;
        }
    }
    printf("reach: %lu replaced ordinals, %lu bad\n", (unsigned long)count, (unsigned long)bad);
    return bad;
}

/* a window class for each side and, under it, a hidden parent window and the CWnd that holds it */
static void make_windows(void)
{
    uint32_t slots = FS98MFC_SLOTS_WND, i;
    int k;
    char desktop[32];
    HDESK private_desktop;

    /* a desktop of the run's own: a wineserver that outlives a run without a display has a desktop that shows no windows */
    snprintf(desktop, sizeof desktop, "fs98mfc%lu", (unsigned long)GetCurrentProcessId());
    private_desktop = CreateDesktopA(desktop, NULL, NULL, 0, GENERIC_ALL, NULL);
    CHECK(private_desktop && SetThreadDesktop(private_desktop));

    for (k = 0; k < 2; k++) {
        struct side *side = &s_sides[k];
        WNDCLASSA class = {0};
        HWND parent;

        class.lpfnWndProc = class_procedure;
        class.hInstance = GetModuleHandleA(NULL);
        class.lpszClassName = s_window_classes[k];
        class.style = CS_GLOBALCLASS;
        CHECK(RegisterClassA(&class));
        parent = CreateWindowExA(0, s_window_classes[k], "parent", WS_POPUP, 10, 10, 400, 300, NULL, NULL, class.hInstance, NULL);
        CHECK(parent);
        side->state.parent_handle = new_handle(k);
        side->state.real[side->state.handle_count - 1] = U(parent);
        side->state.parent_object = allocate(k, sizeof(struct fs98mfc_wnd), STATE);
        memset((void *)side->state.parent_object, 0, sizeof(struct fs98mfc_wnd));
        ((struct fs98mfc_wnd *)side->state.parent_object)->window = side->state.parent_handle;
        declare(k, side->state.parent_object + offsetof(struct fs98mfc_wnd, window), 4, AS_HANDLE);
        /* the thread state (block 3) keeps the two hooks' handles at +0x2c and +0x30 */
        CHECK(side->state.block_count > 3 && side->state.blocks[3].size >= 0x34);
        declare(k, (uint32_t)side->arena + side->state.blocks[3].offset + 0x2c, 8, AS_HANDLE);
        side->vtable = allocate(k, slots * 4, STATE);
        for (i = 0; i < slots; i++)
            ((uint32_t *)side->vtable)[i] = ((uint32_t *)(side->base + WND_VTABLE))[i];
        CHECK(((uint32_t *)side->vtable)[SLOT_WINDOW_PROC] == U(GetProcAddress(s_sides[k].module, (const char *)6374)));
        ((uint32_t *)side->vtable)[SLOT_WINDOW_PROC] = U(GetProcAddress(k == OURS ? s_ours : side->module, (const char *)6374));
    }
}

/* what a broken side left behind */
static void destroy_windows(void)
{
    uint32_t i;
    int k;

    for (k = 0; k < 2; k++) {
        s_active = k;
        for (i = 0; i < s_sides[k].state.handle_count; i++)
            if (s_sides[k].state.real[i] && s_sides[k].state.handles[i] != s_sides[k].state.parent_handle && IsWindow((HWND)s_sides[k].state.real[i]))
                DestroyWindow((HWND)s_sides[k].state.real[i]);
    }
}

int main(int argc, char **argv)
{
    int real_base = argc > 1 && !strcmp(argv[1], "real-base");         /* mode real for the test DLL: Story 2.2's rows alone */
    int real = real_base || (argc > 1 && !strcmp(argv[1], "real")), base = argc > 1 && !strcmp(argv[1], "base");
    static uint8_t declared[FS98MFC_ORDINALS];
    argc -= real | base;
    argv += real | base;
    s_real = real;
    const struct op *ops = real ? s_real_ops : s_ops;
    const uint8_t *expected = real ? s_real_expected : s_expected;
    uint32_t op_count = real_base ? BASE_REAL_OPS : real ? sizeof s_real_ops / sizeof *s_real_ops : base ? BASE_OPS : OPS;
    uint32_t n = argc > 1 ? strtoul(argv[1], NULL, 0) : 200, first_seed = argc > 2 ? strtoul(argv[2], NULL, 0) : 1;
    uint32_t i, op, digests[8], compared[OPS][2] = {{0}}, differed[OPS] = {0}, areas[OPS] = {0}, *aid;
    int k;

    load();
    if (argc > 2 && !strcmp(argv[1], "second-throw"))
        second_throw_child(atoi(argv[2]));
    s_first_window = s_sides[RETAIL].state.handle_count;
    for (k = 0; k < 2; k++)
        for (i = 0; i < WINDOWS; i++)
            new_handle(k);
    CHECK(s_sides[RETAIL].startup_blocks == s_sides[OURS].startup_blocks);
    compare_calls();
    compare_state();
    compare_data(NULL);
    compare_arena(NULL);
    s_scenarios = 1;
    if (s_found)
        s_differ = 1;
    else
        controls();
    if (!s_real && !base) {
        static const char *const libraries[] = {"res0.dll", "res1.dll", "res2.dll", "res3.dll"};
        for (i = 0; i < 4; i++)
            CHECK((s_resources[i] = LoadLibraryA(libraries[i])) != NULL);
        s_resources[RES_NONE] = GetModuleHandleA(NULL);
        CHECK((s_vsprintf = (void *)GetProcAddress(GetModuleHandleA("msvcrt.dll"), "vsprintf")) != NULL);
        {
            DWORD old;
            CHECK(VirtualProtect(s_read_only, PAGE, PAGE_READONLY, &old));
        }
        check_ours();
    }
    if (s_real)
        make_windows();
    for (k = 0; k < 2; k++) {
        take(&s_start[k], k);
        s_live[k] = live_blocks(k);
    }
    aid = (void *)GetProcAddress(s_ours, (const char *)TEST_AID);
    if (aid) {
        aid[0] = s_sides[RETAIL].base;
        aid[1] = U(s_sides[RETAIL].arena) + s_sides[RETAIL].state.blocks[1].offset;
        aid[2] = U(s_sides[OURS].arena) + ARENA_SIZE;
        aid[3] = U(s_scratch_record);
        aid[4] = U(s_got);
    }
    take_own();

    for (i = 0; i < n; i++)
        for (op = 0; op < op_count; op++)
            for (s_order = 0; s_order < 2; s_order++) {
                s_seed = first_seed + i;
                for (s_step = 0; s_step < ops[op].steps; s_step++) {
                    const struct op *row = ops[op].sub ? &ops[op].sub[s_step] : &ops[op];
                    uint32_t digest;
                    s_found = s_found_areas = 0;
                    s_name = row->name;
                    digest = compare_step(row, s_order == 0 ? RETAIL : OURS, s_seed * 2654435761u + op * 64 + (ops[op].sub ? s_step : 0));
                    if (s_order && digest != digests[s_step])
                        differ(ORDER, "retail did not do the same in both orders");
                    digests[s_step] = digest;
                    s_scenarios++;
                    compared[op][s_order]++;
                    s_differ += s_found != 0;
                    differed[op] += s_found != 0;
                    areas[op] |= s_found_areas;
                }
                if (s_real)
                    destroy_windows();
                for (k = 0; k < 2; k++)
                    put_back(&s_start[k], k);
            }

    for (op = 0; op < op_count; op++) {
        printf("%-26s %8lu compared, %lu differ", ops[op].name, (unsigned long)(compared[op][0] + compared[op][1]), (unsigned long)differed[op]);
        for (i = 0; i < AREAS; i++)
            if (areas[op] >> i & 1)
                printf(" %s", s_areas[i]);
        printf("\n");
        if (!n || compared[op][0] != n * expected[op] || compared[op][1] != n * expected[op]) {
            fprintf(stderr, "%s: %lu and %lu comparisons in the two orders, not %lu\n", ops[op].name, (unsigned long)compared[op][0], (unsigned long)compared[op][1],
                    (unsigned long)(n * expected[op]));
            finish(2);
        }
    }
    for (op = 0; op < op_count; op++) {
        declared[ops[op].ordinal] = 1;
        for (i = 0; ops[op].sub && i < ops[op].steps; i++)
            declared[ops[op].sub[i].ordinal] = 1;
    }
    for (i = 0; !s_real && !base && i < sizeof s_internal_ran; i++)
        if (!s_internal_ran[i]) {
            fprintf(stderr, "reach: internal #%u was never called\n", s_internal_offsets[i].ordinal);
            finish(2);
        }
    if (check_reach(s_real ? declared : NULL))
        finish(2);
    if (!s_real && !base)
        printf("format: %lu vectors refused, their output longer than retail's block\n", (unsigned long)s_too_long);
    printf("mfcdiff: %lu scenarios, %lu differ\n", (unsigned long)s_scenarios, (unsigned long)s_differ);
    finish(s_differ != 0);
}
