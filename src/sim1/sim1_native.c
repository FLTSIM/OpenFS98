/* The native SIM1.sim: src/sim1/sim1_small.c (every routine, decompiled and verified against
 * retail by tools/difftest/sim1rdiff.c) over retail's own data.
 *
 * The image is retail's .data (0x22016000, 0x43f8 bytes): the ImportTable the host fills (11
 * module links), the Linkage it calls (+0x58) and the state, from retail's bytes
 * (bin/sim1-native/sim1_data.inc, tools/gen_sim1_native.py); retail's relocations put pointers
 * only in the Linkage, which is written here. sim1_base is placed so that sim1_base + rva lands
 * in a copy of retail's .rdata (0x22015000, 0x759 bytes, no pointers), where RF64 reads the
 * constants. Retail's MSVCRT imports (_CIpow, _CIacos, _CIasin; _ftol is sim1_ftol) are
 * found at attach, as retail's import table has them.
 *
 * In the retail build the six services, init, deinit and the situation callback go through
 * adapters that leave retail's ecx and edx as well (below, and at the end of sim1_small.c);
 * native builds bind the C functions themselves. */
#include <windows.h>
#include "fs98/image_end.h"
#include <stdint.h>
#include <stddef.h>
#include "sim1_internal.h"
#include "sim1_routines.h"

#define SIM1_DATA_SIZE 0x43f8u
#define SIM1_RDATA_RVA 0x15000u
#define SIM1_RDATA_SIZE 0x759u

struct sim1_native_image {
    uint32_t imports[22];                 /* (module id, link) pairs; the host fills the links */
    uintptr_t linkage[15];
    uint8_t data[SIM1_DATA_SIZE - 0x94];
};

#if defined(FS98_RETAIL_ABI)
void sim1_linkage_descriptor(void), sim1_linkage_word(void), sim1_linkage_scaled(void);
void sim1_linkage_vector(void), sim1_linkage_reset(void), sim1_linkage_wind(void);
#else
#define sim1_linkage_init sim1_init_core
#define sim1_linkage_deinit sim1_deinit_core
#define sim1_linkage_situation sim1_situation_message
#define sim1_linkage_descriptor sim1_service_descriptor
#define sim1_linkage_word sim1_service_word
#define sim1_linkage_scaled sim1_service_scaled
#define sim1_linkage_vector sim1_service_vector
#define sim1_linkage_reset sim1_service_reset
#define sim1_linkage_wind sim1_service_wind
#endif

struct sim1_native_image sim1_native_image __attribute__((aligned(16))) = {
    {1, 0, 2, 0, 23, 0, 4, 0, 16, 0, 3, 0, 32, 0, 39, 0, 20, 0, 10, 0, 0, 0},
    {25, (uintptr_t)sim1_linkage_init, (uintptr_t)sim1_linkage_deinit, 0, 0, 0,
     (uintptr_t)sim1_linkage_descriptor, (uintptr_t)sim1_aircraft_setup,
     (uintptr_t)((uint8_t *)&sim1_native_image + 0x1150),
     (uintptr_t)((uint8_t *)&sim1_native_image + 0x1158),
     (uintptr_t)sim1_linkage_word, (uintptr_t)sim1_linkage_scaled, (uintptr_t)sim1_linkage_vector,
     (uintptr_t)sim1_linkage_reset, (uintptr_t)sim1_linkage_wind},
    {
#include "sim1_data.inc"
    }
};

typedef char sim1_native_layout_check[(sizeof(struct sim1_native_image) == SIM1_DATA_SIZE &&
                                       offsetof(struct sim1_native_image, linkage) == 0x58 &&
                                       offsetof(struct sim1_native_image, data) == 0x94) ? 1 : -1];

__asm__(".globl _ImportTable\n.set _ImportTable, _sim1_native_image\n"
        ".globl _Linkage\n.set _Linkage, _sim1_native_image + 0x58\n");

static const uint8_t sim1_rdata[SIM1_RDATA_SIZE] = {
#include "sim1_rdata.inc"
};

uint8_t *sim1_data = (uint8_t *)&sim1_native_image;
uint8_t *sim1_base = (uint8_t *)sim1_rdata - SIM1_RDATA_RVA;
void *sim1_crt_cipow, *sim1_crt_ciacos, *sim1_crt_ciasin;
uint32_t sim1_callbacks[3] = {(uint32_t)(uintptr_t)sim1_chain_tick, (uint32_t)(uintptr_t)sim1_engines_frame,
                              (uint32_t)(uintptr_t)sim1_linkage_situation};

#if defined(FS98_RETAIL_ABI)
/* The services' exits, every register as retail's: +0x18 and +0x38 keep them all (+0x38's result is
 * in st0), +0x28 sets only ax; +0x2c returns 0 with its pointer in ecx, +0x30 with its second in ecx
 * and its third in edx; +0x34 sets only eax. */
#define KEEP "    pushl %eax\n    pushl %ecx\n    pushl %edx\n"
#define BACK "    popl %edx\n    popl %ecx\n    popl %eax\n"
__asm__(".text\n"
        "_sim1_linkage_descriptor:\n" KEEP
        "    pushl 16(%esp)\n"
        "    call _sim1_service_descriptor@4\n" BACK
        "    ret $4\n"
        "_sim1_linkage_word:\n" KEEP
        "    pushl 16(%esp)\n"
        "    call _sim1_service_word@4\n"
        "    movw %ax, 8(%esp)\n" BACK
        "    ret $4\n"
        "_sim1_linkage_scaled:\n"
        "    pushl %edx\n"
        "    pushl 8(%esp)\n"
        "    call _sim1_service_scaled@4\n"
        "    popl %edx\n"
        "    movl 4(%esp), %ecx\n"
        "    ret $4\n"
        "_sim1_linkage_vector:\n"
        "    pushl 12(%esp)\n"
        "    pushl 12(%esp)\n"
        "    pushl 12(%esp)\n"
        "    call _sim1_service_vector@12\n"
        "    movl 8(%esp), %ecx\n"
        "    movl 12(%esp), %edx\n"
        "    ret $12\n"
        "_sim1_linkage_reset:\n"
        "    pushl %ecx\n"
        "    pushl %edx\n"
        "    pushl 12(%esp)\n"
        "    call _sim1_service_reset@4\n"
        "    popl %edx\n"
        "    popl %ecx\n"
        "    ret $4\n"
        "_sim1_linkage_wind:\n" KEEP
        "    call _sim1_service_wind\n" BACK
        "    ret\n");
#endif

/* retail's entry (0x22001000): on attach, DisableThreadLibraryCalls; always TRUE */
BOOL WINAPI sim1_native_entry(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    FS98_IMAGE_END_IN(sim1_native_image);  /* not FS98_IMAGE_END: a helper function would add an FDE to this TU's .eh_frame */
    FS98_IMAGE_END_IN(sim1_rdata);  /* the owner of rdata=0x15000 (tools/data_images.txt) */
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        HMODULE msvcrt = LoadLibraryA("msvcrt.dll");
        if (!msvcrt) return FALSE;
        sim1_crt_cipow = (void *)GetProcAddress(msvcrt, "_CIpow");
        sim1_crt_ciacos = (void *)GetProcAddress(msvcrt, "_CIacos");
        sim1_crt_ciasin = (void *)GetProcAddress(msvcrt, "_CIasin");
        if (!sim1_crt_cipow || !sim1_crt_ciacos || !sim1_crt_ciasin) return FALSE;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
