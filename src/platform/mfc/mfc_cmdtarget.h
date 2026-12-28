/* CCmdTarget, its command dispatch and its slot bodies (Story 2.4b, docs/modules/mfc42.md). */
#ifndef FS98MFC_CMDTARGET_H
#define FS98MFC_CMDTARGET_H

#include <stdint.h>
#include "fs98/abi.h"

fs98_addr fs98mfc_290_cmd_target(fs98_addr self);
void fs98mfc_614_cmd_target_destroy(fs98_addr self);
fs98_addr fs98mfc_delete_cmd_target(fs98_addr self, uint32_t flags);             /* 5f48dc31 */
fs98_addr fs98mfc_1145_find_entry(fs98_addr entries, uint32_t message, uint32_t code, uint32_t id);
uint32_t fs98mfc_4037f3_dispatch(fs98_addr target, uint32_t id, uint32_t code, fs98_addr handler, fs98_addr extra, uint32_t signature,
                                 fs98_addr info);
uint32_t fs98mfc_4424_on_cmd_msg(fs98_addr self, uint32_t id, uint32_t code, fs98_addr extra, fs98_addr info);
void fs98mfc_4622_on_final_release(fs98_addr self);
void fs98mfc_6309_release_cache(fs98_addr self);
fs98_addr fs98mfc_2237_new_wnd(void);

/* the slot bodies: a map or class record of the CD copy's, or a constant */
fs98_addr fs98mfc_2976_connection_map(void);
fs98_addr fs98mfc_2985_command_map(void);
fs98_addr fs98mfc_3081_dispatch_map(void);
fs98_addr fs98mfc_3136_event_sink_map(void);
fs98_addr fs98mfc_3262_interface_map(void);
fs98_addr fs98mfc_3353_empty_map(void);
fs98_addr fs98mfc_3609_dll_library_class(void);
fs98_addr fs98mfc_cmd_target_class(void);   /* #3579, 5f40bdd8, 5f4784b7 */
fs98_addr fs98mfc_base_class(void);         /* 5f40bdde, 5f473fbd, 5f474024: CObject's record */
uint32_t fs98mfc_zero(void);                /* #2982 #3079 #3147 #3259 #3825 #3831 #3954 and five without an ordinal */
uint32_t fs98mfc_one(void);                 /* #4080, #4465 */
uint32_t fs98mfc_3830_get_type_lib(void);

#endif
