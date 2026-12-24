/* What every Linkage entry leaves in the registers, as FRAMELOCK_REGS sees it in the game: regs_wrap copies a module's
 * Linkage with each entry behind a thunk, which seeds eax, ecx and edx and records what comes back.  regs_report applies
 * tools/reg_contracts.py's rule: a register retail kept on every call must be kept by ours.
 * The way in is assembly alone, since FE's +0x84 and +0x88 read what lies below their entry's esp.
 * One thread only.  A call that a fault, a throw or a longjmp leaves is never counted; its frame, known by its esp,
 * goes at the next call or return. */
#ifndef REGSLOTS_H
#define REGSLOTS_H
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define REGS_MAX 64
struct regs_call {
    uint32_t slot, ret, in[7], out[7], carry, esp;    /* eax ecx edx ebx esi edi ebp */
};
struct regs_frame { uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax, eflags, ret; };

uint32_t regs_rng = 1, regs_target[2 * REGS_MAX];       /* slot: Linkage offset / 4, + REGS_MAX on our side */
struct regs_call regs_stack[256], *regs_top = regs_stack;
uint32_t regs_thread;
static uint32_t regs_calls[2 * REGS_MAX], regs_kept[2 * REGS_MAX][7], regs_excluded[2 * REGS_MAX][7];

/* The harness's own: one entry has come back.  Returns the registers with a documented reason not to be compared, a bit
 * each in out[]'s order. */
#define REGS_ECX 2
#define REGS_EDX 4
static int regs_seen(const struct regs_call *call, uint32_t offset);

void regs_enter(void);
__asm__(".text\n_regs_enter:\n\t"
        "movl %fs:0x24, %eax\n\tcmpl _regs_thread, %eax\n\tjne 3f\n\t"
        "movl _regs_top, %eax\n"
        "1:\n\tcmpl $_regs_stack, %eax\n\tjbe 2f\n\tcmpl %esp, -4(%eax)\n\tja 2f\n\tsubl $72, %eax\n\tjmp 1b\n"
        "2:\n\tcmpl $_regs_stack+72*256, %eax\n\tjae 3f\n\t"
        "movl %esp, 68(%eax)\n\tleal 72(%eax), %edx\n\tmovl %edx, _regs_top\n\t"
        "popl (%eax)\n\tpopl 4(%eax)\n\t"
        "movl %ebx, 20(%eax)\n\tmovl %esi, 24(%eax)\n\tmovl %edi, 28(%eax)\n\tmovl %ebp, 32(%eax)\n\t"
        "movl (%eax), %ecx\n\tpushl $_regs_leave\n\tpushl _regs_target(,%ecx,4)\n\t"
        "movl %eax, %edx\n\timull $0x19660d, _regs_rng, %eax\n\taddl $0x3c6ef35f, %eax\n\tmovl %eax, _regs_rng\n\t"
        "movl %eax, 8(%edx)\n\tmovl %eax, %ecx\n\tbswap %ecx\n\tmovl %ecx, 12(%edx)\n\t"
        "roll $11, %eax\n\tmovl %eax, 16(%edx)\n\tmovl 8(%edx), %eax\n\tmovl 16(%edx), %edx\n\tret\n"
        "_regs_leave:\n\tpushl $0\n\tpushfl\n\tpushal\n\tcld\n\tpushl %esp\n\tcall _regs_left\n\tpopl %eax\n\t"
        "popal\n\tpopfl\n\tret\n"
        "3:\n\tcall _regs_refuse\n");

void regs_refuse(void) __asm__("_regs_refuse");
void regs_refuse(void)
{
    printf("regslots: a call from another thread, or more than 256 deep\n");
    ExitProcess(2);
}

