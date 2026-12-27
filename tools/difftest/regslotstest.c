/* Controls of regslots.h: every bad callee is found and named and the program goes on; what the harness got wrong ends it with exit 2.
 * Without an argument it runs each case below as a program of its own and checks its exit code and what it printed. */
#define T(id, pops, compare) { "TEST", "slot", id, 0, pops, 0, "", compare, NULL, 0, 0, 0, 0, 0 },
#define REGS_MORE_ROWS \
    T(0x00, 8, 7) T(0x04, 8, 7) T(0x10, 8, 7) T(0x14, 8, 7) T(0x18, 8, 7) T(0x1c, 8, 7) T(0x20, 8, 7) T(0x24, 8, 7) T(0x28, 8, 7) T(0x2c, 8, 7) \
    T(0x40, 8, 7) T(0x44, 8, 7) T(0x48, 8, 7) T(0x4c, 8, 7) T(0x50, 8, 7) T(0x54, 8, 7 | REGS_THROUGH) T(0x58, 8, 7) T(0x5c, 8, 7) T(0x60, 8, 7) \
    { "TEST", "slot", 0x64, 0, 8, 0, "regslotstest", 0, NULL, 0, 0, 0, 0, 0 }, \
    { "TABLE", "init", 0x04, 0, 8, 0, "", 7, "good", 0, 0, 0, 0, 0 }, { "TABLE", "slot", 0x18, 0, 8, 0, "", 7, "keeps_all", 0, 0, 0, 0, 0 },
