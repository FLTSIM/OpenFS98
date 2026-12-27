/* G3D.DLL -- module id 14: the 3D pipeline, a virtual machine for scenery.
 *
 * G3D runs FS5/FS98 scenery bytecode -- opcodes 0x00..0x93, the language of
 * BGL files and of FE's scene stream -- through an interpreter whose
 * handlers transform points by the view matrix, clip, and set up spans for
 * HG2D.  It keeps a depth-sorted queue of models for the frame, and carries
 * built-in scenery of its own in .data: the world's land classes and coasts,
 * runways, the sky.  docs/modules/g3d.md has the layout and the plan.
 *
 * Retail is hand-written assembly from .text+0x20 to the end, with ATC's
 * stack-alignment wrapper around every import call (no observable effect,
 * not reproduced).  It passes values in registers and in flags, so it is
 * transliterated with register variables, as window.c and demo.c are, and
 * the comments carry retail's addresses.  Addresses in .data are written as
 * retail's, through V(), so a number in a listing can be grepped for here.
 *
 * The whole 0x18450-byte .data image is kept at retail's offsets.  Its
 * pointers into itself are installed at load from a generated table.  Its
 * code pointers -- the opcode table, the dispatch tables, the addresses
 * embedded in the built-in bytecode -- keep retail's values: only G3D calls
 * through them, and routine() maps a retail address to the routine here, so
 * the image stays byte for byte retail's.  Code G3D hands to other modules
 * (CHAIN callbacks) is passed as itself.
 *
 * Most Linkage services enter through a thunk (SERVICE below) that
 * loads the caller's eax, ecx and edx into the register variables and hands
 * back eax, ecx and edx as the transliteration leaves them, so what a caller
 * reads in a register after a call is retail's by construction.
 */
#include <windows.h>
#include "fs98/divide.h"
#include "fs98/image_end.h"
#include <stdint.h>

#include "fs98/linkage.h"
#include "fs98/host.h"
#include "fs98/g3d.h"
#include "g3d_mesh.h"

#define G3D_IMAGE_SIZE 0x18450u
#define G3D_DATA_VA    0x206f9000u    /* retail's .data */
#define G3D_LINKAGE    0x058u

typedef volatile uint8_t  g3d_v8;
typedef volatile uint16_t __attribute__((may_alias)) g3d_v16;
typedef volatile uint32_t __attribute__((may_alias)) g3d_v32;

struct g3d_image {
    uint8_t bytes[G3D_IMAGE_SIZE];
};

extern struct g3d_image g3d_image;

#define D       ((uint32_t)(uintptr_t)g3d_image.bytes)
#define V(a)    (D + ((uint32_t)(a) - G3D_DATA_VA))
#define M8(a)   (*(g3d_v8  *)(uintptr_t)(uint32_t)(a))
#define M16(a)  (*(g3d_v16 *)(uintptr_t)(uint32_t)(a))
#define M32(a)  (*(g3d_v32 *)(uintptr_t)(uint32_t)(a))

/* The ImportTable's links, as retail reads them (ds:0x206f9004 and on). */
#define HOST     M32(V(0x206f9004))
#define G        M32(V(0x206f900c))
#define CHAIN    M32(V(0x206f9014))
#define HG2D     M32(V(0x206f901c))
#define UTIL     M32(V(0x206f9024))
#define FE       M32(V(0x206f902c))
#define WINDOW   M32(V(0x206f9034))
#define WEATHERM M32(V(0x206f903c))

typedef uint32_t (FS98_STDCALL *f0)(void);
typedef uint32_t (FS98_STDCALL *f1)(uint32_t);
typedef uint32_t (FS98_STDCALL *f2)(uint32_t, uint32_t);
typedef uint32_t (FS98_STDCALL *f3)(uint32_t, uint32_t, uint32_t);
typedef uint32_t (FS98_STDCALL *f4)(uint32_t, uint32_t, uint32_t, uint32_t);

#define CALL(m, off, fn) (*(fn *)(uintptr_t)((m) + (off)))

/* ---- registers -------------------------------------------------------------- */

/* Not static: the service thunks load and read them by name. */
uint32_t g3d_eax, g3d_ebx, g3d_ecx, g3d_edx, g3d_esi, g3d_edi, g3d_ebp;
#define eax g3d_eax
#define ebx g3d_ebx
#define ecx g3d_ecx
#define edx g3d_edx
#define esi g3d_esi
#define edi g3d_edi
#define ebp g3d_ebp

/* A trace build (-DG3D_TRACE) logs the registers at points named by their
 * retail addresses, to compare with the harness's retail tracer. */
#ifdef G3D_TRACE
static void trace(const uint32_t v[8])
{
    static HANDLE f = INVALID_HANDLE_VALUE;
    static const char hex[] = "0123456789abcdef";
    static const char *const name[8] = { "", " eax ", " ebx ", " ecx ", " edx ", " esi ",
                                         " edi ", " ebp " };
    char line[128];
    DWORD n;
    int i, j, k = 0;

    if (f == INVALID_HANDLE_VALUE)
        f = CreateFileA("g3d_ours_trace.txt", GENERIC_WRITE, FILE_SHARE_READ, 0,
                        CREATE_ALWAYS, 0, 0);
    for (i = 0; i < 8; i++) {
        for (j = 0; name[i][j]; j++)
            line[k++] = name[i][j];
        for (j = 28; j >= 0; j -= 4)
            line[k++] = hex[(v[i] >> j) & 15];
    }
    line[k++] = '\n';
    WriteFile(f, line, (DWORD)k, &n, 0);
}
#define TRACE(at) trace((const uint32_t[8]){at, eax, ebx, ecx, edx, esi, edi, ebp})
#else
#define TRACE(at) ((void)0)
#endif

/* The carry and sign flags, where a routine returns status in them. */
static uint32_t cf, sf;

/* A routine of retail's, by address: see routine() at the end. */
typedef void (*routine_fn)(void);
static routine_fn routine(uint32_t a);

#define AX        ((uint16_t)eax)
#define BX        ((uint16_t)ebx)
#define CX        ((uint16_t)ecx)
#define DX        ((uint16_t)edx)
#define SI        ((uint16_t)esi)
#define DI        ((uint16_t)edi)
#define BP        ((uint16_t)ebp)
#define AL        ((uint8_t)eax)
#define CL        ((uint8_t)ecx)
#define SET_LO(r, v)  ((r) = ((r) & 0xffff0000u) | (uint16_t)(v))
#define SET_AX(v) SET_LO(eax, v)
#define SET_BX(v) SET_LO(ebx, v)
#define SET_CX(v) SET_LO(ecx, v)
#define SET_DX(v) SET_LO(edx, v)
#define SET_SI(v) SET_LO(esi, v)
#define SET_DI(v) SET_LO(edi, v)
#define SET_BP(v) SET_LO(ebp, v)
#define SET_AL(v) (eax = (eax & 0xffffff00u) | (uint8_t)(v))
#define SET_CL(v) (ecx = (ecx & 0xffffff00u) | (uint8_t)(v))
#define SET_BL(v) (ebx = (ebx & 0xffffff00u) | (uint8_t)(v))
#define SET_DL(v) (edx = (edx & 0xffffff00u) | (uint8_t)(v))
#define AH        ((uint8_t)(eax >> 8))
#define BH        ((uint8_t)(ebx >> 8))
#define CH        ((uint8_t)(ecx >> 8))
#define DH        ((uint8_t)(edx >> 8))
#define BL        ((uint8_t)ebx)
#define DL        ((uint8_t)edx)
#define SET_AH(v) (eax = (eax & 0xffff00ffu) | ((uint32_t)(uint8_t)(v) << 8))
#define SET_BH(v) (ebx = (ebx & 0xffff00ffu) | ((uint32_t)(uint8_t)(v) << 8))
#define SET_CH(v) (ecx = (ecx & 0xffff00ffu) | ((uint32_t)(uint8_t)(v) << 8))
#define SET_DH(v) (edx = (edx & 0xffff00ffu) | ((uint32_t)(uint8_t)(v) << 8))

/* Shifts by cl: the count is masked to five bits, as the instruction does. */
static uint32_t sar32(uint32_t v, uint32_t n)
{
    n &= 31;
    return (uint32_t)((int32_t)v >> n);
}

static uint32_t shl32(uint32_t v, uint32_t n)
{
    return v << (n & 31);
}

/* imul r/m16: dx:ax = ax * b, signed */
static void imul16(uint16_t b)
{
    uint32_t p = (uint32_t)((int32_t)(int16_t)AX * (int16_t)b);

    SET_AX(p);
    SET_DX(p >> 16);
}

/* imul r/m32: edx:eax = eax * b, signed */
static void imul32(uint32_t b)
{
    int64_t p = (int64_t)(int32_t)eax * (int32_t)b;

    eax = (uint32_t)p;
    edx = (uint32_t)((uint64_t)p >> 32);
}

/* idiv r/m32 of edx:eax.  Retail divides by zero and into overflow, and the
 * host's filter (0x4119a0, around the sim's main loop) repairs the fault:
 * the quotient becomes 0x7fffffff, or 0x80000001 when the divisor and edx
 * differ in sign, and the remainder 0x7fffffff.  Here that is done without
 * the fault. */
static void idiv32(uint32_t d)
{
    int64_t n = (int64_t)(((uint64_t)edx << 32) | eax), q;

    if (d != 0) {
        q = n / (int32_t)d;
        if (q >= INT32_MIN && q <= INT32_MAX) {
            eax = (uint32_t)q;
            edx = (uint32_t)(n % (int32_t)d);
            return;
        }
    }
    eax = ((int32_t)d < 0) != ((int32_t)edx < 0) ? 0x80000001u : 0x7fffffffu;
    edx = 0x7fffffffu;
}

/* idiv r/m16 of dx:ax, with the host's repair: 0x7fff (0x8001 when the
 * divisor and dx differ in sign) and a remainder of 0x7fff on a fault. */
static void idiv16(uint16_t d)
{
    int32_t n = (int32_t)((uint32_t)DX << 16 | AX), q;

    if (d != 0) {
        q = n / (int16_t)d;
        if (q >= -0x8000 && q <= 0x7fff && !(n == INT32_MIN && (int16_t)d == -1)) {
            SET_AX(q);
            SET_DX(n % (int16_t)d);
            return;
        }
    }
    SET_AX(((int16_t)d < 0) != ((int16_t)DX < 0) ? 0x8001 : 0x7fff);
    SET_DX(0x7fff);
}

/* div r/m16 of dx:ax, with the host's repair: all ones on a fault. */
static void div16(uint16_t d)
{
    uint32_t n = (uint32_t)DX << 16 | AX;

    if (d != 0 && n / d <= 0xffff) {
        SET_AX(n / d);
        SET_DX(n % d);
        return;
    }
    SET_AX(0xffff);
    SET_DX(0xffff);
}

/* cdq */
static void cdq(void)
{
    edx = (uint32_t)((int32_t)eax >> 31);
}

/* A service's entry.  The caller's registers go into the register variables,
 * the body runs with a pointer to its stack arguments, and eax, ecx and edx
 * come back as the body leaves them; ebx, esi, edi and ebp are the caller's,
 * as every retail service here pushes and pops them.  `bytes` is the
 * service's ret N. */
#define SERVICE(name, bytes)                                                  \
    static void name##_body(const uint32_t *arg)                             \
        __attribute__((used, noinline));                                     \
    __asm__(".text\n\t.p2align 4\n"                                          \
            "_" #name ":\n\t"                                                \
            "movl %eax, _g3d_eax\n\tmovl %ecx, _g3d_ecx\n\t"                 \
            "movl %edx, _g3d_edx\n\tmovl %ebx, _g3d_ebx\n\t"                 \
            "movl %esi, _g3d_esi\n\tmovl %edi, _g3d_edi\n\t"                 \
            "movl %ebp, _g3d_ebp\n\t"                                        \
            "pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\tpushl %ebp\n\t"       \
            "leal 20(%esp), %eax\n\tpushl %eax\n\t"                          \
            "call _" #name "_body\n\t"                                       \
            "addl $4, %esp\n\t"                                              \
            "popl %ebp\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\t"           \
            "movl _g3d_eax, %eax\n\tmovl _g3d_ecx, %ecx\n\t"                 \
            "movl _g3d_edx, %edx\n\t"                                        \
            "ret $" #bytes "\n");                                            \
    void name(void)

/* A service that keeps none of the caller's registers (the routines other
 * modules call with a record in esi, which retail pushes nothing round):
 * every register comes back as the body leaves it. */
#define SERVICE_RAW(name, bytes)                                              \
    static void name##_body(const uint32_t *arg)                             \
        __attribute__((used, noinline));                                     \
    __asm__(".text\n\t.p2align 4\n"                                          \
            "_" #name ":\n\t"                                                \
            "movl %eax, _g3d_eax\n\tmovl %ecx, _g3d_ecx\n\t"                 \
            "movl %edx, _g3d_edx\n\tmovl %ebx, _g3d_ebx\n\t"                 \
            "movl %esi, _g3d_esi\n\tmovl %edi, _g3d_edi\n\t"                 \
            "movl %ebp, _g3d_ebp\n\t"                                        \
            "pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\tpushl %ebp\n\t"       \
            "leal 20(%esp), %eax\n\tpushl %eax\n\t"                          \
            "call _" #name "_body\n\t"                                       \
            "addl $4, %esp\n\t"                                              \
            "popl %ebp\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\t"           \
            "movl _g3d_ebx, %ebx\n\tmovl _g3d_esi, %esi\n\t"                 \
            "movl _g3d_edi, %edi\n\tmovl _g3d_ebp, %ebp\n\t"                 \
            "movl _g3d_eax, %eax\n\tmovl _g3d_ecx, %ecx\n\t"                 \
            "movl _g3d_edx, %edx\n\t"                                        \
            "ret $" #bytes "\n");                                            \
    void name(void)

/* ---- the transform core: .text+0x20..+0x535 ---------------------------------- */

typedef struct {
    uint32_t x, y, depth;
} flat_vertex;

typedef struct {
    flat_vertex vertex;
    uint32_t successor;
} flat_stream_point;

typedef struct {
    flat_vertex vertex;
    uint32_t x_magnitude, magnitude, count;
    uint8_t shift;
    int writes_shift;
} normalised_vertex;

typedef struct {
    uint16_t x, y, z;
} point_words;

static flat_vertex read_vertex(uint32_t address)
{
    flat_vertex vertex;

    vertex.x = M32(address);
    vertex.y = M32(address + 4);
    vertex.depth = M32(address + 8);
    return vertex;
}

/* a 48-bit value (a word, then a dword) in the low 48 bits */
static uint64_t load48(uint32_t address)
{
    return (uint64_t)M32(address + 2) << 16 | M16(address);
}

static void store48(uint32_t address, uint64_t value)
{
    M16(address) = (uint16_t)value;
    M32(address + 2) = (uint32_t)(value >> 16);
}

static point_words read_point_words(uint32_t address)
{
    point_words words;

    words.x = M16(address);
    words.y = M16(address + 2);
    words.z = M16(address + 4);
    return words;
}

static flat_vertex fixed_point(point_words words)
{
    return (flat_vertex){(uint32_t)words.x << 16, (uint32_t)words.y << 16,
                         (uint32_t)words.z << 16};
}

/* 0x206e13a2: one's-complement magnitudes, including zero for -1. */
static uint32_t point_magnitude(uint32_t value)
{
    return value ^ sar32(value, 31);
}

static normalised_vertex normalise(flat_vertex vertex)
{
    uint32_t x = point_magnitude(vertex.x);
    uint32_t magnitude = x | point_magnitude(vertex.y) | point_magnitude(vertex.depth);
    normalised_vertex result = {vertex, x, magnitude, vertex.depth, 0, 0};
    uint32_t bit;

    if (magnitude == 0) {
        result.shift = M8(V(0x206f9122));
        return result;
    }
    bit = 31u - (uint32_t)__builtin_clz(magnitude);
    result.count = bit;
    result.writes_shift = 1;
    if (bit <= 27) {
        uint32_t count = bit <= 3 ? 25 : 28 - bit;

        result.count = count;
        result.shift = (uint8_t)count;
        result.vertex = (flat_vertex){shl32(vertex.x, count), shl32(vertex.y, count),
                                      shl32(vertex.depth, count)};
    } else if (bit > 28) {
        uint32_t count = bit - 28;

        result.shift = (uint8_t)(0u - count);
        result.vertex = (flat_vertex){sar32(vertex.x, count), sar32(vertex.y, count),
                                      sar32(vertex.depth, count)};
    }
    return result;
}

static void publish_normalisation(normalised_vertex result)
{
    eax = result.x_magnitude;
    ebx = result.magnitude;
    ecx = result.count;
    ebp = result.vertex.x;
    edi = result.vertex.y;
    edx = result.vertex.depth;
    if (result.writes_shift)
        M8(V(0x206f9122)) = result.shift;
}

typedef struct {
    uint32_t value, borrow;
    int overflow;
} point_difference;

static point_difference subtract_point(uint32_t value, uint32_t eye)
{
    uint32_t difference = value - eye;

    return (point_difference){difference, value < eye,
                              ((value ^ eye) & (value ^ difference)) >> 31};
}

static uint32_t recover_half(point_difference difference)
{
    return (difference.value >> 1) | ((difference.borrow ^ 1u) << 31);
}

static uint32_t difference_of_halves(uint32_t value, uint32_t eye_half)
{
    return sar32(sar32(value, 1) - eye_half, 2);
}

/* 0x206e1069: reread scratch and coefficients for every row. Each row
 * writes two independently addressable words before the next row reads. */
static void rotate_row(uint32_t globals, uint32_t row, uint32_t out)
{
    int16_t x_word = (int16_t)M16(V(0x206f912e));
    uint32_t x = (uint32_t)((int32_t)x_word * (int16_t)M16(globals + 0xce8 + row));
    int16_t y_word = (int16_t)M16(V(0x206f9130));
    uint32_t y = (uint32_t)((int32_t)y_word * (int16_t)M16(globals + 0xcee + row));
    int16_t z_word = (int16_t)M16(V(0x206f9132));
    uint32_t z = (uint32_t)((int32_t)z_word * (int16_t)M16(globals + 0xcf4 + row));
    uint32_t doubled = (x + y + z) << 1;

    M16(out) = (uint16_t)doubled;
    M16(out + 2) = (uint16_t)(doubled >> 16);
    SET_BX(x + y);
    SET_AX(doubled);
    SET_DX(doubled >> 16);
}

static void rotate_view(uint32_t out)
{
    uint32_t globals = G;
    uint16_t shift;

    rotate_row(globals, 0, out);
    rotate_row(globals, 2, out + 4);
    rotate_row(globals, 4, out + 8);
    shift = M16(globals + 0xd42);
    SET_CX(shift);
    M32(out + 8) = sar32(M32(out + 8), shift);
}

/* 0x206e127b: subtract the eye before normalization. If an axis
 * overflows, the earlier differences lose three bits and the later
 * differences use independently halved operands. */
static flat_vertex point_relative_into(flat_vertex vertex, uint32_t out)
{
    uint32_t globals;
    point_difference x, y, z;

    ebp = vertex.x;
    edi = vertex.y;
    edx = vertex.depth;
    if (M16(V(0x206f9159)) != 0) {
        uint16_t shift = M16(V(0x206f9159));

        SET_CX(shift);
        vertex = (flat_vertex){sar32(vertex.x, shift), sar32(vertex.y, shift),
                               sar32(vertex.depth, shift)};
    }
    globals = G;
    ebx = globals;
    x = subtract_point(vertex.x, M32(globals + 0xcdc));
    if (x.overflow) {                            /* 0x206e12dc */
        vertex.x = sar32(recover_half(x), 2);
        vertex.y = difference_of_halves(vertex.y, sar32(M32(globals + 0xce0), 1));
        cf = x.borrow;
        goto z_halved;
    }
    y = subtract_point(vertex.y, M32(globals + 0xce0));
    if (y.overflow) {                            /* 0x206e12f3 */
        vertex.x = sar32(x.value, 3);
        vertex.y = sar32(recover_half(y), 2);
        cf = y.borrow;
z_halved:                                        /* 0x206e12fc */
        eax = sar32(M32(globals + 0xce4), 1);
        vertex.depth = difference_of_halves(vertex.depth, eax);
        goto overflowed;
    }
    z = subtract_point(vertex.depth, M32(globals + 0xce4));
    cf = z.borrow;
    if (z.overflow) {                            /* 0x206e130d */
        vertex = (flat_vertex){sar32(x.value, 3), sar32(y.value, 3),
                               sar32(recover_half(z), 2)};
        goto overflowed;
    }
    {
        normalised_vertex result = normalise((flat_vertex){x.value, y.value, z.value});

        publish_normalisation(result);
        vertex = result.vertex;
    }
    goto halves;
overflowed:
    M8(V(0x206f9122)) = 0xfd;
halves:                                          /* 0x206e12a8 */
    edx = vertex.depth >> 16;
    M16(V(0x206f9132)) = DX;
    edi = vertex.y >> 16;
    M16(V(0x206f9130)) = DI;
    ebp = vertex.x >> 16;
    M16(V(0x206f912e)) = BP;
    edi = out;
    rotate_view(out);
    return read_vertex(out);
}

/* 0x206e121e: publish the successor before the eye-relative transform.
 * RETAIL BUG (kept): G3D-7 -- this byte starts at zero and shifts right
 * on every call, so the two-word form cannot be enabled by the decoder. */
static flat_stream_point point_from_stream(uint32_t operand, uint32_t destination)
{
    point_words words;
    uint32_t successor;
    uint8_t flag;

    edi = destination;
    words.x = M16(operand + 1);
    flag = M8(V(0x206f9156));
    M8(V(0x206f9156)) = flag >> 1;
    if (!(flag & 1)) {
        words.y = M16(operand + 3);
        words.z = M16(operand + 5);
        successor = operand + 7;
    } else {
        words.y = M16(V(0x206f9157));
        words.z = M16(operand + 3);
        successor = operand + 5;
    }
    /* The decoded words sit in EBP/EDI/EDX when the successor is published. */
    flat_vertex decoded = fixed_point(words);

    ebp = decoded.x;
    edi = decoded.y;
    edx = decoded.depth;
    ebx = successor;
    M32(V(0x206f9126)) = successor;
    return (flat_stream_point){point_relative_into(decoded, destination), successor};
}

/* 0x206e105e -- shaded first/next transform adapters, without an outcode. */
static void vertex_a_only(void)
{
    (void)point_from_stream(ebx, V(0x206f90c0));
}

/* 0x206e1263: the ESI decoder advances before the transform. */
static flat_stream_point point_from_esi(uint32_t operand, uint32_t destination)
{
    flat_vertex vertex = fixed_point(read_point_words(operand));
    uint32_t successor = operand + 6;

    esi = successor;
    return (flat_stream_point){point_relative_into(vertex, destination), successor};
}

/* 0x206e1150 / 0x206e118c: strict signed comparisons against Z and -Z. */
static uint8_t outcode(flat_vertex vertex, uint32_t out)
{
    uint32_t negative_depth = 0u - vertex.depth;
    int32_t low = (int32_t)negative_depth, high = (int32_t)vertex.depth;
    int32_t x = (int32_t)vertex.x, y = (int32_t)vertex.y;
    uint8_t code = (uint8_t)(((x < low) << 3) | ((x > high) << 2) |
                             ((y < low) << 1) | (y > high));

    ebx = vertex.x;
    ecx = vertex.y;
    edx = vertex.depth;
    esi = negative_depth;
    SET_AL(code);
    M8(out) = code;
    return code;
}

static uint8_t outcode_a(flat_vertex vertex) { return outcode(vertex, V(0x206f911c)); }
static uint8_t outcode_b(flat_vertex vertex) { return outcode(vertex, V(0x206f911e)); }

/* 0x206e11c8, 0x206e11d8, 0x206e1404 and 0x206e155f..0x206e1576 have
 * no reachable callers and remain omitted. */

static uint32_t sub_half(uint32_t value, uint32_t eye)
{
    point_difference difference = subtract_point(value, eye);

    cf = difference.borrow;
    return difference.overflow ? recover_half(difference) : sar32(difference.value, 1);
}

/* 0x206e147c: SHRD 15 of the signed 16x32 row sum. */
static uint32_t rotate_row32(uint32_t globals, uint32_t row)
{
    int16_t x_coefficient = (int16_t)M16(globals + 0xce8 + row);
    int64_t first = (int64_t)x_coefficient * (int32_t)M32(V(0x206fd210));
    int16_t y_coefficient = (int16_t)M16(globals + 0xcee + row);
    int64_t second = (int64_t)y_coefficient * (int32_t)M32(V(0x206fd214));
    int16_t z_coefficient = (int16_t)M16(globals + 0xcf4 + row);
    int64_t third = (int64_t)z_coefficient * (int32_t)M32(V(0x206fd218));
    uint64_t pair = (uint64_t)(first + second);
    uint64_t sum = pair + (uint64_t)third;

    ebx = (uint32_t)pair;
    ecx = (uint32_t)(pair >> 32);
    edx = (uint32_t)(sum >> 32);
    return (uint32_t)(sum >> 15);
}

/* 0x206e1411: halve each difference, then rotate using the 2.15 matrix.
 * Each output can alias scratch or coefficients used by later rows. */
static void transform_to(point_words words, uint32_t destination)
{
    flat_vertex vertex = fixed_point(words);
    uint32_t keep_esi = esi, globals, row;
    uint8_t shift;

    edi = destination;
    M8(V(0x206f9122)) = 1;
    shift = M8(V(0x206f9159));
    globals = G;
    vertex.x = sub_half(sar32(vertex.x, shift), M32(globals + 0xcdc));
    vertex.y = sub_half(sar32(vertex.y, shift), M32(globals + 0xce0));
    vertex.depth = sub_half(sar32(vertex.depth, shift), M32(globals + 0xce4));
    eax = ebp = vertex.x;
    esi = vertex.y;
    edx = vertex.depth;
    M32(V(0x206fd210)) = vertex.x;
    M32(V(0x206fd214)) = vertex.y;
    M32(V(0x206fd218)) = vertex.depth;
    esi = globals;
    row = rotate_row32(globals, 0);
    M32(destination) = row;
    row = rotate_row32(globals, 2);
    M32(destination + 4) = row;
    row = rotate_row32(globals, 4);
    SET_CX(M16(globals + 0xd42));
    eax = sar32(row, CL);
    M32(destination + 8) = eax;
    esi = keep_esi;
}

static flat_vertex transform_words(point_words words, uint32_t destination)
{
    transform_to(words, destination);
    return read_vertex(destination);
}

static void point_from_words(void)
{
    (void)transform_words((point_words){AX, BX, DX}, edi);
}

/* ---- imports -------------------------------------------------------------------- */

/* Calls to other modules and the host go through import_call(), which
 * pushes the arguments, calls with eax the import's table (retail's mov
 * eax,[import]; call [eax+n]) and ecx and edx as they are, and leaves in
 * ecx and edx what the callee left there: a callee that keeps them (HG2D's
 * vertex calls) hands retail's on, and 0x27 loops on the ecx a vertex
 * leaves, and a service whose last act is an import call hands them on to
 * its own caller.  Arguments retail pushes as words (push ax after sub
 * esp,2) are passed with their high halves zero; every callee reads only
 * the word. */
uint32_t import_call(uint32_t fn, const uint32_t *args, uint32_t n, uint32_t base);
__asm__(".text\n\t.p2align 4\n_import_call:\n\t"
        "pushl %ebp\n\tmovl %esp, %ebp\n\t"
        "pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\t"
        "movl 16(%ebp), %ecx\n\tmovl 12(%ebp), %esi\n"
        "1:\n\ttestl %ecx, %ecx\n\tjz 2f\n\t"
        "pushl -4(%esi,%ecx,4)\n\tdecl %ecx\n\tjmp 1b\n"
        "2:\n\tmovl 20(%ebp), %eax\n\t"
        "movl _g3d_ecx, %ecx\n\tmovl _g3d_edx, %edx\n\t"
        "call *8(%ebp)\n\t"
        "movl %ecx, _g3d_ecx\n\tmovl %edx, _g3d_edx\n\t"
        "leal -12(%ebp), %esp\n\t"
        "popl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret\n");

#if defined(FS98_RETAIL_ABI)
/* HG2D's device point can return a lookup index in EBX. Save that result
 * separately from the hardware EAX/ECX/EDX modeled by the import bridge. */
uint32_t import_depth_point(uint32_t base, uint32_t surface, uint32_t x,
                            uint32_t y, uint32_t depth);
__asm__(".text\n\t.p2align 4\n_import_depth_point:\n\t"
        "pushl %ebp\n\tmovl %esp,%ebp\n\t"
        "pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\t"
        "pushl 24(%ebp)\n\tpushl 20(%ebp)\n\tpushl 16(%ebp)\n\tpushl 12(%ebp)\n\t"
        "movl 8(%ebp),%eax\n\tmovl 16(%ebp),%ebx\n\t"
        "movl _g3d_ecx,%ecx\n\tmovl _g3d_edx,%edx\n\t"
        "call *0x24(%eax)\n\t"
        "movl %eax,_g3d_eax\n\tmovl %ecx,_g3d_ecx\n\tmovl %edx,_g3d_edx\n\t"
        "movl %ebx,%eax\n\t"
        "leal -12(%ebp),%esp\n\t"
        "popl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret\n");
#endif

#define IMP0(m, off)            import_call(M32((m) + (off)), 0, 0, (m))
#define IMP1(m, off, a)         import_call(M32((m) + (off)), (const uint32_t[]){ a }, 1, (m))
#define IMP2(m, off, a, b)      import_call(M32((m) + (off)), (const uint32_t[]){ a, b }, 2, (m))
#define IMP3(m, off, a, b, c)   import_call(M32((m) + (off)), (const uint32_t[]){ a, b, c }, 3, (m))
#define IMP4(m, off, a, b, c, d) import_call(M32((m) + (off)), (const uint32_t[]){ a, b, c, d }, 4, (m))
#define IMP5(m, off, a, b, c, d, e) \
    import_call(M32((m) + (off)), (const uint32_t[]){ a, b, c, d, e }, 5, (m))

/* The host's memory and list services (include/fs98/host.h). */
#define H_ALLOC(fl, size, out, zero) (eax = IMP4(HOST, 0x20c, fl, size, out, zero))
#define H_REALLOC(fl, size, pp)      (eax = IMP3(HOST, 0x210, fl, size, pp))
#define H_FREE(pp)                   (eax = IMP1(HOST, 0x214, pp))
#define H_LIST_ADD(list)             (eax = IMP1(HOST, 0x2f8, list))
#define H_LIST_FREE(list)            (eax = IMP1(HOST, 0x2fc, list))
#define H_LIST_REMOVE(list, elem)    (eax = IMP2(HOST, 0x300, list, elem))
#define H_LIST_CLEAR(list)           (eax = IMP1(HOST, 0x304, list))

#define CHAIN_ADD(list, cb)    (eax = IMP2(CHAIN, 0x18, list, (uint32_t)(uintptr_t)(cb)))
#define CHAIN_REMOVE(list, cb) (eax = IMP2(CHAIN, 0x1c, list, (uint32_t)(uintptr_t)(cb)))

#define HG2D_UNLOAD(tex)       (eax = IMP2(HG2D, 0xb0, tex, 0))

/* ---- the interpreter: .text+0x1550..+0x1844 ---------------------------------------- */

#define PROGRAM_PC V(0x206f9126)
#define PROGRAM_STOP V(0x206fd204)

enum program_exit {
    PROGRAM_INVALID_ENTRY,
    PROGRAM_INVALID_OPCODE,
    PROGRAM_STOPPED
};

struct program_result {
    uint32_t pc;
    enum program_exit reason;
    uint32_t value;
    uint32_t return_ecx;
};

/* 0x206e25c0. The word fetch and the handler's PC are separate image
 * accesses. Legacy handlers run with the retail register inputs and may
 * re-enter or change the published PC. */
static struct program_result interpret_program(uint32_t entry_pc, uint32_t destination)
{
    uint32_t fetch_pc = entry_pc;
    uint32_t fetch_ecx = ecx;
    enum program_exit invalid = PROGRAM_INVALID_ENTRY;

    M32(PROGRAM_STOP) = 0;
    for (;;) {
        uint16_t opcode = M16(fetch_pc);
        uint32_t a, d, b, p, s, i;
        uint32_t stop;

        if (opcode > 0x93)
            return (struct program_result){fetch_pc, invalid, opcode, fetch_ecx};

        a = M32(V(0x206fd220) + opcode * 8u);
        d = edx, b = ebx, p = ebp, s = esi, i = edi;
        eax = a;
        ecx = fetch_ecx;
        edi = destination;
        esi = M32(PROGRAM_PC);
        TRACE(0x206e25ee);
        routine(eax)();
        TRACE(0x206e25f0);
        eax = a, ecx = fetch_ecx, edx = d, ebx = b, ebp = p, esi = s, edi = i;
        TRACE(0x206e25f1);
        stop = M32(PROGRAM_STOP);
        if (stop != 0) {
            M32(PROGRAM_STOP) = 0;
            return (struct program_result){M32(PROGRAM_PC), PROGRAM_STOPPED, stop, fetch_ecx};
        }

        fetch_pc = M32(PROGRAM_PC);
        fetch_ecx = fetch_pc;
        invalid = PROGRAM_INVALID_OPCODE;
    }
}

static void dispatch_program(uint32_t program, uint32_t destination)
{
    struct program_result result = interpret_program(program, destination);

    eax = result.value;
    if (result.reason == PROGRAM_INVALID_ENTRY)
        eax |= result.pc & 0xffff0000u;
    ecx = result.return_ecx;
}

/* Legacy callers publish their PC and destination before entering. */
static void interpret(void)
{
    dispatch_program(M32(PROGRAM_PC), edi);
}

static void reset_program_drawing(void)
{
    M8(V(0x206f9125)) = 0;
    M16(ecx + 0xc90) = 0;
    M16(V(0x206fd6c8)) = 0;
}

/* 0x206e2550 -- +0x1c. Keep the installed scale and context. */
static void run_program(uint32_t program, uint32_t destination)
{
    ecx = G;
    edx = program;
    reset_program_drawing();
    M32(PROGRAM_PC) = program;
    dispatch_program(program, destination);
}

#if defined(FS98_RETAIL_ABI)
SERVICE(run, 4);
static void run_body(const uint32_t *arg)
{
    run_program(arg[0], edi);
}
#else
static uint32_t run_native(fs98_addr program, fs98_addr destination)
{
    run_program(program, destination);
    return eax;
}
#endif

/* 0x206e2580 -- +0x18. Install context after the drawing and scale reset. */
static void run_program_in_context(uint32_t program, uint32_t context, uint32_t destination)
{
    ecx = G;
    edx = context;
    reset_program_drawing();
    M16(V(0x206f9159)) = 0;
    M32(V(0x206f91b7)) = context;
    M32(PROGRAM_PC) = program;
    dispatch_program(program, destination);
}

#if defined(FS98_RETAIL_ABI)
SERVICE(run_in_context, 8);
static void run_in_context_body(const uint32_t *arg)
{
    run_program_in_context(arg[0], arg[1], edi);
}
#else
static uint32_t run_in_context_native(fs98_addr program, fs98_addr context, fs98_addr destination)
{
    run_program_in_context(program, context, destination);
    return eax;
}
#endif

/* 0x206e2620 -- opcodes 0x22 and 0x7c, return: stop this program. */
static void op_return(void)
{
    M32(V(0x206fd204)) = 1;
}

/* 0x206e2630 -- 0x02, 0x43, 0x64, 0x85: two bytes, nothing done. */
static void op_skip2(void)
{
    M32(V(0x206f9126)) += 2;
}

/* 0x206e2640 -- 0x00, end: past it, and stop. */
static void op_end(void)
{
    eax = M32(V(0x206f9126));
    M32(V(0x206fd204)) = 1;
    eax += 2;
    M32(V(0x206f9126)) = eax;
}

/* 0x206e2660 -- 0x8f: the dword operand to GLOBAL +0x1298. */
static void op_8f(void)
{
    uint32_t operand = M32(PROGRAM_PC) + 2;
    uint32_t globals = G;

    M32(PROGRAM_PC) = operand;
    M32(globals + 0x1298) = M32(operand);
    M32(PROGRAM_PC) += 4;
}

/* 0x206e27f0 / 0x206e2820 -- 0x92, 0x93: the word operand to GLOBAL +0x324
 * or +0x326. */
static void op_word_to_global(uint32_t field)
{
    uint32_t opcode_pc = M32(PROGRAM_PC);
    uint32_t globals = G;

    M16(globals + field) = M16(opcode_pc + 2);
    M32(PROGRAM_PC) += 4;
}

static void op_92(void) { op_word_to_global(0x324); }
static void op_93(void) { op_word_to_global(0x326); }

/* ---- models: .text+0x590..+0x689 ------------------------------------------------ */

/* 0x206e15ee -- +0x28's body: a model is 'v' (0x76) at its first byte,
 * then the program from the next even address.  The drawing state is reset
 * first and the eye's position kept in GLOBAL +0xe06..+0xe0a (latitude's
 * high bits, longitude's, the altitude's low word). */
static void draw_model(uint32_t model)
{
    M8(V(0x206f915f)) = 0;
    M8(V(0x206f9160)) = 0;
    M32(V(0x206f9161)) = V(0x206f9166);
    M32(V(0x206f91b7)) = 0;
    M16(V(0x206f9159)) = 0;
    edi = G;
    eax = M32(edi + 0x5b4);
    eax >>= 9;
    M16(edi + 0xe06) = AX;
    eax = M32(edi + 0x5bc);
    eax = sar32(eax, 16);
    M16(edi + 0xe08) = AX;
    eax = M32(edi + 0x5c4);
    M16(edi + 0xe0a) = AX;
    esi = model;
    if (M8(esi) != 0x76)
        return;
    model += 2;
    model &= 0xfffffffeu;
    edi = G;
    M16(edi + 0x3a8) = 0;
    run_program(model, edi);
}

SERVICE(draw, 4);
static void draw_body(const uint32_t *arg)
{
    draw_model(arg[0]);
}

/* 0x206e1590 -- +0x20: the same, with the model kept at 0x206fd1fa and the
 * countdown's reload and value (0x206f915c, 0x206f915b) at 0x206f915d and
 * 0x206f915e. */
SERVICE(draw_counted, 4);
static void draw_counted_body(const uint32_t *arg)
{
    eax = arg[0];
    M32(V(0x206fd1fa)) = eax;
    SET_AL(M8(V(0x206f915c)));
    M8(V(0x206f915d)) = AL;
    SET_AL(M8(V(0x206f915b)));
    M8(V(0x206f915e)) = AL;
    draw_model(arg[0]);
}

/* 0x206e15c3 -- +0x24: with those two cleared. */
SERVICE(draw_uncounted, 4);
static void draw_uncounted_body(const uint32_t *arg)
{
    eax = arg[0];
    M32(V(0x206fd1fa)) = eax;
    M8(V(0x206f915d)) = 0;
    M8(V(0x206f915e)) = 0;
    draw_model(arg[0]);
}

/* ---- init and deinit: .text+0x26c0..+0x26e6, +0x2df0..+0x2e4a ------------------ */

static void init_callbacks(void);
static void deinit_callbacks(void);
static void init_lighting(void);
static void init_textures(void);
static void deinit_textures(void);
static void init_8c80(void);
static void deinit_8c80(void);
static void init_libraries(void);
static void deinit_libraries(void);
static void init_library_ageing(void);
static void deinit_library_ageing(void);
static void init_variables(void);
static void queue_alloc(void);
static void queue_free(void);

/* 0x206e3df0 */
static void init_parts(void)
{
    M16(V(0x206f90f6)) = 1;
    init_variables();
    init_callbacks();
    init_lighting();
    init_textures();
    init_8c80();
    init_libraries();
    init_library_ageing();
    /* 0x206f4810: a bare ret */
    queue_alloc();
}

/* 0x206e3e27 */
static void deinit_parts(void)
{
    deinit_callbacks();
    /* 0x206e6c6a: a bare ret */
    deinit_textures();
    deinit_8c80();
    deinit_libraries();
    deinit_library_ageing();
    /* 0x206f4811: a bare ret */
}

/* 0x206e36c0 / 0x206e36d1 -- the Linkage's init and deinit.  The bare
 * rets at 0x206f431a/0x206f431b they call are left out. */
SERVICE(g3d_init, 0);
static void g3d_init_body(const uint32_t *arg)
{
    (void)arg;
    init_parts();
}

SERVICE(g3d_deinit, 0);
static void g3d_deinit_body(const uint32_t *arg)
{
    (void)arg;
    deinit_parts();
    queue_free();
}

/* ---- the simple opcodes: .text+0x2727..+0x27af ------------------------------------ */

/* 0x206e3727, 0x206f1b5f, 0x206f4813 -- 0x01, 0x59, 0x4b: a bare ret.  The
 * counter does not move, so the interpreter runs the same opcode again,
 * forever: retail hangs on any of the three.
 * RETAIL BUG (kept): G3D-1 -- a bare ret that does not advance the counter. */
static void bare_ret(void)
{
}

/* 0x206e3728 -- 0x76, the 'v' a model starts with, read as an opcode. */
static void op_76(void)
{
    M32(V(0x206f9126)) += 2;
}

/* 0x206e3730 -- 0x86: three bytes. */
static void op_86(void)
{
    M32(V(0x206f9126)) += 3;
}

/* 0x206e3738 -- 0x04: past it, and the counter at 0x206fd6d0 down,
 * reloaded with 100 at zero. */
static void op_04(void)
{
    M32(V(0x206f9126)) += 2;
    ebx = M32(V(0x206f9126));
    M32(V(0x206fd6d0)) -= 1;
    if (M32(V(0x206fd6d0)) == 0)
        M32(V(0x206fd6d0)) = 0x64;
}

/* 0x206e3758 -- 0x16, jump: by the signed word operand, from the opcode. */
static void op_jump(void)
{
    eax = (uint32_t)(int32_t)(int16_t)M16(esi + 2);
    esi += eax;
    M32(V(0x206f9126)) = esi;
}

/* 0x206e3765 -- 0x17: GLOBAL +0xc90 from +0xcb6 when the operand is set,
 * else 0; drawing off (0x206f9125). */
static void op_17(void)
{
    uint32_t globals = G;
    uint16_t drawing = 0;

    M8(V(0x206f9125)) = 0;
    if (M16(esi + 2) != 0)
        drawing = M16(globals + 0xcb6);
    M16(globals + 0xc90) = drawing;
    M32(PROGRAM_PC) += 4;
}

/* 0x206e378f -- 0x54: six bytes. */
static void op_54(void)
{
    M32(V(0x206f9126)) += 6;
}

/* 0x206e3797 -- 0x8c: call the code at the operand's absolute address,
 * the counter kept around it.  Retail's built-in programs carry its own
 * addresses here; routine() finds the one they name.
 * RETAIL BUG (kept): G3D-3 -- the program holds an absolute code address; ours maps it through routine()
 * and the external dispatch below. Other sites: g3d_image.inc's raw operands (cited, not marked: MAIN's in
 * main_image.inc, main_natives.inc). */
static void op_native(void)
{
    uint32_t continuation = M32(PROGRAM_PC);
    uint32_t target = M32(esi + 2);

    eax = target;
    routine(target)();
    M32(PROGRAM_PC) = continuation;
    M32(PROGRAM_PC) += 6;
}

/* 0x206e3a00 -- 0x0d, jump: as 0x16 but onto the counter. */
static void op_0d(void)
{
    eax = (uint32_t)(int32_t)(int16_t)M16(esi + 2);
    M32(V(0x206f9126)) += eax;
}

/* ---- opcodes: .text+0x3184..+0x3422 ------------------------------------------------ */

/* lods ax: the word at esi, which moves on */
static void lods16(void)
{
    SET_AX(M16(esi));
    esi += 2;
}

static void lods32(void)
{
    eax = M32(esi);
    esi += 4;
}

/* 0x206e4184 -- 0x1f: the word operand to GLOBAL +0x394. */
static void op_1f(void)
{
    uint32_t operand = esi + 2;
    uint16_t value = M16(operand);
    uint32_t globals = G;

    M32(globals + 0x394) = value;
    M32(PROGRAM_PC) = operand + 2;
}

/* 0x206e419f / 0x206e41c9 -- 0x23 and 0x8a. The target and saved
 * continuation each read the live PC, and resume advances it in memory. */
static void call_relative(uint32_t displacement, uint32_t length, uint32_t destination)
{
    uint32_t target = M32(PROGRAM_PC) + displacement;
    uint32_t continuation = M32(PROGRAM_PC);

    M32(PROGRAM_PC) = target;
    dispatch_program(target, destination);
    M32(PROGRAM_PC) = continuation;
    M32(PROGRAM_PC) += length;
}

static void op_call(void)
{
    uint32_t operand = esi + 2;
    uint32_t displacement = (uint32_t)(int32_t)(int16_t)M16(operand);

    esi = operand + 2;
    call_relative(displacement, 4, edi);
}

static void op_call32(void)
{
    uint32_t operand = esi + 2;
    uint32_t displacement = M32(operand);

    esi = operand + 4;
    call_relative(displacement, 6, edi);
}

/* 0x206e41f1 -- 0x5c: call the program at the absolute dword operand. */
static void op_call_absolute(void)
{
    uint32_t opcode_pc = esi;
    uint32_t target = M32(opcode_pc + 2);

    M32(PROGRAM_PC) = target;
    dispatch_program(target, edi);
    eax = opcode_pc + 6;
    M32(PROGRAM_PC) = eax;
}

/* ---- variables ---------------------------------------------------------------------- */

/* 0x206f1c5c -- a variable the table does not map: the scratch word at
 * 0x207087e0. */
static void variable_unmapped(void)
{
    ebx = V(0x207087e0);
    eax = 0;
}

/* The lookup every variable operand goes through (inline in retail): ebx
 * the signed variable number in, its address out.  With a context
 * (0x206f91b7) it is context + number; otherwise the table at 0x206ff950
 * gives the address, and the table's entries for unmapped variables, which
 * init left equal to GLOBAL, go to the scratch word.  eax is left as each
 * path leaves it. */
static void variable(void)
{
    eax = M32(V(0x206f91b7));
    if (eax != 0) {
        ebx += eax;
        return;
    }
    eax = ebx;
    ebx = M32(V(0x206ff950) + ebx * 4);
    if (ebx != G)
        return;
    variable_unmapped();
    ebx += eax;
}

/* The word operand at p as a variable's address in ebx. */
static void variable_at(uint32_t p)
{
    SET_AX(M16(p));
    ebx = (uint32_t)(int32_t)(int16_t)AX;
    variable();
}

/* Table indices are extended by each opcode before indexing. A table
 * entry equal to the current GLOBAL resolves to the shared scratch word. */
static uint32_t table_variable_address(uint32_t index)
{
    uint32_t address = M32(V(0x206ff950) + index * 4u);

    return address == G ? V(0x207087e0) : address;
}

static uint32_t contextual_address(uint32_t operand)
{
    uint32_t offset = (uint32_t)(int32_t)(int16_t)M16(operand);
    uint32_t context = M32(V(0x206f91b7));

    return context != 0 ? context + offset : table_variable_address(offset);
}

/* 0x206e43e5 -- 0x5b: call the program whose address is in the variable. */
static void op_5b(void)
{
    uint32_t operand = esi + 2;
    uint32_t address = contextual_address(operand);
    uint32_t target = M32(address);
    uint32_t continuation = operand + 2;

    ebx = address;
    esi = continuation;
    M32(PROGRAM_PC) = target;
    dispatch_program(target, edi);
    M32(PROGRAM_PC) = continuation;
}

/* 0x206e4422 -- 0x61: six bytes. */
static void op_61(void)
{
    esi += 6;
    M32(V(0x206f9126)) = esi;
}

/* 0x206e4470 -- 0x81: the operand under the mask GLOBAL +0xcd0 to +0xcce. */
static void op_81(void)
{
    uint16_t operand = M16(esi + 2);
    uint32_t globals;

    M32(PROGRAM_PC) = esi + 4;
    globals = G;
    M16(globals + 0xcce) = operand & M16(globals + 0xcd0);
}

/* 0x206e54cb -- 0x71: a level, the highest seen at or below GLOBAL +0x574
 * kept at 0x206fd720, with 0x206fd724 set when the level ties or rises. */
static void op_71(void)
{
    uint16_t level = M16(esi + 2);
    uint32_t globals;

    M32(PROGRAM_PC) = esi + 4;
    globals = G;
    if (level > M16(globals + 0x574))
        return;
    if (level < M16(V(0x206fd720)))
        return;
    M16(V(0x206fd720)) = level;
    M16(V(0x206fd724)) = 1;
}

/* 0x206e5cda -- 0x88: four bytes. */
static void op_88(void)
{
    M32(V(0x206f9126)) += 4;
}

/* 0x206e5ce2 -- 0x8d: the dword operand to 0x206f919c. */
static void op_8d(void)
{
    uint32_t operand = esi + 2;

    M32(V(0x206f919c)) = M32(operand);
    M32(PROGRAM_PC) = operand + 4;
}

/* 0x206e5cf2 -- 0x8e: the variable's dword to 0x206f919c. */
static void op_8e(void)
{
    uint32_t address = contextual_address(esi + 2);

    M32(V(0x206f919c)) = M32(address);
    M32(PROGRAM_PC) += 4;
}

/* 0x206e6796 -- 0x47: the eye's scale.  GLOBAL +0xd42 from +0xd44; the
 * operand's low byte to +0x31c and 1 << (32 - it) to +0x320 (the count
 * masked); the eye's position (+0x300, +0x30c, +0x318) into +0xcdc..+0xce4,
 * shifted up by 32 - the operand when the operand is below 32 (signed, as
 * a word), unshifted otherwise; the scale word 0x206f9159 cleared. */
static void op_47(void)
{
    uint32_t globals = G;
    uint32_t x, y, z;
    uint16_t operand;

    M16(globals + 0xd42) = M16(globals + 0xd44);
    operand = M16(esi + 2);
    M8(globals + 0x31c) = (uint8_t)operand;
    M32(globals + 0x320) = shl32(1, 0x20u - (uint8_t)operand);
    M32(PROGRAM_PC) += 4;

    x = M32(globals + 0x300);
    z = M32(globals + 0x318);
    y = M32(globals + 0x30c);
    /* RETAIL BUG (kept): G3D-5 -- negative operands take the shift branch. */
    if ((int16_t)operand < 0x20) {
        uint32_t shift = 0x20u - operand;

        x = shl32(x, shift);
        y = shl32(y, shift);
        z = shl32(z, shift);
    }
    globals = G;                                /* 0x206e67f3 */
    M32(globals + 0xcdc) = x;
    M32(globals + 0xce0) = y;
    M32(globals + 0xce4) = z;
    M16(V(0x206f9159)) = 0;
}

/* 0x206e8a2b -- 0x14: the word operand to GLOBAL +0x3c0 (the surface
 * colour). */
static void op_14(void)
{
    uint32_t globals = G;
    uint16_t colour = M16(esi + 2);

    M32(globals + 0x3c0) = colour;
    M32(PROGRAM_PC) += 4;
}

/* 0x206e8ab5 / 0x206e8ad6 -- 0x51, 0x52: the signed operand to GLOBAL
 * +0x2ec (the line colour) with +0xcc2 all ones, or to +0x3c0 with +0xcc8. */
static void op_51(void)
{
    uint32_t globals = G;
    int16_t colour = (int16_t)M16(esi + 2);

    M32(globals + 0x2ec) = (uint32_t)(int32_t)colour;
    M16(globals + 0xcc2) = 0xffff;
    M32(PROGRAM_PC) += 4;
}

static void op_52(void)
{
    uint32_t globals = G;
    int16_t colour = (int16_t)M16(esi + 2);

    M32(globals + 0x3c0) = (uint32_t)(int32_t)colour;
    M16(globals + 0xcc8) = 0xffff;
    M32(PROGRAM_PC) += 4;
}

/* 0x206e8b58 / 0x206e8b99 -- 0x65, 0x67: a variable's word to GLOBAL +0x3c0
 * or +0x2ec. */
static void op_65(void)
{
    uint32_t address = contextual_address(esi + 2);
    uint16_t colour = M16(address);
    uint32_t globals;

    M32(PROGRAM_PC) = esi + 4;
    globals = G;
    M32(globals + 0x3c0) = colour;
}

static void op_67(void)
{
    uint32_t address = contextual_address(esi + 2);
    uint16_t colour = M16(address);
    uint32_t globals;

    M32(PROGRAM_PC) = esi + 4;
    globals = G;
    M32(globals + 0x2ec) = colour;
}

/* 0x206e8c4b -- 0x87: the operand to GLOBAL +0xcbc, and +0xcbe from 1 to 2. */
static void op_87(void)
{
    uint16_t operand = M16(esi + 2);
    uint32_t globals;

    M32(PROGRAM_PC) = esi + 4;
    globals = G;
    M16(globals + 0xcbc) = operand;
    if (M16(globals + 0xcbe) == 1)
        M16(globals + 0xcbe) = M16(globals + 0xcbe) + 1;
}

/* 0x206f075e -- 0x58: four dwords to GLOBAL +0xca4..+0xcb0. */
static void op_58(void)
{
    uint32_t operand = esi + 2;
    uint32_t first = M32(operand);
    uint32_t globals = G;

    M32(globals + 0xca4) = first;
    M32(globals + 0xca8) = M32(operand + 4);
    M32(globals + 0xcac) = M32(operand + 8);
    M32(globals + 0xcb0) = M32(operand + 12);
    M32(PROGRAM_PC) = operand + 16;
}

/* 0x206f06b4 -- 0x5e: with the operand's low bits 2, the eye's x and z and
 * the cofactors' signs flipped (a mirror). */
static void op_5e(void)
{
    uint16_t mirror = M16(esi + 2) & 3;

    if (mirror == 2) {
        uint32_t globals = G;
        M32(globals + 0xcdc) = 0u - M32(globals + 0xcdc);
        M32(globals + 0xce4) = 0u - M32(globals + 0xce4);
        M16(globals + 0xcfa) = (uint16_t)-(int16_t)M16(globals + 0xcfa);
        M16(globals + 0xcfe) = (uint16_t)-(int16_t)M16(globals + 0xcfe);
        M16(globals + 0xd00) = (uint16_t)-(int16_t)M16(globals + 0xd00);
        M16(globals + 0xd04) = (uint16_t)-(int16_t)M16(globals + 0xd04);
        M16(globals + 0xd06) = (uint16_t)-(int16_t)M16(globals + 0xd06);
        M32(globals + 0xd0c) = 0u - M32(globals + 0xd0c);
        M16(globals + 0xd0a) = (uint16_t)-(int16_t)M16(globals + 0xd0a);
        M32(globals + 0xd14) = 0u - M32(globals + 0xd14);
    }
    M32(V(0x206f9126)) += 4;
}

/* ---- variables and branches: .text+0x10a70..+0x10e72 ----------------------------- */

/* 0x206f1a70 -- 0x7d: 0x206f90f4 set. */
static void op_7d(void)
{
    uint32_t successor = esi + 2;

    M16(V(0x206f90f4)) = 1;
    M32(PROGRAM_PC) = successor;
}

/* 0x206f1a90 -- the variable table: GLOBAL's address added to every entry,
 * so an entry that was an offset into GLOBAL is that field's address, and
 * one that was 0 is GLOBAL itself, which the lookup sends to the scratch
 * word.  Run again (a second init), it adds again. */
static void init_variables(void)
{
    uint32_t globals = G;
    uint32_t entry;

    /* RETAIL BUG (kept): G3D-17 -- rebase even on repeated init. */
    for (entry = V(0x206ff950); entry != V(0x207087e0); entry += 4)
        M32(entry) += globals;
    esi = entry;
    edi = globals;
}

/* 0x206f1aaa -- 0x26: a word to a variable. */
static void op_26(void)
{
    uint32_t operand = esi + 2;
    uint32_t destination = contextual_address(operand);
    uint16_t value = M16(operand + 2);

    M16(destination) = value;
    M32(PROGRAM_PC) = operand + 4;
}

/* 0x206f1adf -- 0x7e: the same, always through the table (no context). */
static void op_7e(void)
{
    uint32_t saved_context = M32(V(0x206f91b7));
    uint32_t destination;
    uint16_t value;

    M32(V(0x206f91b7)) = 0;
    destination = contextual_address(esi + 2);
    value = M16(esi + 4);
    M16(destination) = value;
    M32(V(0x206f91b7)) = saved_context;
    M32(PROGRAM_PC) += 6;
}

/* 0x206f1b2c -- 0x48: a zero operand ends the context. */
static void op_48(void)
{
    uint16_t operand = M16(esi + 2);

    M32(PROGRAM_PC) = esi + 4;
    if (operand == 0)
        M32(V(0x206f91b7)) = 0;
}

/* 0x206f1b60 -- 0x4d: variable to variable, the first operand the target
 * (through the table), the second the source. */
static void op_4d(void)
{
    uint32_t destination = table_variable_address((uint32_t)(int32_t)(int16_t)M16(esi + 2));
    uint32_t source = contextual_address(esi + 4);

    M16(destination) = M16(source);
    M32(PROGRAM_PC) += 6;
}

/* 0x206f1bb2 -- 0x4e: the other way round. */
static void op_4e(void)
{
    uint32_t source = table_variable_address((uint32_t)(int32_t)(int16_t)M16(esi + 4));
    uint32_t destination = contextual_address(esi + 2);

    M16(destination) = M16(source);
    M32(PROGRAM_PC) += 6;
}

/* 0x206f1c04 -- 0x4f: both through the table, the variable numbers
 * unsigned. */
static void op_4f(void)
{
    uint32_t source = table_variable_address(M16(esi + 4));
    uint16_t value = M16(source);
    uint32_t destination = table_variable_address(M16(esi + 2));

    M16(destination) = value;
    M32(PROGRAM_PC) += 6;
}

/* 0x206f1c4a -- 0x89: the dword operand as the variable context. */
static void op_89(void)
{
    uint32_t context = M32(esi + 2);

    M32(PROGRAM_PC) = esi + 6;
    M32(V(0x206f91b7)) = context;
}

/* 0x206f1c70 -- 0x24, if in range: on by the first operand unless the
 * variable lies within [lo, hi], else past the instruction (ten bytes). */
static int in_range(uint32_t at)
{
    uint32_t address = contextual_address(at);
    int16_t value = (int16_t)M16(address);

    return !(value < (int16_t)M16(at + 2) || value > (int16_t)M16(at + 4));
}

static void op_24(void)
{
    uint32_t opcode_pc = esi;
    uint32_t delta = (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);

    if (in_range(opcode_pc + 0x4))
        delta = 0xa;
    M32(PROGRAM_PC) += delta;
}

/* 0x206f1cb7 -- 0x1c: two variables in range (sixteen bytes). */
static void op_1c(void)
{
    uint32_t opcode_pc = esi;
    uint32_t delta = (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);

    if (in_range(opcode_pc + 0x4) && in_range(opcode_pc + 0xa))
        delta = 0x10;
    M32(PROGRAM_PC) += delta;
}

/* 0x206f1d35 -- 0x21: three (twenty-two bytes). */
static void op_21(void)
{
    uint32_t opcode_pc = esi;
    uint32_t delta = (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);

    if (in_range(opcode_pc + 0x4) && in_range(opcode_pc + 0xa) && in_range(opcode_pc + 0x10))
        delta = 0x16;
    M32(PROGRAM_PC) += delta;
}

/* 0x206f1dea -- 0x39, if masked: on by the first operand unless the
 * variable has a bit of the mask. */
static void op_39(void)
{
    uint32_t opcode_pc = esi;
    uint32_t delta = (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);
    uint32_t address = contextual_address(opcode_pc + 4);
    uint16_t mask = M16(opcode_pc + 6);

    if ((mask & M16(address)) != 0)
        delta = 8;
    M32(PROGRAM_PC) += delta;
}

/* 0x206f1e2b -- 0x03, case: the variable's value (unsigned) indexes the
 * table of signed offsets after the count.  A value at or past the count
 * was meant to take the default before the table (bx 0xffff, index -1 in
 * 16-bit code), but bx is doubled in ebx, zero-extended, so retail reads
 * its offset 0x20006 bytes on from the instruction instead.  Reproduced.
 * RETAIL BUG (kept): G3D-2 -- bx 0xffff doubled in a zero-extended ebx, the default read 128 KB on. */
static void op_03(void)
{
    uint32_t opcode_pc = esi;
    uint16_t count = M16(opcode_pc + 2);
    uint32_t address = contextual_address(opcode_pc + 4);
    uint16_t index = M16(address);
    uint32_t offset_cell;

    if (index >= count)
        index = 0xffff;
    offset_cell = opcode_pc + 8 + 2u * index;
    M32(PROGRAM_PC) += (uint32_t)(int32_t)(int16_t)M16(offset_cell);
}

/* ---- drawing: .text+0x68a..+0x1545 -------------------------------------------------- */

/* The drawing calls into HG2D, on the current window (GLOBAL +0x1194):
 * the record itself for +0x44, its surface at +0x80 for the rest. */
#define HG2D_POLYGON(s)               (eax = IMP1(HG2D, 0x40, s))
#define HG2D_VERTEX(rec, x, y, w)     (eax = IMP4(HG2D, 0x44, rec, x, y, w))
#define HG2D_COLOUR(colour, out)      (eax = IMP2(HG2D, 0x88, colour, out))

/* div r/m32 of edx:eax, with the host's repair: all ones on a fault. */
static void div32(uint32_t d)
{
    uint64_t n = ((uint64_t)edx << 32) | eax;

    if (d != 0 && n / d <= 0xffffffffu) {
        eax = (uint32_t)(n / d);
        edx = (uint32_t)(n % d);
        return;
    }
    eax = 0xffffffffu;
    edx = 0xffffffffu;
}

/* 0x206e1742..0x206e1773: call/ret wrappers nothing reaches, left out. */

static flat_vertex load_flat(uint32_t slot)
{
    return read_vertex(V(slot));
}

static void store_flat(uint32_t slot, flat_vertex vertex)
{
    M32(V(slot)) = vertex.x;
    M32(V(slot + 4)) = vertex.y;
    M32(V(slot + 8)) = vertex.depth;
}

static flat_stream_point decode_stream(uint32_t operand, uint32_t slot)
{
    return point_from_stream(operand, V(slot));
}

static flat_stream_point decode_flat_stream(uint32_t operand)
{
    return decode_stream(operand, 0x206f90c0);
}

typedef struct {
    flat_vertex vertex;
    uint32_t successor;
    uint8_t code;
} line_stream_point;

/* 0x206e1020: the first line endpoint and its outcode. */
static line_stream_point vertex_a(uint32_t operand)
{
    flat_stream_point point = decode_flat_stream(operand);

    uint8_t code = outcode_a(point.vertex);

    return (line_stream_point){point.vertex, point.successor, code};
}

/* 0x206e1030: save uncut B before computing its outcode. */
static line_stream_point vertex_b(uint32_t operand)
{
    flat_stream_point point = decode_stream(operand, 0x206f90cc);

    store_flat(0x206f90d8, point.vertex);
    eax = point.vertex.depth;
    uint8_t code = outcode_b(point.vertex);

    return (line_stream_point){point.vertex, point.successor, code};
}

/* The original word decoder also has callers that use its registers. */
static flat_stream_point decode_word_point(uint32_t operand, uint32_t destination)
{
    uint32_t successor = operand + 6;

    esi = operand;
    flat_vertex vertex = transform_words(read_point_words(operand), destination);

    esi = successor;
    return (flat_stream_point){vertex, successor};
}

static void mirror_flat(flat_vertex vertex)
{
    edx = vertex.x;
    ecx = vertex.y;
    eax = vertex.depth;
    esi = 0u - vertex.depth;
}

typedef struct {
    uint32_t axis, depth;
} flat_crossing;

/* 0x206e18c0: the signed dividend is numerator * 2^31. The host's
 * divide repair saturates the quotient on overflow or a zero divisor. */
static flat_crossing crossing(uint32_t numerator, uint32_t divisor,
                              flat_crossing current, flat_crossing previous)
{
#ifdef G3D_TRACE
    const uint32_t entry[8] = {0x206e18c0, eax, divisor, previous.axis,
                                numerator, current.axis, edi, ebp};
    trace(entry);
#endif
    uint32_t quotient = fs98_idiv32(sar32(numerator, 1), numerator << 31, divisor, NULL);
    ebp = quotient;
    uint64_t axis_product = (uint64_t)((int64_t)(int32_t)quotient *
                                      (int32_t)(previous.axis - current.axis)) << 1;
    uint64_t depth_product = (uint64_t)((int64_t)(int32_t)quotient *
                                       (int32_t)(previous.depth - current.depth)) << 1;
    flat_crossing intersection = {
        current.axis + (uint32_t)(axis_product >> 32),
        current.depth + (uint32_t)(depth_product >> 32),
    };

    ebx = divisor;
    ecx = (uint32_t)axis_product;
    eax = (uint32_t)depth_product;
    esi = intersection.axis;
    return intersection;
}

/* 0x206e18ee, 0x206e1934, 0x206e1978, 0x206e19be. Direct line calls
 * retain the interpolation registers. Polygon wrappers restore the inputs. */
#define ONTO_FLAT(name, constrained, free_axis, free_slot, axis_slot, low, numerator_op, sign) \
static flat_vertex name(flat_vertex current, flat_vertex previous) \
{ \
    uint32_t first = low ? current.constrained : previous.constrained; \
    uint32_t second = low ? previous.constrained : current.constrained; \
    uint32_t numerator = current.depth numerator_op current.constrained; \
    uint32_t divisor = first + current.depth - second - previous.depth; \
    flat_crossing result = crossing(numerator, divisor, \
        (flat_crossing){current.free_axis, current.depth}, \
        (flat_crossing){previous.free_axis, previous.depth}); \
    current.depth = result.depth; \
    M32(V(0x206f90c8)) = current.depth; \
    current.free_axis = result.axis; \
    M32(V(free_slot)) = current.free_axis; \
    current.constrained = sign result.depth; \
    edx = current.constrained; \
    M32(V(axis_slot)) = current.constrained; \
    return current; \
}

ONTO_FLAT(onto_y_low, y, x, 0x206f90c0, 0x206f90c4, 1, +, -)
ONTO_FLAT(onto_y_high, y, x, 0x206f90c0, 0x206f90c4, 0, -, +)
ONTO_FLAT(onto_x_low, x, y, 0x206f90c4, 0x206f90c0, 1, +, -)
ONTO_FLAT(onto_x_high, x, y, 0x206f90c4, 0x206f90c0, 0, -, +)
#undef ONTO_FLAT

/* The polygon clipper, 0x206e1a1f..0x206e1ed2: four stages, one per plane
 * (x <= z, x >= -z, y <= z, y >= -z, in that order), each keeping its
 * first vertex, its previous one and whether that was outside, and passing
 * what survives to the next; the last emits to HG2D +0x44.  A vertex comes
 * in as (edx, ecx, eax) = (x, y, z), esi = -z.  The stages jump and call
 * into each other's middles; each entry point is a routine here, a jump a
 * tail call.  The bytes at 0x206f9237..0x206f9239 say a stage has not had
 * its first vertex yet (sar shifts the bit into the carry, and clears it). */

static uint32_t stage1(flat_vertex vertex);
static uint32_t stage2(flat_vertex vertex);
static uint32_t stage3(flat_vertex vertex);
static uint32_t emit(flat_vertex vertex);
static uint32_t emit_raw(flat_vertex vertex);

/* sar byte [m],1: the bit out in the carry */
static uint32_t first_bit(uint32_t m)
{
    uint32_t c = M8(m) & 1;

    M8(m) = (uint8_t)((int8_t)M8(m) >> 1);
    return c;
}

/* 0x206e1a77 / 0x206e1ab3 / 0x206e1aef -- a stage's first vertex: kept as
 * the stage's first and the next stage's previous, the next stage's
 * outside flag set by the next plane's test.  Entered at +7 (0x206e1a7e,
 * ...) from a stage whose bit was set, with the clear already done. */
static uint32_t first2(flat_vertex vertex)                /* 0x206e1af6 */
{
    store_flat(0x206f923a, vertex);
    store_flat(0x206f9252, vertex);
    M8(V(0x206f92e2)) = 0;
    if ((int32_t)vertex.y < (int32_t)(0u - vertex.depth)) {
        M8(V(0x206f92e2)) = 1;
        return vertex.y;
    }
    return emit(vertex);
}

static uint32_t first1(flat_vertex vertex)                /* 0x206e1aba */
{
    store_flat(0x206f92b2, vertex);
    store_flat(0x206f92ca, vertex);
    M8(V(0x206f92e5)) = 0;
    if ((int32_t)vertex.y > (int32_t)vertex.depth) {
        M8(V(0x206f92e5)) = 1;
        return vertex.y;
    }
    M8(V(0x206f9239)) = 0;
    return first2(vertex);
}

static uint32_t first0(flat_vertex vertex)                /* 0x206e1a7e */
{
    store_flat(0x206f926a, vertex);
    store_flat(0x206f9282, vertex);
    M8(V(0x206f92e3)) = 0;
    if ((int32_t)vertex.x < (int32_t)(0u - vertex.depth)) {
        M8(V(0x206f92e3)) = 1;
        return vertex.y;
    }
    M8(V(0x206f9238)) = 0;
    return first1(vertex);
}

/* 0x206e1a1f -- the polygon's first vertex. */
static void polygon_first_vertex(flat_vertex vertex)
{
    SET_AL(1);
    M8(V(0x206f9237)) = AL;
    M8(V(0x206f9238)) = AL;
    M8(V(0x206f9239)) = AL;
    mirror_flat(vertex);
    /* RETAIL BUG (kept): G3D-9 -- the unclipped path, taken only with 0x206f90f6 at 2, which G3D never writes. */
    if (M16(V(0x206f90f6)) == 2) {
        (void)emit_raw(vertex);
        return;
    }
    store_flat(0x206f929a, vertex);
    M8(V(0x206f92e4)) = 0;
    if ((int32_t)vertex.x > (int32_t)vertex.depth) {
        M8(V(0x206f92e4)) = 1;
        return;
    }
    M8(V(0x206f9237)) = 0;
    (void)first0(vertex);
}

/* 0x206e1ed4, 0x206e1f13, 0x206e1f52, 0x206e1f91. Keep both
 * endpoints in scratch and restore the input mirrors except for EBP. */
static flat_vertex cross_with(flat_vertex vertex, uint32_t previous_slot,
                              flat_vertex (*onto)(flat_vertex, flat_vertex))
{
    uint32_t d = edx, c = ecx, a = eax, s = esi, b = ebx;
    flat_vertex previous, intersection;

    store_flat(0x206f90c0, vertex);
    previous = load_flat(previous_slot);
    store_flat(0x206f90cc, previous);
#ifdef G3D_TRACE
    /* The CD wrapper loads the previous depth into EAX as it fills scratch. */
    eax = previous.depth;
#endif
    intersection = onto(vertex, previous);
    ebx = b, esi = s, eax = a, ecx = c, edx = d;
    return intersection;
}

/* A crossing leaves its intersection in scratch. On re-entry send the
 * intersection first and reload the saved vertex after that call returns. */
#define STAGE(name, flag_first, first, flag_out, prev, out_test, onto, next) \
static uint32_t name(flat_vertex vertex) \
{ \
    TRACE(name##_at); \
    if (first_bit(V(flag_first))) \
        return first(vertex); \
    if (M8(V(flag_out)) == 1) { \
        if (out_test) { \
            store_flat(prev, vertex); \
            return vertex.y; \
        } \
        M8(V(flag_out)) = 0; \
        flat_vertex intersection = cross_with(vertex, prev, onto); \
        store_flat(prev, vertex); \
        mirror_flat(intersection); \
        (void)next(intersection); \
        vertex = load_flat(prev); \
        mirror_flat(vertex); \
        return next(vertex); \
    } \
    if (out_test) { \
        M8(V(flag_out)) = 1; \
        flat_vertex intersection = cross_with(vertex, prev, onto); \
        store_flat(prev, vertex); \
        mirror_flat(intersection); \
        return next(intersection); \
    } \
    store_flat(prev, vertex); \
    return next(vertex); \
}

#define stage1_at 0x206e1c0c
#define stage2_at 0x206e1cd2
#define stage3_at 0x206e1d98
STAGE(stage1, 0x206f9237, first0, 0x206f92e3, 0x206f9282,
      (int32_t)vertex.x < (int32_t)(0u - vertex.depth), onto_x_low, stage2)
STAGE(stage2, 0x206f9238, first1, 0x206f92e5, 0x206f92ca,
      (int32_t)vertex.y > (int32_t)vertex.depth, onto_y_high, stage3)
STAGE(stage3, 0x206f9239, first2, 0x206f92e2, 0x206f9252,
      (int32_t)vertex.y < (int32_t)(0u - vertex.depth), onto_y_low, emit)
#undef STAGE

/* 0x206e1b30 -- the polygon's next vertex, into stage 0 (x <= z),
 * whose previous vertex is at 0x206f929a. */
static uint32_t polygon_next_vertex(flat_vertex vertex)
{
    TRACE(0x206e1b30);
    mirror_flat(vertex);
    /* RETAIL BUG (kept): G3D-9 -- the unclipped path, taken only with 0x206f90f6 at 2, which G3D never writes. */
    if (M16(V(0x206f90f6)) == 2)
        return emit_raw(vertex);

    if (M8(V(0x206f92e4)) == 1) {
        if ((int32_t)vertex.x > (int32_t)vertex.depth) {
            store_flat(0x206f929a, vertex);
            return vertex.y;
        }
        M8(V(0x206f92e4)) = 0;
        flat_vertex intersection = cross_with(vertex, 0x206f929a, onto_x_high);

        store_flat(0x206f929a, vertex);
        mirror_flat(intersection);
        (void)stage1(intersection);
        vertex = load_flat(0x206f929a);
        mirror_flat(vertex);
        return stage1(vertex);
    }
    if ((int32_t)vertex.x > (int32_t)vertex.depth) {
        M8(V(0x206f92e4)) = 1;
        flat_vertex intersection = cross_with(vertex, 0x206f929a, onto_x_high);

        store_flat(0x206f929a, vertex);
        mirror_flat(intersection);
        return stage1(intersection);
    }
    store_flat(0x206f929a, vertex);
    return stage1(vertex);
}

/* Map fallbacks publish their vertex in the image before entering the clipper. */
static void polygon_first(void)
{
    polygon_first_vertex(load_flat(0x206f90c0));
}

static uint32_t polygon_next(void)
{
    return polygon_next_vertex(load_flat(0x206f90c0));
}

/* 0x206e1e60 -- a surviving vertex to HG2D +0x44 (x, y, w), x and y
 * clamped to the w they must lie within (a w of 0 is 0x10000 at 0, 0). */
static uint32_t emit(flat_vertex vertex)
{
    TRACE(0x206e1e60);
    if (vertex.depth == 0)
        return emit_raw((flat_vertex){0, 0, 0x10000});

    uint32_t abs_x = (int32_t)vertex.x < 0 ? 0u - vertex.x : vertex.x;
    uint32_t abs_y = (int32_t)vertex.y < 0 ? 0u - vertex.y : vertex.y;

    if ((int32_t)abs_x > (int32_t)vertex.depth)
        vertex.x = (int32_t)vertex.x < 0 ? 0u - vertex.depth : vertex.depth;
    if ((int32_t)abs_y > (int32_t)vertex.depth)
        vertex.y = (int32_t)vertex.y < 0 ? 0u - vertex.depth : vertex.depth;
    return emit_raw(vertex);
}

static uint32_t emit_raw(flat_vertex vertex)               /* 0x206e1e7c */
{
    eax = vertex.depth;
    edx = vertex.x;
    ecx = vertex.y;
    ebx = vertex.depth;
    edi = M32(G + 0x1194);
#if defined(FS98_RETAIL_ABI)
    HG2D_VERTEX(edi, vertex.x, vertex.y, vertex.depth);
#else
    fs98_hg2d_flat_vertex submit = (fs98_hg2d_flat_vertex)(uintptr_t)M32(HG2D + 0x44);

    ecx = submit(edi, vertex.x, vertex.y, vertex.depth);
#endif
    return ecx;
}

/* 0x206e20ff, 0x206e2131, 0x206e2163, 0x206e2195: send the closing
 * intersection downstream when the last-to-first edge crosses the plane. */
#define CLOSE(name, flag_out, prev, out_test, onto, next) \
static void name(flat_vertex vertex) \
{ \
    if ((M8(V(flag_out)) == 1) == (out_test)) \
        return; \
    flat_vertex intersection = cross_with(vertex, prev, onto); \
    mirror_flat(intersection); \
    (void)next(intersection); \
}

CLOSE(close0, 0x206f92e4, 0x206f929a, (int32_t)vertex.x > (int32_t)vertex.depth, onto_x_high, stage1)
CLOSE(close1, 0x206f92e3, 0x206f9282, (int32_t)vertex.x < (int32_t)(0u - vertex.depth), onto_x_low, stage2)
CLOSE(close2, 0x206f92e5, 0x206f92ca, (int32_t)vertex.y > (int32_t)vertex.depth, onto_y_high, stage3)
CLOSE(close3, 0x206f92e2, 0x206f9252, (int32_t)vertex.y < (int32_t)(0u - vertex.depth), onto_y_low, emit)
#undef CLOSE

/* 0x206e1fd0 -- close the polygon: each stage that had a vertex closes
 * back to its first; then, unless GLOBAL +0x2f0 counts down past zero,
 * HG2D +0x40 draws it.  The clamp of GLOBAL +0xd4c >> 16 to 0x13 under
 * the test is computed into eax and lost to the import's own eax. */
static void polygon_close(void)
{
    /* RETAIL BUG (kept): G3D-9 -- the unclipped path, taken only with 0x206f90f6 at 2, which G3D never writes. */
    if (M16(V(0x206f90f6)) != 2) {
        flat_vertex vertex = load_flat(0x206f90e4);
        mirror_flat(vertex);
        M8(V(0x206f9125)) = 0;
        close0(vertex);
        if (first_bit(V(0x206f9237)))
            goto skip;
        vertex = load_flat(0x206f926a);
        mirror_flat(vertex);
        close1(vertex);
        if (first_bit(V(0x206f9238)))
            goto skip;
        vertex = load_flat(0x206f92b2);
        mirror_flat(vertex);
        close2(vertex);
        if (first_bit(V(0x206f9239)))
            goto skip;
        vertex = load_flat(0x206f923a);
        mirror_flat(vertex);
        close3(vertex);
    }
    edi = G;                                    /* 0x206e2071 */
    M32(edi + 0x2f0) -= 1;
    if ((int32_t)M32(edi + 0x2f0) < 0)
        goto skip;
    ebx = M32(V(0x206f9161));
    M8(ebx) = M8(ebx) & 0x7f;
    edi = G;
    if (M16(edi + 0x11bc) == 0 && M32(edi + 0x3c0) == 0xf00e && M16(edi + 0xc90) == 0) {
        eax = M32(edi + 0xd4c);
        eax >>= 16;
        if (eax >= 0x13)
            eax = 0x13;
    }
    edi = M32(edi + 0x1194);
    edi += 0x80;
#if defined(FS98_RETAIL_ABI)
    HG2D_POLYGON(edi);
#else
    fs98_hg2d_flat_close close = (fs98_hg2d_flat_close)(uintptr_t)M32(HG2D + 0x40);

    close(edi);
#endif
skip:                                           /* 0x206e20f0 */
    eax = G;
    M16(eax + 0x2f4) = 0;
}

/* 0x206e21c7: intersect the first slot with the selected cone plane. */
static flat_vertex clip_line_plane(flat_vertex current, flat_vertex previous, uint8_t code)
{
    SET_AL(code);
    if ((int8_t)code <= 3)
        return code & 1 ? onto_y_high(current, previous) : onto_y_low(current, previous);
    return code & 4 ? onto_x_high(current, previous) : onto_x_low(current, previous);
}

typedef struct {
    flat_vertex vertex;
    uint8_t code;
} line_end;

static line_end clip_line_a(line_end a, flat_vertex b)
{
    a.vertex = clip_line_plane(a.vertex, b, a.code);
    a.code = outcode_a(a.vertex);
    return a;
}

/* The crossing helpers write through the first slot. Exchange each axis
 * in image order, including the temporary writes of the B clip. */
static void swap_ends(flat_vertex a, flat_vertex b)
{
    M32(V(0x206f90c0)) = b.x;
    M32(V(0x206f90cc)) = a.x;
    M32(V(0x206f90c4)) = b.y;
    M32(V(0x206f90d0)) = a.y;
    M32(V(0x206f90c8)) = b.depth;
    M32(V(0x206f90d4)) = a.depth;
    eax = a.depth;
}

/* 0x206e2206: B uses the same arithmetic and recomputes its own code. */
static line_end clip_line_b(flat_vertex a, line_end b)
{
    swap_ends(a, b.vertex);
    b.vertex = clip_line_plane(b.vertex, a, b.code);
    swap_ends(b.vertex, a);
    b.code = outcode_b(b.vertex);
    return b;
}

typedef struct {
    uint32_t x, y;
} line_pair;

static uint32_t project(uint32_t coord, uint32_t depth, uint32_t scale, uint32_t centre)
{
    uint32_t divisor = depth + 1u;
    uint64_t product = (uint64_t)((int64_t)(int32_t)coord * (int32_t)scale);
    uint32_t remainder;
    uint32_t quotient = fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product,
                                    divisor, &remainder);

    ebx = scale;
    ecx = divisor;
    edx = remainder;
    ebp = centre;
    eax = quotient + centre;
    return eax;
}

/* Load the view parameters before the endpoint on each axis. */
static uint32_t project_line_axis(uint32_t slot, uint32_t axis)
{
    uint32_t view = M32(G + 0x1198);
    uint32_t scale = M32(view + 2 * axis) << 16;
    uint32_t centre = M32(view + 2 * axis + 4) << 16;
    uint32_t coord = M32(V(slot + axis));
    uint32_t depth = M32(V(slot + 8));

    return project(coord, depth, scale, centre);
}

static line_pair line_project(void)              /* 0x206e2347 */
{
    line_pair a;

    edi = G;
    a.x = project_line_axis(0x206f90c0, 0);
    esi = a.x;
    a.y = project_line_axis(0x206f90c0, 4);
    edi = a.y;
    return a;
}

static line_pair line_cached(void)               /* 0x206e2335 */
{
    esi = M32(V(0x206f92e6));
    edi = M32(V(0x206f92ea));
    return (line_pair){esi, edi};
}

static void line_second(line_pair a)             /* 0x206e2398 */
{
    line_pair b;
    fs98_addr surface;

    M8(V(0x206f9120)) = 0;
    b.x = project_line_axis(0x206f90cc, 0);
    b.y = project_line_axis(0x206f90cc, 4);
    ecx = b.x;
    edx = b.y;
    M32(V(0x206f92e6)) = b.x;
    M32(V(0x206f92ea)) = b.y;
    eax = G;
    surface = M32(eax + 0x1194) + 0x80;
    ebx = surface;
#if defined(FS98_RETAIL_ABI)
    const uint32_t args[] = {surface, b.x, b.y, a.x, a.y};

    eax = import_call(M32(HG2D + 0x38), args, 5, HG2D);
#else
    fs98_hg2d_fixed_line draw = (fs98_hg2d_fixed_line)(uintptr_t)M32(HG2D + 0x38);

    draw(surface, b.x, b.y, a.x, a.y);
#endif
}

/* 0x206e168a: A retests before spending an attempt, while B spends
 * the attempt before retesting. A and B share the original byte budget. */
static void line(line_end a, line_end b)
{
    int clipped_a = 0;
    uint8_t budget;

    /* RETAIL BUG (kept): G3D-9 -- G3D never enables the raw line path. */
    if (M16(V(0x206f90f6)) == 2)
        goto draw;

    SET_CL(a.code);
    SET_CH(a.code & b.code);
    if ((a.code & b.code) != 0)
        goto reject;

    clipped_a = a.code != 0;
    budget = clipped_a ? 10 : 5;

    M8(V(0x206f9167)) = budget;
    while (a.code != 0) {
        a = clip_line_a(a, b.vertex);
        SET_CL(a.code);
        SET_CH(b.code);
        if (a.code == 0)
            break;
        SET_CH(a.code & b.code);
        if ((a.code & b.code) != 0)
            goto reject;
        M8(V(0x206f9167)) = --budget;
        if (budget == 0)
            goto reject;
    }
    for (;;) {
        SET_CH(b.code);
        if (b.code == 0)
            break;
        b = clip_line_b(a.vertex, b);
        M8(V(0x206f9167)) = --budget;
        if (budget == 0)
            goto reject;
    }
    ebx = M32(V(0x206f9161));
    M8(ebx) = M8(ebx) & 0x7f;
draw:                                           /* 0x206e16c6 */
    line_second(clipped_a || (M8(V(0x206f9120)) & 1) ? line_project() : line_cached());
    return;

reject:                                         /* 0x206e173a */
    M8(V(0x206f9120)) = 0;
}

/* 0x206f4359: compare the entire index word. */
static void highlight_colour(uint32_t globals, uint16_t index)
{
    uint32_t colour = index == M16(V(0x206fd1fe)) ? 0xf015 : 0xf000;

    SET_SI(index);
    eax = colour;
    M32(globals + 0x2ec) = colour;
    M16(globals + 0x1206) = 0xff;
}

static int point_in_cone(flat_vertex vertex)
{
    uint32_t x_sign = 0u - (vertex.x >> 31);
    uint32_t x_bound = vertex.x ^ x_sign;

    ebx = vertex.x;
    ecx = vertex.y;
    ebp = vertex.depth;
    eax = x_bound;
    edx = x_sign;
    if ((int32_t)x_bound >= (int32_t)vertex.depth)
        return 0;
    uint32_t y_sign = 0u - (vertex.y >> 31);
    uint32_t y_bound = vertex.y ^ y_sign;

    eax = y_bound;
    edx = y_sign;
    return (int32_t)y_bound < (int32_t)vertex.depth;
}

static uint32_t project_point_axis(uint32_t globals, uint32_t offset, uint32_t coordinate,
                                   uint32_t depth)
{
    uint32_t view = M32(globals + 0x1198);
    M32(V(0x206f92f6)) = M32(view + offset);
    M32(V(0x206f92f2)) = M32(view + offset + 4);
    uint32_t scale = M32(V(0x206f92f6)) << 16;
    uint64_t product = (uint64_t)((int64_t)(int32_t)scale * (int32_t)coordinate);
    uint32_t remainder;
    uint32_t quotient = fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product,
                                    depth, &remainder);
    uint32_t centre = M32(V(0x206f92f2)) << 16;
    uint32_t screen = quotient + centre;

    esi = centre;
    edx = remainder;
    eax = screen;
    return screen;
}

static line_pair project_point(flat_vertex vertex, uint32_t globals)
{
    line_pair screen;

    ebp = vertex.x;
    ebx = vertex.depth;
    edi = globals;
    screen.y = project_point_axis(globals, 8, vertex.y, vertex.depth);
    ecx = screen.y;
    screen.x = project_point_axis(globals, 0, vertex.x, vertex.depth);
    ebx = screen.x;
    return screen;
}

typedef struct {
    uint32_t quotient, remainder;
} point_depth;

static point_depth scale_point_depth(uint32_t depth, uint16_t shift, uint32_t divisor)
{
    point_depth result;

    result.quotient = fs98_div32(0, shl32(depth, shift), divisor, &result.remainder);
    eax = result.quotient;
    edx = result.remainder;
    return result;
}

static void clear_point_scene_bit(void)
{
    esi = M32(V(0x206f9161));
    M8(esi) &= 0x7f;
}

static void highlight_point(uint32_t globals, line_pair screen)
{
    if (M16(globals + 0x1286) & 0xff) {
        ebx = screen.x >> 16;
        ecx = screen.y >> 16;
        highlight_colour(globals, M16(V(0x206fd200)));
        ecx = screen.y;
        ebx = screen.x;
    }
}

/* 0x206e2439: project the captured XYZ, then reload depth for the
 * unsigned divide. The scene bit may have changed the stored Z. */
static uint32_t point(flat_vertex vertex)
{
    if (!point_in_cone(vertex))
        return vertex.x;
    clear_point_scene_bit();
    uint32_t globals = G;
    line_pair screen = project_point(vertex, globals);

    highlight_point(globals, screen);
    uint32_t depth = M32(V(0x206f90c8));
    uint16_t shift = M16(globals + 0xd42);
    point_depth scaled = scale_point_depth(depth, shift, M32(globals + 0x320));
    fs98_addr surface = M32(globals + 0x1194) + 0x80;
    uint32_t x = screen.x >> 16, y = screen.y >> 16;

    edi = surface;
    ebx = x;
    ecx = y;
    esi = scaled.quotient;
#if defined(FS98_RETAIL_ABI)
    return import_depth_point(HG2D, surface, x, y, scaled.quotient);
#else
    fs98_hg2d_depth_point submit = (fs98_hg2d_depth_point)(uintptr_t)M32(HG2D + 0x24);

    return submit(surface, x, y, scaled.quotient);
#endif
}

/* ---- the drawing opcodes: .text+0x27b0..+0x2db4 ------------------------------------- */

/* 0x206e37b0 -- 0x05, surface: drawing on (0x206f9125 up), the polygon's
 * flag (0x206fd6c8, taken and cleared) plus one to GLOBAL +0x2f4, its
 * colour count reset. */
static void op_surface(void)
{
    uint16_t modifier;

    edi = G;
    M8(V(0x206f9125)) = (uint8_t)(M8(V(0x206f9125)) + 1);
    modifier = M16(V(0x206fd6c8));
    M16(V(0x206fd6c8)) = 0;
    M16(edi + 0x2f4) = (uint16_t)(modifier + 1u);
    eax = M32(edi + 0xc10);
    M32(edi + 0xc14) = eax;
    M32(edi + 0x2f0) = 0xffffffffu;
    M32(V(0x206f9126)) += 2;
}

/* 0x206e37ed -- 0x06, start point: in a surface, the polygon's first
 * vertex (kept at 0x206f90e4 for the close); otherwise a line's first end,
 * kept as point 0x3e7 of the table. */
static void op_start(void)
{
    uint32_t operand = esi + 1;

    ebx = operand;
    M32(V(0x206f9126)) = operand;
    if (M8(V(0x206f9125)) != 0) {
        flat_stream_point point = decode_flat_stream(operand);

        outcode_a(point.vertex);
        store_flat(0x206f90e4, point.vertex);
        eax = point.vertex.depth;
        polygon_first_vertex(point.vertex);
        return;
    }
    line_stream_point point = vertex_a(operand); /* 0x206e3828 */

    M8(V(0x206f911f)) = point.code;
    store_flat(0x206f90e4, point.vertex);
    M8(V(0x206f9120)) = 1;
    M16(V(0x206fd6ca)) = 0x3e7;
    uint32_t slot = M32(V(0x206f912a)) + 0x3e70;

    esi = slot;
    /* The table can overlap the source slot. Keep each load by its store. */
    eax = M32(V(0x206f90c0));
    M32(slot) = eax;
    eax = M32(V(0x206f90c4));
    M32(slot + 4) = eax;
    eax = M32(V(0x206f90c8));
    M32(slot + 8) = eax;
}

/* 0x206e3889 -- 0x07, continue point: the polygon's next vertex, or a line
 * from the last end to this one.  A line is drawn only with the line
 * colour (GLOBAL +0x2ec) 0x6900 or GLOBAL +0xdca clear; after a drawn one
 * (0x206f9120 clear) the last end comes back from 0x206f90d8. */
static void op_continue(void)
{
    uint32_t operand = esi + 1;

    ebx = operand;
    M32(V(0x206f9126)) = operand;
    if (M8(V(0x206f9125)) != 0) {
        flat_stream_point point = decode_flat_stream(operand);

        (void)polygon_next_vertex(point.vertex);
        return;
    }
    edi = G;
    /* RETAIL BUG (kept): G3D-6 -- in the map with another line colour this returns having moved the counter
     * past the opcode's first byte only (set above), so the program goes on from inside the instruction. */
    if (M32(edi + 0x2ec) != 0x6900 && M16(edi + 0xdca) != 0)
        return;
    if (M8(V(0x206f9120)) == 0) {
        eax = M32(V(0x206f90d8));
        M32(V(0x206f90c0)) = eax;
        eax = M32(V(0x206f90dc));
        M32(V(0x206f90c4)) = eax;
        eax = M32(V(0x206f90e0));
        M32(V(0x206f90c8)) = eax;
        SET_AL(M8(V(0x206f911d)));
        M8(V(0x206f911c)) = AL;
    }
    line_stream_point b = vertex_b(operand);
    line_end a = {load_flat(0x206f90c0), M8(V(0x206f911c))};

    M8(V(0x206f911d)) = b.code;
    line(a, (line_end){b.vertex, b.code});
}

/* 0x206e3904 -- 0x08, closure: the polygon closed and drawn (in the map,
 * GLOBAL +0x3c0 0x6800 first); drawing off. */
static void op_close(void)
{
    edi = G;
    if (M16(edi + 0xdca) != 0)
        M32(edi + 0x3c0) = 0x6800;
    polygon_close();
    eax = 0;
    edi = G;
    M16(edi + 0x2f4) = AX;
    M8(V(0x206f9125)) = AL;
    M16(edi + 0xc90) = AX;
    M16(V(0x206fd6c8)) = AX;
    M32(V(0x206f9126)) += 2;
}

/* 0x206e395a -- the polygon count up, its colour count reset. */
static void polygon_count(void)
{
    edi = G;
    M16(edi + 0x2f4) = M16(edi + 0x2f4) + 1;
    eax = M32(edi + 0xc10);
    M32(edi + 0xc14) = eax;
    M32(edi + 0x2f0) = 0xffffffffu;
}

/* 0x206e394d -- 0x09 */
static void op_09(void)
{
    M32(V(0x206f9126)) += 2;
    polygon_count();
}

/* 0x206e3a0b -- 0x0e, define point: the point at the table index (signed,
 * x16) from its three words; the outcode byte (+0xc) whatever 0x206f911c
 * last held, the normaliser's shift (+0xd). */
static void op_define_point(void)
{
    uint32_t cursor = esi + 2;
    uint32_t index = (uint32_t)(int32_t)(int16_t)M16(cursor);
    uint32_t destination = M32(V(0x206f912a)) + 16u * index;

    cursor += 2;
    esi = cursor;
    (void)transform_words(read_point_words(cursor), destination);
    esi = cursor + 6;
    SET_AL(M8(V(0x206f911c)));
    M8(destination + 0xc) = AL;
    SET_AL(M8(V(0x206f9122)));
    M8(destination + 0xd) = AL;
    M32(V(0x206f9126)) += 0xa;
}

/* The records can alias the image. Publish each component before reading
 * the next one, including when publishing depth changes the metadata. */
static flat_vertex load_indexed_flat(uint32_t entry, int first)
{
    flat_vertex vertex;
    uint16_t metadata;

    vertex.x = M32(entry);
    M32(V(0x206f90c0)) = vertex.x;
    if (first)
        M32(V(0x206f90e4)) = vertex.x;
    vertex.y = M32(entry + 4);
    M32(V(0x206f90c4)) = vertex.y;
    if (first)
        M32(V(0x206f90e8)) = vertex.y;
    vertex.depth = M32(entry + 8);
    M32(V(0x206f90c8)) = vertex.depth;
    if (first)
        M32(V(0x206f90ec)) = vertex.depth;

    metadata = M16(entry + 12);
    eax = (vertex.depth & 0xffff0000u) | metadata;
    esi = entry + 14;
    M8(V(0x206f911c)) = (uint8_t)metadata;
    return vertex;
}

/* 0x206e3a6e and 0x206e3aef. The unsigned arithmetic wraps at 32 bits
 * whether the caller supplies a signed word index or an entire EAX. */
static void indexed_flat_first(uint32_t index)
{
    uint32_t entry = M32(V(0x206f912a)) + 16u * index;
    flat_vertex vertex = load_indexed_flat(entry, 1);

    polygon_first_vertex(vertex);
}

static uint32_t indexed_flat_next(uint32_t index)
{
    uint32_t entry = M32(V(0x206f912a)) + 16u * index;
    flat_vertex vertex = load_indexed_flat(entry, 0);

    return polygon_next_vertex(vertex);
}

static void table_first(void)
{
    indexed_flat_first(eax);
}

static uint32_t table_next(void)
{
    return indexed_flat_next(eax);
}

/* 0x206e3a4c -- 0x0f, start at a table point: in a surface its first
 * vertex, else the line's next start (0x206fd6ca). */
static void op_start_index(void)
{
    uint32_t operand = esi + 2;
    uint32_t index = (uint32_t)(int32_t)(int16_t)M16(operand);

    eax = index;
    esi = operand + 2;
    M32(V(0x206f9126)) = esi;
    if (M8(V(0x206f9125)) != 0) {
        indexed_flat_first(index);
        return;
    }
    M16(V(0x206fd6ca)) = AX;
}

/* 0x206e3b19 -- a line between table points eax (whose high half is the
 * new index's sign, as the exchange left it) and ebx. */
static flat_vertex copy_line_slot(uint32_t source, uint32_t slot)
{
    flat_vertex vertex;

    vertex.x = M32(source);
    M32(V(slot)) = vertex.x;
    vertex.y = M32(source + 4);
    M32(V(slot + 4)) = vertex.y;
    vertex.depth = M32(source + 8);
    M32(V(slot + 8)) = vertex.depth;
    esi = source + 12;
    eax = vertex.depth;
    return vertex;
}

static void table_line(uint32_t first, uint32_t second)
{
    uint32_t a_slot = M32(V(0x206f912a)) + (first << 4);
    uint32_t b_slot;
    flat_vertex a, b;

    eax = a_slot;
    a = copy_line_slot(a_slot, 0x206f90c0);
    b_slot = M32(V(0x206f912a)) + (second << 4);
    ebx = b_slot;
    b = copy_line_slot(b_slot, 0x206f90cc);
    uint8_t a_code = outcode_a(a);
    uint8_t b_code = outcode_b(b);
    uint8_t common = a_code & b_code;

    SET_AL(common);
    if (common != 0)
        return;
    M8(V(0x206f9120)) = 1;
    line((line_end){a, a_code}, (line_end){b, b_code});
}

/* 0x206e3aa7 -- 0x10, continue at a table point: the polygon's next vertex,
 * or a line from the last index to this one (which becomes the last). */
static void op_continue_index(void)
{
    uint32_t operand = esi + 2;
    uint32_t index = (uint32_t)(int32_t)(int16_t)M16(operand);

    eax = index;
    esi = operand + 2;
    M32(V(0x206f9126)) = esi;
    if (M8(V(0x206f9125)) != 0) {
        (void)indexed_flat_next(index);
        return;
    }
    edi = G;
    if (M32(edi + 0x2ec) != 0x6900 && M16(edi + 0xdca) != 0)
        return;
    uint16_t old = M16(V(0x206fd6ca));
    uint32_t next = (uint16_t)index;
    uint32_t previous = (index & 0xffff0000u) | old;

    M16(V(0x206fd6ca)) = (uint16_t)index;
    eax = previous;
    ebx = next;
    table_line(previous, next);
}

/* 0x206e3b81 -- 0x11, a coloured point into the table: HG2D +0x88 turns the
 * colour word into 0x206fd6c4 (kept at 0x206f90f0, and at +0xe); the point
 * from its three words. */
static void op_colour_point(void)
{
    uint32_t cursor = esi + 2;
    uint16_t index = M16(cursor);
    uint16_t colour = M16(cursor + 2);
    uint32_t destination;

    cursor += 4;
    esi = cursor;
    SET_AX(colour);
    HG2D_COLOUR(colour, V(0x206fd6c4));
    eax = M32(V(0x206fd6c4));
    M32(V(0x206f90f0)) = eax;
    (void)transform_words(read_point_words(cursor), V(0x206f90c0));
    esi = cursor + 6;
    M32(V(0x206f9126)) += 0xc;
    destination = M32(V(0x206f912a)) + 16u * index;
    ebx = destination;
    eax = M32(V(0x206f90c0));
    M32(destination) = eax;
    eax = M32(V(0x206f90c4));
    M32(destination + 4) = eax;
    eax = M32(V(0x206f90c8));
    M32(destination + 8) = eax;
    SET_AL(M8(V(0x206f911c)));
    M8(destination + 0xc) = AL;
    SET_AL(M8(V(0x206f9122)));
    M8(destination + 0xd) = AL;
    SET_AX(M16(V(0x206f90f0)));
    M16(destination + 0xe) = AX;
}

/* 0x206e3d21 -- the bounding sphere at (ax, bx, dx) of radius (the word
 * pushed as dx) against the view: point 0 of the table, the radius times
 * 0xb504 (sqrt 2, 1.15) doubled, and the result in ax: 0 out of view, 1
 * partly in, 2 wholly in. */
static uint16_t classify_sphere(point_words centre, uint16_t radius)
{
    uint32_t p;

    M8(V(0x206f9122)) = 0;
    edi = M32(V(0x206f912a));
    (void)transform_words(centre, edi);
    SET_AX(radius);                             /* pop ax */
    SET_SI(AX);
    SET_DX(0xb504);
    p = (uint32_t)AX * DX;
    SET_AX(p);
    SET_DX(p >> 16);
    p = (uint32_t)AX + AX;
    SET_AX(p);
    SET_DX(DX + DX + (p >> 16));
    SET_AX(M16(edi + 0xa));                     /* 0x206e3d4a */
    SET_SI(-SI);
    if ((int16_t)AX <= (int16_t)SI)
        goto out;
    SET_BP(DX);
    SET_DX(-DX);
    SET_SI(DX);
    SET_DX(M16(edi + 2));
    SET_CX(M16(edi + 6));
    SET_BX(DX - AX);
    if ((int16_t)BX >= (int16_t)BP)
        goto out;
    if ((int16_t)BX >= (int16_t)SI)
        goto part;
    SET_BX(DX + AX);
    if ((int16_t)BX <= (int16_t)SI)
        goto out;
    if ((int16_t)BX <= (int16_t)BP)
        goto part;
    SET_BX(CX - AX);
    if ((int16_t)BX >= (int16_t)BP)
        goto out;
    if ((int16_t)BX >= (int16_t)SI)
        goto part;
    SET_BX(CX + AX);
    if ((int16_t)BX <= (int16_t)SI)
        goto out;
    if ((int16_t)BX <= (int16_t)BP)
        goto part;
    return 2;
part:
    return 1;
out:
    return 0;
}

static void sphere_in_view(uint16_t radius)
{
    uint16_t classification = classify_sphere((point_words){AX, BX, CX}, radius);

    SET_AX(classification);
}

/* 0x206e4224 -- 0x2c, reject: on past the instruction (twelve bytes) when
 * the sphere is at least partly in view, else by the first operand. */
static void op_reject(void)
{
    uint32_t operand = esi + 2;
    uint32_t skip = (uint32_t)(int32_t)(int16_t)M16(operand);
    point_words centre;

    centre.x = M16(operand + 2);
    centre.y = M16(operand + 4);
    centre.z = M16(operand + 6);
    uint16_t radius = M16(operand + 8);
    esi = operand + 10;
    uint16_t classification = classify_sphere(centre, radius);

    M32(PROGRAM_PC) += classification != 0 ? 0xc : skip;
}

/* 0x206e3e95 -- 0x37, point: unless in the map (GLOBAL +0xdca), the point
 * from its three words, drawn. */
static void op_point(void)
{
    edi = G;
    if (M16(edi + 0xdca) == 0) {
        flat_stream_point operand = decode_word_point(esi + 2, V(0x206f90c0));

        (void)point(operand.vertex);
    }
    M32(V(0x206f9126)) += 8;
}

/* 0x206e442c -- 0x80, a zero-extended table index. */
static void op_point_index(void)
{
    edi = G;
    if (M16(edi + 0xdca) == 0) {
        uint32_t index = M16(esi + 2);
        uint32_t entry = M32(V(0x206f912a)) + (index << 4);
        flat_vertex vertex;

        vertex.x = M32(entry);
        vertex.y = M32(entry + 4);
        vertex.depth = M32(entry + 8);
        store_flat(0x206f90c0, vertex);
        (void)point(vertex);
    }
    M32(V(0x206f9126)) += 4;
}


/* ---- faces: .text+0x30a4..+0x3350, +0x5c6b..+0x5cda, +0x640b..+0x6dcd ---------- */

/* sar r16 by cl: the count masked to five bits; 16 and over give the sign */
static uint16_t sar16(uint16_t v, uint32_t n)
{
    n &= 31;
    if (n > 15)
        n = 15;
    return (uint16_t)((int16_t)v >> n);
}

/* 0x206e6c6b -- the light on the normal at esi: minus twice the high words
 * of its products with GLOBAL +0xb2a..+0xb32 (the sun's direction), summed
 * as words, when that is negative; else 0. */
static uint16_t shade_core(uint32_t normal)
{
    uint32_t keep = edi;
    uint16_t doubled, light;

    edi = G;
    SET_AX(M16(normal));
    imul16(M16(edi + 0xb2a));
    SET_CX(DX);
    SET_AX(M16(normal + 2));
    imul16(M16(edi + 0xb2e));
    SET_CX(CX + DX);
    SET_AX(M16(normal + 4));
    imul16(M16(edi + 0xb32));
    SET_CX(CX + DX);
    doubled = (uint16_t)(2u * CX);
    light = (doubled & 0x8000) ? (uint16_t)(0u - doubled) : 0;
    SET_AX(light);
    edi = keep;
    return light;
}

static void shade(void)
{
    shade_core(esi);
}

/* 0x206e6cab -- the light in ax to the face's shade, GLOBAL +0xcc8: the
 * ambient level (0x206f91bb) plus the light over the rest of the range. */
static uint16_t shade_colour_core(uint16_t light)
{
    uint32_t p;

    SET_BX(0x7fff - M16(V(0x206f91bb)));
    SET_BX(BX + BX);
    p = (uint32_t)(uint16_t)(2u * light) * BX;
    SET_AX(p);
    SET_DX(p >> 16);
    SET_DX(DX + M16(V(0x206f91bb)));
    SET_DX(DX + M16(V(0x206f91bb)));
    edi = G;
    M16(edi + 0xcc8) = DX;
    return DX;
}

static void shade_colour(void)
{
    shade_colour_core(AX);
}

/* 0x206e740b -- in the map: the normal at esi against GLOBAL +0xb2a..+0xb32,
 * or against the words at 0x206fd901..0x206fd909 with 0x206f91bd set; the
 * 16x16 products summed in dx:ax, the sign of dx the answer. */
static uint32_t map_facing_core(uint32_t normal)
{
    uint32_t s1, a0, a1, a2;

    if (M16(V(0x206f91bd)) != 0) {
        a0 = V(0x206fd901), a1 = V(0x206fd905), a2 = V(0x206fd909);
    } else {
        edi = G;
        a0 = edi + 0xb2a, a1 = edi + 0xb2e, a2 = edi + 0xb32;
    }
    SET_AX(M16(a0));
    imul16(M16(normal));
    SET_BX(AX);
    SET_CX(DX);
    SET_AX(M16(a1));
    imul16(M16(normal + 2));
    s1 = (uint32_t)BX + AX;
    SET_BX(s1);
    SET_CX(CX + DX + (s1 >> 16));
    SET_AX(M16(a2));
    imul16(M16(normal + 4));
    s1 = (uint32_t)AX + BX;
    SET_AX(s1);
    SET_DX(DX + CX + (s1 >> 16));
    sf = DX >> 15;
    return sf;
}

/* 0x206e7c4c -- which side of the plane at esi (normal words, distance
 * dword at +6) the eye is on: the sign flag set when it is behind.  The
 * normal's words as 16.16 times the eye (GLOBAL +0xcdc..+0xce4), 64-bit,
 * less the distance from the high half; with the scale word 0x206f9159 set,
 * the distance scaled down by it. In the map, the normal is tested alone. */
static uint32_t plane_facing_core(uint32_t plane)
{
    uint64_t first_two, dot;
    int scaled;

    edi = G;
    if (M16(edi + 0xdca) != 0)
        return map_facing_core(plane);

    scaled = M16(V(0x206f9159)) != 0;
    SET_AX(M16(plane));
    eax <<= 16;
    imul32(M32(edi + 0xcdc));
    first_two = ((uint64_t)edx << 32) | eax;
    SET_AX(M16(plane + 2));
    eax <<= 16;
    imul32(M32(edi + 0xce0));
    first_two += ((uint64_t)edx << 32) | eax;
    SET_AX(M16(plane + 4));
    eax <<= 16;
    imul32(M32(edi + 0xce4));
    dot = first_two + (((uint64_t)edx << 32) | eax);
    if (!scaled) {
        ebx = (uint32_t)first_two;
        ecx = (uint32_t)(first_two >> 32);
        eax = (uint32_t)dot;
        edx = (uint32_t)(dot >> 32) - M32(plane + 6);
        sf = edx >> 31;
        return sf;
    }
    ecx = (uint32_t)dot;                        /* 0x206e7cd2 */
    ebx = (uint32_t)(dot >> 32);
    eax = M32(plane + 6);
    SET_CX(M16(V(0x206f9159)));
    eax = sar32(eax, CL);
    ebx -= eax;
    sf = ebx >> 31;
    return sf;
}

static void plane_facing(void)
{
    plane_facing_core(esi);
}

/* 0x206e7ce5 -- whether the face whose point is at esi and normal at
 * esi+6 faces the eye: the sign flag set when it does.  (point << 16 - eye)
 * . (normal << 16), 64-bit, by the high half; with the scale word set the
 * point's words are scaled down first.  In the map, the negated sum of
 * the map dot product on the normal. */
static uint32_t face_facing_core(uint32_t face)
{
    uint64_t dot;
    uint32_t shift = 0;
    int scaled;

    edi = G;
    if (M16(edi + 0xdca) != 0) {
        uint32_t keep = esi;
        uint32_t borrow;

        esi = face + 6;
        map_facing_core(face + 6);
        borrow = AX != 0;
        SET_AX(-AX);
        SET_DX(0u - DX - borrow);
        sf = DX >> 15;
        esi = keep;
        return sf;
    }

    scaled = M16(V(0x206f9159)) != 0;
    if (scaled) {
        uint16_t scale = M16(V(0x206f9159));

        SET_CX(scale);                          /* 0x206e7d64 */
        shift = (uint8_t)scale;
    }
    eax = (uint32_t)sar16(M16(face), shift) << 16;
    eax -= M32(edi + 0xcdc);
    edx = (uint32_t)M16(face + 6) << 16;
    imul32(edx);
    dot = ((uint64_t)edx << 32) | eax;
    eax = (uint32_t)sar16(M16(face + 2), shift) << 16;
    eax -= M32((scaled ? G : edi) + 0xce0);
    edx = (uint32_t)M16(face + 8) << 16;
    imul32(edx);
    dot += ((uint64_t)edx << 32) | eax;
    eax = (uint32_t)sar16(M16(face + 4), shift) << 16;
    eax -= M32((scaled ? G : edi) + 0xce4);
    edx = (uint32_t)M16(face + 0xa) << 16;
    imul32(edx);
    dot += ((uint64_t)edx << 32) | eax;
    ebx = (uint32_t)dot;
    if (scaled)
        edi = (uint32_t)(dot >> 32);
    else
        ecx = (uint32_t)(dot >> 32);
    sf = (uint32_t)(dot >> 63);
    return sf;
}

static void face_facing(void)
{
    face_facing_core(esi);
}

/* The vertices of a face, table indices from cursor: the first, then the
 * rest.  dec ecx then loop: a face of one vertex (or none) wraps ecx and
 * walks some four billion. */
static uint32_t face_vertices(uint32_t cursor, uint32_t count)
{
    uint32_t index = (uint32_t)(int32_t)(int16_t)M16(cursor);

    cursor += 2;
    eax = index;
    esi = cursor;
    indexed_flat_first(index);
    esi = cursor;
    ecx = count;
    ecx = --count;
    do {
        index = (uint32_t)(int32_t)(int16_t)M16(cursor);
        cursor += 2;
        eax = index;
        esi = cursor;
        indexed_flat_next(index);
        esi = cursor;
        ecx = count;
        ecx = --count;
    } while (count != 0);
    return cursor;
}

/* 0x206e40a4 -- 0x1d, face: when it faces the eye, a surface of the table
 * points listed, shaded (not in the map) and closed; else skipped.  It runs
 * the surface opcode's handler as a subroutine, counter step and all. */
static void op_face(void)
{
    uint32_t cursor = esi + 2;
    uint32_t count = (uint32_t)(int32_t)(int16_t)M16(cursor);
    uint32_t facing;

    cursor += 2;
    eax = count;
    esi = cursor;
    facing = face_facing_core(cursor);
    ecx = count;
    if (!facing) {
        ecx = 2u * count + 0x10;                 /* 0x206e411d */
        M32(V(0x206f9126)) += ecx;
        return;
    }
    cursor += 6;
    esi = cursor;
    edi = G;
    if (M16(edi + 0xdca) == 0) {
        uint16_t light = shade_core(cursor);

        shade_colour_core(light);
        ecx = count;
    }
    cursor += 6;
    esi = cursor;
    op_surface();
    cursor = face_vertices(cursor, count);
    M32(V(0x206f9126)) = cursor;
    edi = G;
    if (M16(edi + 0xdca) != 0)
        M32(edi + 0x3c0) = 0x6800;
    polygon_close();
}

/* 0x206e4297 -- 0x3e, facet: the same with a plane (normal, distance)
 * instead of a point and normal; in the map not closed at all while
 * GLOBAL +0x1298 is set.  Drawing off after, either way. */
static void op_facet(void)
{
    uint32_t cursor = esi + 2;
    uint32_t count = (uint32_t)(int32_t)(int16_t)M16(cursor);

    cursor += 2;
    eax = count;
    esi = cursor;
    if (plane_facing_core(cursor)) {
        cursor += 0xa;                          /* 0x206e433c */
        esi = cursor;
        eax = cursor + 2u * count;
        M32(V(0x206f9126)) = eax;
        goto off;
    }
    edi = G;
    if (M16(edi + 0xdca) == 0) {
        uint16_t light = shade_core(cursor);

        shade_colour_core(light);
    }
    cursor += 0xa;
    esi = cursor;
    ecx = count;
    op_surface();
    cursor = face_vertices(cursor, count);
    M32(V(0x206f9126)) = cursor;
    edi = G;
    if (M16(edi + 0xdca) != 0) {
        if (M32(edi + 0x1298) != 0)
            goto off;
        M32(edi + 0x3c0) = 0x6800;
    }
    polygon_close();
off:                                            /* 0x206e431a */
    edi = G;
    SET_AX(0);
    M16(edi + 0xc90) = AX;
    M8(V(0x206f9125)) = AL;
    M16(V(0x206f90f4)) = AX;
    M16(V(0x206fd6c8)) = AX;
}

/* 0x206e4209 -- 0x25, separation plane: on by the first operand when the
 * eye is behind the plane, else past the instruction (fourteen bytes). */
static void op_separation(void)
{
    uint32_t opcode_pc = esi;
    uint32_t skip = (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);
    uint32_t behind, delta;

    esi = opcode_pc + 4;
    eax = skip;
    behind = plane_facing_core(esi);
    delta = behind ? skip : 0xe;
    eax = delta;
    M32(PROGRAM_PC) += delta;
}


/* ---- the shaded clipper: .text+0xa900..+0xb2ff -------------------------------------- */

/* The four stages keep their first and previous vertices in the image.
 * Intersections retain all 32 shade bits until HG2D +0x74. */
typedef struct {
    uint32_t x, y, depth, shade;
} shaded_vertex;

static shaded_vertex load_shaded(uint32_t slot, uint32_t shade)
{
    return (shaded_vertex){M32(V(slot)), M32(V(slot + 4)), M32(V(slot + 8)), shade};
}

static shaded_vertex load_shaded_slot(uint32_t slot)
{
    return load_shaded(slot, M32(V(slot + 0x14)));
}

static void store_shaded(uint32_t slot, shaded_vertex vertex)
{
    M32(V(slot)) = vertex.x;
    M32(V(slot + 4)) = vertex.y;
    M32(V(slot + 8)) = vertex.depth;
    M32(V(slot + 0x14)) = vertex.shade;
}

static void mirror_shaded(shaded_vertex vertex)
{
    edx = vertex.x;
    ecx = vertex.y;
    eax = vertex.depth;
    esi = 0u - vertex.depth;
    ebx = vertex.shade;
}

static uint32_t shaded_step(uint32_t quotient, uint32_t delta)
{
    int64_t product = (int64_t)(int32_t)quotient * (int32_t)delta;

    return (uint32_t)(((uint64_t)product << 1) >> 32);
}

/* The directed harness finds these optional callbacks in the PE COFF table. */
void (*g3d_shaded_cross_observer)(uint32_t) __asm__("_g3dscb");
void (*g3d_shaded_facet_observer)(uint32_t, uint32_t, uint32_t, uint32_t)
    __asm__("_g3dshb");

/* 0x206eb900: sar/rcr forms the signed dividend before the host-repaired
 * divide. EBP survives the wrapper that saves the vertex registers. */
static shaded_vertex crossing_shaded(shaded_vertex current, shaded_vertex previous,
                                     uint32_t numerator, uint32_t denominator)
{
    uint32_t quotient = fs98_idiv32(sar32(numerator, 1), numerator << 31,
                                    denominator, NULL);

    ebp = quotient;
    current.shade += shaded_step(quotient, previous.shade - current.shade);
    M32(V(0x206ff7d0)) = current.shade;
    current.x += shaded_step(quotient, previous.x - current.x);
    current.y += shaded_step(quotient, previous.y - current.y);
    current.depth += shaded_step(quotient, previous.depth - current.depth);
    if (g3d_shaded_cross_observer)
        g3d_shaded_cross_observer(quotient);
    return current;
}

/* 0x206eb94a, 0x206eb990, 0x206eb9d4, 0x206eba1a */
#define ONTO_SHADED(name, axis, other, other_slot, axis_slot, low) \
static shaded_vertex name(shaded_vertex current, shaded_vertex previous) \
{ \
    uint32_t first = low ? current.axis : previous.axis; \
    uint32_t second = low ? previous.axis : current.axis; \
    uint32_t numerator = low ? current.depth + current.axis : current.depth - current.axis; \
    uint32_t denominator = first + current.depth - second - previous.depth; \
    shaded_vertex intersection = crossing_shaded(current, previous, numerator, denominator); \
    M32(V(0x206f90c8)) = intersection.depth; \
    M32(V(other_slot)) = intersection.other; \
    intersection.axis = low ? 0u - intersection.depth : intersection.depth; \
    M32(V(axis_slot)) = intersection.axis; \
    return intersection; \
}

ONTO_SHADED(onto_y_low_s, y, x, 0x206f90c0, 0x206f90c4, 1)
ONTO_SHADED(onto_y_high_s, y, x, 0x206f90c0, 0x206f90c4, 0)
ONTO_SHADED(onto_x_low_s, x, y, 0x206f90c4, 0x206f90c0, 1)
ONTO_SHADED(onto_x_high_s, x, y, 0x206f90c4, 0x206f90c0, 0)

static void stage1_s(shaded_vertex vertex);
static void stage2_s(shaded_vertex vertex);
static void stage3_s(shaded_vertex vertex);
static void emit_s(shaded_vertex vertex);

/* 0x206ebabe / 0x206ebb06 / 0x206ebb4e: a stage's first vertex */
static void first2_s(shaded_vertex vertex)
{
    store_shaded(0x206f923a, vertex);
    store_shaded(0x206f9252, vertex);
    M8(V(0x206f92e2)) = 0;
    if ((int32_t)vertex.y < (int32_t)(0u - vertex.depth)) {
        M8(V(0x206f92e2)) = 1;
        return;
    }
    emit_s(vertex);                                   /* 0x206ebb8f */
}

static void first1_s(shaded_vertex vertex)
{
    store_shaded(0x206f92b2, vertex);
    store_shaded(0x206f92ca, vertex);
    M8(V(0x206f92e5)) = 0;
    if ((int32_t)vertex.y > (int32_t)vertex.depth) {
        M8(V(0x206f92e5)) = 1;
        return;
    }
    M8(V(0x206f9239)) = 0;
    first2_s(vertex);
}

static void first0_s(shaded_vertex vertex)
{
    store_shaded(0x206f926a, vertex);
    store_shaded(0x206f9282, vertex);
    M8(V(0x206f92e3)) = 0;
    if ((int32_t)vertex.x < (int32_t)(0u - vertex.depth)) {
        M8(V(0x206f92e3)) = 1;
        return;
    }
    M8(V(0x206f9238)) = 0;
    first1_s(vertex);
}

/* 0x206eba5e -- the shaded polygon's first vertex (0x206f90c0, its shade
 * the word at 0x206f90f0). */
static void shaded_first(void)
{
    SET_AL(1);
    M8(V(0x206f9237)) = AL;
    M8(V(0x206f9238)) = AL;
    M8(V(0x206f9239)) = AL;
    shaded_vertex vertex = load_shaded(0x206f90c0, M32(V(0x206f90f0)) << 16);

    mirror_shaded(vertex);
    store_shaded(0x206f929a, vertex);
    M8(V(0x206f92e4)) = 0;
    if ((int32_t)vertex.x > (int32_t)vertex.depth) {
        M8(V(0x206f92e4)) = 1;
        return;
    }
    M8(V(0x206f9237)) = 0;
    first0_s(vertex);
}

/* 0x206ebff8, 0x206ec047, 0x206ec096, 0x206ec0e5 */
static shaded_vertex cross_with_s(shaded_vertex current, shaded_vertex previous,
                                  shaded_vertex (*onto)(shaded_vertex, shaded_vertex))
{
    M32(V(0x206f90c0)) = current.x;
    M32(V(0x206f90c4)) = current.y;
    M32(V(0x206f90c8)) = current.depth;
    M32(V(0x206ff7d0)) = current.shade;
    M32(V(0x206f90cc)) = previous.x;
    M32(V(0x206f90d0)) = previous.y;
    M32(V(0x206f90d4)) = previous.depth;
    M32(V(0x206ff7d4)) = previous.shade;
    return onto(current, previous);
}

#define STAGE_S(name, flag_first, first, flag_out, prev, out_test, onto, next) \
static void name(shaded_vertex vertex) \
{ \
    mirror_shaded(vertex); \
    if (first_bit(V(flag_first))) { \
        first(vertex); \
        return; \
    } \
    int was_outside = M8(V(flag_out)) == 1; \
    int outside = (out_test); \
    if (outside != was_outside) { \
        M8(V(flag_out)) = outside; \
        shaded_vertex intersection = cross_with_s(vertex, load_shaded_slot(prev), onto); \
        store_shaded(prev, vertex); \
        next(intersection); \
        if (!outside) \
            next(load_shaded_slot(prev)); \
        return; \
    } \
    store_shaded(prev, vertex); \
    if (!outside) \
        next(vertex); \
}

/* 0x206ebc9a, 0x206ebd8e, 0x206ebe82 */
STAGE_S(stage1_s, 0x206f9237, first0_s, 0x206f92e3, 0x206f9282,
        (int32_t)vertex.x < (int32_t)(0u - vertex.depth), onto_x_low_s, stage2_s)
STAGE_S(stage2_s, 0x206f9238, first1_s, 0x206f92e5, 0x206f92ca,
        (int32_t)vertex.y > (int32_t)vertex.depth, onto_y_high_s, stage3_s)
STAGE_S(stage3_s, 0x206f9239, first2_s, 0x206f92e2, 0x206f9252,
        (int32_t)vertex.y < (int32_t)(0u - vertex.depth), onto_y_low_s, emit_s)

/* 0x206ebb95 -- the shaded polygon's next vertex. */
static void shaded_next(void)
{
    shaded_vertex vertex = load_shaded(0x206f90c0, M32(V(0x206f90f0)) << 16);
    int was_outside = M8(V(0x206f92e4)) == 1;
    int outside = (int32_t)vertex.x > (int32_t)vertex.depth;

    mirror_shaded(vertex);
    if (outside != was_outside) {
        M8(V(0x206f92e4)) = outside;
        shaded_vertex intersection = cross_with_s(vertex, load_shaded_slot(0x206f929a),
                                                  onto_x_high_s);
        store_shaded(0x206f929a, vertex);
        stage1_s(intersection);
        if (!outside)
            stage1_s(load_shaded_slot(0x206f929a));
        return;
    }
    store_shaded(0x206f929a, vertex);
    if (!outside)
        stage1_s(vertex);
}

/* 0x206ebf7c: signed clamping leaves the last magnitude in EBX.
 * Zero depth substitutes a vertex at (0, 0, 0x10000). */
static uint32_t clamp_shaded_axis(uint32_t coordinate, uint32_t depth, uint32_t *magnitude)
{
    int negative = (int32_t)coordinate < 0;

    *magnitude = negative ? 0u - coordinate : coordinate;
    if ((int32_t)*magnitude > (int32_t)depth)
        return negative ? 0u - depth : depth;
    return coordinate;
}

static void emit_s(shaded_vertex vertex)
{
    uint32_t magnitude = vertex.shade;
    if (vertex.depth == 0) {
        vertex.depth = 0x10000;
        vertex.x = 0;
        vertex.y = 0;
    } else {
        vertex.x = clamp_shaded_axis(vertex.x, vertex.depth, &magnitude);
        vertex.y = clamp_shaded_axis(vertex.y, vertex.depth, &magnitude);
    }
    uint32_t shade = (uint16_t)(vertex.shade >> 16);
    fs98_addr record = M32(G + 0x1194);

#if defined(FS98_RETAIL_ABI)
    eax = vertex.depth;
    edx = vertex.x;
    ecx = vertex.y;
    ebx = magnitude;
    esi = sar32(vertex.shade, 16);
    edi = record;
    eax = import_call(M32(HG2D + 0x74),
                      (const uint32_t[]){record, vertex.x, vertex.y, vertex.depth, shade},
                      5, HG2D);
#else
    ((fs98_hg2d_shaded_vertex)(uintptr_t)M32(HG2D + 0x74))(
        record, vertex.x, vertex.y, vertex.depth, shade);
#endif
}

/* 0x206ec223, 0x206ec25b, 0x206ec293, 0x206ec2cb */
#define CLOSE_S(name, flag_out, prev, out_test, onto, next) \
static void name(shaded_vertex vertex) \
{ \
    mirror_shaded(vertex); \
    if ((M8(V(flag_out)) == 1) != (out_test)) \
        next(cross_with_s(vertex, load_shaded_slot(prev), onto)); \
}

CLOSE_S(close0_s, 0x206f92e4, 0x206f929a, (int32_t)vertex.x > (int32_t)vertex.depth, onto_x_high_s, stage1_s)
CLOSE_S(close1_s, 0x206f92e3, 0x206f9282, (int32_t)vertex.x < (int32_t)(0u - vertex.depth), onto_x_low_s, stage2_s)
CLOSE_S(close2_s, 0x206f92e5, 0x206f92ca, (int32_t)vertex.y > (int32_t)vertex.depth, onto_y_high_s, stage3_s)
CLOSE_S(close3_s, 0x206f92e2, 0x206f9252, (int32_t)vertex.y < (int32_t)(0u - vertex.depth), onto_y_low_s, emit_s)

/* 0x206ec134: reload the first vertex at each stage. The last closer's
 * ECX/EDX (loaded vertex or renderer return) reach the retail +0x78. */
static void shaded_close(void)
{
    close0_s(load_shaded(0x206f90e4, M32(V(0x206f921b)) << 16));
    if (first_bit(V(0x206f9237)))
        goto done;
    close1_s(load_shaded_slot(0x206f926a));
    if (first_bit(V(0x206f9238)))
        goto done;
    close2_s(load_shaded_slot(0x206f92b2));
    if (first_bit(V(0x206f9239)))
        goto done;
    close3_s(load_shaded_slot(0x206f923a));
    edi = G;
    M32(edi + 0x2f0) -= 1;
    if ((int32_t)M32(edi + 0x2f0) < 0)
        goto done;
    edi = M32(edi + 0x1194) + 0x80;
#if defined(FS98_RETAIL_ABI)
    eax = IMP1(HG2D, 0x78, edi);
#else
    ((fs98_hg2d_shaded_close)(uintptr_t)M32(HG2D + 0x78))(edi);
#endif
done:
    eax = G;
    M16(eax + 0x2f4) = 0;
}

/* 0x206e397e -- 0x0a, a shaded polygon's first vertex: past the opcode
 * and its shade word by hand (three bytes, then the point's own +1), the
 * shade to 0x206f90f0 and, as the first's, to 0x206f921b. */
static void op_shaded_start(void)
{
    M32(V(0x206f9126)) += 1;
    M32(V(0x206f9126)) += 2;
    ebx = M32(V(0x206f9126));
    esi += 2;
    lods16();
    eax = (uint32_t)(int32_t)(int16_t)AX;
    M32(V(0x206f90f0)) = eax;
    M32(V(0x206f921b)) = eax;
    vertex_a_only();
    eax = M32(V(0x206f90c0));
    M32(V(0x206f90e4)) = eax;
    eax = M32(V(0x206f90c4));
    M32(V(0x206f90e8)) = eax;
    eax = M32(V(0x206f90c8));
    M32(V(0x206f90ec)) = eax;
    shaded_first();
}

/* 0x206e39ca -- 0x0b, its next vertex. */
static void op_shaded_next(void)
{
    M32(V(0x206f9126)) += 1;
    M32(V(0x206f9126)) += 2;
    ebx = M32(V(0x206f9126));
    esi += 2;
    lods16();
    eax = (uint32_t)(int32_t)(int16_t)AX;
    M32(V(0x206f90f0)) = eax;
    vertex_a_only();
    shaded_next();
}

/* 0x206e39f3 -- 0x0c, the close. */
static void op_shaded_close(void)
{
    M32(V(0x206f9126)) += 2;
    shaded_close();
}

/* 0x206e3c22 -- 0x12, a shaded first vertex from a table point: its
 * outcode and scale bytes to 0x206f911c/0x206f9121, the shade stored with
 * it (+0xe). */
static void op_shaded_start_index(void)
{
    esi += 2;
    lods16();
    eax = (uint32_t)(int32_t)(int16_t)AX;
    M32(V(0x206f9126)) = esi;
    eax <<= 4;
    eax += M32(V(0x206f912a));
    esi = eax;
    lods32();
    M32(V(0x206f90c0)) = eax;
    M32(V(0x206f90e4)) = eax;
    lods32();
    M32(V(0x206f90c4)) = eax;
    M32(V(0x206f90e8)) = eax;
    lods32();
    M32(V(0x206f90c8)) = eax;
    M32(V(0x206f90ec)) = eax;
    lods16();
    M8(V(0x206f911c)) = AL;
    M8(V(0x206f9121)) = AH;
    lods16();
    eax = (uint32_t)(int32_t)(int16_t)AX;
    M32(V(0x206f921b)) = eax;
    M32(V(0x206f90f0)) = eax;
    SET_BX(AX);
    shaded_first();
}

/* 0x206e3c82 -- 0x13, a shaded next vertex from a table point.  The two
 * loops after it (0x206e3cc8, 0x206e3ce6) are reached only from
 * themselves, and 0x206e3db5 from nothing: left out. */
static void op_shaded_next_index(void)
{
    esi += 2;
    lods16();
    eax = (uint32_t)(int32_t)(int16_t)AX;
    M32(V(0x206f9126)) = esi;
    eax <<= 4;
    eax += M32(V(0x206f912a));
    esi = eax;
    lods32();
    M32(V(0x206f90c0)) = eax;
    lods32();
    M32(V(0x206f90c4)) = eax;
    lods32();
    M32(V(0x206f90c8)) = eax;
    lods16();
    M8(V(0x206f911c)) = AL;
    lods16();
    SET_BX(AX);
    eax = (uint32_t)(int32_t)(int16_t)AX;
    M32(V(0x206f90f0)) = eax;
    shaded_next();
}


/* ---- shaded facets and colour ramps: .text+0x5e7d..+0x6046, +0x79b4..+0x7b98 ------- */

#define HG2D_RAMP(colour, flags, out) \
    (eax = IMP3(HG2D, 0x70, colour, flags, out))

/* 0x206e8a0e -- the colour ramp from bx: the low end bl in the high byte
 * (0x206fd8eb), the high end bh - 1 with 0xff below (0x206fd8ed). */
static void store_ramp(uint16_t ramp)
{
    uint16_t low = (uint16_t)((uint32_t)(uint8_t)ramp << 8);
    uint16_t high = (uint16_t)(((uint32_t)(uint8_t)((ramp >> 8) - 1u) << 8) | 0xffu);

    M16(V(0x206fd8eb)) = low;
    M16(V(0x206fd8ed)) = high;
    M32(PROGRAM_PC) += 4;
}

/* 0x206e89be -- eax the surface colour (GLOBAL +0x3c0); HG2D +0x70 gives
 * its ramp, whose high word becomes bx. */
static void ramp_from_colour(uint32_t colour)
{
    uint32_t globals = G;

    M32(globals + 0x3c0) = colour;
    HG2D_RAMP((uint16_t)colour, 0xffff, V(0x206fd8fb));
    store_ramp((uint16_t)(M32(V(0x206fd8fb)) >> 16));
}

/* 0x206e89b4 / 0x206e8b1d / 0x206e8b27 -- 0x50, 0x53, 0x66: the ramp from a
 * colour operand, from a ramp operand, from a variable's colour. */
static void op_colour_ramp(void)
{
    /* RETAIL BUG (kept): G3D-19 -- the dispatch target supplies the high word. */
    uint32_t colour = (eax & 0xffff0000u) | M16(esi + 2);

    ramp_from_colour(colour);
}

static void op_ramp(void)
{
    store_ramp(M16(esi + 2));
}

static void op_variable_ramp(void)
{
    uint32_t address = contextual_address(esi + 2);

    ramp_from_colour(M16(address));
}

/* A shaded facet's vertex: the table point at an unsigned index, its x, y
 * and z copied a word at a time (the first also kept for the close), and
 * its stored colour word (+0xe), doubled, as a fraction of the ramp: the
 * shade at 0x206f90f0 (a word), bumped to the next step when it lands on
 * the ramp's own high byte. */
static void facet_vertex(uint16_t index, int first)
{
    uint32_t p, i;

    eax = index;
    eax <<= 4;
    eax += M32(V(0x206f912a));
    esi = eax;
    for (i = 0; i < 6; i++) {
        lods16();
        M16(V(0x206f90c0) + 2 * i) = AX;
        if (first)
            M16(V(0x206f90e4) + 2 * i) = AX;
    }
    esi += 2;
    lods16();
    SET_AX(AX + AX);
    SET_DX(AX);
    SET_AX(M16(V(0x206fd8ed)) - M16(V(0x206fd8eb)));
    p = (uint32_t)AX * DX;
    SET_AX(p);
    SET_DX(p >> 16);
    SET_BX(M16(V(0x206fd8eb)));
    SET_DX(DX + BX);
    if (DH == BH) {
        SET_DH(DH + 1);
        SET_DL(0);
    }
    SET_BX(DX);
    M16(V(0x206f90f0)) = BX;
    if (first)
        M16(V(0x206f921b)) = BX;
}

/* 0x206e6e7d -- 0x2a, a shaded facet: as 0x3e, its vertices shaded by
 * their colours along the ramp and drawn through the shaded clipper (the
 * flat one in the map).  The count is a word counted down with dec / jne,
 * so a facet of one vertex walks 65,536. */
static void op_shaded_facet(void)
{
    uint16_t count;

    esi += 2;
    lods16();
    count = AX;                                 /* push ax */
    plane_facing();
    if (sf) {
        SET_AX(count);                          /* pop ax */
        SET_AX(AX + AX);
        SET_AX(AX + 0xe);
        eax = (uint32_t)(int32_t)(int16_t)AX;
        M32(V(0x206f9126)) += eax;
        return;
    }
    esi += 0xa;
    ecx = count;
    polygon_count();
    --count;
    SET_CX(count);
    lods16();
    uint32_t cursor = esi;

    facet_vertex(AX, 1);
    edi = G;
    if (M16(edi + 0xdca) == 0)
        shaded_first();
    else
        polygon_first();
    esi = cursor;
    SET_CX(count);
    do {
        lods16();
        cursor = esi;
        facet_vertex(AX, 0);
        edi = G;
        if (M16(edi + 0xdca) == 0)
            shaded_next();
        else
            polygon_next();
        esi = cursor;
        SET_CX(count);
        uint16_t restored = count;
        --count;
        SET_CX(count);
        int again = count != 0;
        if (g3d_shaded_facet_observer)
            g3d_shaded_facet_observer(restored, count, again, cursor);
        if (!again)
            break;
    } while (1);
    M32(V(0x206f9126)) = esi;
    edi = G;
    if (M16(edi + 0xdca) == 0) {
        shaded_close();
        return;
    }
    edi = G;
    M32(edi + 0x3c0) = 0x6800;
    polygon_close();
}


/* ---- the textured clipper: .text+0xc710..+0xd29f ------------------------------------ */

/* First and previous vertices stay in image slots. The current vertex
 * and intersections carry both full 16.16 texture coordinates. */
typedef struct {
    uint32_t x, y, depth, u, v;
} textured_vertex;

static textured_vertex load_textured(uint32_t slot, uint32_t uv)
{
    return (textured_vertex){M32(V(slot)), M32(V(slot + 4)), M32(V(slot + 8)),
                             M32(V(uv)), M32(V(uv + 4))};
}

static textured_vertex load_textured_slot(uint32_t slot)
{
    return load_textured(slot, slot + 0xc);
}

static void store_textured(uint32_t slot, textured_vertex vertex)
{
    M32(V(slot)) = vertex.x;
    M32(V(slot + 4)) = vertex.y;
    M32(V(slot + 8)) = vertex.depth;
    M32(V(slot + 0xc)) = vertex.u;
    M32(V(slot + 0x10)) = vertex.v;
}

static void mirror_textured(textured_vertex vertex)
{
    edx = vertex.x;
    ecx = vertex.y;
    eax = vertex.depth;
    esi = 0u - vertex.depth;
    ebx = vertex.u;
    ebp = vertex.v;
}

/* Optional observation points used by the directed PE32 harness. */
enum {
    TEXTURED_QUOTIENT = 1,
    TEXTURED_RESTORED,
    TEXTURED_SUBMIT,
    TEXTURED_CLOSED,
    TEXTURED_LOOP,
    TEXTURED_ROUTE,
    TEXTURED_TILE_RETURN,
    TEXTURED_FAST_DEPTH,
    TEXTURED_INTERSECTION,
    TEXTURED_LOOP_EDGE,
};

void (*g3d_textured_observer)(uint32_t, uint32_t, uint32_t) __asm__("_g3dtcb");

static void observe_textured(uint32_t event, uint32_t first, uint32_t second)
{
    if (g3d_textured_observer)
        g3d_textured_observer(event, first, second);
}

/* 0x206ed710: the host-repaired signed divide and the high dword
 * of each doubled signed product. Keep both fractions for later planes. */
static textured_vertex crossing_textured(textured_vertex current, textured_vertex previous,
                                         uint32_t numerator, uint32_t denominator)
{
    uint32_t quotient = fs98_idiv32(sar32(numerator, 1), numerator << 31,
                                    denominator, NULL);

    ebp = quotient;
    observe_textured(TEXTURED_QUOTIENT, numerator, denominator);
    current.u += shaded_step(quotient, previous.u - current.u);
    M32(V(0x206f921f)) = current.u;
    current.v += shaded_step(quotient, previous.v - current.v);
    M32(V(0x206f9223)) = current.v;
    current.x += shaded_step(quotient, previous.x - current.x);
    current.y += shaded_step(quotient, previous.y - current.y);
    current.depth += shaded_step(quotient, previous.depth - current.depth);
    return current;
}

/* 0x206ed76e, 0x206ed7b4, 0x206ed7f8, 0x206ed83e */
#define ONTO_TEXTURED(name, axis, other, other_slot, axis_slot, low) \
static textured_vertex name(textured_vertex current, textured_vertex previous) \
{ \
    uint32_t first = low ? current.axis : previous.axis; \
    uint32_t second = low ? previous.axis : current.axis; \
    uint32_t numerator = low ? current.depth + current.axis : current.depth - current.axis; \
    uint32_t denominator = first + current.depth - second - previous.depth; \
    textured_vertex intersection = crossing_textured(current, previous, numerator, denominator); \
    M32(V(0x206f90c8)) = intersection.depth; \
    M32(V(other_slot)) = intersection.other; \
    intersection.axis = low ? 0u - intersection.depth : intersection.depth; \
    M32(V(axis_slot)) = intersection.axis; \
    return intersection; \
}

ONTO_TEXTURED(onto_y_low_t, y, x, 0x206f90c0, 0x206f90c4, 1)
ONTO_TEXTURED(onto_y_high_t, y, x, 0x206f90c0, 0x206f90c4, 0)
ONTO_TEXTURED(onto_x_low_t, x, y, 0x206f90c4, 0x206f90c0, 1)
ONTO_TEXTURED(onto_x_high_t, x, y, 0x206f90c4, 0x206f90c0, 0)

static void stage1_t(textured_vertex vertex);
static void stage2_t(textured_vertex vertex);
static void stage3_t(textured_vertex vertex);
static void emit_t(textured_vertex vertex);

/* 0x206edee1: the raw route arrives with -depth in ESI. The clipped
 * route enters after replacing it with U. */
static void submit_textured(textured_vertex vertex)
{
    eax = vertex.depth;
    ecx = vertex.y;
    edx = vertex.x;
    ebx = vertex.u;
    ebp = vertex.v;
    edi = M32(G + 0x1194);
    observe_textured(TEXTURED_SUBMIT, 0, 0);
#if defined(FS98_RETAIL_ABI)
    eax = import_call(M32(HG2D + 0x48),
                      (const uint32_t[]){edi, vertex.x, vertex.y, vertex.depth, vertex.u, vertex.v},
                      6, HG2D);
#else
    ((fs98_hg2d_textured_vertex)(uintptr_t)M32(HG2D + 0x48))(
        edi, vertex.x, vertex.y, vertex.depth, vertex.u, vertex.v);
#endif
}

static void emit_raw_t(textured_vertex vertex)
{
    submit_textured(vertex);
}

static void emit_t(textured_vertex vertex)
{
    uint32_t magnitude;

    esi = vertex.u;
    if (vertex.depth == 0) {
        vertex.depth = 0x10000;
        vertex.x = 0;
        vertex.y = 0;
    } else {
        vertex.x = clamp_shaded_axis(vertex.x, vertex.depth, &magnitude);
        vertex.y = clamp_shaded_axis(vertex.y, vertex.depth, &magnitude);
    }
    submit_textured(vertex);
}

/* 0x206ed9a3 / 0x206ed94f / 0x206ed8fb: a stage's first vertex. */
static void first2_t(textured_vertex vertex)
{
    store_textured(0x206f923a, vertex);
    store_textured(0x206f9252, vertex);
    M8(V(0x206f92e2)) = 0;
    if ((int32_t)vertex.y < (int32_t)(0u - vertex.depth)) {
        M8(V(0x206f92e2)) = 1;
        return;
    }
    emit_t(vertex);
}

static void first1_t(textured_vertex vertex)
{
    store_textured(0x206f92b2, vertex);
    store_textured(0x206f92ca, vertex);
    M8(V(0x206f92e5)) = 0;
    if ((int32_t)vertex.y > (int32_t)vertex.depth) {
        M8(V(0x206f92e5)) = 1;
        return;
    }
    M8(V(0x206f9239)) = 0;
    first2_t(vertex);
}

static void first0_t(textured_vertex vertex)
{
    store_textured(0x206f926a, vertex);
    store_textured(0x206f9282, vertex);
    M8(V(0x206f92e3)) = 0;
    if ((int32_t)vertex.x < (int32_t)(0u - vertex.depth)) {
        M8(V(0x206f92e3)) = 1;
        return;
    }
    M8(V(0x206f9238)) = 0;
    first1_t(vertex);
}

/* 0x206ed882 -- the textured polygon's first vertex. */
static void textured_first(void)
{
    SET_AL(1);
    M8(V(0x206f9237)) = AL;
    M8(V(0x206f9238)) = AL;
    M8(V(0x206f9239)) = AL;
    textured_vertex vertex = load_textured(0x206f90c0, 0x206f921f);

    mirror_textured(vertex);
    /* RETAIL BUG (kept): G3D-9 -- the unclipped path, taken only with 0x206f90f6 at 2, which G3D never writes. */
    if (M16(V(0x206f90f6)) == 2) {
        emit_raw_t(vertex);
        return;
    }
    store_textured(0x206f929a, vertex);
    M8(V(0x206f92e4)) = 0;
    if ((int32_t)vertex.x > (int32_t)vertex.depth) {
        M8(V(0x206f92e4)) = 1;
        return;
    }
    M8(V(0x206f9237)) = 0;
    first0_t(vertex);
}

/* 0x206edf16, 0x206edf77, 0x206edfd8, 0x206ee039 */
static textured_vertex cross_with_t(textured_vertex current, textured_vertex previous,
                                  textured_vertex (*onto)(textured_vertex, textured_vertex))
{
    M32(V(0x206f90c0)) = current.x;
    M32(V(0x206f90c4)) = current.y;
    M32(V(0x206f90c8)) = current.depth;
    M32(V(0x206f921f)) = current.u;
    M32(V(0x206f9223)) = current.v;
    M32(V(0x206f90cc)) = previous.x;
    M32(V(0x206f90d0)) = previous.y;
    M32(V(0x206f90d4)) = previous.depth;
    M32(V(0x206f9227)) = previous.u;
    M32(V(0x206f922b)) = previous.v;
    textured_vertex intersection = onto(current, previous);

    mirror_textured(current);
    observe_textured(TEXTURED_RESTORED, 0, 0);
    mirror_textured(intersection);
    observe_textured(TEXTURED_INTERSECTION, ebp, 0);
    return intersection;
}

#define STAGE_T(name, flag_first, first, flag_out, prev, out_test, onto, next) \
static void name(textured_vertex vertex) \
{ \
    mirror_textured(vertex); \
    if (first_bit(V(flag_first))) { \
        first(vertex); \
        return; \
    } \
    int was_outside = M8(V(flag_out)) == 1; \
    int outside = (out_test); \
    if (outside != was_outside) { \
        M8(V(flag_out)) = outside; \
        textured_vertex intersection = cross_with_t(vertex, load_textured_slot(prev), onto); \
        store_textured(prev, vertex); \
        next(intersection); \
        if (!outside) \
            next(load_textured_slot(prev)); \
        return; \
    } \
    store_textured(prev, vertex); \
    if (!outside) \
        next(vertex); \
}

/* 0x206edb38, 0x206edc56, 0x206edd74 */
STAGE_T(stage1_t, 0x206f9237, first0_t, 0x206f92e3, 0x206f9282,
        (int32_t)vertex.x < (int32_t)(0u - vertex.depth), onto_x_low_t, stage2_t)
STAGE_T(stage2_t, 0x206f9238, first1_t, 0x206f92e5, 0x206f92ca,
        (int32_t)vertex.y > (int32_t)vertex.depth, onto_y_high_t, stage3_t)
STAGE_T(stage3_t, 0x206f9239, first2_t, 0x206f92e2, 0x206f9252,
        (int32_t)vertex.y < (int32_t)(0u - vertex.depth), onto_y_low_t, emit_t)

/* 0x206ed9f6 -- the textured polygon's next vertex. */
static void textured_next(void)
{
    textured_vertex vertex = load_textured(0x206f90c0, 0x206f921f);
    int was_outside = M8(V(0x206f92e4)) == 1;
    int outside = (int32_t)vertex.x > (int32_t)vertex.depth;

    mirror_textured(vertex);
    /* RETAIL BUG (kept): G3D-9 -- the unclipped path, taken only with 0x206f90f6 at 2, which G3D never writes. */
    if (M16(V(0x206f90f6)) == 2) {
        emit_raw_t(vertex);
        return;
    }
    if (outside != was_outside) {
        M8(V(0x206f92e4)) = outside;
        textured_vertex intersection = cross_with_t(vertex, load_textured_slot(0x206f929a),
                                                  onto_x_high_t);
        store_textured(0x206f929a, vertex);
        stage1_t(intersection);
        if (!outside)
            stage1_t(load_textured_slot(0x206f929a));
        return;
    }
    store_textured(0x206f929a, vertex);
    if (!outside)
        stage1_t(vertex);
}

/* 0x206ee1ac, 0x206ee1ea, 0x206ee228, 0x206ee266 */
#define CLOSE_T(name, flag_out, prev, out_test, onto, next) \
static void name(textured_vertex vertex) \
{ \
    mirror_textured(vertex); \
    if ((M8(V(flag_out)) == 1) != (out_test)) \
        next(cross_with_t(vertex, load_textured_slot(prev), onto)); \
}

CLOSE_T(close0_t, 0x206f92e4, 0x206f929a, (int32_t)vertex.x > (int32_t)vertex.depth, onto_x_high_t, stage1_t)
CLOSE_T(close1_t, 0x206f92e3, 0x206f9282, (int32_t)vertex.x < (int32_t)(0u - vertex.depth), onto_x_low_t, stage2_t)
CLOSE_T(close2_t, 0x206f92e5, 0x206f92ca, (int32_t)vertex.y > (int32_t)vertex.depth, onto_y_high_t, stage3_t)
CLOSE_T(close3_t, 0x206f92e2, 0x206f9252, (int32_t)vertex.y < (int32_t)(0u - vertex.depth), onto_y_low_t, emit_t)

/* 0x206ee09a -- close the textured polygon (its first vertex's u and v at
 * 0x206f922f/0x206f9233) and draw it unless GLOBAL +0x2f0 counts past
 * zero. */
static void textured_close(void)
{
    /* RETAIL BUG (kept): G3D-9 -- the unclipped path, taken only with 0x206f90f6 at 2, which G3D never writes. */
    if (M16(V(0x206f90f6)) != 2) {
        close0_t(load_textured(0x206f90e4, 0x206f922f));
        if (first_bit(V(0x206f9237)))
            goto done;
        close1_t(load_textured_slot(0x206f926a));
        if (first_bit(V(0x206f9238)))
            goto done;
        close2_t(load_textured_slot(0x206f92b2));
        if (first_bit(V(0x206f9239)))
            goto done;
        close3_t(load_textured_slot(0x206f923a));
    }
    edi = G;                                    /* 0x206ee160 */
    M32(edi + 0x2f0) -= 1;
    if ((int32_t)M32(edi + 0x2f0) < 0)
        goto done;
    edi = M32(edi + 0x1194);
    edi += 0x80;
#if defined(FS98_RETAIL_ABI)
    eax = IMP1(HG2D, 0x4c, edi);
#else
    ((fs98_hg2d_textured_close)(uintptr_t)M32(HG2D + 0x4c))(edi);
#endif
done:
    eax = G;
    M16(eax + 0x2f4) = 0;
    observe_textured(TEXTURED_CLOSED, 0, 0);
}

/* ---- textured facets: .text+0xf850..+0xfd6d ----------------------------------------- */

/* 0x206f09c6 -- a textured facet's start: GLOBAL +0xc90 from +0xcb6 (its
 * low byte rotated in) out of the map, else 0; the polygon counted. */
static void textured_start(void)
{
    uint32_t keep_esi = esi, keep_ecx = ecx;

    edi = G;
    M16(edi + 0xc90) = 0;
    if (M16(edi + 0xdca) == 0) {
        SET_AX(M16(edi + 0xcb6));
        SET_AL((uint8_t)((AL >> 1) | (AL << 7)));
        SET_AX(AX | M16(edi + 0xcb6));
        M16(edi + 0xc90) = AX;
    }
    polygon_count();
    ecx = keep_ecx, esi = keep_esi;
}

/* Indexed UV offsets add in words before conversion to 16.16. */
struct textured_uv_pair {
    uint32_t u, v;
};

static struct textured_uv_pair textured_uv(uint32_t cursor)
{
    SET_BX(M16(cursor + 2));
    SET_BP(M16(cursor + 4));
    edi = G;
    SET_BX(BX + M16(edi + 0xc96));
    SET_BP(BP + M16(edi + 0xc9e));
    return (struct textured_uv_pair){(uint32_t)BX << 16, (uint32_t)BP << 16};
}

/* 0x206f0a01: the first index scales in a dword. */
static void textured_vertex_first(uint32_t cursor, uint32_t count)
{
    struct textured_uv_pair uv = textured_uv(cursor);

    M32(V(0x206f921f)) = M32(V(0x206f922f)) = uv.u;
    M32(V(0x206f9223)) = M32(V(0x206f9233)) = uv.v;
    eax = (uint32_t)M16(cursor) << 4;
    eax += M32(V(0x206f912a));
    esi = eax;
    for (uint32_t i = 0; i < 6; i++) {
        lods16();
        M16(V(0x206f90c0) + 2 * i) = AX;
        M16(V(0x206f90e4) + 2 * i) = AX;
    }
    if (M16(edi + 0xdca) != 0)
        polygon_first();
    else
        textured_first();
    esi = cursor;
    ecx = count;
}

/* 0x206f0ade: the next index scales in AX before zero-extension. */
static void textured_vertex_next(uint32_t cursor, uint32_t count)
{
    struct textured_uv_pair uv = textured_uv(cursor);

    M32(V(0x206f921f)) = uv.u;
    M32(V(0x206f9223)) = uv.v;
    eax = (uint16_t)(M16(cursor) << 4);
    eax += M32(V(0x206f912a));
    esi = eax;
    for (uint32_t i = 0; i < 6; i++) {
        lods16();
        M16(V(0x206f90c0) + 2 * i) = AX;
    }
    if (M16(edi + 0xdca) != 0)
        polygon_next();
    else
        textured_next();
    esi = cursor;
    ecx = count;
}

/* 0x206f0b78 -- the close: the flat one in the map. */
static void textured_end(void)
{
    edi = G;
    if (M16(edi + 0xdca) != 0) {
        M16(edi + 0xc90) = 0;
        M32(edi + 0x3c0) = 0x6800;
        polygon_close();
        return;
    }
    textured_close();
    edi = G;
    M16(edi + 0xc90) = 0;
}

/* The fast triangle and quad, 0x206f0d6e and 0x206f1277: a textured
 * shape split recursively for its perspective.  Retail passes the shape on
 * the stack -- a depth word, then five dwords a vertex, (x, y, z, u, v)
 * from the top down -- and the routines read it through their frames.
 * Here a shape is an array of vertices, slot 0 at the lowest address: a
 * caller pushes its vertices in turn, so slot 0 is the last pushed.
 *
 * A shape is dropped when every vertex's outcode shares a bit or both
 * ends of its z are behind; drawn through the textured clipper (slots in
 * order) at depth 5, or when its nearest z over its farthest is above
 * the threshold at 0x206f9178 (0.75 from init); otherwise split at its
 * edges' midpoints, kept in .data at 0x206ff8e4.., into four, all made
 * before the first is drawn and drawn last first. */
struct fast_vertex { uint32_t c[5]; };          /* c[4] x .. c[0] v */

/* The fast routines' outcode: five bits by adc, from x, y and z biased by
 * 2^31 and compared unsigned. */
static uint8_t fast_outcode(uint32_t x, uint32_t y, uint32_t z)
{
    uint32_t b = x, c = y, s = z, d, carry;
    uint8_t al = 0;

    d = 0x80000000u - s;
    b += 0x80000000u;
    c += 0x80000000u;
    s -= 1;
    carry = s >= 0x80000000u;                   /* add esi,0x80000000 */
    s += 0x80000000u;
    al = (uint8_t)(al * 2 + carry);
    al = (uint8_t)(al * 2 + (b < d));
    al = (uint8_t)(al * 2 + (s < b));
    al = (uint8_t)(al * 2 + (c < d));
    al = (uint8_t)(al * 2 + (s < c));
    return al;
}

/* (a + b) >> 1 as cdq / add / adc / shrd 1 do it, 64-bit. */
static uint32_t midpoint(uint32_t a, uint32_t b)
{
    int64_t s = (int64_t)(int32_t)a + (int32_t)b;

    return (uint32_t)((uint64_t)s >> 1);
}

static struct fast_vertex mid_vertex(const struct fast_vertex *a, const struct fast_vertex *b,
                                     uint32_t at)
{
    struct fast_vertex m;
    uint32_t i;

    for (i = 0; i < 5; i++) {
        m.c[i] = midpoint(a->c[i], b->c[i]);
        M32(V(at) + 4 * i) = m.c[i];
    }
    return m;
}

/* The draw (0x206f1189 / 0x206f1857): GLOBAL +0xc90 as textured_start()
 * sets it, the polygon counted, and the slots in order through the
 * textured clipper. */
static void fast_draw(const struct fast_vertex *v, uint32_t n)
{
    uint32_t i;

    edi = G;
    SET_AX(M16(edi + 0xcb6));
    SET_AL((uint8_t)((AL >> 1) | (AL << 7)));
    SET_AX(AX | M16(edi + 0xcb6));
    M16(edi + 0xc90) = AX;
    polygon_count();
    for (i = 0; i < n; i++) {
        edx = v[i].c[4];
        ecx = v[i].c[3];
        eax = v[i].c[2];
        esi = v[i].c[1];
        edi = v[i].c[0];
        M32(V(0x206f90c0)) = edx;
        M32(V(0x206f90c4)) = ecx;
        M32(V(0x206f90c8)) = eax;
        M32(V(0x206f921f)) = esi;
        M32(V(0x206f9223)) = edi;
        if (i == 0) {
            M32(V(0x206f90e4)) = edx;
            M32(V(0x206f90e8)) = ecx;
            M32(V(0x206f90ec)) = eax;
            M32(V(0x206f922f)) = esi;
            M32(V(0x206f9233)) = edi;
            textured_first();
        } else {
            textured_next();
        }
    }
    textured_close();
    edi = G;
    M16(edi + 0xc90) = 0;
}

/* 1 when the shape is to be drawn as it is, -1 when dropped, 0 when split. */
static int fast_test(uint16_t depth, const struct fast_vertex *v, uint32_t n)
{
    uint32_t lo, hi, i;

    M16(V(0x206ff948)) = depth;
    if (M16(V(0x206ff948)) > 4)
        return 1;
    M8(V(0x206ff8e0)) = 0xff;
    for (i = 0; i < n; i++)
        M8(V(0x206ff8e0)) &= fast_outcode(v[i].c[4], v[i].c[3], v[i].c[2]);
    if (M8(V(0x206ff8e0)) != 0)
        return -1;
    lo = hi = v[0].c[2];
    for (i = 1; i < n; i++) {
        if ((int32_t)v[i].c[2] < (int32_t)lo)
            lo = v[i].c[2];
        if ((int32_t)v[i].c[2] > (int32_t)hi)
            hi = v[i].c[2];
    }
    if ((int32_t)(hi & lo) < 0)
        return -1;
    if ((int32_t)(hi ^ lo) < 0)
        return 0;
    if (lo == hi)
        return 1;
    if ((uint32_t)(((uint64_t)lo << 32) / hi) > M32(V(0x206f9178)))
        return 1;
    return 0;
}

/* 0x206f0d6e */
static void fast_triangle(uint16_t depth, const struct fast_vertex *v)
{
    struct fast_vertex m02, m01, m12, t[4][3];
    int k = fast_test(depth, v, 3), i;

    if (k < 0)
        return;
    if (k > 0) {
        fast_draw(v, 3);
        return;
    }
    m02 = mid_vertex(&v[0], &v[2], 0x206ff8e4);
    m01 = mid_vertex(&v[0], &v[1], 0x206ff8f8);
    m12 = mid_vertex(&v[1], &v[2], 0x206ff90c);
    /* pushed (v0, m02, m01), (m02, m01, m12), (v2, m02, m12), (v1, m01, m12) */
    t[0][0] = m01, t[0][1] = m02, t[0][2] = v[0];
    t[1][0] = m12, t[1][1] = m01, t[1][2] = m02;
    t[2][0] = m12, t[2][1] = m02, t[2][2] = v[2];
    t[3][0] = m12, t[3][1] = m01, t[3][2] = v[1];
    depth = (uint16_t)(M16(V(0x206ff948)) + 1);
    for (i = 3; i >= 0; i--)
        fast_triangle(depth, t[i]);
}

/* 0x206f1277 */
static void fast_quad(uint16_t depth, const struct fast_vertex *v)
{
    struct fast_vertex m01, m12, m23, m30, c, q[4][4];
    int k = fast_test(depth, v, 4), i;

    if (k < 0)
        return;
    if (k > 0) {
        fast_draw(v, 4);
        return;
    }
    m01 = mid_vertex(&v[0], &v[1], 0x206ff8e4);
    m12 = mid_vertex(&v[2], &v[1], 0x206ff8f8);
    m23 = mid_vertex(&v[3], &v[2], 0x206ff90c);
    m30 = mid_vertex(&v[3], &v[0], 0x206ff920);
    c = mid_vertex(&m30, &m12, 0x206ff934);
    /* pushed (v0, m01, c, m30), (m01, v1, m12, c), (c, m12, v2, m23),
     * (m30, c, m23, v3) */
    q[0][0] = m30, q[0][1] = c, q[0][2] = m01, q[0][3] = v[0];
    q[1][0] = c, q[1][1] = m12, q[1][2] = v[1], q[1][3] = m01;
    q[2][0] = m23, q[2][1] = v[2], q[2][2] = m12, q[2][3] = c;
    q[3][0] = v[3], q[3][1] = m23, q[3][2] = c, q[3][3] = m30;
    depth = (uint16_t)(M16(V(0x206ff948)) + 1);
    for (i = 3; i >= 0; i--)
        fast_quad(depth, q[i]);
}

/* 0x206f0970 / 0x206f091a (and 0x206f0cec / 0x206f0c96): a facet's
 * vertices pushed for the fast routine, each (x, y, z) from its table
 * point and (u, v) as for the general path; the first pushed is the last
 * slot.
 *
 * Retail's 0x60 triangle loop (0x206f0cec) pushes edi once a vertex and
 * never pops it, so the triangle reads a skewed frame, and the 12 bytes
 * left on the stack make its handler return to the first vertex's y as a
 * code address: retail crashes there, every time.  Here that path does
 * what the other three do (0x206f0970, 0x206f091a, 0x206f0c96), a
 * deliberate fix of a crash; docs/modules/g3d.md has the details, and the
 * harness keeps clear of it.
 * RETAIL BUG (fixed, not kept): G3D-11 -- retail's 0x60 triangle pushes edi once a vertex and never pops it;
 * here the triangle is pushed and popped as the other three are. */
static void textured_fast_shape(uint32_t cursor, uint32_t n)
{
    struct fast_vertex v[4];
    uint32_t i;

    TRACE(n == 3 ? 0x206f0970 : 0x206f091a);
    for (i = 0; i < n; i++) {
        uint32_t slot = n - 1 - i;

        eax = M16(cursor);
        eax <<= 4;
        eax += M32(V(0x206f912a));
        edi = eax;
        eax = M32(edi);
        ebx = M32(edi + 4);
        edx = M32(edi + 8);
        v[slot].c[4] = eax;
        v[slot].c[3] = ebx;
        v[slot].c[2] = edx;
        SET_BX(M16(cursor + 2));
        SET_BP(M16(cursor + 4));
        SET_BX(BX + M16(G + 0xc96));
        SET_BP(BP + M16(G + 0xc9e));
        ebx <<= 16;
        ebp <<= 16;
        v[slot].c[1] = ebx;
        v[slot].c[0] = ebp;
        cursor += 6;
        esi = cursor;
    }
    observe_textured(TEXTURED_FAST_DEPTH, 0, 0);
    if (n == 3)
        fast_triangle(0, v);
    else
        fast_quad(0, v);
}

/* The general path's vertices: dec ecx then loop again, so a facet of one
 * vertex walks four billion. */
static void textured_vertices(uint32_t cursor, uint32_t count)
{
    TRACE(0x206f08bf);
    textured_start();
    textured_vertex_first(cursor, count);
    cursor += 6;
    esi = cursor;
    ecx = --count;
    do {
        observe_textured(TEXTURED_LOOP_EDGE, 1, 0);
        textured_vertex_next(cursor, count);
        cursor += 6;
        esi = cursor;
        uint32_t restored = count;
        ecx = --count;
        observe_textured(TEXTURED_LOOP, restored, count != 0);
    } while (count != 0);
    observe_textured(TEXTURED_LOOP_EDGE, 0, 0);
    textured_end();
}

/* The fast path's test (0x206f0886 / 0x206f0c02): with 0x206f90f4 set
 * outside the map GLOBAL +0x12a2 goes to 1, and with +0x12a4 bit 3 clear a
 * triangle or quad takes the fast routine. */
static int textured_fast(uint32_t cursor, uint32_t count)
{
    TRACE(0x206f0886);
    edi = G;
    if (M16(V(0x206f90f4)) != 0 && M16(edi + 0xdca) == 0) {
        M16(edi + 0x12a2) = 1;
        if (!(M32(edi + 0x12a4) & 8) && (count == 3 || count == 4)) {
            observe_textured(TEXTURED_ROUTE, count, 0);
            textured_fast_shape(cursor, count);
            return 1;
        }
    }
    observe_textured(TEXTURED_ROUTE, 0, 0);
    return 0;
}

static void textured_off(void)
{
    edi = G;
    M16(edi + 0xc90) = 0;
    M16(edi + 0x12a2) = 0;
    M8(V(0x206f9125)) = 0;
    M16(V(0x206f90f4)) = 0;
}

/* 0x206f0850 -- 0x20, a textured facet (plane, then index, u, v per
 * vertex). */
static void op_textured_facet(void)
{
    uint32_t count;

    edi = G;
    esi += 2;
    lods16();
    eax = AX;
    count = eax;
    plane_facing();
    if (!sf) {
        edi = G;
        if (M16(edi + 0xcb6) == 0) {
            shade();
            shade_colour();
        }
        uint32_t cursor = esi + 0xa;

        esi = cursor;
        ecx = count;
        if (!textured_fast(cursor, count))
            textured_vertices(cursor, count);
    }
    {
        uint32_t p = (uint32_t)(uint16_t)count * 6;   /* 0x206f08dc */

        SET_BX(6);
        SET_AX(p);
        SET_DX(p >> 16);
        SET_AX(AX + 0xe);
        eax = AX;
        M32(V(0x206f9126)) += eax;
    }
    textured_off();
}

/* 0x206f0bb7 -- 0x60, a textured face (point and normal). */
static void op_textured_face(void)
{
    uint32_t count;

    edi = G;
    esi += 2;
    lods16();
    eax = AX;
    count = eax;
    face_facing();
    if (sf) {
        edi = G;
        if (M16(edi + 0xcb6) == 0 && M16(edi + 0xdca) == 0) {
            esi += 6;
            shade();
            shade_colour();
            esi -= 6;
        }
        uint32_t cursor = esi + 0xc;

        esi = cursor;
        ecx = count;
        if (!textured_fast(cursor, count))
            textured_vertices(cursor, count);
    }
    {
        uint32_t p = (uint32_t)(uint16_t)count * 6;   /* 0x206f0c58 */

        SET_BX(6);
        SET_AX(p);
        SET_DX(p >> 16);
        SET_AX(AX + 0x10);
        eax = AX;
        M32(V(0x206f9126)) += eax;
    }
    textured_off();
}


/* ---- the shaded textured clipper: .text+0xd2b0..+0xdfd7 ----------------------------- */

struct st_vertex {
    union {
        struct { uint32_t shade, v, u, depth, y, x; };
        uint32_t c[6];
    };
};

static struct st_vertex load_st(uint32_t slot, uint32_t uv, uint32_t shade)
{
    return (struct st_vertex){.x = M32(V(slot)), .y = M32(V(slot + 4)),
                              .depth = M32(V(slot + 8)), .u = M32(V(uv)),
                              .v = M32(V(uv + 4)), .shade = M32(V(shade))};
}

static struct st_vertex load_st_slot(uint32_t slot)
{
    return load_st(slot, slot + 0xc, slot + 0x14);
}

static void store_st(uint32_t slot, struct st_vertex vertex)
{
    M32(V(slot)) = vertex.x;
    M32(V(slot + 4)) = vertex.y;
    M32(V(slot + 8)) = vertex.depth;
    M32(V(slot + 0xc)) = vertex.u;
    M32(V(slot + 0x10)) = vertex.v;
    M32(V(slot + 0x14)) = vertex.shade;
}

static void mirror_st(struct st_vertex vertex)
{
    edx = vertex.x;
    ecx = vertex.y;
    eax = vertex.depth;
    esi = 0u - vertex.depth;
    ebx = vertex.u;
    ebp = vertex.v;
    edi = vertex.shade;
}

/* Optional observation points used by the directed PE32 harness. */
enum {
    ST_QUOTIENT = 1, ST_RESTORED, ST_INTERSECTION, ST_SUBMIT,
    ST_CLOSE_INPUT, ST_CLOSED, ST_LOOP, ST_LOOP_EDGE, ST_ROUTE,
    ST_FAST_DEPTH, ST_PC
};

void (*g3d_st_observer)(uint32_t, uint32_t, uint32_t) __asm__("_g3dstcb");

static void observe_st(uint32_t event, uint32_t first, uint32_t second)
{
    if (g3d_st_observer)
        g3d_st_observer(event, first, second);
}

/* 0x206ee2b0: the host-repaired signed divide and the high dword
 * of each doubled signed product. Keep both fractions for later planes. */
static struct st_vertex crossing_st(struct st_vertex current, struct st_vertex previous,
                                         uint32_t numerator, uint32_t denominator)
{
    uint32_t remainder;
    uint32_t quotient = fs98_idiv32(sar32(numerator, 1), numerator << 31,
                                    denominator, &remainder);

    eax = ebp = quotient;
    edx = remainder;
    observe_st(ST_QUOTIENT, numerator, denominator);
    current.u += shaded_step(quotient, previous.u - current.u);
    M32(V(0x206f921f)) = current.u;
    current.v += shaded_step(quotient, previous.v - current.v);
    M32(V(0x206f9223)) = current.v;
    current.shade += shaded_step(quotient, previous.shade - current.shade);
    M32(V(0x206f9213)) = current.shade;
    current.x += shaded_step(quotient, previous.x - current.x);
    current.y += shaded_step(quotient, previous.y - current.y);
    current.depth += shaded_step(quotient, previous.depth - current.depth);
    return current;
}

/* 0x206ee325, 0x206ee36b, 0x206ee3af, 0x206ee3f5 */
#define ONTO_ST(name, axis, other, other_slot, axis_slot, low) \
static struct st_vertex name(struct st_vertex current, struct st_vertex previous) \
{ \
    uint32_t first = low ? current.axis : previous.axis; \
    uint32_t second = low ? previous.axis : current.axis; \
    uint32_t numerator = low ? current.depth + current.axis : current.depth - current.axis; \
    uint32_t denominator = first + current.depth - second - previous.depth; \
    ebx = denominator; \
    ecx = previous.other; \
    esi = current.other; \
    struct st_vertex intersection = crossing_st(current, previous, numerator, denominator); \
    M32(V(0x206f90c8)) = intersection.depth; \
    M32(V(other_slot)) = intersection.other; \
    intersection.axis = low ? 0u - intersection.depth : intersection.depth; \
    M32(V(axis_slot)) = intersection.axis; \
    return intersection; \
}

ONTO_ST(onto_y_low_st, y, x, 0x206f90c0, 0x206f90c4, 1)
ONTO_ST(onto_y_high_st, y, x, 0x206f90c0, 0x206f90c4, 0)
ONTO_ST(onto_x_low_st, x, y, 0x206f90c4, 0x206f90c0, 1)
ONTO_ST(onto_x_high_st, x, y, 0x206f90c4, 0x206f90c0, 0)

static void stage1_st(struct st_vertex vertex);
static void stage2_st(struct st_vertex vertex);
static void stage3_st(struct st_vertex vertex);
static void emit_st(struct st_vertex vertex);

/* 0x206eeb8f: mirror the submitted vertex before the retail bridge.
 * The bridge can re-enter G3D, so leave its model writes in place. */
static void emit_raw_st(struct st_vertex vertex)
{
    eax = vertex.depth;
    ecx = vertex.y;
    edx = vertex.x;
    ebx = vertex.u + M32(G + 0xc94);
    ebp = vertex.v + M32(G + 0xc9c);
    edi = vertex.shade;
    esi = M32(G + 0x1194);
    observe_st(ST_SUBMIT, 0, 0);
#if defined(FS98_RETAIL_ABI)
    eax = import_call(M32(HG2D + 0x50),
                      (const uint32_t[]){esi, edx, ecx, eax, ebx, ebp, edi}, 7, HG2D);
#else
    ((fs98_hg2d_shaded_textured_vertex)(uintptr_t)M32(HG2D + 0x50))(
        esi, edx, ecx, eax, ebx, ebp, edi);
#endif
}

static void emit_st(struct st_vertex vertex)
{
    uint32_t magnitude;

    if (vertex.depth == 0) {
        vertex.depth = 0x10000;
        vertex.x = 0;
        vertex.y = 0;
    } else {
        vertex.x = clamp_shaded_axis(vertex.x, vertex.depth, &magnitude);
        vertex.y = clamp_shaded_axis(vertex.y, vertex.depth, &magnitude);
    }
    emit_raw_st(vertex);
}

/* 0x206ee590 / 0x206ee52a / 0x206ee4c4: a stage's first vertex. */
static void first2_st(struct st_vertex vertex)
{
    store_st(0x206f923a, vertex);
    store_st(0x206f9252, vertex);
    M8(V(0x206f92e2)) = 0;
    if ((int32_t)vertex.y < (int32_t)(0u - vertex.depth)) {
        M8(V(0x206f92e2)) = 1;
        return;
    }
    emit_st(vertex);
}

static void first1_st(struct st_vertex vertex)
{
    store_st(0x206f92b2, vertex);
    store_st(0x206f92ca, vertex);
    M8(V(0x206f92e5)) = 0;
    if ((int32_t)vertex.y > (int32_t)vertex.depth) {
        M8(V(0x206f92e5)) = 1;
        return;
    }
    M8(V(0x206f9239)) = 0;
    first2_st(vertex);
}

static void first0_st(struct st_vertex vertex)
{
    store_st(0x206f926a, vertex);
    store_st(0x206f9282, vertex);
    M8(V(0x206f92e3)) = 0;
    if ((int32_t)vertex.x < (int32_t)(0u - vertex.depth)) {
        M8(V(0x206f92e3)) = 1;
        return;
    }
    M8(V(0x206f9238)) = 0;
    first1_st(vertex);
}

/* 0x206ee439 -- the shaded-textured polygon's first vertex. */
static void st_first(struct st_vertex vertex)
{
    SET_AL(1);
    M8(V(0x206f9237)) = AL;
    M8(V(0x206f9238)) = AL;
    M8(V(0x206f9239)) = AL;

    mirror_st(vertex);
    /* RETAIL BUG (kept): G3D-9 -- the unclipped path, taken only with 0x206f90f6 at 2, which G3D never writes. */
    if (M16(V(0x206f90f6)) == 2) {
        emit_raw_st(vertex);
        return;
    }
    store_st(0x206f929a, vertex);
    M8(V(0x206f92e4)) = 0;
    if ((int32_t)vertex.x > (int32_t)vertex.depth) {
        M8(V(0x206f92e4)) = 1;
        return;
    }
    M8(V(0x206f9237)) = 0;
    first0_st(vertex);
}

/* 0x206eebd1, 0x206eec44, 0x206eecb7, 0x206eed2a */
static struct st_vertex cross_with_st(struct st_vertex current, struct st_vertex previous,
                                  struct st_vertex (*onto)(struct st_vertex, struct st_vertex))
{
    M32(V(0x206f90c0)) = current.x;
    M32(V(0x206f90c4)) = current.y;
    M32(V(0x206f90c8)) = current.depth;
    M32(V(0x206f921f)) = current.u;
    M32(V(0x206f9223)) = current.v;
    M32(V(0x206f9213)) = current.shade;
    M32(V(0x206f90cc)) = previous.x;
    M32(V(0x206f90d0)) = previous.y;
    M32(V(0x206f90d4)) = previous.depth;
    M32(V(0x206f9227)) = previous.u;
    M32(V(0x206f922b)) = previous.v;
    M32(V(0x206f9217)) = previous.shade;
    struct st_vertex intersection = onto(current, previous);

    mirror_st(current);
    observe_st(ST_RESTORED, 0, 0);
    return intersection;
}

static struct st_vertex st_intersection(struct st_vertex intersection)
{
    mirror_st(intersection);
    observe_st(ST_INTERSECTION, 0, 0);
    return intersection;
}

#define STAGE_ST(name, flag_first, first, flag_out, prev, out_test, onto, next) \
static void name(struct st_vertex vertex) \
{ \
    mirror_st(vertex); \
    if (first_bit(V(flag_first))) { \
        first(vertex); \
        return; \
    } \
    int was_outside = M8(V(flag_out)) == 1; \
    int outside = (out_test); \
    if (outside != was_outside) { \
        M8(V(flag_out)) = outside; \
        struct st_vertex intersection = cross_with_st(vertex, load_st_slot(prev), onto); \
        store_st(prev, vertex); \
        next(st_intersection(intersection)); \
        if (!outside) \
            next(load_st_slot(prev)); \
        return; \
    } \
    store_st(prev, vertex); \
    if (!outside) \
        next(vertex); \
}

/* 0x206ee761, 0x206ee8aa, 0x206ee9f3 */
STAGE_ST(stage1_st, 0x206f9237, first0_st, 0x206f92e3, 0x206f9282,
        (int32_t)vertex.x < (int32_t)(0u - vertex.depth), onto_x_low_st, stage2_st)
STAGE_ST(stage2_st, 0x206f9238, first1_st, 0x206f92e5, 0x206f92ca,
        (int32_t)vertex.y > (int32_t)vertex.depth, onto_y_high_st, stage3_st)
STAGE_ST(stage3_st, 0x206f9239, first2_st, 0x206f92e2, 0x206f9252,
        (int32_t)vertex.y < (int32_t)(0u - vertex.depth), onto_y_low_st, emit_st)

/* 0x206ee5ef -- the shaded-textured polygon's next vertex. */
static void st_next(struct st_vertex vertex)
{
    int was_outside = M8(V(0x206f92e4)) == 1;
    int outside = (int32_t)vertex.x > (int32_t)vertex.depth;

    mirror_st(vertex);
    /* RETAIL BUG (kept): G3D-9 -- the unclipped path, taken only with 0x206f90f6 at 2, which G3D never writes. */
    if (M16(V(0x206f90f6)) == 2) {
        emit_raw_st(vertex);
        return;
    }
    if (outside != was_outside) {
        M8(V(0x206f92e4)) = outside;
        struct st_vertex intersection = cross_with_st(vertex, load_st_slot(0x206f929a),
                                                  onto_x_high_st);
        store_st(0x206f929a, vertex);
        stage1_st(st_intersection(intersection));
        if (!outside)
            stage1_st(load_st_slot(0x206f929a));
        return;
    }
    store_st(0x206f929a, vertex);
    if (!outside)
        stage1_st(vertex);
}

/* 0x206eeec7, 0x206eef0b, 0x206eef4f, 0x206eef93 */
#define CLOSE_ST(name, flag_out, prev, out_test, onto, next) \
static void name(struct st_vertex vertex) \
{ \
    mirror_st(vertex); \
    if ((M8(V(flag_out)) == 1) != (out_test)) \
        next(st_intersection(cross_with_st(vertex, load_st_slot(prev), onto))); \
}

CLOSE_ST(close0_st, 0x206f92e4, 0x206f929a, (int32_t)vertex.x > (int32_t)vertex.depth, onto_x_high_st, stage1_st)
CLOSE_ST(close1_st, 0x206f92e3, 0x206f9282, (int32_t)vertex.x < (int32_t)(0u - vertex.depth), onto_x_low_st, stage2_st)
CLOSE_ST(close2_st, 0x206f92e5, 0x206f92ca, (int32_t)vertex.y > (int32_t)vertex.depth, onto_y_high_st, stage3_st)
CLOSE_ST(close3_st, 0x206f92e2, 0x206f9252, (int32_t)vertex.y < (int32_t)(0u - vertex.depth), onto_y_low_st, emit_st)

/* 0x206eed9d -- close the shaded-textured polygon. The first vertex lives in the image,
 * with U/V at 0x206f922f/0x206f9233 and shade at 0x206f921b. */
static void st_close(void)
{
    /* RETAIL BUG (kept): G3D-9 -- the unclipped path, taken only with 0x206f90f6 at 2, which G3D never writes. */
    if (M16(V(0x206f90f6)) != 2) {
        close0_st(load_st(0x206f90e4, 0x206f922f, 0x206f921b));
        if (first_bit(V(0x206f9237)))
            goto done;
        close1_st(load_st_slot(0x206f926a));
        if (first_bit(V(0x206f9238)))
            goto done;
        close2_st(load_st_slot(0x206f92b2));
        if (first_bit(V(0x206f9239)))
            goto done;
        close3_st(load_st_slot(0x206f923a));
    }
    edi = G;                                    /* 0x206eee7b */
    M32(edi + 0x2f0) -= 1;
    if ((int32_t)M32(edi + 0x2f0) < 0)
        goto done;
    edi = M32(edi + 0x1194);
    edi += 0x80;
    observe_st(ST_CLOSE_INPUT, 0, 0);
#if defined(FS98_RETAIL_ABI)
    eax = IMP1(HG2D, 0x54, edi);
#else
    ((fs98_hg2d_shaded_textured_close)(uintptr_t)M32(HG2D + 0x54))(edi);
#endif
done:
    eax = G;
    M16(eax + 0x2f4) = 0;
    observe_st(ST_CLOSED, 0, 0);
}

/* ---- shaded textured facets: .text+0xb310..+0xbf0c ---------------------------------- */

/* A vertex (index, u, v at esi) with its table point's shade, the high
 * half of the point's +0xc, to 0x206f9213.  Unlike 0x20's, u and v are
 * kept as they are, 16.16 (the emit adds GLOBAL +0xc94/+0xc9c); in the map
 * the flat clipper draws it. */
static struct textured_uv_pair st_uv(uint32_t cursor)
{
    SET_BX(M16(cursor + 2));
    SET_BP(M16(cursor + 4));
    return (struct textured_uv_pair){(uint32_t)BX << 16, (uint32_t)BP << 16};
}

/* 0x206ec7a8 -- the first index scales in a dword. */
static void st_vertex_first(uint32_t cursor, uint32_t count)
{
    struct textured_uv_pair uv = st_uv(cursor);

    M32(V(0x206f921f)) = uv.u;
    M32(V(0x206f9223)) = uv.v;
    M32(V(0x206f922f)) = uv.u;
    M32(V(0x206f9233)) = uv.v;
    esi = ((uint32_t)M16(cursor) << 4) + M32(V(0x206f912a));
    for (uint32_t i = 0; i < 6; i++) {
        lods16();
        M16(V(0x206f90c0) + 2 * i) = AX;
        M16(V(0x206f90e4) + 2 * i) = AX;
    }
    lods32();
    SET_AX(0);
    M32(V(0x206f9213)) = eax;
    M32(V(0x206f921b)) = eax;
    edi = G;
    if (M16(edi + 0xdca) != 0)
        polygon_first();
    else
        st_first(load_st(0x206f90c0, 0x206f921f, 0x206f9213));
    esi = cursor;
    ecx = count;
}

/* 0x206ec885 -- the next index scales in AX before zero-extension. */
static void st_vertex_next(uint32_t cursor, uint32_t count)
{
    struct textured_uv_pair uv = st_uv(cursor);

    M32(V(0x206f921f)) = uv.u;
    M32(V(0x206f9223)) = uv.v;
    esi = (uint16_t)(M16(cursor) << 4) + M32(V(0x206f912a));
    for (uint32_t i = 0; i < 6; i++) {
        lods16();
        M16(V(0x206f90c0) + 2 * i) = AX;
    }
    lods32();
    SET_AX(0);
    M32(V(0x206f9213)) = eax;
    edi = G;
    if (M16(edi + 0xdca) != 0)
        polygon_next();
    else
        st_next(load_st(0x206f90c0, 0x206f921f, 0x206f9213));
    esi = cursor;
    ecx = count;
}

/* 0x206ec91a -- the close: the flat one in the map. */
static void st_end(void)
{
    edi = G;
    if (M16(edi + 0xdca) != 0) {
        M16(edi + 0xc90) = 0;
        M32(edi + 0x3c0) = 0x6800;
        polygon_close();
        return;
    }
    st_close();
    edi = G;
    M16(edi + 0xc90) = 0;
}

/* The fast triangle and quad, 0x206ec959 and 0x206ecf0d, as 0x20's
 * (0x206f0d6e, 0x206f1277) with six dwords a vertex, (x, y, z, u, v,
 * shade) from the top down, their own depth and outcode (0x206ff858,
 * 0x206ff85a) and midpoints (0x206ff7e0..), and the draw through the
 * shaded textured clipper.  The draw reads GLOBAL +0xcb6 through the edi it
 * came in with, before loading GLOBAL's address: G from both handlers, and
 * G after any draw. */
static struct st_vertex st_mid(const struct st_vertex *a, const struct st_vertex *b, uint32_t at)
{
    struct st_vertex m;
    uint32_t i;

    for (i = 0; i < 6; i++) {
        m.c[i] = midpoint(a->c[i], b->c[i]);
        M32(V(at) + 4 * i) = m.c[i];
    }
    return m;
}

/* 0x206ecdfe / 0x206ed5c2 */
static void st_fast_draw(const struct st_vertex *v, uint32_t n)
{
    uint32_t i;

    SET_AX(M16(G + 0xcb6));
    SET_AL((uint8_t)((AL >> 1) | (AL << 7)));
    SET_AX(AX | M16(G + 0xcb6));
    edi = G;
    M16(edi + 0xc90) = AX;
    polygon_count();
    for (i = 0; i < n; i++) {
        M32(V(0x206f90c0)) = v[i].x;
        M32(V(0x206f90c4)) = v[i].y;
        M32(V(0x206f90c8)) = v[i].depth;
        M32(V(0x206f921f)) = v[i].u;
        M32(V(0x206f9223)) = v[i].v;
        M32(V(0x206f9213)) = v[i].shade;
        if (i == 0) {
            M32(V(0x206f90e4)) = v[i].x;
            M32(V(0x206f90e8)) = v[i].y;
            M32(V(0x206f90ec)) = v[i].depth;
            M32(V(0x206f922f)) = v[i].u;
            M32(V(0x206f9233)) = v[i].v;
            M32(V(0x206f921b)) = v[i].shade;
            st_first(v[i]);
        } else {
            st_next(v[i]);
        }
    }
    st_close();
    edi = G;
    M16(edi + 0xc90) = 0;
}

/* 1 when the shape is to be drawn as it is, -1 when dropped, 0 when split. */
static int st_fast_test(uint16_t depth, const struct st_vertex *v, uint32_t n)
{
    uint32_t lo, hi, i;

    M16(V(0x206ff858)) = depth;
    if (M16(V(0x206ff858)) > 4)
        return 1;
    M8(V(0x206ff85a)) = 0xff;
    for (i = 0; i < n; i++)
        M8(V(0x206ff85a)) &= fast_outcode(v[i].c[5], v[i].c[4], v[i].c[3]);
    if (M8(V(0x206ff85a)) != 0)
        return -1;
    lo = hi = v[0].c[3];
    for (i = 1; i < n; i++) {
        if ((int32_t)v[i].c[3] < (int32_t)lo)
            lo = v[i].c[3];
        if ((int32_t)v[i].c[3] > (int32_t)hi)
            hi = v[i].c[3];
    }
    if ((int32_t)(hi & lo) < 0)
        return -1;
    if ((int32_t)(hi ^ lo) < 0)
        return 0;
    if (lo == hi)
        return 1;
    if ((uint32_t)(((uint64_t)lo << 32) / hi) > M32(V(0x206f9178)))
        return 1;
    return 0;
}

/* 0x206ec959 */
static void st_fast_triangle(uint16_t depth, const struct st_vertex *v)
{
    struct st_vertex m02, m01, m12, t[4][3];
    int k = st_fast_test(depth, v, 3), i;

    if (k < 0)
        return;
    if (k > 0) {
        st_fast_draw(v, 3);
        return;
    }
    m02 = st_mid(&v[0], &v[2], 0x206ff7e0);
    m01 = st_mid(&v[0], &v[1], 0x206ff7f8);
    m12 = st_mid(&v[1], &v[2], 0x206ff810);
    /* pushed (v0, m02, m01), (m02, m01, m12), (v2, m02, m12), (v1, m01, m12) */
    t[0][0] = m01, t[0][1] = m02, t[0][2] = v[0];
    t[1][0] = m12, t[1][1] = m01, t[1][2] = m02;
    t[2][0] = m12, t[2][1] = m02, t[2][2] = v[2];
    t[3][0] = m12, t[3][1] = m01, t[3][2] = v[1];
    depth = (uint16_t)(M16(V(0x206ff858)) + 1);
    for (i = 3; i >= 0; i--)
        st_fast_triangle(depth, t[i]);
}

/* 0x206ecf0d */
static void st_fast_quad(uint16_t depth, const struct st_vertex *v)
{
    struct st_vertex m01, m12, m23, m30, c, q[4][4];
    int k = st_fast_test(depth, v, 4), i;

    if (k < 0)
        return;
    if (k > 0) {
        st_fast_draw(v, 4);
        return;
    }
    m01 = st_mid(&v[0], &v[1], 0x206ff7e0);
    m12 = st_mid(&v[2], &v[1], 0x206ff7f8);
    m23 = st_mid(&v[3], &v[2], 0x206ff810);
    m30 = st_mid(&v[3], &v[0], 0x206ff828);
    c = st_mid(&m30, &m12, 0x206ff840);
    /* pushed (v0, m01, c, m30), (m01, v1, m12, c), (c, m12, v2, m23),
     * (m30, c, m23, v3) */
    q[0][0] = m30, q[0][1] = c, q[0][2] = m01, q[0][3] = v[0];
    q[1][0] = c, q[1][1] = m12, q[1][2] = v[1], q[1][3] = m01;
    q[2][0] = m23, q[2][1] = v[2], q[2][2] = m12, q[2][3] = c;
    q[3][0] = v[3], q[3][1] = m23, q[3][2] = c, q[3][3] = m30;
    depth = (uint16_t)(M16(V(0x206ff858)) + 1);
    for (i = 3; i >= 0; i--)
        st_fast_quad(depth, q[i]);
}

/* 0x206ec3e1 / 0x206ec47c (and 0x206ec60b / 0x206ec6a6): the vertices
 * pushed for the fast routine, each (x, y, z) from its table point, u and
 * v as words to 16.16, and the shade from the point's +0xc; the first
 * pushed is the last slot.
 *
 * Retail's 0x7b quad (0x206ec75e) pushes its depth as a dword (push 0)
 * where the other three push a word, and frees 0x62 bytes after: the quad
 * reads every vertex two bytes off, and the two bytes left on the stack
 * make its handler pop the count from the wrong place and return into the
 * middle of an address: retail crashes there, every time.  Here it pushes
 * a word as the rest do, a deliberate fix of a crash; docs/modules/g3d.md
 * has the details, and the harness keeps clear of it.
 * RETAIL BUG (fixed, not kept): G3D-12 -- retail's 0x7b quad pushes its depth as a dword; here a word. */
static void st_fast_shape(uint32_t cursor, uint32_t n)
{
    struct st_vertex v[4];
    uint32_t i;

    for (i = 0; i < n; i++) {
        uint32_t slot = n - 1 - i;

        ebx = M16(cursor);
        ebx <<= 4;
        ebx += M32(V(0x206f912a));
        v[slot].c[5] = M32(ebx);
        v[slot].c[4] = M32(ebx + 4);
        v[slot].c[3] = M32(ebx + 8);
        SET_AX(M16(cursor + 2));
        SET_DX(M16(cursor + 4));
        eax <<= 16;
        edx <<= 16;
        v[slot].c[2] = eax;
        v[slot].c[1] = edx;
        eax = M32(ebx + 0xc);
        SET_AX(0);
        v[slot].c[0] = eax;
        esi = (cursor += 6);
    }
    observe_st(ST_FAST_DEPTH, 0, 0);
    if (n == 3)
        st_fast_triangle(0, v);
    else
        st_fast_quad(0, v);
}

/* The general path's vertices: dec ecx then loop again, so a facet of one
 * vertex walks four billion. */
static void st_vertices(uint32_t cursor, uint32_t count)
{
    textured_start();                           /* 0x206ec76d, the same */
    st_vertex_first(cursor, count);
    esi = (cursor += 6);
    ecx = --count;
    do {
        observe_st(ST_LOOP_EDGE, 1, 0);
        st_vertex_next(cursor, count);
        esi = (cursor += 6);
        uint32_t restored = count;
        ecx = --count;
        observe_st(ST_LOOP, restored, count != 0);
    } while (count != 0);
    observe_st(ST_LOOP_EDGE, 0, 0);
    st_end();
}

static int st_fast(uint32_t cursor, uint32_t count)
{
    if (M16(V(0x206f90f4)) != 0 && M16(edi + 0xdca) == 0) {
        M16(edi + 0x12a2) = 1;
        if (!(M32(edi + 0x12a4) & 8u) && (count == 3 || count == 4)) {
            observe_st(ST_ROUTE, count, 0);
            st_fast_shape(cursor, count);
            return 1;
        }
    }
    observe_st(ST_ROUTE, 0, 0);
    return 0;
}

/* 0x206ec310 -- 0x7a, a shaded textured facet (plane, then index, u, v per
 * vertex, the shade from each table point). */
static void op_st_facet(void)
{
    uint32_t count;

    edi = G;
    esi += 2;
    lods16();
    eax = AX;
    count = eax;
    plane_facing();
    if (!sf) {
        edi = G;
        if (M16(edi + 0xcb6) == 0) {
            shade();
            shade_colour();
        }
        uint32_t cursor = esi + 0xa;

        esi = cursor;
        ecx = count;
        edi = G;
        if (!st_fast(cursor, count))
            st_vertices(cursor, count);
    }
    {
        uint32_t p = (uint32_t)(uint16_t)count * 6;   /* 0x206ec3a4 */

        SET_BX(6);
        SET_AX(p);
        SET_DX(p >> 16);
        eax = (uint32_t)AX + 0xe;
        M32(V(0x206f9126)) += eax;
        observe_st(ST_PC, 0, 0);
    }
    textured_off();
}

/* 0x206ec545 -- 0x7b, a shaded textured face (point and normal). */
static void op_st_face(void)
{
    uint32_t count;

    esi += 2;
    lods16();
    eax = AX;
    count = eax;
    face_facing();
    if (sf) {
        esi += 6;
        edi = G;
        if (M16(edi + 0xcb6) == 0) {
            shade();
            shade_colour();
        }
        uint32_t cursor = esi + 6;

        esi = cursor;
        ecx = count;
        if (!st_fast(cursor, count))
            st_vertices(cursor, count);
    }
    {
        uint32_t p = (uint32_t)(uint16_t)count * 6;   /* 0x206ec5ce */

        SET_BX(6);
        SET_AX(p);
        SET_DX(p >> 16);
        eax = (uint32_t)AX + 0x10;
        M32(V(0x206f9126)) += eax;
        observe_st(ST_PC, 0, 0);
    }
    textured_off();
}


/* 0x206e8a47 -- 0x2d, a line colour as three bytes: GLOBAL +0x3c0 0xe000,
 * the bytes to +0xcca..+0xccc, and the shade for no light. */
static void op_line_rgb(void)
{
    uint32_t globals = G;
    uint32_t operand = esi + 2;

    M32(globals + 0x3c0) = 0xe000;
    M8(globals + 0xcca) = M8(operand);
    M8(globals + 0xccb) = M8(operand + 1);
    M8(globals + 0xccc) = M8(operand + 2);
    shade_colour_core(0);
    M32(PROGRAM_PC) += 6;
}

/* 0x206e8a82 -- 0x2e, the same for GLOBAL +0x2ec, but each byte read into
 * al and ah stored: the handler's own address's second byte (0x8a), three
 * times. */
static void op_surface_rgb(void)
{
    uint32_t globals = G;
    uint32_t operand = esi + 2;
    /* RETAIL BUG (kept): G3D-18 -- read each byte, but store dispatch AH. */
    uint8_t dispatch_byte = AH;

    M32(globals + 0x2ec) = 0xe000;
    SET_AL(M8(operand));
    M8(globals + 0xcc4) = dispatch_byte;
    SET_AL(M8(operand + 1));
    M8(globals + 0xcc5) = dispatch_byte;
    SET_AL(M8(operand + 2));
    M8(globals + 0xcc6) = dispatch_byte;
    M32(PROGRAM_PC) += 6;
}

/* 0x206e8c22 -- 0x84, a normal's shade to GLOBAL +0xcc8 and +0xcc2. */
static void op_shade_normal(void)
{
    uint32_t normal = esi + 2;

    esi = normal;
    uint16_t light = shade_core(normal);
    uint16_t shade = shade_colour_core(light);
    uint32_t globals = G;

    M16(globals + 0xcc8) = shade;
    M16(globals + 0xcc2) = shade;
    M32(PROGRAM_PC) += 8;
}

/* 0x206f0d41 -- 0x68, a normal's shade, inverted, as a texture row: its
 * high byte's top three bits to GLOBAL +0xc96. */
static void op_shade_texture(void)
{
    uint32_t normal = esi + 2;

    esi = normal;
    uint16_t light = shade_core(normal);
    uint16_t shade = shade_colour_core(light);
    uint32_t globals = G;

    M16(globals + 0xc96) = ((uint16_t)~shade >> 8) & 0xe0u;
    M32(PROGRAM_PC) += 8;
}


/* 0x206e4129 -- 0x1e, a colour word to GLOBAL +0xca0: its low byte in the
 * high one through HG2D +0x88 and back (0 as it is). */
static void op_colour_word(void)
{
    uint32_t globals = G;
    uint32_t operand = esi + 2;
    uint16_t colour = M16(operand);

    if (colour != 0) {
        HG2D_COLOUR((uint16_t)(colour << 8), V(0x206fd6c4));
        uint32_t mapped = M32(V(0x206fd6c4));

        colour = (uint16_t)mapped >> 8;
    }
    M16(globals + 0xca0) = colour;
    M32(PROGRAM_PC) = operand + 2;
}

/* 0x206e4373 -- 0x56, a level of detail: unless the view block's +0x10 is
 * 1, its +0x14 less two (one from 0), modulo 4, plus 1; kept with the
 * counter past the operand in GLOBAL +0x1169/+0x1164 when not below the
 * one there (signed bytes).  On by the operand either way. */
static void op_detail(void)
{
    uint32_t operand = esi + 2;
    uint32_t delta = (uint32_t)(int32_t)(int16_t)M16(operand);
    uint32_t globals = G;
    uint32_t view = M32(globals + 0x1198);

    if (M32(view + 0x10) != 1) {
        uint32_t level = M32(view + 0x14) - 1;

        if ((int32_t)level >= 0)
            --level;
        level = (level & 3) + 1;
        if ((int8_t)level >= (int8_t)M8(globals + 0x1169)) {
            M32(globals + 0x1164) = operand + 2;
            M8(globals + 0x1169) = (uint8_t)level;
        }
    }
    M32(PROGRAM_PC) += delta;
}

/* 0x206f1ee8 -- the view's scale word bx (its one's complement magnitude)
 * times the operand ax, times GLOBAL +0x2b0, times 4, over GLOBAL +0xd4c
 * (a dword idiv, which the host repairs); dx the quotient's high half. */
struct apparent_size_result {
    uint32_t quotient;
    uint32_t remainder;
    uint32_t low_product;
    uint32_t globals;
};

static struct apparent_size_result size_quotient(uint16_t scale, uint16_t operand)
{
    uint16_t magnitude = (int16_t)scale < 0 ? (uint16_t)~scale : scale;
    uint32_t product = (uint32_t)magnitude * operand;
    uint32_t globals = G;
    uint32_t low_product = (uint32_t)(uint16_t)product * M16(globals + 0x2b0);
    uint32_t high_product = (product >> 16) * M16(globals + 0x2b0);
    uint32_t numerator = (low_product + (high_product << 16)) << 2;
    uint32_t divisor = M32(globals + 0xd4c);
    uint32_t remainder;
    uint32_t quotient = fs98_idiv32(0u - (numerator >> 31), numerator, divisor, &remainder);

    return (struct apparent_size_result){quotient, remainder, low_product, globals};
}

/* 0x206f1e73 / 0x206f1eae -- 0x5f and 0x6d, on to the target when the
 * operand at the view's scale (+8, y's, for 0x5f; +0, x's, for 0x6d) is
 * below the threshold word; past the instruction otherwise. */
static void size_jump(uint32_t axis)
{
    uint32_t opcode_pc = esi;
    uint32_t target = opcode_pc + (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);
    uint16_t operand = M16(opcode_pc + 4);
    uint32_t globals = G;
    uint32_t view = M32(globals + 0x1198);
    uint16_t scale = M16(view + axis);
    uint32_t quotient = size_quotient(scale, operand).quotient;

    if ((quotient >> 16) == 0 && (uint16_t)quotient < M16(opcode_pc + 6))
        M32(PROGRAM_PC) = target;
    else
        M32(PROGRAM_PC) = opcode_pc + 8;
}

static void op_size_jump_y(void) { size_jump(8); }
static void op_size_jump_x(void) { size_jump(0); }


/* 0x206e5384 -- 0x55: with the view's +0x14 0 and its word +0x56 0, or
 * both 1, 0x206fd724 clear and GLOBAL +0x366 set, the first operand's
 * bytes to GLOBAL +0x11ec/+0x11ed when the eye's z (GLOBAL +0xce6) is
 * within half the third operand.  x was to be within half the second, but
 * ebx is loaded with the view block's address over it: x is tested
 * against half that address's low word. */
static void op_area_colour(void)
{
    uint32_t operand = esi + 2;
    uint16_t colour = M16(operand);
    uint16_t x_bound, z_bound;
    uint32_t globals, view;

    /* RETAIL BUG (kept): G3D-20 -- the view address replaces the encoded X bound. */
    (void)M16(operand + 2);
    z_bound = M16(operand + 4);
    M32(PROGRAM_PC) = operand + 8;
    globals = G;
    view = M32(globals + 0x1198);
    if (M32(view + 0x14) != 0) {
        if (M32(view + 0x14) != 1 || M16(view + 0x56) != 1)
            return;
    } else if (M16(view + 0x56) != 0) {
        return;
    }
    if (M16(V(0x206fd724)) != 0)
        return;
    if (M8(globals + 0x366) == 0)
        return;
    if (M32(view + 0x14) != 0 && M32(view + 0x14) != 1)
        return;
    z_bound >>= 1;
    x_bound = (uint16_t)view >> 1;
    if ((int16_t)M16(globals + 0xce6) > (int16_t)z_bound ||
        (int16_t)M16(globals + 0xce6) < -(int16_t)z_bound)
        return;
    if ((int16_t)M16(globals + 0xcde) > (int16_t)x_bound ||
        (int16_t)M16(globals + 0xcde) < -(int16_t)x_bound)
        return;
    M8(globals + 0x11ec) = (uint8_t)colour;
    M8(globals + 0x11ed) = (uint8_t)(colour >> 8);
}

#define UTIL_ATAN2(x, y) (eax = IMP2(UTIL, 0x3c, x, y))

/* 0x206e5422 -- 0x70, the eye inside an area: the angle (UTIL +0x3c) from
 * the eye's x and z (GLOBAL +0xcde, +0xce6, the integer words) to each
 * corner, words to 0x206fd7b1.., the first again after the last; on past
 * the corners when every step to the next angle is below a half turn, to
 * the target otherwise.  Both loops are loop on ecx: a count of 0 walks
 * four billion. */
static void op_inside(void)
{
    uint32_t opcode_pc = esi;
    uint32_t target = opcode_pc + (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);
    uint32_t count, remaining, cursor, offset = 0;

    M32(V(0x206fd7ad)) = target;
    count = M16(opcode_pc + 4);
    cursor = opcode_pc + 6;
    remaining = count;
    /* RETAIL BUG (kept): G3D-21 -- a zero count still enters the loop. */
    do {
        uint16_t x = M16(cursor);
        uint16_t y = M16(cursor + 2);
        uint32_t globals = G;
        uint32_t dx = (uint32_t)(uint16_t)(x - M16(globals + 0xcde)) << 16;
        uint32_t dy = (uint32_t)(uint16_t)(y - M16(globals + 0xce6)) << 16;

        ecx = dy;
        uint16_t angle = (uint16_t)UTIL_ATAN2(dx, dy);

        M16(V(0x206fd7b1) + offset) = angle;
        cursor += 4;
        offset += 2;
    } while (--remaining != 0);
    M16(V(0x206fd7b1) + offset) = M16(V(0x206fd7b1));
    remaining = count;
    offset = 0;
    do {
        uint16_t next = M16(V(0x206fd7b3) + offset);
        uint16_t delta = (uint16_t)(next - M16(V(0x206fd7b1) + offset));

        if (delta & 0x8000)
            goto publish;
        offset += 2;
    } while (--remaining != 0);
    target = M32(V(0x206fd7ad));
    M32(V(0x206fd7ad)) = cursor;
    esi = target;
publish:
    M32(PROGRAM_PC) = M32(V(0x206fd7ad));
}


/* 0x206e43b3 -- 0x57, a weather effect: the eight bytes after the opcode
 * to WEATHERM +0x28. */
#define WEATHERM_EFFECT(rec) (eax = IMP1(WEATHERM, 0x28, rec))

static void op_weather(void)
{
    uint32_t opcode_pc = esi;
    uint32_t record = opcode_pc + 2;

    ebx = record;
    WEATHERM_EFFECT(record);
    esi = opcode_pc + 0xa;
    M32(PROGRAM_PC) = esi;
}

/* 0x206e6cdb -- 0x30, a shade from the sun's height: the operand times
 * GLOBAL +0xb2e doubled, its high word (one's complement when negative)
 * through shade_colour() to GLOBAL +0xcc8 and +0xcc2. */
static void op_sun_shade(void)
{
    uint32_t globals = G;
    int16_t normal = (int16_t)M16(esi + 2);
    /* The first sun-word read in retail feeds BX before the multiply reads it again. */
    SET_BX(M16(globals + 0xb2e));
    uint32_t product = (uint32_t)((int32_t)normal * (int16_t)M16(globals + 0xb2e));
    uint16_t light = (uint16_t)((product << 1) >> 16);

    esi += 4;
    if (light & 0x8000)
        light = (uint16_t)~light;
    uint16_t shade = shade_colour_core(light);

    globals = G;
    M16(globals + 0xcc8) = shade;
    M16(globals + 0xcc2) = shade;
    M32(PROGRAM_PC) += 4;
}

/* 0x206e71d5 -- 0x3f: with GLOBAL +0x11b2 and +0xb34 set, the program at
 * the signed word operand from the opcode, run as in the map (GLOBAL
 * +0xdca one more while it runs, +0x832 kept round it); on past four bytes
 * either way. */
static void op_map_call(void)
{
    uint32_t global = G;
    edi = global;
    if (M16(global + 0x11b2) != 0 && M16(global + 0xb34) != 0) {
        uint32_t operand = esi + 2;
        uint32_t displacement = (uint32_t)(int32_t)(int16_t)M16(operand);
        uint32_t target = M32(PROGRAM_PC) + displacement;
        uint32_t continuation = M32(PROGRAM_PC);
        uint16_t saved_word;

        esi = operand + 2;
        M32(PROGRAM_PC) = target;
        saved_word = M16(global + 0x832);
        M16(global + 0xdca) += 1;
        dispatch_program(M32(PROGRAM_PC), global);
        global = G;
        edi = global;
        M16(global + 0xdca) -= 1;
        M16(global + 0x832) = saved_word;
        M32(PROGRAM_PC) = continuation;
    }
    M32(PROGRAM_PC) += 4;
}

/* 0x206f1f3f -- 0x62, a reject by table points: to the target when the
 * outcodes of all the points listed share a bit (0x207087f0; their union
 * goes to 0x207087f1), past the list otherwise.  The index times 16 in a
 * word; loop on the count, so 0 walks four billion. */
static void op_reject_points(void)
{
    uint32_t opcode_pc = esi;
    uint32_t target = opcode_pc + (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);
    uint32_t count = M16(opcode_pc + 4);
    uint32_t cursor = opcode_pc + 6;

    M8(V(0x207087f0)) = 0xff;
    M8(V(0x207087f1)) = 0;
    /* RETAIL BUG (kept): G3D-22 -- zero enters the loop and index stride wraps at a word. */
    do {
        uint16_t offset = (uint16_t)((uint32_t)M16(cursor) << 4);
        uint32_t point = M32(V(0x206f912a)) + offset;

        M32(V(0x206f90c0)) = M32(point);
        M32(V(0x206f90c4)) = M32(point + 4);
        M32(V(0x206f90c8)) = M32(point + 8);
        uint8_t code = outcode_a(load_flat(0x206f90c0));

        M8(V(0x207087f0)) &= code;
        M8(V(0x207087f1)) |= code;
        cursor += 2;
    } while (--count != 0);
    M32(PROGRAM_PC) = M8(V(0x207087f0)) == 0 ? cursor : target;
}

static uint32_t absolute(uint32_t value)
{
    return (int32_t)value < 0 ? 0u - value : value;
}

static void store_strip_point(uint32_t cell, point_words point)
{
    M16(V(cell)) = point.x;
    M16(V(cell + 2)) = point.y;
    M16(V(cell + 4)) = point.z;
}

/* 0x206f4820 -- 0x69 and 0x6b, a light: its first word's magnitude to
 * 0x20710aa4 and sign bit to 0x20710ab2, the rest to 0x20710abe..
 * 0x20710ac2; 0x20710aa8 cleared, and the shade for the sun's height
 * (GLOBAL +0xb2e, one's complement magnitude). */
static void op_light(void)
{
    uint32_t program = esi;
    uint16_t width = M16(program + 2);
    point_words start = read_point_words(program + 4);
    uint16_t sign = width & 0x8000;

    M16(V(0x20710aa4)) = width;
    if (sign != 0)
        M16(V(0x20710aa4)) = (uint16_t)-M16(V(0x20710aa4));
    M16(V(0x20710ab2)) = sign;
    store_strip_point(0x20710abe, start);
    M32(PROGRAM_PC) = program + 0xa;
    M16(V(0x20710aa8)) = 0;
    uint16_t height = M16(G + 0xb2e), light = (int16_t)height < 0 ? (uint16_t)~height : height;

    (void)shade_colour_core(light);
}

/* 0x206f4ed8 -- 0x6e, the same. */
static void op_light_6e(void)
{
    op_light();
}


/* ---- rows of points: .text+0x2ef0..+0x30a3 -------------------------------------------- */

static uint32_t row_delta(uint32_t last, uint32_t first, uint32_t divisor)
{
    uint32_t difference = last - first;
    uint32_t remainder;
    uint32_t quotient = fs98_idiv32(0u - (difference >> 31), difference, divisor, &remainder);

    eax = quotient;
    edx = remainder;
    return quotient;
}

/* 0x206e3ffe: load the endpoints after both decodes. Each current-axis
 * store precedes the next pair of loads, even when endpoints overlap it. */
static flat_vertex row_steps(uint32_t first, uint32_t last, uint32_t count)
{
    uint32_t last_x = M32(last);
    flat_vertex current;
    uint32_t divisor = (uint16_t)(count - 1u);

    current.x = M32(first);
    M32(V(0x206f90c0)) = current.x;
    SET_CX(divisor);
    if (divisor == 0) {
        store_flat(0x206f90f8, (flat_vertex){0, 0, 0});
        current.y = M32(first + 4);
        current.depth = M32(first + 8);
        M32(V(0x206f90c4)) = current.y;
        M32(V(0x206f90c8)) = current.depth;
        eax = current.depth;
        edx = current.y;
    } else {
        ecx = divisor;
        M32(V(0x206f90f8)) = row_delta(last_x, current.x, divisor);
        uint32_t last_y = M32(last + 4);

        current.y = M32(first + 4);
        M32(V(0x206f90c4)) = current.y;
        M32(V(0x206f90fc)) = row_delta(last_y, current.y, divisor);
        uint32_t last_depth = M32(last + 8);

        current.depth = M32(first + 8);
        M32(V(0x206f90c8)) = current.depth;
        M32(V(0x206f9100)) = row_delta(last_depth, current.depth, divisor);
    }
    SET_CX(count);
    return current;
}

typedef struct {
    flat_vertex current;
    uint32_t first, successor, count;
} row_start;

/* 0x206e3fc8: two three-word operands, then the step between their slots. */
static row_start row_ends(uint32_t operand, uint32_t first, uint32_t last, uint32_t count)
{
    flat_stream_point begin = decode_word_point(operand, first);

    ebx = last;
    flat_stream_point end = decode_word_point(begin.successor, last);
    ebx = first;
    ecx = count;
    flat_vertex current = row_steps(first, last, count);

    return (row_start){current, first, end.successor, ecx};
}

/* 0x206e406f: load each axis and step in image order. The table can alias
 * the scratch cells, so read the step cells again on each advance. */
static flat_vertex row_next(void)
{
    flat_vertex current;

    current.x = M32(V(0x206f90c0));
    current.x += M32(V(0x206f90f8));
    eax = current.x;
    M32(V(0x206f90c0)) = current.x;
    current.y = M32(V(0x206f90c4));
    current.y += M32(V(0x206f90fc));
    ebx = current.y;
    M32(V(0x206f90c4)) = current.y;
    current.depth = M32(V(0x206f90c8));
    current.depth += M32(V(0x206f9100));
    edx = current.depth;
    M32(V(0x206f90c8)) = current.depth;
    return current;
}

/* 0x206e3ef0: a full-width count, with highlight index incremented after
 * each point. A zero count wraps after the first draw. */
static void op_row(void)
{
    M16(V(0x206fd200)) = 0;
    uint32_t count = M16(esi + 0xe);
    row_start row = row_ends(esi + 2, V(0x206f9104), V(0x206f9110), count);
    flat_vertex current = row.current;

    count = row.count;
    for (;;) {
        (void)point(current);
        M16(V(0x206fd200)) += 1;
        ecx = count;
        count--;
        ecx = count;
        if (count == 0)
            break;
        current = row_next();
    }
    M32(V(0x206f9126)) += 0x10;
}

/* 0x206e3ece -- 0x45, the same with GLOBAL +0x1286 one less while it draws,
 * and 0 after. */
static void op_row_1286(void)
{
    edi = G;
    M16(edi + 0x1286) -= 1;
    op_row();
    edi = G;
    M16(edi + 0x1286) = 0;
}

/* Private COFF observation, installed only by g3ddiff. A wrapped count
 * is observed before a second iteration. A completed row publishes its PC
 * before the observer runs, and the interpreter has yet to fetch it. */
void (*g3d_row_observer)(uint32_t tail, uint32_t pc, uint32_t remaining) __asm__("_g3drcb");

/* 0x206e3f2e -- 0x36, a row of points with a bit each from +0x1e: bit al
 * of the byte at esi, al rotated left a point -- and esi moved on by adc
 * esi,1, a byte a point and one more each time al comes round, not a byte
 * each eight.  The counter goes to (ebx + 15) >> 4 past +0x1e, ebx as the
 * last point left it: the renderer tail when drawn, its eye-space x when out of
 * view, the step's y when its bit is clear (the first end's address with
 * one point).
 * RETAIL BUG (kept): G3D-8 -- the mask walk's adc esi,1 and the counter from ebx as the last point left it. */
static void op_row_mask(void)
{
    uint32_t count = M16(esi + 0xe);
    row_start row = row_ends(esi + 2, V(0x206f9104), V(0x206f9110), count);
    flat_vertex current = row.current;
    uint32_t cursor = row.successor + 0x10;
    uint32_t tail = row.first;
    uint8_t mask = 1;

    count = row.count;
    esi = cursor;
    SET_AL(mask);
    for (;;) {
        if (M8(cursor) & mask) {
            uint32_t saved_eax = eax;

            tail = point(current);
            esi = cursor;
            ecx = count;
            eax = saved_eax;
        }
        ecx = --count;
        if (count == 0)
            break;
        if (count == UINT32_MAX && g3d_row_observer)
            g3d_row_observer(tail, 0, count);
        uint32_t carry = mask >> 7;
        mask = (uint8_t)(mask << 1 | carry);
        SET_AL(mask);
        cursor += 1 + carry;
        esi = cursor;
        uint32_t saved_eax = eax;

        current = row_next();
        tail = current.y;
        eax = saved_eax;
    }
    esi = row.successor;
    SET_AX(M16(esi + 0xe));
    ebx = (tail + 15u) >> 4;
    eax = ebx + row.successor + 0x10;
    M32(V(0x206f9126)) = eax;
    if (g3d_row_observer)
        g3d_row_observer(tail, eax, 0);
}

/* 0x206e3f7e: the initial index is signed, and the far displacement is
 * word-sized. The loop decrements CX while preserving ECX's high half. */
static void op_row_table(void)
{
    uint32_t operand = esi + 2;
    uint32_t index = (uint32_t)(int32_t)(int16_t)M16(operand);
    uint32_t first = M32(V(0x206f912a)) + (index << 4);
    uint16_t count = M16(operand + 2);
    uint32_t displacement = (uint32_t)(int32_t)(int16_t)(uint16_t)((count - 1u) * 16u);

    eax = displacement;
    row_start row = row_ends(operand + 4, first, first + displacement, count);
    uint16_t remaining = (uint16_t)(row.count - 2u);

    SET_CX(remaining);
    if ((int16_t)row.count > 2) {
        uint32_t cursor = row.first;

        do {
            cursor += 0x10;
            esi = cursor;
            flat_vertex current = row_next();

            M32(cursor) = current.x;
            M32(cursor + 4) = current.y;
            M32(cursor + 8) = current.depth;
            SET_CX(--remaining);
        } while (remaining != 0);
    }
    M32(V(0x206f9126)) += 0x12;
}


/* 0x206f4412 -- a program kept for later in list ebx (of the 64 at
 * 0x20710360, 0x1c bytes each; 0x40 and over are dropped): the target
 * ebp + esi, with 0x206f919c and the context 0x206f91b7. */
static void defer_program(void)
{
    ebp += esi;
    if (ebx >= 0x40)
        return;
    ebx = ebx * 0x1c + V(0x20710360);
    H_LIST_ADD(ebx);
    M32(eax) = ebp;
    edx = M32(V(0x206f919c));
    M32(eax + 4) = edx;
    edx = M32(V(0x206f91b7));
    M32(eax + 8) = edx;
}

/* 0x206f43e9 -- 0x74, a program for later: a signed word offset and the
 * list's number. */
static void op_defer(void)
{
    ebp = (uint32_t)(int32_t)(int16_t)M16(esi + 2);
    ebx = M16(esi + 4);
    M32(V(0x206f9126)) += 6;
    defer_program();
}

/* 0x206f43fe -- 0x8b, the same with a dword offset. */
static void op_defer_far(void)
{
    ebp = M32(esi + 2);
    ebx = M16(esi + 6);
    M32(V(0x206f9126)) += 8;
    defer_program();
}

/* 0x206e4613: the text projection shares point geometry, with no scene
 * bit clear or highlight. The text address refers to a pointer word. */
static void value_point(flat_vertex vertex)
{
    if (!point_in_cone(vertex))
        return;
    uint32_t globals = G;
    line_pair screen = project_point(vertex, globals);
    uint32_t depth = M32(V(0x206f90c8));
    uint16_t shift = M16(globals + 0xd42);
    point_depth scaled = scale_point_depth(depth, shift, M32(globals + 0x320));
    fs98_addr surface = M32(globals + 0x1194) + 0x80;
    uint32_t x = screen.x >> 16, y = screen.y >> 16;

    fs98_addr address = M32(V(0x206fd6d4));
    uint16_t flags = M16(V(0x206fd6d8));

    edi = surface;
    ebx = x;
    ecx = y;
    esi = scaled.quotient;
#if defined(FS98_RETAIL_ABI)
    const uint32_t args[] = {surface, x, y, scaled.quotient, address, flags};

    eax = import_call(M32(HG2D + 0x28), args, 6, HG2D);
#else
    fs98_hg2d_text submit = (fs98_hg2d_text)(uintptr_t)M32(HG2D + 0x28);

    submit(surface, x, y, scaled.quotient, address, flags);
#endif
}

static fs98_addr value_operand(uint32_t operand)
{
    return contextual_address(operand);
}

/* 0x206e459d -- 0x91: publish the resolved address and flags before
 * testing the pointed dword. Publish the successor after the drawing call. */
static void op_value_point(void)
{
    uint32_t opcode = esi;

    edi = G;
    if (M16(edi + 0xdca) == 0) {
        fs98_addr address = value_operand(opcode + 8);
        M32(V(0x206fd6d4)) = address;
        uint16_t flags = M16(opcode + 0xa);

        SET_AX(flags);
        M16(V(0x206fd6d8)) = flags;
        if (M32(address) != 0) {
            flat_stream_point operand = decode_word_point(opcode + 2, V(0x206f90c0));

            value_point(operand.vertex);
        }
    }
    M32(V(0x206f9126)) += 0xc;
}


/* ---- positions in the world: .text+0x586c..+0x5bde -------------------------------- */

/* Positions are records of three 48-bit values, a word and a dword each:
 * latitude at +2, longitude at +0xa, altitude at +0x12.  GLOBAL +0x5b0 is
 * the eye's, +0x560 the reference's. */

#define UTIL_SINCOS(angle, sin, cos)  (eax = IMP3(UTIL, 0x2c, angle, sin, cos))
#define UTIL_M32_TO_LON(m, lat, out)  (eax = IMP3(UTIL, 0x40, m, lat, out))
#define UTIL_LON_TO_M(lon, lat, out)  (eax = IMP3(UTIL, 0x48, lon, lat, out))
#define UTIL_ROTATE(angles, v, out)   (eax = IMP3(UTIL, 0x4c, angles, v, out))

/* 0x206e686c -- the object whose record is at `record` relative to the
 * eye, into GLOBAL +0x2fc (the longitude difference in metres, UTIL +0x48,
 * at the eye's latitude), +0x30a and +0x316 (altitude and latitude,
 * 48-bit); 0x206f917e and 0x206f9180 cleared.  The record can be a GLOBAL
 * variable aliasing these outputs, so each part is read where retail reads
 * it. */
static void object_relative(fs98_addr record)
{
    uint32_t g;
    uint64_t lon;

    M16(V(0x206f917e)) = 0;
    M16(V(0x206f9180)) = 0;
    g = G;
    lon = load48(g + 0x5ba) - load48(record + 0xa);
    M16(V(0x206fd892)) = (uint16_t)lon;
    M16(V(0x206fd894)) = (uint16_t)(lon >> 16);
    M16(V(0x206fd896)) = (uint16_t)(lon >> 32);
    UTIL_LON_TO_M(V(0x206fd890), g + 0x5b0, g + 0x2fc);
    store48(g + 0x30a, load48(g + 0x5c2) - load48(record + 0x12));
    store48(g + 0x316, load48(g + 0x5b2) - load48(record + 2));
}

/* 0x206e69cd -- once (0x206f917e), the eye relative to the reference and
 * to the object: x (0x206f9182, 0x206f9186) from the longitude difference
 * in metres less GLOBAL +0x2fe, y (0x206f918a) and z (0x206f918e,
 * 0x206f9192) from altitude and latitude, each negated.  The unturned
 * 16.16 basis, x, y and z, re-read on every path. */
static flat_vertex eye_in_object(void)
{
    if (M16(V(0x206f917e)) == 0) {
        uint32_t g = G, value;
        uint64_t lon = load48(g + 0x5ba) - load48(g + 0x56a);

        M32(V(0x206fd894)) = (uint32_t)(lon >> 16);
        M16(V(0x206fd892)) = (uint16_t)lon;
        UTIL_LON_TO_M(V(0x206fd890), g + 0x5b0, V(0x206fd898));
        value = 0u - (M32(V(0x206fd89a)) - M32(g + 0x2fe));
        M32(V(0x206f9182)) = value;
        M32(V(0x206f9186)) = value;
        g = G;
        value = 0u - (M32(g + 0x5c2) - M32(g + 0x572) - M32(g + 0x30a));
        M32(V(0x206f918a)) = value;
        g = G;
        value = 0u - (M32(g + 0x5b2) - M32(g + 0x562) - M32(g + 0x316));
        M32(V(0x206f918e)) = value;
        M32(V(0x206f9192)) = value;
        M16(V(0x206f917e)) = 1;
    }
    return (flat_vertex){M32(V(0x206f9186)), M32(V(0x206f918a)), M32(V(0x206f9192))};
}

/* p << 17 of a 64-bit product, as shld edx,eax,0x11 / shl eax,0x11 */
static uint64_t times_heading(uint16_t a, uint32_t b)
{
    int64_t p = (int64_t)(int16_t)a * (int32_t)b;

    return (uint64_t)p << 17;
}

/* 0x206e6aa8 -- once (0x206f9180), x and z turned by the heading at
 * 0x206f9198 (UTIL +0x2c's sine and cosine at 0x206f91f5/0x206f91fb) when
 * 0x206f9196 is set, as they are otherwise; a heading of 0 with
 * 0x206f9196 set leaves them and the flag as they were.  The turned 16.16
 * basis, x, y and z, re-read on every path. */
static flat_vertex eye_in_object_turned(void)
{
    (void)eye_in_object();
    if (M16(V(0x206f9180)) == 0) {
        if (M16(V(0x206f9196)) == 0) {
            M32(V(0x206f9182)) = M32(V(0x206f9186));
            M32(V(0x206f918e)) = M32(V(0x206f9192));
            M16(V(0x206f9180)) = 1;
        } else {
            uint16_t heading = M16(V(0x206f9198));

            if (heading != 0) {
                uint64_t a, b, c;

                UTIL_SINCOS(heading, V(0x206f91f5), V(0x206f91fb));
                a = times_heading(M16(V(0x206f91fb)), M32(V(0x206f9186)));
                M32(V(0x206fd1c0)) = (uint32_t)a;
                M32(V(0x206fd1c4)) = (uint32_t)(a >> 32);
                b = times_heading(M16(V(0x206f91f5)), M32(V(0x206f9186)));
                M32(V(0x206fd1d0)) = (uint32_t)b;
                M32(V(0x206fd1d4)) = (uint32_t)(b >> 32);
                c = times_heading(M16(V(0x206f91f5)), M32(V(0x206f9192)));
                M32(V(0x206fd1c8)) = (uint32_t)c;
                M32(V(0x206fd1cc)) = (uint32_t)(c >> 32);
                M32(V(0x206f9182)) = (uint32_t)((a - c) >> 32);
                c = times_heading(M16(V(0x206f91fb)), M32(V(0x206f9192)));
                M32(V(0x206fd1c8)) = (uint32_t)c;
                M32(V(0x206fd1cc)) = (uint32_t)(c >> 32);
                M32(V(0x206f918e)) = (uint32_t)((c + b) >> 32);
                M16(V(0x206f9180)) = 1;
            }
        }
    }
    return (flat_vertex){M32(V(0x206f9182)), M32(V(0x206f918a)), M32(V(0x206f918e))};
}

/* 0x206f1fb0 -- 0x73, the eye in a box: on past the instruction when the
 * turned position's integer words (0x206f9184, 0x206f918c, 0x206f9190) are
 * each within their signed ranges, to the target otherwise. */
static void op_eye_in_box(void)
{
    uint32_t opcode_pc = esi, at = opcode_pc + 4, target, i;
    flat_vertex eye = eye_in_object_turned();
    uint16_t word[3];

    target = opcode_pc + (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);
    word[0] = (uint16_t)(eye.x >> 16);
    word[1] = (uint16_t)(eye.y >> 16);
    word[2] = (uint16_t)(eye.depth >> 16);
    for (i = 0; i < 3; i++) {
        if ((int16_t)word[i] < (int16_t)M16(at) || (int16_t)word[i] > (int16_t)M16(at + 2)) {
            M32(V(0x206f9126)) = target;
            return;
        }
        at += 4;
    }
    M32(V(0x206f9126)) = at;
}

/* x + sign(x) + the top bit of the fraction: cwd / add lo,lo / adc hi,dx */
static uint16_t round_word(uint16_t hi, uint16_t lo)
{
    return (uint16_t)(hi + ((int16_t)hi < 0 ? 0xffff : 0) + (lo >> 15));
}

/* 0x206f200d -- 0x1b, the eye in a turned box: the eye less the box's
 * centre (words +4..+8 off 0x206f9188, 0x206f918c, 0x206f9194), turned by
 * the negated angles at +0x10.. (the second and third exchanged) through
 * UTIL +0x4c, rounded to words; on past the instruction when each is
 * inside the half extents at +0xa.. (half of each plus it less it borrows),
 * to the target otherwise. */
static void op_eye_in_turned_box(void)
{
    uint32_t opcode_pc = esi, i;
    flat_vertex eye = eye_in_object();
    uint16_t x = (uint16_t)((eye.x >> 16) - M16(opcode_pc + 4));
    uint16_t y = (uint16_t)((eye.y >> 16) - M16(opcode_pc + 6));
    uint16_t z = (uint16_t)((eye.depth >> 16) - M16(opcode_pc + 8));
    uint16_t v[3];
    static const uint32_t ext[3] = { 0xa, 0xc, 0xe };

    M16(V(0x207087f2)) = (uint16_t)-M16(opcode_pc + 0x10);
    M16(V(0x207087f4)) = (uint16_t)-M16(opcode_pc + 0x12);
    M16(V(0x207087f6)) = (uint16_t)-M16(opcode_pc + 0x14); /* xchg si,cx */
    M16(V(0x207087f8)) = x;
    M16(V(0x207087fa)) = y;
    M16(V(0x207087fc)) = z;
    UTIL_ROTATE(V(0x207087f2), V(0x207087f8), V(0x207087fe));
    v[0] = round_word(M16(V(0x20708800)), M16(V(0x207087fe)));
    v[1] = round_word(M16(V(0x20708804)), M16(V(0x20708802)));
    v[2] = round_word(M16(V(0x20708808)), M16(V(0x20708806)));
    for (i = 0; i < 3; i++) {
        uint16_t e = M16(opcode_pc + ext[i]);
        uint16_t a = (uint16_t)((e >> 1) + v[i]);

        if (a >= e) {
            M32(V(0x206f9126)) = opcode_pc + (uint32_t)(int32_t)(int16_t)M16(opcode_pc + 2);
            return;
        }
    }
    M32(V(0x206f9126)) += 0x16;
}

/* GLOBAL's sun word at `sun` times a height, over the sun's y word (GLOBAL
 * +0xb2e): a full signed product and an idiv the host repairs. */
static uint32_t over_sun(uint32_t g, uint32_t sun, uint32_t height)
{
    uint64_t product = (uint64_t)((int64_t)(int16_t)M16(g + sun) * (int32_t)height);

    return fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product,
                       (uint32_t)(int32_t)(int16_t)M16(g + 0xb2e), NULL);
}

/* 0x206e723f -- 0x40, an object's shadow: with 0x206fd8dd set, or GLOBAL
 * +0x11b4 and +0xb34, the object (the variable at +2's record) moved down
 * the sun (GLOBAL +0xb2a/+0xb2e/+0xb32) by its height over the ground
 * (0x206f916a), latitude directly and longitude through UTIL +0x40 at the
 * reference's latitude, into the record at 0x206f91bf, and that made the
 * object (object_relative()).  With 0x206fd8dd set, the height's distance
 * (its bits 3..18 plus 0x100) past 0x1fff, or the height's top word
 * (capped at 0x7fff) within 0x2400 of it, stops the program; otherwise the
 * last goes negated to GLOBAL +0xb34.  0x82 passes an instruction of its
 * own. */
static void object_shadow(uint32_t instruction)
{
    uint32_t g, record, quotient;
    uint64_t latitude;
    uint16_t scale, fade;

    if (M16(V(0x206fd8dd)) == 0) {
        g = G;
        if (M16(g + 0x11b4) == 0 || M16(g + 0xb34) == 0)
            goto on;
    }
    record = contextual_address(instruction + 2);
    store48(V(0x206f91c1), load48(record + 2));
    store48(V(0x206f91c9), load48(record + 0xa));
    store48(V(0x206f91d1), load48(V(0x206f916a)));
    store48(V(0x206fd8e1), load48(record + 0x12) - load48(V(0x206f91d1)));
    /* only the height's low dword is used from here */
    g = G;
    quotient = over_sun(g, 0xb32, M32(V(0x206fd8e1)));
    latitude = load48(V(0x206f91c1)) - (uint64_t)(int64_t)(int32_t)quotient;
    M32(V(0x206f91c1)) = (uint32_t)latitude;    /* a dword, then a word: not store48() */
    M16(V(0x206f91c5)) = (uint16_t)(latitude >> 32);
    quotient = over_sun(g, 0xb2a, M32(V(0x206fd8e1)));
    M32(V(0x206fd8ef)) = quotient;
    (void)IMP3(UTIL, 0x40, V(0x206fd8ef), g + 0x560, V(0x206fd8f3));
    store48(V(0x206f91c9), load48(V(0x206f91c9)) - load48(V(0x206fd8f5)));
    object_relative(V(0x206f91bf));
    if (M16(V(0x206fd8dd)) == 0)
        goto on;
    scale = (uint16_t)((M32(V(0x206fd8e2)) >> 3) + 0x100);
    if (scale > 0x1fff)
        goto stop;
    M16(V(0x206fd8e7)) = scale;
    fade = M16(V(0x206fd8e2));
    if (fade >= 0x7fff)
        fade = 0x7fff;
    fade ^= 0x7fff;
    if (fade < 0x2400)
        goto stop;
    g = G;
    M16(g + 0xb34) = (uint16_t)-fade;
on:
    M32(PROGRAM_PC) += 4;
    return;
stop:
    M32(PROGRAM_STOP) = 1;
}

static void op_shadow(void)
{
    object_shadow(esi);
}

/* 0x206e8bda -- 0x82, a shadow of the object in the instruction itself:
 * 0x40 run on an instruction at 0x206fd8e7 whose variable (0x206fd8e9) is
 * 0 in the context of the bytes after the opcode; the counter and context
 * kept round it, on past 0x14 bytes. */
static void op_own_shadow(void)
{
    uint32_t keep_context = M32(V(0x206f91b7)), keep_pc = M32(PROGRAM_PC);

    M32(PROGRAM_PC) = V(0x206fd8e7);
    M32(V(0x206f91b7)) = esi + 2;
    M16(V(0x206fd8e9)) = 0;
    object_shadow(M32(PROGRAM_PC));
    M32(PROGRAM_PC) = keep_pc;
    M32(V(0x206f91b7)) = keep_context;
    M32(PROGRAM_PC) += 0x14;
}


/* Retail keeps the distance on the x87; on x86 the same instructions are
 * used (as UTIL does), elsewhere long double, which FS98_PORTABLE_FP
 * forces for checking. */
#if (defined(__i386__) || defined(__x86_64__)) && !defined(FS98_PORTABLE_FP)
#  define G3D_FP_X87 1
#else
#  define G3D_FP_X87 0
#  include <math.h>
#endif

/* 0x206e694a -- the object's distance, GLOBAL +0xd4c: the square root of
 * the sum of the squares of the three 48-bit offsets (GLOBAL +0x2fe, +0x30a,
 * +0x316, each as a qword with 16 zero bits below), each times the double
 * at 0x206fd8c0, rounded by fistp (the low dword kept, and returned). */
static uint32_t object_distance(void)
{
    int64_t q[3], r;
    uint32_t g = G, i;
    static const uint32_t at[3] = { 0x2fe, 0x30a, 0x316 };

    for (i = 0; i < 3; i++)
        q[i] = (int64_t)(load48(g + at[i]) << 16);
#if G3D_FP_X87
    __asm__ __volatile__ ("fildll %1\n\tfmull %4\n\tfmul %%st(0), %%st\n\t"
                          "fildll %2\n\tfmull %4\n\tfmul %%st(0), %%st\n\tfaddp\n\t"
                          "fildll %3\n\tfmull %4\n\tfmul %%st(0), %%st\n\tfaddp\n\t"
                          "fsqrt\n\tfistpll %0"
                          : "=m" (r)
                          : "m" (q[0]), "m" (q[1]), "m" (q[2]),
                            "m" (*(const double *)(uintptr_t)V(0x206fd8c0))
                          : "st");
#else
    {
        long double k = *(const double *)(uintptr_t)V(0x206fd8c0), sum = 0, d;

        for (i = 0; i < 3; i++) {
            d = (long double)q[i] * k;
            sum += d * d;
        }
        d = sqrtl(sum);
        r = d >= 9223372036854775808.0L || d != d ? (int64_t)0x8000000000000000LL
                                                  : (int64_t)nearbyintl(d);
    }
#endif
    M32(g + 0xd4c) = (uint32_t)r;
    return (uint32_t)r;
}

/* 0x206e6606 -- 0x34, an object's scale: GLOBAL +0xd42 from +0xd44, the
 * shift at +8 to GLOBAL +0x31c and as 1 << (16 - shift) (cl's arithmetic)
 * to +0x320; the eye's offsets (GLOBAL +0x2ff, +0x30b, +0x317, the middle
 * dwords of the 48-bit values) shifted up into the eye (GLOBAL +0xcdc..)
 * by what fits beside the shift, the rest into the scale word 0x206f9159
 * -- the shift is shld of a register with itself, a rotate -- and four
 * more with the view's +0x14 set and +0xd42 at 8 or more.  Then on to the
 * target when the distance (+4 nonzero) is past it or GLOBAL +0xd4f is set,
 * or the radius (+6 nonzero) is out of view; past ten bytes otherwise. */
static void op_object_scale(void)
{
    uint16_t shift, a, b;
    uint32_t n, g, view;
    uint32_t lo, mid, hi;   /* the offset dwords 0x2ff, 0x30b, 0x317 */
    uint32_t rlo, rmid, rhi;
    uint32_t bsr;

    g = G;
    M16(g + 0xd42) = M16(g + 0xd44);
    shift = M16(esi + 8);
    M8(g + 0x31c) = (uint8_t)shift;
    {
        uint32_t e = 0x10000;
        uint8_t cl = (uint8_t)(0x10 - (uint8_t)shift);

        if (cl & 0x80) {
            cl = (uint8_t)-cl;
            e >>= cl & 31;
        } else {
            e <<= cl & 31;
        }
        M32(g + 0x320) = e;
    }
    lo = M32(g + 0x2ff);
    hi = M32(g + 0x317);
    mid = M32(g + 0x30b);
    {
        uint32_t m = (lo ^ sar32(lo, 31)) | (mid ^ sar32(mid, 31)) | (hi ^ sar32(hi, 31));

        bsr = m == 0 ? 0 : 31 - (uint32_t)__builtin_clz(m);   /* bsr leaves ecx when 0 */
    }
    a = (uint16_t)(0x18 - shift);
    b = (uint16_t)(a + (uint16_t)bsr);
    if ((int16_t)b >= 0x1e) {
        b = (uint16_t)(b - 0x1d);
        M16(V(0x206f9159)) = b;
        n = (uint16_t)(a - b);
    } else {
        M16(V(0x206f9159)) = 0;
        n = a;
    }
    g = G;
    rlo = M32(g + 0x2ff);
    rmid = M32(g + 0x30b);
    rhi = M32(g + 0x317);
    n &= 31;
    if (n) {                                    /* shld r,r,cl */
        lo = (lo << n) | (rlo >> (32 - n));
        mid = (mid << n) | (rmid >> (32 - n));
        hi = (hi << n) | (rhi >> (32 - n));
    }
    g = G;
    view = M32(g + 0x1198);
    if (M32(view + 0x14) != 0) {
        g = G;
        if (M16(g + 0xd42) >= 8) {
            M16(V(0x206f9159)) += 4;
            lo = sar32(lo, 8);
            mid = sar32(mid, 8);
            hi = sar32(hi, 8);
            M16(g + 0xd42) -= 4;
        }
    }
    g = G;
    M32(g + 0xcdc) = lo;
    M32(g + 0xce0) = mid;
    M32(g + 0xce4) = hi;
    M32(g + 0x320) >>= M16(V(0x206f9159)) & 31;
    {
        uint32_t p = M32(V(0x206f9126));   /* 0x206e6722: reload the program pointer before the range read */

        if (M16(p + 4) != 0) {             /* 0x206e6728 */
            (void)object_distance();
            p = M32(V(0x206f9126));        /* 0x206e6736: reload again after the distance */
            g = G;                         /* 0x206e673c */
            if (M8(g + 0xd4f) != 0)        /* 0x206e6742 */
                goto target;
            {
                uint16_t r4 = M16(p + 4);       /* 0x206e674b */
                uint16_t d4d = M16(g + 0xd4d);  /* 0x206e674f */

                if (r4 < d4d)
                    goto target;
            }
        }
    }
    {
        uint32_t p = M32(V(0x206f9126));
        uint16_t radius = M16(p + 6);

        if (radius != 0) {
            SET_AX(0);
            SET_BX(0);
            SET_CX(0);
            sphere_in_view(radius);
            if (AX == 0)
                goto target;
        }
    }
    M32(V(0x206f9126)) += 0xa;
    return;
target:
    {
        uint32_t p = M32(V(0x206f9126));

        M32(V(0x206f9126)) = p + (uint32_t)(int32_t)(int16_t)M16(p + 2);
    }
}


/* ---- objects: .text+0x5189..+0x5c59 -------------------------------------------------- */

/* 0x206e6189 -- an object's place from its queue entry (offset eax in the
 * queue at 0x206fd87c): the three 48-bit offsets to GLOBAL +0x2fe, +0x30a,
 * +0x316 and its distance to +0xd4c. */
static void object_from_queue(uint32_t offset)
{
    uint32_t entry = M32(V(0x206fd87c)) + offset;
    uint32_t g = G;

    M32(g + 0x300) = M32(entry + 0x10);
    M16(g + 0x2fe) = M16(entry + 0xe);
    M32(g + 0x30c) = M32(entry + 0x18);
    M16(g + 0x30a) = M16(entry + 0x16);
    M32(g + 0x318) = M32(entry + 0x20);
    M16(g + 0x316) = M16(entry + 0x1e);
    M32(g + 0xd4c) = M32(entry + 4);
}

/* 0x206e6821 -- a position packed in 18 bytes at `p` into a record at
 * 0x206fd8a6, returned, unless bit 0 of 0x206fd8be, shifted out, says `p`
 * is a record already (returned as it is). */
static fs98_addr unpack_position(fs98_addr p)
{
    uint16_t w = M16(V(0x206fd8be));

    M16(V(0x206fd8be)) = w >> 1;
    if (w & 1)
        return p;
    M16(V(0x206fd8a8)) = M16(p);
    M32(V(0x206fd8aa)) = M32(p + 2);
    M16(V(0x206fd8b0)) = M16(p + 6);
    M32(V(0x206fd8b2)) = M32(p + 8);
    M16(V(0x206fd8b8)) = M16(p + 0xc);
    M32(V(0x206fd8ba)) = M32(p + 0xe);
    return V(0x206fd8a6);
}

/* one row of the view matrix (words at m0, m1, m2 off GLOBAL) by the
 * negated offset, 64-bit, shrd 15 */
static uint32_t eye_row(uint32_t g, uint32_t m0, uint32_t m1, uint32_t m2, uint32_t x, uint32_t y)
{
    int64_t s;

    s = (int64_t)(int32_t)(int16_t)M16(g + m0) * (int32_t)x;
    s += (int64_t)(int32_t)(int16_t)M16(g + m1) * (int32_t)y;
    {
        int16_t w2 = (int16_t)M16(g + m2);      /* 0x206e17c1: the matrix word is read before 0x206fd21c */
        int32_t depth = (int32_t)M32(V(0x206fd21c));

        s += (int64_t)w2 * depth;
    }
    return ((uint32_t)s >> 15) | ((uint32_t)((uint64_t)s >> 32) << 17);
}

/* 0x206e1774's AX (0/1/2 out, partly in, wholly in), read by queue_prepare at 6981 -- owner g2x, deletes this. */
static uint32_t publish_sphere_ax(uint32_t in)
{
    SET_AX(in);
    return in;
}

/* 0x206e1774's ECX (y, the second eye_row word), read by queue_prepare's sphere-reject +0x38 exit -- owner g2x, deletes this. */
static void publish_sphere_ecx(uint32_t y)
{
    ecx = y;
}

/* 0x206e63ee's CX (n, the overflow count), read by the tile callers at 13178 and 13464 -- owner g2s, deletes this. */
static void publish_eye_offsets_cx(uint32_t n)
{
    SET_CX(n);
}

/* 0x206e1774 -- the object's bounding sphere, radius ax (times 0xb504f334,
 * the high dword: over sqrt 2), against the view in eye space: the
 * negated offsets' integer dwords (GLOBAL +0x300, +0x30c, +0x318) through
 * the view matrix.  ax 0 out of view, 1 partly in, 2 wholly in. */
static uint32_t sphere_in_eye(uint16_t radius)
{
    uint32_t r, x, y, z, b, g;
    uint32_t neg_r, nx, ny, nz;

    r = (uint32_t)(((uint64_t)(uint32_t)(int32_t)(int16_t)radius * 0xb504f334u) >> 32);
    g = G;
    nx = (uint32_t)-(int32_t)M32(g + 0x300);
    ny = (uint32_t)-(int32_t)M32(g + 0x30c);
    nz = (uint32_t)-(int32_t)M32(g + 0x318);
    M32(V(0x206fd21c)) = nz;
    g = G;
    x = eye_row(g, 0xce8, 0xcee, 0xcf4, nx, ny);
    y = eye_row(g, 0xcea, 0xcf0, 0xcf6, nx, ny);
    z = eye_row(g, 0xcec, 0xcf2, 0xcf8, nx, ny);
    publish_sphere_ecx(y);
    neg_r = (uint32_t)-(int32_t)r;
    if ((int32_t)z <= (int32_t)neg_r)
        return publish_sphere_ax(0);
    b = x - z;
    if ((int32_t)b >= (int32_t)r)
        return publish_sphere_ax(0);
    if ((int32_t)b >= (int32_t)neg_r)
        return publish_sphere_ax(1);
    b = x + z;
    if ((int32_t)b <= (int32_t)neg_r)
        return publish_sphere_ax(0);
    if ((int32_t)b <= (int32_t)r)
        return publish_sphere_ax(1);
    b = y - z;
    if ((int32_t)b >= (int32_t)r)
        return publish_sphere_ax(0);
    if ((int32_t)b >= (int32_t)neg_r)
        return publish_sphere_ax(1);
    b = y + z;
    if ((int32_t)b <= (int32_t)neg_r)
        return publish_sphere_ax(0);
    if ((int32_t)b <= (int32_t)r)
        return publish_sphere_ax(1);
    return publish_sphere_ax(2);
}

/* 0x206e63ee -- the eye (GLOBAL +0xcdc..) from the three 48-bit offsets
 * times the scale GLOBAL +0x320 (the fraction word unsigned, the integer
 * dword signed), cx counting the axes whose doubled product leaves the
 * dword. */
static uint32_t eye_from_offsets(void)
{
    static const uint32_t at[3] = { 0x2fe, 0x30a, 0x316 };
    static const uint32_t to[3] = { 0xcdc, 0xce0, 0xce4 };
    uint16_t n = 0;
    uint32_t i;
    uint32_t g = G;
    uint32_t scale = M32(g + 0x320);

    for (i = 0; i < 3; i++) {
        uint64_t u = (uint64_t)(uint32_t)M16(g + at[i]) << 16;
        uint32_t hi;

        u *= scale;
        hi = (uint32_t)(u >> 32);
        u = (uint64_t)((int64_t)(int32_t)M32(g + at[i] + 2) * (int32_t)scale) + hi;
        M32(g + to[i]) = (uint32_t)u;
        u <<= 1;
        hi = (uint32_t)(u >> 32);
        if (hi != 0) {
            hi++;
            if (hi != 0)
                n++;
        }
    }
    publish_eye_offsets_cx(n);
    return n;
}

/* 0x206e6334 -- GLOBAL +0xd42 from +0xd44, the eye from the offsets, and 1
 * when it overflowed (any axis, or the sum of the squares of its integer
 * words), which goes to GLOBAL +0x1c; the eye's words to +0x1280.. and the
 * scale word 0x206f9159 cleared.  The queue's path enters here. */
static int object_eye(void)
{
    uint32_t g;
    int ov;
    int32_t t;
    int16_t x, y, z;   /* the doubled high words */

    g = G;                    /* 0x206e6334: G -> ebx */
    {
        uint16_t w = M16(g + 0xd44);   /* 0x206e633a */
        g = G;                         /* 0x206e6341: reload G -> ecx for the store */
        M16(g + 0xd42) = w;            /* 0x206e6347 */
    }
    ov = eye_from_offsets() != 0;
    g = G;                    /* 0x206e6353: reload G after the call */
    x = (int16_t)M16(g + 0xcde);
    z = (int16_t)M16(g + 0xce6);
    y = (int16_t)M16(g + 0xce2);
    t = (int32_t)z * z;                          /* imul ax: z */
    z = (int16_t)(t >> 16);
    t = (int16_t)z + (int16_t)z;
    z = (int16_t)t;
    if (t != (int16_t)t)
        goto over;
    t = (int32_t)x * x;                          /* x */
    x = (int16_t)(t >> 16);
    t = (int16_t)x + (int16_t)x;
    x = (int16_t)t;
    if (t != (int16_t)t)
        goto over;
    t = (int32_t)y * y;                          /* y */
    y = (int16_t)(t >> 16);
    t = (int16_t)y + (int16_t)y;
    y = (int16_t)t;
    if (t != (int16_t)t)
        goto over;
    t = (int16_t)y + (int16_t)x;
    y = (int16_t)t;
    if (t != (int16_t)t)
        goto over;
    t = (int16_t)y + (int16_t)z;
    if (t == (int16_t)t)
        goto done;
over:
    ov = 1;
done:
    g = G;
    M32(g + 0x1c) = (uint32_t)ov;               /* add cx,0xffff / adc ax,ax */
    M16(g + 0x1280) = M16(g + 0xcde);
    M16(g + 0x1282) = M16(g + 0xce2);
    M16(g + 0x1284) = M16(g + 0xce6);
    M16(V(0x206f9159)) = 0;
    return ov;
}

/* 0x206e62f4 -- an object's tests and its eye: past the range (+4,
 * against the distance's top bytes GLOBAL +0xd4d/+0xd4f), GLOBAL +0xe04
 * counts down and the answer is 1; out of view by its radius (+6), 1
 * without the count.  Otherwise object_eye(). */
static int object_tests(void)
{
    uint16_t range = M16(esi + 4);

    if (range != 0) {
        uint32_t g = G;

        if (M8(g + 0xd4f) != 0)
            goto reject;
        if (M16(g + 0xd4d) > range)
            goto reject;
    }
    {
        uint16_t radius = M16(esi + 6);

        if (radius != 0 && sphere_in_eye(radius) == 0)
            return 1;                           /* 0x206e631f, not counted */
    }
    return object_eye();
reject:
    M16(G + 0xe04) -= 1;
    return 1;
}

/* 0x206e6286 -- place the object whose position is at eax (packed, or a
 * record with 0x206fd8be's bit), at the shift bl and scale ebx: GLOBAL
 * +0xe04 cleared, +0x31c and +0x320 set; from the queue instead when
 * 0x206f917c is set and the one-shot word at +8 (taken and cleared) names
 * an entry, its tests skipped then.  1 for not drawn. */
static int place_object(fs98_addr position, uint32_t scale)
{
    uint32_t g = G;

    M16(g + 0xe04) = 0;
    M8(g + 0x31c) = (uint8_t)scale;
    M32(g + 0x320) = scale;
    if (M16(V(0x206f917c)) != 0) {
        uint16_t w = M16(esi + 8);

        M16(esi + 8) = 0;
        if (w != 0) {
            M16(V(0x206fd8be)) = 0;
            object_from_queue(w);
            M16(V(0x206f917e)) = 0;
            M16(V(0x206f9180)) = 0;
            return object_eye();
        }
    }
    position = unpack_position(position);
    object_relative(position);
    (void)object_distance();
    M16(esi + 8) = 0;
    return object_tests();
}

/* The target, the signed word at +2 from the counter. */
static void object_target(void)
{
    ebx = M32(V(0x206f9126));
    SET_AX(M16(ebx + 2));
    eax = (uint32_t)(int32_t)(int16_t)AX;
    ebx += eax;
    M32(V(0x206f9126)) = ebx;
}

/* 0x206e6260 -- 0x2f, an object at a packed position (+0xe) at the scale
 * dword +0xa; on to the target when not drawn, past 0x20 bytes otherwise. */
static void op_object(void)
{
    uint32_t scale = M32(esi + 0xa);
    fs98_addr position = esi + 0xe;

    if (place_object(position, scale)) {
        object_target();
        return;
    }
    M32(V(0x206f9126)) += 0x20;
}

/* 0x206e6bdf -- 0x77, the same with the altitude's words first replaced,
 * in the program, by those at 0x206f91d9..0x206f91dd. */
static void op_object_ground(void)
{
    uint16_t w0 = M16(V(0x206f91d9)), w1 = M16(V(0x206f91db)), w2 = M16(V(0x206f91dd));

    M16(esi + 0x1a) = w0;
    M16(esi + 0x1c) = w1;
    M16(esi + 0x1e) = w2;
    op_object();
}

/* 0x206e6494 -- 0x4c, an object at the record a variable (+0xe) holds. */
static void op_object_var(void)
{
    fs98_addr position;
    uint32_t scale;

    variable_at(esi + 0xe);
    position = ebx;
    scale = M32(esi + 0xa);
    M16(V(0x206fd8be)) = 1;
    if (place_object(position, scale)) {
        object_target();
        return;
    }
    M32(V(0x206f9126)) += 0x10;
}

/* 0x206e6c28 -- 0x83, the tests and eye again for the object last placed,
 * at the scale dword +8. */
static void op_object_again(void)
{
    uint32_t g = G;

    M32(g + 0x320) = M32(esi + 8);
    if (object_tests()) {
        object_target();
        return;
    }
    M32(V(0x206f9126)) += 0xc;
}

/* 0x206e64ed / 0x206e658a -- 0x3a and 0x3c, an object's range and sphere
 * without placing its eye: the one-shot word at +8 (taken) names a queue
 * entry, or the object at the record a variable (+0xa) holds (0x3a) or at
 * a packed position (+0xa, 0x3c) is made relative; then past the range
 * (+4) or out of view by the radius (+6), to the target; past 0xc bytes
 * (0x3a) or 0x1c (0x3c) otherwise. */
static void object_check(int packed)
{
    uint32_t len = packed ? 0x1c : 0xc;
    int32_t offset = (int32_t)(int16_t)M16(esi + 8);   /* xchg [esi+8],ax / cwde */
    uint32_t p = esi;   /* the program pointer: the entry esi, reloaded at 0x6534/0x65b0 after the distance */

    /* RETAIL BUG (kept): G3D-4 -- the one-shot word is exchanged in the program being run. */
    M16(esi + 8) = 0;
    if (offset != 0) {
        object_from_queue((uint32_t)offset);
        M32(V(0x206f9126)) += len;
        return;
    }
    {
        fs98_addr record;

        if (packed)
            record = unpack_position(esi + 0xa);
        else {
            variable_at(esi + 0xa);
            record = ebx;
        }
        object_relative(record);
    }
    if (M16(p + 4) != 0) {
        (void)object_distance();
        p = M32(V(0x206f9126));        /* 0x206e6534 / 0x206e65b0 */
        {
            uint32_t g = G;

            if (M8(g + 0xd4f) != 0)
                goto target;
            {
                uint16_t r4 = M16(p + 4);
                uint16_t d4d = M16(g + 0xd4d);

                if (r4 < d4d)
                    goto target;
            }
        }
    }
    {
        uint16_t radius = M16(p + 6);   /* 0x206e6556: the entry esi, or the reloaded pointer */

        if (radius != 0 && sphere_in_eye(radius) == 0)
            goto target;
    }
    M32(V(0x206f9126)) += len;
    return;
target:
    {
        uint32_t p = M32(V(0x206f9126));

        M32(V(0x206f9126)) = p + (uint32_t)(int32_t)(int16_t)M16(p + 2);
    }
}

static void op_object_check_var(void) { object_check(0); }
static void op_object_check_packed(void) { object_check(1); }


/* ---- the depth queue: .text+0x4d60..+0x5253 ------------------------------------------ */

/* The queue (0x206fd87c, made by queue_alloc()): +0 its capacity, +4 its
 * count, +8 the sorted pointers (at +0x14), +0xc the entries after them,
 * +0x10 the next free entry.  An entry, 0x2c bytes: +0 the model, +4 its
 * distance (the sort key), +8 the context it runs in, +0xe/+0x16/+0x1e
 * the object's 48-bit offsets, +0x24 0x206f919c, +0x28 the address of the
 * one-shot word its first instruction keeps. */

/* 0x206e5e1d -- where distance eax goes among the sorted pointers: a
 * binary search, esi the slot (an equal one, or where it would go). */
static void queue_search(void)
{
    edi = M32(V(0x206fd87c));
    esi = M32(edi + 8);
    ecx = M32(edi + 4);
    ecx <<= 2;
    ecx += esi;
    while (esi < ecx) {
        ebx = ecx;
        ebx -= esi;
        ebx >>= 3;
        ebx <<= 2;
        ebx += esi;
        edi = M32(ebx);
        if (eax == M32(edi + 4)) {
            esi = ebx;
            return;
        }
        if (eax > M32(edi + 4))
            esi = ebx + 4;
        else
            ecx = ebx;
    }
    esi = ecx;
}

/* 0x206e5e56 -- an entry (edi) for the model at esi: its first instruction,
 * after a context (0x89, which replaces the entry's), must be an object
 * (0x3a, 0x4c, 0x3c, 0x2f, 0x77; 0x77's altitude dword written first).  The
 * object made relative, its offsets and distance kept, then its range and
 * sphere tested; 1 when it is not to be queued.  0x206f91b7 is kept round
 * it.
 *
 * Retail's answer to any other first instruction (0x206e5eae) leaves the
 * instruction's address pushed: it pops that into 0x206f91b7 and returns
 * to the old context as a code address.  Here it pops both and answers 1,
 * a deliberate fix of a crash (docs/modules/g3d.md). */
/* 0x206e686c's ECX and EDX, read on queue_prepare's refusal paths and
 * republished by +0x38: GLOBAL +0x2fc, and the altitude's and latitude's
 * top words.  Deleted when g2x converts queue_prepare. */
static void publish_relative(void)
{
    uint32_t g = G;

    ecx = g + 0x2fc;
    edx = (uint32_t)M16(g + 0x30e) << 16 | M16(g + 0x31a);
}

static int queue_prepare(void)
{
    uint32_t keep_ctx, keep_esi;

    esi += 2;
    SET_BX(M16(esi));
    keep_ctx = M32(V(0x206f91b7));
    if (BX == 0x89) {
        eax = M32(esi + 2);
        M32(V(0x206f91b7)) = eax;
        esi += 6;
        SET_BX(M16(esi));
    } else {
        eax = M32(edi + 8);
        M32(V(0x206f91b7)) = eax;
    }
    keep_esi = esi;
    SET_AX(M16(esi + 0xa));
    if (BX == 0x3a)
        goto variable;
    SET_AX(M16(esi + 0xe));
    if (BX == 0x4c)
        goto variable;
    eax = esi + 0xa;
    if (BX == 0x3c)
        goto packed;
    eax = esi + 0xe;
    if (BX == 0x2f)
        goto packed;
    if (BX != 0x77) {
        /* RETAIL BUG (fixed, not kept): G3D-13 -- retail pops the instruction's address into 0x206f91b7 and
         * returns to the old context as a code address; ours restores the context and refuses the model. */
        M32(V(0x206f91b7)) = keep_ctx;
        return 1;
    }
    M32(esi + 0x1a) = M32(V(0x206f91d9));
packed:
    eax = unpack_position(eax);
    goto relative;
variable:
    ebx = (uint32_t)(int32_t)(int16_t)AX;
    variable();
    eax = ebx;
relative:
    {
        uint32_t e = edi;

        object_relative(eax);
        publish_relative();
        edi = e;
    }
    esi = G;
    SET_AX(M16(esi + 0x2fe));
    M16(edi + 0xe) = AX;
    eax = M32(esi + 0x300);
    M32(edi + 0x10) = eax;
    SET_AX(M16(esi + 0x30a));
    M16(edi + 0x16) = AX;
    eax = M32(esi + 0x30c);
    M32(edi + 0x18) = eax;
    SET_AX(M16(esi + 0x316));
    M16(edi + 0x1e) = AX;
    eax = M32(esi + 0x318);
    M32(edi + 0x20) = eax;
    {
        uint32_t e = edi;

        eax = object_distance();
        edi = e;
    }
    M32(edi + 4) = eax;
    esi = keep_esi;
    SET_BX(M16(esi + 4));
    if (BX != 0) {
        if (eax > 0xffffff)
            goto fail;
        edx = (edx << 24) | (eax >> 8);         /* shld edx,eax,0x18 */
        SET_CX(DX);
        if (BX < CX)
            goto fail;
    }
    SET_BX(M16(esi + 6));
    if (BX != 0) {
        uint32_t a = eax, d = edx, si = esi, di = edi, bp = ebp;
        uint16_t in;

        SET_AX(BX);
        sphere_in_eye(BX);
        in = AX;
        ebp = bp, edi = di, esi = si, edx = d, eax = a;
        if (in == 0)
            goto fail;
    }
    ebx = esi + 8;
    M32(edi + 0x28) = ebx;
    M32(V(0x206f91b7)) = keep_ctx;
    return 0;
fail:
    M32(V(0x206f91b7)) = keep_ctx;
    return 1;
}

/* 0x206e5d60 -- +0x38: queue the 'v' model at `model` (its key the
 * context it runs in), sorted by distance.  The queue holds up to the
 * table at 0x206fd864's entry for GLOBAL +0xb60 (unclamped here), at most
 * its capacity; full, the farthest entry is dropped and its place reused.
 * An entry that is not to be queued gives back the newest place -- the
 * next free one, even when it reused the farthest's. */
static void queue_model(uint32_t model, uint32_t key)
{
    uint32_t keep_ebx = ebx, keep_esi = esi, keep_edi = edi, keep_ebp = ebp;
    uint32_t queue, entry;

    if (M32(V(0x206fd87c)) == 0)
        goto out;
    eax = model;
    if (M16(eax) != 0x76)
        goto out;
    edi = G;
    ebx = M32(edi + 0xb60);
    edi = M32(V(0x206fd87c));
    edx = M32(V(0x206fd864) + ebx * 4);
    if (edx > M32(edi))
        edx = M32(edi);
    M32(V(0x206fd878)) = edx;
    ebx = M32(edi + 0x10);
    if (edx <= M32(edi + 4)) {
        edx--;
        M32(edi + 4) -= 1;
        ebx = M32(edi + 8);
        ebx = M32(ebx + edx * 4);
    } else {
        M32(edi + 0x10) += 0x2c;
    }
    eax = model;
    M32(ebx) = eax;
    eax = key;
    M32(ebx + 8) = eax;
    eax = M32(V(0x206f919c));
    M32(ebx + 0x24) = eax;
    queue = edi, entry = ebx;
    esi = model;
    edi = ebx;
    if (queue_prepare()) {
        ebx = entry, edi = queue;
        M32(edi + 0x10) -= 0x2c;
        goto out;
    }
    ebx = entry, edi = queue;
    queue_search();
    ebx = entry, edi = queue;
    eax = M32(edi + 4);
    ecx = M32(edi + 8);
    eax <<= 2;
    ecx += eax;
    edi = ecx;
    ecx -= esi;
    ecx = sar32(ecx, 2);
    if (ecx != 0) {                             /* std / rep movsd */
        esi = edi - 4;
        do {
            M32(edi) = M32(esi);
            edi -= 4;
            esi -= 4;
        } while (--ecx != 0);
    }
    M32(edi) = ebx;
    edi = queue;
    M32(edi + 4) += 1;
out:
    ebp = keep_ebp, edi = keep_edi, esi = keep_esi, ebx = keep_ebx;
}

SERVICE(queue_model_svc, 8);
static void queue_model_svc_body(const uint32_t *arg)
{
    queue_model(arg[0], arg[1]);
}

/* 0x206e5f91 -- the first ecx entries, farthest first, each whose altitude
 * offset's integer dword (+0x18) is above 0x206f91a3 and not above
 * 0x206f91a7: its offset in the queue written to its one-shot word, its
 * 0x206f919c and context set, the scale word cleared, and the model run
 * (+0x1c), counted in 0x206fd884. */
static void queue_drain(void)
{
    esi = ecx;
    esi <<= 2;
    esi += M32(edi + 8);
    edi = ecx;
    do {
        esi -= 4;
        edx = M32(esi);
        eax = M32(edx + 0x18);
        if ((int32_t)eax > (int32_t)M32(V(0x206f91a3)) &&
            (int32_t)eax <= (int32_t)M32(V(0x206f91a7))) {
            uint32_t b = ebx, si = esi, di = edi, bp = ebp;

            eax = edx;
            eax -= M32(V(0x206fd87c));
            ebx = M32(edx + 0x28);
            M16(ebx) = AX;
            eax = M32(edx + 0x24);
            M32(V(0x206f919c)) = eax;
            ebx = M32(edx + 8);
            eax = M32(edx);
            M32(V(0x206fd884)) += 1;
            M16(V(0x206f9159)) = 0;
            M32(V(0x206f91b7)) = ebx;
            run_program(eax, edi);
            ebp = bp, edi = di, esi = si, ebx = b;
        }
    } while (--edi != 0);
    M32(V(0x206f919c)) = 0;
}

/* 0x206e600f -- +0x34: draw the queued entries whose altitude offsets are
 * in (nearest, farthest] -- all but the farthest when the queue is at its limit --
 * with 0x206f917c set, so their objects come from the queue; emptied after
 * when `reset`.  Returns how many were drawn. */
static uint32_t queue_draw(uint32_t farthest, uint32_t nearest, uint32_t reset)
{
    uint32_t keep_ebx = ebx, keep_esi = esi, keep_edi = edi, keep_ebp = ebp;

    M32(V(0x206fd884)) = 0;
    M32(V(0x206f91a7)) = farthest;
    M32(V(0x206f91a3)) = nearest;
    M16(V(0x206f917c)) = 1;
    edi = G;
    ebx = M32(edi + 0xb60);
    ecx = M32(V(0x206fd864) + ebx * 4);
    edi = M32(V(0x206fd87c));
    if (ecx > M32(edi))
        ecx = M32(edi);
    M32(V(0x206fd878)) = ecx;
    ecx = M32(edi + 4);
    if (ecx >= M32(V(0x206fd878)))
        ecx--;
    if (ecx != 0)
        queue_drain();
    ecx = reset;
    if (ecx != 0)
        queue_alloc();
    M16(V(0x206f917c)) = 0;
    eax = M32(V(0x206fd884));
    ebp = keep_ebp, edi = keep_edi, esi = keep_esi, ebx = keep_ebx;
    return eax;
}

SERVICE(queue_draw_svc, 12);
static void queue_draw_svc_body(const uint32_t *arg)
{
    queue_draw(arg[0], arg[1], arg[2]);
}

/* 0x206e5ff7 -- +0x30: the whole queue, emptied after. */
SERVICE(queue_draw_all, 0);
static void queue_draw_all_body(const uint32_t *arg)
{
    (void)arg;
    queue_draw(0x7fffffff, 0x80000001, 1);
}

/* 0x206e61ef -- queue the model at eax in the second queue (0x206fd880,
 * made on first use), swapped in for it. */
static void queue_second(void)
{
    uint32_t keep = M32(V(0x206fd87c));

    edx = M32(V(0x206fd880));
    M32(V(0x206fd87c)) = edx;
    if (edx == 0) {
        uint32_t a = eax;

        queue_alloc();
        eax = a;
    }
    queue_model(eax, 0);
    eax = M32(V(0x206fd87c));
    M32(V(0x206fd880)) = eax;
    M32(V(0x206fd87c)) = keep;
}

/* 0x206e4259 / 0x206e4279 -- 0x32 and 0x2b, queue the model at a signed
 * word (0x32) or dword (0x2b) offset from the opcode, in the current
 * context; past four or six bytes. */
static void op_queue(void)
{
    esi += 2;
    lods16();
    eax = (uint32_t)(int32_t)(int16_t)AX;
    eax += M32(V(0x206f9126));
    queue_model(eax, M32(V(0x206f91b7)));
    M32(V(0x206f9126)) += 4;
}

static void op_queue_far(void)
{
    esi += 2;
    lods32();
    eax += M32(V(0x206f9126));
    queue_model(eax, M32(V(0x206f91b7)));
    M32(V(0x206f9126)) += 6;
}

/* 0x206f1a5b -- 0x75, queue the model at a signed word offset in the
 * second queue; past four bytes. */
static void op_queue_second(void)
{
    eax = (uint32_t)(int32_t)(int16_t)M16(esi + 2);
    eax += esi;
    esi += 4;
    M32(V(0x206f9126)) = esi;
    queue_second();
}

/* 0x206ea861 -- 0x5a: the program at the signed word offset from +2 run
 * nested; when it set 0x206fdc37 the model at the offset from the opcode
 * is queued.  Past four bytes either way. */
static void op_run_and_queue(void)
{
    uint32_t keep;

    M16(V(0x206fdc37)) = 0;
    eax = 0;
    keep = esi;
    esi += 2;
    lods16();
    eax += esi;
    eax -= 2;
    M32(V(0x206f9126)) = eax;
    interpret();
    esi = keep;
    if (M16(V(0x206fdc37)) == 0) {
        esi += 4;                               /* 0x206ea8a8 */
        M32(V(0x206f9126)) = esi;
        return;
    }
    eax = 0;
    esi += 2;
    lods16();
    eax += esi;
    eax -= 4;
    M32(V(0x206f9126)) = esi;
    queue_model(eax, 0);
}


/* ---- shadows: .text+0x6047..+0x61d4, +0x77d1..+0x79b3 -------------------------------- */

/* 0x206e70f5 -- the point through the sun's matrix (GLOBAL +0xcfa.., 1.15
 * words), each row a 32-bit sum of 16x16 products doubled, its high word:
 * no saturation, unlike turn_word().  The point is kept at 0x206f912e.. and
 * read back for each row. */
static point_words sun_rotate(point_words words)
{
    static const uint32_t row[3] = { 0xcfa, 0xd00, 0xd06 };
    uint16_t out[3];
    uint32_t g, i;

    M16(V(0x206f912e)) = words.x;
    M16(V(0x206f9130)) = words.y;
    M16(V(0x206f9132)) = words.z;
    g = G;
    for (i = 0; i < 3; i++) {
        uint32_t sum = (uint32_t)((int32_t)(int16_t)M16(V(0x206f912e)) * (int16_t)M16(g + row[i]));

        sum += (uint32_t)((int32_t)(int16_t)M16(V(0x206f9130)) * (int16_t)M16(g + row[i] + 2));
        sum += (uint32_t)((int32_t)(int16_t)M16(V(0x206f9132)) * (int16_t)M16(g + row[i] + 4));
        out[i] = (uint16_t)((sum << 1) >> 16);
    }
    return (point_words){out[0], out[1], out[2]};
}

/* a word times the word at 0x206fd8e7, the product's middle word */
static uint16_t scaled_word(uint16_t word)
{
    return (uint16_t)((uint32_t)((int32_t)(int16_t)word * (int16_t)M16(V(0x206fd8e7))) >> 8);
}

/* 0x206e897f -- the point times the word at 0x206fd8e7. */
static point_words shadow_scale(point_words words)
{
    words.z = scaled_word(words.z);
    words.y = scaled_word(words.y);
    words.x = scaled_word(words.x);
    return words;
}

/* x - height * sun / the sun's y, wrapped, then clamped to +-0x7fff */
static uint16_t along_sun(uint32_t g, uint16_t x, uint32_t sun, uint16_t height)
{
    uint32_t quotient = over_sun(g, sun, (uint32_t)(int32_t)(int16_t)height);
    int32_t moved = (int32_t)((uint32_t)(int32_t)(int16_t)x - quotient);

    if (moved > 0x7fff)
        moved = 0x7fff;
    if (moved < -0x7fff)
        moved = -0x7fff;
    return (uint16_t)moved;
}

/* 0x206e7047 -- in the map, the point down the sun onto the ground (y 0),
 * through the sun's matrix first when 0x206f91bd is set and shadow_scale()
 * after when 0x206fd8dd is. */
static point_words onto_ground(point_words words)
{
    uint32_t g = G;

    if (M16(g + 0xdca) == 0)
        return words;
    if (M16(V(0x206f91bd)) != 0)
        words = sun_rotate(words);
    g = G;
    words.x = along_sun(g, words.x, 0xb2a, words.y);
    words.z = along_sun(g, words.z, 0xb32, words.y);
    words.y = 0;
    if (M16(V(0x206fd8dd)) != 0)
        words = shadow_scale(words);
    return words;
}

/* 0x206e3e4b -- 0x1a, points into the table from an index for a count,
 * onto the ground in the map; each point's shift byte at +0xd. */
static void op_ground_points(void)
{
    uint32_t cursor = esi + 2;
    uint32_t index = M16(cursor);
    uint32_t destination = M32(V(0x206f912a)) + 16u * index;
    uint32_t count = M16(cursor + 2);

    cursor += 4;
    eax = (destination & 0xffff0000u) | count;
    ecx = count;
    do {
        point_words words;

        esi = cursor;
        words = onto_ground(read_point_words(cursor));
        (void)transform_words(words, destination);
        SET_AL(M8(V(0x206f9122)));
        M8(destination + 0xd) = AL;
        cursor += 6;
        destination += 16;
        esi = cursor;
        edi = destination;
        ecx = --count;
    } while (count != 0);
    M32(V(0x206f9126)) = cursor;
}

/* 0x206e6e0b -- 0x29, the same with a normal after each point: its shade
 * (the ambient level plus the light over the rest) to the point's +0xe.
 * dec ecx / jne: a count of 0 walks four billion. */
static void op_shaded_points(void)
{
    uint32_t cursor = esi + 2;
    uint32_t index = M16(cursor);
    uint32_t destination = M32(V(0x206f912a)) + 16u * index;
    uint32_t count = M16(cursor + 2);

    cursor += 4;
    eax = (destination & 0xffff0000u) | count;
    ecx = count;
    do {
        point_words words;
        uint16_t light, range;
        uint32_t doubled;

        esi = cursor;
        M8(V(0x206f9122)) = 0;
        words = onto_ground(read_point_words(cursor));
        (void)transform_words(words, destination);
        esi = cursor + 6;
        light = shade_core(cursor + 6);
        range = (uint16_t)(0x7fff - M16(V(0x206f91bb)));
        SET_BX(range);
        doubled = (uint32_t)((int32_t)(int16_t)light * (int16_t)range) << 1;
        SET_AX(doubled);
        SET_DX((doubled >> 16) + M16(V(0x206f91bb)));
        M16(destination + 0xe) = DX;
        cursor += 12;
        destination += 16;
        esi = cursor;
        edi = destination;
        ecx = --count;
    } while (count != 0);
    M32(V(0x206f9126)) = cursor;
}

/* The program a call names: the signed word offset at `operand`, from the
 * counter. */
static uint32_t call_target(uint32_t operand)
{
    uint32_t displacement = (uint32_t)(int32_t)(int16_t)M16(operand);

    return M32(PROGRAM_PC) + displacement;
}

/* A turned call's or a shadow's program, the counter kept round it.  The
 * points go to GLOBAL: every one of these runs enters with edi there. */
static void run_nested(uint32_t target, uint32_t g)
{
    uint32_t keep = M32(PROGRAM_PC);

    M32(PROGRAM_PC) = target;
    dispatch_program(target, g);
    M32(PROGRAM_PC) = keep;
}

/* The angles in a record (+2 pitch, +6 bank, +0xa heading, all three read
 * before the first store) to GLOBAL +0x5ca/+0x5ce/+0x5d2, and the sun's
 * matrix (GLOBAL +0xcfa) from them through WINDOW +0x2c. */
static void sun_matrix_from(uint32_t g, uint32_t record)
{
    uint16_t pitch = M16(record + 2), heading = M16(record + 0xa), bank = M16(record + 6);

    M16(g + 0x5ca) = pitch;
    M16(g + 0x5ce) = bank;
    M16(g + 0x5d2) = heading;
    (void)IMP4(WINDOW, 0x2c, pitch, bank, heading, g + 0xcfa);
}

/* 0x206e87d1 -- 0x4a, a shadow: with GLOBAL +0x390 at 2 or more, +0x28c
 * set and +0x116e's low bits clear, the sun's matrix (GLOBAL +0xcfa) from
 * the angles in the variable's record (+2 pitch, +6 bank, +0xa heading,
 * also to GLOBAL +0x5ca/+0x5ce/+0x5d2), the sun's direction (+6..) through
 * it to GLOBAL +0xb2a..; then, the sun's y below -0x400, the program at
 * the target run as in the map with 0x206f91bd and 0x206fd8dd up; all of
 * it put back after, GLOBAL +0x3a8 cleared.  Past 0xc bytes. */
static void op_shadow_run(void)
{
    static const uint32_t at[7] = { 0x5ca, 0x5ce, 0x5d2, 0xb2a, 0xb2e, 0xb32, 0xb34 };
    uint32_t instruction = esi, g = G, target, i;
    uint16_t keep[7];
    point_words sun;

    if (M32(g + 0x390) < 2 || M32(g + 0x28c) == 0 || (M16(g + 0x116e) & 3))
        goto on;
    target = call_target(instruction + 2);
    for (i = 0; i < 7; i++)
        keep[i] = M16(g + at[i]);
    sun_matrix_from(g, contextual_address(instruction + 4));
    sun = sun_rotate(read_point_words(instruction + 6));
    g = G;
    M16(g + 0xb2a) = sun.x;
    M16(g + 0xb2e) = sun.y;
    M16(g + 0xb32) = sun.z;
    M16(V(0x206f91bd)) += 1;
    M16(g + 0xdca) += 1;
    M16(V(0x206fd8dd)) += 1;
    if ((int16_t)sun.y < -0x400)
        run_nested(target, g);
    g = G;
    for (i = 7; i-- > 0; )
        M16(g + at[i]) = keep[i];
    M16(V(0x206fd8dd)) -= 1;
    M16(V(0x206f91bd)) -= 1;
    M16(g + 0xdca) -= 1;
    M16(g + 0x3a8) = 0;
on:
    M32(PROGRAM_PC) += 0xc;
}


/* ---- meshes: .text+0x16d0..+0x17ee, +0x3492..+0x359c (compiled C) -------------- */

/* 0x206e4492 -- a mesh's plane (normal, distance at p): all zero draws it
 * as it is; otherwise not when the eye is behind it, and shaded outside
 * the map.  In the map a mesh is drawn only with GLOBAL +0x1298 clear,
 * GLOBAL +0x3c0 0x6800.  1 to draw. */
static int mesh_facing(uint32_t p)
{
    uint32_t keep_ebx = ebx, keep_esi = esi, keep_edi = edi;
    int draw = 1;

    esi = p;
    eax = 0;
    if (M32(esi) == 0 && M32(esi + 4) == 0 && M16(esi + 8) == 0) {
        edi = G;
        if (M16(edi + 0xdca) != 0)
            goto map;
        goto out;
    }
    uint32_t behind = plane_facing_core(p);

    eax = 0;
    if (behind) {
        draw = 0;
        goto out;
    }
    edi = G;
    if (M16(edi + 0xdca) != 0)
        goto map;
    shade_colour_core(shade_core(p));
    goto out;
map:
    if (M32(edi + 0x1298) != 0) {
        draw = 0;
        goto out;
    }
    M32(edi + 0x3c0) = 0x6800;
out:
    eax = draw;
    edi = keep_edi, esi = keep_esi, ebx = keep_ebx;
    return draw;
}

/* 0x206e450a -- a triangle of table points, a surface of its own (the
 * surface handler's counter step taken back). */
static void mesh_triangle(uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t keep_ebx = ebx, keep_ebp = ebp, keep_esi = esi, keep_edi = edi;

    op_surface();
    M32(V(0x206f9126)) -= 2;
    eax = a;
    indexed_flat_first(a);
    eax = b;
    indexed_flat_next(b);
    eax = c;
    indexed_flat_next(c);
    polygon_close();
    edi = keep_edi, esi = keep_esi, ebp = keep_ebp, ebx = keep_ebx;
}

/* 0x206e4541 -- a new surface; the next vertex is its first (0x206fd6cc). */
static void mesh_surface(void)
{
    uint32_t keep_ebx = ebx, keep_esi = esi, keep_edi = edi;

    M32(V(0x206fd6cc)) = 1;
    op_surface();
    M32(V(0x206f9126)) -= 2;
    edi = keep_edi, esi = keep_esi, ebx = keep_ebx;
}

/* 0x206e455e -- a table point as the surface's first vertex or its next. */
static void mesh_vertex(uint32_t index)
{
    uint32_t keep_ebx = ebx, keep_ebp = ebp, keep_esi = esi, keep_edi = edi;

    eax = index;                                /* retail passes it in EAX */
    if (M32(V(0x206fd6cc)) == 1) {
        indexed_flat_first(index);
        M32(V(0x206fd6cc)) = 0;
    } else {
        indexed_flat_next(index);
    }
    edi = keep_edi, esi = keep_esi, ebp = keep_ebp, ebx = keep_ebx;
}

/* 0x206e458f */
static void mesh_close(void)
{
    uint32_t keep_ebx = ebx, keep_ebp = ebp, keep_esi = esi, keep_edi = edi;

    polygon_close();
    edi = keep_edi, esi = keep_esi, ebp = keep_ebp, ebx = keep_ebx;
}

/* 0x206e26d0 -- 0x90, a mesh: a byte count (+2), a plane (+4), a base
 * index (+0xe), then index bytes, each plus the base.  With GLOBAL +0x12a4
 * bit 4, a fan of triangles: a byte with its top bit starts a new centre
 * (its low bits) and edge (the byte after); each byte after makes a
 * triangle of the centre, the last vertex and its own, the last vertex
 * then.  Otherwise polygons: a byte with its top bit closes the last and
 * starts another with it and the byte after; each byte after adds a vertex.
 * The counter goes past the bytes, to an even address.
 *
 * Retail keeps the fan's centre in a local the call to the plane's test
 * moves out from under it (RETAIL BUG (kept): G3D-16; its ret 4 shifts the frame by the argument it
 * pops): the centre starts as whatever was in the stack slot, the count's
 * slot is read for the count.  So a fan whose first byte lacks its top bit
 * draws from a centre nothing set -- not reproducible (it starts 0 here),
 * and g3ddiff never generates one. */
static void mesh_fan(fs98_addr stream, uint16_t count, uint32_t base)
{
    uint32_t consumed = 0;
    uint32_t centre = 0, last = 0;

    while (consumed < count) {
        uint8_t marker = M8(stream + consumed);

        /* RETAIL BUG (kept): G3D-15 -- a marker reads the next byte whatever the count; a first byte without
         * the marker draws from a centre nothing set (G3D-16, zero here). */
        if (marker & 0x80) {
            centre = (marker & 0x7fu) + base;
            last = M8(stream + consumed + 1) + base;
            consumed += 2;
        }
        uint32_t current = M8(stream + consumed) + base;

        consumed++;
        mesh_triangle(centre, last, current);
        last = current;
    }
}

static void mesh_polygons(fs98_addr stream, uint16_t count, uint32_t base)
{
    uint32_t consumed = 0;

    M16(V(0x206fd6c8)) = 0xffff;
    mesh_surface();
    while (consumed < count) {
        if (M8(stream + consumed) & 0x80) {
            if (consumed != 0) {
                mesh_close();
                M16(V(0x206fd6c8)) = 0xffff;
                mesh_surface();
            }
            /* Reload after close/open, and read the whole group even if
             * the count ends inside it. RETAIL BUG (kept): G3D-15 */
            uint32_t first = (M8(stream + consumed) & 0x7fu) + base;

            consumed++;
            mesh_vertex(first);
            uint32_t second = M8(stream + consumed) + base;

            consumed++;
            mesh_vertex(second);
        }
        uint32_t current = M8(stream + consumed) + base;

        consumed++;
        mesh_vertex(current);
    }
    mesh_close();
}

static fs98_addr mesh_end(fs98_addr late_program, uint16_t count)
{
    return (late_program + count + 0x10u) & ~1u;
}

static void op_mesh(void)
{
    fs98_addr program = M32(V(0x206f9126));
    uint16_t count = M16(program + 2);

    if (mesh_facing(program + 4)) {
        uint32_t base = M8(program + 0xe);
        fs98_addr stream = program + 0xf;

        if (M8(G + 0x12a4) & 0x10)
            mesh_fan(stream, count, base);
        else
            mesh_polygons(stream, count, base);
    }
    M8(V(0x206f9125)) = 0;
    M16(G + 0xc90) = 0;
    fs98_addr late_program = M32(V(0x206f9126));

    eax = mesh_end(late_program, count);
    M32(V(0x206f9126)) = eax;
}


/* ---- lights: .text+0x13ff0..+0x141fa ---------------------------------------------- */

/* a light's word less an eye coordinate, read as two words, made positive */
static uint32_t light_axis(uint16_t at, uint32_t eye)
{
    uint16_t low = M16(eye), high = M16(eye + 2);

    return absolute(((uint32_t)at << 16) - ((uint32_t)high << 16 | low));
}

/* 0x206f514f -- the light's distance from the eye, roughly: each axis's
 * 16.16 difference from the eye made positive, the larger of x and z (by
 * integer word, x when equal) four times over, the three summed and
 * quartered; the integer word. */
static uint16_t light_distance(uint32_t program)
{
    uint16_t at = M16(program + 4);
    uint32_t g = G;
    uint32_t x = light_axis(at, g + 0xcdc);

    at = M16(program + 8);
    uint32_t z = light_axis(at, g + 0xce4);

    if ((z >> 16) > (x >> 16))                  /* cmp bp,ax / ja */
        z <<= 2;
    else
        x <<= 2;
    at = M16(program + 6);
    uint32_t y = light_axis(at, g + 0xce0);

    return (uint16_t)(sar32(x + z + y, 2) >> 16);
}

/* a projected word: at * the scale cell / divisor, plus the centre cell */
static uint16_t light_screen(uint16_t at, uint32_t scale, uint16_t divisor, uint32_t centre)
{
    uint32_t product = (uint32_t)((int32_t)(int16_t)at * (int16_t)M16(V(scale)));
    uint16_t quotient = fs98_idiv16((uint16_t)(product >> 16), (uint16_t)product, divisor, NULL);

    return (uint16_t)(quotient + M16(V(centre)));
}

/* 0x206f4ff0 -- 0x28, a light of a size (the operand's high byte; none
 * below 1): size 1 a point; larger, projected (inside twice its z) and
 * drawn through HG2D +0x84 at 0xc80 over its distance times the size word
 * (the size byte and the byte after it) >> 8, at most 0x60.  The counter
 * kept round it and on past ten bytes. */
static void op_light_point(void)
{
    uint32_t keep_pc = M32(PROGRAM_PC), program = esi;
    uint8_t size = (uint8_t)(M16(program + 2) >> 8);

    if (size < 1)
        goto done;
    M8(V(0x206fd19e)) = size;
    flat_stream_point decoded = point_from_esi(program + 4, V(0x206f90c0));

    if (size == 1) {
        (void)point(decoded.vertex);
        goto done;
    }
    uint32_t view = M32(G + 0x1198);

    M16(V(0x206fd1bc)) = (uint16_t)M32(view);
    M16(V(0x206fd1b8)) = (uint16_t)M32(view + 4);
    M16(V(0x206fd1be)) = (uint16_t)M32(view + 8);
    M16(V(0x206fd1ba)) = (uint16_t)M32(view + 0xc);
    uint16_t x = M16(V(0x206f90c2)), y = M16(V(0x206f90c6)), bound = (uint16_t)(M16(V(0x206f90ca)) << 1);

    if ((int16_t)((int16_t)x < 0 ? ~x : x) >= (int16_t)bound || (int16_t)((int16_t)y < 0 ? ~y : y) >= (int16_t)bound)
        goto done;
    uint16_t divisor = (uint16_t)((bound >> 1) + 1);
    uint16_t screen_x = light_screen(x, 0x206fd1bc, divisor, 0x206fd1b8);
    uint16_t screen_y = light_screen(y, 0x206fd1be, divisor, 0x206fd1ba);
    uint16_t distance = light_distance(program);

    if (distance < 1)
        distance = 1;
    uint32_t scaled = fs98_div16(0, 0xc80, distance, NULL);

    scaled *= M16(V(0x206fd19e));
    uint16_t drawn = (uint16_t)(scaled >> 8);

    if ((int16_t)drawn > 0x60)                  /* signed: 0x8000 and up are not capped */
        drawn = 0x60;
    uint32_t window = M32(G + 0x1194), hg2d = HG2D;     /* in retail's order, each once */

    (void)IMP4(hg2d, 0x84, window, drawn, screen_x, screen_y);
done:
    M32(PROGRAM_PC) = keep_pc;
    M32(PROGRAM_PC) += 0xa;
}


/* 0x206e2690 -- 0x38: with GLOBAL +0x12a4 bit 4 (meshes), the program
 * after it compiled in place (g3d_mesh.c, retail's 0x206e35b0): the 0x38 becomes a
 * 0x02, and the next instruction it can take -- a surface of table points
 * (0x05, 0x0f, 0x10.., 0x08), a facet (0x3e) or face (0x1d), past any
 * 0x1e, 0x7d or 0x81 -- becomes a 0x90 mesh and nops.  The counter stays,
 * on the nop.  Otherwise the polygon flag 0x206fd6c8 set and on past it.
 * The compiler is g3d_mesh.c's C, given the point table (.data+0x12a) and
 * +0x64 as retail's instructions use them. */
static fs98_addr mesh_successor(fs98_addr program);

static void op_compile_mesh(void)
{
    eax = G;
    if (M8(eax + 0x12a4) & 0x10) {
        fs98_addr program = M32(V(0x206f9126));
        fs98_addr points = M32(V(0x206f912a));

        ecx = program;
        eax = g3d_mesh_compile(program, points, mesh_successor);
        M16(V(0x206fd6c8)) = 0;
        return;
    }
    eax = M32(V(0x206f9126));
    M16(V(0x206fd6c8)) = 0xffff;
    eax += 2;
    M32(V(0x206f9126)) = eax;
}


/* ---- transforms: .text+0xdfe0..+0xedf3 ------------------------------------------ */

/* The state a transformed subroutine runs in and gets back: the view
 * matrix, 0x206f9198 (the heading), the eye, the sun, GLOBAL +0x5c8..+0x5d3
 * (the angles).  Retail pushes it on the machine stack (0x206ef162) and
 * pops it after (0x206ef1e0); both clear GLOBAL +0x3a8 and 0x206f9180 and
 * count 0x206f9196 up and down. */
struct transform_state {
    uint32_t matrix[4];
    uint16_t m8, heading;
    uint32_t eye[3], sun[3], angles[3];
};

static void transform_push(struct transform_state *t)
{
    uint32_t g = G, i;

    for (i = 0; i < 4; i++)
        t->matrix[i] = M32(g + 0xce8 + 4 * i);
    t->m8 = M16(g + 0xcf8);
    t->heading = M16(V(0x206f9198));
    for (i = 0; i < 3; i++)
        t->eye[i] = M32(g + 0xcdc + 4 * i);
    for (i = 0; i < 3; i++)
        t->sun[i] = M32(g + 0xb28 + 4 * i);
    for (i = 0; i < 3; i++)
        t->angles[i] = M32(g + 0x5c8 + 4 * i);
    M16(g + 0x3a8) = 0;
    M16(V(0x206f9180)) = 0;
    M16(V(0x206f9196)) += 1;
}

static void transform_pop(const struct transform_state *t)
{
    uint32_t g = G, i;

    for (i = 3; i-- > 0; )
        M32(g + 0x5c8 + 4 * i) = t->angles[i];
    for (i = 3; i-- > 0; )
        M32(g + 0xb28 + 4 * i) = t->sun[i];
    for (i = 3; i-- > 0; )
        M32(g + 0xcdc + 4 * i) = t->eye[i];
    M16(V(0x206f9198)) = t->heading;
    M16(g + 0xcf8) = t->m8;
    for (i = 4; i-- > 0; )
        M32(g + 0xce8 + 4 * i) = t->matrix[i];
    M16(g + 0x3a8) = 0;
    M16(V(0x206f9196)) -= 1;
    M16(V(0x206f9180)) = 0;
}

/* (word) * (dword) << 17, kept as a qword at `at` */
static void turn_term(uint32_t word_at, uint32_t dword_at, uint32_t at)
{
    int16_t word = (int16_t)M16(V(word_at));
    int64_t p = (int64_t)word * (int32_t)M32(dword_at);
    uint64_t q = (uint64_t)p << 17;

    M32(V(at)) = (uint32_t)q;
    M32(V(at) + 4) = (uint32_t)(q >> 32);
}

static uint64_t turn_product(uint32_t at)
{
    uint32_t low = M32(V(at));

    return (uint64_t)M32(V(at) + 4) << 32 | low;
}

/* A pair of dwords (a, b) turned by cos/sin words: a = hi(c*a -/+ s*b),
 * b = hi(c*b +/- s*a), the qwords in 0x206fd1c0/c8/d0 as retail leaves
 * them.  minus: a gets the minus. */
static void turn_pair(uint32_t a, uint32_t b, uint32_t cos_at, uint32_t sin_at, int minus)
{
    uint64_t left, right;

    /* the products are read back from the image: a can be one of them */
    turn_term(cos_at, a, 0x206fd1c0);
    turn_term(sin_at, a, 0x206fd1d0);
    turn_term(sin_at, b, 0x206fd1c8);
    left = turn_product(0x206fd1c0);
    right = turn_product(0x206fd1c8);
    M32(a) = (uint32_t)((minus ? left - right : left + right) >> 32);
    turn_term(cos_at, b, 0x206fd1c8);
    left = turn_product(0x206fd1c8);
    right = turn_product(0x206fd1d0);
    M32(b) = (uint32_t)((minus ? left + right : left - right) >> 32);
}

/* the high word of (a*b + c*d) * 2, 16x16 products summed in 32 bits;
 * when the doubling overflows, 0x7fff if it came out negative, else
 * 0x8000 */
static uint16_t turn_word(uint16_t a, uint16_t b, uint16_t c, uint16_t d)
{
    uint32_t sum = (uint32_t)((int32_t)(int16_t)a * (int16_t)b) +
                   (uint32_t)((int32_t)(int16_t)c * (int16_t)d);
    uint32_t twice = sum << 1;

    if ((sum ^ twice) & 0x80000000u)
        return (int32_t)twice < 0 ? 0x7fff : 0x8000;
    return (uint16_t)(twice >> 16);
}

/* Two rows of the view matrix (three words each, at addresses r and q) turned:
 * r' = c*r + s1*q, q' = s2*r + c*q, word by word, r' kept at
 * 0x206f920d..0x206f9211 until q' is written. */
static void turn_rows(uint32_t r, uint32_t q, uint16_t c, uint16_t s1, uint16_t s2)
{
    uint32_t i;

    for (i = 0; i < 3; i++)
        M16(V(0x206f920d) + 2 * i) = turn_word(c, M16(r + 2 * i), s1, M16(q + 2 * i));
    for (i = 0; i < 3; i++) {
        M16(q + 2 * i) = turn_word(s2, M16(r + 2 * i), c, M16(q + 2 * i));
        M16(r + 2 * i) = M16(V(0x206f920d) + 2 * i);
    }
}

#define UTIL_SINCOS_AT(angle, sin, cos) ((void)IMP3(UTIL, 0x2c, angle, sin, cos))

/* 0x206ef25e -- the eye, the sun (its words at GLOBAL +0xb2a.. as 16.16)
 * and the view matrix turned by GLOBAL +0x5ca (pitch), +0x5ce (bank) and
 * +0x5d2 (heading, also added to 0x206f9198): each angle's sine and cosine
 * through UTIL +0x2c, then heading, pitch and bank in turn for each, each
 * skipped when its angle tests 0 -- as a dword, so the word after it
 * counts too. */
static void transform_turn(void)
{
    uint32_t g = G;
    uint16_t heading;

    M16(g + 0xb28) = 0;
    M16(g + 0xb2c) = 0;
    M16(g + 0xb30) = 0;
    UTIL_SINCOS_AT(M16(g + 0x5ca), V(0x206f91f7), V(0x206f91fd));
    UTIL_SINCOS_AT(M16(g + 0x5ce), V(0x206f91f3), V(0x206f91f9));
    heading = M16(g + 0x5d2);
    M16(V(0x206f9198)) += heading;
    UTIL_SINCOS_AT(heading, V(0x206f91f5), V(0x206f91fb));
    if (M32(g + 0x5d2) != 0)
        turn_pair(g + 0xcdc, g + 0xce4, 0x206f91fb, 0x206f91f5, 1);
    if (M32(g + 0x5ca) != 0)
        turn_pair(g + 0xce0, g + 0xce4, 0x206f91fd, 0x206f91f7, 0);
    if (M32(g + 0x5ce) != 0)
        turn_pair(g + 0xcdc, g + 0xce0, 0x206f91f9, 0x206f91f3, 0);
    if (M32(g + 0x5d2) != 0)
        turn_pair(g + 0xb28, g + 0xb30, 0x206f91fb, 0x206f91f5, 1);
    if (M32(g + 0x5ca) != 0)
        turn_pair(g + 0xb2c, g + 0xb30, 0x206f91fd, 0x206f91f7, 0);
    if (M32(g + 0x5ce) != 0)
        turn_pair(g + 0xb28, g + 0xb2c, 0x206f91f9, 0x206f91f3, 0);
    if (M32(g + 0x5d2) != 0) {
        M16(V(0x206f920b)) = (uint16_t)-M16(V(0x206f91f5));
        turn_rows(g + 0xce8, g + 0xcf4, M16(V(0x206f91fb)), M16(V(0x206f920b)), M16(V(0x206f91f5)));
    }
    if (M32(g + 0x5ca) != 0) {
        M16(V(0x206f920b)) = (uint16_t)-M16(V(0x206f91f7));
        turn_rows(g + 0xcee, g + 0xcf4, M16(V(0x206f91fd)), M16(V(0x206f91f7)), M16(V(0x206f920b)));
    }
    if (M32(g + 0x5ce) != 0) {
        M16(V(0x206f920b)) = (uint16_t)-M16(V(0x206f91f3));
        turn_rows(g + 0xce8, g + 0xcee, M16(V(0x206f91f9)), M16(V(0x206f91f3)), M16(V(0x206f920b)));
    }
}

/* A transformed subroutine: the state kept, the counter round it, on past
 * `len` bytes after. */
static void transform_run(uint32_t target, uint32_t len, const struct transform_state *t)
{
    run_nested(target, G);
    M32(PROGRAM_PC) += len;
    transform_pop(t);
}

/* 0x206eefe0 -- 0x33, a subroutine (signed word offset) turned by three
 * angles (pitch, bank, heading). */
static void op_turned_call(void)
{
    uint32_t instruction = esi, target = call_target(instruction + 2), g;
    struct transform_state t;

    transform_push(&t);
    g = G;
    M16(g + 0x5ca) = M16(instruction + 4);
    M16(g + 0x5ce) = M16(instruction + 6);
    M16(g + 0x5d2) = M16(instruction + 8);
    transform_turn();
    transform_run(target, 0xa, &t);
}

/* 0x206efdf4 -- 0x3b, the same with the angles from the record a variable
 * holds (+2, +6, +0xa); in the map only the heading (pitch and bank cleared
 * as dwords). */
static void op_turned_call_var(void)
{
    uint32_t instruction = esi, target = call_target(instruction + 2), g, record;
    struct transform_state t;

    transform_push(&t);
    record = contextual_address(instruction + 4);
    g = G;
    /* each stored before the next is read: the record can be these words */
    M16(g + 0x5ca) = M16(record + 2);
    M16(g + 0x5ce) = M16(record + 6);
    M16(g + 0x5d2) = M16(record + 0xa);
    if (M16(g + 0xdca) != 0) {
        M32(g + 0x5ce) = 0;
        M32(g + 0x5ca) = 0;
    }
    transform_turn();
    transform_run(target, 6, &t);
}

static void shadow_object_46(void);

/* GLOBAL's angle at `at`: the operand word plus, when the variable word after
 * it is not 0, the variable's word -- read after the store, since the
 * variable can be the angle itself */
static void angle_plus(uint32_t g, uint32_t at, uint32_t operand)
{
    M16(g + at) = M16(operand);
    if (M16(operand + 2) != 0)
        M16(g + at) += M16(contextual_address(operand + 2));
}

/* 0x206efe9b -- 0x46, a subroutine moved and turned: the eye less three
 * words << (16 - the scale word), then each angle plus a variable's word;
 * turned only when an angle is not 0.  Past 0x16 bytes.  While 0x206f91bd
 * is set (a shadow), 0x206e7dce instead. */
static void op_moved_call(void)
{
    uint32_t instruction = esi, target, g, i;
    struct transform_state t;
    uint16_t shift;

    if (M16(V(0x206f91bd)) != 0) {
        shadow_object_46();
        return;
    }
    target = call_target(instruction + 2);
    transform_push(&t);
    g = G;
    shift = (uint16_t)(0x10 - M16(V(0x206f9159)));
    for (i = 0; i < 3; i++)
        M32(g + 0xcdc + 4 * i) -= shl32((uint32_t)(int32_t)(int16_t)M16(instruction + 4 + 2 * i), shift);
    angle_plus(g, 0x5ca, instruction + 0xa);
    angle_plus(g, 0x5ce, instruction + 0xe);
    angle_plus(g, 0x5d2, instruction + 0x12);
    if ((M16(g + 0x5ca) | M16(g + 0x5ce) | M16(g + 0x5d2)) != 0)
        transform_turn();
    transform_run(target, 0x16, &t);
}


/* ---- shadows of objects: .text+0x647f..+0x6c4b, +0x6dce..+0x76f6 --------------- */

/* the dword at v (sign and magnitude) times the word w, the top 32 of the
 * 48-bit product, signed, doubled (shl ax,1 / rcl dx,1) */
static uint32_t times_signed(uint32_t v, uint16_t w)
{
    uint32_t m = (int32_t)v < 0 ? (uint32_t)-(int32_t)v : v;
    uint16_t wm = (int16_t)w < 0 ? (uint16_t)-w : w;
    uint32_t r = (uint32_t)(((uint64_t)m * wm) >> 16);

    if ((int16_t)((uint16_t)(v >> 16) ^ w) < 0)
        r = (uint32_t)-(int32_t)r;
    return r << 1;
}

/* an image dword as retail's 16-bit code takes it: the low word, then the high */
static uint32_t load_words(uint32_t at)
{
    uint16_t low = M16(V(at));

    return (uint32_t)M16(V(at) + 2) << 16 | low;
}

static void store_words(uint32_t at, uint32_t value)
{
    M16(V(at)) = (uint16_t)value;
    M16(V(at) + 2) = (uint16_t)(value >> 16);
}

static void shadow_term(uint32_t word_at, uint32_t dword_at, uint32_t at)
{
    uint32_t value = load_words(dword_at);

    store_words(at, times_signed(value, M16(V(word_at))));
}

/* a pair of the shadow vector's dwords turned: a = c*a -/+ s*b,
 * b = c*b +/- s*a, through 0x206f91ff/9203/9207 as retail keeps them */
static void shadow_pair(uint32_t a, uint32_t b, uint32_t cos_at, uint32_t sin_at, int minus)
{
    uint32_t left, right;

    shadow_term(cos_at, a, 0x206f91ff);
    shadow_term(sin_at, a, 0x206f9207);
    shadow_term(sin_at, b, 0x206f9203);
    left = load_words(0x206f91ff);
    right = load_words(0x206f9203);
    store_words(a, minus ? left - right : left + right);
    shadow_term(cos_at, b, 0x206f9203);
    left = load_words(0x206f9203);
    right = load_words(0x206f9207);
    store_words(b, minus ? left + right : left - right);
}

/* 0x206e7693 -- the shadow's sun vector (0x206fd8ff, 0x206fd903,
 * 0x206fd907) turned by heading, pitch and bank, in place: nothing puts it
 * back, so the turns add up.
 * RETAIL BUG (kept): G3D-23 -- no code found in any shipped module gives the
 * vector a starting value, so it stays zero and so is map_facing_core()'s dot
 * product in an object's shadow: a face with a plane is always drawn (js at
 * 0x206e42a3), one with a point and a normal never (jns at 0x206e40b1). */
static void shadow_vector_turn(void)
{
    shadow_pair(0x206fd8ff, 0x206fd907, 0x206f91fb, 0x206f91f5, 1);
    shadow_pair(0x206fd903, 0x206fd907, 0x206f91fd, 0x206f91f7, 0);
    shadow_pair(0x206fd8ff, 0x206fd903, 0x206f91f9, 0x206f91f3, 0);
}

/* the three angles' sines and cosines (pitch, bank, heading) */
static void shadow_angles(void)
{
    UTIL_SINCOS_AT(M16(G + 0x5ca), V(0x206f91f7), V(0x206f91fd));
    UTIL_SINCOS_AT(M16(G + 0x5ce), V(0x206f91f3), V(0x206f91f9));
    UTIL_SINCOS_AT(M16(G + 0x5d2), V(0x206f91f5), V(0x206f91fb));
}

/* 0x206e75d3 -- the angles' sines and cosines, then the vector turned. */
static void shadow_turn(void)
{
    shadow_angles();
    shadow_vector_turn();
}

/* columns a and b of each row of the sun's matrix (GLOBAL +0xcfa, three
 * rows of three words) turned, as turn_rows() turns rows */
static void turn_columns(uint32_t a, uint32_t b, uint16_t c, uint16_t s1, uint16_t s2)
{
    uint32_t row = G + 0xcfa, i;

    for (i = 0; i < 3; i++)
        M16(V(0x206f920d) + 2 * i) = turn_word(c, M16(row + 6 * i + a), s1, M16(row + 6 * i + b));
    for (i = 0; i < 3; i++) {
        M16(row + 6 * i + b) = turn_word(s2, M16(row + 6 * i + a), c, M16(row + 6 * i + b));
        M16(row + 6 * i + a) = M16(V(0x206f920d) + 2 * i);
    }
}

/* 0x206e8030 -- the sun's matrix turned by the angles (each, 0 or not). */
static void shadow_matrix_turn(void)
{
    shadow_angles();
    M16(V(0x206f920b)) = (uint16_t)-M16(V(0x206f91f5));
    turn_columns(0, 4, M16(V(0x206f91fb)), M16(V(0x206f920b)), M16(V(0x206f91f5)));
    M16(V(0x206f920b)) = (uint16_t)-M16(V(0x206f91f7));
    turn_columns(2, 4, M16(V(0x206f91fd)), M16(V(0x206f91f7)), M16(V(0x206f920b)));
    M16(V(0x206f920b)) = (uint16_t)-M16(V(0x206f91f3));
    turn_columns(0, 2, M16(V(0x206f91f9)), M16(V(0x206f91f3)), M16(V(0x206f920b)));
}

/* 0x206e747f -- 0x41, an object's shadow: with GLOBAL +0x11b4 and +0xb34
 * set and +0xe8a above 0xfa (signed), the sun's matrix from the angles in
 * the variable's record (through WINDOW +0x2c), the shadow's vector turned
 * by them, and the subroutine at the signed word offset run as in the map
 * with 0x206f91bd up; the angles and GLOBAL +0x832 put back, +0x3a8
 * cleared.  Past six bytes. */
static void op_object_shadow(void)
{
    static const uint32_t at[3] = { 0x5ca, 0x5ce, 0x5d2 };
    uint32_t instruction = esi, g = G, target, i;
    uint16_t keep[3], keep_832;

    if (M16(g + 0x11b4) == 0 || M16(g + 0xb34) == 0 || (int16_t)M16(g + 0xe8a) <= 0xfa)
        goto on;
    target = call_target(instruction + 2);
    for (i = 0; i < 3; i++)
        keep[i] = M16(g + at[i]);
    sun_matrix_from(g, contextual_address(instruction + 4));
    shadow_turn();
    M16(V(0x206f91bd)) += 1;
    g = G;
    M16(g + 0xdca) += 1;
    keep_832 = M16(g + 0x832);
    run_nested(target, g);
    g = G;
    M16(g + 0x832) = keep_832;
    for (i = 3; i-- > 0; )
        M16(g + at[i]) = keep[i];
    M16(V(0x206f91bd)) -= 1;
    g = G;
    M16(g + 0xdca) -= 1;
    M16(g + 0x3a8) = 0;
on:
    M32(PROGRAM_PC) += 6;
}

/* 0x206e7dce -- 0x46 while 0x206f91bd is set, a shadow's moved and turned
 * subroutine: the move (three words shifted down by the scale word) carried
 * onto the ground (onto_ground()) and taken off the eye's integer words,
 * the angles plus variables' words, the sun's matrix and the shadow's
 * vector turned by them, and the subroutine run with 0x206f91bd one more;
 * the eye, the angles and the sun's matrix put back.  Past 0x16 bytes.
 * (Its branch for 0x206f91bd clear, which would build the sun's matrix
 * through WINDOW +0x2c from whatever cx, bx and dx hold, is not reached --
 * 0x46 comes here only with it set -- and is left out.) */
static void shadow_object_46(void)
{
    uint32_t instruction = esi, target = call_target(instruction + 2), g = G, keep_eye[3], i;
    uint16_t keep_angle[3], keep_sun[9], shift;
    point_words move;

    for (i = 0; i < 3; i++)
        keep_eye[i] = M32(g + 0xcdc + 4 * i);
    for (i = 0; i < 3; i++)
        keep_angle[i] = M16(g + 0x5ca + 4 * i);
    for (i = 0; i < 9; i++)
        keep_sun[i] = M16(g + 0xcfa + 2 * i);
    shift = M16(V(0x206f9159));
    move = read_point_words(instruction + 4);
    move = onto_ground((point_words){sar16(move.x, shift), sar16(move.y, shift), sar16(move.z, shift)});
    g = G;
    M16(g + 0xcde) -= move.x;
    M16(g + 0xce2) -= move.y;
    M16(g + 0xce6) -= move.z;
    angle_plus(g, 0x5ca, instruction + 0xa);
    angle_plus(g, 0x5ce, instruction + 0xe);
    angle_plus(g, 0x5d2, instruction + 0x12);
    shadow_matrix_turn();
    shadow_vector_turn();
    M16(V(0x206f91bd)) += 1;
    run_nested(target, G);
    M16(V(0x206f91bd)) -= 1;
    M32(PROGRAM_PC) += 0x16;
    g = G;
    for (i = 9; i-- > 0; )
        M16(g + 0xcfa + 2 * i) = keep_sun[i];
    for (i = 3; i-- > 0; )
        M16(g + 0x5ca + 4 * i) = keep_angle[i];
    for (i = 3; i-- > 0; )
        M32(g + 0xcdc + 4 * i) = keep_eye[i];
}


/* ---- strips: .text+0x13888..+0x13fed ----------------------------------------------- */

/* A strip -- a taxiway, a road -- is drawn a segment at a time, from the
 * last point (0x20710abe..) to the next (0x20710ac4..), at the half width
 * 0x20710aa4 (0x20710aa6 the next end's), its sign at 0x20710ab2; the
 * light record 0x69 starts it. */

/* 0x206e3d04 -- a point as table point `index`: its slot, with the shift the
 * transform left at +0xd. */
static uint32_t table_point(point_words words, uint16_t index)
{
    uint32_t slot = ((uint32_t)index << 4) + M32(V(0x206f912a));

    transform_to(words, slot);
    M8(slot + 0xd) = M8(V(0x206f9122));
    return slot;
}

/* 0x206e187f -- the outcode of the point in a slot, five bits by adc as the
 * fast routines' (x, y and z biased by 2^31 and compared unsigned). */
static uint8_t table_outcode(uint32_t slot)
{
    flat_vertex vertex = read_vertex(slot);

    return fast_outcode(vertex.x, vertex.y, vertex.depth);
}

/* 0x206f48c4 -- a rough length: the largest of the magnitudes, half the
 * next, a quarter the least.  Compared unsigned and shifted signed. */
static uint32_t rough_length(flat_vertex difference)
{
    uint32_t a = absolute(difference.x), b = absolute(difference.y), c = absolute(difference.depth), t;

    if (a < c) t = a, a = c, c = t;
    if (a <= b) t = a, a = b, b = t;
    if (c <= b) t = c, c = b, b = t;
    return a + sar32(c, 1) + sar32(b, 2);
}

/* the square of the rough distance (its integer word) from the eye to a
 * strip point's cells, the low dword */
static uint32_t eye_distance_sq(uint32_t g, uint32_t cell)
{
    flat_vertex difference;

    difference.x = (uint32_t)M16(V(cell)) << 16;
    difference.x -= M32(g + 0xcdc);
    difference.y = (uint32_t)M16(V(cell + 2)) << 16;
    difference.y -= M32(g + 0xce0);
    difference.depth = (uint32_t)M16(V(cell + 4)) << 16;
    difference.depth -= M32(g + 0xce4);
    uint32_t length = rough_length(difference) >> 16;

    return length * length;
}

/* 0x206f4f06 -- a row of lights from one table point to another in `steps`
 * steps (each axis's difference over them by idiv), the line colour 0xf011:
 * steps - 1 points, the ends left out. */
static void edge_lights(uint16_t first_index, uint16_t last_index, uint16_t steps)
{
    M32(G + 0x2ec) = 0xf011;
    uint32_t first = M32(V(0x206f912a)) + (uint16_t)(first_index << 4);
    uint32_t last = M32(V(0x206f912a)) + ((uint32_t)last_index << 4);
    uint32_t remaining = steps;
    uint32_t last_x = M32(last), first_x = M32(first);
    M32(V(0x206f90f8)) = row_delta(last_x, first_x, steps);
    uint32_t last_y = M32(last + 4), first_y = M32(first + 4);
    M32(V(0x206f90fc)) = row_delta(last_y, first_y, steps);
    uint32_t last_depth = M32(last + 8), first_depth = M32(first + 8);
    M32(V(0x206f9100)) = row_delta(last_depth, first_depth, steps);
    flat_vertex current = read_vertex(first);

    store_flat(0x206f90c0, current);
    remaining--;
    do {
        /* The strip computes all three sums before storing current XYZ. */
        current = load_flat(0x206f90c0);
        current.x += M32(V(0x206f90f8));
        current.y += M32(V(0x206f90fc));
        current.depth += M32(V(0x206f9100));
        store_flat(0x206f90c0, current);
        (void)point(current);
    } while (--remaining != 0);
}

/* whether an eye coordinate is within `reach` of the span between the two
 * ends' cells, both limits included */
static int strip_beside(uint32_t eye, uint32_t last, uint32_t next, uint32_t reach)
{
    uint32_t low = (uint32_t)M16(V(last)) << 16, high = (uint32_t)M16(V(next)) << 16, t;

    if ((int32_t)low >= (int32_t)high)
        t = low, low = high, high = t;
    return (int32_t)eye >= (int32_t)(low - reach) && (int32_t)eye <= (int32_t)(high + reach);
}

enum strip_form { STRIP_NOTHING, STRIP_LINE, STRIP_QUAD };

/* How a segment is drawn (see strip_segment).  GLOBAL is read again after
 * the transforms, which can write over its cell. */
static enum strip_form strip_form(uint32_t g)
{
    if (M16(g + 0xd4d) >= 0x3a98)
        return STRIP_LINE;
    M8(V(0x20710aa0)) = 0xff;
    uint8_t code = table_outcode(table_point(read_point_words(V(0x20710abe)), 0));

    M8(V(0x20710aa0)) &= code;
    code = table_outcode(table_point(read_point_words(V(0x20710ac4)), 1));
    code &= M8(V(0x20710aa0));
    M8(V(0x20710aa0)) = code;
    if (code != 0)
        return STRIP_NOTHING;
    g = G;
    uint32_t reach = (uint32_t)(int32_t)(int16_t)M16(V(0x20710aa4)) << 18;

    if (strip_beside(M32(g + 0xcdc), 0x20710abe, 0x20710ac4, reach) &&
        strip_beside(M32(g + 0xce4), 0x20710ac2, 0x20710ac8, reach))
        return STRIP_QUAD;
    uint32_t distance = eye_distance_sq(g, 0x20710abe);

    if (distance < 0x200)
        return STRIP_QUAD;
    M32(V(0x20710ab4)) = distance;
    distance = eye_distance_sq(g, 0x20710ac4);
    if (distance < 0x200)
        return STRIP_QUAD;
    if (distance <= M32(V(0x20710ab4)))
        M32(V(0x20710ab4)) = distance;
    /* the low dword of the product only */
    uint32_t product = (uint32_t)(int32_t)(int16_t)M16(g + 0xce2);

    product *= M16(V(0x20710aa4));
    uint32_t ratio = fs98_div32(product >> 16, product << 16, M32(V(0x20710ab4)), NULL);

    return ratio >= 6 ? STRIP_QUAD : ratio >= 2 ? STRIP_LINE : STRIP_NOTHING;
}

/* a sine or cosine times a half width: the high word of twice the product */
static uint16_t strip_offset(uint16_t ratio, uint16_t width)
{
    return (uint16_t)(((uint32_t)((int32_t)(int16_t)ratio * (int16_t)width) << 1) >> 16);
}

/* a corner as a table point: an end's point plus or minus its x and z offsets */
static void strip_corner(uint32_t end, uint32_t offset, int plus, uint16_t index)
{
    point_words corner = read_point_words(V(end));
    uint16_t x = M16(V(offset)), z = M16(V(offset + 2));

    corner.x = (uint16_t)(plus ? corner.x + x : corner.x - x);
    corner.z = (uint16_t)(plus ? corner.z + z : corner.z - z);
    (void)table_point(corner, index);
}

static void strip_polygon(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    polygon_count();
    indexed_flat_first(a);
    (void)indexed_flat_next(b);
    (void)indexed_flat_next(c);
    (void)indexed_flat_next(d);
    polygon_close();
}

/* 0x206f4b26 -- the segment as a quad: corners off each end at right angles
 * to it (UTIL +0x3c and +0x2c), then the joint from the last segment's far
 * corners, which this one's then replace (table points 4 and 5). */
static void strip_quad(void)
{
    uint16_t x = M16(V(0x20710ac4)), z = M16(V(0x20710ac8));

    x = (uint16_t)(x - M16(V(0x20710abe)));
    z = (uint16_t)(z - M16(V(0x20710ac2)));
    uint32_t util = UTIL;                       /* once for each call, as retail does */
    uint16_t angle = (uint16_t)(IMP2(util, 0x3c, (uint32_t)x << 16, (uint32_t)z << 16) + 0x4000);

    util = UTIL;
    (void)IMP3(util, 0x2c, angle, V(0x206fd1d8), V(0x206fd1da));
    uint16_t sine = M16(V(0x206fd1d8)), cosine = M16(V(0x206fd1da));

    M16(V(0x20710aaa)) = strip_offset(sine, M16(V(0x20710aa4)));
    M16(V(0x20710aac)) = strip_offset(cosine, M16(V(0x20710aa4)));
    M16(V(0x20710aae)) = strip_offset(sine, M16(V(0x20710aa6)));
    M16(V(0x20710ab0)) = strip_offset(cosine, M16(V(0x20710aa6)));
    strip_corner(0x20710abe, 0x20710aaa, 0, 0);
    strip_corner(0x20710abe, 0x20710aaa, 1, 1);
    strip_corner(0x20710ac4, 0x20710aae, 1, 2);
    strip_corner(0x20710ac4, 0x20710aae, 0, 3);
    strip_polygon(0, 1, 2, 3);
    if (M16(V(0x20710aa8)) != 0)
        strip_polygon(4, 5, 0, 1);
    M16(V(0x20710aa8)) = 1;
    uint32_t table = M32(V(0x206f912a));

    for (uint32_t i = 0; i < 8; i++)
        M32(table + 0x40 + 4 * i) = M32(table + 0x20 + 4 * i);
}

/* 0x206f4d45 -- what lies on a segment drawn, unless GLOBAL +0x1172 bit 0, a
 * negative width or GLOBAL +0x3c0 0xf00e: the dashes, one each 32 half
 * widths (the program at 0x20710ab8, whose 0x35 reads the strip's own point
 * and count cells), or in the edge-lights mode a row of lights along each
 * edge, one each 4 half widths, more than two. */
static void strip_marks(void)
{
    uint32_t g = G;

    if ((M16(g + 0x1172) & 1) || M16(V(0x20710ab2)) != 0 || M32(g + 0x3c0) == 0xf00e)
        return;
    uint16_t lights = M16(V(0x20710aa2));       /* chosen before the import, as retail does */
    uint16_t across = M16(V(0x20710abe)), along;

    across = (uint16_t)(across - M16(V(0x20710ac4)));
    along = M16(V(0x20710ac2));
    along = (uint16_t)(along - M16(V(0x20710ac8)));
    int32_t x = (int16_t)across, z = (int16_t)along;
    edx = (uint32_t)(x * x) + (uint32_t)(z * z);        /* UTIL keeps it: its high half reaches the dash program */
    uint32_t util = UTIL;
    uint16_t length = (uint16_t)IMP1(util, 0x1c, edx);

    if (lights == 0) {
        /* RETAIL BUG (kept): G3D-24 -- a half width of 0, or a multiple of 0x800, divides by 0; the repaired
         * quotient plus 1 is a count of 0, for which 0x35 draws about 2^32 points. */
        uint16_t spacing = (uint16_t)(M16(V(0x20710aa4)) << 5), left;

        M16(V(0x20710aca)) = (uint16_t)(fs98_div16(0, length, spacing, &left) + 1);
        SET_BX(spacing), SET_DX(left);      /* a native callback in the dash program can read them */
        ecx = 5;                /* the program's first opcode gets it; retail leaves its high half after a line */
        run_nested(V(0x20710ab8), g);
        return;
    }
    uint16_t spacing = (uint16_t)(M16(V(0x20710aa4)) << 2);
    uint16_t steps = (uint16_t)(fs98_div16(0, length, spacing, NULL) + 1);

    if (steps > 2) {
        edge_lights(1, 2, steps);
        edge_lights(0, 3, steps);
    }
}

/* 0x206f48f0 -- a segment of the strip.  Outside the edge-lights mode
 * (0x20710aa2) the line colour from GLOBAL +0x3c0 and the shade from
 * +0xcc8.  Far off (the distance's top word 0x3a98 or more), a line;
 * both ends out of view on one side, nothing; the eye beside the segment
 * (within four half widths of its x and z ranges), near either end, or the
 * width over the nearer end's distance squared at 6 or more, a quad; at 2
 * to 6 a line; below 2 nothing.  No line in the edge-lights mode.  Then the
 * marks, and the next point becomes the last. */
static void strip_segment(void)
{
    uint32_t g = G;

    if (M16(V(0x20710aa2)) == 0) {
        M32(g + 0x2ec) = M32(g + 0x3c0);
        M16(g + 0xcc2) = M16(g + 0xcc8);
    }
    switch (strip_form(g)) {
    case STRIP_LINE:
        if (M16(V(0x20710aa2)) != 0)
            break;
        (void)table_point(read_point_words(V(0x20710abe)), 0);
        (void)table_point(read_point_words(V(0x20710ac4)), 1);
        table_line(0, 1);
        strip_marks();
        break;
    case STRIP_QUAD:
        strip_quad();
        strip_marks();
        break;
    case STRIP_NOTHING:
        break;
    }
    store_strip_point(0x20710abe, read_point_words(V(0x20710ac4)));
}

/* The next end's half width and point, every operand loaded before the first
 * store as retail does: the program can lie on these cells. */
static void strip_to(uint16_t width, point_words next, uint32_t successor)
{
    M16(V(0x20710aa6)) = width;
    store_strip_point(0x20710ac4, next);
    M32(PROGRAM_PC) = successor;
    strip_segment();
}

/* 0x206f4888 -- 0x6a and 0x6c, the strip's next point at the same width. */
static void op_strip_next(void)
{
    uint32_t program = esi;
    uint16_t width = M16(V(0x20710aa4));

    strip_to(width, read_point_words(program + 2), program + 8);
}

/* 0x206f4ede -- 0x6f, the same as edge lights (the line colour 0xf011). */
static void op_strip_lights(void)
{
    M32(G + 0x2ec) = 0xf011;
    M16(V(0x20710aa2)) = 1;
    op_strip_next();
    M16(V(0x20710aa2)) = 0;
}

/* 0x206f4fb4 -- 0x78 and 0x79, the next point with its own width. */
static void op_strip_width(void)
{
    uint32_t program = esi;
    uint16_t width = M16(program + 2);

    strip_to(width, read_point_words(program + 4), program + 0xa);
}


/* ---- textures by name: .text+0xf343..+0xf75d ------------------------------------- */

#define HG2D_LOAD_TEXTURE(name, context, kind) (eax = IMP3(HG2D, 0xa8, name, context, kind))
#define WINDOW_COFACTORS() (eax = IMP0(WINDOW, 0x20))

/* repz cmpsb over 13 bytes: the count left (0 also when only the last
 * byte differs), and whether all were equal */
static uint32_t compare13(uint32_t a, uint32_t b, int *equal)
{
    uint32_t n = 0xd;

    *equal = 1;
    while (n != 0) {
        n--;
        if (M8(a) != M8(b)) {
            *equal = 0;
            break;
        }
        a++, b++;
    }
    return n;
}

/* 0x206f0712 -- the texture's offsets (the words at esi+4.., << 16) to
 * GLOBAL +0xc94/+0xc98/+0xc9c, and its window (+0xca4..+0xcb0) opened
 * wide. */
static void texture_offsets(void)
{
    edi = G;
    SET_AX(M16(esi + 4));
    eax <<= 16;
    M32(edi + 0xc94) = eax;
    SET_AX(M16(esi + 6));
    eax <<= 16;
    M32(edi + 0xc98) = eax;
    SET_AX(M16(esi + 8));
    eax <<= 16;
    M32(edi + 0xc9c) = eax;
    eax = 0x80000000u;
    M32(edi + 0xca4) = eax;
    M32(edi + 0xca8) = eax;
    eax--;
    M32(edi + 0xcac) = eax;
    M32(edi + 0xcb0) = eax;
}

/* 0x206f05cb -- the slot at ebx loaded afresh: its old texture unloaded,
 * HG2D +0xa8 given its name, context and kind (+0x18); a failure flags it
 * (+0xd bit 1).  1 on failure. */
static int texture_reload(void)
{
    uint32_t keep_eax = eax, keep_ebx = ebx;
    int fail;

    esi = ebx;
    M32(V(0x206ff8ba)) = esi;
    eax = M32(ebx + 0xe);
    M32(V(0x206ff8be)) = eax;
    M16(V(0x206ff8c2)) = 0xffff;
    eax = M32(ebx + 0x14);
    if (eax != 0)
        HG2D_UNLOAD(eax);
    eax = M32(ebx + 0x18);
    M32(V(0x206ff8a0)) = eax;
    HG2D_LOAD_TEXTURE(M32(V(0x206ff8ba)), M32(V(0x206ff8be)), M32(V(0x206ff8a0)));
    M32(ebx + 0x14) = eax;
    if (eax == 0) {
        ebx = keep_ebx;
        M8(ebx + 0xd) |= 2;
        eax = 0;
        { uint32_t t = M32(ebx + 0x14); M32(ebx + 0x14) = eax; eax = t; }
        HG2D_UNLOAD(eax);                       /* 0x206f0820 */
        fail = 1;
    } else {
        fail = 0;
    }
    ebx = keep_ebx, eax = keep_eax;
    return fail;
}

/* 0x206f0502 -- the slot for the name at esi+0xa in this context
 * (0x206f919c): one that has it, or a free one, or the one aged most --
 * unless even that is younger than this one's age (the operand's top two
 * bits, or the distance >> 8 when they are 0), which fails.  A slot taken
 * is named, aged 0xffff and reloaded when it held a texture (a fresh slot
 * is not loaded here).  ebx the slot's offset in the table; 1 on failure. */
static int texture_slot(void)
{
    uint32_t keep_esi = esi;
    int equal, fail = 0;

    SET_BP(M16(esi + 2) >> 14);
    if (BP == 0) {
        edi = G;
        ebp = M32(edi + 0xd4c) >> 8;
    }
    M16(V(0x206ff8b8)) = BP;
    edi = esi + 0xa;
    ebx = M32(V(0x206f919c));
    ebp = M32(V(0x206ff8b4));
    esi = ebp + 6;
    SET_DX(M16(ebp));
    do {
        compare13(esi, edi, &equal);
        if (equal && ebx == M32(esi + 0xe)) {
            ebx = esi;
            goto done;
        }
        esi += M32(V(0x206ff8b0));
        SET_DX(DX - 1);
    } while (DX != 0);
    ebx = ebp + 6;
    SET_CX(M16(ebp));
    SET_AX(0);
    SET_DX(0);
    edx &= 0xffff0000u;
    do {
        if (M8(ebx) == 0)
            goto take;
        if (AX <= M16(ebx + 0x12)) {
            SET_AX(M16(ebx + 0x12));
            edx = ebx;
        }
        ebx += M32(V(0x206ff8b0));
        SET_CX(CX - 1);
    } while (CX != 0);
    if (AX < M16(V(0x206ff8b8))) {
        fail = 1;
        goto done;
    }
    ebx = edx;
take:
    eax = M32(V(0x206f919c));
    M32(ebx + 0xe) = eax;
    M16(ebx + 0x12) = 0xffff;
    M8(ebx + 0xd) = 0;
    esi = ebx;
    {
        int32_t i;

        for (i = 0xc; i >= 0; i--)
            M8(esi + i) = M8(edi + i);
    }
    ebx = esi;
    eax = M32(ebx + 0x14);
    if (eax != 0)
        fail = texture_reload();
done:
    esi = keep_esi;
    ebx -= M32(V(0x206ff8b4));
    return fail;
}

int WINAPI CharLowerA_ptr(uint32_t) __asm__("_CharLowerA@4");

/* 0x206f0343 -- 0x18, a textured surface by texture name (+0xa, lower-cased
 * in the program): with GLOBAL +0x12a4 bit 0 "red " and "side" read as
 * "side2" while it looks.  Not in the map, nor (GLOBAL +0x11bc clear) for
 * the name at 0x206ff8c6 -- 13 bytes compared, a mismatch in the last
 * counting as a match.  The slot cached in the operand (its low 14 bits)
 * is used when it still has the name and context, else texture_slot();
 * the slot's kind (+0x18) and age (+0x12, the lower) from the operand's top
 * bits or the distance; with a texture loaded, GLOBAL +0xc8c from it, +0xc92
 * from +0xcb4, WINDOW +0x20 once a frame (GLOBAL +0x3a8), the offsets.
 * GLOBAL +0xc90 and +0xcb6 1 then, 0 otherwise; on into a surface past
 * 0x16 bytes. */
static void op_texture(void)
{
    uint32_t name0, name1;
    int equal;

    /* RETAIL BUG (kept): G3D-4 -- the texture name is lower-cased, and "red "/"side" rewritten below, in the
     * program being run. */
    CharLowerA_ptr(esi + 0xa);
    name0 = M32(esi + 0xa);
    name1 = M32(esi + 0xe);
    edi = G;
    if (M32(edi + 0x12a4) & 1) {
        if (M32(esi + 0xa) == 0x20646572 || M32(esi + 0xa) == 0x65646973) {
            M32(esi + 0xa) = 0x65646973;
            M32(esi + 0xe) = 0x20202032;
        }
    }
    edi = G;
    if (M16(edi + 0xdca) != 0)
        goto none;
    if (M16(edi + 0x11bc) == 0) {
        if (compare13(V(0x206ff8c6), esi + 0xa, &equal) == 0)
            goto none;
    }
    ebx = G;
    M16(ebx + 0xca0) = 0;
    SET_BX(M16(esi + 2));
    ebx &= 0x3fff;
    if (BX >= 6) {
        ebp = M32(V(0x206ff8b4));
        if (BX < M16(ebp + 4)) {
            compare13(ebp + ebx, esi + 0xa, &equal);
            if (equal && M32(V(0x206f919c)) == M32(ebp + ebx + 0xe))
                goto cached;
        }
    }
    if (texture_slot())
        goto none;
cached:
    SET_AX(M16(esi + 2) & 0xc000);
    SET_DX(AX);
    SET_AX(AX | BX);
    M16(esi + 2) = AX;
    SET_DX(DX >> 14);
    if (DX == 0) {
        edi = G;
        edx = M32(edi + 0xd4c) >> 8;
    }
    edi = M32(V(0x206ff8b4));
    eax = AX;
    eax >>= 14;
    M32(ebx + edi + 0x18) = eax;
    if (DX < M16(ebx + edi + 0x12))
        M16(ebx + edi + 0x12) = DX;
    eax = M32(ebx + edi + 0x14);
    if (eax == 0)
        goto none;
    edi = G;
    M32(edi + 0xc8c) = eax;
    M16(edi + 0xc92) = M16(edi + 0xcb4);
    if (M16(edi + 0x3a8) == 0) {
        uint32_t s = esi;

        WINDOW_COFACTORS();
        esi = s;
        edi = G;
        M16(edi + 0x3a8) += 1;
    }
    texture_offsets();
    SET_AX(1);
    goto end;
none:
    SET_AX(0);
end:
    edi = G;
    M16(edi + 0xc90) = AX;
    M16(edi + 0xcb6) = AX;
    M32(esi + 0xe) = name1;
    M32(esi + 0xa) = name0;
    esi += 0x16;
    M32(V(0x206f9126)) = esi;
    op_surface();
}

/* 0x206f0672 -- 0x5d, a textured surface with the texture there is: GLOBAL
 * +0xc92 and +0xc90 from +0xcb4 and +0xcb6, the offsets from its three
 * words; on into a surface past six bytes. */
static void op_texture_again(void)
{
    edi = G;
    M16(edi + 0xc92) = M16(edi + 0xcb4);
    M16(edi + 0xc90) = M16(edi + 0xcb6);
    esi -= 2;
    texture_offsets();
    esi += 8;
    M32(V(0x206f9126)) = esi;
    op_surface();
}

/* The host's string services (docs/modules/host.md). */
#define H_STRCMPI(a, b) (eax = IMP2(HOST, 0x2c0, a, b))
#define H_STRCPY(d, s)  (eax = IMP2(HOST, 0x2a8, d, s))
#define H_STRLEN(s)     (eax = IMP1(HOST, 0x2b8, s))

/* 0x206e6d23 -- 0x19, a texture by name (the string after the opcode):
 * 0x206f91b5 0x100 and GLOBAL +0xcbc 0x40; a name other than the last
 * (0x206fd8d0, _strcmpi) is kept there and handed to HG2D +0x68 with the
 * context, GLOBAL +0xcbe 1 when it answers.  On past the name, its nul
 * and one byte more. */
static void op_texture_name(void)
{
    M16(V(0x206f91b5)) = 0x100;
    edi = G;
    M16(edi + 0xcbc) = 0x40;
    esi += 2;
    H_STRCMPI(V(0x206fd8d0), esi);
    if (eax != 0) {
        H_STRCPY(V(0x206fd8d0), esi);
        eax = IMP2(HG2D, 0x68, V(0x206fd8d0), M32(V(0x206f919c)));
        if (eax != 0) {
            edi = G;
            M16(edi + 0xcbe) = 1;
        }
    }
    H_STRLEN(esi);
    eax += 1;
    esi += eax;
    esi += 1;
    M32(V(0x206f9126)) = esi;
}


/* ---- approach lights: 0x72, .text+0xe03c..+0xe161 and +0x128b0..+0x1331a ---------- */

/* 0x72 writes a program at 0x2070fe96 (in a buffer to 0x20710348) from an
 * 18-byte record, copied to 0x2070fe5a, and runs it with the view turned
 * to the record's heading.  The record's words and bytes:
 *   fe5a  the heading             fe5c  the width
 *   fe5e  the threshold's z, its sign the side the lights run to
 *   fe60  flags: bit 0 run from the header at 0x2070fe82, bit 2 the end
 *         bars, bit 4 the sequenced flashers
 *   fe61  the pattern, 1..10      fe62  a count (the bar's lights)
 *   fe63  the VASI: 0 none, 1 two bars, else three
 *   fe64  its glide angle, fe66 its x, fe68 its z, fe6a the bars' spacing
 * fe6c, fe6e and fe70 are past the record: the flashers' state, which
 * nothing else writes.  0x2070fe30 is the eye's z (GLOBAL +0xce6).  The
 * emitters pass the program pointer in edi and their operands in the
 * registers, as retail's do. */

#define LIGHTS_EYE M16(V(0x2070fe30))

/* 0x206f42fb -- 0x51, colour ax; for 0xf016 (flashing) also 0x30 bx. */
static void light_colour(void)
{
    M16(edi) = 0x51;
    M16(edi + 2) = AX;
    edi += 4;
    if (AX == 0xf016) {
        M16(edi) = 0x30;
        M16(edi + 2) = BX;
        edi += 4;
    }
}

/* 0x206f3c14 -- 0x37, a light at x ax, z bx. */
static void light_point(void)
{
    M16(edi) = 0x37;
    M16(edi + 2) = AX;
    M16(edi + 4) = 2;
    M16(edi + 6) = BX;
    edi += 8;
}

/* 0x206f423f -- 0x35, si lights from (ax, cx) to (bx, dx), unless both
 * ends are past the eye on the lights' side. */
static void light_row(void)
{
    if (DX & 0x8000) {
        if (!((int16_t)DX > (int16_t)LIGHTS_EYE || (int16_t)CX > (int16_t)LIGHTS_EYE))
            return;
    } else {
        if (!((int16_t)DX < (int16_t)LIGHTS_EYE) && (int16_t)CX > (int16_t)LIGHTS_EYE)
            return;
    }
    M16(edi) = 0x35;
    M16(edi + 2) = AX;
    M16(edi + 4) = 2;
    M16(edi + 6) = CX;
    M16(edi + 8) = BX;
    M16(edi + 0xa) = 2;
    M16(edi + 0xc) = DX;
    M16(edi + 0xe) = SI;
    edi += 0x10;
}

/* 0x206f4217 -- a row across, at z dx from x ax to bx, cx lights. */
static void light_row_across(void)
{
    uint16_t c = CX, s = SI;

    SET_SI(CX);
    SET_CX(DX);
    light_row();
    SET_SI(s);
    SET_CX(c);
}

/* 0x206f422b -- a row along, at x ax from z cx to dx, bx lights. */
static void light_row_along(void)
{
    uint16_t b = BX, s = SI;

    SET_SI(BX);
    SET_BX(AX);
    light_row();
    SET_SI(s);
    SET_BX(b);
}

/* 0x206f4295 -- 0x45, a bar of al lights (more than one) from z dx, bp
 * apart, in colour 0x6901, unless it starts past the eye. */
static void light_bar(void)
{
    if (AL <= 1)
        return;
    {
        uint16_t a = AX;

        SET_AX(LIGHTS_EYE);
        if (!(DX & 0x8000) ? !((int16_t)AX > (int16_t)DX) : (int16_t)AX > (int16_t)DX) {
            SET_AX(a);
            return;
        }
        SET_AX(0x6901);
        light_colour();
        SET_AX(a);
    }
    SET_AH(0);
    M16(edi + 0xe) = AX;
    M16(edi) = 0x45;
    M16(edi + 0xc) = DX;
    SET_CX(DX);
    SET_AX(AX - 1);
    imul16(BP);
    SET_AX(AX + CX);
    M16(edi + 6) = AX;
    SET_DX(AX);
    SET_AX(0);
    M16(edi + 2) = AX;
    M16(edi + 8) = AX;
    M16(edi + 4) = 2;
    M16(edi + 0xa) = 2;
    edi += 0x10;
}

/* 0x206f4199 -- the header's words: its colour (0x2070fe84: 0xf010, or
 * 0xf00f once the eye is past z cx, cx made to point the lights' way and
 * moved to the threshold), that z (fe8c, fe92), half the width either side
 * (fe88, fe8e), and the width over bx, rounded up (fe94). */
static void light_header(void)
{
    uint16_t start = M16(V(0x2070fe5e));

    if ((start ^ CX) & 0x8000)
        SET_CX(-CX);
    SET_CX(CX + start);
    SET_DX(0xf010);
    if (CX & 0x8000) {
        if (!((int16_t)CX > (int16_t)LIGHTS_EYE))
            SET_DX(0xf00f);
    } else {
        if (!((int16_t)CX < (int16_t)LIGHTS_EYE))
            SET_DX(0xf00f);
    }
    M16(V(0x2070fe84)) = DX;
    M16(V(0x2070fe8c)) = CX;
    M16(V(0x2070fe92)) = CX;
    SET_AX(AX + AX);
    SET_AX(M16(V(0x2070fe5c)));
    SET_CX(sar16(AX, 1));
    M16(V(0x2070fe88)) = CX;
    SET_CX(-CX);
    M16(V(0x2070fe8e)) = CX;
    SET_AX(AX + BX + BX - 1);
    SET_DX(0);
    div16(BX);
    M16(V(0x2070fe94)) = AX;
}

/* 0x206f39cc -- the end bars (with GLOBAL +0x1204), a light either side
 * just short of the threshold, unless the eye is past it. */
static void light_end_bars(void)
{
    if (M16(G + 0x1204) == 0)
        return;
    SET_BX(M16(V(0x2070fe5e)));
    if (!(BX & 0x8000)) {
        if ((int16_t)BX > (int16_t)LIGHTS_EYE)
            return;
        SET_BX(BX + 8);
    } else {
        if ((int16_t)BX < (int16_t)LIGHTS_EYE)
            return;
        SET_BX(BX - 8);
    }
    SET_AX((M16(V(0x2070fe5c)) >> 1) + 5);
    {
        uint16_t a = AX;

        SET_AX(0xf015);
        light_colour();
        SET_AX(a);
    }
    light_point();
    SET_AX(-AX);
    light_point();
}

/* 0x206f3a2e -- the sequenced flashers, from dx: the step 0x2000 << 32
 * over (fe6e times 0xc910) (fe6e is never set: a divide by zero the host
 * repairs), the angle from 0xc000 (0x2071034e, the top of the dword at
 * 0x2071034c); fe6c moved on by the next z; then 8 * fe70 - 1 steps (fe70
 * is never set either), lights on the steps whose low three bits are 5 or
 * more, by z until fe6c and round a circle of radius fe6e after. */
static void light_sequence(void)
{
    SET_BX(DX);
    eax = (uint32_t)(int32_t)(int16_t)M16(V(0x2070fe6e));
    imul32(0xc910);
    ecx = eax;
    edx = 0x2000;
    eax = 0;
    idiv32(ecx);
    M32(V(0x20710348)) = eax;
    M16(V(0x2071034e)) = 0xc000;
    if (!(BX & 0x8000)) {
        if ((int16_t)BX > (int16_t)LIGHTS_EYE)
            return;
        SET_DX(0x64);
    } else {
        if ((int16_t)BX < (int16_t)LIGHTS_EYE)
            return;
        SET_DX(0xff9c);
    }
    SET_BX(BX + DX);
    M16(V(0x2070fe6c)) += BX;
    SET_AX(0xf015);
    light_colour();
    SET_AX(0);
    ecx = M8(V(0x2070fe70));
    if (CX == 0)
        return;
    ecx <<= 3;
    ecx -= 1;
    do {
        if ((DX & 0x8000) ? (int16_t)BX <= (int16_t)M16(V(0x2070fe6c))
                          : (int16_t)BX >= (int16_t)M16(V(0x2070fe6c)))
            goto circle;
        ebp = ecx;
        SET_BP(BP & 7);
        if (BP >= 5)
            light_point();
        SET_BX(BX + DX);
    } while (--ecx != 0);
    return;
circle:
    do {
        ebp = ecx;
        SET_BP(BP & 7);
        if (BP >= 5) {
            uint32_t keep_ecx = ecx;
            uint16_t keep_dx = DX, keep_di = DI, z, carry;

            SET_BX(M16(V(0x2071034e)));
            UTIL_SINCOS(BX, V(0x206fd1d8), V(0x206fd1da));
            SET_DI(keep_di);
            SET_BX(M16(V(0x2070fe6e)));
            SET_AX(M16(V(0x206fd1d8)));
            imul16(BX);
            carry = AX >> 15;
            SET_AX(AX + AX);
            SET_DX(DX + DX + carry);
            SET_DX(DX + M16(V(0x2070fe6e)));
            z = DX;
            SET_AX(M16(V(0x206fd1da)));
            imul16(BX);
            carry = AX >> 15;
            SET_AX(AX + AX);
            SET_DX(DX + DX + carry);
            SET_DX(DX + M16(V(0x2070fe6c)));
            SET_BX(DX);
            SET_AX(z);
            SET_DX(keep_dx);
            ecx = keep_ecx;
            light_point();
        }
        {
            uint16_t d = DX;

            eax = (uint32_t)(int32_t)(int16_t)DX;
            imul32(M32(V(0x20710348)));
            M32(V(0x2071034c)) += eax;
            SET_DX(d);
        }
        SET_CX(CX - 1);
    } while (CX != 0);
}

/* 0x206f40ba -- a VASI bar's colour for the glide angle ax: the carry
 * (none) when the eye is on the other side of the VASI's z; white
 * (0xf015) when the eye is within GLOBAL +0xce2 of twice its distance;
 * else red (0xf00f) unless the eye's slope (its height +0xce2 over the
 * distance) is above the angle's (its sine over its cosine), all unsigned
 * divides the host repairs. */
static int vasi_colour(void)
{
    uint16_t distance;

    SET_BX(M16(G + 0xce6));
    SET_CX(BX);
    SET_BX(BX - M16(V(0x2070fe68)));
    SET_CX(CX ^ BX);
    if (CX & 0x8000)
        return 1;
    if (BX & 0x8000)
        SET_BX(-BX);
    SET_CX(BX >> 1);
    if (CX < M16(G + 0xce2)) {
        SET_AX(0xf015);
        return 0;
    }
    distance = BX;
    SET_BX(AX);
    {
        uint32_t keep_edi = edi;

        UTIL_SINCOS(BX, V(0x206fd1d8), V(0x206fd1da));
        edi = keep_edi;
    }
    SET_DX(M16(V(0x206fd1d8)));
    SET_AX(0);
    div16(M16(V(0x206fd1da)));
    SET_CX(AX);
    SET_DX(M16(G + 0xce2));
    SET_AX(0);
    SET_BX(distance);
    div16(BX);
    SET_AX(AX > CX ? 0xf015 : 0xf00f);
    return 0;
}

/* 0x206f4171 -- a VASI bar in colour ax: five lights at the VASI's z from
 * its x 0x10 outward. */
static void vasi_bar(void)
{
    light_colour();
    SET_AX(M16(V(0x2070fe66)));
    SET_BX(0x10);
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    SET_BX(BX ^ DX);
    SET_BX(BX + AX);
    SET_CX(5);
    SET_DX(M16(V(0x2070fe68)));
    light_row_across();
}

/* 0x206f4021 -- the VASI: the spacing made to point the VASI's z's way,
 * the far bar half a spacing back (nothing when the eye is on the other
 * side of that), then its bars at the angle plus 0x2e, the angle (three
 * bars only) and the angle less 0x2e, a spacing apart. */
static void vasi(void)
{
    SET_AX(M16(V(0x2070fe6a)) ^ M16(V(0x2070fe68)));
    if (AX & 0x8000)
        M16(V(0x2070fe6a)) = -M16(V(0x2070fe6a));
    SET_AX(sar16(M16(V(0x2070fe6a)), 1));
    M16(V(0x2070fe68)) -= AX;
    SET_AX(AX ^ M16(G + 0xce6));
    if (AX & 0x8000)
        return;
    SET_AX(M16(V(0x2070fe64)) + 0x2e);
    if (!vasi_colour())
        vasi_bar();
    if (M8(V(0x2070fe63)) != 1) {
        M16(V(0x2070fe68)) += M16(V(0x2070fe6a));
        SET_AX(M16(V(0x2070fe64)));
        if (!vasi_colour())
            vasi_bar();
    }
    M16(V(0x2070fe68)) += M16(V(0x2070fe6a));
    SET_AX(M16(V(0x2070fe64)) - 0x2e);
    if (!vasi_colour())
        vasi_bar();
}

/* 0x206f3b8b -- pattern 1: from 0x12c past the threshold, white; one
 * light for a count of 1, else (when the word 0x1204 past the instruction
 * is set -- retail loads GLOBAL into edi and tests [esi+0x1204]) a row of
 * that many, 0x12c apart. */
static void lights_1(void)
{
    SET_AX(0x12c);
    SET_BX(M16(V(0x2070fe5e)));
    if (BX & 0x8000)
        SET_AX(-AX);
    SET_BX(BX + AX);
    SET_CL(M8(V(0x2070fe62)));
    SET_CH(0);
    if (CX == 0)
        return;
    {
        uint16_t a = AX;

        SET_AX(0xf015);
        light_colour();
        SET_AX(a);
    }
    SET_CX(CX - 1);
    if (CX == 0) {
        light_point();
        SET_DX(BX);
        return;
    }
    imul16(CX);
    SET_AX(AX + BX);
    SET_CX(CX + 1);
    {
        uint16_t t = CX;

        SET_CX(BX);
        SET_BX(t);
    }
    SET_DX(AX);
    SET_AX(0);
    if (M16(esi + 0x1204) != 0)
        light_row_along();
}

/* 0x206f3bef -- pattern 8: the bar alone, from 0xc8 past the threshold. */
static void lights_8(void)
{
    SET_BP(0xc8);
    SET_DX(M16(V(0x2070fe5e)));
    if (DX & 0x8000)
        SET_BP(-BP);
    SET_DX(DX + BP);
    SET_AL(M8(V(0x2070fe62)));
    if (AL != 0)
        light_bar();
}

/* 0x206f3c6b, 0x206f3d0a -- the rows of patterns 2 to 5: flashing with bx
 * `flash`, seven rows across 0xc8 apart from the threshold, of five lights
 * `half` either side of the centre, and at the fifth bars from `bar_x` to
 * `bar_x2` either side. */
static void lights_rows(uint16_t flash, uint16_t half, uint16_t bar_x, uint16_t bar_x2)
{
    SET_AX(0xf016);
    SET_BX(flash);
    light_colour();
    SET_DX(M16(V(0x2070fe5e)));
    SET_BP(0xc8);
    if (DX & 0x8000)
        SET_BP(-BP);
    SET_SI(7);
    do {
        SET_DX(DX + BP);
        SET_AX(-half);
        SET_BX(half);
        SET_CX(5);
        light_row_across();
        if (SI == 3) {
            SET_AX(bar_x);
            SET_BX(bar_x2);
            SET_CX(5);
            light_row_across();
            SET_AX(-AX);
            SET_BX(-BX);
            light_row_across();
        }
        SET_SI(SI - 1);
    } while (SI != 0);
}

/* The bar after the rows: one row on (patterns 3 and 5), or back to an
 * eighth of a row short of the last but one (2 and 4). */
static void lights_bar_on(void)
{
    SET_AL(M8(V(0x2070fe62)));
    if (AL != 0) {
        SET_DX(DX + BP);
        light_bar();
    }
}

static void lights_bar_back(void)
{
    SET_AL(M8(V(0x2070fe62)));
    if (AL != 0) {
        SET_BX(sar16(BP, 3));
        SET_DX(DX + BX);
        SET_DX(DX - BP);
        SET_DX(DX - BP);
        light_bar();
    }
}

static void lights_2(void) { lights_rows(0x2000, 5, 0xffdf, 0xffe9); lights_bar_back(); }   /* 0x206f3c42 */
static void lights_3(void) { lights_rows(0x2000, 5, 0xffdf, 0xffe9); lights_bar_on(); }     /* 0x206f3c2b */
static void lights_4(void) { lights_rows(0x4000, 7, 0xffdd, 0xfff1); lights_bar_back(); }   /* 0x206f3cca */
static void lights_5(void) { lights_rows(0x4000, 7, 0xffdd, 0xfff1); lights_bar_on(); }     /* 0x206f3cf3 */

/* 0x206f3d69 -- patterns 6 and 7, 0x64 apart: its own header (0x2d, by
 * 5); red rows near the threshold (pattern 7: nine pairs), then flashing
 * rows of five to the end, with bars at the sixth from the end of the
 * first (pattern 7 the fourth too); the bar from the sixth. */
static void lights_6(void)
{
    uint16_t sixth = 0;

    SET_AX(0x2d);
    SET_BX(5);
    SET_CX(5);
    light_header();
    SET_DX(M16(V(0x2070fe5e)));
    SET_BP(0x64);
    if (DX & 0x8000)
        SET_BP(-BP);
    SET_AX(0xf00f);
    light_colour();
    SET_DX(DX + BP);
    if (M8(V(0x2070fe61)) != 7) {
        SET_AX(0xffce);
        SET_BX(0xffe2);
        SET_CX(5);
        light_row_across();
        SET_AX(-AX);
        SET_BX(-BX);
        light_row_across();
        SET_DX(DX + BP);
        SET_BX(BX + 0xa);
        SET_CX(3);
        light_row_across();
        SET_AX(-AX);
        SET_BX(-BX);
        light_row_across();
        SET_AX(0xfff6);
        SET_BX(0xa);
        SET_CX(5);
        light_row_across();
        SET_SI(0x16);
        SET_DX(DX + BP);
    } else {
        uint16_t d = DX;

        SET_SI(9);
        SET_AX(0xffce);
        SET_BX(0xffd8);
        SET_CX(3);
        do {
            light_row_across();
            SET_AX(-AX);
            SET_BX(-BX);
            light_row_across();
            SET_AX(-AX);
            SET_BX(-BX);
            SET_DX(DX + BP);
            SET_SI(SI - 1);
        } while (SI != 0);
        SET_DX(d);
        SET_SI(0x18);
    }
    SET_AX(0xf016);
    SET_BX(0x4000);
    light_colour();
    do {
        int pair = 0;

        SET_AX(0xfff6);
        SET_BX(0xa);
        SET_CX(5);
        light_row_across();
        if (SI == 0x14 && M8(V(0x2070fe61)) == 7) {
            SET_AX(0xffe0);
            SET_BX(0xffef);
            SET_CX(4);
            pair = 1;
        } else if (SI == 0xf) {
            SET_AX(0xffce);
            SET_BX(0xfff1);
            SET_CX(8);
            sixth = DX;
            pair = 1;
        }
        if (pair) {
            light_row_across();
            SET_AX(-AX);
            SET_BX(-BX);
            light_row_across();
        }
        SET_DX(DX + BP);
        SET_SI(SI - 1);
    } while (SI != 0);
    SET_BX(sixth);
    SET_AL(M8(V(0x2070fe62)));
    if (AL != 0) {
        SET_DX(BX);
        SET_BX(sar16(BP, 3));
        SET_DX(DX + BX);
        light_bar();
    }
}

/* 0x206f3eb1 -- pattern 9, 0x64 apart: white; rows along the centre and
 * either side, then rows across widening to the end.  bx the first row's
 * z. */
static void lights_9(void)
{
    uint16_t first, along;

    SET_DX(M16(V(0x2070fe5e)));
    SET_BP(0x64);
    if (DX & 0x8000)
        SET_BP(-BP);
    SET_AX(0xf015);
    light_colour();
    SET_DX(DX + BP);
    first = DX;
    SET_CX(DX);
    SET_DX(DX + BP + BP + BP);
    SET_AX(0);
    SET_BX(4);
    light_row_along();
    along = DX;
    SET_SI((BP << 2) + BP);
    SET_CX(CX + SI);
    SET_DX(DX + SI);
    light_row_along();
    SET_CX(CX + SI);
    SET_DX(DX + SI);
    SET_AX(0xfffd);
    light_row_along();
    SET_AX(-AX);
    light_row_along();
    SET_CX(CX + SI);
    SET_DX(DX + SI);
    light_row_along();
    SET_AX(-AX);
    light_row_along();
    SET_CX(CX + SI - BP);
    SET_DX(DX + SI + SI + BP);
    SET_AX(0xfffb);
    SET_BX(0xb);
    light_row_along();
    SET_AX(-AX);
    light_row_along();
    SET_AX(0);
    light_row_along();
    SET_DX(along + BP);
    SET_AX(0xffec);
    SET_BX(0x14);
    SET_CX(9);
    light_row_across();
    SET_DX(DX + SI);
    SET_AX(0xffe7);
    SET_BX(0x19);
    SET_CX(0xb);
    light_row_across();
    SET_DX(DX + SI);
    SET_AX(0xffdf);
    SET_BX(0x21);
    SET_CX(0xe);
    light_row_across();
    SET_DX(DX + SI);
    SET_AX(0xffce);
    SET_BX(0xffec);
    SET_CX(7);
    light_row_across();
    SET_AX(-AX);
    SET_BX(-BX);
    light_row_across();
    SET_DX(DX + SI);
    light_row_across();
    SET_AX(-AX);
    SET_BX(-BX);
    light_row_across();
    SET_BX(first);
}

/* 0x206f3fca -- pattern 10: pattern 9 and red rows along either side of
 * its start, eight spacings long. */
static void lights_10(void)
{
    uint16_t d;

    lights_9();
    d = DX;
    SET_DX(BX);
    SET_AX(0xf00f);
    light_colour();
    SET_BP(BP << 3);
    SET_CX(DX);
    SET_DX(DX + BP);
    SET_AX(0xffdd);
    SET_BX(9);
    light_row_along();
    SET_AX(-AX);
    light_row_along();
    SET_AX(AX - 5);
    light_row_along();
    SET_AX(-AX);
    light_row_along();
    SET_AX(AX + 5);
    light_row_along();
    SET_AX(-AX);
    light_row_along();
    SET_DX(d);
}

/* 0x206f38db -- the lights for the record at esi + 2, off the map
 * (GLOBAL +0xb5c) and unless the view's block +0x10 is 1: the header, the
 * end bars, the pattern (through 0x2070fe32), the flashers, the VASI and a
 * return; run from the header or past it, GLOBAL +0x127e 0xffff
 * meanwhile. */
static void approach_lights(void)
{
    edi = G;
    SET_AX(M16(edi + 0xce6));
    LIGHTS_EYE = AX;
    ebx = M32(edi + 0x1198);
    if (M32(ebx + 0x10) == 1)
        return;
    if (M32(edi + 0xb5c) == 0)
        return;
    for (ebx = 0x11; (int32_t)ebx >= 0; ebx--) {
        SET_AL(M8(ebx + esi + 2));
        M8(ebx + V(0x2070fe5a)) = AL;
    }
    edi = V(0x2070fe96);
    SET_AX(0xa);
    SET_BX(0xa);
    SET_CX(5);
    light_header();
    if (M8(V(0x2070fe60)) & 4)
        light_end_bars();
    SET_DX(M16(V(0x2070fe5e)));
    ebx = M8(V(0x2070fe61));
    ebx -= 1;
    if ((int32_t)ebx >= 0 && ebx <= 9)
        routine(M32(V(0x2070fe32) + ebx * 4))();
    if (M8(V(0x2070fe60)) & 0x10)
        light_sequence();
    if (M8(V(0x2070fe63)) != 0)
        vasi();
    M16(edi) = 0x22;
    edi = V(0x20710348) - edi;
    eax = M8(V(0x2070fe60)) & 1 ? V(0x2070fe82) : V(0x2070fe96);
    M32(V(0x206f9126)) = eax;
    {
        uint16_t keep = M16(G + 0x127e);

        M16(G + 0x127e) = 0xffff;
        run_program(M32(PROGRAM_PC), edi);
        eax = G;
        M16(eax + 0x127e) = keep;
    }
}

/* 0x206ef03c -- the view kept (GLOBAL +0xce8's matrix, +0xcdc's eye, the
 * sun at +0xb28.., the angles at +0x5c8..) at 0x206ff860.., then turned by
 * pitch ax, bank bx and heading cx. */
static void view_turn_to(void)
{
    uint32_t keep_eax = eax, keep_ecx = ecx, i;

    eax = G;
    for (i = 0; i < 18; i++)
        M8(V(0x206ff860) + i) = M8(eax + 0xce8 + i);
    for (i = 0; i < 12; i++)
        M8(V(0x206ff872) + i) = M8(eax + 0xcdc + i);
    esi = eax + 0xce8;
    ecx = 0;
    M32(V(0x206ff87e)) = M32(eax + 0xb28);
    M32(V(0x206ff882)) = M32(eax + 0xb2c);
    M32(V(0x206ff886)) = M32(eax + 0xb30);
    M32(V(0x206ff88a)) = M32(eax + 0x5c8);
    M32(V(0x206ff88e)) = M32(eax + 0x5cc);
    M32(V(0x206ff892)) = M32(eax + 0x5d0);
    edx = keep_ecx;
    eax = keep_eax;
    edi = G;
    M16(edi + 0x5ca) = AX;
    M16(edi + 0x5ce) = BX;
    M16(edi + 0x5d2) = DX;
    transform_turn();
    M16(V(0x206f9180)) = 0;
    M16(V(0x206f9196)) += 1;
}

/* 0x206ef0e1 -- the view put back. */
static void view_put_back(void)
{
    uint32_t i;

    eax = G;
    for (i = 0; i < 18; i++)
        M8(eax + 0xce8 + i) = M8(V(0x206ff860) + i);
    for (i = 0; i < 12; i++)
        M8(eax + 0xcdc + i) = M8(V(0x206ff872) + i);
    esi = V(0x206ff87e);
    edi = eax + 0xce8;
    ecx = 0;
    M32(eax + 0xb28) = M32(V(0x206ff87e));
    M32(eax + 0xb2c) = M32(V(0x206ff882));
    M32(eax + 0xb30) = M32(V(0x206ff886));
    M32(eax + 0x5c8) = M32(V(0x206ff88a));
    M32(eax + 0x5cc) = M32(V(0x206ff88e));
    edx = M32(V(0x206ff892));
    M32(eax + 0x5d0) = edx;
    M16(V(0x206f9196)) -= 1;
    M16(V(0x206f9180)) = 0;
}

/* 0x206f38b0 -- +0x48: the lights for the record at esi + 2 with the view
 * turned to its heading; the counter left at esi. */
static void approach_lights_turned(void)
{
    uint32_t keep_ebx = ebx, keep_esi = esi, keep_edi = edi;

    SET_AX(0);
    SET_BX(0);
    SET_CX(M16(esi + 2));
    view_turn_to();
    esi = keep_esi;
    approach_lights();
    view_put_back();
    M32(V(0x206f9126)) = keep_esi;
    ebx = keep_ebx, esi = keep_esi, edi = keep_edi;
}

/* 0x206e4357 -- 0x72, approach lights (0x206f38b0), off the map; on past
 * the record. */
static void op_approach_lights(void)
{
    edi = G;
    if (M32(edi + 0xb5c) != 0)
        approach_lights_turned();
    M32(V(0x206f9126)) += 0x14;
}

SERVICE_RAW(approach_lights_turned_svc, 0);
static void approach_lights_turned_svc_body(const uint32_t *arg)
{
    (void)arg;
    approach_lights_turned();
}

/* +0x4c: 0x206f38db itself. */
SERVICE_RAW(approach_lights_svc, 0);
static void approach_lights_svc_body(const uint32_t *arg)
{
    (void)arg;
    approach_lights();
}

/* ---- buildings: 0x49, .text+0x87d6..+0x89e1 and +0x14200..+0x1694a ----------------- */

/* 0x49 draws a generic building by filling in one of four built-in
 * programs (templates of 0x200 bytes from 0x20710ad0: three boxes and an
 * octagon) and running it.  A template's words, from its base t:
 *   +0, +2       the apparent width and height (the walls' texture limits)
 *   +4..         the program: +8 the sphere (centre, +0xe radius) of its
 *                0x2c, +0x10/+0x14 its detail opcode (0x5f or 0x6d) and
 *                operand, then the corners and the walls' faces. */

/* A building's operands, by value: the position (base its foot), then the sizes. */
struct building {
    uint16_t x, base, z, height, width, depth;
    uint16_t ebx_high, ecx_high, edx_high, ebp_high;    /* for the register mirrors of the two nested programs */
};

/* Its half sizes and its top's y, from building_head(). */
struct building_half {
    uint16_t width, depth, top;
};

static void corner(uint32_t at, uint16_t x, uint16_t y, uint16_t z)
{
    M16(at) = x;
    M16(at + 2) = y;
    M16(at + 4) = z;
}

/* 0x206e97d6 -- the building's colours: with 0x206f931a 0xffff the drawing
 * state only (0x206f9125, GLOBAL +0xc90, +0xca0); else, off the map, the
 * built-in program 0x206fdb7c[min(0x206f931a, 7)] run without a context.
 * That run's destination is retail's leftover EDI, which nothing reads.
 * EBX, ECX, EDX and EBP mirror retail's: a native callback (0x8c) gets them. */
static void building_colours(struct building b, uint32_t destination)
{
    uint32_t colour, keep_context, g;

    if (M16(V(0x206f931a)) == 0xffff) {
        M8(V(0x206f9125)) = 0;
    } else {
        if (M16(G + 0xdca) != 0)
            return;
        colour = M16(V(0x206f931a));
        if (colour > 7)
            colour = 7;
        ebx = (uint32_t)b.ebx_high << 16 | b.base;
        ecx = (uint32_t)b.ecx_high << 16 | b.z;
        edx = (uint32_t)b.edx_high << 16 | b.height;
        ebp = colour;
        keep_context = M32(V(0x206f919c));
        M32(V(0x206f919c)) = 0;
        run_nested(M32(V(0x206fdb7c) + colour * 4), destination);
        M32(V(0x206f919c)) = keep_context;
        M8(V(0x206f9125)) = 0;
    }
    g = G;
    M16(g + 0xc90) = 0;
    M16(g + 0xca0) = 0;
}

/* The opening every kind shares: half the width and depth, the height times
 * 4; the base and top points at `points` and `points` + 6; the detail jump
 * (0x5f by the height, or 0x6d by a quarter of the mean width plus one,
 * when that half is the larger); GLOBAL +0x832 0xe with the eye
 * (0x206f9184, 0x206f918c, 0x206f9190) inside, off the map; the sphere,
 * radius the largest of half the height and the half sizes. */
static struct building_half building_head(uint32_t t, uint32_t points, struct building b)
{
    uint16_t width = b.width >> 1, depth = b.depth >> 1, height = b.height << 2;
    uint16_t mean = (width + depth) >> 1, radius = height >> 1;

    corner(points, b.x, b.base, b.z);
    corner(points + 6, b.x, height + b.base, b.z);
    if (mean < height) {
        M16(t + 0x10) = 0x5f;
        M16(t + 0x14) = height;
    } else {
        M16(t + 0x10) = 0x6d;
        M16(t + 0x14) = (mean >> 1) + 1;
    }
    if (M16(G + 0xdca) == 0 &&
        (int16_t)M16(V(0x206f918c)) >= (int16_t)b.base &&
        (int16_t)M16(V(0x206f918c)) <= (int16_t)(b.base + height) &&
        (int16_t)M16(V(0x206f9184)) >= (int16_t)(b.x - width) &&
        (int16_t)M16(V(0x206f9184)) <= (int16_t)(b.x + width) &&
        (int16_t)M16(V(0x206f9190)) >= (int16_t)(b.z - depth) &&
        (int16_t)M16(V(0x206f9190)) <= (int16_t)(b.z + depth))
        /* RETAIL BUG (fixed, not kept): G3D-14 -- retail's kind 1 marks +0x832 after a push edi that is never
         * popped, then returns to edi's value; ours marks it and goes on (see building_box). */
        M16(G + 0x832) = 0xe;
    if (radius < width)
        radius = width;
    if (radius < depth)
        radius = depth;
    corner(t + 8, b.x, (height >> 1) + b.base, b.z);
    M16(t + 0xe) = radius;
    return (struct building_half){width, depth, height + b.base};
}

/* The apparent width (of the mean of the two sizes) and, for 0x206f931a 5
 * and 6, height, at the view's scale (its block's first and third dwords),
 * doubled, to t +0 and +2; with other colours +2 the height itself.
 * Returns the last scale it read. */
static uint32_t building_size(uint32_t t, uint16_t width, uint16_t depth, uint16_t height)
{
    uint16_t mean = (uint16_t)(width + depth) >> 1;
    uint32_t scale = M32(M32(G + 0x1198));

    M16(t) = size_quotient(scale, mean).quotient << 1;
    if (M16(V(0x206f931a)) >= 5 && M16(V(0x206f931a)) <= 6) {
        scale = M32(M32(G + 0x1198) + 8);
        height = size_quotient(scale, height).quotient << 1;
    }
    M16(t + 2) = height;
    return scale;
}

/* A wall facing (nx, nz): its shade from the sun (GLOBAL +0xb2a, +0xb32;
 * dark when facing away, through 0x206f91bb's ambient), in 0x20 steps, as
 * u; its texture extents from half its length (at most 0x1e) and half the
 * height, each cut to the apparent size at t +0/+2 (but not below 4), even
 * less one -- four (u, v) at `at`. */
static void building_wall(uint32_t t, uint16_t length, uint16_t height, int16_t nx, int16_t nz, uint32_t at)
{
    uint32_t g = G;
    uint16_t light, lit, u, u_end, v_end, limit;

    length >>= 1;
    height >>= 1;
    if (length >= 0x1e)
        length = 0x1e;
    light = (uint32_t)(nx * (int16_t)M16(g + 0xb2a)) >> 16;
    light += (uint32_t)(nz * (int16_t)M16(g + 0xb32)) >> 16;
    light <<= 1;
    if (!(light & 0x8000))
        light = 0;
    light = -light;
    lit = 0x7fff - M16(V(0x206f91bb));
    lit = (uint32_t)(uint16_t)(light << 1) * (uint16_t)(lit << 1) >> 16;
    lit += M16(V(0x206f91bb));
    lit += M16(V(0x206f91bb));
    u = (uint16_t)~lit >> 8 & 0xe0;
    limit = M16(t);
    if (length > limit) {
        length = limit;
        if (length < 4)
            length = 4;
    }
    limit = M16(t + 2);
    if (height > limit) {
        height = limit;
        if (height < 4)
            height = 4;
    }
    u_end = ((u + length) & 0xfffe) - 1;
    v_end = (height & 0xfffe) - 1;
    M16(at) = u;
    M16(at + 2) = 0;
    M16(at + 6) = u_end;
    M16(at + 8) = 0;
    M16(at + 0xc) = u_end;
    M16(at + 0xe) = v_end;
    M16(at + 0x12) = u;
    M16(at + 0x14) = v_end;
}

/* Run the filled template, GLOBAL +0x1174 1 meanwhile off the map, the
 * program counter kept.  EBX and EBP mirror retail's, for a native callback
 * (0x8c): the scale's high half with the walls' light factor, and the height. */
static void building_run(uint32_t t, struct building b, uint32_t scale, uint16_t height)
{
    uint32_t g = G, keep_pc;

    if (M16(g + 0xdca) == 0)
        M16(g + 0x1174) = 1;
    keep_pc = M32(PROGRAM_PC);
    ebx = (scale & 0xffff0000u) | (uint16_t)((0x7fff - M16(V(0x206f91bb))) << 1);
    ebp = (uint32_t)b.ebp_high << 16 | height;
    run_program(t + 4, g);
    M32(PROGRAM_PC) = keep_pc;
    M16(G + 0x1174) = 0;
}

/* 0x206f5200, 0x206f5a30, 0x206f6290 -- the boxes, kinds 0, 1 and 2, each
 * its template (0x20710ad0 + 0x200 * kind).  Kind 1 raises the roof's
 * ridge and its walls' texture by the width; kind 2 widens the base by a
 * quarter and narrows the top by one.
 *
 * Retail's kind 1 (0x206f5b07) pushes edi before setting GLOBAL +0x832 and
 * never pops it, so with the eye inside it returns to edi's value and
 * crashes; this one goes on as the others do (docs/modules/g3d.md). */
static void building_box(uint32_t kind, struct building b)
{
    uint32_t t = V(0x20710ad0) + 0x200 * kind;
    struct building_half half = building_head(t, t + 0x1de, b);
    uint16_t w = half.width, d = half.depth, top = half.top, height;
    uint32_t scale;

    if (kind == 2) {
        w += w >> 2;
        d += d >> 2;
    }
    corner(t + 0x1e, b.x + w, b.base, b.z + d);
    corner(t + 0x24, b.x - w, b.base, b.z + d);
    corner(t + 0x2a, b.x - w, b.base, b.z - d);
    corner(t + 0x30, b.x + w, b.base, b.z - d);
    if (kind == 2) {
        w = half.width - (half.width >> 2);
        d = half.depth - (half.depth >> 2);
    }
    corner(t + 0x36, b.x + w, top, b.z + d);
    corner(t + 0x3c, b.x - w, top, b.z + d);
    corner(t + 0x42, b.x - w, top, b.z - d);
    corner(t + 0x48, b.x + w, top, b.z - d);
    corner(t + 0xf8, b.x + w, top, b.z + d);
    corner(t + 0x12a, b.x - w, top, b.z + d);
    corner(t + 0x15c, b.x - w, top, b.z - d);
    corner(t + 0x18e, b.x + w, top, b.z - d);
    corner(t + 0x1be, b.x + w, top, b.z + d);
    corner(t + 0x6c, b.x + w, top, b.z + d);
    corner(t + 0x8c, b.x - w, top, b.z + d);
    corner(t + 0xac, b.x - w, top, b.z - d);
    corner(t + 0xcc, b.x + w, top, b.z - d);
    if (w < 0x10)
        w += w;
    if (d < 0x10)
        d += d;
    height = top & 0xfffe;
    w &= 0xfffe;
    d &= 0xfffe;
    scale = building_size(t, w, d, height);
    building_wall(t, d, height, 0x7fff, 0, t + 0x106);
    building_wall(t, d, height, -0x7fff, 0, t + 0x16a);
    building_wall(t, w, height, 0, 0x7fff, t + 0x138);
    building_wall(t, w, height, 0, -0x7fff, t + 0x19c);
    if (kind == 1) {
        M16(t + 0x44) += w;
        M16(t + 0x4a) += w;
        M16(t + 0x11a) += w >> 1;
        M16(t + 0x178) += w >> 1;
        M16(t + 0x1aa) += w >> 1;
        M16(t + 0x1b0) += w >> 1;
    }
    building_run(t, b, scale, height);
}

/* 0x206f6b00 -- the octagon, kind 3 (0x207110d0): its eight corners at
 * the half sizes and half of them again, bottom and top, and eight walls;
 * its sizes halved and four more before the walls. */
static void building_octagon(struct building b)
{
    uint32_t t = V(0x207110d0);
    struct building_half half = building_head(t, t + 0x35e, b);
    uint16_t w = half.width, d = half.depth, top = half.top, w2 = w >> 1, d2 = d >> 1, height;
    uint32_t scale;

    corner(t + 0x1e, b.x + w, b.base, b.z + d2);
    corner(t + 0x24, b.x + w2, b.base, b.z + d);
    corner(t + 0x2a, b.x - w2, b.base, b.z + d);
    corner(t + 0x30, b.x - w, b.base, b.z + d2);
    corner(t + 0x36, b.x - w, b.base, b.z - d2);
    corner(t + 0x3c, b.x - w2, b.base, b.z - d);
    corner(t + 0x42, b.x + w2, b.base, b.z - d);
    corner(t + 0x48, b.x + w, b.base, b.z - d2);
    corner(t + 0x4e, b.x + w, top, b.z + d2);
    corner(t + 0x54, b.x + w2, top, b.z + d);
    corner(t + 0x5a, b.x - w2, top, b.z + d);
    corner(t + 0x60, b.x - w, top, b.z + d2);
    corner(t + 0x66, b.x - w, top, b.z - d2);
    corner(t + 0x6c, b.x - w2, top, b.z - d);
    corner(t + 0x72, b.x + w2, top, b.z - d);
    corner(t + 0x78, b.x + w, top, b.z - d2);
    corner(t + 0x1a8, b.x + w, top, b.z + d2);
    corner(t + 0x1da, b.x + w, top, b.z + d2);
    corner(t + 0x20c, b.x - w2, top, b.z + d);
    corner(t + 0x23e, b.x - w2, top, b.z + d);
    corner(t + 0x270, b.x - w, top, b.z - d2);
    corner(t + 0x2a2, b.x - w, top, b.z - d2);
    corner(t + 0x2d4, b.x + w2, top, b.z - d);
    corner(t + 0x306, b.x + w2, top, b.z - d);
    corner(t + 0x336, b.x + w2, top, b.z - d);
    corner(t + 0x9c, b.x + w, top, b.z + d2);
    corner(t + 0xbc, b.x + w, top, b.z + d2);
    corner(t + 0xdc, b.x - w2, top, b.z + d);
    corner(t + 0xfc, b.x - w2, top, b.z + d);
    corner(t + 0x11c, b.x - w, top, b.z - d2);
    corner(t + 0x13c, b.x - w, top, b.z - d2);
    corner(t + 0x15c, b.x + w2, top, b.z - d);
    corner(t + 0x17c, b.x + w2, top, b.z - d);
    w = w2 + 4;
    d = d2 + 4;
    height = top & 0xfffc;
    w &= 0xfffc;
    d &= 0xfffc;
    scale = building_size(t, w, d, height);
    building_wall(t, d, height, 0x7fff, 0, t + 0x1b6);
    building_wall(t, w, height, 0x5a82, 0x5a82, t + 0x1e8);
    building_wall(t, w, height, 0, 0x7fff, t + 0x21a);
    building_wall(t, w, height, -0x5a82, 0x5a82, t + 0x24c);
    building_wall(t, d, height, -0x7fff, 0, t + 0x27e);
    building_wall(t, w, height, -0x5a82, -0x5a82, t + 0x2b0);
    building_wall(t, w, height, 0, -0x7fff, t + 0x2e2);
    building_wall(t, w, height, 0x5a82, -0x5a82, t + 0x314);
    building_run(t, b, scale, height);
}

/* 0x206e9888, 0x206e98a2, 0x206e98bc, 0x206e98d6 -- 0x49's four kinds,
 * through 0x206fdb9c: 0x206f90f6 1 for the boxes, the colours, the
 * building. */
static void building_kind(uint32_t kind, struct building b, uint32_t destination)
{
    if (kind != 3)
        M16(V(0x206f90f6)) = 1;
    building_colours(b, destination);
    if (kind == 3)
        building_octagon(b);
    else
        building_box(kind, b);
}

/* The kinds as routine() enters them, with retail's registers. */
static void building_registers(uint32_t kind)
{
    building_kind(kind, (struct building){.x = AX, .base = DX, .z = BX, .height = CX, .width = SI, .depth = DI,
                                          .ebx_high = ebx >> 16, .ecx_high = ecx >> 16, .edx_high = edx >> 16,
                                          .ebp_high = ebp >> 16}, edi);
}

static void building_0(void) { building_registers(0); }
static void building_1(void) { building_registers(1); }
static void building_2(void) { building_registers(2); }
static void building_3(void) { building_registers(3); }

/* 0x206e997d -- 0x49, a building: the eye in the object (0x206e6aa8); the
 * operand's +4 to 0x206f931c; its first word the colours (0x206f931a: the
 * low three bits, or 0xffff when negative) and the kind (bits 4 and 3, or
 * the low two when negative); position, sizes from the next six words. */
static void op_building(void)
{
    uint32_t operand = esi, destination = edi, kind, target;
    uint32_t far_eax = eax, far_ecx = ecx, far_edx = edx;
    uint16_t eye_done = M16(V(0x206f917e)), turned = M16(V(0x206f9180)), distance = M16(V(0x206f9196)), colours;
    struct building b = {.ebx_high = ebx >> 16};        /* ebp's is 0: the kind */

    (void)eye_in_object_turned();
    if (eye_done == 0) {        /* 0x206e69cd leaves GLOBAL in edi and ecx, but only when it computes the eye */
        destination = G;
        far_eax = M32(V(0x206f9192));
        far_ecx = G + 0x5b0;
    }
    if (turned == 0 && distance == 0) {
        far_eax = M32(V(0x206f9192));
    } else if (turned == 0 && M16(V(0x206f9198)) != 0) {    /* and 0x206e6aa8 z in edx:eax when it turns it */
        far_eax = M32(V(0x206fd1c8)) + M32(V(0x206fd1d0));
        far_edx = M32(V(0x206f918e));
    }
    b.ecx_high = far_ecx >> 16, b.edx_high = far_edx >> 16;
    M16(V(0x206f931c)) = M16(operand + 4);
    colours = M16(operand + 2);
    if (colours & 0x8000) {
        kind = colours & 3;
        colours = 0xffff;
    } else {
        kind = colours >> 3 & 3;
        colours &= 7;
    }
    M16(V(0x206f931a)) = colours;
    b.x = M16(operand + 6);
    b.z = M16(operand + 0xa);
    b.base = M16(operand + 8);
    b.height = M16(operand + 0xc);
    b.depth = M16(operand + 0x10);
    b.width = M16(operand + 0xe);
    destination = (destination & 0xffff0000u) | b.depth;
    M32(PROGRAM_PC) += 0x12;
    target = M32(V(0x206fdb9c) + kind * 4);
    switch (target) {
    case 0x206e9888: building_kind(0, b, destination); break;
    case 0x206e98a2: building_kind(1, b, destination); break;
    case 0x206e98bc: building_kind(2, b, destination); break;
    case 0x206e98d6: building_kind(3, b, destination); break;
    default:                    /* not one of retail's: the registers it would be called with */
        eax = far_eax, ecx = far_ecx, edx = far_edx, ebp = kind * 4;
        SET_AX(b.x), SET_BX(b.z), SET_CX(b.height), SET_DX(b.base), SET_SI(b.width);
        edi = destination;
        routine(target)();
    }
}

/* ---- grids: .text+0x7d73..+0x87d5 ---------------------------------------------------- */

static void fast_triangle(uint16_t depth, const struct fast_vertex *v);

/* 0x206e8d73 -- every cell of the grid (0x206fd922 columns, 0x206fd924
 * rows) within 0x206fd92a/0x206fd92c cells of the eye's, the far rows first
 * and each row's far cells first, the eye's row and column last, through
 * the routine at 0x206fd910 (bx the column, cx the row).  Its variables are
 * kept round it. */
static void grid_cells(uint32_t routine_at)
{
    uint32_t keep_cb = M32(V(0x206fd910));
    uint16_t keep[11];
    static const uint32_t at[11] = { 0x206fd914, 0x206fd916, 0x206fd918, 0x206fd91a, 0x206fd91c,
                                     0x206fd91e, 0x206fd920, 0x206fdbfe, 0x206fdc00, 0x206fdc02,
                                     0x206fdc04 };
    uint32_t i;

    for (i = 0; i < 11; i++)
        keep[i] = M16(V(at[i]));
    M32(V(0x206fd910)) = routine_at;
    M16(V(0x206fd916)) = M16(V(0x206fd922)) - 1;
    M16(V(0x206fd918)) = M16(V(0x206fd924)) - 1;
    edi = G;
    SET_AX(M16(edi + 0xcde) - M16(V(0x206f91ef)));
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    idiv16(M16(V(0x206fd926)));
    M16(V(0x206fd91e)) = AX;
    SET_AX(M16(edi + 0xce6) - M16(V(0x206f91f1)));
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    idiv16(M16(V(0x206fd928)));
    M16(V(0x206fd920)) = AX;
#define BOUND(to, a, b, plus, top)                                            \
    M16(V(to)) = 0;                                                           \
    SET_AX(plus ? M16(V(a)) + M16(V(b)) : M16(V(a)) - M16(V(b)));            \
    if (!(AX & 0x8000)) {                                                     \
        if ((int16_t)AX > (int16_t)M16(V(top)))                               \
            SET_AX(M16(V(top)));                                              \
        M16(V(to)) = AX;                                                      \
    }
    BOUND(0x206fdc00, 0x206fd91e, 0x206fd92a, 1, 0x206fd916)
    BOUND(0x206fdbfe, 0x206fd91e, 0x206fd92a, 0, 0x206fd916)
    BOUND(0x206fdc04, 0x206fd920, 0x206fd92c, 1, 0x206fd918)
    BOUND(0x206fdc02, 0x206fd920, 0x206fd92c, 0, 0x206fd918)
#undef BOUND
#define EYE_CELL(to, v, top, count)                                           \
    M16(V(to)) = 0;                                                           \
    SET_AX(M16(V(v)));                                                        \
    if ((int16_t)AX >= 0) {                                                   \
        M16(V(to)) = M16(V(top));                                             \
        if ((int16_t)AX < (int16_t)M16(V(count)))                             \
            M16(V(to)) = AX;                                                  \
    }
    EYE_CELL(0x206fd91a, 0x206fd91e, 0x206fd916, 0x206fd922)
    EYE_CELL(0x206fd91c, 0x206fd920, 0x206fd918, 0x206fd924)
#undef EYE_CELL
#define CELL(col, row)                                                        \
    { uint16_t b_ = (col), c_ = (row);                                        \
      SET_BX(b_); SET_CX(c_); routine(M32(V(0x206fd910)))();                  \
      SET_BX(b_); SET_CX(c_); }
#define ROW(row)                                                              \
    {                                                                         \
        int16_t c2;                                                           \
                                                                              \
        for (c2 = (int16_t)M16(V(0x206fdbfe)); c2 < (int16_t)M16(V(0x206fd91a)); c2++) \
            CELL((uint16_t)c2, (row))                                         \
        for (c2 = (int16_t)M16(V(0x206fdc00)); c2 > (int16_t)M16(V(0x206fd91a)); c2--) \
            CELL((uint16_t)c2, (row))                                         \
        CELL(M16(V(0x206fd91a)), (row))                                       \
    }
    {
        int16_t r;

        for (r = (int16_t)M16(V(0x206fdc04)); r > (int16_t)M16(V(0x206fd91c)); r--)
            ROW((uint16_t)r)
        for (r = (int16_t)M16(V(0x206fdc02)); r < (int16_t)M16(V(0x206fd91c)); r++)
            ROW((uint16_t)r)
        ROW(M16(V(0x206fd91c)))
    }
#undef ROW
#undef CELL
    for (i = 11; i-- > 0; )
        M16(V(at[i])) = keep[i];
    M32(V(0x206fd910)) = keep_cb;
}

/* 0x206e9706 -- which side of the triangle (corner esi, ebx, edi, heights
 * at +0xc, the cell's sizes 0x206fd926/0x206fd928 and origin
 * 0x206fd93c/0x206fd93e) the eye is on: the sign of a 64-bit sum of the
 * products of the eye's offsets with the normal's 32-bit terms. */
static int grid_facing(void)
{
    int64_t sum;
    int32_t t;

    t = (int32_t)(int16_t)(M16(esi + 0xc) - M16(ebx + 0xc)) * (int16_t)M16(V(0x206fd928));
    edx = (uint32_t)t;
    eax = ((uint32_t)M16(V(0x206fd93c)) << 16) - M32(G + 0xcdc);
    sum = (int64_t)(int32_t)eax * (int32_t)edx;
    t = (int32_t)(int16_t)(uint16_t)-M16(V(0x206fd926)) * (int16_t)M16(V(0x206fd928));
    edx = (uint32_t)t;
    eax = ((uint32_t)M16(ebx + 0xc) << 16) - M32(G + 0xce0);
    sum += (int64_t)(int32_t)eax * (int32_t)edx;
    t = (int32_t)(int16_t)M16(V(0x206fd926)) * (int16_t)(M16(edi + 0xc) - M16(ebx + 0xc));
    edx = (uint32_t)t;
    eax = ((uint32_t)M16(V(0x206fd93e)) << 16) - M32(G + 0xce4);
    sum += (int64_t)(int32_t)eax * (int32_t)edx;
    ebp = (uint32_t)sum;
    ecx = (uint32_t)((uint64_t)sum >> 32);
    return (int32_t)ecx < 0;
}

/* 0x206e9796 -- the triangle esi, edi, ebx through the textured fast
 * triangle: each corner's x, y, z, and its texture word's low and high
 * bytes as u and v; 0x206fdc41 counts it. */
static void grid_triangle(void)
{
    struct fast_vertex v[3];
    uint32_t corner[3] = { esi, edi, ebx }, i;

    for (i = 0; i < 3; i++) {
        uint32_t p = corner[i];
        uint16_t uv = M16(p + 0xe);

        v[2 - i].c[4] = M32(p);
        v[2 - i].c[3] = M32(p + 4);
        v[2 - i].c[2] = M32(p + 8);
        v[2 - i].c[1] = (uint32_t)(uv & 0xff) << 16;
        v[2 - i].c[0] = (uint32_t)(uv >> 8) << 16;
    }
    {
        uint32_t s = esi, d = edi;

        fast_triangle(0, v);
        edi = d, esi = s;
    }
    M16(V(0x206fdc41)) += 1;
}

/* 0x206e960a -- with neither of the cell's triangles drawn (0x206fdc41)
 * and the eye over it, GLOBAL +0x832 2.  The ground tiles' cells end here
 * too. */
static void grid_cell_eye(void)
{
    edi = G;
    if ((int16_t)M16(V(0x206fdc41)) < 1) {
        SET_AX(M16(V(0x206fd93c)));
        SET_BX(M16(V(0x206fd93e)));
        if ((int16_t)M16(edi + 0xcde) >= (int16_t)AX && (int16_t)M16(edi + 0xce6) >= (int16_t)BX) {
            SET_AX(AX + M16(V(0x206fd926)));
            SET_BX(BX + M16(V(0x206fd928)));
            if ((int16_t)M16(edi + 0xcde) <= (int16_t)AX && (int16_t)M16(edi + 0xce6) <= (int16_t)BX)
                M16(edi + 0x832) = 2;
        }
    }
}

/* 0x206e9508 -- a cell (bx the column, cx the row): its two triangles,
 * split along alternate diagonals, each drawn when it faces the eye; when
 * neither is drawn and the eye is over the cell, GLOBAL +0x832 2. */
static void grid_cell(void)
{
    uint16_t col = BX, row = CX, k0, k1, k2, k3;
    uint32_t corner;

    M16(V(0x206fd93a)) = (uint16_t)(row * M16(V(0x206fd92e)) + col);
    M16(V(0x206fd93c)) = (uint16_t)(col * M16(V(0x206fd926)) + M16(V(0x206f91ef)));
    M16(V(0x206fd93e)) = (uint16_t)(row * M16(V(0x206fd928)) + M16(V(0x206f91f1)));
    M16(V(0x206fdc41)) = 0;
    SET_AX(M16(V(0x206fd93a)) << 4);
    corner = (uint32_t)(int32_t)(int16_t)AX + M32(V(0x206f912a));
    if ((col ^ row) & 1) {
        ebx = esi = edi = corner;
        esi += 0x10;
        edi += M32(V(0x206fd932));
        if (!grid_facing())
            grid_triangle();
        k0 = M16(V(0x206fd93c)), k1 = M16(V(0x206fd93e));
        M16(V(0x206fd93c)) += M16(V(0x206fd926));
        M16(V(0x206fd93e)) += M16(V(0x206fd928));
        k2 = M16(V(0x206fd926)), k3 = M16(V(0x206fd928));
        M16(V(0x206fd926)) = (uint16_t)-k2;
        M16(V(0x206fd928)) = (uint16_t)-k3;
        { uint32_t t = edi; edi = esi; esi = t; }
        ebx = esi + 0x10;
        {
            int back = grid_facing();

            M16(V(0x206fd928)) = k3, M16(V(0x206fd926)) = k2;
            M16(V(0x206fd93e)) = k1, M16(V(0x206fd93c)) = k0;
            if (!back)
                grid_triangle();
        }
    } else {
        esi = corner;
        ebx = corner + 0x10;
        edi = ebx + M32(V(0x206fd932));
        k0 = M16(V(0x206fd93c));
        k2 = M16(V(0x206fd926));
        M16(V(0x206fd93c)) += k2;
        M16(V(0x206fd926)) = (uint16_t)-k2;
        {
            int back = grid_facing();

            M16(V(0x206fd926)) = k2, M16(V(0x206fd93c)) = k0;
            if (back)
                grid_triangle();
        }
        k1 = M16(V(0x206fd93e));
        k3 = M16(V(0x206fd928));
        M16(V(0x206fd93e)) += k3;
        M16(V(0x206fd928)) = (uint16_t)-k3;
        { uint32_t t = edi; edi = esi; esi = t; }
        ebx = esi - 0x10;
        {
            int back = grid_facing();

            M16(V(0x206fd928)) = k3, M16(V(0x206fd93e)) = k1;
            if (back)
                grid_triangle();
        }
    }
    M16(V(0x206f90f6)) = 1;
    grid_cell_eye();
}

/* 0x206e90c1 -- 0x15, a grid of ground: columns, rows, the cells' x and z
 * sizes, the origin's x and z, the lowest and highest heights, then a
 * texture word and a height for each vertex ((columns + 1) x (rows + 1)).
 * Its box's eight corners first (as table points 0..7): all out of view
 * on one side, the vertices are skipped; the eye inside the box below its
 * top draws its floor (the four lower corners, line colour 0x6900).  Then
 * the vertices into the point table and the cells drawn from the far ones
 * in. */
static void op_grid(void)
{
    uint32_t i, keep;

    M16(V(0x206fd92a)) = 0x1388;
    M16(V(0x206fd92c)) = 0x1388;
    esi += 2;
    lods16();
    M16(V(0x206fd922)) = AX;
    SET_AX(AX + 1);
    M16(V(0x206fd92e)) = AX;
    eax = (uint32_t)(int32_t)(int16_t)AX;
    eax <<= 4;
    M32(V(0x206fd932)) = eax;
    lods16();
    M16(V(0x206fd924)) = AX;
    SET_AX(AX + 1);
    M16(V(0x206fd930)) = AX;
    lods16();
    M16(V(0x206fd926)) = AX;
    SET_AX((uint16_t)((uint32_t)AX * M16(V(0x206fd922))));
    M16(V(0x206fd936)) = AX;
    lods16();
    M16(V(0x206fd928)) = AX;
    SET_AX((uint16_t)((uint32_t)AX * M16(V(0x206fd924))));
    M16(V(0x206fd938)) = AX;
    lods16();
    M16(V(0x206f91ef)) = AX;
    lods16();
    M16(V(0x206f91f1)) = AX;
    lods16();
    M16(V(0x206fdbf8)) = AX;
    lods16();
    M16(V(0x206fdbfa)) = AX;
    M8(V(0x206fdc0a)) = 0xff;
    M8(V(0x206fdc0c)) = 0;
    M8(V(0x206fdbfc)) = 0x7f;
    keep = esi;
    edi = M32(V(0x206f912a));
    for (i = 0; i < 8; i++) {
        uint32_t s = esi;

        SET_AX(M16(V(0x206f91ef)) + ((i & 1) ^ ((i >> 1) & 1) ? M16(V(0x206fd936)) : 0));
        SET_BX(M16(V(i < 4 ? 0x206fdbf8 : 0x206fdbfa)));
        SET_DX(M16(V(0x206f91f1)) + (i & 2 ? M16(V(0x206fd938)) : 0));
        point_from_words();
        esi = s;
        SET_AX(table_outcode(edi));
        M8(V(0x206fdc0a)) &= AL;
        M8(V(0x206fdc0c)) |= AL;
        SET_AL(M8(V(0x206f9122)));
        if ((int8_t)AL < (int8_t)M8(V(0x206fdbfc)))
            M8(V(0x206fdbfc)) = AL;
        edi += 0x10;
    }
    esi = keep;
    if (M8(V(0x206fdc0a)) != 0) {
        SET_AX((uint16_t)((uint32_t)M16(V(0x206fd92e)) * M16(V(0x206fd930))));
        SET_AX(AX << 2);
        eax = (uint32_t)(int32_t)(int16_t)AX;
        esi += eax;
        M32(V(0x206f9126)) = esi;
        return;
    }
    M8(V(0x206f9122)) = M8(V(0x206fdbfc));
    edi = G;
    SET_AX(M16(V(0x206fdbfa)));
    if ((int16_t)M16(edi + 0xce2) <= (int16_t)AX) {
        SET_AX(M16(V(0x206f91ef)));
        if ((int16_t)M16(edi + 0xcde) >= (int16_t)AX &&
            (int16_t)M16(edi + 0xcde) <= (int16_t)(uint16_t)(AX + M16(V(0x206fd936)))) {
            SET_AX(M16(V(0x206f91f1)));
            if ((int16_t)M16(edi + 0xce6) >= (int16_t)AX &&
                (int16_t)M16(edi + 0xce6) <= (int16_t)(uint16_t)(AX + M16(V(0x206fd938)))) {
                uint32_t s = esi;

                M32(edi + 0x3c0) = 0x6900;
                M16(edi + 0xc90) = 0;
                polygon_count();
                eax = 0;
                table_first();
                eax = 1;
                table_next();
                eax = 2;
                table_next();
                eax = 3;
                table_next();
                polygon_close();
                esi = s;
            }
        }
    }
    edi = M32(V(0x206f912a));
    {
        uint16_t x = 0, z = 0;

        for (;;) {
            M16(edi + 0xe) = M16(esi);
            SET_BX(M16(esi + 2));
            M16(edi + 0xc) = BX;
            esi += 4;
            {
                uint32_t s = esi;

                SET_AX(x + M16(V(0x206f91ef)));
                SET_DX(z + M16(V(0x206f91f1)));
                point_from_words();
                esi = s;
            }
            edi += 0x10;
            x = (uint16_t)(x + M16(V(0x206fd926)));
            if ((int16_t)x <= (int16_t)M16(V(0x206fd936)))
                continue;
            x = 0;
            z = (uint16_t)(z + M16(V(0x206fd928)));
            if ((int16_t)z <= (int16_t)M16(V(0x206fd938)))
                continue;
            break;
        }
    }
    M32(V(0x206f9126)) = esi;
    grid_cells(0x206e9508);
    M8(V(0x206f9125)) = 0;
    edi = G;
    M16(edi + 0xc90) = 0;
}


/* The differential test installs a callback through the PE's private COFF
 * symbol table. The normal module leaves this pointer null. */
void (*g3d_facet_observer)(uint32_t continuation, uint32_t merged,
                           uint32_t counter) __asm__("_g3dfcb");
#define FACET_STEP(continuation, merged, counter) do {                         \
    if (g3d_facet_observer)                                                    \
        g3d_facet_observer(continuation, merged, counter);                     \
} while (0)

/* 0x206f1978 -- 0x27, a facet that keeps its five plane words at
 * 0x206f91ab..0x206f91b3. It uses the flat clipper, shades unless the word
 * GLOBAL +0xcb6 is set, and doubles that word into +0xc90. Encoded count
 * 1 starts with CX zero. A continuation with a zero high half merges to 0,
 * which LOOP decrements to 0xffffffff. The next continuation can replace
 * the upper word. */
static void op_plane_facet(void)
{
    uint32_t cursor = esi + 2;
    uint16_t count = M16(cursor);
    uint32_t facing, i, index, counter;

    cursor += 2;
    SET_AX(count);
    esi = cursor;
    facing = plane_facing_core(cursor);
    SET_CX(count);                              /* 0x206f1986 */
    if (facing) {
        ecx = (uint16_t)(2u * count + 0xe);      /* 0x206f1a34 */
        M32(V(0x206f9126)) += ecx;
        goto off;
    }
    edi = G;
    if (M16(edi + 0xcb6) == 0) {
        uint16_t light = shade_core(cursor);

        shade_colour_core(light);
        SET_CX(count);
    }
    for (i = 0; i < 5; i++) {
        SET_AX(M16(cursor));
        cursor += 2;
        esi = cursor;
        M16(V(0x206f91ab) + 2 * i) = AX;
    }
    edi = G;
    SET_AX(M16(edi + 0xcb6));
    SET_AX(AX + AX);
    M16(edi + 0xc90) = AX;
    polygon_count();
    index = (uint32_t)(int32_t)(int16_t)M16(cursor);
    cursor += 2;
    eax = index;
    esi = cursor;
    indexed_flat_first(index);
    esi = cursor;
    SET_CX(count);
    counter = (uint16_t)(count - 1u);
    ecx = counter;
    /* RETAIL BUG (kept): G3D-10 -- restore only CX and decrement all 32 bits,
     * keeping the high half of the terminal continuation even on rejection. */
    do {
        uint32_t continuation, merged;

        index = (uint32_t)(int32_t)(int16_t)M16(cursor);
        cursor += 2;
        eax = index;
        esi = cursor;
        continuation = indexed_flat_next(index);
        esi = cursor;
        merged = (continuation & 0xffff0000u) | (uint16_t)counter;
        ecx = merged;
        counter = merged - 1u;
        ecx = counter;
        FACET_STEP(continuation, merged, counter);
    } while (counter != 0);
    M32(V(0x206f9126)) = cursor;
    polygon_close();
off:
    edi = G;
    M16(edi + 0xc90) = 0;
    M8(V(0x206f9125)) = 0;
}

/* ---- runways: 0x42, 0x44, .text+0x1121f..+0x128a3 -------------------------------- */

/* A runway is a record of 0x40 bytes (0x52 with bit 0 of +0x1d) that fills
 * in the built-in program at 0x2070f01c, an object at the record's
 * position; the program calls back (0x8c) into the routines below, which
 * write its markings as point lists (at 0x2070f25c, 0x2070f25a the count)
 * and the surfaces over them, and its lights.  The record's fields, kept
 * from 0x2070ebb0:
 *   +2..+0x13 the position (to 0x2070f02a..)  +0x14 a heading (ebb8)
 *   +0x16 the length (ebba, at most 25000; half at ebcc)
 *   +0x18 the width (ebbc and ebf2, at most 600; half at ebce)
 *   +0x1a markings (ebbe: bit 1 numbers further in, 3 the touchdown
 *         zone from 3000 long, 5 from 28 wide, 6 the fixed distance)
 *   +0x1b the number (ebc1: 1..36, its top two bits L, R, C)
 *   +0x1c lights (ebc3: bits 0-1 the edges, 2-3 the approach)
 *   +0x1d bit 0 the colours (ebc0)       +0x1e the surface (ebc2)
 *   +0x20..+0x26 the two thresholds' displacements and overruns (ebd6..)
 *   +0x28, +0x34 an approach lighting record for each end
 * ebe8 is the eye's z along the runway (the program sets it), ebea..ebf0
 * the detail's distances (0x206f237d). */

#define RW(a) M16(V(0x2070eb00 + (a)))

static uint16_t retail_word(uint32_t at);
static uint8_t retail_byte(uint32_t off);

/* 0x206f3864 -- a fresh point list: its marks' list (0x2070efb4 back to
 * 0x2070efb8), no points, edi at the first. */
static void runway_points(void)
{
    M32(V(0x2070efb4)) = V(0x2070efb8);
    M16(V(0x2070f25a)) = 0;
    edi = V(0x2070f25c);
    M16(edi) = 0x37;
}

/* 0x206f3882 -- a mark al: a polygon of al & 0x7f points (bit 7 not a
 * surface of its own), counted. */
static void runway_mark(void)
{
    uint16_t b = BX;

    ebx = M32(V(0x2070efb4));
    M8(ebx) = AL;
    M32(V(0x2070efb4)) += 1;
    SET_BX(b);                                  /* pop bx: the high half stays */
    M16(V(0x2070f25a)) += AX & 0x7f;
}

/* 0x206f28a6 -- a point (ax, 0, bx). */
static void runway_point(void)
{
    M16(edi) = AX;
    M16(edi + 2) = 0;
    M16(edi + 4) = BX;
    edi += 6;
}

/* The list's points turned end for end (x and z negated): the routines
 * for a runway's far end draw the near end's and turn them. */
static void runway_points_turned(void)
{
    ecx = M16(V(0x2070f25a));
    if (CX == 0)
        return;
    ebx = V(0x2070f25c);
    do {
        M16(ebx) = -M16(ebx);
        M16(ebx + 4) = -M16(ebx + 4);
        ebx += 6;
    } while (--ecx != 0);
}

/* 0x206f2f43 -- a bar from z ax, bx long, x cx, dx wide, unless it is out
 * of the detail's range from the eye: near (within ebec) a quad, else two
 * points (a line: across when narrower than the runway, else along its
 * middle). */
static void runway_bar(void)
{
    uint16_t a = AX, b = BX, d = DX, p = BP;
    int narrower;

    SET_BP(AX - RW(0xe8));
    if ((int16_t)BP > (int16_t)RW(0xea) || (int16_t)BP < (int16_t)RW(0xf0))
        goto out;
    narrower = DX < RW(0xbc);
    SET_BX(BX + AX);
    SET_DX(DX + CX);
    if ((int16_t)BP <= (int16_t)RW(0xec) && (int16_t)BP >= (int16_t)RW(0xee)) {
        M16(edi) = CX;
        M16(edi + 4) = AX;
        M16(edi + 6) = DX;
        M16(edi + 0xa) = AX;
        M16(edi + 0xc) = DX;
        M16(edi + 0x10) = BX;
        M16(edi + 0x12) = CX;
        M16(edi + 0x16) = BX;
        SET_DX(0);
        M16(edi + 2) = 0;
        M16(edi + 8) = 0;
        M16(edi + 0xe) = 0;
        M16(edi + 0x14) = 0;
        edi += 0x18;
        SET_AL(4);
    } else {
        if (!narrower) {
            M16(edi) = CX;
            M16(edi + 4) = AX;
            M16(edi + 6) = DX;
            M16(edi + 0xa) = AX;
        } else {
            SET_DX(sar16(DX + CX, 1));
            M16(edi) = DX;
            M16(edi + 4) = AX;
            M16(edi + 6) = DX;
            M16(edi + 0xa) = BX;
        }
        SET_DX(0);
        M16(edi + 2) = 0;
        M16(edi + 8) = 0;
        edi += 0xc;
        SET_AL(0x82);
    }
    runway_mark();
out:
    SET_BP(p);
    SET_DX(d);
    SET_BX(b);
    SET_AX(a);
}

/* 0x206f2f2e, 0x206f2f1d, 0x206f2f0c, 0x206f2efb -- one, two, three, four
 * pairs of bars mirrored across the middle, si + dx apart. */
static void runway_bar_pair(void)
{
    uint16_t c;

    runway_bar();
    c = CX;
    SET_CX(-CX - DX);
    runway_bar();
    SET_CX(c);
}

static void runway_bar_pairs(int n)
{
    for (;;) {
        runway_bar_pair();
        if (--n == 0)
            break;
        SET_CX(CX + SI + DX);
    }
}

/* 0x206f3857 -- 0x51, colour ax. */
static void runway_colour(void)
{
    M16(edi) = 0x51;
    M16(edi + 2) = AX;
    edi += 4;
}

/* 0x206f32b8 -- with the colours (ebc0 bit 0) 0x52 and 0x51 the word at bx
 * past 0x2070ebb4 -- retail takes the address of the record's pointer
 * (lea) where it means the record, so these are words of its own state. */
static void runway_colours(void)
{
    if (M8(V(0x2070ebc0)) & 1) {
        ebx = BX;
        SET_AX(M16(V(0x2070ebb4) + ebx));
        M16(edi) = 0x52;
        M16(edi + 2) = AX;
        M16(edi + 4) = 0x51;
        M16(edi + 6) = AX;
        edi += 8;
    }
}

/* 0x206f3258 -- the surfaces over the list: for each mark a polygon (0x05,
 * then 0x0f and 0x10s through table points from 0xd3, and 0x08), or for
 * bit 7 the points without a surface of their own. */
static void runway_surfaces(void)
{
    esi = V(0x2070efb8);
    SET_BX(0xd3);
    while (esi != M32(V(0x2070efb4))) {
        uint16_t c = CX;

        SET_AL(M8(esi));
        esi += 1;
        SET_CX(AX);
        ecx &= 0x7f;
        if (AL != 0) {
            int own = !(AL & 0x80);

            if (own) {
                M16(edi) = 5;
                edi += 2;
            }
            SET_AX(0xf);
            do {
                M16(edi) = AX;
                M16(edi + 2) = BX;
                SET_BX(BX + 1);
                edi += 4;
                SET_AX(0x10);
            } while (--ecx != 0);
            if (own) {
                M16(edi) = 8;
                edi += 2;
            }
        }
        SET_CX(c);
    }
}

/* The list's end: the colours (bx), the surfaces and a return. */
static void runway_end(uint16_t colour_at)
{
    SET_BX(colour_at);
    runway_colours();
    runway_surfaces();
    M16(edi) = 0x22;
}

/* 0x206f271d -- an arrow at (ax, bx) of half width ebc4, length ebc8: its
 * point alone (a triangle, mark 0x83) when bp (the last bar's bytes,
 * negated) is at least -12, else with its shaft (ebc6, ebca) as two
 * quads. */
static void runway_arrow(void)
{
    uint16_t a = AX, b = BX;

    SET_AX(AX - RW(0xc4));
    SET_BX(BX - RW(0xc8));
    M16(V(0x2070ec02)) = AX;
    M16(V(0x2070ec04)) = BX;
    SET_AX(AX + RW(0xc4));
    SET_BX(BX + RW(0xc8));
    M16(V(0x2070ec06)) = AX;
    M16(V(0x2070ec08)) = BX;
    SET_AX(AX + RW(0xc4));
    SET_BX(BX - RW(0xc8));
    M16(V(0x2070ec0a)) = AX;
    M16(V(0x2070ec0c)) = BX;
#define PT(at) (SET_AX(M16(V(at))), SET_BX(M16(V((at) + 2))), runway_point())
    if ((int16_t)BP >= (int16_t)0xfff4) {
        PT(0x2070ec02);
        PT(0x2070ec06);
        PT(0x2070ec0a);
        SET_AL(0x83);
        runway_mark();
    } else {
        SET_AX(AX - 2);
        M16(V(0x2070ec0e)) = AX;
        M16(V(0x2070ec10)) = BX;
        SET_AX(AX - RW(0xc6));
        SET_BX(BX + RW(0xca));
        M16(V(0x2070ec12)) = AX;
        M16(V(0x2070ec14)) = BX;
        SET_AX(AX - RW(0xc6));
        SET_BX(BX - RW(0xca));
        M16(V(0x2070ec16)) = AX;
        M16(V(0x2070ec18)) = BX;
        PT(0x2070ec06);
        PT(0x2070ec12);
        PT(0x2070ec16);
        PT(0x2070ec02);
        SET_AL(4);
        runway_mark();
        PT(0x2070ec06);
        PT(0x2070ec12);
        PT(0x2070ec0e);
        PT(0x2070ec0a);
        SET_AL(4);
        runway_mark();
    }
    SET_BX(b);
    SET_AX(a);
}

/* 0x206f253a -- an end's threshold (ax its displacement, ebe4): the bar
 * across; when it was drawn near and the runway is wider than 20, the
 * displaced threshold's arrows (sized by the width, or 12 by 45 from 100
 * wide); then up to seven arrows back along the displacement, each at a
 * bar's end. */
static void runway_threshold(void)
{
    uint32_t keep_edi;

    RW(0xe4) = AX;
    runway_points();
    SET_DX(RW(0xbc));
    SET_CX(-(DX >> 1));
    SET_AX(-(RW(0xcc) - RW(0xe4)));
    SET_BX(0xfff6);
    ebp = edi;
    runway_bar();
    SET_AX(RW(0xe4) + 0x32);
    SET_BX(0xc8);
    RW(0xe0) = BX;
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    div16(BX);
    if (AX > 7) {
        SET_AX(RW(0xe4));
        SET_DX((int16_t)AX < 0 ? 0xffff : 0);
        SET_BX(7);
        div16(BX);
        RW(0xe0) = AX;
        SET_AX(BX);
    }
    SET_SI(AX);
    ebp -= edi;
    if ((int32_t)ebp < -12) {
        SET_AX(RW(0xbc) >> 2);
        if ((int16_t)AX > 5) {
            SET_AX(AX - 1);
            if ((int16_t)AX < 0x18) {
                uint16_t d = AX;
                uint32_t p;

                SET_AX(AX >> 1);
                RW(0xc4) = AX;
                SET_AX(AX - 2);
                RW(0xc6) = AX;
                SET_DX(d);
                SET_AX(0);
                SET_CX(0x18);
                div16(CX);
                SET_CX(0x2d);
                p = (uint32_t)AX * CX;
                SET_AX(p);
                SET_DX(p >> 16);
                if ((int16_t)DX <= 0xa)
                    goto back;
                RW(0xc8) = DX;
                SET_DX(DX - 5);
                RW(0xca) = DX;
            } else {
                RW(0xc4) = 0xc;
                RW(0xc6) = 0xa;
                RW(0xc8) = 0x2d;
                RW(0xca) = 0x28;
            }
            SET_BX(-(RW(0xcc) - RW(0xe4)) - 0xf);
            SET_AX(RW(0xce));
            SET_CX(AX >> 2);
            SET_AX(-AX + CX);
            runway_arrow();
            SET_CX(CX + CX);
            SET_AX(AX + CX);
            runway_arrow();
            SET_AX(-AX);
            runway_arrow();
            SET_AX(AX + CX);
            runway_arrow();
        }
    }
back:
    if (SI != 0) {
        RW(0xc4) = 0xc;
        RW(0xc6) = 0xa;
        RW(0xc8) = 0x2d;
        RW(0xca) = 0x28;
        SET_AX(-(RW(0xcc) - RW(0xe4)) - 0x64);
        do {
            uint16_t z = AX;

            SET_AX(AX - 0x28);
            SET_BX(0xffb0);
            SET_CX(AX + BX + RW(0xcc));
            if (CX & 0x8000)
                SET_BX(BX - CX);
            SET_CX(0xffff);
            SET_DX(2);
            keep_edi = edi;
            runway_bar();
            ebp = keep_edi;
            SET_BX(z);
            ebp -= edi;
            if (ebp != 0) {
                SET_AX(0);
                runway_arrow();
            }
            SET_AX(BX - RW(0xe0));
            SET_SI(SI - 1);
        } while (SI != 0);
    }
    runway_end(0x4e);
}

/* 0x206f24f9 / 0x206f2505 -- the near and far thresholds. */
static void runway_threshold_near(void)
{
    SET_AX(RW(0xd6));
    runway_threshold();
}

static void runway_threshold_far(void)
{
    SET_AX(RW(0xda));
    RW(0xe8) = -RW(0xe8);
    runway_threshold();
    RW(0xe8) = -RW(0xe8);
    runway_points_turned();
}

/* 0x206f2a11 -- a point at (bx, ax) and its mirror (-bx, ax) 0x18 bytes
 * on. */
static void runway_point_mirrored(void)
{
    uint16_t b = BX;

    M16(edi) = BX;
    M16(edi + 4) = AX;
    SET_BX(-BX);
    M16(edi + 0x18) = BX;
    M16(edi + 0x1c) = AX;
    SET_BX(0);
    M16(edi + 2) = 0;
    M16(edi + 0x1a) = 0;
    SET_BX(b);
    edi += 6;
}

/* 0x206f29c2 -- the threshold's stripes either side of a bar drawn near:
 * two quads, mirrored (the mirrors 0x18 bytes on, which a 16-bit add steps
 * over: retail adds to di). */
static void runway_threshold_stripes(void)
{
    uint16_t a = AX;

    SET_AX(AX + BX);
    SET_BX(sar16(CX, 2));
    SET_CX(CX + 5);
    SET_DX(CX - BX);
    SET_BX(BX - 0xa);
    runway_point_mirrored();
    SET_BX(BX + 0xa);
    runway_point_mirrored();
    SET_AX(AX + DX);
    SET_BX(CX);
    runway_point_mirrored();
    SET_AX(AX + 0xa);
    runway_point_mirrored();
    SET_DI(DI + 0x18);
    SET_AL(4);
    runway_mark();
    runway_mark();
    SET_AX(a);
}

/* 0x206f2a36 -- a centreline dash at x ax, z bx, within the detail's
 * range: near two quads (the arrow-shaped dash), else a triangle; cut at
 * the far threshold (ebe6). */
static void runway_dash(void)
{
    uint16_t a = AX, b = BX, d = DX;

    SET_DX(sar16(AX, 1) + BX - RW(0xe8));
    if ((int16_t)DX > (int16_t)RW(0xea) || (int16_t)DX < (int16_t)RW(0xf0))
        goto out;
    SET_DX(DX << 1);
    SET_BX(BX + AX);
    SET_CX(BX - RW(0xe6));
    if (CX & 0x8000) {
        SET_AX(AX - CX);
        SET_BX(BX - CX);
    }
    M16(V(0x2070ec02)) = AX;
    M16(V(0x2070ec04)) = BX;
    {
        uint16_t t = AX;

        SET_BX(BX - AX);
        SET_AX(0);
        M16(V(0x2070ec06)) = AX;
        M16(V(0x2070ec08)) = BX;
        SET_AX(t);
    }
    SET_AX(-AX);
    SET_BX(BX - AX);
    M16(V(0x2070ec0a)) = AX;
    M16(V(0x2070ec0c)) = BX;
    if ((int16_t)DX > (int16_t)RW(0xec) || (int16_t)DX < (int16_t)RW(0xee)) {
        PT(0x2070ec02);
        PT(0x2070ec06);
        PT(0x2070ec0a);
        SET_AL(0x83);
        SET_CL(AL);
        runway_mark();
        goto out;
    }
    SET_BX(BX - 0xa);
    if (CX & 0x8000) {
        SET_BX(BX + 0xa);
        SET_AX(AX - 0xa);
    }
    M16(V(0x2070ec0e)) = AX;
    M16(V(0x2070ec10)) = BX;
    {
        uint16_t t = AX;

        SET_BX(BX + AX);
        SET_AX(0);
        M16(V(0x2070ec12)) = AX;
        M16(V(0x2070ec14)) = BX;
        SET_AX(t);
    }
    SET_AX(-AX);
    SET_BX(BX + AX);
    M16(V(0x2070ec16)) = AX;
    M16(V(0x2070ec18)) = BX;
    PT(0x2070ec06);
    PT(0x2070ec12);
    PT(0x2070ec16);
    PT(0x2070ec02);
    SET_AL(4);
    runway_mark();
    PT(0x2070ec06);
    PT(0x2070ec12);
    PT(0x2070ec0e);
    PT(0x2070ec0a);
    SET_AL(4);
    runway_mark();
    SET_CL(6);
out:
    SET_DX(d);
    SET_BX(b);
    SET_AX(a);
}
#undef PT

/* 0x206f28fa -- an end's threshold bar and stripes, and the centreline
 * back from it (bx its overrun, ebe4): dashes 0xc8 apart (0x64 near the
 * eye), at most ten. */
static void runway_centreline(void)
{
    uint32_t keep_esi;

    RW(0xe4) = BX;
    SET_AX(-RW(0xcc));
    RW(0xe2) = AX;
    SET_AX(AX - BX);
    RW(0xe6) = AX;
    runway_points();
    SET_CX(0xc8);
    SET_AX(AX - RW(0xe8));
    if ((int16_t)AX <= 0x578 && (int16_t)AX >= (int16_t)0xf830)
        SET_CX(sar16(CX, 1));
    SET_AX(BX + 0xa);
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    div16(CX);
    if (AX > 0xa)
        SET_AX(0xa);
    RW(0xe0) = CX;
    SET_BP(AX);
    SET_DX(RW(0xbc));
    SET_CX(-(DX >> 1));
    SET_AX(RW(0xe2));
    SET_BX(0xfff6);
    keep_esi = edi;
    runway_bar();
    esi = keep_esi - edi;
    if (esi != 0)
        runway_threshold_stripes();
    if (BP != 0) {
        SET_BX(AX);
        SET_AX(-(RW(0xce) - 5));
        SET_BX(BX - 0x50);
        do {
            runway_dash();
            SET_BX(BX - RW(0xe0));
            SET_BP(BP - 1);
        } while (BP != 0);
    }
    runway_end(0x50);
}

/* 0x206f28b7 / 0x206f28c4 -- the near and far centrelines. */
static void runway_centreline_near(void)
{
    SET_BX(RW(0xd8));
    runway_centreline();
}

static void runway_centreline_far(void)
{
    SET_BX(RW(0xdc));
    RW(0xe8) = -RW(0xe8);
    runway_centreline();
    RW(0xe8) = -RW(0xe8);
    runway_points_turned();
}

/* 0x206f2c8e -- ax times bx, times eight but for the last carry: dx. */
static void runway_scaled(void)
{
    uint32_t p = (uint32_t)AX * BX;
    uint32_t c;

    SET_AX(p);
    SET_DX(p >> 16);
    c = AX >> 15;
    SET_AX(AX + AX);
    SET_DX(DX + DX + c);
    c = AX >> 15;
    SET_AX(AX + AX);
    SET_DX(DX + DX + c);
    c = AX >> 15;
    SET_AX(AX + AX);
    SET_DX(DX + c);
}

/* 0x206f2bfc -- the touchdown markings at both ends: four pairs of bars
 * 0x82 long, 0x19 in from each threshold, sized by the width over 600 (a
 * divide the host repairs at 600 itself). */
static void runway_touchdown(void)
{
    runway_points();
    SET_DX(RW(0xbc));
    SET_AX(0);
    SET_BX(0x258);
    div16(BX);
    SET_BX(AX);
    SET_AX(7);
    runway_scaled();
    SET_CX(-(RW(0xce) - DX));
    SET_AX(5);
    runway_scaled();
    SET_SI(DX);
    SET_AX(0xa);
    runway_scaled();
    SET_AX(-(RW(0xcc) - RW(0xd6)) + 0x19);
    SET_BX(0x82);
    {
        uint16_t c = CX;

        runway_bar_pairs(4);
        SET_CX(c);
    }
    SET_AX(-(AX - RW(0xd6)) - RW(0xda));
    SET_BX(-BX);
    runway_bar_pairs(4);
    runway_end(0x48);
}

/* 0x206f2ca5 -- the aiming point at both ends, 500 in: three pairs of
 * bars 0x4b long (narrower below 90 wide). */
static void runway_aiming(void)
{
    runway_points();
    SET_AX(-(RW(0xcc) - RW(0xd6)) + 0x1f4);
    SET_BX(0x4b);
    SET_CX(-(RW(0xce) - 9));
    SET_DX(6);
    SET_SI(5);
    if (RW(0xbc) < 0x5a) {
        SET_CX(CX - 3);
        SET_DX(DX - 1);
    }
    {
        uint16_t c = CX;

        runway_bar_pairs(3);
        SET_CX(c);
    }
    SET_AX(-(AX - RW(0xd6)) - RW(0xda));
    SET_BX(-BX);
    runway_bar_pairs(3);
    runway_end(0x4a);
}

/* 0x206f2e1c -- two pairs while the count (ebde) is above 2, else one. */
static void runway_zone_pairs(void)
{
    uint16_t c = CX;

    runway_bar_pairs(M16(V(0x2070ebde)) > 2 ? 2 : 1);
    SET_CX(c);
}

/* 0x206f2d1e -- the fixed-distance marks (ebbe bit 3: a pair 1000 in,
 * narrower below 95 wide) and the touchdown zone (bit 6: from 1500 in,
 * every 500 while 450 are left, at most four, the first two with two
 * pairs each). */
static void runway_zone(void)
{
    runway_points();
    if (M8(V(0x2070ebbe)) & 8) {
        SET_AX(-(RW(0xcc) - RW(0xd6)) + 0x3e8);
        SET_BX(0x96);
        SET_CX(-(RW(0xce) - 9));
        SET_DX(0x1e);
        if (RW(0xbc) < 0x5f)
            SET_DX(0x14);
        runway_bar_pair();
        SET_AX(-(AX - RW(0xd6)) - RW(0xda));
        SET_BX(-BX);
        runway_bar_pair();
    }
    SET_BP(0x40);
    if (M8(V(0x2070ebbe)) & 0x40) {
        SET_AX(RW(0xcc) - 0x5dc);
        SET_BP(AX);
        SET_AX(AX - RW(0xd6));
        SET_BP(BP - RW(0xda));
        SET_AX(-AX);
        SET_BX(0x4b);
        SET_CX((RW(0xbc) >> 3) - RW(0xce));
        SET_DX(6);
        SET_SI(5);
        M16(V(0x2070ebde)) = 4;
        do {
            uint16_t t;

            runway_zone_pairs();
            t = BP, SET_BP(AX), SET_AX(t);
            SET_BX(-BX);
            runway_zone_pairs();
            SET_BX(-BX);
            t = BP, SET_BP(AX), SET_AX(t);
            SET_AX(AX + 0x1f4);
            SET_BP(BP - 0x1f4);
            if ((int16_t)(uint16_t)(BP - AX) < 0x1c2)
                break;
            M16(V(0x2070ebde)) -= 1;
        } while (M16(V(0x2070ebde)) != 0);
    }
    runway_end(0x4c);
}

/* 0x206f2e37 -- the side stripes' count (ebd0: the length less both
 * displacements and 660 over 200) and step (ebd2), from 370 in (ebd4);
 * divides the host repairs. */
static void runway_stripes_setup(void)
{
    uint16_t a;

    SET_AX(RW(0xba) - RW(0xd6) - RW(0xda));
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    SET_AX(AX - 0x294);
    a = AX;
    SET_BX(0xc8);
    div16(BX);
    RW(0xd0) = AX;
    SET_BX(AX);
    SET_AX(a);
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    div16(BX);
    RW(0xd2) = AX;
    SET_AX(-(RW(0xcc) - RW(0xd6) - 0x172));
    RW(0xd4) = AX;
}

/* 0x206f2ea1 -- the side stripes, 0x78 long and 4 wide down the middle,
 * on from where the last frame left them (ebd4, ebd0) while the list has
 * room for 0x50 points. */
static void runway_stripes(void)
{
    runway_points();
    SET_AX(RW(0xd4));
    SET_BX(0x78);
    SET_CX(0xfffe);
    SET_DX(4);
    if (RW(0xd0) != 0) {
        do {
            runway_bar();
            SET_AX(AX + RW(0xd2));
            RW(0xd0) -= 1;
            if (RW(0xd0) == 0)
                break;
        } while (M16(V(0x2070f25a)) < 0x50);
    }
    RW(0xd4) = AX;
    runway_end(0x44);
}

/* 0x206f31d7 -- glyph esi at x bx, z bp: its count of triangles (its
 * first byte), each three points of signed bytes. */
static void runway_glyph(void)
{
    uint32_t i;

    ecx = M8(esi);
    esi += 2;
    do {
        for (i = 0; i < 3; i++) {
            SET_AX((uint16_t)(int16_t)(int8_t)M8(esi) + BX);
            SET_DX(AX);
            SET_AX((uint16_t)(int16_t)(int8_t)M8(esi + 1) + BP);
            M16(edi) = DX;
            M16(edi + 2) = 0;
            M16(edi + 4) = AX;
            esi += 2;
            edi += 6;
        }
        SET_AX(3);
        runway_mark();
    } while (--ecx != 0);
}

/* 0x206f31ba -- glyph al (from 0x2070ec2a) centred. */
static void runway_glyph_centred(void)
{
    SET_AX((int16_t)(int8_t)AL);
    esi = AX;
    esi = M32(V(0x2070ec2a) + esi * 4);
    SET_AL(M8(esi + 1) >> 1);
    SET_AX(-AX);
    SET_BX(AX);
    runway_glyph();
}

/* 0x206f30ad -- the number al with designator ah (1 L, 2 R, 3 C) at the
 * end bp in (further in without ebbe bit 1, and with a designator), in
 * the detail's range: two digits side by side (11 wider) or one (a lone
 * 1 is glyph 0xd), the designator a row before (or after, beyond the
 * runway's middle, L and R swapped); narrow runways (60 and less) have
 * their glyphs halved across. */
static void runway_number(void)
{
    SET_BP(-BP + 0x104);
    if (!(M8(V(0x2070ebbe)) & 2)) {
        SET_BP(BP - 0xf0);
        if (AH != 0)
            SET_BP(BP + 0x50);
    }
    SET_BX(BP - RW(0xe8));
    if ((int16_t)BX > (int16_t)RW(0xec) || (int16_t)BX < (int16_t)RW(0xee))
        return;
    {
        uint16_t number = AX;

        SET_AH(0xff);
        do {
            SET_AH(AH + 1);
            SET_AL(AL - 0xa);
        } while (!(AL & 0x80));
        SET_AL(AL + 0xa);
        if (AH != 0) {
            uint16_t digits = AX, cxw;
            uint32_t units;

            ebx = AL;
            ebx = M32(V(0x2070ec2a) + ebx * 4);
            units = ebx;
            SET_CH(M8(ebx + 1));
            ebx = AH;
            esi = M32(V(0x2070ec2a) + ebx * 4);
            SET_CL(M8(esi + 1));
            SET_CL(CL + CH);
            SET_CL(CL + 0xf);
            if (AX == 0x101)
                SET_CL(CL + 0xd);
            SET_CL(CL >> 1);
            SET_BL(CL);
            SET_BX(-BX);
            SET_CL(CL - CH);
            cxw = CX;
            SET_AL(AH);
            runway_glyph();
            SET_AX(cxw);
            SET_AX((int16_t)(int8_t)AL);
            SET_BX(AX);
            esi = units;
            SET_AX(digits);
            runway_glyph();
        } else {
            if (AL == 1)
                SET_AL(0xd);
            runway_glyph_centred();
        }
        SET_AX(number);
    }
    if (AH != 0) {
        SET_AL(AH + 9);
        SET_BP(BP - 0x50);
        if (!(BP & 0x8000)) {
            SET_BP(BP + 0xa0);
            if (AL == 0xa)
                SET_AL(0xb);
            else if (AL == 0xb)
                SET_AL(0xa);
        }
        runway_glyph_centred();
    }
    runway_end(0x46);
    if (RW(0xbc) <= 0x3c) {
        ecx = M16(V(0x2070f25a));
        ebx = V(0x2070f25c);
        do {
            M16(ebx) = sar16(M16(ebx), 1);
            ebx += 6;
        } while (--ecx != 0);
    }
}

/* 0x206f3016 / 0x206f3044 -- the near end's number, and the far end's (the
 * reciprocal, L and R swapped, turned end for end). */
static void runway_number_near(void)
{
    runway_points();
    SET_AX(RW(0xcc) - RW(0xd6));
    SET_BP(AX);
    SET_AL(M8(V(0x2070ebc1)));
    SET_BL(AL);
    SET_AH(0);
    SET_AX(AX << 2);
    SET_AL(BL);
    SET_AL(AL & 0x3f);
    runway_number();
}

static void runway_number_far(void)
{
    runway_points();
    SET_AX(RW(0xcc) - RW(0xda));
    SET_BP(AX);
    SET_AL(M8(V(0x2070ebc1)));
    SET_BL(AL);
    SET_AH(0);
    SET_AX(AX << 2);
    if (AH != 0 && AH != 3)
        SET_AH(AH ^ 3);
    SET_AL(BL);
    SET_AL(AL & 0x3f);
    SET_AL(AL + 0x12);
    if (AL > 0x24)
        SET_AL(AL - 0x24);
    RW(0xe8) = -RW(0xe8);
    runway_number();
    RW(0xe8) = -RW(0xe8);
    runway_points_turned();
}

/* 0x206f333f -- an end's approach lights: the record's twelve bytes at
 * esi + bx to 0x2070ebf6 after its z (ax, to ebf4), bit 0 of its flags
 * (no header) cleared with a displaced threshold (cx), through 0x72's
 * lights with the record at 0x2070ebf0 (its heading the detail's range,
 * its width the runway's). */
static void runway_end_lights(void)
{
    uint32_t keep_esi = esi;

    esi += ebx;
    RW(0xf4) = AX;
    ebx = 0xb;
    do {
        SET_AL(M8(ebx + esi));
        M8(ebx + V(0x2070ebf6)) = AL;
        SET_BX(BX - 1);
    } while (!(BX & 0x8000));
    if (CX != 0) {
        SET_AL(AL & 0xfe);
        M8(V(0x2070ebf6)) = AL;
    }
    esi = V(0x2070ebee);
    approach_lights();
    esi = keep_esi;
}

/* 0x206f32e7 -- both ends' approach lights (the record's +0x28 and +0x34),
 * unless the view's block +0x10 is 1, every register kept. */
static void runway_approach_lights(void)
{
    edi = G;
    ebx = M32(edi + 0x1198);
    if (M32(ebx + 0x10) == 1)
        return;
    {
        uint32_t a = eax, b = ebx, c = ecx, d = edx, s = esi, i = edi, p = ebp;

        esi = M32(V(0x2070ebb4));
        if (M8(esi + 0x28) != 0) {
            SET_AX(-RW(0xcc));
            ebx = 0x28;
            SET_CX(RW(0xd6));
            runway_end_lights();
        }
        if (M8(esi + 0x34) != 0) {
            SET_AX(RW(0xcc));
            ebx = 0x34;
            SET_CX(RW(0xda));
            runway_end_lights();
        }
        eax = a, ebx = b, ecx = c, edx = d, esi = s, edi = i, ebp = p;
    }
}

/* 0x206f382e -- 0x35, cx lights from (ax, dx) to (bx, dx). */
static void runway_light_row(void)
{
    M16(edi) = 0x35;
    M16(edi + 2) = AX;
    M16(edi + 4) = 0;
    M16(edi + 6) = DX;
    M16(edi + 8) = BX;
    M16(edi + 0xa) = 0;
    M16(edi + 0xc) = DX;
    M16(edi + 0xe) = CX;
    edi += 0x10;
}

/* 0x206f37f5 -- a bar of lights across at z dx, x ax to bx and mirrored, cx
 * each, in colour si when beyond the eye (ebe8), else bp; none for 0. */
static void runway_light_bar(void)
{
    uint16_t a = AX, b;

    SET_AX(SI);
    if (!((int16_t)DX > (int16_t)RW(0xe8)))
        SET_AX(BP);
    if (AX == 0) {
        SET_AX(a);
        return;
    }
    runway_colour();
    SET_AX(a);
    runway_light_row();
    b = BX;
    SET_AX(-AX);
    SET_BX(-BX);
    runway_light_row();
    SET_BX(b);
    SET_AX(a);
}

/* 0x206f37bd -- a row along at x dx from z ax to bx, cx lights (a light
 * for one). */
static void runway_light_line(void)
{
    M16(edi + 2) = DX;
    M16(edi + 4) = 0;
    M16(edi + 6) = AX;
    if (CX == 1) {
        M16(edi) = 0x37;
        edi += 8;
        return;
    }
    M16(edi) = 0x35;
    M16(edi + 8) = DX;
    M16(edi + 0xa) = 0;
    M16(edi + 0xc) = BX;
    M16(edi + 0xe) = CX;
    edi += 0x10;
}

/* 0x206f378d -- the edge rows in colour si (none for 0): along the middle
 * for dx 0, else both edges (the half width + 7). */
static void runway_light_edges(void)
{
    if (SI == 0)
        return;
    {
        uint16_t a = AX;

        SET_AX(SI);
        runway_colour();
        SET_AX(a);
    }
    if (DX != 0) {
        SET_DX(RW(0xce) + 7);
        runway_light_line();
        SET_DX(-DX);
    }
    runway_light_line();
}

/* 0x206f3773 / 0x206f3780 -- in the near and far colours (0x2070fe1c,
 * 0x2070fe1e). */
static void runway_light_edges_near(void)
{
    SET_SI(M16(V(0x2070fe1c)));
    runway_light_edges();
}

static void runway_light_edges_far(void)
{
    SET_SI(M16(V(0x2070fe1e)));
    runway_light_edges();
}

/* 0x206f371a -- a row of lights from z ax to bx at about si apart: the
 * colours (cx, dx), the count (cx, at least two), the step (ebe0, dx), the
 * ends moved in by half the remainder plus a step; bp the eye. */
static void runway_light_spacing(void)
{
    uint16_t a, b;

    M16(V(0x2070fe1c)) = CX;
    M16(V(0x2070fe1e)) = DX;
    a = AX, b = BX;
    SET_AX(AX - BX);
    SET_BX(AX);
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    div16(SI);
    if (AX == 0)
        SET_AX(1);
    SET_CX(AX + 1);
    SET_AX(BX);
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    div16(CX);
    SET_BP(sar16(DX, 1) + AX);
    RW(0xe0) = AX;
    SET_DX(AX);
    SET_BX(b);
    SET_AX(a);
    SET_AX(AX - BP);
    SET_BX(BX + BP);
    SET_CX(CX - 1);
    SET_BP(RW(0xe8));
}

/* 0x206f36d0 -- the row split at the eye (bp): all far, all near, or the
 * steps either side in their colours. */
static void runway_light_split(void)
{
    if (!((int16_t)AX > (int16_t)BP)) {
        runway_light_edges_far();
        return;
    }
    if (!((int16_t)BX < (int16_t)BP)) {
        runway_light_edges_near();
        return;
    }
    {
        uint16_t b = BX, c = CX;

        SET_SI(RW(0xe0));
        do {
            SET_CX(CX - 1);
            SET_BX(BX + SI);
        } while ((int16_t)BX < (int16_t)BP);
        runway_light_edges_near();
        SET_SI(c - CX);
        SET_CX(SI);
        SET_AX(BX - RW(0xe0));
        SET_BX(b);
        runway_light_edges_far();
    }
}

/* 0x206f36c1 */
static void runway_light_run(void)
{
    SET_SI(0xb4);
    runway_light_spacing();
    runway_light_split();
}

/* 0x206f3370 -- the runway's lights (GLOBAL +0x1172 bits 1-2), a program
 * at 0x2070f262: the approach end's centreline (ebc3 bits 2-3) and edges
 * (bits 0-1, their colour from 0x2070fe12), touchdown-zone lights split
 * at the eye, the thresholds' and overruns' bars. */
static void runway_lights(void)
{
    edi = G;
    {
        int on = (M16(edi + 0x1172) & 6) != 0;

        edi = V(0x2070f262);
        if (!on)
            goto end;
    }
    M16(V(0x2070fe20)) = 0;
    if (M8(V(0x2070ebc3)) & 0xc) {
        SET_AX(RW(0xcc) - 0x19);
        SET_BX(-AX);
        SET_CX(0xf014);
        SET_DX(0xf015);
        M16(V(0x2070fe1a)) = CX;
        SET_SI(0x32);
        runway_light_spacing();
        SET_BP(0xf015);
        M16(V(0x2070fe1c)) = BP;
        M16(V(0x2070fe1a)) = BP;
        SET_BP(AX - 0x76c);
        SET_DX(0);
        runway_light_split();
    }
    if (!(M8(V(0x2070ebc3)) & 3))
        goto end;
    ebx = M8(V(0x2070ebc3));
    SET_BX(BX & 3);
    ebx -= 1;
    ebx += ebx;
    SET_DX(M16(V(0x2070fe12) + ebx));
    M16(V(0x2070fe18)) = DX;
    SET_AX(RW(0xcc));
    SET_BX(-AX);
    SET_AX(AX - RW(0xda));
    SET_BX(BX + RW(0xd6));
    SET_CX(0xf014);
    M16(V(0x2070fe1a)) = CX;
    SET_SI(0xb4);
    runway_light_spacing();
    if (M8(V(0x2070ebbe)) & 0x40) {
        if ((int16_t)AX > (int16_t)BP) {
            if (!((int16_t)BX < (int16_t)BP))
                goto edges;
            SET_DX(AX + RW(0xda) - 0x76c);
            if (!((int16_t)DX < (int16_t)BP))
                SET_BP(DX);
            M16(V(0x2070fe1e)) = 0;
            runway_light_split();
            SET_BP(RW(0xe8));
        }
        SET_DX(BX - RW(0xd6) + 0x76c);
        if (!((int16_t)DX > (int16_t)BP))
            SET_BP(DX);
        SET_SI(M16(V(0x2070fe18)));
        M16(V(0x2070fe1c)) = SI;
        M16(V(0x2070fe1e)) = 0xf014;
        runway_light_split();
    } else {
        SET_BP(M16(V(0x2070fe18)));
        M16(V(0x2070fe1c)) = BP;
        M16(V(0x2070fe1a)) = BP;
edges:
        SET_BP(AX - 0x76c);
        runway_light_split();
    }
    if (RW(0xda) != 0) {
        int beyond;

        SET_DX(RW(0xcc) - RW(0xda));
        SET_AX(RW(0xce) + 7);
        SET_BX(AX + 0x1e);
        SET_CX(4);
        SET_SI(0);
        SET_BP(0xf010);
        runway_light_bar();
        SET_AX(AX - 0xa);
        SET_BX(BX - 0xa);
        SET_DX(DX + RW(0xda));
        SET_SI(0xf00f);
        SET_BP(SI);
        runway_light_bar();
        SET_BX(DX);
        SET_AX(BX);
        SET_BX(BX - RW(0xda));
        SET_CX(M16(V(0x2070fe1a)));
        SET_DX(0xf00f);
        beyond = (int16_t)BX < (int16_t)RW(0xe8);
        SET_SI(0xb4);
        runway_light_spacing();
        if (!beyond) {
            SET_BX(BX - DX);
            SET_CX(CX + 1);
        }
        runway_light_split();
    }
    if (RW(0xd6) != 0) {
        int beyond;

        SET_DX(-(RW(0xcc) - RW(0xd6)));
        SET_AX(RW(0xce) + 7);
        SET_BX(AX + 0x1e);
        SET_CX(4);
        SET_SI(0xf010);
        SET_BP(0);
        runway_light_bar();
        SET_AX(AX - 0xa);
        SET_BX(BX - 0xa);
        SET_DX(DX - RW(0xd6));
        SET_SI(0xf00f);
        SET_BP(SI);
        runway_light_bar();
        SET_BX(DX);
        SET_AX(BX);
        SET_AX(AX + RW(0xd6));
        SET_CX(0xf00f);
        SET_DX(M16(V(0x2070fe1a)));
        beyond = (int16_t)AX > (int16_t)RW(0xe8);
        SET_SI(0xb4);
        runway_light_spacing();
        if (!beyond) {
            SET_AX(AX + DX);
            SET_CX(CX + 1);
        }
        runway_light_split();
    }
    if (RW(0xdc) != 0) {
        SET_DX(RW(0xcc) + RW(0xdc));
        SET_AX(RW(0xce) - 3);
        SET_BX(AX + 0x1e);
        SET_CX(4);
        SET_SI(0xf00f);
        SET_BP(SI);
        runway_light_bar();
        SET_AX(DX);
        SET_BX(AX);
        SET_BX(BX - RW(0xdc));
        SET_CX(0xf00f);
        SET_DX(SI);
        runway_light_run();
    }
    if (RW(0xd8) != 0) {
        SET_DX(-(RW(0xcc) + RW(0xd8)));
        SET_AX(RW(0xce) - 3);
        SET_BX(AX + 0x1e);
        SET_CX(4);
        SET_SI(0xf00f);
        SET_BP(SI);
        runway_light_bar();
        SET_BX(DX);
        SET_AX(BX);
        SET_AX(AX + RW(0xd8));
        SET_CX(0xf00f);
        SET_DX(CX);
        runway_light_run();
    }
end:
    M16(edi) = 0x22;
}

/* 0x206f237d -- the detail's distances: 25000 times the view's scale
 * (GLOBAL +0x2b0) at most 40, times the window's +0x84, at most 0x7fff
 * (ebea), an eighth of it (ebec), and both negated (ebf0, ebee). */
static void runway_detail(void)
{
    uint32_t p;

    edi = G;
    p = 0x61a8u * M16(edi + 0x2b0);
    SET_AX(p);
    SET_DX(p >> 16);
    if (DX > 0x28)
        SET_DX(0x28);
    esi = M32(edi + 0x1194);
    eax = M32(esi + 0x84);
    p = (uint32_t)AX * DX;
    SET_AX(p);
    SET_DX(p >> 16);
    if (AX > 0x7fff)
        SET_AX(0x7fff);
    RW(0xea) = AX;
    SET_BX(AX >> 3);
    RW(0xec) = BX;
    SET_AX(-AX);
    SET_BX(-BX);
    RW(0xee) = BX;
    RW(0xf0) = AX;
}

/* 0x206f23d9 -- the template's surface: its texture name's digit and
 * colours by the surface (at most 3; 0xf033 with approach lights and
 * GLOBAL +0x1172 bit 0 clear), its outline's corners, and the
 * surface's word (by the unclamped surface, so past the four words at
 * 0x2070ec1a into the glyph pointers: retail's), width and length. */
static void runway_template(void)
{
    SET_BL(M8(V(0x2070ebc2)));
    if (BL > 3)
        SET_BL(3);
    SET_AL(0x30 + BL);
    M8(V(0x2070f0e1)) = AL;
    ebx = BL;
    ebx += ebx;
    SET_AX(M16(V(0x2070ec22) + ebx));
    M16(V(0x2070f0c6)) = AX;
    M16(V(0x2070f056)) = AX;
    edi = G;
    SET_AX(M16(edi + 0x1172));
    if (!(AX & 1) && (M8(V(0x2070ebc3)) & 3)) {
        SET_AX(0xf033);
        M16(V(0x2070f056)) = AX;
    }
    SET_AX(RW(0xcc));
    M16(V(0x2070f158)) = AX;
    M16(V(0x2070f15e)) = AX;
    SET_AX(AX + RW(0xdc));
    M16(V(0x2070f09a)) = AX;
    M16(V(0x2070f0a0)) = AX;
    SET_AX(sar16(AX, 4));
    M16(V(0x2070f078)) = AX;
    SET_AX(-RW(0xcc));
    M16(V(0x2070f14c)) = AX;
    M16(V(0x2070f152)) = AX;
    SET_AX(AX - RW(0xd8));
    M16(V(0x2070f08e)) = AX;
    M16(V(0x2070f094)) = AX;
    SET_AX(sar16(AX, 4));
    M16(V(0x2070f072)) = AX;
    SET_AX(RW(0xce));
    M16(V(0x2070f08a)) = AX;
    M16(V(0x2070f09c)) = AX;
    M16(V(0x2070f148)) = AX;
    M16(V(0x2070f15a)) = AX;
    SET_AX(-AX);
    M16(V(0x2070f090)) = AX;
    M16(V(0x2070f096)) = AX;
    M16(V(0x2070f14e)) = AX;
    M16(V(0x2070f154)) = AX;
    SET_BL(M8(V(0x2070ebc2)));
    ebx = BL;
    SET_BX(BX + BX);
    SET_AX(retail_word(V(0x2070ec1a) + ebx));
    M16(V(0x2070f0bc)) = AX;
    M16(V(0x2070f0be)) = RW(0xbc);
    M16(V(0x2070f0c0)) = RW(0xba);
}

/* 0x206f224c -- the record into the template and its state (above), the
 * thresholds' presence bits (ebbf), the record's length (ebb0), markings
 * the runway is too short or narrow for dropped; the template's heading
 * jump (0x33 with a heading, else 0x0d) and the template run. */
static void runway_build(void)
{
    uint32_t i;

    for (i = 0; i <= 0x10; i += 2)
        M16(V(0x2070f02a) + i) = M16(i + esi + 2);
    SET_AX(M16(esi + 0x16));
    if (AX > 0x61a8)
        SET_AX(0x61a8);
    RW(0xba) = AX;
    SET_AX(AX >> 1);
    RW(0xcc) = AX;
    SET_AX(M16(esi + 0x14));
    RW(0xb8) = AX;
    SET_AX(M16(esi + 0x18));
    if (AX > 0x258)
        SET_AX(0x258);
    RW(0xbc) = AX;
    RW(0xf2) = AX;
    SET_AX(AX >> 1);
    RW(0xce) = AX;
    M8(V(0x2070ebbe)) = M8(esi + 0x1a);
    M8(V(0x2070ebc0)) = M8(esi + 0x1d);
    M8(V(0x2070ebc1)) = M8(esi + 0x1b);
    M8(V(0x2070ebc2)) = M8(esi + 0x1e);
    M8(V(0x2070ebc3)) = M8(esi + 0x1c);
    SET_DL(0);
    for (ebx = 6; (int32_t)ebx >= 0; ebx -= 2) {
        SET_AX(M16(ebx + esi + 0x20));
        M16(ebx + V(0x2070ebd6)) = AX;
        SET_DL(DL << 1 | (AX != 0));
        SET_AX(-AX);
    }
    M8(V(0x2070ebbf)) = DL;
    eax = M8(V(0x2070ebc0)) & 1 ? 0x52 : 0x40;
    M32(V(0x2070ebb0)) = eax;
    SET_AL(M8(V(0x2070ebbe)));
    if (RW(0xba) < 0xbb8)
        SET_AL(AL & 0xf7);
    if (RW(0xbc) < 0x1c)
        SET_AL(AL & 0xdf);
    M8(V(0x2070ebbe)) = AL;
    runway_template();
    runway_stripes_setup();
    runway_detail();
    SET_AX(0xd);
    SET_BX(RW(0xb8));
    if (BX != 0)
        SET_AX(0x33);
    M16(V(0x2070f03c)) = AX;
    M16(V(0x2070f044)) = BX;
    M16(V(0x2070f064)) = BX;
    M32(V(0x206f9126)) = V(0x2070f01c);
    run_program(M32(PROGRAM_PC), edi);
}

/* 0x206e434b / 0x206e4351 -- 0x42, 0x44, a runway (0x206f2220): the record
 * at the instruction (0x2070ebb4), the context kept; on past it. */
static void op_runway(void)
{
    uint32_t keep_ebx = ebx, keep_esi = esi, keep_edi = edi;
    uint32_t keep_context = M32(V(0x206f91b7));

    M32(V(0x2070ebb4)) = esi;
    runway_build();
    esi = keep_esi;
    M32(V(0x206f91b7)) = keep_context;
    esi += M32(V(0x2070ebb0));
    M32(V(0x206f9126)) = esi;
    edi = keep_edi, esi = keep_esi, ebx = keep_ebx;
}

/* +0x50: 0x206f2220 itself, the record at esi. */
SERVICE_RAW(runway_svc, 0);
static void runway_svc_body(const uint32_t *arg)
{
    (void)arg;
    op_runway();
}

/* 0x206f2140 -- +0x2c, the earth (the built-in model at 0x20708840): its
 * latitude band (the eye's latitude less 10,000,000 in the 48-bit units,
 * inverted, halved, its middle 32 bits over 0x9897 -- a divide the host
 * repairs -- halved), its longitude (the eye's high word plus 0x5500), the
 * eye's position; drawn as +0x28 draws, the surfaces off. */
SERVICE(frame_earth, 0);
static void frame_earth_body(const uint32_t *arg)
{
    uint32_t r, borrow;
    uint64_t v;

    (void)arg;
    edi = G;
    SET_DX(M16(edi + 0x5b6));
    SET_AX(M16(edi + 0x5b4));
    SET_CX(M16(edi + 0x5b2));
    r = (uint32_t)AX - 0x9680;
    SET_AX(r);
    borrow = (r >> 16) & 1;
    SET_DX(DX - 0x98 - borrow);
    SET_DX(~DX);
    SET_CX(~CX);
    SET_AX(~AX);
    v = ((uint64_t)DX << 32 | (uint64_t)AX << 16 | CX) >> 1;
    SET_DX(v >> 32);
    SET_AX(v >> 16);
    SET_CX(v);
    SET_DH(DL);
    SET_DL(AH);
    SET_AH(AL);
    SET_AL(CH);
    SET_BX(0x9897);
    div16(BX);
    SET_AX(AX >> 1);
    M16(V(0x2070882a)) = AX;
    SET_AX(M16(edi + 0x5be) + 0x5500);
    M16(V(0x2070883e)) = AX;
    SET_AX(M16(edi + 0x5b2));
    SET_CX(M16(edi + 0x5b4));
    SET_DX(M16(edi + 0x5b6));
    M16(V(0x20708812)) = AX;
    M16(V(0x20708814)) = CX;
    M16(V(0x20708816)) = DX;
    SET_AX(M16(edi + 0x5ba));
    SET_CX(M16(edi + 0x5bc));
    SET_DX(M16(edi + 0x5be));
    M16(V(0x2070881a)) = AX;
    M16(V(0x2070881c)) = CX;
    M16(V(0x2070881e)) = DX;
    SET_AX(0);
    M16(edi + 0xc90) = AX;
    M16(edi + 0xcb6) = AX;
    M32(V(0x206f9126)) = V(0x20708840);
    draw_model(M32(V(0x206f9126)));
}

/* ---- ground tiles: 0x3d, 0x7f, .text+0x88e7..+0x897a and +0x89e2..+0xa680 ------- */

/* 0x3d lays a tile of ground: a kind (0x206fdc1c, its edge flags at
 * 0x206fdc1d), a mode (0x206fdc1e), its size (0x206fdc1f, 0x206fdc23,
 * each with a high word after), a 32-bit height (0x206fdc39), two
 * texture origins (0x206f91e1, 0x206f91e9) and a seed (0x206fdc27).  Mode
 * 0x22 builds a textured grid with heights from a table; 0x11/0x55, 0x33
 * and 0x44 run one of the built-in programs over the tile's four corners;
 * kinds 0x88 and 0x89 are a small lit grid; kinds 0x81, 0x82 and 0x8e
 * scatter buildings over it after (as 0x7f does), each at a cell picked
 * by a random generator seeded by the cell. */

/* 0x206e8af7 -- the surface colour ax (GLOBAL +0x3c0), and the line
 * colour (+0x2ec) the same, or 0x6900 in the map. */
static void surface_colour(void)
{
    edi = G;
    eax = AX;
    M32(edi + 0x3c0) = eax;
    if (M16(edi + 0xdca) != 0)
        eax = 0x6900;
    M32(edi + 0x2ec) = eax;
}

/* 0x206e1a02 -- a polygon started without counting it. */
static void polygon_restart(void)
{
    edi = G;
    eax = M32(edi + 0xc10);
    M32(edi + 0xc14) = eax;
    M32(edi + 0x2f0) = 0xffffffffu;
}

/* 0x206e98e7 -- the generator (0x206fdc06, a dword) seeded with ax. */
static void tile_seed(void)
{
    M16(V(0x206fdc06)) = AX;
    M16(V(0x206fdc08)) = 0;
}

/* 0x206e98f7 -- the generator's next: times 0x343fd plus 0x269ec3 (the
 * product's low dword by 0x206e993b's three 16-bit multiplies), ax its
 * high word; bx, cx and dx kept. */
static void tile_random(void)
{
    uint16_t b = BX, c = CX, d = DX;
    uint32_t r = ((uint32_t)M16(V(0x206fdc08)) << 16 | M16(V(0x206fdc06))) * 0x343fdu + 0x269ec3u;

    M16(V(0x206fdc06)) = (uint16_t)r;
    M16(V(0x206fdc08)) = (uint16_t)(r >> 16);
    SET_AX(r >> 16);
    SET_BX(b);
    SET_CX(c);
    SET_DX(d);
}

/* 0x206ea4fd -- the height at corner (ax column, dx row): 0 on an edge
 * whose flag (0x206fdc1d: bits 0..3 the left, right, near and far edges,
 * 4..7 the corners) is clear, else the word of the table at 0x206fdcf1 at
 * a byte from the corner's position at the detail's step (0x206fdc55)
 * from the texture origins. */
static void tile_corner_height(void)
{
    uint8_t bit;
    uint32_t p;

    SET_CL(M8(V(0x206fdc1d)));
    if (AX == 0)
        bit = DX == 0 ? 0x10 : DX == M16(V(0x206fd924)) ? 0x40 : 0x01;
    else if (AX == M16(V(0x206fd922)))
        bit = DX == 0 ? 0x20 : DX == M16(V(0x206fd924)) ? 0x80 : 0x02;
    else if (DX == 0)
        bit = 0x04;
    else if (DX == M16(V(0x206fd924)))
        bit = 0x08;
    else
        bit = 0;
    if (bit && !(CL & bit)) {
        SET_AX(0);
        return;
    }
    {
        uint16_t row = DX;

        p = (uint32_t)AX * M16(V(0x206fdc55));
        SET_CX(p);
        p = (uint32_t)row * M16(V(0x206fdc55));
        SET_DX(p);
        SET_AX(CX + M16(V(0x206fdc10)));
        SET_DX(DX + M16(V(0x206fdc0e)));
        p = (uint32_t)AX * DX;
        SET_AX(p);
        SET_DX(p >> 16);
        SET_AL(AL + AH);
        ebx = AL;
        SET_AX(M16(V(0x206fdcf1) + ebx));
    }
}

/* 0x206e99e2 -- the tile's grid: with a texture (0x206fdc31) its steps
 * across (0xff0000 over the columns and rows, divides the host repairs);
 * the box's eight corners (out of view on one side, nothing), the floor
 * with the eye inside, the corners' heights (each through the scale
 * 0x206fdc12 plus 0x206fdc14 as the texture word, and 0x206fdbfa as the
 * height) and positions into the block at 0x206fdc16, then the cells. */
static void tile_grid(void)
{
    uint32_t i, keep, p;

    if (M16(V(0x206fdc31)) != 0) {
        eax = 0xff0000;
        edx = 0;
        ecx = M16(V(0x206fd922));
        div32(ecx);
        M32(V(0x206fd940)) = eax;
        eax = 0xff0000;
        edx = 0;
        ecx = M16(V(0x206fd924));
        div32(ecx);
        M32(V(0x206fd944)) = eax;
    }
    M16(V(0x206fd92a)) = 0x1388;
    M16(V(0x206fd92c)) = 0x1388;
    SET_AX(M16(V(0x206fd922)) + 1);
    M16(V(0x206fd92e)) = AX;
    eax = (uint32_t)(int32_t)(int16_t)AX << 4;
    M32(V(0x206fd932)) = eax;
    p = (uint32_t)M16(V(0x206fd926)) * M16(V(0x206fd922));
    SET_AX(p);
    M16(V(0x206fd936)) = AX;
    p = (uint32_t)M16(V(0x206fd928)) * M16(V(0x206fd924));
    SET_AX(p);
    SET_DX(p >> 16);
    M16(V(0x206fd938)) = AX;
    M8(V(0x206fdc0a)) = 0xff;
    M8(V(0x206fdc0c)) = 0;
    M8(V(0x206fdbfc)) = 0x7f;
    keep = esi;
    edi = M32(V(0x206f912a));
    for (i = 0; i < 8; i++) {
        SET_AX(M16(V(0x206f91ef)) + ((i & 1) ^ ((i >> 1) & 1) ? M16(V(0x206fd936)) : 0));
        SET_BX(M16(V(i < 4 ? 0x206fdbf8 : 0x206fdbfa)));
        SET_DX(M16(V(0x206f91f1)) + (i & 2 ? M16(V(0x206fd938)) : 0));
        point_from_words();
        SET_AX(table_outcode(edi));
        M8(V(0x206fdc0a)) &= AL;
        M8(V(0x206fdc0c)) |= AL;
        SET_AL(M8(V(0x206f9122)));
        if ((int8_t)AL < (int8_t)M8(V(0x206fdbfc)))
            M8(V(0x206fdbfc)) = AL;
        edi += 0x10;
    }
    esi = keep;
    if (M8(V(0x206fdc0a)) != 0)
        return;
    M8(V(0x206f9122)) = M8(V(0x206fdbfc));
    edi = G;
    SET_AX(M16(V(0x206f91ef)));
    if ((int16_t)M16(edi + 0xcde) >= (int16_t)AX &&
        (int16_t)M16(edi + 0xcde) <= (int16_t)(uint16_t)(AX + M16(V(0x206fd936)))) {
        SET_AX(M16(V(0x206f91f1)));
        if ((int16_t)M16(edi + 0xce6) >= (int16_t)AX &&
            (int16_t)M16(edi + 0xce6) <= (int16_t)(uint16_t)(AX + M16(V(0x206fd938))) &&
            (int16_t)M16(edi + 0xce2) <= (int16_t)M16(V(0x206fdbfa))) {
            M32(edi + 0x3c0) = 0x6900;
            polygon_count();
            eax = 0;
            table_first();
            eax = 1;
            table_next();
            eax = 2;
            table_next();
            eax = 3;
            table_next();
            polygon_close();
        }
    }
    edi = M32(V(0x206fdc16));
    {
        uint16_t col = 0, row = 0;

        for (;;) {
            SET_AX(col);
            SET_DX(row);
            tile_corner_height();
            SET_BX(AX);
            p = (uint32_t)M16(V(0x206fdc12)) * BX;
            SET_AX(p);
            SET_DX((p >> 16) + M16(V(0x206fdc14)));
            M16(edi + 0xe) = DX;
            p = (uint32_t)M16(V(0x206fdbfa)) * BX;
            SET_AX(p);
            SET_DX(p >> 16);
            M16(edi + 0xc) = DX;
            SET_BX(DX);
            p = (uint32_t)col * M16(V(0x206fd926));
            SET_SI(p);
            p = (uint32_t)row * M16(V(0x206fd928));
            SET_DX(p);
            SET_AX(SI + M16(V(0x206f91ef)));
            SET_DX(DX + M16(V(0x206f91f1)));
            {
                uint32_t d = edi;

                edi = M32(V(0x206f912a));
                point_from_words();
                esi = edi;
                edi = d;
            }
            for (i = 0; i < 12; i++)
                M8(edi + i) = M8(esi + i);
            esi += 12;
            edi += 12;
            ecx = 0;
            edi += 4;
            col++;
            if ((int16_t)col <= (int16_t)M16(V(0x206fd922)))
                continue;
            col = 0;
            row++;
            if ((int16_t)row > (int16_t)M16(V(0x206fd924)))
                break;
        }
    }
    grid_cells(0x206e9e2f);
}

/* The facing test of a tile's triangle: the sign of a 64-bit sum of the
 * products of three height or size differences (a, b, c, each << 16) with
 * the eye's offsets from the corner (x, y, z << 16 less GLOBAL +0xcdc,
 * +0xce0, +0xce4); ebp and ecx the sum, as retail leaves it. */
static int tile_facing(uint16_t a, uint16_t x, uint16_t b, uint16_t y, uint16_t c, uint16_t z)
{
    uint64_t sum;
    uint32_t g = G;

    sum = (uint64_t)((int64_t)(int32_t)((uint32_t)a << 16) *
                     (int32_t)(((uint32_t)x << 16) - M32(g + 0xcdc)));
    sum += (uint64_t)((int64_t)(int32_t)((uint32_t)b << 16) *
                      (int32_t)(((uint32_t)y << 16) - M32(g + 0xce0)));
    sum += (uint64_t)((int64_t)(int32_t)((uint32_t)c << 16) *
                      (int32_t)(((uint32_t)z << 16) - M32(g + 0xce4)));
    ebp = (uint32_t)sum;
    ecx = (uint32_t)(sum >> 32);
    return (int32_t)ecx < 0;
}

/* A textured triangle's vertices go on the machine stack (0x206ea3aa and
 * 0x206ea456 return over them) for the fast triangle; the first pushed is
 * the last of the three. */
/* 0x206ea3aa (first) / 0x206ea456 -- the grid's vertex at index (from the
 * block at 0x206fdc16) with texture u, v at uv: its position, outcode and
 * texture word; with a texture onto the stack, its u and v plus the
 * texture's offsets (GLOBAL +0xc94, +0xc9c), its return address kept at
 * 0x206fd968 as retail pops it there (`ret`, retail's); else the shaded
 * polygon's.  The first's u, v (0x206f922f), position (0x206f90e4) and
 * word (0x206f921b) are kept too. */
static void tile_vertex(int first, uint16_t index, uint32_t uv, uint32_t ret,
                        struct fast_vertex *vertex)
{
    uint32_t g;

    M32(V(0x206f921f)) = M32(uv);
    M32(V(0x206f9223)) = M32(uv + 4);
    eax = (uint32_t)(int32_t)(int16_t)index << 4;
    eax += M32(V(0x206fdc16));
    esi = eax;
    if (first) {
        M32(V(0x206f922f)) = M32(V(0x206f921f));
        M32(V(0x206f9233)) = M32(V(0x206f9223));
    }
    M32(V(0x206f90c0)) = M32(esi);
    M32(V(0x206f90c4)) = M32(esi + 4);
    M32(V(0x206f90c8)) = M32(esi + 8);
    if (first) {
        M32(V(0x206f90e4)) = M32(esi);
        M32(V(0x206f90e8)) = M32(esi + 4);
        M32(V(0x206f90ec)) = M32(esi + 8);
    }
    eax = M32(esi + 8);
    esi += 12;
    SET_AX(M16(esi));
    esi += 2;
    M8(V(0x206f911c)) = AL;
    if (first)
        M8(V(0x206f9121)) = AH;
    SET_AX(M16(esi));
    esi += 2;
    SET_BX(AX);
    M16(V(0x206f90f0)) = AX;
    if (first)
        M16(V(0x206f921b)) = AX;
    if (M16(V(0x206fdc31)) == 0) {
        if (first)
            shaded_first();
        else
            shaded_next();
        return;
    }
    M32(V(0x206fd968)) = ret;
    observe_textured(TEXTURED_TILE_RETURN, 0, 0);
    g = G;
    edi = g;
    vertex->c[4] = M32(V(0x206f90c0));
    vertex->c[3] = M32(V(0x206f90c4));
    vertex->c[2] = M32(V(0x206f90c8));
    vertex->c[1] = M32(V(0x206f921f)) + M32(g + 0xc94);
    vertex->c[0] = eax = M32(V(0x206f9223)) + M32(g + 0xc9c);
}

/* 0x206ea4d3 -- close it: the fast textured triangle (depth 0), or the
 * shaded polygon's close. */
static void tile_triangle_close(uint32_t ret, const struct fast_vertex vertices[3])
{
    if (M16(V(0x206fdc31)) == 0) {
        shaded_close();
        return;
    }
    M32(V(0x206fd968)) = ret;
    observe_textured(TEXTURED_TILE_RETURN, 0, 0);
    SET_AX(0);
    fast_triangle(0, vertices);
}

/* 0x206ea1b4, 0x206ea227, 0x206ea2a5, 0x206ea31c -- a cell's triangles:
 * the corners (near left, near right, far left, far right: 0x206fd93a,
 * +1, + a row, both) with their u, v (0x206fd948, 0x206fd950, 0x206fd958,
 * 0x206fd960). */
static void tile_triangle(int corner0, int corner1, int corner2, const uint32_t ret[4])
{
    static const uint32_t uv[4] = { 0x206fd948, 0x206fd950, 0x206fd958, 0x206fd960 };
    const int corner[3] = { corner0, corner1, corner2 };
    uint32_t i;

    struct fast_vertex vertices[3];

    textured_start();
    for (i = 0; i < 3; i++) {
        uint16_t index = M16(V(0x206fd93a));

        if (corner[i] & 1)
            index = (uint16_t)(index + 1);
        if (corner[i] & 2)
            index = (uint16_t)(index + M16(V(0x206fd92e)));
        tile_vertex(i == 0, index, V(uv[corner[i]]), ret[i], &vertices[2 - i]);
    }
    tile_triangle_close(ret[3], vertices);
}

/* 0x206e9e2f -- a tile's cell (bx the column, cx the row): its u, v with a
 * texture, its index and origin; split along a diagonal by the parity of
 * the cell and of the texture origins at the detail's shift (0x206fdc57);
 * each triangle drawn facing the eye, then the eye's test (0x206e960a). */
static void tile_cell(void)
{
    uint16_t col = BX, row = CX;
    uint32_t base, p;

    if (M16(V(0x206fdc31)) != 0) {
        uint64_t q;

        ebx = col;
        q = (uint64_t)M32(V(0x206fd940)) * ebx;
        eax = (uint32_t)q;
        M32(V(0x206fd948)) = eax;
        M32(V(0x206fd958)) = eax;
        eax += M32(V(0x206fd940));
        M32(V(0x206fd950)) = eax;
        M32(V(0x206fd960)) = eax;
        ecx = row;
        q = (uint64_t)M32(V(0x206fd944)) * ecx;
        eax = (uint32_t)q;
        edx = (uint32_t)(q >> 32);
        M32(V(0x206fd94c)) = eax;
        M32(V(0x206fd954)) = eax;
        eax += M32(V(0x206fd944));
        M32(V(0x206fd95c)) = eax;
        M32(V(0x206fd964)) = eax;
    }
    p = (uint32_t)row * M16(V(0x206fd92e));
    M16(V(0x206fd93a)) = (uint16_t)(p + col);
    p = (uint32_t)col * M16(V(0x206fd926));
    M16(V(0x206fd93c)) = (uint16_t)(p + M16(V(0x206f91ef)));
    p = (uint32_t)row * M16(V(0x206fd928));
    M16(V(0x206fd93e)) = (uint16_t)(p + M16(V(0x206f91f1)));
    M16(V(0x206fdc41)) = 0;
    SET_AX(col ^ row);
    SET_CL(M8(V(0x206fdc57)));
    SET_SI(sar16(M16(V(0x206fdc0e)), CL));
    SET_DI(sar16(M16(V(0x206fdc10)), CL));
    SET_AX(AX ^ SI ^ DI);
    base = (uint32_t)(int32_t)(int16_t)(uint16_t)(M16(V(0x206fd93a)) << 4) + M32(V(0x206fdc16));
#define H(r) M16((r) + 0xc)
    if (AX & 1) {
        static const uint32_t ra[4] = { 0x206ea1d8, 0x206ea1fb, 0x206ea221, 0x206ea226 };
        static const uint32_t rb[4] = { 0x206ea24f, 0x206ea275, 0x206ea29f, 0x206ea2a4 };

        ebx = esi = edi = base;
        esi += 0x10;
        edi += M32(V(0x206fd932));
        if (!tile_facing(H(esi) - H(ebx), M16(V(0x206fd93c)), -M16(V(0x206fd926)), H(ebx),
                         H(edi) - H(ebx), M16(V(0x206fd93e)))) {
            tile_triangle(0, 1, 2, ra);
            M16(V(0x206fdc41)) += 1;
        }
        ebx = esi = edi = base;
        ebx += 0x10;
        esi += M32(V(0x206fd932)) + 0x10;
        edi += M32(V(0x206fd932));
        if (!tile_facing(H(esi) - H(edi), M16(V(0x206fd93c)) + M16(V(0x206fd926)),
                         -M16(V(0x206fd926)), H(esi), H(esi) - H(ebx),
                         M16(V(0x206fd93e)) + M16(V(0x206fd928)))) {
            tile_triangle(1, 2, 3, rb);
            M16(V(0x206fdc41)) += 1;
        }
    } else {
        static const uint32_t rc[4] = { 0x206ea2c9, 0x206ea2ec, 0x206ea316, 0x206ea31b };
        static const uint32_t rd[4] = { 0x206ea340, 0x206ea366, 0x206ea390, 0x206ea395 };

        ebx = esi = edi = base;
        esi += 0x10;
        edi += M32(V(0x206fd932)) + 0x10;
        if (!tile_facing(H(esi) - H(ebx), M16(V(0x206fd93c)), -M16(V(0x206fd926)), H(ebx),
                         H(edi) - H(esi), M16(V(0x206fd93e)))) {
            tile_triangle(0, 1, 3, rc);
            M16(V(0x206fdc41)) += 1;
        }
        ebx = esi = edi = base;
        esi += M32(V(0x206fd932));
        edi += M32(V(0x206fd932)) + 0x10;
        if (!tile_facing(H(edi) - H(esi), M16(V(0x206fd93c)), -M16(V(0x206fd926)), H(esi),
                         H(esi) - H(ebx), M16(V(0x206fd93e)) + M16(V(0x206fd928)))) {
            tile_triangle(0, 2, 3, rd);
            M16(V(0x206fdc41)) += 1;
        }
    }
#undef H
    M16(V(0x206f90f6)) = 1;
    grid_cell_eye();
}

/* 0x206ea7a1 -- the carry when a textured tile keeps its 0x100 cells: more
 * than one each way, or an edge or corner on its one cell or row that is
 * flagged (0xf0 one cell, 0xf3 one column, 0xfc one row). */
static int tile_whole(void)
{
    SET_AX(M16(V(0x206fd922)) - 1);
    SET_BX(M16(V(0x206fd924)) - 1);
    if (AX != 0) {
        if (BX != 0)
            return 1;
        SET_CL(0xfc);
    } else {
        SET_CL(BX == 0 ? 0xf0 : 0xf3);
    }
    return (M8(V(0x206fdc1d)) & CL) != 0;
}

/* 0x206ea6cb -- the tile flat: colour 0x69 with the texture word's high
 * byte, its four corners as table points 0..3, a polygon. */
static void tile_flat(void)
{
    SET_AX(M16(V(0x206fdc14)));
    SET_AL(AH);
    SET_AH(0x69);
    surface_colour();
    SET_AX(M16(V(0x206f91ef)));
    SET_BX(0);
    SET_CX(M16(V(0x206f91f1)));
    SET_DI(0);
    (void)table_point((point_words){AX, BX, CX}, DI);
    SET_AX(M16(V(0x206f91ef)) + M16(V(0x206fdc1f)));
    SET_BX(0);
    SET_CX(M16(V(0x206f91f1)));
    SET_DI(1);
    (void)table_point((point_words){AX, BX, CX}, DI);
    SET_AX(M16(V(0x206f91ef)) + M16(V(0x206fdc1f)));
    SET_BX(0);
    SET_CX(M16(V(0x206f91f1)) + M16(V(0x206fdc23)));
    SET_DI(2);
    (void)table_point((point_words){AX, BX, CX}, DI);
    SET_AX(M16(V(0x206f91ef)));
    SET_BX(0);
    SET_CX(M16(V(0x206f91f1)) + M16(V(0x206fdc23)));
    SET_DI(3);
    (void)table_point((point_words){AX, BX, CX}, DI);
    polygon_restart();
    eax = 0;
    table_first();
    eax = 1;
    table_next();
    eax = 2;
    table_next();
    eax = 3;
    table_next();
    polygon_close();
}

/* 0x206ea5a6 -- the textured tile: cells of 0x100 (its 32-bit sizes over
 * that, divides the host repairs), a quarter of that and four times as
 * many unless tile_whole(); centred, the texture origins; a grid while its
 * vertices fit the block (0x206fdc1a), else flat. */
static void tile_texture_grid(void)
{
    uint32_t p;

    SET_AX(0x100);
    M16(V(0x206fd926)) = AX;
    M16(V(0x206fd928)) = AX;
    SET_AX(M16(V(0x206fdc1f)));
    SET_DX(M16(V(0x206fdc21)));
    div16(M16(V(0x206fd926)));
    M16(V(0x206fd922)) = AX;
    SET_AX(M16(V(0x206fdc23)));
    SET_DX(M16(V(0x206fdc25)));
    div16(M16(V(0x206fd928)));
    M16(V(0x206fd924)) = AX;
    if (!tile_whole()) {
        p = 4u * M16(V(0x206fd922));
        M16(V(0x206fd922)) = (uint16_t)p;
        p = 4u * M16(V(0x206fd924));
        SET_AX(p);
        SET_DX(p >> 16);
        M16(V(0x206fd924)) = AX;
        M16(V(0x206fd926)) = 0x40;
        M16(V(0x206fd928)) = 0x40;
        M8(V(0x206fdc1d)) = 0;
    }
    M16(V(0x206fdbf8)) = 0;
    M16(V(0x206f91ef)) = (uint16_t)-(M16(V(0x206fdc1f)) >> 1);
    M16(V(0x206f91f1)) = (uint16_t)-(M16(V(0x206fdc23)) >> 1);
    M16(V(0x206fdc0e)) = M16(V(0x206f91e1));
    M16(V(0x206fdc10)) = M16(V(0x206f91e9));
    SET_AX(M16(V(0x206fd922)) + 1);
    SET_BX(M16(V(0x206fd924)) + 1);
    p = (uint32_t)AX * BX;
    SET_AX(p);
    SET_DX(p >> 16);
    if (AX < M16(V(0x206fdc1a)))
        tile_grid();
    else
        tile_flat();
}

/* 0x206ea7d0 -- called from built-in programs (0x8c): the texture's
 * origin and steps (GLOBAL +0xca4..+0xcb2) for a tile of 0x206fdc1f by
 * 0x206fdc23, its corner (+0xc96, +0xc9e) at minus half each. */
static void tile_texture_origin(void)
{
    uint32_t v;

    edi = G;
    v = ((uint32_t)M16(V(0x206fdc1f)) << 16) - 0x8000;
    SET_AX(v);
    SET_DX(v >> 16);
    M16(edi + 0xcac) = AX;
    M16(edi + 0xcae) = DX;
    M16(edi + 0xca4) = 0x8000;
    M16(edi + 0xca6) = 0;
    v = ((uint32_t)M16(V(0x206fdc23)) << 16) - 0x8000;
    SET_AX(v);
    SET_DX(v >> 16);
    M16(edi + 0xcb0) = AX;
    M16(edi + 0xcb2) = DX;
    M16(edi + 0xca8) = 0x8000;
    M16(edi + 0xcaa) = 0;
    SET_AX(-(M16(V(0x206fdc1f)) >> 1));
    M16(edi + 0xc96) = AX;
    SET_AX(-(M16(V(0x206fdc23)) >> 1));
    M16(edi + 0xc9e) = AX;
}

/* 0x206eae34 -- the carry when the tile's four corners (table points 0..3)
 * are all out of view on one side. */
static int tile_out(void)
{
    uint32_t i;

    M8(V(0x206fdc0a)) = 0xff;
    edi = M32(V(0x206f912a));
    for (i = 0; i < 4; i++) {
        if (i)
            edi += 0x10;
        SET_AX(table_outcode(edi));
        M8(V(0x206fdc0a)) &= AL;
        if (M8(V(0x206fdc0a)) == 0)
            return 0;
    }
    return 1;
}

/* 0x206eaeea -- al as two hex digits, the high one first. */
static void hex_byte(void)
{
    SET_AH(AL);
    SET_AL(AL & 0xf0);
    SET_CL(4);
    SET_AL(AL >> CL);
    SET_AL(AL + 0x30);
    if (AL > 0x39)
        SET_AL(AL + 7);
    { uint8_t t = AH; SET_AH(AL); SET_AL(t); }
    SET_AL(AL & 0xf);
    SET_AL(AL + 0x30);
    if (AL > 0x39)
        SET_AL(AL + 7);
    { uint8_t t = AH; SET_AH(AL); SET_AL(t); }
}

/* 0x206eae9a -- the texture name for kind al: kinds 0..0xe and 0x80..0x8f
 * from tables (0x206fdb00, 0x206fdb3c), the rest written in hex into one
 * of two names (0x206fe4e8 below 0x80, else 0x206fe7c6). */
static void tile_texture(void)
{
    SET_AH(0);
    if (AX <= 0xe) {
        ebx = AX;
        eax = M32(V(0x206fdb00) + ebx * 4);
    } else if (AX >= 0x80 && AX <= 0x8f) {
        SET_AX(AX & 0x7f);
        ebx = AX;
        eax = M32(V(0x206fdb3c) + ebx * 4);
    } else if (AX < 0x80) {
        hex_byte();
        M16(V(0x206fe508)) = AX;
        eax = V(0x206fe4e8);
    } else {
        hex_byte();
        M16(V(0x206fe7e6)) = AX;
        eax = V(0x206fe7c6);
    }
}

/* 0x206eaf09 -- the twelve bytes of the kind's texture names (by the
 * season, GLOBAL +0x248, unless the table has one) to 0x206fe4d2. */
static void tile_kind_name(uint8_t kind)
{
    uint32_t i;

    ebx = kind & 0xf;
    if (ebx >= 0xc)
        ebx = 0;
    esi = M32(V(0x206fd96c) + ebx * 4);
    if (M32(esi) == 1) {
        esi += 4;
    } else {
        eax = (uint32_t)M16(G + 0x248) * 0xc;
        esi = eax + esi + 4;
    }
    edi = V(0x206fe4d2);
    for (i = 0; i < 12; i++)
        M8(edi + i) = M8(esi + i);
    esi += 12;
    edi += 12;
    ecx = 0;
}

static void tile_scatter(void);

/* 0x206eae82 -- after the tile, kinds 0x81, 0x82 and 0x8e scatter. */
static void tile_after(void)
{
    if (AL == 0x8e || (AL >= 0x81 && AL <= 0x82))
        tile_scatter();
}

/* 0x206eb552 -- the eye in the object, every register kept. */
static void tile_eye(void)
{
    uint32_t a = eax, b = ebx, c = ecx, d = edx, s = esi, i = edi, p = ebp;

    (void)eye_in_object_turned();
    eax = a, ebx = b, ecx = c, edx = d, esi = s, edi = i, ebp = p;
}

/* 0x206eb385 -- after a scattered building (si, di its sizes): GLOBAL
 * +0x832 cleared, and 6 with the eye inside it (not for kind 0x8e). */
static void tile_scatter_eye(void)
{
    if (M8(V(0x206fdc1c)) == 0x8e)
        return;
    M16(G + 0x832) = 0;
    if ((int16_t)M16(G + 0xce2) < 0)
        return;
    SET_AX(M16(V(0x206fdc5d)) * 4);
    if ((int16_t)M16(G + 0xce2) > (int16_t)AX)
        return;
    SET_SI(SI >> 1);
    SET_DI(DI >> 1);
    SET_AX(M16(V(0x206fdc59)) - SI);
    if ((int16_t)M16(G + 0xcde) < (int16_t)AX)
        return;
    SET_AX(AX + SI + SI);
    if ((int16_t)M16(G + 0xcde) > (int16_t)AX)
        return;
    SET_AX(M16(V(0x206fdc5b)) - DI);
    if ((int16_t)M16(G + 0xce6) < (int16_t)AX)
        return;
    SET_AX(AX + DI + DI);
    if ((int16_t)M16(G + 0xce6) > (int16_t)AX)
        return;
    M16(G + 0x832) = 6;
}

/* 0x206eb448..0x206eb544 -- the scattered buildings: colours, then one of
 * 0x49's kinds (through 0x206fdbac, the big ones, and 0x206fdbd8). */
#define SCATTERED(name, colours, kind)                                        \
    static void name(void)                                                    \
    {                                                                         \
        M16(V(0x206f931a)) = colours;                                         \
        building_registers(kind);                                             \
    }
SCATTERED(scattered_eb448, 7, 0)
SCATTERED(scattered_eb456, 0, 0)
SCATTERED(scattered_eb464, 1, 0)
SCATTERED(scattered_eb472, 1, 0)
SCATTERED(scattered_eb480, 3, 0)
SCATTERED(scattered_eb48e, 2, 1)
SCATTERED(scattered_eb49c, 2, 3)
SCATTERED(scattered_eb4aa, 3, 0)
SCATTERED(scattered_eb4b8, 1, 0)
SCATTERED(scattered_eb4c6, 2, 3)
SCATTERED(scattered_eb4d4, 4, 3)
SCATTERED(scattered_eb4e2, 0, 0)
SCATTERED(scattered_eb4f0, 1, 0)
SCATTERED(scattered_eb4fe, 2, 0)
SCATTERED(scattered_eb50c, 3, 0)
SCATTERED(scattered_eb51a, 4, 0)
SCATTERED(scattered_eb528, 5, 0)
SCATTERED(scattered_eb536, 2, 3)
SCATTERED(scattered_eb544, 7, 0)
#undef SCATTERED

/* 0x206eb17d -- a cell of the scatter (bx the column, cx the row): the
 * generator seeded by the cell and 0x206fdc27; a building when its first
 * number shares a bit with 0x206fdc6d (the detail's mask), at a quarter
 * cell in (and half a cell more by its bits 1 and 2), the object there
 * (GLOBAL +0x300, +0x318 from 0x206fdc61/0x206fdc69, its distance); its
 * height from the room left to the tile's edges and the next number; big
 * ones (over 0x19) of 0x14 by 0x14 from eleven kinds, else sized by two
 * more numbers from eight. */
static void tile_scatter_cell(void)
{
    uint16_t col = BX, row = CX;
    uint32_t p, v, table;

    SET_AX(col + 1);
    SET_DX(row + 1);
    p = (uint32_t)AX * DX;
    SET_AX(p);
    SET_DX(AX);
    SET_AX((uint16_t)(AX << 8 | AX >> 8) + DX);
    SET_AX(AX + M16(V(0x206fdc27)));
    tile_seed();
    tile_random();
    if (!(M16(V(0x206fdc6d)) & AX))
        return;
    SET_BP(AX);
    SET_AX(M16(V(0x206fd926)));
    SET_SI(AX);
    p = (uint32_t)AX * BX;
    SET_AX(p);
    SET_DX(p >> 16);
    SET_AX(AX + M16(V(0x206f91ef)) + (SI >> 2));
    SET_SI(SI >> 2);
    M16(V(0x206fdc59)) = AX;
    SET_AX(M16(V(0x206fd928)));
    SET_SI(AX);
    p = (uint32_t)AX * CX;
    SET_AX(p);
    SET_DX(p >> 16);
    SET_AX(AX + M16(V(0x206f91f1)) + (SI >> 2));
    SET_SI(SI >> 2);
    M16(V(0x206fdc5b)) = AX;
    if (BP & 2)
        M16(V(0x206fdc59)) += 0x40;
    if (BP & 4)
        M16(V(0x206fdc5b)) += 0x40;
    SET_AX(M16(V(0x206fdc59)));
    v = M32(V(0x206fdc61)) - (uint32_t)(int32_t)(int16_t)M16(V(0x206fdc59));
    SET_BX(v);
    SET_CX(v >> 16);
    SET_DX((int16_t)M16(V(0x206fdc59)) < 0 ? 0xffff : 0);
    edi = G;
    M16(edi + 0x300) = BX;
    M16(edi + 0x302) = CX;
    SET_AX(M16(V(0x206fdc5b)));
    v = M32(V(0x206fdc69)) - (uint32_t)(int32_t)(int16_t)M16(V(0x206fdc5b));
    SET_BX(v);
    SET_CX(v >> 16);
    SET_DX((int16_t)M16(V(0x206fdc5b)) < 0 ? 0xffff : 0);
    M16(edi + 0x318) = BX;
    M16(edi + 0x31a) = CX;
    eax = object_distance();
    SET_AX(M16(V(0x206fdc59)));
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    SET_AX(AX ^ DX);
    SET_BX((M16(V(0x206fdc1f)) >> 1) - AX);
    SET_AX(M16(V(0x206fdc5b)));
    SET_DX((int16_t)AX < 0 ? 0xffff : 0);
    SET_AX(AX ^ DX);
    SET_CX((M16(V(0x206fdc23)) >> 1) - AX);
    p = (uint32_t)BX * CX;
    SET_AX(p);
    SET_DX(p >> 16);
    SET_BX(BX + CX);
    SET_BX(BX + BX);
    SET_BX(BX + BX);
    div16(BX);
    SET_DX(AX);
    tile_random();
    SET_AX(AX | 0x8000);
    p = (uint32_t)AX * DX;
    SET_AX(p);
    SET_DX(p >> 16);
    M16(V(0x206fdc5d)) = DX;
    if (DX > 0x19) {
        SET_SI(0x14);
        SET_DI(0x14);
        tile_random();
        p = (uint32_t)AX * 0xb;
        SET_AX(p);
        SET_DX(p >> 16);
        ebp = DX;
        table = 0x206fdbac;
    } else {
        tile_random();
        SET_DX(M16(V(0x206fd926)) >> 2);
        p = (uint32_t)AX * DX;
        SET_AX(p);
        SET_DX(p >> 16);
        SET_SI(DX + 0xf);
        tile_random();
        SET_DX(M16(V(0x206fd928)) >> 2);
        p = (uint32_t)AX * DX;
        SET_AX(p);
        SET_DX(p >> 16);
        SET_DI(DX + 0xf);
        tile_random();
        SET_DX(8);
        p = (uint32_t)AX * DX;
        SET_AX(p);
        SET_DX(p >> 16);
        ebp = DX;
        table = 0x206fdbd8;
    }
    SET_AX(M16(V(0x206fdc59)));
    SET_DX(0);
    SET_BX(M16(V(0x206fdc5b)));
    SET_CX(M16(V(0x206fdc5d)));
    {
        uint16_t s = SI, d = DI;

        routine(M32(V(table) + ebp * 4))();
        SET_DI(d);
        SET_SI(s);
    }
    tile_scatter_eye();
}

/* 0x206eaffe -- the scatter's grid: 6 by 6 cells of 0x80 for kind 1, else
 * 8 by 8; the eye moved to the scale times 16 (kind 0x8e: 1) and, when it
 * fits, the cells within 0x50 of it through tile_scatter_cell(); GLOBAL's
 * object offsets and the eye put back. */
static void tile_scatter_grid(void)
{
    uint32_t keep[4];

    if (M8(V(0x206fdc1c)) == 1) {
        M16(V(0x206fd922)) = 6;
        M16(V(0x206fd924)) = 6;
        M16(V(0x206f91ef)) = 0xfe80;
        M16(V(0x206f91f1)) = 0xfe80;
        M16(V(0x206fdc1f)) = 0x300;
        M16(V(0x206fdc23)) = 0x300;
    } else {
        M16(V(0x206fd922)) = 8;
        M16(V(0x206fd924)) = 8;
        M16(V(0x206f91ef)) = 0xfe00;
        M16(V(0x206f91f1)) = 0xfe00;
        M16(V(0x206fdc1f)) = 0x400;
        M16(V(0x206fdc23)) = 0x400;
    }
    M16(V(0x206fd926)) = 0x80;
    M16(V(0x206fd928)) = 0x80;
    M16(V(0x206fd92a)) = 0x50;
    M16(V(0x206fd92c)) = 0x50;
    edi = G;
    keep[0] = M32(edi + 0xcdc);
    keep[1] = M32(edi + 0xce0);
    keep[2] = M32(edi + 0xce4);
    keep[3] = M32(edi + 0x320);
    if (M8(V(0x206fdc1c)) != 0x8e) {
        uint32_t v = M32(edi + 0x320) << 4;

        SET_AX(v);
        SET_DX(v >> 16);
        M16(edi + 0x320) = AX;
        M16(edi + 0x322) = DX;
    } else {
        M32(edi + 0x320) = 0x10000;
    }
    eye_from_offsets();
    if (CX == 0) {
        uint32_t keep_pc;

        edi = G;
        M32(V(0x206fdc61)) = M32(edi + 0x300);
        M32(V(0x206fdc69)) = M32(edi + 0x318);
        eax = 0x206eb17d;
        keep_pc = M32(V(0x206f9126));
        grid_cells(0x206eb17d);
        M32(V(0x206f9126)) = keep_pc;
        edi = G;
        M32(edi + 0x300) = M32(V(0x206fdc61));
        M32(edi + 0x318) = M32(V(0x206fdc69));
    }
    edi = G;
    M32(edi + 0x320) = keep[3];
    M32(edi + 0xce4) = keep[2];
    M32(edi + 0xce0) = keep[1];
    M32(edi + 0xcdc) = keep[0];
}

/* 0x206eaf51 -- scatter buildings over the tile (when 0x206f917c is set,
 * else 0x206fdc37 only): the detail's mask (0x206fdc6d by GLOBAL +0xb60),
 * the program at 0x206fdf22 unless GLOBAL +0x1172 bit 0, the scatter in
 * the map first (GLOBAL +0x11b2 and +0xb34 set: +0xdca up, +0x832 kept),
 * then the scatter. */
static void tile_scatter(void)
{
    tile_eye();
    M16(V(0x206f931c)) = 0xffff;
    if (M16(V(0x206f917c)) == 0) {
        M16(V(0x206fdc37)) = 1;
        return;
    }
    edi = G;
    ebx = M32(edi + 0xb60);
    ebx += ebx;
    SET_AX(M16(V(0x206fdc6f) + ebx));
    M16(V(0x206fdc6d)) = AX;
    edi = G;
    if (!(M16(edi + 0x1172) & 1)) {
        uint32_t keep_pc = M32(V(0x206f9126));

        M32(V(0x206f9126)) = V(0x206fdf22);
        interpret();
        M32(V(0x206f9126)) = keep_pc;
    }
    edi = G;
    if (M16(edi + 0x11b2) != 0 && M16(edi + 0xb34) != 0) {
        uint16_t keep = M16(edi + 0x832);

        M16(edi + 0xdca) += 1;
        tile_scatter_grid();
        edi = G;
        M16(edi + 0xdca) -= 1;
        M16(edi + 0x832) = keep;
    }
    tile_scatter_grid();
}

/* 0x206eabfa / 0x206eac94 -- kinds 0x88 and 0x89 (with 0x206f917c): a lit
 * grid of 4 by 4 cells of 0x40, its texture word and scale from the pair
 * at `at`. */
static void tile_lit(uint32_t at)
{
    if (M16(V(0x206f917c)) != 0) {
        M16(V(0x206fd922)) = 4;
        M16(V(0x206fd924)) = 4;
        M16(V(0x206fd926)) = 0x40;
        M16(V(0x206fd928)) = 0x40;
        M16(V(0x206f91ef)) = 0xff80;
        M16(V(0x206f91f1)) = 0xff80;
        M16(V(0x206fdbf8)) = 0;
        M16(V(0x206fdbfa)) = 0x10;
        SET_AX(M16(at));
        M16(V(0x206fdc14)) = AX;
        SET_AX(-AX + M16(at + 2));
        M16(V(0x206fdc12)) = AX;
        M16(V(0x206fdc0e)) = M16(V(0x206f91e1));
        M16(V(0x206fdc10)) = M16(V(0x206f91e9));
        tile_grid();
    }
    M16(V(0x206fdc37)) = 1;
}

/* Run a built-in program, the counter kept. */
static void tile_program_at(uint32_t program)
{
    uint32_t keep_pc = M32(V(0x206f9126));

    M32(V(0x206f9126)) = program;
    interpret();
    M32(V(0x206f9126)) = keep_pc;
}

/* 0x206eaac3 -- modes 0x11 and 0x55: kinds 0x88, 0x89 lit; else, in view
 * and unless 0x206f917c, the program at 0x206fe47a without a context;
 * then tile_after(). */
static void tile_mode_11(void)
{
    if (M8(V(0x206fdc1c)) == 0x88) {
        tile_lit(V(0x206fde49));
        return;
    }
    if (M8(V(0x206fdc1c)) == 0x89) {
        tile_lit(V(0x206fde4d));
        return;
    }
    if (M16(V(0x206f917c)) == 0 && !tile_out()) {
        uint32_t keep_context = M32(V(0x206f919c));

        M32(V(0x206f919c)) = 0;
        tile_program_at(V(0x206fe47a));
        M32(V(0x206f919c)) = keep_context;
    }
    SET_AL(M8(V(0x206fdc1c)));
    tile_after();
}

/* 0x206eab2b -- mode 0x33, in view and unless 0x206f917c: by the edge
 * flags' low four bits (and 0x10 for kinds 6, 7) a word to 0x206fdce9, and
 * by the four a program. */
static void tile_mode_33(void)
{
    if (M16(V(0x206f917c)) != 0 || tile_out())
        return;
    SET_BL(M8(V(0x206fdc1d)));
    SET_BX(BX & 0xf);
    if (M8(V(0x206fdc1c)) >= 6 && M8(V(0x206fdc1c)) <= 7)
        SET_BX(BX | 0x10);
    ebx = BX;
    M32(V(0x206fdce9)) = M32(V(0x206fdea1) + ebx * 4);
    ebx &= 0xf;
    tile_program_at(M32(V(0x206fde61) + ebx * 4));
}

/* 0x206eab8d -- mode 0x44: as 0x33 by the low two bits (and 4), from
 * 0x206ff4e2 to 0x206fdced and the programs at 0x206ff4d2; then
 * tile_after(). */
static void tile_mode_44(void)
{
    if (M16(V(0x206f917c)) == 0 && !tile_out()) {
        SET_BL(M8(V(0x206fdc1d)));
        SET_BX(BX & 3);
        if (M8(V(0x206fdc1c)) >= 6 && M8(V(0x206fdc1c)) <= 7)
            SET_BX(BX | 4);
        ebx = BX;
        M32(V(0x206fdced)) = M32(V(0x206ff4e2) + ebx * 4);
        SET_BX(BX & 3);
        tile_program_at(M32(V(0x206ff4d2) + ebx * 4));
    }
    SET_AL(M8(V(0x206fdc1c)));
    tile_after();
}

/* 0x206ead2e -- mode 0x22 (with 0x206f917c): with a texture, its names
 * (tile_kind_name); the texture word and scale by the kind's low four
 * bits, or for 0xd and 0xe by the season (GLOBAL +0x248, two on in the
 * south, +0x566 negative; 0xe four more); the height scale by its high
 * four; with a texture the program at 0x206fe4ac; the textured tile.
 * GLOBAL +0xcce cleared, 0x206fdc37 set. */
static void tile_mode_22(void)
{
    if (M16(V(0x206f917c)) != 0) {
        uint16_t kind;

        if (M16(V(0x206fdc31)) != 0) {
            SET_AL(M8(V(0x206fdc1c)));
            tile_kind_name(AL);
        }
        SET_BH(0);
        SET_BL(M8(V(0x206fdc1c)));
        kind = BX;
        SET_BX(BX & 0xf);
        edi = G;
        SET_AX(M16(edi + 0x248));
        if ((int16_t)M16(edi + 0x566) < 0) {
            SET_AL(AL + 2);
            SET_AX(AX & 3);
        }
        if (BX == 0xd || BX == 0xe) {
            if (BX == 0xe)
                SET_AX(AX + 4);
            SET_BX(AX + AX);
            ebx = BX;
            SET_AX(retail_word(V(0x206fde29) + ebx));
            M16(V(0x206fdc14)) = AX;
            SET_AX(-AX + retail_word(V(0x206fde39) + ebx));
            M16(V(0x206fdc12)) = AX;
        } else {
            SET_BX(BX + BX);
            ebx = BX;
            SET_AX(M16(V(0x206fddf5) + ebx));
            M16(V(0x206fdc14)) = AX;
            SET_AX(-AX + M16(V(0x206fde0f) + ebx));
            M16(V(0x206fdc12)) = AX;
        }
        SET_BX(kind >> 4);
        SET_BX(BX + BX);
        ebx = BX;
        SET_AX(retail_word(V(0x206fde51) + ebx));   /* kinds 0x80.. read the pointers after */
        M16(V(0x206fdbfa)) = AX;
        if (M16(V(0x206fdc31)) != 0)
            tile_program_at(V(0x206fe4ac));
        tile_texture_grid();
    }
    edi = G;
    M16(edi + 0xcce) = 0;
    M16(V(0x206fdc37)) = 1;
}

/* 0x206ea8b2 -- 0x3d, a ground tile: GLOBAL +0xca0 cleared, its texture,
 * library and detail switches (+0x39c, +0x11bc, +0x12a4) kept; the
 * operand's eleven words; the detail's step and shift from the first
 * texture origin's magnitude against 0x206fdc4b's five words.  With a
 * mode: the height (less 0x206f91d9's) added to GLOBAL +0x30a's 48 bits,
 * the eye moved (0x206e63ee), then mode 0x22 apart, the corners as table
 * points 0..3 and the mode's drawing. */
static void op_tile(void)
{
    uint32_t r, borrow, carry;

    edi = G;
    M16(edi + 0xca0) = 0;
    M16(V(0x206fdc31)) = M16(edi + 0x39c);
    M16(V(0x206fdc33)) = M16(edi + 0x11bc);
    M16(V(0x206fdc35)) = M16(edi + 0x12a4);
    esi += 2;
    lods16();
    M16(V(0x206fdc1c)) = AX;
    lods16();
    M16(V(0x206fdc1e)) = AX;
    SET_BL(AL);
    lods16();
    M16(V(0x206fdc1f)) = AX;
    lods16();
    M16(V(0x206fdc21)) = AX;
    lods16();
    M16(V(0x206fdc23)) = AX;
    lods16();
    M16(V(0x206fdc25)) = AX;
    lods16();
    M16(V(0x206fdc39)) = AX;
    lods16();
    M16(V(0x206fdc3b)) = AX;
    lods16();
    M16(V(0x206f91e1)) = AX;
    SET_DX(1);
    M16(V(0x206fdc57)) = 0;
    SET_CL(5);
    SET_AX(sar16(AX, CL));
    if (AX & 0x8000)
        SET_AX(~AX);
    edi = V(0x206fdc4b);
    do {
        SET_BP(M16(edi));
        if ((int16_t)AX < (int16_t)BP)
            break;
        edi += 2;
        SET_DX(DX + DX);
        M16(V(0x206fdc57)) += 1;
    } while (edi != V(0x206fdc55));
    M16(V(0x206fdc55)) = DX;
    lods16();
    M16(V(0x206f91e9)) = AX;
    lods16();
    M16(V(0x206fdc27)) = AX;
    M32(V(0x206f9126)) = esi;
    if (BL == 0)
        return;
    r = (uint32_t)M16(V(0x206fdc39)) - M16(V(0x206f91d9));
    SET_AX(r);
    borrow = (r >> 16) & 1;
    r = (uint32_t)M16(V(0x206fdc3b)) - M16(V(0x206f91db)) - borrow;
    SET_CX(r);
    borrow = (r >> 16) & 1;
    SET_DX(0 - borrow);
    edi = G;
    r = (uint32_t)M16(edi + 0x30a) + AX;
    M16(edi + 0x30a) = (uint16_t)r;
    carry = r >> 16;
    r = (uint32_t)M16(edi + 0x30c) + CX + carry;
    M16(edi + 0x30c) = (uint16_t)r;
    carry = r >> 16;
    M16(edi + 0x30e) = (uint16_t)(M16(edi + 0x30e) + DX + carry);
    eye_from_offsets();
    if (M8(V(0x206fdc1e)) == 0x22) {
        tile_mode_22();
        return;
    }
    SET_AL(M8(V(0x206fdc1c)));
    tile_texture();
    M32(V(0x206fdc2d)) = eax;
    M16(V(0x206f91ef)) = (uint16_t)-(M16(V(0x206fdc1f)) >> 1);
    M16(V(0x206f91f1)) = (uint16_t)-(M16(V(0x206fdc23)) >> 1);
    SET_AX(M16(V(0x206f91ef)) + M16(V(0x206fdc1f)));
    SET_BX(0);
    SET_CX(M16(V(0x206f91f1)));
    SET_DI(0);
    (void)table_point((point_words){AX, BX, CX}, DI);
    SET_AX(M16(V(0x206f91ef)) + M16(V(0x206fdc1f)));
    SET_BX(0);
    SET_CX(M16(V(0x206f91f1)) + M16(V(0x206fdc23)));
    SET_DI(1);
    (void)table_point((point_words){AX, BX, CX}, DI);
    SET_AX(M16(V(0x206f91ef)));
    SET_BX(0);
    SET_CX(M16(V(0x206f91f1)) + M16(V(0x206fdc23)));
    SET_DI(2);
    (void)table_point((point_words){AX, BX, CX}, DI);
    SET_AX(M16(V(0x206f91ef)));
    SET_BX(0);
    SET_CX(M16(V(0x206f91f1)));
    SET_DI(3);
    (void)table_point((point_words){AX, BX, CX}, DI);
    switch (M8(V(0x206fdc1e))) {
    case 0x11:
    case 0x55:
        tile_mode_11();
        break;
    case 0x33:
        tile_mode_33();
        break;
    case 0x44:
        tile_mode_44();
        break;
    }
}

/* 0x206eb66b -- 0x7f, scattered buildings alone (as kind 2). */
static void op_scatter(void)
{
    M16(V(0x206fdc1c)) = 2;
    tile_scatter();
    M32(V(0x206f9126)) += 2;
}

/* 0x206eb5dc -- called from built-in programs (0x8c): the view turned by
 * a heading of 0x1536 for WINDOW's cofactors (+0x20), then put back but
 * for the eye, the turn's; GLOBAL +0x3a8 1 (the cofactors are this
 * frame's). */
static void view_turned_cofactors(void)
{
    struct transform_state t;

    transform_push(&t);
    edi = G;
    M32(edi + 0x5ca) = 0;
    M32(edi + 0x5ce) = 0;
    M32(edi + 0x5d2) = 0x1536;
    transform_turn();
    WINDOW_COFACTORS();
    edi = G;
    ebx = M32(edi + 0xcdc);
    ecx = M32(edi + 0xce0);
    edx = M32(edi + 0xce4);
    transform_pop(&t);
    edi = G;
    M32(edi + 0xcdc) = ebx;
    M32(edi + 0xce0) = ecx;
    M32(edi + 0xce4) = edx;
    M16(edi + 0x3a8) = 1;
}

/* ---- CHAIN's callbacks ------------------------------------------------------------- */

/* A CHAIN callback is entered as a service is, (a, b) and ret 8. */

/* ---- the scene: .text+0x38de..+0x4d53, +0x5225..+0x5253, +0xa681..+0xa8a3,
 * +0x1345e..+0x134bd -------------------------------------------------------------- */

/* The scenery round the eye is a program G3D builds from FE's stream
 * (+0x18) into a block from the host (0x206fd821, the one being built;
 * 0x206fd829, the one drawn), a piece a frame (0x206fd77a, the builder's
 * state, through 0x206fd839) or all at once when the eye has moved far.
 * Beside it: the areas program at 0x206fd72a, FE's records of type 0x65
 * (ground heights and their areas) packed into a 'v' model, run to set the
 * ground under the eye. */

#define FE_SCENE(dst, size, got, x) (eax = IMP4(FE, 0x18, dst, size, got, x))
#define FE_NEXT(kind, out, len)     (eax = IMP3(FE, 0x20, kind, out, len))
#define FE_RESET(which)             (eax = IMP1(FE, 0x44, which))
#define FE_LEVEL(level)             (eax = IMP1(FE, 0x48, level))
#define FE_SEARCH(pos, radius, box) (eax = IMP3(FE, 0x54, pos, radius, box))
#define FE_LAT_BAND(p, level)       (eax = IMP2(FE, 0x60, p, level))
#define FE_BAND_LAT(b, level, out)  (eax = IMP3(FE, 0x64, b, level, out))
#define FE_LON_BAND(p, level)       (eax = IMP2(FE, 0x68, p, level))
#define FE_BAND_LON(b, level, out)  (eax = IMP3(FE, 0x6c, b, level, out))
#define H_BUSY(on)                  (eax = IMP1(HOST, 0x50, on))
#define CHAIN_SEND(list, a, b)      (eax = IMP3(CHAIN, 0x20, list, a, b))

static void clear_unloaded_body(const uint32_t *arg);
static void op_texture_name(void);

/* draw_model() as retail's 0x206e15ee is called from inside: ebx, esi,
 * edi and ebp kept. */
static void draw_model_kept(uint32_t model)
{
    uint32_t b = ebx, s = esi, i = edi, p = ebp;

    draw_model(model);
    ebx = b, esi = s, edi = i, ebp = p;
}

/* The longitude from the eye (GLOBAL +0x56a's 48 bits) to `at`'s, its
 * magnitude in one's complement, to 0x206fd809.., and in metres at the
 * eye's latitude (UTIL +0x48) to 0x206fd815.. */
static void scene_lon_distance(uint32_t lo_at, uint32_t hi_at, int from_eye)
{
    uint32_t r, borrow;

    edi = G;
    if (from_eye) {
        eax = M32(edi + 0x56c);
        SET_CX(M16(edi + 0x56a));
        r = (uint32_t)CX - M16(lo_at);
        SET_CX(r);
        borrow = (r >> 16) & 1;
        eax = eax - M32(hi_at) - borrow;
    } else {
        SET_CX(M16(lo_at));
        eax = M32(hi_at);
        r = (uint32_t)CX - M16(edi + 0x56a);
        SET_CX(r);
        borrow = (r >> 16) & 1;
        eax = eax - M32(edi + 0x56c) - borrow;
    }
    if ((int32_t)eax < 0) {
        eax = ~eax;
        SET_CX(~CX);
    }
    M16(V(0x206fd80b)) = CX;
    M32(V(0x206fd80d)) = eax;
    ebx = edi + 0x560;
    UTIL_LON_TO_M(V(0x206fd809), ebx, V(0x206fd815));
}

/* 0x206e4bf2 -- the scene's bands at the level (0x206f919a): latitude and
 * longitude of the search box's edges (GLOBAL +0x3e4..+0x3f0) as bands and
 * back as positions (0x206fd6e8..), widened by 1000 m north and south and by
 * 1000 m of longitude (UTIL +0x40) east and west. */
static void scene_bands(void)
{
    uint32_t r, c;

    edi = G;
    FE_LAT_BAND(edi + 0x3e8, M16(V(0x206f919a)));
    M16(V(0x206fd70a)) = AX;
    FE_BAND_LAT(M16(V(0x206fd70a)), M16(V(0x206f919a)), V(0x206fd6f0));
    FE_LAT_BAND(edi + 0x3e4, M16(V(0x206f919a)));
    M16(V(0x206fd708)) = AX;
    FE_BAND_LAT(M16(V(0x206fd708)), M16(V(0x206f919a)), V(0x206fd6e8));
    FE_LON_BAND(edi + 0x3ec, M16(V(0x206f919a)));
    M16(V(0x206fd70c)) = AX;
    FE_BAND_LON(M16(V(0x206fd70c)), M16(V(0x206f919a)), V(0x206fd6f8));
    FE_LON_BAND(edi + 0x3f0, M16(V(0x206f919a)));
    M16(V(0x206fd70e)) = AX;
    FE_BAND_LON(M16(V(0x206fd70e)), M16(V(0x206f919a)), V(0x206fd700));
    M32(V(0x206fd6ec)) -= 0x3e8;
    M32(V(0x206fd6f4)) += 0x3e8;
    M32(V(0x206fd811)) = 0x3e8;
    ebx = edi + 0x560;
    UTIL_M32_TO_LON(V(0x206fd811), ebx, V(0x206fd815));
    SET_AX(M16(V(0x206fd817)));
    r = (uint32_t)M16(V(0x206fd702)) + AX;
    M16(V(0x206fd702)) = (uint16_t)r;
    c = r >> 16;
    eax = M32(V(0x206fd819));
    M32(V(0x206fd704)) = M32(V(0x206fd704)) + eax + c;
    SET_AX(M16(V(0x206fd817)));
    r = (uint32_t)M16(V(0x206fd6fa)) - AX;
    M16(V(0x206fd6fa)) = (uint16_t)r;
    c = (r >> 16) & 1;
    eax = M32(V(0x206fd819));
    M32(V(0x206fd6fc)) = M32(V(0x206fd6fc)) - eax - c;
}

/* 0x206e4e4a -- the box drawn: its corners' positions (0x206f92fc..) and
 * bands (0x206fd6e0..). */
static void scene_box(void)
{
    M16(V(0x206f92fc)) = M16(V(0x206fd6ea));
    M32(V(0x206f92fe)) = M32(V(0x206fd6ec));
    M16(V(0x206f9304)) = M16(V(0x206fd6f2));
    M32(V(0x206f9306)) = M32(V(0x206fd6f4));
    M16(V(0x206f930c)) = M16(V(0x206fd6fa));
    M32(V(0x206f930e)) = M32(V(0x206fd6fc));
    M16(V(0x206f9314)) = M16(V(0x206fd702));
    eax = M32(V(0x206fd704));
    M32(V(0x206f9316)) = eax;
    M16(V(0x206fd6e0)) = M16(V(0x206fd708));
    M16(V(0x206fd6e2)) = M16(V(0x206fd70a));
    M16(V(0x206fd6e4)) = M16(V(0x206fd70c));
    SET_AX(M16(V(0x206fd70e)));
    M16(V(0x206fd6e6)) = AX;
}

/* 0x206e4ed3 -- the areas program (0x206fd72a): the eye's position kept
 * (0x206fd79f..), a search box of 0x206fd760 round it for FE (+0x54, also
 * as the box at GLOBAL +0x3e4), then every record FE has there (+0x20) of
 * type 0x65 appended after its 14-byte header while it fits in 0xff8 bytes;
 * a return, and 'v' first. */
static void scene_areas(void)
{
    if (M32(V(0x206fd72a)) == 0)
        return;
    edi = G;
    M16(V(0x206fd79f)) = M16(edi + 0x562);
    M32(V(0x206fd7a1)) = M32(edi + 0x564);
    M16(V(0x206fd7a7)) = M16(edi + 0x56a);
    M32(V(0x206fd7a9)) = M32(edi + 0x56c);
    ebx = edi + 0x560;
    ecx = edi + 0x3f4;
    FE_SEARCH(ebx, M32(V(0x206fd760)), ecx);
    M32(edi + 0x3e4) = M32(edi + 0x3f4);
    M32(edi + 0x3e8) = M32(edi + 0x3f8);
    M32(edi + 0x3ec) = M32(edi + 0x3fc);
    eax = M32(edi + 0x400);
    M32(edi + 0x3f0) = eax;
    SET_AX(0);
    edi = M32(V(0x206fd72a)) + 2;
    for (;;) {
        uint32_t keep = edi, i;

        FE_NEXT(AX, V(0x206fd851), V(0x206fd855));
        {
            uint32_t found = eax;

            eax = M32(V(0x206fd855));
            esi = M32(V(0x206fd851));
            edi = keep;
            if (found == 0)
                break;
        }
        if (M8(esi) == 0x65) {
            eax -= 0xe;
            esi += 0xe;
            ebx = eax + edi - M32(V(0x206fd72a));
            if (ebx < 0xff8) {
                for (i = 0; i < eax; i++)
                    M8(edi + i) = M8(esi + i);
                edi += eax;
                esi += eax;
                ecx = 0;
            }
        }
        SET_AX(1);
    }
    SET_AX(0x22);
    M16(edi) = AX;
    edi += 2;
    edi = M32(V(0x206fd72a));
    SET_AX(0x76);
    M16(edi) = AX;
    edi += 2;
}

/* 0x206e5596 / 0x206e562e -- the builder's state put back from / kept at
 * 0x206fd7d9..: the boxes (GLOBAL +0x3e4..+0x400), the write pointer, the
 * stream's size, the level, 0x206f91a1 and GLOBAL +0x3e0. */
static void scene_resume(void)
{
    uint32_t i;

    edi = G;
    for (i = 0; i < 8; i++)
        M32(edi + 0x3e4 + 4 * i) = M32(V(0x206fd7d9) + 4 * i);
    M32(V(0x206fd825)) = M32(V(0x206fd7f9));
    eax = M32(V(0x206fd7fd));
    M32(V(0x206fd82d)) = eax;
    M16(V(0x206f919a)) = M16(V(0x206fd801));
    M16(V(0x206f91a1)) = M16(V(0x206fd803));
    SET_AX(M16(V(0x206fd805)));
    M16(edi + 0x3e0) = AX;
}

static void scene_pause(void)
{
    uint32_t i;

    edi = G;
    for (i = 0; i < 8; i++)
        M32(V(0x206fd7d9) + 4 * i) = M32(edi + 0x3e4 + 4 * i);
    M32(V(0x206fd7f9)) = M32(V(0x206fd825));
    eax = M32(V(0x206fd82d));
    M32(V(0x206fd7fd)) = eax;
    M16(V(0x206fd801)) = M16(V(0x206f919a));
    M16(V(0x206fd803)) = M16(V(0x206f91a1));
    SET_AX(M16(edi + 0x3e0));
    M16(V(0x206fd805)) = AX;
}

/* 0x206e56c6 -- the near part: kind 9, search boxes of 0x206fd758 (GLOBAL
 * +0x3f4) and 0x206fd75c (+0x3e4) round the eye, the level (FE +0x48). */
static void scene_near(void)
{
    edi = G;
    M16(edi + 0x3e0) = 9;
    FE_SEARCH(edi + 0x560, M32(V(0x206fd758)), edi + 0x3f4);
    FE_SEARCH(edi + 0x560, M32(V(0x206fd75c)), edi + 0x3e4);
    FE_LEVEL(M16(V(0x206f919a)));
}

/* 0x206e576e -- the far part: the eye's position kept (0x206fd712..), kind
 * 5, a box of 0x206fd754, and the level by the latitude's magnitude past
 * that and 8 against the five edges at 0x206fd764 (13 down to 8). */
static void scene_far(void)
{
    edi = G;
    M32(V(0x206fd714)) = M32(edi + 0x564);
    M16(V(0x206fd712)) = M16(edi + 0x562);
    M32(V(0x206fd71c)) = M32(edi + 0x56c);
    M16(V(0x206fd71a)) = M16(edi + 0x56a);
    FE_SEARCH(edi + 0x560, M32(V(0x206fd754)), edi + 0x3e4);
    M16(edi + 0x3e0) = 5;
    eax = M32(edi + 0x564);
    if ((int32_t)eax < 0)
        eax = (uint32_t)-(int32_t)eax;
    eax -= M32(V(0x206fd754));
    eax -= 8;
    SET_CL(0xd);
    ebx = V(0x206fd764);
    do {
        edx = eax - M32(ebx);
        if ((int32_t)edx < 0)
            break;
        ebx += 4;
        SET_CL(CL - 1);
    } while (CL != 8);
    M8(V(0x206f919a)) = CL;
    FE_LEVEL(M16(V(0x206f919a)));
}

/* 0x206e5842 -- a block for the scene (0x206fd81d bytes) from the host, a
 * 'v' and the far part. */
static void scene_alloc(void)
{
    H_ALLOC(2, M32(V(0x206fd81d)), V(0x206fd821), 1);
    esi = M32(V(0x206fd821));
    M32(V(0x206fd825)) = esi;
    M16(esi) = 0x76;
    M32(V(0x206fd825)) += 2;
    scene_far();
}

/* 0x206e5894 -- the room left in the block, less 16 (negative: full). */
static int32_t scene_room(void)
{
    eax = M32(V(0x206fd821)) + M32(V(0x206fd81d)) - M32(V(0x206fd825)) - 0x10;
    return (int32_t)eax;
}

/* 0x206e58a9 -- FE's stream into the room (eax): positive while it gave
 * a piece (its size at 0x206fd831). */
static int32_t scene_stream(void)
{
    M32(V(0x206fd82d)) = eax;
    FE_SCENE(M32(V(0x206fd825)), M32(V(0x206fd82d)), V(0x206fd831), V(0x206fd835));
    return (int32_t)eax;
}

/* 0x206e58e9 -- the far part closed: 0x48 0 (a level jump to nothing), the
 * bands. */
static void scene_far_end(void)
{
    eax = M32(V(0x206fd825));
    M16(eax) = 0x48;
    M16(eax + 2) = 0;
    M32(V(0x206fd825)) += 4;
    scene_bands();
}

/* 0x206e5906 -- the near part's next piece, behind a 0x8d (its operand
 * filled after, 0x206e5d44). */
static int32_t scene_stream_near(void)
{
    M32(V(0x206fd82d)) = eax;
    esi = M32(V(0x206fd825));
    M16(esi) = 0x8d;
    M32(esi + 2) = 0;
    M32(V(0x206fd825)) += 6;
    FE_SCENE(M32(V(0x206fd825)), M32(V(0x206fd82d)), V(0x206fd831), V(0x206fd835));
    return (int32_t)eax;
}

/* 0x206e594b -- a near piece taken: the 0x8d's operand from FE's other
 * answer (0x206fd835); none, and the 0x8d goes; an odd size padded with a
 * three-byte 0x86. */
static void scene_take_near(void)
{
    esi = M32(V(0x206fd825));
    eax = M32(V(0x206fd835));
    M32(esi - 4) = eax;
    eax = M32(V(0x206fd831));
    M32(V(0x206fd825)) += eax;
    if (eax == 0) {
        M32(V(0x206fd825)) -= 6;
    } else if (eax & 1) {
        eax = M32(V(0x206fd825));
        M32(V(0x206fd825)) += 3;
        M16(eax) = 0x86;
        M8(eax + 2) = 0;
    }
}

/* 0x206e5986 -- the new scene in: the old block freed, GLOBAL +0x1164 and
 * +0x1169 cleared, the new one to 0x206fd829, the box. */
static void scene_swap(void)
{
    if (M32(V(0x206fd829)) != 0)
        H_FREE(V(0x206fd829));
    eax = G;
    M32(eax + 0x1164) = 0;
    M8(eax + 0x1169) = 0;
    eax = M32(V(0x206fd821));
    M32(V(0x206fd829)) = eax;
    M32(V(0x206fd821)) = 0;
    M32(V(0x206fd825)) = 0;
    scene_box();
}

/* 0x206e59f3 -- the whole scene at once: the far part streamed while it
 * comes, its end (0x206fd726), the near part, a return, the areas, in. */
static void scene_build(void)
{
    scene_alloc();
    while (scene_room() >= 0 && scene_stream() > 0)
        M32(V(0x206fd825)) += M32(V(0x206fd831));
    ebx = M32(V(0x206fd825));
    M32(V(0x206fd726)) = ebx;
    scene_far_end();
    scene_near();
    while (scene_room() >= 0 && scene_stream_near() > 0)
        scene_take_near();
    eax = M32(V(0x206fd825));
    M16(eax) = 0x22;
    scene_areas();
    scene_swap();
}

/* 0x206e5c77 -- a scene being built dropped: FE reset, the block freed. */
static void scene_abort(void)
{
    FE_RESET(0);
    M32(V(0x206fd77a)) = 0;
    H_FREE(V(0x206fd821));
    M32(V(0x206fd825)) = 0;
}

/* 0x206e4b12 -- rebuilt at once while the scene is on (GLOBAL +0x390 2),
 * the busy cursor up: the unloaded textures' flags cleared (+0x58), the
 * view's number kept (0x206fd782), the ground's easing reset. */
static void scene_rebuild(void)
{
    edi = G;
    if (M32(edi + 0x390) != 2)
        return;
    H_BUSY(1);
    clear_unloaded_body(0);
    edi = G;
    SET_AX(M16(edi + 0x424));
    M16(V(0x206fd782)) = AX;
    M32(V(0x206fd74c)) = 0xffffffffu;
    scene_build();
    edi = G;
    M8(edi + 0x444) &= 0xf3;
    H_BUSY(0);
}

/* 0x206e4a36 -- whether the scene must change: none yet, rebuild; one
 * being built, dropped and rebuilt; the view changed or no area under the
 * eye, rebuild; else, the eye far enough from where it was built (its
 * latitude difference or'd with the longitude's in metres, against
 * 0x206fd758), built a piece a frame from state 1. */
static void scene_check(void)
{
    edi = G;
    if (M32(V(0x206fd829)) == 0) {
        scene_rebuild();
        return;
    }
    if (M32(V(0x206fd77a)) != 0) {
        scene_abort();
        scene_rebuild();
        return;
    }
    SET_AX(M16(edi + 0x424));
    if (AX != M16(V(0x206fd782)) || M16(V(0x206fd736)) == 0) {
        scene_rebuild();
        return;
    }
    scene_lon_distance(V(0x206fd71a), V(0x206fd71c), 1);
    ebx = M32(edi + 0x564) - M32(V(0x206fd714));
    if ((int32_t)ebx < 0)
        ebx = (uint32_t)-(int32_t)ebx;
    ebx |= M32(V(0x206fd819));
    if (ebx >= M32(V(0x206fd758))) {
        scene_rebuild();
        return;
    }
    M16(V(0x206f9176)) = 0xf;
    M32(V(0x206fd77a)) = 1;
}

/* 0x206e49de -- the areas block (0x1000 bytes) on first use, and the check
 * once (0x206f9174). */
static void scene_once(void)
{
    if (M32(V(0x206fd72a)) == 0) {
        H_ALLOC(2, 0x1000, V(0x206fd72a), 1);
        M8(V(0x206f9174)) = 0;
    }
    if (M8(V(0x206f9174)) == 0) {
        scene_check();
        M8(V(0x206f9174)) += 1;
    }
}

/* 0x206e5b73 .. 0x206e5c58 -- the builder's states: 1 a block and the far
 * part's start; 2 the far part, 0x206f9176 pieces a frame; 3 the near
 * part's start; 4 the near part, as many; 5 in. */
static void scene_state_1(void)
{
    edi = G;
    SET_AX(M16(edi + 0x424));
    M16(V(0x206fd782)) = AX;
    scene_alloc();
    M32(V(0x206fd77a)) = 2;
    scene_pause();
}

static void scene_state_2(void)
{
    int16_t n;

    scene_resume();
    n = (int16_t)M16(V(0x206f9176));
    for (;;) {
        if (scene_room() < 0 || scene_stream() <= 0)
            break;
        M32(V(0x206fd825)) += M32(V(0x206fd831));
        SET_CX(--n);
        if (!(n > 0)) {
            scene_pause();
            return;
        }
    }
    SET_CX(n);
    ebx = M32(V(0x206fd825));
    M32(V(0x206fd77e)) = ebx;
    scene_far_end();
    M32(V(0x206fd77a)) = 3;
    scene_pause();
}

static void scene_state_3(void)
{
    scene_resume();
    scene_near();
    M32(V(0x206fd77a)) = 4;
    scene_pause();
}

static void scene_state_4(void)
{
    int16_t n;

    scene_resume();
    n = (int16_t)M16(V(0x206f9176));
    for (;;) {
        if (scene_room() < 0 || scene_stream_near() <= 0)
            break;
        scene_take_near();
        SET_CX(--n);
        if (!(n > 0)) {
            scene_pause();
            return;
        }
    }
    SET_CX(n);
    eax = M32(V(0x206fd825));
    M16(eax) = 0x22;
    scene_areas();
    M32(V(0x206fd77a)) = 5;
}

static void scene_state_5(void)
{
    scene_resume();
    eax = M32(V(0x206fd77e));
    M32(V(0x206fd726)) = eax;
    M32(V(0x206fd77a)) = 0;
    scene_swap();
}

/* 0x206e5ae7 -- a frame's step: GLOBAL +0x444 bit 2 rebuilds at once (a
 * build in progress dropped); bit 3 (dropping one too) or bit 5 counts
 * 0x206f91a0 down, clears bit 3 and checks; else a build in progress is
 * dropped once the scene is off, or goes on a state (0x206fd839). */
static void scene_step(void)
{
    edi = G;
    if (M16(edi + 0x444) & 4) {
        if (M32(V(0x206fd77a)) != 0)
            scene_abort();
        scene_rebuild();
        return;
    }
    if ((M16(edi + 0x444) & 8) || (M16(edi + 0x444) & 0x20)) {
        if ((M16(edi + 0x444) & 8) && M32(V(0x206fd77a)) != 0)
            scene_abort();
        M8(V(0x206f91a0)) -= 1;
        M16(edi + 0x444) &= 0xfff7;
        scene_check();
        return;
    }
    ebx = M32(V(0x206fd77a));
    if (ebx != 0) {
        edi = G;
        if (M32(edi + 0x390) != 2) {
            scene_abort();
            return;
        }
    }
    if (ebx > 6)
        return;
    routine(M32(V(0x206fd839) + ebx * 4))();
}

/* 0x206e504f -- the ground under the eye, while it is within 0x10000 of
 * where the scene was built (each way; their squares' sum under 0x2ebae40,
 * or 0x4d3f640 with a build in progress -- else the scene checked): the
 * pieces a frame by the distance (15, 25, 50 or 0x7d00); with GLOBAL
 * +0x444 bit 3 none of the areas.  Each area in the scene (0x44-byte
 * records from 0x206fd829 + 2 to 0x206fd726) whose ellipse (scale +0x14,
 * half sizes +0x34, +0x30 about +0x1a, +0x1e) takes in the eye gives the
 * ground height (+0x38, +0x3a: eased in unless 0x206fd74c is negative)
 * and, for kind 0xf0.., clears GLOBAL +0x11ec; the first one ends the
 * search.  Then the areas program run with the eye at the reference and
 * the identity matrix, GLOBAL +0x20 from the area's height (the dword at
 * 0x206fd731, its low byte the word below). */
static void scene_ground(void)
{
    uint32_t far_;

    scene_once();
    edi = G;
    eax = M32(edi + 0x564) - M32(V(0x206fd714));
    cdq();
    eax = (eax ^ edx) - edx;
    if ((int32_t)eax > 0x10000)
        goto check;
    far_ = eax;
    scene_lon_distance(V(0x206fd71a), V(0x206fd71c), 1);
    eax = far_;
    if ((int32_t)M32(V(0x206fd819)) > 0x10000)
        goto check;
    {
        uint64_t a = (uint64_t)eax * eax, b;

        ecx = (uint32_t)a;
        b = (uint64_t)M32(V(0x206fd819)) * M32(V(0x206fd819));
        edx = (uint32_t)(b >> 32);
        eax = (uint32_t)b + ecx;
        if (eax < ecx)
            goto check;
        edx = M32(V(0x206fd77a)) == 0 ? 0x2ebae40 : 0x4d3f640;
        if (eax > edx)
            goto check;
        SET_DX(0x7d00);
        if (eax <= 0x2ebae40) {
            SET_DX(0x32);
            if (eax <= 0x17d7840) {
                SET_DX(0x19);
                if (eax <= 0x895440)
                    SET_DX(0xf);
            }
        }
        M16(V(0x206f9176)) = DX;
    }
    edi = G;
    if (M8(edi + 0x444) & 8) {
        M16(V(0x206fd736)) = 0;
        goto check;
    }
    M16(V(0x206fd736)) = 0;
    M32(V(0x206fd750)) = M32(V(0x206fd829)) + 2;
    for (;;) {
        uint64_t q;

        esi = M32(V(0x206fd750));
        if (esi >= M32(V(0x206fd726)))
            break;
        edi = G;
        eax = M32(edi + 0x564) - M32(esi + 0x1a);
        cdq();
        eax = (eax ^ edx) - edx;
        q = (uint64_t)eax * M32(esi + 0x14);
        edx = (uint32_t)(q >> 32);
        eax = (uint32_t)(q >> 16);
        ebx = M32(esi + 0x34) >> 1;
        eax -= ebx;
        if ((int32_t)eax >= 0)
            goto next;
        {
            uint32_t keep = esi;

            scene_lon_distance(esi + 0x1e, esi + 0x20, 0);
            esi = keep;
        }
        edx = M32(V(0x206fd819));
        q = (uint64_t)M32(esi + 0x14) * edx;
        edx = (uint32_t)(q >> 32);
        eax = (uint32_t)(q >> 16);
        ebx = M32(esi + 0x30) >> 1;
        eax -= ebx;
        if ((int32_t)eax >= 0)
            goto next;
        SET_AX(M16(esi + 0x38));
        M16(V(0x206fd730)) = AX;
        M16(V(0x206fd73a)) = AX;
        eax = (uint32_t)(int32_t)(int16_t)M16(esi + 0x3a);
        M32(V(0x206fd732)) = eax;
        M32(V(0x206fd73c)) = eax;
        if ((int32_t)M32(V(0x206fd74c)) < 0) {
            SET_AX(M16(V(0x206fd73a)));
            M16(V(0x206f91d9)) = AX;
            eax = M32(V(0x206fd73c));
            M32(V(0x206f91db)) = eax;
            M32(V(0x206fd74c)) = 0;
        }
        SET_AX(M16(esi + 0x2e));
        if (AH == 0xf0) {
            edi = G;
            M8(edi + 0x11ec) = 0;
            M16(V(0x206fd724)) = 1;
        }
        M16(V(0x206fd736)) += 1;
        break;
next:
        M32(V(0x206fd750)) += 0x44;
    }
    if (M16(V(0x206fd736)) == 0)
        M16(V(0x206fd736)) += 1;
    M32(V(0x206fd720)) = M32(V(0x206fd732));
    edi = G;
    M16(edi + 0x5b2) = M16(edi + 0x562);
    M32(edi + 0x5b4) = M32(edi + 0x564);
    M16(edi + 0x5ba) = M16(edi + 0x56a);
    M32(edi + 0x5bc) = M32(edi + 0x56c);
    M16(edi + 0x5c2) = M16(edi + 0x572);
    M32(edi + 0x5c4) = M32(edi + 0x574);
    M16(edi + 0xce8) = 0x7fff;
    M16(edi + 0xcea) = 0;
    M16(edi + 0xcec) = 0;
    M16(edi + 0xcee) = 0;
    M16(edi + 0xcf0) = 0x7fff;
    M16(edi + 0xcf2) = 0;
    M16(edi + 0xcf4) = 0;
    M16(edi + 0xcf6) = 0;
    M16(edi + 0xcf8) = 0x7fff;
    draw_model_kept(M32(V(0x206fd72a)));
    eax = M32(V(0x206fd720));
    M32(V(0x206fd732)) = eax;
    eax = M32(V(0x206fd731));
    edx = eax;
    { uint32_t t = M32(edi + 0x20); M32(edi + 0x20) = edx; edx = t; }
    return;
check:
    scene_check();
}

/* 0x206e5008 -- with 0x206fd778 counting down, the ground at once (its
 * height put in without easing); else while the scene is on. */
static void scene_ground_step(void)
{
    if (M16(V(0x206fd778)) != 0) {
        M16(V(0x206fd778)) -= 1;
        scene_ground();
        SET_AX(M16(V(0x206fd73a)));
        M16(V(0x206f91d9)) = AX;
        eax = M32(V(0x206fd73c));
        M32(V(0x206f91db)) = eax;
        M32(V(0x206fd74c)) = 0;
        return;
    }
    edi = G;
    if (M32(edi + 0x390) == 2)
        scene_ground();
}

/* 0x206e6225 -- the second queue (0x206fd880, what 0x75 queued) drawn
 * whole and emptied, in the first's place meanwhile. */
static void draw_second_queue(void)
{
    uint32_t keep = M32(V(0x206fd87c));

    eax = M32(V(0x206fd880));
    M32(V(0x206fd87c)) = eax;
    if (eax != 0) {
        queue_draw(0x7fffffff, 0x80000001, 1);
        eax = M32(V(0x206fd87c));
        M32(V(0x206fd880)) = eax;
        queue_alloc();
    }
    M32(V(0x206fd87c)) = keep;
}

/* 0x206f445e -- the programs 0x74 and 0x8b kept in the 64 lists
 * (0x20710360: each a count, then 12-byte entries of program, context and
 * variable context at +0x18) run and the lists emptied. */
static void drain_lists(void)
{
    int32_t n;

    ecx = 0x40;
    esi = 0;
    for (n = 0x40; n > 0; n--) {
        uint32_t keep_esi = esi;

        ecx = 0;
        { uint32_t t = M32(V(0x20710360) + esi); M32(V(0x20710360) + esi) = ecx; ecx = t; }
        if (ecx != 0) {
            esi = M32(V(0x20710378) + esi);
            do {
                uint32_t c = ecx, s = esi;

                eax = M32(esi + 4);
                M32(V(0x206f919c)) = eax;
                eax = M32(esi);
                M32(V(0x206f9126)) = eax;
                eax = M32(esi + 8);
                M32(V(0x206f91b7)) = eax;
                interpret();
                esi = s, ecx = c;
                esi += 0xc;
            } while (--ecx != 0);
        }
        esi = keep_esi + 0x1c;
    }
    for (esi = 0; esi < 0x40 * 0x1c; esi += 0x1c)
        M32(V(0x20710360) + esi) = 0;
    ecx = 0;
}

/* 0x206e5a57 -- the frame's scene drawn: the scene program (no contexts),
 * then the second queue, CHAIN list 0xf told (0, 0), then the kept
 * programs; the drawing state cleared between. */
static void scene_draw(void)
{
    M32(V(0x206f919c)) = 0;
    M32(V(0x206f91b7)) = 0;
    draw_model_kept(M32(V(0x206fd829)));
    edi = G;
    M16(edi + 0xc90) = 0;
    M8(V(0x206f9125)) = 0;
    M16(V(0x206f90f4)) = 0;
    draw_second_queue();
    CHAIN_SEND(0xf, 0, 0);
    edi = G;
    M16(edi + 0xc90) = 0;
    M8(V(0x206f9125)) = 0;
    M16(V(0x206f90f4)) = 0;
    drain_lists();
}

/* 0x206eb838 -- a ground texture's program by its word (eax; kind 0x22..
 * keeps the low nibble): 0 0x206fe514, 9 0x206fe70e, 7 0x206fe6b2; others
 * by GLOBAL +0xcd2 and the eye's height over the word at GLOBAL +0x21. */
static void tile_texture_program(void)
{
    ebx = eax >> 16;
    if (BL == 0x22)
        SET_AL(AL & 0xf);
    if (AL == 0) {
        eax = V(0x206fe514);
        return;
    }
    if (AL == 9) {
        eax = V(0x206fe70e);
        return;
    }
    if (AL == 7) {
        eax = V(0x206fe6b2);
        return;
    }
    edi = G;
    if (M16(edi + 0xcd2) == 0) {
        eax = V(0x206fea4c);
        return;
    }
    SET_CX(M16(edi + 0x5c4) - M16(edi + 0x21));
    eax = (int16_t)CX > 0x17d4 ? V(0x206fe628) : V(0x206fe7f8);
}

/* 0x206eb681 -- the ground tiles' frame: their switches kept, the four
 * texture programs (GLOBAL +0x414.. through tile_texture_program, or all
 * 0x206fe472 with +0xdce 1), the box's corners and the ground height into
 * the built-in program at 0x206fe108, which is drawn. */
static void tile_frame(void)
{
    uint32_t i;
    static const uint32_t to[4][2] = { { 0x206fdc7b, 0x206fdc93 }, { 0x206fdcab, 0x206fdcc3 },
                                      { 0x206fdc83, 0x206fdccb }, { 0x206fdc9b, 0x206fdcb3 } };

    edi = G;
    M16(V(0x206fdc31)) = M16(edi + 0x39c);
    M16(V(0x206fdc33)) = M16(edi + 0x11bc);
    M16(V(0x206fdc35)) = M16(edi + 0x12a4);
    if (M16(edi + 0xdce) == 1) {
        eax = V(0x206fe472);
        for (i = 0; i < 4; i++)
            M32(V(0x206fdcd9) + 4 * i) = eax;
    } else {
        M16(V(0x206fdc1f)) = 0x7000;
        M16(V(0x206fdc23)) = 0x7000;
        for (i = 0; i < 4; i++) {
            eax = M32(edi + 0x414 + 4 * i);
            tile_texture_program();
            edi = G;
            M32(V(0x206fdcd9) + 4 * i) = eax;
        }
    }
    for (i = 0; i < 4; i++) {
        SET_AX(M16(V(0x206f92fc) + 8 * i));
        M16(V(to[i][0])) = AX;
        eax = M32(V(0x206f92fe) + 8 * i);
        M32(V(to[i][0]) + 2) = eax;
        SET_AX(M16(V(0x206f92fc) + 8 * i));
        M16(V(to[i][1])) = AX;
        eax = M32(V(0x206f92fe) + 8 * i);
        M32(V(to[i][1]) + 2) = eax;
    }
    {
        static const uint32_t ground[4] = { 0x206fdc8b, 0x206fdca3, 0x206fdcbb, 0x206fdcd3 };

        for (i = 0; i < 4; i++) {
            SET_AX(M16(V(0x206f91d9)));
            M16(V(ground[i])) = AX;
            eax = M32(V(0x206f91db));
            M32(V(ground[i]) + 2) = eax;
        }
    }
    draw_model_kept(V(0x206fe108));
}

/* 0x206e48de -- list 0x10, the frame's scene: GLOBAL +0x394 1 when the
 * scene is on (+0x390 2) and not +0xdce; then the tiles' frame, +0x11ec 1
 * with the view's +0x14 0 or 1, the scene kept up, GLOBAL +0x20 to the
 * reference's height (0x206f916a, 48 bits), the scene drawn.  Off, the
 * areas block freed.  0x206fd724 clears +0x11ec. */
SERVICE(cb_206e48de, 8);
static void cb_206e48de_body(const uint32_t *arg)
{
    (void)arg;
    edi = G;
    M32(edi + 0x394) = 0;
    if (M32(edi + 0x390) == 2) {
        if (M16(edi + 0xdce) == 0)
            M32(edi + 0x394) = 1;
        tile_frame();
        edi = G;
        if (M16(edi + 0xdce) == 0) {
            eax = M32(edi + 0x1198);
            if (M32(eax + 0x14) == 0 || M32(eax + 0x14) == 1)
                M8(edi + 0x11ec) = 1;
        }
        scene_once();
        edi = G;
        eax = M32(edi + 0x20);
        cdq();
        edx = (edx << 24) | (eax >> 8);
        eax <<= 8;
        M32(V(0x206f916c)) = edx;
        M16(V(0x206f916a)) = AX;
        scene_draw();
    } else {
        eax = M32(edi + 0x20);
        cdq();
        edx = (edx << 24) | (eax >> 8);
        eax <<= 8;
        M32(V(0x206f916c)) = edx;
        M16(V(0x206f916a)) = AX;
        if (M32(V(0x206fd72a)) != 0) {
            H_FREE(V(0x206fd72a));
            M32(V(0x206fd72a)) = 0;
        }
    }
    edi = G;
    if (M16(V(0x206fd724)) != 0)
        M8(edi + 0x11ec) = 0;
}

/* 0x206e4b99 -- list 1, the frame's step: the builder, the fast routines'
 * threshold by GLOBAL +0xcb4 (0x206fd784), the ground; every other frame
 * (0x206f91b5 halved to 0) the texture by name at 0x206fd78e. */
SERVICE(cb_206e4b99, 8);
static void cb_206e4b99_body(const uint32_t *arg)
{
    (void)arg;
    scene_step();
    edi = G;
    ebx = M16(edi + 0xcb4);
    if (ebx > 2)
        ebx = 0;
    eax = M32(V(0x206fd784) + ebx * 4);
    M32(V(0x206f9178)) = eax;
    M16(V(0x206fd724)) = 0;
    scene_ground_step();
    M16(V(0x206f91b5)) >>= 1;
    if (M16(V(0x206f91b5)) == 0) {
        esi = V(0x206fd78e);
        op_texture_name();
    }
}

/* 0x206e5500 -- list 5, once a frame: the ground's height (0x206f91d9,
 * the dword at 0x206f91db) eased to a new one (0x206fd73a, 0x206fd73c) in
 * 30 steps: a change sets the step ((new - now) / 30) and the count; each
 * frame after adds a step; the last puts the new one in exactly. */
SERVICE(cb_206e5500, 8);
static void cb_206e5500_body(const uint32_t *arg)
{
    eax = arg[0];
    eax = arg[1];
    eax = M32(V(0x206fd73c));
    if (eax != M32(V(0x206fd744))) {
        M32(V(0x206fd744)) = eax;
        eax -= M32(V(0x206f91db));
        cdq();
        ebx = 0x1e;
        idiv32(ebx);
        M32(V(0x206fd748)) = eax;
        M32(V(0x206fd74c)) = 0x1e;
        return;
    }
    if (M32(V(0x206fd74c)) == 0) {
        SET_AX(M16(V(0x206fd73a)));
        M16(V(0x206f91d9)) = AX;
        eax = M32(V(0x206fd73c));
        M32(V(0x206f91db)) = eax;
        M32(V(0x206fd74c)) = 0;
        return;
    }
    if ((int32_t)M32(V(0x206fd74c)) < 0)
        return;
    eax = M32(V(0x206fd748));
    M32(V(0x206f91db)) += eax;
    M32(V(0x206fd74c)) -= 1;
}

/* 0x206f01dc -- list 1, once a frame: the textures aged.  The slot in use,
 * unloaded and not flagged, with the lowest age, loaded, again and again
 * while that succeeds and 0x206ff8aa holds (the count of three at
 * 0x206ff8c4 only calls 0x206f0342, a bare ret, when it runs out, and
 * goes on); a load that fails flags its slot, so the branch that would
 * give it the oldest loaded slot's texture is not reached from here.  Then every slot in use ages by 200
 * (flags bit 1 cleared with 0x206f91a0), and one that passes 0xffff is
 * freed outright -- not while the window is drawn (0x206ff8ac, list 9).
 * GLOBAL +0xcb8 taken: set, 0x206ff8aa is 7; it halves each frame. */
static void age_textures(void)
{
    M16(V(0x206ff8c4)) = 3;
    for (;;) {
        esi = M32(V(0x206ff8b4));
        ebx = esi + 6;
        ecx = M16(esi);
        SET_AX(0xffff);
        edx = 0;
        do {
            if (M8(ebx) != 0 && M32(ebx + 0x14) == 0 && !(M8(ebx + 0xd) & 2) &&
                AX > M16(ebx + 0x12)) {
                SET_AX(M16(ebx + 0x12));
                edx = ebx;
            }
            ebx += M32(V(0x206ff8b0));
        } while (--ecx != 0);
        if (edx == 0)
            break;
        ebx = edx;
        if (!texture_reload()) {
            if (M16(V(0x206ff8aa)) == 0)
                break;
            M16(V(0x206ff8c4)) -= 1;
            continue;
        }
        if (M8(ebx + 0xd) & 2)
            continue;
        edi = M32(V(0x206ff8b4));
        esi = edi + 6;
        ecx = M16(edi);
        SET_AX(M16(ebx + 0x12));
        edx = 0;
        do {
            if (M8(esi) != 0 && M32(esi + 0x14) != 0 && AX < M16(esi + 0x12)) {
                SET_AX(M16(esi + 0x12));
                edx = esi;
            }
            esi += M32(V(0x206ff8b0));
        } while (--ecx != 0);
        if (edx == 0)
            break;
        esi = edx;
        eax = 0;
        M8(esi + 0xd) = AL;
        { uint32_t t = M32(esi + 0x14); M32(esi + 0x14) = eax; eax = t; }
        M32(ebx + 0x14) = eax;
        texture_reload();
        break;
    }
    edi = M32(V(0x206ff8b4));
    ebx = edi + 6;
    ecx = M16(edi);
    do {
        if (M8(ebx) != 0) {
            uint32_t age;

            if (M8(V(0x206f91a0)) != 0)
                M8(ebx + 0xd) &= 0xfd;
            age = (uint32_t)M16(ebx + 0x12) + 0xc8;
            M16(ebx + 0x12) = (uint16_t)age;
            if (age > 0xffff) {
                M16(ebx + 0x12) = 0xffff;
                if (M32(V(0x206ff8ac)) == 0) {
                    uint32_t keep_ebx = ebx, keep_ecx = ecx;

                    eax = 0;
                    M8(ebx) = AL;
                    M8(ebx + 0xd) = AL;
                    { uint32_t t = M32(ebx + 0x14); M32(ebx + 0x14) = eax; eax = t; }
                    HG2D_UNLOAD(eax);
                    ecx = keep_ecx, ebx = keep_ebx;
                }
            }
        }
        ebx += M32(V(0x206ff8b0));
    } while (--ecx != 0);
    eax = 0;
    M8(V(0x206f91a0)) = AL;
    edi = G;
    { uint16_t t = M16(edi + 0xcb8); M16(edi + 0xcb8) = AX; SET_AX(t); }
    if (AX != 0)
        M16(V(0x206ff8aa)) = 7;
    M16(V(0x206ff8aa)) >>= 1;
}

SERVICE(cb_206f01dc, 8);
static void cb_206f01dc_body(const uint32_t *arg)
{
    (void)arg;
    age_textures();
}

/* 0x206f01b0 -- list 9: the same with 0x206ff8ac set, so nothing is freed
 * outright. */
SERVICE(cb_206f01b0, 8);
static void cb_206f01b0_body(const uint32_t *arg)
{
    (void)arg;
    M32(V(0x206ff8ac)) = 1;
    age_textures();
    M32(V(0x206ff8ac)) = 0;
}

static void release_textures(void);

/* 0x206f0322 -- list 0x14: message 0x46 releases every texture. */
SERVICE(cb_206f0322, 8);
static void cb_206f0322_body(const uint32_t *arg)
{
    if (arg[0] == 0x46)
        release_textures();
}

/* 0x206eb8a4 -- the tiles' colour words (0x206fddf5..0x206fde51) through
 * HG2D +0x88, in place. */
static void tile_colours(void)
{
    esi = V(0x206fddf5);
    edi = V(0x206fde51);
    do {
        HG2D_COLOUR(M16(esi), V(0x206f91ff));
        eax = M32(V(0x206f91ff));
        M16(esi) = AX;
        esi += 2;
    } while (esi != edi);
}

/* 0x206eb55a -- list 3: the tiles' colours once (0x206fddf1), then the
 * season's letter (GLOBAL +0x248, two on in the south; 2 when +0x566 lies
 * between 0x206fdc3f and 0x206fdc3d) from 0x206fdc43 into five texture
 * names. */
SERVICE(cb_206eb55a, 8);
static void cb_206eb55a_body(const uint32_t *arg)
{
    eax = arg[0];
    eax = arg[1];
    if (M32(V(0x206fddf1)) == 0) {
        tile_colours();
        M32(V(0x206fddf1)) = 1;
    }
    edi = G;
    SET_BX(M16(edi + 0x248));
    SET_CX(M16(edi + 0x566));
    if ((int16_t)CX < 0) {
        SET_BL(BL + 2);
        SET_BL(BL & 3);
    }
    if ((int16_t)CX <= (int16_t)M16(V(0x206fdc3d)) && (int16_t)CX >= (int16_t)M16(V(0x206fdc3f)))
        SET_BX(2);
    ebx = BX;
    /* unbounded: a season past 3 reads on into the image, pointers and
     * all, as retail's */
    SET_AL(retail_byte(V(0x206fdc43) + ebx - D));
    M8(V(0x206fe563)) = AL;
    M8(V(0x206fe818)) = AL;
    M8(V(0x206fe5ed)) = AL;
    M8(V(0x206fe61c)) = AL;
    M8(V(0x206fe702)) = AL;
}

static void release_lists(void);

/* 0x206f4505 -- list 6: the 64 lists emptied (0x206f4522 does nothing). */
SERVICE(cb_206f4505, 8);
static void cb_206f4505_body(const uint32_t *arg)
{
    eax = arg[0];
    eax = arg[1];
    release_lists();
}

/* ---- init's parts ------------------------------------------------------------------ */

/* 0x206e4710 */
static void init_callbacks(void)
{
    CHAIN_ADD(0x10, cb_206e48de);
    CHAIN_ADD(1, cb_206e4b99);
    CHAIN_ADD(5, cb_206e5500);
}

/* 0x206e478c -- the three blocks at 0x206fd72a, 0x206fd829 and 0x206fd821
 * freed, and the callbacks off. */
static void free_if_set(uint32_t p)
{
    if (M32(p) != 0) {
        H_FREE(p);
        M32(p) = 0;
    }
}

static void deinit_callbacks(void)
{
    free_if_set(V(0x206fd72a));
    free_if_set(V(0x206fd829));
    free_if_set(V(0x206fd821));
    CHAIN_REMOVE(0x10, cb_206e48de);
    CHAIN_REMOVE(1, cb_206e4b99);
    CHAIN_REMOVE(5, cb_206e5500);
}

/* 0x206e6c60 */
static void init_lighting(void)
{
    M16(V(0x206f91bb)) = 0x3fff;
}

/* 0x206e61dd -- the queue's size for eax entries: a 0x14-byte header, a
 * pointer and an entry (0x206fd860 bytes) each. */
static void queue_size(void)
{
    uint64_t p;

    ebx = eax;
    p = (uint64_t)eax * M32(V(0x206fd860));
    eax = (uint32_t)p;
    edx = (uint32_t)(p >> 32);
    { uint32_t t = ebx; ebx = eax; eax = t; }
    eax <<= 2;
    eax += ebx;
    eax += 0x14;
}

/* 0x206e6096 -- the depth-sorted queue (0x206fd87c), sized from the table
 * at 0x206fd864 by GLOBAL +0xb60 (clamped to 4): allocated, or reallocated
 * when the size changed; then emptied, its pointers at +0x14 and its
 * entries after them. */
static void queue_alloc(void)
{
    uint32_t keep;

    edi = G;
    ebx = M32(edi + 0xb60);
    if (ebx > 4)
        ebx = 4;
    ebx = M32(V(0x206fd864) + ebx * 4);
    eax = M32(V(0x206fd87c));
    if (eax != 0) {
        ecx = M32(eax);
        if (ebx == ecx)
            goto reset;
        keep = ebx;
        eax = ebx;
        queue_size();
        ebx = eax;
        H_REALLOC(2, ebx, V(0x206fd87c));
        ebx = keep;
    } else {
        keep = ebx;
        eax = ebx;
        queue_size();
        ebx = eax;
        H_ALLOC(2, ebx, V(0x206fd87c), 1);
        ebx = keep;
    }
    eax = M32(V(0x206fd87c));
    M32(eax) = ebx;
reset:                                          /* 0x206e613e */
    { uint32_t t = ebx; ebx = eax; eax = t; }
    ecx = 0x14;
    ecx += ebx;
    M32(ebx + 8) = ecx;
    eax <<= 2;
    eax += ecx;
    M32(ebx + 0xc) = eax;
    M32(ecx) = eax;
    M32(ebx + 0x10) = eax;
    M32(ebx + 4) = 0;
}

/* 0x206e615e */
static void queue_free(void)
{
    H_FREE(V(0x206fd87c));
}

/* 0x206e8c80 -- two words from GLOBAL +0x3aa/+0x3ab scaled by 0x1b2 (the
 * second multiply's al is the first product's low byte), a callback on
 * list 3, and a 0x4000-byte block at 0x206fdc16. */
static void init_8c80(void)
{
    uint32_t p;

    edi = G;
    SET_BX(0x1b2);
    SET_AL(0);
    SET_AH(M8(edi + 0x3aa));
    p = (uint32_t)AX * BX;
    SET_AX(p);
    SET_DX(p >> 16);
    M16(V(0x206fdc3d)) = DX;
    SET_AH(M8(edi + 0x3ab));
    p = (uint32_t)AX * BX;
    SET_AX(p);
    SET_DX(p >> 16);
    SET_DX(-DX);
    M16(V(0x206fdc3f)) = DX;
    CHAIN_ADD(3, cb_206eb55a);
    H_ALLOC(2, 0x4000, V(0x206fdc16), 1);
    M16(V(0x206fdc1a)) = 0x400;
    M32(V(0x206fddf1)) = 0;
}

/* 0x206e8d1f */
static void deinit_8c80(void)
{
    CHAIN_REMOVE(3, cb_206eb55a);
    H_FREE(V(0x206fdc16));
}

/* ---- textures: .text+0xeff0..+0xf849 ------------------------------------------------ */

static void release_textures(void);

/* 0x206efff0 -- the texture table at 0x206ff8b4: 0x80 slots of 0x1c bytes
 * after a 6-byte header (count, then the size word at +4).  The clamps
 * from 0x87 are retail's arithmetic on constants, kept. */
static void init_textures(void)
{
    uint32_t p, size;

    M32(V(0x206f9178)) = 0xc0000000u;
    SET_BX(0x87);
    SET_CX(0x87);
    M32(V(0x206ff8b0)) = 0x1c;
    if (BX > CX)
        SET_BX(CX);
    SET_BX(BX - 5);
    if ((int16_t)BX < 0)
        SET_BX(5);
    if (BX >= 0x80)
        SET_BX(0x80);
    M16(V(0x206ff8a4)) = BX;
    eax = 0x1c;
    p = (uint32_t)AX * BX;
    SET_AX(p);
    SET_DX(p >> 16);
    SET_AX(AX + 6);
    size = AX;                                  /* push ax */
    H_ALLOC(2, eax, V(0x206ff8b4), 1);
    edi = M32(V(0x206ff8b4));
    SET_AX(M16(V(0x206ff8a4)));
    M16(edi) = AX;
    M16(edi + 4) = (uint16_t)size;              /* pop word [edi+4] */
    CHAIN_ADD(1, cb_206f01dc);
    CHAIN_ADD(9, cb_206f01b0);
    CHAIN_ADD(0x14, cb_206f0322);
}

/* 0x206f00fc */
static void deinit_textures(void)
{
    release_textures();
    CHAIN_REMOVE(1, cb_206f01dc);
    CHAIN_REMOVE(9, cb_206f01b0);
    CHAIN_REMOVE(0x14, cb_206f0322);
    if (M32(V(0x206ff8b4)) != 0)
        H_FREE(V(0x206ff8b4));
}

/* 0x206f079c -- release ax textures, oldest first: each pass takes the
 * loaded slot with the highest age word (+0x12; the last of equals),
 * clears its flags and hands its texture (+0x14) to HG2D.  Carry set when
 * there was nothing to release; ecx counts the slots, and a table whose
 * count is 0 would be walked 2^32 times. */
static void release_oldest(void)
{
    edi = M32(V(0x206ff8b4));
    if (AX == 0) {
        cf = 1;
        return;
    }
    SET_DX(AX);
    do {
        ebx = edi + 6;
        SET_AX(0);
        esi = 0;
        ecx = M16(edi);
        do {
            if (M32(ebx + 0x14) != 0 && !(AX > M16(ebx + 0x12))) {
                SET_AX(M16(ebx + 0x12));
                esi = ebx;
            }
            ebx += M32(V(0x206ff8b0));
        } while (--ecx != 0);
        if (esi == 0) {
            cf = 1;
            return;
        }
        eax = 0;
        M8(esi) = AL;
        M8(esi + 0xd) = AL;
        { uint32_t t = M32(esi + 0x14); M32(esi + 0x14) = eax; eax = t; }
        {
            uint16_t keep = DX;

            HG2D_UNLOAD(eax);                   /* 0x206f0820 */
            SET_DX(keep);
        }
        SET_DX(DX - 1);
    } while (DX != 0);
    cf = 0;
}

/* 0x206f078a -- +0x54: release every texture (the table's count). */
static void release_textures(void)
{
    uint32_t keep_ebx = ebx, keep_esi = esi, keep_edi = edi;

    SET_AX(M16(V(0x206ff8a4)));
    release_oldest();
    ebx = keep_ebx;
    esi = keep_esi;
    edi = keep_edi;
}

SERVICE(release_all_textures, 0);
static void release_all_textures_body(const uint32_t *arg)
{
    (void)arg;
    release_textures();
}

/* 0x206f07ef -- +0x58: clear the flags of every slot that has them but no
 * texture. */
SERVICE(clear_unloaded, 0);
static void clear_unloaded_body(const uint32_t *arg)
{
    (void)arg;
    ebx = M32(V(0x206ff8b4));
    if (ebx == 0)
        return;
    ecx = M16(ebx);
    ebx += 6;
    do {
        if (M8(ebx) != 0 && M32(ebx + 0x14) == 0) {
            M8(ebx) = 0;
            M8(ebx + 0xd) = 0;
        }
        ebx += M32(V(0x206ff8b0));
    } while (--ecx != 0);
}

/* ---- libraries: .text+0x13390..+0x136c2 ------------------------------------------- */

/* 0x206f4390 / 0x206f43ba */
static void release_lists(void);

static void init_libraries(void)
{
    CHAIN_ADD(6, cb_206f4505);
}

static void deinit_libraries(void)
{
    release_lists();
    CHAIN_REMOVE(6, cb_206f4505);
}

/* 0x206f44be -- the 64 lists of 0x1c bytes at 0x20710360: each one with
 * data (+0x18) emptied. */
static void release_lists(void)
{
    ecx = 0x40;
    esi = 0;
    do {
        eax = M32(V(0x20710378) + esi);
        if (eax != 0) {
            uint32_t keep_ecx = ecx, keep_esi = esi;

            esi = V(0x20710360) + esi;
            H_LIST_CLEAR(esi);
            esi = keep_esi;
            ecx = keep_ecx;
        }
        esi += 0x1c;
    } while (--ecx != 0);
}

/* 0x206f462b -- CHAIN list 3, once a frame: age the library list at
 * 0x20710a70 (0x18-byte entries): an entry whose count (+0x14, a word)
 * goes negative is freed (its block at +0x10) and removed; with
 * 0x20710a90 set, every entry is.  The arguments are read and ignored. */
static void age_libraries(uint32_t a, uint32_t b)
{
    eax = a;
    eax = b;
    ecx = M32(V(0x20710a70));
    if (ecx == 0)
        return;
    ebx = M32(V(0x20710a88));
    do {
        if (M32(V(0x20710a90)) == 0) {
            M16(ebx + 0x14) = M16(ebx + 0x14) - 1;
            if (!(M16(ebx + 0x14) & 0x8000)) {
                ebx += 0x18;
                continue;
            }
        }
        {
            uint32_t keep_ecx = ecx;

            if (M32(ebx + 0x10) != 0) {
                uint32_t keep_ebx = ebx;

                H_FREE(ebx + 0x10);
                ebx = keep_ebx;
            }
            H_LIST_REMOVE(V(0x20710a70), ebx);
            ecx = keep_ecx;
        }
    } while (--ecx != 0);
}

SERVICE(cb_206f462b, 8);
static void cb_206f462b_body(const uint32_t *arg)
{
    age_libraries(arg[0], arg[1]);
}

/* 0x206f46c3 -- 0x63, a library by its 16-byte id (the operand): found in
 * the list at 0x20710a70, or added there and fetched through FE +0x3c --
 * once for its size (a byte read into the frame), then into a block the
 * host gives (the size read to 0x20710a8c); an id FE has not leaves the
 * entry with no block.  Its count (+0x14) to 3, and with a block it runs
 * from a clean drawing state, as +0x1c, inside this program; on past the
 * id. */
static void op_library(void)
{
    uint32_t keep_esi = esi;
    uint32_t frame[2];                          /* [ebp-8], [ebp-4] */

    ecx = M32(V(0x20710a70));
    edi = M32(V(0x20710a88));
    if (ecx != 0) {
        do {
            if (M32(esi + 2) == M32(edi) && M32(esi + 6) == M32(edi + 4) &&
                M32(esi + 0xa) == M32(edi + 8) && M32(esi + 0xe) == M32(edi + 0xc))
                goto found;
            edi += 0x18;
        } while (--ecx != 0);
    }
    H_LIST_ADD(V(0x20710a70));
    edi = eax;
    M32(edi) = M32(esi + 2);
    M32(edi + 4) = M32(esi + 6);
    M32(edi + 8) = M32(esi + 0xa);
    M32(edi + 0xc) = M32(esi + 0xe);
    M32(edi + 0x10) = 0;
    eax = IMP5(FE, 0x3c, edi, (uint32_t)(uintptr_t)frame + 3, 0, 1,
               (uint32_t)(uintptr_t)&frame[1]);
    if (eax != 0) {
        H_ALLOC(2, frame[1], edi + 0x10, 1);
        eax = IMP5(FE, 0x3c, edi, M32(edi + 0x10), 1, frame[1], V(0x20710a8c));
    }
found:
    M16(edi + 0x14) = 3;
    eax = M32(edi + 0x10);
    if (eax != 0)
        run_program(eax, edi);
    esi = keep_esi;
    M32(V(0x206f9126)) = esi + 0x12;
}

/* 0x206f4570 / 0x206f459a -- the ageing on list 3; at deinit, every entry
 * removed and the list freed. */
static void init_library_ageing(void)
{
    CHAIN_ADD(3, cb_206f462b);
}

static void deinit_library_ageing(void)
{
    CHAIN_REMOVE(3, cb_206f462b);
    M32(V(0x20710a90)) = 1;
    age_libraries(0, 0);
    H_LIST_CLEAR(V(0x20710a70));
    H_LIST_FREE(V(0x20710a70));
}

/* 0x206f431c -- +0x60: when GLOBAL +0x2a8 changed since the last call, step
 * the counter at 0x206fd1fe round 0..0x11. */
SERVICE(step_2a8, 0);
static void step_2a8_body(const uint32_t *arg)
{
    int same;

    (void)arg;
    edi = G;
    SET_SI(M16(edi + 0x2a8));
    same = SI == M16(V(0x20710350));
    M16(V(0x20710350)) = SI;
    if (same)
        return;
    SET_SI(M16(V(0x206fd1fe)));
    SET_SI(SI + 1);
    if (!(SI < 0x12))
        SET_SI(0);
    M16(V(0x206fd1fe)) = SI;
}

/* ---- the Linkage's small services ---------------------------------------- */

/* 0x206e1536 -- +0x3c: normalise the three dwords at (v) in place. */
#if defined(FS98_RETAIL_ABI)
SERVICE(normalise_vector, 4);
static void normalise_vector_body(const uint32_t *arg)
{
    uint32_t address = arg[0];
    normalised_vertex result = normalise(read_vertex(address));

    publish_normalisation(result);
    ebx = address;
    M32(address) = result.vertex.x;
    M32(address + 4) = result.vertex.y;
    M32(address + 8) = result.vertex.depth;
}
#else
static void FS98_STDCALL normalise_vector(fs98_addr address)
{
    normalised_vertex result = normalise(read_vertex(address));

    if (result.writes_shift)
        M8(V(0x206f9122)) = result.shift;
    M32(address) = result.vertex.x;
    M32(address + 4) = result.vertex.y;
    M32(address + 8) = result.vertex.depth;
}
#endif

/* 0x206e36e7 -- +0x40: the dword at 0x206f912a. */
static uint32_t FS98_STDCALL get_912a_body(void) __attribute__((used, noinline));
static uint32_t FS98_STDCALL get_912a_body(void)
{
    return M32(V(0x206f912a));
}

#if defined(FS98_RETAIL_ABI)
/* Preserve the caller's flags as well as every register except the result.
 * Keep the SERVICE adapter's modeled register writes during this slice. */
void get_912a(void);
__asm__(".text\n\t.p2align 4\n_get_912a:\n\t"
        "pushfl\n\tpushl %ecx\n\tpushl %edx\n\t"
        "movl %ecx, _g3d_ecx\n\tmovl %edx, _g3d_edx\n\t"
        "movl %ebx, _g3d_ebx\n\tmovl %esi, _g3d_esi\n\t"
        "movl %edi, _g3d_edi\n\tmovl %ebp, _g3d_ebp\n\t"
        "call _get_912a_body@0\n\tmovl %eax, _g3d_eax\n\t"
        "popl %edx\n\tpopl %ecx\n\tpopfl\n\tret\n");
#endif

/* 0x206e36f3 -- +0x44: (x * 2 << (GLOBAL +0xd42 + 8)) / GLOBAL +0x320,
 * with a five-bit shift count and the host's divide repair. */
static uint32_t scale_to_screen(uint32_t depth, uint32_t *shift, uint32_t *remainder)
{
    uint32_t high = (depth & 0x80000000u) ? UINT32_MAX : 0;
    uint32_t low = depth << 1;
    uint32_t count;

    high = (high << 1) | (depth >> 31);
    *shift = M16(G + 0xd42) + 8u;
    count = *shift & 31;
    if (count != 0) {
        high = (high << count) | (low >> (32 - count));
        low <<= count;
    }
    return fs98_idiv32(high, low, M32(G + 0x320), remainder);
}

#if defined(FS98_RETAIL_ABI)
SERVICE(scale_to_screen_entry, 4);
static void scale_to_screen_entry_body(const uint32_t *arg)
{
    edi = G;
    eax = scale_to_screen(arg[0], &ecx, &edx);
    ebx = M32(edi + 0x320);
}
#else
static uint32_t FS98_STDCALL scale_to_screen_entry(uint32_t depth)
{
    uint32_t shift, remainder;

    return scale_to_screen(depth, &shift, &remainder);
}
#endif

/* 0x206e1577 -- +0x5c: once a frame, count 0x206f915b down, reloading it
 * from 0x206f915c (through al) when it goes negative. */
SERVICE(frame_tick, 0);
static void frame_tick_body(const uint32_t *arg)
{
    (void)arg;
    M8(V(0x206f915b)) = (uint8_t)(M8(V(0x206f915b)) - 1);
    if (M8(V(0x206f915b)) & 0x80) {
        SET_AL(M8(V(0x206f915c)));
        M8(V(0x206f915b)) = AL;
    }
}

/* 0x206e2850 -- +0x64: the address after the instruction at (p), by the
 * length word beside each handler in the opcode table (0x206fd224); 0 for
 * an opcode past 0x93 or a length that is not positive. */
struct instruction_successor {
    fs98_addr address;
    uint32_t length;
    uint32_t detail;
};

static struct instruction_successor instruction_next(fs98_addr program, uint32_t incoming_edx)
{
    uint16_t opcode = M16(program);
    struct instruction_successor result = { 0, 0, incoming_edx };

    if (opcode <= 0x93) {
        uint32_t metadata = M32(V(0x206fd224) + 8u * opcode);
        int32_t offset = (int8_t)(metadata >> 16);
        int32_t multiplier = (int8_t)(metadata >> 24);

        result.length = (uint32_t)(int32_t)(int16_t)metadata;
        result.detail = (uint32_t)multiplier;
        if (multiplier != 0) {
            uint16_t count = M16(program + (uint32_t)offset);
            int32_t product = count * multiplier;

            result.length += ((uint32_t)product + 1u) & ~1u;
        }
        if (opcode == 0x15) {
            uint32_t columns = (uint32_t)M16(program + 2) + 1u;
            uint32_t rows = (uint32_t)M16(program + 4) + 1u;

            result.detail = columns * rows;
            result.length += 4u * result.detail;
        }
        if ((int32_t)result.length > 0)
            result.address = program + result.length;
    }
    return result;
}

static fs98_addr mesh_successor(fs98_addr program)
{
    return instruction_next(program, 0).address;
}

#if defined(FS98_RETAIL_ABI)
SERVICE(next_instruction, 4);
static void next_instruction_body(const uint32_t *arg)
{
    struct instruction_successor next = instruction_next(arg[0], edx);

    eax = next.address;
    ecx = next.length;
    edx = next.detail;
}
#endif

/* ---- routines by retail address -------------------------------------------- */

/* The routine at retail address `a`, for the code pointers kept in the
 * image.  An address not mapped yet is a stop: the harness says where. */
uint32_t g3d_unmapped;

static void unmapped(void)
{
    __builtin_trap();
}

/* Code outside the image that a program's 0x8c names (MAIN's, in retail's
 * built-in programs): called as itself, with the registers the
 * transliteration holds, and what it leaves in them kept. */
uint32_t g3d_native_target;
#if defined(FS98_RETAIL_ABI)
void native_thunk(void);
/* RETAIL BUG (kept): G3D-3 -- the thunk's indirect call of the absolute address the program names. */
__asm__(".text\n\t.p2align 4\n_native_thunk:\n\t"
        "pushl %ebp\n\tpushl %ebx\n\tpushl %esi\n\tpushl %edi\n\t"
        "movl _g3d_ebx, %ebx\n\tmovl _g3d_esi, %esi\n\tmovl _g3d_edi, %edi\n\t"
        "movl _g3d_ebp, %ebp\n\tmovl _g3d_ecx, %ecx\n\tmovl _g3d_edx, %edx\n\t"
        "movl _g3d_eax, %eax\n\t"
        "call *_g3d_native_target\n\t"
        "movl %eax, _g3d_eax\n\tmovl %ebx, _g3d_ebx\n\tmovl %ecx, _g3d_ecx\n\t"
        "movl %edx, _g3d_edx\n\tmovl %esi, _g3d_esi\n\tmovl %edi, _g3d_edi\n\t"
        "movl %ebp, _g3d_ebp\n\t"
        "popl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret\n");

#else
static void native_dispatch(void)
{
    /* RETAIL BUG (kept): G3D-3 -- call the absolute address named by the program. */
    ((fs98_g3d_native_callback)(uintptr_t)g3d_native_target)((uint8_t *)(uintptr_t)g3d_edi);
}
#endif

static routine_fn routine(uint32_t a)
{
    switch (a) {
    case 0x206e2620: return op_return;          /* 0x22, 0x7c */
    case 0x206e2630: return op_skip2;           /* 0x02, 0x43, 0x64, 0x85 */
    case 0x206e2640: return op_end;             /* 0x00 */
    case 0x206e2660: return op_8f;
    case 0x206e27f0: return op_92;
    case 0x206e2820: return op_93;
    case 0x206e3727: return bare_ret;           /* 0x01 */
    case 0x206e3728: return op_76;
    case 0x206e3730: return op_86;
    case 0x206e3738: return op_04;
    case 0x206e3758: return op_jump;            /* 0x16 */
    case 0x206e3765: return op_17;
    case 0x206e378f: return op_54;
    case 0x206e3797: return op_native;          /* 0x8c */
    case 0x206e3a00: return op_0d;
    case 0x206e4184: return op_1f;
    case 0x206e419f: return op_call;            /* 0x23 */
    case 0x206e41c9: return op_call32;          /* 0x8a */
    case 0x206e41f1: return op_call_absolute;   /* 0x5c */
    case 0x206e43e5: return op_5b;
    case 0x206e4422: return op_61;
    case 0x206e4470: return op_81;
    case 0x206e54cb: return op_71;
    case 0x206e5cda: return op_88;
    case 0x206e5ce2: return op_8d;
    case 0x206e5cf2: return op_8e;
    case 0x206e6796: return op_47;
    case 0x206e8a2b: return op_14;
    case 0x206e8ab5: return op_51;
    case 0x206e8ad6: return op_52;
    case 0x206e8b58: return op_65;
    case 0x206e8b99: return op_67;
    case 0x206e8c4b: return op_87;
    case 0x206f06b4: return op_5e;
    case 0x206f075e: return op_58;
    case 0x206f1a70: return op_7d;
    case 0x206f1aaa: return op_26;
    case 0x206f1adf: return op_7e;
    case 0x206f1b2c: return op_48;
    case 0x206f1b5f: return bare_ret;           /* 0x59 */
    case 0x206f1b60: return op_4d;
    case 0x206f1bb2: return op_4e;
    case 0x206f1c04: return op_4f;
    case 0x206f1c4a: return op_89;
    case 0x206f1c70: return op_24;
    case 0x206f1cb7: return op_1c;
    case 0x206f1d35: return op_21;
    case 0x206f1dea: return op_39;
    case 0x206f1e2b: return op_03;
    case 0x206f4813: return bare_ret;           /* 0x4b */
    case 0x206e37b0: return op_surface;
    case 0x206e37ed: return op_start;
    case 0x206e3889: return op_continue;
    case 0x206e3904: return op_close;
    case 0x206e394d: return op_09;
    case 0x206e3a0b: return op_define_point;
    case 0x206e3a4c: return op_start_index;
    case 0x206e3aa7: return op_continue_index;
    case 0x206e3b81: return op_colour_point;
    case 0x206e3e95: return op_point;
    case 0x206e4224: return op_reject;
    case 0x206e442c: return op_point_index;
    case 0x206e40a4: return op_face;
    case 0x206e4297: return op_facet;
    case 0x206e4209: return op_separation;
    case 0x206e397e: return op_shaded_start;
    case 0x206e39ca: return op_shaded_next;
    case 0x206e39f3: return op_shaded_close;
    case 0x206e3c22: return op_shaded_start_index;
    case 0x206e3c82: return op_shaded_next_index;
    case 0x206e6e7d: return op_shaded_facet;
    case 0x206e89b4: return op_colour_ramp;
    case 0x206e8b1d: return op_ramp;
    case 0x206e8b27: return op_variable_ramp;
    case 0x206f0850: return op_textured_facet;
    case 0x206f0bb7: return op_textured_face;
    case 0x206f1978: return op_plane_facet;
    case 0x206e90c1: return op_grid;
    case 0x206e9508: return grid_cell;
    case 0x206f0343: return op_texture;
    case 0x206f0672: return op_texture_again;
    case 0x206e6d23: return op_texture_name;
    case 0x206f46c3: return op_library;
    case 0x206e997d: return op_building;
    case 0x206e4357: return op_approach_lights;
    case 0x206ea8b2: return op_tile;            /* 0x3d */
    case 0x206e434b: return op_runway;          /* 0x42 */
    case 0x206e4351: return op_runway;          /* 0x44 */
    case 0x206f24f9: return runway_threshold_near;
    case 0x206f2505: return runway_threshold_far;
    case 0x206f28b7: return runway_centreline_near;
    case 0x206f28c4: return runway_centreline_far;
    case 0x206f2bfc: return runway_touchdown;
    case 0x206f2ca5: return runway_aiming;
    case 0x206f2d1e: return runway_zone;
    case 0x206f2ea1: return runway_stripes;
    case 0x206f3016: return runway_number_near;
    case 0x206f3044: return runway_number_far;
    case 0x206f3370: return runway_lights;
    case 0x206f32e7: return runway_approach_lights;
    case 0x206eb66b: return op_scatter;         /* 0x7f */
    case 0x206e9e2f: return tile_cell;
    case 0x206eb17d: return tile_scatter_cell;
    case 0x206ea7d0: return tile_texture_origin;
    case 0x206eb5dc: return view_turned_cofactors;
    case 0x206e5b72: return bare_ret;           /* the builder's state 0 */
    case 0x206e5b73: return scene_state_1;
    case 0x206e5b9b: return scene_state_2;
    case 0x206e5bf3: return scene_state_3;
    case 0x206e5c0d: return scene_state_4;
    case 0x206e5c58: return scene_state_5;
    case 0x206eb448: return scattered_eb448;
    case 0x206eb456: return scattered_eb456;
    case 0x206eb464: return scattered_eb464;
    case 0x206eb472: return scattered_eb472;
    case 0x206eb480: return scattered_eb480;
    case 0x206eb48e: return scattered_eb48e;
    case 0x206eb49c: return scattered_eb49c;
    case 0x206eb4aa: return scattered_eb4aa;
    case 0x206eb4b8: return scattered_eb4b8;
    case 0x206eb4c6: return scattered_eb4c6;
    case 0x206eb4d4: return scattered_eb4d4;
    case 0x206eb4e2: return scattered_eb4e2;
    case 0x206eb4f0: return scattered_eb4f0;
    case 0x206eb4fe: return scattered_eb4fe;
    case 0x206eb50c: return scattered_eb50c;
    case 0x206eb51a: return scattered_eb51a;
    case 0x206eb528: return scattered_eb528;
    case 0x206eb536: return scattered_eb536;
    case 0x206eb544: return scattered_eb544;
    case 0x206f3b8b: return lights_1;
    case 0x206f3c42: return lights_2;
    case 0x206f3c2b: return lights_3;
    case 0x206f3cca: return lights_4;
    case 0x206f3cf3: return lights_5;
    case 0x206f3d69: return lights_6;           /* 6 and 7 */
    case 0x206f3bef: return lights_8;
    case 0x206f3eb1: return lights_9;
    case 0x206f3fca: return lights_10;
    case 0x206e9888: return building_0;
    case 0x206e98a2: return building_1;
    case 0x206e98bc: return building_2;
    case 0x206e98d6: return building_3;
    case 0x206f4888: return op_strip_next;
    case 0x206f4ede: return op_strip_lights;
    case 0x206f4fb4: return op_strip_width;
    case 0x206e747f: return op_object_shadow;
    case 0x206eefe0: return op_turned_call;
    case 0x206efdf4: return op_turned_call_var;
    case 0x206efe9b: return op_moved_call;
    case 0x206e2690: return op_compile_mesh;
    case 0x206f4ff0: return op_light_point;
    case 0x206e26d0: return op_mesh;
    case 0x206e3e4b: return op_ground_points;
    case 0x206e6e0b: return op_shaded_points;
    case 0x206e87d1: return op_shadow_run;
    case 0x206e4259: return op_queue;
    case 0x206e4279: return op_queue_far;
    case 0x206f1a5b: return op_queue_second;
    case 0x206ea861: return op_run_and_queue;
    case 0x206e6260: return op_object;
    case 0x206e6bdf: return op_object_ground;
    case 0x206e6494: return op_object_var;
    case 0x206e6c28: return op_object_again;
    case 0x206e64ed: return op_object_check_var;
    case 0x206e658a: return op_object_check_packed;
    case 0x206e6606: return op_object_scale;
    case 0x206f1fb0: return op_eye_in_box;
    case 0x206f200d: return op_eye_in_turned_box;
    case 0x206e723f: return op_shadow;
    case 0x206e8bda: return op_own_shadow;
    case 0x206f43e9: return op_defer;
    case 0x206f43fe: return op_defer_far;
    case 0x206e459d: return op_value_point;
    case 0x206e3ef0: return op_row;
    case 0x206e3ece: return op_row_1286;
    case 0x206e3f2e: return op_row_mask;
    case 0x206e3f7e: return op_row_table;
    case 0x206e43b3: return op_weather;
    case 0x206e6cdb: return op_sun_shade;
    case 0x206e71d5: return op_map_call;
    case 0x206f1f3f: return op_reject_points;
    case 0x206f4820: return op_light;
    case 0x206f4ed8: return op_light_6e;
    case 0x206e5384: return op_area_colour;
    case 0x206e5422: return op_inside;
    case 0x206e4129: return op_colour_word;
    case 0x206e4373: return op_detail;
    case 0x206f1e73: return op_size_jump_y;
    case 0x206f1eae: return op_size_jump_x;
    case 0x206e8a47: return op_line_rgb;
    case 0x206e8a82: return op_surface_rgb;
    case 0x206e8c22: return op_shade_normal;
    case 0x206f0d41: return op_shade_texture;
    case 0x206ec310: return op_st_facet;
    case 0x206ec545: return op_st_face;
    default:
        if (a - 0x206e0000u >= 0x38000u) {
            /* RETAIL BUG (kept): G3D-3 -- an address outside the image (MAIN's) is called as itself. */
            g3d_native_target = a;
#if defined(FS98_RETAIL_ABI)
            return native_thunk;
#else
            return native_dispatch;
#endif
        }
        g3d_unmapped = a;
        return unmapped;
    }
}

/* ---- the image ---------------------------------------------------------------- */

struct g3d_image g3d_image = {{
#include "g3d_image.inc"
}};
FS98_IMAGE_END(g3d_image)

__asm__(".globl _ImportTable\n\t.set _ImportTable, _g3d_image + 0x0\n\t"
        ".globl _Linkage\n\t.set _Linkage, _g3d_image + 0x58");

static const struct { uint32_t at, to; } data_pointers[] = {
#define G3D_DATA_POINTER(at, to) { at, to },
#define G3D_CODE_TARGET(a)
#include "g3d_pointers.inc"
#undef G3D_DATA_POINTER
#undef G3D_CODE_TARGET
};

/* A word of the image as retail's holds it: the bytes of a pointer to the
 * image itself (relocated here to this one) are retail's address's.  For
 * tables that retail reads past their end into such pointers. */
static uint8_t retail_byte(uint32_t off)
{
    uint32_t i;

    for (i = 0; i < sizeof data_pointers / sizeof data_pointers[0]; i++) {
        uint32_t at = data_pointers[i].at, v;

        if (off < at || off >= at + 4)
            continue;
        v = M32(D + at);
        if (v - D < G3D_IMAGE_SIZE)
            v = v - D + G3D_DATA_VA;
        return (uint8_t)(v >> 8 * (off - at));
    }
    return M8(D + off);
}

static uint16_t retail_word(uint32_t at)
{
    return (uint16_t)(retail_byte(at - D) | retail_byte(at - D + 1) << 8);
}

static const uint32_t code_targets[] = {
#define G3D_DATA_POINTER(at, to)
#define G3D_CODE_TARGET(a) a,
#include "g3d_pointers.inc"
#undef G3D_DATA_POINTER
#undef G3D_CODE_TARGET
};

/* What holds of retail's G3D.DLL (the retired generator asserted it): image base 0x206e0000, .text at 0x206e1000
 * (0x16966 bytes), .data at 0x206f9000 (0x18450), module id 14 at the Linkage, 154 pointers into the image and 224
 * code pointers (22 of them the Linkage's, set below; 202 kept raw, 193 distinct). */
_Static_assert(G3D_IMAGE_SIZE == 0x18450u && G3D_DATA_VA == 0x206f9000u && G3D_LINKAGE == 0x58u, "image layout");
_Static_assert(sizeof data_pointers / sizeof data_pointers[0] == 154, "data pointers");
_Static_assert(sizeof code_targets / sizeof code_targets[0] == 193, "code targets");

/* How many of the image's code addresses routine() does not map yet; the
 * harness reports it.  Zero when the module is complete. */
uint32_t g3d_unmapped_targets;

static void g3d_install(void)
{
    static void *const services[20] = {
#if defined(FS98_RETAIL_ABI)
        (void *)run_in_context,     /* +0x18 */
        (void *)run,                /* +0x1c */
#else
        (fs98_g3d_run_in_context)run_in_context_native,
        (fs98_g3d_run_program)run_native,
#endif
        (void *)draw_counted,       /* +0x20 */
        (void *)draw_uncounted,     /* +0x24 */
        (void *)draw,               /* +0x28 */
        (void *)frame_earth,        /* +0x2c */
        (void *)queue_draw_all,     /* +0x30 */
        (void *)queue_draw_svc,     /* +0x34 */
        (void *)queue_model_svc,    /* +0x38 */
        (void *)normalise_vector,   /* +0x3c */
#if defined(FS98_RETAIL_ABI)
        (void *)get_912a,           /* +0x40 */
#else
        (void *)get_912a_body,      /* +0x40 */
#endif
        (void *)scale_to_screen_entry, /* +0x44 */
        (void *)approach_lights_turned_svc, /* +0x48 */
        (void *)approach_lights_svc,        /* +0x4c */
        (void *)runway_svc,                 /* +0x50 */
        (void *)release_all_textures, /* +0x54 */
        (void *)clear_unloaded,     /* +0x58 */
        (void *)frame_tick,         /* +0x5c */
        (void *)step_2a8,           /* +0x60 */
#if defined(FS98_RETAIL_ABI)
        (void *)next_instruction,   /* +0x64 */
#else
        (void *)mesh_successor,     /* +0x64 */
#endif
    };
    uint32_t i;

    for (i = 0; i < sizeof data_pointers / sizeof data_pointers[0]; i++)
        M32(D + data_pointers[i].at) = D + data_pointers[i].to;
    for (i = 0; i < sizeof code_targets / sizeof code_targets[0]; i++)
        if (routine(code_targets[i]) == unmapped)
            g3d_unmapped_targets++;
    g3d_unmapped = 0;
    M32(D + G3D_LINKAGE + 0x04) = (uint32_t)(uintptr_t)g3d_init;
    M32(D + G3D_LINKAGE + 0x08) = (uint32_t)(uintptr_t)g3d_deinit;
    for (i = 0; i < 20; i++)
        M32(D + G3D_LINKAGE + 0x18 + 4 * i) = (uint32_t)(uintptr_t)services[i];
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        g3d_install();
    }
    return TRUE;
}
