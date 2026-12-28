/* A checked call: what a module's entry leaves in the registers and on the stack, call by call, on both sides.
 *
 *   regs_wrap()      copies a loaded module's Linkage with every entry behind a thunk, and checks its dialog table;
 *                    regs_bind() and regs_thunk() do the same for one entry that is called by address.
 *   regs_factory()   calls a dialog factory and checks that the window it returns is this call's own.
 *   regs_compare()   after both sides of a scenario: pairs retail's calls with ours, compares them, adds them up and
 *                    forgets them.  regs_report() ends the run.
 *   regs_mark(key), regs_recover(key)   round every place where a throw, a fault or a longjmp lands: the calls opened since
 *                    the mark count as unwound.  Nothing is guessed from esp; what no recovery place claims is an error.
 *   regs_give(), regs_stub(), regs_thread()   a call's own input, an import stub's leftovers, a worker's number.
 *
 * regs_entries.inc, made from the CD, says what each entry pops and which registers are compared; an entry without a row is
 * refused.  eax, ecx and edx are seeded from (entry, comparison, call), so both sides get the same.  A register retail's call kept,
 * ours must keep.  A write of the value that was there looks kept, so losses of those three count only if a second run, with
 * every seed complemented, loses them at the same call: regs_report() starts this program again for that.  ebx, esi, edi, ebp and
 * the popped bytes are wrong on either side by themselves.  The harness always gets its own back, so a bad callee is a finding, not
 * a crash; REGS_THROUGH entries return results in them.
 *
 * Each depth has its own return address, so the way back finds the record whatever esp has become.  Going in, the REGS_BELOW
 * bytes under the entry's esp stay as they were but for the first word: FE's +0x84 and +0x88, HELP and VIEWS read there.
 * shortcut: the x87 state is not saved round this code, which uses none; save it if a hook ever does. */
#ifndef REGSLOTS_H
#define REGSLOTS_H
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REGS_DEPTH 256
#define REGS_MARKS 32
#define REGS_BELOW 2048                 /* less than a page, so the stack's guard page is still met */
#define REGS_GAP 24                     /* the most bytes a wrong ret may pop too many */
#ifndef REGS_STUBS
#define REGS_STUBS 256
#endif
#ifndef REGS_CALLS
#define REGS_CALLS 65536                /* the calls of one side between two comparisons */
#endif
#define REGS_EAX 1
#define REGS_ECX 2
#define REGS_EDX 4
/* a row's `compare`: REGS_KEPT is the rule above; REGS_VALUE compares eax itself */
#define REGS_KEPT 7
#define REGS_VALUE 0x100
#define REGS_THROUGH 0x200

struct regs_row {
    const char *module, *kind;                  /* init, deinit, slot, factory */
    uint32_t id, rva, pops, flags;              /* id: the Linkage offset, or the dialog's id */
    const char *harness;
    uint32_t compare;
    const char *function;                       /* ours, or its register adapter; NULL: only in the self-test, by address */
    /* a factory: its template, retail's class, where the object holds the descriptor */
    uint32_t dialog, vtable, descriptor, kind_at, kind_is;
};
static const struct regs_row regs_rows[] = {
#include "regs_entries.inc"
#ifdef REGS_MORE_ROWS                           /* the self-test's */
    REGS_MORE_ROWS
#endif
};
#define REGS_ROWS (sizeof regs_rows / sizeof regs_rows[0])

enum { REGS_OPEN, REGS_RETURNED, REGS_UNWOUND, REGS_LOST };
struct regs_call {
    uint32_t in[7], out[7], carry, slot, side, n, thread, saved[4];     /* eax ecx edx ebx esi edi ebp */
    uint32_t stubs;                                             /* import calls made so far */
    uint32_t state, excluded, given, wrong, args;               /* wrong: bits 3-6 a register, 7 the popped bytes; args: where they were */
    int32_t popped;
};
/* The harness's own, all optional.  On entry: may save words of arguments or memory in call->saved.  On return: answers the
 * registers with a documented reason not to be compared, REGS_ECX and so on.  At the comparison, for each pair of returned calls: not 0 fails it. */
static void (*regs_on_entry)(struct regs_call *call, uint32_t offset);
static int (*regs_on_return)(const struct regs_call *call, uint32_t offset);
static int (*regs_rule)(const struct regs_call *retail, const struct regs_call *ours, uint32_t offset);
/* Story 1.9j5.  With regs_scrap set, a register retail's call wrote is compared too.  It answers the REGS_* for which the CD defines nothing on the
 * path taken, from retail's arguments and call->saved; those are counted and printed. */
static uint32_t (*regs_scrap)(const struct regs_call *retail, uint32_t offset);

struct regs_total { uint32_t tried, returned, unwound, compared, kept[7], excluded[7], given[3], unsure[3], lost[3], value[3]; };
struct regs_open { uint32_t esp, ret, above[REGS_GAP / 4], index, epoch, side; struct regs_call *call; };  /* call NULL: an import stub */
struct regs_thread_state {
    int top, marks;
    uint32_t number[2], epoch, side, given, value[3], calls[2][REGS_ROWS], stubs[2];
    struct { const void *key; int top; } mark[REGS_MARKS];
    struct regs_open open[REGS_DEPTH];
    struct regs_thread_state *next;
};
struct regs_loss { uint32_t epoch, thread, slot, n, reg; };

static const char *const regs_names[7] = { "eax", "ecx", "edx", "ebx", "esi", "edi", "ebp" };
static uint32_t regs_target[2 * REGS_ROWS + REGS_STUBS];        /* thunk: row * 2 + side, then the stubs */
static uint32_t regs_keep[REGS_STUBS], regs_nstubs;
static struct regs_total regs_totals[2][REGS_ROWS];
/* The differences Story 1.9j5 has pinned, one row each, "MODULE slot register slice" ('#' starts a comment): in regs_lost.txt retail keeps the
 * register and ours does not, in regs_values.txt it leaves a definite value and ours another.  Such a difference is not counted; a row of an entry
 * this program answers for that shows none fails the run. */
static const char *const regs_lists[2] = { "regs_lost.txt", "regs_values.txt" };
static uint8_t regs_pinned[2][REGS_ROWS], regs_met[2][REGS_ROWS];
static int regs_pins_read;
static struct regs_call *regs_calls[2];
static LONG regs_used[2], regs_unclaimed, regs_threads[2];
static uint32_t regs_epoch, regs_bad, regs_salt = 0x5bd1e995u, regs_nlosses, regs_room;
static struct regs_loss *regs_losses;           /* all of them: nothing is left out of the repeat */
static struct regs_thread_state *regs_list;
static CRITICAL_SECTION regs_lock;
static DWORD regs_tls;
static char regs_started_in[MAX_PATH];
static uint8_t *regs_code;                      /* the entry thunks, then one return thunk a depth */

struct regs_frame { uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax, eflags, index, ret; };
struct regs_back { uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax, eflags, depth; };