#define REGS_CALLS 2048
#include "regslots.h"
#undef NDEBUG
#include <assert.h>
#define ASMFN(n, b) void n(void); __asm__(".text\n_" #n ":\n\t" b)
ASMFN(keeps_all, "ret $8\n"); ASMFN(good, "movl $7, %eax\n\tret $8\n");
ASMFN(l_ebx, "xorl %ebx, %ebx\n\tret $8\n"); ASMFN(l_esi, "notl %esi\n\tret $8\n"); ASMFN(l_edi, "notl %edi\n\tret $8\n"); ASMFN(l_ebp, "movl $1, %ebp\n\tret $8\n");
ASMFN(n_ebx, "notl %ebx\n\tret $8\n"); ASMFN(p0, "ret\n"); ASMFN(p4, "ret $4\n"); ASMFN(p12, "ret $12\n"); ASMFN(p32, "ret $32\n"); ASMFN(p36, "ret $36\n");
/* the mixed path: retail keeps ecx when the first argument is odd and writes it when even; the break writes it always */
ASMFN(mixed, "testl $1, 4(%esp)\n\tjne 1f\n\tincl %ecx\n1:\tret $8\n"); ASMFN(mixed_bad, "incl %ecx\n\tret $8\n");
ASMFN(zero, "xorl %eax, %eax\n\tret\n"); ASMFN(seven, "movl $7, %eax\n\tret\n");
ASMFN(takes_ecx, "movl %ecx, %eax\n\tret $8\n"); ASMFN(loses_ecx, "movl %ecx, %eax\n\tincl %ecx\n\tret $8\n"); ASMFN(clears_edx, "xorl %edx, %edx\n\tret $8\n");
/* numbers: two near the arguments, two in a module, one in retail's image on both sides, and a leftover of an import */
uint8_t *pages[2];
ASMFN(near_a, "leal -16(%esp), %ecx\n\tret $8\n"); ASMFN(near_b, "leal -32(%esp), %ecx\n\tret $8\n");
ASMFN(code_a, "movl _pages, %ecx\n\taddl $0x1200, %ecx\n\tret $8\n"); ASMFN(code_b, "movl _pages+4, %ecx\n\taddl $0x1300, %ecx\n\tret $8\n");
ASMFN(leaks, "movl _pages, %ecx\n\taddl $0x10, %ecx\n\tret $8\n");
void *called;
ASMFN(calls, "pushl $5\n\tcall *_called\n\tret $8\n");
static uint32_t all_defined(const struct regs_call *r, uint32_t id) { (void)r; (void)id; return 0; }
uint32_t chance;                        /* the first run's seed, so retail's write looks kept there and in no other run */
ASMFN(writes_chance, "movl _chance, %ecx\n\tret $8\n"); ASMFN(writes_other, "xorl %ecx, %ecx\n\tret $8\n");
/* reads what the harness left under the entry's esp, as FE's +0x84 does */
ASMFN(below, "movl -8(%esp), %eax\n\txorl -0x404(%esp), %eax\n\tret $8\n");
int paint(void *);
__asm__(".text\n_paint:\n\tmovl 4(%esp), %eax\n\tmovl $0x11110000, -20(%esp)\n\tmovl $0x2222, -0x410(%esp)\n\tpushl $0\n\tpushl $0\n\tcall *%eax\n\tret\n");
typedef int (__stdcall *fn2)(int, int);
static void *jb[8][5];
static __thread int side;
static fn2 entry(uint32_t id, void *target) { return (fn2)(uintptr_t)regs_bind("TEST", 0, id, side, (HMODULE)target, (uint32_t)(uintptr_t)target); }
static fn2 at(uint32_t id) { return (fn2)(uintptr_t)(regs_code + 16 * (2 * regs_find("TEST", 0, id) + (uint32_t)side)); }
#define CALL(id, a, b) at(id)(a, b)
#define TRY(b, call) do { regs_mark(jb[b]); if (!__builtin_setjmp(jb[b])) { call; } else regs_recover(jb[b]); } while (0)
static int deeper(int n) { volatile char pad[4000]; pad[n] = 1; return n ? deeper(n - 1) + pad[n] : CALL(0x04, 5, 6); }
static int __stdcall nest(int a, int b) { return a ? CALL(0x40, a - 1, b) + CALL(0x04, 1, 2) : 0; }
static int __stdcall leaves(int a, int b) { if (a) return CALL(0x44, a - 1, b); __builtin_longjmp(jb[b], 1); }
static int __stdcall quits(int a, int b) { (void)a; (void)b; ExitThread(0); }
static int __stdcall compares(int a, int b) { (void)a; (void)b; regs_compare(); return 0; }
static int __stdcall skips(int a, int b) { if (!a) __builtin_longjmp(jb[7], 1); if (!__builtin_setjmp(jb[7])) CALL(0x48, 0, b); return 0; }     /* lands without saying so */
static __attribute__((noinline)) void leave(int depth, int b) { TRY(b, CALL(0x44, depth, b)); }
static DWORD WINAPI worker(void *x) { int i; side = (int)(intptr_t)x; for (i = 0; i < 20; i++) CALL(0x40, 3, 4); leave(2, 4 + side); return 0; }
static DWORD WINAPI dies(void *x) { side = (int)(intptr_t)x; CALL(0x48, 0, 0); return 0; }
static HANDLE ready;                    /* two workers a side, inside one entry at once */
static DWORD WINAPI crowd(void *x)
{
    int i, which = (int)(intptr_t)x;
    side = which & 1;
    regs_thread((uint32_t)side, (uint32_t)which >> 1);
    WaitForSingleObject(ready, INFINITE);
    for (i = 0; i < 200; i++) CALL(0x04, i, which);
    return 0;
}
static DWORD WINAPI named(void *x) { side = (int)(intptr_t)x & 1; regs_thread((uint32_t)side, (uint32_t)(uintptr_t)x >> 1); CALL(0x00, 0, 0); return 0; }
static void both(uint32_t id, void *retail, void *ours) { side = 0; entry(id, retail); side = 1; entry(id, ours); }
static uint32_t stub_ecx, stub_edx, stub_eax;
#define STUB(s, value) __asm__ volatile("pushl %4\n\tcall *%3" : "=a"(stub_eax), "=c"(stub_ecx), "=d"(stub_edx) : "r"(s), "i"(value) : "memory", "cc")
static int __stdcall import(int a) { return a + 1; }
static void *stub, *stub_keeps, *stub_leaves;
static int __stdcall import_leaves(int a) { __builtin_longjmp(jb[a], 1); }
static int __stdcall import_leaves_2(int a, int b) { (void)b; __builtin_longjmp(jb[a], 1); }
static uint32_t got[2][5];
static int __stdcall imports(int a, int b)
{
    uint32_t *g = got[side];
    (void)a; (void)b;
    STUB(stub, 5); assert(stub_eax == 6); g[0] = stub_ecx; g[1] = stub_edx;
    STUB(stub, 5); g[2] = stub_ecx; g[3] = stub_edx;
    STUB(stub_keeps, 5); g[4] = stub_edx;
    TRY(3, STUB(stub_leaves, 3));
    return 0;
}
static uint32_t rule_calls;
static void before(struct regs_call *c, uint32_t id) { if (id == 0x5c) c->saved[0] = *(uint32_t *)(uintptr_t)c->args; }
static int rule(const struct regs_call *a, const struct regs_call *b, uint32_t id)
{ if (id != 0x5c) return 0; rule_calls++; assert(a->saved[0] == b->saved[0] && a->saved[0] == a->n); return a->saved[0] == 3; }

