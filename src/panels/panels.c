/* PANELS.DLL -- the instrument panel and the gauges' runtime.
 *
 * Ordinary MSVC-compiled C, transliterated function by function from the
 * retail module (linked at 0x10000000); each function is headed by its
 * retail address.  Before changing anything, know that:
 *
 *   - Everything lives in one .data image laid out exactly as retail's
 *     (0x16580 bytes from 0x1000f000): ImportTable at +0x0, Linkage at
 *     +0x50, the gauge variables' table at +0x610.  The code addresses it
 *     by retail's addresses through DA()/D32() and friends, so 0x10025020
 *     is the panel windows' list in both.  The image is typed C below; its
 *     code pointers and its pointers to the GLOBAL link are listed in
 *     panels_pointers.inc and installed by panels_install().
 *   - The floating point is retail's, operation for operation, on the x87:
 *     long double where retail keeps a value on the FPU stack, double or
 *     float where it stores one, and pn_ftol for MSVCRT's _ftol.  fsin and
 *     fcos are inline x87.
 *   - The host's lists (+0x2f8 add, +0x2fc free, +0x300 remove, +0x304
 *     reset, +0x308 walk, +0x310 find) hold PANELS's state: 0x10025000 the
 *     loaded gauges (a Linkage pointer each), 0x10025020 the panel windows
 *     (0x50 bytes each), 0x10010ec0 the saved window layouts (0x28 bytes).
 *   - Retail's bugs are kept; each is noted where it happens.
 *
 * docs/modules/panels.md has the module's survey and the harness.
 */
#define __USE_MINGW_ANSI_STDIO 0      /* MSVCRT's own sprintf, as retail's */
#include <windows.h>
#include "fs98/image_end.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fs98/divide.h"
#include "fs98/linkage.h"
#include "fs98/keep.h"
#include "fs98/left.h"
#include "panels.h"

/* ---- the x87 ---------------------------------------------------------------------- */

/* MSVCRT's _ftol: truncation towards zero, 64 bits, the x87's indefinite
 * when out of range.  Callers keep 32 bits of it, as retail does. */
static int64_t pn_ftol(long double v)
{
    if (!(v >= -9223372036854775808.0L && v < 9223372036854775808.0L))
        return (int64_t)0x8000000000000000LL;
    return (int64_t)v;
}
#define FTOL(v) ((uint32_t)pn_ftol(v))

static long double pn_fsin(long double x)
{
    long double r;
    __asm__ ("fsin" : "=t" (r) : "0" (x));
    return r;
}

static long double pn_fcos(long double x)
{
    long double r;
    __asm__ ("fcos" : "=t" (r) : "0" (x));
    return r;
}

/* fpatan: atan2(y, x) */
static long double pn_fpatan(long double y, long double x)
{
    long double r;
    __asm__ ("fpatan" : "=t" (r) : "0" (x), "u" (y) : "st(1)");
    return r;
}

/* Retail's integer divides, as the host's divide repair (0x4119a0) leaves them: in range the
 * x86 quotient or remainder, and where retail's instruction faults the saturated value the
 * filter writes (include/fs98/divide.h), with no fault.  Typed functions, so each operand is
 * evaluated once.  sx() is cdq's high half. */
#define PN_SX(a) (0u - ((uint32_t)(a) >> 31))

/* idiv of edx:eax (hi:lo) by d */
static int32_t pn_idiv64(int32_t hi, uint32_t lo, int32_t d)
{
    return (int32_t)fs98_idiv32((uint32_t)hi, lo, (uint32_t)d, NULL);
}

/* xor edx,edx; div */
static uint32_t pn_div(uint32_t a, uint32_t b)
{
    return fs98_div32(0, a, b, NULL);
}

/* cdq; idiv: the quotient and the remainder */
static int32_t pn_idiv(int32_t a, int32_t b)
{
    return (int32_t)fs98_idiv32(PN_SX(a), (uint32_t)a, (uint32_t)b, NULL);
}

static int32_t pn_imod(int32_t a, int32_t b)
{
    uint32_t r;

    fs98_idiv32(PN_SX(a), (uint32_t)a, (uint32_t)b, &r);
    return (int32_t)r;
}

/* imul's 64-bit product shifted down 16 (shrd), its low half */
#define MUL16(a, b) ((uint32_t)(((int64_t)(int32_t)(a) * (int32_t)(b)) >> 16))

/* fild of a dword and of a qword whose high half is zero */
#define FI(v)  ((long double)(int32_t)(v))
#define FIU(v) ((long double)(uint32_t)(v))

/* ---- what retail leaves in ecx, edx, eax (Story 1.9j5b1) --------------------------- */

/* A call of `n` arguments that also keeps, in r, the ecx, edx and eax it left: see include/fs98/left.h.  r is NULL with
 * the ABI off and on the module's own calls. */
#if defined(FS98_RETAIL_ABI)
#define LEFT_CALL(r, fn, n, ...) fs98_left_call(r, (const void *)(fn), n, __VA_ARGS__)
#define PN_LEFT(abi, plain) abi            /* what a Linkage slot holds */
#define LEFT_CALLD(r, fn, n, a) \
    fs98_left_calld(r, (const void *)(uintptr_t)(fn), n, a)
#else
#define LEFT_CALL(r, fn, n, ...) ((void)(r), (fn)(__VA_ARGS__))
#define PN_LEFT(abi, plain) plain
#define LEFT_CALLD(r, fn, n, a) ((void)(r), ((double (FS98_STDCALL *)(__typeof__(a)))(uintptr_t)(fn))(a))
#endif

/* What the CD had in a register at a call: a callback may keep it. */
static uint32_t *with(uint32_t *r, int reg, uint32_t v)
{
    if (r)
        r[reg] = v;
    return r;
}

/* The same for a double pushed as its argument: high half in ecx, low in edx. */
static uint32_t *with_double(uint32_t *r, double v)
{
    union { double d; uint32_t u[2]; } x;

    x.d = v;
    return with(with(r, LEFT_ECX, x.u[1]), LEFT_EDX, x.u[0]);
}

/* +0x78's element routines, nothing drawn: the new flags in eax; ecx 80000000 if the flags' bit 1 is clear, else 0. */
static void hide_left(uint32_t f, uint32_t *r)
{
    if (r) {
        r[LEFT_EAX] = f & 0x7fffffff;
        r[LEFT_ECX] = f & 2 ? 0 : f & 0x80000000;
    }
}

/* ---- the host's services, by their confirmed ret N -------------------------------- */

#define h_post(a, b)            HC(0x03c, f2)((a), (b))
#define h_busy(on)              HC(0x050, f1)(on)
#define h_window_create(w)      HC(0x064, f1)(fs98_handle(w))
#define h_window_destroy(w)     HC(0x068, f1)(fs98_handle(w))
#define h_window_update(w)      HC(0x07c, f1)(fs98_handle(w))
#define h_window_invalidate(w, r) HC(0x088, f2)(fs98_handle(w), fs98_handle(r))
#define h_cfg_int_get(s, k, p)  HC(0x0a8, f3)(fs98_handle(s), fs98_handle(k), fs98_handle(p))
#define h_cfg_int_put(s, k, v)  HC(0x0ac, f3)(fs98_handle(s), fs98_handle(k), (v))
#define h_profile_int(s, k, p, path, e) HC(0x0d0, f5)(fs98_handle(s), fs98_handle(k), fs98_handle(p), fs98_handle(path), (e))
#define h_profile_num(s, k, p, path, e) HC(0x0e0, f5)(fs98_handle(s), fs98_handle(k), fs98_handle(p), fs98_handle(path), (e))
#define h_profile_string(s, k, b, n, path, e) \
    HC(0x0f0, f6)(fs98_handle(s), fs98_handle(k), fs98_handle(b), (n), fs98_handle(path), (e))
#define h_exists(path, e)       HC(0x158, f2)(fs98_handle(path), (e))
#define h_path_join(o, d, dir, n) HC(0x184, f4)(fs98_handle(o), fs98_handle(d), fs98_handle(dir), fs98_handle(n))
#define h_surface_new(o, w, h, t) HC(0x1b4, f4)(fs98_handle(o), (w), (h), (t))
#define h_surface_free(s)       HC(0x1b8, f1)(s)
#define h_alloc(f, n, o, z)     HC(0x20c, f4)((f), (n), fs98_handle(o), (z))
#define h_free(pp)              HC(0x214, f1)(fs98_handle(pp))
#define h_memset(d, b, n)       HC(0x218, f3)(fs98_handle(d), (b), (n))
#define h_memmove(d, s, n)      HC(0x21c, f3)(fs98_handle(d), fs98_handle(s), (n))
#define h_module_load(o, path, e) HC(0x26c, f3)(fs98_handle(o), fs98_handle(path), (e))
#define h_module_release(o)     HC(0x270, f1)(fs98_handle(o))
#define h_child_add(a, b, x, y) HC(0x27c, f4)((a), fs98_handle(b), (x), (y))
#define h_child_remove(a, b)    HC(0x284, f2)((a), fs98_handle(b))
#define h_module_enter(l, o)    HC(0x298, f2)((l), fs98_handle(o))
#define h_module_leave(t)       HC(0x29c, f1)(t)
#define h_palette_copy(b)       HC(0x28c, f1)(fs98_handle(b))
#define h_load_string(id, b, n) HC(0x2a0, f3)((id), fs98_handle(b), (n))
#define h_strcpy(d, s)          HC(0x2a8, f2)(fs98_handle(d), fs98_handle(s))
#define h_strdup(s)             HC(0x2b4, f1)(fs98_handle(s))
#define h_strlen(s)             HC(0x2b8, f1)(fs98_handle(s))
#define h_strcmp(a, b)          HC(0x2bc, f2)(fs98_handle(a), fs98_handle(b))
#define h_list_add(l)           HC(0x2f8, f1)(fs98_handle(l))
#define h_list_free(l)          HC(0x2fc, f1)(fs98_handle(l))
#define h_list_remove(l, e)     HC(0x300, f2)(fs98_handle(l), fs98_handle(e))
#define h_list_reset(l)         HC(0x304, f1)(fs98_handle(l))
#define h_list_walk(l, c, fn)   HC(0x308, f3)(fs98_handle(l), (c), fs98_handle(fn))
#define h_list_find(l, o, k, n, x) HC(0x310, f5)(fs98_handle(l), (o), fs98_handle(k), (n), (x))

/* PANELS's own lists and tables */
#define GAUGE_LIST   DA(0x10025000)     /* a gauge module's Linkage pointer each */
#define PANEL_LIST   DA(0x10025020)     /* a panel window, 0x50 bytes each */
#define LAYOUT_LIST  DA(0x10010ec0)     /* a saved window layout, 0x28 bytes each */
#define WINDOW_TABLE 0x10020f00u        /* 64 x { panel window, section name[0x100] } */
#define WT_ENTRY(i)  (WINDOW_TABLE + 0x104 * (i))

#define S_IMAGE_QUALITY DA(0x1000f104)
#define S_PANELS        DA(0x1000f0fc)
#define S_GAUGE_FMT     ((const char *)(uintptr_t)DA(0x1000f118))   /* "Gauge%02d" */
#define S_IDENT         DA(0x1000f124)
#define S_VISIBLE       DA(0x1000f12c)
#define S_POSITION      DA(0x1000f134)
#define S_RATIO         DA(0x1000f140)
#define S_SIZE_Y_MM     DA(0x1000f154)
#define S_SIZE_MM       DA(0x1000f160)
#define S_FILE          DA(0x1000f168)
#define S_TITLES        DA(0x1000f170)
#define S_WINDOW_FMT    ((const char *)(uintptr_t)DA(0x1000f180))   /* "Window%02d" */
#define S_COLOURS       DA(0x1000f18c)
#define S_COLOUR_FMT    ((const char *)(uintptr_t)DA(0x1000f19c))   /* "Color%02d" */
#define S_BOUNDS        DA(0x1000f1a8)                               /* "FS6BOUNDS" */
#define S_RB            ((const char *)(uintptr_t)DA(0x1000f114))   /* "rb" */

/* ---- the functions, in retail's order ---------------------------------------------- */

static void panels_unload(void);                                 /* 0x100012a0 */
static void FS98_STDCALL windows_show_all(void);                 /* 0x10001320 */
static void FS98_STDCALL windows_hide_all(void);                 /* 0x100013a0 */
static uint32_t FS98_STDCALL windows_any_shown(void);            /* 0x10001510 */
static uint32_t FS98_STDCALL window_show(uint32_t w);            /* 0x100012e0 */
static uint32_t FS98_STDCALL window_hide(uint32_t w);            /* 0x10001300 */
static uint32_t FS98_STDCALL window_ident(uint32_t w);           /* 0x10001d40 */
static void bitmap_size(const char *path, int32_t *w, int32_t *h);   /* 0x10001d80 */
static uint32_t bitmap_load(const char *path);                   /* 0x10001e20 */
static uint32_t FS98_STDCALL panel_rebuild(uint32_t e, uint32_t w);  /* 0x10001fa0 */
static uint32_t FS98_STDCALL panel_reload_gauges(uint32_t e, uint32_t w);   /* 0x100020e0 */
static uint32_t FS98_STDCALL gauge_unload_for(uint32_t e, uint32_t w);      /* 0x100022b0 */
static uint32_t FS98_STDCALL panel_paint(uint32_t mode, uint32_t w, uint32_t arg,
                                         uint32_t rect);         /* 0x100022f0 */
static void panels_load(uint32_t aircraft);                      /* 0x10002410 */
static void panels_refresh(uint32_t aircraft);                   /* 0x10002fb0 */
static uint32_t panel_window_new(uint32_t title);                /* 0x100032a0 */
static uint32_t bounds_build(uint32_t surface);                  /* 0x100032f0 */
static void gauge_load(uint32_t e, const char *name, int32_t x, int32_t y,
                       int32_t w);                               /* 0x100034c0 */
static uint32_t FS98_STDCALL panel_free(uint32_t e, uint32_t c); /* 0x100035f0 */
static uint32_t FS98_STDCALL gauge_free(uint32_t e, uint32_t c); /* 0x10003670 */
static void remap_reset(uint32_t all);                           /* 0x100036b0 */
static void scale_24(uint32_t info, uint32_t bits, uint32_t dst);    /* 0x10003740 */
static void scale_8(uint32_t info, uint32_t bits, uint32_t dst);     /* 0x10003840 */

static uint32_t surface_from_bitmap(uint32_t info, uint32_t flags, int32_t w, int32_t h,
                                    uint32_t out, uint32_t a6, uint32_t a7,
                                    uint32_t a8);                /* 0x10005660 */
static uint32_t FS98_STDCALL surface_convert(uint32_t e, uint32_t pair, uint32_t at,
                                             uint32_t flags);    /* 0x100060d0 */
static void FS98_STDCALL blit(uint32_t dst, uint32_t src, uint32_t at_dst, uint32_t at_src,
                              uint32_t size, uint32_t flags);    /* 0x10006dc0 */
static void failures_reset_one(uint32_t rec);                    /* 0x10008db0 */
static void failures_reset(uint32_t list);                       /* 0x10009060 */
static uint32_t failure_state(uint32_t list);                    /* 0x10009090 */
static uint32_t failure_state_at(uint32_t list, uint32_t *r);
static uint32_t var_lookup_at(uint32_t v, uint32_t *r);
static void tree_op17e0_at(uint32_t e, uint32_t *r);
static void trim(uint32_t s);                                    /* 0x100090d0 */
static uint32_t token(uint32_t src, uint32_t dst, uint32_t delim);   /* 0x10009120 */
static uint32_t resource_bitmap(uint32_t hmod, uint32_t id, uint32_t out, uint32_t el,
                                uint32_t a5, uint32_t pt, uint32_t a7,
                                uint32_t scaled, uint32_t *r);   /* 0x100091a0 */
static uint32_t surfaces_free(uint32_t p, uint32_t *r);          /* 0x10009400 */
static void rotate(uint32_t pt, double angle, uint32_t out);     /* 0x10009460 */
static uint32_t panel_children_reset(uint32_t e, uint32_t x);    /* 0x10009570 */
static void dirty_set(uint32_t flags);                           /* 0x10009590 */
static void chain_register(void);                                /* 0x10009c30 */
static void chain_unregister(void);                              /* 0x10009c60 */

/* the CHAIN callbacks */
static uint32_t FS98_STDCALL cb_frame(uint32_t a, uint32_t b);       /* 0x10009860, list 2 */
static uint32_t FS98_STDCALL cb_reset(uint32_t a, uint32_t b);       /* 0x100099d0, list 1 */
static uint32_t FS98_STDCALL cb_situation(uint32_t m, uint32_t p);   /* 0x10009a90, list 0x14 */
static uint32_t FS98_STDCALL cb_engines(uint32_t a, uint32_t b);     /* 0x10009b60, list 3 */
static uint32_t FS98_STDCALL cb_command(uint32_t m, uint32_t p);     /* 0x10009be0, list 0xc */

/* 0x10001020 -- Linkage +0x04 */
static void FS98_STDCALL panels_init(void)
{
    h_load_string(0x9053, DA(0x10025340), 0x100);
    D32(0x10025008) = 0x20;
    D32(0x10025028) = 0x20;
    D32(0x10010ec8) = 0x20;
    D32(0x10025000) = 0;
    D32(0x10025004) = 0;
    D32(0x1002500c) = 4;
    D32(0x10025010) = 0;
    D32(0x10025014) = 0;
    D32(0x10025018) = 0;
    D32(0x10025020) = 0;
    D32(0x10025024) = 0;
    D32(0x1002502c) = 0x50;
    D32(0x10025030) = 0;
    D32(0x10025034) = 0;
    D32(0x10025038) = 0;
    D32(0x10010ec0) = 0;
    D32(0x10010ec4) = 0;
    D32(0x10010ecc) = 0x28;
    D32(0x10010ed0) = 0;
    D32(0x10010ed4) = 0;
    D32(0x10010ed8) = 0;
    D32(0x10010e60) = 0;
    D32(0x10010e64) = 0;
    CH(0x18, f2)(3, fs98_handle(cb_engines));
    CH(0x18, f2)(0x14, fs98_handle(cb_situation));
    CH(0x18, f2)(0xc, fs98_handle(cb_command));
    D32(0x10025568) = 1;
    h_cfg_int_get(S_PANELS, S_IMAGE_QUALITY, DA(0x10025568));
    h_cfg_int_put(S_PANELS, S_IMAGE_QUALITY, D32(0x10025568));
}

/* the element types' handlers, 0x10009e70..0x1000d340: by type (0..7), one
 * table per Linkage operation */