static int regs_is_factory(uint32_t row) { return regs_rows[row].kind[0] == 'f'; }
static __attribute__((unused)) const char *regs_name(uint32_t slot)
{
    static char text[2][64];
    static int which;
    which ^= 1;
    if (slot / 2 >= REGS_ROWS)
        return "an import stub";
    snprintf(text[which], sizeof text[0], "%s %s %02x", regs_rows[slot / 2].module, regs_rows[slot / 2].kind, regs_rows[slot / 2].id);
    return text[which];
}
/* The harness, the list or this file is wrong: never a finding. */
#define regs_die(...) \
    do { printf("regslots: "); printf(__VA_ARGS__); printf("\n"); fflush(NULL); TerminateProcess(GetCurrentProcess(), 2); } while (0)

static __attribute__((constructor)) void regs_start(void)
{
    InitializeCriticalSection(&regs_lock);
    GetCurrentDirectoryA(sizeof regs_started_in, regs_started_in);
    if (getenv("REGS_REPEAT"))
        regs_salt = ~regs_salt;
}
/* Its records stay for the comparison; one that is still open was never claimed. */
static void regs_thread_end(struct regs_thread_state *t)
{
    struct regs_thread_state **p;

    EnterCriticalSection(&regs_lock);
    for (p = &regs_list; *p != t; p = &(*p)->next);
    *p = t->next;
    LeaveCriticalSection(&regs_lock);
    if (t->top)
        printf("registers: a thread ended inside %s\n", regs_name(t->open[t->top - 1].index));
    InterlockedExchangeAdd(&regs_unclaimed, t->top);
    HeapFree(GetProcessHeap(), 0, t);
}
static VOID WINAPI regs_fls_end(void *t) { if (t) regs_thread_end((struct regs_thread_state *)t); }
__declspec(dllimport) DWORD WINAPI FlsAlloc(VOID (WINAPI *)(void *));
__declspec(dllimport) void *WINAPI FlsGetValue(DWORD);
__declspec(dllimport) BOOL WINAPI FlsSetValue(DWORD, void *);

static struct regs_thread_state *regs_self(void)
{
    struct regs_thread_state *t = (struct regs_thread_state *)FlsGetValue(regs_tls);

    if (t == NULL) {
        t = (struct regs_thread_state *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t);
        if (t == NULL || !FlsSetValue(regs_tls, t))
            regs_die("no memory");
        t->epoch = ~0u;
        EnterCriticalSection(&regs_lock);
        t->next = regs_list;
        regs_list = t;
        LeaveCriticalSection(&regs_lock);
    }
    if (t->epoch != regs_epoch) {               /* a new scenario: everything is numbered again */
        if (t->top)
            regs_die("%s is open across a comparison", regs_name(t->open[t->top - 1].index));
        t->epoch = regs_epoch;
        memset(t->calls, 0, sizeof t->calls);
        memset(t->number, 0, sizeof t->number);
        memset(t->stubs, 0, sizeof t->stubs);
    }
    return t;
}
/* A thread's number on a side, 1 on: in the order of the threads' first calls.  Workers that start at once name themselves. */
static uint32_t regs_number(struct regs_thread_state *t, uint32_t side)
{
    if (t->number[side] == 0)
        t->number[side] = (uint32_t)InterlockedIncrement(&regs_threads[side]);
    return t->number[side];
}
static __attribute__((unused)) void regs_thread(uint32_t side, uint32_t number)
{
    DWORD error = GetLastError();
    if (regs_code)
        regs_self()->number[side] = number + 0x10000;
    SetLastError(error);
}
/* Values compare as numbers: no register is taken for a pointer unless an entry's harness says so, and none does.  An address in retail's DLL or
 * data image (regs_images) is never right on our side, even when the two numbers are the same; no seed is one. */
static const uint8_t *regs_image[2], *regs_module[2];
static uint32_t regs_image_size, regs_module_size;
static int regs_retails(uint32_t value)
{
    return regs_image[0] && regs_module[0] != regs_module[1]
        && (value - (uint32_t)(uintptr_t)regs_image[0] < regs_image_size || value - (uint32_t)(uintptr_t)regs_module[0] < regs_module_size);
}
static uint32_t regs_seed(uint32_t what, uint32_t thread, uint32_t n, uint32_t reg)
{
    uint32_t v = ((what * 31 + regs_epoch) * 0x9e3779b1u + (thread << 24) + n) * 0x9e3779b1u + (reg + 1) * 0x85ebca6bu;
    v ^= v >> 15;
    v = v * 0xc2b2ae35u ^ regs_salt;
    /* nor, its low half replaced by a callee's own word (dx, cx), does it become one */
    return regs_retails(v) || regs_retails(v & 0xffff0000u) ? v ^ 0x80000000u : v;
}
/* The next entry this thread calls gets `value` in `reg`: test input, so the repeat does not complement it. */
static __attribute__((unused)) void regs_give(uint32_t reg, uint32_t value)
{
    struct regs_thread_state *t;
    if (regs_code == NULL)
        regs_die("a register given before anything is wrapped");
    t = regs_self();
    t->given |= reg;
    t->value[reg >> 1] = value;                 /* 1, 2, 4: 0, 1, 2 */
}
static __attribute__((unused)) void regs_mark(const void *key)
{
    struct regs_thread_state *t;
    DWORD error = GetLastError();
    int i;

    if (regs_code == NULL)
        return;
    t = regs_self();
    for (i = 0; i < t->marks && t->mark[i].key != key; i++);
    if (i == REGS_MARKS)
        regs_die("too many recovery places");
    if (i == t->marks)
        t->marks++;
    t->mark[i].key = key;
    t->mark[i].top = t->top;
    SetLastError(error);
}
static __attribute__((unused)) void regs_recover(const void *key)
{
    struct regs_thread_state *t;
    int i;

    if (regs_code == NULL)
        return;
    t = regs_self();
    for (i = 0; i < t->marks && t->mark[i].key != key; i++);
    if (i == t->marks)
        regs_die("a recovery without its mark");
    while (t->top > t->mark[i].top)
        if (t->open[--t->top].call)
            t->open[t->top].call->state = REGS_UNWOUND;
}

