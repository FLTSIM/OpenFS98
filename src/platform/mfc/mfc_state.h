/* The CD's module, thread and module-thread states and the collections they hold (Story 2.4a, docs/modules/mfc42.md). */
#ifndef FS98MFC_STATE_H
#define FS98MFC_STATE_H

#include <stdint.h>
#include "fs98/abi.h"

fs98_addr fs98mfc_1168_module_state(void);
fs98_addr fs98mfc_1169_module_thread_state(void);
fs98_addr fs98mfc_1176_thread_state(void);
fs98_addr fs98mfc_1243_set_module_state(fs98_addr state);
void fs98mfc_599_restore_module_state(fs98_addr kept);
fs98_addr fs98mfc_1244_set_new_handler(fs98_addr handler);
fs98_addr fs98mfc_2202_create_thread_state(void);
fs98_addr fs98mfc_2204_create_module_thread_state(void);
fs98_addr fs98mfc_2188_create_module_state(void);
fs98_addr fs98mfc_262_thread_state(fs98_addr self);
fs98_addr fs98mfc_271_module_thread_state(fs98_addr self);
fs98_addr fs98mfc_269_module_state(fs98_addr self, uint32_t is_dll, fs98_addr window_procedure, uint32_t version);
fs98_addr fs98mfc_270_base_module_state(fs98_addr self, uint32_t is_dll, fs98_addr window_procedure, uint32_t version, uint32_t late);
void fs98mfc_595_thread_state_destroy(fs98_addr self);
void fs98mfc_600_module_state_destroy(fs98_addr self);
void fs98mfc_601_module_thread_state_destroy(fs98_addr self);
void fs98mfc_413b9c_no_track_destroy(fs98_addr self);
fs98_addr fs98mfc_394_map(fs98_addr self, uint32_t block_size);
fs98_addr fs98mfc_501_list(fs98_addr self, uint32_t block_size);
void fs98mfc_2841_free_chain(fs98_addr block);
void fs98mfc_5590_map_remove_all(fs98_addr self);
void fs98mfc_3435_map_next(fs98_addr self, fs98_addr position, fs98_addr key, fs98_addr value);
void fs98mfc_2420_delete_temporaries(fs98_addr self);
void fs98mfc_413ae3_handle_map_destroy(fs98_addr self);
void fs98mfc_696_map_destroy(fs98_addr self);
void fs98mfc_773_list_destroy(fs98_addr self);
void fs98mfc_5600_list_remove_all(fs98_addr self);
void fs98mfc_2851_list_free_node(fs98_addr self, fs98_addr node);
fs98_addr fs98mfc_5621_list_remove_head(fs98_addr self);
fs98_addr fs98mfc_3643_map_class(void);
fs98_addr fs98mfc_3702_list_class(void);
int fs98mfc_1201_new_handler(uint32_t size);
fs98_addr fs98mfc_delete_thread_data(fs98_addr self, uint32_t flags);            /* 5f413b81 */
fs98_addr fs98mfc_delete_no_track(fs98_addr self, uint32_t flags);               /* 5f421cce */
fs98_addr fs98mfc_delete_thread_state(fs98_addr self, uint32_t flags);           /* 5f413924 */
fs98_addr fs98mfc_delete_module_thread_state(fs98_addr self, uint32_t flags);    /* 5f4139c3 */
fs98_addr fs98mfc_delete_module_state(fs98_addr self, uint32_t flags);           /* 5f4143c1 */
fs98_addr fs98mfc_delete_base_module_state(fs98_addr self, uint32_t flags);      /* 5f474165 */
fs98_addr fs98mfc_delete_list(fs98_addr self, uint32_t flags);                   /* 5f417349 */
fs98_addr fs98mfc_delete_map(fs98_addr self, uint32_t flags);                    /* 5f48decb */

#endif
