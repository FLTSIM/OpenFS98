/* CHAIN.DLL -- module id 4: 35 numbered callback lists.
 *
 * Modules register stdcall (a, b) callbacks on a list by number (+0x18),
 * unregister them (+0x1c), and fire a whole list (+0x20).  It is the sim's
 * event bus: MAIN dispatches 28 different lists, CONTROLS 16, WINDOW 9.
 *
 * Transliterated from the 966 bytes of retail .text; docs/modules/chain.md
 * walks through it.  The behaviours worth knowing before calling it:
 *
 *   - A list's dispatch depth is never initialised.  The first add allocates
 *     the list block through the host and sets count, capacity and the
 *     pending flag, but not +0x00, so a list starts at whatever depth malloc
 *     left there.  If that is non-zero, every removal from the list is
 *     deferred and the list is never compacted.  Reproduced: the block comes
 *     from the same host allocator.
 *   - Removing from a list that was never added to dereferences null and
 *     crashes retail.  Here it returns -1.
 *   - Removal matches entries already marked removed, so removing the same
 *     callback twice during a dispatch marks the same entry twice rather than
 *     finding a later duplicate.
 *   - Dispatch rereads the count on every step, so a callback added during a
 *     dispatch is called by that same dispatch.
 *   - A callback is entered with retail's registers: eax the list's block, ecx
 *     the dispatch's first argument, edx the list's depth (for the first) or
 *     what the callback before it left in edx, ebx the list's slot in .data,
 *     esi 0x10 + 8 * its index, edi its index, ebp the second argument.  And
 *     dispatch returns with retail's ecx and edx (see chain_dispatch_body).
 *     Asm callbacks read them; so the module's data is laid out as retail's
 *     .data, which ebx points into.  Only with the retail ABI: without it a
 *     callback is called as C, cb(a, b), and dispatch returns only eax's value.
 */
#include <windows.h>
#include <stdint.h>

#include "fs98/linkage.h"
#include "fs98/host.h"
#include "fs98/arena.h"
#include "fs98/keep.h"

#define CHAIN_LISTS 35

typedef void (FS98_STDCALL *chain_cb)(uint32_t a, uint32_t b);

struct chain_entry {
    chain_cb callback;
    uint32_t removed;
};

struct chain_list {
    uint32_t depth;             /* dispatch nesting; NOT initialised */
    uint32_t count;
    uint32_t capacity;
    uint32_t pending;           /* this list has entries marked removed */
    struct chain_entry entry[]; /* +0x10 */
};

struct chain_linkage {
    uint32_t id;
    void (*init)(void);
    void (*deinit)(void);
    uint32_t reserved_0c;
    uint32_t reserved_10;       /* retail's literal 0xe0000000; meaning unknown */
    void    *dialogs;           /* +0x14: no dialog table */
    int32_t  (FS98_STDCALL *add)(uint32_t, chain_cb);
    int32_t  (FS98_STDCALL *remove)(uint32_t, chain_cb);
    void    *dispatch;          /* chain_dispatch; asm with the retail ABI */
};

void chain_init(void), chain_init_entry(void);
static void chain_deinit(void);
#if defined(FS98_RETAIL_ABI)
void chain_add_entry(void) __asm__("_chain_add_entry");
void chain_remove_entry(void) __asm__("_chain_remove_entry");
void chain_dispatch(void) __asm__("_chain_dispatch");
#else
static int32_t FS98_STDCALL chain_remove(uint32_t index, chain_cb cb);
#define chain_remove_entry chain_remove
static int32_t FS98_STDCALL chain_add(uint32_t index, chain_cb cb);
#define chain_add_entry chain_add
static uint32_t FS98_STDCALL chain_dispatch(uint32_t index, uint32_t a, uint32_t b);
#endif

/* Retail's .data, as it lies: the ImportTable (+0x00), the Linkage (+0x18),
 * a zero word, the lists (+0x40), then the module-wide flag that some list
 * has a deferred removal (+0xcc).  Init clears the lists and not the flag.
 * ImportTable and Linkage are exported as names for its first two parts. */
struct chain_data {
    struct fs98_import imports[3];
    struct chain_linkage linkage;
    uint32_t zero_3c;
    struct chain_list *list[CHAIN_LISTS];
    uint32_t pending;
};

struct chain_data chain = {
    { { FS98_MOD_HOST, { 0 } }, { FS98_MOD_GLOBAL, { 0 } } /* imported; never read */, { 0, { 0 } } },
    { FS98_MOD_CHAIN, FS98_KEPT(chain_init_entry, chain_init), chain_deinit, 0, 0xe0000000u, 0,
      (void *)chain_add_entry, (void *)chain_remove_entry, (void *)chain_dispatch },
    0, { 0 }, 0
};