/* f->index is the thunk, f->ret the harness's return address: copies, made REGS_BELOW bytes under the entry's esp */
void __attribute__((used)) regs_enter_c(struct regs_frame *f)
{
    DWORD error = GetLastError();
    struct regs_thread_state *t = regs_self();
    struct regs_open *o = &t->open[t->top];
    uint32_t *slot = (uint32_t *)(uintptr_t)((uint32_t)(uintptr_t)(&f->ret + 1) + REGS_BELOW + 4);     /* at the entry's esp */

    if (t->top == REGS_DEPTH)
        regs_die("%s: more than %d calls deep", regs_name(f->index), REGS_DEPTH);
    o->esp = (uint32_t)(uintptr_t)slot;
    o->ret = f->ret;
    o->index = f->index;
    o->call = NULL;
    o->side = t->side;
    if (f->index < 2 * REGS_ROWS) {
        const struct regs_row *row = &regs_rows[f->index / 2];
        const uint32_t side = f->index & 1, at = (uint32_t)InterlockedIncrement(&regs_used[side]) - 1;
        struct regs_call *call = &regs_calls[side][at];

        if (at >= REGS_CALLS)
            regs_die("%s, comparison %u: no room for more than %d calls of one side", regs_name(f->index), regs_epoch, REGS_CALLS);
        memset(call, 0, sizeof *call);
        call->slot = f->index / 2;
        call->side = t->side = side;
        call->thread = regs_number(t, side);
        call->n = t->calls[side][call->slot]++;
        f->eax = regs_seed(call->slot, call->thread, call->n, 0);
        f->ecx = regs_seed(call->slot, call->thread, call->n, 1);
        f->edx = regs_seed(call->slot, call->thread, call->n, 2);
        if (t->given & REGS_EAX) f->eax = t->value[0];
        if (t->given & REGS_ECX) f->ecx = t->value[1];
        if (t->given & REGS_EDX) f->edx = t->value[2];
        call->given = t->given;
        t->given = 0;
        call->in[0] = f->eax; call->in[1] = f->ecx; call->in[2] = f->edx; call->in[3] = f->ebx;
        call->in[4] = f->esi; call->in[5] = f->edi; call->in[6] = f->ebp;
        call->args = (uint32_t)(uintptr_t)(slot + 1);
        o->call = call;
        if (regs_on_entry)
            regs_on_entry(call, row->id);
        memcpy(o->above, slot + 1 + row->pops / 4, sizeof o->above);
    }
    *slot = (uint32_t)(uintptr_t)(regs_code + 16 * (2 * REGS_ROWS + REGS_STUBS) + 16 * (uint32_t)t->top++);
    slot[-1] = regs_target[f->index];           /* the asm returns into it */
    SetLastError(error);
}
/* Answers the frame to go on from: popal, popfl, ret. */
uint32_t __attribute__((used)) regs_leave_c(struct regs_back *f)
{
    DWORD error = GetLastError();
    struct regs_thread_state *t = regs_self();
    struct regs_open *o = &t->open[f->depth];
    struct regs_call *call = o->call;
    struct regs_back back = *f;
    uint32_t to = (uint32_t)(uintptr_t)(&f->depth + 1);         /* the callee's esp */
    int i;

    if ((int)f->depth >= t->top)
        regs_die("a return without its call");
    for (i = (int)f->depth + 1; i < t->top; i++)                /* skipped: neither returned nor claimed */
        if (t->open[i].call)
            t->open[i].call->state = REGS_LOST;
    t->top = (int)f->depth;
    if (call == NULL) {                                         /* an import stub: our leftovers, not its compiler's */
        const uint32_t stub = o->index - 2 * REGS_ROWS;
        uint32_t side = o->side, n = t->stubs[side]++, thread;
        /* Comparing values, a leftover must be the same for the same import call of the same entry call on both sides: counted within that
         * call, not along the thread, where what the harness calls between entries shifts one side. */
        for (i = t->top - 1; regs_scrap && i >= 0; i--)
            if (t->open[i].call) {
                side = t->open[i].call->side;
                n = (t->open[i].call->slot << 24) + (t->open[i].call->n << 8) + t->open[i].call->stubs++;
                break;
            }
        thread = regs_number(t, side);
        if (!(regs_keep[stub] & REGS_ECX)) back.ecx = regs_seed(1000 + stub, thread, n, 1);
        if (!(regs_keep[stub] & REGS_EDX)) back.edx = regs_seed(1000 + stub, thread, n, 2);
        t->side = side;
    } else {
        const struct regs_row *row = &regs_rows[call->slot];

        call->out[0] = f->eax; call->out[1] = f->ecx; call->out[2] = f->edx; call->out[3] = f->ebx;
        call->out[4] = f->esi; call->out[5] = f->edi; call->out[6] = f->ebp;
        call->carry = f->eflags & 1;
        if (call->state == REGS_OPEN)
            call->state = REGS_RETURNED;
        call->popped = (int32_t)(to - o->esp - 4);
        if (call->popped != (int32_t)row->pops) {
            const int32_t more = call->popped - (int32_t)row->pops;
            call->wrong |= 0x80;
            if (call->popped < 0 || more > REGS_GAP)
                regs_die("%s: esp is lost, %d bytes popped", regs_name(o->index), call->popped);
            if (more > 0)               /* the thunk wrote over these words of the harness's frame */
                memcpy((void *)(uintptr_t)(o->esp + 4 + row->pops), o->above, (uint32_t)more);
        }
        if (!(row->compare & REGS_THROUGH)) {
            for (i = 3; i < 7; i++)
                call->wrong |= (uint32_t)(call->out[i] != call->in[i]) << i;
            back.ebx = call->in[3]; back.esi = call->in[4]; back.edi = call->in[5]; back.ebp = call->in[6];
        }
        to = o->esp + 4 + row->pops;
        t->side = call->side;
        if (regs_on_return)
            call->excluded = (uint32_t)regs_on_return(call, row->id);
    }
    back.depth = o->ret;
    to -= sizeof back;
    memcpy((void *)(uintptr_t)to, &back, sizeof back);
    SetLastError(error);
    return to;
}
/* the gap keeps regs_leave_c's own frame clear of the frame it answers when the callee popped too much */
void regs_enter(void);
void regs_leave(void);
__asm__(".text\n_regs_enter:\n\tleal -2048(%esp), %esp\n\tpushl 2052(%esp)\n\tpushl 2052(%esp)\n\tpushfl\n\tpushal\n\tcld\n\t"
        "pushl %esp\n\tcall _regs_enter_c\n\taddl $4, %esp\n\tpopal\n\tpopfl\n\tleal 2056(%esp), %esp\n\tret\n"
        "_regs_leave:\n\tpushfl\n\tpushal\n\tcld\n\tmovl %esp, %eax\n\tsubl $64, %esp\n\tpushl %eax\n\tcall _regs_leave_c\n\t"
        "movl %eax, %esp\n\tpopal\n\tpopfl\n\tret\n");

