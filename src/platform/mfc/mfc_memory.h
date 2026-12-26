/* #823 operator new, #825 operator delete, #1187 AfxIsValidAddress, #4317 CRect::NormalizeRect (Story 2.3a). */
#ifndef FS98MFC_MEMORY_H
#define FS98MFC_MEMORY_H

#include <stdint.h>
#include "fs98/abi.h"

fs98_addr fs98mfc_823_new(uint32_t size);
void fs98mfc_825_delete(fs98_addr block);
int fs98mfc_1187_is_valid_address(fs98_addr address, uint32_t size, int writable);
void fs98mfc_4317_normalize_rect(fs98_addr self);

#endif
