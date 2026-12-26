/* The count build's reach file (Story 2.3a): with FS98MFC_REACH set to a new file's path, a header line at load and the ordinal
 * at each first call. Without it, nothing is written. */
#ifndef FS98MFC_REACH_H
#define FS98MFC_REACH_H

#include <stdint.h>

void fs98mfc_reach_open(void);
void fs98mfc_reach_line(uint32_t ordinal);

#endif
