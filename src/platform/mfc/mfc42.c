/* MFC42.DLL of ours: the finished slices' ordinals are functions of ours (mfc_exports.c), the rest are PE forwards to the CD's own
 * DLL (mfc42.def). It has no MFC state of its own. */
#include <stdint.h>
#include "fs98/retail_abi.h"
#ifdef FS98_RETAIL_ABI
#include "mfc_private.h"
#endif
#ifdef FS98MFC_COUNT
#include "mfc_reach.h"
#endif

__declspec(dllimport) void *__stdcall fs98_mfc42cd_anchor(void);   /* #1168 */

/* the static import is the point: it starts the CD's DLL before ours and stops it after */
void *(__stdcall *volatile fs98_mfc42cd_keep)(void);

int __stdcall DllMain(void *instance, uint32_t reason, void *reserved)
{
    (void)instance;
    (void)reserved;
    if (reason == 1) {
        fs98_mfc42cd_keep = fs98_mfc42cd_anchor;
#ifdef FS98_RETAIL_ABI
        if (!fs98mfc_private_load())
            return 0;
#endif
#ifdef FS98MFC_COUNT
        fs98mfc_reach_open();
#endif
    }
    return 1;
}
