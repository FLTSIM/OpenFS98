/* VIEWS' and SIMSUI's float-to-integer adapters (views_runtime.c's rt_float_to_integer, simsui_textart.c's
 * call_ftol) against the instructions of the CD's _ftol (MSVCRT 0x78001ebf). Built four times: each module with
 * the retail ABI, whose adapter is given the CD's _ftol to call, and without (fs98/ftol.h). Three live x87 values lie
 * under the argument. Compared: the result, the x87 depth and tags, the live values and the control word; not the
 * exception flags (AD-20).  ftoldiff [values per x87 mode, default 20000] */
#ifdef FTOL_VIEWS
#include "../../src/views/views_runtime.c"
#define MODULE "VIEWS"
#define ADAPTER rt_float_to_integer
#define RESULT(value) (value)               /* all 64 bits; views_events.c keeps the low 16 */
#else
#include "../../src/simsui/simsui_textart.c"
void *fs98_simsui_imports[SIMSUI_IMPORT_COUNT];
#define MODULE "SIMSUI"
#define ADAPTER call_ftol
#define RESULT(value) ((uint32_t)(value))   /* all it returns */
#endif
#include <stdio.h>
#include <string.h>
#include "argcount.h"

void cd_ftol(void), oracle(void);
uint64_t probe(void *entry, const uint32_t *value, uint8_t *state);
uint16_t s_control;
__asm__(".text\n"
        ".globl _cd_ftol\n"
        "_cd_ftol:\n"
        "    pushl %ebp\n"
        "    movl %esp, %ebp\n"
        "    addl $-12, %esp\n"
        "    fstcw -2(%ebp)\n"
        "    fwait\n"
        "    movw -2(%ebp), %ax\n"
        "    orb $0xc, %ah\n"
        "    movw %ax, -4(%ebp)\n"
        "    fldcw -4(%ebp)\n"
        "    fistpll -12(%ebp)\n"
        "    fldcw -2(%ebp)\n"
        "    movl -12(%ebp), %eax\n"
        "    movl -8(%ebp), %edx\n"
        "    leave\n"
        "    ret\n"
        ".globl _oracle\n"                  /* the CD's, called as the adapters are */
        "_oracle:\n"
        "    fldt 4(%esp)\n"
        "    jmp _cd_ftol\n"
        ".globl _probe\n"
        "_probe:\n"
        "    pushl %ebp\n"
        "    movl %esp, %ebp\n"
        "    fninit\n"
        "    fldcw _s_control\n"
        "    fld1\n"
        "    fldpi\n"
        "    fldl2e\n"
        "    movl 12(%ebp), %ecx\n"
        "    pushl 8(%ecx)\n"
        "    pushl 4(%ecx)\n"
        "    pushl (%ecx)\n"
        "    call *8(%ebp)\n"
        "    movl %ebp, %esp\n"
        "    movl 16(%ebp), %ecx\n"
        "    fnsave (%ecx)\n"
        "    popl %ebp\n"
        "    ret\n");

#ifdef FS98_RETAIL_ABI
#define ABI "on"
#else
#define ABI "off"
#endif

static uint32_t s_random = 0x1234567;
static uint32_t next(void) { s_random ^= s_random << 13; s_random ^= s_random >> 17; s_random ^= s_random << 5; return s_random; }

int main(int argc, char **argv)
{
    static const long double edges[] = {0, -0.0L, .5L, -.5L, 1.5L, -1.5L, 65535.5L, -65536.5L, 2147483647.5L, -2147483649.5L, 4294967296.5L,
        -4294967297.5L, 9223372036854775807.0L, 9223372036854775808.0L, -9223372036854775808.0L, -9223372036854775809.0L, 1e30L,
        __builtin_infl(), -__builtin_infl(), __builtin_nanl("")};
    static const uint16_t precisions[3] = {0, 2, 3};
    uint32_t count = argc > 1 ? arg_count(argv[1]) : 20000, compared = 0, differ = 0, negative = 0, wide = 0, indefinite = 0, mode, at;
#ifdef FS98_RETAIL_ABI
#ifdef FTOL_VIEWS
    s_ftol = (void *)cd_ftol;
#else
    fs98_simsui_imports[SIMSUI_IMPORT__ftol] = (void *)cd_ftol;
#endif
#endif
    for (mode = 0; mode < 12; ++mode)
        for (at = 0; at < count; ++at) {
            union { long double value; uint32_t words[3]; } input = {0};
            uint8_t retail[108], ours[108];
            uint64_t a, b, whole;
            if (at < sizeof(edges) / sizeof(edges[0])) input.value = edges[at];
            else {      /* exponents from below 1 to past 2^63 */
                input.words[0] = next(); input.words[1] = next() | 0x80000000u; input.words[2] = next();
                input.words[2] = (input.words[2] & 0x8000) | (0x3ff0 + (input.words[2] >> 16) % 90);
            }
            s_control = (uint16_t)(0x007f | precisions[mode / 4] << 8 | (mode % 4) << 10);
            whole = probe((void *)oracle, input.words, retail);
            a = RESULT(whole); b = RESULT(probe((void *)ADAPTER, input.words, ours));
            ++compared;
            negative += (input.words[2] >> 15) & 1;
            indefinite += whole == 0x8000000000000000ull;
            wide += whole != 0x8000000000000000ull && (int64_t)whole > 0xffffffffll;
            if (a != b || memcmp(retail, ours, 2) || ((retail[5] ^ ours[5]) & 0x38) || memcmp(retail + 8, ours + 8, 2) ||
                memcmp(retail + 28, ours + 28, 30)) {
                if (differ++ < 3)
                    fprintf(stderr, "mode %u value %u: retail %08lx%08lx ours %08lx%08lx, depth %u %u, tags %02x%02x %02x%02x, control %02x%02x %02x%02x\n",
                            mode, at, (unsigned long)(a >> 32), (unsigned long)a, (unsigned long)(b >> 32), (unsigned long)b,
                            retail[5] >> 3 & 7, ours[5] >> 3 & 7, retail[9], retail[8], ours[9], ours[8], retail[1], retail[0], ours[1], ours[0]);
            }
        }
    printf("ftoldiff " MODULE " ABI " ABI ": %u negative, %u past 32 bits, %u indefinite\n", negative, wide, indefinite);
#ifdef FTOL_VIEWS
    if (!wide || !indefinite) { fprintf(stderr, "ftoldiff: no value past 32 bits, or none indefinite\n"); return 2; }
#endif
    if (!negative) { fprintf(stderr, "ftoldiff: no negative value\n"); return 2; }
    printf("ftoldiff: %u scenarios, %u differ\n", compared, differ);
    return differ != 0;
}