static uint32_t regs_put(uint32_t index, const void *target)
{
    uint32_t i;

    if (regs_code == NULL) {                    /* every thunk at once, so before the first worker starts */
        const uint32_t n = 2 * REGS_ROWS + REGS_STUBS;
        regs_tls = FlsAlloc(regs_fls_end);
        for (i = 0; i < 2; i++)
            regs_calls[i] = (struct regs_call *)VirtualAlloc(NULL, REGS_CALLS * sizeof(struct regs_call), MEM_COMMIT, PAGE_READWRITE);
        regs_code = (uint8_t *)VirtualAlloc(NULL, 16 * (n + REGS_DEPTH), MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (regs_tls == ~0u || !regs_calls[0] || !regs_calls[1] || !regs_code)
            regs_die("no memory");
        for (i = 0; i < n + REGS_DEPTH; i++) {  /* push number; jmp */
            uint8_t *p = regs_code + 16 * i;
            p[0] = 0x68;
            *(uint32_t *)(p + 1) = i < n ? i : i - n;
            p[5] = 0xe9;
            *(int32_t *)(p + 6) = (int32_t)((uint8_t *)(i < n ? regs_enter : regs_leave) - (p + 10));
        }
    }
    regs_target[index] = (uint32_t)(uintptr_t)target;
    return (uint32_t)(uintptr_t)(regs_code + 16 * index);
}
/* An import stub that leaves the same seeded ecx and edx on both sides, new ones for each call (with regs_scrap, the same for the same call of one entry call); `keep` (REGS_ECX, REGS_EDX): its own result. */
static __attribute__((unused)) void *regs_stub(const void *stub, uint32_t keep)
{
    if (regs_nstubs == REGS_STUBS)
        regs_die("too many import stubs");
    regs_keep[regs_nstubs] = keep;
    return (void *)(uintptr_t)regs_put(2 * REGS_ROWS + regs_nstubs++, stub);
}

/* HOST +0x218 and +0x21c leave an ecx of their own, so their stubs keep it (REGS_ECX): 0 after +0x218's rep stos, and after +0x21c what the
 * CD's MSVCRT memmove (780051ce) leaves, the dwords still to move if under 8, else 0.  REGS_HOST_STUB(name) is the stub; name_ecx does the
 * work and answers that ecx, and eax is the service's 0. */
#define REGS_HOST_STUB(name) void name(void); __asm__(".text\n_" #name ":\n\tpushl 12(%esp)\n\tpushl 12(%esp)\n\tpushl 12(%esp)\n\t" \
    "call _" #name "_ecx@12\n\tmovl %eax, %ecx\n\txorl %eax, %eax\n\tret $12\n")
static __attribute__((unused)) uint32_t regs_memmove_ecx(const void *d, const void *s, uint32_t n)
{
    const uint32_t to = (uint32_t)(uintptr_t)d, from = (uint32_t)(uintptr_t)s;
    uint32_t dwords;

    if (to > from && to < from + n) {           /* backwards, from the end */
        if (((to + n) & 3) && n < 4)
            return n;
        dwords = (n - ((to + n) & 3)) >> 2;     /* 78009380: the end's odd bytes go first */
        return dwords < 8 ? 0u - dwords : 0;
    }
    if ((to & 3) && n < 4)
        return n - 4;
    dwords = (to & 3 ? n - (4 - (to & 3)) : n) >> 2;
    return dwords < 8 ? dwords : 0;
}

/* The one function of `module` called `name` (_name or _name@N), by its symbol table. */
static __attribute__((unused)) uint32_t regs_symbol(HMODULE module, const char *name)
{
    static char path[MAX_PATH];
    static uint8_t *file;
    static HMODULE read;
    static uint32_t table, count, sections;
    const size_t length = strlen(name);
    uint32_t i, here, found = 0;

    if (read != module || file == NULL) {
        FILE *f;
        long size = 0;
        char now[MAX_PATH];
        GetModuleFileNameA(module, now, sizeof now);
        f = fopen(now, "rb");
        if (f == NULL || fseek(f, 0, SEEK_END) || (size = ftell(f)) <= 0 || !(file = (uint8_t *)realloc(file, (size_t)size + 1)) ||
            fseek(f, 0, SEEK_SET) || fread(file, 1, (size_t)size, f) != (size_t)size)
            regs_die("cannot read %s", now);
        fclose(f);
        file[size] = 0;
        strcpy(path, now);
        read = module;
        i = *(uint32_t *)(file + 0x3c);
        table = *(uint32_t *)(file + i + 12);
        count = *(uint32_t *)(file + i + 16);
        sections = i + 24 + *(uint16_t *)(file + i + 20);
    }
    for (i = 0; i < count; i += 1u + file[table + 18 * i + 17]) {
        const uint8_t *s = file + table + 18 * i;
        const char *is = *(const uint32_t *)s ? (const char *)s : (const char *)file + table + 18 * count + *(const uint32_t *)(s + 4);
        const size_t room = *(const uint32_t *)s ? 8 : (size_t)-1;
        const int16_t section = *(const int16_t *)(s + 12);
        if (section < 1 || is[0] != '_' || length + 1 > room || strncmp(is + 1, name, length) ||
            (length + 1 < room && is[length + 1] && is[length + 1] != '@'))
            continue;
        here = (uint32_t)(uintptr_t)module + *(const uint32_t *)(file + sections + 40 * (section - 1) + 12) + *(const uint32_t *)(s + 8);
        if (found && found != here)             /* an adapter has two names, _name and _name@N */
            regs_die("%s holds more than one %s", path, name);
        found = here;
    }
    if (!found)
        regs_die("%s holds no %s", path, name);
    return found;
}
static uint32_t regs_find(const char *module, int factory, uint32_t id)
{
    uint32_t i;

    for (i = 0; i < REGS_ROWS; i++)
        if (!strcmp(regs_rows[i].module, module) && regs_is_factory(i) == factory && regs_rows[i].id == id)
            return i;
    regs_die("%s +%02x has no row in regs_entries.inc", module, id);
    return 0;
}
/* The summary line the break runners read. */
static void regs_summary(uint32_t differ) { printf("registers: %u differ\n", differ); fflush(stdout); }

/* Something the harness cannot go on from: ours differs, or retail does not do what the list says. */
#define regs_fail(side, ...) \
    do { \
        printf("registers: "); printf(__VA_ARGS__); printf("\n"); \
        regs_wrong_calls(); \
        if (!(side)) regs_die("retail is not what the list says"); \
        regs_summary(regs_bad + 1); fflush(NULL); TerminateProcess(GetCurrentProcess(), 1); \
    } while (0)
static __attribute__((unused)) void regs_wrong_calls(void);
static __attribute__((unused)) uint32_t regs_compare(void);

/* `target` is `module`'s entry `id` on this side; answers the thunk to call. */
static __attribute__((unused)) uint32_t regs_bind(const char *module, int factory, uint32_t id, int ours, HMODULE base, uint32_t target)
{
    const uint32_t row = regs_find(module, factory, id);

    if (target != (ours && regs_rows[row].function ? regs_symbol(base, regs_rows[row].function) : (uint32_t)(uintptr_t)base + regs_rows[row].rva))
        regs_fail(ours, "%s on %s side is not the list's function", regs_name(2 * row), ours ? "our" : "retail's");
    return regs_put(2 * row + (uint32_t)ours, (const void *)(uintptr_t)target);
}
/* A copy of `link` (`size` bytes) whose entries, +4, +8 and +0x18 on, go through thunks.  Every cell the list has must hold its function, so
 * a null or a pointer to no code fails; a cell with code that the list has not is refused, any other is copied.  The dialog
 * table is checked against the list, id by id with its order, flags and end, and its factories are bound: call them through regs_factory. */
static __attribute__((unused)) void *regs_wrap(const char *module, const void *link, uint32_t size, int ours)
{
    uint32_t *copy = (uint32_t *)malloc(size), i;
    const uint32_t *dialog = NULL;
    MEMORY_BASIC_INFORMATION info;
    HMODULE base;

    if (copy == NULL || !VirtualQuery(link, &info, sizeof info))
        regs_die("no table");
    base = (HMODULE)info.AllocationBase;
    memcpy(copy, link, size);
    for (i = 0; i < REGS_ROWS; i++)
        if (!strcmp(regs_rows[i].module, module) && !regs_is_factory(i)) {
            if (regs_rows[i].id + 4 > size)
                regs_die("%s is past the table's end", regs_name(2 * i));
            regs_bind(module, 0, regs_rows[i].id, ours, base, copy[regs_rows[i].id / 4]);
        }
    for (i = 1; i < size / 4; i++)
        if ((i < 3 || i > 5) && copy[i] && VirtualQuery((const void *)(uintptr_t)copy[i], &info, sizeof info) && info.Protect & 0xf0)
            copy[i] = regs_bind(module, 0, i * 4, ours, base, copy[i]);
    for (i = 0; i < REGS_ROWS; i++)
        if (!strcmp(regs_rows[i].module, module) && regs_is_factory(i)) {
            if (dialog == NULL)
                dialog = (const uint32_t *)(uintptr_t)copy[5];
            if (dialog == NULL || dialog[0] != regs_rows[i].id || dialog[2] != regs_rows[i].flags)
                regs_fail(ours, "%s: the dialog table holds %x, flags %x there", regs_name(2 * i), dialog ? dialog[0] : 0, dialog ? dialog[2] : 0);
            regs_bind(module, 1, dialog[0], ours, base, dialog[1]);
            dialog += 3;
        }
    if (dialog && dialog[0])
        regs_fail(ours, "%s: the dialog table goes on with %x", module, dialog[0]);
    return copy;
}
/* MP_DIALOG 110a answers its module's own block of five windows, retail's at 2234a0b8 (223411ca). */
static __attribute__((unused)) const char *regs_block(const HWND *windows, uint32_t block)
{
    uint32_t i, k;

    if ((uint32_t)(uintptr_t)windows != block)
        return "is not its module's block";
    if (IsBadReadPtr(windows, 24) || windows[5])
        return "is no block of five windows";
    for (i = 0; i < 5; i++)
        for (k = 0; k < i; k++)
            if (windows[k] == windows[i])
                return "holds one window twice";
    return NULL;
}
/* The thunk of a bound entry, by its own address. */
static __attribute__((unused)) uint32_t regs_thunk(uint32_t target)
{
    uint32_t i;

    for (i = 0; i < 2 * REGS_ROWS; i++)
        if (regs_target[i] == target && target)
            return (uint32_t)(uintptr_t)(regs_code + 16 * i);
    regs_die("%08x is no entry that was bound", target);
    return 0;
}

struct regs_windows { uint32_t n; HWND window[4096]; };
static BOOL CALLBACK regs_window(HWND window, LPARAM list)
{
    struct regs_windows *w = (struct regs_windows *)list;
    if (w->n == sizeof w->window / sizeof w->window[0])
        regs_die("too many windows");
    w->window[w->n++] = window;
    return TRUE;
}
/* MFC42: CWnd +0x20 is the window, CDialog +0x44 the template it was created from. */
static __attribute__((unused)) const char *regs_dialog(const struct regs_row *row, uint32_t side, const uint8_t *object, HMODULE base,
                                                     uint32_t dialog, const void *descriptor)
{
    return object == NULL ? "has no object" :
           dialog != row->dialog ? "has another template" :
           !side && base && *(const uint32_t *)object != (uint32_t)(uintptr_t)base + row->vtable ? "is of another class" :
           row->descriptor && *(const void *const *)(object + row->descriptor) != descriptor ? "holds another descriptor" :
           row->kind_at && *(const uint32_t *)(object + row->kind_at) != row->kind_is ? "is of another kind" : NULL;
}
static __attribute__((unused)) const struct regs_row *regs_row_of(uint32_t thunk)
{
    return &regs_rows[(thunk - (uint32_t)(uintptr_t)regs_code) / 32];
}
/* The same of a harness whose windows are made up: `object` is what this call built, `result` its answer; retail NULL: a stub has replaced
 * the class. */
static __attribute__((unused)) void regs_built(uint32_t thunk, uint32_t result, const void *object, HMODULE retail, uint32_t dialog, const void *descriptor)
{
    const uint32_t index = (thunk - (uint32_t)(uintptr_t)regs_code) / 16;
    const char *wrong = result != ((const uint32_t *)object)[8] ? "is not this object's window" :
                        regs_dialog(regs_row_of(thunk), index & 1, (const uint8_t *)object, retail, dialog, descriptor);
    if (wrong)
        regs_fail(index & 1, "%s: its answer %08x %s", regs_name(index), result, wrong);
}
/* A bound factory called by its own address, which the harness has checked as it likes.  The answer must be this call's: a window that was not
 * there before, whose object is what the list says.  The registers are looked at first. */
static __attribute__((unused)) uint32_t regs_factory(uint32_t target, uint32_t parent, const void *descriptor)
{
    static struct regs_windows before;
    struct regs_windows seen;
    const uint32_t thunk = regs_thunk(target), index = (thunk - (uint32_t)(uintptr_t)regs_code) / 16, side = index & 1;
    const struct regs_row *row = &regs_rows[index / 2];
    uint32_t result, i, k, count = 1;
    const HWND *windows;
    HWND one;

    before.n = 0;
    EnumChildWindows(GetDesktopWindow(), regs_window, (LPARAM)&before);
    seen.n = before.n;
    memcpy(seen.window, before.window, before.n * sizeof before.window[0]);     /* a factory may run another inside it */
    result = ((uint32_t (__stdcall *)(uint32_t, const void *))(uintptr_t)thunk)(parent, descriptor);
    if (result == 0)
        return 0;                               /* regs_compare: null on both sides or on neither */
    one = (HWND)(uintptr_t)result;
    windows = &one;
    if (!strcmp(row->function, "fs98_mpdialog_flow_create")) {
        MEMORY_BASIC_INFORMATION info;
        const char *wrong;
        VirtualQuery((const void *)(uintptr_t)target, &info, sizeof info);
        windows = (const HWND *)(uintptr_t)result;
        count = 5;
        wrong = regs_block(windows, side ? regs_symbol((HMODULE)info.AllocationBase, "s_flow_hwnds") : target - row->rva + 0xa0b8);
        if (wrong)
            regs_fail(side, "%s: its answer %08x %s", regs_name(index), result, wrong);
    }
    for (i = 0; i < count; i++) {
        const char *wrong = IsWindow(windows[i]) ? NULL : "is no window";
        for (k = 0; k < seen.n && !wrong; k++)
            if (seen.window[k] == windows[i])
                wrong = "was there before the call";
        if (!wrong && row->dialog) {
            HMODULE mfc = GetModuleHandleA("mfc42.dll");
            const uint8_t *object = (const uint8_t *)((void *(__stdcall *)(HWND))(void *)GetProcAddress(mfc, (const char *)2864))(windows[i]);
            wrong = regs_dialog(row, side, object, (HMODULE)(uintptr_t)(target - row->rva), object ? *(const uint32_t *)(object + 0x44) : 0, descriptor);
        }
        if (!wrong && !strcmp(row->module, "MPCHAT")) {
            char class_name[16] = "";
            GetClassNameA(windows[i], class_name, sizeof class_name);
            wrong = strcmp(class_name, "FS98MPCHAT") ? "is of another class" : NULL;
        }
        if (wrong)
            regs_fail(side, "%s: its answer %08x %s", regs_name(index), (uint32_t)(uintptr_t)windows[i], wrong);
    }
    return result;
}

/* For a harness that has ours linked in and retail unresolved, so has no init and deinit to call: the real DLLs of both sides, through their
 * Linkages, whose dialog tables regs_wrap checks.  HOST is the two services they call, counted. */
static uint32_t regs_lives[2], regs_life;
static void __stdcall regs_life_register(void *link, HMODULE *module)
{
    regs_lives[regs_life] += 1;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const char *)link, module);
}
static void __stdcall regs_life_release(uint32_t module) { regs_lives[regs_life] += module ? 0x100 : 0x10000; }
static void regs_life_other(void) { regs_die("init or deinit calls another HOST service"); }
static HMODULE regs_load(const char *path)
{
    char full[MAX_PATH];
    HMODULE module;
    GetFullPathNameA(path, sizeof full, full, NULL);
    module = LoadLibraryA(full);
    if (module == NULL)
        regs_die("cannot load %s, error %lu", path, GetLastError());
    return module;
}
static __attribute__((unused)) void regs_lifecycle(const char *module, const char *retail, const char *ours)
{
    static uint32_t host[0x340 / 4], global[0x1400 / 4];
    HMODULE dll[4];
    char directory[MAX_PATH];
    uint32_t i, k;
    struct { uint32_t id; void (*init)(void), (*deinit)(void); } *link[2];

    for (i = 0; i < sizeof host / 4; i++)
        host[i] = (uint32_t)(uintptr_t)regs_life_other;
    host[0x298 / 4] = (uint32_t)(uintptr_t)regs_life_register;
    host[0x29c / 4] = (uint32_t)(uintptr_t)regs_life_release;
    GetFullPathNameA("orig", sizeof directory, directory, NULL);
    SetDllDirectoryA(directory);
    dll[3] = regs_load("cd\\mfc42.dll");
    dll[2] = regs_load("orig\\SIMSUI.DLL");
    dll[0] = regs_load(retail);
    dll[1] = regs_load(ours);
    for (i = 0; i < 3; i++) {
        uint32_t *imports = (uint32_t *)(uintptr_t)GetProcAddress(dll[i], "ImportTable");
        if (imports == NULL || imports[0] != 1 || imports[2] != 2)
            regs_die("%s: other imports", module);
        imports[1] = (uint32_t)(uintptr_t)host;
        imports[3] = (uint32_t)(uintptr_t)global;
    }
    for (i = 0; i < 2; i++)
        link[i] = regs_wrap(module, (const void *)(uintptr_t)GetProcAddress(dll[i], "Linkage"), 0x18, (int)i);
    for (k = 0; k < 4; k++) {
        for (regs_life = 0; regs_life < 2; regs_life++) {
            link[regs_life]->init();
            link[regs_life]->deinit();
            link[regs_life]->deinit();          /* the module is released once */
        }
        regs_compare();
    }
    if (regs_lives[0] != 0x404 || regs_lives[1] != regs_lives[0])
        regs_fail(regs_lives[0] == 0x404, "%s init and deinit: registered and released %x, retail %x", module, regs_lives[1], regs_lives[0]);
    for (i = 0; i < 4; i++)
        FreeLibrary(dll[i]);
    SetDllDirectoryA(NULL);
    if (GetModuleHandleA(retail + strlen("orig/English/")))
        regs_die("%s is still loaded", retail);
}
/* The rows of the module's factories bound to `ours`, the functions this program calls: one by its name. */
static __attribute__((unused)) void regs_bind_factory(const char *module, const char *function, HMODULE retail, uint32_t ours)
{
    uint32_t i;

    for (i = 0; i < REGS_ROWS && !(regs_is_factory(i) && !strcmp(regs_rows[i].module, module) && !strcmp(regs_rows[i].function, function)); i++);
    if (i == REGS_ROWS)
        regs_die("%s has no row in regs_entries.inc", function);
    regs_bind(module, 1, regs_rows[i].id, 0, retail, (uint32_t)(uintptr_t)retail + regs_rows[i].rva);
    regs_bind(module, 1, regs_rows[i].id, 1, GetModuleHandleA(NULL), ours);
}

