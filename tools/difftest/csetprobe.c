/* csetprobe: cleanup 6e8 (spec-cleanup-6e8-cset-install-proof.md).
 * Load a module DLL under Wine, let DllMain(DLL_PROCESS_ATTACH) run, print the module's base and dump the
 * image window to a file, then exit without FreeLibrary: the window is what the attach code left there.
 * Built by tools/check_cset_install.py with i686-w64-mingw32-gcc -O1 (no CMake target).
 * Usage: csetprobe.exe <dll> <rva> <len> <outfile>.  Exit 0 on success, 2 on a load or write failure
 * (printing `load failed <GetLastError()>` when the module itself did not load). */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    HMODULE h;
    FILE *f;
    uintptr_t rva, len;
    char *end;

    if (argc != 5) {
        fprintf(stderr, "usage: csetprobe.exe <dll> <rva> <len> <outfile>\n");
        return 2;
    }
    rva = (uintptr_t)strtoul(argv[2], &end, 0);
    len = (uintptr_t)strtoul(argv[3], &end, 0);
    h = LoadLibraryA(argv[1]);
    if (!h) {
        printf("load failed %lu\n", (unsigned long)GetLastError());
        return 2;
    }
    printf("base 0x%08lx\n", (unsigned long)(uintptr_t)h);
    fflush(stdout);
    f = fopen(argv[4], "wb");
    if (!f) {
        printf("outfile failed %lu\n", (unsigned long)GetLastError());
        return 2;
    }
    /* the handle's pointer arithmetic is scaled (HMODULE is not void*); go through uintptr_t */
    if (fwrite((const char *)((uintptr_t)h + rva), 1, len, f) != len) {
        printf("write failed\n");
        fclose(f);
        return 2;
    }
    fclose(f);
    return 0;  /* no FreeLibrary: the image stays as DllMain left it */
}