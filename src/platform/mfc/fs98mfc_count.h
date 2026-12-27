/* The count of calls into each replaced ordinal, for tools/difftest/mfcdiff.c. The export adapter of an ordinal starts with
 * MFC_ENTRY(ordinal), which is nothing except in a test build (-DFS98MFC_COUNT). Such a build exports two tables besides:
 * fs98mfc_calls, indexed by ordinal, and fs98mfc_replaced, the ordinals the DLL says are its own, 0 at the end. */
#ifndef FS98MFC_COUNT_H
#define FS98MFC_COUNT_H

#include <stdint.h>

#define FS98MFC_ORDINALS 7000           /* above every ordinal of the CD's DLL */
#define FS98MFC_EXPORT_CALLS 7000
#define FS98MFC_EXPORT_REPLACED 7001
#define FS98MFC_EXPORT_INTERNALS 7003      /* 7002 is tools/mfc_breaks.py's */
struct fs98mfc_internal { uint32_t ordinal; void *function; };    /* an internal without an ordinal has its offset in the CD's DLL */     /* the internals' table, {0, 0} at the end; called as the CD's are */

#ifdef FS98MFC_COUNT
extern uint32_t fs98mfc_calls[FS98MFC_ORDINALS];
extern const uint16_t fs98mfc_replaced[];
extern const struct fs98mfc_internal fs98mfc_internals[];
#define MFC_ENTRY(ordinal) ((void)fs98mfc_calls[ordinal]++)
#else
#define MFC_ENTRY(ordinal) ((void)0)
#endif

#endif