#define ELEMENT_FN1(x) static uint32_t FS98_STDCALL e_##x(uint32_t e);
#define ELEMENT_FN2(x) static uint32_t FS98_STDCALL e_##x(uint32_t e, uint32_t a);
#define ELEMENT_FN0(x) static uint32_t e_##x(void);
static uint32_t e_9e70(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_a170(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_ae40(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_b770(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_bbf0(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_c130(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_c720(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_d330(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_a110(uint32_t e, uint32_t *r);
static uint32_t e_adb0(uint32_t e, uint32_t *r);
static uint32_t e_b630(uint32_t e, uint32_t *r);
static uint32_t e_bb90(uint32_t e, uint32_t *r);
static uint32_t e_c0a0(uint32_t e, uint32_t *r);
static uint32_t e_c6a0(uint32_t e, uint32_t *r);
static uint32_t e_d280(uint32_t e, uint32_t *r);
static uint32_t e_9f30(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_a6f0(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_b250(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_b940(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_bd80(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_c3e0(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_ccd0(uint32_t e, uint32_t a, uint32_t *r);
static uint32_t e_9f80(uint32_t e, uint32_t *r);
static uint32_t e_a790(uint32_t e, uint32_t *r);
static uint32_t e_b280(uint32_t e, uint32_t *r);
static uint32_t e_b9a0(uint32_t e, uint32_t *r);
static uint32_t e_be10(uint32_t e, uint32_t *r);
static uint32_t e_c460(uint32_t e, uint32_t *r);
static uint32_t e_cda0(uint32_t e, uint32_t *r);
static uint32_t e_a470(uint32_t e, uint32_t *r);
static uint32_t e_b1a0(uint32_t e, uint32_t *r);
static uint32_t e_b860(uint32_t e, uint32_t *r);
static uint32_t e_bd30(uint32_t e, uint32_t *r);
static uint32_t e_c300(uint32_t e, uint32_t *r);
static uint32_t e_cbf0(uint32_t e, uint32_t *r);
ELEMENT_FN1(9f20)
static uint32_t e_a070(uint32_t e, uint32_t *r);
static uint32_t e_acf0(uint32_t e, uint32_t *r);
static uint32_t e_b580(uint32_t e, uint32_t *r);
static uint32_t e_bae0(uint32_t e, uint32_t *r);
static uint32_t e_bff0(uint32_t e, uint32_t *r);
static uint32_t e_c5f0(uint32_t e, uint32_t *r);
static uint32_t e_d1d0(uint32_t e, uint32_t *r);




ELEMENT_FN0(a140) ELEMENT_FN0(ae10) ELEMENT_FN0(b740) ELEMENT_FN0(bbc0)
ELEMENT_FN0(c100) ELEMENT_FN0(c6f0) ELEMENT_FN0(d300) ELEMENT_FN0(d340)

/* an element: +0x00 its type, +0x20 its gauge's header, +0x24 its parent,
 * +0x28 its children (a null-ended array), +0x2c its failures, +0x30 its
 * image flags, +0x34 its dirty flags */
#define EL_TYPE(e)     R32(e, 0x00)
#define EL_GAUGE(e)    R32(e, 0x20)
#define EL_PARENT(e)   R32(e, 0x24)
#define EL_CHILDREN(e) R32(e, 0x28)

/* 0x10001140 -- Linkage +0x08 */
static void FS98_STDCALL panels_deinit(void)
{
    CH(0x1c, f2)(3, fs98_handle(cb_engines));
    CH(0x1c, f2)(0x14, fs98_handle(cb_situation));
    CH(0x1c, f2)(0xc, fs98_handle(cb_command));
    h_list_free(GAUGE_LIST);
    h_list_free(PANEL_LIST);
    h_list_free(LAYOUT_LIST);
}

/* 0x100011b0 -- Linkage +0x18: the aircraft `a` is in.  Its panel file
 * (ACONTAIN key 6) is compared with the last one's: the same file only
 * refreshes the windows, another unloads the panel and loads the new. */
static uint32_t FS98_STDCALL panels_aircraft(uint32_t a)
{
    if (AC(0x30, f4)(a, 6, DA(0x10010c50), 0x104) == 0)
        return 0;
    h_busy(1);
    if (h_strcmp(DA(0x10010c50), DA(0x10010d58)) == 0) {
        panels_refresh(a);
    } else {
        h_strcpy(DA(0x10010d58), DA(0x10010c50));
        if (D32(0x10010e94) == 0)
            h_list_reset(LAYOUT_LIST);
        panels_unload();
        G16(0xb02) = 0;
        G16(0xb04) = 0;
        G32(0xb10) = 0;
        G32(0xb14) = 0;
        panels_load(a);
        chain_register();
        CH(0x20, f3)(0x14, 0x70, 0);
    }
    D32(0x10010e94) = 0;
    return h_busy(0);
}

/* 0x100012a0 */
static void panels_unload(void)
{
    windows_hide_all();
    chain_unregister();
    h_list_walk(GAUGE_LIST, 0, gauge_free);
    h_list_walk(PANEL_LIST, 0, panel_free);
}

/* 0x100012e0 -- Linkage +0x20: show a panel window */
static uint32_t FS98_STDCALL window_show(uint32_t w)
{
    R32(w, 8) |= 0x80000001;
    return h_window_update(w);
}

/* 0x10001300 -- Linkage +0x24: hide one */
static uint32_t FS98_STDCALL window_hide(uint32_t w)
{
    R32(w, 8) &= 0x7ffffffe;
    return h_window_update(w);
}

/* 0x10001320 -- Linkage +0x28: show every panel window that was shown
 * (bit 0) and is not kept off (bit 30) */
static void FS98_STDCALL windows_show_all(void)
{
    uint32_t list, n, i, f;

    WN(0x80, f3)(fs98_handle(&list), fs98_handle(&n), 2);
    for (i = 0; i < n; i++) {
        f = R32(R32(list, 4 * i), 8);
        if ((f & 0x40000000) == 0 && (f & 1) != 0) {
            R32(R32(list, 4 * i), 8) = f | 0x80000001;
            h_window_update(R32(list, 4 * i));
        }
    }
    h_free(&list);
}

/* 0x100013a0 -- Linkage +0x2c: hide every shown one, leaving bit 0 */
static void FS98_STDCALL windows_hide_all(void)
{
    uint32_t list, n, i, f;

    WN(0x80, f3)(fs98_handle(&list), fs98_handle(&n), 2);
    for (i = 0; i < n; i++) {
        f = R32(R32(list, 4 * i), 8);
        if ((f & 0x40000000) == 0 && (f & 0x80000000) != 0) {
            R32(R32(list, 4 * i), 8) = f & 0x7fffffff;
            h_window_update(R32(list, 4 * i));
        }
    }
    h_free(&list);
}

/* 0x10001420 -- Linkage +0x30: toggle the panel */
static void FS98_STDCALL windows_toggle(void)
{
    if (windows_any_shown())
        windows_hide_all();
    else
        windows_show_all();
}

/* 0x10001440 -- Linkage +0x34: GLOBAL's display options to every panel
 * window's flags */
static void FS98_STDCALL windows_options(void)
{
    uint32_t list, n, i, w;

    WN(0x80, f3)(fs98_handle(&list), fs98_handle(&n), 2);
    for (i = 0; i < n; i++) {
        w = R32(list, 4 * i);
        if (G32(0x1224) != 0)
            R32(w, 8) &= 0xfff7ffff;
        else
            R32(w, 8) |= 0x80000;
        w = R32(list, 4 * i);
        if (G32(0x1228) != 0)
            R32(w, 8) |= 0x800;
        else
            R32(w, 8) &= 0xfffff7ff;
        h_window_update(R32(list, 4 * i));
    }
    h_free(&list);
}

/* 0x10001510 -- Linkage +0x38: is any panel window shown? */
static uint32_t FS98_STDCALL windows_any_shown(void)
{
    uint32_t list, n, i, any = 0, f;

    WN(0x80, f3)(fs98_handle(&list), fs98_handle(&n), 2);
    for (i = 0; i < n; i++) {
        f = R32(R32(list, 4 * i), 8);
        if ((f & 0x40000000) == 0 && (f & 0x80000000) != 0)
            any = 1;
    }
    h_free(&list);
    return any;
}

/* 0x10001950 -- Linkage +0x3c: an element's failures and dirty flags */
/* What retail leaves (.text+0x1950): ecx 1; edx GLOBAL if flag bit 0 is set, else what the last even-typed failure record stored, else
 * the caller's; eax 0 (the list pointer if the list has no record) with the flags in al, GLOBAL if flag bit 1 is set. */
static void element_failures_at(uint32_t e, uint32_t *r)
{
    failures_reset(R32(e, 0x2c));
    dirty_set(R32(e, 0x34));
    if (r) {
        const uint32_t list = R32(e, 0x2c), flags = R32(e, 0x34);
        uint32_t p, eax = list;

        if (list != 0 && R32(list, 0) != 0) {
            eax = 0;
            for (p = list; R32(p, 0) != 0; p += 0xc)
                if (R32(p, 0) - 2 <= 16 && !(R32(p, 0) & 1))
                    r[LEFT_EDX] = R32(p, 8);
        }
        r[LEFT_EAX] = flags & 2 ? GLOBAL : (eax & ~0xffu) | (flags & 0xff);
        r[LEFT_ECX] = 1;
        if (flags & 1)
            r[LEFT_EDX] = GLOBAL;
    }
}

static __attribute__((unused)) uint32_t FS98_STDCALL element_failures(uint32_t e)
{
    element_failures_at(e, NULL);
    return 0;
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL element_failures_left(uint32_t e, uint32_t *r)
{
    element_failures_at(e, r);
}
FS98_LEFT(element_failures_abi, element_failures_left, 1, 8);
void FS98_STDCALL element_failures_abi(uint32_t e);
#endif

/* 0x10001580 -- Linkage +0x40: install an element (its gauge's header's
 * +0x28 is `a`) */
static uint32_t element_install_at(uint32_t e, uint32_t a, uint32_t *r)
{
    if (e == 0)
        return 0;
    R32(EL_GAUGE(e), 0x28) = a;
    if (r) {
        r[LEFT_EAX] = e;
        r[LEFT_ECX] = a;
        r[LEFT_EDX] = EL_TYPE(e);
    }
    switch (EL_TYPE(e)) {
    case 0: return e_9e70(e, a, r);
    case 1: return e_a170(e, a, r);
    case 2: return e_ae40(e, a, r);
    case 3: return e_b770(e, a, r);
    case 4: return e_bbf0(e, a, r);
    case 5: return e_c130(e, a, r);
    case 6: return e_c720(e, a, r);
    case 7: return e_d330(e, a, r);
    }
    return e;
}

static __attribute__((unused)) uint32_t FS98_STDCALL element_install(uint32_t e, uint32_t a)
{
    return element_install_at(e, a, NULL);
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL element_install_left(uint32_t e, uint32_t a, uint32_t *r)
{
    r[LEFT_EAX] = e;                         /* a null element: eax 0, ecx and edx kept */
    element_install_at(e, a, r);
}
FS98_LEFT(element_install_abi, element_install_left, 2, 12);
void FS98_STDCALL element_install_abi(uint32_t e, uint32_t a);
#endif

/* 0x10001610 -- Linkage +0x44: clear an element's image flags' top bit */
static __attribute__((used)) uint32_t FS98_STDCALL element_unmark(uint32_t e)
{
    if (e != 0)
        R32(e, 0x30) &= 0x7fffffff;
    return e;
}

FS98_KEEP_ECX_EDX(element_unmark_entry, "_element_unmark@4", 4)
uint32_t FS98_STDCALL element_unmark_entry(uint32_t e);

/* 0x10001630 -- Linkage +0x48 */
static uint32_t element_op48_at(uint32_t e, uint32_t *r)
{
    if (r) {
        r[LEFT_EAX] = e;
        r[LEFT_ECX] = EL_TYPE(e);
    }
    switch (EL_TYPE(e)) {
    case 0: return e_9f20(e);
    case 1: return e_a470(e, r);
    case 2: return e_b1a0(e, r);
    case 3: return e_b860(e, r);
    case 4: return e_bd30(e, r);
    case 5: return e_c300(e, r);
    case 6: return e_cbf0(e, r);
    case 7: return e_9f20(e);
    }
    return e;
}

static __attribute__((unused)) uint32_t FS98_STDCALL element_op48(uint32_t e)
{
    return element_op48_at(e, NULL);
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL element_op48_left(uint32_t e, uint32_t *r)
{
    element_op48_at(e, r);
}
FS98_LEFT(element_op48_abi, element_op48_left, 1, 8);
void FS98_STDCALL element_op48_abi(uint32_t e);
#endif

/* 0x100016b0 -- Linkage +0x4c */
static uint32_t element_op4c_at(uint32_t e, uint32_t a, uint32_t *r)
{
    /* the argument passes through ecx for the even kinds, through edx for the odd ones */
    if (r) {
        r[LEFT_EAX] = e;
        r[LEFT_ECX] = EL_TYPE(e);
        if (EL_TYPE(e) < 8)
            r[EL_TYPE(e) & 1 ? LEFT_EDX : LEFT_ECX] = a;
    }
    switch (EL_TYPE(e)) {
    case 0: return e_9f30(e, a, r);
    case 1: return e_a6f0(e, a, r);
    case 2: return e_b250(e, a, r);
    case 3: return e_b940(e, a, r);
    case 4: return e_bd80(e, a, r);
    case 5: return e_c3e0(e, a, r);
    case 6: return e_ccd0(e, a, r);
    case 7: return e_d330(e, a, NULL);
    }
    return e;
}

static __attribute__((unused)) uint32_t FS98_STDCALL element_op4c(uint32_t e, uint32_t a)
{
    return element_op4c_at(e, a, NULL);
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL element_op4c_left(uint32_t e, uint32_t a, uint32_t *r)
{
    element_op4c_at(e, a, r);
}
FS98_LEFT(element_op4c_abi, element_op4c_left, 2, 12);
void FS98_STDCALL element_op4c_abi(uint32_t e, uint32_t a);
#endif

/* 0x10001760 -- Linkage +0x50 */
static uint32_t element_op50_at(uint32_t e, uint32_t *r)
{
    if (r) {
        r[LEFT_EAX] = e;
        r[LEFT_ECX] = EL_TYPE(e);
    }
    switch (EL_TYPE(e)) {
    case 0: return e_9f80(e, r);
    case 1: return e_a790(e, r);
    case 2: return e_b280(e, r);
    case 3: return e_b9a0(e, r);
    case 4: return e_be10(e, r);
    case 5: return e_c460(e, r);
    case 6: return e_cda0(e, r);
    case 7: return e_9f20(e);
    }
    return e;
}

static __attribute__((unused)) uint32_t FS98_STDCALL element_op50(uint32_t e)
{
    return element_op50_at(e, NULL);
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL element_op50_left(uint32_t e, uint32_t *r)
{
    element_op50_at(e, r);
}
FS98_LEFT(element_op50_abi, element_op50_left, 1, 8);
void FS98_STDCALL element_op50_abi(uint32_t e);
#endif

/* 0x100017e0 */
static uint32_t element_op17e0(uint32_t e, uint32_t *r)
{
    if (e == 0)
        return 0;
    if (r) {
        r[LEFT_EAX] = e;
        r[LEFT_ECX] = EL_TYPE(e);
    }
    switch (EL_TYPE(e)) {
    case 0: return e_a070(e, r);
    case 1: return e_acf0(e, r);
    case 2: return e_b580(e, r);
    case 3: return e_bae0(e, r);
    case 4: return e_bff0(e, r);
    case 5: return e_c5f0(e, r);
    case 6: return e_d1d0(e, r);
    case 7: return e_9f20(e);
    }
    return e;
}

/* 0x10001860 -- Linkage +0x58 */
static uint32_t element_op58_at(uint32_t e, uint32_t *r)
{
    if (r) {
        r[LEFT_EAX] = e;
        r[LEFT_ECX] = EL_TYPE(e);
    }
    switch (EL_TYPE(e)) {
    case 0: return e_a110(e, r);
    case 1: return e_adb0(e, r);
    case 2: return e_b630(e, r);
    case 3: return e_bb90(e, r);
    case 4: return e_c0a0(e, r);
    case 5: return e_c6a0(e, r);
    case 6: return e_d280(e, r);
    case 7: return e_9f20(e);
    }
    return e;
}

static __attribute__((unused)) uint32_t FS98_STDCALL element_op58(uint32_t e)
{
    return element_op58_at(e, NULL);
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL element_op58_left(uint32_t e, uint32_t *r)
{
    element_op58_at(e, r);
}
FS98_LEFT(element_op58_abi, element_op58_left, 1, 8);
void FS98_STDCALL element_op58_abi(uint32_t e);
#endif

/* 0x100018e0 -- Linkage +0x5c: by type alone */
static uint32_t FS98_STDCALL element_op5c(uint32_t type)
{
    switch (type) {
    case 0: return e_a140();
    case 1: return e_ae10();
    case 2: return e_b740();
    case 3: return e_bbc0();
    case 4: return e_c100();
    case 5: return e_c6f0();
    case 6: return e_d300();
    case 7: return e_d340();
    }
    return type;
}

/* 0x10001970 -- Linkage +0x60: a tree's failures, parents set on the way */
/* A null element keeps all; else the last element walked leaves ecx and edx, and eax is 0 after a child array, empty or not. */
static void tree_failures_at(uint32_t e, uint32_t *r)
{
    uint32_t c;

    if (e == 0)
        return;
    element_failures_at(e, r);
    c = EL_CHILDREN(e);
    if (c == 0)
        return;
    while (M32(c) != 0) {
        tree_failures_at(M32(c), r);
        R32(M32(c), 0x24) = e;
        c += 4;
    }
    if (r)
        r[LEFT_EAX] = 0;
}

static __attribute__((unused)) uint32_t FS98_STDCALL tree_failures(uint32_t e)
{
    tree_failures_at(e, NULL);
    return 0;
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL tree_failures_left(uint32_t e, uint32_t *r)
{
    tree_failures_at(e, r);
}
FS98_LEFT(tree_failures_abi, tree_failures_left, 1, 8);
void FS98_STDCALL tree_failures_abi(uint32_t e);
#endif

/* 0x100019b0 -- Linkage +0x64: install a tree */
/* As tree_failures_at, with the install routine's leftovers for the element's own. */
static void tree_install_at(uint32_t e, uint32_t a, uint32_t *r)
{
    uint32_t c;

    if (e == 0)
        return;
    element_install_at(e, a, r);
    c = EL_CHILDREN(e);
    if (c == 0)
        return;
    while (M32(c) != 0) {
        tree_install_at(M32(c), a, r);
        R32(M32(c), 0x24) = e;
        c += 4;
    }
    if (r)
        r[LEFT_EAX] = 0;
}

static __attribute__((unused)) uint32_t FS98_STDCALL tree_install(uint32_t e, uint32_t a)
{
    tree_install_at(e, a, NULL);
    return 0;
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL tree_install_left(uint32_t e, uint32_t a, uint32_t *r)
{
    tree_install_at(e, a, r);
}
FS98_LEFT(tree_install_abi, tree_install_left, 2, 12);
void FS98_STDCALL tree_install_abi(uint32_t e, uint32_t a);
#endif

/* 0x100019f0 */
static uint32_t FS98_STDCALL tree_unmark(uint32_t e)
{
    uint32_t c;

    if (e == 0)
        return 0;
    R32(e, 0x30) &= 0x7fffffff;
    c = EL_CHILDREN(e);
    if (c == 0)
        return 0;
    while (M32(c) != 0) {
        tree_unmark(M32(c));
        c += 4;
    }
    return 0;
}

/* 0x10001a30 -- Linkage +0x68 */
static uint32_t FS98_STDCALL tree_unmark_entry(uint32_t e)
{
    if (e != 0)
        return tree_unmark(e);
    return e;
}

/* 0x10001a50 -- Linkage +0x6c */
/* As tree_install_at. */
static void tree_op48_at(uint32_t e, uint32_t *r)
{
    uint32_t c;

    if (e == 0)
        return;
    element_op48_at(e, r);
    c = EL_CHILDREN(e);
    if (c == 0)
        return;
    while (M32(c) != 0) {
        tree_op48_at(M32(c), r);
        c += 4;
    }
    if (r)
        r[LEFT_EAX] = 0;
}

static __attribute__((unused)) uint32_t FS98_STDCALL tree_op48(uint32_t e)
{
    tree_op48_at(e, NULL);
    return 0;
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL tree_op48_left(uint32_t e, uint32_t *r)
{
    tree_op48_at(e, r);
}
FS98_LEFT(tree_op48_abi, tree_op48_left, 1, 8);
void FS98_STDCALL tree_op48_abi(uint32_t e);
#endif

/* 0x10001a80 -- Linkage +0x70 */
/* As tree_install_at. */
static void tree_op4c_at(uint32_t e, uint32_t a, uint32_t *r)
{
    uint32_t c;

    if (e == 0)
        return;
    element_op4c_at(e, a, r);
    c = EL_CHILDREN(e);
    if (c == 0)
        return;
    while (M32(c) != 0) {
        tree_op4c_at(M32(c), a, r);
        c += 4;
    }
    if (r)
        r[LEFT_EAX] = 0;
}

static __attribute__((unused)) uint32_t FS98_STDCALL tree_op4c(uint32_t e, uint32_t a)
{
    tree_op4c_at(e, a, NULL);
    return 0;
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL tree_op4c_left(uint32_t e, uint32_t a, uint32_t *r)
{
    tree_op4c_at(e, a, r);
}
FS98_LEFT(tree_op4c_abi, tree_op4c_left, 2, 12);
void FS98_STDCALL tree_op4c_abi(uint32_t e, uint32_t a);
#endif

/* 0x10001ac0 -- Linkage +0x74: a failed element (3) is not drawn, a
 * blanked one (4) hides its children too */
/* A null element keeps all.  State 3 is not drawn and leaves 3 in eax; state 4 hides the children; a child array, empty or
 * not, leaves eax 0. */
static void tree_op50_at(uint32_t e, uint32_t *r)
{
    uint32_t c, k;

    if (e == 0)
        return;
    k = failure_state_at(R32(e, 0x2c), r);
    if (r)
        r[LEFT_EAX] = k;
    if (k != 3)
        element_op50_at(e, r);
    if (k == 4)
        return;
    c = EL_CHILDREN(e);
    if (c == 0)
        return;
    while (M32(c) != 0) {
        tree_op50_at(M32(c), r);
        c += 4;
    }
    if (r)
        r[LEFT_EAX] = 0;
}

static __attribute__((unused)) uint32_t FS98_STDCALL tree_op50(uint32_t e)
{
    tree_op50_at(e, NULL);
    return 0;
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL tree_op50_left(uint32_t e, uint32_t *r)
{
    tree_op50_at(e, r);
}
FS98_LEFT(tree_op50_abi, tree_op50_left, 1, 8);
void FS98_STDCALL tree_op50_abi(uint32_t e);
#endif

/* 0x10001b10 -- Linkage +0x78 (and +0x54 through 0x10001b50): children
 * first */
/* A null element keeps all; else the element's own routine, which runs last, leaves them. */
static void tree_op17e0_at(uint32_t e, uint32_t *r)
{
    uint32_t c;

    if (e == 0)
        return;
    c = EL_CHILDREN(e);
    if (c != 0)
        while (M32(c) != 0) {
            tree_op17e0_at(M32(c), r);
            c += 4;
        }
    element_op17e0(e, r);
}

static uint32_t FS98_STDCALL tree_op17e0(uint32_t e)
{
    tree_op17e0_at(e, NULL);
    return 0;
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL tree_op17e0_left(uint32_t e, uint32_t *r)
{
    tree_op17e0_at(e, r);
}
FS98_LEFT(tree_op17e0_abi, tree_op17e0_left, 1, 8);
void FS98_STDCALL tree_op17e0_abi(uint32_t e);
#endif

/* 0x10001b50 -- Linkage +0x54: +0x78 with eax loaded with the element first, so a null one leaves 0 */
static __attribute__((unused)) uint32_t FS98_STDCALL tree_op17e0_entry(uint32_t e)
{
    return tree_op17e0(e);
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL tree_op17e0_entry_left(uint32_t e, uint32_t *r)
{
    r[LEFT_EAX] = e;
    tree_op17e0_at(e, r);
}
FS98_LEFT(tree_op17e0_entry_abi, tree_op17e0_entry_left, 1, 8);
void FS98_STDCALL tree_op17e0_entry_abi(uint32_t e);
#endif

/* 0x10001b60 -- Linkage +0x7c: children first */
/* As tree_op17e0_at. */
static void tree_op58_at(uint32_t e, uint32_t *r)
{
    uint32_t c;

    if (e == 0)
        return;
    c = EL_CHILDREN(e);
    if (c != 0)
        while (M32(c) != 0) {
            tree_op58_at(M32(c), r);
            c += 4;
        }
    element_op58_at(e, r);
}

static __attribute__((unused)) uint32_t FS98_STDCALL tree_op58(uint32_t e)
{
    tree_op58_at(e, NULL);
    return 0;
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL tree_op58_left(uint32_t e, uint32_t *r)
{
    tree_op58_at(e, r);
}
FS98_LEFT(tree_op58_abi, tree_op58_left, 1, 8);
void FS98_STDCALL tree_op58_abi(uint32_t e);
#endif

/* 0x10001ba0 -- Linkage +0x80: a gauge's mouse rectangles scaled by its
 * header's +0x34/+0x38 and placed at `pt` */
static uint32_t FS98_STDCALL mouse_place(uint32_t m, uint32_t hdr, uint32_t pt)
{
    float sx = RF(hdr, 0x34), sy = RF(hdr, 0x38);
    uint32_t r;

    R32(m, 4) = FTOL(FI(R32(m, 4)) * sx);
    R32(m, 8) = FTOL(FI(R32(m, 8)) * sy);
    R32(m, 0xc) = R32(pt, 0);
    R32(m, 0x10) = R32(pt, 4);
    for (r = m + 0x2c; R32(r, 0) != 0; r += 0x2c) {
        R32(r, 4) = FTOL(FI(R32(r, 4)) * sx);
        R32(r, 8) = FTOL(FI(R32(r, 8)) * sy);
        R32(r, 0xc) = FTOL(FI(R32(r, 0xc)) * sx);
        R32(r, 0x10) = FTOL(FI(R32(r, 0x10)) * sy);
    }
    return R32(r, 0);
}

/* 0x10001c40 -- Linkage +0x84: register a gauge's mouse rectangles with its
 * window, at the gauge's place */
static uint32_t FS98_STDCALL mouse_add(uint32_t m, uint32_t hdr)
{
    return h_child_add(R32(hdr, 0x3c), m, R32(hdr, 0x44) + R32(m, 4),
                       R32(hdr, 0x48) + R32(m, 8));
}

/* 0x10001c70 -- Linkage +0x88 */
static uint32_t FS98_STDCALL mouse_remove(uint32_t m, uint32_t hdr)
{
    return h_child_remove(R32(hdr, 0x3c), m);
}

/* 0x10001c90 -- Linkage +0x8c: toggle the panel window whose ident is `id`;
 * 1 if there was one */
static uint32_t FS98_STDCALL window_toggle(uint32_t id)
{
    uint32_t list, n, i, k, any = 0, w;

    WN(0x80, f3)(fs98_handle(&list), fs98_handle(&n), 2);
    for (i = 0; i < n; i++) {
        k = window_ident(R32(list, 4 * i));
        if (k != 0xffffffff && id == k) {
            w = R32(list, 4 * i);
            if (R32(w, 8) & 0x80000000)
                window_hide(w);
            else
                window_show(w);
            any = 1;
        }
    }
    h_free(&list);
    return any;
}

/* 0x10001d20 -- Linkage +0x90: post a command */
static uint32_t FS98_STDCALL post_command(uint32_t a, uint32_t b)
{
    return h_post(a, b);
}

/* 0x10001d40 -- a panel window's ident, or -1 if it is not in the table.
 * Retail reads each entry's window through the entry without checking it:
 * a window past the loaded ones faults on a null entry, as here.
 * RETAIL BUG (kept): PANEL-WINDOW-IDENT -- each entry's window is read through the entry unchecked. */
static uint32_t FS98_STDCALL window_ident(uint32_t w)
{
    uint32_t a, i = 0;

    for (a = WINDOW_TABLE; a < 0x10025000u; a += 0x104, i++)
        if (R32(D32(a), 4) == w)
            return R32(D32(WT_ENTRY(i)), 0);
    return 0xffffffff;
}

/* 0x10001d80 -- a .BMP's width and height, or 1 and 1 */
static void bitmap_size(const char *path, int32_t *w, int32_t *h)
{
    BITMAPFILEHEADER fh;
    BITMAPINFOHEADER ih;
    FILE *f;

    *w = 1;
    *h = 1;
    f = fopen(path, S_RB);
    if (f == NULL)
        return;
    if (fread(&fh, 0xe, 1, f) != 0 && fh.bfType == 0x4d42 &&
        fread(&ih, 0x28, 1, f) != 0 && ih.biSize == 0x28) {
        *w = ih.biWidth;
        *h = ih.biHeight;
    }
    fclose(f);
}

/* 0x10001e20 -- a .BMP into one host block: its BITMAPINFOHEADER, the
 * palette for 8 bits, then the bits.  0 on any failure.  A file that does
 * not open is passed to fclose as retail passes it. */
static uint32_t bitmap_load(const char *path)
{
    BITMAPFILEHEADER fh;
    BITMAPINFOHEADER ih;
    uint32_t blk = 0, bits, size, n;
    FILE *f;

    f = fopen(path, S_RB);
    if (f == NULL)
        goto fail;
    if (fread(&fh, 0xe, 1, f) == 0 || fh.bfType != 0x4d42)
        goto fail;
    if (fread(&ih, 0x28, 1, f) == 0 || ih.biSize != 0x28)
        goto fail;
    size = fh.bfSize - fh.bfOffBits + 0x28;
    if (ih.biBitCount == 8)
        size += 0x400;
    h_alloc(1, size, &blk, 1);
    if (blk == 0)
        goto fail;
    h_memmove(blk, &ih, 0x28);
    bits = R32(blk, 0) + blk;
    if (R16(blk, 0xe) == 8) {
        R32(blk, 0x20) = 0x100;
        bits += 0x400;
        if (R16(blk, 0xe) == 8 && fread((void *)(uintptr_t)(blk + 0x28), 0x400, 1, f) == 0)
            goto fail;
    }
    fseek(f, fh.bfOffBits, 0);
    n = fread((void *)(uintptr_t)bits, 1, fh.bfSize - fh.bfOffBits, f);
    if (n != fh.bfSize - fh.bfOffBits)
        goto fail;
    fclose(f);
    return blk;
fail:
    /* RETAIL BUG (kept): PANEL-FCLOSE -- f is NULL when the file did not open, and is passed to fclose. */
    fclose(f);
    h_free(&blk);
    return 0;
}

/* 0x10001fa0 -- a panel window walk (0x10025020, context the window): its
 * surfaces rebuilt at the window's new size from its bitmap */
static uint32_t FS98_STDCALL panel_rebuild(uint32_t e, uint32_t ctx)
{
    uint32_t w = R32(e, 4), bmp, s, r;
    int32_t width;

    if (ctx != w)
        return 0;
    h_free(w + 0x10);
    R32(w, 0x10) = 0;
    surfaces_free(e + 8, NULL);
    r = D32(0x1002503c);
    if (r != 0) {
        R32(w, 0x68) = R32(r, 8) - R32(r, 0);
        R32(w, 0x70) = R32(w, 0x68);
        r = D32(0x1002503c);
        R32(w, 0x6c) = R32(r, 0xc) - R32(r, 4);
        R32(w, 0x74) = R32(w, 0x6c);
    }
    h_window_update(w);
    panel_children_reset(e, 0);
    bmp = bitmap_load((const char *)(uintptr_t)R32(e, 0x4c));
    surface_from_bitmap(bmp, 0, R32(w, 0x84), R32(w, 0x88), e + 0xc, 0, 0, 0);
    s = R32(e, 0xc);
    R32(e, 8) = s;
    width = R32(e, 0x18);
    R32(e, 0x1c) = pn_div((uint32_t)width * R32(bmp, 8), R32(bmp, 4));
    RF(e, 0x20) = FI(R32(w, 0x84)) / FI(R32(bmp, 4));
    RF(e, 0x24) = FI(R32(w, 0x88)) / FI(R32(bmp, 8));
    RF(e, 0x28) = FI(R32(w, 0x84)) / FI(width);
    RF(e, 0x2c) = FI(R32(w, 0x88)) / FI(R32(e, 0x1c));
    R32(w, 0x10) = bounds_build(s);
    h_window_update(w);
    h_free(&bmp);
    return 0;
}

/* 0x100020e0 -- a panel window walk (0x10025020, context the window): its
 * gauges loaded again from the panel file.  The section is the window's
 * title unless the table names the window. */
static uint32_t FS98_STDCALL panel_reload_gauges(uint32_t e, uint32_t ctx)
{
    char cfg[0x104], val[0x100], name[0x100], tok[0x100], key[0x28];
    uint32_t w = R32(e, 4), sect, i, n, p;
    int32_t x, y, wd;

    if (ctx != w)
        return 0;
    if (AC(0x30, f4)(D32(0x10020ee0), 6, fs98_handle(cfg), 0x104) == 0)
        return 0;
    n = D32(0x10010e6c);
    sect = R32(w, 0);
    for (i = 0; i < n; i++)
        if (R32(D32(WT_ENTRY(i)), 4) == w) {
            sect = DA(WT_ENTRY(i) + 4);
            break;
        }
    i = 0;
    sprintf(key, S_GAUGE_FMT, i);
    val[0] = 0;
    if (h_profile_string(sect, key, val, 0x100, cfg, 0x24) == 0)
        return 0;
    do {
        p = token(fs98_handle(val), fs98_handle(name), 0x2c);
        p = token(p, fs98_handle(tok), 0x2c);
        x = atoi(tok);
        p = token(p, fs98_handle(tok), 0x2c);
        y = atoi(tok);
        if (p != 0) {
            token(p, fs98_handle(tok), 0x2c);
            wd = atoi(tok);
        } else {
            wd = 0;
        }
        gauge_load(e, name, x, y, wd);
        i++;
        sprintf(key, S_GAUGE_FMT, i);
        val[0] = 0;
    } while (h_profile_string(sect, key, val, 0x100, cfg, 0x24) != 0);
    return 0;
}

/* 0x100022b0 -- a gauge walk (0x10025000, context a panel window): the
 * window's gauges unloaded */
static uint32_t FS98_STDCALL gauge_unload_for(uint32_t e, uint32_t ctx)
{
    uint32_t hdr = R32(M32(e), 0x18);

    if (ctx == R32(R32(hdr, 0x40), 4)) {
        CALL(hdr, 0x24, f0)();
        h_module_release(e);
        h_list_remove(GAUGE_LIST, e);
    }
    return 0;
}

/* 0x100022f0 -- a panel window's paint callback (its record's +0x18).
 * Mode 1 with a nonzero low word, or 3, on a shown window whose size has
 * changed, or 3 before its bounds exist, rebuilds the window: its gauges
 * unloaded, its surfaces remade at the new size, the gauges loaded again.
 * Returns what retail leaves in eax: the nesting count when nested, else
 * the rectangle, or the busy cursor's result after a rebuild. */
static uint32_t FS98_STDCALL panel_paint(uint32_t mode, uint32_t w, uint32_t arg,
                                         uint32_t rect)
{
    uint32_t first, resized;

    if (D32(0x10010e70) != 0)
        return D32(0x10010e70);
    first = R32(w, 0x10) == 0 && mode == 3;
    resized = 0;
    if (((mode == 1 && (arg & 0xffff) != 0) || mode == 3) && (R32(w, 8) & 0x80000000) &&
        (R32(rect, 8) - R32(rect, 0) != R32(w, 0x60) ||
         R32(rect, 0xc) - R32(rect, 4) != R32(w, 0x64)))
        resized = 1;
    if (!first && !resized && D32(0x10010e68) == 0)
        return rect;
    D32(0x1002503c) = rect;
    h_busy(1);
    D32(0x10010e70)++;
    h_list_walk(GAUGE_LIST, w, gauge_unload_for);
    h_list_walk(PANEL_LIST, w, panel_rebuild);
    h_list_walk(PANEL_LIST, w, panel_reload_gauges);
    CH(0x20, f3)(0x14, 0x70, 0);
    D32(0x10010e70)--;
    return h_busy(0);
}

/* 0x10002410 -- load the panel of aircraft `a`: the 8-bit colours into
 * HG2D's palette, each [WindowNN] of [Window Titles] as a panel window (its
 * layout from a saved situation when its ident has one, else from the
 * file), then every window's gauges.
 *
 * Kept from retail: a window with no layout of its own takes its size
 * relative to the first window's SIZE_MM; a window the table does not
 * name looks for gauges in the section named by its title and, should it
 * find any, loads them into the last panel window seen (`e`, which retail
 * leaves in ebp; before any it is whatever ebp held, here 0).
 * Not reproduced (PANEL-LOAD-WINDOW): that stale ebp before a panel record is seen -- ours uses 0. */
static void panels_load(uint32_t a)
{
    char cfg[0x104], prof[0x100], val[0x100], title[0x100], file[0x100], path[0x104];
    char tok[0x100], name[0x100], key[0x28];
    uint32_t i, n, w, e = 0, f, s, layout, bmp = 0, list, nlist, k, sect, p, dst;
    int32_t width, height, pos, visible, ident, x, y, wd;
    double size, size0 = 0, size_y, ratio;

    if (AC(0x30, f4)(a, 5, fs98_handle(prof), 0x100) == 0)
        return;
    if (AC(0x30, f4)(a, 6, fs98_handle(cfg), 0x104) == 0)
        return;
    D32(0x10020ee0) = a;

    /* [8 Bit Colors]: up to 32 into the palette's 0x80.. */
    for (i = 0; i < 0x20; i++) {
        sprintf(key, S_COLOUR_FMT, i);
        val[0] = 0;
        if (h_profile_string(S_COLOURS, key, val, 0x100, cfg, 0x24) == 0)
            break;
        p = token(fs98_handle(val), fs98_handle(tok), 0x2c);
        D8(0x10025040 + 3 * i) = (uint8_t)atoi(tok);
        p = token(p, fs98_handle(tok), 0x2c);
        D8(0x10025041 + 3 * i) = (uint8_t)atoi(tok);
        token(p, fs98_handle(tok), 0x2c);
        D8(0x10025042 + 3 * i) = (uint8_t)atoi(tok);
    }
    n = i;
    dst = R32(HG2D, 0x8c) + (0xa0 - n) * 3;
    for (k = 0; k < n; k++) {
        M8(dst + 3 * k) = D8(0x10025040 + 3 * k);
        M8(dst + 3 * k + 1) = D8(0x10025041 + 3 * k);
        M8(dst + 3 * k + 2) = D8(0x10025042 + 3 * k);
    }
    HG(0x64, f0)();
    HG(0x5c, f0)();
    HG(0x64, f0)();
    remap_reset(1);

    /* the windows */
    i = 0;
    sprintf(key, S_WINDOW_FMT, i);
    title[0] = 0;
    if (h_profile_string(S_TITLES, key, title, 0x100, cfg, 0x24) != 0) {
        for (;;) {
            if (i >= 0x40)
                break;
            file[0] = 0;
            h_profile_string(key, S_FILE, file, 0x100, cfg, 0x24);
            h_path_join(path, 0, prof, file);
            size = 100.0;
            h_profile_num(key, S_SIZE_MM, &size, cfg, 0x24);
            size_y = -1.0;
            h_profile_num(key, S_SIZE_Y_MM, &size_y, cfg, 0x24);
            if (i == 0)
                size0 = size;
            ratio = 1.0;
            h_profile_num(key, S_RATIO, &ratio, cfg, 0x24);
            pos = 7;
            h_profile_int(key, S_POSITION, &pos, cfg, 0x24);
            visible = 1;
            h_profile_int(key, S_VISIBLE, &visible, cfg, 0x24);
            ident = -1;
            h_profile_int(key, S_IDENT, &ident, cfg, 0x24);
            w = panel_window_new(fs98_handle(title));
            if (w == 0)
                return;
            e = h_list_add(PANEL_LIST);
            D32(WT_ENTRY(i)) = e;
            h_strcpy(DA(WT_ENTRY(i) + 4), key);
            R32(e, 4) = w;
            R32(e, 0) = ident;
            R32(R32(w, 0x1c), 0) = 1;
            R32(R32(w, 0x1c), 8) = 1;
            R32(R32(w, 0x1c), 4) = 0;
            R32(R32(w, 0x1c), 0xc) = 0;
            R32(w, 0x80) = 1;
            f = R32(w, 8) | 0x400;
            R32(w, 8) = f;
            if (G32(0x1224) == 0)
                R32(w, 8) = f | 0x80000;
            layout = 0;
            if (ident != -1)
                layout = h_list_find(LAYOUT_LIST, 0x24, &ident, 4, 0);
            if (layout != 0) {
                /* the situation's layout */
                R32(w, 0x20) = R32(layout, 0x00);
                R32(w, 0x24) = R32(layout, 0x04);
                R32(w, 0x28) = R32(layout, 0x08);
                R32(w, 0x2c) = R32(layout, 0x0c);
                R32(w, 0x50) = R32(layout, 0x10);
                R32(w, 0x54) = R32(layout, 0x14);
                R32(w, 0x58) = R32(layout, 0x18);
                f = R32(w, 8);
                R32(w, 0x5c) = R32(layout, 0x1c);
                f &= 0x3fffffff;
                R32(w, 8) = f;
                R32(w, 8) = (R32(layout, 0x20) & 0x7fffffff) | f;
                visible = R32(layout, 0x20) & 0x80000000;
                R32(e, 0x4c) = h_strdup(path);
                if (visible == 0) {
                    bitmap_size(path, &width, &height);
                } else {
                    bmp = bitmap_load(path);
                    if (bmp != 0) {
                        width = R32(bmp, 4);
                        height = R32(bmp, 8);
                    } else {
                        width = 100;
                        height = 50;
                    }
                }
                h_window_create(w);
                if (visible != 0) {
                    window_show(w);
                } else {
                    window_hide(w);
                    R32(w, 8) |= R32(layout, 0x20) & 1;
                }
            } else {
                /* the file's */
                long double v;

                R32(e, 0x4c) = h_strdup(path);
                if (visible == 0) {
                    bitmap_size(path, &width, &height);
                } else {
                    bmp = bitmap_load(path);
                    if (bmp != 0) {
                        width = R32(bmp, 4);
                        height = R32(bmp, 8);
                    } else {
                        width = 100;
                        height = 50;
                    }
                }
                R32(w, 0x28) = 0x2000;
                /* RETAIL BUG (kept): PANEL-LOAD-WINDOW -- a window with no layout of its own is sized from the
                 * first window's SIZE_MM (size0). */
                x = FTOL((long double)size / size0 * PN_RD(0x1000e018));
                R32(w, 0x28) = x;
                if ((long double)ratio > PN_RD(0x1000e020))
                    R32(w, 0x28) = FTOL(FI(x) * ratio);
                if ((long double)size_y == PN_RD(0x1000e008))
                    v = FIU(height) / FIU(width) * FI(R32(w, 0x28));
                else
                    v = (long double)size_y / size * FI(R32(w, 0x28));
                R32(w, 0x2c) = FTOL(v);
                switch ((uint32_t)pos) {
                case 0:
                    R32(w, 0x20) = 0;
                    R32(w, 0x24) = 0;
                    break;
                case 1:
                    R32(w, 0x24) = 0;
                    R32(w, 0x20) = (int32_t)(0x2000 - R32(w, 0x28)) / 2;
                    break;
                case 2:
                    R32(w, 0x24) = 0;
                    R32(w, 0x20) = 0x2000 - R32(w, 0x28);
                    break;
                case 3:
                    R32(w, 0x20) = 0;
                    R32(w, 0x24) = (int32_t)(0x1800 - R32(w, 0x2c)) / 2;
                    break;
                case 4:
                    R32(w, 0x20) = (int32_t)(0x2000 - R32(w, 0x28)) / 2;
                    R32(w, 0x24) = (int32_t)(0x1800 - R32(w, 0x2c)) / 2;
                    break;
                case 5:
                    R32(w, 0x20) = 0x2000 - R32(w, 0x28);
                    R32(w, 0x24) = (int32_t)(0x1800 - R32(w, 0x2c)) / 2;
                    break;
                case 6:
                    R32(w, 0x20) = 0;
                    R32(w, 0x24) = 0x1800 - R32(w, 0x2c);
                    break;
                case 7:
                    R32(w, 0x20) = (int32_t)(0x2000 - R32(w, 0x28)) / 2;
                    R32(w, 0x24) = 0x1800 - R32(w, 0x2c);
                    break;
                case 8:
                    R32(w, 0x20) = 0x2000 - R32(w, 0x28);
                    R32(w, 0x24) = 0x1800 - R32(w, 0x2c);
                    break;
                }
                h_window_create(w);
                if (visible != 0)
                    window_show(w);
                else
                    window_hide(w);
            }
            R32(w, 0x18) = fs98_handle(panel_paint);
            R32(w, 0x68) = R32(w, 0x60);
            R32(w, 0x70) = R32(w, 0x60);
            R32(w, 0x38) = R32(w, 0x60);
            R32(w, 0x6c) = R32(w, 0x64);
            R32(w, 0x74) = R32(w, 0x64);
            R32(w, 0x3c) = R32(w, 0x64);
            h_window_update(w);
            if (bmp != 0 && visible != 0) {
                surface_from_bitmap(bmp, 0, R32(w, 0x84), R32(w, 0x88), e + 0xc, 0, 0, 0);
            } else {
                h_surface_new(e + 0xc, width, height, 1);
                s = R32(e, 0xc);
                h_memset(R32(s, 0x18), 0xa, R32(s, 0x14));
            }
            s = R32(e, 0xc);
            R32(e, 8) = s;
            R32(e, 0x18) = FTOL(size);
            R32(e, 0x1c) = FTOL(FIU(height) * size / FIU(width));
            RF(e, 0x20) = FI(R32(w, 0x84)) / FI(width);
            RF(e, 0x24) = FI(R32(w, 0x88)) / FI(height);
            RF(e, 0x28) = FI(R32(w, 0x84)) / FI(R32(e, 0x18));
            RF(e, 0x2c) = FI(R32(w, 0x88)) / FI(R32(e, 0x1c));
            if (visible != 0)
                R32(w, 0x10) = bounds_build(s);
            if (G32(0x1228) != 0)
                R32(w, 8) |= 0x800;
            h_window_update(w);
            i++;
            sprintf(key, S_WINDOW_FMT, i);
            title[0] = 0;
            if (bmp != 0)
                h_free(&bmp);
            if (h_profile_string(S_TITLES, key, title, 0x100, cfg, 0x24) == 0)
                break;
        }
    }
    D32(0x10010e6c) = i;

    /* every window's gauges */
    WN(0x80, f3)(fs98_handle(&list), fs98_handle(&nlist), 0);
    for (k = 0; k < nlist; k++) {
        uint32_t g = 0;

        w = R32(list, 4 * k);
        sprintf(key, S_GAUGE_FMT, g);
        sect = R32(w, 0);
        val[0] = 0;
        /* RETAIL BUG (kept): PANEL-LOAD-WINDOW -- a window the table does not name keeps `e`, the last panel
         * record seen, and its gauges load into that panel. */
        for (n = 0; n < D32(0x10010e6c); n++)
            if (R32(D32(WT_ENTRY(n)), 4) == w) {
                e = D32(WT_ENTRY(n));
                sect = DA(WT_ENTRY(n) + 4);
                break;
            }
        if (h_profile_string(sect, key, val, 0x100, cfg, 0x24) == 0)
            continue;
        do {
            p = token(fs98_handle(val), fs98_handle(name), 0x2c);
            p = token(p, fs98_handle(tok), 0x2c);
            x = atoi(tok);
            p = token(p, fs98_handle(tok), 0x2c);
            y = atoi(tok);
            if (p != 0) {
                token(p, fs98_handle(tok), 0x2c);
                wd = atoi(tok);
            } else {
                wd = 0;
            }
            gauge_load(e, name, x, y, wd);
            g++;
            sprintf(key, S_GAUGE_FMT, g);
            val[0] = 0;
        } while (h_profile_string(sect, key, val, 0x100, cfg, 0x24) != 0);
    }
    h_free(&list);
}

/* 0x10002fb0 -- the same panel file again: every panel window's flags and
 * layout reset, from a saved situation's layout where its ident has one,
 * else its VISIBLE */
static void panels_refresh(uint32_t a)
{
    char cfg[0x104], key[0x28];
    uint32_t list, n, i, w, layout;
    int32_t ident, visible;

    WN(0x80, f3)(fs98_handle(&list), fs98_handle(&n), 2);
    AC(0x30, f4)(a, 6, fs98_handle(cfg), 0x104);
    for (i = 0; i < n; i++) {
        w = R32(list, 4 * i);
        ident = window_ident(w);
        layout = 0;
        if (ident != -1)
            layout = h_list_find(LAYOUT_LIST, 0x24, &ident, 4, 0);
        if (layout != 0) {
            R32(R32(list, 4 * i), 8) = 0x10000400;
            if (G32(0x1224) == 0)
                R32(R32(list, 4 * i), 8) |= 0x80000;
            if (G32(0x1228) != 0)
                R32(R32(list, 4 * i), 8) |= 0x800;
            if (M8(R32(HG2D, 0x90)) != 0xa)
                R32(R32(list, 4 * i), 8) |= 0x200;
            R32(R32(list, 4 * i), 0x20) = R32(layout, 0x00);
            R32(R32(list, 4 * i), 0x24) = R32(layout, 0x04);
            R32(R32(list, 4 * i), 0x28) = R32(layout, 0x08);
            R32(R32(list, 4 * i), 0x2c) = R32(layout, 0x0c);
            R32(R32(list, 4 * i), 0x50) = R32(layout, 0x10);
            R32(R32(list, 4 * i), 0x54) = R32(layout, 0x14);
            R32(R32(list, 4 * i), 0x58) = R32(layout, 0x18);
            R32(R32(list, 4 * i), 0x5c) = R32(layout, 0x1c);
            R32(R32(list, 4 * i), 8) &= 0x3fffffff;
            R32(R32(list, 4 * i), 8) |= R32(layout, 0x20) & 0x7fffffff;
            visible = R32(layout, 0x20) & 0x80000000;
            if (visible != 0) {
                window_show(R32(list, 4 * i));
            } else {
                window_hide(R32(list, 4 * i));
                R32(R32(list, 4 * i), 8) |= R32(layout, 0x20) & 1;
            }
            continue;
        }
        sprintf(key, S_WINDOW_FMT, R32(R32(list, 4 * i), 0xc) - 0x201);
        visible = 1;
        h_profile_int(key, S_VISIBLE, &visible, cfg, 0x24);
        R32(R32(list, 4 * i), 8) = 0x10000400;
        if (G32(0x1224) == 0)
            R32(R32(list, 4 * i), 8) |= 0x80000;
        if (G32(0x1228) != 0)
            R32(R32(list, 4 * i), 8) |= 0x800;
        if (M8(R32(HG2D, 0x90)) != 0xa)
            R32(R32(list, 4 * i), 8) |= 0x200;
        if (visible != 0)
            window_show(R32(list, 4 * i));
        else
            window_hide(R32(list, 4 * i));
    }
    h_free(&list);
}

/* 0x100032a0 -- a new panel window (WINDOW type 2) */
static uint32_t panel_window_new(uint32_t title)
{
    uint32_t w = 0;

    if (WN(0x78, f3)(fs98_handle(&w), title, 2) == 0) {
        R32(w, 8) = 0x10000000;
        R32(w, 0x78) = 0x4000;
        R32(w, 0x7c) = 0;
    }
    return w;
}

/* 0x100032f0 -- a surface's bounds: "FS6BOUNDS", then for each row each run
 * of non-black pixels as { 1, x0, y0, x1, y1 }.  Built in a block of
 * 0x14 + 200 bytes a row (ten runs a row; retail does not check, nor does
 * this) and copied into one of the size used. */
static uint32_t bounds_build(uint32_t surf)
{
    uint32_t blk, copy, out, row, n, x, start, type, size;
    uint32_t px1, px3;

    if (h_alloc(1, R32(surf, 8) * 200 + 0x14, &blk, 0) != 0)
        return 0;
    h_memmove(blk, S_BOUNDS, 8);
    R32(blk, 8) = 1;
    R32(blk, 0xc) = 0;
    out = blk + 0x10;
    for (row = 0; (int32_t)row < (int32_t)R32(surf, 8); row++) {
        px1 = px3 = R32(R32(surf, 0x10), 4 * row);
        n = R32(surf, 4);
        x = 0;
        if (n == 0)
            continue;
        do {
            type = R32(surf, 0);
            if (type == 1) {
                while (n != 0 && M8(px1) == 0) {
                    n--;
                    x++;
                    px1++;
                }
            } else {
                while (n != 0 && M8(px3 + 2) == 0 && M8(px3 + 1) == 0 && M8(px3) == 0) {
                    n--;
                    x++;
                    px3 += 3;
                }
            }
            start = x;
            if (type == 1) {
                while (n != 0 && M8(px1) != 0) {
                    n--;
                    x++;
                    px1++;
                }
            } else {
                while (n != 0 && (M8(px3 + 2) != 0 || M8(px3 + 1) != 0 || M8(px3) != 0)) {
                    n--;
                    x++;
                    px3 += 3;
                }
            }
            if (start != x) {
                R32(out, 0) = 1;
                R32(out, 4) = start;
                R32(out, 8) = row;
                R32(out, 0xc) = x;
                R32(out, 0x10) = row + 1;
                out += 0x14;
                R32(blk, 0xc)++;
            }
        } while (n != 0);
    }
    size = (R32(blk, 0xc) + 1) * 0x14;
    if (h_alloc(1, size, &copy, 0) != 0)
        return blk;
    h_memmove(copy, blk, size);
    h_free(&blk);
    return copy;
}

/* 0x100034c0 -- load gauge `name` (Gauges\name.GAU) into panel window `e`,
 * at x, y in the window's millimetres, `w` its width if positive.  A gauge
 * of a window that is not shown is initialised and unloaded again. */
static void gauge_load(uint32_t e, const char *name, int32_t x, int32_t y, int32_t w)
{
    uint32_t slot, hdr, tag;

    h_path_join(DA(0x10025460), 0, DA(0x10025340), name);
    if (h_exists(DA(0x10025460), 0x10) != 0)
        return;
    slot = h_list_add(GAUGE_LIST);
    if (h_module_load(slot, DA(0x10025460), 0x10) != 0) {
        h_list_remove(GAUGE_LIST, slot);
        return;
    }
    hdr = R32(M32(slot), 0x18);
    R32(hdr, 0x40) = e;
    R32(hdr, 0x3c) = R32(e, 4);
    R32(hdr, 0x44) = FTOL(FI(x) * RF(e, 0x28));
    R32(hdr, 0x48) = FTOL(FI(y) * RF(e, 0x2c));
    if (w > 0)
        R32(hdr, 0x2c) = w;
    h_module_enter(M32(slot), &tag);
    if ((R32(R32(e, 4), 8) & 0x80000000) == 0) {
        CALL(hdr, 0xc, f0)();
        h_module_release(slot);
        h_module_leave(tag);
        h_list_remove(GAUGE_LIST, slot);
        return;
    }
    CALL(hdr, 0x10, f1)(tag);
    h_module_leave(tag);
}

/* 0x100035f0 -- a panel window walk: free it.  Retail destroys the window
 * (host +0x68, which frees its record) and then frees the bounds block
 * whose pointer it reads from the freed record, as here. */
static uint32_t FS98_STDCALL panel_free(uint32_t e, uint32_t c)
{
    uint32_t w = R32(e, 4);

    (void)c;
    if (w != 0) {
        h_window_destroy(w);
        h_free(e + 0x4c);
        /* RETAIL BUG (kept): PANEL-FREE-USE -- the record's +0x10 is read after h_window_destroy freed it. */
        h_free(w + 0x10);
        WN(0x7c, f1)(fs98_handle(&w));
    }
    surfaces_free(e + 8, NULL);
    panel_children_reset(e, 0);
    h_list_remove(PANEL_LIST, e);
    return 0;
}

/* 0x10003670 -- a gauge walk: unload it */
static uint32_t FS98_STDCALL gauge_free(uint32_t e, uint32_t c)
{
    (void)c;
    CALL(R32(M32(e), 0x18), 0x24, f0)();
    h_module_release(e);
    h_list_remove(GAUGE_LIST, e);
    return 0;
}

/* 0x100036b0 -- the two 0x8000-byte colour remaps: all 0xff, or only their
 * entries that are panel colours (0x80..0x9f) */
static void remap_reset(uint32_t all)
{
    int32_t i;

    if (all != 0) {
        h_memset(DA(0x10010ee0), 0xff, 0x8000);
        h_memset(DA(0x10018ee0), 0xff, 0x8000);
        D32(0x1000f5b8) = 0;
        return;
    }
    for (i = 0; i > -0x8000; i--) {
        uint8_t c = D8(0x10018edf + i);

        if (c >= 0x80 && c <= 0x9f)
            D8(0x10018edf + i) = 0xff;
        c = D8(0x10020edf + i);
        if (c >= 0x80 && c <= 0x9f)
            D8(0x10020edf + i) = 0xff;
    }
}

/* 0x10003740 -- a 24-bit DIB's bits (`info` its header) scaled into a
 * surface by nearest pixels, the rows turned the right way up */
static void scale_24(uint32_t info, uint32_t bits, uint32_t dst)
{
    int32_t dw = R32(dst, 4), dh = R32(dst, 8);
    int32_t sw = R32(info, 4), sh = R32(info, 8);
    int32_t xs = pn_idiv(sw, dw), ys = pn_idiv(sh, dh), yr = pn_imod(sh, dh), xr = pn_imod(sw, dw);
    uint32_t stride = ((sw + 1) * 3) & ~3u, step, src, row = bits, d;
    int32_t yacc = 0, xacc, k, r = dh - 1;

    if (dh == 0)
        return;
    step = stride * ys;
    for (;;) {
        d = R32(R32(dst, 0x10), 4 * r);
        xacc = 0;
        src = row;
        for (k = dw; k != 0; k--) {
            M8(d + 2) = M8(src + 2);
            M8(d) = M8(src);
            M8(d + 1) = M8(src + 1);
            xacc += xr;
            if (xacc >= dw) {
                xacc -= dw;
                src += 3;
            }
            d += 3;
            src += xs * 3;
        }
        yacc += yr;
        if (yacc >= dh) {
            yacc -= dh;
            row += stride;
        }
        row += step;
        if (r-- == 0)
            break;
    }
}

/* 0x10003840 -- the same from an 8-bit DIB through its palette */
static void scale_8(uint32_t info, uint32_t bits, uint32_t dst)
{
    uint32_t pal = info + R32(info, 0);
    int32_t sw = R32(info, 4), sh = R32(info, 8);
    int32_t dw = R32(dst, 4), dh = R32(dst, 8);
    int32_t xs = pn_idiv(sw, dw), ys = pn_idiv(sh, dh), yr = pn_imod(sh, dh), xr = pn_imod(sw, dw);
    uint32_t stride = (sw + 3) & ~3u, step, src, row = bits, d;
    int32_t yacc = 0, xacc, k, r = dh - 1;

    if (dh == 0)
        return;
    step = stride * ys;
    for (;;) {
        d = R32(R32(dst, 0x10), 4 * r);
        xacc = 0;
        src = row;
        for (k = dw; k != 0; k--) {
            M8(d + 2) = M8(pal + 4 * M8(src) + 2);
            M8(d) = M8(pal + 4 * M8(src));
            M8(d + 1) = M8(pal + 4 * M8(src) + 1);
            xacc += xr;
            if (xacc >= dw) {
                xacc -= dw;
                src++;
            }
            d += 3;
            src += xs;
        }
        yacc += yr;
        if (yacc >= dh) {
            yacc -= dh;
            row += stride;
        }
        row += step;
        if (r-- == 0)
            break;
    }
}

/* 0x10003960 -- an 8-bit DIB scaled into a 24-bit surface with filtering
 * (IMAGE_QUALITY).  Kept from retail: the weights are the output column
 * and row counters, not the source position's fractions; the plain average
 * at (0x8000, 0x8000) counts the right-hand pixel twice and the pixel
 * itself not at all for green and blue; and the rows are stored one late
 * -- the first two go to the last row and row 0 is never written.  Black
 * and (1,1,1) pixels, the first row and the first column are copied as
 * they are, and a result of black or (1,1,1) becomes (0x10,0x10,0x10).
 * RETAIL BUG (kept): PANEL-SMOOTH -- weights by the loop counters and rows stored one late (row 0 never). */
static void smooth_8(uint32_t info, uint32_t bits, uint32_t dst)
{
    uint32_t pal = info + R32(info, 0), rows = R32(dst, 0x10);
    int32_t sw = R32(info, 4), sh = R32(info, 8);
    int32_t dw = R16(dst, 4), dh = R16(dst, 8);
    uint32_t stride = (sw + 3) & ~3u, out = R32(rows, 4 * (dh - 1));
    int32_t xstep, ystep, x0, ypos, j, i;

    if (sw == 2 * dw && sh == 2 * dh) {
        xstep = 0x20000;
        ystep = 0x20000;
        x0 = 0x8000;
    } else {
        xstep = pn_idiv((int32_t)(((uint32_t)sw << 16) - 0x10000u), dw - 1);
        ystep = pn_idiv((int32_t)(((uint32_t)sh << 16) - 0x10000u), dh - 1);
        x0 = 0;
    }
    ypos = x0;
    for (j = 0; j < dh; j++) {
        uint32_t srow = ((uint32_t)ypos >> 16) * stride + bits, xpos = x0;

        for (i = 0; i < dw; i++, xpos += xstep) {
            uint32_t p = srow + (xpos >> 16);
            uint32_t a = M8(p), b = M8(p + 1), c = M8(p + stride), d = M8(p + stride + 1);
            uint32_t R = M8(pal + 4 * a + 2), G = M8(pal + 4 * a + 1), B = M8(pal + 4 * a);
            uint32_t ui = i, uj = j, nx = 0x10000 - ui, ny = 0x10000 - uj;

            if ((R == 0 && G == 0 && B == 0) || (R == 1 && G == 1 && B == 1) || i == 0 || j == 0)
                goto store;
            if (i == 0x8000 && j == 0x8000) {
                R = (M8(pal + 4 * c + 2) + M8(pal + 4 * b + 2) + M8(pal + 4 * a + 2) +
                     M8(pal + 4 * d + 2)) >> 2;
                G = (M8(pal + 4 * c + 1) + M8(pal + 4 * d + 1) + 2 * M8(pal + 4 * b + 1)) >> 2;
                B = (M8(pal + 4 * d) + 2 * M8(pal + 4 * b) + M8(pal + 4 * c)) >> 2;
            } else {
                uint32_t Ra = R, Ga = G, Ba = B;

                R = ((M8(pal + 4 * c + 2) * nx) >> 16) * uj;
                R += ((M8(pal + 4 * b + 2) * ui) >> 16) * ny;
                R += ((M8(pal + 4 * d + 2) * ui) >> 16) * uj;
                R += ((nx * Ra) >> 16) * ny;
                R >>= 16;
                G = (((M8(pal + 4 * b + 1) * ui) >> 16) + ((nx * Ga) >> 16)) * ny;
                G += (((M8(pal + 4 * d + 1) * ui) >> 16) + ((M8(pal + 4 * c + 1) * nx) >> 16)) * uj;
                G >>= 16;
                B = ((nx * M8(pal + 4 * c)) >> 16) * uj;
                B += ((ui * M8(pal + 4 * b)) >> 16) * ny;
                B += ((nx * Ba) >> 16) * ny;
                B += ((ui * M8(pal + 4 * d)) >> 16) * uj;
                B >>= 16;
            }
            if ((B | G | R) == 0 || (R == 1 && G == 1 && B == 1)) {
                B = 0x10;
                R = 0x10;
                G = 0x10;
            }
        store:
            M8(out) = (uint8_t)B;
            M8(out + 1) = (uint8_t)G;
            M8(out + 2) = (uint8_t)R;
            out += 3;
        }
        out = R32(rows, 4 * (dh - j - 1));
        ypos += ystep;
    }
}

/* 0x10003d40 -- the same from a 24-bit DIB.  Its pixels are read a dword
 * at a time; any channel at 1 is copied as it is, as is the last source
 * row; the average at (0x8000, 0x8000) is of all four; a black or
 * (1,1,1) result becomes (8,8,8).  The same counters for weights and the
 * same late rows as smooth_8.
 * RETAIL BUG (kept): PANEL-SMOOTH -- the same counters as weights and the same late rows. */
static void smooth_24(uint32_t info, uint32_t bits, uint32_t dst)
{
    uint32_t rows = R32(dst, 0x10);
    int32_t sw = R32(info, 4), sh = R32(info, 8);
    int32_t dw = R16(dst, 4), dh = R16(dst, 8);
    uint32_t stride = ((sw + 1) * 3) & ~3u, out = R32(rows, 4 * (dh - 1));
    int32_t xstep, ystep, x0, ypos, j, i;

    if (sw == 2 * dw && sh == 2 * dh) {
        xstep = 0x20000;
        ystep = 0x20000;
        x0 = 0x8000;
    } else {
        xstep = pn_idiv((int32_t)(((uint32_t)sw << 16) - 0x10000u), dw - 1);
        ystep = pn_idiv((int32_t)(((uint32_t)sh << 16) - 0x10000u), dh - 1);
        x0 = 0;
    }
    ypos = x0;
    for (j = 0; j < dh; j++) {
        uint32_t srow = ((uint32_t)ypos >> 16) * stride + bits, xpos = x0;

        for (i = 0; i < dw; i++, xpos += xstep) {
            uint32_t x = xpos >> 16, p = srow + 3 * x, v = M32(p);
            uint32_t R = (v >> 16) & 0xff, G = (v >> 8) & 0xff, B = v & 0xff;
            uint32_t q, below, right, diag, ui = i, uj = j, nx = 0x10000 - ui, ny = 0x10000 - uj;

            if ((B | G | R) == 0 || R == 1 || G == 1 || B == 1 || i == 0 || j == 0 ||
                j >= dh - 1)
                goto store;
            q = srow + 3 * (x + 1);
            below = M32(p + stride);
            right = M32(q);
            diag = M32(q + stride);
            if (i == 0x8000 && j == 0x8000) {
                uint32_t Ra = R, Ga = G, Ba = B;

                R = (((below >> 16) & 0xff) + Ra + ((right >> 16) & 0xff) + ((diag >> 16) & 0xff)) >> 2;
                G = (((diag >> 8) & 0xff) + Ga + ((below >> 8) & 0xff) + ((right >> 8) & 0xff)) >> 2;
                B = ((diag & 0xff) + Ba + (below & 0xff) + (right & 0xff)) >> 2;
            } else {
                uint32_t Ra = R, Ga = G, Ba = B;

                R = ((((diag >> 16) & 0xff) * ui) >> 16) * uj;
                R += ((nx * Ra) >> 16) * ny;
                R += ((((below >> 16) & 0xff) * nx) >> 16) * uj;
                R += ((((right >> 16) & 0xff) * ui) >> 16) * ny;
                R >>= 16;
                G = (((((right >> 8) & 0xff) * ui) >> 16) + ((nx * Ga) >> 16)) * ny;
                G += (((((below >> 8) & 0xff) * nx) >> 16) + ((((diag >> 8) & 0xff) * ui) >> 16)) * uj;
                G >>= 16;
                B = ((((right & 0xff) * ui) >> 16) + ((nx * Ba) >> 16)) * ny;
                B += ((((below & 0xff) * nx) >> 16) + (((diag & 0xff) * ui) >> 16)) * uj;
                B >>= 16;
            }
            if ((B | G | R) == 0 || (R == 1 && G == 1 && B == 1)) {
                R = 8;
                G = 8;
                B = 8;
            }
        store:
            M8(out) = (uint8_t)B;
            M8(out + 1) = (uint8_t)G;
            M8(out + 2) = (uint8_t)R;
            out += 3;
        }
        out = R32(rows, 4 * (dh - j - 1));
        ypos += ystep;
    }
}

/* 0x10004120 -- a 24-bit DIB shrunk into a surface by area averaging, in
 * 16.16: each output pixel the weighted sum of the source pixels its box
 * covers times the inverse of the box's area.  A box whose plain average
 * is (1,1,1) or black stays so; a weighted result of (1,1,1) or black
 * becomes (8,8,8).  Retail first copies the host's palette into a local
 * it does not use; the call is kept. */
static void shrink_24(uint32_t info, uint32_t bits, uint32_t dst)
{
    uint8_t palette[0x36c];
    uint32_t dw = R16(dst, 4), dh = R16(dst, 8), stride;
    int32_t xs, ys, inv;
    uint32_t r, c;

    h_palette_copy(palette);
    xs = pn_idiv((int32_t)(R32(info, 4) << 16), (int32_t)dw);
    ys = pn_idiv((int32_t)(R32(info, 8) << 16), (int32_t)dh);
    inv = MUL16(xs, ys);
    /* RETAIL BUG (fixed, not kept): PANEL-DIVIDE-DISP8 -- 2^32 / inv saturates by inv's own sign. */
    inv = pn_idiv64(1, 0, inv);
    stride = ((R32(info, 4) + 1) * 3) & ~3u;
    for (r = 0; (uint16_t)r < dh; r++) {
        uint32_t y0 = (uint16_t)r * (uint32_t)ys, rowoff = (y0 >> 16) * stride;
        uint32_t outrow = R32(R32(dst, 0x10), 4 * (dh - 1 - (uint16_t)r));

        for (c = 0; (uint16_t)c < dw; c++) {
            uint32_t x0 = (uint16_t)c * (uint32_t)xs, src = bits + (x0 >> 16) * 3 + rowoff;
            uint32_t out = outrow + (uint16_t)c * 3, y = y0, yrem = ys, n = 0;
            uint32_t sb = 0, sg = 0, sr = 0, pb = 0, pg = 0, pr = 0;
            int32_t R, G, B;

            if ((uint32_t)ys > 0x147) {
                do {
                    uint32_t ny = (y & 0xffff0000) + 0x10000, hy, x = x0, xrem = xs, p = src;

                    if (ny > yrem + y)
                        ny = yrem + y;
                    hy = ny - y;
                    if ((uint32_t)xs > 0x147) {
                        do {
                            uint32_t nx = (x & 0xffff0000) + 0x10000, wx, w;

                            if (nx > xrem + x)
                                nx = xrem + x;
                            wx = nx - x;
                            n++;
                            pg += M8(p + 1);
                            pr += M8(p + 2);
                            pb += M8(p);
                            w = MUL16(wx, hy);
                            sb += M8(p) * w;
                            sg += M8(p + 1) * w;
                            sr += M8(p + 2) * w;
                            xrem -= wx;
                            p += 3;
                            x = nx;
                        } while (xrem > 0x147);
                    }
                    yrem -= hy;
                    src += stride;
                    y = ny;
                } while (yrem > 0x147);
            }
            R = pn_idiv((int32_t)pr, (int32_t)n);
            G = pn_idiv((int32_t)pg, (int32_t)n);
            B = pn_idiv((int32_t)pb, (int32_t)n);
            if (R == 1 && G == 1 && B == 1) {
                M8(out + 2) = 1;
                M8(out) = 1;
                M8(out + 1) = 1;
                continue;
            }
            if ((B | G | R) == 0) {
                M8(out + 2) = 0;
                M8(out) = 0;
                M8(out + 1) = 0;
                continue;
            }
            M8(out) = (uint8_t)((int32_t)MUL16(sb, inv) >> 16);
            M8(out + 1) = (uint8_t)((int32_t)MUL16(sg, inv) >> 16);
            M8(out + 2) = (uint8_t)((int32_t)MUL16(sr, inv) >> 16);
            if ((M8(out + 2) == 1 && M8(out + 1) == 1 && M8(out) == 1) ||
                (M8(out + 2) == 0 && M8(out + 1) == 0 && M8(out) == 0)) {
                M8(out + 2) = 8;
                M8(out) = 8;
                M8(out + 1) = 8;
            }
        }
    }
}

/* 0x10004450 -- the same from an 8-bit DIB through its palette; a
 * weighted result of (1,1,1) or black becomes (0x10,0x10,0x10) */
static void shrink_8(uint32_t info, uint32_t bits, uint32_t dst)
{
    uint32_t pal = R32(info, 0) + info;
    uint32_t dw = R16(dst, 4), dh = R16(dst, 8), stride;
    int32_t xs, ys, inv;
    uint32_t r, c;

    xs = pn_idiv((int32_t)(R32(info, 4) << 16), (int32_t)dw);
    ys = pn_idiv((int32_t)(R32(info, 8) << 16), (int32_t)dh);
    inv = MUL16(xs, ys);
    /* RETAIL BUG (fixed, not kept): PANEL-DIVIDE-DISP8 -- 2^32 / inv saturates by inv's own sign. */
    inv = pn_idiv64(1, 0, inv);
    stride = (R32(info, 4) + 3) & ~3u;
    for (r = 0; (uint16_t)r < dh; r++) {
        uint32_t y0 = (uint16_t)r * (uint32_t)ys, rowoff = (y0 >> 16) * stride;
        uint32_t outrow = R32(R32(dst, 0x10), 4 * (dh - 1 - (uint16_t)r));

        for (c = 0; (uint16_t)c < dw; c++) {
            uint32_t x0 = (uint16_t)c * (uint32_t)xs, src = (x0 >> 16) + bits + rowoff;
            uint32_t out = outrow + (uint16_t)c * 3, y = y0, yrem = ys, n = 0;
            uint32_t sb = 0, sg = 0, sr = 0, pb = 0, pg = 0, pr = 0;
            int32_t R, G, B;

            if ((uint32_t)ys > 0x147) {
                do {
                    uint32_t ny = (y & 0xffff0000) + 0x10000, hy, x = x0, xrem = xs, p = src;

                    if (ny > yrem + y)
                        ny = yrem + y;
                    hy = ny - y;
                    if ((uint32_t)xs > 0x147) {
                        do {
                            uint32_t nx = (x & 0xffff0000) + 0x10000, wx, w, ent;

                            if (nx > xrem + x)
                                nx = xrem + x;
                            wx = nx - x;
                            n++;
                            ent = pal + 4 * M8(p);
                            pr += M8(ent + 2);
                            pg += M8(ent + 1);
                            pb += M8(ent);
                            w = MUL16(wx, hy);
                            sb += M8(ent) * w;
                            sg += M8(ent + 1) * w;
                            sr += M8(ent + 2) * w;
                            xrem -= wx;
                            p++;
                            x = nx;
                        } while (xrem > 0x147);
                    }
                    yrem -= hy;
                    src += stride;
                    y = ny;
                } while (yrem > 0x147);
            }
            R = pn_idiv((int32_t)pr, (int32_t)n);
            G = pn_idiv((int32_t)pg, (int32_t)n);
            B = pn_idiv((int32_t)pb, (int32_t)n);
            if (R == 1 && G == 1 && B == 1) {
                M8(out + 2) = 1;
                M8(out) = 1;
                M8(out + 1) = 1;
                continue;
            }
            if ((B | G | R) == 0) {
                M8(out + 2) = 0;
                M8(out) = 0;
                M8(out + 1) = 0;
                continue;
            }
            M8(out) = (uint8_t)((int32_t)MUL16(sb, inv) >> 16);
            M8(out + 1) = (uint8_t)((int32_t)MUL16(sg, inv) >> 16);
            M8(out + 2) = (uint8_t)((int32_t)MUL16(sr, inv) >> 16);
            if ((M8(out + 2) == 1 && M8(out + 1) == 1 && M8(out) == 1) ||
                (M8(out + 2) == 0 && M8(out + 1) == 0 && M8(out) == 0)) {
                M8(out + 2) = 0x10;
                M8(out) = 0x10;
                M8(out + 1) = 0x10;
            }
        }
    }
}

/* the tail 0x10004770 and 0x10004f50 share: black and (1,1,1) are
 * themselves; any other colour is its 15-bit cache entry, worked out on a
 * miss as the nearest (by the squares at 0x1000f3b6) in the palette's
 * ranges, as a colour word's low byte unless `quick` */
static uint8_t colour_8(uint8_t R, uint8_t G, uint8_t B, uint32_t cache, uint32_t ranges,
                        uint32_t nranges, uint32_t pal, uint32_t quick)
{
    uint32_t slot;

    if (R == 0 && G == 0 && B == 0)
        return 0;
    if (R == 1 && G == 1 && B == 1)
        return 1;
    slot = cache + ((((uint32_t)(R & 0xf8) << 5 | (G & 0xf8)) << 2 | (B >> 3)) & 0xffff);
    if (M8(slot) == 0xff) {
        int32_t best = 0x8000001;
        uint32_t bi = 2, k, rg = ranges, left;

        for (left = nranges; (int32_t)left > 0; left--, rg += 8) {
            for (k = R32(rg, 0); (int32_t)k <= (int32_t)R32(rg, 4); k++) {
                uint32_t pe = pal + 3 * k;
                int32_t d = R16(DA(0x1000f3b6) + 2 * (int32_t)(G - M8(pe + 1)), 0) +
                            R16(DA(0x1000f3b6) + 2 * (int32_t)(B - M8(pe + 2)), 0) +
                            R16(DA(0x1000f3b6) + 2 * (int32_t)(R - M8(pe)), 0);

                if (d < best) {
                    best = d;
                    bi = k;
                }
            }
        }
        M8(slot) = quick != 0 ? (uint8_t)bi : M8(R32(HG2D, 0x94) + 2 * bi);
    }
    return M8(slot);
}

/* 0x10004770 -- an 8-bit DIB shrunk into an 8-bit surface: each box's
 * colour averaged as shrink_8's, then matched to the nearest entry of the
 * palette's ranges (0x1000f5d8, two of HG2D's palette; with flags bit 2
 * 0x1000f5e8, four of the host's) through a 15-bit cache (0x10010ee0, or
 * 0x10018ee0).  A box mostly black (0xff in `black`) is 0, mostly (1,1,1)
 * is 1; where a box is part black and `back` is given, the background's
 * pixel at `at` shows through in proportion.  Kept from retail: a box with
 * whole pixels in its middle counts its first pixel's (1,1,1) weight twice.
 * RETAIL BUG (kept): PANEL-SHRINK-GREY -- the first pixel's grey weight is counted twice. */
static void shrink_8_to_8(uint32_t info, uint32_t bits, uint32_t dst, uint32_t back,
                          uint32_t at, uint32_t flags)
{
    uint8_t hostpal[0x300], black[0x100], grey[0x100];
    uint32_t spal, cache, ranges, pal, nranges, quick = flags & 4;
    uint32_t dw, dh, stride, r, c, i;
    int32_t xs, ys, inv;

    if (D32(0x1000f5b8) != 0)
        remap_reset(1);
    if (quick != 0) {
        cache = DA(0x10018ee0);
        nranges = 4;
        ranges = DA(0x1000f5e8);
        h_palette_copy(hostpal);
        pal = fs98_handle(hostpal);
    } else {
        cache = DA(0x10010ee0);
        nranges = 2;
        ranges = DA(0x1000f5d8);
        pal = R32(HG2D, 0x8c);
    }
    spal = info + R32(info, 0);
    memset(black, 0, sizeof black);
    memset(grey, 0, sizeof grey);
    for (i = 0; i < 0x100; i++) {
        if (M8(spal + 4 * i + 2) == 0 && M8(spal + 4 * i + 1) == 0 && M8(spal + 4 * i) == 0)
            black[i] = 0xff;
        else if (M8(spal + 4 * i + 2) == 1 && M8(spal + 4 * i + 1) == 1 && M8(spal + 4 * i) == 1)
            grey[i] = 0xff;
    }
    dw = R16(dst, 4);
    dh = R16(dst, 8);
    xs = pn_idiv((int32_t)(R32(info, 4) << 16), (int32_t)dw);
    ys = pn_idiv((int32_t)(R32(info, 8) << 16), (int32_t)dh);
    if (xs == 0 || ys == 0)
        return;
    /* RETAIL BUG (fixed, not kept): PANEL-DIVIDE-DISP8 -- 2^32 / inv saturates by inv's own sign. */
    inv = pn_idiv64(1, 0, MUL16(xs, ys));
    stride = (R32(info, 4) + 3) & ~3u;
    for (r = 0; (uint16_t)r < dh; r++) {
        uint32_t y0 = (uint16_t)r * (uint32_t)ys, rowoff = (y0 >> 16) * stride;
        uint32_t out = R32(R32(dst, 0x10), 4 * (dh - (uint16_t)r - 1));

        for (c = 0; (uint16_t)c < dw; c++, out++) {
            uint32_t x0 = (uint16_t)c * (uint32_t)xs, src = (x0 >> 16) + bits + rowoff;
            uint32_t sb = 0, sg = 0, sr = 0, sbk = 0, n = 0, nbk = 0, ngr = 0;
            uint32_t y = y0, yrem = ys;
            uint8_t B, G, R;

            if ((uint32_t)ys > 0x147) {
                uint32_t first = (x0 & 0xffff0000) - x0 + 0x10000, half = first >> 1;
                uint32_t edge = (x0 & 0xffff0000) + 0x10000, xend = xs + x0, mid = src + 1;

                do {
                    uint32_t ny = (y & 0xffff0000) + 0x10000, hy, w, used, rem, p, idx;
                    uint32_t mb = 0, mg = 0, mr = 0, mbk = 0, mgr;

                    if (ny > yrem + y)
                        ny = yrem + y;
                    hy = ny - y;
                    used = first;
                    w = (hy * half) >> 15;
                    if (edge > xend) {
                        used = xend - x0;
                        w = ((used >> 1) * hy) >> 15;
                    }
                    /* the first pixel, partly */
                    idx = M8(src);
                    sb += w * M8(spal + 4 * idx);
                    sg += w * M8(spal + 4 * idx + 1);
                    sr += w * M8(spal + 4 * idx + 2);
                    mgr = grey[idx];
                    sbk += w * black[idx];
                    n++;
                    nbk += black[idx];
                    ngr += grey[idx];
                    /* the whole ones */
                    rem = xs - used;
                    p = mid;
                    if (rem > 0x10000) {
                        uint32_t k = (rem - 1) >> 16;

                        do {
                            idx = M8(p);
                            rem -= 0x10000;
                            mb += M8(spal + 4 * idx);
                            mg += M8(spal + 4 * idx + 1);
                            mr += M8(spal + 4 * idx + 2);
                            mbk += black[idx];
                            mgr += grey[idx];
                            p++;
                        } while (--k != 0);
                    }
                    if (p != mid) {
                        n += p - mid;
                        sb += mb * hy;
                        sg += mg * hy;
                        sr += mr * hy;
                        sbk += mbk * hy;
                        nbk += mbk;
                        ngr += mgr;
                    }
                    /* the last, partly */
                    if (rem > 0x147) {
                        idx = M8(p);
                        w = ((rem >> 1) * hy) >> 15;
                        sb += w * M8(spal + 4 * idx);
                        sg += w * M8(spal + 4 * idx + 1);
                        sr += w * M8(spal + 4 * idx + 2);
                        sbk += w * black[idx];
                        n++;
                        nbk += black[idx];
                        ngr += grey[idx];
                    }
                    yrem -= hy;
                    src += stride;
                    mid += stride;
                    y = ny;
                } while (yrem > 0x147);
            }
            if ((int32_t)pn_div(nbk, n) > 0xe8) {
                B = G = R = 0;
            } else if ((int32_t)pn_div(ngr, n) > 0xe8) {
                B = G = R = 1;
            } else {
                if (back != 0 && sbk != 0) {
                    int32_t by = R32(at, 4) + dh - (uint16_t)r - 1;
                    int32_t bx = R32(at, 0) + (uint16_t)c;

                    if (by > 0 && by < (int32_t)R32(back, 8) && bx > 0 &&
                        bx < (int32_t)R32(back, 4)) {
                        uint32_t e = R32(HG2D, 0x98) +
                                     3 * M8(R32(R32(back, 0x10), 4 * by) + bx);
                        uint32_t wb = sbk >> 8;

                        sb += M8(e + 2) * wb;
                        sg += M8(e + 1) * wb;
                        sr += M8(e) * wb;
                    }
                }
                R = (uint8_t)(((sr >> 16) * (uint32_t)inv) >> 16);
                B = (uint8_t)(((sb >> 16) * (uint32_t)inv) >> 16);
                G = (uint8_t)(((sg >> 16) * (uint32_t)inv) >> 16);
                if ((R == 1 && G == 1 && B == 1) || (R == 0 && G == 0 && B == 0))
                    R = G = B = 0x10;
            }
            M8(out) = colour_8(R, G, B, cache, ranges, nranges, pal, quick);
        }
    }
}

/* 0x10004f50 -- the same without a background, mostly meaning more than
 * half (0x80): whole pixels in a box's middle are its width's whole part,
 * the last its fraction.  The first pixel's (1,1,1) count is doubled as in
 * shrink_8_to_8.
 * RETAIL BUG (kept): PANEL-SHRINK-GREY -- the first pixel's grey weight is counted twice, as above. */
static void shrink_8_to_8_plain(uint32_t info, uint32_t bits, uint32_t dst, uint32_t flags)
{
    uint8_t hostpal[0x300], black[0x100], grey[0x100];
    uint32_t spal, cache, ranges, pal, nranges, quick = flags & 4;
    uint32_t dw, dh, stride, r, c, i;
    int32_t xs, ys, inv;

    if (D32(0x1000f5b8) != 0)
        remap_reset(1);
    if (quick != 0) {
        cache = DA(0x10018ee0);
        nranges = 4;
        ranges = DA(0x1000f5e8);
        h_palette_copy(hostpal);
        pal = fs98_handle(hostpal);
    } else {
        cache = DA(0x10010ee0);
        nranges = 2;
        ranges = DA(0x1000f5d8);
        pal = R32(HG2D, 0x8c);
    }
    spal = info + R32(info, 0);
    memset(black, 0, sizeof black);
    memset(grey, 0, sizeof grey);
    for (i = 0; i < 0x100; i++) {
        if (M8(spal + 4 * i + 2) == 0 && M8(spal + 4 * i + 1) == 0 && M8(spal + 4 * i) == 0)
            black[i] = 0xff;
        else if (M8(spal + 4 * i + 2) == 1 && M8(spal + 4 * i + 1) == 1 && M8(spal + 4 * i) == 1)
            grey[i] = 0xff;
    }
    dw = R16(dst, 4);
    dh = R16(dst, 8);
    xs = pn_idiv((int32_t)(R32(info, 4) << 16), (int32_t)dw);
    ys = pn_idiv((int32_t)(R32(info, 8) << 16), (int32_t)dh);
    if (xs == 0 || ys == 0)
        return;
    inv = pn_idiv64(1, 0, MUL16(xs, ys));
    stride = (R32(info, 4) + 3) & ~3u;
    for (r = 0; (uint16_t)r < dh; r++) {
        uint32_t y0 = (uint16_t)r * (uint32_t)ys, rowoff = (y0 >> 16) * stride;
        uint32_t out = R32(R32(dst, 0x10), 4 * (dh - (uint16_t)r - 1));

        for (c = 0; (uint16_t)c < dw; c++, out++) {
            uint32_t x0 = (uint16_t)c * (uint32_t)xs, src = (x0 >> 16) + bits + rowoff;
            uint32_t sb = 0, sg = 0, sr = 0, n = 0, nbk = 0, ngr = 0;
            uint32_t y = y0, yrem = ys;
            uint8_t B, G, R;

            if ((uint32_t)ys > 0x147) {
                uint32_t first = (x0 & 0xffff0000) - x0 + 0x10000, half = first >> 1;
                uint32_t edge = (x0 & 0xffff0000) + 0x10000, xend = xs + x0, mid = src + 1;

                do {
                    uint32_t ny = (y & 0xffff0000) + 0x10000, hy, w, used, rem, p, end, idx;
                    uint32_t mb = 0, mg = 0, mr = 0, mbk = 0, mgr;

                    if (ny > yrem + y)
                        ny = yrem + y;
                    hy = ny - y;
                    used = first;
                    w = (hy * half) >> 15;
                    if (edge > xend) {
                        used = xend - x0;
                        w = ((used >> 1) * hy) >> 15;
                    }
                    idx = M8(src);
                    sb += w * M8(spal + 4 * idx);
                    sg += w * M8(spal + 4 * idx + 1);
                    sr += w * M8(spal + 4 * idx + 2);
                    mgr = grey[idx];
                    n++;
                    nbk += black[idx];
                    ngr += grey[idx];
                    rem = xs - used;
                    end = (rem >> 16) + mid;
                    rem &= 0xffff;
                    for (p = mid; p != end; p++) {
                        idx = M8(p);
                        mb += M8(spal + 4 * idx);
                        mg += M8(spal + 4 * idx + 1);
                        mr += M8(spal + 4 * idx + 2);
                        mbk += black[idx];
                        mgr += grey[idx];
                    }
                    if (p != mid) {
                        n += end - mid;
                        sb += mb * hy;
                        sg += mg * hy;
                        sr += mr * hy;
                        nbk += mbk;
                        ngr += mgr;
                    }
                    if (rem > 0x147) {
                        idx = M8(p);
                        w = ((rem >> 1) * hy) >> 15;
                        sb += w * M8(spal + 4 * idx);
                        sg += w * M8(spal + 4 * idx + 1);
                        sr += w * M8(spal + 4 * idx + 2);
                        n++;
                        nbk += black[idx];
                        ngr += grey[idx];
                    }
                    yrem -= hy;
                    src += stride;
                    mid += stride;
                    y = ny;
                } while (yrem > 0x147);
            }
            if ((int32_t)pn_div(nbk, n) > 0x80) {
                B = G = R = 0;
            } else if ((int32_t)pn_div(ngr, n) > 0x80) {
                B = G = R = 1;
            } else {
                R = (uint8_t)(((sr >> 16) * (uint32_t)inv) >> 16);
                B = (uint8_t)(((sb >> 16) * (uint32_t)inv) >> 16);
                G = (uint8_t)(((sg >> 16) * (uint32_t)inv) >> 16);
                if ((R == 1 && G == 1 && B == 1) || (R == 0 && G == 0 && B == 0))
                    R = G = B = 0x10;
            }
            M8(out) = colour_8(R, G, B, cache, ranges, nranges, pal, quick);
        }
    }
}

static void FS98_STDCALL edges_24(uint32_t s, uint32_t back, uint32_t at);  /* 0x100062f0 */

/* 0x10005660 -- a surface for a DIB (`bits` its bits, or after its
 * palette), `w` by `h`, into *out: 8 bits shrunk to an 8-bit surface (over
 * `back` at `at` when given; `flags` to the shrink); else, or when that
 * surface cannot be had, a 24-bit one scaled as IMAGE_QUALITY says (1 area
 * averaging, 2 filtering, else nearest) and, for 24 bits with `back`, its
 * edges blended into it.
 * 1 when made. */
static uint32_t surface_from_bitmap(uint32_t info, uint32_t bits, int32_t w, int32_t h,
                                    uint32_t out, uint32_t back, uint32_t at, uint32_t flags)
{
    uint16_t bpp;
    uint32_t q;

    if (info == 0)
        return 0;
    bpp = R16(info, 0xe);
    if (bpp != 0x18 && bpp != 8)
        return 0;
    if (bits == 0) {
        bits = R32(info, 0) + info;
        if (R32(info, 0x10) == 3) {
            bits += 0xc;
        } else {
            uint32_t n = R32(info, 0x20);

            if (n == 0 && bpp <= 8)
                n = 1u << bpp;
            bits += n * 4;
        }
    }
    if (bpp == 8 && h_surface_new(out, w, h, 1) == 0) {
        if (back != 0)
            shrink_8_to_8(info, bits, M32(out), back, at, flags);
        else
            shrink_8_to_8_plain(info, bits, M32(out), flags);
        return 1;
    }
    if (h_surface_new(out, w, h, 4) != 0)
        return 0;
    q = D32(0x10025568);
    if (R16(info, 0xe) == 8) {
        if (q == 1)
            shrink_8(info, bits, M32(out));
        else if (q == 2)
            smooth_8(info, bits, M32(out));
        else
            scale_8(info, bits, M32(out));
        return 1;
    }
    if (q == 1)
        shrink_24(info, bits, M32(out));
    else if (q == 2)
        smooth_24(info, bits, M32(out));
    else
        scale_24(info, bits, M32(out));
    if (back != 0)
        edges_24(M32(out), back, at);
    return 1;
}

/* 0x100057e0 -- a 24-bit surface into an 8-bit one of HG2D's palette */
static void FS98_STDCALL to_8(uint32_t src, uint32_t dst)
{
    uint32_t pal = R32(HG2D, 0x8c), r, k;

    for (r = R32(src, 8); r-- != 0;) {
        uint32_t p = R32(R32(src, 0x10), 4 * r), d = R32(R32(dst, 0x10), 4 * r);

        for (k = R32(src, 4); k != 0; k--, d++, p += 3)
            M8(d) = colour_8(M8(p + 2), M8(p + 1), M8(p), DA(0x10010ee0), DA(0x1000f5d8), 2,
                             pal, 0);
    }
}

/* 0x100059e0 -- the same into the host's palette, by index */
static void FS98_STDCALL to_8_host(uint32_t src, uint32_t dst)
{
    uint8_t hostpal[0x300];
    uint32_t r, k;

    h_palette_copy(hostpal);
    for (r = R32(src, 8); r-- != 0;) {
        uint32_t p = R32(R32(src, 0x10), 4 * r), d = R32(R32(dst, 0x10), 4 * r);

        for (k = R32(src, 4); k != 0; k--, d++, p += 3)
            M8(d) = colour_8(M8(p + 2), M8(p + 1), M8(p), DA(0x10018ee0), DA(0x1000f5e8), 4,
                             fs98_handle(hostpal), 1);
    }
}

/* 0x10005bd0 -- a 24-bit surface into a 15-bit one, each pixel scaled by
 * the 8-bit `light` surface's at `at` (255 full).  Black keeps only the top
 * bit; (1,1,1) is 0x421 over the old top bits.  Kept from retail: the
 * test meant for a result of 0 or 0x421 looks at bit 15 alone, so every
 * result without it becomes at least 0x842 in its low bits.
 * RETAIL BUG (kept): PANEL-555-TEST -- bit 15 is tested where the colour is meant. */
static void FS98_STDCALL to_555(uint32_t src, uint32_t dst, uint32_t light, uint32_t at)
{
    uint32_t r, k;

    for (r = R32(src, 8); r-- != 0;) {
        uint32_t p = R32(R32(src, 0x10), 4 * r), d = R32(R32(dst, 0x10), 4 * r);
        uint32_t m = R32(R32(light, 0x10), 4 * (r + R32(at, 4))) + R32(at, 0);

        for (k = R32(src, 4); k != 0; k--, d += 2, p += 3, m++) {
            uint32_t v;

            if (M8(p + 2) == 0 && M8(p + 1) == 0 && M8(p) == 0) {
                R16(d, 0) &= 0x8000;
                continue;
            }
            if (M8(p + 2) == 1 && M8(p + 1) == 1 && M8(p) == 1) {
                R16(d, 0) = (R16(d, 0) & 0x8421) | 0x421;
                continue;
            }
            v = ((((uint32_t)M8(m) * M8(p + 2)) >> 11) & 0x1f) << 10 | (R16(d, 0) & 0x83ff);
            R16(d, 0) = (uint16_t)v;
            v = ((((uint32_t)M8(p + 1) * M8(m)) >> 11) & 0x1f) << 5 | (v & 0xfc1f);
            R16(d, 0) = (uint16_t)v;
            v = ((((uint32_t)M8(p) * M8(m)) >> 11) & 0x1f) | (v & 0xffe0);
            R16(d, 0) = (uint16_t)v;
            if ((v & 0x8000) == 0)
                R16(d, 0) = (uint16_t)((v & 0x8842) | 0x842);
        }
    }
}

/* 0x10005d20 -- the same into a 16-bit (565) one: black 0, (1,1,1) 0x821,
 * a result of 0 or 0x841 becomes 0x1042 */
static void FS98_STDCALL to_565(uint32_t src, uint32_t dst, uint32_t light, uint32_t at)
{
    uint32_t r, k;

    for (r = R32(src, 8); r-- != 0;) {
        uint32_t p = R32(R32(src, 0x10), 4 * r), d = R32(R32(dst, 0x10), 4 * r);
        uint32_t m = R32(R32(light, 0x10), 4 * (r + R32(at, 4))) + R32(at, 0);

        for (k = R32(src, 4); k != 0; k--, d += 2, p += 3, m++) {
            uint32_t v;

            if (M8(p + 2) == 0 && M8(p + 1) == 0 && M8(p) == 0) {
                R16(d, 0) = 0;
                continue;
            }
            if (M8(p + 2) == 1 && M8(p + 1) == 1 && M8(p) == 1) {
                R16(d, 0) = 0x821;
                continue;
            }
            v = ((((uint32_t)M8(m) * M8(p + 2)) >> 11) & 0x1f) << 11 | (R16(d, 0) & 0x7ff);
            R16(d, 0) = (uint16_t)v;
            v = ((((uint32_t)M8(p + 1) * M8(m)) >> 10) & 0x3f) << 5 | (v & 0xf81f);
            R16(d, 0) = (uint16_t)v;
            v = ((((uint32_t)M8(m) * M8(p)) >> 11) & 0x1f) | (v & 0xffe0);
            R16(d, 0) = (uint16_t)v;
            if ((uint16_t)v == 0 || (uint16_t)v == 0x841)
                R16(d, 0) = 0x1042;
        }
    }
}

/* 0x10005e50 -- a 24-bit surface into another, scaled by the light */
static void FS98_STDCALL light_24(uint32_t src, uint32_t dst, uint32_t light, uint32_t at)
{
    uint32_t r, k;

    for (r = R32(src, 8); r-- != 0;) {
        uint32_t p = R32(R32(src, 0x10), 4 * r), d = R32(R32(dst, 0x10), 4 * r);
        uint32_t m = R32(R32(light, 0x10), 4 * (r + R32(at, 4))) + R32(at, 0);

        for (k = R32(src, 4); k != 0; k--, d += 3, p += 3, m++) {
            M8(d + 2) = (uint8_t)(((uint32_t)M8(p + 2) * M8(m)) >> 8);
            M8(d + 1) = (uint8_t)(((uint32_t)M8(p + 1) * M8(m)) >> 8);
            M8(d) = (uint8_t)(((uint32_t)M8(m) * M8(p)) >> 8);
        }
    }
}

/* 0x10005f00 -- into a 32-bit one, the fourth byte 0 */
static void FS98_STDCALL light_32(uint32_t src, uint32_t dst, uint32_t light, uint32_t at)
{
    uint32_t r, k;

    for (r = R32(src, 8); r-- != 0;) {
        uint32_t p = R32(R32(src, 0x10), 4 * r), d = R32(R32(dst, 0x10), 4 * r);
        uint32_t m = R32(R32(light, 0x10), 4 * (r + R32(at, 4))) + R32(at, 0);

        for (k = R32(src, 4); k != 0; k--, d += 4, p += 3, m++) {
            M8(d + 2) = (uint8_t)(((uint32_t)M8(p + 2) * M8(m)) >> 8);
            M8(d + 1) = (uint8_t)(((uint32_t)M8(p + 1) * M8(m)) >> 8);
            M8(d + 3) = 0;
            M8(d) = (uint8_t)(((uint32_t)M8(p) * M8(m)) >> 8);
        }
    }
}

/* 0x10005fb0 -- pair[0] made the mask of pair[1]: 0 where it is black,
 * else colour word 3's low byte; a new 8-bit surface when the two are the
 * same */
static uint32_t FS98_STDCALL mask_make(uint32_t pair)
{
    uint32_t r, k;

    if (R32(pair, 4) == 0 || R32(pair, 0) == 0)
        return 0;
    if (R32(pair, 4) == R32(pair, 0))
        h_surface_new(pair, R32(R32(pair, 4), 4), R32(R32(pair, 4), 8), 1);
    for (r = R32(R32(pair, 4), 8); r-- != 0;) {
        uint32_t p = R32(R32(R32(pair, 4), 0x10), 4 * r);
        uint32_t d = R32(R32(R32(pair, 0), 0x10), 4 * r), p8 = p;

        for (k = R32(R32(pair, 4), 4); k != 0; k--, d++) {
            if (R32(R32(pair, 4), 0) == 1) {
                M8(d) = M8(p8) == 0 ? 0 : M8(R32(HG2D, 0x94) + 6);
                p8++;
            } else {
                M8(d) = (M8(p + 2) == 0 && M8(p + 1) == 0 && M8(p) == 0)
                            ? 0 : M8(R32(HG2D, 0x94) + 6);
                p += 3;
            }
        }
    }
    return 0;
}

/* 0x10006080 -- an 8-bit surface's rows copied into another's, the
 * second's width of bytes each */
static void FS98_STDCALL copy_8(uint32_t src, uint32_t dst)
{
    uint32_t r;

    for (r = R32(src, 8); r-- != 0;)
        memcpy((void *)(uintptr_t)R32(R32(dst, 0x10), 4 * r),
               (const void *)(uintptr_t)R32(R32(src, 0x10), 4 * r), R32(dst, 4));
}

/* 0x100060d0 -- pair[1] into pair[0] by the target's type: 1 8 bits (a
 * copy, or matched to HG2D's palette, or with flags bit 2 the host's), 2
 * 15 bits, 3 16 bits, 4 24 bits, 5 32 bits, each lit by `e`'s light
 * surface (+0x10) at `at` */
static uint32_t FS98_STDCALL surface_convert(uint32_t e, uint32_t pair, uint32_t at,
                                             uint32_t flags)
{
    uint32_t src = R32(pair, 4), dst = R32(pair, 0);

    if (src == 0 || dst == 0 || src == dst)
        return 0;
    switch (R32(dst, 0)) {
    case 1:
        if (R32(src, 0) == 1)
            copy_8(src, dst);
        else if (flags & 4)
            to_8_host(src, dst);
        else
            to_8(src, dst);
        break;
    case 2:
        to_555(src, dst, R32(e, 0x10), at);
        break;
    case 3:
        to_565(src, dst, R32(e, 0x10), at);
        break;
    case 4:
        light_24(src, dst, R32(e, 0x10), at);
        break;
    case 5:
        light_32(src, dst, R32(e, 0x10), at);
        break;
    }
    return 0;
}

/* 0x100061b0 -- clip a copy of *w by *h from (*sx, *sy) of a source sw by
 * sh to (*dx, *dy) of a target dw by dh, both ways; 0 if nothing is left,
 * else the height */
static uint32_t FS98_STDCALL clip(uint32_t psx, uint32_t psy, uint32_t pdx, uint32_t pdy,
                                  uint32_t pw, uint32_t ph, int32_t sw, int32_t sh,
                                  int32_t dw, int32_t dh)
{
    int32_t sx = M32(psx), sy = M32(psy), dx = M32(pdx), dy = M32(pdy);
    int32_t w = M32(pw), h = M32(ph), t;

    if (dx >= dw || (t = w + dx) < 0)
        return 0;
    if (dx < 0) {
        sx += w - t;
        w = t;
        dx = 0;
    }
    if (dy >= dh || (t = h + dy) < 0)
        return 0;
    if (dy < 0) {
        sy += h - t;
        dy = 0;
        h = t;
    }
    if (w + dx >= dw)
        w += dw - (w + dx);
    if (h + dy >= dh)
        h += dh - (h + dy);
    if (sx >= sw || (t = sx + w) < 0)
        return 0;
    if (sx < 0) {
        dx += w - t;
        sx = 0;
        w = t;
    }
    if (sy >= sh || (t = h + sy) < 0)
        return 0;
    if (sy < 0) {
        dy += h - t;
        sy = 0;
        h = t;
    }
    if (sx + w >= sw)
        w += sw - (sx + w);
    if (h + sy >= sh)
        h += sh - (h + sy);
    if (w <= 0 || h <= 0)
        return 0;
    M32(psx) = sx;
    M32(psy) = sy;
    M32(pdx) = dx;
    M32(pdy) = dy;
    M32(pw) = w;
    M32(ph) = h;
    return h;
}

/* 0x100062f0 -- a 24-bit gauge surface's black pixels next to colour
 * blended with the panel `back` (24 bits) behind it at `at`: the average
 * of its coloured neighbours moved towards the average of the background
 * where its neighbours are black, by a factor that falls as more of the
 * eight are coloured (0.9 for one .. 0.1 for eight).  Rows are read from
 * copies taken before the row above was changed.  Neighbours of (1,1,1)
 * count as neither; a result of black or (1,1,1) becomes (0x18,0x18,0x18).
 *
 * Kept from retail: the up-left neighbour is taken when the column and row
 * share a bit (i & j), not when both are nonzero; the background is read
 * round the pixel one left of and one row before the gauge's, the row
 * index going to -1 for the first; and a pixel with no coloured neighbour
 * counted (nn 0) or no background inside the surface's memory (nb 0) divides
 * by zero: ours gives the host's repaired quotient (0x7fffffff) without a
 * fault (pn_idiv).
 * RETAIL BUG (kept): PANEL-EDGES-AND -- the up-left test `(i & j) != 0` where both nonzero is meant. */
static void FS98_STDCALL edges_24(uint32_t s, uint32_t back, uint32_t at)
{
    static const double factor[9] = { 1.0, 0.9, 0.8, 0.6, 0.5, 0.4, 0.3, 0.2, 0.1 };
    uint8_t none[3] = { 0, 0, 0 };
    int32_t sx = 0, sy = 0, ax = R32(at, 0), ay = R32(at, 4);
    int32_t w = R32(s, 4), h = R32(s, 8), i, j;
    uint32_t prevb = 0, curb = 0, nextb = 0, stride, lo, hi;

    if (clip(fs98_handle(&sx), fs98_handle(&sy), fs98_handle(&ax), fs98_handle(&ay), fs98_handle(&w), fs98_handle(&h), R32(s, 4), R32(s, 8),
             R32(back, 4), R32(back, 8)) == 0)
        return;
    stride = R32(s, 0xc);
    h_alloc(1, stride, &prevb, 0);
    h_alloc(1, stride, &curb, 0);
    h_alloc(1, stride, &nextb, 0);
    if (prevb == 0 || curb == 0 || nextb == 0)
        goto done;
    lo = R32(R32(back, 0x10), 0);
    hi = R32(R32(back, 0x10), 4 * (R32(back, 8) - 1)) + R32(back, 4) * 3;
    for (j = 0; j < h; j++) {
        uint32_t srow = R32(R32(s, 0x10), 4 * j);
        uint32_t bp = R32(R32(back, 0x10), 4 * (j + ay) - 4) + ax * 3 - 3;
        uint32_t prev, cur, next, out;

        if (j != 0)
            h_memmove(prevb, curb, stride);
        h_memmove(curb, srow, stride);
        if (j < h - 1)
            h_memmove(nextb, srow + stride, stride);
        next = nextb;
        prev = prevb;
        cur = curb;
        out = srow;
        for (i = 0; i < w; i++, out += 3, bp += 3, prev += 3, cur += 3, next += 3) {
            int32_t v[8];
            uint32_t at8[8], bk[8], k, nn = 0, nb = 0;
            int32_t snr = 0, sng = 0, snb = 0, sbr = 0, sbg = 0, sbb = 0;
            uint8_t R, G, B;
            double f;

            if (M32(cur) & 0xffffff)
                continue;
            v[0] = (i & j) != 0 ? (int32_t)(M32(prev - 3) & 0xffffff) : -1;
            v[1] = j != 0 ? (int32_t)(M32(prev) & 0xffffff) : -1;
            v[2] = j != 0 && i < w - 1 ? (int32_t)(M32(prev + 3) & 0xffffff) : -1;
            v[3] = i != 0 ? (int32_t)(M32(cur - 3) & 0xffffff) : -1;
            v[4] = i < w - 1 ? (int32_t)(M32(cur + 3) & 0xffffff) : -1;
            v[5] = i != 0 && j < h - 1 ? (int32_t)(M32(next - 3) & 0xffffff) : -1;
            v[6] = j < h - 1 ? (int32_t)(M32(next) & 0xffffff) : -1;
            v[7] = i < w - 1 && j < h - 1 ? (int32_t)(M32(next + 3) & 0xffffff) : -1;
            at8[0] = v[0] < 0 ? fs98_handle(none) : prev - 3;
            at8[1] = v[1] < 0 ? fs98_handle(none) : prev;
            at8[2] = v[2] < 0 ? fs98_handle(none) : prev + 3;
            at8[3] = v[3] < 0 ? fs98_handle(none) : cur - 3;
            at8[4] = v[4] < 0 ? fs98_handle(none) : cur + 3;
            at8[5] = v[5] < 0 ? fs98_handle(none) : next - 3;
            at8[6] = v[6] < 0 ? fs98_handle(none) : next;
            at8[7] = v[7] < 0 ? fs98_handle(none) : next + 3;
            for (k = 0; k < 8; k++)
                if (v[k] < 0)
                    v[k] = 0;
            if ((v[0] | v[1] | v[2] | v[3] | v[4] | v[5] | v[6] | v[7]) == 0)
                continue;
            bk[0] = bp - R32(back, 0xc) - 3;
            bk[1] = bp - R32(back, 0xc);
            bk[2] = bp - R32(back, 0xc) + 3;
            bk[3] = bp - 3;
            bk[4] = bp + 3;
            bk[5] = bp + R32(back, 0xc) - 3;
            bk[6] = bp + R32(back, 0xc);
            bk[7] = bp + R32(back, 0xc) + 3;
            for (k = 0; k < 8; k++) {
                if (bk[k] < lo || bk[k] > hi || v[k] == 0x10101)
                    continue;
                if (v[k] != 0) {
                    nn++;
                    snr += M8(at8[k] + 2);
                    sng += M8(at8[k] + 1);
                    snb += M8(at8[k]);
                } else {
                    nb++;
                    sbr += M8(bk[k] + 2);
                    sbg += M8(bk[k] + 1);
                    sbb += M8(bk[k]);
                }
            }
            snr = pn_idiv(snr, (int32_t)nn);
            snb = pn_idiv(snb, (int32_t)nn);
            sng = pn_idiv(sng, (int32_t)nn);
            f = factor[nn];
            R = (uint8_t)FTOL(FI(pn_idiv(sbr, (int32_t)nb) - snr) * f) + (uint8_t)snr;
            M8(out + 2) = R;
            B = (uint8_t)FTOL(FI(pn_idiv(sbb, (int32_t)nb) - snb) * f) + (uint8_t)snb;
            M8(out) = B;
            G = (uint8_t)FTOL(FI(pn_idiv(sbg, (int32_t)nb) - sng) * f) + (uint8_t)sng;
            M8(out + 1) = G;
            if ((R == 0 && G == 0 && M8(out) == 0) ||
                (M8(out + 2) == 1 && M8(out + 1) == 1 && M8(out) == 1)) {
                M8(out + 2) = 0x18;
                M8(out) = 0x18;
                M8(out + 1) = 0x18;
            }
        }
    }
done:
    if (prevb != 0)
        h_free(&prevb);
    if (curb != 0)
        h_free(&curb);
    if (nextb != 0)
        h_free(&nextb);
}

/* 0x10006dc0 -- a rectangle `size` (w, h) of `src` at `at_src` copied to
 * `dst` at `at_dst`, both of one type, in bytes, clipped to both; with
 * flags bit 0 the bytes equal to the key at 0x10010e74 are left out */
static void FS98_STDCALL blit(uint32_t dst, uint32_t src, uint32_t at_dst, uint32_t at_src,
                              uint32_t size, uint32_t flags)
{
    int32_t dx, dy, sx, sy, w, h;
    uint32_t d, s, k;

    if (src == 0 || dst == 0 || R32(src, 0) != R32(dst, 0))
        return;
    dx = R32(at_dst, 0);
    dy = R32(at_dst, 4);
    sx = R32(at_src, 0);
    sy = R32(at_src, 4);
    w = R32(size, 0);
    h = R32(size, 4);
    if (clip(fs98_handle(&dx), fs98_handle(&dy), fs98_handle(&sx), fs98_handle(&sy), fs98_handle(&w), fs98_handle(&h), R32(dst, 4), R32(dst, 8),
             R32(src, 4), R32(src, 8)) == 0)
        return;
    d = R32(R32(dst, 0x10), 4 * dy) + dx;
    if (flags & 1) {
        s = R32(R32(src, 0x10), 4 * sy) + sx;
        for (; h > 0; h--) {
            for (k = 0; k < (uint32_t)w; k++)
                if (M8(s + k) != D8(0x10010e74))
                    M8(d + k) = M8(s + k);
            s += R32(src, 0xc);
            d += R32(dst, 0xc);
        }
        return;
    }
    s = R32(R32(src, 0x10), 4 * sy) + sx;
    for (; h > 0; h--) {
        h_memmove(d, s, w);
        s += R32(src, 0xc);
        d += R32(dst, 0xc);
    }
}

/* 0x10006f20 -- `dst` made from `base` at `at`, then `over` keyed onto it,
 * then the key colour (1,1,1 in each format) turned black */
static void FS98_STDCALL compose(uint32_t dst, uint32_t over, uint32_t base, uint32_t at)
{
    uint32_t p, k;

    blit(dst, base, DA(0x10010e60), at, dst + 4, 0);
    blit(dst, over, DA(0x10010e60), DA(0x10010e60), dst + 4, 1);
    p = R32(dst, 0x18);
    switch (R32(dst, 0)) {
    case 1:
        for (k = 0; k < R32(dst, 0x14); k++, p++)
            if (M8(p) == 1)
                M8(p) = 0;
        break;
    case 2:
        for (k = 0; k < R32(dst, 0x14); k += 2, p += 2) {
            uint16_t v = R16(p, 0);

            if ((v & 0x7c00) == 0x400 && (v & 0x1f) == 1 && (v & 0x3e0) == 0x20)
                R16(p, 0) = v & 0x8000;
        }
        break;
    case 3:
        for (k = 0; k < R32(dst, 0x14); k += 2, p += 2) {
            uint16_t v = R16(p, 0);

            if ((v & 0xf800) == 0x800 && (v & 0x1f) == 1 && (v & 0x7e0) == 0x20)
                R16(p, 0) = 0;
        }
        break;
    case 4:
        for (k = 0; k < R32(dst, 0x14); k += 3, p += 3)
            if (M8(p + 2) == 1 && M8(p) == 1 && M8(p + 1) == 1) {
                M8(p + 2) = 0;
                M8(p) = 0;
                M8(p + 1) = 0;
            }
        break;
    case 5:
        for (k = 0; k < R32(dst, 0x14); k += 4, p += 4)
            if ((M32(p) & 0xffffff) == 0x10101)
                M32(p) = 0;
        break;
    }
}

/* 0x100070c0 -- a DIB section of surface type `type` (0/1 8 bits with the
 * panel colours' palette: HG2D's through its remap, or with flags bit 2 the
 * host's; 2/3 16; 4 24; 5 32), `w` by `h` top down, its bits to *bits.
 * Retail has no header for a type past 5 and writes through an
 * uninitialised pointer; here a null one.
 * Not reproduced (PANEL-DIB-NEW): the indeterminate address -- ours writes through a null pointer. */
static uint32_t FS98_STDCALL dib_new(uint32_t type, int32_t w, int32_t h, uint32_t bits,
                                     uint32_t flags)
{
    uint8_t hostpal[0x300];
    uint32_t info = 0, k, rg, pal;
    HBITMAP bm;

    switch (type) {
    case 0:
    case 1:
        h_alloc(1, 0x428, &info, 1);
        R32(info, 0x10) = 0;
        R16(info, 0xe) = 8;
        for (k = 0; k < 0x100; k++) {
            M8(info + 0x28 + 4 * k + 2) = 0;
            M8(info + 0x28 + 4 * k) = 0;
            M8(info + 0x28 + 4 * k + 1) = 0;
            M8(info + 0x28 + 4 * k + 3) = 0;
        }
        if (flags & 4) {
            h_palette_copy(hostpal);
            for (rg = DA(0x1000f5e8); rg < DA(0x1000f608); rg += 8)
                for (k = R32(rg, 0); (int32_t)k <= (int32_t)R32(rg, 4); k++) {
                    M8(info + 0x28 + 4 * k + 2) = hostpal[3 * k];
                    M8(info + 0x28 + 4 * k) = hostpal[3 * k + 2];
                    M8(info + 0x28 + 4 * k + 1) = hostpal[3 * k + 1];
                }
        } else {
            pal = R32(HG2D, 0x8c);
            for (rg = DA(0x1000f5d8); rg < DA(0x1000f5e8); rg += 8)
                for (k = R32(rg, 0); (int32_t)k <= (int32_t)R32(rg, 4); k++) {
                    M8(info + 0x28 + 4 * M8(R32(HG2D, 0x90) + k) + 2) = M8(pal + 3 * k);
                    M8(info + 0x28 + 4 * M8(R32(HG2D, 0x90) + k)) = M8(pal + 3 * k + 2);
                    M8(info + 0x28 + 4 * M8(R32(HG2D, 0x90) + k) + 1) = M8(pal + 3 * k + 1);
                }
        }
        break;
    case 2:
    case 3:
        h_alloc(1, 0x28, &info, 1);
        R16(info, 0xe) = 0x10;
        break;
    case 4:
        h_alloc(1, 0x28, &info, 1);
        R16(info, 0xe) = 0x18;
        break;
    case 5:
        h_alloc(1, 0x28, &info, 1);
        R16(info, 0xe) = 0x20;
        break;
    }
    /* RETAIL BUG (kept): PANEL-DIB-NEW -- past type 5 no header was allocated and the write goes through
     * a pointer that was never set (ours: null, so the write is still invalid). */
    R32(info, 0) = 0x28;
    R32(info, 4) = w;
    R32(info, 8) = -h;
    R16(info, 0xc) = 1;
    R32(info, 0x10) = 0;
    bm = CreateDIBSection(NULL, (BITMAPINFO *)(uintptr_t)info, 0, (void **)(uintptr_t)bits,
                          NULL, 0);
    h_free(&info);
    return fs98_handle(bm);
}

/* 0x10007300 -- a surface record (as host +0x1b4's) over the bits *bits:
 * type, w, h, the row's bytes (by the bytes a pixel at 0x1000f5c0, to a
 * dword), the row table, the size, the bits.  -1 for a type past 5. */
static uint32_t FS98_STDCALL surface_over(uint32_t out, int32_t w, int32_t h, int32_t type,
                                          uint32_t bits)
{
    uint32_t rec, r, p;

    if (type < 0 || type >= 6)
        return 0xffffffff;
    h_alloc(1, 0x20, &rec, 1);
    R32(rec, 0) = type;
    R32(rec, 4) = w;
    R32(rec, 8) = h;
    R32(rec, 0xc) = D32(0x1000f5c0 + 4 * type) * w;
    R32(rec, 0xc) = (R32(rec, 0xc) + 3) & ~3u;
    R32(rec, 0x14) = R32(rec, 0xc) * R32(rec, 8);
    R32(rec, 0x18) = M32(bits);
    h_alloc(1, R32(rec, 8) * 4, rec + 0x10, 1);
    p = R32(rec, 0x18);
    for (r = 0; (int32_t)r < (int32_t)R32(rec, 8); r++) {
        R32(R32(rec, 0x10), 4 * r) = p;
        p += R32(rec, 0xc);
    }
    M32(out) = rec;
    return 0;
}

/* 0x100073e0 -- free a surface_over record (not its bits) */
static uint32_t surface_over_free_at(uint32_t rec, uint32_t *r)
{
    if (rec == 0)
        return 0xffffffff;
    if (R32(rec, 0x10) != 0)
        h_free(rec + 0x10);
    LEFT_CALL(r, HC(0x214, f1), 1, fs98_handle(&rec));
    return 0;
}

static __attribute__((unused)) uint32_t FS98_STDCALL surface_over_free(uint32_t rec)
{
    return surface_over_free_at(rec, NULL);
}

/* ---- the gauge variables' functions, named in the table at 0x10000610 -------------
 *
 * Each is f(var, op) on a gauge's MODULE_VAR (+0x4 its pointer, +0x8 its
 * type, +0xc its value): op 0 makes it a 64-bit float (type 0x21) with no
 * pointer, op 1 works its value out. */
#define VAR_INIT(v) do { R32(v, 4) = 0; R32(v, 8) = 0x21; } while (0)
#define VAL(v) RDB(v, 0xc)
#define GD(o) MD(GLOBAL + (o))

/* the angle, in degrees, stepped into (0, 360] as retail steps it: by
 * stores above, in the x87 below */
static void wrap_360(uint32_t v)
{
    long double x;

    if ((long double)VAL(v) > PN_RD(0x1000e0a8))
        do {
            x = (long double)VAL(v) - PN_RD(0x1000e0a8);
            VAL(v) = (double)x;
        } while (x > PN_RD(0x1000e0a8));
    if ((long double)VAL(v) > PN_RD(0x1000e0b0))
        return;
    x = VAL(v);
    do
        x -= PN_RD(0x1000e0b8);
    while (!(x > PN_RD(0x1000e0b0)));
    VAL(v) = (double)x;
}

/* 0x10007420, 0x10007480, 0x100074e0, 0x10007540: a GLOBAL double over a
 * 1/256 scale (GLOBAL +0xaf4) */
static void var_scaled(uint32_t v, uint32_t op, uint32_t field)
{
    long double a;

    if (op == 0) {
        VAR_INIT(v);
        return;
    }
    if (op != 1)
        return;
    a = GD(field);
    VAL(v) = (double)a;
    VAL(v) = (double)(a / (FI((int16_t)G16(0xaf4)) * PN_RD(0x1000e070)));
}
static uint32_t FS98_STDCALL v_7420(uint32_t v, uint32_t op) { var_scaled(v, op, 0x918); return 0; }
static uint32_t FS98_STDCALL v_7480(uint32_t v, uint32_t op) { var_scaled(v, op, 0x9b0); return 0; }
static uint32_t FS98_STDCALL v_74e0(uint32_t v, uint32_t op) { var_scaled(v, op, 0xa48); return 0; }
static uint32_t FS98_STDCALL v_7540(uint32_t v, uint32_t op) { var_scaled(v, op, 0xae0); return 0; }

/* 0x100075a0 -- height above the ground, feet unless metric */
static uint32_t FS98_STDCALL v_75a0(uint32_t v, uint32_t op)
{
    long double x;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    x = FI((uint32_t)G16(0x330) - (uint32_t)G16(0xf48)) * PN_RD(0x1000e078);
    VAL(v) = (double)x;
    x += FI(G32(0x574));
    VAL(v) = (double)x;
    if (G16(0xc18) != 2)
        VAL(v) = (double)(x * PN_RD(0x1000e080));
    return 0;
}

#define VAR_SIMPLE(name, expr) \
    static uint32_t FS98_STDCALL name(uint32_t v, uint32_t op) \
    { \
        if (op == 0) { \
            VAR_INIT(v); \
            return 0; \
        } \
        if (op == 1) \
            VAL(v) = (double)(expr); \
        return 0; \
    }

VAR_SIMPLE(v_7620, FI(G16(0x330)) * PN_RD(0x1000e088))                        /* 0x10007620 */
VAR_SIMPLE(v_7670, FI(G16(0x330)) * PN_RD(0x1000e090))                        /* 0x10007670 */
VAR_SIMPLE(v_76c0, FI(G32(0x578)) * PN_RD(0x1000e098))                        /* 0x100076c0 */
VAR_SIMPLE(v_7750, FIU(G32(0x57c)) * PN_RD(0x1000e098))                       /* 0x10007750 */
VAR_SIMPLE(v_7da0, FIU(G32(0x2c0) * 360u) * PN_RD(0x1000e0e8))                /* 0x10007da0 */

/* 0x10007700, 0x100077a0: a double through GLOBAL +0x11d4's +0x20/+0x24,
 * copied as two dwords */
static uint32_t FS98_STDCALL v_7700(uint32_t v, uint32_t op)
{
    uint32_t p;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    p = R32(G32(0x11d4), 0x20);
    R32(v, 0xc) = R32(p, 0);
    R32(v, 0x10) = R32(p, 4);
    return 0;
}

static uint32_t FS98_STDCALL v_77a0(uint32_t v, uint32_t op)
{
    uint32_t p;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    p = R32(G32(0x11d4), 0x24);
    R32(v, 0xc) = R32(p, 0);
    R32(v, 0x10) = R32(p, 4);
    return 0;
}

/* 0x100077f0 -- the heading less the magnetic variation */
static uint32_t FS98_STDCALL v_77f0(uint32_t v, uint32_t op)
{
    long double x;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    x = FIU(G32(0x580)) * PN_RD(0x1000e098);
    VAL(v) = (double)x;
    VAL(v) = (double)(x - FI(G16(0x2a0)) * PN_RD(0x1000e0a0));
    wrap_360(v);
    return 0;
}

/* 0x100078c0 -- the heading less (GLOBAL +0xc3e less the variation) */
static uint32_t FS98_STDCALL v_78c0(uint32_t v, uint32_t op)
{
    long double x;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    x = FIU(G32(0x580)) * PN_RD(0x1000e098);
    VAL(v) = (double)x;
    VAL(v) = (double)(x - FI((int32_t)(int16_t)G16(0xc3e) - (int32_t)G16(0x2a0)) *
                              PN_RD(0x1000e0c0));
    wrap_360(v);
    return 0;
}

/* 0x100079a0 -- the heading */
static uint32_t FS98_STDCALL v_79a0(uint32_t v, uint32_t op)
{
    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    VAL(v) = (double)(FIU(G32(0x580)) * PN_RD(0x1000e098));
    wrap_360(v);
    return 0;
}

/* 0x10007a50 -- the ADF needle's bearing, 90 with no station */
static uint32_t FS98_STDCALL v_7a50(uint32_t v, uint32_t op)
{
    uint32_t s;
    long double x;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    s = G32(0x384);
    if (s == 0 || (s = R32(s, 4)) == 0 || R8(s, 0x1c) == 8) {
        R32(v, 0xc) = 0;
        R32(v, 0x10) = 0x40568000;
        return 0;
    }
    x = FI(G16(0xc60)) - (FIU(G32(0x580) >> 16) - FI(G16(0x2a0)));
    x = (x - PN_RD(0x1000e0c8)) * PN_RD(0x1000e0a0);
    VAL(v) = (double)x;
    if (x < PN_RD(0x1000e0b0))
        VAL(v) = (double)(x - PN_RD(0x1000e0b8));
    if (!((long double)VAL(v) < PN_RD(0x1000e0a8)))
        VAL(v) = (double)((long double)VAL(v) - PN_RD(0x1000e0a8));
    return 0;
}

/* 0x10007b70, 0x10007bf0: MAIN +0x80's tenths, -1 for none or failure */
static void var_main_tenths(uint32_t v, uint32_t op, uint32_t what)
{
    int32_t t = op;

    if (op == 0) {
        VAR_INIT(v);
        return;
    }
    if (op != 1)
        return;
    if (MN(0x80, f2)(what, fs98_handle(&t)) != 0) {
        R32(v, 0xc) = 0;
        R32(v, 0x10) = 0xbff00000;
    } else if (t == -1) {
        VAL(v) = PN_RD(0x1000e0d0);
    } else {
        VAL(v) = (double)(FI(t) * PN_RD(0x1000e0d8));
    }
}
static uint32_t FS98_STDCALL v_7b70(uint32_t v, uint32_t op) { var_main_tenths(v, op, 1); return 0; }
static uint32_t FS98_STDCALL v_7bf0(uint32_t v, uint32_t op) { var_main_tenths(v, op, 3); return 0; }

/* 0x10007c70, 0x10007cd0: MAIN +0x80's whole value, 0 on failure */
static void var_main_whole(uint32_t v, uint32_t op, uint32_t what)
{
    int32_t t = op;

    if (op == 0) {
        VAR_INIT(v);
        return;
    }
    if (op != 1)
        return;
    if (MN(0x80, f2)(what, fs98_handle(&t)) != 0) {
        R32(v, 0xc) = 0;
        R32(v, 0x10) = 0;
    } else {
        VAL(v) = (double)FI(t);
    }
}
static uint32_t FS98_STDCALL v_7c70(uint32_t v, uint32_t op) { var_main_whole(v, op, 2); return 0; }
static uint32_t FS98_STDCALL v_7cd0(uint32_t v, uint32_t op) { var_main_whole(v, op, 4); return 0; }

/* 0x10007d30 -- by GLOBAL +0x612: +0x2b8 or +0x2bc in 1/128ths; for any
 * other retail scales what is left in the op's slot, 1
 * RETAIL BUG (kept): PANEL-ZOOM-ADDRESS-2 -- only op 1 reaches the scaling; with GLOBAL +0x612 selecting
 * neither case the value stays at 1 and that is scaled. */
static uint32_t FS98_STDCALL v_7d30(uint32_t v, uint32_t op)
{
    int32_t t = op;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    if (G16(0x612) == 0)
        t = G32(0x2b8);
    else if (G16(0x612) == 1)
        t = G32(0x2bc);
    VAL(v) = (double)(FI(t) * PN_RD(0x1000e0e0));
    return 0;
}

/* 0x10007e00, 0x10007ec0: three products of GLOBAL dwords, as 2^-23 */
static void var_products(uint32_t v, uint32_t op, uint32_t a, uint32_t b, uint32_t c,
                         uint32_t d, uint32_t e, uint32_t f)
{
    long double x;

    if (op == 0) {
        VAR_INIT(v);
        return;
    }
    if (op != 1)
        return;
    x = FIU(G32(a)) * FIU(G32(b));
    x = x + FIU(G32(c)) * FIU(G32(d));
    x = x + FIU(G32(e)) * FIU(G32(f));
    VAL(v) = (double)(x * PN_RD(0x1000e0f0));
}
static uint32_t FS98_STDCALL v_7e00(uint32_t v, uint32_t op)
{
    var_products(v, op, 0xba0, 0xb9c, 0xba4, 0xba8, 0xb94, 0xb98);
    return 0;
}
static uint32_t FS98_STDCALL v_7ec0(uint32_t v, uint32_t op)
{
    var_products(v, op, 0xb80, 0xb7c, 0xb8c, 0xb90, 0xb84, 0xb88);
    return 0;
}
VAR_SIMPLE(v_7f80, FIU(G32(0xb74)) * FIU(G32(0xb78)) * PN_RD(0x1000e0f0))     /* 0x10007f80 */

/* 0x10007ff0 -- 1, 2 or 3 by which of GLOBAL +0xbb0, +0xbae, +0xbac is
 * set first, else 0 */
static uint32_t FS98_STDCALL v_7ff0(uint32_t v, uint32_t op)
{
    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    R32(v, 0xc) = 0;
    if (G16(0xbb0) != 0)
        R32(v, 0x10) = 0x3ff00000;
    else if (G16(0xbae) != 0)
        R32(v, 0x10) = 0x40000000;
    else if (G16(0xbac) != 0)
        R32(v, 0x10) = 0x40080000;
    else
        R32(v, 0x10) = 0;
    return 0;
}

/* 0x10008070 -- the active view's zoom (GLOBAL +0x11a0's view block: the
 * map's, or the mode's), in 1/64ths; nothing without a view.  For a mode
 * past 4 retail scales the variable's own address (its first argument's
 * slot, which it reads for the op's).
 * RETAIL BUG (kept): PANEL-ZOOM-ADDRESS. */
static uint32_t FS98_STDCALL v_8070(uint32_t v, uint32_t op)
{
    uint32_t w, x = v;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    w = G32(0x11a0);
    if (w == 0)
        return 0;
    if (R32(w, 0x10) == 1)
        x = R16(w, 0x26);
    else if (R32(w, 0x14) <= 4)
        x = R16(w, 0x1c + 2 * R32(w, 0x14));
    VAL(v) = (double)(FIU(x) * PN_RD(0x1000e0f8));
    return 0;
}

/* 0x10008130 -- GLOBAL +0x7d4 in 1/65536ths, in feet unless metric */
static uint32_t FS98_STDCALL v_8130(uint32_t v, uint32_t op)
{
    long double x;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    x = FIU(G32(0x7d4)) * PN_RD(0x1000e0e8);
    VAL(v) = (double)x;
    if (G16(0xc18) != 2)
        VAL(v) = (double)(x * PN_RD(0x1000e100));
    return 0;
}

/* 0x100081a0 -- GLOBAL +0x7f0: scaled when metric, else its whole part */
static uint32_t FS98_STDCALL v_81a0(uint32_t v, uint32_t op)
{
    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    if (G16(0xc18) == 2)
        VAL(v) = (double)(FI(G32(0x7f0)) * PN_RD(0x1000e108));
    else
        VAL(v) = (double)FI((int32_t)G32(0x7f0) / 0x10000);
    return 0;
}

/* 0x10008210.. -- the tuned stations (GLOBAL +0x384's +0 and +4): a byte
 * (type 4), the name (type 0x26), and two words as doubles; zeros
 * without one */
static uint32_t station(uint32_t which)
{
    uint32_t s = G32(0x384);

    return s == 0 ? 0 : R32(s, which);
}

static void var_station_byte(uint32_t v, uint32_t op, uint32_t which)
{
    uint32_t s;

    if (op == 0) {
        R32(v, 4) = 0;
        R32(v, 8) = 4;
        return;
    }
    if (op != 1)
        return;
    s = station(which);
    R32(v, 0xc) = s == 0 ? 0 : R8(s, 0x1c);
}

static void var_station_name(uint32_t v, uint32_t op, uint32_t which)
{
    uint32_t s;

    if (op == 0) {
        R32(v, 4) = 0;
        R32(v, 8) = 0x26;
        return;
    }
    if (op != 1)
        return;
    s = station(which);
    R32(v, 0xc) = s == 0 ? 0 : s + 0x22;
}

static void var_station_word(uint32_t v, uint32_t op, uint32_t which, uint32_t field)
{
    uint32_t s;

    if (op == 0) {
        VAR_INIT(v);
        return;
    }
    if (op != 1)
        return;
    s = station(which);
    if (s == 0) {
        R32(v, 0xc) = 0;
        R32(v, 0x10) = 0;
        return;
    }
    VAL(v) = (double)FI(R16(s, field));
}

static uint32_t FS98_STDCALL v_8210(uint32_t v, uint32_t op) { var_station_byte(v, op, 0); return 0; }
static uint32_t FS98_STDCALL v_8270(uint32_t v, uint32_t op) { var_station_name(v, op, 0); return 0; }
static uint32_t FS98_STDCALL v_82d0(uint32_t v, uint32_t op) { var_station_word(v, op, 0, 0x1a); return 0; }
static uint32_t FS98_STDCALL v_8340(uint32_t v, uint32_t op) { var_station_word(v, op, 0, 0x18); return 0; }
static uint32_t FS98_STDCALL v_83b0(uint32_t v, uint32_t op) { var_station_byte(v, op, 4); return 0; }
static uint32_t FS98_STDCALL v_8410(uint32_t v, uint32_t op) { var_station_name(v, op, 4); return 0; }
static uint32_t FS98_STDCALL v_8470(uint32_t v, uint32_t op) { var_station_word(v, op, 4, 0x1a); return 0; }
static uint32_t FS98_STDCALL v_84e0(uint32_t v, uint32_t op) { var_station_word(v, op, 4, 0x18); return 0; }

/* 0x10008550, 0x100085b0: the third station (+8): its name at +0x1a, its
 * word at +0x18 */
static uint32_t FS98_STDCALL v_8550(uint32_t v, uint32_t op)
{
    uint32_t s;

    if (op == 0) {
        R32(v, 4) = 0;
        R32(v, 8) = 0x26;
        return 0;
    }
    if (op != 1)
        return 0;
    s = station(8);
    R32(v, 0xc) = s == 0 ? 0 : s + 0x1a;
    return 0;
}
static uint32_t FS98_STDCALL v_85b0(uint32_t v, uint32_t op) { var_station_word(v, op, 8, 0x18); return 0; }

/* 0x10008620 -- the third station's bearing (GLOBAL +0xc6a in degrees,
 * whole), 90 without one */
static uint32_t FS98_STDCALL v_8620(uint32_t v, uint32_t op)
{
    uint32_t s;

    if (op == 0) {
        VAR_INIT(v);
        return 0;
    }
    if (op != 1)
        return 0;
    s = station(8);
    if (s == 0 || R16(s, 0x18) == 0) {
        R32(v, 0xc) = 0;
        R32(v, 0x10) = 0x40568000;
        return 0;
    }
    VAL(v) = (double)FI((int32_t)((int16_t)G16(0xc6a) * 360) / 0x10000);
    return 0;
}

/* 0x100086a0.. -- a bit of SOUND +0x44's state as 1 or 0 */
static void var_sound(uint32_t v, uint32_t op, uint32_t mask)
{
    if (op == 0) {
        VAR_INIT(v);
        return;
    }
    if (op != 1)
        return;
    R32(v, 0xc) = 0;
    R32(v, 0x10) = (SN(0x44, f0)() & mask) != 0 ? 0x3ff00000 : 0;
}
static uint32_t FS98_STDCALL v_86a0(uint32_t v, uint32_t op) { var_sound(v, op, 0x01); return 0; }
static uint32_t FS98_STDCALL v_86f0(uint32_t v, uint32_t op) { var_sound(v, op, 0x02); return 0; }
static uint32_t FS98_STDCALL v_8740(uint32_t v, uint32_t op) { var_sound(v, op, 0x10); return 0; }
static uint32_t FS98_STDCALL v_8790(uint32_t v, uint32_t op) { var_sound(v, op, 0x04); return 0; }
static uint32_t FS98_STDCALL v_87e0(uint32_t v, uint32_t op) { var_sound(v, op, 0x08); return 0; }

/* the variables' table: id i at 0x1000f608 + 16 i, { link, offset, type,
 * function } */
#define VT(id, o) D32(0x1000f608 + 16 * (id) + (o))

/* 0x10008830 -- Linkage +0x94: a named variable a gauge publishes, at the
 * head of the list at 0x10010e88: { name, pointer, type, next } and the
 * name */
static uint32_t FS98_STDCALL named_add(uint32_t ptr, uint32_t type, uint32_t name)
{
    uint32_t rec = name;

    h_alloc(1, h_strlen(name) + 0x11, &rec, 0);
    h_strcpy(rec + 0x10, name);
    R32(rec, 0) = rec + 0x10;
    R32(rec, 4) = ptr;
    R32(rec, 8) = type;
    R32(rec, 0xc) = D32(0x10010e88);
    D32(0x10010e88) = rec;
    return rec;
}

/* 0x100088b0 -- Linkage +0x98: a gauge's variable made ready: by its
 * function's op 0, or its pointer and type from the table.  Kept from
 * retail: the test for a GLOBAL entry (which would take one more
 * indirection) compares the entry's link with GLOBAL's address, which the
 * table never holds. */
static uint32_t var_init_at(uint32_t v, uint32_t *r)
{
    uint32_t id, p;

    if (v == 0)
        return 0;
    id = R32(v, 0);
    if (id == 0) {
        R32(v, 4) = 0;
        R32(v, 8) = 0;
        if (r)
            r[LEFT_ECX] = 0;
        return 0;
    }
    if (VT(id, 0xc) != 0)
        return LEFT_CALL(r, CALL(DA(0x1000f608 + 16 * id), 0xc, f2), 2, v, 0);
    p = M32(VT(id, 0));
    if (p == 0) {
        R32(v, 4) = 0;
        R32(v, 8) = 0;
        if (r) {
            r[LEFT_ECX] = id * 16;
            r[LEFT_EDX] = 0;
        }
        return 0;
    }
    R32(v, 4) = p + VT(id, 4);
    if (VT(id, 0) == GLOBAL)
        R32(v, 4) = M32(p + VT(id, 4));
    R32(v, 8) = VT(id, 8);
    if (r) {
        r[LEFT_ECX] = R32(v, 8);
        r[LEFT_EDX] = R32(v, 4);
    }
    return VT(id, 8);
}

static uint32_t FS98_STDCALL var_init(uint32_t v)
{
    return var_init_at(v, NULL);
}

/* 0x10008920 -- Linkage +0x9c: a variable by name from the list */
/* With no record everything is kept; a miss leaves what the last compare left. */
static void named_find_at(uint32_t v, uint32_t name, uint32_t *r)
{
    uint32_t rec;

    R32(v, 4) = 0;
    R32(v, 8) = 0;
    for (rec = D32(0x10010e88); rec != 0; rec = R32(rec, 0xc))
        if (LEFT_CALL(r, HC(0x2bc, f2), 2, fs98_handle(name), R32(rec, 0)) == 0) {
            R32(v, 4) = R32(rec, 4);
            R32(v, 8) = R32(rec, 8);
            if (r) {
                r[LEFT_EDX] = R32(rec, 4);
                r[LEFT_EAX] = R32(rec, 8);
            }
            return;
        }
}

static __attribute__((unused)) uint32_t FS98_STDCALL named_find(uint32_t v, uint32_t name)
{
    named_find_at(v, name, NULL);
    return 0;
}

#if defined(FS98_RETAIL_ABI)
static __attribute__((used)) void FS98_STDCALL named_find_left(uint32_t v, uint32_t name, uint32_t *r)
{
    named_find_at(v, name, r);
}
FS98_LEFT(named_find_abi, named_find_left, 2, 12);
void FS98_STDCALL named_find_abi(uint32_t v, uint32_t name);
#endif

/* 0x10008980 -- Linkage +0xa0: a gauge's variable's value, by its function
 * or as its type reads its pointer */
/* What the built-in readers of 10008980 leave, by type: the pointer, or what was read. */
static void value_left(uint32_t v, uint32_t p, uint32_t *r)
{
    uint32_t c = p, d = 0;

    switch (R32(v, 8)) {
    case 0x02: case 0x04: case 0x05: d = M8(p); break;
    case 0x03: c = (uint32_t)(int8_t)M8(p); break;
    case 0x09: case 0x0b: c = (uint32_t)(int16_t)M16(p); break;
    case 0x07: case 0x08: case 0x0a: case 0x0c: case 0x0d: case 0x0e: case 0x0f: case 0x10: d = M16(p); break;
    case 0x1c: case 0x1d: d = M16(p + 2); break;
    case 0x12: case 0x13: case 0x15: case 0x18: case 0x19: case 0x24: c = M32(p); break;
    case 0x17: case 0x23: case 0x26: d = M32(p); break;
    case 0x1a: case 0x1b: c = M32(p + 4); break;
    case 0x21: c = M32(p + 4); d = M32(p); break;
    }
    r[LEFT_EAX] = v;
    r[LEFT_ECX] = c;
    r[LEFT_EDX] = d;
}

static uint32_t var_lookup_at(uint32_t v, uint32_t *r)
{
    uint32_t p, id = R32(v, 0);

    if (VT(id, 0xc) != 0)
        return LEFT_CALL(r, CALL(DA(0x1000f608 + 16 * id), 0xc, f2), 2, v, 1);
    p = R32(v, 4);
    if (p == 0) {
        if (r)
            r[LEFT_EDX] = 0;
        return var_init_at(v, r);
    }
    if (r)
        value_left(v, p, r);
    switch (R32(v, 8)) {
    case 0x01: R32(v, 0xc) = 0; R32(v, 0x10) = M8(p) != 0 ? 0x3ff00000 : 0; break;
    case 0x02: VAL(v) = (double)FI(M8(p)); break;
    case 0x03: VAL(v) = (double)FI((int8_t)M8(p)); break;
    case 0x04: case 0x05: R32(v, 0xc) = M8(p); break;
    case 0x06: R32(v, 0xc) = 0; R32(v, 0x10) = M16(p) != 0 ? 0x3ff00000 : 0; break;
    case 0x07: VAL(v) = (double)(FI(M16(p)) * PN_RD(0x1000e0a0)); break;
    case 0x08: case 0x10: VAL(v) = (double)FI(M16(p)); break;
    case 0x09: VAL(v) = (double)FI((int16_t)M16(p)); break;
    case 0x0a: VAL(v) = (double)(FI(M16(p)) * PN_RD(0x1000e070)); break;
    case 0x0b: VAL(v) = (double)(FI((int16_t)M16(p)) * PN_RD(0x1000e070)); break;
    case 0x0c: case 0x0d: case 0x0e: case 0x0f: R32(v, 0xc) = M16(p); break;
    case 0x11: case 0x22: R32(v, 0xc) = 0; R32(v, 0x10) = M32(p) != 0 ? 0x3ff00000 : 0; break;
    case 0x12: case 0x13: case 0x19: VAL(v) = (double)FIU(M32(p)); break;
    case 0x14: VAL(v) = (double)FI(M32(p)); break;
    case 0x15: VAL(v) = (double)(FIU(M32(p)) * PN_RD(0x1000e0e8)); break;
    case 0x16: VAL(v) = (double)(FI(M32(p)) * PN_RD(0x1000e0e8)); break;
    case 0x17: case 0x18: case 0x23: case 0x24: case 0x26: R32(v, 0xc) = M32(p); break;
    case 0x1a: case 0x1b:
        VAL(v) = (double)(FI(M16(p + 2)) - FIU(M32(p + 4)) * PN_RD(0x1000e110));
        break;
    case 0x1c: VAL(v) = (double)(FIU(M32(p + 4)) - FI(M16(p + 2)) * PN_RD(0x1000e118)); break;
    case 0x1d: VAL(v) = (double)(FI(M32(p + 4)) - FI(M16(p + 2)) * PN_RD(0x1000e118)); break;
    case 0x21: R32(v, 0xc) = M32(p); R32(v, 0x10) = M32(p + 4); break;
    case 0x25: R32(v, 0xc) = p; break;
    }
    return 0;
}

static uint32_t FS98_STDCALL var_lookup(uint32_t v)
{
    return var_lookup_at(v, NULL);
}

/* 0x10008ce0 -- Linkage +0xa4: unpublish a named variable.  The records
 * come from the host's allocator and go back through MSVCRT's free, as
 * retail's do; an empty list faults on its head, as retail's does. */
static uint32_t FS98_STDCALL named_remove(uint32_t name)
{
    uint32_t prev, cur;

    /* RETAIL BUG (kept): PANEL-NAMED-CLEAR -- an empty list faults here, reading the head's name. */
    if (h_strcmp(R32(D32(0x10010e88), 0), name) == 0) {
        cur = D32(0x10010e88);
        D32(0x10010e88) = R32(cur, 0xc);
        free((void *)(uintptr_t)cur);
        return 0;
    }
    prev = D32(0x10010e88);
    for (cur = R32(prev, 0xc); cur != 0; prev = cur, cur = R32(cur, 0xc))
        if (h_strcmp(R32(cur, 0), name) == 0) {
            R32(prev, 0xc) = R32(cur, 0xc);
            free((void *)(uintptr_t)cur);
            return 0;
        }
    return 0;
}

/* 0x10008d70 -- Linkage +0xa8: empty the list.  Kept from retail: each
 * record is unlinked and MSVCRT's free is handed the address of the local
 * that holds it, not the record, so nothing is freed.
 * RETAIL BUG (kept): PANEL-NAMED-CLEAR -- free gets the address of the local `p`. */
static void FS98_STDCALL named_clear(void)
{
    uint32_t p = D32(0x10010e88);
    void *(*volatile launder)(void *) = 0;
    void (*volatile release)(void *) = free;

    (void)launder;
    while (p != 0) {
        D32(0x10010e88) = R32(p, 0xc);
        release(&p);
        p = D32(0x10010e88);
    }
}

/* 0x10008db0 -- one failure record {key, ?, flag pointer}: keys 1..19 point
 * the record at that failure's byte in GLOBAL and set its bit in GLOBAL's
 * flags; key 0 and keys above 19 clear the pointer; a negative key leaves
 * the record alone.  Keys 13..16 share one byte (13 sets nothing). */
static void failures_reset_one(uint32_t rec)
{
    static const struct { uint16_t at, flags; uint8_t bits; } f[19] = {
        { 0xb6a, 0xb02, 0x10 }, { 0xb6b, 0xb02, 0x08 }, { 0xb71, 0xb02, 0x01 },
        { 0xb73, 0xb02, 0x04 }, { 0xb64, 0xb04, 0x04 }, { 0xb65, 0xb04, 0x40 },
        { 0xb66, 0xb05, 0x01 }, { 0xb67, 0xb04, 0x80 }, { 0xb68, 0xb04, 0x08 },
        { 0xb6c, 0xb02, 0x02 }, { 0xb6d, 0xb05, 0x02 }, { 0xb69, 0xb04, 0x20 },
        { 0xb70, 0,     0x00 }, { 0xb70, 0xb04, 0x01 }, { 0xb70, 0xb04, 0x02 },
        { 0xb70, 0xb04, 0x03 }, { 0xb6f, 0xb04, 0x10 }, { 0xb72, 0xb05, 0x04 },
        { 0xb6e, 0xb05, 0x08 },
    };
    uint32_t key = R32(rec, 0);

    if (key == 0 || (int32_t)key >= 0x14) {
        R32(rec, 8) = 0;
        return;
    }
    if (key - 1 > 0x12)
        return;
    R32(rec, 8) = GLOBAL + f[key - 1].at;
    if (f[key - 1].flags != 0)
        G8(f[key - 1].flags) |= f[key - 1].bits;
}

/* 0x10009060 */
static void failures_reset(uint32_t list)
{
    if (list == 0 || R32(list, 0) == 0)
        return;
    do {
        failures_reset_one(list);
        list += 0xc;
    } while (R32(list, 0) != 0);
}

/* 0x10009090 -- a failure list's state: the first record whose pointer
 * names a byte of 2 gives 4, of 1 gives that record's +4; else 0 */
static uint32_t failure_state(uint32_t list)
{
    uint32_t p;

    if (list == 0 || R32(list, 8) == 0)
        return 0;
    p = R32(list, 8);
    for (;;) {
        if (R8(p, 0) == 2)
            return 4;
        if (R8(p, 0) == 1)
            return R32(list, 4);
        p = R32(list, 0x14);
        list += 0xc;
        if (p == 0)
            return 0;
    }
}

/* failure_state, keeping retail's ecx (.text+0x9090): the record it stopped at or the end of the list; the list if that
 * has no record.  It does not write edx. */
static uint32_t failure_state_at(uint32_t list, uint32_t *r)
{
    if (r) {
        uint32_t p = list;

        if (list != 0 && R32(list, 8) != 0)
            do {
                if (M8(R32(p, 8)) == 2 || M8(R32(p, 8)) == 1)
                    break;
                p += 0xc;
            } while (R32(p, 8) != 0);
        r[LEFT_ECX] = p;
    }
    return failure_state(list);
}

/* 0x100090d0 -- strip a string's leading blanks and tabs in place and its
 * trailing blanks, tabs and commas.  An empty result reads one byte before
 * the string, as retail does, and strips from there if that is blank. */
static void trim(uint32_t s)
{
    uint32_t in, out;
    uint8_t c;

    if (s == 0)
        return;
    in = s;
    while ((c = R8(in, 0)) == 0x20 || c == 0x09)
        in++;
    out = s;
    c = R8(in, 0);
    if (c != 0) {
        do {
            R8(out, 0) = c;
            c = R8(in, 1);
            out++;
            in++;
        } while (c != 0);
    }
    for (;;) {
        R8(out, 0) = 0;
        c = R8(out, (uint32_t)-1);
        out--;
        if (c != 0x20 && c != 0x09 && c != 0x2c)
            return;
    }
}

/* 0x10009120 -- split off a token: src is trimmed, then up to `delim` is
 * copied (trimmed) into dst and the rest's address returned; with no delim
 * all of it goes to dst and 0 comes back */
static uint32_t token(uint32_t src, uint32_t dst, uint32_t delim)
{
    uint32_t at, from, to;

    trim(src);
    if (src == 0)
        return 0;
    at = fs98_handle(strchr((const char *)(uintptr_t)src, (int)(delim & 0xff)));
    if (at == 0) {
        h_strcpy(dst, src);
        trim(dst);
        return 0;
    }
    if (dst == 0)
        return at + 1;
    to = dst;
    for (from = src; from != at; from++)
        R8(to++, 0) = R8(from, 0);
    R8(to, 0) = 0;
    trim(dst);
    return at + 1;
}

/* 0x100091a0 -- make the surface for a bitmap resource: find IDB `id` in
 * `hmod`, work out the size the gauge's scale gives it (and the scale
 * itself, kept in the gauge's header when it has none) and hand it to
 * surface_from_bitmap.  The resource 0x30 higher, when there is one and the
 * panel is narrow (< 700), supplies the scale instead.  `pt`, when given, is
 * an {x, y} moved and scaled to match.  A bitmap that is not 8 or 24 bits,
 * or that fails, gets a blank surface of the size. */
static uint32_t resource_bitmap(uint32_t hmod, uint32_t id, uint32_t out, uint32_t g,
                                uint32_t a5, uint32_t pt, uint32_t a7, uint32_t scaled,
                                uint32_t *r)
{
    uint32_t type = R32(R32(g, 0x3c), 0x80);
    uint32_t info, wide = 0, high = g;    /* retail reuses arg 4's slot for the height */
    long double sx;
    float sy;
    HRSRC res;

    res = FindResourceA((HMODULE)(uintptr_t)hmod, MAKEINTRESOURCEA(id & 0xffff), RT_BITMAP);
    info = fs98_handle(LockResource(LoadResource((HMODULE)(uintptr_t)hmod, res)));
    if (scaled == 0) {
        sx = PN_RF(0x1000e124);
        sy = 1.0f;
        wide = 0x3f800000;
    } else {
        if (R32(g, 0x30) == 0)
            R32(g, 0x30) = FTOL(FIU(R32(g, 0x2c)) * FI(R32(info, 8)) / FI(R32(info, 4)));
        wide = FTOL(FIU(R32(g, 0x2c)) * RF(R32(g, 0x40), 0x28));
        high = FTOL(FIU(R32(g, 0x30)) * RF(R32(g, 0x40), 0x2c));
        if (!(RF(g, 0x34) < PN_RF(0x1000e120) || RF(g, 0x34) > PN_RF(0x1000e120))) {
            RF(g, 0x34) = (float)(FIU(wide) / FI(R32(info, 4)));
            RF(g, 0x38) = (float)(FIU(high) / FI(R32(info, 8)));
        }
        sx = RF(g, 0x34);
        sy = RF(g, 0x38);
        if ((int32_t)R32(R32(g, 0x3c), 0x84) < 0x2bc) {
            res = FindResourceA((HMODULE)(uintptr_t)hmod,
                                MAKEINTRESOURCEA((id + 0x30) & 0xffff), RT_BITMAP);
            if (res != 0) {
                info = fs98_handle(LockResource(LoadResource((HMODULE)(uintptr_t)hmod, res)));
                sx = FIU(wide) / FI(R32(info, 4));
                sy = (float)(FIU(high) / FI(R32(info, 8)));
            }
        }
    }
    if (pt != 0) {
        long double x = FI(R32(pt, 0)), y;
        uint32_t nx = FTOL(x * RF(g, 0x34) - PN_RD(0x1000e128)) + R32(g, 0x44);

        y = FI(R32(pt, 4));
        R32(pt, 0) = nx;
        R32(pt, 4) = FTOL(y * RF(g, 0x38) - PN_RD(0x1000e128)) + R32(g, 0x48);
    }
    if (info == 0)
        return 0;
    if (R16(info, 0xe) == 0x18 || R16(info, 0xe) == 8) {
        wide = FTOL(FI(R32(info, 4)) * sx);
        high = FTOL(FI(R32(info, 8)) * sy);
        surface_from_bitmap(info, 0, (int32_t)wide, (int32_t)high, out + 4, a5, pt, a7);
    }
    if (R32(R32(out, 4), 0) == 1) {
        R32(out, 0) = R32(out, 4);
        return R32(out, 4);
    }
    return LEFT_CALL(r, HC(0x1b4, f4), 4, fs98_handle(out), wide, high, type);
}

/* 0x10009400 -- free a surface group {a, b, c, d}: b is a itself when only
 * one was made */
static uint32_t surfaces_free(uint32_t p, uint32_t *r)
{
    LEFT_CALL(r, HC(0x1b8, f1), 1, R32(p, 0));
    if (R32(p, 4) != R32(p, 0))
        LEFT_CALL(r, HC(0x1b8, f1), 1, R32(p, 4));
    LEFT_CALL(r, HC(0x1b8, f1), 1, R32(p, 8));
    LEFT_CALL(r, HC(0x1b8, f1), 1, R32(p, 0xc));
    R32(p, 0) = R32(p, 4) = R32(p, 8) = R32(p, 0xc) = 0;
    if (r)
        r[LEFT_EAX] = 0;
    return 0;
}

/* 0x10009460 -- rotate the {x, y} at pt by `angle` degrees (put in 1..360)
 * about the origin into out, rounding away from zero by .99.  Retail keeps
 * the first coordinate's sine and cosine at x87 precision and the second's
 * at double. */
static void rotate(uint32_t pt, double angle, uint32_t out)
{
    long double a = angle, x, y, s, c, X;
    double sd, cd, xd, yd, Yd;

    if (a > PN_RD(0x1000e0a8))
        do
            a -= PN_RD(0x1000e0a8);
        while (a > PN_RD(0x1000e0a8));
    if (a < PN_RD(0x1000e130))
        do
            a -= PN_RD(0x1000e0b8);
        while (a < PN_RD(0x1000e130));
    a *= PN_RD(0x1000e138);
    x = FI(R32(pt, 0));
    y = FI(R32(pt, 4));
    s = pn_fsin(a);
    c = pn_fcos(a);
    sd = (double)s;
    cd = (double)c;
    xd = (double)x;
    yd = (double)y;
    X = c * xd - s * yd;
    Yd = (double)((long double)cd * yd + (long double)sd * xd);
    R32(out, 0) = FTOL(X > PN_RD(0x1000e0b0) ? X - PN_RD(0x1000e140) : X - PN_RD(0x1000e148));
    R32(out, 4) = FTOL((long double)Yd > PN_RD(0x1000e0b0) ? (long double)Yd - PN_RD(0x1000e140)
                                                      : (long double)Yd - PN_RD(0x1000e148));
}

/* 0x10009570 */
static uint32_t panel_children_reset(uint32_t e, uint32_t x)
{
    (void)x;
    h_list_reset(e + 0x30);
    return 0;
}

/* 0x10009590 -- the flags a panel raises in GLOBAL: 1 and 2 */
static void dirty_set(uint32_t flags)
{
    if (flags & 1)
        G32(0xb10) = 1;
    if (flags & 2)
        G32(0xb14) = 1;
}

/* 0x100095c0 -- a gauge walk: set which situation the gauges run in (D32
 * 0x10010e8c) from GLOBAL +0x288's byte, then, for a gauge whose window is
 * shown, call its header's +0x18 and +0x20 */
static uint32_t FS98_STDCALL gauges_situation(uint32_t p, uint32_t x)
{
    uint32_t g = R32(p, 0), hdr;
    uint32_t v = 0;
    int set = 1;

    (void)x;
    switch (G8(0x288)) {
    case 0: case 1: case 2: case 3: case 4: case 5:
        v = G8(0x288);
        break;
    case 6: v = 6 + 2 * (G8(0x375) != 1); break;
    case 7: v = 7 + 2 * (G8(0x375) != 1); break;
    case 8:  v = 0xa; break;
    case 9:  v = 0xb; break;
    case 10: v = 0xc; break;
    case 11: v = 0xd; break;
    case 12: v = 0xe + (G8(0x376) != 1); break;
    case 13: v = 0x10; break;
    case 14: v = 0x11 + (G32(0x378) != 1); break;
    case 15: v = 0x13; break;
    case 16: v = 0x14; break;
    case 17: v = 0x15; break;
    case 18: set = 0; break;
    case 19: case 20: case 21: case 22: case 23: case 24:
    case 25: case 26: case 27: case 28: case 29: case 30:
        v = G8(0x288) + 3;              /* 0x16..0x21 */
        break;
    default:
        set = 0;
        break;
    }
    if (set)
        D32(0x10010e8c) = v;
    hdr = R32(g, 0x18);
    if (R32(R32(hdr, 0x3c), 8) & 0x80000000)
        CALL(hdr, 0x18, f0)();
    hdr = R32(g, 0x18);
    if (R32(R32(hdr, 0x3c), 8) & 0x80000000)
        CALL(hdr, 0x20, f0)();
    return 0;
}

/* 0x10009860 -- list 2 (every frame) */
static uint32_t FS98_STDCALL cb_frame(uint32_t a, uint32_t b)
{
    (void)a; (void)b;
    if (D32(0x10010e90) == 0)
        h_list_walk(GAUGE_LIST, 0, gauges_situation);
    return 0;
}

/* 0x10009890 -- a gauge walk: header +0x14, then +0x18 */
static uint32_t FS98_STDCALL gauge_walk_update(uint32_t p, uint32_t x)
{
    (void)x;
    CALL(R32(R32(p, 0), 0x18), 0x14, f0)();
    CALL(R32(R32(p, 0), 0x18), 0x18, f0)();
    return 0;
}

/* 0x100098b0 -- a gauge walk: header +0x1c (2) */
static uint32_t FS98_STDCALL gauge_walk_refresh(uint32_t p, uint32_t x)
{
    (void)x;
    CALL(R32(R32(p, 0), 0x18), 0x1c, f1)(2);
    return 0;
}

/* 0x100098d0 -- a panel walk: redraw the panel's window to its 0xf7-filled
 * surface from the panel's bitmap and invalidate the whole of it */
static uint32_t FS98_STDCALL panel_walk_redraw(uint32_t p, uint32_t x)
{
    uint32_t local[2], w, bmp;

    (void)x;
    w = R32(p, 4);
    bmp = R32(p, 8);
    local[0] = R32(p, 8);
    local[1] = R32(p, 0xc);
    surface_convert(p, fs98_handle(local), DA(0x10010e60), 0);
    h_memset(R32(w, 0x98), 0xf7, R32(w, 0x94));
    blit(w + 0x80, bmp, DA(0x10010e60), DA(0x10010e60), bmp + 4, 1);
    if (R8(R32(HG2D, 0x90), 0) != 0xa)
        R32(R32(p, 4), 8) |= 0x200;
    else
        R32(R32(p, 4), 8) &= ~0x200u;
    D32(0x10025570) = 0;
    D32(0x10025574) = 0;
    D32(0x10025578) = R32(R32(p, 8), 4);
    D32(0x1002557c) = R32(R32(p, 8), 8);
    h_window_invalidate(R32(p, 4), DA(0x10025570));
    return 0;
}

/* 0x100099b0 -- a gauge walk: header +0x20 */
static uint32_t FS98_STDCALL gauge_walk_close(uint32_t p, uint32_t x)
{
    (void)x;
    CALL(R32(R32(p, 0), 0x18), 0x20, f0)();
    return 0;
}

/* 0x100099d0 -- list 1 (a new flight): once, redraw everything */
static uint32_t FS98_STDCALL cb_reset(uint32_t a, uint32_t b)
{
    (void)a; (void)b;
    if (D32(0x10010e90) == 0)
        return 0;
    h_busy(1);
    D8(0x10025565) = G8(0xcbb);
    h_list_walk(GAUGE_LIST, 0, gauge_walk_update);
    h_list_walk(GAUGE_LIST, 0, gauge_walk_refresh);
    h_list_walk(PANEL_LIST, 0, panel_walk_redraw);
    h_list_walk(GAUGE_LIST, 0, gauge_walk_close);
    if (!(G8(0xc46) & 4))
        G16(0xc3e) = 0;
    D32(0x10010e90) = 0;
    h_busy(0);
    return 0;
}

/* 0x10009b60 -- list 3 (engines): when GLOBAL's flag 4 is up, trim the
 * heading by what the engines' pull gives */
static uint32_t FS98_STDCALL cb_engines(uint32_t a, uint32_t b)
{
    long double t;

    (void)a; (void)b;
    if (!(G8(0xc46) & 4))
        return 0;
    t = PN_RD(0x1000e158) - FI(100 - (uint32_t)G16(0x372)) * PN_RD(0x1000e150);
    t = t * FI((uint32_t)G16(0xc44) - 0x32);
    t = t * PN_RD(0x1000e160);
    t = t * FI((uint32_t)G16(0xc1a));
    t = t * PN_RD(0x1000e168);
    G16(0xc3e) = (uint16_t)(G16(0xc3e) + (uint16_t)FTOL(t));
    return 0;
}

/* 0x10009be0 -- list 0xc (commands 0x10172..0x1017a): toggle that window */
static uint32_t FS98_STDCALL cb_command(uint32_t m, uint32_t p)
{
    uint32_t w;

    (void)p;
    if (m < 0x10172 || m > 0x1017a)
        return 0;
    w = WN(0x8c, f2)(m + 0xffff008fu, 2);
    if (w == 0)
        return 0;
    if (R32(w, 8) & 0x80000000)
        window_hide(w);
    else
        window_show(w);
    return 0;
}

/* 0x10009c30, 0x10009c60 */
static void chain_register(void)
{
    CH(0x18, f2)(2, fs98_handle(cb_frame));
    CH(0x18, f2)(1, fs98_handle(cb_reset));
    CH(0x18, f2)(0xc, fs98_handle(cb_command));
}

static void chain_unregister(void)
{
    CH(0x1c, f2)(2, fs98_handle(cb_frame));
    CH(0x1c, f2)(1, fs98_handle(cb_reset));
    CH(0x1c, f2)(0xc, fs98_handle(cb_command));
}

/* 0x10009cb0 -- a situation record: 0x320 sets the saved mode byte, 0x321
 * adds a saved window layout (ten dwords) */
static void situation_record(uint32_t rec)
{
    uint32_t src = R32(rec, 0xc), dst, i;

    if (R32(rec, 0) == 0x320) {
        G8(0x280) = R8(src, 0);
        return;
    }
    if (R32(rec, 0) != 0x321)
        return;
    dst = h_list_add(LAYOUT_LIST);
    D32(0x10010e94) = 1;
    for (i = 0; i < 10; i++)
        R32(dst, 4 * i) = R32(src, 4 * i);
}

/* 0x10009d30 -- save the situation: each of the windows of kind 2 as a
 * 0x321 record (its rectangle and saved rectangle, its shown/maximised
 * bits, its identity), then GLOBAL's mode byte as a 0x320 */
static void layouts_save(void)
{
    uint32_t count, array, i, w, rec[10], mode;

    WN(0x80, f3)(fs98_handle(&array), fs98_handle(&count), 2);
    for (i = 0; i < count; i++) {
        w = M32(array + 4 * i);
        rec[0] = R32(w, 0x20);
        rec[1] = R32(w, 0x24);
        rec[2] = R32(w, 0x28);
        rec[3] = R32(w, 0x2c);
        rec[4] = R32(w, 0x50);
        rec[5] = R32(w, 0x54);
        rec[6] = R32(w, 0x58);
        rec[7] = R32(w, 0x5c);
        rec[8] = R32(w, 8) & 0xc0000001u;
        rec[9] = window_ident(w);
        MN(0x5c, f2)(0x321, 0x28);
        MN(0x60, f3)(fs98_handle(rec), 0x28, 0);
        MN(0x64, f0)();
    }
    h_free(fs98_handle(&array));
    mode = G8(0x280);
    MN(0x5c, f2)(0x320, 4);
    MN(0x60, f3)(fs98_handle(&mode), 4, 0);
    MN(0x64, f0)();
}

/* 0x10009a90 -- list 0x14 (the situation): 0x20 reset the layouts, 0x22
 * a record, 0x23 save; 0x33, 0x34 and 0x70 hold the gauges back (D32
 * 0x10010e90); 0x37 unloads the panels */
static uint32_t FS98_STDCALL cb_situation(uint32_t m, uint32_t p)
{
    switch (m) {
    case 0x20: h_list_reset(LAYOUT_LIST); break;
    case 0x22: situation_record(p); break;
    case 0x23: layouts_save(); break;
    case 0x33: case 0x34: case 0x70: D32(0x10010e90) = 1; break;
    case 0x37: panels_unload(); break;
    default: break;
    }
    return 0;
}

/* ---- the element types ---------------------------------------------------------------
 *
 * An element is 0x50 bytes at least, made by its type's op 5c (the type in
 * +0).  +0x04 the bitmap's resource, +0x08/+0x0c where it sits, +0x20 its
 * gauge's header, +0x24 its parent, +0x2c its failures, +0x30 its flags
 * (bit 0 transparent, bit 1 keeps what it covers, 0x40000000 off,
 * 0x80000000 drawn), +0x34 dirty flags, +0x3c the bitmap's surface group and
 * +0x4c the saved background; the types add their own after those.  The
 * handlers' returns are whatever retail left in eax; they return 0 here. */

typedef double (FS98_STDCALL *pn_fd1)(uint32_t);
typedef double (FS98_STDCALL *pn_fd2)(double);

/* ---- type 0: a still bitmap ---- */

/* 0x10009e70 -- op 40: load the bitmap (2: also its background's surface) */
static uint32_t e_9e70(uint32_t e, uint32_t hmod, uint32_t *r)
{
    uint32_t keep = 0, img;

    if (R32(e, 0x24) != 0) {
        if (r) {
            r[LEFT_EAX] = R32(e, 0x24);
            r[LEFT_EDX] = 0;
        }
        return 0;
    }
    dirty_set(R32(e, 0x34));
    failures_reset(R32(e, 0x2c));
    if (!(R32(e, 0x30) & 0x10) && (R32(e, 0x30) & 1) && R32(e, 0x24) == 0)
        keep = R32(R32(R32(e, 0x20), 0x40), 0xc);
    resource_bitmap(hmod, R32(e, 4), e + 0x3c, R32(e, 0x20), keep, e + 8, R32(e, 0x30), 1, r);
    if (R32(e, 0x30) & 2) {
        img = R32(e, 0x3c);
        LEFT_CALL(r, HC(0x1b4, f4), 4, fs98_handle(e + 0x4c), R32(img, 4), R32(img, 8), R32(img, 0));
    } else {
        R32(e, 0x4c) = 0;
    }
    R32(e, 0x30) &= 0x7fffffff;
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x10009f20 -- the no-op of every type that has nothing to do */
static uint32_t FS98_STDCALL e_9f20(uint32_t e)
{
    (void)e;
    return 0;
}

/* 0x10009f30 -- op 4c: the bitmap converted for the window's surface type */
static uint32_t e_9f30(uint32_t e, uint32_t a, uint32_t *r)
{
    (void)a;
    if (failure_state_at(R32(e, 0x2c), r) == 4) {
        mask_make(e + 0x3c);
        R32(e, 0x30) &= 0x7fffffff;
        if (r)
            r[LEFT_EAX] = 0;
        return 0;
    }
    surface_convert(R32(R32(e, 0x20), 0x40), e + 0x3c, e + 8, R32(e, 0x30));
    R32(e, 0x30) &= 0x7fffffff;
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x10009f80 -- op 50: draw it (saving what it covers first, for flag 2);
 * an element that is off, and drawn, is taken down instead */
static uint32_t e_9f80(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), img, win;

    if (f & 0x40000000) {
        if (f & 0x80000000)
            tree_op17e0_at(e, r);
        else if (r) {
            r[LEFT_EAX] = f;
            r[LEFT_ECX] = 0;
        }
        return 0;
    }
    if (R32(e, 0x40) == 0 || (f & 0x80000000)) {
        if (r) {
            r[LEFT_EAX] = f;
            r[LEFT_ECX] = R32(e, 0x40);
        }
        return 0;
    }
    tree_op17e0_at(e, r);
    win = R32(R32(e, 0x20), 0x3c);
    if (R32(e, 0x30) & 2)
        blit(R32(e, 0x4c), win + 0x80, DA(0x10010e60), e + 8, R32(e, 0x4c) + 4,
             R32(e, 0x30) & ~1u);
    img = R32(e, 0x3c);
    blit(R32(R32(e, 0x20), 0x3c) + 0x80, img, e + 8, DA(0x10010e60), img + 4, R32(e, 0x30));
    D32(0x10025570) = R32(e, 8);
    D32(0x10025578) = R32(img, 4) + R32(e, 8);
    D32(0x10025574) = R32(e, 0xc);
    D32(0x1002557c) = R32(img, 8) + R32(e, 0xc);
    LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    R32(e, 0x30) |= 0x80000000;
    return 0;
}

/* 0x1000a070 -- op 17e0: take it down, putting back what it covered */
static uint32_t e_a070(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), keep;

    R32(e, 0x30) = f & 0x7fffffff;
    hide_left(f, r);
    if ((f & 0x80000000) && (R32(e, 0x30) & 2) && R32(e, 0x4c) != 0) {
        keep = R32(e, 0x4c);
        blit(R32(R32(e, 0x20), 0x3c) + 0x80, keep, e + 8, DA(0x10010e60), keep + 4,
             R32(e, 0x30) & ~1u);
        D32(0x10025570) = R32(e, 8);
        D32(0x10025578) = R32(R32(e, 0x4c), 4) + R32(e, 8);
        D32(0x10025574) = R32(e, 0xc);
        D32(0x1002557c) = R32(R32(e, 0x4c), 8) + R32(e, 0xc);
        LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    }
    return 0;
}

/* 0x1000a110 -- op 58: free its surfaces */
static uint32_t e_a110(uint32_t e, uint32_t *r)
{
    surfaces_free(e + 0x3c, r);
    if (R32(e, 0x4c) == 0 && r)
        r[LEFT_EAX] = 0;
    if (R32(e, 0x4c) != 0)
        LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0x4c));
    return 0;
}

/* 0x1000a140 -- op 5c: a new element of type 0 */
static uint32_t e_a140(void)
{
    uint32_t e;

    h_alloc(1, 0x50, fs98_handle(&e), 0);
    R32(e, 0) = 0;
    return e;
}

/* ---- type 1: a needle ----
 * +0x18/+0x1c the pivot, +0x68/+0x6c the other point, +0x70 a table of
 * {x, y, value, angle}s (0x18 bytes each, +0x74 of them) that turns a
 * variable's value into an angle, +0x78 the most it moves a frame, +0x58
 * .. +0x64 functions run on the value on its way, +0x3c the variable
 * (var_init'd), +0x48 its value, +0x7c the angle, +0x84 and +0x8c the
 * angle after the functions and the one shown; +0xbc the needle's bitmap,
 * +0xcc/+0xd0 a 256-square surface and the host's handle for it, +0xd4
 * what it covers. */

/* 0x1000a170 -- op 40 */
static uint32_t e_a170(uint32_t e, uint32_t hmod, uint32_t *r)
{
    uint32_t img, g, tbl, i, off, n, mem;
    int32_t a, b, c, d;
    float sx, sy;
    dirty_set(R32(e, 0x34));
    failures_reset(R32(e, 0x2c));
    resource_bitmap(hmod, R32(e, 4), e + 0xbc, R32(e, 0x20), 0, 0, R32(e, 0x30), 0, NULL);
    g = R32(e, 0x20);
    sx = RF(g, 0x34);
    sy = RF(g, 0x38);
    h_surface_new(e + 0xcc, 0x100, 0x100, 1);
    if (R32(e, 0x30) & 2) {
        img = R32(e, 0xbc);
        h_surface_new(e + 0xd4, R32(img, 4), R32(img, 8), R32(img, 0));
    } else {
        R32(e, 0xd4) = 0;
    }
    var_init(e + 0x3c);
    img = R32(e, 0xbc);
    a = (int32_t)R32(e, 0x18);
    b = (int32_t)R32(e, 0x1c);
    R32(e, 0x9c) = R32(img, 4) - a;
    c = -b;                       /* edx */
    a = -a;                       /* eax */
    R32(e, 0xa0) = c;
    R32(e, 0xa4) = a;
    R32(e, 0xa8) = c;
    R32(e, 0xac) = a;
    R32(e, 0xb0) = R32(img, 8) - b;
    R32(e, 0xb4) = R32(img, 4) - R32(e, 0x18);
    R32(e, 0xb8) = R32(img, 8) - R32(e, 0x1c);
    d = (int32_t)R32(e, 0x9c);
    if (d == a) {
        R32(e, 0x9c) = d - 1;
        R32(e, 0xa4) = a + 1;
    }
    R32(e, 0xa0) = c - 1;
    d = (int32_t)R32(e, 0xb4);
    R32(e, 0xa8) = c + 1;
    if (a == d) {
        R32(e, 0xac) = a - 1;
        R32(e, 0xb4) = d + 1;
    }
    a = (int32_t)R32(e, 0xb0);
    d = (int32_t)R32(e, 0xb8);
    if (a == d) {
        R32(e, 0xb0) = a - 1;
        R32(e, 0xb8) = d + 1;
    }
    R32(e, 8) = FTOL(FI(R32(e, 8)) * sx);
    R32(e, 0xc) = FTOL(FI(R32(e, 0xc)) * sy);
    R32(e, 0x18) = R32(g, 0x44) + R32(e, 8);
    R32(e, 0x1c) = R32(g, 0x48) + R32(e, 0xc);
    R32(e, 0x68) = FTOL(FI(R32(e, 0x68)) * sx) - R32(e, 0x18);
    R32(e, 0x6c) = FTOL(FI(R32(e, 0x6c)) * sy) - R32(e, 0x1c);
    R32(e, 0x30) &= 0x7fffffff;
    tbl = R32(e, 0x70);
    n = R32(e, 0x74);
    if (tbl != 0 && n != 0 && (int32_t)n > 0) {
        for (i = 0, off = 0; (int32_t)i < (int32_t)R32(e, 0x74); i++, off += 0x18) {
            tbl = R32(e, 0x70);
            R32(tbl + off, 0) = FTOL(FI(R32(tbl + off, 0)) * sx - PN_RD(0x1000e170));
            tbl = R32(e, 0x70);
            R32(tbl + off, 4) = FTOL(FI(R32(tbl + off, 4)) * sy - PN_RD(0x1000e170));
            tbl = R32(e, 0x70);
            R32(tbl + off, 0) = R32(tbl + off, 0) - R32(e, 8);
            tbl = R32(e, 0x70);
            R32(tbl + off, 4) = R32(tbl + off, 4) - R32(e, 0xc);
            tbl = R32(e, 0x70);
            mem = tbl + off;
            RDB(mem, 0x10) = (double)pn_fpatan(FI(R32(mem, 4)), FI(R32(mem, 0)));
            RDB(mem, 0x10) = (double)((long double)RDB(mem, 0x10) * PN_RD(0x1000e178));
            if ((long double)RDB(mem, 0x10) < PN_RD(0x1000e180))
                RDB(mem, 0x10) = (double)((long double)RDB(mem, 0x10) - PN_RD(0x1000e188));
            if (off != 0 && (long double)RDB(mem, 0x10) < (long double)RDB(mem, 0x10 - 0x18))
                RDB(mem, 0x10) = (double)((long double)RDB(mem, 0x10) - PN_RD(0x1000e188));
        }
    }
    if (r)                                   /* edx going in: the needle loop leaves its table, else [0x1c] */
        r[LEFT_EDX] = R32(e, 0x70) != 0 && (int32_t)R32(e, 0x74) > 0 ? R32(e, 0x70) : R32(e, 0x1c);
    e_a470(e, r);
    R32(e, 0x8c) = R32(e, 0x84);
    R32(e, 0x90) = R32(e, 0x88);
    if (r) {
        r[LEFT_EAX] = R32(e, 0x84);
        r[LEFT_ECX] = R32(e, 0x88);
    }
    return 0;
}

/* 0x1000a470 -- op 48: the variable's value to the needle's angle: the
 * variable, the function at +0x58 over it, the one at +0x5c over that, the
 * table's interpolation (either direction), the one at +0x60, then the
 * function at +0x64 or the rate limit at +0x78 */
static uint32_t e_a470(uint32_t e, uint32_t *r)
{
    uint32_t k = failure_state_at(R32(e, 0x2c), r), tbl, n, i;
    uint32_t fn;
    long double v, t, p;
    int32_t lim, q;

    if (r)
        r[LEFT_EAX] = k;
    if (k == 4 || k == 1)
        return 0;
    if (k == 2) {
        R32(e, 0x48) = 0;
        R32(e, 0x4c) = 0;
    } else {
        var_lookup_at(e + 0x3c, r);
    }
    fn = R32(e, 0x58);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x48) = LEFT_CALLD(with(r, LEFT_EDX, e + 0x3c), fn, 1, e + 0x3c);
    fn = R32(e, 0x5c);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0) {
        RDB(e, 0x7c) = LEFT_CALLD(with(with(r, LEFT_EAX, R32(e, 0x4c)), LEFT_ECX, R32(e, 0x48)), fn, 2, RDB(e, 0x48));
    } else {
        R32(e, 0x7c) = R32(e, 0x48);
        R32(e, 0x80) = R32(e, 0x4c);
        if (r) {
            r[LEFT_EDX] = R32(e, 0x48);
            r[LEFT_EAX] = R32(e, 0x4c);
        }
    }
    tbl = R32(e, 0x70);
    if (tbl != 0) {
#define TV(i) ((long double)RDB(tbl + 0x18 * (i), 8))
#define TA(i) ((long double)RDB(tbl + 0x18 * (i), 0x10))
        if (TV(1) > TV(0)) {
            n = R32(e, 0x74);
            for (i = 1; (int32_t)i < (int32_t)n; i++) {
                v = RDB(e, 0x7c);
                if (v < TV(i - 1))
                    continue;
                if (!(v > TV(i))) {
                    v = RDB(e, 0x7c);
                    t = (v - TV(i - 1)) / (TV(i) - TV(i - 1));
                    RDB(e, 0x7c) = (double)t;
                    p = t * (TA(i) - TA(i - 1));
                    RDB(e, 0x7c) = (double)p;
                    RDB(e, 0x7c) = (double)(p + TA(i - 1));
                    break;
                }
            }
            if (r && (int32_t)R32(e, 0x74) > 1)
                r[LEFT_EDX] = tbl + 0x18 * i;
        } else {
            int32_t c = (int32_t)R32(e, 0x74) - 2;

            for (; c >= 0; c--) {
                v = RDB(e, 0x7c);
                if (v < TV(c + 1))
                    continue;
                if (!(v > TV(c))) {
                    v = RDB(e, 0x7c);
                    t = (v - TV(c + 1)) / (TV(c) - TV(c + 1));
                    RDB(e, 0x7c) = (double)t;
                    p = t * (TA(c) - TA(c + 1));
                    RDB(e, 0x7c) = (double)p;
                    RDB(e, 0x7c) = (double)(p + TA(c + 1));
                    break;
                }
            }
            if (r && (int32_t)R32(e, 0x74) >= 2)
                r[LEFT_EDX] = tbl + 8 + 0x18 * (uint32_t)c;
        }
#undef TV
#undef TA
    }
    fn = R32(e, 0x60);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0) {
        RDB(e, 0x84) = LEFT_CALLD(with_double(r, RDB(e, 0x7c)), fn, 2, RDB(e, 0x7c));
    } else {
        R32(e, 0x84) = R32(e, 0x7c);
        R32(e, 0x88) = R32(e, 0x80);
        if (r) {
            r[LEFT_EAX] = R32(e, 0x7c);
            r[LEFT_ECX] = R32(e, 0x80);
        }
    }
    lim = (int32_t)R32(e, 0x78);
    if (lim > 0 && (R32(e, 0x30) & 0x80000000)) {
        v = (long double)RDB(e, 0x8c) - (long double)RDB(e, 0x84);
        q = (int32_t)FTOL(v);
        if (r)
            r[LEFT_EDX] = q < 0 ? 0xffffffffu : 0;
        q = q < 0 ? -q : q;
        if (q > lim) {
            if (v < PN_RD(0x1000e180))
                RDB(e, 0x8c) = (double)((long double)lim + RDB(e, 0x8c));
            else
                RDB(e, 0x8c) = (double)((long double)RDB(e, 0x8c) - (long double)lim);
        } else {
            R32(e, 0x8c) = R32(e, 0x84);
            R32(e, 0x90) = R32(e, 0x88);
            if (r) {
                r[LEFT_EDX] = R32(e, 0x84);
                r[LEFT_EAX] = R32(e, 0x88);
            }
        }
        return 0;
    }
    fn = R32(e, 0x64);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0) {
        RDB(e, 0x8c) = LEFT_CALLD(with_double(r, RDB(e, 0x84)), fn, 2, RDB(e, 0x84));
    } else {
        R32(e, 0x8c) = R32(e, 0x84);
        R32(e, 0x90) = R32(e, 0x88);
        if (r) {
            r[LEFT_EAX] = R32(e, 0x84);
            r[LEFT_ECX] = R32(e, 0x88);
        }
    }
    return 0;
}

/* 0x1000a6f0 -- op 4c: the needle's bitmap converted, then drawn into the
 * 256-square surface and the host's handle for that re-made */
static uint32_t e_a6f0(uint32_t e, uint32_t a, uint32_t *r)
{
    uint32_t img = e + 0xbc;

    (void)a;
    if (failure_state_at(R32(e, 0x2c), r) == 4)
        mask_make(img);
    else
        surface_convert(R32(R32(e, 0x20), 0x40), img, e + 8, R32(e, 0x30));
    HG(0xb0, f2)(R32(e, 0xd0), 1);
    blit(R32(e, 0xcc), R32(img, 0), DA(0x10010e60), DA(0x10010e60), R32(img, 0) + 4, 0);
    R32(e, 0xd0) = LEFT_CALL(r, HG(0xac, f2), 2, R32(e, 0xcc), 0);
    R32(e, 0x30) &= 0x7fffffff;
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x1000a790 -- op 50: draw the needle.  Its four corners (relative to the
 * pivot) are turned by the angle, scaled and placed; the bounding box is
 * what it covers (saved first for flag 2); the four go to HG2D as a
 * textured quad of the bitmap, the corners held inside the window (the
 * second corner's x has no lower bound, as in retail). */
static uint32_t e_a790(uint32_t e, uint32_t *r)
{
    uint32_t g = R32(e, 0x20), win;
    float sx = RF(g, 0x34), sy = RF(g, 0x38);
    int32_t rx, ry, p[4][2], minx, miny, maxx, maxy, size[2], at[2], i, k, lim;
    uint32_t f;
    double ang;

    if (R32(e, 0xbc) == 0) {
        if (r) {
            r[LEFT_EAX] = 0;
            r[LEFT_ECX] = R32(R32(e, 0x20), 0x34);
            r[LEFT_EDX] = R32(R32(e, 0x20), 0x38);
        }
        return 0;
    }
    f = R32(e, 0x30);
    if (f & 0x40000000) {
        if (f & 0x80000000)
            tree_op17e0_at(e, r);
        else if (r) {
            r[LEFT_EAX] = f;
            r[LEFT_ECX] = R32(R32(e, 0x20), 0x34);
            r[LEFT_EDX] = R32(R32(e, 0x20), 0x38);
        }
        return 0;
    }
    ang = RDB(e, 0x8c);
    {
        int32_t o[2];

        rotate(e + 0x68, ang, fs98_handle(o));
        rx = o[0];
        ry = o[1];
    }
    if ((R32(e, 0x30) & 0x80000000) && (int32_t)R32(e, 0x94) == rx && (int32_t)R32(e, 0x98) == ry) {
        if (r) {
            r[LEFT_EAX] = R32(e, 0x98);
            r[LEFT_ECX] = R32(e, 0x94);
            r[LEFT_EDX] = ry < 0 ? 0xffffffffu : 0;    /* the last _ftol, in rotate */
        }
        return 0;
    }
    R32(e, 0x94) = rx;
    R32(e, 0x98) = ry;
    rotate(e + 0x9c, ang, fs98_handle(p[0]));
    rotate(e + 0xa4, ang, fs98_handle(p[1]));
    rotate(e + 0xac, ang, fs98_handle(p[2]));
    rotate(e + 0xb4, ang, fs98_handle(p[3]));
    for (i = 0; i < 4; i++) {
        p[i][0] = FTOL(FI(p[i][0]) * sx - PN_RD(0x1000e170)) + R32(e, 0x18);
        p[i][1] = FTOL(FI(p[i][1]) * sy - PN_RD(0x1000e170)) + R32(e, 0x1c);
    }
    minx = maxx = p[0][0];
    miny = maxy = p[0][1];
    for (i = 1; i < 4; i++) {
        if (p[i][0] < minx) minx = p[i][0];
        if (p[i][1] < miny) miny = p[i][1];
        if (p[i][0] > maxx) maxx = p[i][0];
        if (p[i][1] > maxy) maxy = p[i][1];
    }
    tree_op17e0_at(e, r);
    win = R32(R32(e, 0x20), 0x3c);
    if (R32(e, 0x30) & 2) {
        size[0] = maxx - minx + 1;
        size[1] = maxy - miny + 1;
        at[0] = minx;
        at[1] = miny;
        HC(0x1bc, f3)(R32(e, 0xd4), size[0], size[1]);
        blit(R32(e, 0xd4), R32(R32(e, 0x20), 0x3c) + 0x80, DA(0x10010e60), fs98_handle(at),
             fs98_handle(size), R32(e, 0x30) & ~1u);
        R32(e, 0xd8) = at[0];
        R32(e, 0xdc) = at[1];
    }
    /* x of the corners 0, 2, 3 and y of all four are held in the window; x of
     * corner 1 only against its far edge */
    win = R32(R32(e, 0x20), 0x3c);
    for (k = 0; k < 4; k++) {
        lim = (int32_t)R32(win, 0x84);
        /* RETAIL BUG (kept): PANEL-QUAD-CLAMP -- the needle's second corner's x has no lower bound. */
        if (k != 1 && p[k][0] < 0)
            p[k][0] = 0;
        if (p[k][0] >= lim)
            p[k][0] = lim - 1;
    }
    for (k = 0; k < 4; k++) {
        lim = (int32_t)R32(win, 0x88);
        if (p[k][1] < 0)
            p[k][1] = 0;
        if (p[k][1] >= lim)
            p[k][1] = lim - 1;
    }
    G32(0xc8c) = R32(e, 0xd0);
    G16(0xcb6) = 1;
    G32(0xd4c) = 0;
    G16(0xca0) = (R32(e, 0x30) & 1) ? 1 : 0;
    G32(0xc14) = G32(0xc10);
    G32(0x2f0) = 0xffffffff;
    win = R32(R32(e, 0x20), 0x3c);
    HG(0x48, f6)(win, (uint32_t)p[0][0] << 16, (uint32_t)p[0][1] << 16, 0x10000,
                 R32(R32(e, 0xbc), 4) << 16, 0);
    win = R32(R32(e, 0x20), 0x3c);
    HG(0x48, f6)(win, (uint32_t)p[1][0] << 16, (uint32_t)p[1][1] << 16, 0x10000, 0, 0);
    win = R32(R32(e, 0x20), 0x3c);
    HG(0x48, f6)(win, (uint32_t)p[2][0] << 16, (uint32_t)p[2][1] << 16, 0x10000, 0,
                 R32(R32(e, 0xbc), 8) << 16);
    win = R32(R32(e, 0x20), 0x3c);
    HG(0x48, f6)(win, (uint32_t)p[3][0] << 16, (uint32_t)p[3][1] << 16, 0x10000,
                 R32(R32(e, 0xbc), 4) << 16, R32(R32(e, 0xbc), 8) << 16);
    HG(0x4c, f1)(R32(R32(e, 0x20), 0x3c) + 0x80);
    D32(0x10025578) = maxx;
    D32(0x10025570) = minx;
    D32(0x1002557c) = maxy;
    D32(0x10025574) = miny;
    LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    R32(e, 0x30) |= 0x80000000;
    return 0;
}

/* 0x1000acf0 -- op 17e0: take it down, putting back what it covered */
static uint32_t e_acf0(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), keep;

    R32(e, 0x30) = f & 0x7fffffff;
    hide_left(f, r);
    if ((f & 0x80000000) && (R32(e, 0x30) & 2) && R32(e, 0xd4) != 0) {
        keep = R32(e, 0xd4);
        blit(R32(R32(e, 0x20), 0x3c) + 0x80, keep, e + 0xd8, DA(0x10010e60), keep + 4,
             R32(e, 0x30) & ~1u);
        D32(0x10025570) = R32(e, 0xd8);
        D32(0x10025578) = R32(R32(e, 0xd4), 4) + R32(e, 0xd8);
        D32(0x10025574) = R32(e, 0xdc);
        D32(0x1002557c) = R32(R32(e, 0xd4), 8) + R32(e, 0xdc);
        LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    }
    return 0;
}

/* 0x1000adb0 -- op 58 */
static uint32_t e_adb0(uint32_t e, uint32_t *r)
{
    HG(0xb0, f2)(R32(e, 0xd0), 1);
    surfaces_free(e + 0xbc, r);
    LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0xcc));
    if (R32(e, 0xd4) != 0)
        LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0xd4));
    return 0;
}

/* 0x1000ae10 -- op 5c: a new element of type 1 (0xe0 bytes) */
static uint32_t e_ae10(void)
{
    uint32_t e;

    h_alloc(1, 0xe0, fs98_handle(&e), 0);
    R32(e, 0) = 1;
    return e;
}

/* ---- type 2: a string of digits ----
 * Up to three variables (+0x3c, +0x58, +0x74, 0x1c bytes each; values at
 * +0x48, +0x64, +0x80, the last drawn at +0x90, +0x98, +0xa0), a function on
 * each (+0xa8..+0xb0) and one over the first (+0xb4) that makes the text
 * (+0xb8, +0x124 digits).  It is drawn by GDI into a DIB section (+0xe8, in
 * the memory DC +0xdc) one digit to a +0x126-wide cell, the digits from
 * +0x128 to +0x12a in the second colour (+0xd8) -- the range the table at
 * +0x12c gives for the situation (D32 0x10010e8c) -- and the DIB's bits
 * (+0xc8, a surface_over record) blitted into the window. */

#define HGDI(x) ((void *)(uintptr_t)(x))

/* 0x1000ae40 -- op 40 */
static uint32_t e_ae40(uint32_t e, uint32_t hmod, uint32_t *r)
{
    uint32_t g = R32(e, 0x20), bits = 0, i, v, dc, font, n, win;
    float sx = RF(g, 0x34), sy = RF(g, 0x38);
    int32_t h;
    RECT rc;

    (void)hmod;
    dirty_set(R32(e, 0x34));
    failures_reset(R32(e, 0x2c));
    R16(e, 0x12a) = 0xffff;
    R16(e, 0x128) = 0xffff;
    R32(e, 8) = FTOL(FI(R32(e, 8)) * sx) + R32(g, 0x44);
    R32(e, 0xc) = FTOL(FI(R32(e, 0xc)) * sy) + R32(g, 0x48);
    R32(e, 0xc0) = FTOL(FI(R32(e, 0xc0)) * sx);
    R32(e, 0xc4) = FTOL(FI(R32(e, 0xc4)) * sy);
    for (i = 0, v = e + 0x3c; i < 3; i++, v += 0x1c)
        var_init(v);
    win = R32(g, 0x3c);
    R32(e, 0xe8) = dib_new(R32(win, 0x80), R32(e, 0xc0), R32(e, 0xc4), fs98_handle(&bits),
                           R32(e, 0x30));
    dc = fs98_handle(CreateCompatibleDC(NULL));
    R32(e, 0xdc) = dc;
    R32(e, 0xec) = fs98_handle(SelectObject(HGDI(dc), HGDI(R32(e, 0xe8))));
    if (R32(e, 0xdc) != 0) {
        D32(0x10010ea0) = 0;
        D32(0x10010ea4) = 0;
        D32(0x10010ea8) = R32(e, 0xc0);
        D32(0x10010eac) = R32(e, 0xc4);
        SetBkMode(HGDI(R32(e, 0xdc)), 1);
        SetBkColor(HGDI(R32(e, 0xdc)), R32(e, 0xd4));
        SetTextColor(HGDI(R32(e, 0xdc)), R32(e, 0xd0));
        R32(e, 0xf0) = fs98_handle(CreateSolidBrush(R32(e, 0xd4)));
        R32(e, 0xf4) = fs98_handle(SelectObject(HGDI(R32(e, 0xdc)), HGDI(R32(e, 0xf0))));
        h = (int32_t)R32(e, 0xc4);
        n = R16(e, 0x124);
        LEFT_CALL(r, HC(0x20c, f4), 4, 1, 4 * n + 1, fs98_handle(e + 0xb8), 0);
        if (R32(e, 0xb8) == 0)
            return 0;
        i = 0;
        if (R16(e, 0x124) > 0)
            do
                M8(R32(e, 0xb8) + i++) = 0x30;
            while ((int32_t)i < (int32_t)R16(e, 0x124));
        M8(R32(e, 0xb8) + i) = 0;
        /* shrink the font until the digits fit */
        i = (uint32_t)-h;
        rc.left = rc.top = 0;
        /* Not reproduced (PANEL-DIGITS): retail's first DrawText measurement sees RECT.right and .bottom
         * as the stack left them; ours zeroes them (no reason stated). */
        rc.right = rc.bottom = 0;
        do {
            rc.left = rc.top = 0;
            if (R32(e, 0xe4) != 0)
                SelectObject(HGDI(R32(e, 0xdc)), HGDI(R32(e, 0xe4)));
            if (R32(e, 0xe0) != 0)
                DeleteObject(HGDI(R32(e, 0xe0)));
            font = fs98_handle(CreateFontA((int)i, 0, 0, 0, (int)R32(e, 0x118), 0, 0, 0, M8(e + 0x11c),
                                 0, 0, 0, 0, (LPCSTR)(uintptr_t)(e + 0xf8)));
            R32(e, 0xe0) = font;
            if (font == 0)
                break;
            R32(e, 0xe4) = fs98_handle(SelectObject(HGDI(R32(e, 0xdc)), HGDI(font)));
            DrawTextA(HGDI(R32(e, 0xdc)), (LPCSTR)(uintptr_t)R32(e, 0xb8), -1, &rc,
                      R32(e, 0x120) | 0x400);
            h--;
            i++;
            if ((int32_t)R32(e, 0xc0) >= rc.right)
                break;
        } while (h > 1);
        R16(e, 0x126) = (uint16_t)pn_idiv64((int32_t)R32(e, 0xc0) >> 31, R32(e, 0xc0),
                                            (int32_t)R16(e, 0x124));
        M8(R32(e, 0xb8)) = 0;
        PatBlt(HGDI(R32(e, 0xdc)), 0, 0, (int)R32(e, 0xc0), (int)R32(e, 0xc4), 0xf00021);
    }
    surface_over(e + 0xc8, R32(e, 0xc0), R32(e, 0xc4), R32(win, 0x80), fs98_handle(&bits));
    if (R32(e, 0x30) & 2) {
        i = R32(e, 0xc8);
        LEFT_CALL(r, HC(0x1b4, f4), 4, fs98_handle(e + 0xcc), R32(i, 4), R32(i, 8), R32(i, 0));
    } else {
        R32(e, 0xcc) = 0;
        if (r) {
            i = R32(e, 0xc8);             /* 10007300's last row pointer */
            r[LEFT_EAX] = 0;
            r[LEFT_ECX] = e + 0xc8;
            r[LEFT_EDX] = R32(i, 0x18) + ((int32_t)R32(i, 8) > 0 ? R32(i, 8) * R32(i, 0xc) : 0);
        }
    }
    R32(e, 0x30) &= 0x7fffffff;
    return 0;
}

/* 0x1000b1a0 -- op 48: the three variables, each through its function, the
 * first then through the one over it */
static uint32_t e_b1a0(uint32_t e, uint32_t *r)
{
    uint32_t k = failure_state_at(R32(e, 0x2c), r), i, fn;

    if (r)
        r[LEFT_EAX] = k;
    if (k == 4 || k == 1)
        return 0;
    for (i = 0; i < 3; i++) {
        uint32_t var = e + 0x3c + 0x1c * i;

        if (k == 2) {
            R32(var, 0xc) = 0;
            R32(var, 0x10) = 0;
        } else {
            var_lookup_at(var, r);
        }
        fn = R32(e, 0xa8 + 4 * i);
        if (r)
            r[LEFT_EAX] = fn;
        if (fn != 0)
            RDB(var, 0xc) = LEFT_CALLD(with(r, LEFT_EDX, var), fn, 1, var);
    }
    fn = R32(e, 0xb4);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x48) = LEFT_CALLD(with_double(r, RDB(e, 0x48)), fn, 2, RDB(e, 0x48));
    return 0;
}

/* 0x1000b250 -- op 4c: a blanked element (4) is off, else on */
static uint32_t e_b250(uint32_t e, uint32_t a, uint32_t *r)
{
    (void)a;
    if (failure_state_at(R32(e, 0x2c), r) == 4)
        R32(e, 0x30) |= 0x40000000;
    else
        R32(e, 0x30) &= 0xbfffffff;
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x1000b280 -- op 50: draw it when a value, or the situation, has changed */
static uint32_t e_b280(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), tbl, sit, idx, k, i, n, bg, text;
    int32_t from, to;

    if (f & 0x40000000) {
        if (f & 0x80000000)
            tree_op17e0_at(e, r);
        return 0;
    }
    for (i = 0; i < 3; i++) {
        long double was = RDB(e, 0x90 + 8 * i), now = RDB(e, 0x48 + 0x1c * i);

        if (was < now || was > now)
            break;
    }
    sit = D32(0x10010e8c);
    if ((f & 0x80000000) && i == 3) {
        if (R32(e, 0x12c) == 0) {
            if (r) {
                r[LEFT_ECX] = 3;
                r[LEFT_EDX] = R32(e, 0xa8);
            }
            return 0;
        }
        if (R32(e, 0x130) == sit) {
            if (r) {
                r[LEFT_ECX] = 3;
                r[LEFT_EDX] = R32(e, 0xa8);
            }
            return 0;
        }
    }
    tbl = R32(e, 0x12c);
    if (tbl != 0) {
        k = R32(tbl, 0);
        idx = 0;
        if (k != 0) {
            uint32_t p = tbl;

            for (;;) {
                if (k == sit) {
                    R16(e, 0x128) = R16(tbl, 12 * idx + 4);
                    R16(e, 0x12a) = R16(tbl, 12 * idx + 8);
                    break;
                }
                k = R32(p, 0xc);
                p += 0xc;
                idx++;
                if (k == 0)
                    break;
            }
        }
        if (R32(tbl, 12 * idx) == 0) {
            R16(e, 0x128) = 0xffff;
            R16(e, 0x12a) = 0xffff;
        }
    }
    tree_op17e0_at(e, r);
    if (R32(e, 0x30) & 2)
        blit(R32(e, 0xcc), R32(R32(e, 0x20), 0x3c) + 0x80, DA(0x10010e60), e + 8,
             R32(e, 0xcc) + 4, R32(e, 0x30) & ~1u);
    if (R32(e, 0xdc) != 0) {
        RECT *rc = (RECT *)(uintptr_t)DA(0x10010ea0);

        D32(0x10010ea0) = 0;
        D32(0x10010ea4) = 0;
        D32(0x10010ea8) = R32(R32(e, 0xc8), 4);
        D32(0x10010eac) = R32(R32(e, 0xc8), 8);
        FillRect(HGDI(R32(e, 0xdc)), rc, HGDI(R32(e, 0xf0)));
        n = R16(e, 0x124);
        D32(0x10010ea0) = R32(R32(e, 0xc8), 4) - n * R16(e, 0x126);
        D32(0x10010ea8) = D32(0x10010ea0) + R16(e, 0x126);
        if (R16(e, 0x124) != 0) {
            text = R32(e, 0xb8);
            for (i = 0; M8(text) != 0; i++, text++) {
                from = (int16_t)R16(e, 0x128);
                to = (int16_t)R16(e, 0x12a);
                if ((int32_t)i >= from && (int32_t)i <= to)
                    SetTextColor(HGDI(R32(e, 0xdc)), R32(e, 0xd8));
                else
                    SetTextColor(HGDI(R32(e, 0xdc)), R32(e, 0xd0));
                DrawTextA(HGDI(R32(e, 0xdc)), (LPCSTR)(uintptr_t)text, 1, rc, 0x25);
                D32(0x10010ea0) = D32(0x10010ea0) + R16(e, 0x126);
                D32(0x10010ea8) = D32(0x10010ea8) + R16(e, 0x126);
                if ((int32_t)(i + 1) >= (int32_t)R16(e, 0x124))
                    break;
            }
        }
    }
    bg = R32(e, 0xc8);
    blit(R32(R32(e, 0x20), 0x3c) + 0x80, bg, e + 8, DA(0x10010e60), bg + 4, R32(e, 0x30) & ~1u);
    D32(0x10025570) = R32(e, 8);
    D32(0x10025578) = R32(R32(e, 0xc8), 4) + R32(e, 8);
    D32(0x10025574) = R32(e, 0xc);
    D32(0x1002557c) = R32(R32(e, 0xc8), 8) + R32(e, 0xc);
    LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    for (i = 0; i < 3; i++) {
        R32(e, 0x90 + 8 * i) = R32(e, 0x48 + 0x1c * i);
        R32(e, 0x94 + 8 * i) = R32(e, 0x4c + 0x1c * i);
    }
    R32(e, 0x130) = D32(0x10010e8c);
    R32(e, 0x30) |= 0x80000000;
    if (r) {                                        /* the copy loop and the flags follow the host call */
        r[LEFT_EAX] = R32(e, 0x30);
        r[LEFT_ECX] = e + 0x48 + 3 * 0x1c;
        r[LEFT_EDX] = D32(0x10010e8c);
    }
    return 0;
}

/* 0x1000b580 -- op 17e0: take it down, putting back what it covered */
static uint32_t e_b580(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), keep;

    R32(e, 0x30) = f & 0x7fffffff;
    hide_left(f, r);
    if ((f & 0x80000000) && (R32(e, 0x30) & 2) && R32(e, 0xcc) != 0) {
        keep = R32(e, 0xcc);
        blit(R32(R32(e, 0x20), 0x3c) + 0x80, keep, e + 8, DA(0x10010e60), keep + 4,
             R32(e, 0x30) & ~1u);
        D32(0x10025570) = R32(e, 8);
        D32(0x10025578) = R32(R32(e, 0xcc), 4) + R32(e, 8);
        D32(0x10025574) = R32(e, 0xc);
        D32(0x1002557c) = R32(R32(e, 0xcc), 8) + R32(e, 0xc);
        LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    }
    return 0;
}

/* 0x1000b630 -- op 58: the surfaces, the GDI objects (the brush only if
 * there was a font, as in retail), the DC and the text */
static uint32_t e_b630(uint32_t e, uint32_t *r)
{
    uint32_t dc;

    if (R32(e, 0xc8) != 0)
        surface_over_free_at(R32(e, 0xc8), r);
    R32(e, 0xc8) = 0;
    if (R32(e, 0xcc) != 0)
        LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0xcc));
    dc = R32(e, 0xdc);
    if (dc != 0 && R32(e, 0xe4) != 0)
        LEFT_CALL(r, SelectObject, 2, HGDI(dc), HGDI(R32(e, 0xe4)));
    if (R32(e, 0xdc) != 0 && R32(e, 0xec) != 0)
        LEFT_CALL(r, SelectObject, 2, HGDI(R32(e, 0xdc)), HGDI(R32(e, 0xec)));
    if (r)
        r[LEFT_ECX] = R32(e, 0xdc);
    if (R32(e, 0xdc) != 0 && R32(e, 0xf4) != 0)
        LEFT_CALL(r, SelectObject, 2, HGDI(R32(e, 0xdc)), HGDI(R32(e, 0xf4)));
    if (R32(e, 0xe8) != 0)
        LEFT_CALL(r, DeleteObject, 1, HGDI(R32(e, 0xe8)));
    if (R32(e, 0xe0) != 0)
        LEFT_CALL(r, DeleteObject, 1, HGDI(R32(e, 0xe0)));
    if (R32(e, 0xe0) != 0)
        LEFT_CALL(r, DeleteObject, 1, HGDI(R32(e, 0xf0)));
    if (R32(e, 0xdc) != 0)
        LEFT_CALL(r, DeleteDC, 1, HGDI(R32(e, 0xdc)));
    if (R32(e, 0xb8) == 0 && r)
        r[LEFT_EAX] = 0;
    if (R32(e, 0xb8) != 0)
        LEFT_CALL(r, HC(0x214, f1), 1, fs98_handle(e + 0xb8));
    R32(e, 0xb8) = 0;
    R32(e, 0xe4) = 0;
    R32(e, 0xf4) = 0;
    R32(e, 0xe8) = 0;
    R32(e, 0xe0) = 0;
    R32(e, 0xdc) = 0;
    return 0;
}

/* 0x1000b740 -- op 5c: a new element of type 2 (0x134 bytes) */
static uint32_t e_b740(void)
{
    uint32_t e;

    h_alloc(1, 0x134, fs98_handle(&e), 0);
    R32(e, 0) = 2;
    return e;
}

/* ---- type 3: a bitmap that slides ----
 * Two variables (+0x3c and +0x68, values at +0x48 and +0x74) with a
 * function each (+0x58, +0x84) and another over that (+0x64, +0x90) and
 * a multiplier each (+0x5c, +0x88), the bitmap
 * at +0x94, what it covers at +0xa4, the origin at +0x18/+0x1c and where it
 * was last drawn at +0x10/+0x14.  The multipliers are scaled by the gauge's
 * x and y scales. */

/* 0x1000b770 -- op 40 */
static uint32_t e_b770(uint32_t e, uint32_t hmod, uint32_t *r)
{
    uint32_t g, img;
    float sx, sy;
    int32_t x, y;

    dirty_set(R32(e, 0x34));
    failures_reset(R32(e, 0x2c));
    resource_bitmap(hmod, R32(e, 4), e + 0x94, R32(e, 0x20), 0, 0, R32(e, 0x30), 1, NULL);
    g = R32(e, 0x20);
    sx = RF(g, 0x34);
    sy = RF(g, 0x38);
    if (R8(e, 0x30) & 1) {
        img = R32(e, 0x94);
        h_surface_new(e + 0xa4, R32(img, 4), R32(img, 8), R32(img, 0));
    } else {
        R32(e, 0xa4) = 0;
    }
    var_init(e + 0x3c);
    var_init(e + 0x68);
    x = FTOL(FI(R32(e, 8)) * sx) + R32(g, 0x44);
    y = FTOL(FI(R32(e, 0xc)) * sy);
    R32(e, 0x18) = x;
    R32(e, 0x1c) = y + R32(g, 0x48);
    RDB(e, 0x5c) = (double)((long double)sx * RDB(e, 0x5c));
    R32(e, 0x30) &= 0x7fffffff;
    if (r) {
        r[LEFT_EAX] = R32(e, 0x30);
        r[LEFT_ECX] = R32(g, 0x48);
        r[LEFT_EDX] = y < 0 ? 0xffffffffu : 0;    /* the last _ftol's high half */
    }
    RDB(e, 0x88) = (double)((long double)sy * RDB(e, 0x88));
    return 0;
}

/* 0x1000b860 -- op 48 */
static uint32_t e_b860(uint32_t e, uint32_t *r)
{
    uint32_t k = failure_state_at(R32(e, 0x2c), r), fn;
    double v;

    if (r)
        r[LEFT_EAX] = k;
    if (k == 4 || k == 1)
        return 0;
    if (k == 2) {
        R32(e, 0x48) = 0;
        R32(e, 0x74) = 0;
        R32(e, 0x4c) = 0;
        R32(e, 0x78) = 0;
    } else {
        var_lookup_at(e + 0x3c, r);
        var_lookup_at(e + 0x68, r);
    }
    fn = R32(e, 0x58);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x48) = LEFT_CALLD(with(r, LEFT_EAX, e + 0x3c), fn, 1, e + 0x3c);
    v = (double)((long double)RDB(e, 0x5c) * RDB(e, 0x48));
    fn = R32(e, 0x64);
    if (r)
        r[LEFT_EAX] = fn;
    RDB(e, 0x48) = v;
    if (fn != 0)
        RDB(e, 0x48) = LEFT_CALLD(with_double(r, v), fn, 2, v);
    fn = R32(e, 0x84);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x74) = LEFT_CALLD(with(r, LEFT_EAX, e + 0x68), fn, 1, e + 0x68);
    v = (double)((long double)RDB(e, 0x88) * RDB(e, 0x74));
    fn = R32(e, 0x90);
    if (r)
        r[LEFT_EAX] = fn;
    RDB(e, 0x74) = v;
    if (fn != 0)
        RDB(e, 0x74) = LEFT_CALLD(with_double(r, v), fn, 2, v);
    return 0;
}

/* 0x1000b940 -- op 4c */
static uint32_t e_b940(uint32_t e, uint32_t a, uint32_t *r)
{
    (void)a;
    if (failure_state_at(R32(e, 0x2c), r) == 4) {
        mask_make(e + 0x94);
        R32(e, 0x30) &= 0x7fffffff;
        if (r)
            r[LEFT_EAX] = 0;
        return 0;
    }
    surface_convert(R32(R32(e, 0x20), 0x40), e + 0x94, e + 8, R32(e, 0x30));
    R32(e, 0x30) &= 0x7fffffff;
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x1000b9a0 -- op 50: put it where the variables say, moving it from where
 * it was */
static uint32_t e_b9a0(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), img, bg;
    int32_t x, y;

    if (f & 0x40000000) {
        if (f & 0x80000000)
            tree_op17e0_at(e, r);
        return 0;
    }
    if (R32(e, 0x94) == 0) {
        if (r) {
            r[LEFT_EAX] = 0;
        }
        return 0;
    }
    x = FTOL(RDB(e, 0x48)) + R32(e, 0x18);
    R32(e, 8) = x;
    y = FTOL(RDB(e, 0x74)) + R32(e, 0x1c);
    R32(e, 0xc) = y;
    if ((f & 0x80000000) && (uint32_t)x == R32(e, 0x10) && (uint32_t)y == R32(e, 0x14)) {
        if (r) {
            r[LEFT_EAX] = R32(e, 0xc);
            r[LEFT_ECX] = R32(e, 0x18);
            r[LEFT_EDX] = R32(e, 0x1c);
        }
        return 0;
    }
    tree_op17e0_at(e, r);
    if (R32(e, 0x30) & 2) {
        bg = R32(e, 0xa4);
        blit(bg, R32(R32(e, 0x20), 0x3c) + 0x80, DA(0x10010e60), e + 8, bg + 4,
             R32(e, 0x30) & ~1u);
    }
    img = R32(e, 0x94);
    blit(R32(R32(e, 0x20), 0x3c) + 0x80, img, e + 8, DA(0x10010e60), img + 4, R32(e, 0x30));
    D32(0x10025570) = R32(e, 8);
    D32(0x10025578) = R32(R32(e, 0x94), 4) + R32(e, 8);
    D32(0x10025574) = R32(e, 0xc);
    D32(0x1002557c) = R32(R32(e, 0x94), 8) + R32(e, 0xc);
    LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    R32(e, 0x14) = R32(e, 0xc);
    R32(e, 0x10) = R32(e, 8);
    R32(e, 0x30) |= 0x80000000;
    if (r) {
        r[LEFT_EAX] = R32(e, 0x30);
        r[LEFT_EDX] = R32(e, 8);
    }
    return 0;
}

/* 0x1000bae0 -- op 17e0: put back what it covered, where it was */
static uint32_t e_bae0(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), keep;

    R32(e, 0x30) = f & 0x7fffffff;
    hide_left(f, r);
    if ((f & 0x80000000) && (R32(e, 0x30) & 2) && R32(e, 0xa4) != 0) {
        keep = R32(e, 0xa4);
        blit(R32(R32(e, 0x20), 0x3c) + 0x80, keep, e + 0x10, DA(0x10010e60), keep + 4,
             R32(e, 0x30) & ~1u);
        D32(0x10025570) = R32(e, 0x10);
        D32(0x10025578) = R32(R32(e, 0xa4), 4) + R32(e, 0x10);
        D32(0x10025574) = R32(e, 0x14);
        D32(0x1002557c) = R32(R32(e, 0xa4), 8) + R32(e, 0x14);
        LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    }
    return 0;
}

/* 0x1000bb90 -- op 58 */
static uint32_t e_bb90(uint32_t e, uint32_t *r)
{
    surfaces_free(e + 0x94, r);
    if (R32(e, 0xa4) == 0 && r)
        r[LEFT_EAX] = 0;
    if (R32(e, 0xa4) != 0)
        LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0xa4));
    return 0;
}

/* 0x1000bbc0 -- op 5c: a new element of type 3 (0xa8 bytes) */
static uint32_t e_bbc0(void)
{
    uint32_t e;

    h_alloc(1, 0xa8, fs98_handle(&e), 0);
    R32(e, 0) = 3;
    return e;
}

/* ---- type 4: an icon with frames ----
 * +0x70 frames' bitmaps (a surface group each, 16 bytes, from +0x7c; frame
 * i is resource id + 3 * i), +0x74 the one shown, +0x78 the one wanted
 * (mode 2 and 3 step to it a frame a time), the variable at +0x3c (value
 * +0x48, function +0x58), +0x5c the mode (0 the value is the frame, 1 it is
 * (value + +0x6c) / +0x64, 2 and 3 the same stepping), +0x80 what it covers. */

/* 0x1000bbf0 -- op 40 */
static uint32_t e_bbf0(uint32_t e, uint32_t hmod, uint32_t *r)
{
    uint32_t keep = 0, x, y, i;
    int32_t n;

    if (R32(e, 0x70) == 0) {
        if (r)
            r[LEFT_EAX] = 0;
        return 0;
    }
    if (LEFT_CALL(r, HC(0x20c, f4), 4, 1, R32(e, 0x70) << 4, fs98_handle(e + 0x7c), 1) != 0)
        return 0;
    dirty_set(R32(e, 0x34));
    failures_reset(R32(e, 0x2c));
    if (!(R32(e, 0x30) & 0x10) && (R32(e, 0x30) & 1) && R32(e, 0x24) == 0)
        keep = R32(R32(R32(e, 0x20), 0x40), 0xc);
    x = R32(e, 8);
    y = R32(e, 0xc);
    n = (int32_t)R32(e, 0x70);
    if (n > 0) {
        for (i = 0; (int32_t)i < (int32_t)R32(e, 0x70); i++) {
            R32(e, 8) = x;
            R32(e, 0xc) = y;
            resource_bitmap(hmod, R32(e, 4) + 3 * i, R32(e, 0x7c) + 16 * i, R32(e, 0x20),
                            keep, e + 8, R32(e, 0x30), 1, r);
        }
    }
    if (R32(e, 0x7c) != 0 && (R32(e, 0x30) & 2)) {
        uint32_t s = R32(R32(e, 0x7c), 4);

        LEFT_CALL(r, HC(0x1b4, f4), 4, fs98_handle(e + 0x80), R32(s, 4), R32(s, 8), 1);
    } else {
        R32(e, 0x80) = 0;
    }
    var_init_at(e + 0x3c, r);
    R32(e, 0x30) &= 0x7fffffff;
    RDB(e, 0x64) = (double)(RDB(e, 0x64) / FI(R32(e, 0x70)));
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x1000bd30 -- op 48 */
static uint32_t e_bd30(uint32_t e, uint32_t *r)
{
    uint32_t k = failure_state_at(R32(e, 0x2c), r), fn;

    if (r)
        r[LEFT_EAX] = k;
    if (k == 4 || k == 1)
        return 0;
    if (k == 2) {
        R32(e, 0x48) = 0;
        R32(e, 0x4c) = 0;
    } else {
        var_lookup_at(e + 0x3c, r);
    }
    fn = R32(e, 0x58);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x48) = LEFT_CALLD(with(r, LEFT_EDX, e + 0x3c), fn, 1, e + 0x3c);
    return 0;
}

/* 0x1000bd80 -- op 4c: every frame converted */
static uint32_t e_bd80(uint32_t e, uint32_t a, uint32_t *r)
{
    int32_t i;

    (void)a;
    if (failure_state_at(R32(e, 0x2c), r) == 4) {
        for (i = 0; i < (int32_t)R32(e, 0x70); i++)
            mask_make(R32(e, 0x7c) + 16 * i);
    } else {
        for (i = 0; i < (int32_t)R32(e, 0x70); i++)
            surface_convert(R32(R32(e, 0x20), 0x40), R32(e, 0x7c) + 16 * i, e + 8,
                            R32(e, 0x30));
    }
    R32(e, 0x30) &= 0x7fffffff;
    if (r)
        r[LEFT_EAX] = failure_state(R32(e, 0x2c)) == 4 && (int32_t)R32(e, 0x70) > 0 ? R32(e, 0x70) : R32(e, 0x30);
    return 0;
}

/* 0x1000be10 -- op 50: show the frame the value says (modes 3 and 4 a frame
 * nearer a time, to +0x78) */
static uint32_t e_be10(uint32_t e, uint32_t *r)
{
    uint32_t frames = R32(e, 0x7c), f, bg, fr, cur, want, latch;
    int32_t n;

    if (frames == 0)
        return 0;
    switch (R32(e, 0x5c)) {
    case 0:
        want = FTOL(RDB(e, 0x48));
        latch = 0;
        break;
    case 1:
        want = FTOL((FI(R32(e, 0x6c)) + RDB(e, 0x48)) / RDB(e, 0x64));
        latch = 0;
        break;
    case 3:
        want = FTOL(RDB(e, 0x48));
        latch = 1;
        break;
    case 4:
        want = FTOL((FI(R32(e, 0x6c)) + RDB(e, 0x48)) / RDB(e, 0x64));
        latch = 1;
        break;
    default:                     /* 2 and past 4: retail leaves its argument in both */
        /* RETAIL BUG (kept): PANEL-DIGITS -- the icon pointer itself is the target and the latch. */
        want = latch = e;
        break;
    }
    f = R32(e, 0x30);
    if ((f & 0x40000000) || want == 0xffffffff) {
        if (f & 0x80000000)
            tree_op17e0_at(e, r);
        else if (r) {
            r[LEFT_EAX] = want;
            r[LEFT_ECX] = latch;
            r[LEFT_EDX] = f;
        }
        return 0;
    }
    if (latch) {
        R32(e, 0x78) = want;
        if ((f & 0x80000000) && want == R32(e, 0x74)) {
            if (r) {
                r[LEFT_EAX] = want;
                r[LEFT_ECX] = latch;
                r[LEFT_EDX] = f;
            }
            return 0;
        }
        cur = R32(e, 0x74);
        want = (int32_t)want > (int32_t)cur ? cur + 1 : cur - 1;
    } else if ((f & 0x80000000) && want == R32(e, 0x74)) {
        if (r) {
            r[LEFT_EAX] = want;
            r[LEFT_ECX] = latch;
            r[LEFT_EDX] = f;
        }
        return 0;
    }
    n = (int32_t)R32(e, 0x70);
    R32(e, 0x74) = want;
    if ((int32_t)want >= n)
        R32(e, 0x74) = n - 1;
    if ((int32_t)R32(e, 0x74) < 0)
        R32(e, 0x74) = 0;
    fr = frames + 16 * R32(e, 0x74);
    if (R32(fr, 4) == 0) {
        if (r) {
            r[LEFT_EAX] = R32(e, 0x74) * 16;
            r[LEFT_ECX] = 0;
            r[LEFT_EDX] = f;
        }
        return 0;
    }
    tree_op17e0_at(e, r);
    if (R32(e, 0x30) & 2) {
        bg = R32(e, 0x80);
        blit(bg, R32(R32(e, 0x20), 0x3c) + 0x80, DA(0x10010e60), e + 8, bg + 4,
             R32(e, 0x30) & ~1u);
    }
    fr = R32(e, 0x7c) + 16 * R32(e, 0x74);
    blit(R32(R32(e, 0x20), 0x3c) + 0x80, R32(fr, 0), e + 8, DA(0x10010e60), R32(fr, 4) + 4,
         R32(e, 0x30));
    D32(0x10025570) = R32(e, 8);
    fr = R32(e, 0x7c) + 16 * R32(e, 0x74);
    D32(0x10025578) = R32(R32(fr, 4), 4) + R32(e, 8);
    D32(0x10025574) = R32(e, 0xc);
    fr = R32(e, 0x7c) + 16 * R32(e, 0x74);
    D32(0x1002557c) = R32(R32(fr, 4), 8) + R32(e, 0xc);
    LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    R32(e, 0x30) |= 0x80000000;
    return 0;
}

/* 0x1000bff0 -- op 17e0 */
static uint32_t e_bff0(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), keep;

    R32(e, 0x30) = f & 0x7fffffff;
    hide_left(f, r);
    if ((f & 0x80000000) && (R32(e, 0x30) & 2) && R32(e, 0x80) != 0) {
        keep = R32(e, 0x80);
        blit(R32(R32(e, 0x20), 0x3c) + 0x80, keep, e + 8, DA(0x10010e60), keep + 4,
             R32(e, 0x30) & ~1u);
        D32(0x10025570) = R32(e, 8);
        D32(0x10025578) = R32(R32(e, 0x80), 4) + R32(e, 8);
        D32(0x10025574) = R32(e, 0xc);
        D32(0x1002557c) = R32(R32(e, 0x80), 8) + R32(e, 0xc);
        LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    }
    return 0;
}

/* 0x1000c0a0 -- op 58 */
static uint32_t e_c0a0(uint32_t e, uint32_t *r)
{
    int32_t i;

    for (i = 0; i < (int32_t)R32(e, 0x70); i++)
        surfaces_free(R32(e, 0x7c) + 16 * i, r);
    LEFT_CALL(r, HC(0x214, f1), 1, fs98_handle(e + 0x7c));
    R32(e, 0x7c) = 0;
    LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0x80));
    R32(e, 0x80) = 0;
    return 0;
}

/* 0x1000c100 -- op 5c: a new element of type 4 (0x84 bytes) */
static uint32_t e_c100(void)
{
    uint32_t e;

    h_alloc(1, 0x84, fs98_handle(&e), 0);
    R32(e, 0) = 4;
    return e;
}

/* ---- type 5: a strip seen through a window ----
 * Two bitmaps, a larger strip (+0xcc) and a smaller (+0xdc, resource id +
 * 3) that gives the size seen; +0xec is the smaller drawn over what is
 * behind it, made once.  Two variables (+0x3c and +0x70, values at +0x48 and
 * +0x7c) say where the window sits on the strip, each from its range
 * (+0x5c..+0x64, +0x90..+0x98) scaled to the strip's excess over the
 * window (+0xa4, +0xac), the offset in (+0xb4, +0xbc); +0xc4/+0xc8 is where
 * it was last drawn and +0xf0 what it covers. */

/* 0x1000c130 -- op 40 */
static uint32_t e_c130(uint32_t e, uint32_t hmod, uint32_t *r)
{
    uint32_t g = R32(e, 0x20), s;
    float sx, sy;
    int32_t d;
    long double range;

    dirty_set(R32(e, 0x34));
    failures_reset(R32(e, 0x2c));
    resource_bitmap(hmod, R32(e, 4), e + 0xcc, g, 0, 0, R32(e, 0x30), 1, NULL);
    resource_bitmap(hmod, R32(e, 4) + 3, e + 0xdc, g, 0, 0, R32(e, 0x30), 1, NULL);
    sx = RF(R32(e, 0x20), 0x34);
    sy = RF(R32(e, 0x20), 0x38);
    h_surface_new(e + 0xec, R32(R32(e, 0xe0), 4), R32(R32(e, 0xe0), 8),
                  R32(R32(R32(e, 0x20), 0x3c), 0x80));
    g = R32(e, 0x20);
    R32(e, 8) = FTOL(FI(R32(e, 8)) * sx) + R32(g, 0x44);
    R32(e, 0xc) = FTOL(FI(R32(e, 0xc)) * sy) + R32(g, 0x48);
    var_init(e + 0x3c);
    var_init_at(e + 0x70, r);
    range = (long double)RDB(e, 0x64) - (long double)RDB(e, 0x5c);
    if (!(range < PN_RD(0x1000e190) || range > PN_RD(0x1000e190))) {
        R32(e, 0xa4) = 0;
        R32(e, 0xa8) = 0;
    } else {
        d = (int32_t)(R32(R32(e, 0xcc), 4) - R32(R32(e, 0xdc), 4));
        RDB(e, 0xa4) = (double)(FI(d) / range);
    }
    range = (long double)RDB(e, 0x98) - (long double)RDB(e, 0x90);
    if (!(range < PN_RD(0x1000e190) || range > PN_RD(0x1000e190))) {
        R32(e, 0xac) = 0;
        R32(e, 0xb0) = 0;
    } else {
        d = (int32_t)(R32(R32(e, 0xcc), 8) - R32(R32(e, 0xdc), 8));
        RDB(e, 0xac) = (double)(FI(d) / range);
    }
    RDB(e, 0xb4) = -(long double)RDB(e, 0x5c);
    RDB(e, 0xbc) = -(long double)RDB(e, 0x90);
    if (R8(e, 0x30) & 2) {
        s = R32(e, 0xdc);
        LEFT_CALL(r, HC(0x1b4, f4), 4, fs98_handle(e + 0xf0), R32(s, 4), R32(s, 8), R32(s, 0));
    } else {
        R32(e, 0xf0) = 0;
        if (r) {
            r[LEFT_ECX] = 0;
            if (__builtin_islessgreater(RDB(e, 0x98), RDB(e, 0x90)))
                r[LEFT_EDX] = R32(R32(e, 0xcc), 8) - R32(R32(e, 0xdc), 8);
            else if (__builtin_islessgreater(RDB(e, 0x64), RDB(e, 0x5c)))
                r[LEFT_EDX] = R32(R32(e, 0xdc), 4);
        }
    }
    R32(e, 0x30) &= 0x7fffffff;
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x1000c300 -- op 48: both variables, each through its functions, then
 * moved to the strip's offset and scaled to it */
static uint32_t e_c300(uint32_t e, uint32_t *r)
{
    uint32_t k = failure_state_at(R32(e, 0x2c), r), fn;

    if (r)
        r[LEFT_EAX] = k;
    if (k == 4 || k == 1)
        return 0;
    if (k == 2) {
        R32(e, 0x48) = 0;
        R32(e, 0x7c) = 0;
        R32(e, 0x4c) = 0;
        R32(e, 0x80) = 0;
    } else {
        var_lookup_at(e + 0x3c, r);
        var_lookup_at(e + 0x70, r);
    }
    fn = R32(e, 0x58);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x48) = LEFT_CALLD(with(r, LEFT_EAX, e + 0x3c), fn, 1, e + 0x3c);
    fn = R32(e, 0x6c);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x48) = LEFT_CALLD(with_double(r, RDB(e, 0x48)), fn, 2, RDB(e, 0x48));
    fn = R32(e, 0x8c);
    if (r)
        r[LEFT_EAX] = fn;
    RDB(e, 0x48) = (double)(((long double)RDB(e, 0xb4) + RDB(e, 0x48)) * RDB(e, 0xa4));
    if (fn != 0)
        RDB(e, 0x7c) = LEFT_CALLD(with(r, LEFT_EAX, e + 0x70), fn, 1, e + 0x70);
    fn = R32(e, 0xa0);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x7c) = LEFT_CALLD(with_double(r, RDB(e, 0x7c)), fn, 2, RDB(e, 0x7c));
    RDB(e, 0x7c) = (double)(((long double)RDB(e, 0xbc) + RDB(e, 0x7c)) * RDB(e, 0xac));
    return 0;
}

/* 0x1000c3e0 -- op 4c: both bitmaps converted */
static uint32_t e_c3e0(uint32_t e, uint32_t a, uint32_t *r)
{
    (void)a;
    if (failure_state_at(R32(e, 0x2c), r) == 4) {
        mask_make(e + 0xcc);
        mask_make(e + 0xdc);
        R32(e, 0x30) &= 0x7fffffff;
        if (r)
            r[LEFT_EAX] = 0;
        return 0;
    }
    surface_convert(R32(R32(e, 0x20), 0x40), e + 0xcc, e + 8, R32(e, 0x30));
    surface_convert(R32(R32(e, 0x20), 0x40), e + 0xdc, e + 8, R32(e, 0x30));
    R32(e, 0x30) &= 0x7fffffff;
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x1000c460 -- op 50: show the strip at the offset the variables say */
static uint32_t e_c460(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), bg, small;
    int32_t x, y;

    if (f & 0x40000000) {
        if (f & 0x80000000)
            tree_op17e0_at(e, r);
        return 0;
    }
    x = FTOL(RDB(e, 0x48)) + R32(e, 0x18);
    y = FTOL(RDB(e, 0x7c)) + R32(e, 0x1c);
    if ((f & 0x80000000) && R32(e, 0xc4) == (uint32_t)x && R32(e, 0xc8) == (uint32_t)y) {
        if (r) {
            r[LEFT_EAX] = (uint32_t)y - R32(e, 0x1c);
            r[LEFT_ECX] = R32(e, 0x1c);
            r[LEFT_EDX] = (int32_t)((uint32_t)y - R32(e, 0x1c)) < 0 ? 0xffffffffu : 0;
        }
        return 0;
    }
    tree_op17e0_at(e, r);
    if (R32(e, 0x30) & 2) {
        bg = R32(e, 0xf0);
        blit(bg, R32(R32(e, 0x20), 0x3c) + 0x80, DA(0x10010e60), e + 8, bg + 4,
             R32(e, 0x30) & ~1u);
    }
    if (!(R32(e, 0x30) & 0x80000000))
        compose(R32(e, 0xec), R32(e, 0xdc), R32(R32(e, 0x20), 0x3c) + 0x80, e + 8);
    small = R32(e, 0xdc);
    R32(e, 0xc4) = x;
    R32(e, 0xc8) = y;
    blit(R32(R32(e, 0x20), 0x3c) + 0x80, R32(e, 0xcc), e + 8, e + 0xc4, small + 4,
         R32(e, 0x30));
    blit(R32(R32(e, 0x20), 0x3c) + 0x80, R32(e, 0xec), e + 8, DA(0x10010e60),
         R32(e, 0xdc) + 4, R32(e, 0x30) | 1);
    D32(0x10025570) = R32(e, 8);
    D32(0x10025578) = R32(R32(e, 0xec), 4) + R32(e, 8);
    D32(0x10025574) = R32(e, 0xc);
    D32(0x1002557c) = R32(R32(e, 0xec), 8) + R32(e, 0xc);
    LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    R32(e, 0x30) |= 0x80000000;
    return 0;
}

/* 0x1000c5f0 -- op 17e0 */
static uint32_t e_c5f0(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), keep;

    R32(e, 0x30) = f & 0x7fffffff;
    hide_left(f, r);
    if ((f & 0x80000000) && (R32(e, 0x30) & 2) && R32(e, 0xf0) != 0) {
        keep = R32(e, 0xf0);
        blit(R32(R32(e, 0x20), 0x3c) + 0x80, keep, e + 8, DA(0x10010e60), keep + 4,
             R32(e, 0x30) & ~1u);
        D32(0x10025570) = R32(e, 8);
        D32(0x10025578) = R32(R32(e, 0xec), 4) + R32(e, 8);
        D32(0x10025574) = R32(e, 0xc);
        D32(0x1002557c) = R32(R32(e, 0xec), 8) + R32(e, 0xc);
        LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    }
    return 0;
}

/* 0x1000c6a0 -- op 58 */
static uint32_t e_c6a0(uint32_t e, uint32_t *r)
{
    surfaces_free(e + 0xcc, r);
    surfaces_free(e + 0xdc, r);
    if (R32(e, 0xec) == 0 && r)
        r[LEFT_EAX] = 0;
    if (R32(e, 0xec) != 0)
        LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0xec));
    if (R32(e, 0xf0) != 0)
        LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0xf0));
    return 0;
}

