/* Extension DLLs, AfxMessageBox and the deletion of a module's thread values (Story 2.4b, docs/modules/mfc42.md). */
#ifndef FS98MFC_EXTENSION_H
#define FS98MFC_EXTENSION_H

#include <stdint.h>
#include "fs98/abi.h"

fs98_addr fs98mfc_266_class_init(fs98_addr self, fs98_addr record);
fs98_addr fs98mfc_342_dll_library(fs98_addr self, fs98_addr extension, uint32_t is_system);
int fs98mfc_1182_init_extension(fs98_addr extension, fs98_addr module);
int fs98mfc_1200_message_box(fs98_addr text, uint32_t type, uint32_t help);
void fs98mfc_1253_term_extension(fs98_addr extension, uint32_t all);
void fs98mfc_655_dll_library_destroy(fs98_addr self);
fs98_addr fs98mfc_delete_dll_library(fs98_addr self, uint32_t flags);                 /* 5f413e69 */
int fs98mfc_5589_list_remove(fs98_addr list, fs98_addr item);
void fs98mfc_2427_delete_record_values(fs98_addr self, fs98_addr record, fs98_addr module);
void fs98mfc_2428_delete_values(fs98_addr self, fs98_addr module, uint32_t all);
void fs98mfc_1254_delete_module_values(fs98_addr module, uint32_t all);
void fs98mfc_1235_clear_message_cache(void);
void fs98mfc_1183_own_slots(fs98_addr module);
void fs98mfc_1637_assign_module(fs98_addr self, fs98_addr module);

#endif