/* All that is found and does not stop the program. */
static void findings(void)
{
    static void *const bad[] = { n_ebx, l_esi, l_edi, l_ebp, p0, p4, p12, p32 };
    volatile int guard = 0x5a5a;
    int i, k;
    HANDLE h;

    both(0x00, keeps_all, keeps_all); both(0x04, good, good);
    for (i = 0; i < 8; i++) both(0x10 + 4 * (uint32_t)i, keeps_all, bad[i]);
    both(0x40, nest, nest); both(0x44, leaves, leaves); both(0x4c, mixed, mixed_bad); both(0x50, below, below); both(0x54, l_ebx, l_ebx); both(0x58, takes_ecx, loses_ecx);
    both(0x5c, good, good); both(0x60, writes_chance, writes_other); both(0x64, good, good);
    regs_on_entry = before; regs_rule = rule;
    for (k = 0; k < 50; k++) {                  /* 50 scenarios, more calls than a buffer holds */
        for (side = 0; side < 2; side++) {
            for (i = 0; i <= 0x2c; i += 4) if (i < 8 || i > 0xc) { CALL((uint32_t)i, 5, 6); assert(guard == 0x5a5a); }
            for (i = 0; i < 100; i++) CALL(0x00, i, k);
            CALL(0x4c, k, 0);
            CALL(0x64, k, 0);
            for (i = 0; i < 6; i++) { leave(3, 0); deeper(i % 5); }     /* deeper calls after an unwind; the last thing is one */
            leave(3, 0);
            for (i = 0; i < 2; i++) { h = CreateThread(NULL, 0, worker, (void *)(intptr_t)side, 0, NULL); WaitForSingleObject(h, INFINITE); CloseHandle(h); }
        }
        regs_compare();
    }
    for (side = 0; side < 2; side++) {
        uint32_t v;
        assert(paint((void *)at(0x50)) == 0x11112222);
        __asm__ volatile("movl $7, %%ebx\n\tpushl $0\n\tpushl $0\n\tcall *%1\n\tmovl %%ebx, %0" : "=m"(v) : "S"(at(0x54)) : "eax", "ebx", "ecx", "edx", "memory", "cc");
        assert(v == 0);                         /* a result in ebx reaches the harness */
        for (i = 0; i < 10; i++) { regs_give(REGS_ECX, 0x1234); assert(CALL(0x58, 0, 0) == 0x1234); }
        assert(CALL(0x58, 0, 0) != 0x1234);     /* one call only */
        for (i = 0; i < 5; i++) CALL(0x5c, i, 0);
        regs_salt ^= getenv("REGS_REPEAT") ? ~0u : 0; chance = regs_seed(regs_find("TEST", 0, 0x60), 1, 0, 1); regs_salt ^= getenv("REGS_REPEAT") ? ~0u : 0;
        CALL(0x60, 0, 0);
    }
    assert(regs_calls[0][3].in[1] == 0x1234 && regs_calls[0][3].in[0] == regs_seed(regs_find("TEST", 0, 0x58), 1, 1, 0));
    regs_compare();
    assert(rule_calls == 5);
    ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    {
        HANDLE all[4];
        for (i = 0; i < 4; i++) all[i] = CreateThread(NULL, 0, crowd, (void *)(intptr_t)i, 0, NULL);
        SetEvent(ready);
        WaitForMultipleObjects(4, all, TRUE, INFINITE);
    }
    regs_compare();
    for (side = 0; side < 2; side++) { leave(3, 0); CALL(0x20, 0, 0); }                 /* the last call of the last scenario, after an unwound one */
    regs_compare();
}
struct test { const char *name; DWORD exit; const char *const *want; };
#define WANT(...) (const char *const[]){ __VA_ARGS__, NULL }
static const struct test tests[] = {
    { "clean", 0, WANT("registers: 0 differ") },
    { "findings", 1, WANT(
        "TEST slot 10, ours, comparison 0 call 0: ebx", "TEST slot 14, ours, comparison 0 call 0: esi", "TEST slot 18, ours, comparison 0 call 0: edi",
        "TEST slot 1c, ours, comparison 0 call 0: ebp 00000001, was", "TEST slot 20, ours, comparison 0 call 0: popped 0 bytes, not 8", "TEST slot 24, ours, comparison 0 call 0: popped 4 bytes, not 8",
        "TEST slot 28, ours, comparison 0 call 0: popped 12 bytes, not 8", "TEST slot 2c, ours, comparison 0 call 0: popped 32 bytes, not 8",
        "TEST slot 00: 5050/5050 5050/5050 0/0 5050/5050 kept eax 5050/5050 ecx 5050/5050 edx 5050/5050 ebx 5050/5050",
        "TEST slot 20: 51/51 51/51 0/0 51/51 kept", "TEST slot 44: 1704/1704 0/0 1704/1704 0/0 kept\n", "TEST slot 4c: 50/50 50/50 0/0 50/50 kept eax 50/50 ecx 25/0",
        "TEST slot 4c, ours, comparison 1 call 0: ecx lost, retail keeps it", "TEST slot 4c, ours, comparison 7 call 0: ecx lost, retail keeps it",
        "TEST slot 58, ours, comparison 50 call 3: ecx lost, retail keeps it", "ecx 11/0 (given 10/0)", "registers: 37 losses, run again", "registers: 36 of the 37 losses again at the same call (eax 0, ecx 36, edx 0)",
        "registers: 438 differ") },         /* 8 bad entries in 50 scenarios, one more popped, 36 losses, the rule */
    { "last", 1, WANT("TEST slot 04, ours, comparison 9 call 299: edx lost, retail keeps it", "registers: 1 differ") },
    { "room", 2, WANT("TEST slot 00, comparison 3: no room for more than 2048 calls of one side") },
    { "norow", 2, WANT("TEST +99 has no row in regs_entries.inc") },
    { "across", 2, WANT("TEST slot 48 is open across a comparison") },
    { "undeclared", 1, WANT("TEST slot 48, ours, comparison 0 call 0: neither returned nor claimed", "TEST slot 48: 1/1 0/0 0/0 0/0 kept  UNBALANCED", "registers: 3 differ") },
    { "forgotten", 2, WANT("1 and 1 calls were never compared") },
    { "lost", 2, WANT("TEST slot 04: esp is lost, 36 bytes popped") },
    { "ended", 1, WANT("a thread ended inside TEST slot 48", "neither returned nor claimed by a recovery place", "registers: 2 calls ended with their thread") },
    { "skipped", 1, WANT("TEST slot 48, ours, comparison 0 call 1: neither returned nor claimed") },
    { "omitted", 1, WANT("TEST slot 64: 0/0 0/0 0/0 0/0 kept  NOT CALLED", "registers: 1 differ") },
    { "onesided", 1, WANT("the other side makes no such call", "UNEQUAL") },
    { "ungiven", 2, WANT("a register was given and no entry called") },
    { "repeat-late", 1, WANT("registers: 1 losses, run again", "TEST slot 00, ours, comparison 3 call 0: ecx lost", "registers: 1 differ") },
    { "repeat-dirty", 1, WANT("the repeat found more than losses, exit 1", "registers: 0 of the 1 losses", "registers: 1 differ") },
    { "repeat-short", 2, WANT("the repeat's list of 1 losses is not whole") },
    { "repeat-order", 1, WANT("registers: 2 of the 2 losses", "registers: 2 differ") },
    { "given-other", 1, WANT("TEST slot 00, ours, comparison 0 call 0: ecx given 00000002, on retail's side 00000001", "registers: 1 differ") },
    { "table", 0, WANT("registers: 0 differ") },
    { "table-swapped", 1, WANT("TABLE init 04 on our side is not the list's function") },
    { "table-null", 1, WANT("TABLE slot 18 on our side is not the list's function") },
    { "table-data", 1, WANT("TABLE slot 18 on our side is not the list's function") },
    { "stubs", 0, WANT("registers: 0 differ") },
    { "numbers", 1, WANT("TEST slot 10, ours, comparison 0 call 0: ecx", "TEST slot 14, ours, comparison 0 call 0: ecx",
        "TEST slot 18, ours, comparison 0 call 0: ecx", "registers: 3 differ") },
    { "value", 1, WANT("MPCHAT init 04, ours, comparison 0 call 0: eax 00000007, retail 00000000") },
};
static int run(const char *name)
{
    int i, k;
    const int again = getenv("REGS_REPEAT") != NULL;
#define IS(n) (!strcmp(name, n))
    if (IS("findings")) { findings(); return regs_report() != 0; }
    both(0x04, IS("last") ? keeps_all : IS("lost") ? p36 : good, IS("last") ? keeps_all : good); both(0x00, keeps_all, keeps_all); both(0x64, good, good);
    for (side = 0; side < 2 && !IS("omitted"); side++) CALL(0x64, 0, 0);
    if (IS("last"))
        for (k = 0; k < 10; k++) {
            for (side = 0; side < 2; side++) for (i = 0; i < 300; i++) { if (side && k == 9 && i == 299) entry(0x04, clears_edx); CALL(0x04, 0, 0); }
            regs_compare();
        }
    else if (IS("room")) { side = 0; for (k = 0; k < 3; k++) { CALL(0x00, 0, 0); regs_compare(); } for (i = 0; i <= REGS_CALLS; i++) CALL(0x00, 0, 0); }
    else if (IS("norow")) entry(0x99, good);
    else if (IS("undeclared")) {
        both(0x48, import_leaves_2, import_leaves_2);
        for (side = 0; side < 2; side++) if (!__builtin_setjmp(jb[1])) CALL(0x48, 1, 0);
        regs_compare();
    }
    else if (IS("across")) { side = 0; entry(0x48, compares); CALL(0x48, 0, 0); }
    else if (IS("forgotten")) { regs_compare(); for (side = 0; side < 2; side++) CALL(0x04, 0, 0); }
    else if (IS("lost")) { side = 0; CALL(0x04, 0, 0); }
    else if (IS("ended"))
        for (both(0x48, quits, quits), i = 0; i < 2; i++) { HANDLE h = CreateThread(NULL, 0, dies, (void *)(intptr_t)i, 0, NULL); WaitForSingleObject(h, INFINITE); }
    else if (IS("skipped"))
        for (both(0x48, skips, skips), side = 0; side < 2; side++) CALL(0x48, 1, 0);
    else if (IS("onesided")) { side = 0; CALL(0x04, 0, 0); }
    else if (IS("repeat-late")) {               /* 6000 more losses in the repeat, before the one of both runs */
        both(0x04, keeps_all, again ? mixed_bad : keeps_all);
        for (k = 0; k < 3; k++) { for (side = 0; side < 2; side++) for (i = 0; i < 2000; i++) CALL(0x04, 0, 0); regs_compare(); }
        for (both(0x00, keeps_all, mixed_bad), side = 0; side < 2; side++) CALL(0x00, 0, 0);
    }
    else if (IS("repeat-dirty")) {
        both(0x00, keeps_all, again ? keeps_all : mixed_bad); both(0x20, keeps_all, again ? p0 : keeps_all);
        for (side = 0; side < 2; side++) { CALL(0x00, 0, 0); CALL(0x20, 0, 0); }
    }
    else if (IS("repeat-short"))
        for (both(0x00, keeps_all, mixed_bad), side = 0; side < 2; side++) CALL(0x00, 0, 0);
    else if (IS("repeat-order"))                /* the workers come the other way round in the repeat */
        for (both(0x00, keeps_all, mixed_bad), i = 0; i < 4; i++) {
            HANDLE h = CreateThread(NULL, 0, named, (void *)(intptr_t)((((i & 1) ^ again) + 1) * 2 + i / 2), 0, NULL);
            WaitForSingleObject(h, INFINITE);
        }
    else if (IS("given-other"))
        for (side = 0; side < 2; side++) { regs_give(REGS_ECX, (uint32_t)side + 1); CALL(0x00, 0, 0); }
    else if (!strncmp(name, "table", 5)) {
        static void *link[7];
        link[1] = IS("table-swapped") ? keeps_all : good;
        link[6] = IS("table-swapped") ? good : IS("table-null") ? NULL : IS("table-data") ? (void *)link : keeps_all;
        regs_wrap("TABLE", link, sizeof link, 1);
    }
    else if (IS("numbers")) {
        static void *const retail[] = { near_a, code_a, leaks, calls }, *const ours[] = { near_b, code_b, leaks, calls };
        for (i = 0; i < 2; i++) pages[i] = (uint8_t *)VirtualAlloc(NULL, 0x2000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        regs_images(pages[0], pages[1], 0x100);
        /* the CD's memmove: forward aligned and not, too short to align, 8 dwords and over, and backwards */
#define MOVE(d, s, n) regs_memmove_ecx((const void *)(d), (const void *)(s), n)
        assert(MOVE(0x1000, 0x2000, 4) == 1 && MOVE(0x1000, 0x2000, 0x10) == 4 && MOVE(0x1000, 0x2000, 0x20) == 0 && MOVE(0x1001, 0x2000, 7) == 1
               && MOVE(0x1001, 0x2000, 3) == 0xffffffffu && MOVE(0x1004, 0x1000, 8) == 0xfffffffeu && MOVE(0x1004, 0x1000, 0x40) == 0
               && MOVE(0x1001, 0x1000, 8) == 0xffffffffu && MOVE(0x1001, 0x1000, 2) == 2 && MOVE(0x1001, 0x1000, 0x22) == 0xfffffff9u
               && MOVE(0x1001, 0x1000, 0x26) == 0);
        regs_scrap = all_defined;
        called = regs_stub(import, 0);
        for (i = 0; i < 4; i++) both(0x10 + 4 * (uint32_t)i, retail[i], ours[i]);
        for (side = 0; side < 2; side++) {
            for (k = 0; !side && k < 3; k++) STUB(called, 5);       /* between entries, retail's run only */
            for (i = 0; i < 4; i++) CALL(0x10 + 4 * (uint32_t)i, 5, 6);
        }
    }
    else if (IS("ungiven")) regs_give(REGS_EDX, 1);
    else if (IS("value"))
        for (i = 0; i < 2; i++) ((void (*)(void))(uintptr_t)regs_put(2 * regs_find("MPCHAT", 0, 4) + (uint32_t)i, i ? seven : zero))();
    else if (IS("stubs")) {
        stub = regs_stub(import, 0); stub_keeps = regs_stub(import, REGS_ECX); stub_leaves = regs_stub(import_leaves, 0);
        both(0x5c, imports, imports);
        for (k = 0; k < 2; k++) {
            uint32_t last = got[0][0];
            for (side = 0; side < 2; side++) CALL(0x5c, 0, 0);
            assert(!memcmp(got[0], got[1], sizeof got[0]) && got[0][0] != got[0][2] && got[0][1] != got[0][3] && got[0][0] != got[0][1] && got[0][0] != last);
            regs_compare();
        }
        return regs_report() != 0;
    }
    if (!IS("last") && !IS("forgotten")) regs_compare();
    k = regs_report() != 0;
    if (again && IS("repeat-short")) {
        HANDLE h = CreateFileA(getenv("REGS_REPEAT"), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        SetFilePointer(h, 4 + 8, NULL, FILE_BEGIN); SetEndOfFile(h); CloseHandle(h);
    }
    return k;
}
int main(int argc, char **argv)
{
    uint32_t i, bad = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc > 1)
        return run(argv[1]);
    for (i = 0; i < sizeof tests / sizeof tests[0]; i++) {
        static char text[65536];
        char command[2 * MAX_PATH], path[MAX_PATH], directory[MAX_PATH];
        SECURITY_ATTRIBUTES inherit = { sizeof inherit, NULL, TRUE };
        STARTUPINFOA start;
        PROCESS_INFORMATION process;
        const char *const *want;
        HANDLE h;
        DWORD code, n;

        memset(&start, 0, sizeof start);
        start.cb = sizeof start;
        GetTempPathA(sizeof directory, directory);
        GetTempFileNameA(directory, "reg", 0, path);
        h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, CREATE_ALWAYS, 0, NULL);
        start.dwFlags = STARTF_USESTDHANDLES;
        start.hStdOutput = start.hStdError = h;
        snprintf(command, sizeof command, "\"%s\" %s", argv[0], tests[i].name);
        if (h == INVALID_HANDLE_VALUE || !CreateProcessA(NULL, command, NULL, NULL, TRUE, 0, NULL, NULL, &start, &process)) return 2;
        WaitForSingleObject(process.hProcess, INFINITE);
        GetExitCodeProcess(process.hProcess, &code);
        SetFilePointer(h, 0, NULL, FILE_BEGIN);
        ReadFile(h, text, sizeof text - 1, &n, NULL);
        text[n] = 0;
        for (char *r = text, *w = text; (*w = *r); r++) w += *r != '\r';
        CloseHandle(h);
        DeleteFileA(path);
        for (want = tests[i].want; *want && strstr(text, *want); want++);
        if (code != tests[i].exit || *want) {
            printf("%s: FAIL, exit %lu, missing: %s\n%s\n", tests[i].name, code, *want ? *want : "nothing", text);
            bad++;
        } else
            printf("%s: ok\n", tests[i].name);
    }
    printf("regslotstest: %u cases, %u failed\n", i, bad);
    return bad != 0;
}