/* 0x1000c6f0 -- op 5c: a new element of type 5 (0xf4 bytes) */
static uint32_t e_c6f0(void)
{
    uint32_t e;

    h_alloc(1, 0xf4, fs98_handle(&e), 0);
    R32(e, 0) = 5;
    return e;
}

/* ---- type 6: a shape turned on its pivot ----
 * Three variables (+0x3c, +0x64, +0x8c), two bitmaps (+0x10c, and its
 * companion +0x124 whose size is the rectangle drawn) and a 256-square
 * surface to turn them in (+0x11c); +0xcc..+0xe8 the companion's four
 * corners in unscaled coordinates, +0xec..+0x108 the four corners of the
 * rectangle it is drawn in, held in the window (16.16), +0x138 what it
 * covers. */

/* 0x1000c720 -- op 40 */
static uint32_t e_c720(uint32_t e, uint32_t hmod, uint32_t *r)
{
    uint32_t g, img2, win;
    float sx, sy;
    int32_t pivx, pivy, posx, posy, dx, dxw, dy, dyh, ww, hh, x0, y0, w2, h2;

    dirty_set(R32(e, 0x34));
    failures_reset(R32(e, 0x2c));
    resource_bitmap(hmod, R32(e, 4), e + 0x10c, R32(e, 0x20), 0, 0, R32(e, 0x30), 0, NULL);
    resource_bitmap(hmod, R32(e, 4) + 3, e + 0x124, R32(e, 0x20), 0, 0, R32(e, 0x30), 1, NULL);
    g = R32(e, 0x20);
    sx = RF(g, 0x34);
    sy = RF(g, 0x38);
    img2 = R32(e, 0x124);
    h_surface_new(e + 0x134, R32(img2, 4), R32(img2, 8), R32(img2, 0));
    h_surface_new(e + 0x11c, 0x100, 0x100, 1);
    var_init(e + 0x3c);
    var_init(e + 0x64);
    var_init(e + 0x8c);
    pivx = FTOL(FI(R32(e, 0x18)) * sx - PN_RD(0x1000e198));
    R32(e, 0x18) = pivx;
    pivy = FTOL(FI(R32(e, 0x1c)) * sy - PN_RD(0x1000e198));
    R32(e, 0x1c) = pivy;
    posx = FTOL(FI(R32(e, 8)) * sx - PN_RD(0x1000e198));
    R32(e, 8) = posx;
    posy = FTOL(FI(R32(e, 0xc)) * sy - PN_RD(0x1000e198));
    R32(e, 0xc) = posy;
    img2 = R32(e, 0x124);
    w2 = (int32_t)R32(img2, 4);
    h2 = (int32_t)R32(img2, 8);
    dx = posx - pivx;
    dxw = dx + w2;
    R32(e, 0xcc) = FTOL(FI(dxw) / sx - PN_RD(0x1000e198));
    dy = posy - pivy;
    dyh = h2 + dy;
    R32(e, 0xd0) = FTOL(FI(dyh) / sy - PN_RD(0x1000e198));
    R32(e, 0xd4) = FTOL(FI(dx) / sx - PN_RD(0x1000e198));
    R32(e, 0xd8) = FTOL(FI(h2 + dy) / sy - PN_RD(0x1000e198));
    R32(e, 0xdc) = R32(e, 0xd4);
    R32(e, 0xe0) = FTOL(FI(dy) / sy - PN_RD(0x1000e198));
    R32(e, 0xe4) = FTOL(FI(dx + w2) / sx - PN_RD(0x1000e198));
    R32(e, 0xe8) = R32(e, 0xe0);
    g = R32(e, 0x20);
    R32(e, 8) = R32(g, 0x44) + posx;
    R32(e, 0xc) = R32(g, 0x48) + posy;
    R32(e, 0xbc) = FTOL(FI(R32(e, 0xbc)) * sx - FI(pivx));
    R32(e, 0xc0) = FTOL(FI(R32(e, 0xc0)) * sy - FI(pivy));
    R32(e, 0x18) = (int32_t)R32(R32(e, 0x11c), 4) / 2;
    R32(e, 0x1c) = (int32_t)R32(R32(e, 0x11c), 8) / 2;
    x0 = (int32_t)R32(e, 8);
    y0 = (int32_t)R32(e, 0xc);
    w2 = (int32_t)R32(R32(e, 0x134), 4);
    h2 = (int32_t)R32(R32(e, 0x134), 8);
    R32(e, 0xec) = x0 + w2 - 1;
    R32(e, 0xf4) = x0;
    R32(e, 0xf0) = y0 + h2 - 1;
    R32(e, 0xfc) = x0;
    R32(e, 0x100) = y0;
    R32(e, 0xf8) = y0 + h2 - 1;
    R32(e, 0x108) = y0;
    R32(e, 0x104) = x0 + w2 - 1;
    win = R32(g, 0x3c);
    ww = (int32_t)R32(win, 0x84);
    hh = (int32_t)R32(win, 0x88);
    if ((int32_t)R32(e, 0xec) < 0) R32(e, 0xec) = 0;
    if ((int32_t)R32(e, 0xec) >= ww) R32(e, 0xec) = ww - 1;
    /* RETAIL BUG (kept): PANEL-QUAD-CLAMP -- the shape's second corner's x (+0xf4) has no lower clamp
     * (the first, +0xec, is clamped on both sides). */
    if (x0 >= ww) R32(e, 0xf4) = ww - 1;
    if (x0 < 0) R32(e, 0xfc) = 0;
    if ((int32_t)R32(e, 0xfc) >= ww) R32(e, 0xfc) = ww - 1;
    if ((int32_t)R32(e, 0x104) < 0) R32(e, 0x104) = 0;
    if ((int32_t)R32(e, 0x104) >= ww) R32(e, 0x104) = ww - 1;
    if ((int32_t)R32(e, 0xf0) < 0) R32(e, 0xf0) = 0;
    if ((int32_t)R32(e, 0xf0) >= hh) R32(e, 0xf0) = hh - 1;
    if ((int32_t)R32(e, 0xf8) < 0) R32(e, 0xf8) = 0;
    if ((int32_t)R32(e, 0xf8) >= hh) R32(e, 0xf8) = hh - 1;
    if (y0 < 0) R32(e, 0x100) = 0;
    if ((int32_t)R32(e, 0x100) >= hh) R32(e, 0x100) = hh - 1;
    if (y0 < 0) R32(e, 0x108) = 0;
    if ((int32_t)R32(e, 0x108) >= hh) R32(e, 0x108) = hh - 1;
    R32(e, 0xec) <<= 16;
    R32(e, 0xf0) <<= 16;
    R32(e, 0xf4) <<= 16;
    R32(e, 0xf8) <<= 16;
    R32(e, 0xfc) <<= 16;
    R32(e, 0x100) <<= 16;
    R32(e, 0x104) <<= 16;
    R32(e, 0x108) <<= 16;
    if (R8(e, 0x30) & 2) {
        img2 = R32(e, 0x124);
        LEFT_CALL(r, HC(0x1b4, f4), 4, fs98_handle(e + 0x138), R32(img2, 4), R32(img2, 8), R32(img2, 0));
    } else {
        R32(e, 0x138) = 0;
        if (r) {
            r[LEFT_ECX] = R32(e, 0x108);
            r[LEFT_EDX] = R32(e, 0x104);
        }
    }
    R32(e, 0x30) &= 0x7fffffff;
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x1000cbf0 -- op 48: the three variables, each through its function and
 * its multiplier */
static uint32_t e_cbf0(uint32_t e, uint32_t *r)
{
    uint32_t k = failure_state_at(R32(e, 0x2c), r), fn;

    if (r)
        r[LEFT_EAX] = k;
    if (k == 4 || k == 1)
        return 0;
    if (k == 2) {
        R32(e, 0x48) = 0;
        R32(e, 0x70) = 0;
        R32(e, 0x98) = 0;
        R32(e, 0x4c) = 0;
        R32(e, 0x74) = 0;
        R32(e, 0x9c) = 0;
    } else {
        var_lookup_at(e + 0x3c, r);
        var_lookup_at(e + 0x64, r);
        var_lookup_at(e + 0x8c, r);
    }
    fn = R32(e, 0x58);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x48) = LEFT_CALLD(with(r, LEFT_ECX, e + 0x3c), fn, 1, e + 0x3c);
    RDB(e, 0x48) = (double)((long double)RDB(e, 0x5c) * RDB(e, 0x48));
    fn = R32(e, 0x80);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x70) = LEFT_CALLD(with(r, LEFT_EDX, e + 0x64), fn, 1, e + 0x64);
    RDB(e, 0x70) = (double)((long double)RDB(e, 0x84) * RDB(e, 0x70));
    fn = R32(e, 0xa8);
    if (r)
        r[LEFT_EAX] = fn;
    if (fn != 0)
        RDB(e, 0x98) = LEFT_CALLD(with(r, LEFT_EAX, e + 0x8c), fn, 1, e + 0x8c);
    RDB(e, 0x98) = (double)((long double)RDB(e, 0xac) * RDB(e, 0x98));
    return 0;
}