static int regs_order(const void *x, const void *y)
{
    const struct regs_call *a = (const struct regs_call *)x, *b = (const struct regs_call *)y;
    return a->thread != b->thread ? (a->thread < b->thread ? -1 : 1) : a->slot != b->slot ? (a->slot < b->slot ? -1 : 1) :
           a->n != b->n ? (a->n < b->n ? -1 : 1) : 0;
}
static uint8_t regs_said[REGS_ROWS];
/* One finding: the first four of an entry are printed. */
#define regs_differ(call, ...) \
    do { \
        regs_bad++; \
        if (regs_said[(call)->slot] < 4 && ++regs_said[(call)->slot]) { \
            printf("registers: %s, %s, comparison %u call %u: ", regs_name(2 * (call)->slot), (call)->side ? "ours" : "retail", regs_epoch, (call)->n); \
            printf(__VA_ARGS__); printf("\n"); \
        } \
    } while (0)
/* What is wrong with a call by itself. */
static void regs_wrong_call(const struct regs_call *c)
{
    int k;

    for (k = 3; k < 7; k++)
        if (c->wrong >> k & 1)
            regs_differ(c, "%s %08x, was %08x", regs_names[k], c->out[k], c->in[k]);
    if (c->wrong & 0x80)
        regs_differ(c, "popped %d bytes, not %u", c->popped, regs_rows[c->slot].pops);
}
static void regs_wrong_calls(void)
{
    LONG i;
    int side;

    for (side = 0; side < 2; side++)
        for (i = 0; i < regs_used[side]; i++)
            regs_wrong_call(&regs_calls[side][i]);
}
static __attribute__((unused)) void regs_images(const void *retail, const void *ours, uint32_t size)
{
    const void *at[2] = { retail, ours };
    int side;

    for (side = 0; side < 2; side++) {
        MEMORY_BASIC_INFORMATION info;
        if (!VirtualQuery(at[side], &info, sizeof info))
            regs_die("no image");
        regs_image[side] = (const uint8_t *)at[side];
        regs_module[side] = (const uint8_t *)info.AllocationBase;
    }
    regs_image_size = size;
    regs_module_size = 0;
    if (*(const uint16_t *)regs_module[0] == IMAGE_DOS_SIGNATURE)
        regs_module_size = ((const IMAGE_NT_HEADERS *)(regs_module[0] + ((const IMAGE_DOS_HEADER *)regs_module[0])->e_lfanew))->OptionalHeader.SizeOfImage;
}
static void regs_read_pins(void)
{
    uint32_t list, i, r;

    for (list = 0; list < 2; list++) {
        char path[MAX_PATH + 64], line[200], module[24], reg[8];
        FILE *f;
        snprintf(path, sizeof path, "%s/tools/%s", regs_started_in, regs_lists[list]);
        if ((f = fopen(path, "r")) == NULL) {           /* a harness runs in bin/<directory> */
            snprintf(path, sizeof path, "%s/../../tools/%s", regs_started_in, regs_lists[list]);
            if ((f = fopen(path, "r")) == NULL)
                continue;                               /* no list: nothing is pinned */
        }
        while (fgets(line, sizeof line, f)) {
            unsigned offset;
            if (line[0] == '#' || line[0] == '\n' || line[0] == '\r')
                continue;
            if (sscanf(line, "%23s %x %7s", module, &offset, reg) != 3)
                regs_die("%s: %s", regs_lists[list], line);
            for (i = 0; i < REGS_ROWS && !(!strcmp(regs_rows[i].module, module) && !regs_is_factory(i) && regs_rows[i].id == offset); i++);
            for (r = 0; r < 3 && strcmp(regs_names[r], reg); r++);
            if (i == REGS_ROWS || r == 3)
                regs_die("%s: no such entry or register: %s", regs_lists[list], line);
            regs_pinned[list][i] |= (uint8_t)(1u << r);
        }
        fclose(f);
    }
    regs_pins_read = 1;
}
static void regs_pair(const struct regs_call *a, const struct regs_call *b)
{
    const struct regs_row *row = &regs_rows[a->slot];
    struct regs_total *ta = &regs_totals[0][a->slot], *tb = &regs_totals[1][b->slot];
    const uint32_t scrap = regs_scrap ? regs_scrap(a, row->id) : 0;
    int k;

    if (a->excluded != b->excluded || a->given != b->given)
        regs_differ(b, "excluded %x and given %x, on retail's side %x and %x", b->excluded, b->given, a->excluded, a->given);
    if (regs_is_factory(a->slot) && !a->out[0] != !b->out[0])
        regs_differ(b, "answers %08x, retail %08x", b->out[0], a->out[0]);
    if (row->compare & REGS_VALUE && a->out[0] != b->out[0])
        regs_differ(b, "eax %08x, retail %08x", b->out[0], a->out[0]);
    if (regs_rule && regs_rule(a, b, row->id))
        regs_differ(b, "against this entry's own rule");
    for (k = 0; k < 7; k++) {
        const int kept[2] = { a->out[k] == a->in[k], b->out[k] == b->in[k] };

        if (k < 3 && (a->excluded | b->excluded) >> k & 1) {
            ta->excluded[k]++;
            tb->excluded[k]++;
            continue;
        }
        if (k < 3 && (a->given & b->given) >> k & 1 && a->in[k] != b->in[k])
            regs_differ(b, "%s given %08x, on retail's side %08x", regs_names[k], b->in[k], a->in[k]);
        ta->kept[k] += (uint32_t)kept[0];
        tb->kept[k] += (uint32_t)kept[1];
        if (k < 3 && !kept[0] && regs_scrap) {
            if (scrap >> k & 1) {
                ta->unsure[k]++;
                tb->unsure[k]++;
            } else if (a->out[k] != b->out[k] || regs_retails(b->out[k])) {
                tb->value[k]++;
                if (regs_pinned[1][b->slot] >> k & 1)
                    regs_met[1][b->slot] |= (uint8_t)(1u << k);
                else {
                    static uint8_t said[REGS_ROWS][3];
                    regs_bad++;
                    if (said[b->slot][k] < 3 && ++said[b->slot][k])
                        printf("registers: %s, ours, comparison %u call %u: %s %08x, retail %08x (given %08x %08x %08x)\n", regs_name(2 * b->slot + 1),
                               regs_epoch, b->n, regs_names[k], b->out[k], a->out[k], b->in[0], b->in[1], b->in[2]);
                }
            }
        }
        if (k < 3 && kept[0] && a->given >> k & 1) {
            ta->given[k]++;
            tb->given[k] += (uint32_t)kept[1];
        }
        if (!kept[0] || kept[1] || (k < 3 ? !(row->compare >> k & 1) : !(row->compare & REGS_THROUGH)))
            continue;
        if (k >= 3) {
            regs_differ(b, "%s lost, %08x, was %08x", regs_names[k], b->out[k], b->in[k]);
            continue;
        }
        if (regs_nlosses == regs_room) {
            regs_room = regs_room ? 2 * regs_room : 1024;
            regs_losses = (struct regs_loss *)realloc(regs_losses, regs_room * sizeof *regs_losses);
            if (regs_losses == NULL)
                regs_die("no memory for %u losses", regs_room);
        }
        {
            const struct regs_loss loss = { regs_epoch, a->thread, a->slot, a->n, (uint32_t)k };
            regs_losses[regs_nlosses++] = loss;
        }
    }
    ta->compared++;
    tb->compared++;
}
/* Both sides of a scenario have run, and no call is open.  Answers the findings so far, losses that wait for the repeat included. */
static __attribute__((noinline, unused)) uint32_t regs_compare(void)
{
    struct regs_thread_state *t;
    const LONG n = regs_used[0], m = regs_used[1];
    LONG i, k;

    if (regs_code == NULL)
        regs_die("a comparison with nothing wrapped");
    if (!regs_pins_read)
        regs_read_pins();
    EnterCriticalSection(&regs_lock);
    for (t = regs_list; t; t = t->next) {
        /* a call of this thread whose frame is gone was unwound past and not declared: a finding below.  Were it open, this function's
         * return address and ebp would both be under its esp */
        while (t == FlsGetValue(regs_tls) && t->top && t->open[t->top - 1].esp < (uint32_t)(uintptr_t)__builtin_frame_address(0) + 8)
            t->top--;
        if (t->top)
            regs_die("%s is open across a comparison", regs_name(t->open[t->top - 1].index));
        if (t->given)
            regs_die("a register was given and no entry called");
    }
    LeaveCriticalSection(&regs_lock);
    for (k = 0; k < 2; k++)
        for (i = 0; i < regs_used[k]; i++) {
            const struct regs_call *c = &regs_calls[k][i];
            struct regs_total *total = &regs_totals[k][c->slot];
            total->tried++;
            total->returned += c->state == REGS_RETURNED;
            total->unwound += c->state == REGS_UNWOUND;
            if (c->state == REGS_LOST || c->state == REGS_OPEN)
                regs_differ(c, "neither returned nor claimed by a recovery place");
            regs_wrong_call(c);
        }
    for (i = 0; i < n && i < m && !regs_order(&regs_calls[0][i], &regs_calls[1][i]); i++);
    if (i < n || i < m) {                       /* threads ran in another order, or one side called more */
        qsort(regs_calls[0], (size_t)n, sizeof(struct regs_call), regs_order);
        qsort(regs_calls[1], (size_t)m, sizeof(struct regs_call), regs_order);
    }
    for (i = k = 0; i < n || k < m;) {
        const struct regs_call *a = &regs_calls[0][i], *b = &regs_calls[1][k];
        const int order = i == n ? 1 : k == m ? -1 : regs_order(a, b);
        if (order)
            regs_differ(order < 0 ? a : b, "the other side makes no such call");
        else if (a->state != b->state)
            regs_differ(b, "%s, on retail's side it %s", b->state == REGS_RETURNED ? "returned" : "did not return",
                        a->state == REGS_RETURNED ? "returned" : "did not");
        else if (a->state == REGS_RETURNED)
            regs_pair(a, b);
        i += order <= 0;
        k += order >= 0;
    }
    regs_used[0] = regs_used[1] = regs_threads[0] = regs_threads[1] = 0;
    regs_epoch++;
    return regs_bad + regs_nlosses;
}

