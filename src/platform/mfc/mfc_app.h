/* CWinApp and CWinThread, AfxWinInit, AfxWinMain, AfxWinTerm and the message-filter hook (Story 2.4c, docs/modules/mfc42.md).
 * `self` is the object's address. A function without an ordinal is named by its offset in the CD's DLL. */
#ifndef FS98MFC_APP_H
#define FS98MFC_APP_H

#include <stdint.h>
#include "fs98/abi.h"

/* ordinals */
fs98_addr fs98mfc_561_win_app(fs98_addr self, fs98_addr name);
void fs98mfc_815_win_app_destroy(fs98_addr self);
void fs98mfc_1089_add_recent_file(fs98_addr self, fs98_addr path);
int fs98mfc_1576_win_main(fs98_addr instance, fs98_addr previous, fs98_addr command_line, int32_t show);
void fs98mfc_2396_thread_delete(fs98_addr self);
void fs98mfc_2554_wait_cursor(fs98_addr self, int32_t change);
uint32_t fs98mfc_2725_exit_instance(fs98_addr self);
fs98_addr fs98mfc_3346_get_main_window(fs98_addr self);
fs98_addr fs98mfc_3738_app_class(void);
int fs98mfc_3922_init_application(fs98_addr self);
uint32_t fs98mfc_4486_dde_command(fs98_addr self, fs98_addr command);
uint32_t fs98mfc_5199_open_document(fs98_addr self, fs98_addr name);
uint32_t fs98mfc_5731_save_all(fs98_addr self);
void fs98mfc_6375_win_help(fs98_addr self, uint32_t data, uint32_t command);

/* internals */
fs98_addr fs98mfc_1175_current_thread(void);
fs98_addr fs98mfc_4029fb_main_window(void);
int32_t __stdcall fs98mfc_402eb2_message_filter(int32_t code, uint32_t wparam, fs98_addr message);
int fs98mfc_1160_file_title(fs98_addr path, fs98_addr title, int32_t room);
fs98_addr fs98mfc_3761_section_key(fs98_addr self, fs98_addr section);
fs98_addr fs98mfc_2890_registry_key(fs98_addr self);
fs98_addr fs98mfc_565_win_thread(fs98_addr self);
void fs98mfc_2020_thread_init(fs98_addr self);
int fs98mfc_1575_win_init(fs98_addr instance, fs98_addr previous, fs98_addr command_line, int32_t show);
void fs98mfc_5923_set_handles(fs98_addr self);
void fs98mfc_1184_install_filter(void);
fs98_addr fs98mfc_2191_create_filter_state(void);
fs98_addr fs98mfc_2201_create_filter_data(void);
int fs98mfc_1152_full_path(fs98_addr out, fs98_addr path);
void fs98mfc_1174_root(fs98_addr path, fs98_addr root);
void fs98mfc_817_thread_destroy(fs98_addr self);
void fs98mfc_586_filter_data_destroy(fs98_addr self);
void fs98mfc_5750_save_profile(fs98_addr self);
void fs98mfc_1577_win_term(void);
void fs98mfc_585_filter_state_destroy(fs98_addr self);
uint32_t fs98mfc_1178_global_free(fs98_addr handle);
int fs98mfc_6402_write_profile_int(fs98_addr self, fs98_addr section, fs98_addr entry, uint32_t value);
int fs98mfc_2442_delete_temporary(fs98_addr self);
uint32_t fs98mfc_3953_one(void);
fs98_addr fs98mfc_delete_filter_data(fs98_addr self, uint32_t flags);        /* 5f413b24 */
fs98_addr fs98mfc_delete_filter_state(fs98_addr self, uint32_t flags);       /* 5f4141e5 */
fs98_addr fs98mfc_delete_win_thread(fs98_addr self, uint32_t flags);         /* 5f4184ee */
fs98_addr fs98mfc_delete_win_app(fs98_addr self, uint32_t flags);            /* 5f47571f */

#endif