/* 0x1000ccd0 -- op 4c: both bitmaps converted, the first drawn into the
 * 256-square surface and the host's handle for it re-made */
static uint32_t e_ccd0(uint32_t e, uint32_t a, uint32_t *r)
{
    uint32_t img = e + 0x10c;

    (void)a;
    if (failure_state_at(R32(e, 0x2c), r) == 4) {
        mask_make(img);
        mask_make(e + 0x124);
    } else {
        surface_convert(R32(R32(e, 0x20), 0x40), img, e + 8, R32(e, 0x30));
        surface_convert(R32(R32(e, 0x20), 0x40), e + 0x124, e + 8, R32(e, 0x30));
    }
    HG(0xb0, f2)(R32(e, 0x120), 1);
    blit(R32(e, 0x11c), R32(img, 0), DA(0x10010e60), DA(0x10010e60), R32(img, 0) + 4, 0);
    R32(e, 0x120) = LEFT_CALL(r, HG(0xac, f2), 2, R32(e, 0x11c), 0);
    R32(e, 0x30) &= 0x7fffffff;
    if (r)
        r[LEFT_EAX] = R32(e, 0x30);
    return 0;
}

/* 0x1000cda0 -- op 50: the shape turned by the angle (+0x98) about its
 * pivot, its corners placed by the variables, the quad drawn through HG2D
 * and the companion (the composite of it and the window) blitted over */
