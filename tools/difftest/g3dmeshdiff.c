/* G3D's mesh compiler (0x38) three ways over the same polygons: retail's
 * own (G3D_mesh_retail.dll, the CD's G3D.DLL, its own copy so that
 * g3ddiff's copying cannot rewrite it under a run; called at 0x206e35b0 with its
 * +0x64 sibling 0x206e2850 sent to the harness's and its _CIacos bound to
 * the CD's MSVCRT.DLL, copied as MSVCRT_cd.dll), the C (src/g3d/g3d_mesh.c) on the
 * x87, and the C on its software float (FS98_PORTABLE_FP), each under
 * the same precision control.  The whole program buffer is compared
 * after each, and the control word.
 *
 * Polygons are drawn in a plane (star-shaped, so some are concave), now
 * and then bent out of it, with repeated points, shuffled orders and
 * index spreads round the 0xff limit, at scales from a few units to
 * 2^26, as facets (0x3e), faces (0x1d) and surfaces (0x05/0x0f/0x10/0x08,
 * or after a 0x18), behind 0x1e, 0x7d and 0x81 or straight after the
 * 0x38.
 *
 * Usage: g3dmeshdiff [N [first]] */
#include "argcount.h"
#include "../../src/g3d/g3d_mesh.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define STDCALL __attribute__((stdcall))
#define PROGRAM 0x800
#define NPOINTS 0x400

#define G3D_BASE 0x206e0000u
#define G3D_AT(va) ((uint8_t *)retail + ((va) - G3D_BASE))

static HMODULE retail;
static uint32_t (STDCALL *g3d_compile_mesh)(uint32_t program);
uint32_t g3d_mesh_hw(fs98_addr program, fs98_addr points, g3d_mesh_successor next);
uint32_t g3d_mesh_soft(fs98_addr program, fs98_addr points, g3d_mesh_successor next);
extern int g3d_mesh_precision;

static int32_t points[NPOINTS][4];
static uint8_t base[PROGRAM], side[3][PROGRAM];

/* +0x64 for the three opcodes the compiler steps over, lengths of the
 * harness's own (each side calls the same one). */
static fs98_addr next_instruction(fs98_addr p)
{
    uint16_t op;

    memcpy(&op, (void *)(uintptr_t)p, 2);
    return op == 0x1e ? p + 4 : op == 0x7d ? p + 6 : op == 0x81 ? p + 8 : 0;
}

static fs98_addr STDCALL retail_next_instruction(fs98_addr program)
{
    return next_instruction(program);
}

/* Live lane: CD's own decoder (4/2/4 for 0x1e/0x7d/0x81) stays in place and the C lanes call it. */
static int live_lengths;
static uint8_t original_sibling[5];

static fs98_addr live_next_instruction(fs98_addr program)
{
    return ((fs98_addr (STDCALL *)(fs98_addr))(void *)G3D_AT(0x206e2850))(program);
}

/* Integrated lane: the C lanes call the rebuilt G3D's own +0x64 (retail stdcall adapter, G3D_ours.dll) and the
 * compiled programs are walked with it. */
static fs98_addr (STDCALL *ours_slot)(fs98_addr);

static fs98_addr integrated_next_instruction(fs98_addr program)
{
    return ours_slot(program);
}

/* The dispatch order over a compiled program: instruction offsets from its first word, by the integrated successor. */
static uint32_t walk(const uint8_t *buffer, uint32_t *offsets)
{
    uint32_t count = 0, at = (uint32_t)(uintptr_t)buffer + 0x10;

    while (count < 8 && at >= (uint32_t)(uintptr_t)buffer + 0x10 && at < (uint32_t)(uintptr_t)buffer + PROGRAM) {
        offsets[count++] = at - (uint32_t)(uintptr_t)buffer;
        at = integrated_next_instruction(at);
        if (!at)
            break;
    }
    return count;
}

static uint32_t seed;