void regs_left(struct regs_frame *f) __asm__("_regs_left");
void regs_left(struct regs_frame *f)
{
    struct regs_call *call = regs_top;
    int i, excluded;

    while (call > regs_stack && call[-1].esp < (uint32_t)(uintptr_t)(f + 1))    /* the last is its own, those above it stale */
        call--;
    if (sizeof *call != 72 || call == regs_top) {
        printf("regslots: a return without its call\n");
        ExitProcess(2);
    }
    regs_top = call;
    f->ret = call->ret;
    call->out[0] = f->eax; call->out[1] = f->ecx; call->out[2] = f->edx; call->out[3] = f->ebx;
    call->out[4] = f->esi; call->out[5] = f->edi; call->out[6] = f->ebp;
    call->carry = f->eflags & 1;
    excluded = regs_seen(call, call->slot % REGS_MAX * 4);
    regs_calls[call->slot]++;
    for (i = 0; i < 7; i++)
        (excluded >> i & 1 ? regs_excluded : regs_kept)[call->slot][i] += excluded >> i & 1 || call->out[i] == call->in[i];
}

/* Both sides start a scenario from the same seeds. */
static __attribute__((unused)) void regs_restart(uint32_t scenario)
{
    regs_rng = scenario * 0x9e3779b1u + 1;
    regs_top = regs_stack;
}

/* A copy of `link` (`size` bytes) whose entries, +4, +8 and +0x18 on, go through thunks. */
static __attribute__((unused)) void *regs_wrap(const void *link, uint32_t size, int ours)
{
    uint32_t *copy = (uint32_t *)VirtualAlloc(NULL, 0x1000, MEM_COMMIT, PAGE_EXECUTE_READWRITE), i;
    uint8_t *thunk = (uint8_t *)copy + 0x800;

    if (copy == NULL || size > 4 * REGS_MAX) {
        printf("regslots: no table\n");
        ExitProcess(2);
    }
    regs_thread = GetCurrentThreadId();
    memcpy(copy, link, size);
    for (i = 1; i < size / 4; i++) {
        if (i > 2 && i < 6)
            continue;
        regs_target[i + (ours ? REGS_MAX : 0)] = copy[i];
        copy[i] = (uint32_t)(uintptr_t)thunk;
        *thunk++ = 0x68;                                /* push slot; jmp regs_enter */
        *(uint32_t *)thunk = i + (ours ? REGS_MAX : 0);
        thunk[4] = 0xe9;
        *(int32_t *)(thunk + 5) = (int32_t)((uint8_t *)regs_enter - (thunk + 9));
        thunk += 9;
    }
    return copy;
}

/* One line an entry: its calls on both sides, and the registers retail kept every time it was compared.  Returns the entries that
 * differ in calls, lose one of those, or are in `required` (the offsets this harness answers for) and were not called. */
static __attribute__((unused)) unsigned regs_report(uint32_t size, const uint8_t *required, uint32_t nrequired)
{
    static const char *const names[7] = { "eax", "ecx", "edx", "ebx", "esi", "edi", "ebp" };
    unsigned bad = 0, i, k;

    printf("registers, entry by entry (calls retail/ours: what retail kept every time):\n");
    for (i = 1; i < size / 4; i++) {
        const uint32_t n = regs_calls[i], m = regs_calls[i + REGS_MAX];
        const int missing = n == 0 && nrequired && memchr(required, (int)(i * 4), nrequired) != NULL;
        int lost = n != m || missing;

        if (n + m == 0 && !missing)
            continue;
        printf("  entry +0x%02x %u/%u%s:", i * 4, n, m, missing ? " (NOT CALLED)" : "");
        for (k = 0; k < 7; k++) {
            const uint32_t x = regs_excluded[i][k], y = regs_excluded[i + REGS_MAX][k];

            if (n > x && regs_kept[i][k] == n - x) {
                printf(" %s", names[k]);
                if (regs_kept[i + REGS_MAX][k] != m - y) {
                    printf(" (LOST)");
                    lost = 1;
                }
            }
            if (x + y)
                printf(" [%s not compared %u/%u]", names[k], x, y);
            lost |= x != y;
        }
        printf("%s\n", lost ? "  DIFFERS" : "");
        bad += (unsigned)lost;
    }
    return bad;
}
#endif