static uint32_t e_cda0(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), win, bg, comp, i;
    int32_t c[2], q[4][2], px, py, bx, by;

    if (f & 0x40000000) {
        if (f & 0x80000000)
            tree_op17e0_at(e, r);
        else if (r) {
            r[LEFT_EAX] = f;
        }
        return 0;
    }
    rotate(e + 0xbc, RDB(e, 0x98), fs98_handle(c));
    c[0] += FTOL(RDB(e, 0x48));
    c[1] += FTOL(RDB(e, 0x70));
    px = c[0];
    py = c[1];
    if ((R32(e, 0x30) & 0x80000000) && R32(e, 0xc4) == (uint32_t)px && R32(e, 0xc8) == (uint32_t)py) {
        if (r) {
            r[LEFT_EAX] = py;
            r[LEFT_ECX] = px;
            r[LEFT_EDX] = py;
        }
        return 0;
    }
    tree_op17e0_at(e, r);
    if (R32(e, 0x30) & 2) {
        bg = R32(e, 0x138);
        blit(bg, R32(R32(e, 0x20), 0x3c) + 0x80, DA(0x10010e60), e + 8, bg + 4,
             R32(e, 0x30) & ~1u);
    }
    if (!(R32(e, 0x30) & 0x80000000))
        compose(R32(e, 0x134), R32(e, 0x124), R32(R32(e, 0x20), 0x3c) + 0x80, e + 8);
    R32(e, 0xc4) = px;
    R32(e, 0xc8) = py;
    rotate(e + 0xcc, RDB(e, 0x98), fs98_handle(q[0]));
    rotate(e + 0xd4, RDB(e, 0x98), fs98_handle(q[1]));
    rotate(e + 0xdc, RDB(e, 0x98), fs98_handle(q[2]));
    rotate(e + 0xe4, RDB(e, 0x98), fs98_handle(q[3]));
    bx = R32(e, 0x18) + FTOL(RDB(e, 0x48));
    by = R32(e, 0x1c) + FTOL(RDB(e, 0x70));
    for (i = 0; i < 4; i++) {
        q[i][0] = FTOL(FI(q[i][0]) * RF(e, 0xb4)) + bx;
        q[i][1] = FTOL(FI(q[i][1]) * RF(e, 0xb8)) + by;
    }
    G32(0xc8c) = R32(e, 0x120);
    G16(0xcb6) = 1;
    G16(0xca0) = (R8(e, 0x30) & 1) ? 1 : 0;
    G32(0xc14) = G32(0xc10);
    G32(0x2f0) = 0xffffffff;
    G32(0xd4c) = 0;
    win = R32(R32(e, 0x20), 0x3c);
    HG(0x48, f6)(win, R32(e, 0xec), R32(e, 0xf0), 0x10000, (uint32_t)q[0][0] << 16,
                 (uint32_t)q[0][1] << 16);
    win = R32(R32(e, 0x20), 0x3c);
    HG(0x48, f6)(win, R32(e, 0xf4), R32(e, 0xf8), 0x10000, (uint32_t)q[1][0] << 16,
                 (uint32_t)q[1][1] << 16);
    win = R32(R32(e, 0x20), 0x3c);
    HG(0x48, f6)(win, R32(e, 0xfc), R32(e, 0x100), 0x10000, (uint32_t)q[2][0] << 16,
                 (uint32_t)q[2][1] << 16);
    win = R32(R32(e, 0x20), 0x3c);
    HG(0x48, f6)(win, R32(e, 0x104), R32(e, 0x108), 0x10000, (uint32_t)q[3][0] << 16,
                 (uint32_t)q[3][1] << 16);
    HG(0x4c, f1)(R32(R32(e, 0x20), 0x3c) + 0x80);
    comp = R32(e, 0x134);
    blit(R32(R32(e, 0x20), 0x3c) + 0x80, comp, e + 8, DA(0x10010e60), comp + 4,
         R32(e, 0x30) | 1);
    D32(0x10025570) = R32(e, 8);
    D32(0x10025578) = R32(R32(e, 0x134), 4) + R32(e, 8);
    D32(0x10025574) = R32(e, 0xc);
    D32(0x1002557c) = R32(R32(e, 0x134), 8) + R32(e, 0xc);
    LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    R32(e, 0x30) |= 0x80000000;
    return 0;
}