static uint32_t rnd(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static double frand(void)
{
    return (rnd() & 0xffffff) / 16777216.0;
}

static void put16(uint8_t **p, uint32_t v)
{
    (*p)[0] = (uint8_t)v;
    (*p)[1] = (uint8_t)(v >> 8);
    *p += 2;
}

static uint16_t control_word(void)
{
    uint16_t cw;

    __asm__ __volatile__ ("fnstcw %0" : "=m" (cw));
    return cw;
}

static void set_control_word(uint16_t cw)
{
    __asm__ __volatile__ ("fldcw %0" : : "m" (cw));
}

/* n vertices into the point table from `first`, their indices to idx. */
static void make_polygon(uint32_t n, uint16_t *idx)
{
    double ang[150], u[3], v[3], o[3], scale, t;
    uint32_t i, k, first, step;
    int bent = rnd() % 6 == 0;

    for (i = 0; i < n; i++)
        ang[i] = frand() * 6.283185307179586;
    if (rnd() % 8)                        /* in order, so simple; else not */
        for (i = 1; i < n; i++)
            for (k = i; k > 0 && ang[k - 1] > ang[k]; k--) {
                t = ang[k];
                ang[k] = ang[k - 1];
                ang[k - 1] = t;
            }
    for (k = 0; k < 3; k++) {
        u[k] = frand() * 2 - 1;
        v[k] = frand() * 2 - 1;
    }
    if (rnd() % 3 == 0) {                 /* or along the axes */
        memset(u, 0, sizeof u);
        memset(v, 0, sizeof v);
        k = rnd() % 3;
        u[k] = 1;
        v[(k + 1 + rnd() % 2) % 3] = 1;
    }
    scale = ldexp(1.0, (int)(rnd() % 26)) * (1 + frand());
    for (k = 0; k < 3; k++)
        o[k] = (frand() * 2 - 1) * scale * (rnd() % 2 ? 4 : 0.25);
    first = rnd() % (NPOINTS - 0x200);
    step = rnd() % 4 ? 1 : 1 + rnd() % 3;     /* spreads past 0xff now and then */
    for (i = 0; i < n; i++) {
        double r = scale * (rnd() % 3 ? 0.5 + frand() : 1.0), x = r * cos(ang[i]), y = r * sin(ang[i]);
        uint32_t at = (first + i * step) % NPOINTS;

        for (k = 0; k < 3; k++) {
            double c = o[k] + x * u[k] + y * v[k];

            if (bent)
                c += (frand() * 2 - 1) * scale * 0.05;
            if (rnd() % 64 == 0)
                c = 0;
            if (c > 2147483000.0)
                c = 2147483000.0;
            if (c < -2147483000.0)
                c = -2147483000.0;
            points[at][k] = (int32_t)c;
        }
        idx[i] = (uint16_t)at;
        if (i > 0 && rnd() % 40 == 0)     /* a repeated point */
            idx[i] = idx[i - 1];
    }
    if (rnd() % 30 == 0 && n > 4)         /* three in a row on a line */
        for (k = 0; k < 3; k++)
            points[idx[2]][k] = (points[idx[1]][k] - points[idx[0]][k]) * 2 + points[idx[0]][k];
}

static uint32_t polygon_size(void)
{
    uint32_t k = rnd() % 100;

    return k < 3 ? 3 : k < 70 ? 4 + rnd() % 9 : k < 97 ? 13 + rnd() % 30 : 43 + rnd() % 108;
}

static const char *make_program(void)
{
    uint8_t *p = base;
    uint16_t idx[150];
    uint32_t n = polygon_size(), kind = rnd() % 4, i, skips;
    static const char *names[4] = { "facet", "face", "surface", "0x18 surface" };

    for (i = 0; i < PROGRAM; i++)
        base[i] = (uint8_t)rnd();
    p = base + 0x10;
    put16(&p, 0x38);
    skips = rnd() % 3 ? 0 : 1 + rnd() % 3;
    for (i = 0; i < skips; i++) {
        uint32_t op = rnd() % 3, len = op == 0 ? 4 : op == 1 ? (live_lengths ? 2 : 6) : (live_lengths ? 4 : 8), k;

        put16(&p, op == 0 ? 0x1e : op == 1 ? 0x7d : 0x81);
        for (k = 2; k < len; k += 2)
            put16(&p, rnd() % 4 ? (uint16_t)rnd() : 2);
    }
    make_polygon(n, idx);
    switch (kind) {
    case 0:
        put16(&p, 0x3e);
        put16(&p, n);
        for (i = 0; i < 5; i++)
            put16(&p, (uint16_t)rnd());
        for (i = 0; i < n; i++)
            put16(&p, idx[i]);
        break;
    case 1:
        put16(&p, 0x1d);
        put16(&p, n);
        for (i = 0; i < 6; i++)
            put16(&p, (uint16_t)rnd());
        for (i = 0; i < n; i++)
            put16(&p, idx[i]);
        break;
    default:
        if (kind == 3) {
            put16(&p, 0x18);
            for (i = 2; i < 0x18; i += 2)
                put16(&p, (uint16_t)rnd());
        } else {
            put16(&p, 0x05);
        }
        for (i = 0; i < n; i++) {
            put16(&p, i == 0 ? 0x0f : 0x10);
            put16(&p, idx[i]);
        }
        if (rnd() % 30)
            put16(&p, 0x08);
        break;
    }
    return names[kind];
}

/* Retail's G3D.DLL, wherever it loaded: the 0x38 pass at 0x206e35b0; its
 * call to the +0x64 sibling (0x206e2850, the instruction lengths) goes to
 * the harness's, as the C's does; its _CIacos (import slot 0x20712070) is
 * the CD's. */
static void sibling_patch(int test_lengths)
{
    uint8_t *sibling = G3D_AT(0x206e2850);
    int32_t rel = (int32_t)((uintptr_t)retail_next_instruction - ((uintptr_t)sibling + 5));
    DWORD old;

    VirtualProtect(sibling, 5, PAGE_EXECUTE_READWRITE, &old);
    if (test_lengths) {
        sibling[0] = 0xe9;
        memcpy(sibling + 1, &rel, 4);
    } else {
        memcpy(sibling, original_sibling, 5);
    }
    VirtualProtect(sibling, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), sibling, 5);
}

