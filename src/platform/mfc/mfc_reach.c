#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include "mfc_reach.h"

#ifdef FS98MFC_COUNT
static HANDLE s_file = INVALID_HANDLE_VALUE;

static void write_line(const char *line, uint32_t length)
{
    DWORD written;

    if (!WriteFile(s_file, line, length, &written, NULL) || written != length)
        FatalAppExitA(0, "MFC42: writing the FS98MFC_REACH file failed");
}

void fs98mfc_reach_open(void)
{
    static const char header[] = "fs98mfc reach: ordinals at their first call\n";
    char path[MAX_PATH];
    DWORD length = GetEnvironmentVariableA("FS98MFC_REACH", path, sizeof path);

    if (!length)
        return;
    if (length >= sizeof path || (s_file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW, 0, NULL)) == INVALID_HANDLE_VALUE)
        FatalAppExitA(0, "MFC42: FS98MFC_REACH does not name a new file");
    write_line(header, sizeof header - 1);
}

void fs98mfc_reach_line(uint32_t ordinal)
{
    char line[12];
    uint32_t at = sizeof line, error;

    if (s_file == INVALID_HANDLE_VALUE)
        return;
    error = GetLastError();
    line[--at] = '\n';
    do
        line[--at] = '0' + ordinal % 10;
    while ((ordinal /= 10) != 0);
    write_line(line + at, sizeof line - at);
    SetLastError(error);
}
#endif