__asm__(".globl _ImportTable\n\t.set _ImportTable, _chain + 0x0\n\t"
        ".globl _Linkage\n\t.set _Linkage, _chain + 0x18");

#define HOST ((void *)chain.imports[0].link)

/* ---- init / deinit -------------------------------------------------------- */

void chain_init(void)
{
    unsigned i;
    for (i = 0; i < CHAIN_LISTS; i++)       /* rep stosd, ecx = 0x23 */
        chain.list[i] = 0;
}
#if defined(FS98_RETAIL_ABI)
/* eax, ecx and the carry as rep stosd leaves them; edx kept. */
FS98_ENTRY(chain_init_entry, "_chain_init", 0, 1, "pushl %edx\n\t", "popl %edx\n\txorl %ecx, %ecx\n\txorl %eax, %eax\n\t")
#endif

static void chain_deinit(void)
{
    unsigned i;
    for (i = 0; i < CHAIN_LISTS; i++)
        if (chain.list[i])
            FS98_HOST_FREE(HOST)((void **)&chain.list[i]);
}

/* ---- add (.text+0x090) ----------------------------------------------------- */

#if defined(FS98_RETAIL_ABI)
/* A host service of up to four arguments, and what it leaves in ecx and edx. */
static int32_t chain_host(void *service, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t *left)
{
    int32_t result;
    uint32_t esp;

    __asm__ volatile("movl %%esp, %1\n\tpushl %7\n\tpushl %6\n\tpushl %5\n\tpushl %4\n\tcall *%0\n\tmovl %1, %%esp"
                     : "=a"(result), "=&b"(esp), "=c"(left[0]), "=d"(left[1])
                     : "r"(a), "r"(b), "r"(c), "r"(d), "0"(service) : "cc", "memory");
    return result;
}
/* left: the ecx and edx the retail entry returns; it starts them as cb and the caller's edx. */
#define ADD_LEFT , uint32_t *left
#define ADD_ALLOC(pp) chain_host((void *)FS98_HOST_ALLOC(HOST), 1, 0x60, fs98_handle(pp), 1, left)
/* three arguments: the fourth is left on the stack, which chain_host drops */
#define ADD_REALLOC(n, pp) chain_host((void *)FS98_HOST_REALLOC(HOST), 1, n, fs98_handle(pp), 0, left)
#else
#define ADD_LEFT
#define ADD_ALLOC(pp) FS98_HOST_ALLOC(HOST)(1, 0x60, (void **)(pp), 1)
#define ADD_REALLOC(n, pp) FS98_HOST_REALLOC(HOST)(1, n, (void **)(pp))
#endif

static int32_t chain_add_to(struct chain_list **pp, chain_cb cb ADD_LEFT)
{
    struct chain_list *l;

    if (!pp)
        return -1;
    if (!*pp) {
        if (ADD_ALLOC(pp) != 0)
            return -1;
        (*pp)->count = 0;
        (*pp)->pending = 0;
        (*pp)->capacity = 10;
    }
    l = *pp;
    if (l->count >= l->capacity) {
        if (ADD_REALLOC(l->capacity * 8 + 0x60, pp) != 0)
            return -1;
        l = *pp;
        l->capacity += 10;
    }
    l->entry[l->count].callback = cb;
    l->entry[l->count].removed = 0;
    l->count++;
#if defined(FS98_RETAIL_ABI)
    left[0] = l->count;
    left[1] = fs98_handle(cb);
#endif
    return 0;
}

#if defined(FS98_RETAIL_ABI)
int32_t FS98_STDCALL chain_add(uint32_t index, chain_cb cb, uint32_t *left)
{
    return chain_add_to(&chain.list[index], cb, left);
}
/* +0x18: ecx and edx by path -- the new count and cb, or a failed host call's. */
__asm__(".text\n_chain_add_entry:\n\t"
        "pushl %edx\n\t" "pushl 12(%esp)\n\t" "pushl %esp\n\t"
        "pushl 20(%esp)\n\t" "pushl 20(%esp)\n\t" "call _chain_add@12\n\t"
        "popl %ecx\n\t" "popl %edx\n\t" "ret $8\n");
#else
static int32_t FS98_STDCALL chain_add(uint32_t index, chain_cb cb)
{
    return chain_add_to(&chain.list[index], cb);
}
#endif

/* ---- remove (.text+0x160) -------------------------------------------------- */