/* 0x1000d1d0 -- op 17e0 */
static uint32_t e_d1d0(uint32_t e, uint32_t *r)
{
    uint32_t f = R32(e, 0x30), keep;

    R32(e, 0x30) = f & 0x7fffffff;
    hide_left(f, r);
    if ((f & 0x80000000) && (R32(e, 0x30) & 2) && R32(e, 0x138) != 0) {
        keep = R32(e, 0x138);
        blit(R32(R32(e, 0x20), 0x3c) + 0x80, keep, e + 8, DA(0x10010e60), keep + 4,
             R32(e, 0x30) & ~1u);
        D32(0x10025570) = R32(e, 8);
        D32(0x10025578) = R32(R32(e, 0x134), 4) + R32(e, 8);
        D32(0x10025574) = R32(e, 0xc);
        D32(0x1002557c) = R32(R32(e, 0x134), 8) + R32(e, 0xc);
        LEFT_CALL(r, HC(0x088, f2), 2, R32(R32(e, 0x20), 0x3c), DA(0x10025570));
    }
    return 0;
}

/* 0x1000d280 -- op 58 */
static uint32_t e_d280(uint32_t e, uint32_t *r)
{
    HG(0xb0, f2)(R32(e, 0x120), 1);
    surfaces_free(e + 0x10c, r);
    surfaces_free(e + 0x124, r);
    LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0x11c));
    LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0x134));
    if (R32(e, 0x138) != 0)
        LEFT_CALL(r, HC(0x1b8, f1), 1, R32(e, 0x138));
    return 0;
}