static void retail_load(void)
{
    HMODULE crt;
    DWORD old;
    uint8_t *sibling;
    int32_t rel;
    void *acos;

    retail = LoadLibraryA("G3D_mesh_retail.dll");
    crt = LoadLibraryA("MSVCRT_cd.dll");
    if (retail == NULL || crt == NULL) {
        printf("cannot load G3D_mesh_retail.dll or MSVCRT_cd.dll (%lu)\n", GetLastError());
        exit(2);
    }
    acos = (void *)GetProcAddress(crt, "_CIacos");
    if (acos == NULL) {
        printf("MSVCRT_cd.dll: no _CIacos\n");
        exit(2);
    }
    sibling = G3D_AT(0x206e2850);
    rel = (int32_t)((uintptr_t)retail_next_instruction - ((uintptr_t)sibling + 5));
    memcpy(original_sibling, sibling, 5);
    VirtualProtect(sibling, 5, PAGE_EXECUTE_READWRITE, &old);
    sibling[0] = 0xe9;
    memcpy(sibling + 1, &rel, 4);
    VirtualProtect(sibling, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), sibling, 5);
    VirtualProtect(G3D_AT(0x20712070), 4, PAGE_READWRITE, &old);
    memcpy(G3D_AT(0x20712070), &acos, 4);
    VirtualProtect(G3D_AT(0x20712070), 4, old, &old);
    g3d_compile_mesh = (uint32_t (STDCALL *)(uint32_t))(void *)G3D_AT(0x206e35b0);
}