#if defined(FS98_RETAIL_ABI)
/* The host's memmove, and what it leaves in ecx and edx. */
static void chain_move(void *d, const void *s, uint32_t n, uint32_t *left)
{
    void *move = (void *)FS98_HOST_MEMMOVE(HOST);

    __asm__ volatile("pushl %5\n\tpushl %2\n\tpushl %1\n\tcall *%0"
                     : "+a"(move), "=c"(left[0]), "=d"(left[1])
                     : "1"(d), "2"(s), "r"(n) : "cc", "memory");
}
/* left: the ecx and edx the retail entry returns; it starts them as cb and the caller's edx. */
#define REMOVE_LEFT , uint32_t *left
#define REMOVE_MOVE(d, s, n) chain_move(d, s, n, left)
#else
#define REMOVE_LEFT
#define REMOVE_MOVE(d, s, n) FS98_HOST_MEMMOVE(HOST)(d, s, n)
#endif

static int32_t chain_remove_from(struct chain_list **pp, chain_cb cb REMOVE_LEFT)
{
    struct chain_list *l = *pp;
    uint32_t i, n;

    /* RETAIL BUG (fixed, not kept): CHAIN-2 -- retail reads a null list here and faults (a remove before any add);
     * ours returns -1. */
    if (!l)
        return -1;                          /* retail faults here */
    n = l->count;
    for (i = 0; i < n; i++)
        if (l->entry[i].callback == cb)     /* removed or not */
            break;
    if (i == n)
        return -1;

    if (l->depth > 0) {                     /* mid-dispatch: defer */
        l->entry[i].removed = 1;
        l->pending = 1;
        chain.pending = 1;
        return 0;
    }
#if defined(FS98_RETAIL_ABI)
    left[0] = i + 1;
#endif
    if ((n - i - 1) * 8 != 0)
        REMOVE_MOVE(&l->entry[i], &l->entry[i + 1], (n - i - 1) * 8);
    l->entry[n - 1].callback = 0;
    l->entry[n - 1].removed = 0;
    l->count--;
    return 0;
}

#if defined(FS98_RETAIL_ABI)
int32_t FS98_STDCALL chain_remove(uint32_t index, chain_cb cb, uint32_t *left)
{
    return chain_remove_from(&chain.list[index], cb, left);
}
/* +0x1c: ecx and edx by path, carry set when something was removed. */
__asm__(".text\n_chain_remove_entry:\n\t"
        "pushl %edx\n\tpushl 12(%esp)\n\tpushl %esp\n\t"
        "pushl 20(%esp)\n\tpushl 20(%esp)\n\tcall _chain_remove@12\n\t"
        "popl %ecx\n\tpopl %edx\n\tcmpl $1, %eax\n\tret $8\n");
#else
static int32_t FS98_STDCALL chain_remove(uint32_t index, chain_cb cb)
{
    return chain_remove_from(&chain.list[index], cb);
}
#endif

/* ---- compaction (.text+0x2a0) ----------------------------------------------
 *
 * Applies deferred removals on every list that has some and is not being
 * dispatched.  Returns 1 if none was left waiting, 0 if a list with pending
 * removals is still mid-dispatch.  A list whose count has reached zero keeps
 * its pending flag: it is skipped before the flag is cleared. */
#if defined(FS98_RETAIL_ABI)
uint32_t chain_ecx, chain_edx;            /* what dispatch returns in them */
#define LEAVES_ECX(v) (chain_ecx = (v))
#define LEAVES_EDX(v) (chain_edx = (v))
#else
#define LEAVES_ECX(v) ((void)(v))
#define LEAVES_EDX(v) ((void)(v))
#endif

static int32_t chain_compact(void)
{
    int32_t done = 1;
    unsigned k;

    for (k = 0; k < CHAIN_LISTS; k++) {
        struct chain_list *l = chain.list[k];
        int32_t i, n, walked;

        if (!l)
            continue;
        /* RETAIL BUG (kept): CHAIN-1 -- the dispatch returns edx as the compaction leaves it: every allocated
         * list's count, then (below) the walk's pointer and count. */
        LEAVES_EDX(l->count);               /* every allocated list's count */
        if (l->count == 0 || l->pending == 0)
            continue;
        if (l->depth > 0) {
            done = 0;
            continue;
        }
        n = (int32_t)l->count;
        walked = n > 0;
        for (i = 0; i < n; i++) {
            uint32_t size;
            if (!l->entry[i].removed)
                continue;
            size = (l->count - (uint32_t)i - 1) * 8;
            if (size != 0)
                FS98_HOST_MEMMOVE(HOST)(&l->entry[i], &l->entry[i + 1], size);
            l->entry[l->count - 1].callback = 0;
            l->entry[l->count - 1].removed = 0;
            l->count--;
            n--;
            i--;
        }
        if (walked) {
            /* the walk's pointer to the flag one past the last entry left */
            LEAVES_ECX((uint32_t)(uintptr_t)&l->entry[l->count].removed);
            LEAVES_EDX(l->count);
        }
        l->pending = 0;
    }
    return done;
}

