/* Differential test: retail G3D.DLL against the OpenFS98 build.
 *
 * Both DLLs are loaded into one process -- retail first, so it sits at its
 * own base and the code addresses its image keeps are the file's -- and
 * driven through the Linkage and the CHAIN callbacks they register, one
 * side after the other over the same script.  The harness grows with the
 * transliteration (docs/modules/g3d.md); what it covers now:
 *
 *   - init and deinit around every scenario;
 *   - the self-contained services +0x3c, +0x40, +0x44, +0x5c, +0x64, and
 *     +0x54, +0x58, +0x60 over a texture table seeded with slots;
 *   - the interpreter, through +0x18, +0x1c, +0x20, +0x24 and +0x28, on
 *     programs from a generator: the control-flow opcodes (end, return,
 *     jumps, calls relative, 32-bit and absolute, through a variable, case,
 *     the ifs in range and masked), variables (set, move, the context) and
 *     the opcodes that set GLOBAL's drawing state.
 *
 * What G3D imports:
 *
 *   host     a stub: memory is a bump arena reset before each side, so heap
 *            pointers come out the same; the growable lists are the
 *            host's (+0x2f8..+0x304).
 *   CHAIN    a logging stub; a callback is named by the order it was first
 *            registered in, so retail's and ours pair up.
 *   HG2D     logging stubs; +0xb0 releases a texture.
 *   the rest are not called yet.
 *
 * Every service is called through call_regs(), which sets all seven
 * registers to scripted values first and records all seven after, and the
 * stack's balance: G3D's assembly passes and returns values in registers,
 * and callers read what a service leaves.
 *
 * Compared: the transcript of every import call and every register after
 * every service call; and after every operation, pairwise, G3D's whole
 * image, GLOBAL and the arena, with a dword allowed to differ only when
 * each side's points at the same offset in its own image (G3D keeps
 * pointers into itself, some made at run time); and the programs and the
 * context buffer by hash.  A fault is an outcome: logged, and the scenario
 * ends on both sides.  The host repairs integer divide faults (0x4119a0,
 * see docs/modules/host.md), and retail G3D relies on it, so a vectored
 * handler here does what the filter does.
 *
 * Kept clear of, because retail hangs or faults on them by construction:
 *   - opcodes 0x01, 0x4b and 0x59, a bare ret that never moves the counter;
 *   - backward jumps (a program that loops forever);
 *   - variable numbers outside the table, which read pointers out of the
 *     image's other data;
 *   - 0x8c (native call), which needs a routine's address.
 *
 * Build: make g3ddiff     Run: make g3ddiff-run
 */
#include "argcount.h"
#include "../../src/hg2d/hg2d_scale.h"
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define STDCALL __attribute__((stdcall))

/* The harness image's end decides where Wine places every later allocation (arena, programs, context, the rebuilt
 * DLL), and so the corpus's pointer-valued data and its coverage (979 divides repaired at N=200).  Built with
 * -Wl,--strip-debug, the image is padded back into the granule the coverage was pinned in: SizeOfImage in
 * (0x2e0000, 0x2f0000].  Growing the harness takes the room out of this pad; with G3D_LAYOUT_PINNED set (the
 * acceptance queue) main() refuses any other granule. */
#define HARNESS_GRANULE_END 0x2f0000u
static volatile uint8_t harness_layout_pad[0x24000] __attribute__((used));

static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, v); w16(p + 2, v >> 16); }
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return r16(p) | (uint32_t)r16(p + 2) << 16; }

#define IMAGE_SIZE      0x18450u
#define LINKAGE         0x58u
#define LINKAGE_END     (LINKAGE + 0x68u)
#define GLOBAL_SIZE     0x1300u
#define TRANSCRIPT_SIZE (8u << 20)
#define MAX_OPS         40
#define ARENA_SIZE      (4u << 20)
#define PROGRAM_SIZE    0x40000u     /* the case opcode reads 0x20006 on */
#define CONTEXT_SIZE    0x20000u
#define VAR_TABLE       0x6950u      /* the variable table in the image */
#define VAR_ENTRIES     9124u

struct import { uint32_t id; void *link; };

struct snapshot {
    uint8_t image[IMAGE_SIZE];
    uint8_t global[GLOBAL_SIZE];
    uint32_t arena_used;
    uint8_t *arena;
    uint32_t programs_hash, context_hash;
};

struct side {
    const char *name;
    HMODULE module;
    struct import *imports;
    uint8_t *link;
    uint8_t *image;
    uint8_t *lo, *hi;
    uint8_t pristine[IMAGE_SIZE];
    char *transcript;
    uint32_t length;
    struct snapshot *snap;
    uint32_t nsnap;
    uint32_t callbacks[32];          /* by first registration */
    uint32_t callback_list[32];      /* the list each was last added to, 0 removed */
    uint32_t ncallbacks;
};

static struct side retail, ours;
static struct side *cur;
static uint8_t global[GLOBAL_SIZE];
static uint8_t host[0x320], chain[0x40], hg2d[0x100], fe[0x80],
               weatherm[0x40], atc[0x40], numeric[0x40];
static uint8_t buffer[0x400];        /* instructions for +0x64 */
static uint8_t *arena, *programs, *context;
static uint8_t window_rec[0x100], view_block[0x60];  /* GLOBAL +0x1194, +0x1198 */
static uint32_t arena_used;

/* Libraries (0x63), FE +0x3c's objects by 16-byte id: programs at
 * programs+0x11000, made with the models.  An id that differs from one in
 * a single dword is no library. */
/* FE's scene for the frame callbacks: pieces of the stream (+0x18) at
 * programs+0x13000 -- far ones, area records of 0x44 bytes each opening
 * with a jump over itself, then near ones, program blocks -- and records
 * for the search (+0x20) at programs+0x15000, type 0x65 ones with a
 * program block after their 14 bytes.  Made with the models. */
#define scene_pieces (programs + 0x13000)
#define scene_records (programs + 0x15000)
#define NSCENE 12
static uint32_t scene_piece_at[NSCENE], scene_piece_len[NSCENE], nscene_far, nscene;
static uint32_t scene_record_at[8], scene_record_len[8], nscene_records;
static uint32_t scene_next_piece, scene_next_record;
#define libraries (programs + 0x11000)
#define NLIBRARIES 4
static uint32_t library_length[NLIBRARIES];
static void library_id(uint32_t k, uint32_t *id)
{
    id[0] = 0x4c494230u + k;
    id[1] = 0x12345678u;
    id[2] = 0x9abcdef0u;
    id[3] = 0x0f0f0000u + k;
}

static uint32_t scenario, op_number, scenario_seed, rng;
static int counting, faulted;
static int corpus_digest_active, corpus_replay;
static uint64_t corpus_draw_hash, corpus_seed_hash;
static uint32_t corpus_draws, corpus_rejections, corpus_inputs;

static uint64_t corpus_hash_word(uint64_t hash, uint32_t word)
{
    return (hash ^ word) * UINT64_C(1099511628211);
}
static unsigned long cover_ops[32], cover_divfix, cover_faults, cover_shift_masked,
                     cover_opcodes[0x100], cover_norm[34], cover_emitted[0x100],
                     cover_programs, cover_released,
                     cover_context, cover_mapped, cover_unmapped, cover_steered,
                     cover_drawn[10];

/* ---- the transcript ------------------------------------------------------------ */

static void put(const char *fmt, ...)
{
    va_list ap;
    int n;

    if (cur == NULL)
        return;
    va_start(ap, fmt);
    n = vsnprintf(cur->transcript + cur->length, TRANSCRIPT_SIZE - cur->length, fmt, ap);
    va_end(ap);
    if (n > 0 && cur->length + (uint32_t)n < TRANSCRIPT_SIZE)
        cur->length += (uint32_t)n;
}

static uint32_t rnd(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    if (corpus_digest_active) {
        corpus_draw_hash = corpus_hash_word(corpus_draw_hash, rng);
        ++corpus_draws;
    }
    return rng;
}

/* A value of a random bit length (0..32) and sign: magnitudes spread over
 * every range, not clustered at the top. */
static uint32_t spread(void)
{
    uint32_t bits = rnd() % 34, v;

    if (bits == 0)
        return 0;
    if (bits >= 33)
        return rnd() & 1 ? 0x80000000u : 0x7fffffffu;
    v = rnd() & (bits == 32 ? 0xffffffffu : (1u << bits) - 1);
    v |= 1u << (bits - 1);
    return rnd() & 1 ? (uint32_t)-(int32_t)v : v;
}

static uint32_t fnv(const uint8_t *p, uint32_t n)
{
    uint32_t h = 2166136261u;

    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

/* A value that points into side s's image, as 0xd0000000 | offset. */
static uint32_t as_offset(const struct side *s, uint32_t v)
{
    if (v >= (uint32_t)(uintptr_t)s->image && v < (uint32_t)(uintptr_t)s->image + IMAGE_SIZE)
        return 0xd0000000u | (v - (uint32_t)(uintptr_t)s->image);
    return v;
}

/* A pointer the import stubs log: into the arena or a harness buffer by
 * name and offset (the same on both sides), into the image as an offset,
 * else tagged for pairing. */
static void put_ptr(uint32_t v)
{
    if (v >= (uint32_t)(uintptr_t)arena && v < (uint32_t)(uintptr_t)arena + ARENA_SIZE)
        put("arena+%x", v - (uint32_t)(uintptr_t)arena);
    else if (v >= (uint32_t)(uintptr_t)programs && v < (uint32_t)(uintptr_t)programs + PROGRAM_SIZE)
        put("prog+%x", v - (uint32_t)(uintptr_t)programs);
    else if (v >= (uint32_t)(uintptr_t)global && v < (uint32_t)(uintptr_t)global + GLOBAL_SIZE)
        put("G+%x", v - (uint32_t)(uintptr_t)global);
    else if (v >= (uint32_t)(uintptr_t)window_rec && v < (uint32_t)(uintptr_t)window_rec + sizeof window_rec)
        put("win+%x", v - (uint32_t)(uintptr_t)window_rec);
    else
        put("R%08x", v);
}

/* ---- calling with every register set ------------------------------------------- */

uint32_t regs_in[7], regs_out[7];   /* eax ebx ecx edx esi edi ebp */
uint32_t call_target, call_args[8], call_nargs, saved_esp, esp_after;
uint32_t flags_seed, flags_before, flags_after;

void call_regs(void);
__asm__(".text\n_call_regs:\n\t"
        "pushl %ebp\n\tpushl %ebx\n\tpushl %esi\n\tpushl %edi\n\t"
        "movl %esp, _saved_esp\n\t"
        "movl _call_nargs, %ecx\n"
        "1:\n\ttestl %ecx, %ecx\n\tjz 2f\n\t"
        "pushl _call_args-4(,%ecx,4)\n\tdecl %ecx\n\tjmp 1b\n"
        "2:\n\t"
        "pushfl\n\tcmpl $0, _flags_seed\n\tjz 3f\n\t"
        "movl _flags_seed, %eax\n\tmovl %eax, (%esp)\n"
        "3:\n\tpopfl\n\tpushfl\n\tpopl _flags_before\n\t"
        "movl _regs_in+4, %ebx\n\tmovl _regs_in+8, %ecx\n\t"
        "movl _regs_in+12, %edx\n\tmovl _regs_in+16, %esi\n\t"
        "movl _regs_in+20, %edi\n\tmovl _regs_in+24, %ebp\n\t"
        "movl _regs_in, %eax\n\t"
        "call *_call_target\n\tpushfl\n\tpopl _flags_after\n\t"
        "movl %eax, _regs_out\n\tmovl %ebx, _regs_out+4\n\t"
        "movl %ecx, _regs_out+8\n\tmovl %edx, _regs_out+12\n\t"
        "movl %esi, _regs_out+16\n\tmovl %edi, _regs_out+20\n\t"
        "movl %ebp, _regs_out+24\n\t"
        "movl %esp, _esp_after\n\t"
        "movl _saved_esp, %esp\n\t"
        "popl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret\n");

/* ---- faults, and the host's divide repair ---------------------------------------- */

static void *fault_jb[5];
static int in_g3d;

static void fault_land(void)
{
    __builtin_longjmp(fault_jb, 1);
}

static DWORD *reg_of(CONTEXT *c, uint32_t r)
{
    switch (r & 7) {
    case 0: return &c->Eax;
    case 1: return &c->Ecx;
    case 2: return &c->Edx;
    case 3: return &c->Ebx;
    case 4: return &c->Esp;
    case 5: return &c->Ebp;
    case 6: return &c->Esi;
    default: return &c->Edi;
    }
}

/* What 0x4119a0 does with a divide fault: decode the F6/F7 (with or without
 * 0x66), its ModRM, SIB and displacement for the length and the divisor;
 * div gives all ones; idiv the largest quotient, or the most negative but
 * one (0x8001, 0x80000001; 0x7f81 in ax for a byte) when the divisor and
 * the dividend's top half differ in sign, and the remainder the largest;
 * then on after the instruction. */
static int div_fixup(CONTEXT *c)
{
    const uint8_t *p = (const uint8_t *)(uintptr_t)c->Eip;
    uint32_t len = 0, word = 0, byte, mod, reg, rm, v, neg, ea = 0, have_ea = 0;

    if (*p == 0x66) {
        word = 1;
        p++;
        len = 1;
    }
    if ((p[0] & 0xfe) != 0xf6)
        return 0;
    byte = !(p[0] & 1);
    mod = p[1] >> 6;
    reg = (p[1] >> 3) & 7;
    rm = p[1] & 7;
    if (reg != 6 && reg != 7)
        return 0;
    len += 2;
    if (mod != 3) {
        const uint8_t *q = p + 2;

        have_ea = 1;
        if (rm == 4) {
            uint32_t sib = *q++, base = sib & 7, index = (sib >> 3) & 7;

            len++;
            if (base == 5 && mod == 0) {
                ea = *(const uint32_t *)q;
                q += 4;
                len += 4;
            } else {
                ea = *reg_of(c, base);
            }
            if (index != 4)
                ea += *reg_of(c, index) << (sib >> 6);
        } else if (rm == 5 && mod == 0) {
            ea = *(const uint32_t *)q;
            q += 4;
            len += 4;
        } else {
            ea = *reg_of(c, rm);
        }
        if (mod == 1) {
            ea += (uint32_t)(int32_t)(int8_t)*q;
            len += 1;
        } else if (mod == 2) {
            ea += *(const uint32_t *)q;
            len += 4;
        }
    }
    if (byte)
        v = have_ea ? *(const uint8_t *)(uintptr_t)ea : (rm < 4 ? *reg_of(c, rm) : *reg_of(c, rm - 4) >> 8);
    else if (word)
        v = have_ea ? *(const uint16_t *)(uintptr_t)ea : *reg_of(c, rm);
    else
        v = have_ea ? *(const uint32_t *)(uintptr_t)ea : *reg_of(c, rm);
    if (reg == 6) {
        if (byte) {
            c->Eax |= 0xffff;
        } else if (word) {
            c->Eax |= 0xffff;
            c->Edx |= 0xffff;
        } else {
            c->Eax = 0xffffffffu;
            c->Edx = 0xffffffffu;
        }
    } else if (byte) {
        neg = ((int8_t)v < 0) != ((int8_t)(c->Eax >> 8) < 0);
        c->Eax = (c->Eax & 0xffff0000u) | (neg ? 0x7f81u : 0x7f7fu);
    } else if (word) {
        neg = ((int16_t)v < 0) != ((int16_t)c->Edx < 0);
        c->Eax = (c->Eax & 0xffff0000u) | (neg ? 0x8001u : 0x7fffu);
        c->Edx = (c->Edx & 0xffff0000u) | 0x7fffu;
    } else {
        neg = ((int32_t)v < 0) != ((int32_t)c->Edx < 0);
        c->Eax = neg ? 0x80000001u : 0x7fffffffu;
        c->Edx = 0x7fffffffu;
    }
    c->Eip += len;
    return 1;
}

/* A tracer for retail, for finding where the sides part: G3D_BREAK lists
 * retail addresses; each gets an int3, and when it is hit the registers go
 * to g3d_retail_trace.txt, the byte is put back for one single step, and
 * the int3 goes back after it.  Ours logs the same points from a build
 * with -DG3D_TRACE (g3d_ours_trace.txt).  Never break on the mov
 * [esp-7],0x4050607 that starts an import call's alignment: the single
 * step's exception frame overwrites the bytes it wrote below esp, and the
 * call goes out misaligned (retail then differs for the tracer's sake). */
static uint32_t break_at[32], nbreaks, stepping_from;
static uint8_t break_byte[32];
static FILE *trace_file;

static void arm_breaks(void)
{
    const char *list = getenv("G3D_BREAK");
    DWORD old;
    char *end;

    if (list == NULL)
        return;
    while (*list && nbreaks < 32) {
        uint32_t a = (uint32_t)strtoul(list, &end, 16);

        if (end == list)
            break;
        break_at[nbreaks] = a;
        VirtualProtect((void *)(uintptr_t)a, 1, PAGE_EXECUTE_READWRITE, &old);
        break_byte[nbreaks] = *(uint8_t *)(uintptr_t)a;
        *(uint8_t *)(uintptr_t)a = 0xcc;
        nbreaks++;
        list = *end ? end + 1 : end;
    }
    trace_file = fopen("g3d_retail_trace.txt", "w");
}

static int on_break(EXCEPTION_POINTERS *e)
{
    CONTEXT *c = e->ContextRecord;
    DWORD code = e->ExceptionRecord->ExceptionCode;
    uint32_t i;

    if (code == EXCEPTION_BREAKPOINT) {
        for (i = 0; i < nbreaks; i++)
            if (break_at[i] == (uint32_t)(uintptr_t)e->ExceptionRecord->ExceptionAddress)
                break;
        if (i == nbreaks)
            return 0;
        if (trace_file && cur == &retail)
            fprintf(trace_file, "%08x eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x ebp %08x\n",
                    break_at[i], (unsigned)c->Eax, (unsigned)c->Ebx, (unsigned)c->Ecx,
                    (unsigned)c->Edx, (unsigned)c->Esi, (unsigned)c->Edi, (unsigned)c->Ebp);
        /* G3D_BREAKMEM: a dword of retail's image (an address in it) too */
        if (trace_file && cur == &retail && getenv("G3D_BREAKMEM")) {
            uint32_t at = (uint32_t)strtoul(getenv("G3D_BREAKMEM"), NULL, 16);

            fprintf(trace_file, "  mem %08x\n", *(uint32_t *)(uintptr_t)at);
        }
        /* G3D_BREAKFRAME: the 0x60 bytes from ebp too */
        if (trace_file && cur == &retail && getenv("G3D_BREAKFRAME")) {
            uint32_t k;

            fprintf(trace_file, "  frame:");
            for (k = 0; k < 0x60; k += 2)
                fprintf(trace_file, "%s%04x", k % 16 ? " " : "\n   +", *(uint16_t *)(uintptr_t)(c->Ebp + k));
            fprintf(trace_file, "\n");
        }
        *(uint8_t *)(uintptr_t)break_at[i] = break_byte[i];
        c->Eip = break_at[i];
        c->EFlags |= 0x100;
        stepping_from = break_at[i];
        return 1;
    }
    if (code == EXCEPTION_SINGLE_STEP && stepping_from) {
        *(uint8_t *)(uintptr_t)stepping_from = 0xcc;
        stepping_from = 0;
        c->EFlags &= ~0x100u;
        return 1;
    }
    return 0;
}

static LONG WINAPI on_vectored(EXCEPTION_POINTERS *e)
{
    DWORD code = e->ExceptionRecord->ExceptionCode;

    if (nbreaks && on_break(e))
        return EXCEPTION_CONTINUE_EXECUTION;
    if (!in_g3d)
        return EXCEPTION_CONTINUE_SEARCH;
    if ((code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_INT_OVERFLOW) &&
        div_fixup(e->ContextRecord)) {
        if (counting)
            cover_divfix++;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_ILLEGAL_INSTRUCTION ||
        code == EXCEPTION_PRIV_INSTRUCTION || code == EXCEPTION_INT_DIVIDE_BY_ZERO ||
        code == EXCEPTION_INT_OVERFLOW || code == EXCEPTION_STACK_OVERFLOW) {
        uint8_t *at = (uint8_t *)e->ExceptionRecord->ExceptionAddress;
        const char *where = "elsewhere";

        if (at >= retail.lo && at < retail.hi)
            where = "retail";
        else if (at >= ours.lo && at < ours.hi)
            where = "ours";
        /* Where it faulted differs between the builds; that it did, and
         * the kind, does not. */
        put(" FAULT(%#lx)", code);
        if (getenv("G3D_VERBOSE"))
            printf("scenario %u op %u: %s faulted (%#lx) %s at %p\n", scenario, op_number,
                   cur ? cur->name : "?", code, where, (void *)at);
        if (cur == &retail && counting)
            cover_faults++;
        faulted = 1;
        e->ContextRecord->Eip = (DWORD)(uintptr_t)fault_land;
        e->ContextRecord->Esp = saved_esp - 64;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

/* ---- the host ------------------------------------------------------------------- */

#define SET_SLOT(base, off, fn) (*(void **)((base) + (off)) = (void *)(fn))

struct host_list {
    int32_t count, capacity, grow, elem_size, iterating, pending;
    uint8_t *data;
};

/* A block's size sits in the 16 bytes before it. */
static void *arena_get(uint32_t size)
{
    uint8_t *p;

    arena_used = (arena_used + 15) & ~15u;
    if (arena_used + size + 16 > ARENA_SIZE) {
        /* inside G3D, an outcome (a break that leaks a block a frame gets
         * here): the scenario ends as a fault would end it */
        if (in_g3d) {
            put(" EXHAUSTED");
            faulted = 1;
            fault_land();
        }
        printf("scenario %u: arena exhausted\n", scenario);
        exit(2);
    }
    p = arena + arena_used;
    *(uint32_t *)p = size;
    arena_used += size + 16;
    return p + 16;
}

static __attribute__((used)) int32_t STDCALL h_alloc(int32_t fl, uint32_t size, void **out, int32_t zero)
{
    void *p;

    if (size > 0x400000) {
        put(" alloc(%d,%#x)=-1", fl, size);
        return -1;
    }
    p = arena_get(size);
    memset(p, zero ? 0 : 0xa5, size);
    put(" alloc(%d,%#x,%d,", fl, size, zero);
    put_ptr((uint32_t)(uintptr_t)out);
    put(")=");
    put_ptr((uint32_t)(uintptr_t)p);
    *out = p;
    return 0;
}

static __attribute__((used)) int32_t STDCALL h_realloc(int32_t fl, uint32_t size, void **pp)
{
    uint8_t *old = *pp, *p;
    uint32_t n;

    if (size > 0x400000) {
        put(" realloc(%d,%#x)=-1", fl, size);
        return -1;
    }
    p = arena_get(size);
    memset(p, 0xa5, size);
    if (old) {
        n = *(uint32_t *)(old - 16);
        memcpy(p, old, n < size ? n : size);
        memset(old, 0xdd, n);
    }
    put(" realloc(%d,%#x)=", fl, size);
    put_ptr((uint32_t)(uintptr_t)p);
    *pp = p;
    return 0;
}

static __attribute__((used)) int32_t STDCALL h_free(void **pp)
{
    put(" free(");
    put_ptr((uint32_t)(uintptr_t)pp);
    put(":");
    put_ptr((uint32_t)(uintptr_t)*pp);
    put(")");
    if (*pp != NULL) {
        uint8_t *p = *pp;
        uint32_t size = *(uint32_t *)(p - 16);

        /* a block the arena did not give, or whose size before it has been
         * written over, is reported, not poisoned: poisoning it once
         * wiped a transcript */
        if (p < arena + 16 || p >= arena + ARENA_SIZE || size > (uint32_t)(arena + ARENA_SIZE - p))
            put(" BADFREE");
        else
            memset(p, 0xdd, size);
    }
    *pp = NULL;
    return 0;
}

static __attribute__((used)) void *STDCALL h_list_add(struct host_list *l)
{
    uint8_t *e;

    if (l->count >= l->capacity) {
        uint8_t *d;
        int32_t cap = l->capacity + (l->grow > 0 ? l->grow : 1);

        d = arena_get((uint32_t)(cap * l->elem_size));
        if (l->data) {
            memcpy(d, l->data, (size_t)(l->count * l->elem_size));
            memset(l->data, 0xdd, (size_t)(l->capacity * l->elem_size));
        }
        l->data = d;
        l->capacity = cap;
    }
    e = l->data + l->count * l->elem_size;
    memset(e, 0, (size_t)l->elem_size);
    l->count++;
    put(" listadd(");
    put_ptr((uint32_t)(uintptr_t)l);
    put(")=");
    put_ptr((uint32_t)(uintptr_t)e);
    return e;
}

static __attribute__((used)) int32_t STDCALL h_list_free(struct host_list *l)
{
    put(" listfree(");
    put_ptr((uint32_t)(uintptr_t)l);
    put(")");
    l->data = NULL;
    return 0;
}

static __attribute__((used)) void STDCALL h_list_remove(struct host_list *l, void *elem)
{
    uint32_t i = (uint32_t)((uint8_t *)elem - l->data) / (uint32_t)l->elem_size;

    put(" listremove(");
    put_ptr((uint32_t)(uintptr_t)l);
    put(",%u)", i);
    if ((int32_t)i < l->count) {
        memmove(l->data + i * l->elem_size, l->data + (i + 1) * l->elem_size,
                (size_t)((l->count - (int32_t)i - 1) * l->elem_size));
        l->count--;
    }
}

static __attribute__((used)) int32_t STDCALL h_list_clear(struct host_list *l)
{
    put(" listclear(");
    put_ptr((uint32_t)(uintptr_t)l);
    put(")");
    l->count = 0;
    return 0;
}

static int32_t STDCALL h_unexpected0(void)
{
    put(" HOST?");
    return 0;
}

/* ---- CHAIN and HG2D ---------------------------------------------------------------- */

static uint32_t callback_name(uint32_t cb)
{
    uint32_t i;

    for (i = 0; i < cur->ncallbacks; i++)
        if (cur->callbacks[i] == cb)
            return i;
    if (cur->ncallbacks < 32)
        cur->callbacks[cur->ncallbacks++] = cb;
    return i;
}

static __attribute__((used)) int32_t STDCALL chain_add(uint32_t list, uint32_t cb)
{
    uint32_t i = callback_name(cb);

    put(" chainadd(%#x,cb%u)", list, i);
    if (i < 32)
        cur->callback_list[i] = list;
    return 0;
}

static __attribute__((used)) int32_t STDCALL chain_remove(uint32_t list, uint32_t cb)
{
    uint32_t i = callback_name(cb);

    put(" chainremove(%#x,cb%u)", list, i);
    if (i < 32)
        cur->callback_list[i] = 0;
    return 0;
}

static __attribute__((used)) int32_t STDCALL chain_send(uint32_t list, uint32_t a, uint32_t b)
{
    put(" chainsend(%#x,%#x,%#x)", list, a, b);
    return 0;
}

static __attribute__((used)) int32_t STDCALL hg2d_unload(uint32_t tex, uint32_t zero)
{
    put(" unload(%#x,%u)", tex, zero);
    return 0;
}

/* The drawing calls, logged with every argument; a surface or record as
 * its place in the harness's window record. */
static int32_t STDCALL __attribute__((used)) hg2d_point(uint32_t surf, uint32_t x, uint32_t y,
                                                        uint32_t z)
{
    put(" point(");
    put_ptr(surf);
    /* HG2D tests GLOBAL +0x127e's low byte here (0x20731406) */
    put(",%#x,%#x,%#x%s)", x, y, z, global[0x127e] ? "" : ",plain");
    if (counting) cover_drawn[0]++;
    return 0;
}

static int32_t STDCALL __attribute__((used)) hg2d_line(uint32_t surf, uint32_t x1, uint32_t y1,
                                                       uint32_t x2, uint32_t y2)
{
    put(" line(");
    put_ptr(surf);
    put(",%#x,%#x,%#x,%#x)", x1, y1, x2, y2);
    if (counting) cover_drawn[1]++;
    return 0;
}

/* The closes log GLOBAL +0xc90, the drawing mode HG2D reads as it fills. */
static int32_t STDCALL __attribute__((used)) hg2d_polygon(uint32_t surf)
{
    put(" polygon(");
    put_ptr(surf);
    put(",mode %x", *(uint16_t *)(global + 0xc90));
    put(")");
    if (counting) cover_drawn[2]++;
    return 0;
}

static int32_t STDCALL __attribute__((used)) hg2d_vertex(uint32_t rec, uint32_t x, uint32_t y,
                                                         uint32_t w)
{
    /* HG2D counts the polygon's vertices in GLOBAL +0x2f0 (0x20732b09);
     * G3D's close draws only when the count survives its decrement */
    (*(uint32_t *)(global + 0x2f0))++;
    put(" v(");
    put_ptr(rec);
    put(",%#x,%#x,%#x)", x, y, w);
    if (counting) cover_drawn[3]++;
    return 0;
}

/* +0x74 and +0x78: the shaded polygon's vertex (its shade a word: retail
 * pushes it as one) and its close.  +0x74 counts the vertices in GLOBAL
 * +0x2f0 as +0x44 does (0x207853da); neither keeps eax, ecx, edx. */
static int32_t STDCALL __attribute__((used)) hg2d_shaded_vertex(uint32_t rec, uint32_t x,
                                                                uint32_t y, uint32_t w,
                                                                uint32_t shade)
{
    (*(uint32_t *)(global + 0x2f0))++;
    put(" sv(");
    put_ptr(rec);
    put(",%#x,%#x,%#x,%#x)", x, y, w, shade & 0xffff);
    if (counting) cover_drawn[4]++;
    return 0;
}

static int32_t STDCALL __attribute__((used)) hg2d_shaded_polygon(uint32_t surf)
{
    put(" spolygon(");
    put_ptr(surf);
    put(",mode %x", *(uint16_t *)(global + 0xc90));
    put(")");
    if (counting) cover_drawn[5]++;
    return 0;
}

/* +0x48 and +0x4c: the textured polygon's vertex (u, v as 16.16) and its
 * close; +0x48 counts the vertices in GLOBAL +0x2f0 (0x20787ac0). */
static int32_t STDCALL __attribute__((used)) hg2d_textured_vertex(uint32_t rec, uint32_t x,
                                                                  uint32_t y, uint32_t w,
                                                                  uint32_t u, uint32_t v)
{
    (*(uint32_t *)(global + 0x2f0))++;
    put(" tv(");
    put_ptr(rec);
    put(",%#x,%#x,%#x,%#x,%#x)", x, y, w, u, v);
    if (counting) cover_drawn[6]++;
    return 0;
}

static int32_t STDCALL __attribute__((used)) hg2d_textured_polygon(uint32_t surf)
{
    put(" tpolygon(");
    put_ptr(surf);
    put(",mode %x", *(uint16_t *)(global + 0xc90));
    put(")");
    if (counting) cover_drawn[7]++;
    return 0;
}

/* +0x50 and +0x54: the shaded textured polygon's vertex (u, v and the
 * shade as 16.16) and its close; +0x50 counts the vertices in GLOBAL
 * +0x2f0 (0x20788717, or through +0x44 with GLOBAL +0xcb6 clear). */
static int32_t STDCALL __attribute__((used)) hg2d_st_vertex(uint32_t rec, uint32_t x,
                                                            uint32_t y, uint32_t w,
                                                            uint32_t u, uint32_t v,
                                                            uint32_t shade)
{
    (*(uint32_t *)(global + 0x2f0))++;
    put(" stv(");
    put_ptr(rec);
    put(",%#x,%#x,%#x,%#x,%#x,%#x)", x, y, w, u, v, shade);
    if (counting) cover_drawn[8]++;
    return 0;
}

static int32_t STDCALL __attribute__((used)) hg2d_st_polygon(uint32_t surf)
{
    put(" stpolygon(");
    put_ptr(surf);
    put(",mode %x", *(uint16_t *)(global + 0xc90));
    put(")");
    if (counting) cover_drawn[9]++;
    return 0;
}

/* +0x28: a point with a value -- the variable's address and a word (pushed
 * as one). */
static int32_t STDCALL __attribute__((used)) hg2d_value_point(uint32_t surf, uint32_t x,
                                                              uint32_t y, uint32_t z,
                                                              uint32_t var, uint32_t word)
{
    put(" vpoint(");
    put_ptr(surf);
    put(",%#x,%#x,%#x,", x, y, z);
    put_ptr(var);
    put(",%#x)", word & 0xffff);
    return 0;
}

/* +0xa8: a texture loaded by name (13 bytes), context and kind: a handle,
 * or 0 for one that will not load. */
static int32_t STDCALL __attribute__((used)) hg2d_load_texture(const char *name, uint32_t context,
                                                               uint32_t kind)
{
    uint32_t h = 0x811c9dc5u, i;

    put(" load(%.13s,", name);
    put_ptr(context);
    put(",%#x)", kind);
    for (i = 0; i < 13; i++)
        h = (h ^ (uint8_t)name[i]) * 0x01000193u;
    return (h & 7) == 0 ? 0 : (int32_t)(0x2000 + (h & 0xfff));
}

/* +0x84: a light, a size at x, y (each pushed as a word). */
static int32_t STDCALL __attribute__((used)) hg2d_light(uint32_t rec, uint32_t size, uint32_t x,
                                                        uint32_t y)
{
    put(" light(");
    put_ptr(rec);
    put(",%#x,%#x,%#x)", size & 0xffff, x & 0xffff, y & 0xffff);
    return 0;
}

/* WEATHERM +0x28: a weather effect record of eight bytes from scenery. */
static int32_t STDCALL __attribute__((used)) weather_effect(const uint8_t *rec)
{
    uint32_t i;

    put(" weather(");
    put_ptr((uint32_t)(uintptr_t)rec);
    for (i = 0; i < 8; i++)
        put("%s%02x", i ? "" : ",", rec[i]);
    put(")");
    return 0;
}

/* +0x70: a colour (a word, with a word of flags) to its ramp, a dword
 * through `out`. */
static int32_t STDCALL __attribute__((used)) hg2d_ramp(uint32_t colour, uint32_t flags,
                                                       uint32_t *out)
{
    uint16_t c = (uint16_t)colour;

    put(" ramp(%#x,%#x,", c, flags & 0xffff);
    put_ptr((uint32_t)(uintptr_t)out);
    put(")");
    *out = ((uint32_t)(uint16_t)(c * 0x9e37u + 0x101) << 16) | (uint16_t)(c ^ 0x5a5a);
    return 0;
}

/* +0x88: a colour word to the one HG2D draws with, through `out`: the low
 * byte kept, the high byte through a palette table (0x2073263b).  Only a
 * word is written, and only the word of the argument read (retail pushes
 * it as one). */
static int32_t STDCALL __attribute__((used)) hg2d_colour(uint32_t colour, uint16_t *out)
{
    uint16_t c = (uint16_t)colour;

    put(" colour(%#x,", c);
    put_ptr((uint32_t)(uintptr_t)out);
    put(")");
    *out = (uint16_t)((c & 0xff) | (((c >> 8) * 7 + 3) & 0xff) << 8);
    return 0;
}

/* Every HG2D slot not modelled yet logs which one it was. */
#define HG2D_SLOTS 0x30
static uint32_t hg2d_slot_called;
#define HG2D_UNMODELLED(n) \
    static int32_t STDCALL hg2d_##n(void) { put(" HG2D+%#x?", n * 4); return 0; }
HG2D_UNMODELLED(0)

/* Every stub returns through a wrapper that leaves ecx and edx as constants
 * of the slot's own: G3D passes on what an import leaves in them, and what
 * a C stub leaves there depends on the harness, not on anything G3D does.
 * The wrapper re-pushes the stub's n arguments and calls it (stdcall). */
#define WRAP(name, fn, n, bytes, tag)                                        \
    void name(void);                                                         \
    __asm__(".text\n_" #name ":\n\t"                                         \
            ".rept " #n "\n\tpushl " #bytes "(%esp)\n\t.endr\n\t"            \
            "call _" #fn "@" #bytes "\n\t"                                   \
            "movl $0x5ec00000+" #tag ", %ecx\n\t"                            \
            "movl $0x5ed00000+" #tag ", %edx\n\t"                            \
            "ret $" #bytes "\n")

WRAP(w_alloc, h_alloc, 4, 16, 0x20c);
WRAP(w_realloc, h_realloc, 3, 12, 0x210);
WRAP(w_free, h_free, 1, 4, 0x214);
WRAP(w_list_add, h_list_add, 1, 4, 0x2f8);
WRAP(w_list_free, h_list_free, 1, 4, 0x2fc);
WRAP(w_list_remove, h_list_remove, 2, 8, 0x300);
WRAP(w_list_clear, h_list_clear, 1, 4, 0x304);
WRAP(w_chain_add, chain_add, 2, 8, 0x418);
WRAP(w_chain_remove, chain_remove, 2, 8, 0x41c);
WRAP(w_chain_send, chain_send, 3, 12, 0x420);
WRAP(w_unload, hg2d_unload, 2, 8, 0xdb0);
/* HG2D's line, polygon and vertex calls push and pop eax, ecx and edx
 * (0x20732f2e, 0x2073269d, 0x20732aab): their wrappers keep them too. */
#define WRAP_KEEP(name, fn, n, bytes)                                         \
    void name(void);                                                         \
    __asm__(".text\n_" #name ":\n\t"                                         \
            "pushl %eax\n\tpushl %ecx\n\tpushl %edx\n\t"                     \
            ".rept " #n "\n\tpushl " #bytes "+12(%esp)\n\t.endr\n\t"         \
            "call _" #fn "@" #bytes "\n\t"                                   \
            "popl %edx\n\tpopl %ecx\n\tpopl %eax\n\t"                        \
            "ret $" #bytes "\n")

WRAP(w_point, hg2d_point, 4, 16, 0xd24);
WRAP_KEEP(w_line, hg2d_line, 5, 20);
WRAP_KEEP(w_polygon, hg2d_polygon, 1, 4);
WRAP_KEEP(w_vertex, hg2d_vertex, 4, 16);
WRAP(w_colour, hg2d_colour, 2, 8, 0xd88);
WRAP(w_shaded_vertex, hg2d_shaded_vertex, 5, 20, 0xd74);
WRAP(w_ramp, hg2d_ramp, 3, 12, 0xd70);
WRAP(w_textured_vertex, hg2d_textured_vertex, 6, 24, 0xd48);
WRAP(w_textured_polygon, hg2d_textured_polygon, 1, 4, 0xd4c);
WRAP(w_shaded_polygon, hg2d_shaded_polygon, 1, 4, 0xd78);
WRAP(w_st_vertex, hg2d_st_vertex, 7, 28, 0xd50);
WRAP(w_st_polygon, hg2d_st_polygon, 1, 4, 0xd54);
WRAP(w_weather_effect, weather_effect, 1, 4, 0x1b28);
WRAP(w_value_point, hg2d_value_point, 6, 24, 0xd28);
WRAP(w_light, hg2d_light, 4, 16, 0xd84);
WRAP(w_load_texture, hg2d_load_texture, 3, 12, 0xda8);

/* FE +0x3c: the object (here a library program) whose 16-byte id is at
 * id: -1 with *got its size when size will not hold it, else copied to
 * buf, *got its size, 1; 0 for none.  buf and got may be on the stack. */
static int32_t STDCALL __attribute__((used)) fe_object(const uint32_t *id, uint8_t *buf,
                                                       uint32_t more, uint32_t size, uint32_t *got)
{
    uint32_t k, want[4], len;

    put(" object(%08x%08x%08x%08x,%u,%#x)", id[0], id[1], id[2], id[3], more & 0xffff, size);
    for (k = 0; k < NLIBRARIES; k++) {
        library_id(k, want);
        if (memcmp(want, id, 16) == 0)
            break;
    }
    if (k == NLIBRARIES)
        return 0;
    len = library_length[k];
    *got = len;
    if (size < len)
        return -1;
    put("=");
    put_ptr((uint32_t)(uintptr_t)buf);
    memcpy(buf, libraries + 0x100 * k, len);
    return 1;
}
WRAP(w_fe_object, fe_object, 5, 20, 0x123c);

static int32_t STDCALL __attribute__((used)) h_busy(uint32_t on)
{
    put(" busy(%u)", on);
    return 0;
}
WRAP(w_busy, h_busy, 1, 4, 0x250);

/* FE's scene stream (+0x18): the next piece into dst when it fits (-1
 * when it does not), its size through got and a word of its through x; 0
 * after the last, the stream starting over. */
static int32_t STDCALL __attribute__((used)) fe_scene(uint8_t *dst, uint32_t size, uint32_t *got,
                                                      uint32_t *x)
{
    uint32_t i = scene_next_piece;

    put(" scene(");
    put_ptr((uint32_t)(uintptr_t)dst);
    put(",%#x)", size);
    if (i >= nscene) {
        scene_next_piece = 0;
        return 0;
    }
    if (scene_piece_len[i] > size)
        return -1;
    memcpy(dst, scene_pieces + scene_piece_at[i], scene_piece_len[i]);
    *got = scene_piece_len[i];
    *x = 0x10000 * i + 0x1234;
    scene_next_piece = i + 1;
    put("=%u", i);
    return 1;
}
WRAP(w_fe_scene, fe_scene, 4, 16, 0x1218);

/* +0x20: the search's next record (kind 0 starts over), its address and
 * size; 0 at the end. */
static int32_t STDCALL __attribute__((used)) fe_next(uint32_t kind, uint32_t *out, uint32_t *len)
{
    uint32_t i;

    if ((kind & 0xffff) == 0)
        scene_next_record = 0;
    i = scene_next_record;
    put(" next(%u)", kind & 0xffff);
    if (i >= nscene_records)
        return 0;
    *out = (uint32_t)(uintptr_t)(scene_records + scene_record_at[i]);
    *len = scene_record_len[i];
    scene_next_record = i + 1;
    return 1;
}
WRAP(w_fe_next, fe_next, 3, 12, 0x1220);

static int32_t STDCALL __attribute__((used)) fe_reset(uint32_t which)
{
    put(" fereset(%u)", which & 0xffff);
    scene_next_piece = 0;
    return 0;
}
WRAP(w_fe_reset, fe_reset, 1, 4, 0x1244);

static int32_t STDCALL __attribute__((used)) fe_level(uint32_t level)
{
    put(" level(%u)", level & 0xffff);
    return 0;
}
WRAP(w_fe_level, fe_level, 1, 4, 0x1248);

/* +0x54: the box radius round the position (48-bit latitude at +4,
 * longitude at +0xc): north, south, east, west. */
static int32_t STDCALL __attribute__((used)) fe_search(const uint8_t *pos, uint32_t radius,
                                                       uint32_t *box)
{
    int32_t lat = (int32_t)r32(pos + 4), lon = (int32_t)r32(pos + 0xc);

    put(" search(%#x)", radius);
    box[0] = (uint32_t)(lat + (int32_t)radius);
    box[1] = (uint32_t)(lat - (int32_t)radius);
    box[2] = (uint32_t)(lon + (int32_t)radius);
    box[3] = (uint32_t)(lon - (int32_t)radius);
    return 0;
}
WRAP(w_fe_search, fe_search, 3, 12, 0x1254);

/* +0x60/+0x68: a band of a position at a level; +0x64/+0x6c the band's
 * edge back as a 48-bit position (+2 the fraction, +4 the integer). */
static int32_t STDCALL __attribute__((used)) fe_band(const uint8_t *p, uint32_t level)
{
    return (int32_t)((r32(p) >> (8 + (level & 7))) & 0x3fff);
}
WRAP(w_fe_band, fe_band, 2, 8, 0x1260);

static int32_t STDCALL __attribute__((used)) fe_band_edge(uint32_t band, uint32_t level, uint8_t *out)
{
    w16(out + 2, (uint16_t)(band * 0x9e37));
    w32(out + 4, (band & 0xffff) << (8 + (level & 7)));
    return 0;
}
WRAP(w_fe_band_edge, fe_band_edge, 3, 12, 0x1264);

/* +0x68: a texture by name with the context, 1 when it loaded. */
static int32_t STDCALL __attribute__((used)) hg2d_named_texture(const char *name, uint32_t context)
{
    uint32_t h = 0x811c9dc5u, i;

    put(" named(%.13s,", name);
    put_ptr(context);
    put(")");
    for (i = 0; name[i] && i < 13; i++)
        h = (h ^ (uint8_t)name[i]) * 0x01000193u;
    return (h & 3) != 0;
}
WRAP(w_named_texture, hg2d_named_texture, 2, 8, 0xd68);

/* The host's string services are its own code, copied (0x40ef40 strlen,
 * 0x40ee70 strcpy) or, for +0x2c0's _strcmpi, the CD MSVCRT's C-locale
 * loop (0x78014b2f): what they leave in ecx and edx is theirs.  Each logs
 * its arguments first, every register kept round the logging. */
static void STDCALL __attribute__((used)) log_string(uint32_t which, const char *a, const char *b)
{
    static const char *const name[3] = { "strlen", "strcpy", "strcmpi" };

    put(" %s(", name[which]);
    put_ptr((uint32_t)(uintptr_t)a);
    if (which == 0) {
        put(":%.16s)", a);
        return;
    }
    put(",");
    put_ptr((uint32_t)(uintptr_t)b);
    put(":%.16s)", b);
}

void w_strlen(void), w_strcpy(void), w_strcmpi(void);
__asm__(".text\n_w_strlen:\n\t"
        "pushal\n\tpushl $0\n\tpushl 40(%esp)\n\tpushl $0\n\tcall _log_string@12\n\tpopal\n\t"
        "pushl %edi\n\tmovl 8(%esp), %edi\n\ttestl %edi, %edi\n\tjne 1f\n\t"
        "xorl %eax, %eax\n\tpopl %edi\n\tret $4\n"
        "1:\n\torl $-1, %ecx\n\txorl %eax, %eax\n\trepnz scasb\n\tnotl %ecx\n\tdecl %ecx\n\t"
        "popl %edi\n\tmovl %ecx, %eax\n\tret $4\n"
        "_w_strcpy:\n\t"
        "pushal\n\tpushl 40(%esp)\n\tpushl 40(%esp)\n\tpushl $1\n\tcall _log_string@12\n\tpopal\n\t"
        "pushl %esi\n\tpushl %edi\n\tmovl 16(%esp), %edi\n\torl $-1, %ecx\n\txorl %eax, %eax\n\t"
        "repnz scasb\n\tnotl %ecx\n\tsubl %ecx, %edi\n\tmovl %edi, %esi\n\tmovl 12(%esp), %edi\n\t"
        "movl %ecx, %eax\n\tmovl %edi, %edx\n\tshrl $2, %ecx\n\trep movsl\n\tmovl %eax, %ecx\n\t"
        "movl %edx, %eax\n\tandl $3, %ecx\n\trep movsb\n\tpopl %edi\n\tpopl %esi\n\tret $8\n"
        "_w_strcmpi:\n\t"
        "pushal\n\tpushl 40(%esp)\n\tpushl 40(%esp)\n\tpushl $2\n\tcall _log_string@12\n\tpopal\n\t"
        "pushl %ebp\n\tmovl %esp, %ebp\n\tpushl %edi\n\tpushl %esi\n\tpushl %ebx\n\t"
        "movl 12(%ebp), %esi\n\tmovl 8(%ebp), %edi\n\tmovb $0xff, %al\n"
        "1:\n\torb %al, %al\n\tje 2f\n\tmovb (%esi), %al\n\tincl %esi\n\tmovb (%edi), %ah\n\tincl %edi\n\t"
        "cmpb %al, %ah\n\tje 1b\n\tsubb $0x41, %al\n\tcmpb $0x1a, %al\n\tsbbb %cl, %cl\n\t"
        "andb $0x20, %cl\n\taddb %cl, %al\n\taddb $0x41, %al\n\txchgb %ah, %al\n\tsubb $0x41, %al\n\t"
        "cmpb $0x1a, %al\n\tsbbb %cl, %cl\n\tandb $0x20, %cl\n\taddb %cl, %al\n\taddb $0x41, %al\n\t"
        "cmpb %ah, %al\n\tje 1b\n\tsbbb %al, %al\n\tsbbb $0xff, %al\n"
        "2:\n\tmovsbl %al, %eax\n\tpopl %ebx\n\tpopl %esi\n\tpopl %edi\n\tleave\n\tret $8\n");

static void build_stubs(void)
{
    uint32_t i;

    for (i = 0; i < sizeof host; i += 4)
        SET_SLOT(host, i, h_unexpected0);
    SET_SLOT(host, 0x20c, w_alloc);
    SET_SLOT(host, 0x210, w_realloc);
    SET_SLOT(host, 0x214, w_free);
    SET_SLOT(host, 0x2a8, w_strcpy);
    SET_SLOT(host, 0x2b8, w_strlen);
    SET_SLOT(host, 0x2c0, w_strcmpi);
    SET_SLOT(host, 0x2f8, w_list_add);
    SET_SLOT(host, 0x2fc, w_list_free);
    SET_SLOT(host, 0x300, w_list_remove);
    SET_SLOT(host, 0x304, w_list_clear);
    *(uint32_t *)chain = 4;
    SET_SLOT(chain, 0x18, w_chain_add);
    SET_SLOT(chain, 0x1c, w_chain_remove);
    SET_SLOT(chain, 0x20, w_chain_send);
    *(uint32_t *)hg2d = 13;
    for (i = 4; i < sizeof hg2d; i += 4)
        SET_SLOT(hg2d, i, hg2d_0);
    SET_SLOT(hg2d, 0xb0, w_unload);
    SET_SLOT(hg2d, 0x24, w_point);
    SET_SLOT(hg2d, 0x38, w_line);
    SET_SLOT(hg2d, 0x40, w_polygon);
    SET_SLOT(hg2d, 0x44, w_vertex);
    SET_SLOT(hg2d, 0x88, w_colour);
    SET_SLOT(hg2d, 0x74, w_shaded_vertex);
    SET_SLOT(hg2d, 0x70, w_ramp);
    SET_SLOT(hg2d, 0x48, w_textured_vertex);
    SET_SLOT(hg2d, 0x4c, w_textured_polygon);
    SET_SLOT(hg2d, 0x78, w_shaded_polygon);
    SET_SLOT(hg2d, 0x50, w_st_vertex);
    SET_SLOT(hg2d, 0x54, w_st_polygon);
    SET_SLOT(hg2d, 0x28, w_value_point);
    SET_SLOT(hg2d, 0x84, w_light);
    SET_SLOT(hg2d, 0xa8, w_load_texture);
    SET_SLOT(hg2d, 0x68, w_named_texture);
    SET_SLOT(fe, 0x3c, w_fe_object);
    SET_SLOT(fe, 0x18, w_fe_scene);
    SET_SLOT(fe, 0x20, w_fe_next);
    SET_SLOT(fe, 0x44, w_fe_reset);
    SET_SLOT(fe, 0x48, w_fe_level);
    SET_SLOT(fe, 0x54, w_fe_search);
    SET_SLOT(fe, 0x60, w_fe_band);
    SET_SLOT(fe, 0x64, w_fe_band_edge);
    SET_SLOT(fe, 0x68, w_fe_band);
    SET_SLOT(fe, 0x6c, w_fe_band_edge);
    SET_SLOT(host, 0x50, w_busy);
    *(uint32_t *)weatherm = 27;
    SET_SLOT(weatherm, 0x28, w_weather_effect);
    (void)hg2d_slot_called;
}

/* Retail UTIL, shared by the sides: G3D asks it only for arithmetic
 * (+0x3c, atan2), which reads nothing but its own tables. */
static uint8_t *util_link;

static void load_util(void)
{
    HMODULE module = LoadLibraryA("UTIL_retail.dll");
    struct import *im;

    if (module == NULL) {
        printf("cannot load UTIL_retail.dll (%lu)\n", GetLastError());
        exit(2);
    }
    util_link = (uint8_t *)GetProcAddress(module, "Linkage");
    im = (struct import *)GetProcAddress(module, "ImportTable");
    if (util_link == NULL || *(uint32_t *)util_link != 20 || im == NULL) {
        printf("UTIL_retail.dll: wrong module\n");
        exit(2);
    }
    for (; im->id; im++) {
        switch (im->id) {
        case 1:  im->link = host; break;
        case 2:  im->link = global; break;
        case 17: im->link = numeric; break;
        default: printf("UTIL_retail.dll: unexpected import %u\n", im->id); exit(2);
        }
    }
}

/* Retail WINDOW, shared too: G3D asks it only for +0x2c, the matrix for
 * three angles, which reads UTIL and its own scratch.  Its other imports
 * get an empty table. */
static uint8_t *window_link;
static uint8_t empty_link[0x400];

static void load_window(void)
{
    HMODULE module = LoadLibraryA("WINDOW_retail.dll");
    struct import *im;

    if (module == NULL) {
        printf("cannot load WINDOW_retail.dll (%lu)\n", GetLastError());
        exit(2);
    }
    window_link = (uint8_t *)GetProcAddress(module, "Linkage");
    im = (struct import *)GetProcAddress(module, "ImportTable");
    if (window_link == NULL || *(uint32_t *)window_link != 10 || im == NULL) {
        printf("WINDOW_retail.dll: wrong module\n");
        exit(2);
    }
    for (; im->id; im++) {
        switch (im->id) {
        case 1:  im->link = host; break;
        case 2:  im->link = global; break;
        case 20: im->link = util_link; break;
        default: im->link = empty_link; break;
        }
    }
}

/* ---- the sides ------------------------------------------------------------------- */

static void load_side(struct side *s, const char *path, const char *name)
{
    struct import *im;
    IMAGE_DOS_HEADER *dos;
    IMAGE_NT_HEADERS *nt;
    uint32_t i;

    memset(s, 0, sizeof *s);
    s->name = name;
    s->transcript = malloc(TRANSCRIPT_SIZE);
    s->snap = malloc(sizeof(struct snapshot) * (MAX_OPS + 8));
    for (i = 0; i < MAX_OPS + 8; i++)
        s->snap[i].arena = malloc(ARENA_SIZE);
    s->module = LoadLibraryA(path);
    if (s->module == NULL) { printf("cannot load %s (%lu)\n", path, GetLastError()); exit(2); }
    s->imports = (struct import *)GetProcAddress(s->module, "ImportTable");
    s->link = (uint8_t *)GetProcAddress(s->module, "Linkage");
    if (s->imports == NULL || s->link == NULL || *(uint32_t *)s->link != 14) {
        printf("%s: not G3D\n", path);
        exit(2);
    }
    s->image = (uint8_t *)s->imports;
    if (s->link != s->image + LINKAGE) {
        printf("%s: Linkage is not ImportTable+0x58\n", path);
        exit(2);
    }
    dos = (IMAGE_DOS_HEADER *)s->module;
    nt = (IMAGE_NT_HEADERS *)((uint8_t *)s->module + dos->e_lfanew);
    s->lo = (uint8_t *)s->module;
    s->hi = s->lo + nt->OptionalHeader.SizeOfImage;
    for (im = s->imports; im->id; im++) {
        switch (im->id) {
        case 1:  im->link = host; break;
        case 2:  im->link = global; break;
        case 4:  im->link = chain; break;
        case 10: im->link = window_link; break;
        case 13: im->link = hg2d; break;
        case 17: im->link = numeric; break;
        case 18: im->link = fe; break;
        case 20: im->link = util_link; break;
        case 24: im->link = atc; break;
        case 27: im->link = weatherm; break;
        default: printf("%s: unexpected import %u\n", name, im->id); exit(2);
        }
    }
    memcpy(s->pristine, s->image, IMAGE_SIZE);
}

/* ---- state ------------------------------------------------------------------------ */

static void snapshot(void)
{
    struct snapshot *t;

    if (cur->nsnap >= MAX_OPS + 8)
        return;
    t = &cur->snap[cur->nsnap++];
    memcpy(t->image, cur->image, IMAGE_SIZE);
    memcpy(t->global, global, GLOBAL_SIZE);
    t->arena_used = arena_used;
    memcpy(t->arena, arena, arena_used);
    t->programs_hash = fnv(programs, PROGRAM_SIZE);
    t->context_hash = fnv(context, CONTEXT_SIZE);
}

/* The first offset at which a and b differ, a dword whose two values point
 * at the same offset in their own sides' images counting as equal; n if
 * none. */
static uint32_t pair_differs(const uint8_t *a, const uint8_t *b, uint32_t n)
{
    uint32_t i = 0, j;

    while (i < n) {
        if (a[i] == b[i]) {
            i++;
            continue;
        }
        for (j = i >= 3 ? i - 3 : 0; j <= i; j++) {
            uint32_t va, vb;

            if (j + 4 > n)
                break;
            memcpy(&va, a + j, 4);
            memcpy(&vb, b + j, 4);
            if (as_offset(&retail, va) != va && as_offset(&ours, vb) != vb &&
                as_offset(&retail, va) == as_offset(&ours, vb))
                break;
        }
        if (j <= i && j + 4 <= n) {
            i = j + 4;
            continue;
        }
        return i;
    }
    return n;
}

/* The snapshots compared; prints the first difference.  Returns 0 when
 * they agree. */
static int compare_snapshots(int show)
{
    uint32_t k, at;
    char what[96];

    if (retail.nsnap != ours.nsnap) {
        if (show)
            printf("scenario %u: %u snapshots against %u\n", scenario, retail.nsnap, ours.nsnap);
        return 1;
    }
    for (k = 0; k < retail.nsnap; k++) {
        struct snapshot *a = &retail.snap[k], *b = &ours.snap[k];
        uint8_t ia[IMAGE_SIZE], ib[IMAGE_SIZE];

        memcpy(ia, a->image, IMAGE_SIZE);
        memcpy(ib, b->image, IMAGE_SIZE);
        memset(ia + LINKAGE + 4, 0, LINKAGE_END - LINKAGE - 4);
        memset(ib + LINKAGE + 4, 0, LINKAGE_END - LINKAGE - 4);
        what[0] = 0;
        if ((at = pair_differs(ia, ib, IMAGE_SIZE)) < IMAGE_SIZE)
            snprintf(what, sizeof what, "image +%#x: retail %02x ours %02x", at, ia[at], ib[at]);
        else if ((at = pair_differs(a->global, b->global, GLOBAL_SIZE)) < GLOBAL_SIZE)
            snprintf(what, sizeof what, "GLOBAL +%#x: retail %02x ours %02x", at,
                     a->global[at], b->global[at]);
        else if (a->arena_used != b->arena_used)
            snprintf(what, sizeof what, "arena used %#x against %#x", a->arena_used, b->arena_used);
        else if ((at = pair_differs(a->arena, b->arena, a->arena_used)) < a->arena_used)
            snprintf(what, sizeof what, "arena +%#x: retail %02x ours %02x", at,
                     a->arena[at], b->arena[at]);
        else if (a->programs_hash != b->programs_hash)
            snprintf(what, sizeof what, "programs");
        else if (a->context_hash != b->context_hash)
            snprintf(what, sizeof what, "the context buffer");
        if (what[0]) {
            if (show)
                printf("scenario %u: after op %u, %s\n", scenario, k, what);
            return 1;
        }
    }
    return 0;
}

static void put_regs(void)
{
    /* Raw and tagged: matching_length() pairs them across the sides. */
    put(" -> eax R%08x ebx R%08x ecx R%08x edx R%08x esi R%08x edi R%08x ebp R%08x pop %d",
        regs_out[0], regs_out[1], regs_out[2], regs_out[3], regs_out[4], regs_out[5],
        regs_out[6], (int)(esp_after - (saved_esp - 4 * call_nargs)));
}

/* Reserve the same fixed range for every rebuilt data image.
 * ImportTable moves by pages between plain, observed and mesh-C builds, and down as .text shrinks.
 * Using its exact address here shifted even retail's random stream. */
#define SEED_IMAGE_RVA 0x16000u
#define SEED_IMAGE_SPAN 0x2a000u

static uint32_t random_register_seed(void)
{
    uint32_t start = (uint32_t)(uintptr_t)ours.lo + SEED_IMAGE_RVA;
    uint32_t value;

    for (;;) {
        value = rnd();
        if (as_offset(&retail, value) == value && value - start >= SEED_IMAGE_SPAN &&
            as_offset(&ours, value) == value)  /* also protect nonstandard debug layouts */
            break;
        if (corpus_digest_active) {
            ++corpus_rejections;
            if (corpus_replay)
                printf("G3D corpus rejection: %u %s draw %u value %08x\n",
                       scenario, cur == &retail ? "retail" : "ours", corpus_draws, value);
        }
    }
    if (corpus_digest_active)
        corpus_seed_hash = corpus_hash_word(corpus_seed_hash, value);
    return value;
}

static void call_service(uint32_t slot, uint32_t nargs, ...)
{
    va_list ap;
    uint32_t i;

    va_start(ap, nargs);
    for (i = 0; i < nargs; i++)
        call_args[i] = va_arg(ap, uint32_t);
    va_end(ap);
    call_nargs = nargs;
    call_target = *(uint32_t *)(cur->link + slot);
    /* Never inside either image: a register that points into one after the
     * call was put there by G3D, and compares as an offset. */
    for (i = 0; i < 7; i++)
        regs_in[i] = random_register_seed();
    in_g3d = 1;
    if (__builtin_setjmp(fault_jb) == 0) {
        call_regs();
        put_regs();
    }
    in_g3d = 0;
}

/* The same with esi given: the services that take a record there. */
static void call_service_esi(uint32_t slot, uint32_t esi_value)
{
    uint32_t i;

    call_nargs = 0;
    call_target = *(uint32_t *)(cur->link + slot);
    for (i = 0; i < 7; i++)
        regs_in[i] = random_register_seed();
    regs_in[4] = esi_value;
    in_g3d = 1;
    if (__builtin_setjmp(fault_jb) == 0) {
        call_regs();
        put_regs();
    }
    in_g3d = 0;
}

/* ---- programs ------------------------------------------------------------------------- */

/* The variable numbers the table maps to GLOBAL (nonzero on disk) and a few
 * it does not; chosen once from retail's pristine image.  A few mapped ones
 * whose GLOBAL fields G3D does not touch are reserved for 0x5b's program
 * addresses, which nothing else may write. */
static uint16_t mapped_vars[VAR_ENTRIES], unmapped_vars[64], reserved_vars[16];
static uint32_t nmapped, nunmapped, nreserved;

static void find_variables(void)
{
    uint32_t i, v;

    for (i = 0; i < VAR_ENTRIES; i++) {
        memcpy(&v, retail.pristine + VAR_TABLE + 4 * i, 4);
        if (v != 0 && v < GLOBAL_SIZE - 8) {
            /* nothing else may map into the reserved fields: two numbers
             * can name the same field */
            if (v >= 0x400 && v < 0x5b0) {
                uint32_t k, field;

                /* one name per field: two reserved numbers on one field
                 * would share its address */
                for (k = 0; k < nreserved; k++) {
                    memcpy(&field, retail.pristine + VAR_TABLE + 4 * reserved_vars[k], 4);
                    if (field + 4 > v && v + 4 > field)
                        break;
                }
                if ((v & 3) == 0 && nreserved < 16 && k == nreserved)
                    reserved_vars[nreserved++] = (uint16_t)i;
            } else if (!(v + 2 > 0x1194 && v < 0x119c) && !(v + 2 > 0xdca && v < 0xdcc) &&
                       !(v + 4 > 0x248 && v < 0x24a) && !(v + 4 > 0xb60 && v < 0xb64) &&
                       !(v + 4 > 0xcdc && v < 0xcfa) && !(v + 4 > 0xd42 && v < 0xd44)) {
                /* not the window and view pointers the drawing reads, nor
                 * the map flag (lines depend on it, below), nor the season
                 * (0..3 in the game; a ground tile reads names by it, out
                 * of the image past that) or the detail level (0..4; 5 is
                 * the queue's crash), nor the eye, the view's matrix and
                 * +0xd42, which the steering of instructions already made
                 * (0x36's landing) has counted on */
                mapped_vars[nmapped++] = (uint16_t)i;
            }
        } else if (v == 0 && nunmapped < 64 && i % 37 == 1) {
            unmapped_vars[nunmapped++] = (uint16_t)i;
        }
    }
    if (nmapped == 0 || nunmapped == 0 || nreserved < 4) {
        printf("variable table: %u mapped, %u unmapped, %u reserved\n",
               nmapped, nunmapped, nreserved);
        exit(2);
    }
}

struct gen {
    uint8_t *p;              /* where the next instruction goes */
    uint8_t *end;
    uint32_t depth;          /* nesting of calls */
    int context;             /* a context is set on this path */
};


/* A variable operand: through the table, mapped or not.  Whether a
 * context is set depends on the path taken (a 0x89 in a skipped block never
 * runs), so with one possibly set the number is always one the table maps:
 * valid either way, and with the context an offset into its buffer. */
static uint16_t variable(const struct gen *g)
{
    if (g->context && rnd() % 2) {
        if (counting) cover_context++;
        return mapped_vars[rnd() % nmapped];
    }
    if (rnd() % 6 == 0 && nunmapped) {
        if (counting) cover_unmapped++;
        return unmapped_vars[rnd() % nunmapped];
    }
    if (counting) cover_mapped++;
    return mapped_vars[rnd() % nmapped];
}

/* Put `value` where variable v will be read: its GLOBAL field (or the
 * scratch word an unmapped one goes to) and, as a context may be set on
 * the path taken, the context buffer too.  Instructions run before it may
 * change it again; that is fine. */
static void steer(uint16_t v, uint16_t value)
{
    uint32_t field;

    memcpy(&field, retail.pristine + VAR_TABLE + 4 * v, 4);
    if (field != 0)
        w16(global + field, value);
    else
        w16(cur->image + 0xf7e0, value);
    w16(context + CONTEXT_SIZE / 2 + v, value);
    if (counting)
        cover_steered++;
}

static uint16_t small_word(void)
{
    switch (rnd() % 4) {
    case 0: return 0;
    case 1: return (uint16_t)(rnd() % 4);
    case 2: return (uint16_t)rnd();
    default: return (uint16_t)(0x8000 - rnd() % 4);
    }
}

static void emit_block(struct gen *g, uint32_t n);
/* Texture names as FS98 writes them, 8.3 in 13 bytes; 0x18 lower-cases
 * its own (CharLowerA), so some come upper. */
static const char *const texture_names[] = {
    "water   .r8", "runway  .r8", "side    .r8", "red     .r8", "side2   .r8",
    "grass   .r8", "GRASS   .R8", "Runway  .R8",
};
#define NTEXTURE_NAMES (sizeof texture_names / sizeof texture_names[0])

static const char *const named_textures[4] = { "water.r8", "runway.r8", "grass", "[@`{].r8" };
static char last_name[13];         /* 0x19's last, which it often repeats */
static int scene_is_map;           /* no lines: GLOBAL +0xdca set and the line
                                    * colour (+0x2ec) not 0x6900, or maybe not */
static int scene_dca;              /* GLOBAL +0xdca set for this program */
static int scene_plain;            /* identity matrix, x centre 0x140, +0xd42 small */
static int scene_steady;           /* identity matrix, the eye where set_scene put it */

/* A point's three words: mostly ahead of the eye (z positive), x and y
 * within the view's cone or a little past it, so some are clipped. */
static void emit_point(uint8_t *p)
{
    int32_t z = rnd() % 8 ? (int32_t)(0x10 + rnd() % 0x400) : (int16_t)rnd();
    int32_t span = z < 0 ? -z : z;
    int32_t x = rnd() % 6 ? (int32_t)(rnd() % (2 * span + 1)) - span : (int16_t)rnd();
    int32_t y = rnd() % 6 ? (int32_t)(rnd() % (2 * span + 1)) - span : (int16_t)rnd();

    if (rnd() % 4 == 0) x = x * 3 / 2;
    if (rnd() % 4 == 0) y = y * 3 / 2;
    w16(p, (uint16_t)x);
    w16(p + 2, (uint16_t)y);
    w16(p + 4, (uint16_t)z);
}

/* A normal: three 1.15 words, a unit vector more or less, or anything. */
static void emit_normal(uint8_t *p)
{
    uint32_t i, axis = rnd() % 3;

    for (i = 0; i < 3; i++)
        w16(p + 2 * i, rnd() % 4 == 0 ? (uint16_t)rnd() :
                       i == axis ? (rnd() % 2 ? 0x7fff : 0x8001) : (uint16_t)(rnd() % 0x2000 - 0x1000));
}

/* A plane's distance, around what the eye's dot product gives; a quarter
 * of the time outside the map in a steady scene, exactly at it give or
 * take one (0x206e7c4c: the high dword of normal << 16 . eye, less the
 * distance -- shifted down by the scale word 0x206f9159 when it is set). */
static uint32_t plane_distance(const uint8_t *normal)
{
    if (scene_steady && !scene_dca && rnd() % 4 == 0) {
        int64_t sum = 0;
        int32_t eye, hi, d = (int32_t)(rnd() % 3) - 1;
        uint16_t scale;
        uint32_t i;

        for (i = 0; i < 3; i++) {
            int16_t w;

            memcpy(&w, normal + 2 * i, 2);
            memcpy(&eye, global + 0xcdc + 4 * i, 4);
            sum += (int64_t)(int32_t)((uint32_t)(uint16_t)w << 16) * eye;
        }
        hi = (int32_t)((uint64_t)sum >> 32);
        memcpy(&scale, cur->image + 0x159, 2);
        if (scale == 0)
            return (uint32_t)(hi + d);
        scale &= 31;
        return (uint32_t)(((uint32_t)hi << scale) + (uint32_t)(d << scale) +
                          (rnd() % 2 ? 0 : (1u << scale) - 1));
    }
    return rnd() % 4 ? (uint32_t)((int32_t)(rnd() % 0x20000) - 0x10000) : spread();
}

/* In the map a face's side is the sun's dot product with its normal
 * (0x206e740b), negated in 32 bits (0x206e7ce5): its sign turns on a borrow
 * only when the sum is in 1..0xffff.  A quarter of the time there, the
 * normal made at right angles to the sun but for its z, set to put the sum
 * at the sun's z word. */
static void steer_map_normal(uint8_t *normal)
{
    int16_t sun[3];
    uint16_t on;
    uint32_t i;

    if (!scene_dca || rnd() % 4)
        return;
    memcpy(&on, cur->image + 0x1bd, 2);
    for (i = 0; i < 3; i++)
        memcpy(&sun[i], on ? cur->image + 0x4901 + 4 * i : global + 0xb2a + 4 * i, 2);
    if (sun[2] == 0)
        return;
    w16(normal, (uint16_t)sun[1]);
    w16(normal + 2, (uint16_t)-sun[0]);
    w16(normal + 4, sun[2] > 0 ? 1 : 0xffff);
}

/* Points 0x30..0x33 are 3:4 deep for the fast routines' ratio and 0x38..0x3f
 * are 0x27's (scenario_run seeds them all), kept from the
 * rest. */
static uint16_t point_index(void)
{
    uint16_t k = (uint16_t)(rnd() % 8 ? rnd() % 0x20 : rnd() % 0x3e8);

    return k >= 0x30 && k < 0x40 ? k + 0x10 : k;
}

/* A position packed as three (word, dword) 48-bit values -- latitude,
 * longitude, altitude, as GLOBAL +0x5b2, +0x5ba, +0x5c2 hold the eye's --
 * mostly the eye's own with the integer parts a little off, so objects
 * fall in, across and out of view; now and then anything. */
static void packed_position(uint8_t *p)
{
    static const uint32_t eye[3] = { 0x5b2, 0x5ba, 0x5c2 };
    uint32_t i, d;

    for (i = 0; i < 3; i++) {
        if (rnd() % 4 == 0) {
            w16(p + 6 * i, (uint16_t)rnd());
            w32(p + 6 * i + 2, rnd());
            continue;
        }
        memcpy(p + 6 * i, global + eye[i], 6);
        memcpy(&d, p + 6 * i + 2, 4);
        w32(p + 6 * i + 2, d + (uint32_t)((int32_t)(rnd() % 0x81) - 0x40));
    }
}

/* An object instruction (0x2f, 0x77, 0x4c, 0x83, 0x3a, 0x3c) at p, its
 * target left for the caller; its length.  Range and radius 0 for none, the
 * one-shot word 0 (the queue fills it when it draws), a scale, and a
 * packed position or a variable holding a record. */
static uint32_t emit_object(struct gen *g, uint8_t *p, uint32_t op)
{
    uint32_t len = op == 0x83 || op == 0x3a ? 0xc : op == 0x4c ? 0x10 :
                   op == 0x3c ? 0x1c : 0x20;
    uint32_t scale = rnd() % 2 ? 1u << (rnd() % 24) : rnd();

    w16(p, op);
    w16(p + 4, rnd() % 3 ? 0 : (uint16_t)rnd());
    w16(p + 6, rnd() % 3 ? 0 : rnd() % 2 ? (uint16_t)(rnd() % 0x100) : (uint16_t)rnd());
    if (op == 0x83) {
        w32(p + 8, scale);
    } else {
        w16(p + 8, 0);
        if (op == 0x3a) {
            w16(p + 0xa, variable(g));
        } else if (op == 0x3c) {
            packed_position(p + 0xa);
        } else {
            w32(p + 0xa, scale);
            if (op == 0x4c)
                w16(p + 0xe, variable(g));
            else
                packed_position(p + 0xe);
        }
    }
    return len;
}

/* A point's word on one axis as the sphere test sees it, the integer word
 * of its eye-space coordinate, worked as point_from_words() works it in a
 * steady scene: the word << 16 shifted by .data+0x159, less the eye,
 * halved, times 0x7fff >> 15, z shifted by GLOBAL +0xd42.  0x7fffffff
 * when the difference overflows (another path). */
static int32_t eye_word(uint16_t w, int axis)
{
    int32_t eye, a, rel, v;
    int64_t d;
    uint16_t d42;

    memcpy(&eye, global + 0xcdc + 4 * axis, 4);
    a = (int32_t)((uint32_t)w << 16) >> (cur->image[0x159] & 31);
    d = (int64_t)a - eye;
    if (d != (int32_t)d)
        return 0x7fffffff;
    rel = (int32_t)d >> 1;
    v = (int32_t)(((int64_t)rel * 0x7fff) >> 15);
    if (axis == 2) {
        memcpy(&d42, global + 0xd42, 2);
        v >>= d42 & 31;
    }
    return (int16_t)((uint32_t)v >> 16);
}

/* a word whose eye_word() on the axis is t, or 0x7fffffff */
static int32_t word_for(int32_t t, int axis)
{
    int32_t eye, i;

    memcpy(&eye, global + 0xcdc + 4 * axis, 4);
    for (i = -6; i <= 6; i++) {
        int32_t w = 2 * t + (eye >> 16) + i;

        if (w >= -0x8000 && w <= 0x7fff && eye_word((uint16_t)w, axis) == t)
            return w;
    }
    return 0x7fffffff;
}

/* 0x2c's point and radius (at p) put on a boundary of the sphere test --
 * x - z, z, y + z or x + z at the radius times sqrt 2 (r', as the test
 * works it) give or take one -- where its sqrt 2 and its comparisons
 * show.  0 when no word lands there. */
static int16_t radius_root2(uint16_t r, uint32_t k)
{
    uint32_t q = (uint32_t)r * k;

    return (int16_t)(((q >> 16) * 2 + ((q & 0xffff) >> 15)) & 0xffff);
}

static int steer_sphere(uint8_t *p)
{
    uint16_t r = (uint16_t)(1 + rnd() % 0x100);
    int16_t rp;
    int32_t d = (int32_t)(rnd() % 3) - 1, z, x = 0, y = 0, wx, wy, wz;
    uint32_t k = rnd() % 4, n;

    /* half the time a radius where sqrt 2's last bit shows */
    if (rnd() % 2)
        for (n = 0; n < 16; n++) {
            r = (uint16_t)(0x1000 + rnd() % 0x1a00);
            if (radius_root2(r, 0xb504) != radius_root2(r, 0xb505))
                break;
        }
    rp = radius_root2(r, 0xb504);
    /* the first test is z against the radius itself, the rest against r' */
    z = k == 1 ? -(int32_t)r + d : 0x40 + (int32_t)(rnd() % 0x1c0);
    /* y's tests come only after x's are passed, which wants z past r' */
    if (k == 2)
        z = rp + 0x40 + (int32_t)(rnd() % 0x100);
    if (k == 0)
        x = z + rp + d;
    else if (k == 2)
        y = -rp - z + d;
    else if (k == 3)
        x = -rp - z + d;
    wx = word_for(x, 0);
    wy = word_for(y, 1);
    wz = word_for(z, 2);
    if (wx == 0x7fffffff || wy == 0x7fffffff || wz == 0x7fffffff)
        return 0;
    w16(p, (uint16_t)wx);
    w16(p + 2, (uint16_t)wy);
    w16(p + 4, (uint16_t)wz);
    w16(p + 6, r);
    if (getenv("G3D_STEERLOG") && cur == &retail)
        fprintf(stderr, "steer %u: x %d y %d z %d r' %d\n", k, x, y, z, rp);
    return 1;
}

/* A drawing: a polygon (surface, start, continues, close), a line, or a
 * table point, a coloured one, a point, a reject.  The bytes after p,
 * returning the length used. */
static uint32_t emit_drawing(struct gen *g, uint8_t *p)
{
    uint32_t k, n, len = 0;

    uint32_t pick = rnd() % 18;

    /* in a steady scene a third of them rejects, steered onto the sphere's
     * boundaries */
    if (scene_steady && rnd() % 3 == 0)
        pick = 7;
    switch (pick) {
    case 17: {                                  /* a facet that keeps its plane */
        uint32_t i;

        /* At least two vertices, as 0x2a.  Its loop counts in all of ecx,
         * whose high half is what a vertex leaves there: the vertex's y,
         * which at 0x10000 or more, or below 0, walks on past the count
         * through words that are not indices to points outside the table
         * (docs/modules/g3d.md).  Its points are 0x38..0x3f, whose y stays
         * in 0..0xffff. */
        n = 2 + rnd() % 5;
        w16(p, 0x27);
        w16(p + 2, n);
        emit_normal(p + 4);
        w32(p + 10, plane_distance(p + 4));
        for (i = 0; i < n; i++)
            w16(p + 14 + 2 * i, 0x38 + rnd() % 8);
        len = 14 + 2 * n;
        if (counting) cover_emitted[0x27]++;
        break;
    }
    case 15: case 16: {                         /* a textured facet or face */
        uint32_t i, at, deep;

        n = 2 + rnd() % 5;
        if (rnd() % 2) {
            /* 0x7a, shaded, has 0x20's shape */
            w16(p, rnd() % 2 ? 0x20 : 0x7a);
            w16(p + 2, n);
            emit_normal(p + 4);
            w32(p + 10, plane_distance(p + 4));
            at = 14;
        } else {
            /* not three: retail's 0x60 triangle fast path leaves the stack
             * unbalanced and crashes (docs/modules/g3d.md); ours is fixed */
            /* 0x7b, shaded, has 0x60's shape; not four: retail's 0x7b quad
             * fast path pushes its depth as a dword and crashes */
            uint16_t op = rnd() % 2 ? 0x60 : 0x7b;

            if (op == 0x60 && n == 3)
                n = 4;
            if (op == 0x7b && n == 4)
                n = 3;
            w16(p, op);
            w16(p + 2, n);
            emit_point(p + 4);
            emit_normal(p + 10);
            steer_map_normal(p + 10);
            at = 16;
        }
        deep = rnd() % 4 == 0;
        for (i = 0; i < n; i++) {
            /* a next vertex's index is times 16 in a word: from 0x1000 it
             * wraps (the unwrapped place, past 0x1031e, holds no pointers) */
            w16(p + at + 6 * i, i > 0 && rnd() % 16 == 0 ? (uint16_t)(0x1000 + rnd() % 0x20)
                                                         : point_index());
            /* a quarter of the time from the 3:4 points, both depths in */
            if (deep)
                w16(p + at + 6 * i, (uint16_t)(0x30 + (i == 0 ? 0 : i == 1 ? 2 : rnd() % 4)));
            w16(p + at + 6 * i + 2, (uint16_t)rnd());
            w16(p + at + 6 * i + 4, (uint16_t)rnd());
        }
        /* End the program if a broken 0x7b tail lands inside its operands.
         * Otherwise arbitrary operand bytes can dispatch a looping opcode. */
        if (r16(p) == 0x7b)
            w16(p + at + 5 * n, 0);
        len = at + 6 * n;
        if (counting) cover_emitted[p[0]]++;
        break;
    }
    case 13:                                    /* a colour ramp */
        k = rnd() % 3;
        w16(p, k == 0 ? 0x50 : k == 1 ? 0x53 : 0x66);
        w16(p + 2, k == 2 ? variable(g) : (uint16_t)rnd());
        len = 4;
        if (counting) cover_emitted[p[0]]++;
        break;
    case 14: {                                  /* a shaded facet */
        uint32_t i;

        /* at least two vertices: its word count walks 65,536 for one */
        n = 2 + rnd() % 5;
        w16(p, 0x2a);
        w16(p + 2, n);
        emit_normal(p + 4);
        w32(p + 10, plane_distance(p + 4));
        for (i = 0; i < n; i++)
            w16(p + 14 + 2 * i, point_index());
        len = 14 + 2 * n;
        if (counting) cover_emitted[0x2a]++;
        break;
    }
    case 11: case 12:                           /* a shaded polygon */
        n = 1 + rnd() % 6;
        for (k = 0; k <= n; k++) {
            if (rnd() % 4 == 0) {
                w16(p + len, k == 0 ? 0x12 : 0x13);
                w16(p + len + 2, point_index());
                len += 4;
            } else {
                w16(p + len, k == 0 ? 0x0a : 0x0b);
                w16(p + len + 2, (uint16_t)rnd());
                emit_point(p + len + 4);
                len += 10;
            }
        }
        if (rnd() % 8)
            w16(p + len, 0x0c), len += 2;
        if (counting) cover_emitted[0x0a]++;
        break;
    case 8: case 9: case 10: {                  /* a face, a facet, a separation plane */
        uint32_t kind = rnd() % 3, i;

        /* at least two vertices: retail's dec-then-loop walks four billion
         * for one */
        n = 2 + rnd() % 5;
        w16(p, kind == 0 ? 0x1d : kind == 1 ? 0x3e : 0x25);
        if (kind == 0) {
            w16(p + 2, n);
            emit_point(p + 4);
            emit_normal(p + 10);
            steer_map_normal(p + 10);
            for (i = 0; i < n; i++)
                w16(p + 16 + 2 * i, point_index());
            len = 16 + 2 * n;
        } else if (kind == 1) {
            w16(p + 2, n);
            emit_normal(p + 4);
            w32(p + 10, plane_distance(p + 4));
            for (i = 0; i < n; i++)
                w16(p + 14 + 2 * i, point_index());
            len = 14 + 2 * n;
        } else {
            /* behind skips the 0x09 after it */
            w16(p + 2, 16);
            emit_normal(p + 4);
            w32(p + 10, plane_distance(p + 4));
            w16(p + 14, 0x09);
            len = 16;
        }
        if (counting) cover_emitted[p[0]]++;
        break;
    }
    case 0: case 1: case 2:                     /* a polygon */
        w16(p, 0x05);
        len = 2;
        n = 1 + rnd() % 6;
        for (k = 0; k <= n; k++) {
            if (rnd() % 4 == 0 && k > 0) {
                w16(p + len, 0x10);             /* continue at a table point */
                w16(p + len + 2, point_index());
                len += 4;
            } else if (rnd() % 6 == 0 && k == 0) {
                w16(p + len, 0x0f);
                w16(p + len + 2, point_index());
                len += 4;
            } else {
                w16(p + len, k == 0 ? 0x06 : 0x07);
                emit_point(p + len + 2);
                len += 8;
            }
        }
        if (rnd() % 8)
            w16(p + len, 0x08), len += 2;
        if (counting) cover_emitted[0x05]++;
        break;
    case 3:                                     /* a line */
        /* In the map (GLOBAL +0xdca) with a line colour other than 0x6900,
         * 0x07 outside a surface returns with the counter one byte on, and
         * the program goes on from inside the instruction: no lines there. */
        if (scene_is_map) {
            w16(p, 0x09);
            len = 2;
            break;
        }
        w16(p, rnd() % 4 ? 0x06 : 0x0f);
        if (p[0] == 0x06)
            emit_point(p + 2), len = 8;
        else
            w16(p + 2, point_index()), len = 4;
        n = 1 + rnd() % 4;
        for (k = 0; k < n; k++) {
            if (rnd() % 3 == 0) {
                w16(p + len, 0x10);
                w16(p + len + 2, point_index());
                len += 4;
            } else {
                w16(p + len, 0x07);
                emit_point(p + len + 2);
                len += 8;
            }
        }
        if (counting) cover_emitted[0x07]++;
        break;
    case 4:                                     /* points into the table */
        if (rnd() % 2) {
            w16(p, 0x0e);
            w16(p + 2, point_index());
            emit_point(p + 4);
            len = 10;
        } else {
            w16(p, 0x11);
            w16(p + 2, point_index());
            w16(p + 4, (uint16_t)rnd());
            emit_point(p + 6);
            len = 12;
        }
        if (counting) cover_emitted[p[0]]++;
        break;
    case 5:
        w16(p, 0x37);
        emit_point(p + 2);
        len = 8;
        if (counting) cover_emitted[0x37]++;
        break;
    case 6:
        w16(p, 0x80);
        w16(p + 2, point_index());
        len = 4;
        if (counting) cover_emitted[0x80]++;
        break;
    default:                                    /* reject, forward */
        /* out of view skips the instruction after it: a 0x09, which counts
         * in GLOBAL +0x2f4 (often reset before anything sees it), or a
         * 0x87, whose operand stays in GLOBAL +0xcbc.  In a steady scene,
         * on one of the sphere's boundaries */
        w16(p, 0x2c);
        if (!(scene_steady && steer_sphere(p + 4))) {
            emit_point(p + 4);
            w16(p + 10, (uint16_t)(rnd() % 4 ? rnd() % 0x200 : rnd()));
        }
        if (rnd() % 2) {
            w16(p + 2, 14);
            w16(p + 12, 0x09);
            len = 14;
        } else {
            w16(p + 2, 16);
            w16(p + 12, 0x87);
            w16(p + 14, (uint16_t)rnd());
            len = 16;
        }
        if (counting) cover_emitted[0x2c]++;
        break;
    }
    (void)g;
    return len;
}

/* The scene a program draws into: the window record and view block GLOBAL
 * points at, an eye near the origin and the identity matrix, mostly; now
 * and then anything. */
static void set_scene(void)
{
    uint32_t i;
    uint16_t m[9] = { 0x7fff, 0, 0, 0, 0x7fff, 0, 0, 0, 0x7fff };

    w32(global + 0x1194, (uint32_t)(uintptr_t)window_rec);
    w32(global + 0x1198, (uint32_t)(uintptr_t)view_block);
    w32(view_block + 0, rnd() % 8 ? 0x80 + rnd() % 0x200 : spread());
    w32(view_block + 4, rnd() % 8 ? 0x140 : spread());
    w32(view_block + 8, rnd() % 8 ? 0x80 + rnd() % 0x200 : spread());
    w32(view_block + 0xc, rnd() % 8 ? 0xf0 : spread());
    /* 0x56's level of detail: +0x10 1 keeps it, else from +0x14 */
    w32(view_block + 0x10, rnd() % 4 ? 0 : rnd() % 2 ? 1 : rnd());
    w32(view_block + 0x14, rnd() % 4 ? rnd() % 8 : rnd());
    /* 0x55 wants +0x14 and the word +0x56 alike, 0 or 1 */
    w16(view_block + 0x56, rnd() % 3 ? (uint16_t)(view_block[0x14] & 1) : (uint16_t)rnd());
    for (i = 0; i < 3; i++)
        w32(global + 0xcdc + 4 * i, rnd() % 4 ? (uint32_t)((int32_t)(rnd() % 0x40000) - 0x20000)
                                              : spread());
    /* now and then the eye's z a few thousand out, where 0x72's lights
     * meet it (they compare the word above, within 2 of 0 otherwise) */
    if (rnd() % 4 == 0)
        w32(global + 0xce4, (uint32_t)((int32_t)(rnd() % 0x10000000) - 0x8000000));
    if (rnd() % 4 == 0)
        for (i = 0; i < 9; i++)
            m[i] = (uint16_t)rnd();
    for (i = 0; i < 9; i++)
        w16(global + 0xce8 + 2 * i, m[i]);
    w16(global + 0xd42, rnd() % 4 ? rnd() % 3 : (uint16_t)rnd());
    w32(global + 0x320, rnd() % 8 ? (rnd() % 3 ? 1 + rnd() % 0x10000 : 0x10000)
                                  : (rnd() % 2 ? 0 : spread()));
    w16(global + 0xdca, rnd() % 6 ? 0 : 1);
    scene_dca = global[0xdca] != 0;
    {
        uint16_t d42;

        memcpy(&d42, global + 0xd42, 2);
        scene_steady = m[0] == 0x7fff && m[1] == 0 && m[2] == 0 && m[3] == 0 && m[4] == 0x7fff &&
                       m[5] == 0 && m[6] == 0 && m[7] == 0 && m[8] == 0x7fff;
        scene_plain = m[0] == 0x7fff && m[1] == 0 && m[4] == 0x7fff && m[8] == 0x7fff &&
                      view_block[4] == 0x40 && view_block[5] == 1 && view_block[6] == 0 &&
                      view_block[7] == 0 && d42 <= 2;
    }
    w32(global + 0x2ec, rnd() % 4 ? 0x6900 : rnd());
    w16(global + 0x1286, rnd() % 3 ? 0 : (uint16_t)rnd());
    /* bit 3 of GLOBAL +0x12a4 keeps textured triangles and quads off the
     * fast path; with 0x206f90f4 set (0x7d) they take it */
    if (rnd() % 2)
        global[0x12a4] |= 8;
    else
        global[0x12a4] &= ~8;
    if (rnd() % 2)
        w16(cur->image + 0xf4, 1);
    /* the season (0..3, as in the game; a ground tile indexes tables by
     * it), the end
     * bars' switch and pattern 1's (+0x1204, often clear), the eye's
     * height now and then 0 or small (the VASI's divides) */
    w16(global + 0x248, rnd() % 4);
    if (rnd() % 2)
        w16(global + 0x1204, 0);
    if (rnd() % 4 == 0)
        w16(global + 0xce2, (uint16_t)(rnd() % 4));
    /* the object's 48-bit offsets from the eye (+0x2fe, +0x30a, +0x316)
     * small half the time, so a ground tile is in view and its scatter's
     * eye fits; the texture switch (+0x39c) off now and then */
    if (rnd() % 2)
        for (i = 0; i < 3; i++) {
            w16(global + 0x2fe + 0xc * i, (uint16_t)rnd());
            w32(global + 0x300 + 0xc * i, (uint32_t)((int32_t)(rnd() % 0x80) - 0x40));
        }
    if (rnd() % 4 == 0)
        w16(global + 0x39c, 0);
    /* the words above the angles' high halves, which the turns test as
     * dwords: clear, 0x72 at heading 0 leaves the eye where it is */
    if (rnd() % 2) {
        w16(global + 0x5cc, 0);
        w16(global + 0x5d0, 0);
        w16(global + 0x5d4, 0);
    }
    /* the distance (strips draw near by it, lines far) */
    w32(global + 0xd4c, rnd() % 2 ? rnd() % 0x400000 : rnd());
    /* in the map, facets and meshes close only with +0x1298 clear */
    w32(global + 0x1298, rnd() % 2 ? 0 : rnd());
    /* 0x87 steps +0xcbe from 1 to 2 */
    w16(global + 0xcbe, rnd() % 4 ? (uint16_t)(rnd() % 3) : (uint16_t)rnd());
    /* 0x41 runs its shadow with +0xe8a above 0xfa */
    w16(global + 0xe8a, rnd() % 2 ? (uint16_t)(0xf8 + rnd() % 5) : (uint16_t)rnd());
    /* 0x4a runs its shadow with +0x390 at 2 or more, +0x28c set and
     * +0x116e's low bits clear */
    w32(global + 0x390, rnd() % 4);
    w32(global + 0x28c, rnd() % 4 ? rnd() : 0);
    w16(global + 0x116e, rnd() % 2 ? 0 : (uint16_t)rnd());
    /* 0x3f runs its subroutine only with both set */
    w16(global + 0x11b2, rnd() % 4 ? 1 : 0);
    w16(global + 0xb34, rnd() % 4 ? (uint16_t)rnd() : 0);
    w16(global + 0xc96, (uint16_t)rnd());       /* texture offsets */
    w16(global + 0xc9e, (uint16_t)rnd());
    for (i = 0; i < 3; i++)                     /* the sun's direction */
        w16(global + 0xb2a + 4 * i, (uint16_t)rnd());
    cur->image[0x159] = 0;
    cur->image[0x15a] = 0;
    if (rnd() % 8 == 0)
        cur->image[0x159] = (uint8_t)(rnd() % 4);
    /* In the map a line is drawn only with the line colour 0x6900; a point
     * drawn with GLOBAL +0x1286 set may change the colour */
    {
        uint32_t colour;
        uint16_t highlight;

        memcpy(&colour, global + 0x2ec, 4);
        memcpy(&highlight, global + 0x1286, 2);
        scene_is_map = scene_dca && !(colour == 0x6900 && highlight == 0);
    }
}

/* A subroutine in a 0x100-byte slot of its own after the main program,
 * ending in return (or end), returned as its address. */
/* The models +0x38 and the queueing opcodes queue: a slot of 0x100 bytes
 * each at programs+0x10000, made at the start of a scenario and kept
 * through it (programs are remade over the rest), as the queue keeps
 * pointers to them until it draws them. */
#define NMODELS 16
#define models (programs + 0x10000)

static void seed_textures(void);
static uint8_t *sub_next;
static uint32_t reserved_next;
static uint32_t draw_weight;         /* in ten, how often emit_one draws */
static int context_possible;
static int in_library;               /* generating a library (0x63) */

static uint8_t *subroutine(struct gen *g)
{
    struct gen s;
    uint8_t *at;

    if (sub_next + 0x100 > programs + 0x10000)
        return NULL;
    at = s.p = sub_next;
    sub_next += 0x100;
    s.end = s.p + 0xc0;
    s.depth = g->depth + 1;
    s.context = g->context;
    emit_block(&s, 1 + rnd() % 6);
    w16(s.p, rnd() % 3 ? 0x22 : (rnd() % 2 ? 0x7c : 0x00));
    return at;
}

static void approach_record(uint8_t *p)
{
    /* Steered onto the eye's z (GLOBAL +0xce6), where rows, bars and
     * the header stop -- exactly when the words over the angles are
     * clear (the turn to a heading of 0 then leaves the eye alone):
     * the threshold on the eye give or take one; the header's z
     * (threshold +-5) on it; pattern 1 with 219 lights, whose far end
     * wraps round onto the eye with the near end past it; a bar of one
     * light (pattern 8) short of the eye; pattern 1's one light with
     * the flashers on, the eye well past it; the eye among the lights.
     * The VASI's first bar on the eye (its distance 0) at 45 degrees,
     * where both of its divides fault, or twice GLOBAL +0xce2 from
     * it.  A pattern 0..11 (1..10 are), 1, 9 and 10 more often; VASIs
     * of 0, 1, 2 bars and more. */
    uint16_t eye = r16(global + 0xce6), height = r16(global + 0xce2), start, spacing;
    int steady = !(r16(global + 0x5cc) | r16(global + 0x5d0) | r16(global + 0x5d4));
    uint8_t pattern = (uint8_t)(rnd() % 4 ? rnd() % 12 : (uint8_t[]){ 1, 9, 10 }[rnd() % 3]);
    uint8_t count = (uint8_t)(rnd() % 4 ? rnd() % 8 : rnd() % 0x20);
    uint8_t flags = (uint8_t)rnd();

    switch (rnd() % (steady ? 9 : 3)) {
    case 0: start = (uint16_t)(rnd() % 0x2000 - 0x1000); break;
    case 1: start = (uint16_t)(eye + rnd() % 3 - 1); break;
    case 2:
        start = (uint16_t)((int16_t)eye < 0 ? eye + rnd() % 0x800 : eye - rnd() % 0x800);
        break;
    case 3: case 4:                         /* the header's z, +-5, on it */
        start = (uint16_t)((int16_t)eye <= -6 ? eye + 5 : (int16_t)eye >= 5 ? eye - 5 : eye);
        break;
    case 5:
        pattern = 1;
        count = 219;
        start = (uint16_t)(eye - 0x12c * count);
        break;
    case 6:
        pattern = 8;
        count = (uint8_t)(rnd() % 3);
        start = (uint16_t)((int16_t)eye < 0 ? eye + 0xc8 + 1 + rnd() % 0x100
                                            : eye - 0xc8 - 1 - rnd() % 0x100);
        break;
    case 7:
        pattern = 1;
        count = 1;
        flags |= 0x10;
        start = (uint16_t)((int16_t)eye < 0 ? eye + 0x12c + rnd() % 0x400
                                            : eye - 0x12c - rnd() % 0x400);
        break;
    default:
        start = (uint16_t)((int16_t)eye < 0 ? eye + rnd() % 0x800 : eye - rnd() % 0x800);
        break;
    }
    w16(p + 2, steady && rnd() % 8 ? 0 : (uint16_t)rnd());
    w16(p + 4, (uint16_t)(rnd() % 0x200));
    w16(p + 6, start);
    p[8] = flags;
    p[9] = pattern;
    p[0xa] = count;
    p[0xb] = (uint8_t)(rnd() % 4 ? rnd() % 3 : rnd());
    spacing = (uint16_t)(rnd() % 0x100 - 0x80);
    w16(p + 0xc, rnd() % 4 ? (uint16_t)rnd() : (uint16_t)(0x2000 - 0x2e + rnd() % 3 - 1));
    w16(p + 0xe, (uint16_t)(rnd() % 0x400 - 0x200));
    switch (rnd() % 4) {
    case 0: w16(p + 0x10, (uint16_t)(rnd() % 0x2000 - 0x1000)); break;
    case 1: w16(p + 0x10, (uint16_t)(eye + ((int16_t)spacing >> 1))); break;
    case 2: w16(p + 0x10, (uint16_t)(eye + ((int16_t)spacing >> 1) + 2 * height + rnd() % 2)); break;
    default: w16(p + 0x10, (uint16_t)(eye + rnd() % 5 - 2)); break;
    }
    w16(p + 0x12, spacing);
}

static uint32_t runway_record(uint8_t *p)
{
    /* its position, a heading (0 half the time), a length and width
     * (now and then past their clamps, 25000 and 600; 600 itself
     * faults the touchdown marks' divide), markings, a number 1..36
     * with a designator, lights, colours (the record's length), a
     * surface (past 3 now and then), the thresholds' displacements and
     * overruns (mostly 0), an approach lighting record for each end */
    uint32_t len, k;

    packed_position(p + 2);
    /* mostly a little below the eye: its markings are drawn with the
     * eye above (the template tests GLOBAL +0xce2) */
    if (rnd() % 4)
        w32(p + 2 + 0xe, r32(global + 0x5c4) - 1 - rnd() % 0x20);
    w16(p + 0x14, rnd() % 2 ? 0 : (uint16_t)rnd());
    w16(p + 0x16, (uint16_t)(rnd() % 8 ? 0x300 + rnd() % 0x2000 : rnd()));
    w16(p + 0x18, (uint16_t)(rnd() % 8 ? 0x14 + rnd() % 0x60
                                       : (uint16_t[]){ 600, 601, 0x1c, 0x1b, 0x3c, 0x3d,
                                                       0x5a, 0x5f, (uint16_t)rnd() }[rnd() % 9]));
    p[0x1a] = (uint8_t)rnd();
    p[0x1b] = (uint8_t)((1 + rnd() % 36) | (rnd() % 4) << 6);
    p[0x1c] = (uint8_t)rnd();
    p[0x1d] = (uint8_t)rnd();
    p[0x1e] = (uint8_t)(rnd() % 4 ? rnd() % 4 : rnd());
    p[0x1f] = (uint8_t)rnd();
    /* the program draws most markings only where these are set (its
     * context is the runway's state: 0x2070ebbf, a bit for each) */
    for (k = 0x20; k < 0x28; k += 2)
        w16(p + k, rnd() % 3 == 0 ? 0 : (uint16_t)(1 + rnd() % 0x200));
    for (k = 0x28; k < 0x40; k += 0xc) {
        uint32_t j;

        for (j = 0; j < 0xc; j++)
            p[k + j] = (uint8_t)rnd();
        if (rnd() % 2)
            p[k] = 0;
        p[k + 1] = (uint8_t)(rnd() % 12);
        p[k + 2] = (uint8_t)(rnd() % 8);
    }
    len = p[0x1d] & 1 ? 0x52 : 0x40;
    for (k = 0x40; k < len; k++)
        p[k] = (uint8_t)rnd();
    return len;
}

/* One instruction at g->p; forward branches land on a later instruction
 * boundary, which emit_block arranges by emitting the skipped part first. */
static void emit_one(struct gen *g)
{
    static const uint8_t simple[] = {
        0x02, 0x43, 0x64, 0x85, 0x04, 0x14, 0x17, 0x1f, 0x47, 0x51, 0x52, 0x54,
        0x58, 0x5e, 0x61, 0x71, 0x76, 0x7d, 0x81, 0x86, 0x87, 0x88, 0x8d, 0x8f,
        0x92, 0x93, 0x26, 0x7e, 0x4d, 0x4e, 0x4f, 0x65, 0x67, 0x8e, 0x89, 0x48,
        0x2d, 0x2e, 0x84, 0x68, 0x1e, 0x56, 0x5f, 0x6d, 0x55, 0x70,
        0x57, 0x30, 0x62, 0x69, 0x6b, 0x6e, 0x35, 0x45, 0x31, 0x36,
        0x91, 0x73, 0x1b, 0x40, 0x82, 0x34, 0x2f, 0x77, 0x4c, 0x83, 0x3a, 0x3c,
        0x32, 0x2b, 0x75, 0x5a, 0x1a, 0x29, 0x90, 0x28, 0x38, 0x6a, 0x18, 0x5d, 0x15,
        0x19, 0x63, 0x49, 0x49, 0x49, 0x72, 0x72, 0x3d, 0x3d, 0x3d, 0x7f, 0x7f, 0x7f,
        0x42, 0x44, 0x42,
    };
    uint8_t *p = g->p, *q;
    uint32_t op, n, i;

    if (g->end - p < 0x60) {
        w16(p, 0x02);
        g->p += 2;
        return;
    }
    if (draw_weight && rnd() % 10 < draw_weight && g->end - p >= 0x80) {
        g->p += emit_drawing(g, p);
        return;
    }
    switch (rnd() % 10) {
    case 0: case 1: case 2: case 3: case 4:
        op = simple[rnd() % sizeof simple];
        break;
    case 5: op = (uint8_t[]){ 0x24, 0x1c, 0x21, 0x39 }[rnd() % 4]; break;
    case 6: op = (uint8_t[]){ 0x0d, 0x16 }[rnd() % 2]; break;
    case 7: op = 0x03; break;
    default: op = (uint8_t[]){ 0x23, 0x8a, 0x5c, 0x5b, 0x3f, 0x74, 0x8b, 0x4a, 0x33, 0x3b, 0x46, 0x41 }[rnd() % 12]; break;
    }
    if (g->depth >= 3 && (op == 0x23 || op == 0x8a || op == 0x5c || op == 0x5b || op == 0x3f ||
                          op == 0x74 || op == 0x8b || op == 0x5a || op == 0x4a || op == 0x33 ||
                          op == 0x3b || op == 0x46 || op == 0x41 || op == 0x63))
        op = 0x02;
    /* Generation order is execution order (branches go forward, and each
     * subroutine is called from where it was made), so once a context may
     * be set it may be set for everything generated after. */
    if (op == 0x5b && context_possible)
        op = 0x02;
    /* a library runs from a copy in a block: a case's default, 0x20006 on,
     * is not in it, and what is there jumps anywhere */
    if (op == 0x03 && in_library)
        op = 0x02;
    if (op == 0x89)
        context_possible = 1;
    if (counting)
        cover_emitted[op]++;
    if (scene_dca && (op == 0x51 || op == 0x67 || op == 0x2e))
        scene_is_map = 1;                       /* the line colour changes */
    w16(p, op);
    switch (op) {
    case 0x02: case 0x43: case 0x64: case 0x85: case 0x04: case 0x76: case 0x7d:
        g->p += 2;
        break;
    case 0x86:
        g->p += 3;
        break;
    case 0x14: case 0x17: case 0x1f: case 0x51: case 0x52: case 0x5e: case 0x71:
    case 0x81: case 0x87: case 0x92: case 0x93: case 0x88:
        w16(p + 2, small_word());
        g->p += 4;
        break;
    case 0x47:
        scene_plain = scene_steady = 0;         /* it moves the eye */
        w16(p + 2, rnd() % 4 ? rnd() % 0x30 : (uint16_t)rnd());
        g->p += 4;
        break;
    case 0x48:
        w16(p + 2, rnd() % 2 ? 0 : 1);
        if (p[2] == 0 && p[3] == 0)
            g->context = 0;
        g->p += 4;
        break;
    case 0x54: case 0x61:
        g->p += 6;
        break;
    case 0x2d: case 0x2e:                       /* three colour bytes */
        p[2] = (uint8_t)rnd(), p[3] = (uint8_t)rnd(), p[4] = (uint8_t)rnd(), p[5] = 0;
        g->p += 6;
        break;
    case 0x84: case 0x68:                       /* a normal to shade */
        emit_normal(p + 2);
        g->p += 8;
        break;
    case 0x55:                                  /* a colour by the eye's place */
        w16(p + 2, (uint16_t)rnd());
        w16(p + 4, (uint16_t)rnd());
        w16(p + 6, rnd() % 4 ? (uint16_t)(rnd() % 0x10) : (uint16_t)rnd());
        w16(p + 8, 0);
        g->p += 10;
        break;
    case 0x70:                                  /* the eye inside an area */
        n = 1 + rnd() % 8;
        w16(p + 4, n);
        for (i = 0; i < n; i++) {
            w16(p + 6 + 4 * i, rnd() % 4 ? (uint16_t)(rnd() % 0x11 - 8) : (uint16_t)rnd());
            w16(p + 8 + 4 * i, rnd() % 4 ? (uint16_t)(rnd() % 0x11 - 8) : (uint16_t)rnd());
        }
        g->p += 6 + 4 * n;
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        break;
    case 0x35: case 0x45:                       /* a row of points */
        emit_point(p + 2);
        emit_point(p + 8);
        w16(p + 0xe, 1 + rnd() % 8);
        g->p += 0x10;
        break;
    case 0x31:                                  /* a row into the point table */
        n = 1 + rnd() % 8;
        /* clear of the kept points, 0x30..0x3f */
        w16(p + 2, rnd() % 2 ? rnd() % (0x30 - n) : 0x40 + rnd() % 0x100);
        w16(p + 4, n);
        emit_point(p + 6);
        emit_point(p + 0xc);
        g->p += 0x12;
        break;
    case 0x36: {                                /* a row of points by a mask */
        /* The counter goes on (ebx + 15) >> 4 past +0x1e, ebx as the last
         * point left it: its screen x only when it is drawn.  So only where
         * the scene puts a point at the eye's x and y on screen at x 0x140
         * (an identity matrix, the centre 0x140, +0xd42 small), the last
         * point's bit set and both ends there, the mask bytes with their top
         * bit set and nops after: landing in them goes on, or stops at the
         * 0x0200 an odd landing reads. */
        int32_t eye[3];
        uint32_t k;

        if (!scene_plain || g->end - p < 0x90) {
            w16(p, 0x02);
            g->p += 2;
            break;
        }
        memcpy(eye, global + 0xcdc, 12);
        n = 1 + rnd() % 7;
        for (k = 0; k < 2; k++) {
            w16(p + 2 + 6 * k, (uint16_t)(eye[0] >> 16));
            w16(p + 4 + 6 * k, (uint16_t)(eye[1] >> 16));
            w16(p + 6 + 6 * k, (uint16_t)((eye[2] >> 16) + 0x100 + rnd() % 0x100));
        }
        w16(p + 0xe, n);
        for (i = 0x10; i < 0x1e; i++)
            p[i] = 0xff;
        for (i = 0; i < n; i++)
            p[0x1e + i] = (uint8_t)(rnd() | 0x80);
        p[0x1e + n - 1] |= (uint8_t)(1 << (n - 1));
        for (i = 0x1e + n; i < 0x1e + n + 0x60; i += 2)
            w16(p + i, 0x02);
        g->p += 0x1e + n + 0x60;
        break;
    }
    case 0x34:                                  /* an object's scale */
        scene_plain = scene_steady = 0;         /* it moves the eye */
        w16(p + 4, rnd() % 3 ? 0 : (uint16_t)rnd());
        w16(p + 6, rnd() % 3 ? 0 : (uint16_t)rnd());
        w16(p + 8, rnd() % 4 ? rnd() % 0x19 : (uint16_t)rnd());
        g->p += 0xa;
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        break;
    case 0x2f: case 0x77: case 0x4c: case 0x83: case 0x3a: case 0x3c:
        scene_plain = scene_steady = 0;         /* they move the eye */
        g->p += emit_object(g, p, op);
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        break;
    case 0x15: {                                /* a grid of ground */
        /* small (it fills the point table from 0), near the eye: columns,
         * rows, cell sizes, origin, the height range, then a texture word
         * and a height a vertex */
        uint16_t cols = (uint16_t)(1 + rnd() % 4), rows = (uint16_t)(1 + rnd() % 4);
        uint16_t cx = (uint16_t)(1 + rnd() % 0x20), cz = (uint16_t)(1 + rnd() % 0x20);
        uint32_t nv = (uint32_t)(cols + 1) * (rows + 1);

        if (g->end - p < (int32_t)(0x12 + 4 * nv)) {
            w16(p, 0x02);
            g->p += 2;
            break;
        }
        w16(p + 2, cols);
        w16(p + 4, rows);
        w16(p + 6, cx);
        w16(p + 8, cz);
        w16(p + 0xa, (uint16_t)(-(int32_t)(cols * cx) / 2 + (int32_t)(rnd() % 0x21) - 0x10));
        w16(p + 0xc, (uint16_t)(-(int32_t)(rows * cz) / 2 + (int32_t)(rnd() % 0x21) - 0x10));
        w16(p + 0xe, (uint16_t)(rnd() % 5 - 4));
        w16(p + 0x10, (uint16_t)(rnd() % 5));
        for (i = 0; i < nv; i++) {
            w16(p + 0x12 + 4 * i, (uint16_t)rnd());
            w16(p + 0x14 + 4 * i, (uint16_t)(rnd() % 7 - 3));
        }
        g->p += 0x12 + 4 * nv;
        break;
    }
    case 0x18: case 0x5d: {                     /* a textured surface, then its vertices */
        uint8_t *q2;

        if (g->end - p < 0x60) {
            w16(p, 0x02);
            g->p += 2;
            break;
        }
        if (op == 0x18) {
            /* the cached slot (low 14 bits: an offset into the table, a
             * slot's or not) and the kind/age (top two), the offsets, the
             * name */
            uint16_t slot = rnd() % 2 ? (uint16_t)(6 + 0x1c * (rnd() % 8)) : (uint16_t)rnd();

            w16(p + 2, (uint16_t)((slot & 0x3fff) | (rnd() % 4) << 14));
            for (i = 4; i < 0xa; i += 2)
                w16(p + i, (uint16_t)rnd());
            memset(p + 0xa, 0, 12);
            memcpy(p + 0xa, texture_names[rnd() % NTEXTURE_NAMES], 11);
            w16(p + 0x16, 0x05);                /* the surface's word, stepped over */
            q2 = p + 0x18;
        } else {
            for (i = 2; i < 8; i += 2)
                w16(p + i, (uint16_t)rnd());
            q2 = p + 8;
        }
        n = 2 + rnd() % 4;
        w16(q2, 0x06);
        emit_point(q2 + 2);
        q2 += 8;
        for (i = 0; i < n; i++) {
            w16(q2, 0x07);
            emit_point(q2 + 2);
            q2 += 8;
        }
        w16(q2, 0x08);
        g->p = q2 + 2;
        break;
    }
    case 0x42: case 0x44:                       /* a runway: a record of 0x40 or 0x52 bytes */
        g->p += runway_record(p);
        break;
    case 0x3d: {                                /* a ground tile: eleven words */
        /* a kind (and its edge flags), a mode (0x22 a textured grid, 0x11,
         * 0x55, 0x33, 0x44 a built-in program, 0 nothing, others the
         * corners only), sizes below 0x4000 (from 0x100 cells each way the
         * vertex count's 16-bit check wraps and the grid overruns its
         * block) with high
         * words mostly 0 (the divide by 0x100 faults from 0x100), a
         * height, texture origins across the detail's thresholds, a seed */
        static const uint8_t kinds[] = { 0x88, 0x89, 0x81, 0x82, 0x8e, 0x06, 0x07, 0x0d, 0x0e,
                                         0x01, 0x02, 0x10, 0x5d, 0x95, 0xc3, 0x40, 0x8f };
        static const uint8_t modes[] = { 0x22, 0x22, 0x22, 0x11, 0x55, 0x33, 0x44, 0x00, 0x66 };

        p[2] = rnd() % 3 ? kinds[rnd() % sizeof kinds] : (uint8_t)rnd();
        p[3] = (uint8_t)rnd();
        p[4] = modes[rnd() % sizeof modes];
        p[5] = (uint8_t)rnd();
        w16(p + 6, (uint16_t)(rnd() % 3 ? 0x100 * (1 + rnd() % 0x3f) : 1 + rnd() % 0x3fff));
        w16(p + 8, (uint16_t)(rnd() % 16 ? 0 : rnd()));
        w16(p + 0xa, (uint16_t)(rnd() % 3 ? 0x100 * (1 + rnd() % 0x3f) : 1 + rnd() % 0x3fff));
        w16(p + 0xc, (uint16_t)(rnd() % 16 ? 0 : rnd()));
        /* one cell or row (where edges may let it be split in four), and
         * vertex counts of exactly 0x400, the block's (a grid below it) */
        if (rnd() % 4 == 0)
            w16(p + 6 + 4 * (rnd() % 2), (uint16_t)(0x100 + rnd() % 0x100));
        if (rnd() % 8 == 0) {
            static const uint16_t fit[3][2] = { { 0x1f00, 0x1f00 }, { 0x3f00, 0x0f00 },
                                                { 0x0f00, 0x3f00 } };
            uint32_t f = rnd() % 3;

            w16(p + 6, fit[f][0]);
            w16(p + 0xa, fit[f][1]);
        }
        w16(p + 0xe, (uint16_t)rnd());
        w16(p + 0x10, (uint16_t)(rnd() % 4 ? rnd() % 0x10 : rnd()));
        w16(p + 0x12, (uint16_t)(rnd() % 0x4000 - 0x2000));
        w16(p + 0x14, (uint16_t)(rnd() % 0x4000 - 0x2000));
        w16(p + 0x16, (uint16_t)rnd());
        /* at a scale of 1.0, the height (less 0x206f91d9's, added to
         * GLOBAL +0x30a's 48 bits) chosen so the eye's height is the
         * tile's top exactly (the floor's test), or 0 (flat triangles' sum
         * of 0) */
        if (r32(global + 0x320) == 0x10000 && rnd() % 2) {
            static const uint16_t top[8] = { 0x80, 0x10, 0x20, 0x40, 0xc0, 0xff, 0x180, 0x1ff };
            uint16_t t = rnd() % 2 ? 0 : p[4] == 0x22 ? top[(p[2] >> 4) & 7] : 0x10;
            int64_t y = (int64_t)((uint64_t)r16(global + 0x30a) | (uint64_t)r32(global + 0x30c) << 16);
            int64_t want = (int64_t)t << 16;
            uint32_t ground = r16(cur->image + 0x1d9) | (uint32_t)r16(cur->image + 0x1db) << 16;
            int64_t a;

            y = (y << 16) >> 16;                /* 48 bits, signed */
            a = (int64_t)ground + (want - y);
            if (a >= 0 && a <= 0xffffffffLL) {
                w16(p + 0xe, (uint16_t)a);
                w16(p + 0x10, (uint16_t)(a >> 16));
                if (p[4] != 0x22 && rnd() % 2) {
                    p[2] = (uint8_t)(0x88 + rnd() % 2);   /* the lit grid, top 0x10 */
                    p[4] = 0x11;
                }
            }
        }
        g->p += 0x18;
        break;
    }
    case 0x7f:                                  /* the tile's scattered buildings alone */
        g->p += 2;
        break;
    case 0x72:                                  /* approach lights: an 18-byte record */
        approach_record(p);
        g->p += 0x14;
        break;
    case 0x49: {                                /* a building: kind, colours, position, sizes */
        /* the kind from bits 4..3 (or the low two of a negative word),
         * the colours from the low three (0xffff when negative); sizes
         * small (doubled below 0x10) to the whole range, so the eye is
         * often inside one.  Kind 1 is retail's crash with the eye inside
         * (docs/modules/g3d.md): its x is kept near 0x7f00 and its width
         * at 0x200 or more, so x + width / 2 wraps and no eye is inside. */
        uint16_t w0 = (uint16_t)rnd(), kind;

        if (rnd() % 4 == 0)
            w0 |= 0x8000;
        else
            w0 &= 0x7fff;
        kind = w0 & 0x8000 ? w0 & 3 : (w0 >> 3) & 3;
        w16(p + 2, w0);
        w16(p + 4, (uint16_t)rnd());
        for (i = 6; i < 0x12; i += 2) {
            uint16_t v;

            switch (rnd() % 4) {
            case 0: v = (uint16_t)(rnd() % 0x20); break;
            case 1: v = (uint16_t)(rnd() % 0x400); break;
            case 2: v = (uint16_t)(rnd() % 0x400 - 0x200); break;
            default: v = (uint16_t)rnd(); break;
            }
            w16(p + i, v);
        }
        /* nearly the whole range, so the eye is inside */
        if (kind != 1 && rnd() % 3 == 0) {
            w16(p + 6, (uint16_t)(rnd() % 0x40 - 0x20));
            w16(p + 8, (uint16_t)(0x8001 + rnd() % 0x40));
            w16(p + 0xa, (uint16_t)(rnd() % 0x40 - 0x20));
            w16(p + 0xc, (uint16_t)(0x3fc0 + rnd() % 0x40));
            w16(p + 0xe, (uint16_t)(0xffc0 + rnd() % 0x40));
            w16(p + 0x10, (uint16_t)(0xffc0 + rnd() % 0x40));
        }
        /* on the boundaries: the mean half size a quarter of the height
         * (0x5f or 0x6d), a half size of 0xf (doubled below 0x10) */
        if (rnd() % 6 == 0) {
            uint16_t h = (uint16_t)(1 + rnd() % 0x100);

            w16(p + 0xc, h);
            w16(p + 0xe, (uint16_t)(8 * h + rnd() % 2));
            w16(p + 0x10, (uint16_t)(8 * h + rnd() % 2 - 2 * (rnd() % 2)));
        }
        if (rnd() % 6 == 0)
            w16(p + 0xe + 2 * (rnd() % 2), (uint16_t)(0x1c + rnd() % 6));
        /* the eye (0x206f9184, 0x206f918c, 0x206f9190, kept while
         * 0x206f917e and 0x206f9180 are set) on a face, give or take one */
        if (kind != 1 && rnd() % 2 && r16(cur->image + 0x17e) && r16(cur->image + 0x180)) {
            int16_t e[3] = { (int16_t)r16(cur->image + 0x184), (int16_t)r16(cur->image + 0x18c),
                             (int16_t)r16(cur->image + 0x190) };
            int16_t d = (int16_t)(rnd() % 3 - 1);
            uint32_t face = rnd() % 6;

            if (e[0] > -0x7000 && e[0] < 0x7000 && e[1] > -0x7000 && e[1] < 0x7000 &&
                e[2] > -0x7000 && e[2] < 0x7000) {
                w16(p + 6, (uint16_t)e[0]);
                w16(p + 8, (uint16_t)(e[1] - 0x10));
                w16(p + 0xa, (uint16_t)e[2]);
                w16(p + 0xc, 0x10);              /* 0x40 high */
                w16(p + 0xe, 0x200);             /* 0x100 either side */
                w16(p + 0x10, 0x200);
                switch (face) {
                case 0: w16(p + 6, (uint16_t)(e[0] - 0x100 + d)); break;
                case 1: w16(p + 6, (uint16_t)(e[0] + 0x100 + d)); break;
                case 2: w16(p + 8, (uint16_t)(e[1] + d)); break;
                case 3: w16(p + 8, (uint16_t)(e[1] - 0x40 + d)); break;
                case 4: w16(p + 0xa, (uint16_t)(e[2] - 0x100 + d)); break;
                default: w16(p + 0xa, (uint16_t)(e[2] + 0x100 + d)); break;
                }
            }
        }
        if (kind == 1) {
            w16(p + 6, (uint16_t)(0x7f00 + rnd() % 0x80));
            w16(p + 0xe, (uint16_t)(0x200 + rnd() % 0xfe00));
        }
        g->p += 0x12;
        break;
    }
    case 0x63: {                                /* a library by id: one, or one dword off */
        uint32_t id[4];

        /* now and then after a surface left open (0x206f9125 up), which
         * the library's clean drawing state takes back */
        if (rnd() % 3 == 0) {
            w16(p, 0x05);
            p += 2;
            g->p += 2;
            w16(p, op);
        }
        library_id(rnd() % (NLIBRARIES + 1), id);
        if (rnd() % 4 == 0)
            id[rnd() % 4] ^= 1u << (rnd() % 32);
        memcpy(p + 2, id, 16);
        g->p += 0x12;
        break;
    }
    case 0x19: {                                /* a texture by name, the string after */
        /* from a few names in any case, so the last one (0x206fd8d0)
         * often matches, folded or not; now and then the characters
         * either side of A..Z, where _strcmpi's fold stops; up to 12, the
         * buffer's size */
        const char *b = named_textures[rnd() % 4];
        uint32_t len = (uint32_t)strlen(b);

        if (last_name[0] && rnd() % 2) {
            b = last_name;
            len = (uint32_t)strlen(b);
        } else if (rnd() % 4 == 0)
            len = rnd() % 13;
        for (i = 0; i < len; i++) {
            char c = i < strlen(b) ? b[i] : (char)('a' + rnd() % 26);

            if (rnd() % 3 == 0 && c >= 'A' && c <= 'Z')
                c = (char)(c + 0x20);

            if (rnd() % 3 == 0 && c >= 'a' && c <= 'z')
                c = (char)(c - 0x20);
            p[2 + i] = (uint8_t)c;
        }
        p[2 + len] = 0;
        p[3 + len] = (uint8_t)rnd();            /* stepped over */
        memcpy(last_name, p + 2, len + 1);
        g->p += 4 + len;
        break;
    }
    case 0x6a: {                                /* a strip: a start and next points */
        /* near the eye mostly, on the ground: quads, and their markings,
         * need the eye beside the segment or close to an end */
#define STRIP_POINT(q) (rnd() % 3 ? (w16((q), (uint16_t)(rnd() % 0x61 - 0x30)),                \
                                     w16((q) + 2, (uint16_t)(rnd() % 5 - 2)),                  \
                                     w16((q) + 4, (uint16_t)(rnd() % 0x61 - 0x30)))            \
                                  : emit_point(q))
        static const uint8_t next[5] = { 0x6a, 0x6c, 0x6f, 0x78, 0x79 };
        uint8_t *q2 = p;

        if (g->end - p < 0x50) {
            w16(p, 0x02);
            g->p += 2;
            break;
        }
        w16(q2, rnd() % 2 ? 0x69 : 0x6b);
        w16(q2 + 2, rnd() % 4 ? (uint16_t)(1 + rnd() % (rnd() % 2 ? 8 : 0x40)) : (uint16_t)rnd());
        STRIP_POINT(q2 + 4);
        q2 += 10;
        n = 1 + rnd() % 4;
        uint32_t lights = rnd() % 2;            /* half of them edge lights */
        for (i = 0; i < n; i++) {
            uint8_t o = lights ? 0x6f : next[rnd() % 5];

            w16(q2, o);
            if (o == 0x78 || o == 0x79) {
                w16(q2 + 2, rnd() % 4 ? (uint16_t)(1 + rnd() % (rnd() % 2 ? 8 : 0x40)) : (uint16_t)rnd());
                STRIP_POINT(q2 + 4);
                q2 += 10;
            } else {
                STRIP_POINT(q2 + 2);
                q2 += 8;
            }
        }
        g->p = q2;
        break;
    }
    case 0x38: {                                /* a mesh compiled from what follows */
        /* with GLOBAL +0x12a4 bit 4, the next instruction it takes --
         * past a 0x1e, 0x7d or 0x81 -- is triangulated into a 0x90: a
         * surface of table points, a facet, a face, four to ten points */
        uint8_t *q2 = p + 2;
        uint32_t kind = rnd() % 4;

        if (g->end - p < 0x80) {
            w16(p, 0x02);
            g->p += 2;
            break;
        }
        if (rnd() % 4 == 0) {
            static const uint16_t skip[3] = { 0x1e, 0x7d, 0x81 };
            uint16_t sop = skip[rnd() % 3];

            w16(q2, sop);
            if (sop == 0x7d) {
                q2 += 2;
            } else {
                w16(q2 + 2, sop == 0x1e ? 0 : (uint16_t)rnd());
                q2 += 4;
            }
        }
        n = 4 + rnd() % 7;
        if (kind <= 1) {
            w16(q2, 0x05);
            w16(q2 + 2, 0x0f);
            w16(q2 + 4, point_index());
            for (i = 1; i < n; i++) {
                w16(q2 + 2 + 4 * i, 0x10);
                w16(q2 + 4 + 4 * i, point_index());
            }
            w16(q2 + 2 + 4 * n, 0x08);
            q2 += 4 + 4 * n;
        } else if (kind == 2) {
            w16(q2, 0x3e);
            w16(q2 + 2, n);
            emit_normal(q2 + 4);
            w32(q2 + 10, plane_distance(q2 + 4));
            for (i = 0; i < n; i++)
                w16(q2 + 14 + 2 * i, point_index());
            q2 += 14 + 2 * n;
        } else {
            w16(q2, 0x1d);
            w16(q2 + 2, n);
            emit_point(q2 + 4);
            emit_normal(q2 + 10);
            for (i = 0; i < n; i++)
                w16(q2 + 16 + 2 * i, point_index());
            q2 += 16 + 2 * n;
        }
        g->p = q2;
        break;
    }
    case 0x28:                                  /* a light of a size */
        p[2] = (uint8_t)rnd();
        p[3] = (uint8_t)(rnd() % 4 ? rnd() % 5 : rnd());
        emit_point(p + 4);
        g->p += 0xa;
        break;
    case 0x90: {                                /* a mesh of table points */
        /* index bytes from a base, a top bit starting a new centre or
         * polygon; the first always has it -- a fan's centre is otherwise
         * a stack slot nothing set (docs/modules/g3d.md) */
        n = 1 + rnd() % 12;
        w16(p + 2, n);
        if (rnd() % 4 == 0) {
            memset(p + 4, 0, 10);
        } else {
            emit_normal(p + 4);
            w32(p + 10, plane_distance(p + 4));
        }
        p[0xe] = (uint8_t)(rnd() % 4 ? rnd() % 0x20 : rnd());
        for (i = 0; i < n + 2; i++)
            p[0xf + i] = (uint8_t)(rnd() % 4 == 0 ? 0x80 | rnd() % 0x20 : rnd() % 0x20);
        p[0xf] |= 0x80;
        /* retail rounds the address it steps to, not the length: an odd
         * address (after 0x19's odd lengths) steps one short */
        g->p = (uint8_t *)((uintptr_t)(p + n + 0x10) & ~(uintptr_t)1);
        break;
    }
    case 0x1a: case 0x29: {                     /* points into the table */
        uint32_t per = op == 0x29 ? 12 : 6;

        n = 1 + rnd() % 6;
        /* clear of the kept points, 0x30..0x3f */
        w16(p + 2, rnd() % 2 ? rnd() % (0x30 - n) : 0x40 + rnd() % 0x100);
        w16(p + 4, n);
        for (i = 0; i < n; i++) {
            emit_point(p + 6 + per * i);
            if (op == 0x29)
                emit_normal(p + 12 + per * i);
        }
        g->p += 6 + per * n;
        break;
    }
    case 0x32: case 0x2b: case 0x75: {          /* queue a model */
        uint8_t *m = models + 0x100 * (rnd() % NMODELS);
        int32_t off = (int32_t)(m - p);

        if (op == 0x2b) {
            w32(p + 2, (uint32_t)off);
            g->p += 6;
        } else if (off >= -0x8000 && off <= 0x7fff) {
            w16(p + 2, (uint16_t)off);
            g->p += 4;
        } else {
            w16(p, 0x02);
            g->p += 2;
        }
        break;
    }
    case 0x5a: {                                /* a subroutine run nested */
        /* its offset from +2; nothing sets 0x206fdc37 yet, so nothing is
         * queued and the program goes on past the instruction */
        uint8_t *sub = subroutine(g);

        if (sub == NULL) {
            w16(p, 0x02);
            g->p += 2;
            break;
        }
        w16(p + 2, (uint32_t)(sub - (p + 2)));
        g->p += 4;
        break;
    }
    case 0x73:                                  /* the eye in a box */
        for (i = 0; i < 3; i++) {
            int16_t lo = (int16_t)rnd(), hi = (int16_t)rnd();

            if (rnd() % 3 == 0)
                lo = -0x8000, hi = 0x7fff;
            if (lo > hi) {
                int16_t t = lo;

                lo = hi, hi = t;
            }
            w16(p + 4 + 4 * i, (uint16_t)lo);
            w16(p + 6 + 4 * i, (uint16_t)hi);
        }
        g->p += 0x10;
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        break;
    case 0x1b:                                  /* the eye in a turned box */
        for (i = 4; i < 0x16; i += 2)
            w16(p + i, (uint16_t)rnd());
        for (i = 0xa; i < 0x10; i += 2)
            if (rnd() % 2)
                w16(p + i, 0xfffe);
        g->p += 0x16;
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        break;
    case 0x40:                                  /* an object's shadow */
        w16(p + 2, variable(g));
        g->p += 4;
        break;
    case 0x82:                                  /* a shadow of its own object */
        for (i = 2; i < 0x14; i += 2)
            w16(p + i, (uint16_t)rnd());
        g->p += 0x14;
        break;
    case 0x91:                                  /* a value at a point */
        emit_point(p + 2);
        w16(p + 8, variable(g));
        w16(p + 0xa, (uint16_t)rnd());
        g->p += 0xc;
        break;
    case 0x57:                                  /* a weather effect */
        for (i = 0; i < 8; i++)
            p[2 + i] = (uint8_t)rnd();
        g->p += 10;
        break;
    case 0x30:                                  /* a shade from the sun */
        w16(p + 2, (uint16_t)rnd());
        g->p += 4;
        break;
    case 0x69: case 0x6b: case 0x6e:            /* a light */
        for (i = 0; i < 4; i++)
            w16(p + 2 + 2 * i, (uint16_t)rnd());
        g->p += 10;
        break;
    case 0x62:                                  /* a reject by table points */
        n = 1 + rnd() % 6;
        w16(p + 4, n);
        for (i = 0; i < n; i++)
            w16(p + 6 + 2 * i, point_index());
        g->p += 6 + 2 * n;
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        break;
    case 0x1e:                                  /* a colour word, or 0 */
        w16(p + 2, rnd() % 4 ? (uint16_t)rnd() : 0);
        g->p += 4;
        break;
    case 0x56:                                  /* a level of detail, then on */
        g->p += 4;
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        break;
    case 0x5f: case 0x6d:                       /* on when small enough */
        w16(p + 4, rnd() % 4 ? (uint16_t)(rnd() % 0x400) : (uint16_t)rnd());
        w16(p + 6, rnd() % 4 ? (uint16_t)(rnd() % 0x100) : (uint16_t)rnd());
        g->p += 8;
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        break;
    case 0x58:
        for (i = 0; i < 4; i++)
            w32(p + 2 + 4 * i, spread());
        g->p += 18;
        break;
    case 0x8d: case 0x8f:
        w32(p + 2, rnd());
        g->p += 6;
        break;
    case 0x89:
        w32(p + 2, (uint32_t)(uintptr_t)context + CONTEXT_SIZE / 2);
        g->context = 1;
        g->p += 6;
        break;
    case 0x26: case 0x7e:
        w16(p + 2, variable(g));
        w16(p + 4, small_word());
        g->p += 6;
        break;
    case 0x4d: case 0x4e:
        w16(p + 2, variable(&(struct gen){ .context = 0 }));
        w16(p + 4, variable(g));
        g->p += 6;
        break;
    case 0x4f:
        w16(p + 2, variable(&(struct gen){ .context = 0 }));
        w16(p + 4, variable(&(struct gen){ .context = 0 }));
        g->p += 6;
        break;
    case 0x65: case 0x67: case 0x8e:
        w16(p + 2, variable(g));
        g->p += 4;
        break;
    case 0x24: case 0x1c: case 0x21: case 0x39: {
        uint32_t len = op == 0x24 ? 10 : op == 0x1c ? 16 : op == 0x21 ? 22 : 8, k;

        if (op == 0x39) {
            uint16_t v = variable(g), mask = small_word();

            w16(p + 4, v);
            w16(p + 6, mask);
            if (rnd() % 2)
                steer(v, rnd() % 2 ? (uint16_t)(mask & rnd()) : (uint16_t)~mask);
        } else {
            for (k = 0; 4 + 6 * k < len; k++) {
                int16_t lo = (int16_t)(rnd() % 3 ? -(int)(rnd() % 4) : (int16_t)rnd());
                int16_t hi = (int16_t)(rnd() % 3 ? (int)(rnd() % 4) : (int16_t)rnd());
                uint16_t v = variable(g);

                w16(p + 4 + 6 * k, v);
                w16(p + 6 + 6 * k, (uint16_t)lo);
                w16(p + 8 + 6 * k, (uint16_t)hi);
                /* onto the bounds: each side of each */
                if (rnd() % 4)
                    steer(v, (uint16_t)((int16_t[]){ lo - 1, lo, hi, hi + 1,
                                                     (lo + hi) / 2 }[rnd() % 5]));
            }
        }
        g->p += len;
        /* the skipped part, then the landing point */
        q = g->p;
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        (void)q;
        break;
    }
    case 0x0d: case 0x16:
        g->p += 4;
        emit_block(g, rnd() % 3);
        w16(p + 2, (uint32_t)(g->p - p));
        break;
    case 0x03:
        n = rnd() % 5;
        w16(p + 2, n);
        {
            uint16_t v = variable(g);

            w16(p + 4, v);
            /* each index, the count itself, one past it, the top */
            if (rnd() % 4)
                steer(v, rnd() % 2 ? (uint16_t)(rnd() % (n + 1)) :
                         (uint16_t[]){ (uint16_t)(n + 1), 0xffff, 0x7fff }[rnd() % 3]);
        }
        g->p += 8 + 2 * n;
        {
            /* every target the same landing point, after a few skipped
             * instructions.  +6 is the default 16-bit code would take; retail
             * reads its default 0x20006 on, so the landing goes there too. */
            uint8_t *land;

            emit_block(g, rnd() % 2);
            land = g->p;
            w16(p + 6, (uint32_t)(land - p));
            for (i = 0; i < n; i++)
                w16(p + 8 + 2 * i, (uint32_t)(land - p));
            w16(p + 0x20006, (uint32_t)(land - p));
        }
        break;
    case 0x23: case 0x8a: case 0x5c: case 0x5b: case 0x3f: case 0x74: case 0x8b: case 0x4a:
    case 0x33: case 0x3b: case 0x46: case 0x41: {
        /* 0x3f runs its subroutine as in the map: no lines there either */
        int map = scene_is_map;
        uint8_t *sub;

        if (op == 0x3f || op == 0x4a || op == 0x41)
            scene_is_map = 1;
        sub = subroutine(g);
        scene_is_map = map;

        if (sub == NULL) {
            w16(p, 0x02);
            g->p += 2;
            break;
        }
        if (op == 0x74 || op == 0x8b) {
            /* a program for later, in one of the 64 lists (or past them) */
            uint16_t list = rnd() % 8 ? (uint16_t)(rnd() % 0x40) : (uint16_t)rnd();

            if (op == 0x74) {
                w16(p + 2, (uint32_t)(sub - p));
                w16(p + 4, list);
                g->p += 6;
            } else {
                w32(p + 2, (uint32_t)(sub - p));
                w16(p + 6, list);
                g->p += 8;
            }
        } else if (op == 0x33 || op == 0x3b || op == 0x46) {
            /* a turned subroutine: angles, a variable's record of them, or
             * a move and angles with variables added (a shadow's, with
             * 0x206f91bd set) */
            scene_plain = scene_steady = 0;     /* the eye moves inside */
            w16(p + 2, (uint32_t)(sub - p));
            if (op == 0x33) {
                for (i = 4; i < 0xa; i += 2)
                    w16(p + i, rnd() % 3 ? (uint16_t)rnd() : 0);
                g->p += 0xa;
            } else if (op == 0x3b) {
                w16(p + 4, variable(g));
                g->p += 6;
            } else {
                for (i = 4; i < 0xa; i += 2)
                    w16(p + i, rnd() % 2 ? (uint16_t)(rnd() % 0x40 - 0x20) : (uint16_t)rnd());
                for (i = 0xa; i < 0x16; i += 4) {
                    w16(p + i, rnd() % 3 ? (uint16_t)rnd() : 0);
                    w16(p + i + 2, rnd() % 2 ? 0 : variable(g));
                }
                g->p += 0x16;
            }
        } else if (op == 0x41) {
            /* an object's shadow: the target, a variable holding the
             * angles' record */
            w16(p + 2, (uint32_t)(sub - p));
            w16(p + 4, variable(g));
            g->p += 6;
        } else if (op == 0x4a) {
            /* a shadow: the target, a variable holding the angles' record,
             * the sun's direction */
            w16(p + 2, (uint32_t)(sub - p));
            w16(p + 4, variable(g));
            for (i = 6; i < 0xc; i += 2)
                w16(p + i, (uint16_t)rnd());
            g->p += 0xc;
        } else if (op == 0x23 || op == 0x3f) {
            w16(p + 2, (uint32_t)(sub - p));
            g->p += 4;
        } else if (op == 0x8a) {
            w32(p + 2, (uint32_t)(sub - p));
            g->p += 6;
        } else if (op == 0x5c) {
            w32(p + 2, (uint32_t)(uintptr_t)sub);
            g->p += 6;
        } else {
            /* through a reserved GLOBAL variable set to the address.  Not
             * where a context may be set: the variable would read the
             * context buffer instead (context_possible) */
            uint16_t v;
            uint32_t at;

            /* one variable per 0x5b: two sharing one would overwrite the
             * first's address, and a subroutine could call itself */
            if (reserved_next >= nreserved) {
                w16(p, 0x02);
                g->p += 2;
                break;
            }
            v = reserved_vars[reserved_next++];
            memcpy(&at, retail.pristine + VAR_TABLE + 4 * v, 4);
            w32(global + at, (uint32_t)(uintptr_t)sub);
            w16(p + 2, v);
            g->p += 4;
        }
        break;
    }
    default:
        w16(p, 0x02);
        g->p += 2;
        break;
    }
    /* the scenery opcodes move the eye or turn the view (the tile's and
     * the building's eye in the object, the approach lights' and runways'
     * heading), and a library may hold any of them: nothing after them
     * can count on the plain scene (0x36's landing) */
    if (op == 0x3d || op == 0x7f || op == 0x42 || op == 0x44 || op == 0x72 || op == 0x49 ||
        op == 0x63)
        scene_plain = scene_steady = 0;
}

static void emit_block(struct gen *g, uint32_t n)
{
    while (n--)
        emit_one(g);
}

/* The models: 'v', a context now and then (0x89), an object instruction
 * (one of the five the queue takes), a few instructions it skips to the end of when the object is
 * not drawn, and a return.  Made as map code: the map's state when they
 * run is not known. */
static void make_models(void)
{
    static const uint8_t first[] = { 0x3a, 0x4c, 0x3c, 0x2f, 0x77 };
    uint32_t m;
    int map = scene_is_map, plain = scene_plain;

    scene_is_map = 1;
    scene_plain = 0;
    scene_steady = 0;                           /* no scene yet: what the */
    scene_dca = 0;                              /* other side left */
    last_name[0] = 0;
    context_possible = 1;
    draw_weight = 5;
    for (m = 0; m < NMODELS; m++) {
        struct gen g;
        uint8_t *p = models + 0x100 * m, *obj;

        memset(p, 0, 0x100);
        w16(p, 0x76);
        g.p = p + 2;
        g.end = p + 0xc0;
        g.depth = 3;
        g.context = 0;
        if (rnd() % 4 == 0) {
            w16(g.p, 0x89);
            w32(g.p + 2, (uint32_t)(uintptr_t)context + CONTEXT_SIZE / 2);
            g.context = 1;
            g.p += 6;
        }
        /* only the five: any other first instruction is retail's crash
         * (docs/modules/g3d.md) */
        obj = g.p;
        g.p += emit_object(&g, g.p, first[rnd() % sizeof first]);
        emit_block(&g, rnd() % 4);
        w16(obj + 2, (uint32_t)(g.p - obj));
        w16(g.p, 0x22);
    }
    in_library = 1;
    for (m = 0; m < NLIBRARIES; m++) {
        struct gen g;
        uint8_t *p = libraries + 0x100 * m;

        memset(p, 0, 0x100);
        g.p = p;
        g.end = p + 0xc0;
        g.depth = 3;
        g.context = 0;
        emit_block(&g, 1 + rnd() % 4);
        w16(g.p, rnd() % 2 ? 0x22 : 0x00);
        library_length[m] = (uint32_t)(g.p + 2 - p) + rnd() % 8;
    }
    in_library = 0;
    {
        /* the far pieces' records near the eye (GLOBAL +0x564's latitude,
         * +0x56a's longitude), so their ellipses take it in now and then */
        uint32_t at = 0, i, k;

        /* now and then more far pieces than a frame's count of them */
        nscene_far = rnd() % 4 ? 1 + rnd() % 3 : 4 + rnd() % 5;
        nscene = nscene_far + rnd() % 4;
        in_library = 1;
        for (i = 0; i < nscene; i++) {
            uint8_t *p = scene_pieces + at;

            if (i < nscene_far) {
                uint32_t n = 1 + rnd() % 3;

                memset(p, 0, 0x44 * n);
                for (k = 0; k < n; k++) {
                    uint8_t *r = p + 0x44 * k;

                    w16(r, 0x0d);
                    w16(r + 2, 0x44);
                    w32(r + 0x14, rnd() % 2 ? 0x10000 + rnd() % 0x10000 : rnd());
                    w32(r + 0x1a, r32(global + 0x564) + rnd() % 0x200 - 0x100);
                    w16(r + 0x1e, r16(global + 0x56a));
                    w32(r + 0x20, r32(global + 0x56c) + rnd() % 0x200 - 0x100);
                    w16(r + 0x2e, rnd() % 4 ? (uint16_t)rnd() : (uint16_t)(0xf000 | rnd() % 0x100));
                    w32(r + 0x30, rnd() % 0x400);
                    w32(r + 0x34, rnd() % 0x400);
                    w16(r + 0x38, (uint16_t)rnd());
                    w16(r + 0x3a, (uint16_t)(rnd() % 0x200));
                }
                scene_piece_len[i] = 0x44 * n;
            } else {
                struct gen g;

                g.p = p;
                g.end = p + 0xc0;
                g.depth = 3;
                g.context = 0;
                /* a model into the second queue (0x75), drawn after the
                 * scene in the same frame */
                if (rnd() % 3 == 0) {
                    w16(g.p, 0x75);
                    w16(g.p + 2, (uint16_t)(models + 0x100 * (rnd() % NMODELS) - g.p));
                    g.p += 4;
                }
                emit_block(&g, 1 + rnd() % 4);
                /* a near piece FE gives with nothing in it, now and then */
                scene_piece_len[i] = rnd() % 10 ? (uint32_t)(g.p - p) : 0;
            }
            scene_piece_at[i] = at;
            at += (scene_piece_len[i] + 0xf) & ~0xfu;
        }
        nscene_records = rnd() % 6;
        for (i = 0, at = 0; i < nscene_records; i++) {
            uint8_t *p = scene_records + at;
            struct gen g;

            memset(p, 0, 0x100);
            p[0] = rnd() % 4 ? 0x65 : (uint8_t)rnd();
            g.p = p + 0xe;
            g.end = p + 0xc0;
            g.depth = 3;
            g.context = 0;
            emit_block(&g, 1 + rnd() % 3);
            scene_record_len[i] = (uint32_t)(g.p - p);
            scene_record_at[i] = at;
            at += 0x100;
        }
        /* and an area of nops that fills the 0xff8 bytes the areas
         * program has, give or take, as the first */
        if (nscene_records && rnd() % 4 == 0) {
            uint8_t *p = scene_records + 0x600;
            uint32_t len = 0xfee + 2 * (rnd() % 5), k;

            memset(p, 0, 0xe);
            p[0] = 0x65;
            for (k = 0; k < len; k += 2)
                w16(p + 0xe + k, 0x02);
            scene_record_at[0] = 0x600;
            scene_record_len[0] = 0xe + len;
        }
        in_library = 0;
    }
    scene_is_map = map;
    scene_plain = plain;
}

/* A program at programs+0: a few instructions and an end.  `contextual`
 * when it will run with a context already set. */
static uint32_t make_program(int contextual)
{
    struct gen g;
    uint32_t i;

    /* random words round it, but not over what make_models made for the
     * whole scenario (the models, libraries, scene pieces and records at
     * 0x10000..0x16600) nor those blocks' case defaults 0x20006 on */
    for (i = 0; i < PROGRAM_SIZE; i += 4)
        if (!(i >= 0x10000 && i < 0x17000) && !(i >= 0x30000 && i < 0x37000))
            w32(programs + i, rnd());
    g.p = programs + 0x10;
    g.end = programs + 0x8000;
    sub_next = programs + 0x8000;
    reserved_next = 0;
    context_possible = contextual;
    g.depth = 0;
    g.context = 0;
    programs[0x0e] = 0x76;            /* a model's 'v' before it, for +0x28 */
    /* G3D_SMALL: one drawing and nothing else, to find a minimal case */
    if (getenv("G3D_SMALL"))
        g.p += emit_drawing(&g, g.p);
    else
        emit_block(&g, 2 + rnd() % 24);
    w16(g.p, 0x00);
    if (counting)
        cover_programs++;
    return (uint32_t)(uintptr_t)(programs + 0x10);
}

/* ---- the operations ---------------------------------------------------------------- */

static void op_normalise(void)
{
    uint32_t *v = (uint32_t *)(global + 0x1200), i;

    for (i = 0; i < 3; i++)
        v[i] = rnd() % 8 == 0 ? 0 : spread();
    if (rnd() % 8 == 0)
        v[0] = v[1] = v[2] = 0;
    /* now and then tiny, where the shift clamps at bit 3 */
    if (rnd() % 6 == 0)
        for (i = 0; i < 3; i++)
            v[i] = (uint32_t)((int32_t)(rnd() % 31) - 15);
    put("+3c(%08x %08x %08x)", v[0], v[1], v[2]);
    if (counting) {
        uint32_t m = 0;

        for (i = 0; i < 3; i++)
            m |= v[i] ^ (uint32_t)((int32_t)v[i] >> 31);
        cover_norm[m ? 32 - __builtin_clz(m) : 0]++;
    }
    call_service(0x3c, 1, (uint32_t)(uintptr_t)v);
    put(" = %08x %08x %08x", v[0], v[1], v[2]);
}

/* +0x12a is the point table's pointer, into the image: usually left as it
 * is, sometimes anything for the call and put back after, as the drawing
 * reads the table through it. */
static void op_get(void)
{
    uint32_t v = rnd(), keep;

    memcpy(&keep, cur->image + 0x12a, 4);
    if (rnd() % 4 == 0)
        memcpy(cur->image + 0x12a, &v, 4);
    else
        v = 0;
    put("+40(%08x)", v);
    call_service(0x40, 0);
    memcpy(cur->image + 0x12a, &keep, 4);
}

static const uint32_t directed_registers[] = {
    0x11111111, 0x22222222, 0x33333333, 0x44444444, 0x55555555, 0x66666666, 0x77777777
};

static void call_directed(struct side *side, unsigned slot, unsigned nargs, uint32_t depth)
{
    cur = side;
    memcpy(regs_in, directed_registers, sizeof regs_in);
    call_target = *(uint32_t *)(side->link + slot);
    call_nargs = nargs;
    call_args[0] = depth;
    faulted = 0;
    counting = in_g3d = 1;
    if (__builtin_setjmp(fault_jb) == 0)
        call_regs();
    counting = in_g3d = 0;
}

static unsigned check_point_table(void)
{
    const uint32_t mask = 0x8d5; /* CF, PF, AF, ZF, SF, OF */
    const uint32_t value = 0x3b04679a;
    const int baseline = getenv("G3D_BASELINE_POINT_FLAGS") != NULL;
    unsigned differ = 0;

    for (unsigned side_index = 0; side_index < 2; side_index++) {
        struct side *side = side_index == 0 ? &retail : &ours;
        unsigned side_differ = 0, flag_changes = 0;
        uint32_t saved = *(uint32_t *)(side->image + 0x12a);

        *(uint32_t *)(side->image + 0x12a) = value;
        for (unsigned i = 0; i < 2; i++) {
            flags_seed = 0x202 | (i ? mask : 0);
            call_directed(side, 0x40, 0, 0);
            if (faulted || esp_after != saved_esp || regs_out[0] != value ||
                memcmp(regs_out + 1, directed_registers + 1, sizeof regs_out - 4) ||
                (flags_before & mask) != (flags_seed & mask))
                side_differ++;
            if (flags_before != flags_after) {
                flag_changes++;
                printf("G3D +0x40 %s %s: flags %08x -> %08x\n", side->name,
                       baseline && side == &ours ? "baseline observation" : "differs",
                       flags_before, flags_after);
            }
        }
        *(uint32_t *)(side->image + 0x12a) = saved;
        if (!baseline || side != &ours)
            side_differ += flag_changes;
        printf("G3D +0x40 directed %s: 2 vectors, %u flag changes, %u differ\n",
               side->name, flag_changes, side_differ);
        differ += side_differ;
    }
    flags_seed = 0;
    return differ;
}

/* The built DLL retains COFF names for its private test observations. */
static void *ours_coff_symbol(const char name[8])
{
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(ours.lo + ((IMAGE_DOS_HEADER *)ours.lo)->e_lfanew);
    const IMAGE_SECTION_HEADER *sections = IMAGE_FIRST_SECTION(nt);
    const long offset = nt->FileHeader.PointerToSymbolTable;
    const uint32_t count = nt->FileHeader.NumberOfSymbols;
    FILE *file = fopen("G3D_ours.dll", "rb");
    void *address = NULL;

    if (!file)
        return NULL;
    for (unsigned i = 0; offset > 0 && i < count; ) {
        IMAGE_SYMBOL symbol;
        int section;

        if (fseek(file, offset + i * IMAGE_SIZEOF_SYMBOL, SEEK_SET) ||
            fread(&symbol, IMAGE_SIZEOF_SYMBOL, 1, file) != 1)
            break;
        i += 1 + symbol.NumberOfAuxSymbols;
        section = symbol.SectionNumber;
        if (section > 0 && section <= nt->FileHeader.NumberOfSections &&
            !memcmp(symbol.N.ShortName, name, 8)) {
            address = ours.lo + sections[section - 1].VirtualAddress + symbol.Value;
            break;
        }
    }
    fclose(file);
    return address;
}

static int load_scale_scratch(uint32_t **modeled_edi, uint32_t **modeled_ebx)
{
    *modeled_edi = ours_coff_symbol("_g3d_edi");
    *modeled_ebx = ours_coff_symbol("_g3d_ebx");
    return *modeled_edi && *modeled_ebx;
}

/* Fixed 0x27 programs. The retail trap observes LOOP executing in hardware.
 * Its controlled stop transfers to the same landing pad as a repaired call,
 * without setting faulted or attempting another table read. */
enum { FACET_RETURN = 0x206f1a0d, FACET_LOOP = 0x206f1a10,
       FACET_AGAIN = 0x206f1a02, FACET_EXIT = 0x206f1a12 };
enum { FACET_Y = 0, FACET_GLOBAL = 1 };
struct facet_step {
    uint32_t continuation, merged, counter, target, vertices, cursor, loop_sp_delta;
};

struct facet_observation {
    struct facet_step steps[2];
    uint32_t vertices[12][4];
    uint32_t close_ecx, close_edx;
    unsigned nsteps, nvertices, closes, stopped, marker, cleared;
};
static struct facet_observation facet_seen;
static uint32_t facet_returns[12];
static unsigned facet_budget;
static int facet_has_following;
static uint32_t facet_returned, facet_merged, facet_trap;
static uint8_t facet_bytes[3];
static uint32_t facet_header_sp, facet_program, facet_return_cursor;
static const uint32_t *facet_esi, *facet_ecx;
static int facet_has_edges;
typedef void (*flat_observer_fn)(uint32_t, uint32_t, uint32_t);

static uint32_t STDCALL __attribute__((used)) facet_vertex(const uint32_t *args, uint32_t ecx_in)
{
    unsigned index = facet_seen.nvertices++;
    uint32_t result = ecx_in;

    if (index < sizeof facet_returns / sizeof *facet_returns) {
        memcpy(facet_seen.vertices[index], args, sizeof facet_seen.vertices[index]);
        if (facet_returns[index] == FACET_GLOBAL)
            result = (uint32_t)(uintptr_t)global;
        else if (facet_returns[index] != FACET_Y)
            result = facet_returns[index];
    }
    w32(global + 0x2f0, r32(global + 0x2f0) + 1);
    return result;
}

void facet_vertex_entry(void);
__asm__(".text\n_facet_vertex_entry:\n\t"
        "pushl %eax\n\tpushl %edx\n\tleal 12(%esp),%eax\n\tpushl %ecx\n\tpushl %eax\n\t"
        "call _facet_vertex@8\n\tmovl %eax,%ecx\n\t"
        "popl %edx\n\tpopl %eax\n\tret $16\n");

static void __attribute__((fastcall)) facet_close(uint32_t ecx_in, uint32_t edx_in, uint32_t surface)
{
    facet_seen.close_ecx = ecx_in;
    facet_seen.close_edx = edx_in;
    facet_seen.closes += surface == (uint32_t)(uintptr_t)(window_rec + 0x80) ? 1 : 2;
}

static int facet_record(uint32_t continuation, uint32_t merged, uint32_t counter, uint32_t target,
                        uint32_t cursor, uint32_t sp)
{
    unsigned index = facet_seen.nsteps++;

    if (index < sizeof facet_seen.steps / sizeof *facet_seen.steps)
        facet_seen.steps[index] = (struct facet_step){continuation, merged, counter, target,
                                                      facet_seen.nvertices, cursor - facet_program,
                                                      sp - facet_header_sp};
    /* The following opcode is present only at the expected loop exit. */
    if (target == FACET_EXIT)
        facet_seen.stopped = !facet_has_following || facet_seen.nsteps != facet_budget;
    else
        facet_seen.stopped = facet_seen.nsteps >= facet_budget;
    facet_seen.stopped |= sp != facet_header_sp;
    return facet_seen.stopped;
}

typedef void (*facet_observer)(uint32_t, uint32_t, uint32_t);
static void facet_c_boundary(uint32_t continuation, uint32_t merged, uint32_t counter)
{
    if (facet_record(continuation, merged, counter, counter ? FACET_AGAIN : FACET_EXIT,
                     facet_return_cursor, facet_header_sp))
        fault_land();
}

static void facet_edge_observer(uint32_t at, uint32_t first, uint32_t second)
{
    (void)second;
    switch (at) {
    case FACET_AGAIN:
        facet_header_sp = first;
        break;
    case FACET_RETURN:
        facet_returned = first;
        break;
    case FACET_LOOP:
        facet_merged = first;
        break;
    case FACET_AGAIN + 1:
    case FACET_EXIT:
        if (facet_record(facet_returned, facet_merged, *facet_ecx,
                         at == FACET_EXIT ? FACET_EXIT : FACET_AGAIN, *facet_esi, first))
            fault_land();
        break;
    }
}

static LONG WINAPI facet_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *context = exception->ContextRecord;
    DWORD code = exception->ExceptionRecord->ExceptionCode;
    uint32_t address = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;

    if (!in_g3d || cur != &retail)
        return EXCEPTION_CONTINUE_SEARCH;
    if (code == EXCEPTION_BREAKPOINT && (address == FACET_RETURN || address == FACET_LOOP || address == FACET_AGAIN)) {
        unsigned index = address == FACET_AGAIN ? 2 : address == FACET_LOOP;

        if (index == 2)
            facet_header_sp = context->Esp;
        else if (index)
            facet_merged = context->Ecx;
        else
            facet_returned = context->Ecx;
        *(uint8_t *)(uintptr_t)address = facet_bytes[index];
        facet_trap = address;
        context->Eip = address;
        context->EFlags |= 0x100;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code == EXCEPTION_SINGLE_STEP && facet_trap) {
        uint32_t stepped = facet_trap;

        *(uint8_t *)(uintptr_t)facet_trap = 0xcc;
        facet_trap = 0;
        context->EFlags &= ~0x100u;
        if (stepped == FACET_LOOP &&
            facet_record(facet_returned, facet_merged, context->Ecx, context->Eip,
                         facet_has_edges ? context->Esi : facet_return_cursor, context->Esp)) {
            context->Eip = (DWORD)(uintptr_t)fault_land;
            context->Esp = saved_esp - 64;
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

struct facet_vector {
    const char *name;
    uint16_t count, raw, away, steps;
    uint32_t points[3][3];
    uint32_t returns[4];
    uint32_t merged[2];
    unsigned submissions[2], closes;
    unsigned terminal_is_crossing;
};

static unsigned check_flat_facets(unsigned *faults)
{
    enum { CANARY = 0x5a, MARKER = 0x19781a10 };
    static const struct facet_vector vectors[] = {
        {"safe-signed-index", 2, 0, 0, 1, {{0,7,128},{1,11,128}},
         {0xabcd1234,0x1234}, {1}, {2}, 1, 0},
        {"facing-away", 2, 0, 1, 0, {{0}}, {0}, {0}, {0}, 0, 0},
        {"count-zero", 0, 0, 0, 1, {{0,7,128},{1,11,128}}, {0}, {0xffff}, {2}, 0, 0},
        {"count-one", 1, 0, 0, 2, {{0,7,128},{1,0x10000,0x20000},{2,11,128}},
         {0}, {0x10000,0xffff}, {2,3}, 0, 0},
        {"count-two-global", 2, 0, 0, 2, {{0,7,128},{1,11,128},{2,23,128}},
         {0,FACET_GLOBAL}, {1,0}, {2,3}, 0, 0},
        {"negative-y", 2, 0, 0, 1, {{0,7,0x20000},{1,0xffff0000,0x20000}},
         {0}, {0xffff0001}, {2}, 0, 0},
        {"repeat-rejection", 2, 0, 0, 1, {{129,7,128},{130,0x10001,128}},
         {0}, {0x10001}, {0}, 0, 0},
        {"first-and-repeat-downstream-rejection", 2, 0, 0, 1,
         {{0,0x18000,0x10000},{0x20000,0x1a000,0x10000}},
         {0}, {0x10001}, {0}, 0, 1},
        {"reenter-accept", 2, 0, 0, 1, {{129,7,128},{0,11,128}},
         {0x67890000}, {1}, {2}, 1, 0},
        {"reenter-reject", 2, 0, 0, 1,
         {{0x11000,0x18000,0x10000},{0,0x28000,0x10000}},
         {0}, {0x20001}, {0}, 0, 0},
        {"zero-depth", 2, 0, 0, 1, {{0,0,0},{0,0,0}}, {0}, {1}, {2}, 1, 0},
        {"raw-zero-depth", 2, 2, 0, 1, {{4,7,0},{9,11,0}}, {0}, {1}, {2}, 1, 0},
        {"crossing-clamp", 2, 0, 0, 1, {{-128,0,128},{-129,130,129}},
         {0}, {1}, {2}, 1, 0},
        /* The outbound X crossing is inside Y-high. The inbound crossing
         * clips at Y-high and submits, leaving the reloaded vertex outside. */
        {"reenter-crossing-then-reject", 3, 0, 0, 2, {{127,0,128},{129,200,128},{0,256,128}},
         {0,0,0x67890000}, {2,1}, {2,3}, 1, 0},
        {"facing-away-wrapped", 0x8002, 0, 1, 0, {{0}}, {0}, {0}, {0}, 0, 0},
        {"count-one-zero-high", 1, 0, 0, 1, {{0,7,128},{1,11,128}},
         {0}, {0}, {2}, 0, 0},
    };
    static const uint32_t traps[] = {FACET_RETURN, FACET_LOOP, FACET_AGAIN};
    DWORD protection, old;
    void *trap_span = (void *)(uintptr_t)FACET_AGAIN;
    size_t trap_size = FACET_LOOP - FACET_AGAIN + 1;
    enum { FACET_WIDE_SKIP = 0x10012 };
    uint8_t *guard = VirtualAlloc(NULL, 0x15000, MEM_RESERVE, PAGE_NOACCESS);
    uint8_t *points, *program, *wide_target;
    struct facet_observation reference;
    facet_observer *observer = ours_coff_symbol("_g3dfcb");
    flat_observer_fn *edges = ours_coff_symbol("_g3dflb");

    facet_has_edges = edges != NULL;
    facet_esi = ours_coff_symbol("_g3d_esi");
    facet_ecx = ours_coff_symbol("_g3d_ecx");
    void *handler;
    unsigned differ = 0;

    if (!observer || !guard ||
        !VirtualAlloc(guard + 0x1000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x3000, 0x1000, MEM_COMMIT, PAGE_READWRITE)) {
        fputs("g3ddiff: facet test setup failed\n", stderr);
        exit(2);
    }
    points = guard + 0x2000 - 64;
    program = guard + 0x4000 - 64;
    wide_target = program + FACET_WIDE_SKIP;
    if (!VirtualAlloc(guard + 0x13000, 0x1000, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    /* The unwrapped 0x8002 skip has its own valid, distinguishable successor. */
    w16(wide_target, 0x8f);
    w32(wide_target + 2, MARKER ^ 0x01010101);
    w16(wide_target + 6, 0);
    handler = AddVectoredExceptionHandler(1, facet_breakpoint);
    if (!handler) exit(2);
    if (!VirtualProtect(trap_span, trap_size, PAGE_EXECUTE_READWRITE, &protection)) exit(2);
    for (unsigned i = 0; i < sizeof traps / sizeof *traps; i++) {
        uint8_t *address = (uint8_t *)(uintptr_t)traps[i];

        facet_bytes[i] = *address;
        *address = 0xcc;
    }
    FlushInstructionCache(GetCurrentProcess(), trap_span, trap_size);
    *observer = facet_c_boundary;
    if (edges)
        *edges = facet_edge_observer;
    facet_program = (uint32_t)(uintptr_t)program;
    facet_return_cursor = facet_program;
    SET_SLOT(hg2d, 0x40, facet_close);
    SET_SLOT(hg2d, 0x44, facet_vertex_entry);

    for (unsigned i = 0; i < sizeof vectors / sizeof *vectors; i++) {
        const struct facet_vector *vector = vectors + i;
        uint8_t points_before[64], code_before[64];
        unsigned following = (uint16_t)(14 + 2 * vector->count);
        uint32_t first_merge = vector->merged[0];
        int safe;
        unsigned vector_differ = 0, vector_faults = 0;

        if (vector->returns[1] == FACET_GLOBAL)
            first_merge |= (uint32_t)(uintptr_t)global & 0xffff0000u;
        safe = vector->away || (vector->steps == 1 ? first_merge : vector->merged[1]) == 1;
        memset(points_before, CANARY, sizeof points_before);
        memset(code_before, 0, sizeof code_before);
        for (unsigned j = 0; j < 3; j++) {
            memcpy(points_before + 16 * j, vector->points[j], 12);
            w16(points_before + 16 * j + 12, 0);
        }
        w16(code_before, 0x27);
        w16(code_before + 2, vector->count);
        w32(code_before + 10, vector->away);
        w16(code_before + 14, 0xffff);
        w16(code_before + 16, 0);
        w16(code_before + 18, 1);
        if (safe) {
            w16(code_before + following, 0x8f);
            w32(code_before + following + 2, MARKER);
        }
        code_before[63] = CANARY;
        facet_has_following = safe;

        for (unsigned j = 0; j < 2; j++) {
            struct side *side = j ? &ours : &retail;
            struct facet_step *step = facet_seen.steps;
            int bad;

            memset(&facet_seen, 0, sizeof facet_seen);
            memset(facet_returns, 0, sizeof facet_returns);
            memcpy(facet_returns, vector->returns, sizeof vector->returns);
            facet_budget = vector->steps ? vector->steps : 1;
            memcpy(side->image, side->pristine, IMAGE_SIZE);
            memcpy(points, points_before, sizeof points_before);
            memcpy(program, code_before, sizeof code_before);
            memset(window_rec, CANARY, sizeof window_rec);
            memset(global, 0, sizeof global);
            side->length = 0;
            w16(side->image + 0xf6, vector->raw);
            w16(side->image + 0x159, 0);
            w32(side->image + 0x12a, (uint32_t)(uintptr_t)(points + 16));
            w32(side->image + 0x161, (uint32_t)(uintptr_t)window_rec);
            w16(global + 0xcb6, 1);
            w32(global + 0x1194, (uint32_t)(uintptr_t)window_rec);
            call_directed(side, 0x1c, 1, (uint32_t)(uintptr_t)program);
            if (faulted) {
                printf("G3D facet fault: %s %s\n", vector->name, side->name);
                vector_faults++;
                continue;
            }
            facet_seen.marker = r32(global + 0x1298);
            facet_seen.cleared = r16(global + 0xc90) == 0 && side->image[0x125] == 0;
            bad = facet_seen.nsteps != vector->steps ||
                  facet_seen.closes != vector->closes || facet_seen.stopped != !safe ||
                  (vector->raw && vector->closes && facet_seen.close_ecx != 0) ||
                  facet_seen.marker != (safe ? MARKER : 0) ||
                  (safe && (!facet_seen.cleared || esp_after != saved_esp)) ||
                  memcmp(program, code_before, sizeof code_before) ||
                  memcmp(points, points_before, sizeof points_before) ||
                  window_rec[0x7f] != CANARY || window_rec[0x81] != CANARY;
            for (unsigned k = 0; k < vector->steps; k++) {
                uint32_t expected = k ? vector->merged[k] : first_merge;

                bad |= step[k].merged != expected || step[k].counter != expected - 1u ||
                       step[k].target != (expected == 1 ? FACET_EXIT : FACET_AGAIN) ||
                       step[k].vertices != vector->submissions[k] || step[k].loop_sp_delta != 0 ||
                       (facet_has_edges && step[k].cursor != 18 + 2 * k);
            }
            if (vector->terminal_is_crossing)
                bad |= step[0].continuation == vector->points[1][1] ||
                       step[0].continuation == vector->points[0][1];
            if (vector->returns[1] == FACET_GLOBAL)
                bad |= step[0].continuation != (uint32_t)(uintptr_t)global;
            if (i == 10 || i == 11)
                bad |= facet_seen.vertices[1][1] != (vector->raw ? 9u : 0u) ||
                       facet_seen.vertices[1][2] != (vector->raw ? 11u : 0u) ||
                       facet_seen.vertices[1][3] != (vector->raw ? 0u : 0x10000u);
            if (i == 12)
                bad |= facet_seen.vertices[1][1] != (uint32_t)-128 ||
                       facet_seen.vertices[1][2] != 128 || facet_seen.vertices[1][3] != 128;
            if (i == 13)
                bad |= step[1].continuation != 256;
            if (!j)
                reference = facet_seen;
            else if (!vector_faults)
                bad |= memcmp(&reference, &facet_seen, sizeof reference) != 0;
            printf("G3D facet %s %s: steps %u vertices %u close %u stop %u",
                   vector->name, side->name, facet_seen.nsteps, facet_seen.nvertices,
                   facet_seen.closes, facet_seen.stopped);
            for (unsigned k = 0; k < facet_seen.nsteps && k < 2; k++) {
                printf(" %08x/%08x/%08x/%08x", step[k].continuation, step[k].merged,
                       step[k].counter, step[k].target);
                if (facet_has_edges)
                    printf("/%08x/%08x", step[k].cursor, step[k].loop_sp_delta);
            }
            printf(" %s\n", bad ? "FAIL" : "PASS");
            for (unsigned k = 0; j && k < facet_seen.nsteps && k < reference.nsteps && k < 2; k++) {
                if (reference.steps[k].continuation != step[k].continuation)
                    printf("G3D facet %s ours terminal ECX event %u: %08x != %08x\n",
                           vector->name, k, reference.steps[k].continuation, step[k].continuation);
                if (reference.steps[k].target != step[k].target)
                    printf("G3D facet %s ours target event %u: %08x != %08x\n",
                           vector->name, k, reference.steps[k].target, step[k].target);
                if (step[k].loop_sp_delta)
                    printf("G3D facet %s ours %s loop_sp_delta event %u: %08x != %08x\n",
                           vector->name, step[k].target == FACET_AGAIN ? "taken" : "exit",
                           k, reference.steps[k].loop_sp_delta, step[k].loop_sp_delta);
            }
            vector_differ |= !!bad;
        }
        *faults += vector_faults;
        if (!vector_faults)
            differ += vector_differ;
    }

    SET_SLOT(hg2d, 0x40, w_polygon);
    SET_SLOT(hg2d, 0x44, w_vertex);
    *observer = NULL;
    if (edges)
        *edges = NULL;
    for (unsigned i = 0; i < sizeof traps / sizeof *traps; i++)
        *(uint8_t *)(uintptr_t)traps[i] = facet_bytes[i];
    VirtualProtect(trap_span, trap_size, protection, &old);
    FlushInstructionCache(GetCurrentProcess(), trap_span, trap_size);
    RemoveVectoredExceptionHandler(handler);
    VirtualFree(guard, 0, MEM_RELEASE);
    printf("G3D facet directed: %u vectors, %u differ\n",
           (unsigned)(sizeof vectors / sizeof *vectors), differ);
    return differ;
}

/* Directed 0x36 programs. The random lane keeps its EBX-preserving stub. */
enum { ROW_TAIL = 0x206e3f6e, ROW_RETURN = 0x206e3f7d, ROW_AGAIN = 0x206e3f4c };
enum { ROW_X = 0x140, ROW_Y = 7, ROW_LOOKUP = 0x223, ROW_LOOKUP_ALT = 0x305,
       ROW_STEP_Y = 0x4000, ROW_X_REJECT = 64, ROW_REJECT_MUTANT = 0x800 };
enum { ROW_CODE_SIZE = 0x800, ROW_MARKER = 0x36000000, ROW_CANARY = 0x5a };
struct row_observation {
    uint32_t tail, pc, remaining, calls, incoming_ebx, incoming_eax, incoming_ecx, incoming_edx;
    uint32_t args[4];
    unsigned boundaries, stopped;
};
static struct row_observation row_seen;
static uint32_t row_lookup, row_start;
static uint8_t row_tail_byte;
static int row_stepping, row_lookup_taken;

static uint32_t STDCALL __attribute__((used)) row_point(const uint32_t *args, uint32_t incoming_ebx,
                                                       uint32_t incoming_eax, uint32_t incoming_ecx,
                                                       uint32_t incoming_edx)
{
    row_seen.calls++;
    memcpy(row_seen.args, args, sizeof row_seen.args);
    row_seen.incoming_ebx = incoming_ebx;
    row_seen.incoming_eax = incoming_eax;
    row_seen.incoming_ecx = incoming_ecx;
    row_seen.incoming_edx = incoming_edx;
    return row_lookup_taken ? row_lookup : incoming_ebx;
}

void row_point_entry(void);
__asm__(".text\n_row_point_entry:\n\t"
        "pushl %edx\n\tpushl %ecx\n\tpushl %eax\n\tpushl %ebx\n\t"
        "leal 20(%esp),%eax\n\tpushl %eax\n\tcall _row_point@20\n\t"
        "movl %eax,%ebx\n\tmovl $0x24a024a0,%eax\n\t"
        "movl $0x24c024c0,%ecx\n\tmovl $0x24d024d0,%edx\n\tret $16\n");

static uint32_t row_offset(uint32_t tail)
{
    return 0x1e + ((tail + 15u) >> 4);
}

static int row_record(uint32_t tail, uint32_t pc, uint32_t remaining)
{
    row_seen.tail = tail;
    row_seen.pc = pc;
    row_seen.remaining = remaining;
    row_seen.boundaries++;
    row_seen.stopped = remaining || pc - row_start >= ROW_CODE_SIZE - 8;
    return row_seen.stopped;
}

typedef void (*row_observer)(uint32_t, uint32_t, uint32_t);
static void row_c_boundary(uint32_t tail, uint32_t pc, uint32_t remaining)
{
    /* Stop safely at distant landings even if the PC store was skipped. */
    int stopped = row_record(tail, pc, remaining);

    if (!remaining)
        row_seen.pc = r32(ours.image + 0x126);
    if (stopped)
        fault_land();
}

static LONG WINAPI row_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *context = exception->ContextRecord;
    DWORD code = exception->ExceptionRecord->ExceptionCode;
    uint32_t address = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;
    int stopped;

    if (!in_g3d || cur != &retail)
        return EXCEPTION_CONTINUE_SEARCH;
    if (code == EXCEPTION_SINGLE_STEP && row_stepping) {
        row_stepping = 0;
        *(uint8_t *)(uintptr_t)ROW_TAIL = 0xcc;
        context->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    if (address == ROW_TAIL) {
        row_seen.tail = context->Ebx;
        *(uint8_t *)(uintptr_t)ROW_TAIL = row_tail_byte;
        row_stepping = 1;
        context->Eip = ROW_TAIL;
        context->EFlags |= 0x100;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (address == ROW_RETURN)
        stopped = row_record(row_seen.tail, r32(retail.image + 0x126), context->Ecx);
    else if (address == ROW_AGAIN)
        stopped = row_record(context->Ebx, 0, context->Ecx);
    else
        return EXCEPTION_CONTINUE_SEARCH;
    if (stopped) {
        context->Eip = (DWORD)(uintptr_t)fault_land;
        context->Esp = saved_esp - 64;
    } else {
        /* ROW_RETURN is the handler's one-byte RET. */
        context->Eip = *(uint32_t *)(uintptr_t)context->Esp;
        context->Esp += 4;
    }
    return EXCEPTION_CONTINUE_EXECUTION;
}

struct row_vector {
    const char *name;
    uint16_t count, last_y, last_z;
    int32_t x, y, z;
    uint32_t lookup, tail;
    unsigned first_mask, ninth_mask, submissions, address_tail, lookup_taken;
};

static unsigned check_masked_rows(unsigned *faults)
{
    static const struct row_vector vectors[] = {
        {"one-clear", 1, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0},
        {"stepped-clear", 2, 1, 4, 0, 0, 0, 0, ROW_STEP_Y, 0, 0, 0, 0, 0},
        {"step-after-lookup", 2, 1, 4, 0, 0, 0, ROW_LOOKUP, ROW_STEP_Y, 1, 0, 1, 0, 1},
        {"reject-x-equality", 1, 0, 0, 64, 0, 64, 0, ROW_X_REJECT, 1, 0, 0, 0, 0},
        {"reject-y-equality", 1, 0, 0, 32, 64, 64, 0, 32, 1, 0, 0, 0, 0},
        {"pass-negative-x-equality", 1, 0, 0, -64, 0, 64, 0, ROW_X, 1, 0, 1, 0, 0},
        {"reject-negative-x-beyond", 1, 0, 0, -65, 0, 64, 0, (uint32_t)-65, 1, 0, 0, 0, 0},
        {"pass-negative-y-equality", 1, 0, 0, 32, -64, 64, 0, ROW_X, 1, 0, 1, 0, 0},
        {"reject-negative-y-beyond", 1, 0, 0, 32, -65, 64, 0, 32, 1, 0, 0, 0, 0},
        {"negative-tail", 1, 0, 0, -64, 0, 32, 0, (uint32_t)-64, 1, 0, 0, 0, 0},
        {"negative-wrap", 1, 0, 0, -8, 0, 4, 0, (uint32_t)-8, 1, 0, 0, 0, 0},
        {"last-nonwrapping-tail", 1, 0, 0, -16, 0, 4, 0, 0xfffffff0u, 1, 0, 0, 0, 0},
        {"first-wrapping-tail", 1, 0, 0, -15, 0, 4, 0, 0xfffffff1u, 1, 0, 0, 0, 0},
        {"preserved-screen-x", 1, 0, 4, 0, 0, 0, 0, ROW_X, 1, 0, 1, 0, 0},
        {"device-lookup", 1, 0, 4, 0, 0, 0, ROW_LOOKUP, ROW_LOOKUP, 1, 0, 1, 0, 1},
        {"device-lookup-zero", 1, 0, 4, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1},
        {"carry-ninth-lookup", 9, 0, 4, 0, 0, 0, ROW_LOOKUP_ALT, ROW_LOOKUP_ALT, 0, 1, 1, 0, 1},
        {"carry-ninth-clear", 9, 0, 4, 0, 1024, 0, 0, 1024, 0, 0, 0, 0, 0},
        {"count-zero", 0, 0, 4, 0, 0, 0, 0, ROW_X, 1, 0, 1, 0, 0},
    };
    row_observer *observer = ours_coff_symbol("_g3drcb");
    uint8_t *guard = VirtualAlloc(NULL, 0x5000, MEM_RESERVE, PAGE_NOACCESS);
    uint8_t *program, *points;
    uint8_t *trap = (uint8_t *)(uintptr_t)ROW_AGAIN;
    uint8_t again_byte, return_byte;
    DWORD protection, previous;
    void *handler;
    unsigned differ = 0, expected_differences = 0;
    const int baseline = getenv("G3D_BASELINE_ROW") != NULL;

    if (!observer || !guard ||
        !VirtualAlloc(guard + 0x1000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x3000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualProtect(trap, ROW_RETURN - ROW_AGAIN + 1, PAGE_EXECUTE_READWRITE, &protection))
        exit(2);
    program = guard + 0x2000 - ROW_CODE_SIZE;
    points = guard + 0x4000 - 64;
    row_start = (uint32_t)(uintptr_t)program;
    handler = AddVectoredExceptionHandler(1, row_breakpoint);
    if (!handler)
        exit(2);
    again_byte = *trap;
    row_tail_byte = *(uint8_t *)(uintptr_t)ROW_TAIL;
    return_byte = *(uint8_t *)(uintptr_t)ROW_RETURN;
    *(uint8_t *)(uintptr_t)ROW_TAIL = *(uint8_t *)(uintptr_t)ROW_RETURN = 0xcc;
    *observer = row_c_boundary;
    SET_SLOT(hg2d, 0x24, row_point_entry);

    for (unsigned i = 0; i < sizeof vectors / sizeof *vectors; i++) {
        const struct row_vector *vector = vectors + i;
        uint8_t code[ROW_CODE_SIZE], point_canaries[64];
        int baseline_witness = baseline && vector->lookup_taken && vector->tail == vector->lookup;

        memset(code, 0, sizeof code);
        memset(point_canaries, ROW_CANARY, sizeof point_canaries);
        w16(code, 0x36);
        w16(code + 6, vector->last_z);
        w16(code + 10, vector->last_y);
        w16(code + 12, vector->last_z);
        w16(code + 0x0e, vector->count);
        code[0x1e] = vector->first_mask;
        if (vector->count == 9) {
            code[0x26] = !vector->ninth_mask;
            code[0x27] = vector->ninth_mask;
        }
        /* Mark the correct and deliberately mutated landings. All finish
         * through 0x00 and a normal +0x1c return. */
        const uint32_t landings[] = {vector->tail, ROW_X, ROW_LOOKUP, ROW_REJECT_MUTANT};
        for (unsigned k = 0; k < sizeof landings / sizeof *landings; k++) {
            unsigned offset = row_offset(landings[k]);

            if (offset < sizeof code - 8 && !vector->address_tail) {
                w16(code + offset, 0x8f);
                w32(code + offset + 2, ROW_MARKER | offset);
            }
        }
        code[sizeof code - 1] = ROW_CANARY;
        *trap = vector->count ? again_byte : 0xcc;
        FlushInstructionCache(GetCurrentProcess(), trap, ROW_RETURN - ROW_AGAIN + 1);

        for (unsigned j = 0; j < 2; j++) {
            struct side *side = j ? &ours : &retail;
            uint32_t tail = (baseline_witness && j) ? ROW_X : vector->tail;
            uint32_t remaining = vector->count ? 0 : UINT32_MAX;
            uint32_t depth = vector->last_z * 0x4000u + vector->z;
            unsigned offset, marker;
            int bad, allow_stop;

            if (vector->address_tail) {
                tail = (uint32_t)(uintptr_t)(side->image + 0x104);
                printf("G3D row first end %s: %08x\n", side->name, tail);
            }
            offset = row_offset(tail);
            allow_stop = remaining || offset >= ROW_CODE_SIZE - 8;
            memset(&row_seen, 0, sizeof row_seen);
            row_lookup = vector->lookup;
            row_lookup_taken = vector->lookup_taken;
            memcpy(side->image, side->pristine, IMAGE_SIZE);
            memcpy(program, code, sizeof code);
            memcpy(points, point_canaries, sizeof point_canaries);
            memset(window_rec, ROW_CANARY, sizeof window_rec);
            window_rec[0] |= 0x80;
            memset(global, 0, sizeof global);
            memset(view_block, 0, sizeof view_block);
            side->length = 0;
            w16(side->image + 0x159, 0);
            w32(side->image + 0x12a, (uint32_t)(uintptr_t)points);
            w32(side->image + 0x161, (uint32_t)(uintptr_t)window_rec);
            w32(global + 0x1194, (uint32_t)(uintptr_t)window_rec);
            w32(global + 0x1198, (uint32_t)(uintptr_t)view_block);
            w32(view_block + 4, ROW_X);
            w32(view_block + 0xc, ROW_Y);
            w32(global + 0x320, 4096);
            w32(global + 0xcdc, (uint32_t)(-4 * vector->x));
            w32(global + 0xce0, (uint32_t)(-4 * vector->y));
            w32(global + 0xce4, (uint32_t)(-4 * vector->z));
            w16(global + 0xce8, 0x4000);
            w16(global + 0xcf0, 0x4000);
            w16(global + 0xcf8, 0x4000);
            call_directed(side, 0x1c, 1, row_start);
            if (faulted || row_seen.boundaries != 1 ||
                (row_seen.stopped && !allow_stop) ||
                (!row_seen.stopped && esp_after != saved_esp) ||
                memcmp(program, code, sizeof code) ||
                window_rec[0] != (row_seen.calls ? ROW_CANARY : (ROW_CANARY | 0x80)) ||
                window_rec[0x7f] != ROW_CANARY || window_rec[0x81] != ROW_CANARY ||
                memcmp(points, point_canaries, sizeof point_canaries)) {
                printf("G3D row fault or guard: %s %s\n", vector->name, side->name);
                (*faults)++;
                continue;
            }
            marker = r32(global + 0x1298);
            bad = row_seen.tail != tail || row_seen.remaining != remaining ||
                  row_seen.pc != (remaining ? 0 : row_start + offset) ||
                  row_seen.stopped != (unsigned)allow_stop ||
                  marker != (allow_stop ? 0 : ROW_MARKER | offset) ||
                  row_seen.calls != vector->submissions;
            if (vector->submissions)
                bad |= row_seen.args[0] != (uint32_t)(uintptr_t)(window_rec + 0x80) ||
                       row_seen.args[1] != ROW_X || row_seen.args[2] != ROW_Y ||
                       row_seen.args[3] != depth / 4096 ||
                       (row_seen.incoming_ebx != ROW_X && !(baseline && j)) ||
                       row_seen.incoming_eax != (uint32_t)(uintptr_t)hg2d ||
                       row_seen.incoming_ecx != ROW_Y || row_seen.incoming_edx != depth % 4096;
            if (vector->last_y)
                bad |= r32(side->image + 0xc4) != ROW_STEP_Y;
            printf("G3D row %s %s: tail %08x offset %08x marker %08x count %08x calls %u %s\n",
                   vector->name, side->name, row_seen.tail,
                   row_seen.pc ? row_seen.pc - row_start : 0, marker, row_seen.remaining, row_seen.calls,
                   bad ? "DIFF" : baseline_witness && j ? "BASELINE" : "PASS");
            differ += bad;
            expected_differences += !bad && baseline_witness && j;
        }
    }
    SET_SLOT(hg2d, 0x24, w_point);
    *observer = NULL;
    *trap = again_byte;
    *(uint8_t *)(uintptr_t)ROW_TAIL = row_tail_byte;
    *(uint8_t *)(uintptr_t)ROW_RETURN = return_byte;
    VirtualProtect(trap, ROW_RETURN - ROW_AGAIN + 1, protection, &previous);
    FlushInstructionCache(GetCurrentProcess(), trap, ROW_RETURN - ROW_AGAIN + 1);
    RemoveVectoredExceptionHandler(handler);
    VirtualFree(guard, 0, MEM_RELEASE);
    printf("G3D row directed: %u vectors, %u baseline differences, %u differ\n",
           (unsigned)(sizeof vectors / sizeof *vectors), expected_differences, differ);
    return differ;
}

/* Each vector must account for its own repairs on each DLL. */
static unsigned check_hg2d_scale(void)
{
    static const struct {
        const char *name;
        uint32_t depth;
        uint16_t d42;
        uint32_t divisor;
        unsigned repairs;
        hg2d_scale_result pinned;
    } vectors[] = {
        {"zero divisor", 37, 24, 0, 1, {0}},
        {"signed remainder", (uint32_t)-9, 24, 7, 0, {0}},
        {"positive saturation", INT32_MAX, 0, 1, 1, {0}},
        {"negative saturation", INT32_MIN, 0, 1, 1, {0}},
        {"minimum numerator / -1", INT32_MIN, 23, UINT32_MAX, 1, {0}},
        {"shift wrap", 37, 25, 11, 0, {0}},
        {"full shift count", 37, 0xfff8, 11, 0, {0}},
        {"negative dividend / zero", (uint32_t)-37, 24, 0, 1, {0x80000001u, 32, 0x7fffffffu}},
        {"minimum quotient / -1", 0x40000000u, 24, UINT32_MAX, 0, {(uint32_t)INT32_MIN, 32, 0}},
    };
    const unsigned long initial_repairs = cover_divfix;
    uint32_t *modeled_edi = NULL, *modeled_ebx = NULL;
    unsigned differ = 0;

    if (!load_scale_scratch(&modeled_edi, &modeled_ebx)) {
        puts("cannot locate G3D_ours.dll's modeled EDI and EBX");
        exit(2);
    }

    for (unsigned side_index = 0; side_index < 2; side_index++) {
        struct side *side = side_index == 0 ? &retail : &ours;
        unsigned calls = 0, side_differ = 0;
        const unsigned long side_before = cover_divfix;

        for (unsigned index = 0; index < sizeof vectors / sizeof vectors[0]; index++) {
            const hg2d_scale_result expected = vectors[index].pinned.shift ? vectors[index].pinned
                : hg2d_scale(vectors[index].depth, vectors[index].d42, vectors[index].divisor);
            const unsigned repairs = side == &retail ? vectors[index].repairs : 0;
            const unsigned long before = cover_divfix;

            memcpy(global + 0xd42, &vectors[index].d42, 2);
            memcpy(global + 0x320, &vectors[index].divisor, 4);
            calls++;
            call_directed(side, 0x44, 1, vectors[index].depth);
            if (faulted || esp_after != saved_esp || cover_divfix - before != repairs ||
                regs_out[0] != expected.quotient || regs_out[2] != expected.shift ||
                regs_out[3] != expected.remainder || regs_out[1] != directed_registers[1] ||
                memcmp(regs_out + 4, directed_registers + 4, 3 * sizeof regs_out[0])) {
                printf("G3D +0x44 %s %s differs: eax/ecx/edx %08x/%08x/%08x expected %08x/%08x/%08x, "
                       "repairs %lu expected %u, fault %d, stack delta %u\n", side->name,
                       vectors[index].name, regs_out[0], regs_out[2], regs_out[3], expected.quotient,
                       expected.shift, expected.remainder, cover_divfix - before, repairs, faulted,
                       esp_after - saved_esp);
                side_differ++;
            }
            if (side == &ours && (*modeled_edi != (uint32_t)(uintptr_t)global ||
                                  *modeled_ebx != vectors[index].divisor)) {
                printf("G3D +0x44 ours %s differs: modeled edi/ebx %08x/%08x expected %08x/%08x\n",
                       vectors[index].name, *modeled_edi, *modeled_ebx,
                       (uint32_t)(uintptr_t)global, vectors[index].divisor);
                side_differ++;
            }
        }
        printf("G3D +0x44 directed %s: %u vectors, %lu repairs, %u differ\n",
               side->name, calls, cover_divfix - side_before, side_differ);
        differ += side_differ;
    }
    cover_divfix = initial_repairs;
    return differ;
}

static void op_scale(void)
{
    uint32_t x = spread();
    uint16_t shift = (uint16_t)(rnd() % 4 == 0 ? rnd() : rnd() % 30);
    uint32_t d;

    switch (rnd() % 6) {
    case 0: d = 0; break;
    case 1: d = rnd() & 1 ? 1 : 0xffffffffu; break;
    default: d = spread(); break;
    }
    memcpy(global + 0xd42, &shift, 2);
    memcpy(global + 0x320, &d, 4);
    if (counting && ((shift + 8) & 0xffff) >= 32)
        cover_shift_masked++;
    put("+44(%08x) d42 %04x 320 %08x", x, shift, d);
    call_service(0x44, 1, x);
}

static void op_tick(void)
{
    uint8_t a = (uint8_t)rnd(), b = (uint8_t)rnd();

    if (rnd() % 2) a = (uint8_t)(rnd() % 3);
    cur->image[0x15b] = a;
    cur->image[0x15c] = b;
    put("+5c(%02x %02x)", a, b);
    call_service(0x5c, 0);
}

static void op_next(void)
{
    uint32_t i, at = 2 * (rnd() % 0x40);
    uint16_t opcode = (uint16_t)(rnd() % 8 == 0 ? rnd() : rnd() % 0xa0);

    if (rnd() % 8 == 0)                         /* the top of the table */
        opcode = (uint16_t)(0x92 + rnd() % 3);

    for (i = 0; i < sizeof buffer; i++)
        buffer[i] = (uint8_t)rnd();
    for (i = 2; i < 0x40; i += 2)
        if (rnd() % 2)
            buffer[at + i] = (uint8_t)(rnd() % 8), buffer[at + i + 1] = 0;
    memcpy(buffer + at, &opcode, 2);
    if (counting && opcode < 0x100)
        cover_opcodes[opcode]++;
    put("+64(+%x op %04x)", at, opcode);
    call_service(0x64, 1, (uint32_t)(uintptr_t)(buffer + at));
    if (regs_out[0] >= (uint32_t)(uintptr_t)buffer &&
        regs_out[0] < (uint32_t)(uintptr_t)buffer + 0x10000)
        put(" = +%x", regs_out[0] - (uint32_t)(uintptr_t)buffer);
}

/* The texture table (0x206ff8b4): slots of 0x1c bytes after a 6-byte
 * header, with flags at +0, +0xd, an age word at +0x12 and a texture at
 * +0x14.  Seeded before +0x54, +0x58: some loaded, some flagged with none,
 * ages that tie. */

static void seed_textures(void)
{
    uint32_t table, i, n;
    uint8_t *t;

    memcpy(&table, cur->image + 0x68b4, 4);
    if (table == 0)
        return;
    t = (uint8_t *)(uintptr_t)table;
    n = *(uint16_t *)t;
    for (i = 0; i < n; i++) {
        uint8_t *slot = t + 6 + 0x1c * i;

        if (rnd() % 3 == 0)
            continue;
        slot[0] = (uint8_t)(rnd() % 2 ? 0 : rnd());
        slot[0xd] = (uint8_t)rnd();
        w16(slot + 0x12, rnd() % 4 ? rnd() % 8 : rnd());
        w32(slot + 0x14, rnd() % 3 ? 0x1000 + rnd() % 0x1000 : 0);
        /* named as 0x18's programs name them, in use with a texture loaded,
         * so they find it */
        if (slot[0] && rnd() % 2) {
            memset(slot, 0, 13);
            memcpy(slot, texture_names[rnd() % 6], 11);
            w32(slot + 0xe, rnd() % 2 ? 0 : (uint32_t)(uintptr_t)context + CONTEXT_SIZE / 2);
            w32(slot + 0x14, 0x1000 + rnd() % 0x1000);
        }
    }
}

static void op_textures(void)
{
    uint32_t k = rnd() % 3;

    if (rnd() % 2)
        seed_textures();
    if (k == 0) {
        put("+54");
        call_service(0x54, 0);
        if (counting) cover_released++;
    } else if (k == 1) {
        put("+58");
        call_service(0x58, 0);
    } else {
        uint16_t v = (uint16_t)(rnd() % 3);

        memcpy(global + 0x2a8, &v, 2);
        put("+60(%u)", v);
        call_service(0x60, 0);
    }
}

/* +0x38: a model queued, in a context now and then; sometimes two bytes
 * in, which is not a model ('v') at all. */
static void op_queue_model(void)
{
    uint32_t n = 1 + rnd() % 4, i;

    for (i = 0; i < n; i++) {
        uint32_t m = (uint32_t)(uintptr_t)(models + 0x100 * (rnd() % NMODELS));
        uint32_t key = rnd() % 3 ? 0 : (uint32_t)(uintptr_t)context + CONTEXT_SIZE / 2;

        if (rnd() % 8 == 0)
            m += 2;
        set_scene();
        put("+38(");
        put_ptr(m);
        put(",");
        put_ptr(key);
        put(")");
        call_service(0x38, 2, m, key);
    }
}

/* +0x34 between two altitudes, emptied after or not; or +0x30, all of it. */
static void op_queue_draw(void)
{
    set_scene();
    if (rnd() % 3 == 0) {
        put("+30()");
        call_service(0x30, 0);
        return;
    }
    {
        uint32_t a = rnd() % 4 ? (uint32_t)((int32_t)(rnd() % 0x200) - 0x100) : spread();
        uint32_t b = rnd() % 4 ? (uint32_t)((int32_t)(rnd() % 0x200) - 0x100) : spread();
        uint32_t reset = rnd() % 2;

        if (rnd() % 4 == 0)
            a = 0x7fffffff, b = 0x80000001;
        put("+34(%08x,%08x,%u)", a, b, reset);
        call_service(0x34, 3, a, b, reset);
    }
}

/* 0x27's points (0x38..0x3f): z below 0x10000 and y within 0..z, so every
 * vertex, crossing and clamp it draws leaves ecx's high half 0 -- else its
 * vertex loop (dec cx, then loop on ecx) runs off into memory past its
 * indices.  Seeded at the start, and again before each operation when
 * anything (the earth, +0x2c, draws over them) has left them otherwise. */
static void seed_facet_points(int always)
{
    uint32_t k;

    if (!always) {
        for (k = 0x38; k < 0x40; k++) {
            uint8_t *pt = cur->image + 0x31e + 16 * k;
            int32_t z = (int32_t)r32(pt + 8), y = (int32_t)r32(pt + 4), x = (int32_t)r32(pt);

            if (z < 0x200 || z >= 0x10000 || y < 0x100 || y > z || x < -2 * z || x > 2 * z)
                break;
        }
        if (k == 0x40)
            return;
    }
    for (k = 0x38; k < 0x40; k++) {
        uint8_t *pt = cur->image + 0x31e + 16 * k;
        int32_t z = (int32_t)(0x200 + rnd() % 0xfe00);

        w32(pt, (uint32_t)((int32_t)(rnd() % (4u * (uint32_t)z + 1)) - 2 * z));
        w32(pt + 4, 0x100 + rnd() % (uint32_t)(z - 0xff));
        w32(pt + 8, (uint32_t)z);
    }
}

static void op_run(void)
{
    uint32_t k = rnd() % 5, ctx = 0, prog;

    if (k == 1 && rnd() % 2)
        ctx = (uint32_t)(uintptr_t)context + CONTEXT_SIZE / 2;
    set_scene();
    draw_weight = rnd() % 4 ? 5 + rnd() % 4 : 0;
    /* +0x1c leaves the context (0x206f91b7) as an earlier program left it;
     * +0x18 sets it, and the models clear it */
    {
        uint32_t left;

        memcpy(&left, cur->image + 0x1b7, 4);
        prog = make_program(ctx != 0 || (k == 0 && left != 0));
    }
    if (getenv("G3D_DUMPPROG") && (uint32_t)atoi(getenv("G3D_DUMPPROG")) == op_number &&
        cur == &retail) {
        FILE *f = fopen("g3d_program.bin", "wb");

        fwrite(programs, 1, PROGRAM_SIZE, f);
        fclose(f);
        f = fopen("g3d_global.bin", "wb");
        fwrite(global, 1, GLOBAL_SIZE, f);
        fclose(f);
        f = fopen("g3d_image.bin", "wb");
        fwrite(retail.pristine, 1, IMAGE_SIZE, f);
        fclose(f);
        fprintf(stderr, "programs at %p, global at %p\n", (void *)programs, (void *)global);
    }
    switch (k) {
    case 0:
        put("+1c");
        call_service(0x1c, 1, prog);
        break;
    case 1: {
        put("+18(ctx %s)", ctx ? "set" : "0");
        call_service(0x18, 2, prog, ctx);
        break;
    }
    default: {
        uint32_t slot = k == 2 ? 0x28 : k == 3 ? 0x20 : 0x24;

        /* the model's 'v' at an even address or an odd one: the program
         * starts at the next even address either way */
        uint32_t model = prog - 2 + (rnd() % 2);

        programs[model - (uint32_t)(uintptr_t)programs] = rnd() % 8 ? 0x76 : 0x75;
        put("+%x(model%s%s)", slot, model & 1 ? " odd" : "",
            programs[model - (uint32_t)(uintptr_t)programs] == 0x76 ? "" : " not v");
        call_service(slot, 1, model);
        break;
    }
    }
}

/* +0x2c (the earth), and the services other modules call with a record in
 * esi: +0x48 and +0x4c approach lights (the record at esi + 2), +0x50 a
 * runway.  The records at programs+0x12000. */
static void op_records(void)
{
    uint8_t *rec = programs + 0x12000;
    uint32_t k = rnd() % 4;

    if (k == 0) {
        put("+2c");
        call_service(0x2c, 0);
        return;
    }
    memset(rec, 0, 0x100);
    if (k < 3) {
        approach_record(rec);
        put("+%x", k == 1 ? 0x48 : 0x4c);
        call_service_esi(k == 1 ? 0x48 : 0x4c, (uint32_t)(uintptr_t)rec);
    } else {
        uint32_t n;

        /* half the time a detail range that takes in the whole runway near
         * (25000 times GLOBAL +0x2b0's scale, at most 40, times the
         * window's +0x84; an eighth of it near), where the arrows and
         * numbers are drawn */
        if (rnd() % 2) {
            w16(global + 0x2b0, (uint16_t)(0x6900 + rnd() % 0x9700));
            w32(window_rec + 0x84, 0x200 + rnd() % 0x200);
        }
        for (n = 0; n < 4; n++) {
            memset(rec, 0, 0x100);
            runway_record(rec);
            put("+50");
            call_service_esi(0x50, (uint32_t)(uintptr_t)rec);
        }
    }
}

/* A CHAIN callback G3D registered, called as CHAIN calls it: (a, b),
 * stdcall, with every register scripted.  For list 0x14, message 0x46
 * (release the textures) half the time. */
static void call_callback(uint32_t i, uint32_t a, uint32_t b)
{
    uint32_t k;

    put("cb%u(%#x,%#x)", i, a, b);
    call_nargs = 2;
    call_args[0] = a;
    call_args[1] = b;
    call_target = cur->callbacks[i];
    for (k = 0; k < 7; k++)
        regs_in[k] = random_register_seed();
    in_g3d = 1;
    if (__builtin_setjmp(fault_jb) == 0) {
        call_regs();
        put_regs();
    }
    in_g3d = 0;
}

static void op_callback(void)
{
    uint32_t live[32], n = 0, i, a;

    for (i = 0; i < cur->ncallbacks; i++) {
        uint32_t list = cur->callback_list[i];

        if (list == 0)
            continue;
        live[n++] = i;
    }
    if (n == 0) {
        put("cb none");
        return;
    }
    i = live[rnd() % n];
    a = cur->callback_list[i] == 0x14 && rnd() % 2 ? 0x46 : rnd() % 4 ? rnd() % 0x100 : rnd();
    call_callback(i, a, rnd());
}

/* A few frames as the host runs them: list 1 (the step: the scene's
 * builder, a state a frame), 5 (the ground's easing), 0x10 (the scene
 * drawn), so a build goes through its states. */
static void op_frames(void)
{
    static const uint32_t order[3] = { 1, 5, 0x10 };
    uint32_t frames = 2 + rnd() % 7, f, k, i;

    /* GLOBAL's view block and the rest of the scene first: as the first
     * operation, +0x1198 is still the random fill, and the buildings read
     * the scale through it from wherever that points */
    set_scene();
    /* the scene on (+0x390 2) and drawn (+0xdce 0) mostly; the builder's
     * bits in +0x444 (4 now, 8 and 0x20 a check) now and then, so a build
     * goes through its states; the view's number (+0x424) steady; the fast
     * routines' level (+0xcb4); the tiles' texture words and the eye's
     * height near 0x206eb838's threshold */
    w16(global + 0xdce, rnd() % 4 ? 0 : rnd() % 2 ? 1 : (uint16_t)rnd());
    w32(global + 0x390, rnd() % 4 ? 2 : rnd() % 4);
    w16(global + 0x424, rnd() % 4 ? 0 : (uint16_t)(rnd() % 3));
    w16(global + 0xcb4, rnd() % 4 ? (uint16_t)(rnd() % 3) : (uint16_t)rnd());
    w16(global + 0xcd2, rnd() % 2 ? 0 : (uint16_t)rnd());
    for (k = 0; k < 4; k++)
        w32(global + 0x414 + 4 * k, rnd() % 2 ? 0x220000 | rnd() % 0x10 :
                                    rnd() % 2 ? rnd() % 10 : rnd());
    if (rnd() % 2) {
        /* the ground copies +0x574 to +0x5c4 before the tiles read it */
        uint16_t h = (uint16_t)(r16(global + 0x21) + 0x17d0 + rnd() % 8);

        w16(global + 0x5c4, h);
        w16(global + 0x574, h);
    }
    /* the builder's count of pieces a frame (0x206f9176) small */
    if (rnd() % 4 == 0)
        w16(cur->image + 0x176, (uint16_t)(1 + rnd() % 3));
    /* the eye's latitude at one of the far part's level edges
     * (0x206fd764.., past the box 0x206fd754 and 8) */
    if (rnd() % 8 == 0) {
        uint32_t lat = r32(cur->image + 0x4754) + 8 + r32(cur->image + 0x4764 + 4 * (rnd() % 5)) -
                       rnd() % 2;

        w32(global + 0x564, rnd() % 2 ? lat : -lat);
    }
    put("frames%u", frames);
    for (f = 0; f < frames && !faulted; f++) {
        uint32_t bits = r16(global + 0x444) & ~0x2cu;

        if (rnd() % 6 == 0)
            bits |= rnd() % 3 == 0 ? 4 : rnd() % 2 ? 8 : 0x20;
        w16(global + 0x444, (uint16_t)bits);
        if (rnd() % 4 == 0) {
            uint32_t d = rnd() % 2 ? rnd() % 0x20000 : rnd() % 0x400;

            w32(global + 0x564, r32(global + 0x564) + (rnd() % 2 ? d : -d));
            put(" eye(%x)", r32(global + 0x564));
        } else if (rnd() % 3 == 0) {
            /* the eye at a distance the ground and the check turn on from
             * where the scene was built (0x206fd712..): 3000, 5000, 7000
             * and 9000 (the squares 0x895440.. 0x4d3f640) and 0x206fd758,
             * give or take one, due north or south */
            static const uint32_t turns[4] = { 3000, 5000, 7000, 9000 };
            uint32_t k = rnd() % 5;
            uint32_t d = (k < 4 ? turns[k] : r32(cur->image + 0x4758)) + rnd() % 3 - 1;

            w32(global + 0x564, r32(cur->image + 0x4714) + (rnd() % 2 ? d : -d));
            w16(global + 0x56a, r16(cur->image + 0x471a));
            w32(global + 0x56c, r32(cur->image + 0x471c));
            put(" eye(%x)", r32(global + 0x564));
        }
        for (k = 0; k < 3 && !faulted; k++)
            for (i = 0; i < cur->ncallbacks && !faulted; i++)
                if (cur->callback_list[i] == order[k]) {
                    put(" ");
                    call_callback(i, rnd() % 0x100, rnd());
                }
    }
}

static void op(void)
{
    uint32_t k = rnd() % 15;

    if (k >= 7 && k <= 9)
        k = 7;              /* programs, three times in twelve */
    if (counting)
        cover_ops[k]++;
    seed_facet_points(0);
    put("#%u ", op_number);
    if (getenv("G3D_TRACE")) {
        fprintf(stderr, "scenario %u %s op %u\n", scenario, cur->name, op_number);
        fflush(stderr);
    }
    switch (k) {
    case 0: op_normalise(); break;
    case 1: op_get(); break;
    case 2: op_scale(); break;
    case 3: op_tick(); break;
    case 4: op_next(); break;
    case 5: case 6: op_textures(); break;
    case 10: op_queue_model(); break;
    case 11: op_queue_draw(); break;
    case 12: op_records(); break;
    case 13: op_callback(); break;
    case 14: op_frames(); break;
    default: op_run(); break;
    }
    put("\n");
    if (getenv("G3D_TRACE")) {
        uint32_t from = cur->length;

        while (from > 0 && cur->transcript[from - 1 - (from == cur->length)] != '\n')
            from--;
        fprintf(stderr, "  %.*s", (int)(cur->length - from), cur->transcript + from);
    }
    snapshot();
}

/* A mutant (or a bug) that resumes a program at a wrong PC can loop for ever; the observed module reports every
 * dispatch, and the ours side takes a recorded fault after a scenario's worth of them. */
static unsigned scenario_dispatches;
static void scenario_watchdog(uint32_t at, uint32_t a, uint32_t c, uint32_t d, uint32_t b, uint32_t si, uint32_t di,
                              uint32_t bp)
{
    (void)a; (void)c; (void)d; (void)b; (void)si; (void)di; (void)bp;
    if (at == 0x206e25ee && ++scenario_dispatches > 200000u) {
        if (scenario_dispatches == 200001u)
            printf("G3D watchdog: scenario %u ours cut after %u dispatches\n", scenario, scenario_dispatches - 1);
        faulted = 1;
        fault_land();
    }
}

/* The observed build's program observer cell, resolved from the COFF table once per process (ours loads once). */
static void *program_observer_cell(void)
{
    static int resolved;
    static void *cell;

    if (!resolved) {
        cell = ours_coff_symbol("_g3dprg");
        resolved = 1;
    }
    return cell;
}

static void run_side(struct side *s)
{
    uint32_t i, nops, k;

    cur = s;
    s->length = 0;
    s->nsnap = 0;
    s->ncallbacks = 0;
    memset(s->callback_list, 0, sizeof s->callback_list);
    memcpy(s->image, s->pristine, IMAGE_SIZE);
    w32(window_rec + 0x84, 0);                  /* the runways' operation sets it */
    scene_next_piece = scene_next_record = 0;
    arena_used = 0;
    memset(arena, 0, ARENA_SIZE);
    memset(context, 0, CONTEXT_SIZE);
    memset(programs, 0, PROGRAM_SIZE);
    corpus_draw_hash = corpus_seed_hash = UINT64_C(14695981039346656037);
    corpus_draws = corpus_rejections = 0;
    corpus_digest_active = 1;
    rng = scenario_seed;
    for (k = 0; k < GLOBAL_SIZE; k++)
        global[k] = (uint8_t)rnd();
    for (k = 0; k < CONTEXT_SIZE; k++)
        context[k] = (uint8_t)rnd();
    /* the queue's size by GLOBAL +0xb60, a detail level 0..4: +0x38 and
     * +0x34 read the table at 0x206fd864 with it unclamped, and 5 reads its
     * limit from 0x206fd878, 0 at first, which empties a queue below zero
     * and has it write before itself */
    w32(global + 0xb60, rnd() % 5);
    make_models();
    /* The scenario's fixture inputs as the harness wrote them, before G3D runs: GLOBAL, context, programs and arena
     * (addresses only into the harness's own buffers, which both sides share). */
    corpus_inputs = fnv(global, GLOBAL_SIZE) ^ fnv(context, CONTEXT_SIZE) * 3u ^ fnv(programs, PROGRAM_SIZE) * 5u ^
                    fnv(arena, arena_used) * 7u ^ arena_used;
    faulted = 0;
    {
        void (**watch)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) =
            s == &ours ? program_observer_cell() : NULL;

        scenario_dispatches = 0;
        if (watch)
            *watch = scenario_watchdog;
    }
    put("scenario %u\ninit", scenario);
    call_service(0x04, 0);
    put("\n");
    /* The point table (0x206f931e, 16 bytes a point, eye-space x, y, z
     * as 16.16): its first 0x40 points seeded, mostly ahead of the eye and
     * within the view's cone, some outside it, a few behind, so the
     * facets that index it have something to draw. */
    for (k = 0; k < 0x40; k++) {
        uint8_t *pt = s->image + 0x31e + 16 * k;
        int32_t z = rnd() % 8 ? (int32_t)(0x10000 + rnd() % 0x4000000) : -(int32_t)(rnd() % 0x100000);
        int32_t span = z < 0 ? -z : z;

        w32(pt, (uint32_t)((int32_t)(rnd() % (2u * (uint32_t)span + 1)) - span) * (rnd() % 4 ? 1 : 2));
        w32(pt + 4, (uint32_t)((int32_t)(rnd() % (2u * (uint32_t)span + 1)) - span) * (rnd() % 4 ? 1 : 2));
        w32(pt + 8, (uint32_t)z);
        /* now and then 0x30000 or 0x40000 deep: three over four is the fast
         * routines' threshold (0x206f9178, 0.75) exactly */
        if (rnd() % 8 == 0) {
            z = rnd() % 2 ? 0x30000 : 0x40000;
            w32(pt, (uint32_t)((int32_t)(rnd() % 0x20001) - 0x10000));
            w32(pt + 4, (uint32_t)((int32_t)(rnd() % 0x20001) - 0x10000));
            w32(pt + 8, (uint32_t)z);
        }
        /* now and then on the cone: |x| = z one's complement, x = z or
         * -z - 1, where a point is just out of view */
        if (z > 0 && rnd() % 8 == 0)
            w32(pt, rnd() % 2 ? (uint32_t)z : (uint32_t)(-z - 1));
        w16(pt + 0xc, (uint16_t)(rnd() & 0x0f0f));
        w16(pt + 0xe, (uint16_t)rnd());
    }
    /* 0x30..0x33: two at 0x30000 deep, two at 0x40000, within the cone */
    for (k = 0x30; k < 0x34; k++) {
        uint8_t *pt = s->image + 0x31e + 16 * k;

        w32(pt, (uint32_t)((int32_t)(rnd() % 0x20001) - 0x10000));
        w32(pt + 4, (uint32_t)((int32_t)(rnd() % 0x20001) - 0x10000));
        w32(pt + 8, k < 0x32 ? 0x30000 : 0x40000);
    }
    seed_facet_points(1);
    /* The positions' state: computed or not (0x206f917e, 0x206f9180), a
     * heading to turn by (0x206f9196, 0x206f9198), and 0x40's shadow mode
     * (0x206fd8dd, which 0x4a counts) */
    w16(s->image + 0x17e, rnd() % 4 ? 0 : 1);
    w16(s->image + 0x180, rnd() % 4 ? 0 : 1);
    /* and, kept, the eye in the object: words of x, y, z at 0x206f9184,
     * 0x206f918c, 0x206f9190 (0x206f9180 too, mostly, so they stay) */
    if (r16(s->image + 0x17e)) {
        for (k = 0x182; k < 0x196; k += 2)
            w16(s->image + k, (uint16_t)rnd());
        /* x and z off the scattered buildings' residues (0x16..0x2a and
         * 0x56..0x6a in 0x80): one of them is retail's crash with the eye
         * inside (docs/modules/g3d.md) */
        for (k = 0x184; k <= 0x190; k += 4)
            w16(s->image + k, (uint16_t)((rnd() % 0x10) * 0x80 - 0x400 +
                                         (rnd() % 2 ? 0x30 + rnd() % 0x20 : 0x70 + rnd() % 0x20)));
        if (rnd() % 4)
            w16(s->image + 0x180, 1);
    }
    w16(s->image + 0xf6, rnd() % 3);            /* the clipping (2 none) */
    /* 0x7f's scatter: now and then the eye on one of its buildings, the
     * one in the eye's own cell (drawn last, so its GLOBAL +0x832 stays):
     * retail's generator worked for a cell from the seed in the image
     * (0x206fdc27) and the detail's mask; the offsets at scale 1/16 (the
     * scatter's 16 makes 1), the eye at the ground */
    if (rnd() % 8 == 0) {
        uint16_t seed = r16(s->image + 0x4c27), mask, ax, dx;
        uint32_t b60 = r32(global + 0xb60), t;

        mask = r16(s->image + 0x4c6f + 2 * (b60 <= 4 ? b60 : 4));
        for (t = 0; t < 16; t++) {
            uint16_t col = (uint16_t)(rnd() % 8), row = (uint16_t)(rnd() % 8), x, z;
            uint32_t r;

            ax = (uint16_t)((col + 1) * (row + 1));
            dx = ax;
            ax = (uint16_t)((uint16_t)(ax << 8 | ax >> 8) + dx + seed);
            r = (uint32_t)ax * 0x343fdu + 0x269ec3u;
            ax = (uint16_t)(r >> 16);
            if (!(mask & ax))
                continue;
            x = (uint16_t)(col * 0x80 + 0xfe00 + 0x20 + (ax & 2 ? 0x40 : 0));
            z = (uint16_t)(row * 0x80 + 0xfe00 + 0x20 + (ax & 4 ? 0x40 : 0));
            w32(global + 0x320, 0x1000);
            w16(global + 0x2fe, 0);
            w32(global + 0x300, (uint32_t)(int32_t)(int16_t)x);
            w16(global + 0x30a, 0);
            w32(global + 0x30c, 0);
            w16(global + 0x316, 0);
            w32(global + 0x318, (uint32_t)(int32_t)(int16_t)z);
            w16(s->image + 0x17c, 1);
            break;
        }
    }
    w16(s->image + 0x196, rnd() % 2);
    w16(s->image + 0x198, rnd() % 8 ? (uint16_t)rnd() : 0);
    w16(s->image + 0x48dd, rnd() % 2);
    w16(s->image + 0x1bd, rnd() % 2);           /* the sun's matrix on (0x4a) */
    for (k = 0x4901; k < 0x490d; k++)           /* and its words, 0x41's */
        s->image[k] = (uint8_t)rnd();
    /* counters near their turns: 0x04's at 0x206fd6d0 (reloads at 0),
     * +0x60's at 0x206fd1fe (wraps at 0x12) */
    w32(s->image + 0x46d0, rnd() % 2 ? 1 + rnd() % 4 : rnd());
    w16(s->image + 0x41fe, rnd() % 2 ? (uint16_t)(0x0f + rnd() % 4) : (uint16_t)rnd());
    w16(s->image + 0x48be, rnd() % 4);          /* a record, not packed */
    w16(s->image + 0x17c, rnd() % 2);           /* the queue's one-shot words */
    seed_textures();                            /* named slots for 0x18 to find */
    /* 0x63's list (0x20710a70, the host's, 0x18-byte entries): a few
     * libraries already there, with their blocks or none, and an id one
     * dword off */
    if (rnd() % 2) {
        uint32_t n = 1 + rnd() % 3;

        while (n--) {
            uint8_t *e = h_list_add((struct host_list *)(s->image + 0x17a70));
            uint32_t k = rnd() % NLIBRARIES, id[4];

            library_id(k, id);
            if (rnd() % 4 == 0)
                id[rnd() % 4] ^= 1u << (rnd() % 32);
            memcpy(e, id, 16);
            if (rnd() % 4) {
                uint8_t *b = arena_get(library_length[k]);

                memcpy(b, libraries + 0x100 * k, library_length[k]);
                w32(e + 0x10, (uint32_t)(uintptr_t)b);
            }
            w16(e + 0x14, (uint16_t)(rnd() % 4));
        }
    }
    /* 0x19's last name (0x206fd8d0, 13 bytes), one its programs use */
    if (rnd() % 2) {
        const char *b = named_textures[rnd() % 4];

        memset(s->image + 0x48d0, 0, 13);
        for (k = 0; b[k]; k++)
            s->image[0x48d0 + k] = (uint8_t)(b[k] >= 'a' && b[k] <= 'z' && rnd() % 3 == 0 ? b[k] - 0x20 : b[k]);
    }
    /* In the game a model has always been drawn by the time the sky goes
     * through +0x1c, so 0x206f9161 points at 0x206f9166 as draw_model left
     * it; programs write through it.  Now and then it is still null. */
    if (rnd() % 16)
        w32(s->image + 0x161, (uint32_t)(uintptr_t)(s->image + 0x166));
    snapshot();
    nops = 4 + rnd() % MAX_OPS;
    for (i = 0; i < nops && !faulted; i++) {
        op_number = i;
        op();
    }
    if (!faulted) {
        put("deinit");
        call_service(0x08, 0);
        put("\n");
        snapshot();
    }
    cur = NULL;
    if (s == &ours) {
        void (**watch)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) =
            program_observer_cell();

        if (watch)
            *watch = NULL;
    }

    corpus_digest_active = 0;
    printf("G3D corpus: %u %s seed %08x draws %u hash %016llx seeds %016llx rejected %u inputs %08x\n",
           scenario, s == &retail ? "retail" : "ours", scenario_seed, corpus_draws,
           (unsigned long long)corpus_draw_hash, (unsigned long long)corpus_seed_hash,
           corpus_rejections, corpus_inputs);
}

/* A tagged value, R and eight hex digits, compares equal across the sides
 * when it is the same number, or when each points at the same offset in its
 * own side's image.  A number that merely falls inside one image does not
 * pass: the other side's would have to fall at the same offset in its own.
 * Returns the length that matches. */
static uint32_t matching_length(void)
{
    const char *a = retail.transcript, *b = ours.transcript;
    uint32_t n = retail.length < ours.length ? retail.length : ours.length, i = 0;

    while (i < n) {
        if (a[i] == b[i]) {
            if (a[i] == 'R' && i + 9 <= n) {
                char ra[9], rb[9];
                uint32_t va, vb;

                memcpy(ra, a + i + 1, 8);
                memcpy(rb, b + i + 1, 8);
                ra[8] = rb[8] = 0;
                va = (uint32_t)strtoul(ra, NULL, 16);
                vb = (uint32_t)strtoul(rb, NULL, 16);
                if (va != vb &&
                    !(as_offset(&retail, va) != va && as_offset(&ours, vb) != vb &&
                      as_offset(&retail, va) == as_offset(&ours, vb)))
                    return i;
                i += 9;
                continue;
            }
            i++;
            continue;
        }
        return i;
    }
    return retail.length == ours.length ? retail.length : n;
}

static void show_difference(void)
{
    const char *a = retail.transcript, *b = ours.transcript;
    uint32_t i, from;
    const char *ls;

    i = matching_length();
    ls = a + i;
    while (ls > a && ls[-1] != '\n')
        ls--;
    printf("scenario %u differs at byte %u\n", scenario, i);
    from = (uint32_t)(ls - a) > 1200 ? (uint32_t)(ls - a) - 1200 : 0;
    printf("--- before:\n%.*s\n", (int)((uint32_t)(ls - a) - from), a + from);
    printf("--- retail:\n%.700s\n", ls);
    printf("--- ours:\n%.700s\n", b + (ls - a));
    if (i - (uint32_t)(ls - a) > 600) {
        printf("--- retail at the byte:\n%.400s\n", a + i - 200);
        printf("--- ours at the byte:\n%.400s\n", b + i - 200);
    }
}

/* Fixed, image-backed shaded programs. Observe the crossing before a
 * downstream stage or closer can reuse its shade scratch. */
enum { SHADED_CROSS_RETURN = 0x206eb949, SHADED_COUNT_RESTORE = 0x206e7009,
       SHADED_COUNT_BRANCH = 0x206e700e };
enum { SHADED_CANARY = 0xdb, SHADED_MARKER = 0x74c10d };

struct shaded_observation {
    uint32_t calls[256][8], crossings[256][3];
    unsigned ncalls, ncrossings, nsteps, stopped, overflow;
    uint32_t restored, decremented, branch, cursor, count_high;
    uint32_t count, flags, marker, pc, colour, flat_log;
    uint8_t clip[0x131], shade_scratch[8];
};

static struct shaded_observation shaded_seen;
static uint8_t *shaded_program;
static unsigned shaded_stop;
static int shaded_rewrite_x, shaded_seed_close_count;
static uint8_t shaded_saved_bytes[3];
static uint32_t shaded_restored;
static const uint32_t *shaded_modeled_ebp, *shaded_modeled_ecx;

static void shaded_cross_boundary(uint32_t ebp)
{
    unsigned index = shaded_seen.ncrossings++;
    if (index >= sizeof shaded_seen.crossings / sizeof *shaded_seen.crossings) {
        shaded_seen.overflow = 1;
        return;
    }
    shaded_seen.crossings[index][0] = ebp;
    shaded_seen.crossings[index][1] = r32(cur->image + 0x67d0);
    shaded_seen.crossings[index][2] = r32(cur->image + 0x67d4);
}

static void shaded_cross_checkpoint(uint32_t quotient)
{
    (void)quotient;
    shaded_cross_boundary(*shaded_modeled_ebp);
}

static int shaded_count_boundary(uint32_t restored, uint32_t decremented,
                                 uint32_t branch, uint32_t cursor)
{
    shaded_seen.nsteps++;
    shaded_seen.restored = restored;
    shaded_seen.decremented = decremented;
    shaded_seen.branch = branch;
    shaded_seen.cursor = cursor - (uint32_t)(uintptr_t)shaded_program;
    return shaded_seen.stopped = shaded_stop || branch;
}

static void shaded_count_observer(uint32_t restored, uint32_t decremented,
                                  uint32_t branch, uint32_t cursor)
{
    uint32_t ecx = *shaded_modeled_ecx;

    (void)decremented;
    shaded_seen.count_high = ecx >> 16;
    if (shaded_count_boundary(restored, (uint16_t)ecx, branch, cursor))
        fault_land();
}

static LONG WINAPI shaded_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *context = exception->ContextRecord;
    uint32_t address = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;

    if (!in_g3d || cur != &retail ||
        exception->ExceptionRecord->ExceptionCode != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    if (address == SHADED_CROSS_RETURN) {
        shaded_cross_boundary(context->Ebp);
        /* Execute the trapped near ret. */
        context->Eip = r32((const uint8_t *)(uintptr_t)context->Esp);
        context->Esp += 4;
    } else if (address == SHADED_COUNT_RESTORE) {
        /* Execute pop esi / pop cx, then let retail's dec set the flags. */
        const uint8_t *stack = (const uint8_t *)(uintptr_t)context->Esp;
        context->Esi = r32(stack);
        shaded_restored = r16(stack + 4);
        context->Ecx = (context->Ecx & 0xffff0000u) | shaded_restored;
        context->Esp += 6;
        context->Eip = 0x206e700c;
    } else if (address == SHADED_COUNT_BRANCH) {
        uint32_t branch = !(context->EFlags & 0x40);

        shaded_seen.count_high = context->Ecx >> 16;
        if (shaded_count_boundary(shaded_restored, (uint16_t)context->Ecx, branch, context->Esi)) {
            context->Eip = (uint32_t)(uintptr_t)fault_land;
            context->Esp = saved_esp - 64;
        } else {
            context->Eip = 0x206e7014;
        }
    } else {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void shaded_call(unsigned slot, uint32_t ecx_in, uint32_t edx_in, const uint32_t *args)
{
    unsigned index = shaded_seen.ncalls++;
    if (index >= sizeof shaded_seen.calls / sizeof *shaded_seen.calls) {
        shaded_seen.overflow = 1;
        return;
    }
    uint32_t *call = shaded_seen.calls[index];
    call[0] = slot;
    call[1] = ecx_in;
    call[2] = edx_in;
    call[3] = args[0];
    if (slot == 0x74) {
        memcpy(call + 4, args + 1, 3 * sizeof *args);
        call[7] = (uint16_t)args[4];
    }
}

static void STDCALL __attribute__((used)) shaded_vertex_log(const uint32_t *args,
                                                             uint32_t ecx_in, uint32_t edx_in)
{
    shaded_call(0x74, ecx_in, edx_in, args);
    w32(global + 0x2f0, r32(global + 0x2f0) + 1);
    if (shaded_seen.ncalls == 1) {
        if (shaded_rewrite_x)
            w32(cur->image + 0x29a, 8);  /* X-high's saved current X at 0x206f929a. */
        if (shaded_seed_close_count)
            w32(global + 0x2f0, 0x80000000u);
    }
}

static void STDCALL __attribute__((used)) shaded_close_log(const uint32_t *args,
                                                            uint32_t ecx_in, uint32_t edx_in)
{
    shaded_call(0x78, ecx_in, edx_in, args);
}

void shaded_vertex_entry(void), shaded_close_entry(void);
__asm__(".text\n_shaded_vertex_entry:\n\t"
        "leal 4(%esp),%eax\n\tpushl %edx\n\tpushl %ecx\n\tpushl %eax\n\t"
        "call _shaded_vertex_log@12\n\tmovl $0x67430074,%ecx\n\t"
        "movl $0x58ab0074,%edx\n\txorl %eax,%eax\n\tret $20\n"
        "_shaded_close_entry:\n\t"
        "leal 4(%esp),%eax\n\tpushl %edx\n\tpushl %ecx\n\tpushl %eax\n\t"
        "call _shaded_close_log@12\n\tmovl $0x41270078,%ecx\n\t"
        "movl $0x5bc00078,%edx\n\txorl %eax,%eax\n\tret $4\n");

enum shaded_program_kind { SHADED_INDEXED, SHADED_INLINE, SHADED_FACET, SHADED_MAP,
                          SHADED_AWAY, SHADED_TILE };
struct shaded_vector {
    const char *name;
    enum shaded_program_kind kind;
    uint16_t count;
    int32_t points[4][3];
};
typedef void (*shaded_cross_observer)(uint32_t);
typedef void (*shaded_facet_observer)(uint32_t, uint32_t, uint32_t, uint32_t);

static unsigned check_shaded_polygons(unsigned *faults)
{
    static const struct shaded_vector vectors[] = {
        {"x-high-equal", SHADED_INDEXED, 3, {{128,7,128},{18,27,128},{128,-17,128}}},
        {"x-low-equal", SHADED_INDEXED, 3, {{-128,7,128},{18,27,128},{-128,-17,128}}},
        {"y-high-equal", SHADED_INDEXED, 3, {{7,128,128},{18,27,128},{-17,128,128}}},
        {"y-low-equal", SHADED_INDEXED, 3, {{7,-128,128},{18,27,128},{-17,-128,128}}},
        {"x-high-first-bit", SHADED_INDEXED, 2, {{129,7,128},{180,27,128}}},
        {"x-low-first-bit", SHADED_INDEXED, 2, {{-129,7,128},{-180,27,128}}},
        {"y-high-first-bit", SHADED_INDEXED, 2, {{7,129,128},{27,180,128}}},
        {"y-low-repeat-reject", SHADED_INDEXED, 2, {{7,-129,128},{27,-180,128}}},
        {"x-high-exit", SHADED_INDEXED, 2, {{4,7,128},{180,27,128}}},
        {"x-low-exit", SHADED_INDEXED, 2, {{4,7,128},{-180,27,128}}},
        {"y-high-exit", SHADED_INDEXED, 2, {{7,4,128},{27,180,128}}},
        {"y-low-close-crossing", SHADED_INDEXED, 2, {{7,4,128},{27,-180,128}}},
        {"reentry-accept", SHADED_INDEXED, 3, {{129,170,128},{150,169,128},{9,17,128}}},
        {"reentry-reject", SHADED_INDEXED, 3, {{127,0,128},{129,200,128},{0,256,128}}},
        {"x-high-reentry-reload", SHADED_INDEXED, 2, {{180,7,128},{4,27,128}}},
        {"reentry-both-y-high", SHADED_INDEXED, 4, {{0,0,128},{200,0,128},{200,300,128},{0,0,128}}},
        {"fractional-crossings", SHADED_INDEXED, 3, {{20,10,127},{249,251,129},{16,-149,131}}},
        {"repaired-crossing", SHADED_INDEXED, 2, {{-2147483647,0,128},{2147483647,0,128}}},
        {"x-high-zero-divisor", SHADED_INDEXED, 2, {{0,0,-1},{INT32_MIN,0,INT32_MAX}}},
        {"zero-depth", SHADED_INDEXED, 2, {{0,0,0},{0,0,0}}},
        {"signed-clamp", SHADED_INDEXED, 2, {{-128,0,128},{-129,130,129}}},
        {"signed-clamp-min", SHADED_INDEXED, 1, {{INT32_MIN,INT32_MIN,INT32_MIN}}},
        {"negative-close-count", SHADED_INDEXED, 1, {{4,7,128}}},
        {"close-count-wrap", SHADED_INDEXED, 1, {{4,7,128}}},
        {"inline", SHADED_INLINE, 3, {{1,2,12},{3,-4,13},{-2,1,15}}},
        {"facet-count-two", SHADED_FACET, 2, {{4,7,128},{18,27,128}}},
        {"facet-count-zero", SHADED_FACET, 0, {{4,7,128},{18,27,128}}},
        {"facet-count-one", SHADED_FACET, 1, {{4,7,128},{18,27,128}}},
        {"facet-count-index-high-bit", SHADED_FACET, 0x8000, {{4,7,128},{18,27,128}}},
        {"facet-map", SHADED_MAP, 2, {{160,7,128},{18,27,128}}},
        {"facet-facing-away", SHADED_AWAY, 0x7ff1, {{0}}},
        {"untextured-tile", SHADED_TILE, 0, {{0}}},
    };
    static const uint32_t traps[] = {SHADED_CROSS_RETURN, SHADED_COUNT_RESTORE, SHADED_COUNT_BRANCH};
    static const uint16_t shades[] = {0x1235, 0x4e62, 0x89a7, 0xf0c3};
    DWORD protection[sizeof traps / sizeof *traps], old;
    shaded_cross_observer *cross_observer = ours_coff_symbol("_g3dscb");
    shaded_facet_observer *count_observer = ours_coff_symbol("_g3dshb");
    uint8_t *guard = VirtualAlloc(NULL, 0x83000, MEM_RESERVE, PAGE_NOACCESS);
    struct shaded_observation reference;
    unsigned differ = 0;
    uint8_t *points, *high_point;
    uint8_t tile_points[80];
    void *handler;

    shaded_modeled_ebp = ours_coff_symbol("_g3d_ebp");
    shaded_modeled_ecx = ours_coff_symbol("_g3d_ecx");
    if (!cross_observer || !count_observer || !shaded_modeled_ebp || !shaded_modeled_ecx || !guard ||
        !VirtualAlloc(guard + 0x1000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x3000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x81000, 0x1000, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    points = guard + 0x2000 - 64;
    high_point = points + 16 * 0x8000;
    shaded_program = guard + 0x4000 - 64;
    handler = AddVectoredExceptionHandler(1, shaded_breakpoint);
    if (!handler)
        exit(2);
    for (unsigned i = 0; i < sizeof traps / sizeof *traps; i++) {
        uint8_t *address = (void *)(uintptr_t)traps[i];
        if (!VirtualProtect(address, 1, PAGE_EXECUTE_READWRITE, &protection[i]))
            exit(2);
        shaded_saved_bytes[i] = *address;
        *address = 0xcc;
        FlushInstructionCache(GetCurrentProcess(), address, 1);
    }
    *cross_observer = shaded_cross_checkpoint;
    *count_observer = shaded_count_observer;
    SET_SLOT(hg2d, 0x74, shaded_vertex_entry);
    SET_SLOT(hg2d, 0x78, shaded_close_entry);
    for (unsigned i = 0; i < sizeof vectors / sizeof *vectors; i++) {
        const struct shaded_vector *vector = vectors + i;
        uint8_t points_before[64], code_before[64] = {0};
        unsigned end = 0, vector_faults = 0, vector_differ = 0;
        unsigned entry = vector->kind == SHADED_AWAY ? 16 : 0;
        int facet = vector->kind >= SHADED_FACET && vector->kind <= SHADED_AWAY;
        int high_index = vector->kind == SHADED_FACET && vector->count == 0x8000;

        memset(points_before, SHADED_CANARY, sizeof points_before);
        for (unsigned k = 0; k < 4; k++) {
            memcpy(points_before + 16 * k, vector->points[k], 12);
            w16(points_before + 16 * k + 12, 0);
            w16(points_before + 16 * k + 14, shades[k]);
        }
        shaded_stop = (facet && vector->count < 2) || high_index;
        shaded_rewrite_x = !strcmp(vector->name, "x-high-reentry-reload");
        shaded_seed_close_count = !strcmp(vector->name, "close-count-wrap");
        if (facet) {
            w16(code_before + entry, 0x2a);
            w16(code_before + entry + 2, vector->count);
            w32(code_before + entry + 10, vector->kind == SHADED_AWAY);
            w16(code_before + entry + 14, 0);
            w16(code_before + entry + 16, high_index ? 0x8000 : 1);
            end = entry + (int16_t)(uint16_t)(14 + 2 * vector->count);
        } else if (vector->kind == SHADED_TILE) {
            w16(code_before, 0x3d);
            w16(code_before + 2, 0x1001);
            w16(code_before + 4, 0x22);
            w16(code_before + 6, 0x100);
            w16(code_before + 10, 0x100);
            end = 24;
        } else {
            w16(code_before, 0x09);
            end = 2;
            for (unsigned k = 0; k < vector->count; k++) {
                if (vector->kind == SHADED_INLINE) {
                    w16(code_before + end, k ? 0x0b : 0x0a);
                    w16(code_before + end + 2, shades[k]);
                    for (unsigned axis = 0; axis < 3; axis++)
                        w16(code_before + end + 4 + 2 * axis, vector->points[k][axis]);
                    end += 10;
                } else {
                    w16(code_before + end, k ? 0x13 : 0x12);
                    w16(code_before + end + 2, k);
                    end += 4;
                }
            }
            w16(code_before + end, 0x0c);
            end += 2;
        }
        if (!shaded_stop) {
            w16(code_before + end, 0x8f);
            w32(code_before + end + 2, SHADED_MARKER);
        }
        code_before[63] = SHADED_CANARY;

        for (unsigned j = 0; j < 2; j++) {
            struct side *side = j ? &ours : &retail;
            int bad;
            uint32_t repairs_before = cover_divfix;

            memset(&shaded_seen, 0, sizeof shaded_seen);
            memcpy(side->image, side->pristine, IMAGE_SIZE);
            memcpy(points, points_before, sizeof points_before);
            if (high_index)
                memcpy(high_point, points_before + 16, 16);
            memcpy(shaded_program, code_before, sizeof code_before);
            memset(window_rec, SHADED_CANARY, sizeof window_rec);
            memset(global, 0, sizeof global);
            side->length = 0;
            w32(side->image + 0x12a, (uint32_t)(uintptr_t)points);
            w32(side->image + 0x161, (uint32_t)(uintptr_t)window_rec);
            w16(side->image + 0x48eb, 0x1000);
            w16(side->image + 0x48ed, 0xe0ff);
            w32(global + 0x2f4, 0xbeef0001);
            w16(global + 0xcb6, 1);
            w16(global + 0xdca, vector->kind == SHADED_MAP);
            if (vector->kind == SHADED_MAP)
                w16(side->image + 0xf6, 2);
            w32(global + 0x1194, (uint32_t)(uintptr_t)window_rec);
            if (vector->kind == SHADED_INLINE || vector->kind == SHADED_TILE) {
                w32(global + 0x320, 0x10000);
                w16(global + 0xce8, 0x4000);
                w16(global + 0xcf0, 0x4000);
                w16(global + 0xcf8, 0x4000);
            }
            if (vector->kind == SHADED_TILE) {
                memset(tile_points, SHADED_CANARY, sizeof tile_points);
                w32(side->image + 0x12a, (uint32_t)(uintptr_t)(side->image + 0x31e));
                w32(side->image + 0x4c16, (uint32_t)(uintptr_t)(tile_points + 8));
                w16(side->image + 0x4c1a, 4 + 1);
                w16(side->image + 0x17c, 1);
                w32(global + 0x30c, 300);
                w32(global + 0x318, (uint32_t)-500);
            }
            call_directed(side, 0x1c, 1, (uint32_t)(uintptr_t)(shaded_program + entry));
            if (faulted || shaded_seen.overflow) {
                printf("G3D shaded fault or guard: %s %s\n", vector->name, side->name);
                vector_faults++;
                continue;
            }

            shaded_seen.marker = r32(global + 0x1298);
            shaded_seen.pc = r32(side->image + 0x126) - (uint32_t)(uintptr_t)shaded_program;
            shaded_seen.count = r32(global + 0x2f0);
            shaded_seen.flags = r32(global + 0x2f4);
            shaded_seen.colour = r32(global + 0x3c0);
            memcpy(shaded_seen.clip, side->image + 0xc0, 0x66);
            memcpy(shaded_seen.clip + 0x66, side->image + 0x21b, 0xcb);
            memcpy(shaded_seen.shade_scratch, side->image + 0x67d0, 8);
            bad = shaded_seen.marker != (shaded_stop ? 0 : SHADED_MARKER) ||
                  shaded_seen.stopped != shaded_stop ||
                  (!shaded_seen.stopped && esp_after != saved_esp) ||
                  memcmp(points, points_before, sizeof points_before) ||
                  (high_index && memcmp(high_point, points_before + 16, 16)) ||
                  memcmp(shaded_program, code_before, sizeof code_before) ||
                  window_rec[0x7f] != SHADED_CANARY || window_rec[0x81] != SHADED_CANARY;
            if (facet && vector->kind != SHADED_AWAY) {
                uint16_t restored = vector->count - 1;
                uint16_t decremented = restored - 1;
                bad |= shaded_seen.nsteps != 1 || shaded_seen.restored != restored ||
                       shaded_seen.decremented != decremented ||
                       shaded_seen.branch != (decremented != 0) || shaded_seen.cursor != 18;
            }
            if (!strcmp(vector->name, "repaired-crossing") ||
                !strcmp(vector->name, "x-high-zero-divisor"))
                bad |= j ? cover_divfix != repairs_before : cover_divfix == repairs_before;
            if (shaded_rewrite_x)
                bad |= shaded_seen.ncalls < 2 || shaded_seen.calls[1][0] != 0x74 ||
                       shaded_seen.calls[1][4] != 8;
            if (!strcmp(vector->name, "fractional-crossings"))
                bad |= shaded_seen.ncalls != 6 || shaded_seen.calls[3][7] != 0x86f6;
            if (!strcmp(vector->name, "zero-depth"))
                bad |= shaded_seen.calls[0][4] || shaded_seen.calls[0][5] ||
                       shaded_seen.calls[0][6] != 0x10000;
            if (!strcmp(vector->name, "signed-clamp"))
                bad |= shaded_seen.calls[1][4] != (uint32_t)-128 ||
                       shaded_seen.calls[1][5] != 128 || shaded_seen.calls[1][6] != 128;
            if (!strcmp(vector->name, "x-high-equal"))
                bad |= shaded_seen.calls[3][0] != 0x78 || shaded_seen.calls[3][1] != 7 ||
                       shaded_seen.calls[3][2] != 128;
            if (!strcmp(vector->name, "y-low-close-crossing"))
                bad |= shaded_seen.calls[3][0] != 0x78 || shaded_seen.calls[3][1] != 0x67430074 ||
                       shaded_seen.calls[3][2] != 0x58ab0074;
            if (vector->kind == SHADED_FACET)
                bad |= shaded_seen.count_high != 0x6743;
            if (vector->kind == SHADED_MAP) {
                static const char expected[] =
                    " v(win+0,0xa0,0x7,0x80) v(win+0,0x12,0x1b,0x80) polygon(win+80,mode 0)";
                shaded_seen.flat_log = fnv((const uint8_t *)side->transcript, side->length);
                bad |= shaded_seen.colour != 0x6800 || shaded_seen.ncalls != 0 ||
                       side->length != sizeof expected - 1 ||
                       memcmp(side->transcript, expected, sizeof expected - 1);
            }
            if (vector->kind == SHADED_TILE)
                bad |= shaded_seen.ncalls != 8 || tile_points[7] != SHADED_CANARY ||
                       tile_points[72] != SHADED_CANARY;
            if (vector->kind == SHADED_INLINE)
                bad |= shaded_seen.ncalls != 4;
            for (unsigned k = 0; k < shaded_seen.ncalls; k++) {
                uint32_t *call = shaded_seen.calls[k];
                uint32_t offset = call[0] == 0x78 ? 0x80 : 0;
                bad |= call[3] != (uint32_t)(uintptr_t)window_rec + offset;
                call[3] -= (uint32_t)(uintptr_t)window_rec;
            }
            if (!j)
                reference = shaded_seen;
            else if (!vector_faults)
                bad |= memcmp(&reference, &shaded_seen, sizeof reference) != 0;
            printf("G3D shaded %s %s: calls %u crossings %u count %08lx flags %08lx "
                   "step %04lx/%04lx/%lu/%lu pc %lu marker %08lx digest %08lx %s\n",
                   vector->name, side->name, shaded_seen.ncalls, shaded_seen.ncrossings,
                   (unsigned long)shaded_seen.count, (unsigned long)shaded_seen.flags,
                   (unsigned long)shaded_seen.restored, (unsigned long)shaded_seen.decremented,
                   (unsigned long)shaded_seen.branch, (unsigned long)shaded_seen.cursor,
                   (unsigned long)shaded_seen.pc, (unsigned long)shaded_seen.marker,
                   (unsigned long)fnv((const uint8_t *)&shaded_seen, sizeof shaded_seen),
                   bad ? "DIFF" : "PASS");
            if (bad && j && !vector_faults) {
                const uint32_t *expected = (const uint32_t *)&reference;
                const uint32_t *actual = (const uint32_t *)&shaded_seen;
                for (unsigned k = 0; k < sizeof reference / sizeof *expected; k++) {
                    if (actual[k] == expected[k])
                        continue;
                    printf("  shaded observation +%#x: %08lx != %08lx\n",
                           k * 4, (unsigned long)expected[k], (unsigned long)actual[k]);
                    break;
                }
            }
            vector_differ |= !!bad;
        }
        *faults += vector_faults;
        if (!vector_faults)
            differ += vector_differ;
    }
    SET_SLOT(hg2d, 0x74, w_shaded_vertex);
    SET_SLOT(hg2d, 0x78, w_shaded_polygon);
    *cross_observer = NULL;
    *count_observer = NULL;
    for (unsigned i = 0; i < sizeof traps / sizeof *traps; i++) {
        uint8_t *address = (void *)(uintptr_t)traps[i];
        *address = shaded_saved_bytes[i];
        FlushInstructionCache(GetCurrentProcess(), address, 1);
    }
    for (unsigned i = sizeof traps / sizeof *traps; i > 0; i--)
        VirtualProtect((void *)(uintptr_t)traps[i - 1], 1, protection[i - 1], &old);
    RemoveVectoredExceptionHandler(handler);
    VirtualFree(guard, 0, MEM_RELEASE);
    printf("G3D shaded directed: %u vectors, %u differ, %u faults\n",
           (unsigned)(sizeof vectors / sizeof *vectors), differ, *faults);
    return differ;
}

/* Fixed textured bytecode, separate from the random generator. */
enum {
    TEXTURED_QUOTIENT = 1, TEXTURED_RESTORED, TEXTURED_SUBMIT, TEXTURED_CLOSED,
    TEXTURED_LOOP, TEXTURED_ROUTE, TEXTURED_TILE_RETURN, TEXTURED_FAST_DEPTH,
    TEXTURED_INTERSECTION, TEXTURED_LOOP_EDGE
};
enum {
    TEX_FACE = 1, TEX_FAST = 2, TEX_BLOCK = 4, TEX_MAP = 8, TEX_AWAY = 16,
    TEX_RAW = 32, TEX_RELOAD = 64, TEX_WRAP = 128, TEX_INDEX_WRAP = 256,
    TEX_FIXED_TRI = 512, TEX_GRID = 1024, TEX_TILE = 2048, TEX_TILE_OFF = 4096
};
enum { TEX_MARKER = 0x481e4c, TEX_CANARY = 0x9d };
struct textured_vector {
    const char *name;
    unsigned flags;
    uint16_t count;
    int32_t points[4][3];
};

static const struct textured_vector textured_vectors[] = {
    {"x-high-equal", 0, 3, {{128,7,128},{18,27,128},{128,-17,128}}},
    {"x-low-equal", 0, 3, {{-128,7,128},{18,27,128},{-128,-17,128}}},
    {"y-high-equal", 0, 3, {{7,128,128},{18,27,128},{-17,128,128}}},
    {"y-low-equal", 0, 3, {{7,-128,128},{18,27,128},{-17,-128,128}}},
    {"x-high-first-bit", 0, 2, {{129,7,128},{180,27,128}}},
    {"x-low-first-bit", 0, 2, {{-129,7,128},{-180,27,128}}},
    {"y-high-first-bit", 0, 2, {{7,129,128},{27,180,128}}},
    {"y-low-repeat-reject", 0, 2, {{7,-129,128},{27,-180,128}}},
    {"x-high-early-close-crossing", 0, 2, {{4,7,128},{180,27,128}}},
    {"x-low-exit", 0, 2, {{4,7,128},{-180,27,128}}},
    {"y-high-exit", 0, 2, {{7,4,128},{27,180,128}}},
    {"y-low-close-crossing", 0, 2, {{7,4,128},{27,-180,128}}},
    {"reentry-accept", 0, 3, {{129,170,128},{150,169,128},{9,17,128}}},
    {"reentry-reject", 0, 3, {{127,0,128},{129,200,128},{0,256,128}}},
    {"x-high-reentry-reload", TEX_RELOAD, 2, {{180,7,128},{4,27,128}}},
    {"reentry-both-y-high", 0, 4, {{0,0,128},{200,0,128},{200,300,128},{0,0,128}}},
    {"fractional-crossings", 0, 3, {{20,10,127},{249,251,129},{16,-149,131}}},
    {"positive-repair", 0, 2, {{127,0,1},{INT32_MIN,0,1}}},
    {"negative-repair", 0, 2, {{2147483646,0,1},{INT32_MIN,0,127}}},
    {"zero-divisor", 0, 2, {{0,0,-1},{INT32_MIN,0,INT32_MAX}}},
    {"zero-depth", 0, 2, {{0,0,0},{0,0,0}}},
    {"signed-clamp", 0, 2, {{-128,0,128},{-129,130,129}}},
    {"signed-clamp-min", 0, 2, {{INT32_MIN,INT32_MIN,INT32_MIN},{INT32_MIN,INT32_MIN,INT32_MIN}}},
    {"close-count-wrap", TEX_WRAP, 2, {{4,7,128},{18,27,128}}},
    {"raw-indexed", TEX_RAW, 2, {{191,7,128},{-200,-180,128}}},
    {"facet-count-two", 0, 2, {{4,7,128},{18,27,128}}},
    {"facet-count-zero", 0, 0, {{4,7,128},{18,27,128}}},
    {"facet-count-one", 0, 1, {{4,7,128},{18,27,128}}},
    {"face-count-two", TEX_FACE, 2, {{4,7,128},{18,27,128}}},
    {"face-count-zero", TEX_FACE, 0, {{4,7,128},{18,27,128}}},
    {"face-count-one", TEX_FACE, 1, {{4,7,128},{18,27,128}}},
    {"facet-index-wrap", TEX_INDEX_WRAP, 2, {{4,7,128},{18,27,128}}},
    {"face-index-wrap", TEX_FACE | TEX_INDEX_WRAP, 2, {{4,7,128},{18,27,128}}},
    {"facet-high-count-index", TEX_INDEX_WRAP, 0x8000, {{4,7,128},{18,27,128}}},
    {"face-high-count-index", TEX_FACE | TEX_INDEX_WRAP, 0x8000, {{4,7,128},{18,27,128}}},
    {"facet-high-count-pc", TEX_AWAY, 0x8000, {{0}}},
    {"face-high-count-pc", TEX_FACE | TEX_AWAY, 0x8000, {{0}}},
    {"facet-facing-away", TEX_AWAY, 0xffff, {{0}}},
    {"face-facing-away", TEX_FACE | TEX_AWAY, 0xffff, {{0}}},
    {"facet-flat-map", TEX_MAP | TEX_FAST | TEX_RAW, 2, {{160,7,128},{18,27,128}}},
    {"face-flat-map", TEX_FACE | TEX_MAP | TEX_FAST | TEX_RAW, 2, {{160,7,128},{18,27,128}}},
    {"fast-gate-count-two", TEX_FAST, 2, {{4,7,128},{18,27,128}}},
    {"fast-gate-bit-three", TEX_FAST | TEX_BLOCK, 3, {{4,7,128},{18,27,128},{29,-13,128}}},
    {"fast-facet-triangle", TEX_FAST, 3, {{4,7,128},{18,27,128},{29,-13,128}}},
    {"fast-facet-quad", TEX_FAST, 4, {{4,7,128},{18,27,128},{29,-13,128},{-47,-21,128}}},
    {"fast-face-quad", TEX_FACE | TEX_FAST, 4, {{4,7,128},{18,27,128},{29,-13,128},{-47,-21,128}}},
    {"fast-face-triangle", TEX_FACE | TEX_FAST | TEX_FIXED_TRI, 3, {{4,7,128},{18,27,128},{29,-13,128}}},
    {"grid-diagonals", TEX_GRID, 0, {{0}}},
    {"tile-textured", TEX_TILE, 0x1022, {{0}}},
    {"tile-untextured", TEX_TILE | TEX_TILE_OFF, 0x1022, {{0}}},
    {"tile-lit-88", TEX_TILE, 0x8811, {{0}}},
    {"tile-lit-89", TEX_TILE, 0x8955, {{0}}},
    {"tile-oversized-flat", TEX_TILE | TEX_TILE_OFF, 0x1122, {{0}}},
};

struct textured_observation {
    uint32_t calls[256][9], events[768][8];
    unsigned ncalls, nevents, nsteps, stopped, overflow;
    uint32_t pc, marker, repairs, flat_log;
    uint8_t clip[0x131], global_state[GLOBAL_SIZE];
};

static struct textured_observation textured_seen;
static uint8_t *textured_program;
static const uint32_t *textured_register[7];
static int textured_stop, textured_rewrite, textured_wrap;
static uint32_t textured_repaired_before;
static uint32_t textured_tile_kind;

/* Register order is EAX, ECX, EDX, EBX, ESI, EDI, EBP. */
static void textured_event(unsigned type, const uint32_t regs[7], uint32_t first, uint32_t second)
{
    if (type == TEXTURED_LOOP_EDGE && (!textured_stop || !textured_seen.nsteps))
        return;

    unsigned i = textured_seen.nevents++;
    uint32_t *event;

    if (i >= sizeof textured_seen.events / sizeof *textured_seen.events) {
        textured_seen.overflow = 1;
        return;
    }
    event = textured_seen.events[i];
    event[0] = type;
    switch (type) {
    case TEXTURED_QUOTIENT:
        event[1] = regs[6];
        event[2] = first;
        event[3] = second;
        if (!second || (int64_t)(int32_t)first * INT64_C(0x80000000) /
            (int32_t)second > INT32_MAX ||
            (int64_t)(int32_t)first * INT64_C(0x80000000) / (int32_t)second < INT32_MIN)
            textured_seen.repairs++;
        break;
    case TEXTURED_RESTORED:
        memcpy(event + 1, regs, 5 * sizeof *regs);
        event[6] = regs[6];
        break;
    case TEXTURED_SUBMIT:
        memcpy(event + 1, regs, 7 * sizeof *regs);
        event[6] -= (uint32_t)(uintptr_t)window_rec;
        break;
    case TEXTURED_CLOSED:
        event[1] = regs[0] - (uint32_t)(uintptr_t)global;
        event[2] = regs[1];
        event[3] = regs[2];
        event[4] = r32(global + 0x2f4);
        break;
    case TEXTURED_LOOP:
        textured_seen.nsteps++;
        event[1] = first;
        event[2] = regs[1];
        event[3] = second;
        event[4] = regs[4] - (uint32_t)(uintptr_t)textured_program;
        break;
    case TEXTURED_ROUTE:
        event[1] = first;
        event[2] = r16(global + 0x12a2);
        break;
    case TEXTURED_TILE_RETURN:
        event[1] = r32(cur->image + 0x4968);
        break;
    case TEXTURED_FAST_DEPTH:
    case TEXTURED_INTERSECTION:
        event[1] = first;
        break;
    case TEXTURED_LOOP_EDGE:
        event[1] = first;
        event[2] = regs[1];
        event[3] = regs[4] - (uint32_t)(uintptr_t)textured_program;
        /* Record second-iteration entry (1) or the exit to the close (2). */
        textured_seen.stopped = first ? 1 : 2;
        break;
    }
}

static void textured_observer(unsigned type, uint32_t first, uint32_t second)
{
    uint32_t regs[7];
    for (unsigned i = 0; i < 7; i++)
        regs[i] = *textured_register[i];
    textured_event(type, regs, first, second);
    if (textured_seen.stopped)
        fault_land();
}

static LONG WINAPI textured_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *c = exception->ContextRecord;
    uint32_t address = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;
    const uint8_t *stack = (const uint8_t *)(uintptr_t)c->Esp;
    uint32_t regs[] = {c->Eax, c->Ecx, c->Edx, c->Ebx, c->Esi, c->Edi, c->Ebp};

    if (!in_g3d || cur != &retail ||
        exception->ExceptionRecord->ExceptionCode != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    switch (address) {
    case 0x206ed71a: {
        uint32_t caller = r32(stack);
        unsigned y = caller == 0x206ed79f || caller == 0x206ed7e5;
        unsigned low = caller == 0x206ed79f || caller == 0x206ed829;
        uint32_t coordinate = r32(cur->image + 0xc0 + 4 * y);
        uint32_t depth = r32(cur->image + 0xc8);

        textured_event(TEXTURED_QUOTIENT, regs, low ? depth + coordinate : depth - coordinate, c->Ebx);
        c->Eax = r32(cur->image + 0x227);
        c->Eip = address + 5;
        break;
    }
    case 0x206edf76: case 0x206edfd7: case 0x206ee038: case 0x206ee099:
        textured_event(TEXTURED_RESTORED, regs, 0, 0);
        /* Retail keeps the intersection V in scratch across the wrapper return. */
        textured_event(TEXTURED_INTERSECTION, regs, r32(cur->image + 0x223), 0);
        c->Eip = r32(stack);
        c->Esp += 4;
        break;
    case 0x206edf02:
        textured_event(TEXTURED_SUBMIT, regs, 0, 0);
        /* Execute push ebp, above the already allocated alignment word. */
        c->Esp -= 4;
        w32((uint8_t *)(uintptr_t)c->Esp, c->Ebp);
        c->Eip = address + 1;
        break;
    case 0x206ee1ab:
        textured_event(TEXTURED_CLOSED, regs, 0, 0);
        c->Eip = r32(stack);
        c->Esp += 4;
        break;
    case 0x206f08d5: case 0x206f0c51:
        regs[1] = --c->Ecx;
        textured_event(TEXTURED_LOOP, regs, c->Ecx + 1, c->Ecx != 0);
        c->Eip = c->Ecx ? address - 8 : address + 2;
        break;
    case 0x206f08cd: case 0x206f0c49: case 0x206f08d7: case 0x206f0c53: {
        int entering = address == 0x206f08cd || address == 0x206f0c49;
        textured_event(TEXTURED_LOOP_EDGE, regs, entering, 0);
        if (textured_seen.stopped) {
            c->Eip = (uint32_t)(uintptr_t)fault_land;
            c->Esp = saved_esp - 64;
        } else {
            /* Replay the next-vertex or close call at the reached address. */
            c->Esp -= 4;
            w32((uint8_t *)(uintptr_t)c->Esp, address + 5);
            c->Eip = entering ? 0x206f0ade : 0x206f0b78;
        }
        break;
    }
    case 0x206f08bf: case 0x206f0c3b:
        textured_event(TEXTURED_ROUTE, regs, 0, 0);
        c->Esp -= 4;
        w32((uint8_t *)(uintptr_t)c->Esp, address + 5);
        c->Eip = 0x206f09c6;
        break;
    case 0x206f0970: case 0x206f091a: case 0x206f0c96:
        if (!textured_seen.nevents)
            textured_event(TEXTURED_ROUTE, regs, address == 0x206f0970 ? 3 : 4, 0);
        c->Eax = r16((const uint8_t *)(uintptr_t)c->Esi);
        c->Eip = address + 3;
        break;
    case 0x206f0d71: case 0x206f127a:
        if (!textured_tile_kind && r16((const uint8_t *)(uintptr_t)c->Ebp + 8) == 0)
            textured_event(TEXTURED_FAST_DEPTH, regs, r16((const uint8_t *)(uintptr_t)c->Ebp + 8), 0);
        /* Both prologues load the depth word from [ebp+8]. */
        c->Eax = (c->Eax & 0xffff0000u) | r16((const uint8_t *)(uintptr_t)c->Ebp + 8);
        c->Eip = address + 4;
        break;
    case 0x206ea419: case 0x206ea496: case 0x206ea4e3:
        textured_event(TEXTURED_TILE_RETURN, regs, 0, 0);
        if (address == 0x206ea4e3) {
            c->Eax &= 0xffff0000u;
            c->EFlags = (c->EFlags & ~0x8d5u) | 0x44u;
            c->Eip = address + 3;
        } else {
            c->Esp -= 4;
            w32((uint8_t *)(uintptr_t)c->Esp, r32(cur->image + 0xc0));
            c->Eip = address + 6;
        }
        break;
    default:
        return EXCEPTION_CONTINUE_SEARCH;
    }
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void textured_call(unsigned slot, const uint32_t *args, uint32_t ecx, uint32_t edx)
{
    unsigned index = textured_seen.ncalls++;
    if (index >= sizeof textured_seen.calls / sizeof *textured_seen.calls) {
        textured_seen.overflow = 1;
        return;
    }
    uint32_t *call = textured_seen.calls[index];
    call[0] = slot;
    call[1] = ecx;
    call[2] = edx;
    memcpy(call + 3, args, (slot == 0x48 ? 6 : 1) * sizeof *args);
    call[3] -= (uint32_t)(uintptr_t)window_rec;
}

static void STDCALL __attribute__((used)) textured_vertex_log(const uint32_t *args, uint32_t ecx, uint32_t edx)
{
    textured_call(0x48, args, ecx, edx);
    w32(global + 0x2f0, r32(global + 0x2f0) + 1);
    if (textured_seen.ncalls == 1 && textured_rewrite)
        w32(cur->image + 0x29a, 8);
    if (textured_seen.ncalls == 2 && textured_wrap)
        w32(global + 0x2f0, 0x80000000u);
}

static void STDCALL __attribute__((used)) textured_close_log(const uint32_t *args, uint32_t ecx, uint32_t edx)
{
    textured_call(0x4c, args, ecx, edx);
}

void textured_vertex_entry(void), textured_close_entry(void);
__asm__(".text\n_textured_vertex_entry:\n\t"
        "leal 4(%esp),%eax\n\tpushl %edx\n\tpushl %ecx\n\tpushl %eax\n\t"
        "call _textured_vertex_log@12\n\tmovl $0x67430048,%ecx\n\t"
        "movl $0x58ab0048,%edx\n\txorl %eax,%eax\n\tret $24\n"
        "_textured_close_entry:\n\t"
        "leal 4(%esp),%eax\n\tpushl %edx\n\tpushl %ecx\n\tpushl %eax\n\t"
        "call _textured_close_log@12\n\tmovl $0x4127004c,%ecx\n\t"
        "movl $0x5bc0004c,%edx\n\txorl %eax,%eax\n\tret $4\n");

static const uint16_t textured_uvs[4][2] = {
    {0xf125, 0x2347}, {0x3861, 0xf923}, {0x6ca7, 0x85c1}, {0xab15, 0x0d59}
};

static unsigned build_textured_program(uint8_t *code, const struct textured_vector *v)
{
    unsigned at = 0;
    if (v->flags & TEX_GRID) {
        w16(code, 0x15);
        w16(code + 2, 2);
        w16(code + 4, 1);
        w16(code + 6, 8);
        w16(code + 8, 8);
        w16(code + 10, -8);
        w16(code + 12, 48);
        w16(code + 14, -4);
        w16(code + 16, 4);
        for (unsigned i = 0; i < 6; i++) {
            w16(code + 18 + 4 * i, 0x1234 + 0x123 * i);
            w16(code + 20 + 4 * i, i & 1);
        }
        return 42;
    }
    if (v->flags & TEX_TILE) {
        unsigned size = !strcmp(v->name, "tile-oversized-flat") ? 0x2000 : 0x100;
        w16(code, 0x3d);
        w16(code + 2, 0x1000 | (v->count >> 8));
        w16(code + 4, (uint8_t)v->count);
        w16(code + 6, size);
        w16(code + 10, size);
        return 24;
    }
    if (v->flags & TEX_FAST) {
        w16(code, 0x7d);
        at = 2;
    }
    w16(code + at, v->flags & TEX_FACE ? 0x60 : 0x20);
    w16(code + at + 2, v->count);
    if (v->flags & TEX_FACE) {
        w16(code + at + 4, (v->flags & TEX_AWAY) ? 1 : -1);
        w16(code + at + 10, 1);
        if (v->flags & TEX_MAP)
            w16(code + at + 14, 1);
    } else {
        w32(code + at + 10, (v->flags & TEX_AWAY) != 0);
    }
    unsigned header = v->flags & TEX_FACE ? 16 : 14;
    unsigned index = v->flags & TEX_INDEX_WRAP ? (v->count & 0x8000 ? 0x8000 : 0x1000) : 0;
    for (unsigned i = 0; i < 4; i++) {
        uint8_t *operand = code + at + header + 6 * i;
        w16(operand, index && i < 2 ? index : i);
        w16(operand + 2, textured_uvs[i][0]);
        w16(operand + 4, textured_uvs[i][1]);
    }
    return at + (uint16_t)(header + 6 * v->count);
}

static void seed_textured_fixture(struct side *side, const struct textured_vector *v,
                                  uint8_t *points, uint8_t *tile_points)
{
    memset(global, 0, sizeof global);
    memset(window_rec, TEX_CANARY, sizeof window_rec);
    memcpy(side->image, side->pristine, IMAGE_SIZE);
    side->length = 0;
    w32(side->image + 0x12a, (uint32_t)(uintptr_t)points);
    w32(side->image + 0x161, (uint32_t)(uintptr_t)window_rec);
    w16(side->image + 0xf6, v->flags & TEX_RAW ? 2 : 0);
    w32(global + 0x2f4, 0xbeef0001);
    w16(global + 0xcb6, 1);
    w16(global + 0xdca, !!(v->flags & TEX_MAP));
    w16(global + 0x12a4, v->flags & TEX_BLOCK ? 8 : 0);
    w32(global + 0x1194, (uint32_t)(uintptr_t)window_rec);
    w32(global + 0xc94, 0xf23451a3);
    w32(global + 0xc9c, 0x351faae7);
    if (v->flags & (TEX_GRID | TEX_TILE | TEX_MAP)) {
        w32(global + 0x320, 0x10000);
        w16(global + 0xce8, 0x4000);
        w16(global + 0xcf0, 0x4000);
        w16(global + 0xcf8, 0x4000);
    }
    if (v->flags & TEX_MAP)
        w16(global + 0xb32, 1);
    if (v->flags & TEX_GRID)
        w32(global + 0xce0, 0x40000);
    if (v->flags & TEX_TILE) {
        w32(side->image + 0x12a, (uint32_t)(uintptr_t)(side->image + 0x31e));
        w32(side->image + 0x4c16, (uint32_t)(uintptr_t)(tile_points + 8));
        w16(side->image + 0x4c1a, 5);
        w16(side->image + 0x17c, 1);
        w32(side->image + 0x4968, 0xda301392);
        w32(global + 0x30c, 300);
        w32(global + 0x318, (uint32_t)-500);
        w16(global + 0x39c, !(v->flags & TEX_TILE_OFF));
    }
}

static unsigned count_textured_events(unsigned type)
{
    unsigned count = 0;
    for (unsigned i = 0; i < textured_seen.nevents; i++)
        count += textured_seen.events[i][0] == type;
    return count;
}

static int check_textured_vector(const struct textured_vector *v, struct side *side,
                                unsigned end, unsigned bounded)
{
    const uint32_t (*calls)[9] = textured_seen.calls;
    unsigned ncalls = textured_seen.ncalls;
    int bad = textured_seen.marker != (bounded ? 0 : TEX_MARKER) ||
              textured_seen.stopped != bounded ||
              (!bounded && textured_seen.pc != end + 8) ||
              r16(global + 0x12a2) != 0;
    unsigned flags = v->flags;
    if ((flags & TEX_AWAY) && v->count == 0x8000) {
        unsigned pc_advance = flags & TEX_FACE ? 0x0010 : 0x000e;
        bad |= textured_seen.pc != pc_advance + 8; /* Marker and terminator consume 8 bytes. */
    }
    if (side == &retail)
        bad |= textured_seen.repairs != cover_divfix - textured_repaired_before;
    for (unsigned i = 0; i < ncalls; i++)
        bad |= calls[i][3] != (calls[i][0] == 0x4c ? 0x80 : 0);
    if (!(flags & (TEX_AWAY | TEX_GRID | TEX_TILE))) {
        unsigned route = (flags & TEX_FAST) && !(flags & TEX_MAP);
        unsigned fast = route && !(flags & TEX_BLOCK) && (v->count == 3 || v->count == 4);
        bad |= count_textured_events(TEXTURED_ROUTE) != 1 ||
               textured_seen.events[0][1] != (fast ? v->count : 0) ||
               textured_seen.events[0][2] != route ||
               count_textured_events(TEXTURED_FAST_DEPTH) != fast;
        if (!fast) {
            unsigned header = flags & TEX_FACE ? 16 : 14;
            unsigned start = !!(flags & TEX_FAST) * 2 + header;
            uint32_t restored = (uint32_t)v->count - 1;
            uint32_t decremented = restored - 1;
            unsigned steps = bounded ? 1 : v->count - 1;

            bad |= textured_seen.nsteps != steps;
            for (unsigned i = 0, step = 0; i < textured_seen.nevents; i++) {
                const uint32_t *event = textured_seen.events[i];
                if (event[0] != TEXTURED_LOOP)
                    continue;
                bad |= event[1] != restored - step || event[2] != decremented - step ||
                       event[3] != (decremented != step) || event[4] != start + 12 + 6 * step;
                step++;
            }
        }
        if (fast && !(flags & TEX_MAP)) {
            bad |= ncalls != v->count + 1u || r16(side->image + 0x6948) != 0;
            for (unsigned i = 0; i < v->count; i++) {
                unsigned k = v->count - i - 1;
                for (unsigned axis = 0; axis < 3; axis++)
                    bad |= calls[i][4 + axis] != (uint32_t)v->points[k][axis];
                bad |= calls[i][7] != (uint32_t)(uint16_t)(textured_uvs[k][0] + 0xf234) << 16 ||
                       calls[i][8] != (uint32_t)(uint16_t)(textured_uvs[k][1] + 0x351f) << 16;
            }
        }
    }
    if (flags & TEX_RELOAD)
        bad |= ncalls < 2 || calls[1][0] != 0x48 || calls[1][4] != 8;
    if (flags & TEX_MAP)
        bad |= ncalls || r32(global + 0x3c0) != 0x6800 || !side->length;
    if (flags & TEX_RAW && !(flags & TEX_MAP))
        bad |= ncalls != 3 || calls[0][4] != 191 || calls[1][4] != (uint32_t)-200 ||
               calls[2][0] != 0x4c || calls[2][1] != 0 || calls[2][2] != 0x58ab0048;
    if (flags & TEX_WRAP)
        bad |= r32(global + 0x2f0) != 0x7fffffff;
    if (flags & TEX_TILE_OFF)
        bad |= count_textured_events(TEXTURED_TILE_RETURN) ||
               r32(side->image + 0x4968) != 0xda301392;
    if (!strcmp(v->name, "tile-textured"))
        bad |= count_textured_events(TEXTURED_TILE_RETURN) != 8 || ncalls < 8;
    if (!strcmp(v->name, "grid-diagonals"))
        bad |= ncalls != 8;
    if (!strcmp(v->name, "zero-depth"))
        bad |= calls[0][4] || calls[0][5] || calls[0][6] != 0x10000;
    if (!strcmp(v->name, "y-low-close-crossing"))
        bad |= ncalls != 4 || calls[3][1] != 0x67430048 || calls[3][2] != 0x58ab0048;
    if (!strcmp(v->name, "x-high-early-close-crossing"))
        bad |= ncalls != 4 || calls[3][1] != 7 || calls[3][2] != 4;
    if (!strcmp(v->name, "x-high-equal"))
        bad |= ncalls != 4 || calls[3][1] != 7 || calls[3][2] != 128;
    if (!strcmp(v->name, "positive-repair"))
        bad |= textured_seen.repairs != 1 || ncalls != 5;
    if (!strcmp(v->name, "negative-repair"))
        bad |= textured_seen.repairs != 3 || ncalls != 5;
    if (!strcmp(v->name, "zero-divisor"))
        bad |= textured_seen.repairs != 4 || ncalls != 4;
    return bad;
}

static unsigned check_textured_polygons(unsigned *faults)
{
    static const struct { uint32_t address; uint8_t opcode; } traps[] = {
        {0x206ed71a, 0xa1}, {0x206edf76, 0xc3}, {0x206edfd7, 0xc3},
        {0x206ee038, 0xc3}, {0x206ee099, 0xc3}, {0x206edf02, 0x55},
        {0x206ee1ab, 0xc3}, {0x206f08d5, 0xe2}, {0x206f0c51, 0xe2},
        {0x206f08cd, 0xe8}, {0x206f0c49, 0xe8}, {0x206f08d7, 0xe8}, {0x206f0c53, 0xe8},
        {0x206f08bf, 0xe8}, {0x206f0c3b, 0xe8}, {0x206f0970, 0x0f},
        {0x206f091a, 0x0f}, {0x206f0c96, 0x0f}, {0x206f0d71, 0x66},
        {0x206f127a, 0x66}, {0x206ea419, 0xff}, {0x206ea496, 0xff}, {0x206ea4e3, 0x66},
    };
    static const char *reg_names[] = {
        "_g3d_eax", "_g3d_ecx", "_g3d_edx", "_g3d_ebx", "_g3d_esi", "_g3d_edi", "_g3d_ebp"
    };
    static struct textured_observation reference;
    DWORD protection[sizeof traps / sizeof *traps], old;
    void (**observer)(unsigned, uint32_t, uint32_t) = ours_coff_symbol("_g3dtcb");
    uint8_t *guard = VirtualAlloc(NULL, 0x84000, MEM_RESERVE, PAGE_NOACCESS);
    unsigned differ = 0;
    uint8_t tile_points[25 * 16 + 16];
    void *handler = AddVectoredExceptionHandler(1, textured_breakpoint);

    if (!observer || !guard || !handler ||
        !VirtualAlloc(guard + 0x1000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x3000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x11000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x81000, 0x1000, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    textured_program = guard + 0x4000 - 128;
    uint8_t *points = guard + 0x2000 - 128;
    for (unsigned i = 0; i < sizeof reg_names / sizeof *reg_names; i++) {
        textured_register[i] = ours_coff_symbol(reg_names[i]);
        if (!textured_register[i])
            exit(2);
    }
    for (unsigned i = 0; i < sizeof traps / sizeof *traps; i++) {
        uint8_t *address = (void *)(uintptr_t)traps[i].address;
        if (*address != traps[i].opcode ||
            !VirtualProtect(address, 1, PAGE_EXECUTE_READWRITE, &protection[i]))
            exit(2);
        *address = 0xcc;
        FlushInstructionCache(GetCurrentProcess(), address, 1);
    }
    *observer = textured_observer;
    SET_SLOT(hg2d, 0x48, textured_vertex_entry);
    SET_SLOT(hg2d, 0x4c, textured_close_entry);
    for (unsigned i = 0; i < sizeof textured_vectors / sizeof *textured_vectors; i++) {
        const struct textured_vector *v = textured_vectors + i;
        uint8_t code[128] = {0}, table[128] = {0};
        int terrain = v->flags & (TEX_TILE | TEX_GRID);
        int bounded = !terrain && !(v->flags & TEX_AWAY) && (v->count < 2 || v->count == 0x8000);
        unsigned end = build_textured_program(code, v);
        unsigned sides = 2, vector_faults = 0, vector_differ = 0;
        uint8_t *full_pc = NULL;

        textured_stop = bounded;
        textured_rewrite = !!(v->flags & TEX_RELOAD);
        textured_wrap = !!(v->flags & TEX_WRAP);
        textured_tile_kind = terrain;
        if (!bounded) {
            w16(code + end, 0x8f);
            w32(code + end + 2, TEX_MARKER);
            w16(code + end + 6, 0);
        }
        /* Let a full-width PC advance complete for every facing-away vector. */
        if (v->flags & TEX_AWAY) {
            unsigned full_end = (v->flags & TEX_FAST ? 2 : 0) +
                                (v->flags & TEX_FACE ? 16 : 14) + 6u * v->count;
            if (full_end != end) {
                full_pc = textured_program + full_end;
                if (!VirtualAlloc(full_pc, 8, MEM_COMMIT, PAGE_READWRITE))
                    exit(2);
                memcpy(full_pc, code + end, 8);
            }
        }
        code[127] = table[127] = TEX_CANARY;
        for (unsigned j = 0; j < 4; j++)
            memcpy(table + 16 * j, v->points[j], 12);

        for (unsigned j = 0; j < sides; j++) {
            struct side *side = j ? &ours : &retail;
            uint8_t *high = points + (v->count == 0x8000 ? 0x80000 : 0x10000);
            int bad;

            if (!j && (v->flags & TEX_FIXED_TRI))
                continue;   /* G3D-11: the CD stack is skewed on this path. */
            memset(&textured_seen, 0, sizeof textured_seen);
            memcpy(textured_program, code, sizeof code);
            memcpy(points, table, sizeof table);
            if (v->flags & TEX_INDEX_WRAP) {
                memcpy(high, table, 16);
                memcpy(points, table + 16, 16);
            }
            memset(tile_points, TEX_CANARY, sizeof tile_points);
            seed_textured_fixture(side, v, points, tile_points);
            textured_repaired_before = cover_divfix;
            call_directed(side, 0x1c, 1, (uint32_t)(uintptr_t)textured_program);
            if (faulted || textured_seen.overflow ||
                (!textured_seen.stopped && esp_after != saved_esp) ||
                memcmp(textured_program, code, sizeof code) ||
                (full_pc && memcmp(full_pc, code + end, 8)) ||
                points[127] != TEX_CANARY || window_rec[0x7f] != TEX_CANARY ||
                window_rec[0x81] != TEX_CANARY || tile_points[7] != TEX_CANARY ||
                tile_points[sizeof tile_points - 1] != TEX_CANARY ||
                ((v->flags & TEX_INDEX_WRAP) && memcmp(high, table, 16))) {
                printf("G3D textured fault or guard: %s %s\n", v->name, side->name);
                vector_faults++;
                continue;
            }
            textured_seen.pc = r32(side->image + 0x126) - (uint32_t)(uintptr_t)textured_program;
            textured_seen.marker = r32(global + 0x1298);
            textured_seen.flat_log = fnv((const uint8_t *)side->transcript, side->length);
            memcpy(textured_seen.clip, side->image + 0xc0, 0x66);
            memcpy(textured_seen.clip + 0x66, side->image + 0x21b, 0xcb);
            memcpy(textured_seen.global_state, global, sizeof global);
            /* This pointer is shared by both sides and process-specific. */
            w32(textured_seen.global_state + 0x1194, 0);
            bad = check_textured_vector(v, side, end, bounded);
            if (!j)
                reference = textured_seen;
            else if (!vector_faults && !(v->flags & TEX_FIXED_TRI))
                bad |= memcmp(&reference, &textured_seen, sizeof reference) != 0;
            printf("G3D textured %s %s: calls %u events %u repairs %u pc %lu marker %08lx digest %08lx %s\n",
                   v->name, side->name, textured_seen.ncalls, textured_seen.nevents, textured_seen.repairs,
                   (unsigned long)textured_seen.pc, (unsigned long)textured_seen.marker,
                   (unsigned long)fnv((const uint8_t *)&textured_seen, sizeof textured_seen),
                   bad ? "DIFF" : "PASS");
            if (bad && j && !(v->flags & TEX_FIXED_TRI)) {
                const uint32_t *expected = (const uint32_t *)&reference;
                const uint32_t *actual = (const uint32_t *)&textured_seen;
                for (unsigned k = 0; k < sizeof reference / sizeof *actual; k++) {
                    if (actual[k] != expected[k]) {
                        printf("  textured observation +%#x: %08lx != %08lx\n", k * 4,
                               (unsigned long)expected[k], (unsigned long)actual[k]);
                        break;
                    }
                }
            }
            vector_differ |= !!bad;
        }
        *faults += vector_faults;
        if (!vector_faults)
            differ += vector_differ;
    }
    SET_SLOT(hg2d, 0x48, w_textured_vertex);
    SET_SLOT(hg2d, 0x4c, w_textured_polygon);
    *observer = NULL;
    for (unsigned i = 0; i < sizeof traps / sizeof *traps; i++) {
        uint8_t *address = (void *)(uintptr_t)traps[i].address;
        *address = traps[i].opcode;
        FlushInstructionCache(GetCurrentProcess(), address, 1);
    }
    for (unsigned i = sizeof traps / sizeof *traps; i > 0; i--)
        VirtualProtect((void *)(uintptr_t)traps[i - 1].address, 1, protection[i - 1], &old);
    RemoveVectoredExceptionHandler(handler);
    VirtualFree(guard, 0, MEM_RELEASE);
    printf("G3D textured directed: %u vectors, %u differ, %u faults\n",
           (unsigned)(sizeof textured_vectors / sizeof *textured_vectors), differ, *faults);
    return differ;
}

/* Directed shaded-textured programs. The retail breakpoints single-step the
 * original instruction, including LOOP, before reinstalling the breakpoint. */
enum {
    ST_QUOTIENT = 1, ST_RESTORED, ST_INTERSECTION, ST_SUBMIT,
    ST_CLOSE_INPUT, ST_CLOSED, ST_LOOP, ST_LOOP_EDGE, ST_ROUTE,
    ST_FAST_DEPTH, ST_PC
};
enum {
    ST_SPLIT = 1 << 13, ST_REJECT = 1 << 14, ST_CUTOFF = 1 << 15,
    ST_TEXTURE_OFF = 1 << 16, ST_HIGH_INDEX = 1 << 17
};

static const struct textured_vector st_vectors[] = {
    {"st-x-high-equal", 0, 3, {{128,7,128},{18,27,128},{128,-17,128}}},
    {"st-x-low-equal", 0, 3, {{-128,7,128},{18,27,128},{-128,-17,128}}},
    {"st-y-high-equal", 0, 3, {{7,128,128},{18,27,128},{-17,128,128}}},
    {"st-y-low-equal", 0, 3, {{7,-128,128},{18,27,128},{-17,-128,128}}},
    {"st-x-high-first-bit", 0, 2, {{129,7,128},{180,27,128}}},
    {"st-x-low-first-bit", 0, 2, {{-129,7,128},{-180,27,128}}},
    {"st-y-high-first-bit", 0, 2, {{7,129,128},{27,180,128}}},
    {"st-y-low-first-repeat-reject", 0, 2, {{7,-129,128},{27,-180,128}}},
    {"st-close-earlier-crossing", 0, 2, {{4,7,128},{180,27,128}}},
    {"st-x-low-exit", 0, 2, {{4,7,128},{-180,27,128}}},
    {"st-y-high-exit", 0, 2, {{7,4,128},{27,180,128}}},
    {"st-close-y-low-crossing", 0, 2, {{7,4,128},{27,-180,128}}},
    {"st-reentry-accept", 0, 3, {{129,170,128},{150,169,128},{9,17,128}}},
    {"st-reentry-reject", 0, 3, {{127,0,128},{129,200,128},{0,256,128}}},
    {"st-reenter-rewrite", TEX_RELOAD, 2, {{180,7,128},{4,27,128}}},
    {"st-reentry-both-y-high", 0, 4, {{0,0,128},{200,0,128},{200,300,128},{0,0,128}}},
    {"st-fractional-crossings", 0, 3, {{20,10,127},{249,251,129},{16,-149,131}}},
    {"st-positive-repair", 0, 2, {{127,0,1},{INT32_MIN,0,1}}},
    {"st-negative-repair", 0, 2, {{2147483646,0,1},{INT32_MIN,0,127}}},
    {"st-zero-divisor", 0, 2, {{0,0,-1},{INT32_MIN,0,INT32_MAX}}},
    {"st-zero-depth", 0, 2, {{0,0,0},{0,0,0}}},
    {"st-signed-clamp", 0, 2, {{-128,0,128},{-129,130,129}}},
    {"st-signed-clamp-min", 0, 2, {{INT32_MIN,INT32_MIN,INT32_MIN},{INT32_MIN,INT32_MIN,INT32_MIN}}},
    {"st-close-count-wrap", TEX_WRAP, 2, {{4,7,128},{18,27,128}}},
    {"st-raw-indexed", TEX_RAW, 2, {{191,7,128},{-200,-180,128}}},
    {"st-facet-count-two", 0, 2, {{4,7,128},{18,27,128}}},
    {"st-facet-count-zero", 0, 0, {{4,7,128},{18,27,128}}},
    {"st-facet-count-one", 0, 1, {{4,7,128},{18,27,128}}},
    {"st-face-count-two", TEX_FACE, 2, {{4,7,128},{18,27,128}}},
    {"st-face-count-zero", TEX_FACE, 0, {{4,7,128},{18,27,128}}},
    {"st-face-count-one", TEX_FACE, 1, {{4,7,128},{18,27,128}}},
    {"st-facet-index-wrap", TEX_INDEX_WRAP, 2, {{4,7,128},{18,27,128}}},
    {"st-face-index-wrap", TEX_FACE | TEX_INDEX_WRAP, 2, {{4,7,128},{18,27,128}}},
    {"st-facet-high-count-pc", TEX_AWAY, 0x8000, {{0}}},
    {"st-face-high-count-pc", TEX_FACE | TEX_AWAY, 0x8000, {{0}}},
    {"st-facet-flat-map", TEX_MAP | TEX_FAST | TEX_RAW, 2, {{160,7,128},{18,27,128}}},
    {"st-face-flat-map", TEX_FACE | TEX_MAP | TEX_FAST | TEX_RAW, 2, {{160,7,128},{18,27,128}}},
    {"st-fast-gate-count-two", TEX_FAST, 2, {{4,7,128},{18,27,128}}},
    {"st-fast-gate-bit-three", TEX_FAST | TEX_BLOCK, 3, {{4,7,128},{18,27,128},{29,-13,128}}},
    {"st-fast-facet-triangle", TEX_FAST, 3, {{4,7,128},{18,27,128},{29,-13,128}}},
    {"st-fast-facet-quad", TEX_FAST, 4, {{4,7,128},{18,27,128},{29,-13,128},{-47,-21,128}}},
    {"st-fast-face-quad-fixed", TEX_FACE | TEX_FAST | TEX_FIXED_TRI, 4, {{4,7,128},{18,27,128},{29,-13,128},{-47,-21,128}}},
    {"st-facet-header-carry-pc", TEX_AWAY, 0x2aaa, {{0}}},
    {"st-face-header-carry-pc", TEX_FACE | TEX_AWAY, 0x2aaa, {{0}}},
    {"st-raw-fast", TEX_RAW | TEX_FAST, 3, {{19,7,128},{-20,-18,128},{32,-14,128}}},
    {"st-raw-fast-quad", TEX_RAW | TEX_FAST, 4, {{19,7,128},{-20,-18,128},{32,-14,128},{-47,-21,128}}},
    {"st-fast-face-quad-slow", TEX_FACE, 4, {{4,7,128},{18,27,128},{29,-13,128},{-47,-21,128}}},
    {"st-fast-split", TEX_FAST | ST_SPLIT, 3, {{4,7,64},{18,27,224},{29,-13,256}}},
    {"st-fast-reject", TEX_FAST | ST_REJECT, 3, {{204,7,64},{208,27,64},{219,-13,64}}},
    {"st-close-count-cutoff", ST_CUTOFF, 2, {{4,7,128},{18,27,128}}},
    {"st-texture-off", ST_TEXTURE_OFF, 2, {{4,7,128},{18,27,128}}},
    {"st-index-high", TEX_INDEX_WRAP | ST_HIGH_INDEX, 2, {{4,7,128},{18,27,128}}},
};

struct st_observation {
    uint32_t calls[8192][11], events[16384][8];
    unsigned ncalls, nevents, steps, stopped, repairs, overflow;
    uint32_t loop_sp_delta;
    uint32_t pc, marker, flat_log;
    uint8_t clip[0x131], fast[0x7c], global_state[GLOBAL_SIZE];
};

static struct st_observation st_seen;
static const struct textured_vector *st_vector;
static const uint32_t *st_register[7];
static uint8_t *st_program;
static unsigned st_retail_loop, st_fast_depth_seen;
static uint32_t st_loop_sp, st_observer_sp __attribute__((used));

static struct st_trap {
    uint32_t address;
    uint8_t opcode;
} st_traps[] = {
    {0x206ee2ba, 0xa1},
    {0x206eec43, 0xc3}, {0x206eecb6, 0xc3}, {0x206eed29, 0xc3}, {0x206eed9c, 0xc3},
    {0x206ee6dd, 0xe8}, {0x206ee761, 0xd0}, {0x206ee826, 0xe8}, {0x206ee8aa, 0xd0},
    {0x206ee96f, 0xe8}, {0x206ee9f3, 0xd0}, {0x206eeab8, 0xe8}, {0x206eeb3c, 0xe8},
    {0x206eeb42, 0x8b}, {0x206eef06, 0xe9}, {0x206eef4a, 0xe9}, {0x206eef8e, 0xe9},
    {0x206eefd2, 0xe9},
    {0x206eebbc, 0x57}, {0x206eeeb2, 0xff}, {0x206eeec6, 0xc3},
    {0x206ec39d, 0xe2}, {0x206ec5c7, 0xe2},
    {0x206ec395, 0xe8}, {0x206ec39f, 0xe8}, {0x206ec5bf, 0xe8}, {0x206ec5c9, 0xe8},
    {0x206ec387, 0xe8}, {0x206ec5b1, 0xe8},
    {0x206ec3e1, 0x0f}, {0x206ec47c, 0x0f}, {0x206ec60b, 0x0f},
    {0x206ec95c, 0x66}, {0x206ecf10, 0x66},
    {0x206ec3b8, 0x8b}, {0x206ec5e2, 0x8b},
};
static struct st_trap *st_pending;
static unsigned st_loaded_intersection, st_pending_loop;

static void st_event(unsigned type, const uint32_t regs[7], uint32_t first, uint32_t second)
{
    uint32_t *event;
    uint32_t program = (uint32_t)(uintptr_t)st_program;
    uint32_t record = (uint32_t)(uintptr_t)window_rec;
    uint32_t shared = (uint32_t)(uintptr_t)global;

    if (type == ST_LOOP_EDGE && !st_seen.steps)
        return;
    if (st_seen.nevents == sizeof st_seen.events / sizeof *st_seen.events) {
        st_seen.overflow = 1;
        return;
    }
    event = st_seen.events[st_seen.nevents++];
    event[0] = type;
    switch (type) {
    case ST_QUOTIENT: {
        int64_t dividend = (int64_t)(int32_t)first * INT64_C(0x80000000);
        int64_t quotient = second ? dividend / (int32_t)second : 0;
        st_seen.repairs += !second || quotient > INT32_MAX || quotient < INT32_MIN;
        event[1] = first;
        event[2] = second;
        event[3] = regs[6];
        event[4] = regs[5];
        break;
    }
    case ST_RESTORED: case ST_INTERSECTION: case ST_SUBMIT:
        memcpy(event + 1, regs, 7 * sizeof *regs);
        if (type == ST_SUBMIT)
            event[5] -= record;
        break;
    case ST_CLOSE_INPUT: case ST_CLOSED:
        event[1] = regs[1];
        event[2] = regs[2];
        event[3] = regs[5] == shared ? 1 : regs[5] == record + 0x80 ? 2 : regs[5];
        if (type == ST_CLOSE_INPUT && (st_vector->flags & (TEX_FAST | TEX_RAW)) == (TEX_FAST | TEX_RAW))
            event[4] = regs[6];
        if (type == ST_CLOSED) {
            event[4] = regs[0] == shared;
            event[5] = r32(global + 0x2f4);
            event[6] = r32(global + 0x2f0);
        }
        break;
    case ST_LOOP:
        st_seen.steps++;
        event[1] = first;
        event[2] = regs[1];
        event[3] = second;
        event[4] = regs[4] - program;
        break;
    case ST_LOOP_EDGE:
        event[1] = first;
        event[2] = regs[1];
        event[3] = regs[4] - program;
        if (st_vector->count < 2)
            st_seen.stopped = first ? 1 : 2;
        break;
    case ST_ROUTE:
        event[1] = first;
        event[2] = r16(global + 0x12a2);
        event[3] = regs[1];
        event[4] = regs[4] - program;
        break;
    case ST_FAST_DEPTH:
        event[1] = first;
        break;
    case ST_PC:
        event[1] = r32(cur->image + 0x126) - program;
        event[2] = (uint16_t)regs[3];
        event[3] = (uint16_t)regs[2];
        break;
    }
}

static void st_loop_stack(uint32_t sp)
{
    if (!st_seen.steps)
        st_loop_sp = sp;
    if (sp != st_loop_sp)
        st_seen.loop_sp_delta = sp - st_loop_sp;
}

static void __attribute__((used)) st_observe(unsigned type, uint32_t first, uint32_t second)
{
    uint32_t regs[7];
    for (unsigned i = 0; i < 7; i++)
        regs[i] = *st_register[i];
    if (type == ST_LOOP_EDGE)
        st_loop_stack(st_observer_sp);
    st_event(type, regs, first, second);
    if (st_seen.stopped)
        fault_land();
}

/* Both loop edges use the same observer call frame. Sample ESP before the
 * callback prologue so a bounded unwind cannot hide an imbalance. */
void st_observer(unsigned type, uint32_t first, uint32_t second);
__asm__(".text\n_st_observer:\n\tmovl %esp,_st_observer_sp\n\tjmp _st_observe\n");

static LONG WINAPI st_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *c = exception->ContextRecord;
    uint32_t address = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;
    uint32_t code = exception->ExceptionRecord->ExceptionCode;
    uint32_t regs[] = {c->Eax, c->Ecx, c->Edx, c->Ebx, c->Esi, c->Edi, c->Ebp};
    struct st_trap *trap = NULL;

    if (!in_g3d || cur != &retail)
        return EXCEPTION_CONTINUE_SEARCH;
    if (code == EXCEPTION_SINGLE_STEP && st_pending) {
        *(uint8_t *)(uintptr_t)st_pending->address = 0xcc;
        st_pending = NULL;
        c->EFlags &= ~0x100u;
        if (st_pending_loop) {
            regs[1] = c->Ecx;
            st_event(ST_LOOP, regs, st_retail_loop, c->Ecx != 0);
            st_pending_loop = 0;
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    for (unsigned i = 0; i < sizeof st_traps / sizeof *st_traps; i++)
        if (st_traps[i].address == address)
            trap = st_traps + i;
    if (!trap)
        return EXCEPTION_CONTINUE_SEARCH;

    switch (address) {
    case 0x206ee2ba: {
        uint32_t caller = r32((const uint8_t *)(uintptr_t)c->Esp);
        unsigned y_axis = caller == 0x206ee356 || caller == 0x206ee39c;
        unsigned low = caller == 0x206ee356 || caller == 0x206ee3e0;
        uint32_t coordinate = r32(retail.image + 0xc0 + 4 * y_axis);
        uint32_t depth = r32(retail.image + 0xc8);
        st_event(ST_QUOTIENT, regs, low ? depth + coordinate : depth - coordinate, c->Ebx);
        break;
    }
    case 0x206eec43: case 0x206eecb6: case 0x206eed29: case 0x206eed9c:
        st_event(ST_RESTORED, regs, 0, 0);
        st_loaded_intersection = 1;
        break;
    case 0x206ee6dd: case 0x206ee761: case 0x206ee826: case 0x206ee8aa:
    case 0x206ee96f: case 0x206ee9f3: case 0x206eeab8: case 0x206eeb3c:
    case 0x206eeb42: case 0x206eef06: case 0x206eef4a: case 0x206eef8e: case 0x206eefd2:
        if (st_loaded_intersection) {
            st_event(ST_INTERSECTION, regs, 0, 0);
            st_loaded_intersection = 0;
        }
        break;
    case 0x206eebbc:
        st_event(ST_SUBMIT, regs, 0, 0);
        break;
    case 0x206eeeb2:
        st_event(ST_CLOSE_INPUT, regs, 0, 0);
        break;
    case 0x206eeec6:
        st_event(ST_CLOSED, regs, 0, 0);
        break;
    case 0x206ec39d: case 0x206ec5c7:
        st_retail_loop = c->Ecx;
        st_pending_loop = 1;
        break;
    case 0x206ec395: case 0x206ec39f: case 0x206ec5bf: case 0x206ec5c9:
        st_loop_stack(c->Esp);
        st_event(ST_LOOP_EDGE, regs, address == 0x206ec395 || address == 0x206ec5bf, 0);
        if (st_seen.stopped) {
            c->Eip = (uint32_t)(uintptr_t)fault_land;
            c->Esp = saved_esp - 64;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        break;
    case 0x206ec387: case 0x206ec5b1: case 0x206ec3e1: case 0x206ec47c: case 0x206ec60b:
        st_event(ST_ROUTE, regs, address == 0x206ec387 || address == 0x206ec5b1 ? 0 : c->Ecx, 0);
        break;
    case 0x206ec95c: case 0x206ecf10:
        if (!st_fast_depth_seen++)
            st_event(ST_FAST_DEPTH, regs, r16((const uint8_t *)(uintptr_t)c->Ebp + 8), 0);
        break;
    case 0x206ec3b8: case 0x206ec5e2:
        st_event(ST_PC, regs, 0, 0);
        break;
    }
    *(uint8_t *)(uintptr_t)address = trap->opcode;
    st_pending = trap;
    c->Eip = address;
    c->EFlags |= 0x100u;
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void STDCALL __attribute__((used)) st_call_log(const uint32_t *args, uint32_t incoming_eax,
                                                       uint32_t incoming_ecx, uint32_t incoming_edx,
                                                       unsigned slot)
{
    if (st_seen.ncalls == sizeof st_seen.calls / sizeof *st_seen.calls) {
        st_seen.overflow = 1;
        return;
    }
    uint32_t *call = st_seen.calls[st_seen.ncalls++];
    call[0] = slot;
    call[1] = incoming_ecx;
    call[2] = incoming_edx;
    call[3] = incoming_eax == (uint32_t)(uintptr_t)hg2d;
    memcpy(call + 4, args, (slot == 0x50 ? 7 : 1) * sizeof *args);
    call[4] -= (uint32_t)(uintptr_t)window_rec;
    if (slot == 0x50) {
        w32(global + 0x2f0, r32(global + 0x2f0) + 1);
        if (st_seen.ncalls == 1 && (st_vector->flags & TEX_RELOAD))
            w32(cur->image + 0x29a, 8);
        if (st_seen.ncalls == 2 && (st_vector->flags & (TEX_WRAP | ST_CUTOFF)))
            w32(global + 0x2f0, st_vector->flags & TEX_WRAP ? 0x80000000u : 0);
    }
}

void st_vertex_entry(void), st_close_entry(void);
#define ST_TEST_ENTRY(name, slot, bytes) \
    "_" #name ":\n\t" \
    "pushl $" #slot "\n\tpushl %edx\n\tpushl %ecx\n\tpushl %eax\n\t" \
    "leal 20(%esp),%eax\n\tpushl %eax\n\tcall _st_call_log@20\n\t" \
    "movl $0x67430000+" #slot ",%ecx\n\tmovl $0x58ab0000+" #slot ",%edx\n\t" \
    "xorl %eax,%eax\n\tret $" #bytes "\n"
__asm__(".text\n" ST_TEST_ENTRY(st_vertex_entry, 0x50, 28) ST_TEST_ENTRY(st_close_entry, 0x54, 4));
#undef ST_TEST_ENTRY

static void st_marker(uint8_t *at, uint32_t value)
{
    w16(at, 0x8f);
    w32(at + 2, value);
    w16(at + 6, 0);
}

static int check_st_vector(const struct textured_vector *v, unsigned expected_end,
                           uint32_t expected_marker)
{
    unsigned flags = v->flags, n = v->count;
    unsigned fast = (flags & (TEX_FAST | TEX_BLOCK | TEX_MAP)) == TEX_FAST && (n == 3 || n == 4);
    unsigned header = flags & TEX_FACE ? 16 : 14;
    unsigned start = (flags & TEX_FAST ? 2 : 0) + header;
    unsigned routes = 0, closes = 0, tails = 0, depth = 0, edges = 0;
    int bad = st_seen.pc != expected_end || st_seen.marker != expected_marker ||
              st_seen.stopped != (n < 2) || st_seen.loop_sp_delta || r16(global + 0x12a2);
    for (unsigned i = 0; i < st_seen.nevents; i++) {
        const uint32_t *event = st_seen.events[i];
        switch (event[0]) {
        case ST_ROUTE:
            routes++;
            bad |= event[1] != (fast ? n : 0) ||
                   event[2] != ((flags & (TEX_FAST | TEX_MAP)) == TEX_FAST) ||
                   event[3] != n || event[4] != start;
            break;
        case ST_FAST_DEPTH:
            depth++;
            bad |= event[1] != 0;
            break;
        case ST_LOOP_EDGE:
            edges++;
            if (n < 2)
                bad |= event[1] != 1 || event[2] != n - 2u || event[3] != start + 12;
            break;
        case ST_CLOSED:
            closes++;
            bad |= event[4] != 1 || event[5] != 0xbeef0000;
            break;
        case ST_PC:
            tails++;
            bad |= event[1] + 8 != expected_end || event[2] != 6 || event[3] != n * 6u >> 16;
            break;
        }
    }
    bad |= routes != !(flags & TEX_AWAY) || depth != fast || tails != (n >= 2) ||
           st_seen.steps != (fast || (flags & TEX_AWAY) ? 0 : n < 2 ? 1 : n - 1) ||
           edges != st_seen.steps;
    if (flags & (TEX_WRAP | ST_CUTOFF))
        bad |= r32(global + 0x2f0) != (flags & TEX_WRAP ? 0x7fffffffu : UINT32_MAX);
    if (flags & TEX_MAP)
        bad |= st_seen.ncalls || r32(global + 0x3c0) != 0x6800 || !cur->length;
    if (flags & TEX_RELOAD)
        bad |= st_seen.ncalls < 2 || st_seen.calls[1][5] != 8;
    if (fast && !(flags & (ST_SPLIT | ST_REJECT))) {
        bad |= st_seen.ncalls != n + 1 || r16(cur->image + 0x6858) != 0 || closes != 1;
        for (unsigned i = 0; i < n; i++) {
            const uint32_t *call = st_seen.calls[i];
            unsigned k = n - i - 1;
            for (unsigned axis = 0; axis < 3; axis++)
                bad |= call[5 + axis] != (uint32_t)v->points[k][axis];
            const uint8_t *operand = st_program + start + 6 * k;
            bad |= call[8] != ((uint32_t)r16(operand + 2) << 16) + r32(global + 0xc94) ||
                   call[9] != ((uint32_t)r16(operand + 4) << 16) + r32(global + 0xc9c) ||
                   call[10] != (uint32_t)(uint16_t)(0xe41d + 0x144b * k) << 16;
        }
    }
    if (flags & ST_SPLIT)
        bad |= closes <= 1;
    if (flags & ST_REJECT)
        bad |= st_seen.ncalls || closes;
    for (unsigned i = 0; i < st_seen.ncalls; i++) {
        const uint32_t *call = st_seen.calls[i];
        bad |= !call[3] || call[4] != (call[0] == 0x54 ? 0x80 : 0);
        if (call[0] == 0x50)
            bad |= call[1] != call[6] || call[2] != call[5];
        if (call[0] == 0x54 && flags & TEX_RAW)
            bad |= call[1] != (fast ? 0x67430050u : 0) || call[2] != 0x58ab0050;
    }
    if (!strcmp(v->name, "st-raw-indexed"))
        bad |= st_seen.ncalls != 3 || st_seen.calls[0][5] != 191 || st_seen.calls[1][5] != (uint32_t)-200;
    if (!strcmp(v->name, "st-close-y-low-crossing"))
        bad |= st_seen.ncalls != 4 || st_seen.calls[3][1] != 0x67430050 || st_seen.calls[3][2] != 0x58ab0050;
    if (!strcmp(v->name, "st-close-earlier-crossing"))
        bad |= st_seen.ncalls != 4 || st_seen.calls[3][1] != 7 || st_seen.calls[3][2] != 4;
    return bad;
}

static void report_st_intersections(const struct st_observation *reference)
{
    for (unsigned i = 0; i < reference->nevents && i < st_seen.nevents; i++) {
        const uint32_t *expected = reference->events[i], *actual = st_seen.events[i];
        if (expected[0] != ST_INTERSECTION || actual[0] != ST_INTERSECTION)
            continue;
        if (expected[7] != actual[7])
            printf("G3D st %s ours ST_INTERSECTION EBP event %u: %08x != %08x\n",
                   st_vector->name, i, expected[7], actual[7]);
        if (expected[6] != actual[6])
            printf("G3D st %s ours ST_INTERSECTION EDI event %u: %08x != %08x\n",
                   st_vector->name, i, expected[6], actual[6]);
    }
}

static unsigned check_st_polygons(unsigned *faults)
{
    static const char *reg_names[] = {
        "_g3d_eax", "_g3d_ecx", "_g3d_edx", "_g3d_ebx", "_g3d_esi", "_g3d_edi", "_g3d_ebp"
    };
    static struct st_observation reference;
    DWORD protection[sizeof st_traps / sizeof *st_traps], old;
    void (**observer)(unsigned, uint32_t, uint32_t) = ours_coff_symbol("_g3dstcb");
    uint8_t *guard = VirtualAlloc(NULL, 0x86000, MEM_RESERVE, PAGE_NOACCESS);
    unsigned differ = 0;
    void *handler = AddVectoredExceptionHandler(1, st_breakpoint);

    if (!observer || !guard || !handler)
        exit(2);
    const unsigned pages[] = {0x1000, 0x4000, 0x11000, 0x12000, 0x14000, 0xc000, 0x34000, 0x81000};
    for (unsigned i = 0; i < sizeof pages / sizeof *pages; i++)
        if (!VirtualAlloc(guard + pages[i], 0x1000, MEM_COMMIT, PAGE_READWRITE))
            exit(2);
    uint8_t *points = guard + 0x2000 - 128;
    st_program = guard + 0x5000 - 128;
    for (unsigned i = 0; i < sizeof reg_names / sizeof *reg_names; i++) {
        st_register[i] = ours_coff_symbol(reg_names[i]);
        if (!st_register[i])
            exit(2);
    }
    for (unsigned i = 0; i < sizeof st_traps / sizeof *st_traps; i++) {
        uint8_t *address = (void *)(uintptr_t)st_traps[i].address;
        if (*address != st_traps[i].opcode ||
            !VirtualProtect(address, 1, PAGE_EXECUTE_READWRITE, &protection[i])) {
            printf("G3D st trap guard: %p expected %02x got %02x\n", address, st_traps[i].opcode, *address);
            exit(2);
        }
        *address = 0xcc;
    }
    FlushInstructionCache(GetCurrentProcess(), NULL, 0);
    *observer = st_observer;
    SET_SLOT(hg2d, 0x50, st_vertex_entry);
    SET_SLOT(hg2d, 0x54, st_close_entry);
    for (unsigned i = 0; i < sizeof st_vectors / sizeof *st_vectors; i++) {
        const struct textured_vector *v = st_vector = st_vectors + i;
        unsigned flags = v->flags, n = v->count, start = flags & TEX_FAST ? 2 : 0;
        unsigned header = flags & TEX_FACE ? 16 : 14;
        unsigned end = start + header + (uint16_t)(6u * n);
        unsigned short_end = start + (uint16_t)(header + 6u * n);
        unsigned wide_end = start + header + 6u * n;
        unsigned stride_five_end = start + header + (uint16_t)(5u * n);
        uint32_t short_marker = (flags & TEX_FACE ? 0x7b : 0x7a) << 24 | 0x4000;
        uint8_t code[128] = {0}, table[128] = {0};
        uint8_t *high = points + (flags & ST_HIGH_INDEX ? 0x80000 : 0x10000);
        unsigned vector_faults = 0, vector_differ = 0;

        build_textured_program(code, v);
        w16(code + start, flags & TEX_FACE ? 0x7b : 0x7a);
        if (flags & ST_HIGH_INDEX)
            for (unsigned operand = 0; operand < 2; operand++)
                w16(code + start + header + 6 * operand, 0x8000);
        if (n >= 2)
            st_marker(short_end == end ? code + end : code + short_end,
                      short_end == end ? TEX_MARKER : short_marker);
        /* A five-byte stride lands on a UV word in the small faces. Make
         * that word a BGL end opcode so the broken draw completes too. */
        if ((flags & TEX_FACE) && n >= 2 && stride_five_end < sizeof code)
            w16(code + stride_five_end, 0);
        code[127] = table[127] = TEX_CANARY;
        for (unsigned j = 0; j < 4; j++) {
            memcpy(table + 16 * j, v->points[j], 12);
            w32(table + 16 * j + 12, ((uint32_t)(0xe41d + 0x144b * j) << 16) | (0xabcd - 59 * j));
        }

        for (unsigned j = !!(flags & TEX_FIXED_TRI); j < 2; j++) {
            struct side *side = j ? &ours : &retail;
            uint32_t repairs = cover_divfix;
            unsigned bad, expected_end = n < 2 ? start : end + 8;
            uint32_t expected_marker = n < 2 ? 0 : TEX_MARKER;

            memset(&st_seen, 0, sizeof st_seen);
            st_retail_loop = st_fast_depth_seen = st_loaded_intersection = 0;
            memcpy(st_program, code, sizeof code);
            memcpy(points, table, sizeof table);
            if (short_end != end)
                st_marker(st_program + end, TEX_MARKER);
            if ((flags & TEX_FACE) && stride_five_end >= sizeof code)
                st_marker(st_program + stride_five_end, 0xbad00000 | stride_five_end);
            if (wide_end != end)
                st_marker(st_program + wide_end, 0xbad08000);
            if (flags & TEX_INDEX_WRAP) {
                memcpy(high, table, 16);
                memcpy(points, table + 16, 16);
            }
            seed_textured_fixture(side, v, points, NULL);
            if (flags & ST_TEXTURE_OFF)
                w16(global + 0xcb6, 0);
            if (flags & ST_SPLIT)
                w32(side->image + 0x178, 0xf0000000);
            call_directed(side, 0x1c, 1, (uint32_t)(uintptr_t)st_program);
            if (faulted || st_seen.overflow || st_pending ||
                (!st_seen.stopped && esp_after != saved_esp) ||
                memcmp(st_program, code, sizeof code) ||
                points[127] != TEX_CANARY || window_rec[0x7f] != TEX_CANARY ||
                window_rec[0x81] != TEX_CANARY ||
                ((flags & TEX_INDEX_WRAP) && memcmp(high, table, 16))) {
                printf("G3D st fault or guard: %s %s (fault %u overflow %u, %u calls, %u events)\n",
                       v->name, side->name, faulted, st_seen.overflow, st_seen.ncalls, st_seen.nevents);
                vector_faults++;
                continue;
            }
            st_seen.pc = r32(side->image + 0x126) - (uint32_t)(uintptr_t)st_program;
            st_seen.marker = r32(global + 0x1298);
            st_seen.flat_log = fnv((const uint8_t *)side->transcript, side->length);
            memcpy(st_seen.clip, side->image + 0xc0, 0x66);
            memcpy(st_seen.clip + 0x66, side->image + 0x21b, 0xcb);
            memcpy(st_seen.fast, side->image + 0x67e0, sizeof st_seen.fast);
            memcpy(st_seen.global_state, global, sizeof global);
            w32(st_seen.global_state + 0x1194, 0);
            bad = check_st_vector(v, expected_end, expected_marker);
            bad |= cover_divfix - repairs != (j ? 0 : st_seen.repairs);
            unsigned actual_pc = st_seen.pc, actual_marker = st_seen.marker;
            if (!j)
                reference = st_seen;
            else if (!vector_faults && !(flags & TEX_FIXED_TRI))
                bad |= memcmp(&reference, &st_seen, sizeof reference) != 0;
            printf("G3D st %s %s: calls %u events %u repairs %u pc %u marker %08x digest %08x %s\n",
                   v->name, side->name, st_seen.ncalls, st_seen.nevents, st_seen.repairs,
                   actual_pc, actual_marker, fnv((const uint8_t *)&st_seen, sizeof st_seen),
                   bad ? "DIFF" : "PASS");
            if (st_seen.loop_sp_delta)
                printf("G3D st %s %s loop edge ESP delta: %ld\n",
                       v->name, side->name, (long)(int32_t)st_seen.loop_sp_delta);
            if (bad && j && !(flags & TEX_FIXED_TRI)) {
                if (!vector_faults)
                    report_st_intersections(&reference);
                const uint32_t *expected = (const uint32_t *)&reference;
                const uint32_t *actual = (const uint32_t *)&st_seen;
                for (unsigned k = 0; k < sizeof reference / sizeof *actual; k++) {
                    if (actual[k] != expected[k]) {
                        printf("  st observation +%#x: %08x != %08x\n", k * 4, expected[k], actual[k]);
                        break;
                    }
                }
            }
            vector_differ |= !!bad;
        }
        *faults += vector_faults;
        if (!vector_faults)
            differ += vector_differ;
    }
    SET_SLOT(hg2d, 0x50, w_st_vertex);
    SET_SLOT(hg2d, 0x54, w_st_polygon);
    *observer = NULL;
    for (unsigned i = 0; i < sizeof st_traps / sizeof *st_traps; i++)
        *(uint8_t *)(uintptr_t)st_traps[i].address = st_traps[i].opcode;
    FlushInstructionCache(GetCurrentProcess(), NULL, 0);
    for (unsigned i = sizeof st_traps / sizeof *st_traps; i > 0; i--)
        VirtualProtect((void *)(uintptr_t)st_traps[i - 1].address, 1, protection[i - 1], &old);
    RemoveVectoredExceptionHandler(handler);
    VirtualFree(guard, 0, MEM_RELEASE);
    printf("G3D st directed: %u vectors, %u differ, %u faults\n",
           (unsigned)(sizeof st_vectors / sizeof *st_vectors), differ, *faults);
    return differ;
}

/* Directed flat clipping uses the actual BGL entries and HG2D stack slots.
 * The rebuilt callback sees model registers, while the breakpoint lane sees
 * hardware registers and the stubs see actual import arguments on both sides. */
enum {
    FLAT_ENTRY = 1, FLAT_RESTORED, FLAT_INTERSECTION, FLAT_REENTER,
    FLAT_LINE_PLANE, FLAT_LINE_OUTCODE, FLAT_CLOSE_START, FLAT_Y_HIGH_DECISION,
    FLAT_CLOSE_BIT_X_HIGH = 0x206e1fff, FLAT_CLOSE_BIT_X_LOW = 0x206e2025,
    FLAT_CLOSE_BIT_Y_HIGH = 0x206e204b,
    FLAT_DIVIDE = 0x206e18c8, FLAT_QUOTIENT = 0x206e18ca,
    FLAT_SUBMIT = 0x206e1eaa, FLAT_CLOSE_IN = 0x206e20ea,
    FLAT_CLOSE_OUT = 0x206e20ed, FLAT_CLOSED = 0x206e20fe,
};
enum {
    FLAT_RAW = 1, FLAT_REWRITE = 2, FLAT_CUTOFF = 4, FLAT_WRAP = 8,
    FLAT_LINE = 16, FLAT_ST = 32, FLAT_TEX = 64, FLAT_SHADED = 128,
    FLAT_STREAM = 256, FLAT_PROCEDURAL = 512, FLAT_MESH = 1024,
    FLAT_TAIL_X_HIGH = 2048, FLAT_TAIL_X_LOW = 4096, FLAT_TAIL_Y_HIGH = 8192,
    FLAT_LINE_FRACTIONAL = 16384,
};
enum { FLAT_MARKER = 0x19f1a733, FLAT_CANARY = 0x5a };

struct flat_vector {
    const char *name;
    unsigned flags, count;
    unsigned writes, closes, repairs;
    uint32_t points[4][3];
};
static const struct flat_vector flat_vectors[] = {
    {"flat-x-high-odd", 0, 3, 4, 1, 0, {{7,13,129},{178,79,131},{0,21,166}}},
    {"flat-x-high-equality", 0, 2, 2, 1, 0, {{128,3,128},{1,7,128}}},
    {"flat-x-low-equality", 0, 2, 2, 1, 0, {{-128,3,128},{1,7,128}}},
    {"flat-y-high-equality", 0, 2, 2, 1, 0, {{3,128,128},{7,128,128}}},
    {"flat-y-low-equality", 0, 2, 2, 1, 0, {{3,-128,128},{7,-128,128}}},
    {"flat-x-low-crossing", 0, 3, 4, 1, 0, {{3,11,127},{-180,27,127},{5,17,128}}},
    {"flat-y-high-crossing", 0, 3, 4, 1, 0, {{3,11,127},{27,180,127},{5,17,128}}},
    {"flat-y-low-crossing", 0, 3, 4, 1, 0, {{3,11,127},{27,-180,127},{5,17,128}}},
    {"flat-reenter-reload", FLAT_REWRITE, 2, 3, 1, 0, {{3,171,128},{11,17,128}}},
    {"flat-reenter-reject", FLAT_REWRITE, 2, 3, 1, 1, {{3,171,128},{11,17,128}}},
    {"flat-close-first-x-high", 0, 2, 0, 0, 0, {{129,7,128},{130,11,128}}},
    {"flat-close-first-x-low", 0, 2, 0, 0, 0, {{-129,7,128},{-130,11,128}}},
    {"flat-close-first-y-high", 0, 2, 0, 0, 0, {{7,129,128},{11,130,128}}},
    {"flat-close-first-x-high-after-reject", FLAT_TAIL_X_HIGH, 2, 0, 0, 0, {{7,180,128},{200,200,128}}},
    {"flat-close-first-x-low-after-submit", FLAT_TAIL_X_LOW, 2, 3, 0, 0, {{7,11,128},{-200,19,128}}},
    {"flat-close-first-y-high-after-submit", FLAT_TAIL_Y_HIGH, 2, 3, 0, 0, {{7,11,128},{19,200,128}}},
    {"flat-y-low-repeat", 0, 2, 0, 0, 0, {{7,-129,128},{11,-130,128}}},
    {"flat-close-cutoff", FLAT_CUTOFF, 2, 2, 0, 0, {{0,7,128},{1,11,128}}},
    {"flat-close-wrap", FLAT_WRAP, 2, 2, 1, 0, {{0,7,128},{1,11,128}}},
    {"flat-close-last-reload", 0, 2, 3, 1, 0, {{7,11,128},{200,19,128}}},
    {"flat-close-y-low", 0, 2, 3, 1, 0, {{7,11,128},{27,-180,128}}},
    {"flat-close-ordered", 0, 3, 5, 1, 0, {{7,11,128},{-180,19,128},{0,-180,128}}},
    {"flat-clamped-zero", 0, 2, 2, 1, 0, {{0,0,0},{0,0,0}}},
    {"flat-raw-zero", FLAT_RAW, 2, 2, 1, 0, {{4,7,0},{9,11,0}}},
    {"flat-clamp-negative-x", 0, 2, 3, 1, 0, {{-128,0,128},{-129,130,129}}},
    {"flat-clamp-int-min", 0, 2, 2, 1, 0, {{INT32_MIN,INT32_MIN,INT32_MIN},{0,0,128}}},
    {"flat-positive-repair", 0, 2, 4, 1, 1, {{127,0,1},{INT32_MIN,0,1}}},
    {"flat-negative-repair", 0, 2, 4, 1, 3, {{2147483646,0,1},{INT32_MIN,0,127}}},
    {"flat-zero-divisor", 0, 2, 3, 1, 4, {{0,0,-1},{INT32_MIN,0,INT32_MAX}}},
    {"flat-line-a", FLAT_LINE, 2, 0, 0, 0, {{0x60000,0x3400,0x20000},{0,0x1200,0x40000}}},
    {"flat-line-b", FLAT_LINE, 2, 0, 0, 0, {{0,0x1200,0x40000},{0x60000,0x3400,0x20000}}},
    {"flat-line-x-low-a", FLAT_LINE | FLAT_LINE_FRACTIONAL, 2, 0, 0, 0, {{-0x60009,0x3401,0x20000},{0,0x1200,0x40007}}},
    {"flat-line-x-low-b", FLAT_LINE | FLAT_LINE_FRACTIONAL, 2, 0, 0, 0, {{0,0x1200,0x40007},{-0x60009,0x3401,0x20000}}},
    {"flat-line-y-high-a", FLAT_LINE | FLAT_LINE_FRACTIONAL, 2, 0, 0, 0, {{0x3401,0x60009,0x20000},{0x1200,0,0x40007}}},
    {"flat-line-y-high-b", FLAT_LINE | FLAT_LINE_FRACTIONAL, 2, 0, 0, 0, {{0x1200,0,0x40007},{0x3401,0x60009,0x20000}}},
    {"flat-line-y-low-a", FLAT_LINE | FLAT_LINE_FRACTIONAL, 2, 0, 0, 0, {{0x3401,-0x60009,0x20000},{0x1200,0,0x40007}}},
    {"flat-line-y-low-b", FLAT_LINE | FLAT_LINE_FRACTIONAL, 2, 0, 0, 0, {{0x1200,0,0x40007},{0x3401,-0x60009,0x20000}}},
    {"flat-producer-stream", FLAT_STREAM, 3, 3, 1, 0, {{3,11,128},{11,-20,128},{-11,-20,128}}},
    {"flat-producer-indexed", 0, 3, 3, 1, 0, {{3,11,128},{11,-20,128},{-11,-20,128}}},
    {"flat-producer-shaded-map", FLAT_SHADED, 3, 3, 1, 0, {{3,11,128},{11,-20,128},{-11,-20,128}}},
    {"flat-producer-textured-map", FLAT_TEX, 3, 3, 1, 0, {{3,11,128},{11,-20,128},{-11,-20,128}}},
    {"flat-producer-st-map", FLAT_ST, 3, 3, 1, 0, {{3,11,128},{11,-20,128},{-11,-20,128}}},
    {"flat-producer-mesh", FLAT_MESH, 3, 3, 1, 0, {{3,11,128},{11,-20,128},{-11,-20,128}}},
    {"flat-producer-tile", FLAT_PROCEDURAL, 0, 6, 1, 0, {{0}}},
};
_Static_assert(sizeof flat_vectors / sizeof *flat_vectors == 44, "flat vector inventory");

struct flat_event {
    uint32_t type, values[8];
};
struct flat_observation {
    struct flat_event events[192];
    unsigned nevents, writes, closes, repairs, overflow, invalid;
    uint32_t pc, marker;
    uint8_t clip[0x231], globals[GLOBAL_SIZE];
};
static struct flat_observation flat_seen, flat_reference;
static const struct flat_vector *flat_vector;
static const uint32_t *flat_regs[7];
static uint32_t flat_numerator, flat_divisor;
static uint32_t flat_submitted_x, flat_submitted_y, flat_submitted_depth;
static uint32_t flat_close_start;
static unsigned flat_retail_repairs;

struct flat_trap {
    uint32_t address, event, argument;
    DWORD protection;
    uint8_t original;
};
#define FLAT_TRAP(address, event, argument) {address, event, argument, 0, 0}
static struct flat_trap flat_traps[] = {
    FLAT_TRAP(0x206e1a45, FLAT_ENTRY, 0), FLAT_TRAP(0x206e1b45, FLAT_ENTRY, 0),
    FLAT_TRAP(0x206e18c0, 0, 0), FLAT_TRAP(FLAT_DIVIDE, FLAT_DIVIDE, 0),
    FLAT_TRAP(FLAT_QUOTIENT, FLAT_QUOTIENT, 0),
    FLAT_TRAP(0x206e1f12, FLAT_RESTORED, 0x206f929a),
    FLAT_TRAP(0x206e1f51, FLAT_RESTORED, 0x206f9282),
    FLAT_TRAP(0x206e1f90, FLAT_RESTORED, 0x206f92ca),
    FLAT_TRAP(0x206e1fcf, FLAT_RESTORED, 0x206f9252),
    FLAT_TRAP(0x206e1bbe, FLAT_INTERSECTION, 0), FLAT_TRAP(0x206e1c0c, FLAT_INTERSECTION, 0),
    FLAT_TRAP(0x206e1c84, FLAT_INTERSECTION, 0), FLAT_TRAP(0x206e1cd2, FLAT_INTERSECTION, 0),
    FLAT_TRAP(0x206e1d4a, FLAT_INTERSECTION, 0), FLAT_TRAP(0x206e1d98, FLAT_INTERSECTION, 0),
    FLAT_TRAP(0x206e1e10, FLAT_INTERSECTION, 0), FLAT_TRAP(0x206e1e5e, FLAT_INTERSECTION, 0),
    FLAT_TRAP(0x206e1bd8, FLAT_REENTER, 0x206f929a), FLAT_TRAP(0x206e1c9e, FLAT_REENTER, 0x206f9282),
    FLAT_TRAP(0x206e1d64, FLAT_REENTER, 0x206f92ca), FLAT_TRAP(0x206e1e2a, FLAT_REENTER, 0x206f9252),
    FLAT_TRAP(0x206e212c, FLAT_INTERSECTION, 0), FLAT_TRAP(0x206e215e, FLAT_INTERSECTION, 0),
    FLAT_TRAP(0x206e2190, FLAT_INTERSECTION, 0), FLAT_TRAP(0x206e21c2, FLAT_INTERSECTION, 0),
    FLAT_TRAP(0x206e21db, FLAT_LINE_PLANE, 0), FLAT_TRAP(0x206e21e6, FLAT_LINE_PLANE, 0),
    FLAT_TRAP(0x206e21f5, FLAT_LINE_PLANE, 0), FLAT_TRAP(0x206e2200, FLAT_LINE_PLANE, 0),
    FLAT_TRAP(0x206e224a, FLAT_LINE_PLANE, 1), FLAT_TRAP(0x206e2285, FLAT_LINE_PLANE, 1),
    FLAT_TRAP(0x206e22c4, FLAT_LINE_PLANE, 1), FLAT_TRAP(0x206e22ff, FLAT_LINE_PLANE, 1),
    FLAT_TRAP(0x206e21e0, FLAT_LINE_OUTCODE, 0), FLAT_TRAP(0x206e21eb, FLAT_LINE_OUTCODE, 0),
    FLAT_TRAP(0x206e21fa, FLAT_LINE_OUTCODE, 0), FLAT_TRAP(0x206e2205, FLAT_LINE_OUTCODE, 0),
    FLAT_TRAP(0x206e227f, FLAT_LINE_OUTCODE, 1), FLAT_TRAP(0x206e22ba, FLAT_LINE_OUTCODE, 1),
    FLAT_TRAP(0x206e22f9, FLAT_LINE_OUTCODE, 1), FLAT_TRAP(0x206e2334, FLAT_LINE_OUTCODE, 1),
    FLAT_TRAP(0x206e1cfd, FLAT_Y_HIGH_DECISION, 0), FLAT_TRAP(0x206e1d6d, FLAT_Y_HIGH_DECISION, 0),
    FLAT_TRAP(FLAT_CLOSE_BIT_X_HIGH, FLAT_CLOSE_BIT_X_HIGH, 0),
    FLAT_TRAP(FLAT_CLOSE_BIT_X_LOW, FLAT_CLOSE_BIT_X_LOW, 0),
    FLAT_TRAP(FLAT_CLOSE_BIT_Y_HIGH, FLAT_CLOSE_BIT_Y_HIGH, 0),
    FLAT_TRAP(FLAT_SUBMIT, FLAT_SUBMIT, 0),
    FLAT_TRAP(0x206e1fd0, FLAT_CLOSE_START, 0), FLAT_TRAP(FLAT_CLOSE_IN, FLAT_CLOSE_IN, 0),
    FLAT_TRAP(FLAT_CLOSE_OUT, FLAT_CLOSE_OUT, 0), FLAT_TRAP(FLAT_CLOSED, FLAT_CLOSED, 0),
    FLAT_TRAP(FACET_RETURN, FACET_RETURN, 0),
};
#undef FLAT_TRAP
static struct flat_trap *flat_pending;
static unsigned flat_load_pending;
static const unsigned flat_flags[] = {0x2e4, 0x2e3, 0x2e5, 0x2e2};

static struct flat_event *flat_event(uint32_t type)
{
    if (flat_seen.nevents == sizeof flat_seen.events / sizeof *flat_seen.events) {
        flat_seen.overflow = 1;
        return NULL;
    }
    struct flat_event *event = &flat_seen.events[flat_seen.nevents++];
    event->type = type;
    return event;
}

static uint32_t flat_pointer(uint32_t bits)
{
    if (bits == (uint32_t)(uintptr_t)window_rec)
        return 1;
    if (bits == (uint32_t)(uintptr_t)(window_rec + 0x80))
        return 2;
    if (bits == (uint32_t)(uintptr_t)global)
        return 3;
    return bits;
}

static void flat_record(uint32_t type, const uint32_t regs[7], uint32_t first, uint32_t second)
{
    struct flat_event *event;
    uint32_t *value;

    if (type == FLAT_CLOSE_START) {
        flat_close_start = flat_seen.writes + 1;
        return;
    }
    if (type == FLAT_CLOSE_BIT_X_HIGH || type == FLAT_CLOSE_BIT_X_LOW || type == FLAT_CLOSE_BIT_Y_HIGH) {
        unsigned plane = type == FLAT_CLOSE_BIT_X_HIGH ? 0 : type == FLAT_CLOSE_BIT_X_LOW ? 1 : 2;

        if (!(flat_vector->flags & (FLAT_TAIL_X_HIGH << plane)))
            return;
        /* Force the carry after the closer has run. A crossing entering a
         * downstream stage can consume that stage's first bit itself. */
        cur->image[0x237 + plane] |= 1;
    }
    if (type == 0 || type == FACET_AGAIN || type == FACET_AGAIN + 1 ||
        type == FACET_LOOP || type == FACET_EXIT)
        return;
    event = flat_event(type);
    if (!event)
        return;
    value = event->values;
    switch (type) {
    case FLAT_ENTRY: case FLAT_INTERSECTION: case FLAT_REENTER:
        value[0] = regs[2]; value[1] = regs[1]; value[2] = regs[0]; value[3] = regs[4];
        value[4] = first;
        if (type == FLAT_ENTRY)
            for (unsigned plane = 0; plane < 4; plane++)
                value[5] |= (uint32_t)cur->image[flat_flags[plane]] << (8 * plane);
        break;
    case FLAT_DIVIDE:
        value[0] = first; value[1] = second;
        break;
    case FLAT_QUOTIENT: {
        int64_t dividend = (int64_t)(int32_t)first * INT64_C(0x80000000);
        int64_t quotient = second ? dividend / (int32_t)second : 0;
        value[0] = regs[6]; value[1] = first; value[2] = second;
        if (!second || quotient > INT32_MAX || quotient < INT32_MIN) {
            const uint32_t repaired = (first ^ second) >> 31 ? 0x80000001u : 0x7fffffffu;

            flat_seen.repairs++;
            value[3] = repaired;
            flat_seen.invalid |= flat_seen.nevents < 2 || event[-1].type != FLAT_DIVIDE ||
                                 event[-1].values[0] != repaired || event[-1].values[1] != 0x7fffffffu ||
                                 regs[6] != repaired;
        }
        break;
    }
    case FLAT_RESTORED:
        memcpy(value, regs, 5 * sizeof *value);
        value[5] = regs[6]; value[6] = first;
        break;
    case FLAT_LINE_PLANE: case FLAT_LINE_OUTCODE:
        memcpy(value, regs, 5 * sizeof *value);
        value[5] = regs[6]; value[6] = first;
        if (type == FLAT_LINE_PLANE)
            value[7] = cur->image[first ? 0x11e : 0x11c];
        break;
    case FLAT_Y_HIGH_DECISION:
        value[0] = cur->image[flat_flags[2]];
        break;
    case FLAT_CLOSE_BIT_X_HIGH: case FLAT_CLOSE_BIT_X_LOW: case FLAT_CLOSE_BIT_Y_HIGH:
        value[0] = regs[1]; value[1] = regs[2]; value[2] = flat_pointer(regs[5]);
        value[3] = flat_seen.writes + 1 - flat_close_start;
        break;
    case FLAT_SUBMIT:
        value[0] = regs[2]; value[1] = regs[1]; value[2] = regs[3];
        value[3] = flat_pointer(regs[5]); value[4] = regs[4];
        flat_submitted_x = value[0]; flat_submitted_y = value[1]; flat_submitted_depth = value[2];
        break;
    case FLAT_CLOSE_IN: case FLAT_CLOSE_OUT: case FLAT_CLOSED:
        value[0] = regs[1]; value[1] = regs[2]; value[2] = flat_pointer(regs[5]);
        value[3] = r32(global + 0x2f0); value[4] = r16(global + 0x2f4);
        value[5] = window_rec[0];
        if (type == FLAT_CLOSED)
            value[6] = regs[0] == (uint32_t)(uintptr_t)global;
        if (type == FLAT_CLOSE_OUT)
            value[6] = regs[0];
        if (type == FLAT_CLOSE_IN)
            value[7] = flat_pointer(regs[3]);
        break;
    case FACET_RETURN:
        value[0] = first;
        break;
    }
}

static void flat_observer(uint32_t type, uint32_t first, uint32_t second)
{
    uint32_t regs[7];
    for (unsigned i = 0; i < 7; i++)
        regs[i] = *flat_regs[i];
    flat_record(type, regs, first, second);
}

static LONG WINAPI flat_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *c = exception->ContextRecord;
    uint32_t at = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;
    DWORD code = exception->ExceptionRecord->ExceptionCode;
    uint32_t regs[] = {c->Eax, c->Ecx, c->Edx, c->Ebx, c->Esi, c->Edi, c->Ebp};
    if (!in_g3d || cur != &retail)
        return EXCEPTION_CONTINUE_SEARCH;
    if (at == 0x206e18c6 &&
        (code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_INT_OVERFLOW))
        flat_retail_repairs++;
    if (code == EXCEPTION_SINGLE_STEP && flat_pending) {
        *(uint8_t *)(uintptr_t)flat_pending->address = 0xcc;
        flat_pending = NULL;
        c->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    for (unsigned i = 0; i < sizeof flat_traps / sizeof *flat_traps; i++) {
        struct flat_trap *trap = &flat_traps[i];
        uint32_t first = trap->argument, second = 0;
        if (at != trap->address)
            continue;
        switch (trap->event) {
        case 0:
            flat_numerator = c->Edx;
            flat_divisor = c->Ebx;
            break;
        case FLAT_DIVIDE:
            first = c->Eax; second = c->Edx;
            break;
        case FLAT_QUOTIENT:
            first = flat_numerator; second = flat_divisor;
            break;
        case FLAT_RESTORED:
            flat_load_pending = 1;
            break;
        case FLAT_INTERSECTION:
            if (!flat_load_pending)
                goto restore;
            flat_load_pending = 0;
            break;
        case FACET_RETURN:
            first = c->Ecx;
            break;
        }
        flat_record(trap->event, regs, first, second);
restore:
        *(uint8_t *)(uintptr_t)at = trap->original;
        flat_pending = trap;
        c->Eip = at;
        c->EFlags |= 0x100;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static uint32_t surface_writer_tag;
static uint32_t surface_writer_marker;
static unsigned surface_writer_marker_at;

static uint32_t STDCALL __attribute__((used)) flat_vertex_log(const uint32_t *args, uint32_t y,
                                                             uint32_t x, uint32_t linkage)
{
    struct flat_event *event = flat_event(0x44);
    unsigned write = ++flat_seen.writes;
    uint32_t count = r32(global + 0x2f0) + 1;
    if (event) {
        memcpy(event->values, args, 4 * sizeof *args);
        event->values[0] = flat_pointer(args[0]);
        event->values[4] = x;
        event->values[5] = y;
        event->values[6] = !!flat_close_start;
    }
    flat_seen.invalid |= linkage != (uint32_t)(uintptr_t)hg2d ||
                         args[0] != (uint32_t)(uintptr_t)window_rec ||
                         args[1] != x || args[2] != y || args[3] != flat_submitted_depth ||
                         flat_submitted_x != x || flat_submitted_y != y;
    if (flat_vector->flags & FLAT_REWRITE && write == 1) {
        w32(cur->image + 0x2ca, 43);
        int reject = !strcmp(flat_vector->name, "flat-reenter-reject");

        w32(cur->image + 0x2ce, reject ? 200 : 31);
        if (!reject)
            w32(cur->image + 0x2d2, 149);
    }
    if (write == 2 && (flat_vector->flags & (FLAT_CUTOFF | FLAT_WRAP)))
        count = flat_vector->flags & FLAT_WRAP ? 0x80000000u : 0;
    w32(global + 0x2f0, count);
    if (write == surface_writer_marker_at)
        w32(global + 0x1298, surface_writer_marker);
    return surface_writer_tag | (0x7400u + (write << 8) + (x & 0xff));
}

static void STDCALL __attribute__((used)) flat_close_log(const uint32_t *args, uint32_t y,
                                                         uint32_t x, uint32_t linkage)
{
    struct flat_event *event = flat_event(0x40);
    flat_seen.closes++;
    flat_seen.invalid |= linkage != (uint32_t)(uintptr_t)hg2d ||
                         args[0] != (uint32_t)(uintptr_t)(window_rec + 0x80);
    if (event) {
        event->values[0] = flat_pointer(args[0]);
        event->values[1] = y;
        event->values[2] = x;
    }
}

void flat_vertex_entry(void), flat_close_entry(void);
__asm__(".text\n_flat_vertex_entry:\n\t"
        "pushl %eax\n\tleal 8(%esp),%eax\n\tpushl %edx\n\tpushl %ecx\n\tpushl %eax\n\t"
        "call _flat_vertex_log@16\n\tmovl %eax,%ecx\n\tmovl $0x28440044,%edx\n\t"
        "movl $0x31440044,%eax\n\tret $16\n"
        "_flat_close_entry:\n\t"
        "pushl %eax\n\tleal 8(%esp),%eax\n\tpushl %edx\n\tpushl %ecx\n\tpushl %eax\n\t"
        "call _flat_close_log@16\n\tmovl $0x27400040,%ecx\n\tmovl $0x28400040,%edx\n\t"
        "movl $0x31400040,%eax\n\tret $4\n");

static unsigned flat_build_program(uint8_t *program, const struct flat_vector *v)
{
    unsigned at = 0, stride = 2;
    if (v->flags & FLAT_LINE) {
        w16(program, 0x0f); w16(program + 4, 0x10); w16(program + 6, 1);
        return 8;
    }
    if (v->flags & FLAT_MESH) {
        w16(program, 0x90);
        w16(program + 2, 3);
        program[15] = 0x80;
        program[16] = 1;
        program[17] = 2;
        return 18;
    }
    if (v->flags & FLAT_PROCEDURAL) {
        struct textured_vector tile = {"tile-oversized-flat", TEX_TILE | TEX_TILE_OFF, 0x1122, {{0}}};
        return build_textured_program(program, &tile);
    }
    if (!(v->flags & (FLAT_LINE | FLAT_STREAM | FLAT_SHADED | FLAT_TEX | FLAT_ST | FLAT_REWRITE | FLAT_RAW))) {
        w16(program, 0x05);
        at = 2;
        for (unsigned i = 0; i < v->count; i++, at += 4) {
            w16(program + at, i ? 0x10 : 0x0f);
            w16(program + at + 2, i);
        }
        w16(program + at, 0x08);
        return at + 2;
    }
    if (v->flags & FLAT_STREAM) {
        w16(program, 0x05);
        at = 2;
        for (unsigned i = 0; i < v->count; i++) {
            w16(program + at, i ? 0x07 : 0x06);
            at += 2;
            for (unsigned j = 0; j < 3; j++, at += 2)
                w16(program + at, (uint16_t)v->points[i][j]);
        }
        w16(program + at, 0x08);
        return at + 2;
    }
    unsigned op = v->flags & FLAT_SHADED ? 0x2a : v->flags & FLAT_TEX ? 0x20 :
                  v->flags & FLAT_ST ? 0x7a : 0x27;
    w16(program, op);
    w16(program + 2, v->count);
    if (op == 0x20 || op == 0x7a)
        stride = 6;
    at = 14;
    for (unsigned i = 0; i < v->count; i++, at += stride)
        w16(program + at, i);
    return at;
}

static const char *flat_field(uint32_t type, unsigned index)
{
    static const char *const xyz[] = {"X", "Y", "depth", "ESI"};
    if ((type == FLAT_SUBMIT || type == FLAT_REENTER || type == FLAT_INTERSECTION) && index < 4)
        return xyz[index];
    if (type == FLAT_Y_HIGH_DECISION && index == 0)
        return "Y-high_flag";
    if (type == FLAT_QUOTIENT && index == 0)
        return "EBP";
    if ((type == FLAT_CLOSE_IN || type == FLAT_CLOSE_OUT || type == FLAT_CLOSED) && index < 4) {
        static const char *const close[] = {"ECX", "EDX", "EDI", "count"};
        return close[index];
    }
    if (type == FACET_RETURN && index == 0)
        return "terminal_ECX";
    return "value";
}

static int flat_line_registers_match(const struct flat_vector *v)
{
    /* The outside endpoint has the smaller depth. Its axis and sign
     * select the expected single plane and clipped end. */
    unsigned end = v->points[1][2] == 0x20000;
    uint32_t x = v->points[end][0], y = v->points[end][1];
    int x_plane = x != 0x3401;
    int low = (int32_t)(x_plane ? x : y) < 0;
    uint32_t depth = 0x30003, axis = 0x2300;
    uint32_t constrained = low ? 0u - depth : depth;
    uint32_t code = (low ? 2 : 1) << (x_plane ? 2 : 0);
    const struct flat_event plane = {
        FLAT_LINE_PLANE, {0xbffcdff2, 0x7bc02402, constrained, 0xfff7fff0,
                          axis, 0x40000fff, end, code},
    };
    const struct flat_event outcode = {
        FLAT_LINE_OUTCODE, {end ? depth & ~0xffu : 0xbffcdf00,
                            x_plane ? axis : constrained, depth,
                            x_plane ? constrained : axis, 0u - depth,
                            0x40000fff, end, 0},
    };
    return flat_seen.nevents == 4 &&
           memcmp(&flat_seen.events[2], &plane, sizeof plane) == 0 &&
           memcmp(&flat_seen.events[3], &outcode, sizeof outcode) == 0;
}

static int flat_close_tail_matches(unsigned flags)
{
    static const struct {
        uint32_t checkpoint, ecx, edx, edi, count, writes;
        struct flat_event downstream;
    } tails[] = {
        {FLAT_CLOSE_BIT_X_HIGH, 0xc0, 0x80, 3, UINT32_MAX, 0,
         {FLAT_INTERSECTION, {0x80, 0xc0, 0x80, 0xffffff80}}},
        {FLAT_CLOSE_BIT_X_LOW, 0x7780, 0x28440044, 1, 2, 1,
         {0x44, {1, 0xffffff80, 0x10, 0x80, 0xffffff80, 0x10, 1}}},
        {FLAT_CLOSE_BIT_Y_HIGH, 0x770e, 0x28440044, 1, 2, 1,
         {0x44, {1, 0xe, 0x80, 0x80, 0xe, 0x80, 1}}},
    };
    unsigned plane = flags & FLAT_TAIL_X_HIGH ? 0 : flags & FLAT_TAIL_X_LOW ? 1 : 2;
    const struct flat_event gate = {
        tails[plane].checkpoint, {tails[plane].ecx, tails[plane].edx, tails[plane].edi, tails[plane].writes},
    };
    const struct flat_event closed = {
        FLAT_CLOSED, {tails[plane].ecx, tails[plane].edx, tails[plane].edi, tails[plane].count, 0, 0x8b, 1},
    };
    const struct flat_event *end = flat_seen.events + flat_seen.nevents;
    return flat_seen.nevents >= 3 && !flat_seen.clip[0x237 + plane - 0xc0] &&
           memcmp(end - 3, &tails[plane].downstream, sizeof gate) == 0 &&
           memcmp(end - 2, &gate, sizeof gate) == 0 &&
           memcmp(end - 1, &closed, sizeof closed) == 0;
}

static int flat_reload_matches(void)
{
    unsigned reloads = 0, returns = 0;
    for (unsigned i = 0; i < flat_seen.nevents; i++) {
        const struct flat_event *event = &flat_seen.events[i];

        if (event->type == FLAT_REENTER && event->values[4] == 0x206f92ca &&
            event->values[0] == 43 && event->values[1] == 31 && event->values[2] == 149)
            reloads++;
        if (event->type == FACET_RETURN && event->values[0] == 0x762b)
            returns++;
    }
    return reloads == 1 && returns == 1;
}

static void flat_report(const char *name)
{
    for (unsigned i = 0; i < flat_reference.nevents; i++) {
        const struct flat_event *expected = flat_reference.events + i;
        unsigned occurrence = 0;
        for (unsigned k = 0; k < i; k++)
            occurrence += flat_reference.events[k].type == expected->type;

        uint32_t actual_type = i < flat_seen.nevents ? flat_seen.events[i].type : 0;
        if (expected->type != actual_type)
            printf("G3D flat %s ours sequence event %u: %08x != %08x\n",
                   name, i, expected->type, actual_type);

        unsigned actual_index = 0, seen = 0;
        for (; actual_index < flat_seen.nevents; actual_index++)
            if (flat_seen.events[actual_index].type == expected->type && seen++ == occurrence)
                break;
        if (actual_index == flat_seen.nevents)
            continue;
        const struct flat_event *actual = flat_seen.events + actual_index;
        if (expected->type == FLAT_ENTRY)
            for (unsigned plane = 0; plane < 4; plane++) {
                unsigned before = (expected->values[5] >> (8 * plane)) & 0xffu;
                unsigned after = (actual->values[5] >> (8 * plane)) & 0xffu;
                if (before != after)
                    printf("G3D flat %s ours flags plane %u event %u: %02x != %02x\n",
                           name, plane, occurrence, before, after);
            }
        for (unsigned k = 0; k < 8; k++)
            if (expected->values[k] != actual->values[k])
                printf("G3D flat %s ours %08x %s event %u: %08x != %08x\n",
                       name, expected->type, flat_field(expected->type, k), occurrence,
                       expected->values[k], actual->values[k]);
    }
    if (flat_reference.writes != flat_seen.writes) {
        unsigned event = flat_reference.writes < flat_seen.writes ? flat_reference.writes : flat_seen.writes;
        printf("G3D flat %s ours 00000044 order event %u: %08x != %08x\n",
               name, event, flat_reference.writes, flat_seen.writes);
    }
    /* A missing submission is identified by its position and payload.
     * Require the prefix to match so losing an earlier writer gets no credit. */
    unsigned submission = 0, matched = 0;
    for (unsigned i = 0; i < flat_reference.nevents; i++) {
        const struct flat_event *expected = flat_reference.events + i;
        if (expected->type != 0x44)
            continue;
        if (submission == flat_seen.writes && matched == submission) {
            printf("G3D flat %s ours missing submission %u: phase %u XYZ %08x/%08x/%08x\n",
                   name, submission, expected->values[6],
                   expected->values[1], expected->values[2], expected->values[3]);
            break;
        }
        unsigned seen = 0;
        for (unsigned k = 0; k < flat_seen.nevents; k++) {
            const struct flat_event *actual = flat_seen.events + k;
            if (actual->type == 0x44 && seen++ == submission) {
                matched += memcmp(expected->values + 1, actual->values + 1,
                                  3 * sizeof *expected->values) == 0 &&
                           expected->values[6] == actual->values[6];
                break;
            }
        }
        submission++;
    }
}

static void bind_flat_registers(void)
{
    static const char *const reg_names[] = {"_g3d_eax", "_g3d_ecx", "_g3d_edx", "_g3d_ebx",
                                            "_g3d_esi", "_g3d_edi", "_g3d_ebp"};
    for (unsigned i = 0; i < sizeof reg_names / sizeof *reg_names; i++) {
        flat_regs[i] = ours_coff_symbol(reg_names[i]);
        if (!flat_regs[i])
            exit(2);
    }
}

static unsigned check_flat_clipper(unsigned *faults)
{
    flat_observer_fn *observer = ours_coff_symbol("_g3dflb");
    uint8_t *guard;
    void *handler;
    unsigned differs = 0, producers = 0, early_closes = 0, repairs_seen = 0;
    if (!observer)
        return 0; /* Ordinary DLL builds omit the extra checkpoints. */
    guard = VirtualAlloc(NULL, 0x5000, MEM_RESERVE, PAGE_NOACCESS);
    if (!guard || !VirtualAlloc(guard + 0x1000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x3000, 0x1000, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    uint8_t *points = guard + 0x2000 - 128, *program = guard + 0x4000 - 128;
    bind_flat_registers();
    handler = AddVectoredExceptionHandler(1, flat_breakpoint);
    if (!handler)
        exit(2);
    for (unsigned i = 0; i < sizeof flat_traps / sizeof *flat_traps; i++) {
        struct flat_trap *trap = &flat_traps[i];
        uint8_t *at = (void *)(uintptr_t)trap->address;
        if (!VirtualProtect(at, 1, PAGE_EXECUTE_READWRITE, &trap->protection))
            exit(2);
        trap->original = *at;
        *at = 0xcc;
    }
    FlushInstructionCache(GetCurrentProcess(), NULL, 0);
    *observer = flat_observer;
    SET_SLOT(hg2d, 0x40, flat_close_entry);
    SET_SLOT(hg2d, 0x44, flat_vertex_entry);
    for (unsigned i = 0; i < sizeof flat_vectors / sizeof *flat_vectors; i++) {
        const struct flat_vector *v = flat_vector = flat_vectors + i;
        unsigned flags = v->flags;
        uint8_t code[128] = {0}, table[128], tile_points[0x4000 + 16];
        unsigned end = flat_build_program(code, v);
        memset(table, FLAT_CANARY, sizeof table);
        for (unsigned j = 0; j < v->count; j++) {
            memcpy(table + 16 * j, v->points[j], 12);
            w32(table + 16 * j + 12, 0);
        }
        w16(code + end, 0x8f);
        w32(code + end + 2, FLAT_MARKER);
        code[127] = FLAT_CANARY;
        unsigned vector_differ = 0;
        for (unsigned j = 0; j < 2; j++) {
            struct side *side = j ? &ours : &retail;
            unsigned long repairs = cover_divfix;
            memset(&flat_seen, 0, sizeof flat_seen);
            flat_close_start = flat_load_pending = 0;
            flat_retail_repairs = 0;
            memcpy(points, table, sizeof table);
            memcpy(program, code, sizeof code);
            memset(global, 0, sizeof global);
            memcpy(side->image, side->pristine, IMAGE_SIZE);
            side->length = 0;
            w32(side->image + 0x12a, (uint32_t)(uintptr_t)points);
            w32(side->image + 0x161, (uint32_t)(uintptr_t)window_rec);
            if (flags & FLAT_PROCEDURAL) {
                struct textured_vector tile = {"tile-oversized-flat", TEX_TILE | TEX_TILE_OFF, 0x1122, {{0}}};
                memset(tile_points, FLAT_CANARY, sizeof tile_points);
                seed_textured_fixture(side, &tile, points, tile_points);
            }
            memset(window_rec, FLAT_CANARY, sizeof window_rec);
            window_rec[0] = 0x8b;
            w16(side->image + 0x159, 0);
            w16(side->image + 0xf6, flags & FLAT_RAW ? 2 : 0);
            w32(global + 0x1194, (uint32_t)(uintptr_t)window_rec);
            w16(global + 0xcb6, 0x8000);
            w16(global + 0x2f4, 0x17);
            w16(global + 0xdca, !!(flags & (FLAT_SHADED | FLAT_TEX | FLAT_ST)));
            w32(global + 0x2ec, 0x6900);
            w32(global + 0x1198, (uint32_t)(uintptr_t)(global + 0x100));
            w32(global + 0x100, 16);
            w32(global + 0x108, 16);
            w32(global + 0x320, 0x10000);
            w16(global + 0xce8, 0x4000);
            w16(global + 0xcf0, 0x4000);
            w16(global + 0xcf8, 0x4000);
            w16(global + 0xb32, 1);
            call_directed(side, 0x1c, 1, (uint32_t)(uintptr_t)program);
            if (faulted || flat_seen.overflow || flat_pending || esp_after != saved_esp ||
                memcmp(points, table, sizeof table) || memcmp(program, code, sizeof code) ||
                window_rec[0x7f] != FLAT_CANARY || window_rec[0x81] != FLAT_CANARY ||
                ((flags & FLAT_PROCEDURAL) &&
                 (tile_points[7] != FLAT_CANARY || tile_points[sizeof tile_points - 1] != FLAT_CANARY))) {
                printf("G3D flat fault or guard: %s %s (fault %u overflow %u pending %u, "
                       "ESP delta %ld, point table %d, program %d, surface %02x/%02x, %u events)\n",
                       v->name, side->name, faulted, flat_seen.overflow, flat_pending != NULL,
                       (long)(int32_t)(esp_after - saved_esp), memcmp(points, table, sizeof table),
                       memcmp(program, code, sizeof code), window_rec[0x7f], window_rec[0x81],
                       flat_seen.nevents);
                (*faults)++;
                continue;
            }
            memcpy(flat_seen.clip, side->image + 0xc0, sizeof flat_seen.clip);
            /* Ignore pointers in the captured image when comparing relocation. */
            w32(flat_seen.clip + 0x126 - 0xc0, 0);
            w32(flat_seen.clip + 0x12a - 0xc0, 0);
            memcpy(flat_seen.globals, global, sizeof global);
            flat_seen.pc = r32(side->image + 0x126) - (uint32_t)(uintptr_t)program;
            flat_seen.marker = r32(global + 0x1298);
            unsigned bad = flat_seen.invalid || flat_seen.marker != FLAT_MARKER || flat_seen.pc != end + 8 ||
                           flat_seen.writes != v->writes || flat_seen.closes != v->closes ||
                           flat_seen.repairs != v->repairs ||
                           cover_divfix - repairs != flat_retail_repairs ||
                           flat_retail_repairs != (j ? 0u : v->repairs);
            if (!j) {
                unsigned entries = 0;
                for (unsigned k = 0; k < flat_seen.nevents; k++)
                    entries += flat_seen.events[k].type == FLAT_ENTRY;
                if (!strncmp(v->name, "flat-producer-", 14)) {
                    unsigned reached = entries != 0 && flat_seen.writes && flat_close_start;
                    producers += reached;
                    bad |= !reached;
                }
                early_closes += flat_close_start && !flat_seen.closes;
                repairs_seen += flat_seen.repairs;
            }
            if (!j)
                flat_reference = flat_seen;
            else {
                unsigned different = memcmp(&flat_reference, &flat_seen, sizeof flat_seen) != 0;
                if (different)
                    flat_report(v->name);
                bad |= different;
            }
            if (flags & FLAT_LINE_FRACTIONAL)
                bad |= !flat_line_registers_match(v);
            if (flags & (FLAT_TAIL_X_HIGH | FLAT_TAIL_X_LOW | FLAT_TAIL_Y_HIGH))
                bad |= !flat_close_tail_matches(flags);
            if (!strcmp(v->name, "flat-reenter-reload"))
                bad |= !flat_reload_matches();
            vector_differ |= !!bad;
            printf("G3D flat %s %s: writes %u closes %u repairs %u events %u pc %u marker %08x %s\n",
                   v->name, side->name, flat_seen.writes, flat_seen.closes, flat_seen.repairs,
                   flat_seen.nevents, flat_seen.pc, flat_seen.marker, bad ? "DIFF" : "PASS");
        }
        differs += vector_differ;
    }
    SET_SLOT(hg2d, 0x40, w_polygon);
    SET_SLOT(hg2d, 0x44, w_vertex);
    *observer = NULL;
    for (unsigned i = sizeof flat_traps / sizeof *flat_traps; i-- > 0;) {
        struct flat_trap *trap = &flat_traps[i];
        uint8_t *at = (void *)(uintptr_t)trap->address;
        DWORD old;
        *at = trap->original;
        VirtualProtect(at, 1, trap->protection, &old);
    }
    FlushInstructionCache(GetCurrentProcess(), NULL, 0);
    RemoveVectoredExceptionHandler(handler);
    VirtualFree(guard, 0, MEM_RELEASE);
    printf("G3D flat directed: %u vectors, %u differ, %u faults\n",
           (unsigned)(sizeof flat_vectors / sizeof *flat_vectors), differs, *faults);
    printf("G3D flat witnesses: %u producers, %u early closes, %u repairs\n",
           producers, early_closes, repairs_seen);
    return differs;
}

/* Part 1 runs these rows. The pending inventory reserves the Part 2 names
 * without counting them as executed cases. */
enum surface_fixture {
    SURFACE_STREAM, SURFACE_SHORT, SURFACE_COUNT, SURFACE_SIGNED, SURFACE_ALIAS,
    SURFACE_LINE_MAP, SURFACE_LINE_INDEX, SURFACE_SHADED, SURFACE_FACET,
    SURFACE_TEXTURE, SURFACE_MESH, SURFACE_STRIP, SURFACE_GRID, SURFACE_TILE,
    SURFACE_OVERFLOW, SURFACE_FACE_SCALE, SURFACE_PLANE_SCALE, SURFACE_FACE_MAP,
    SURFACE_ALT_MAP, SURFACE_MAP_CARRY, SURFACE_SHADE_WRAP, SURFACE_SHADE_AMBIENT,
    SURFACE_SEPARATION, SURFACE_ORDINARY_LOOP, SURFACE_AWAY, SURFACE_MAP_CLOSE,
    SURFACE_PLANE_GATE, SURFACE_WRAPPER_SEPARATION, SURFACE_WRAPPER_SHADE,
    SURFACE_MESH_FACING, SURFACE_MESH_BYTES
};

struct surface_case {
    const char *name;
    enum surface_fixture fixture;
    unsigned opcode, variants;
};

static unsigned surface_loop_count(const struct surface_case *test)
{
    if (!strcmp(test->name, "face-count-two") || !strcmp(test->name, "facet-count-two"))
        return 2;
    return strstr(test->name, "-one-edge") != NULL;
}

static const struct surface_case surface_cases[] = {
    {"stream-start-next", SURFACE_STREAM, 0, 2},
    {"stream-forced-two-word", SURFACE_SHORT, 0, 1},
    {"surface-modifier-count", SURFACE_COUNT, 0, 3},
    {"indexed-negative-first-next", SURFACE_SIGNED, 0, 3},
    {"indexed-overlap", SURFACE_ALIAS, 0, 1},
    {"line-map-return", SURFACE_LINE_MAP, 0, 2},
    {"line-index-exchange", SURFACE_LINE_INDEX, 0, 2},
    {"wrapper-0a", SURFACE_SHADED, 0x0a, 1},
    {"wrapper-0b", SURFACE_SHADED, 0x0b, 1},
    {"wrapper-2a", SURFACE_FACET, 0x2a, 4},
    {"wrapper-20", SURFACE_TEXTURE, 0x20, 5},
    {"wrapper-60", SURFACE_TEXTURE, 0x60, 5},
    {"wrapper-7a", SURFACE_TEXTURE, 0x7a, 5},
    {"wrapper-7b", SURFACE_TEXTURE, 0x7b, 5},
    {"wrapper-mesh_triangle", SURFACE_MESH, 0x90, 2},
    {"wrapper-mesh_vertex", SURFACE_MESH, 0x90, 1},
    {"wrapper-strip_segment", SURFACE_STRIP, 0x6a, 2},
    {"wrapper-op_grid", SURFACE_GRID, 0x15, 2},
    {"wrapper-tile_grid", SURFACE_TILE, 0x3d, 2},
    {"wrapper-tile_flat", SURFACE_TILE, 0x3d, 1},
    {"face-scale-sign", SURFACE_FACE_SCALE, 0x1d, 6}, {"plane-scale-sign", SURFACE_PLANE_SCALE, 0x25, 5},
    {"face-map-low-borrow", SURFACE_FACE_MAP, 0x1d, 3}, {"plane-map-alt-vector", SURFACE_ALT_MAP, 0x25, 4},
    {"map-dot-carry", SURFACE_MAP_CARRY, 0x25, 2}, {"facing-overflow", SURFACE_OVERFLOW, 0x25, 2},
    {"shade-word-wrap", SURFACE_SHADE_WRAP, 0x84, 3}, {"shade-ambient-twice", SURFACE_SHADE_AMBIENT, 0x84, 2},
    {"separation-skip-pc", SURFACE_SEPARATION, 0x25, 2},
    {"face-count-zero-edge", SURFACE_ORDINARY_LOOP, 0x1d, 1}, {"face-count-one-edge", SURFACE_ORDINARY_LOOP, 0x1d, 1},
    {"face-count-two", SURFACE_ORDINARY_LOOP, 0x1d, 1}, {"facet-count-zero-edge", SURFACE_ORDINARY_LOOP, 0x3e, 1},
    {"facet-count-one-edge", SURFACE_ORDINARY_LOOP, 0x3e, 1}, {"facet-count-two", SURFACE_ORDINARY_LOOP, 0x3e, 1},
    {"face-away-wide-pc", SURFACE_AWAY, 0x1d, 2}, {"facet-away-wide-pc", SURFACE_AWAY, 0x3e, 2},
    {"face-map-close", SURFACE_MAP_CLOSE, 0x1d, 2}, {"facet-map-no-close", SURFACE_MAP_CLOSE, 0x3e, 4},
    {"plane-facet-shade-gate", SURFACE_PLANE_GATE, 0x27, 5}, {"plane-facet-wrap-pc", SURFACE_AWAY, 0x27, 1},
    {"wrapper-25", SURFACE_WRAPPER_SEPARATION, 0x25, 3},
    {"wrapper-29", SURFACE_WRAPPER_SHADE, 0x29, 2},
    {"wrapper-2d", SURFACE_WRAPPER_SHADE, 0x2d, 1},
    {"wrapper-30", SURFACE_WRAPPER_SHADE, 0x30, 2},
    {"wrapper-68", SURFACE_WRAPPER_SHADE, 0x68, 2},
    {"wrapper-69", SURFACE_WRAPPER_SHADE, 0x69, 2},
    {"wrapper-6b", SURFACE_WRAPPER_SHADE, 0x6b, 2},
    {"wrapper-6e", SURFACE_WRAPPER_SHADE, 0x6e, 2},
    {"wrapper-84", SURFACE_WRAPPER_SHADE, 0x84, 2},
    {"wrapper-mesh_facing", SURFACE_MESH_FACING, 0x90, 6},
};
_Static_assert(sizeof surface_cases / sizeof *surface_cases == 51, "surface case inventory");

/* The `mesh:` lane runs 0x90's facing fixture again with GLOBAL +0x0dca holding only a high byte
 * (0x0100): the map word is tested whole.  Its variants are wrapper-mesh_facing's six. */
static const struct surface_case mesh_cases[] = {
    {"mesh-map-word", SURFACE_MESH_FACING, 0x90, 6},
    {"mesh-fans", SURFACE_MESH_BYTES, 0x90, 7},
    {"mesh-polygons", SURFACE_MESH_BYTES, 0x90, 7},
    {"mesh-successor", SURFACE_MESH_BYTES, 0x90, 7},
    {"mesh-compile", SURFACE_MESH_BYTES, 0x38, 9},
    {"mesh-fan-unmarked", SURFACE_MESH_BYTES, 0x90, 1},
    /* The same programs again 0x40 bytes lower: second placement. */
    {"mesh-fans@b", SURFACE_MESH_BYTES, 0x90, 7},
    {"mesh-polygons@b", SURFACE_MESH_BYTES, 0x90, 7},
    {"mesh-successor@b", SURFACE_MESH_BYTES, 0x90, 7},
    {"mesh-compile@b", SURFACE_MESH_BYTES, 0x38, 9},
};
_Static_assert(sizeof mesh_cases / sizeof *mesh_cases == 10, "mesh case inventory");
static unsigned mesh_lane;      /* 1 while check_mesh drives check_surfaces over mesh_cases */

enum {
    SURFACE_OP_IN = 0x206e25ee, SURFACE_OP_OUT = 0x206e25f0,
    SURFACE_SHADED_IN = 0x206e105e, SURFACE_SHADED_OUT = 0x206e1068,
    SURFACE_LONG_PC = 0x206e123f, SURFACE_SHORT_PC = 0x206e125b,
    SURFACE_START_PC = 0x206e37f0, SURFACE_NEXT_PC = 0x206e388c,
    SURFACE_START_CLIP = 0x206e3822, SURFACE_NEXT_CLIP = 0x206e38a0,
    SURFACE_INDEX_FIRST_PC = 0x206e3a52, SURFACE_INDEX_NEXT_PC = 0x206e3aad,
    SURFACE_INDEX_FIRST = 0x206e3a6e, SURFACE_INDEX_NEXT = 0x206e3aef,
    SURFACE_INDEX_FIRST_CLIP = 0x206e3aa1, SURFACE_INDEX_NEXT_CLIP = 0x206e3b13,
    SURFACE_INDEX_RETURN = 0x206e3b18, SURFACE_EXCHANGE = 0x206e3ae9,
    SURFACE_MODIFIER_STORE = 0x206e37c8, SURFACE_COUNT_STORE = 0x206e3960,
    SURFACE_CLOSE_IN = 0x206e391f, SURFACE_CLOSE_PC = 0x206e3945,
    SURFACE_PLANE_RETURN = 0x206e7ca3, SURFACE_PLANE_SCALED = 0x206e7ce4,
    SURFACE_MAP_SUN = 0x206e744e, SURFACE_MAP_ALT = 0x206e747e,
    SURFACE_PLANE_MAP = 0x206e7c62, SURFACE_FACE_MAP_RET = 0x206e7d0a,
    SURFACE_FACE_RETURN = 0x206e7d63, SURFACE_FACE_SCALED = 0x206e7dcd,
    SURFACE_SHADE_RETURN = 0x206e6caa, SURFACE_SHADE_COLOUR = 0x206e6cda,
    SURFACE_FACE_HEADER = 0x206e40e8, SURFACE_FACET_HEADER = 0x206e42da,
    SURFACE_FACE_NEXT_RET = 0x206e40f2, SURFACE_FACET_NEXT_RET = 0x206e42e4,
    SURFACE_FACE_LOOP = 0x206e40f4, SURFACE_FACET_LOOP = 0x206e42e6,
    SURFACE_FACE_EXIT = 0x206e40f6, SURFACE_FACET_EXIT = 0x206e42e8,
    SURFACE_FACE_SKIP = 0x206e4122, SURFACE_FACET_SKIP = 0x206e4344,
    SURFACE_TEXTURE_FACET_FIRST = 0x206f08bf, SURFACE_TEXTURE_FACE_FIRST = 0x206f0c3b,
    SURFACE_ST_FACET_FIRST = 0x206ec387, SURFACE_ST_FACE_FIRST = 0x206ec5b1,
    SURFACE_PLANE_CX = 0x206f1986,
    SURFACE_PLANE_SKIP = 0x206f1a3e, SURFACE_PLANE_MODE = 0x206f19e3,
    SURFACE_FACE_CLOSE = 0x206e4117, SURFACE_FACET_CLOSE = 0x206e4315,
    SURFACE_PLANE_CLOSE = 0x206f1a18,
    SURFACE_POINT_SHADE = 0x206e6e6c,
    SURFACE_MESH_FACING_IN = 0x206e4492, SURFACE_MESH_FACING_OUT = 0x206e44ef,
    SURFACE_AFTER = 0x80000000u,
};

#define SURFACE_TRAP(at) {at, 0, 0, 0, 0}
#define SURFACE_STORE(at, after) {at, 0, after, 0, 0}
static struct flat_trap surface_traps[] = {
    SURFACE_TRAP(SURFACE_MAP_SUN), SURFACE_TRAP(SURFACE_MAP_ALT),
    SURFACE_TRAP(SURFACE_PLANE_MAP), SURFACE_TRAP(SURFACE_FACE_MAP_RET),
    SURFACE_TRAP(SURFACE_FACE_RETURN), SURFACE_TRAP(SURFACE_FACE_SCALED),
    SURFACE_TRAP(SURFACE_SHADE_RETURN), SURFACE_TRAP(SURFACE_SHADE_COLOUR),
    SURFACE_TRAP(SURFACE_PLANE_RETURN), SURFACE_TRAP(SURFACE_PLANE_SCALED),
    SURFACE_TRAP(SURFACE_OP_IN), SURFACE_TRAP(SURFACE_OP_OUT),
    SURFACE_TRAP(SURFACE_SHADED_IN), SURFACE_TRAP(SURFACE_SHADED_OUT),
    SURFACE_STORE(SURFACE_LONG_PC, 1), SURFACE_STORE(SURFACE_SHORT_PC, 1),
    SURFACE_STORE(SURFACE_START_PC, 1), SURFACE_STORE(SURFACE_NEXT_PC, 1),
    SURFACE_TRAP(SURFACE_START_CLIP), SURFACE_TRAP(SURFACE_NEXT_CLIP),
    SURFACE_STORE(SURFACE_INDEX_FIRST_PC, 1), SURFACE_STORE(SURFACE_INDEX_NEXT_PC, 1),
    SURFACE_TRAP(SURFACE_INDEX_FIRST), SURFACE_TRAP(SURFACE_INDEX_NEXT),
    SURFACE_TRAP(0x206e3a84), SURFACE_TRAP(0x206e3a8f), SURFACE_TRAP(0x206e3a9a),
    SURFACE_TRAP(0x206e3b00), SURFACE_TRAP(0x206e3b06), SURFACE_TRAP(0x206e3b0c),
    SURFACE_TRAP(SURFACE_INDEX_FIRST_CLIP), SURFACE_TRAP(SURFACE_INDEX_NEXT_CLIP),
    SURFACE_TRAP(SURFACE_INDEX_RETURN), SURFACE_TRAP(SURFACE_EXCHANGE),
    SURFACE_STORE(SURFACE_MODIFIER_STORE, 1), SURFACE_STORE(SURFACE_COUNT_STORE, 1),
    SURFACE_TRAP(SURFACE_CLOSE_IN), SURFACE_STORE(SURFACE_CLOSE_PC, 1),
    SURFACE_TRAP(SURFACE_FACE_HEADER), SURFACE_TRAP(SURFACE_FACET_HEADER),
    SURFACE_TRAP(SURFACE_FACE_NEXT_RET), SURFACE_TRAP(SURFACE_FACET_NEXT_RET),
    SURFACE_STORE(SURFACE_FACE_LOOP, 1), SURFACE_STORE(SURFACE_FACET_LOOP, 1),
    SURFACE_STORE(SURFACE_FACE_SKIP, 1), SURFACE_STORE(SURFACE_FACET_SKIP, 1),
    SURFACE_STORE(SURFACE_PLANE_SKIP, 1), SURFACE_STORE(SURFACE_PLANE_MODE, 1),
    SURFACE_TRAP(SURFACE_FACE_CLOSE), SURFACE_TRAP(SURFACE_FACET_CLOSE),
    SURFACE_TRAP(SURFACE_PLANE_CLOSE),
    SURFACE_TRAP(SURFACE_POINT_SHADE), SURFACE_TRAP(SURFACE_PLANE_CX),
    SURFACE_TRAP(SURFACE_TEXTURE_FACET_FIRST), SURFACE_TRAP(SURFACE_TEXTURE_FACE_FIRST),
    SURFACE_TRAP(SURFACE_ST_FACET_FIRST), SURFACE_TRAP(SURFACE_ST_FACE_FIRST),
    SURFACE_TRAP(SURFACE_MESH_FACING_IN), SURFACE_TRAP(SURFACE_MESH_FACING_OUT),
};
#undef SURFACE_TRAP
#undef SURFACE_STORE

struct surface_trace {
    struct flat_event events[256];
    unsigned count, overflow;
};
static struct surface_trace surface_seen, surface_reference;
static struct flat_trap *surface_pending;
static const uint8_t *surface_program;
static unsigned surface_program_size;
static unsigned surface_opcode, surface_opcode_offset;
static unsigned surface_track_opcode, surface_track_part2;
static unsigned surface_track_alias, surface_track_texture, surface_track_tagged_close, surface_track_plane_cx;
static unsigned surface_track_loop, surface_bounded_loop, surface_stopped, surface_track_exits;
static unsigned surface_bound_face, surface_bound_separation;
static unsigned surface_stop_at, surface_facet_vertex_end, surface_bound_odd;
static uint32_t surface_header_sp;
static uint32_t surface_mesh_ebx, surface_mesh_esi, surface_mesh_edi;

static void surface_shaded_count(uint32_t restored, uint32_t decremented,
                                 uint32_t again, uint32_t cursor)
{
    (void)restored;
    (void)decremented;
    /* Stop a perturbed loop before it reads the successor as a vertex index. */
    if (surface_facet_vertex_end && again &&
        cursor - (uint32_t)(uintptr_t)surface_program >= surface_facet_vertex_end) {
        surface_stop_at = SHADED_COUNT_BRANCH;
        fault_land();
    }
}

static int surface_loop_event(uint32_t at, const uint32_t regs[7],
                              uint32_t sp, uint32_t destination)
{
    if (!surface_track_loop)
        return 0;
    if (at == SURFACE_FACE_HEADER || at == SURFACE_FACET_HEADER) {
        surface_header_sp = sp;
        return 0;
    }
    if (surface_seen.count == sizeof surface_seen.events / sizeof *surface_seen.events) {
        surface_seen.overflow = 1;
        return 1;
    }
    struct flat_event *event = &surface_seen.events[surface_seen.count++];
    event->type = at;
    event->values[0] = regs[1];
    if (at != SURFACE_FACE_NEXT_RET && at != SURFACE_FACET_NEXT_RET)
        event->values[1] = regs[4] - (uint32_t)(uintptr_t)surface_program;
    if (at & SURFACE_AFTER) {
        event->values[2] = destination;
        event->values[3] = sp - surface_header_sp;
        surface_stopped = surface_bounded_loop || destination != (at & ~SURFACE_AFTER) + 2 ||
                          sp != surface_header_sp;
    }
    return surface_stopped;
}
static const struct flat_vector surface_flat = {"surface", 0, 0, 0, 0, 0, {{0}}};

static void surface_record(uint32_t at, const uint32_t regs[7], unsigned sign)
{
    uint32_t pc = r32(cur->image + 0x126) - (uint32_t)(uintptr_t)surface_program;
    uint32_t address = at & ~SURFACE_AFTER;
    if (address == SURFACE_OP_IN) {
        surface_track_opcode = pc < surface_program_size;
        if (surface_track_opcode) {
            surface_opcode_offset = pc;
            surface_opcode = r16(surface_program + pc);
        }
    }
    if (!surface_track_opcode || (address == SURFACE_PLANE_CX && !surface_track_plane_cx))
        return;
    /* 0x105e also serves flat next. These rows are specifically the shaded adapter. */
    if ((address == SURFACE_SHADED_IN || address == SURFACE_SHADED_OUT) &&
        surface_opcode != 0x0a && surface_opcode != 0x0b)
        return;
    switch (address) {
    case SURFACE_MAP_SUN: case SURFACE_MAP_ALT: case SURFACE_PLANE_MAP:
    case SURFACE_FACE_MAP_RET: case SURFACE_PLANE_RETURN: case SURFACE_PLANE_SCALED:
    case SURFACE_FACE_RETURN: case SURFACE_FACE_SCALED:
    case SURFACE_SHADE_RETURN: case SURFACE_SHADE_COLOUR:
        if (!surface_track_part2 && !surface_track_texture)
            return;
        break;
    }
    switch (address) {
    case SURFACE_FACE_SKIP: case SURFACE_FACET_SKIP: case SURFACE_PLANE_SKIP: case SURFACE_PLANE_MODE:
    case SURFACE_FACE_CLOSE: case SURFACE_FACET_CLOSE: case SURFACE_PLANE_CLOSE:
        if (!surface_track_exits)
            return;
        break;
    }
    if (surface_seen.count == sizeof surface_seen.events / sizeof *surface_seen.events) {
        surface_seen.overflow = 1;
        return;
    }
    struct flat_event *event = &surface_seen.events[surface_seen.count++];
    uint32_t *v = event->values;
    event->type = at;
    v[0] = pc;
    switch (address) {
    case SURFACE_MAP_SUN: case SURFACE_MAP_ALT: case SURFACE_PLANE_MAP:
    case SURFACE_FACE_MAP_RET: case SURFACE_PLANE_RETURN: case SURFACE_PLANE_SCALED:
    case SURFACE_FACE_RETURN: case SURFACE_FACE_SCALED:
        v[1] = sign;
        v[2] = regs[0]; v[3] = regs[1]; v[4] = regs[2]; v[5] = regs[3];
        v[6] = regs[4] - (uint32_t)(uintptr_t)surface_program;
        v[7] = flat_pointer(regs[5]);
        break;
    case SURFACE_SHADE_RETURN: case SURFACE_SHADE_COLOUR:
        v[1] = regs[0]; v[2] = regs[1]; v[3] = regs[2]; v[4] = regs[3];
        v[5] = regs[4] - (uint32_t)(uintptr_t)surface_program;
        v[6] = flat_pointer(regs[5]); v[7] = r16(global + 0xcc8);
        break;
    case SURFACE_FACE_SKIP: case SURFACE_PLANE_SKIP:
        v[1] = regs[1];
        break;
    case SURFACE_FACET_SKIP:
        v[1] = regs[0] - (uint32_t)(uintptr_t)surface_program;
        break;
    case SURFACE_PLANE_MODE:
        v[1] = r16(global + 0xc90);
        v[2] = (uint16_t)regs[0];
        v[3] = r32(cur->image + 0x1ab);
        v[4] = r32(cur->image + 0x1af);
        v[5] = r16(cur->image + 0x1b3);
        break;
    case SURFACE_FACE_CLOSE: case SURFACE_FACET_CLOSE: case SURFACE_PLANE_CLOSE:
        v[1] = r32(global + 0x3c0);
        v[2] = regs[1];
        v[3] = regs[2];
        v[4] = r32(global + 0x1298);
        v[5] = r16(global + 0xc90);
        break;
    case SURFACE_OP_IN:
    case SURFACE_OP_OUT:
        v[1] = surface_opcode;
        v[2] = surface_opcode_offset;
        if (address == SURFACE_OP_OUT && (surface_opcode == 5 || surface_opcode == 9 || surface_opcode == 8)) {
            v[3] = regs[0];
            v[4] = flat_pointer(regs[5]);
            v[5] = r32(global + 0xc14);
            v[6] = r32(global + 0x2f0);
            v[7] = r16(global + 0x2f4);
        }
        if (address == SURFACE_OP_OUT && (surface_track_part2 || surface_track_texture)) {
            v[3] = r16(global + 0xcc8);
            v[4] = r16(global + 0xcc2);
            v[5] = r16(global + 0xc96);
        }
        if (address == SURFACE_OP_OUT && surface_track_exits &&
            (surface_opcode == 0x1d || surface_opcode == 0x3e || surface_opcode == 0x27)) {
            v[4] = regs[0];
            v[5] = r16(global + 0xc90) | ((uint32_t)cur->image[0x125] << 16);
            v[6] = r16(cur->image + 0xf4) | ((uint32_t)r16(cur->image + 0x46c8) << 16);
            v[7] = r16(global + 0x2f4);
        }
        if (address == SURFACE_OP_OUT && surface_opcode == 0x25)
            v[6] = regs[0];
        if (address == SURFACE_OP_OUT && surface_opcode == 0x2d) {
            v[6] = r32(global + 0x3c0);
            v[7] = r32(global + 0xcca) & 0xffffff;
        }
        if (address == SURFACE_OP_OUT &&
            (surface_opcode == 0x69 || surface_opcode == 0x6b || surface_opcode == 0x6e)) {
            v[4] = r16(cur->image + 0x17aa4) | ((uint32_t)r16(cur->image + 0x17ab2) << 16);
            v[5] = r16(cur->image + 0x17aa8);
            v[6] = r32(cur->image + 0x17abe);
            v[7] = r16(cur->image + 0x17ac2);
        }
        if (address == SURFACE_OP_OUT) {
            if (surface_track_alias && surface_opcode == 0x0f) {
                /* The record at +0xbc overlaps the three destination words. */
                w32(cur->image + 0xbc, 0x20080);
                w32(cur->image + 0xc0, 0x2345);
                w32(cur->image + 0xc4, 0x6789);
                w32(cur->image + 0xc8, 0xabcd);
            }
            if (surface_opcode == 0x2a && surface_opcode_offset == 32)
                v[6] = regs[0];
            surface_track_opcode = 0;
        }
        break;
    case SURFACE_START_PC: case SURFACE_NEXT_PC:
    case SURFACE_LONG_PC: case SURFACE_SHORT_PC:
    case SURFACE_SHADED_IN:
        v[1] = regs[3] - (uint32_t)(uintptr_t)surface_program;
        v[2] = cur->image[0x156];
        if (address == SURFACE_SHADED_IN)
            v[3] = r32(cur->image + 0xf0);
        if (address == SURFACE_LONG_PC || address == SURFACE_SHORT_PC) {
            v[3] = regs[6]; v[4] = regs[5]; v[5] = regs[2];
        }
        break;
    case SURFACE_INDEX_FIRST_PC: case SURFACE_INDEX_NEXT_PC:
        v[1] = regs[0];
        v[2] = regs[4] - (uint32_t)(uintptr_t)surface_program;
        break;
    case SURFACE_INDEX_FIRST: case SURFACE_INDEX_NEXT:
        v[1] = regs[0];
        break;
    case SURFACE_INDEX_RETURN:
        v[1] = regs[1];
        v[2] = flat_seen.writes;
        break;
    case SURFACE_POINT_SHADE:
        v[1] = regs[5] - r32(cur->image + 0x12a);
        v[2] = (uint16_t)regs[2];
        v[3] = r16((const void *)(uintptr_t)(regs[5] + 0xe));
        v[4] = regs[4] - (uint32_t)(uintptr_t)surface_program;
        break;
    case SURFACE_MESH_FACING_IN:
        surface_mesh_ebx = regs[3];
        surface_mesh_esi = regs[4];
        surface_mesh_edi = regs[5];
        v[1] = sign - (uint32_t)(uintptr_t)surface_program;
        break;
    case SURFACE_MESH_FACING_OUT:
        v[1] = regs[0];
        v[2] = regs[3] == surface_mesh_ebx;
        v[3] = regs[4] == surface_mesh_esi;
        v[4] = regs[5] == surface_mesh_edi;
        v[5] = r32(global + 0x3c0);
        v[6] = r16(global + 0xcc8);
        break;
    case SURFACE_EXCHANGE:
        v[1] = regs[0]; v[2] = regs[3]; v[3] = r16(cur->image + 0x46ca);
        break;
    case SURFACE_MODIFIER_STORE: case SURFACE_COUNT_STORE:
        v[1] = r16(global + 0x2f4);
        v[2] = cur->image[0x125];
        v[3] = r16(cur->image + 0x46c8);
        break;
    case SURFACE_TEXTURE_FACET_FIRST: case SURFACE_TEXTURE_FACE_FIRST:
    case SURFACE_ST_FACET_FIRST: case SURFACE_ST_FACE_FIRST:
        v[1] = regs[4] - (uint32_t)(uintptr_t)surface_program;
        v[2] = r16(global + 0xcc8);
        break;
    case SURFACE_PLANE_CX:
        v[1] = regs[1];
        break;
    case SURFACE_CLOSE_IN: case SURFACE_CLOSE_PC:
        v[1] = regs[0]; v[2] = flat_pointer(regs[5]);
        v[3] = r32(global + 0x3c0);
        v[4] = r16(global + 0xc90);
        v[5] = r16(global + 0x2f4);
        v[6] = cur->image[0x125]; v[7] = r16(cur->image + 0x46c8);
        if (address == SURFACE_CLOSE_IN)
            v[1] = 0; /* Incoming EAX is unused by a clipped close. */
        else if (surface_track_tagged_close && !(at & SURFACE_AFTER)) {
            v[1] = regs[1];
            v[2] = regs[2];
        }
        break;
    default:
        memcpy(v + 1, cur->image + 0xc0, 12);
        memcpy(v + 4, cur->image + 0xe4, 12);
        v[7] = cur->image[0x11c];
        if (address == SURFACE_INDEX_FIRST_CLIP || address == SURFACE_INDEX_NEXT_CLIP) {
            v[4] = regs[0];
            v[5] = regs[4] - r32(cur->image + 0x12a);
        }
        break;
    }
}

static void surface_observer(uint32_t at, uint32_t first, uint32_t second)
{
    uint32_t regs[7];
    for (unsigned i = 0; i < 7; i++)
        regs[i] = *flat_regs[i];
    switch (at) {
    case SURFACE_FACE_HEADER: case SURFACE_FACET_HEADER:
    case SURFACE_FACE_NEXT_RET: case SURFACE_FACET_NEXT_RET:
    case SURFACE_FACE_LOOP: case SURFACE_FACET_LOOP:
    case SURFACE_FACE_LOOP | SURFACE_AFTER: case SURFACE_FACET_LOOP | SURFACE_AFTER:
        if (surface_loop_event(at, regs, first, second))
            fault_land();
        break;
    default:
        surface_record(at, regs, first);
        if ((surface_bound_face && at == (SURFACE_FACE_SKIP | SURFACE_AFTER)) ||
            (surface_bound_separation && at == SURFACE_OP_OUT && surface_opcode == 0x25) ||
            (surface_bound_odd && at == SURFACE_OP_OUT)) {
            surface_stop_at = at;
            fault_land();
        }
        break;
    }
}

static LONG WINAPI surface_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *c = exception->ContextRecord;
    uint32_t at = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;
    DWORD code = exception->ExceptionRecord->ExceptionCode;
    uint32_t regs[] = {c->Eax, c->Ecx, c->Edx, c->Ebx, c->Esi, c->Edi, c->Ebp};

    if (!in_g3d || cur != &retail)
        return EXCEPTION_CONTINUE_SEARCH;
    if (code == EXCEPTION_SINGLE_STEP && surface_pending) {
        struct flat_trap *trap = surface_pending;
        *(uint8_t *)(uintptr_t)trap->address = 0xcc;
        surface_pending = NULL;
        c->EFlags &= ~0x100u;
        if (trap->address == SURFACE_FACE_LOOP || trap->address == SURFACE_FACET_LOOP) {
            if (surface_loop_event(trap->address | SURFACE_AFTER, regs, c->Esp, c->Eip)) {
                c->Eip = (DWORD)(uintptr_t)fault_land;
                c->Esp = saved_esp - 64;
            }
        } else if (trap->argument) {
            surface_record(trap->address | SURFACE_AFTER, regs, (c->EFlags >> 7) & 1);
            if (surface_bound_face && trap->address == SURFACE_FACE_SKIP)
                surface_stop_at = SURFACE_FACE_SKIP | SURFACE_AFTER;
        }
        if (surface_stop_at) {
            c->Eip = (DWORD)(uintptr_t)fault_land;
            c->Esp = saved_esp - 64;
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    for (unsigned i = 0; i < sizeof surface_traps / sizeof *surface_traps; i++) {
        struct flat_trap *trap = &surface_traps[i];
        if (at != trap->address)
            continue;
        switch (at) {
        case SURFACE_FACE_HEADER: case SURFACE_FACET_HEADER:
        case SURFACE_FACE_NEXT_RET: case SURFACE_FACET_NEXT_RET:
        case SURFACE_FACE_LOOP: case SURFACE_FACET_LOOP:
            surface_loop_event(at, regs, c->Esp, 0);
            break;
        case SURFACE_MESH_FACING_IN:
            surface_record(at, regs, r32((const void *)(uintptr_t)(c->Esp + 4)));
            break;
        default:
            surface_record(at, regs, (c->EFlags >> 7) & 1);
            break;
        }
        if ((surface_bound_separation && at == SURFACE_OP_OUT && surface_opcode == 0x25) ||
            (surface_bound_odd && at == SURFACE_OP_OUT)) {
            surface_stop_at = at;
            c->Eip = (DWORD)(uintptr_t)fault_land;
            c->Esp = saved_esp - 64;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        *(uint8_t *)(uintptr_t)at = trap->original;
        surface_pending = trap;
        c->Eip = at;
        c->EFlags |= 0x100;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void surface_trap_page(struct flat_trap *traps, unsigned count, int install)
{
    if (install) {
        for (unsigned i = 0; i < count; i++) {
            struct flat_trap *trap = &traps[i];
            uint8_t *at = (void *)(uintptr_t)trap->address;
            if (*at == 0xcc || !VirtualProtect(at, 1, PAGE_EXECUTE_READWRITE, &trap->protection))
                exit(2);
            trap->original = *at;
            *at = 0xcc;
        }
    } else {
        while (count) {
            struct flat_trap *trap = &traps[--count];
            uint8_t *at = (void *)(uintptr_t)trap->address;
            DWORD old;
            *at = trap->original;
            VirtualProtect(at, 1, trap->protection, &old);
        }
    }
    FlushInstructionCache(GetCurrentProcess(), NULL, 0);
}

static unsigned surface_stream(uint8_t *code, unsigned opcode, int x, int y, int z, int short_form)
{
    w16(code, opcode);
    w16(code + 2, (uint16_t)x);
    w16(code + 4, (uint16_t)(short_form ? z : y));
    if (!short_form)
        w16(code + 6, (uint16_t)z);
    return short_form ? 6 : 8;
}


/* Mesh byte programs of the `mesh:` lane: 0x90 fans and polygons (bit 4 of GLOBAL +0x12a4 selects the fan), count
 * vectors with the successor at odd and even counts, and 0x38 compile programs with the 4/2/4 skip chain.
 * Every stream byte stays inside the program (read-ahead cases use count 2 so the third byte is below the
 * successor). */
static unsigned mesh_bit4;
static unsigned mesh_free_pc, mesh_odd;   /* 0x38 rewrites its program and ends where the compiled mesh does */

static unsigned mesh_shift;     /* second placement: the program sits 0x40 bytes lower */

static int mesh_is(const char *name, const char *base)
{
    return !strncmp(name, base, strlen(base));
}

/* Rejected 0x90 with the wide count 0x8002: the whole 32 KB stream is skipped unread. */
static unsigned mesh_wide_case(const struct surface_case *test, unsigned variant)
{
    return test->fixture == SURFACE_MESH_BYTES &&
           ((mesh_is(test->name, "mesh-fans") && variant == 5) || (mesh_is(test->name, "mesh-polygons") && variant == 6));
}

static unsigned mesh_bytes(const struct surface_case *test, unsigned variant, uint8_t *code)
{
    static const uint8_t pattern[] = { 0x80, 1, 2, 0, 1, 2 };
    const char *name = test->name;
    unsigned count = 0, reject = 0;

    mesh_bit4 = 1;
    mesh_free_pc = mesh_odd = 0;
    mesh_shift = strchr(name, '@') ? 0x40 : 0;
    if (mesh_is(name, "mesh-fans")) {
        static const uint8_t stream[7][6] = {{0x80, 1, 2, 1, 2}, {0}, {0x80, 1, 2}, {0x80, 1, 2}, {0x80, 1, 2, 1},
                                             {0}, {0x80, 1, 2}};
        static const unsigned counts[7] = {5, 0, 3, 2, 4, 0x8002, 1};
        count = counts[variant];
        reject = variant == 2 || variant == 5;
        memcpy(code + 0xf, stream[variant], 6);
    } else if (mesh_is(name, "mesh-polygons")) {
        static const uint8_t stream[7][6] = {{0x80, 1, 2, 0x81, 2, 0}, {0}, {0x80, 1, 2}, {0x80, 1, 2},
                                             {0x80, 1, 2, 0}, {0x80, 1, 2}, {0}};
        static const unsigned counts[7] = {6, 0, 2, 3, 4, 3, 0x8002};
        mesh_bit4 = 0;
        count = counts[variant];
        reject = variant == 3 || variant == 6;
        memcpy(code + 0xf, stream[variant], 6);
    } else if (mesh_is(name, "mesh-fan-unmarked")) {
        /* Characterization only: the first index byte has no marker bit, so retail draws from a centre nothing
         * set (G3D-16) while ours starts at zero.  Bounded: three indices, all inside the seeded table. */
        static const uint8_t stream[4] = { 1, 2, 0, 1 };
        count = 4;
        memcpy(code + 0xf, stream, 4);
    } else if (mesh_is(name, "mesh-successor")) {
        mesh_bit4 = variant & 1;
        count = 3 + (variant >> 1);
        memcpy(code + 0xf, pattern, 6);
        if (variant == 6) {
            /* Odd program address, count two: the late PC reload publishes (A + 2 + 0x10) & ~1 = A + 17 (the
             * unaligned mutant A + 18).  Both arms stop at the handler's return, before that fetch. */
            static const uint8_t pair[2] = { 0, 1 };

            mesh_bit4 = 0;
            mesh_odd = 1;
            count = 2;
            memcpy(code + 0xf, pair, 2);
            w16(code, 0x90);
            w16(code + 2, count);
            return 17;
        }
    } else {
        /* mesh-compile: 0x38, then a program the compiler rewrites in place.  Variants 0-3: gate on, gate off,
         * the 4/2/4 skip chain, a short chain, each before a four-vertex facet.  4-9: facet of three (short
         * success, no packing), facet of six, face, surface, an unsupported word and the 0x18 surface. */
        static const uint16_t chain[4][6] = {{0}, {0}, {0x1e, 0, 0x7d, 0x81, 0, 0}, {0x1e, 0}};
        unsigned at = 2, skipped = variant == 2 ? 5 : variant == 3 ? 2 : 0, n = 4;

        mesh_bit4 = variant != 1;
        mesh_free_pc = 1;
        w16(code, 0x38);
        for (unsigned i = 0; i < skipped; i++)
            w16(code + at + 2 * i, chain[variant][i]);
        at += skipped * 2;
        if (variant == 4) n = 3;
        if (variant == 5) n = 6;
        if (variant >= 7 && variant != 8) {
            if (variant == 9) {
                w16(code + at, 0x18);
                for (unsigned i = 2; i < 0x18; i += 2)
                    w16(code + at + i, 2);
                at += 0x18;
            } else {
                w16(code + at, 0x05);
                at += 2;
            }
            for (unsigned i = 0; i < 4; i++, at += 4) {
                w16(code + at, i ? 0x10 : 0x0f);
                w16(code + at + 2, i % 3);
            }
            w16(code + at, 0x08);
            return at + 2;
        }
        if (variant == 8) {                 /* a word the compiler does not step over: refusal, then nops */
            for (unsigned i = 0; i < 6; i++)
                w16(code + at + 2 * i, 2);
            return at + 12;
        }
        if (variant == 6) {
            w16(code + at, 0x1d); w16(code + at + 2, n);
            for (unsigned i = 0; i < 6; i++)
                w16(code + at + 4 + 2 * i, i == 0 ? 0x4000 : 0);
            for (unsigned i = 0; i < n; i++)
                w16(code + at + 16 + 2 * i, i % 3);
            return at + 16 + 2 * n;
        }
        w16(code + at, 0x3e); w16(code + at + 2, n);
        for (unsigned i = 0; i < 5; i++)
            w16(code + at + 4 + 2 * i, i == 0 ? 0x4000 : 0);
        for (unsigned i = 0; i < n; i++)
            w16(code + at + 14 + 2 * i, i % 3);
        return at + 14 + 2 * n;
    }
    w16(code, 0x90);
    w16(code + 2, count);
    if (reject) {
        w16(code + 4, 0x4000);
        w32(code + 10, 1);
    }
    return (0x10 + count) & ~1u;
}

static unsigned surface_program_bytes(const struct surface_case *test, unsigned variant,
                                     uint8_t *code, struct textured_vector *texture)
{
    unsigned at = 0, op = test->opcode;
    switch (test->fixture) {
    case SURFACE_MESH_BYTES:
        return mesh_bytes(test, variant, code);
    case SURFACE_STREAM: case SURFACE_SHORT:
        w16(code, 5);
        at = 2 + surface_stream(code + 2, 6, 3, 11, 128, test->fixture == SURFACE_SHORT);
        at += surface_stream(code + at, 7, variant ? 180 : 11, -20, 128,
                             test->fixture == SURFACE_SHORT);
        w16(code + at, 8);
        return at + 2;
    case SURFACE_COUNT:
        w16(code, 0x38); /* Supply the pending modifier through its producer. */
        w16(code + 2, 5);
        w16(code + 4, 9);
        w16(code + 6, 0x0f);
        w16(code + 10, 0x10);
        w16(code + 12, 1);
        w16(code + 14, 0x38); /* Leave another pending modifier for close to clear. */
        w16(code + 16, 8);
        return 18;
    case SURFACE_SIGNED: case SURFACE_ALIAS:
        w16(code, 5);
        w16(code + 2, 0x0f);
        w16(code + 4, test->fixture == SURFACE_ALIAS ? 0 : 0xfffe);
        w16(code + 6, 0x10);
        w16(code + 8, test->fixture == SURFACE_ALIAS ? 0 : 0xffff);
        w16(code + 10, 8);
        return 12;
    case SURFACE_LINE_MAP:
        if (!variant) {
            code[0] = 7; /* A terminator begins at opcode+1. */
            return 1;
        }
        w16(code, 0x0f);
        w16(code + 2, 1);
        w16(code + 4, 0x10);
        w16(code + 6, 0xffff);
        return 8;
    case SURFACE_LINE_INDEX:
        w16(code, 0x0f);
        w16(code + 2, variant ? 0xffff : 1);
        w16(code + 4, 0x10);
        w16(code + 6, variant ? 1 : 0xffff);
        return 8;
    case SURFACE_SHADED:
        w16(code, 5);
        w16(code + 2, 0x0a);
        w16(code + 4, 0xc123);
        w16(code + 6, 3); w16(code + 8, 11); w16(code + 10, 128);
        if (op == 0x0b) {
            w16(code + 12, 0x0b);
            w16(code + 14, 0x4321);
            w16(code + 16, 18); w16(code + 18, 27); w16(code + 20, 128);
            w16(code + 22, 0x0c);
            return 24;
        }
        return 12;
    case SURFACE_FACET:
        if (variant == 3) {
            w16(code, 0x16);
            w16(code + 2, 32);
            w16(code + 32, op);
            w16(code + 34, 0x7ff5); /* 2 * count + 0x0e wraps to -8. */
            w32(code + 42, 1);
            w16(code + 0x10018, 0x8f);
            w32(code + 0x1001a, FLAT_MARKER ^ 0x01010101);
            return 24;
        }
        w16(code, op); w16(code + 2, 2);
        if (variant == 2)
            w32(code + 10, 1);
        w16(code + 16, 1);
        return 18;
    case SURFACE_TEXTURE:
        texture->flags = ((op == 0x60 || op == 0x7b) ? TEX_FACE : 0) |
                         (variant == 0 ? TEX_MAP : variant == 2 || variant == 4 ? TEX_AWAY : 0);
        texture->count = 2;
        at = build_textured_program(code, texture);
        w16(code, op);
        if (variant >= 3)
            w16(code + (texture->flags & TEX_FACE ? 10 : 4), 0x4000);
        return at;
    case SURFACE_MESH: {
        const struct flat_vector mesh = {"mesh", FLAT_MESH, 0, 0, 0, 0, {{0}}};
        at = flat_build_program(code, &mesh);
        if (variant)
            code[17] = 0; /* Degenerate fan triangle still exercises the adapters. */
        return at;
    }
    case SURFACE_STRIP:
        w16(code, 0x69); w16(code + 2, 1);
        w16(code + 4, (uint16_t)-2); w16(code + 8, 12);
        w16(code + 10, 0x6a);
        w16(code + 12, 2); w16(code + 16, 14);
        return 18;
    case SURFACE_GRID:
        texture->flags = TEX_GRID;
        return build_textured_program(code, texture);
    case SURFACE_TILE:
        texture->flags = TEX_TILE | TEX_TILE_OFF;
        texture->count = !strcmp(test->name, "wrapper-tile_flat") ? 0x1122 : 0x1022;
        texture->name = texture->count == 0x1122 ? "tile-oversized-flat" : "tile-untextured";
        return build_textured_program(code, texture);
    case SURFACE_FACE_SCALE: case SURFACE_FACE_MAP:
        w16(code, op); w16(code + 2, 2);
        w16(code + 4, test->fixture == SURFACE_FACE_MAP ? 0 : 0xfffa);
        w16(code + 6, 9); w16(code + 8, 5);
        w16(code + 10, test->fixture == SURFACE_FACE_MAP ? (variant == 2 ? 0xffff : variant) : 0x1234);
        w16(code + 12, test->fixture == SURFACE_FACE_MAP ? 0 : 0x0067);
        w16(code + 14, test->fixture == SURFACE_FACE_MAP ? 0 : 0xcafe);
        w16(code + 18, 1);
        return 20;
    case SURFACE_SHADE_WRAP: case SURFACE_SHADE_AMBIENT:
        w16(code, op);
        for (unsigned axis = 0; axis < 3; axis++)
            w16(code + 2 + 2 * axis, test->fixture == SURFACE_SHADE_WRAP ? 0x8000 : (axis ? 0 : 0x4000));
        return 8;
    case SURFACE_PLANE_SCALE: case SURFACE_ALT_MAP: case SURFACE_MAP_CARRY:
    case SURFACE_SEPARATION: {
        unsigned skip = 18;
        w16(code, op); w16(code + 2, skip);
        if (test->fixture == SURFACE_PLANE_SCALE) {
            w16(code + 4, 0x4000); w16(code + 6, 0xffff); w16(code + 8, 0x2000);
            w32(code + 10, 0x00020000);
            return variant == 2 ? 14 : skip;
        }
        if (test->fixture == SURFACE_ALT_MAP) {
            w16(code + 4, 2); w16(code + 6, 3); w16(code + 8, 4);
            return variant == 2 ? skip : 14;
        }
        if (test->fixture == SURFACE_MAP_CARRY) {
            w16(code + 4, 0x7fff); w16(code + 6, 0x7fff); w16(code + 8, 0x7fff);
            return variant ? skip : 14;
        }
        w32(code + 10, variant);
        return variant ? skip : 14;
    }
    case SURFACE_OVERFLOW:
        w16(code, op);
        w16(code + 2, 18);
        for (unsigned axis = 0; axis < 3; axis++)
            w16(code + 4 + 2 * axis, 0x8000);
        /* Keep both possible successors executable so a changed SF is a difference. */
        return 18;
    case SURFACE_ORDINARY_LOOP:
        at = op == 0x1d ? 16 : 14;
        w16(code, op);
        w16(code + 2, surface_loop_count(test));
        if (op == 0x1d)
            w16(code + 10, 1);
        w16(code + at + 2, 1);
        return at + 4;
    case SURFACE_AWAY:
        w16(code, op);
        w16(code + 2, op == 0x27 ? 0x8002 : variant ? 0x7fff : 0xffff);
        if (op != 0x1d)
            w16(code + 4, 0xffff);
        at = op == 0x27 ? 18 : (op == 0x1d ? 16 : 14) + (variant ? 0xfffe : -2);
        if (op == 0x27 || variant) {
            unsigned wrapped = op == 0x27 ? at + 0x10000 : at - 0x10000;

            w16(code + wrapped, 0x8f);
            w32(code + wrapped + 2, FLAT_MARKER ^ 0x01010101);
            w16(code + wrapped + 6, 0);
        }
        return at;
    case SURFACE_MAP_CLOSE:
    case SURFACE_PLANE_GATE:
        at = op == 0x1d ? 16 : 14;
        w16(code, op);
        w16(code + 2, 2);
        if (op == 0x1d)
            w16(code + 10, 1);
        if (test->fixture == SURFACE_PLANE_GATE) {
            w16(code + 4, 0x4000); w16(code + 6, 2); w16(code + 8, 3);
            w32(code + 10, 0x00001234);
        }
        w16(code + at + 2, 1);
        return at + 4;
    case SURFACE_WRAPPER_SEPARATION:
        if (variant == 2) {
            w16(code, 0x16);
            w16(code + 2, 32);
            at = 32;
        }
        w16(code + at, op);
        w16(code + at + 2, variant == 2 ? 0xffe8 : 18);
        w32(code + at + 10, variant != 0);
        return variant == 2 ? 8 : variant ? 18 : 14;
    case SURFACE_WRAPPER_SHADE:
        w16(code, op);
        switch (op) {
        case 0x29:
            w16(code + 2, 1);
            w16(code + 4, 1);
            w16(code + 6, 3); w16(code + 8, 11); w16(code + 10, 128);
            w16(code + 12, 0x4000);
            return 18;
        case 0x2d:
            code[2] = 0x12; code[3] = 0x56; code[4] = 0x9a;
            return 6;
        case 0x30:
            w16(code + 2, 0x4000);
            return 4;
        case 0x68: case 0x84:
            w16(code + 2, 0x4000);
            return 8;
        case 0x69: case 0x6b: case 0x6e:
            w16(code + 2, variant ? 0xffed : 0x13);
            w16(code + 4, 0x2bcd); w16(code + 6, 0x3456); w16(code + 8, 0x4789);
            return 10;
        }
        break;
    case SURFACE_MESH_FACING: {
        const struct flat_vector mesh = {"mesh facing", FLAT_MESH, 0, 0, 0, 0, {{0}}};

        at = flat_build_program(code, &mesh);
        if (variant && variant != 2 && variant != 3)
            w16(code + 4, variant == 5 ? 0xc000 : 0x4000);
        if (variant == 4)
            w32(code + 10, 1);
        return at;
    }
    }
    abort();
}

static void surface_point(uint8_t *at, uint32_t x, uint32_t y, uint32_t depth, uint16_t metadata)
{
    w32(at, x); w32(at + 4, y); w32(at + 8, depth); w32(at + 12, metadata);
}

static void surface_seed(struct side *side, const struct surface_case *test, unsigned variant,
                         const struct textured_vector *texture, uint8_t *points, uint8_t *tile)
{
    seed_textured_fixture(side, texture, points, tile);
    memset(window_rec, FLAT_CANARY, sizeof window_rec);
    window_rec[0] = 0x8b;
    w32(global + 0x1198, (uint32_t)(uintptr_t)(global + 0x100));
    w32(global + 0x100, 16); w32(global + 0x108, 16);
    w32(global + 0x320, 0x10000);
    w16(global + 0xce8, 0x4000); w16(global + 0xcf0, 0x4000); w16(global + 0xcf8, 0x4000);
    w32(global + 0x2ec, 0x6900);
    w32(global + 0x3c0, 0x1234);
    w32(global + 0xc10, 0x1234abcd);
    w16(global + 0xcb6, 0x8000);
    surface_point(points, 3, 11, 128, 0);
    surface_point(points + 16, 18, 27, 128, 0);
    surface_point(points + 32, 29, 13, 128, 0);
    if (test->fixture == SURFACE_FACE_SCALE) {
        static const uint16_t scales[] = {0, 1, 16, 32, 0x12ff, 1};
        static const uint32_t eye_x[] = {0, 0x00100004, 0, 0xffdf0011, 0, 0x000b971c};

        w16(side->image + 0x159, scales[variant]);
        w32(global + 0xcdc, eye_x[variant]);
        w32(global + 0xce0, 0x00030013);
        w32(global + 0xce4, 0x00070027);
    }
    if (test->fixture == SURFACE_PLANE_SCALE) {
        static const uint16_t scales[] = {0, 1, 16, 32, 0x12ff};

        w16(side->image + 0x159, scales[variant]);
        w32(global + 0xcdc, variant == 4 ? 0xffe00000 : 0x00040002);
        w32(global + 0xce0, 0x00020004);
        w32(global + 0xce4, 0xfffe0008);
    }
    if (test->fixture == SURFACE_FACE_MAP || test->fixture == SURFACE_ALT_MAP ||
        test->fixture == SURFACE_MAP_CARRY) {
        w16(global + 0xdca, 1);
        w16(global + 0xb2a, test->fixture == SURFACE_MAP_CARRY ? (variant ? 0xffff : 1) : 1);
        if (test->fixture == SURFACE_ALT_MAP) {
            w16(global + 0xb2e, 3); w16(global + 0xb32, 5);
            w16(side->image + 0x1bd, variant == 3 ? 0x0100 : variant != 0);
            w16(side->image + 0x4901, 6);
            w16(side->image + 0x4905, variant == 2 ? 0xfff6 : 8);
            w16(side->image + 0x4909, 2);
        } else if (test->fixture == SURFACE_MAP_CARRY) {
            w16(global + 0xb2e, variant ? 0xffff : 1);
            w16(global + 0xb32, variant ? 0xffff : 1);
        }
    }
    if (test->fixture == SURFACE_SHADE_WRAP || test->fixture == SURFACE_SHADE_AMBIENT) {
        uint16_t sun = test->fixture == SURFACE_SHADE_WRAP ?
                       (variant == 0 ? 0x8000 : variant == 1 ? 0x5556 : 0) : 0xc000;

        for (unsigned axis = 0; axis < 3; axis++)
            w16(global + 0xb2a + 4 * axis, sun);
        w16(side->image + 0x1bb, test->fixture == SURFACE_SHADE_AMBIENT && variant ? 0xf123 : 0x0123);
    }
    if (test->fixture == SURFACE_WRAPPER_SHADE || test->fixture == SURFACE_MESH_FACING) {
        w16(side->image + 0x1bb, 0x0123);
        w16(global + 0xcc8, 0x789a);
        w16(global + 0xcc2, 0x2468);
        if (test->fixture == SURFACE_WRAPPER_SHADE) {
            w16(global + 0xb2a, variant ? 0x4000 : 0xc000);
            w16(global + 0xb2e, variant ? 0xc000 : 0x4000);
            if (test->opcode == 0x29)
                w16(points + 16 + 0xe, 0x9abc);
            w16(side->image + 0x17aa8, 0x9753);
        } else {
            w16(global + 0xdca, (variant == 2 || variant == 3 || variant == 5) ? (mesh_lane ? 0x0100 : 1) : 0);
            w32(global + 0x1298, variant == 3 ? 0x10000 : 0);
            w16(global + 0xb2a, variant == 5 ? 1 : 0xc000);
        }
    }
    if (test->fixture == SURFACE_OVERFLOW) {
        for (unsigned axis = 0; axis < 3; axis++)
            w32(global + 0xcdc + 4 * axis, 0x80000000);
        w16(side->image + 0x159, variant ? 32 : 0);
    }
    if (test->fixture == SURFACE_ORDINARY_LOOP)
        w32(global + 0xcdc, 0x10000);
    if (test->fixture == SURFACE_AWAY || test->fixture == SURFACE_MAP_CLOSE ||
        test->fixture == SURFACE_PLANE_GATE) {
        w32(global + 0xcdc, 0x10000);
        w16(side->image + 0xf4, 0x4812);
    }
    if (test->fixture == SURFACE_MAP_CLOSE) {
        w16(global + 0xdca, 1);
        w16(global + 0xb2a, 1);
        if (test->opcode == 0x1d && variant)
            w16(side->image + 0xf6, 2);
        if (test->opcode == 0x3e && variant == 3)
            w32(global + 0x1298, 0x10000);
    }
    if (test->fixture == SURFACE_PLANE_GATE) {
        w16(global + 0xcb6, variant == 1 ? 0x8001 : 0);
        w16(global + 0xcb8, variant == 2 || variant == 3 ? 0x1234 : 0);
        w16(global + 0xb2a, 0xc000);
        w16(side->image + 0x1bb, 0x0123);
        w16(global + 0xcc8, 0x4321);
        if (variant == 3)
            w16(side->image + 0xf6, 2);
        if (variant == 4) {
            w16(side->image + 0x159, 1);
            w32(global + 0xcdc, 0x00010135);
        }
    }
    if (test->fixture == SURFACE_SHORT) {
        side->image[0x156] = 3; /* Shift twice, selecting the stored Y both times. */
        w16(side->image + 0x157, 23);
    }
    if (test->fixture == SURFACE_COUNT) {
        w16(global + 0xdca, variant == 1);
        if (variant == 2)
            w16(side->image + 0xf6, 2);
    }
    if (test->fixture == SURFACE_SIGNED) {
        surface_point(points - 32, variant == 1 ? 180 : 7, 11, 0x00010080, 0xa503);
        surface_point(points - 16, variant ? 190 : 18, 27, 0x00020080, 0xb604);
        if (variant) {
            surface_point(points - 32, variant == 1 ? 180 : 7, 11, 128, 0xa503);
            surface_point(points - 16, 190, 27, 128, 0xb604);
        } else {
            w16(side->image + 0xf6, 2);
        }
        surface_point(points + 0x100000 - 32, 51, 61, 151, 0xe702);
        surface_point(points + 0x100000 - 16, 52, 62, 152, 0xf803);
    }
    if (test->fixture == SURFACE_ALIAS) {
        w32(side->image + 0x12a, (uint32_t)(uintptr_t)(side->image + 0xbc));
        surface_point(side->image + 0xbc, 0x10080, 0x1234, 0x5678, 0x9abc);
        w16(side->image + 0xf6, 2);
    }
    if (test->fixture == SURFACE_LINE_MAP) {
        w16(global + 0xdca, 1);
        w32(global + 0x2ec, 0x1234);
    }
    if (test->fixture == SURFACE_LINE_INDEX) {
        surface_point(points - 0x100000 + 16, 0x2000, 0x1200, 0x40000, 0);
        surface_point(points + 0x100000 - 16, 0x6000, 0x3400, 0x20000, 0);
        surface_point(points + 16, 0x2000, 0x1200, 0x40000, 0);
    }
    if (test->fixture == SURFACE_TEXTURE && variant >= 3) {
        w16(global + 0xcb6, 0);
        w16(global + 0xb2a, variant == 3 ? 0xc000 : 0xa000);
        w16(side->image + 0x1bb, 0x0123);
        w16(global + 0xcc8, 0x789a);
    }
    if (test->fixture == SURFACE_FACET) {
        w16(global + 0xdca, variant == 0);
        w16(side->image + 0x48eb, 0x1000);
        w16(side->image + 0x48ed, 0xe0ff);
    }
    if (test->fixture == SURFACE_MESH_BYTES)
        w16(global + 0x12a4, mesh_bit4 ? 0x10 : 0);
    if (test->fixture == SURFACE_MESH && !strcmp(test->name, "wrapper-mesh_triangle"))
        w16(global + 0x12a4, 0x10);
    if (test->fixture == SURFACE_GRID ||
        (test->fixture == SURFACE_TILE && texture->count == 0x1022)) {
        /* Look down on the grid so its bounding vertices stay in front of
         * the eye even when the eye is inside the world X/Z bounds. */
        w16(global + 0xcf0, 0);
        w16(global + 0xcf8, 0);
        w16(global + 0xcf6, 0xc000);
        w16(global + 0xcf2, 0x4000);
        if (test->fixture == SURFACE_GRID) {
            w32(global + 0xcdc, (variant ? 17u : 0u) << 16);
            w32(global + 0xce0, (uint32_t)-64 << 16);
            w32(global + 0xce4, 52u << 16);
        } else {
            /* op_tile rebuilds the eye from offsets before tile_grid. */
            w32(global + 0x300, variant ? 129 : 0);
            w32(global + 0x30c, (uint32_t)-256);
            w32(global + 0x318, 0);
        }
    }
    if (test->fixture == SURFACE_STRIP) {
        w16(global + 0x1172, 1);
        if (variant)
            w16(global + 0xd4d, 0x3a98);
    }
}

static const struct flat_event *surface_occurrence(uint32_t type, unsigned occurrence)
{
    for (unsigned i = 0; i < surface_seen.count; i++)
        if (surface_seen.events[i].type == type && occurrence-- == 0)
            return &surface_seen.events[i];
    return NULL;
}

static int surface_expect(const struct surface_case *test, const struct side *side,
                          unsigned variant, uint32_t type, unsigned occurrence,
                          unsigned field, uint32_t expected)
{
    const struct flat_event *event = surface_occurrence(type, occurrence);
    if (event && event->values[field] == expected)
        return 0;
    printf("G3D surface %s variant %u %s checkpoint %08x occurrence %u field %u expected %08x, %s %08x\n",
           test->name, variant, side->name, type, occurrence, field, expected,
           event ? "got" : "missing", event ? event->values[field] : 0);
    return 1;
}

static int surface_witness(const struct surface_case *test, const struct side *side,
                           unsigned variant, unsigned end)
{
    int bad = 0;
#define EXPECT(at, occurrence, field, value) \
    (bad |= surface_expect(test, side, variant, at, occurrence, field, value))
    switch (test->fixture) {
    case SURFACE_STREAM: case SURFACE_SHORT: {
        unsigned size = test->fixture == SURFACE_SHORT ? 6 : 8;
        uint32_t store = size == 6 ? SURFACE_SHORT_PC : SURFACE_LONG_PC;
        EXPECT(SURFACE_START_PC, 0, 0, 2);
        EXPECT(SURFACE_START_PC | SURFACE_AFTER, 0, 0, 3);
        EXPECT(SURFACE_NEXT_PC, 0, 0, 2 + size);
        EXPECT(SURFACE_NEXT_PC | SURFACE_AFTER, 0, 0, 3 + size);
        for (unsigned i = 0; i < 2; i++) {
            EXPECT(store, i, 0, 3 + i * size);
            EXPECT(store | SURFACE_AFTER, i, 0, 2 + (i + 1) * size);
            EXPECT(store | SURFACE_AFTER, i, 2, size == 6 ? 1 - i : 0);
        }
        if (size == 6)
            EXPECT(store, 0, 4, 23u << 16);
        const struct flat_event *first = surface_occurrence(SURFACE_START_CLIP, 0);
        if (!first) {
            EXPECT(SURFACE_START_CLIP, 0, 0, 2 + size);
            break;
        }
        for (unsigned i = 0; i < 3; i++)
            EXPECT(SURFACE_START_CLIP, 0, 4 + i, first->values[1 + i]);
        EXPECT(SURFACE_NEXT_CLIP, 0, 0, end - 2);
        EXPECT(SURFACE_NEXT_CLIP, 0, 7, first->values[7]);
        break;
    }
    case SURFACE_COUNT:
        EXPECT(SURFACE_MODIFIER_STORE, 0, 0, 2);
        EXPECT(SURFACE_MODIFIER_STORE, 0, 2, 1);
        EXPECT(SURFACE_MODIFIER_STORE, 0, 3, 0);
        EXPECT(SURFACE_MODIFIER_STORE | SURFACE_AFTER, 0, 1, 0);
        EXPECT(SURFACE_COUNT_STORE, 0, 0, 6);
        EXPECT(SURFACE_COUNT_STORE | SURFACE_AFTER, 0, 1, 1);
        EXPECT(SURFACE_CLOSE_IN, 0, 3, variant == 1 ? 0x6800 : 0x1234);
        EXPECT(SURFACE_CLOSE_IN, 0, 7, 0xffff);
        EXPECT(SURFACE_CLOSE_PC, 0, 0, end - 2);
        EXPECT(SURFACE_CLOSE_PC | SURFACE_AFTER, 0, 0, end);
        for (unsigned i = 4; i < 8; i++)
            EXPECT(SURFACE_CLOSE_PC, 0, i, 0);
        if (variant == 2) {
            EXPECT(SURFACE_CLOSE_PC, 0, 1, 0x27400040);
            EXPECT(SURFACE_CLOSE_PC, 0, 2, 0x28400040);
            bad |= flat_seen.closes != 1;
        }
        break;
    case SURFACE_SIGNED: case SURFACE_ALIAS: {
        unsigned alias = test->fixture == SURFACE_ALIAS;
        EXPECT(SURFACE_INDEX_FIRST_PC, 0, 0, 2);
        EXPECT(SURFACE_INDEX_FIRST_PC | SURFACE_AFTER, 0, 0, 6);
        EXPECT(SURFACE_INDEX_NEXT_PC, 0, 0, 6);
        EXPECT(SURFACE_INDEX_NEXT_PC | SURFACE_AFTER, 0, 0, 10);
        EXPECT(SURFACE_INDEX_FIRST, 0, 1, alias ? 0 : 0xfffffffeu);
        EXPECT(SURFACE_INDEX_NEXT, 0, 1, alias ? 0 : 0xffffffffu);
        EXPECT(SURFACE_INDEX_FIRST_CLIP, 0, 5, alias ? 14 : (uint32_t)-18);
        EXPECT(SURFACE_INDEX_NEXT_CLIP, 0, 5, alias ? 14 : (uint32_t)-2);
        EXPECT(SURFACE_INDEX_FIRST_CLIP, 0, 4, alias ? 0x10080 : variant ? 0xa503 : 0x1a503);
        EXPECT(SURFACE_INDEX_NEXT_CLIP, 0, 4, alias ? 0x20080 : variant ? 0xb604 : 0x2b604);
        if (alias)
            for (unsigned i = 1; i <= 3; i++) {
                EXPECT(SURFACE_INDEX_FIRST_CLIP, 0, i, 0x10080);
                EXPECT(SURFACE_INDEX_NEXT_CLIP, 0, i, 0x20080);
            }
        else
            EXPECT(SURFACE_INDEX_FIRST_CLIP, 0, 1, variant == 1 ? 180 : 7);
        EXPECT(SURFACE_INDEX_RETURN, 0, 0, 10);
        break;
    }
    case SURFACE_LINE_MAP:
        EXPECT(variant ? SURFACE_INDEX_NEXT_PC | SURFACE_AFTER : SURFACE_NEXT_PC | SURFACE_AFTER,
               0, 0, end);
        bad |= surface_occurrence(SURFACE_EXCHANGE, 0) != NULL ||
               surface_occurrence(SURFACE_LONG_PC, 0) != NULL;
        break;
    case SURFACE_LINE_INDEX:
        EXPECT(SURFACE_EXCHANGE, 0, 0, end);
        EXPECT(SURFACE_EXCHANGE, 0, 1, variant ? 0xffff : 0xffff0001);
        EXPECT(SURFACE_EXCHANGE, 0, 2, variant ? 1 : 0xffff);
        EXPECT(SURFACE_EXCHANGE, 0, 3, variant ? 1 : 0xffff);
        break;
    case SURFACE_SHADED:
        EXPECT(SURFACE_SHADED_IN, test->opcode == 0x0b, 1, test->opcode == 0x0b ? 15 : 5);
        EXPECT(SURFACE_SHADED_IN, test->opcode == 0x0b, 3,
               test->opcode == 0x0b ? 0x4321 : 0xffffc123);
        EXPECT(SURFACE_SHADED_OUT, test->opcode == 0x0b, 0, test->opcode == 0x0b ? 22 : 12);
        break;
    case SURFACE_FACET:
        if (variant == 3) {
            EXPECT(SURFACE_OP_IN, 1, 1, 0x2a);
            EXPECT(SURFACE_OP_IN, 1, 2, 32);
            EXPECT(SURFACE_OP_OUT, 1, 0, end);
            EXPECT(SURFACE_OP_OUT, 1, 6, 0xfffffff8);
            bad |= flat_seen.closes || flat_seen.writes || side->length;
            break;
        }
        /* fall through */
    case SURFACE_TEXTURE:
        if (test->fixture == SURFACE_TEXTURE) {
            unsigned face = !!(test->opcode & 1) || test->opcode == 0x60;
            unsigned away = variant == 2 || variant == 4;
            uint32_t ret = variant == 0 ? (face ? SURFACE_FACE_MAP_RET : SURFACE_PLANE_MAP) :
                                        (face ? SURFACE_FACE_RETURN : SURFACE_PLANE_RETURN);
            uint32_t first = test->opcode == 0x20 ? SURFACE_TEXTURE_FACET_FIRST :
                             test->opcode == 0x60 ? SURFACE_TEXTURE_FACE_FIRST :
                             test->opcode == 0x7a ? SURFACE_ST_FACET_FIRST : SURFACE_ST_FACE_FIRST;

            EXPECT(ret, 0, 1, face ? !away : away);
            EXPECT(ret, 0, 6, 4);
            if (away)
                bad |= surface_occurrence(first, 0) != NULL;
            else
                EXPECT(first, 0, 1, face ? 16 : 14);
            if (variant == 3) {
                const struct flat_event *raw = surface_occurrence(SURFACE_SHADE_RETURN, 0);

                if (raw)
                    EXPECT(SURFACE_SHADE_RETURN, 0, 1, (raw->values[1] & 0xffff0000u) | 0x2000);
                else
                    bad = 1;
                EXPECT(SURFACE_SHADE_COLOUR, 0, 7, 0x41b4);
                EXPECT(first, 0, 2, 0x41b4);
                bad |= surface_occurrence(SURFACE_SHADE_COLOUR, 1) != NULL || side->length == 0;
            } else {
                bad |= surface_occurrence(SURFACE_SHADE_RETURN, 0) != NULL ||
                       surface_occurrence(SURFACE_SHADE_COLOUR, 0) != NULL;
            }
            if (variant >= 3)
                EXPECT(SURFACE_OP_OUT, 0, 3, away ? 0x789a : 0x41b4);
            if (away)
                bad |= flat_seen.writes || flat_seen.closes || side->length;
        }
        if (variant == 0)
            bad |= flat_seen.writes == 0 || flat_seen.closes != 1;
        if (variant == 1)
            bad |= flat_seen.writes != 0 || side->length == 0;
        if (variant == 2)
            bad |= flat_seen.writes != 0 || side->length != 0;
        break;
    case SURFACE_GRID: case SURFACE_TILE:
        if (variant) {
            bad |= surface_occurrence(SURFACE_INDEX_FIRST, 0) != NULL ||
                   surface_occurrence(SURFACE_INDEX_NEXT, 0) != NULL ||
                   flat_seen.writes != 0 || flat_seen.closes != 0;
            break;
        }
        EXPECT(SURFACE_INDEX_FIRST, 0, 1, 0);
        for (unsigned i = 0; i < 3; i++)
            EXPECT(SURFACE_INDEX_NEXT, i, 1, i + 1);
        bad |= surface_occurrence(SURFACE_INDEX_FIRST, 1) != NULL ||
               surface_occurrence(SURFACE_INDEX_NEXT, 3) != NULL;
        if (test->fixture == SURFACE_TILE && !strcmp(test->name, "wrapper-tile_flat")) {
            bad |= flat_seen.writes != 6;
        } else {
            for (unsigned i = 0; i < 3; i++)
                EXPECT(SURFACE_INDEX_RETURN, i, 2, i + 2);
            bad |= flat_seen.writes != 4;
        }
        bad |= flat_seen.closes != 1;
        break;
    case SURFACE_MESH: case SURFACE_STRIP:
        if (!(test->fixture == SURFACE_STRIP && variant)) {
            EXPECT(SURFACE_INDEX_FIRST, 0, 1, 0);
            EXPECT(SURFACE_INDEX_NEXT, 0, 1, 1);
            bad |= flat_seen.writes == 0;
        }
        break;
    case SURFACE_FACE_SCALE: {
        uint32_t ret = variant ? SURFACE_FACE_SCALED : SURFACE_FACE_RETURN;
        static const uint32_t high[] = {0xffffff3e, 0xffffaf9c, 0x15fad, 0x257f0, 0x15fad, 0xffffffe2};
        static const uint32_t low[] = {0x0ba90000, 0xc2d90000, 0x0ba90000, 0xd6350000, 0x0ba90000, 0x61f90000};
        static const uint32_t third_high[] = {0x6a0c, 0x10912, 0x17316, 0x6a0c, 0x17316, 0x10912};
        unsigned sign = high[variant] >> 31;

        EXPECT(ret, 0, 1, sign);
        EXPECT(ret, 0, 2, 0x134e0000);
        EXPECT(ret, 0, 4, third_high[variant]);
        EXPECT(ret, 0, 5, low[variant]);
        EXPECT(ret, 0, variant ? 7 : 3, high[variant]);
        EXPECT(ret, 0, 6, 4);
        if (!surface_stop_at)
            EXPECT(SURFACE_OP_OUT, 0, 0, end);
        if (variant == 5) {
            EXPECT(SURFACE_INDEX_FIRST, 0, 1, 0);
            EXPECT(SURFACE_INDEX_NEXT, 0, 1, 1);
            EXPECT(SURFACE_FACE_CLOSE, 0, 0, end);
            bad |= flat_seen.writes == 0;
        }
        bad |= flat_seen.closes != sign;
        break;
    }
    case SURFACE_PLANE_SCALE: {
        uint32_t ret = variant ? SURFACE_PLANE_SCALED : SURFACE_PLANE_RETURN;
        static const uint32_t distance[] = {0, 0x10000, 2, 0x20000, 0};
        static const uint32_t high[] = {0xfffebfff, 0xffffbfff, 0xbffd, 0xfffebfff, 0xfff7bffe};
        static const uint32_t low_with_scale[] = {0, 0x7ffc0001, 0x7ffc0010, 0x7ffc0020, 0xfffc12ff};

        EXPECT(ret, 0, 1, end == 18);
        EXPECT(ret, 0, 6, 4);
        if (variant) {
            EXPECT(ret, 0, 2, distance[variant]);
            EXPECT(ret, 0, 3, low_with_scale[variant]);
            EXPECT(ret, 0, 4, 0xffffc001);
            EXPECT(ret, 0, 5, high[variant]);
        } else {
            EXPECT(ret, 0, 2, 0x7ffc0000);
            EXPECT(ret, 0, 4, high[variant]);
        }
        EXPECT(SURFACE_OP_OUT, 0, 0, end);
        break;
    }
    case SURFACE_FACE_MAP: case SURFACE_ALT_MAP: case SURFACE_MAP_CARRY: {
        static const uint32_t face[] = {0, 1, 0xffffffff};
        static const uint32_t alt[] = {31, 44, 0xfffffff6, 44};
        static const uint32_t carry[] = {0x17ffd, 0xfffe8003};
        uint32_t map = (test->fixture == SURFACE_ALT_MAP && variant) ? SURFACE_MAP_ALT : SURFACE_MAP_SUN;
        uint32_t dot = test->fixture == SURFACE_FACE_MAP ? face[variant] :
                       test->fixture == SURFACE_ALT_MAP ? alt[variant] : carry[variant];
        uint32_t ret = test->fixture == SURFACE_FACE_MAP ? SURFACE_FACE_MAP_RET : SURFACE_PLANE_MAP;
        uint32_t outer = test->fixture == SURFACE_FACE_MAP ? 0u - dot : dot;

        EXPECT(map, 0, 1, dot >> 31);
        const struct flat_event *map_event = surface_occurrence(map, 0);
        const struct flat_event *ret_event = surface_occurrence(ret, 0);
        if (map_event) {
            EXPECT(map, 0, 2, (map_event->values[2] & 0xffff0000u) | (uint16_t)dot);
            EXPECT(map, 0, 4, (map_event->values[4] & 0xffff0000u) | (dot >> 16));
        }
        EXPECT(ret, 0, 1, outer >> 31);
        if (ret_event) {
            EXPECT(ret, 0, 2, (ret_event->values[2] & 0xffff0000u) | (uint16_t)outer);
            EXPECT(ret, 0, 4, (ret_event->values[4] & 0xffff0000u) | (outer >> 16));
        }
        if (!surface_stop_at)
            EXPECT(SURFACE_OP_OUT, 0, 0, end);
        break;
    }
    case SURFACE_SHADE_WRAP: case SURFACE_SHADE_AMBIENT: {
        uint16_t sum = test->fixture == SURFACE_SHADE_AMBIENT ? 0xf000 :
                       variant == 0 ? 0xc000 : variant == 1 ? 0x7fff : 0;
        uint16_t light = test->fixture == SURFACE_SHADE_AMBIENT ? 0x2000 :
                         variant == 0 ? 0x8000 : variant == 1 ? 2 : 0;
        uint16_t ambient = r16(side->image + 0x1bb);
        uint16_t range = (uint16_t)(2u * (0x7fffu - ambient));
        uint32_t product = (uint32_t)(uint16_t)(2u * light) * range;
        uint16_t shade = (uint16_t)((product >> 16) + 2u * ambient);
        const struct flat_event *raw = surface_occurrence(SURFACE_SHADE_RETURN, 0);
        const struct flat_event *colour = surface_occurrence(SURFACE_SHADE_COLOUR, 0);

        EXPECT(SURFACE_SHADE_COLOUR, 0, 7, shade);
        EXPECT(SURFACE_OP_OUT, 0, 4, shade);
        if (!raw || !colour) {
            bad = 1;
            break;
        }
        EXPECT(SURFACE_SHADE_RETURN, 0, 1, (raw->values[1] & 0xffff0000u) | light);
        EXPECT(SURFACE_SHADE_RETURN, 0, 2, (raw->values[2] & 0xffff0000u) | sum);
        EXPECT(SURFACE_SHADE_COLOUR, 0, 1, (raw->values[1] & 0xffff0000u) | (uint16_t)product);
        EXPECT(SURFACE_SHADE_COLOUR, 0, 4, (raw->values[4] & 0xffff0000u) | range);
        EXPECT(SURFACE_SHADE_COLOUR, 0, 3, (raw->values[3] & 0xffff0000u) | shade);
        break;
    }
    case SURFACE_SEPARATION:
        EXPECT(SURFACE_PLANE_RETURN, 0, 1, variant);
        EXPECT(SURFACE_PLANE_RETURN, 0, 4, 0u - variant);
        EXPECT(SURFACE_OP_OUT, 0, 0, end);
        break;
    case SURFACE_OVERFLOW: {
        uint32_t ret = variant ? SURFACE_PLANE_SCALED : SURFACE_PLANE_RETURN;

        EXPECT(ret, 0, 1, 1);          /* SF */
        EXPECT(ret, 0, 2, 0);          /* EAX */
        EXPECT(ret, 0, 3, variant ? 32 : 0x80000000); /* ECX */
        EXPECT(ret, 0, 4, variant ? 0x40000000 : 0xc0000000); /* EDX */
        EXPECT(ret, 0, 5, variant ? 0xc0000000 : 0); /* EBX */
        EXPECT(ret, 0, 6, 4);          /* ESI offset */
        EXPECT(SURFACE_OP_OUT, 0, 0, end);
        if (getenv("G3D_SURFACE_OVERFLOW_REPORT")) {
            const struct flat_event *event = surface_occurrence(ret, 0);
            if (event)
                printf("G3D surface overflow %s variant %u: return %08lx SF %lu EAX %08lx ECX %08lx EDX %08lx EBX %08lx ESI offset %lu next PC %u\n",
                       side->name, variant, (unsigned long)ret,
                       (unsigned long)event->values[1], (unsigned long)event->values[2],
                       (unsigned long)event->values[3], (unsigned long)event->values[4],
                       (unsigned long)event->values[5], (unsigned long)event->values[6], end);
        }
        break;
    }
    case SURFACE_ORDINARY_LOOP: {
        unsigned count = surface_loop_count(test);
        int face = test->opcode == 0x1d;
        uint32_t ret = face ? SURFACE_FACE_NEXT_RET : SURFACE_FACET_NEXT_RET;
        uint32_t loop = face ? SURFACE_FACE_LOOP : SURFACE_FACET_LOOP;
        uint32_t target = count == 2 ? (face ? SURFACE_FACE_EXIT : SURFACE_FACET_EXIT) :
                                      (face ? SURFACE_FACE_HEADER : SURFACE_FACET_HEADER);

        EXPECT(ret, 0, 0, 0x12347612);
        EXPECT(loop, 0, 0, count - 1u);
        EXPECT(loop, 0, 1, end);
        EXPECT(loop | SURFACE_AFTER, 0, 0, count - 2u);
        EXPECT(loop | SURFACE_AFTER, 0, 1, end);
        EXPECT(loop | SURFACE_AFTER, 0, 2, target);
        EXPECT(loop | SURFACE_AFTER, 0, 3, 0);
        bad |= surface_occurrence(ret, 1) != NULL || flat_seen.closes != (count == 2);
        break;
    }
    case SURFACE_AWAY: {
        unsigned op = test->opcode;
        uint32_t skip = op == 0x1d ? SURFACE_FACE_SKIP :
                        op == 0x3e ? SURFACE_FACET_SKIP : SURFACE_PLANE_SKIP;

        EXPECT(skip, 0, 0, 0);
        EXPECT(skip, 0, 1, end);
        EXPECT(skip | SURFACE_AFTER, 0, 0, end);
        if (!surface_stop_at)
            EXPECT(SURFACE_OP_OUT, 0, 0, end);
        if (!surface_stop_at) {
            EXPECT(SURFACE_OP_OUT, 0, 4, op == 0x3e ? ((uint32_t)(uintptr_t)(surface_program + end) & 0xffff0000u) : 0);
            EXPECT(SURFACE_OP_OUT, 0, 5, 0);
            EXPECT(SURFACE_OP_OUT, 0, 6, op == 0x3e ? 0 : 0x4812);
            EXPECT(SURFACE_OP_OUT, 0, 7, 1);
        }
        bad |= flat_seen.closes || flat_seen.writes;
        break;
    }
    case SURFACE_MAP_CLOSE: {
        int face = test->opcode == 0x1d;
        unsigned closes = face || variant == 0 || variant == 3;
        uint32_t close = face ? SURFACE_FACE_CLOSE : SURFACE_FACET_CLOSE;

        if (closes) {
            EXPECT(close, 0, 0, end);
            EXPECT(close, 0, 1, 0x6800);
            EXPECT(close, 0, 2, 0);
            EXPECT(close, 0, 4, 0);
        } else {
            bad |= surface_occurrence(close, 0) != NULL;
        }
        EXPECT(SURFACE_OP_OUT, 0, 0, end);
        /* Suppression retains the writer's high EAX half when cleanup clears AX. */
        EXPECT(SURFACE_OP_OUT, 0, 4, face ? (uint32_t)(uintptr_t)global :
               closes ? (uint32_t)(uintptr_t)global & 0xffff0000u : 0x31440000);
        EXPECT(SURFACE_OP_OUT, 0, 5, face && variant ? 0x10000 : 0);
        EXPECT(SURFACE_OP_OUT, 0, 6, face ? 0x00004812 : 0);
        EXPECT(SURFACE_OP_OUT, 0, 7, closes ? 0 : 1);
        bad |= flat_seen.closes != closes || r32(global + 0x3c0) != (closes ? 0x6800 : 0x1234);
        break;
    }
    case SURFACE_PLANE_GATE:
        if (variant == 4)
            EXPECT(SURFACE_PLANE_CX, 0, 1, 0x40000002);
        if (variant == 1) {
            bad |= surface_occurrence(SURFACE_SHADE_RETURN, 0) != NULL ||
                   surface_occurrence(SURFACE_SHADE_COLOUR, 0) != NULL;
        } else {
            EXPECT(SURFACE_SHADE_COLOUR, 0, 7, 0x41b4);
            bad |= surface_occurrence(SURFACE_SHADE_COLOUR, 1) != NULL;
        }
        EXPECT(SURFACE_PLANE_MODE, 0, 1, 0);
        EXPECT(SURFACE_PLANE_MODE | SURFACE_AFTER, 0, 1, variant == 1 ? 2 : 0);
        EXPECT(SURFACE_PLANE_MODE, 0, 2, variant == 1 ? 2 : 0);
        EXPECT(SURFACE_PLANE_MODE, 0, 3, 0x00024000);
        EXPECT(SURFACE_PLANE_MODE, 0, 4, 0x12340003);
        EXPECT(SURFACE_PLANE_MODE, 0, 5, 0);
        EXPECT(SURFACE_PLANE_CLOSE, 0, 0, end);
        EXPECT(SURFACE_PLANE_CLOSE, 0, 5, variant == 1 ? 2 : 0);
        EXPECT(SURFACE_OP_OUT, 0, 3, variant == 1 ? 0x4321 : 0x41b4);
        EXPECT(SURFACE_OP_OUT, 0, 5, 0);
        EXPECT(SURFACE_OP_OUT, 0, 6, 0x4812);
        EXPECT(SURFACE_OP_OUT, 0, 7, 0);
        bad |= flat_seen.closes != 1;
        break;
    case SURFACE_WRAPPER_SEPARATION: {
        unsigned occurrence = variant == 2;

        EXPECT(SURFACE_OP_IN, occurrence, 1, 0x25);
        EXPECT(SURFACE_OP_IN, occurrence, 2, variant == 2 ? 32 : 0);
        EXPECT(SURFACE_PLANE_RETURN, 0, 1, variant != 0);
        EXPECT(SURFACE_PLANE_RETURN, 0, 6, variant == 2 ? 36 : 4);
        EXPECT(SURFACE_OP_OUT, occurrence, 0, end);
        EXPECT(SURFACE_OP_OUT, occurrence, 6, variant == 2 ? 0xffffffe8 : variant ? 18 : 14);
        break;
    }
    case SURFACE_WRAPPER_SHADE: {
        unsigned op = test->opcode;
        uint16_t light = 0, ambient = 0x0123;
        unsigned normal = op == 0x29 || op == 0x68 || op == 0x84;

        EXPECT(SURFACE_OP_IN, 0, 1, op);
        EXPECT(SURFACE_OP_OUT, 0, 0, end);
        if (normal) {
            const struct flat_event *raw = surface_occurrence(SURFACE_SHADE_RETURN, 0);

            light = variant ? 0 : 0x2000;
            if (raw)
                EXPECT(SURFACE_SHADE_RETURN, 0, 1, (raw->values[1] & 0xffff0000u) | light);
            else
                bad = 1;
        }
        if (op == 0x29) {
            uint16_t point_shade = (2u * light * (0x7fffu - ambient) >> 16) + ambient;
            const uint8_t *points = (const void *)(uintptr_t)r32(side->image + 0x12a);

            EXPECT(SURFACE_POINT_SHADE, 0, 1, 16);
            EXPECT(SURFACE_POINT_SHADE, 0, 2, point_shade);
            EXPECT(SURFACE_POINT_SHADE, 0, 3, point_shade);
            EXPECT(SURFACE_POINT_SHADE, 0, 4, 12);
            EXPECT(SURFACE_OP_OUT, 0, 3, 0x789a);
            bad |= r16(points + 16 + 0xe) != point_shade ||
                   surface_occurrence(SURFACE_SHADE_COLOUR, 0) != NULL;
            break;
        }
        if (op == 0x30)
            light = variant ? 0x1fff : 0x2000;
        if (op == 0x69 || op == 0x6b || op == 0x6e) {
            light = variant ? 0x3fff : 0x4000;
            EXPECT(SURFACE_OP_OUT, 0, 4, variant ? 0x80000013 : 0x13);
            EXPECT(SURFACE_OP_OUT, 0, 5, 0);
            EXPECT(SURFACE_OP_OUT, 0, 6, 0x34562bcd);
            EXPECT(SURFACE_OP_OUT, 0, 7, 0x4789);
        }
        uint32_t product = (uint32_t)(2u * light) * (2u * (0x7fffu - ambient));
        uint16_t shade = (uint16_t)((product >> 16) + 2u * ambient);

        EXPECT(SURFACE_SHADE_COLOUR, 0, 7, shade);
        EXPECT(SURFACE_OP_OUT, 0, 3, shade);
        EXPECT(SURFACE_OP_OUT, 0, 4, (op == 0x30 || op == 0x84) ? shade :
               (op == 0x69 || op == 0x6b || op == 0x6e) ? (variant ? 0x80000013 : 0x13) : 0x2468);
        if (op == 0x68)
            EXPECT(SURFACE_OP_OUT, 0, 5, (~(uint32_t)shade >> 8) & 0xe0);
        if (op == 0x2d) {
            EXPECT(SURFACE_OP_OUT, 0, 6, 0xe000);
            EXPECT(SURFACE_OP_OUT, 0, 7, 0x9a5612);
        }
        bad |= surface_occurrence(SURFACE_SHADE_COLOUR, 1) != NULL;
        break;
    }
    case SURFACE_MESH_FACING: {
        unsigned draw = variant < 3;

        EXPECT(SURFACE_MESH_FACING_IN, 0, 1, 4);
        EXPECT(SURFACE_MESH_FACING_OUT, 0, 1, draw);
        EXPECT(SURFACE_MESH_FACING_OUT, 0, 2, 1);
        EXPECT(SURFACE_MESH_FACING_OUT, 0, 3, 1);
        EXPECT(SURFACE_MESH_FACING_OUT, 0, 4, 1);
        EXPECT(SURFACE_MESH_FACING_OUT, 0, 5, variant == 2 ? 0x6800 : 0x1234);
        EXPECT(SURFACE_MESH_FACING_OUT, 0, 6, variant == 1 ? 0x41b4 : 0x789a);
        if (variant == 1 || variant == 4)
            EXPECT(SURFACE_PLANE_RETURN, 0, 1, variant == 4);
        else if (variant == 5)
            EXPECT(SURFACE_PLANE_MAP, 0, 1, 1);
        else
            bad |= surface_occurrence(SURFACE_PLANE_RETURN, 0) != NULL ||
                   surface_occurrence(SURFACE_PLANE_MAP, 0) != NULL;
        if (variant == 1)
            EXPECT(SURFACE_SHADE_COLOUR, 0, 7, 0x41b4);
        else
            bad |= surface_occurrence(SURFACE_SHADE_COLOUR, 0) != NULL;
        EXPECT(SURFACE_OP_OUT, 0, 0, end);
        bad |= flat_seen.closes != draw;
        break;
    }
    default:
        break;
    }
#undef EXPECT
    return bad;
}

static void report_directed_event(const char *lane, const char *name, unsigned variant,
                                 const char *kind, unsigned position, const struct flat_event *event)
{
    printf("G3D %s %s variant %u ours %s event %u phase %08x payload",
           lane, name, variant, kind, position, event->type);
    for (unsigned i = 0; i < 8; i++)
        printf(" %08x", event->values[i]);
    putchar('\n');
}

static int compare_directed_trace(const char *lane, const char *name, unsigned variant,
                                  const struct surface_trace *a, const struct surface_trace *b)
{
    enum { LIMIT = sizeof surface_seen.events / sizeof *surface_seen.events };
    static uint16_t common[LIMIT + 1][LIMIT + 1];
    unsigned i = 0, j = 0;
    int bad = 0, align = 0;

    /* Align the phases before reporting insertions and deletions. Payload
     * changes in the same phase are still reported as checkpoint fields. */
    while (i < a->count || j < b->count) {
        if (i == a->count || j == b->count || a->events[i].type != b->events[j].type) {
            if (!align) {
                for (unsigned x = i; x <= a->count; x++)
                    common[x][b->count] = 0;
                for (unsigned y = j; y <= b->count; y++)
                    common[a->count][y] = 0;
                for (unsigned x = a->count; x-- > i;)
                    for (unsigned y = b->count; y-- > j;)
                        common[x][y] = a->events[x].type == b->events[y].type ?
                            1 + common[x + 1][y + 1] :
                            (common[x + 1][y] > common[x][y + 1] ?
                             common[x + 1][y] : common[x][y + 1]);
                align = 1;
            }
            if (j == b->count || (i < a->count && common[i + 1][j] >= common[i][j + 1])) {
                report_directed_event(lane, name, variant, "missing", i, &a->events[i]);
                i++;
            } else {
                report_directed_event(lane, name, variant, "extra", j, &b->events[j]);
                j++;
            }
            bad = 1;
            continue;
        }
        if (memcmp(&a->events[i], &b->events[j], sizeof a->events[i])) {
            uint32_t type = a->events[i].type;
            unsigned occurrence = 0;
            for (unsigned k = 0; k < i; k++)
                occurrence += a->events[k].type == type;
            for (unsigned k = 0; k < 8; k++)
                if (a->events[i].values[k] != b->events[j].values[k])
                    printf("G3D %s %s variant %u ours checkpoint %08x occurrence %u field %u: %08x != %08x\n",
                           lane, name, variant, type, occurrence, k,
                           a->events[i].values[k], b->events[j].values[k]);
            bad = 1;
        }
        i++;
        j++;
    }
    return bad;
}

static unsigned check_surfaces(unsigned *faults, const char *focus)
{
    static uint8_t image[2][IMAGE_SIZE], globals[GLOBAL_SIZE], saved_points[0x5000];
    static uint8_t output_points[sizeof saved_points], saved_tile[0x4010];
    flat_observer_fn *observer = ours_coff_symbol("_g3dsfb");
    flat_observer_fn *clip_observer = ours_coff_symbol("_g3dflb");
    shaded_facet_observer *count_observer = ours_coff_symbol("_g3dshb");
    void *handler = NULL, *clip_handler = NULL;
    enum { WIDE_PROGRAM = 0x11000 };
    static uint8_t code[WIDE_PROGRAM];
    uint8_t *guard = VirtualAlloc(NULL, 0x215000, MEM_RESERVE, PAGE_NOACCESS);
    unsigned cases = 0, differs = 0;
    if (!guard || !VirtualAlloc(guard + 0x1000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x100000, sizeof saved_points, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x201000, 0x1000, MEM_COMMIT, PAGE_READWRITE) ||
        !VirtualAlloc(guard + 0x202000, WIDE_PROGRAM, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    uint8_t *points = guard + 0x100000 + 0x1000 + 0x80;
    uint8_t *program_limit = guard + 0x202000 + WIDE_PROGRAM;
    uint8_t *tile = VirtualAlloc(NULL, 0x7000, MEM_RESERVE, PAGE_NOACCESS);
    if (!tile || !VirtualAlloc(tile + 0x1000, 0x5000, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    tile += 0x6000 - sizeof saved_tile;
    if (observer) {
        if (!clip_observer || !(handler = AddVectoredExceptionHandler(1, surface_breakpoint)) ||
            !(clip_handler = AddVectoredExceptionHandler(1, flat_breakpoint)))
            exit(2);
        surface_trap_page(surface_traps, sizeof surface_traps / sizeof *surface_traps, 1);
        surface_trap_page(flat_traps, sizeof flat_traps / sizeof *flat_traps, 1);
        bind_flat_registers();
        *observer = surface_observer;
        *clip_observer = flat_observer;
        SET_SLOT(hg2d, 0x40, flat_close_entry);
        SET_SLOT(hg2d, 0x44, flat_vertex_entry);
        flat_vector = &surface_flat;
    }
    surface_bound_face = focus && !strcmp(focus, "face-skip");
    surface_bound_separation = focus && !strcmp(focus, "plane-distance");
    if (count_observer)
        *count_observer = surface_shaded_count;
    const struct surface_case *table = mesh_lane ? mesh_cases : surface_cases;
    const unsigned table_size = mesh_lane ? sizeof mesh_cases / sizeof *mesh_cases : sizeof surface_cases / sizeof *surface_cases;
    const char *lane = mesh_lane ? "mesh" : "surface";
    for (unsigned i = 0; i < table_size; i++) {
        const struct surface_case *test = table + i;
        int case_bad = 0;
        if (mesh_lane && focus && strcmp(focus, test->name))
            continue;
        if ((surface_bound_face && (test->fixture != SURFACE_AWAY || test->opcode != 0x1d)) ||
            (surface_bound_separation && test->fixture != SURFACE_SEPARATION))
            continue;
        surface_track_loop = test->fixture == SURFACE_ORDINARY_LOOP;
        surface_bounded_loop = surface_track_loop && surface_loop_count(test) < 2;
        if (surface_bounded_loop && !observer)
            continue;
        cases++;
        for (unsigned variant = 0; variant < test->variants; variant++) {
            struct textured_vector texture = {test->name, 0, 0, {{0}}};
            unsigned wrapped_facet = test->fixture == SURFACE_FACET && variant == 3;
            unsigned code_size = test->fixture == SURFACE_AWAY || wrapped_facet || mesh_wide_case(test, variant) ? WIDE_PROGRAM : 128;
            uint8_t *program = program_limit - code_size;
            memset(code, 0, code_size);
            unsigned end = surface_program_bytes(test, variant, code, &texture);
            if (test->fixture == SURFACE_MESH_BYTES && mesh_odd)
                program -= 1;
            if (test->fixture == SURFACE_MESH_BYTES && code_size == 128)
                program -= mesh_shift;
            surface_bound_odd = test->fixture == SURFACE_MESH_BYTES && mesh_odd;
            surface_facet_vertex_end = test->fixture == SURFACE_FACET ? (wrapped_facet ? 32 + 18 : 18) : 0;
            unsigned marker = test->fixture == SURFACE_LINE_MAP && variant == 0 ? 0 : FLAT_MARKER;
            unsigned final_pc = end + (marker ? 8 : 2);
            unsigned pair_faults = 0;
            if (marker) {
                w16(code + end, 0x8f);
                w32(code + end + 2, marker);
                w16(code + end + 6, 0);
            }
            code[code_size - 1] = FLAT_CANARY;
            surface_program = program;
            surface_program_size = test->fixture == SURFACE_WRAPPER_SEPARATION || wrapped_facet ?
                                   code_size : final_pc;
            for (unsigned j = 0; j < 2; j++) {
                struct side *side = j ? &ours : &retail;
                unsigned long repairs_before = cover_divfix;
                memset(guard + 0x100000, FLAT_CANARY, sizeof saved_points);
                memset(guard + 0x1000, FLAT_CANARY, 0x1000);
                memset(guard + 0x201000, FLAT_CANARY, 0x1000);
                memset(tile, FLAT_CANARY, sizeof saved_tile);
                memcpy(program, code, code_size);
                surface_seed(side, test, variant, &texture, points, tile);
                memcpy(saved_points, guard + 0x100000, sizeof saved_points);
                uint32_t decoys[] = {fnv(guard + 0x1000, 0x1000), fnv(guard + 0x201000, 0x1000)};
                memset(&surface_seen, 0, sizeof surface_seen);
                memset(&flat_seen, 0, sizeof flat_seen);
                surface_track_part2 = test->fixture >= SURFACE_OVERFLOW;
                surface_track_alias = test->fixture == SURFACE_ALIAS;
                surface_track_texture = test->fixture == SURFACE_TEXTURE;
                surface_track_tagged_close = test->fixture == SURFACE_COUNT && variant == 2;
                surface_track_plane_cx = test->fixture == SURFACE_PLANE_GATE && variant == 4;
                surface_track_exits = test->fixture == SURFACE_AWAY || test->fixture == SURFACE_MAP_CLOSE ||
                                      test->fixture == SURFACE_PLANE_GATE ||
                                      (test->fixture == SURFACE_FACE_SCALE && variant == 5);
                surface_track_opcode = flat_close_start = flat_load_pending = flat_retail_repairs = 0;
                surface_stopped = surface_stop_at = 0;
                surface_header_sp = 0;
                surface_writer_tag = surface_track_loop ? 0x12340000 : 0;
                if (test->fixture == SURFACE_MAP_CLOSE && test->opcode == 0x3e) {
                    static const uint32_t markers[] = {0, 1, 0x10000, 0};
                    surface_writer_marker_at = 2;
                    surface_writer_marker = markers[variant];
                }
                call_directed(side, 0x1c, 1, (uint32_t)(uintptr_t)program);
                surface_writer_tag = surface_writer_marker_at = 0;
                int shaded_point = test->fixture == SURFACE_WRAPPER_SHADE && test->opcode == 0x29;
                int writable_points = test->fixture == SURFACE_GRID || test->fixture == SURFACE_STRIP || shaded_point;
                if (shaded_point)
                    memcpy(saved_points + (points - (guard + 0x100000)) + 16, points + 16, 16);
                if (faulted || (!surface_stopped && !surface_stop_at && esp_after != saved_esp) || surface_pending || flat_pending ||
                    surface_seen.overflow || flat_seen.overflow ||
                    (!(test->fixture == SURFACE_MESH_BYTES && mesh_free_pc) && memcmp(program, code, code_size)) ||
                    ((!writable_points || shaded_point) &&
                     memcmp(saved_points, guard + 0x100000, sizeof saved_points)) ||
                    decoys[0] != fnv(guard + 0x1000, 0x1000) || decoys[1] != fnv(guard + 0x201000, 0x1000) ||
                    window_rec[0x7f] != FLAT_CANARY || window_rec[0x81] != FLAT_CANARY ||
                    tile[7] != FLAT_CANARY || tile[sizeof saved_tile - 1] != FLAT_CANARY) {
                    printf("G3D %s %s variant %u %s fault or guard (fault %u, ESP delta %ld)\n",
                           lane, test->name, variant, side->name, faulted,
                           (long)(int32_t)(esp_after - saved_esp));
                    pair_faults++;
                    break;
                }
                uint32_t pc = r32(side->image + 0x126) - (uint32_t)(uintptr_t)program;
                uint32_t actual_marker = r32(global + 0x1298);
                int bad = surface_stop_at == SHADED_COUNT_BRANCH || surface_stopped != surface_bounded_loop ||
                          (!(test->fixture == SURFACE_MESH_BYTES && mesh_free_pc) &&
                           pc != (surface_stopped ? 2 : surface_stop_at ? end : final_pc)) ||
                          actual_marker != (surface_stopped || surface_stop_at ? 0 : marker);
                if (observer) {
                    bad |= surface_witness(test, side, variant, end);
                    if (flat_seen.invalid || cover_divfix - repairs_before != flat_retail_repairs)
                        printf("G3D %s %s %s clip accounting differ: invalid %u, repairs %lu, clip repairs %u\n",
                               lane, test->name, side->name, flat_seen.invalid,
                               cover_divfix - repairs_before, flat_retail_repairs);
                    bad |= flat_seen.invalid || cover_divfix - repairs_before != flat_retail_repairs;
                }
                memcpy(image[j], side->image, IMAGE_SIZE);
                memset(image[j] + LINKAGE + 4, 0, LINKAGE_END - LINKAGE - 4);
                if (!j) {
                    memcpy(globals, global, sizeof globals);
                    memcpy(saved_tile, tile, sizeof saved_tile);
                    if (writable_points)
                        memcpy(output_points, guard + 0x100000, sizeof output_points);
                    surface_reference = surface_seen;
                    flat_reference = flat_seen;
                } else {
                    if (writable_points)
                        bad |= memcmp(output_points, guard + 0x100000, sizeof output_points) != 0;
                    unsigned offset = pair_differs(image[0], image[1], IMAGE_SIZE);
                    if (offset < IMAGE_SIZE) {
                        printf("G3D %s %s image +%#x: %02x != %02x\n",
                               lane, test->name, offset, image[0][offset], image[1][offset]);
                        bad = 1;
                    }
                    bad |= pair_differs(globals, global, sizeof globals) != sizeof globals ||
                           memcmp(saved_tile, tile, sizeof saved_tile) ||
                           retail.length != ours.length || matching_length() != retail.length;
                    if (observer) {
                        bad |= compare_directed_trace("surface", test->name, variant, &surface_reference, &surface_seen);
                        if (memcmp(&flat_reference, &flat_seen, sizeof flat_seen)) {
                            flat_report(test->name);
                            bad = 1;
                        }
                    }
                }
                if (mesh_lane && test->fixture == SURFACE_MESH_BYTES) {
                    /* Rewritten program bytes (0x38 compiles in place), compared retail against ours. */
                    static uint32_t rewritten[2];
                    uint32_t bytes = fnv(program, code_size == 128 ? 128 : 64);

                    rewritten[j] = bytes;
                    if (j)
                        bad |= rewritten[0] != rewritten[1];
                    /* Per-case budgets: bridge events and recorded checkpoints stay bounded. */
                    if (flat_seen.writes + flat_seen.closes > 64 || surface_seen.count > 256) {
                        printf("G3D mesh %s variant %u %s budget exceeded (bridge %u, events %u)\n", test->name,
                               variant, side->name, flat_seen.writes + flat_seen.closes, surface_seen.count);
                        bad = 1;
                    }
                    if (mesh_is(test->name, "mesh-fan-unmarked")) {
                        printf("G3D mesh %s variant %u %s: characterization events %u writes %u closes %u pc %u bytes %08x\n",
                               test->name, variant, side->name, surface_seen.count, flat_seen.writes,
                               flat_seen.closes, pc, bytes);
                        continue;
                    }
                    printf("G3D %s %s variant %u %s: events %u writes %u closes %u pc %u marker %08x bytes %08x %s\n",
                           lane, test->name, variant, side->name, surface_seen.count, flat_seen.writes,
                           flat_seen.closes, pc, actual_marker, bytes, bad ? "DIFF" : "PASS");
                    if (bad && side->length)
                        printf("  imports: %.*s\n", (int)side->length, side->transcript);
                    case_bad |= bad;
                    continue;
                }
                printf("G3D %s %s variant %u %s: events %u writes %u closes %u pc %u marker %08x %s\n",
                       lane, test->name, variant, side->name, surface_seen.count, flat_seen.writes,
                       flat_seen.closes, pc, actual_marker, bad ? "DIFF" : "PASS");
                if (bad && side->length)
                    printf("  imports: %.*s\n", (int)side->length, side->transcript);
                case_bad |= bad;
            }
            *faults += pair_faults;
            if (pair_faults)
                break;
        }
        differs += !!case_bad;
        if (*faults)
            break;
    }
    if (count_observer)
        *count_observer = NULL;
    if (observer) {
        SET_SLOT(hg2d, 0x40, w_polygon);
        SET_SLOT(hg2d, 0x44, w_vertex);
        *observer = *clip_observer = NULL;
        surface_trap_page(flat_traps, sizeof flat_traps / sizeof *flat_traps, 0);
        surface_trap_page(surface_traps, sizeof surface_traps / sizeof *surface_traps, 0);
        RemoveVectoredExceptionHandler(clip_handler);
        RemoveVectoredExceptionHandler(handler);
    }
    VirtualFree(tile - (0x6000 - sizeof saved_tile), 0, MEM_RELEASE);
    VirtualFree(guard, 0, MEM_RELEASE);
    printf("G3D %s directed: %u cases, %u differ, %u faults\n", lane, cases, differs, *faults);
    return differs;
}

/* +0x64 on directed programs.  Vectors override one opcode's (base, offset, multiplier) metadata in the data
 * image (restored after each) and call the Linkage slot directly: signed metadata, the unsigned count word,
 * grid-product wrap, an invalid opcode that must keep EDX, and a zero multiplier that must not read an
 * inaccessible count word. */
static unsigned check_next_lengths(unsigned *faults)
{
    static const struct { const char *name; unsigned op, base, offset, multiplier, override;
                          uint16_t count, grid0, grid1; int guarded; } v[] = {
        {"count-8002", 0x90, 0, 0, 0, 0, 0x8002, 0, 0, 0},
        {"grid-wrap-3fff", 0x15, 0, 0, 0, 0, 0, 0xffff, 0x3fff, 0},
        {"grid-wrap-ffff", 0x15, 0, 0, 0, 0, 0, 0xffff, 0xffff, 0},
        {"grid-1-2", 0x15, 0, 0, 0, 0, 0, 1, 2, 0},
        {"grid-large", 0x15, 0, 0, 0, 0, 0, 0xff, 0x1ff, 0},
        {"top-opcode-93", 0x93, 0, 0, 0, 0, 0, 0, 0, 0},
        {"invalid-190", 0x190, 0, 0, 0, 0, 0, 0, 0, 0},
        {"invalid-ffff", 0xffff, 0, 0, 0, 0, 0, 0, 0, 0},
        {"fixed-2-2-1-count4", 0x02, (uint16_t)-2, 2, 1, 1, 4, 0, 0, 0},
        {"neg-offset-8-n2-1", 0x02, 8, (unsigned)-2, 1, 1, 3, 0, 0, 0},
        {"neg-mult-8-2-n1", 0x02, 8, 2, (unsigned)-1, 1, 3, 0, 0, 0},
        {"zero-mult-no-read", 0x02, (uint16_t)-2, 2, 0, 1, 0, 0, 0, 1},
    };
    unsigned differs = 0, cases = 0;
    uint8_t *page = VirtualAlloc(NULL, 0x2000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    DWORD old;

    if (!page || !VirtualProtect(page + 0x1000, 0x1000, PAGE_NOACCESS, &old))
        exit(2);
    for (unsigned i = 0; i < sizeof v / sizeof *v; i++) {
        uint32_t result[2][7], esp_delta[2];
        unsigned bad = 0, fault = 0;
        uint8_t *at = v[i].guarded ? page + 0x1000 - 2 : page + 0x40;

        memset(page, 0xa5, 0x1000);
        if (v[i].op < 0x190) {
            w16(at, v[i].op);
            if (v[i].op == 0x15) { w16(at + 2, v[i].grid0); w16(at + 4, v[i].grid1); }
            else if (!v[i].guarded) { w16(at + 2, v[i].count); w16(at - 2, v[i].count); }
        } else {
            w16(at, v[i].op);
        }
        for (unsigned j = 0; j < 2; j++) {
            struct side *side = j ? &ours : &retail;
            uint8_t *meta = side->image + 0x4224 + 8 * (v[i].op < 0x94 ? v[i].op : 0);
            uint32_t saved[2] = { r32(meta), r32(meta + 4) };

            if (v[i].override)
                w32(meta, (uint16_t)v[i].base | (v[i].offset & 0xff) << 16 | (v[i].multiplier & 0xff) << 24);
            call_directed(side, 0x64, 1, (uint32_t)(uintptr_t)at);
            w32(meta, saved[0]); w32(meta + 4, saved[1]);
            memcpy(result[j], regs_out, sizeof result[j]);
            esp_delta[j] = esp_after - saved_esp;
            fault |= faulted || esp_after != saved_esp;
            if (j == 1 && memcmp(result[0], result[1], sizeof result[0]))
                bad = 1;
            printf("G3D mesh next-lengths %s %s: eax %08x ecx %08x edx %08x esp %d %s\n", v[i].name,
                   side->name, result[j][0] ? result[j][0] - (uint32_t)(uintptr_t)at : 0, result[j][2],
                   result[j][3], (int)esp_delta[j], j && (bad || fault) ? "DIFF" : "PASS");
        }
        cases++;
        differs += bad;
        *faults += fault;
    }
    VirtualFree(page, 0, MEM_RELEASE);
    printf("G3D mesh next-lengths directed: %u cases, %u differ, %u faults\n", cases, differs, *faults);
    return differs;
}

static unsigned check_mesh(unsigned *faults, const char *focus)
{
    unsigned differs, known = !focus || !strcmp(focus, "next-lengths");

    for (unsigned i = 0; focus && i < sizeof mesh_cases / sizeof *mesh_cases; i++)
        known |= !strcmp(focus, mesh_cases[i].name);
    if (!known) {                       /* an unknown focus is a harness error, not a clean zero-case run */
        printf("g3ddiff mesh focus %s: unknown case\n", focus);
        ++*faults;
        return 0;
    }
    mesh_lane = 1;
    differs = check_surfaces(faults, focus);
    mesh_lane = 0;
    if (!focus || !strcmp(focus, "next-lengths"))
        differs += check_next_lengths(faults);
    return differs;
}

/* The line, point and row variants use the same CD image on both frozen trees. */
enum line_fixture {
    STREAM_SLOT, STREAM_MAP, STREAM_CHAIN, INDEX_SIGNS, INDEX_OVERLAP, INDEX_REJECT,
    LINE_PLANES, LINE_FIVE, LINE_TEN, LINE_RAW, LINE_PAIR,
    POINT_CONE, POINT_DEPTH, POINT_HIGHLIGHT, VALUE_TEXT, ROW_STEP, ROW_TABLE,
    ROW_HIGHLIGHT, ROW_MASK
};

static const struct line_case {
    const char *name;
    enum line_fixture fixture;
    unsigned variants;
} line_cases[] = {
    {"stream-slot", STREAM_SLOT, 2},
    {"stream-map-word", STREAM_MAP, 3},
    {"stream-cache-chain", STREAM_CHAIN, 3},
    {"index-exchange-signs", INDEX_SIGNS, 2},
    {"index-overlap", INDEX_OVERLAP, 2},
    {"index-common-reject", INDEX_REJECT, 2},
    {"line-planes", LINE_PLANES, 10},
    {"line-budget-five", LINE_FIVE, 2},
    {"line-budget-ten", LINE_TEN, 2},
    {"line-raw", LINE_RAW, 2},
    {"line-projected-pair", LINE_PAIR, 4},
    {"point-cone-edges", POINT_CONE, 9},
    {"point-depth-repair", POINT_DEPTH, 3},
    {"point-highlight-word", POINT_HIGHLIGHT, 3},
    {"value-text-gates", VALUE_TEXT, 6},
    {"row-step-width", ROW_STEP, 3},
    {"row-table-wrap", ROW_TABLE, 2},
    {"row-highlight", ROW_HIGHLIGHT, 2},
    {"row-mask-tail", ROW_MASK, 2},
};

/* Each pair names a CD instruction address and the corresponding phase.
 * A store phase uses its successor address to sample the committed value. */
#define LINE_TRAP(at) {at, 0, 0, 0, 0}
static struct flat_trap line_traps[] = {
    LINE_TRAP(0x206e37f6), LINE_TRAP(0x206e3892), LINE_TRAP(0x206e122c),
    LINE_TRAP(0x206e1245), LINE_TRAP(0x206e1261), LINE_TRAP(0x206e127b),
    LINE_TRAP(0x206e3888), LINE_TRAP(0x206e38c3),
    LINE_TRAP(0x206e38f4), LINE_TRAP(0x206e38fe), LINE_TRAP(0x206e3903),
    LINE_TRAP(0x206e3ae9), LINE_TRAP(0x206e3b29), LINE_TRAP(0x206e3b4b),
    LINE_TRAP(0x206e3b2f), LINE_TRAP(0x206e3b35), LINE_TRAP(0x206e3b3b),
    LINE_TRAP(0x206e3b51), LINE_TRAP(0x206e3b57), LINE_TRAP(0x206e3b5d),
    LINE_TRAP(0x206e3b72), LINE_TRAP(0x206e3b80),
    LINE_TRAP(0x206e16a2), LINE_TRAP(0x206e16e7), LINE_TRAP(0x206e170a),
    LINE_TRAP(0x206e1732), LINE_TRAP(0x206e173a), LINE_TRAP(0x206e21c7),
    LINE_TRAP(0x206e2206), LINE_TRAP(0x206e18ee), LINE_TRAP(0x206e1934),
    LINE_TRAP(0x206e1978), LINE_TRAP(0x206e19be), LINE_TRAP(0x206e2335),
    LINE_TRAP(0x206e2347), LINE_TRAP(0x206e2370), LINE_TRAP(0x206e2396),
    LINE_TRAP(0x206e2398), LINE_TRAP(0x206e23c7), LINE_TRAP(0x206e23f1),
    LINE_TRAP(0x206e23fa), LINE_TRAP(0x206e2400),
    LINE_TRAP(0x206e2432), LINE_TRAP(0x206e2435), LINE_TRAP(0x206e25f0),
    LINE_TRAP(0x206e2452), LINE_TRAP(0x206e245f),
    LINE_TRAP(0x206e2485), LINE_TRAP(0x206e248e), LINE_TRAP(0x206e24b5), LINE_TRAP(0x206e24be),
    LINE_TRAP(0x206e24d7), LINE_TRAP(0x206e24ef), LINE_TRAP(0x206e250a),
    LINE_TRAP(0x206e253f), LINE_TRAP(0x206e2542),
    LINE_TRAP(0x206e3f9f), LINE_TRAP(0x206e3ff8), LINE_TRAP(0x206e4049),
    LINE_TRAP(0x206e406e), LINE_TRAP(0x206e40a3), LINE_TRAP(0x206e3f58),
    LINE_TRAP(0x206e3f6e), LINE_TRAP(0x206e3f7d),
    LINE_TRAP(0x206e45e6), LINE_TRAP(0x206e462c), LINE_TRAP(0x206e4639),
    LINE_TRAP(0x206e4656), LINE_TRAP(0x206e465f), LINE_TRAP(0x206e4686), LINE_TRAP(0x206e468f),
    LINE_TRAP(0x206e46c1), LINE_TRAP(0x206e4706), LINE_TRAP(0x206e4709),
};
#undef LINE_TRAP

static struct flat_trap *line_pending;
struct line_workspace {
    struct surface_trace seen, reference;
    uint8_t images[2][IMAGE_SIZE];
    uint8_t globals[GLOBAL_SIZE];
    uint8_t window[sizeof window_rec];
    uint8_t tables[3][0x4000];
    uint8_t row_table[0x11000];
    enum line_fixture fixture;
    unsigned row_interior;
};

/* Keep the line lane's large buffers out of the PE image. Its static
 * footprint would move the inherited corpus's Win32 arena and programs. */
static struct line_workspace *line_workspace;
static uint8_t *line_program;
static uint8_t *line_table, *row_table;
static unsigned line_draws;

static void line_record(uint32_t stage, const uint32_t regs[7], int hardware)
{
    const uint8_t *im = cur->image;
    uint32_t pc = r32(im + 0x126) - (uint32_t)(uintptr_t)line_program;

    int point_row = (stage >= 0x206e2452 && stage <= 0x206e2542) ||
                    (stage >= 0x206e3ef0 && stage <= 0x206e40a3) ||
                    (stage >= 0x206e45e6 && stage <= 0x206e4709);

    if (stage != 0x206e25f0 && point_row != (line_workspace->fixture >= POINT_CONE))
        return;
    /* The long wrapped-table case compares every destination and its
     * canaries. Sample the first two steps to keep the trace bounded. */
    if (stage == 0x206e40a3 && line_workspace->fixture == ROW_TABLE &&
        line_workspace->row_interior++ >= 2)
        return;
    if (line_workspace->seen.count == sizeof line_workspace->seen.events / sizeof *line_workspace->seen.events) {
        line_workspace->seen.overflow = 1;
        return;
    }
    struct flat_event *event = &line_workspace->seen.events[line_workspace->seen.count++];
    uint32_t *v = event->values;
    event->type = stage;
    v[0] = pc;
    switch (stage) {
    case 0x206e37f0: case 0x206e388c: case 0x206e122c:
    case 0x206e123f: case 0x206e125b: case 0x206e127b:
        v[1] = im[0x156];
        v[2] = regs[3] - (uint32_t)(uintptr_t)line_program;
        if (stage == 0x206e127b) {
            v[3] = regs[6];
            v[4] = regs[5];
            v[5] = regs[2];
        }
        break;
    case 0x206e3888:
        for (unsigned axis = 0; axis < 3; axis++)
            v[1 + axis] = r32(im + 0xe4 + 4 * axis);
        v[4] = im[0x11f] | (uint32_t)im[0x120] << 8;
        v[5] = r16(im + 0x46ca);
        v[6] = regs[0];
        v[7] = regs[4] - (uint32_t)(uintptr_t)line_table;
        break;
    case 0x206e38c3: case 0x206e38f4:
        for (unsigned axis = 0; axis < 3; axis++)
            v[1 + axis] = r32(im + 0xc0 + 4 * axis);
        v[4] = im[0x11c] | (uint32_t)im[0x120] << 8;
        break;
    case 0x206e38fe:
        for (unsigned axis = 0; axis < 3; axis++) {
            v[1 + axis] = r32(im + 0xcc + 4 * axis);
            v[4 + axis] = r32(im + 0xd8 + 4 * axis);
        }
        v[7] = regs[0];
        break;
    case 0x206e3ae9:
        v[1] = regs[0];
        v[2] = regs[3];
        v[3] = r16(im + 0x46ca);
        break;
    case 0x206e3b29: case 0x206e3b4b: {
        /* CD's ESI is the slot address. The rebuilt model has produced the same address in EAX (A) and
         * EBX (B) by this point, so read those rather than a register assigned for the sample. */
        uint32_t slot = hardware ? regs[4] : regs[stage == 0x206e3b29 ? 0 : 3];
        v[1] = as_offset(cur, slot);
        if (v[1] == slot)
            v[1] -= (uint32_t)(uintptr_t)line_table;
        break;
    }
    case 0x206e3b2f: case 0x206e3b35: case 0x206e3b3b:
    case 0x206e3b51: case 0x206e3b57: case 0x206e3b5d:
    case 0x206e3b72: case 0x206e3b80:
        for (unsigned axis = 0; axis < 6; axis++)
            v[1 + axis] = r32(im + 0xc0 + 4 * axis);
        v[7] = im[0x120] | (uint32_t)im[0x11c] << 8 | (uint32_t)im[0x11e] << 16;
        break;
    case 0x206e16a2:
        v[1] = regs[1];
        v[2] = im[0x11c] | (uint32_t)im[0x11e] << 8;
        break;
    case 0x206e16e7: case 0x206e170a: case 0x206e1732: case 0x206e173a:
    case 0x206e21c7: case 0x206e2206:
    case 0x206e18ee: case 0x206e1934: case 0x206e1978: case 0x206e19be:
        for (unsigned axis = 0; axis < 6; axis++)
            v[1 + axis] = r32(im + 0xc0 + 4 * axis);
        v[7] = im[0x167] | (uint32_t)im[0x11c] << 8 | (uint32_t)im[0x11e] << 16;
        break;
    case 0x206e2370: case 0x206e2396: case 0x206e23c7: case 0x206e23f1:
        v[1] = regs[0] - regs[6];
        v[2] = regs[2];
        v[3] = regs[6];
        v[4] = regs[0];
        v[5] = regs[1];
        v[6] = regs[3];
        v[7] = im[0x120];
        break;
    case 0x206e23f4: case 0x206e23fa:
        v[1] = r32(im + 0x2e6);
        v[2] = r32(im + 0x2ea);
        v[3] = im[0x120];
        break;
    case 0x206e2432: case 0x206e2435:
        v[1] = regs[3] - (uint32_t)(uintptr_t)window_rec;
        v[2] = regs[1];
        v[3] = regs[2];
        v[4] = regs[4];
        v[5] = regs[5];
        v[6] = regs[6];
        v[7] = regs[0] == (uint32_t)(uintptr_t)(hardware || stage == 0x206e2435 ?
                                                 hg2d : global);
        line_draws += stage == 0x206e2432;
        break;
    case 0x206e2452: case 0x206e245f: case 0x206e462c: case 0x206e4639:
        v[1] = regs[0];
        v[2] = regs[2];
        v[3] = regs[3];
        v[4] = regs[1];
        v[5] = regs[6];
        break;
    case 0x206e2485: case 0x206e248e: case 0x206e24b5: case 0x206e24be:
    case 0x206e4656: case 0x206e465f: case 0x206e4686: case 0x206e468f:
        v[1] = r32(im + 0x2f6);
        v[2] = r32(im + 0x2f2);
        break;
    case 0x206e24d7: case 0x206e24ef:
        v[1] = regs[3];
        v[2] = regs[1];
        v[3] = r16(im + 0x4200);
        v[4] = r16(im + 0x41fe);
        v[5] = r16(global + 0x1286);
        v[6] = r32(global + 0x2ec);
        v[7] = r16(global + 0x1206);
        break;
    case 0x206e250a: case 0x206e46c1:
        v[1] = regs[0];
        v[2] = regs[2];
        v[3] = regs[3];
        v[4] = r32(im + 0xc8);
        break;
    case 0x206e253f: case 0x206e4706:
        v[1] = regs[5] - (uint32_t)(uintptr_t)window_rec;
        v[2] = regs[3];
        v[3] = regs[1];
        v[4] = regs[4];
        v[5] = regs[2];
        v[6] = stage == 0x206e253f ? regs[6] : r16(im + 0x46d8);
        v[7] = stage == 0x206e253f ? 0 : r32(im + 0x46d4) - (uint32_t)(uintptr_t)global;
        if (stage == 0x206e4706 && v[7] >= sizeof global)
            v[7] = as_offset(cur, r32(im + 0x46d4)) | 0x80000000u;
        line_draws++;
        break;
    case 0x206e2542: case 0x206e4709:
        v[1] = regs[0];
        v[2] = regs[1];
        v[3] = regs[2];
        break;
    case 0x206e45e6:
        v[1] = r32(im + 0x46d4) - (uint32_t)(uintptr_t)global;
        if (v[1] >= sizeof global)
            v[1] = as_offset(cur, r32(im + 0x46d4)) | 0x80000000u;
        v[2] = r16(im + 0x46d8);
        v[3] = r32((const uint8_t *)(uintptr_t)r32(im + 0x46d4));
        break;
    case 0x206e3f9f:
        /* The rebuilt sample follows both decodes inside row_ends, so its ESI is 12 past CD's call-site ESI. */
        v[1] = regs[3] - (uint32_t)(uintptr_t)row_table;
        v[2] = regs[5] - (uint32_t)(uintptr_t)row_table;
        v[3] = regs[4] - (hardware ? 0 : 12) - (uint32_t)(uintptr_t)line_program;
        v[4] = regs[1];
        break;
    case 0x206e3ff8:
        v[1] = as_offset(cur, regs[3]);
        v[2] = as_offset(cur, regs[5]);
        if (v[1] == regs[3])
            v[1] -= (uint32_t)(uintptr_t)row_table;
        if (v[2] == regs[5])
            v[2] -= (uint32_t)(uintptr_t)row_table;
        v[3] = regs[4] - (uint32_t)(uintptr_t)line_program;
        v[4] = regs[1];
        break;
    case 0x206e4049: case 0x206e406e:
        v[1] = regs[1];
        v[2] = regs[0];
        v[3] = regs[2];
        v[4] = r32(im + 0xf8);
        v[5] = r32(im + 0xfc);
        v[6] = r32(im + 0x100);
        break;
    case 0x206e40a3:
        v[1] = regs[0];
        v[2] = regs[3];
        v[3] = regs[2];
        break;
    case 0x206e3f58:
        v[1] = regs[4] - (uint32_t)(uintptr_t)line_program;
        v[2] = regs[0] & 0xff;
        v[3] = regs[1];
        v[4] = r32(im + 0xc4);
        break;
    case 0x206e3f6e:
        v[1] = regs[3];
        v[2] = regs[4] - (uint32_t)(uintptr_t)line_program;
        v[3] = regs[1];
        break;
    case 0x206e3f7d:
        v[1] = regs[3];
        v[2] = regs[0] - (uint32_t)(uintptr_t)line_program;
        v[3] = regs[1];
        break;
    case 0x206e25f0: case 0x206e3903: case 0x206e2335: case 0x206e2347: case 0x206e2398:
        v[1] = im[0x120];
        v[2] = im[0x11d];
        break;
    }
}

static void line_observer(uint32_t stage)
{
    uint32_t regs[7];
    for (unsigned i = 0; i < 7; i++)
        regs[i] = *flat_regs[i];
    line_record(stage, regs, 0);
}

static LONG WINAPI line_breakpoint(EXCEPTION_POINTERS *exception)
{
    CONTEXT *c = exception->ContextRecord;
    DWORD code = exception->ExceptionRecord->ExceptionCode;
    uint32_t at = (uint32_t)(uintptr_t)exception->ExceptionRecord->ExceptionAddress;

    if (!in_g3d || cur != &retail)
        return EXCEPTION_CONTINUE_SEARCH;
    if (code == EXCEPTION_SINGLE_STEP && line_pending) {
        *(uint8_t *)(uintptr_t)line_pending->address = 0xcc;
        line_pending = NULL;
        c->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_BREAKPOINT)
        return EXCEPTION_CONTINUE_SEARCH;
    for (unsigned i = 0; i < sizeof line_traps / sizeof *line_traps; i++) {
        struct flat_trap *trap = &line_traps[i];
        if (trap->address != at)
            continue;
        uint32_t phase = at;
        switch (at) {
        case 0x206e37f6: phase = 0x206e37f0; break;
        case 0x206e3892: phase = 0x206e388c; break;
        case 0x206e1245: phase = 0x206e123f; break;
        case 0x206e1261: phase = 0x206e125b; break;
        case 0x206e23fa: phase = 0x206e23f4; break;
        case 0x206e2400: phase = 0x206e23fa; break;
        }
        const uint32_t regs[] = {c->Eax, c->Ecx, c->Edx, c->Ebx, c->Esi, c->Edi, c->Ebp};
        line_record(phase, regs, 1);
        *(uint8_t *)(uintptr_t)at = trap->original;
        line_pending = trap;
        c->Eip = at;
        c->EFlags |= 0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static unsigned line_program_bytes(const struct line_case *test, unsigned variant, uint8_t *code)
{
    switch (test->fixture) {
    case STREAM_SLOT:
        return surface_stream(code, 0x06, 2, -3, 5, variant);
    case STREAM_MAP:
        return surface_stream(code, 0x07, 2, 3, 9, 0);
    case STREAM_CHAIN:
        if (variant == 1)
            return surface_stream(code, 0x07, 2, 3, 9, 0);
        surface_stream(code, 0x06, 1, 1, 8, 0);
        surface_stream(code + 8, 0x07, 12, 2, 7, 0);
        surface_stream(code + 16, 0x07, 3, 0, 9, 0);
        return 24;
    case INDEX_SIGNS: case INDEX_OVERLAP: case INDEX_REJECT:
    case LINE_PLANES: case LINE_FIVE: case LINE_TEN:
        w16(code, 0x0f);
        w16(code + 2, test->fixture == INDEX_SIGNS && variant == 0 ? 1 :
                       test->fixture == INDEX_SIGNS ? 0x8001 : 0);
        w16(code + 4, 0x10);
        w16(code + 6, test->fixture == INDEX_SIGNS && variant == 0 ? 0x8002 : 2);
        return 8;
    case POINT_CONE:
        if (variant >= 7) {
            if (variant == 8) {
                w16(code, 0x28);
                w16(code + 2, 0x100);
                w16(code + 8, 1);
                return 10;
            }
            return surface_stream(code, 0x37, 0, 0, 1, 0);
        }
        /* The high-bit index has a separate signed-address decoy. */
        w16(code, 0x80);
        w16(code + 2, variant == 6 ? 0xffff : 1);
        return 4;
    case POINT_DEPTH:
    case POINT_HIGHLIGHT:
        w16(code, 0x80);
        w16(code + 2, 1);
        return 4;
    case VALUE_TEXT:
        surface_stream(code, 0x91, 0, 0, 1, 0);
        w16(code + 8, variant == 1 ? (uint16_t)-4 : 3);
        w16(code + 10, 0x91a1);
        return 12;
    case ROW_STEP:
    case ROW_TABLE:
        w16(code, 0x31);
        w16(code + 2, (uint16_t)-1);
        w16(code + 4, test->fixture == ROW_TABLE ? (variant == 0 ? 0x0801 : 4) :
                       variant == 0 ? 0 : variant == 1 ? 0xffff : 1);
        w16(code + 6, 3);
        w16(code + 10, 1);
        w16(code + 12, (uint16_t)-5);
        w16(code + 14, 4);
        w16(code + 16, 2);
        return 18;
    case ROW_HIGHLIGHT:
    case ROW_MASK:
        w16(code, test->fixture == ROW_MASK ? 0x36 : variant ? 0x45 : 0x35);
        w16(code + 6, 1);
        w16(code + 12, 1);
        w16(code + 14, test->fixture == ROW_MASK ? 9 : 3);
        if (test->fixture == ROW_MASK) {
            code[0x26] = variant != 0;
            code[0x27] = variant == 0;
            /* Give both the expected and the mutated landing a terminator. */
            return 0x1e + ((variant ? 192 : 320) + 15) / 16;
        }
        return 16;
    default:
        return surface_stream(code, 0x07, 1, 1, 8, 0);
    }
}

static void seed_point_row(struct side *side, enum line_fixture fixture, unsigned variant)
{
    uint8_t *im = side->image;

    w32(global + 0xce0, 0);
    w32(global + 0x320, 7);
    w16(global + 0xd42, 3);
    w16(global + 0x1206, 0x1212);
    w16(global + 0x1286, 0x0101);
    w16(im + 0x4200, 0x1501);
    w16(im + 0x41fe, 0x1501);
    surface_point(line_table + 16, 53, -72, 181, 0x99aa);

    switch (fixture) {
    case POINT_CONE: {
        static const int xy[][2] = {{64, 0}, {-64, 0}, {-65, 0},
                                     {29, 64}, {29, -64}, {29, -65}};
        if (variant < sizeof xy / sizeof *xy)
            surface_point(line_table + 16, xy[variant][0], xy[variant][1], 64, 0x99aa);
        if (variant == 6) {
            surface_point(line_table + 0xffff0, 43, -25, 109, 0x99bb);
            surface_point(line_table - 16, 67, -39, 199, 0x99cc);
        }
        if (variant == 7)
            w16(global + 0xdca, 0x0100);
        break;
    }
    case POINT_DEPTH:
        /* 60*18/180 yields an integral projection, while 180+1
         * crosses its pixel boundary. Clear Z's high bit before DIV. */
        surface_point(line_table + 16, 60, -72, 180, 0x99aa);
        w32(global + 0x100, 18);
        if (variant == 0)
            w32(im + 0x161, (uint32_t)(uintptr_t)(im + 0xc8));
        w16(global + 0xd42, 24);
        if (variant == 2)
            w32(global + 0x320, 0);
        break;
    case POINT_HIGHLIGHT:
        if (variant == 0)
            w16(global + 0x1286, 0x0100);
        if (variant == 2)
            w16(im + 0x41fe, 0x1401);
        break;
    case VALUE_TEXT:
        w32(global + 0x188, 0x11223344);
        if (variant == 0)
            w16(global + 0xdca, 0x0100);
        if (variant == 1)
            w32(im + 0x1b7, (uint32_t)(uintptr_t)(global + 0x18c));
        else if (variant == 3) {
            w32(im + 0x6950 + 12, (uint32_t)(uintptr_t)global);
            w32(im + 0xf7e3, 0x44332211);
        } else
            w32(im + 0x6950 + 12, (uint32_t)(uintptr_t)(global + (variant == 4 ? 0x18c : 0x188)));
        if (variant == 5)
            w32(global + 0xcdc, (uint32_t)-0x10000);
        break;
    case ROW_STEP:
    case ROW_TABLE:
        w32(im + 0x12a, (uint32_t)(uintptr_t)(row_table + 0x8100));
        break;
    case ROW_HIGHLIGHT:
        w16(im + 0x41fe, 1);
        w16(global + 0x1286, 0x0102);
        break;
    case ROW_MASK:
        w16(global + 0x1286, 0);
        w32(global + 0xce0, (uint32_t)-768);
        w32(global + 0x100, 0);
        w32(global + 0x104, 320);
        break;
    default:
        break;
    }
}

static void seed_line_case(struct side *side, const struct line_case *test, unsigned variant)
{
    const struct textured_vector seed = {test->name, TEX_GRID, 0, {{0}}};
    uint8_t *im = side->image;
    seed_textured_fixture(side, &seed, line_table, NULL);
    w16(im + 0x159, 0);
    im[0x125] = 0;
    im[0x156] = test->fixture == STREAM_SLOT && variant ? 3 : 0;
    w16(im + 0x157, (uint16_t)-3);
    im[0x120] = 1;
    w32(im + 0x167, 0x7b7c7d91);
    window_rec[0] = 0xe5;
    w32(global + 0x2ec, 0x6900);
    w32(global + 0x1198, (uint32_t)(uintptr_t)(global + 0x100));
    w32(global + 0x100, 19); w32(global + 0x104, 37);
    w32(global + 0x108, (uint32_t)-13); w32(global + 0x10c, 52);
    w32(im + 0x2e6, 0x00120093); w32(im + 0x2ea, 0x00245678);
    surface_point(im + 0xc0, 15, 29, 101, 0);
    surface_point(im + 0xd8, 11, 19, 91, 0);
    im[0x11c] = 0;
    im[0x11d] = 0;
    if (test->fixture >= POINT_CONE)
        seed_point_row(side, test->fixture, variant);
    if (test->fixture == STREAM_MAP) {
        w16(global + 0xdca, variant == 2 ? 0 : 0x100);
        w32(global + 0x2ec, variant == 1 ? 0x6900 : 0xff006900);
        if (variant == 0)
            im[0x156] = 2;
    } else if (test->fixture == STREAM_CHAIN && variant == 1) {
        im[0x120] = 2;
        im[0x11d] = 4;
    } else if (test->fixture == STREAM_CHAIN && variant == 2) {
        w32(global + 0x100, 1);
        w32(global + 0x108, 1);
    } else if (test->fixture == INDEX_SIGNS) {
        surface_point(line_table + 0x10, 31, 17, 109, 0xaa91);
        surface_point(line_table + 0x80010, 43, -17, 109, 0xaa92);
        surface_point(line_table - 0xffff0, 27, 5, 109, 0xaa93);
        surface_point(line_table - 0x7fff0, 37, -25, 109, 0xaa94);
        surface_point(line_table - 0x7ffe0, 47, 8, 109, 0xaa95);
        surface_point(line_table + 0x80020, 57, -18, 109, 0xaa96);
        surface_point(line_table + 0x20, -21, 43, 109, 0xaa97);
    } else if (test->fixture == INDEX_OVERLAP) {
        uint8_t *alias = im + (variant ? 0xa8 : 0xbc);
        w32(im + 0x12a, (uint32_t)(uintptr_t)alias);
        if (variant) {
            /* A writes B's first source cell. Each B store replaces B's
             * next source cell in turn. The affected Linkage cells are
             * spare for this program, which enters through +0x1c. */
            surface_point(alias, 9, 29, 101, 0xc17e);
            surface_point(alias + 32, 71, 24, 239, 0x517e);
        } else {
            w32(im + 0xbc, 67);
            w32(im + 0xcc, 69);
            surface_point(alias + 32, 71, 24, 239, 0x517e);
        }
    } else if (test->fixture == INDEX_REJECT) {
        surface_point(line_table, 111, 17, 102, 0xaa01);
        surface_point(line_table + 32, 112, 19, 103, 0xaa03);
        im[0x120] = 7;
        w16(im + 0xf6, variant ? 2 : 0);
    } else if (test->fixture == LINE_PLANES) {
        static const int32_t outside[][2] = {{-201, 7}, {201, 7}, {-7, -201}, {-7, 201},
                                             {-211, 201}, {211, -201}};
        unsigned plane = variant < 8 ? variant % 4 : variant - 4;
        int a_outside = variant < 4 || variant == 8;

        surface_point(line_table, a_outside ? outside[plane][0] : 3,
                      a_outside ? outside[plane][1] : 7, 101, 0xaa01);
        surface_point(line_table + 32, a_outside ? 23 : outside[plane][0],
                      a_outside ? 17 : outside[plane][1], 103, 0xaa03);
    } else if (test->fixture == LINE_FIVE || test->fixture == LINE_TEN) {
        static const uint32_t endpoints[][6] = {
            {0xe759983c, 0x5f903073, 0x6a51eb3c, 0xb1fe5447, 0x15a7b67c, 0x8e60bec8},
            {0xb56f7fb6, 0x09abcdba, 0x738a0334, 0x4e7fc282, 0x73d4eb35, 0x38f5b1ec},
            {0x305a8f8f, 0x54c0b41a, 0x0a39725b, 0xaa320c22, 0x9d7106d9, 0x08e5798c},
            {0x5cd9b9b1, 0x161a2486, 0x03d375a3, 0xc1834110, 0x9d83adc0, 0xef40e27d},
        };
        const uint32_t *xyz = endpoints[(test->fixture == LINE_TEN ? 2 : 0) + variant];
        for (unsigned axis = 0; axis < 3; axis++) {
            w32(line_table + 4 * axis, xyz[axis]);
            w32(line_table + 32 + 4 * axis, xyz[axis + 3]);
        }
    } else if (test->fixture == LINE_RAW) {
        im[0x11c] = 4;
        w16(im + 0xf6, variant ? 0x1002 : 2);
        w32(global + 0xcdc, (uint32_t)-14 << 16);
        w32(global + 0xce4, 0x70000);
    } else if (test->fixture == LINE_PAIR) {
        if (variant == 1) {
            w32(im + 0xc0, 0x8f);
            w32(im + 0x161, (uint32_t)(uintptr_t)(im + 0xc0));
        }
        if (variant == 2) {
            surface_point(im + 0xc0, -175, 35, -1, 0);
            w16(im + 0xf6, 2);
        }
        if (variant == 3)
            im[0x120] = 2;
    }
}

static unsigned line_phase_count(uint32_t phase)
{
    unsigned count = 0;
    for (unsigned i = 0; i < line_workspace->seen.count; i++)
        count += line_workspace->seen.events[i].type == phase;
    return count;
}

static int line_clean_witness(const struct line_case *test, unsigned variant)
{
    if (test->fixture == LINE_FIVE || test->fixture == LINE_TEN) {
        const struct flat_event *reject = NULL;
        for (unsigned i = 0; i < line_workspace->seen.count; i++)
            if (line_workspace->seen.events[i].type == 0x206e173a)
                reject = &line_workspace->seen.events[i];
        if (!reject || (reject->values[7] & 0xff) || line_draws)
            return 0;
        if (test->fixture == LINE_FIVE)
            return line_phase_count(0x206e170a) == 5 &&
                   !!(reject->values[7] & 0xff0000u) == !!variant;
        if (variant == 0)
            return (reject->values[7] >> 8) == 0 &&
                   line_phase_count(0x206e1732) + line_phase_count(0x206e16e7) == 11;
        return line_phase_count(0x206e16e7) == 10;
    }
    if (test->fixture == STREAM_SLOT)
        return line_phase_count(variant ? 0x206e125b : 0x206e123f) == 1 &&
               line_phase_count(0x206e3888) == 1 && !line_draws;
    if (test->fixture == STREAM_MAP && variant == 0)
        return line_phase_count(0x206e127b) == 0 && !line_draws;
    if (test->fixture == INDEX_REJECT)
        return !line_phase_count(0x206e16a2) && !line_draws;
    if (test->fixture == LINE_PAIR && variant == 2) {
        unsigned repaired = 0;
        for (unsigned i = 0; i < line_workspace->seen.count; i++) {
            const struct flat_event *event = &line_workspace->seen.events[i];
            if ((event->type == 0x206e2370 || event->type == 0x206e2396) &&
                event->values[2] == 0x7fffffffu && event->values[5] == 0)
                repaired++;
        }
        return repaired == 2;
    }
    return 1;
}

static unsigned check_lines(unsigned *faults, const char *focus)
{
    void (**observer)(uint32_t) = ours_coff_symbol("_g3dlnb");
    unsigned differs = 0, cases = 0;
    uint8_t *guard = VirtualAlloc(NULL, 0x220000, MEM_RESERVE, PAGE_NOACCESS);
    struct line_workspace *workspace = malloc(sizeof *workspace);
    if (!guard || !workspace)
        exit(2);
    line_workspace = workspace;
    uint8_t *const pages[] = {guard + 0x1000, guard + 0x101000, guard + 0x181000};
    for (unsigned i = 0; i < 3; i++)
        if (!VirtualAlloc(pages[i], sizeof workspace->tables[0], MEM_COMMIT, PAGE_READWRITE))
            exit(2);
    if (!VirtualAlloc(guard + 0x200000, 8192, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    /* Negative signed-index decoys share the low or central reservation. */
    if (!VirtualAlloc(guard + 0x81000, 4096, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    line_table = pages[1] + 0x100;
    row_table = guard + 0x115000;
    if (!VirtualAlloc(row_table, sizeof workspace->row_table, MEM_COMMIT, PAGE_READWRITE))
        exit(2);
    line_program = guard + 0x201000 - 64;
    void *handler = NULL;
    if (observer) {
        handler = AddVectoredExceptionHandler(1, line_breakpoint);
        if (!handler)
            exit(2);
        bind_flat_registers();
        surface_trap_page(line_traps, sizeof line_traps / sizeof *line_traps, 1);
        *observer = line_observer;
    }
    for (unsigned i = 0; i < sizeof line_cases / sizeof *line_cases; i++) {
        const struct line_case *test = &line_cases[i];
        if (focus && strcmp(focus, test->name))
            continue;
        cases++;
        int case_bad = 0;
        for (unsigned variant = 0; variant < test->variants; variant++) {
            uint8_t program[64] = {0};
            unsigned end = line_program_bytes(test, variant, program);
            workspace->fixture = test->fixture;
            unsigned reject = test->fixture == STREAM_MAP && variant == 0;
            unsigned marker = 0x48ac0000u | (i << 8) | variant;
            /* The CD's +1 successor lands on an inner instruction. */
            if (reject) {
                end = 1;
                memset(program + 1, 0, sizeof program - 1);
                /* With the map-gate mutation, leave the decoded +8 safe too. */
                program[7] = 1;
            } else {
                w16(program + end, 0x8f);
                w32(program + end + 2, marker);
            }
            if (test->fixture == ROW_MASK) {
                unsigned other = 0x1e + ((variant ? 320 : 192) + 15) / 16;
                w16(program + other, 0x8f);
                w32(program + other + 2, marker ^ 0x8000);
            }
            program[sizeof program - 1] = FLAT_CANARY;
            for (unsigned j = 0; j < 2; j++) {
                struct side *side = j ? &ours : &retail;
                for (unsigned k = 0; k < 3; k++)
                    memset(pages[k], FLAT_CANARY, sizeof workspace->tables[k]);
                memset(guard + 0x81000, FLAT_CANARY, 4096);
                memset(guard + 0x201000, FLAT_CANARY, 4096);
                if (test->fixture == ROW_STEP || test->fixture == ROW_TABLE)
                    memset(row_table, FLAT_CANARY, sizeof workspace->row_table);
                memcpy(line_program, program, sizeof program);
                seed_line_case(side, test, variant);
                uint32_t negative_decoys = fnv(guard + 0x81000, 4096);
                uint32_t unsigned_decoy = fnv(guard + 0x201000, 4096);
                memset(&workspace->seen, 0, sizeof workspace->seen);
                line_draws = 0;
                workspace->row_interior = 0;
                call_directed(side, 0x1c, 1, (uint32_t)(uintptr_t)line_program);
                if (faulted || esp_after != saved_esp || line_pending || workspace->seen.overflow ||
                    memcmp(line_program, program, sizeof program)) {
                    printf("G3D line %s variant %u %s fault or guard (fault %u, ESP delta %ld)\n",
                           test->name, variant, side->name, faulted,
                           (long)(int32_t)(esp_after - saved_esp));
                    ++*faults;
                    break;
                }
                uint32_t pc = r32(side->image + 0x126) - (uint32_t)(uintptr_t)line_program;
                uint32_t actual_marker = r32(global + 0x1298);
                int bad = pc != end + (reject ? 2 : 8) || actual_marker != (reject ? 0 : marker) ||
                          fnv(guard + 0x81000, 4096) != negative_decoys ||
                          fnv(guard + 0x201000, 4096) != unsigned_decoy;
                if (observer)
                    bad |= !line_clean_witness(test, variant);
                memcpy(workspace->images[j], side->image, IMAGE_SIZE);
                memset(workspace->images[j] + LINKAGE + 4, 0, LINKAGE_END - LINKAGE - 4);
                w32(workspace->images[j] + 0x46d4, as_offset(side, r32(side->image + 0x46d4)));
                w32(workspace->images[j] + 0x12a, as_offset(side, r32(side->image + 0x12a)));
                w32(workspace->images[j] + 0x161, as_offset(side, r32(side->image + 0x161)));
                if (!j) {
                    memcpy(workspace->globals, global, sizeof workspace->globals);
                    memcpy(workspace->window, window_rec, sizeof workspace->window);
                    for (unsigned k = 0; k < 3; k++)
                        memcpy(workspace->tables[k], pages[k], sizeof workspace->tables[k]);
                    if (test->fixture == ROW_STEP || test->fixture == ROW_TABLE)
                        memcpy(workspace->row_table, row_table, sizeof workspace->row_table);
                    workspace->reference = workspace->seen;
                } else {
                    unsigned offset = pair_differs(workspace->images[0], workspace->images[1], IMAGE_SIZE);
                    if (offset < IMAGE_SIZE)
                        printf("G3D line %s variant %u image +%x: %02x != %02x\n",
                               test->name, variant, offset, workspace->images[0][offset], workspace->images[1][offset]);
                    bad |= offset < IMAGE_SIZE || pair_differs(workspace->globals, global, sizeof workspace->globals) < sizeof workspace->globals ||
                           memcmp(workspace->window, window_rec, sizeof workspace->window) ||
                           retail.length != ours.length || matching_length() != retail.length;
                    for (unsigned k = 0; k < 3; k++)
                        bad |= memcmp(workspace->tables[k], pages[k], sizeof workspace->tables[k]) != 0;
                    if (test->fixture == ROW_STEP || test->fixture == ROW_TABLE)
                        bad |= memcmp(workspace->row_table, row_table, sizeof workspace->row_table) != 0;
                    bad |= compare_directed_trace("line", test->name, variant, &workspace->reference, &workspace->seen);
                }
                printf("G3D line %s variant %u %s: events %u draws %u pc %u marker %08x %s\n",
                       test->name, variant, side->name, workspace->seen.count, line_draws, pc,
                       actual_marker, bad ? "DIFF" : "PASS");
                if (test->fixture == VALUE_TEXT && (variant == 1 || variant == 2))
                    printf("G3D line %s variant %u %s text effects: scene %02x colour %08x "
                           "highlight %04x; submitted:%.*s\n", test->name, variant, side->name,
                           window_rec[0], r32(global + 0x2ec), r16(global + 0x1206),
                           (int)side->length, side->transcript);
                if (bad && side->length)
                    printf("  imports: %.*s\n", (int)side->length, side->transcript);
                case_bad |= bad;
            }
            if (*faults)
                break;
        }
        differs += !!case_bad;
        if (*faults)
            break;
    }
    if (observer) {
        *observer = NULL;
        surface_trap_page(line_traps, sizeof line_traps / sizeof *line_traps, 0);
        RemoveVectoredExceptionHandler(handler);
    }
    VirtualFree(guard, 0, MEM_RELEASE);
    line_workspace = NULL;
    free(workspace);
    printf("G3D line directed: %u cases, %u differ, %u faults\n", cases, differs, *faults);
    return differs;
}

#include "g3d_transform_suite.inc"
/* The program suite is compiled for size: the harness image must not grow past the 64 KB allocation boundary the
 * archived N=200 coverage (979 repairs) was taken at (g3ddiff.exe's SizeOfImage decides every later address). */
#pragma GCC push_options
#pragma GCC optimize("Os")
#include "g3d_program_suite.inc"
#pragma GCC pop_options
#ifdef G3D_POSITION_LANE
#include "g3d_position_suite.inc"
#endif

int main(int argc, char **argv)
{
    uint32_t n = argc > 1 ? (uint32_t)arg_count(argv[1]) : 20000;
    uint32_t first = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 0) : 0;
    uint32_t i, differ = 0, c;
    unsigned facet_faults = 0, row_faults = 0, shaded_faults = 0, textured_faults = 0;

    /* Opt-in (the acceptance queue sets G3D_LAYOUT_PINNED and pins the reported "G3D layout:" mappings): ordinary,
     * focused and debug runs are not refused. */
    if (getenv("G3D_LAYOUT_PINNED")) {
        const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)GetModuleHandleA(NULL);
        uint32_t size = ((const IMAGE_NT_HEADERS *)((const uint8_t *)dos + dos->e_lfanew))->OptionalHeader.SizeOfImage;

        if (size <= HARNESS_GRANULE_END - 0x10000u || size > HARNESS_GRANULE_END) {
            printf("g3ddiff harness layout: SizeOfImage %08x outside the pinned granule (resize harness_layout_pad)\n",
                   size);
            return 2;
        }
    }
    AddVectoredExceptionHandler(1, on_vectored);
    arena = VirtualAlloc(NULL, ARENA_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    programs = VirtualAlloc(NULL, PROGRAM_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    context = VirtualAlloc(NULL, CONTEXT_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    build_stubs();
    load_util();
    load_window();
    load_side(&retail, "G3D_retail.dll", "retail");
    if ((uint32_t)(uintptr_t)retail.module != 0x206e0000u) {
        printf("retail G3D did not load at its base (%p)\n", (void *)retail.module);
        return 2;
    }
    load_side(&ours, "G3D_ours.dll", "ours");
    if (getenv("G3D_LAYOUT_PINNED") &&
        (uint32_t)(ours.image - ours.lo) - SEED_IMAGE_RVA > SEED_IMAGE_SPAN - IMAGE_SIZE) {
        printf("G3D data image outside the pinned register seed exclusion range\n");
        return 2;
    }
    find_variables();
    arm_breaks();
    /* These edits can divert unrelated programs into vertex loops.
     * Run only the matching fixture and stop before successor dispatch. */
    const char *focus = argc > 3 ? argv[3] : NULL;
    if (focus) {
        unsigned faults = 0;

        if (!strncmp(focus, "program:", 8)) {
            differ = check_programs(&faults, strcmp(focus + 8, "all") ? focus + 8 : NULL);
            printf("g3ddiff program focus %s: %u differ\n", focus + 8, differ);
            return faults ? 2 : differ != 0;
        }
#ifdef G3D_POSITION_LANE
        if (!strncmp(focus, "position:", 9))
            return (int)check_positions(focus + 9);
#endif
        if (!strncmp(focus, "transform:", 10)) {
            differ = check_transforms(&faults, strcmp(focus + 10, "all") ? focus + 10 : NULL);
            printf("g3ddiff transform focus %s: %u differ\n", focus + 10, differ);
            return faults ? 2 : differ != 0;
        }

        if (!strncmp(focus, "mesh:", 5)) {
            if (!ours_coff_symbol("_g3dsfb"))
                return 2;
            differ = check_mesh(&faults, strcmp(focus + 5, "all") ? focus + 5 : NULL);
            printf("g3ddiff mesh focus %s: %u differ\n", focus + 5, differ);
            return faults ? 2 : differ != 0;
        }

        if (!strncmp(focus, "line:", 5)) {
            if (!ours_coff_symbol("_g3dlnb"))
                return 2;
            const char *fixture = focus + 5;
            differ = check_lines(&faults, !strcmp(fixture, "all") ? NULL : fixture);
            printf("g3ddiff line focus %s: %u differ\n", focus + 5, differ);
            return faults ? 2 : differ != 0;
        }

        if ((strcmp(focus, "plane-distance") && strcmp(focus, "face-skip")) ||
            !ours_coff_symbol("_g3dsfb"))
            return 2;
        differ = check_surfaces(&faults, focus);
        printf("g3ddiff surface focus %s: %u differ\n", focus, differ);
        return faults ? 2 : differ != 0;
    }
    differ += check_point_table();
    differ += check_hg2d_scale();
    differ += check_flat_facets(&facet_faults);
    if (facet_faults)
        return 2;
    differ += check_masked_rows(&row_faults);
    if (row_faults)
        return 2;
    differ += check_shaded_polygons(&shaded_faults);
    if (shaded_faults)
        return 2;
    differ += check_textured_polygons(&textured_faults);
    if (textured_faults)
        return 2;
    unsigned flat_faults = 0;
    differ += check_flat_clipper(&flat_faults);
    if (flat_faults)
        return 2;
    unsigned surface_faults = 0;
    differ += check_surfaces(&surface_faults, NULL);
    if (surface_faults)
        return 2;
    unsigned st_faults = 0;
    differ += check_st_polygons(&st_faults);
    if (st_faults)
        return 2;

    corpus_replay = getenv("G3D_CORPUS_REPLAY") != NULL;
    for (i = first; i < first + n; i++) {
        int bad;

        /* G3D_ONLY=a,b,..: just those scenarios, in order (state that
         * outlives a scenario shows as a pair that differs only together) */
        if (getenv("G3D_ONLY")) {
            const char *l = getenv("G3D_ONLY");
            int in = 0;

            while (*l && !in) {
                char *e;

                in = strtoul(l, &e, 0) == i;
                l = *e ? e + 1 : e;
            }
            if (!in)
                continue;
        }
        scenario = i;
        rng = 0x9e3779b9u ^ (i * 0x85ebca6bu);
        scenario_seed = rnd() | 1;
        counting = 1;
        run_side(&retail);
        counting = 0;
        run_side(&ours);
        if (getenv("G3D_DUMP") != NULL) {
            FILE *f = fopen("g3d_retail.txt", "wb");
            fwrite(retail.transcript, 1, retail.length, f);
            fclose(f);
            f = fopen("g3d_ours.txt", "wb");
            fwrite(ours.transcript, 1, ours.length, f);
            fclose(f);
        }
        if (getenv("G3D_SHOWAT")) {
            uint32_t at = (uint32_t)strtoul(getenv("G3D_SHOWAT"), NULL, 16), k, j;

            for (k = 0; k < retail.nsnap && k < ours.nsnap; k++) {
                printf("snap %2u retail", k);
                for (j = 0; j < 16; j++) printf(" %02x", retail.snap[k].image[at + j]);
                printf("\n        ours  ");
                for (j = 0; j < 16; j++) printf(" %02x", ours.snap[k].image[at + j]);
                printf("\n");
            }
        }
        bad = retail.length != ours.length || matching_length() != retail.length;
        if (bad) {
            if (differ < 3) {
                show_difference();
                /* state can part before anything shows in the calls */
                compare_snapshots(1);
            }
        } else if (compare_snapshots(differ < 3)) {
            bad = 1;
        }
        differ += bad;
        if ((i + 1 - first) % 5000 == 0) {
            printf("%u scenarios, %u differ\n", i + 1 - first, differ);
            fflush(stdout);
        }
    }
    /* Preserve the inherited setup and coverage footer. The line fixtures
     * seed their own image, GLOBAL, table and renderer inputs. */
    unsigned long line_draw_coverage[sizeof cover_drawn / sizeof *cover_drawn];
    unsigned long inherited_divfix = cover_divfix, inherited_faults = cover_faults;
    memcpy(line_draw_coverage, cover_drawn, sizeof line_draw_coverage);
    unsigned line_faults = 0;
    differ += check_lines(&line_faults, NULL);
    if (line_faults)
        return 2;
    /* The transform lane needs the observed build's table-code entry; plain
     * DLLs keep their ordinary footer. */
    if (ours_coff_symbol("_g3dtoc")) {
        unsigned transform_faults = 0;

        differ += check_transforms(&transform_faults, NULL);
        if (transform_faults)
            return 2;
    }
    /* The mesh lane runs observed builds only, with its own setup and counters. */
    if (ours_coff_symbol("_g3dsfb")) {
        unsigned mesh_faults = 0;

        differ += check_mesh(&mesh_faults, NULL);
        if (mesh_faults)
            return 2;
    }
    if (ours_coff_symbol("_g3dprg")) {
        unsigned program_faults = 0;

        differ += check_programs(&program_faults, NULL);
        if (program_faults)
            return 2;
    }
    memcpy(cover_drawn, line_draw_coverage, sizeof cover_drawn);
    cover_divfix = inherited_divfix;
    cover_faults = inherited_faults;
    printf("G3D layout: harness %p retail %p ours %p arena %p programs %p context %p heap %p\n",
           (void *)GetModuleHandleA(NULL), (void *)retail.module, (void *)ours.module,
           (void *)arena, (void *)programs, (void *)context, (void *)GetProcessHeap());
    printf("g3ddiff: %u scenarios, %u differ\n", n, differ);
    printf("  ops (+3c +40 +44 +5c +64 textures programs): %lu %lu %lu %lu %lu %lu %lu\n",
           cover_ops[0], cover_ops[1], cover_ops[2], cover_ops[3], cover_ops[4],
           cover_ops[5] + cover_ops[6], cover_ops[7]);
    printf("  +3c by magnitude bits:");
    for (i = 0; i < 34; i++)
        if (cover_norm[i])
            printf(" %u:%lu", i, cover_norm[i]);
    printf("\n  +44 with the shift count masked %lu; divides repaired %lu; retail faults %lu\n",
           cover_shift_masked, cover_divfix, cover_faults);
    for (i = 0, c = 0; i < 0x94; i++)
        c += cover_opcodes[i] != 0;
    printf("  +64 opcodes covered: %u of 0x94\n", c);
    printf("  programs %lu; variables mapped %lu, unmapped %lu, in a context %lu, "
           "steered %lu; texture releases %lu\n  opcodes emitted:", cover_programs,
           cover_mapped, cover_unmapped, cover_context, cover_steered, cover_released);
    for (i = 0; i < 0x94; i++)
        if (cover_emitted[i])
            printf(" %02x:%lu", i, cover_emitted[i]);
    printf("\n  drawn: points %lu, lines %lu, polygons %lu, vertices %lu; shaded polygons %lu, "
           "vertices %lu; textured polygons %lu, vertices %lu; shaded textured polygons %lu, "
           "vertices %lu\n", cover_drawn[0],
           cover_drawn[1], cover_drawn[2], cover_drawn[3], cover_drawn[5], cover_drawn[4],
           cover_drawn[7], cover_drawn[6], cover_drawn[9], cover_drawn[8]);
    return differ ? 1 : 0;
}