static int regs_loss_order(const void *x, const void *y)
{
    const uint32_t *a = (const uint32_t *)x, *b = (const uint32_t *)y;
    uint32_t i;
    for (i = 0; i < sizeof(struct regs_loss) / 4 && a[i] == b[i]; i++);
    return i == sizeof(struct regs_loss) / 4 ? 0 : a[i] < b[i] ? -1 : 1;
}
/* The losses again, from this program run with every seed complemented: only those at the same call in both runs count.  The repeat must have
 * found nothing else, and its list must be whole. */
static uint32_t regs_repeat(void)
{
    struct regs_loss *again;
    const uint32_t n = regs_nlosses;
    const char *into = getenv("REGS_REPEAT");
    char path[MAX_PATH], directory[MAX_PATH];
    STARTUPINFOA start;
    PROCESS_INFORMATION process;
    uint32_t i, k, m = 0, confirmed = 0, per[3] = { 0 }, said[REGS_ROWS] = { 0 };
    DWORD code = 0;
    FILE *f;

    if (into) {
        f = fopen(into, "wb");
        if (f == NULL || fwrite(&n, 4, 1, f) != 1 || (n && fwrite(regs_losses, sizeof *regs_losses, n, f) != n) || fclose(f))
            regs_die("cannot write %s", into);
        return 0;
    }
    if (n == 0)
        return 0;
    printf("registers: %u losses, run again with every seed complemented\n", n);
    fflush(NULL);
    if (!GetTempPathA(sizeof directory, directory) || !GetTempFileNameA(directory, "reg", 0, path) || !SetEnvironmentVariableA("REGS_REPEAT", path))
        regs_die("no temporary file");
    memset(&start, 0, sizeof start);
    start.cb = sizeof start;
    start.dwFlags = STARTF_USESTDHANDLES;       /* no handles: the repeat prints nowhere */
    if (!CreateProcessA(NULL, GetCommandLineA(), NULL, NULL, FALSE, 0, NULL, regs_started_in, &start, &process))
        regs_die("cannot run this program again");
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &code);
    f = fopen(path, "rb");
    if (code > 1 || f == NULL || fread(&m, 4, 1, f) != 1)
        regs_die("the repeat did not finish, exit %lu", code);
    again = (struct regs_loss *)calloc((size_t)m + 1, sizeof *again);
    if (again == NULL || fread(again, 1, ((size_t)m + 1) * sizeof *again, f) != m * sizeof *again)
        regs_die("the repeat's list of %u losses is not whole", m);
    fclose(f);
    DeleteFileA(path);
    if (code) {
        printf("registers: the repeat found more than losses, exit %lu\n", code);
        regs_bad += regs_bad == 0;              /* else this run found it too, and fails already */
    }
    qsort(regs_losses, n, sizeof *regs_losses, regs_loss_order);
    qsort(again, m, sizeof *again, regs_loss_order);
    for (i = k = 0; i < n; i++) {
        while (k < m && regs_loss_order(&again[k], &regs_losses[i]) < 0)
            k++;
        if (k == m || regs_loss_order(&again[k], &regs_losses[i]))
            continue;
        regs_totals[1][regs_losses[i].slot].lost[regs_losses[i].reg]++;
        if (regs_pinned[0][regs_losses[i].slot] >> regs_losses[i].reg & 1) {
            regs_met[0][regs_losses[i].slot] |= (uint8_t)(1u << regs_losses[i].reg);
            continue;
        }
        per[regs_losses[i].reg]++;
        confirmed++;
        if (said[regs_losses[i].slot]++ < 4)
            printf("registers: %s, ours, comparison %u call %u: %s lost, retail keeps it\n", regs_name(2 * regs_losses[i].slot),
                   regs_losses[i].epoch, regs_losses[i].n, regs_names[regs_losses[i].reg]);
    }
    printf("registers: %u of the %u losses again at the same call (eax %u, ecx %u, edx %u)\n", confirmed, n, per[0], per[1], per[2]);
    free(again);
    return confirmed;
}
/* The run's end: one line an entry, retail/ours, then what the run found.  Every entry the list gives this program must have returned on both
 * sides, and each returned call must have been compared. */