/* ---- dispatch (.text+0x200, +0x220) -----------------------------------------
 *
 * The return value is whatever retail leaves in EAX -- 0, the list pointer
 * for an empty list, or the compaction result -- and every caller in the
 * retail modules overwrites it unread.  ecx and edx come back as retail
 * leaves them: b and a with no list (the +0x20 wrapper loads them); the
 * count, 0, and a for an empty one; else the depth after the decrement and
 * the last callback's edx (the depth before any), which a compaction then
 * overwrites with its walk's pointer and every allocated list's count. */

#if defined(FS98_RETAIL_ABI)
/* The callback with retail's registers (r: eax, edx, ebx, esi, edi), ecx a
 * and ebp b; its edx back. */
/* RETAIL BUG (kept): CHAIN-1 -- the callback thunk: callbacks are entered with eax = the list's block, edx = the
 * depth or the previous callback's edx, ebx = the list's slot, esi = 0x10 + 8 * i, edi = i, ecx = the first
 * argument and ebp = the second; other modules (ANALYSIS's change test, WINMSG's callbacks) rely on them. */
uint32_t chain_call(chain_cb cb, uint32_t a, uint32_t b, const uint32_t *r) __asm__("_chain_call");
__asm__(".text\n\t.p2align 4\n"
        "_chain_call:\n\t"
        "pushl %ebp\n\tpushl %ebx\n\tpushl %esi\n\tpushl %edi\n\t"
        "movl 32(%esp), %eax\n\t"
        "movl 8(%eax), %ebx\n\tmovl 12(%eax), %esi\n\tmovl 16(%eax), %edi\n\t"
        "movl 4(%eax), %edx\n\tmovl (%eax), %eax\n\t"
        "movl 28(%esp), %ebp\n\tmovl 24(%esp), %ecx\n\t"
        "pushl %ebp\n\tpushl %ecx\n\t"
        "call *28(%esp)\n\t"
        "movl %edx, %eax\n\t"
        "popl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret");

uint32_t chain_dispatch_body(uint32_t index, uint32_t a, uint32_t b) __asm__("_chain_dispatch_body");
uint32_t chain_dispatch_body(uint32_t index, uint32_t a, uint32_t b)
#else
static uint32_t FS98_STDCALL chain_dispatch(uint32_t index, uint32_t a, uint32_t b)
#endif
{
    struct chain_list **pp = &chain.list[index];
    uint32_t i, r, edx;

    /* RETAIL BUG (kept): CHAIN-1 -- the return paths leave ecx and edx as retail does: b and a with no list, 0 and
     * a for an empty one (the list pointer in eax). */
    if (!*pp) {
        LEAVES_ECX(b);
        LEAVES_EDX(a);
        return 0;
    }
    if ((*pp)->count == 0) {
        LEAVES_ECX(0);
        LEAVES_EDX(a);
        return (uint32_t)(uintptr_t)*pp;
    }

    /* RETAIL BUG (kept): CHAIN-1 -- edx starts as the depth after the increment, then is whatever the callback
     * before left in it (not reloaded), below. */
    edx = ++(*pp)->depth;
    for (i = 0; i < (*pp)->count; i++)     /* count and block reread each step */
        if (!(*pp)->entry[i].removed) {
#if defined(FS98_RETAIL_ABI)
            uint32_t regs[5];

            regs[0] = (uint32_t)(uintptr_t)*pp;
            regs[1] = edx;
            regs[2] = (uint32_t)(uintptr_t)pp;
            regs[3] = 0x10 + 8 * i;
            regs[4] = i;
            edx = chain_call((*pp)->entry[i].callback, a, b, regs);
#else
            (*pp)->entry[i].callback(a, b);
#endif
        }
    /* RETAIL BUG (kept): CHAIN-1 -- returns ecx = the depth after the decrement and edx = the last callback's. */
    LEAVES_ECX(--(*pp)->depth);
    LEAVES_EDX(edx);

    if (!chain.pending)
        return 0;
    r = (uint32_t)chain_compact();
    if (r)
        chain.pending = 0;
    return r;
}

#if defined(FS98_RETAIL_ABI)
/* +0x20 (index, a, b), stdcall: the body, then ecx and edx as retail's.
 * RETAIL BUG (kept): CHAIN-1 -- the final register reload below. */
__asm__(".text\n\t.p2align 4\n"
        "_chain_dispatch:\n\t"
        "pushl 12(%esp)\n\tpushl 12(%esp)\n\tpushl 12(%esp)\n\t"
        "call _chain_dispatch_body\n\t"
        "addl $12, %esp\n\t"
        "movl _chain_ecx, %ecx\n\tmovl _chain_edx, %edx\n\t"
        "ret $12");
#endif

/* ---- the module ------------------------------------------------------------ */

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(inst);
    return TRUE;
}