/* 0x1000d300 -- op 5c: a new element of type 6 (0x13c bytes) */
static uint32_t e_d300(void)
{
    uint32_t e;

    h_alloc(1, 0x13c, fs98_handle(&e), 0);
    R32(e, 0) = 6;
    return e;
}

/* ---- type 7: nothing but a place to hang children ---- */

/* 0x1000d330 -- ops 40 and 4c */
static uint32_t e_d330(uint32_t e, uint32_t a, uint32_t *r)
{
    (void)e; (void)a; (void)r;
    return 0;
}

/* 0x1000d340 -- op 5c: a new element of type 7 (0xc8 bytes) */
static uint32_t e_d340(void)
{
    uint32_t e;

    h_alloc(1, 0xc8, fs98_handle(&e), 0);
    R32(e, 0) = 7;
    return e;
}

/* 0x10009e60 -- Linkage +0x1c: nothing */
static void FS98_STDCALL panels_nop(void)
{
}

/* ---- the image ---------------------------------------------------------------------- */

/* .data at retail's offsets (0x16580 bytes, the first 0x1e00 initialised): ImportTable, Linkage, the .ini key names, a table of
 * squares, some values whose use is not yet known (f_XXXX), then from +0x614 the gauge variables, 16-byte records
 * {function, the GLOBAL link, an offset into GLOBAL, a size}.  The functions and links are zero here: panels_install() fills
 * them (panels_pointers.inc).  .rdata (0x1fb bytes) is the doubles, two floats and a copy of retail's export directory. */
struct pn_linkage {
    uint32_t id;  /* +0x0 */
    void *init;  /* +0x4 */
    void *deinit;  /* +0x8 */
    uint32_t reserved_0c;  /* +0xc */
    uint32_t reserved_10;  /* +0x10 */
    void *dialogs;  /* +0x14 */
    void *slots[0x25];  /* +0x18 */
} __attribute__((packed));
_Static_assert(sizeof(struct pn_linkage) == 0xac, "pn_linkage");

struct pn_var {
    void *fn;  /* +0x0 */
    void *link;  /* +0x4 */
    uint32_t offset;  /* +0x8 */
    uint32_t size;  /* +0xc */
} __attribute__((packed));
_Static_assert(sizeof(struct pn_var) == 0x10, "pn_var");

struct pn_export {
    uint32_t characteristics;  /* +0x0 */
    uint32_t timestamp;  /* +0x4 */
    uint16_t major;  /* +0x8 */
    uint16_t minor;  /* +0xa */
    uint32_t name;  /* +0xc */
    uint32_t base;  /* +0x10 */
    uint32_t nfuncs;  /* +0x14 */
    uint32_t nnames;  /* +0x18 */
    uint32_t funcs;  /* +0x1c */
    uint32_t names;  /* +0x20 */
    uint32_t ordinals;  /* +0x24 */
} __attribute__((packed));
_Static_assert(sizeof(struct pn_export) == 0x28, "pn_export");

struct panels_image {
    struct fs98_import import[10];  /* +0x0 */
    struct pn_linkage linkage;  /* +0x50 */
    char s_panels[8];  /* +0xfc */
    char s_image_quality[16];  /* +0x104 */
    char s_rb[4];  /* +0x114 */
    char s_gauge_02d[12];  /* +0x118 */
    char s_ident[8];  /* +0x124 */
    char s_visible[8];  /* +0x12c */
    char s_position[12];  /* +0x134 */
    char s_windowsize_ratio[20];  /* +0x140 */
    char s_size_y_mm[12];  /* +0x154 */
    char s_size_mm[8];  /* +0x160 */
    char s_file[8];  /* +0x168 */
    char s_window_titles[16];  /* +0x170 */
    char s_window_02d[12];  /* +0x180 */
    char s_8_bit_colors[16];  /* +0x18c */
    char s_color_02d[12];  /* +0x19c */
    char s_fs6bounds[12];  /* +0x1a8 */
    uint8_t gap_01b4[0x2];  /* +0x1b4 */
    uint16_t squares[512];  /* +0x1b6 */
    uint8_t gap_05b6[0x2];  /* +0x5b6 */
    uint32_t f_05b8;  /* +0x5b8 */
    uint8_t gap_05bc[0x4];  /* +0x5bc */
    uint32_t f_05c0;  /* +0x5c0 */
    uint32_t f_05c4;  /* +0x5c4 */
    uint32_t f_05c8;  /* +0x5c8 */
    uint32_t f_05cc;  /* +0x5cc */
    uint32_t f_05d0;  /* +0x5d0 */
    uint32_t f_05d4;  /* +0x5d4 */
    uint32_t f_05d8;  /* +0x5d8 */
    uint32_t f_05dc;  /* +0x5dc */
    uint32_t f_05e0;  /* +0x5e0 */
    uint32_t f_05e4;  /* +0x5e4 */
    uint32_t f_05e8;  /* +0x5e8 */
    uint32_t f_05ec;  /* +0x5ec */
    uint32_t f_05f0;  /* +0x5f0 */
    uint32_t f_05f4;  /* +0x5f4 */
    uint32_t f_05f8;  /* +0x5f8 */
    uint32_t f_05fc;  /* +0x5fc */
    uint32_t f_0600;  /* +0x600 */
    uint32_t f_0604;  /* +0x604 */
    uint8_t gap_0608[0xc];  /* +0x608 */
    struct pn_var vars[0x163];  /* +0x614 */
    uint8_t gap_1c44[0x1493c];  /* +0x1c44 */
} __attribute__((packed, aligned(16)));
_Static_assert(sizeof(struct panels_image) == 0x16580, "panels_image");
_Static_assert(__builtin_offsetof(struct panels_image, import) == 0x0, "import");
_Static_assert(__builtin_offsetof(struct panels_image, linkage) == 0x50, "linkage");
_Static_assert(__builtin_offsetof(struct panels_image, s_panels) == 0xfc, "s_panels");
_Static_assert(__builtin_offsetof(struct panels_image, s_image_quality) == 0x104, "s_image_quality");
_Static_assert(__builtin_offsetof(struct panels_image, s_rb) == 0x114, "s_rb");
_Static_assert(__builtin_offsetof(struct panels_image, s_gauge_02d) == 0x118, "s_gauge_02d");
_Static_assert(__builtin_offsetof(struct panels_image, s_ident) == 0x124, "s_ident");
_Static_assert(__builtin_offsetof(struct panels_image, s_visible) == 0x12c, "s_visible");
_Static_assert(__builtin_offsetof(struct panels_image, s_position) == 0x134, "s_position");
_Static_assert(__builtin_offsetof(struct panels_image, s_windowsize_ratio) == 0x140, "s_windowsize_ratio");
_Static_assert(__builtin_offsetof(struct panels_image, s_size_y_mm) == 0x154, "s_size_y_mm");
_Static_assert(__builtin_offsetof(struct panels_image, s_size_mm) == 0x160, "s_size_mm");
_Static_assert(__builtin_offsetof(struct panels_image, s_file) == 0x168, "s_file");
_Static_assert(__builtin_offsetof(struct panels_image, s_window_titles) == 0x170, "s_window_titles");
_Static_assert(__builtin_offsetof(struct panels_image, s_window_02d) == 0x180, "s_window_02d");
_Static_assert(__builtin_offsetof(struct panels_image, s_8_bit_colors) == 0x18c, "s_8_bit_colors");
_Static_assert(__builtin_offsetof(struct panels_image, s_color_02d) == 0x19c, "s_color_02d");
_Static_assert(__builtin_offsetof(struct panels_image, s_fs6bounds) == 0x1a8, "s_fs6bounds");
_Static_assert(__builtin_offsetof(struct panels_image, squares) == 0x1b6, "squares");
_Static_assert(__builtin_offsetof(struct panels_image, vars) == 0x614, "vars");

