/* MFC42.DLL of ours: its exports are forwards to the CD's DLL (mfc42.def), so it has no MFC state of its own. */
#include <stdint.h>

__declspec(dllimport) void *__stdcall fs98_mfc42cd_anchor(void);   /* #1168 */

/* the static import is the point: it starts the CD's DLL before ours and stops it after */
void *(__stdcall *volatile fs98_mfc42cd_keep)(void);

int __stdcall DllMain(void *instance, uint32_t reason, void *reserved)
{
    (void)instance;
    (void)reserved;
    if (reason == 1)
        fs98_mfc42cd_keep = fs98_mfc42cd_anchor;
    return 1;
}