#define regs_report() regs_report_for(__BASE_FILE__)
static __attribute__((unused)) uint32_t regs_report_for(const char *program)
{
    const char *slash = strrchr(program, '/');
    char name[64];
    uint32_t i, k;

    if (regs_used[0] || regs_used[1])
        regs_die("%ld and %ld calls were never compared", (long)regs_used[0], (long)regs_used[1]);
    snprintf(name, sizeof name, "%s", slash ? slash + 1 : program);
    name[strcspn(name, ".")] = 0;
    printf("registers, entry by entry (tried returned unwound compared, retail/ours; kept: of the compared calls, in how many):\n");
    for (i = 0; i < REGS_ROWS; i++) {
        const struct regs_total *a = &regs_totals[0][i], *b = &regs_totals[1][i];
        const char *at = strstr(regs_rows[i].harness, name);
        const int ours = at != NULL && strchr(",", at[strlen(name)]) != NULL && (at == regs_rows[i].harness || at[-1] == ',');
        const char *wrong;

        wrong = ours && !(a->returned && b->returned) ? "  NOT CALLED" :
                            a->tried != b->tried || a->returned != b->returned || a->unwound != b->unwound ? "  UNEQUAL" :
                            a->tried != a->returned + a->unwound || a->compared != a->returned || b->compared != b->returned ? "  UNBALANCED" : "";

        if (!ours && !a->tried && !b->tried)
            continue;
        printf("  %s: %u/%u %u/%u %u/%u %u/%u kept", regs_name(2 * i), a->tried, b->tried, a->returned, b->returned, a->unwound, b->unwound,
               a->compared, b->compared);
        for (k = 0; k < 7; k++) {
            if (a->kept[k] | b->kept[k])
                printf(" %s %u/%u%s", regs_names[k], a->kept[k], b->kept[k], k < 3 && !(regs_rows[i].compare >> k & 1) ? " (not compared)" : "");
            if (k < 3 && (a->given[k] | b->given[k]))
                printf(" (given %u/%u)", a->given[k], b->given[k]);
            if (a->excluded[k] | b->excluded[k])
                printf(" [%s left out %u/%u]", regs_names[k], a->excluded[k], b->excluded[k]);
        }
        for (k = 0; k < 3; k++)
            if (b->unsure[k])
                printf(" [%s no definite value %u]", regs_names[k], b->unsure[k]);
        printf("%s\n", wrong);
        regs_bad += *wrong != 0;
    }
    if (regs_unclaimed) {
        printf("registers: %ld calls ended with their thread\n", (long)regs_unclaimed);
        regs_bad++;
    }
    i = regs_repeat();                          /* which may add to regs_bad itself */
    regs_bad += i;
    for (i = 0; i < REGS_ROWS && !getenv("REGS_REPEAT"); i++) {
        const char *at = strstr(regs_rows[i].harness, name);
        const int ours = at != NULL && strchr(",", at[strlen(name)]) != NULL && (at == regs_rows[i].harness || at[-1] == ',');
        uint32_t list;

        for (list = 0; list < 2; list++)
            for (k = 0; k < 3; k++) {
                const uint32_t calls = list ? regs_totals[1][i].value[k] : regs_totals[1][i].lost[k];
                if (calls)
                    printf("registers: %s %s %s %s on %u calls%s\n", regs_name(2 * i), regs_names[k], list ? "differs in value" : "lost", regs_lists[list],
                           calls, regs_pinned[list][i] >> k & 1 ? " (pinned)" : "");
                if (ours && regs_pinned[list][i] >> k & 1 && !(regs_met[list][i] >> k & 1)) {
                    printf("registers: %s %s has a row in %s and does not differ\n", regs_name(2 * i), regs_names[k], regs_lists[list]);
                    regs_bad++;
                }
            }
    }
    regs_summary(regs_bad);
    return regs_bad;
}
#endif
