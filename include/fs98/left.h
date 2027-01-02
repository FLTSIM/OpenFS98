/* Entries that leave what the CD's binary leaves (Story 1.9j5b).  The adapter keeps r = { ecx, edx, eax } on its own stack, starting as the
 * caller's; `function` takes the entry's n arguments and r, and writes there what retail leaves.  `bytes` is what `function` pops.
 * fs98_left_call calls a stdcall import of argc arguments and, when r is not NULL, keeps the ecx, edx and eax it left.
 * The call starts with those of r, so a callee that keeps a register leaves what the CD had there.
 * win32-retail only (FS98_RETAIL_ABI), as keep.h is. */
#ifndef FS98_LEFT_H
#define FS98_LEFT_H

#include <stdint.h>
#include "retail_abi.h"

enum { LEFT_ECX, LEFT_EDX, LEFT_EAX };

#if defined(FS98_RETAIL_ABI)
#define FS98_LEFT(entry, function, n, bytes) \
    __asm__(".text\n.globl _" #entry "\n_" #entry ":\n\tpushl %eax\n\tpushl %edx\n\tpushl %ecx\n\tpushl %esp\n\t" \
            ".rept " #n "\n\tpushl 16+4*" #n "(%esp)\n\t.endr\n\tcall _" #function "@" #bytes "\n\t" \
            "popl %ecx\n\tpopl %edx\n\tpopl %eax\n\tret $4*" #n "\n")

uint32_t fs98_left_call(uint32_t *r, const void *function, uint32_t argc, ...) __asm__("_fs98_left_call");
/* the same call for a function that returns in st0, which the code after it does not touch */
double fs98_left_calld(uint32_t *r, const void *function, uint32_t argc, ...) __asm__("_fs98_left_call");
__asm__(".text\n_fs98_left_call:\n\tpushl %ebp\n\tmovl %esp,%ebp\n\tpushl %esi\n\tmovl 16(%ebp),%esi\n"
        "1:\n\tdecl %esi\n\tjs 2f\n\tpushl 20(%ebp,%esi,4)\n\tjmp 1b\n"
        "2:\n\tmovl 8(%ebp),%esi\n\ttestl %esi,%esi\n\tjz 4f\n\t"
        "movl (%esi),%ecx\n\tmovl 4(%esi),%edx\n\tmovl 8(%esi),%eax\n"
        "4:\n\tcall *12(%ebp)\n\tmovl 8(%ebp),%esi\n\ttestl %esi,%esi\n\tjz 3f\n\t"
        "movl %ecx,(%esi)\n\tmovl %edx,4(%esi)\n\tmovl %eax,8(%esi)\n"
        "3:\n\tmovl -4(%ebp),%esi\n\tleave\n\tret\n");
#endif

#endif