int main(int argc, char **argv)
{
    uint32_t n = argc > 1 ? (uint32_t)arg_count(argv[1]) : 100000;
    uint32_t first = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 0) : 0, s, k;
    uint32_t live_differ[3][2] = {{ 0, 0 }, { 0, 0 }, { 0, 0 }}, lane, meshes = 0, refused = 0, by_pc[3] = { 0, 0, 0 };
    static const uint16_t words[3] = { 0x007f, 0x027f, 0x037f };
    static const int bits[3] = { 24, 53, 64 };
    uint32_t table = (uint32_t)(uintptr_t)points;
    uint16_t saved = control_word();

    {
        HMODULE ours = LoadLibraryA("G3D_ours.dll");
        uint8_t *link = ours ? (uint8_t *)(uintptr_t)GetProcAddress(ours, "Linkage") : NULL;

        if (!link) {
            printf("cannot load G3D_ours.dll's Linkage\n");
            return 2;
        }
        ours_slot = *(fs98_addr (STDCALL **)(fs98_addr))(void *)(link + 0x64);
    }
    retail_load();
    memcpy(G3D_AT(0x206f9000 + 0x12a), &table, 4);
    for (lane = 0; lane < 3; lane++)
    for (s = first; s < first + n; s++) {
        g3d_mesh_successor callback = lane == 2 ? integrated_next_instruction : lane ? live_next_instruction : next_instruction;

        live_lengths = lane != 0;
        if (s == first)
            sibling_patch(lane == 0);
        const char *kind;
        uint32_t pc;
        uint16_t cw[3];

        seed = s * 2654435761u + 0x9e3779b9u;
        if (seed == 0)
            seed = 1;
        rnd();
        pc = rnd() % 3;
        kind = make_program();
        for (k = 0; k < 3; k++)
            memcpy(side[k], base, PROGRAM);
        g3d_mesh_precision = bits[pc];
        set_control_word(words[pc]);
        g3d_compile_mesh((uint32_t)(uintptr_t)(side[0] + 0x10));
        cw[0] = control_word();
        set_control_word(words[pc]);
        g3d_mesh_hw((uint32_t)(uintptr_t)(side[1] + 0x10), table, callback);
        cw[1] = control_word();
        set_control_word(words[pc]);
        g3d_mesh_soft((uint32_t)(uintptr_t)(side[2] + 0x10), table, callback);
        cw[2] = control_word();
        set_control_word(saved);
        by_pc[pc] += !lane;
        if (memchr(side[0], 0x90, PROGRAM) && memcmp(side[0], base, PROGRAM) != 0) {
            uint32_t i;

            for (i = 0x12; i + 1 < PROGRAM; i += 2)
                if (side[0][i] == 0x90 && side[0][i + 1] == 0 && base[i] != 0x90)
                    break;
            if (i + 1 < PROGRAM)
                meshes += !lane;
            else
                refused += !lane;
        } else {
            refused += !lane;
        }
        if (lane == 2) {
            uint32_t seq[3][8], len[3];

            for (k = 0; k < 3; k++)
                len[k] = walk(side[k], seq[k]);
            for (k = 1; k < 3; k++)
                if (len[0] != len[k] || memcmp(seq[0], seq[k], len[0] * 4))
                    live_differ[lane][k - 1]++;
        }
        for (k = 1; k < 3; k++)
            if (memcmp(side[0], side[k], PROGRAM) != 0 || cw[0] != words[pc] || cw[k] != words[pc]) {
                uint32_t i;

                if (live_differ[lane][k - 1]++ < 5) {
                    for (i = 0; i < PROGRAM && side[0][i] == side[k][i]; i++)
                        ;
                    printf("%s scenario %u (%s, %d-bit): %s differs at byte %#x (%02x, %02x), cw %04x %04x\n",
                           lane == 2 ? "integrated" : lane ? "live" : "patched", s, kind, bits[pc], k == 1 ? "x87 C" : "software C", i,
                           i < PROGRAM ? side[0][i] : 0, i < PROGRAM ? side[k][i] : 0, cw[0], cw[k]);
                }
            }
    }
    printf("g3dmeshdiff: %u polygons (24/53/64-bit: %u %u %u), %u meshed, %u not; "
           "x87 C %u differ, software C %u differ\n",
           n, by_pc[0], by_pc[1], by_pc[2], meshes, refused, live_differ[0][0], live_differ[0][1]);
    printf("g3dmeshdiff live decoder (4/2/4): x87 C %u differ, software C %u differ\n",
           live_differ[1][0], live_differ[1][1]);
    printf("g3dmeshdiff integrated successor and dispatch order (4/2/4): x87 C %u differ, software C %u differ\n",
           live_differ[2][0], live_differ[2][1]);
    return live_differ[0][0] || live_differ[0][1] || live_differ[1][0] || live_differ[1][1] ||
           live_differ[2][0] || live_differ[2][1];
}