struct panels_rdata {
    double k_0000;  /* +0x0 */
    double k_0008;  /* +0x8 */
    double k_0010;  /* +0x10 */
    double k_0018;  /* +0x18 */
    double k_0020;  /* +0x20 */
    double k_0028;  /* +0x28 */
    double k_0030;  /* +0x30 */
    double k_0038;  /* +0x38 */
    double k_0040;  /* +0x40 */
    double k_0048;  /* +0x48 */
    double k_0050;  /* +0x50 */
    double k_0058;  /* +0x58 */
    double k_0060;  /* +0x60 */
    double k_0068;  /* +0x68 */
    double k_0070;  /* +0x70 */
    double k_0078;  /* +0x78 */
    double k_0080;  /* +0x80 */
    double k_0088;  /* +0x88 */
    double k_0090;  /* +0x90 */
    double k_0098;  /* +0x98 */
    double k_00a0;  /* +0xa0 */
    double k_00a8;  /* +0xa8 */
    double k_00b0;  /* +0xb0 */
    double k_00b8;  /* +0xb8 */
    double k_00c0;  /* +0xc0 */
    double k_00c8;  /* +0xc8 */
    double k_00d0;  /* +0xd0 */
    double k_00d8;  /* +0xd8 */
    double k_00e0;  /* +0xe0 */
    double k_00e8;  /* +0xe8 */
    double k_00f0;  /* +0xf0 */
    double k_00f8;  /* +0xf8 */
    double k_0100;  /* +0x100 */
    double k_0108;  /* +0x108 */
    double k_0110;  /* +0x110 */
    double k_0118;  /* +0x118 */
    float f_0120[0x2];  /* +0x120 */
    double k_0128;  /* +0x128 */
    double k_0130;  /* +0x130 */
    double k_0138;  /* +0x138 */
    double k_0140;  /* +0x140 */
    double k_0148;  /* +0x148 */
    double k_0150;  /* +0x150 */
    double k_0158;  /* +0x158 */
    double k_0160;  /* +0x160 */
    double k_0168;  /* +0x168 */
    double k_0170;  /* +0x170 */
    double k_0178;  /* +0x178 */
    double k_0180;  /* +0x180 */
    double k_0188;  /* +0x188 */
    double k_0190;  /* +0x190 */
    double k_0198;  /* +0x198 */
    struct pn_export export;  /* +0x1a0 */
    uint32_t funcs[0x2];  /* +0x1c8 */
    uint32_t names[0x2];  /* +0x1d0 */
    uint16_t ordinals[0x2];  /* +0x1d8 */
    char dll_name[11];  /* +0x1dc */
    char s_import_table[12];  /* +0x1e7 */
    char s_linkage[8];  /* +0x1f3 */
} __attribute__((packed));
_Static_assert(sizeof(struct panels_rdata) == 0x1fb, "panels_rdata");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0000) == 0x0, "k_0000");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0008) == 0x8, "k_0008");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0010) == 0x10, "k_0010");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0018) == 0x18, "k_0018");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0020) == 0x20, "k_0020");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0028) == 0x28, "k_0028");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0030) == 0x30, "k_0030");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0038) == 0x38, "k_0038");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0040) == 0x40, "k_0040");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0048) == 0x48, "k_0048");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0050) == 0x50, "k_0050");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0058) == 0x58, "k_0058");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0060) == 0x60, "k_0060");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0068) == 0x68, "k_0068");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0070) == 0x70, "k_0070");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0078) == 0x78, "k_0078");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0080) == 0x80, "k_0080");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0088) == 0x88, "k_0088");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0090) == 0x90, "k_0090");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0098) == 0x98, "k_0098");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00a0) == 0xa0, "k_00a0");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00a8) == 0xa8, "k_00a8");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00b0) == 0xb0, "k_00b0");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00b8) == 0xb8, "k_00b8");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00c0) == 0xc0, "k_00c0");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00c8) == 0xc8, "k_00c8");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00d0) == 0xd0, "k_00d0");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00d8) == 0xd8, "k_00d8");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00e0) == 0xe0, "k_00e0");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00e8) == 0xe8, "k_00e8");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00f0) == 0xf0, "k_00f0");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_00f8) == 0xf8, "k_00f8");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0100) == 0x100, "k_0100");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0108) == 0x108, "k_0108");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0110) == 0x110, "k_0110");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0118) == 0x118, "k_0118");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0128) == 0x128, "k_0128");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0130) == 0x130, "k_0130");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0138) == 0x138, "k_0138");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0140) == 0x140, "k_0140");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0148) == 0x148, "k_0148");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0150) == 0x150, "k_0150");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0158) == 0x158, "k_0158");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0160) == 0x160, "k_0160");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0168) == 0x168, "k_0168");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0170) == 0x170, "k_0170");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0178) == 0x178, "k_0178");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0180) == 0x180, "k_0180");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0188) == 0x188, "k_0188");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0190) == 0x190, "k_0190");
_Static_assert(__builtin_offsetof(struct panels_rdata, k_0198) == 0x198, "k_0198");
_Static_assert(__builtin_offsetof(struct panels_rdata, export) == 0x1a0, "export");
_Static_assert(__builtin_offsetof(struct panels_rdata, funcs) == 0x1c8, "funcs");
_Static_assert(__builtin_offsetof(struct panels_rdata, names) == 0x1d0, "names");
_Static_assert(__builtin_offsetof(struct panels_rdata, ordinals) == 0x1d8, "ordinals");
_Static_assert(__builtin_offsetof(struct panels_rdata, dll_name) == 0x1dc, "dll_name");
_Static_assert(__builtin_offsetof(struct panels_rdata, s_import_table) == 0x1e7, "s_import_table");
_Static_assert(__builtin_offsetof(struct panels_rdata, s_linkage) == 0x1f3, "s_linkage");

/* The squares table at +0x1b6: (n - 256)^2 truncated to 16 bits, for n = 0 .. 511. */
#define SQ(n)   ((uint16_t)(((n) - 256) * ((n) - 256)))
#define SQ16(n) SQ(n), SQ((n) + 1), SQ((n) + 2), SQ((n) + 3), SQ((n) + 4), SQ((n) + 5), SQ((n) + 6), SQ((n) + 7), \
                SQ((n) + 8), SQ((n) + 9), SQ((n) + 10), SQ((n) + 11), SQ((n) + 12), SQ((n) + 13), SQ((n) + 14), SQ((n) + 15)

struct panels_image panels_image = {
    .import = {
        { FS98_MOD_HOST },
        { FS98_MOD_GLOBAL },
        { FS98_MOD_ACONTAIN },
        { FS98_MOD_CHAIN },
        { FS98_MOD_HG2D },
        { FS98_MOD_GAUGES },
        { FS98_MOD_MAIN },
        { FS98_MOD_SOUND },
        { FS98_MOD_WINDOW },
        { 0 },
    },
    .linkage = {
        .id = FS98_MOD_PANELS,
    },
    .s_panels = "PANELS",
    .s_image_quality = "IMAGE_QUALITY",
    .s_rb = "rb",
    .s_gauge_02d = "Gauge%02d",
    .s_ident = "ident",
    .s_visible = "VISIBLE",
    .s_position = "POSITION",
    .s_windowsize_ratio = "WINDOWSIZE_RATIO",
    .s_size_y_mm = "SIZE_Y_MM",
    .s_size_mm = "SIZE_MM",
    .s_file = "FILE",
    .s_window_titles = "Window Titles",
    .s_window_02d = "Window%02d",
    .s_8_bit_colors = "8 Bit Colors",
    .s_color_02d = "Color%02d",
    .s_fs6bounds = "FS6BOUNDS",
    .squares = {
        SQ16(0),
        SQ16(16),
        SQ16(32),
        SQ16(48),
        SQ16(64),
        SQ16(80),
        SQ16(96),
        SQ16(112),
        SQ16(128),
        SQ16(144),
        SQ16(160),
        SQ16(176),
        SQ16(192),
        SQ16(208),
        SQ16(224),
        SQ16(240),
        SQ16(256),
        SQ16(272),
        SQ16(288),
        SQ16(304),
        SQ16(320),
        SQ16(336),
        SQ16(352),
        SQ16(368),
        SQ16(384),
        SQ16(400),
        SQ16(416),
        SQ16(432),
        SQ16(448),
        SQ16(464),
        SQ16(480),
        SQ16(496),
    },
    .f_05b8 = 1,
    .f_05c0 = 1,
    .f_05c4 = 1,
    .f_05c8 = 2,
    .f_05cc = 2,
    .f_05d0 = 3,
    .f_05d4 = 4,
    .f_05d8 = 2,
    .f_05dc = 0x73,
    .f_05e0 = 0x80,
    .f_05e4 = 0x9f,
    .f_05e8 = 1,
    .f_05ec = 7,
    .f_05f0 = 0xa,
    .f_05f4 = 0xa,
    .f_05f8 = 0x6a,
    .f_05fc = 0x75,
    .f_0600 = 0xf8,
    .f_0604 = 0xff,
    .vars = {
        [0] = { .offset = 0x2a8, .size = 8 },
        [1] = { .offset = 0x20, .size = 0x14 },
        [2] = { .offset = 0x238, .size = 2 },
        [3] = { .offset = 0x239, .size = 2 },
        [4] = { .offset = 0x23a, .size = 2 },
        [5] = { .offset = 0x23b, .size = 2 },
        [6] = { .offset = 0x23c, .size = 2 },
        [7] = { .offset = 0x23e, .size = 8 },
        [8] = { .offset = 0x240, .size = 8 },
        [9] = { .offset = 0x280, .size = 1 },
        [10] = { .offset = 0x281, .size = 1 },
        [11] = { .offset = 0x282, .size = 1 },
        [12] = { .offset = 0x29c, .size = 0x11 },
        [13] = { .offset = 0x28c, .size = 0x22 },
        [14] = { .offset = 0x5d8, .size = 0x22 },
        [15] = { .offset = 0x34c, .size = 0xe },
        [16] = { .offset = 0x35c, .size = 0x22 },
        [17] = { .offset = 0x356, .size = 0xe },
        [21] = { .offset = 0xc6c, .size = 0x12 },
        [22] = { .offset = 0x34e, .size = 0xe },
        [23] = { .offset = 0x350, .size = 0xe },
        [24] = { .offset = 0xc50, .size = 8 },
        [26] = { .offset = 0x352, .size = 0xe },
        [27] = { .offset = 0xc60, .size = 8 },
        [29] = { .offset = 0xc41, .size = 1 },
        [33] = { .offset = 0xc42, .size = 1 },
        [37] = { .offset = 0x354, .size = 0xf },
        [39] = { .offset = 0xc48, .size = 3 },
        [40] = { .offset = 0xc49, .size = 3 },
        [41] = { .offset = 0xc4a, .size = 4 },
        [42] = { .offset = 0xc4b, .size = 5 },
        [43] = { .offset = 0xc4c, .size = 1 },
        [44] = { .offset = 0xc4e, .size = 8 },
        [49] = { .offset = 0xc59, .size = 3 },
        [50] = { .offset = 0xc5a, .size = 4 },
        [51] = { .offset = 0xc5b, .size = 5 },
        [52] = { .offset = 0xc5c, .size = 1 },
        [53] = { .offset = 0xc5e, .size = 8 },
        [59] = { .offset = 0x366, .size = 1 },
        [62] = { .offset = 0x2c4, .size = 0x19 },
        [63] = { .offset = 0x11c6, .size = 8 },
        [64] = { .offset = 0x2c8, .size = 0x14 },
        [65] = { .offset = 0xb0c, .size = 0x13 },
        [66] = { .offset = 0x36c, .size = 1 },
        [67] = { .offset = 0x36d, .size = 1 },
        [68] = { .offset = 0x36e, .size = 3 },
        [69] = { .offset = 0x37c, .size = 9 },
        [70] = { .offset = 0x560, .size = 0x1d },
        [71] = { .offset = 0x568, .size = 0x1a },
        [72] = { .offset = 0x570, .size = 0x1d },
        [81] = { .offset = 0x2a0, .size = 7 },
        [82] = { .offset = 0x2cc, .size = 0x21 },
        [84] = { .offset = 0xc3e, .size = 9 },
        [86] = { .offset = 0x764, .size = 0x22 },
        [87] = { .offset = 0x778, .size = 0x22 },
        [88] = { .offset = 0x77c, .size = 0x22 },
        [89] = { .offset = 0x780, .size = 0x22 },
        [90] = { .offset = 0x784, .size = 0x22 },
        [91] = { .offset = 0x78c, .size = 0x22 },
        [92] = { .offset = 0x790, .size = 0x22 },
        [93] = { .offset = 0x794, .size = 0x22 },
        [94] = { .offset = 0x798, .size = 0x24 },
        [95] = { .offset = 0x79c, .size = 0x22 },
        [96] = { .offset = 0x7a0, .size = 0x22 },
        [97] = { .offset = 0x7a4, .size = 0x22 },
        [98] = { .offset = 0x7ac, .size = 0x22 },
        [99] = { .offset = 0x7b0, .size = 0x22 },
        [100] = { .offset = 0x7b4, .size = 0x22 },
        [101] = { .offset = 0x7b8, .size = 0x22 },
        [102] = { .offset = 0x7bc, .size = 0x22 },
        [103] = { .offset = 0x7c0, .size = 0x22 },
        [104] = { .offset = 0x7c4, .size = 0x22 },
        [105] = { .offset = 0x7c8, .size = 0x22 },
        [106] = { .offset = 0x7cc, .size = 7 },
        [107] = { .offset = 0x7d0, .size = 0x22 },
        [109] = { .offset = 0x7d8, .size = 0x22 },
        [110] = { .offset = 0x7fc, .size = 0x22 },
        [111] = { .offset = 0x800, .size = 0x22 },
        [112] = { .offset = 0x804, .size = 0x22 },
        [113] = { .offset = 0x808, .size = 0x22 },
        [114] = { .offset = 0x7dc, .size = 0x22 },
        [115] = { .offset = 0x7e0, .size = 0x15 },
        [116] = { .offset = 0x7e4, .size = 0x22 },
        [117] = { .offset = 0x7e8, .size = 0x15 },
        [118] = { .offset = 0x7ec, .size = 0x22 },
        [120] = { .offset = 0xb10, .size = 0x22 },
        [121] = { .offset = 0xb14, .size = 0x22 },
        [122] = { .offset = 0x810, .size = 0x22 },
        [123] = { .offset = 0x80c, .size = 0x22 },
        [124] = { .offset = 0x7f8, .size = 0x13 },
        [125] = { .offset = 0x888, .size = 0x23 },
        [126] = { .offset = 0x88c, .size = 0x25 },
        [127] = { .offset = 0x88c, .size = 9 },
        [128] = { .offset = 0x88e, .size = 8 },
        [129] = { .offset = 0x890, .size = 8 },
        [130] = { .offset = 0x894, .size = 6 },
        [131] = { .offset = 0x892, .size = 0xd },
        [132] = { .offset = 0x8ae, .size = 6 },
        [133] = { .offset = 0x8b0, .size = 6 },
        [134] = { .offset = 0x896, .size = 8 },
        [135] = { .offset = 0x898, .size = 8 },
        [137] = { .offset = 0x918, .size = 0x21 },
        [138] = { .offset = 0x8a0, .size = 8 },
        [139] = { .offset = 0x8a2, .size = 8 },
        [140] = { .offset = 0x8b2, .size = 6 },
        [141] = { .offset = 0x8bc, .size = 8 },
        [142] = { .offset = 0x8b4, .size = 8 },
        [143] = { .offset = 0x8be, .size = 8 },
        [144] = { .offset = 0x8b6, .size = 8 },
        [145] = { .offset = 0x8e8, .size = 0x21 },
        [146] = { .offset = 0x8b8, .size = 8 },
        [147] = { .offset = 0x8ba, .size = 8 },
        [148] = { .offset = 0x8d0, .size = 0x13 },
        [149] = { .offset = 0x8d8, .size = 0x13 },
        [150] = { .offset = 0x8dc, .size = 0x13 },
        [151] = { .offset = 0x8c0, .size = 8 },
        [152] = { .offset = 0x8d4, .size = 0x13 },
        [153] = { .offset = 0x8c8, .size = 8 },
        [154] = { .offset = 0x8f0, .size = 0x13 },
        [155] = { .offset = 0x8f4, .size = 0x13 },
        [156] = { .offset = 0x8f8, .size = 0x13 },
        [157] = { .offset = 0x8fc, .size = 0x13 },
        [158] = { .offset = 0x900, .size = 0x13 },
        [159] = { .offset = 0x904, .size = 0x13 },
        [160] = { .offset = 0x908, .size = 0x13 },
        [161] = { .offset = 0x924, .size = 0x25 },
        [162] = { .offset = 0x924, .size = 9 },
        [163] = { .offset = 0x926, .size = 8 },
        [164] = { .offset = 0x928, .size = 8 },
        [165] = { .offset = 0x92c, .size = 6 },
        [166] = { .offset = 0x92a, .size = 0xd },
        [167] = { .offset = 0x946, .size = 6 },
        [168] = { .offset = 0x948, .size = 6 },
        [169] = { .offset = 0x92e, .size = 8 },
        [170] = { .offset = 0x930, .size = 8 },
        [172] = { .offset = 0x9b0, .size = 0x21 },
        [173] = { .offset = 0x938, .size = 8 },
        [174] = { .offset = 0x93a, .size = 8 },
        [175] = { .offset = 0x94a, .size = 6 },
        [176] = { .offset = 0x954, .size = 8 },
        [177] = { .offset = 0x94c, .size = 8 },
        [178] = { .offset = 0x956, .size = 8 },
        [179] = { .offset = 0x94e, .size = 8 },
        [180] = { .offset = 0x980, .size = 0x21 },
        [181] = { .offset = 0x950, .size = 8 },
        [182] = { .offset = 0x952, .size = 8 },
        [183] = { .offset = 0x968, .size = 0x13 },
        [184] = { .offset = 0x970, .size = 0x13 },
        [185] = { .offset = 0x974, .size = 0x13 },
        [186] = { .offset = 0x958, .size = 8 },
        [187] = { .offset = 0x96c, .size = 0x13 },
        [188] = { .offset = 0x960, .size = 8 },
        [189] = { .offset = 0x988, .size = 0x13 },
        [190] = { .offset = 0x98c, .size = 0x13 },
        [191] = { .offset = 0x990, .size = 0x13 },
        [192] = { .offset = 0x994, .size = 0x13 },
        [193] = { .offset = 0x998, .size = 0x13 },
        [194] = { .offset = 0x99c, .size = 0x13 },
        [195] = { .offset = 0x9a0, .size = 0x13 },
        [196] = { .offset = 0x9bc, .size = 0x25 },
        [197] = { .offset = 0x9bc, .size = 9 },
        [198] = { .offset = 0x9be, .size = 8 },
        [199] = { .offset = 0x9c0, .size = 8 },
        [200] = { .offset = 0x9c4, .size = 6 },
        [201] = { .offset = 0x9c2, .size = 0xd },
        [202] = { .offset = 0x9de, .size = 6 },
        [203] = { .offset = 0x9e0, .size = 6 },
        [204] = { .offset = 0x9c6, .size = 8 },
        [205] = { .offset = 0x9c8, .size = 8 },
        [207] = { .offset = 0xa48, .size = 0x21 },
        [208] = { .offset = 0x9d0, .size = 8 },
        [209] = { .offset = 0x9d2, .size = 8 },
        [210] = { .offset = 0x9e2, .size = 6 },
        [211] = { .offset = 0x9ec, .size = 8 },
        [212] = { .offset = 0x9e4, .size = 8 },
        [213] = { .offset = 0x9ee, .size = 8 },
        [214] = { .offset = 0x9e6, .size = 8 },
        [215] = { .offset = 0xa18, .size = 0x21 },
        [216] = { .offset = 0x9e8, .size = 8 },
        [217] = { .offset = 0x9ea, .size = 8 },
        [218] = { .offset = 0xa00, .size = 0x13 },
        [219] = { .offset = 0xa08, .size = 0x13 },
        [220] = { .offset = 0xa0c, .size = 0x13 },
        [221] = { .offset = 0x9f0, .size = 8 },
        [222] = { .offset = 0xa04, .size = 0x13 },
        [223] = { .offset = 0x9f8, .size = 8 },
        [224] = { .offset = 0xa20, .size = 0x13 },
        [225] = { .offset = 0xa24, .size = 0x13 },
        [226] = { .offset = 0xa28, .size = 0x13 },
        [227] = { .offset = 0xa2c, .size = 0x13 },
        [228] = { .offset = 0xa30, .size = 0x13 },
        [229] = { .offset = 0xa34, .size = 0x13 },
        [230] = { .offset = 0xa38, .size = 0x13 },
        [231] = { .offset = 0xa54, .size = 0x25 },
        [232] = { .offset = 0xa54, .size = 9 },
        [233] = { .offset = 0xa56, .size = 8 },
        [234] = { .offset = 0xa58, .size = 8 },
        [235] = { .offset = 0xa5c, .size = 6 },
        [236] = { .offset = 0xa5a, .size = 0xd },
        [237] = { .offset = 0xa76, .size = 6 },
        [238] = { .offset = 0xa78, .size = 6 },
        [239] = { .offset = 0xa5e, .size = 8 },
        [240] = { .offset = 0xa60, .size = 8 },
        [242] = { .offset = 0xae0, .size = 0x21 },
        [243] = { .offset = 0xa68, .size = 8 },
        [244] = { .offset = 0xa6a, .size = 8 },
        [245] = { .offset = 0xa7a, .size = 6 },
        [246] = { .offset = 0xa84, .size = 8 },
        [247] = { .offset = 0xa7c, .size = 8 },
        [248] = { .offset = 0xa86, .size = 8 },
        [249] = { .offset = 0xa7e, .size = 8 },
        [250] = { .offset = 0xab0, .size = 0x21 },
        [251] = { .offset = 0xa80, .size = 8 },
        [252] = { .offset = 0xa82, .size = 8 },
        [253] = { .offset = 0xa98, .size = 0x13 },
        [254] = { .offset = 0xaa0, .size = 0x13 },
        [255] = { .offset = 0xaa4, .size = 0x13 },
        [256] = { .offset = 0xa88, .size = 8 },
        [257] = { .offset = 0xa9c, .size = 0x13 },
        [258] = { .offset = 0xa90, .size = 8 },
        [259] = { .offset = 0xab8, .size = 0x13 },
        [260] = { .offset = 0xabc, .size = 0x13 },
        [261] = { .offset = 0xac0, .size = 0x13 },
        [262] = { .offset = 0xac4, .size = 0x13 },
        [263] = { .offset = 0xac8, .size = 0x13 },
        [264] = { .offset = 0xacc, .size = 0x13 },
        [265] = { .offset = 0xad0, .size = 0x13 },
        [266] = { .offset = 0xaec, .size = 8 },
        [267] = { .offset = 0xaf0, .size = 0x24 },
        [268] = { .offset = 0xb00, .size = 9 },
        [269] = { .offset = 0x886, .size = 0x10 },
        [270] = { .offset = 0xb02, .size = 8 },
        [271] = { .offset = 0xb04, .size = 8 },
        [272] = { .offset = 0xb64, .size = 5 },
        [273] = { .offset = 0xb65, .size = 5 },
        [274] = { .offset = 0xb66, .size = 5 },
        [275] = { .offset = 0xb67, .size = 5 },
        [276] = { .offset = 0xb68, .size = 5 },
        [277] = { .offset = 0xb69, .size = 5 },
        [278] = { .offset = 0xb6a, .size = 5 },
        [279] = { .offset = 0xb6b, .size = 5 },
        [280] = { .offset = 0xb6c, .size = 5 },
        [281] = { .offset = 0xb6d, .size = 5 },
        [282] = { .offset = 0xb6e, .size = 5 },
        [283] = { .offset = 0xb6f, .size = 5 },
        [284] = { .offset = 0xb70, .size = 5 },
        [285] = { .offset = 0xb71, .size = 5 },
        [286] = { .offset = 0xb72, .size = 5 },
        [287] = { .offset = 0xb73, .size = 5 },
        [288] = { .offset = 0xb74, .size = 0x13 },
        [289] = { .offset = 0xb78, .size = 0x13 },
        [290] = { .offset = 0xb7c, .size = 0x13 },
        [291] = { .offset = 0xb80, .size = 0x13 },
        [292] = { .offset = 0xb84, .size = 0x13 },
        [293] = { .offset = 0xb88, .size = 0x13 },
        [294] = { .offset = 0xb8c, .size = 0x13 },
        [295] = { .offset = 0xb90, .size = 0x13 },
        [296] = { .offset = 0xb94, .size = 0x13 },
        [297] = { .offset = 0xb98, .size = 0x13 },
        [298] = { .offset = 0xb9c, .size = 0x13 },
        [299] = { .offset = 0xba0, .size = 0x13 },
        [300] = { .offset = 0xba4, .size = 0x13 },
        [301] = { .offset = 0xba8, .size = 0x13 },
        [305] = { .offset = 0xaf4, .size = 0xb },
        [306] = { .offset = 0xaf8, .size = 0x24 },
        [307] = { .offset = 0xafc, .size = 0x24 },
        [308] = { .offset = 0xbb2, .size = 9 },
        [309] = { .offset = 0xbb4, .size = 9 },
        [310] = { .offset = 0xbb6, .size = 9 },
        [311] = { .offset = 0xbb8, .size = 9 },
        [312] = { .offset = 0x11c0, .size = 9 },
        [313] = { .offset = 0xbba, .size = 9 },
        [314] = { .offset = 0xbbc, .size = 9 },
        [315] = { .offset = 0x11c4, .size = 9 },
        [316] = { .offset = 0x11c2, .size = 9 },
        [317] = { .offset = 0xbc0, .size = 9 },
        [318] = { .offset = 0xbc2, .size = 9 },
        [319] = { .offset = 0xbc4, .size = 8 },
        [320] = { .offset = 0xbc6, .size = 8 },
        [321] = { .offset = 0xbca, .size = 8 },
        [322] = { .offset = 0xbc8, .size = 8 },
        [323] = { .offset = 0xbcc, .size = 0x11 },
        [324] = { .offset = 0xbd0, .size = 0x13 },
        [325] = { .offset = 0xbd4, .size = 0x13 },
        [326] = { .offset = 0xbd8, .size = 0x13 },
        [327] = { .offset = 0xbdc, .size = 0x13 },
        [328] = { .offset = 0xbe0, .size = 0x13 },
        [329] = { .offset = 0xbe4, .size = 0x13 },
        [330] = { .offset = 0xbe8, .size = 0x13 },
        [331] = { .offset = 0xbec, .size = 0x13 },
        [332] = { .offset = 0xbf0, .size = 0x13 },
        [333] = { .offset = 0xbf4, .size = 0x13 },
        [334] = { .offset = 0xc18, .size = 8 },
        [335] = { .offset = 0xc1a, .size = 0xa },
        [337] = { .offset = 0xc44, .size = 8 },
        [338] = { .offset = 0xc46, .size = 8 },
        [339] = { .offset = 0x372, .size = 8 },
        [340] = { .offset = 0xe8c, .size = 0xb },
        [341] = { .offset = 0xe8e, .size = 8 },
        [342] = { .offset = 0xe90, .size = 9 },
        [343] = { .offset = 0xe92, .size = 7 },
        [344] = { .offset = 0xe94, .size = 0xb },
        [345] = { .offset = 0xe96, .size = 0xb },
        [346] = { .offset = 0xe98, .size = 0xb },
        [347] = { .offset = 0xec6, .size = 0x10 },
        [348] = { .offset = 0x11be, .size = 9 },
        [349] = { .offset = 0x11d0, .size = 0x16 },
        [350] = { .offset = 0x11ba, .size = 9 },
        [351] = { .offset = 0x334, .size = 0x14 },
        [352] = { .offset = 0xb18, .size = 0x21 },
        [354] = { .offset = 0x378, .size = 0x24 },
    },
};
FS98_IMAGE_END(panels_image)

const struct panels_rdata panels_rdata = {
    .k_0000 = 0x1.9000000000000p+6,
    .k_0008 = -0x1.0000000000000p+0,
    .k_0010 = 0x1.0000000000000p+0,
    .k_0018 = 0x1.0000000000000p+13,
    .k_0028 = 0x1.0000000000000p+0,
    .k_0030 = 0x1.ccccccccccccdp-1,
    .k_0038 = 0x1.999999999999ap-1,
    .k_0040 = 0x1.3333333333333p-1,
    .k_0048 = 0x1.0000000000000p-1,
    .k_0050 = 0x1.999999999999ap-2,
    .k_0058 = 0x1.3333333333333p-2,
    .k_0060 = 0x1.999999999999ap-3,
    .k_0068 = 0x1.999999999999ap-4,
    .k_0070 = 0x1.0000000000000p-8,
    .k_0078 = 0x1.09fbe76c8b439p-1,
    .k_0080 = 0x1.a3d70a3d70a3dp+1,
    .k_0088 = 0x1.0000000000000p-4,
    .k_0090 = 0x1.e3d1cc100e6afp-10,
    .k_0098 = 0x1.6800000000000p-24,
    .k_00a0 = 0x1.6800000000000p-8,
    .k_00a8 = 0x1.6800000000000p+8,
    .k_00b8 = -0x1.6800000000000p+8,
    .k_00c0 = -0x1.6800000000000p-8,
    .k_00c8 = -0x1.0000000000000p+15,
    .k_00d0 = -0x1.0000000000000p+0,
    .k_00d8 = 0x1.999999999999ap-4,
    .k_00e0 = 0x1.0000000000000p-7,
    .k_00e8 = 0x1.0000000000000p-16,
    .k_00f0 = 0x1.0000000000000p-23,
    .k_00f8 = 0x1.0000000000000p-6,
    .k_0100 = 0x1.a3f2800000000p+1,
    .k_0108 = 0x1.381d7d17b7b6dp-18,
    .k_0110 = -0x1.0000000000000p+16,
    .k_0118 = -0x1.0000000000000p-16,
    .f_0120 = {
        [1] = 0x1.0000000000000p+0f,
    },
    .k_0128 = -0x1.0000000000000p-1,
    .k_0130 = 0x1.0000000000000p+0,
    .k_0138 = 0x1.1df46a1fae712p-6,
    .k_0140 = -0x1.fae147ae147aep-1,
    .k_0148 = 0x1.fae147ae147aep-1,
    .k_0150 = -0x1.999999999999ap-5,
    .k_0158 = 0x1.0000000000000p+0,
    .k_0160 = 0x1.d208a5a912e31p-14,
    .k_0168 = 0x1.6c16c16c16c17p-1,
    .k_0170 = -0x1.0000000000000p-1,
    .k_0178 = 0x1.ca5ddb05cc3e8p+5,
    .k_0188 = -0x1.6800000000000p+8,
    .k_0198 = -0x1.0000000000000p-1,
    .export = {
        .timestamp = 0x33ea22c8,
        .name = 0xe1dc,
        .base = 1,
        .nfuncs = 2,
        .nnames = 2,
        .funcs = 0xe1c8,
        .names = 0xe1d0,
        .ordinals = 0xe1d8,
    },
    .funcs = {
        [0] = 0xf000,
        [1] = 0xf050,
    },
    .names = {
        [0] = 0xe1e7,
        [1] = 0xe1f3,
    },
    .ordinals = {
        [1] = 1,
    },
    .dll_name = "PANELS.DLL",
    .s_import_table = "ImportTable",
    .s_linkage = "Linkage",
};
FS98_IMAGE_END(panels_rdata)

__asm__(".globl _ImportTable\n\t.set _ImportTable, _panels_image + 0x0\n\t"
        ".globl _Linkage\n\t.set _Linkage, _panels_image + 0x50");

/* the code at a retail .text address, as ours */
static uint32_t routine(uint32_t a)
{
    switch (a) {
    case 0x10001020: return fs98_handle(panels_init);
    case 0x10001140: return fs98_handle(panels_deinit);
    case 0x100011b0: return fs98_handle(panels_aircraft);
    case 0x10009e60: return fs98_handle(panels_nop);
    case 0x100012e0: return fs98_handle(window_show);
    case 0x10001300: return fs98_handle(window_hide);
    case 0x10001320: return fs98_handle(windows_show_all);
    case 0x100013a0: return fs98_handle(windows_hide_all);
    case 0x10001420: return fs98_handle(windows_toggle);
    case 0x10001440: return fs98_handle(windows_options);
    case 0x10001510: return fs98_handle(windows_any_shown);
    case 0x10001950: return fs98_handle(PN_LEFT(element_failures_abi, element_failures));
    case 0x10001580: return fs98_handle(PN_LEFT(element_install_abi, element_install));
    case 0x10001610: return fs98_handle(FS98_KEPT(element_unmark_entry, element_unmark));
    case 0x10001630: return fs98_handle(PN_LEFT(element_op48_abi, element_op48));
    case 0x100016b0: return fs98_handle(PN_LEFT(element_op4c_abi, element_op4c));
    case 0x10001760: return fs98_handle(PN_LEFT(element_op50_abi, element_op50));
    case 0x10001b50: return fs98_handle(PN_LEFT(tree_op17e0_entry_abi, tree_op17e0_entry));
    case 0x10001860: return fs98_handle(PN_LEFT(element_op58_abi, element_op58));
    case 0x100018e0: return fs98_handle(element_op5c);
    case 0x10001970: return fs98_handle(PN_LEFT(tree_failures_abi, tree_failures));
    case 0x100019b0: return fs98_handle(PN_LEFT(tree_install_abi, tree_install));
    case 0x10001a30: return fs98_handle(tree_unmark_entry);
    case 0x10001a50: return fs98_handle(PN_LEFT(tree_op48_abi, tree_op48));
    case 0x10001a80: return fs98_handle(PN_LEFT(tree_op4c_abi, tree_op4c));
    case 0x10001ac0: return fs98_handle(PN_LEFT(tree_op50_abi, tree_op50));
    case 0x10001b10: return fs98_handle(PN_LEFT(tree_op17e0_abi, tree_op17e0));
    case 0x10001b60: return fs98_handle(PN_LEFT(tree_op58_abi, tree_op58));
    case 0x10001ba0: return fs98_handle(mouse_place);
    case 0x10001c40: return fs98_handle(mouse_add);
    case 0x10001c70: return fs98_handle(mouse_remove);
    case 0x10001c90: return fs98_handle(window_toggle);
    case 0x10001d20: return fs98_handle(post_command);
    case 0x10008830: return fs98_handle(named_add);
    case 0x100088b0: return fs98_handle(var_init);
    case 0x10008920: return fs98_handle(PN_LEFT(named_find_abi, named_find));
    case 0x10008980: return fs98_handle(var_lookup);
    case 0x10008ce0: return fs98_handle(named_remove);
    case 0x10008d70: return fs98_handle(named_clear);
    case 0x10008550: return fs98_handle(v_8550);
    case 0x100085b0: return fs98_handle(v_85b0);
    case 0x10008740: return fs98_handle(v_8740);
    case 0x100086a0: return fs98_handle(v_86a0);
    case 0x100086f0: return fs98_handle(v_86f0);
    case 0x10007b70: return fs98_handle(v_7b70);
    case 0x10007c70: return fs98_handle(v_7c70);
    case 0x10008790: return fs98_handle(v_8790);
    case 0x10007bf0: return fs98_handle(v_7bf0);
    case 0x10007cd0: return fs98_handle(v_7cd0);
    case 0x100087e0: return fs98_handle(v_87e0);
    case 0x10008620: return fs98_handle(v_8620);
    case 0x10008210: return fs98_handle(v_8210);
    case 0x10008270: return fs98_handle(v_8270);
    case 0x100082d0: return fs98_handle(v_82d0);
    case 0x10008340: return fs98_handle(v_8340);
    case 0x100083b0: return fs98_handle(v_83b0);
    case 0x10008410: return fs98_handle(v_8410);
    case 0x10008470: return fs98_handle(v_8470);
    case 0x100084e0: return fs98_handle(v_84e0);
    case 0x10007a50: return fs98_handle(v_7a50);
    case 0x10007d30: return fs98_handle(v_7d30);
    case 0x10007da0: return fs98_handle(v_7da0);
    case 0x100075a0: return fs98_handle(v_75a0);
    case 0x10007620: return fs98_handle(v_7620);
    case 0x10007670: return fs98_handle(v_7670);
    case 0x100076c0: return fs98_handle(v_76c0);
    case 0x10007700: return fs98_handle(v_7700);
    case 0x10007750: return fs98_handle(v_7750);
    case 0x100077a0: return fs98_handle(v_77a0);
    case 0x100077f0: return fs98_handle(v_77f0);
    case 0x100078c0: return fs98_handle(v_78c0);
    case 0x100079a0: return fs98_handle(v_79a0);
    case 0x10008130: return fs98_handle(v_8130);
    case 0x100081a0: return fs98_handle(v_81a0);
    case 0x10007420: return fs98_handle(v_7420);
    case 0x10007480: return fs98_handle(v_7480);
    case 0x100074e0: return fs98_handle(v_74e0);
    case 0x10007540: return fs98_handle(v_7540);
    case 0x10007e00: return fs98_handle(v_7e00);
    case 0x10007ec0: return fs98_handle(v_7ec0);
    case 0x10007f80: return fs98_handle(v_7f80);
    case 0x10008070: return fs98_handle(v_8070);
    case 0x10007ff0: return fs98_handle(v_7ff0);
    default:
        return 0;
    }
}

/* .data's pointers: the Linkage's and the variables' functions to ours, the
 * links to GLOBAL to the ImportTable's (which the host fills in) */
static void panels_install(void)
{
    static const struct { uint16_t at, to; } code[] = {
#define C(at, to) { at, to },
#define L(at)
#include "panels_pointers.inc"
#undef C
#undef L
    };
    static const uint16_t link[] = {
#define C(at, to)
#define L(at) at,
#include "panels_pointers.inc"
#undef C
#undef L
    };
    uint32_t i;

    for (i = 0; i < sizeof code / sizeof code[0]; i++)
        M32(D + code[i].at) = routine(0x10001000u + code[i].to);
    for (i = 0; i < sizeof link / sizeof link[0]; i++)
        M32(D + link[i]) = DA(0x1000f00c);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        panels_install();
    }
    return TRUE;
}

#ifdef PANELS_UNIT
/* the image routines, for tools/difftest/panelsdiff.c's unit mode (make
 * panelsunit); in the order of its table */
void *const panels_unit[] = {
    scale_24, scale_8, smooth_8, smooth_24, shrink_24, shrink_8, shrink_8_to_8,
    shrink_8_to_8_plain, surface_from_bitmap, to_8, to_8_host, to_555, to_565, light_24,
    light_32, mask_make, copy_8, surface_convert, clip, edges_24, blit, compose, dib_new,
    surface_over, surface_over_free, bitmap_size, bitmap_load, bounds_build,
    panel_rebuild, e_ae40,      /* 28, 29: the directed divide fixtures' entries (Story 1.10b2) */
};
const uint32_t panels_unit_n = sizeof panels_unit / sizeof panels_unit[0];
#endif
