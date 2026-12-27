/* CObject, CObArray, CUIntArray and CException (Story 2.3b): the ordinals and the internal functions under them. `self` is the
 * object's address. A function without an ordinal is named by its offset in the CD's DLL. */
#ifndef FS98MFC_OBJECT_H
#define FS98MFC_OBJECT_H

#include <stdint.h>
#include "fs98/abi.h"

/* CObject: mfc_object.c */
int fs98mfc_4045_is_derived_from(fs98_addr record, fs98_addr base);
fs98_addr fs98mfc_bde4_no_base(void);
fs98_addr fs98mfc_219d7_delete_object(fs98_addr self, uint32_t flags);
void fs98mfc_1635_assert_valid(void);
void fs98mfc_2596_dump(uint32_t context);
void fs98mfc_827_operator_delete(fs98_addr block);
void fs98mfc_714_object_destroy(fs98_addr self);
fs98_addr fs98mfc_3663_get_runtime_class(void);
int fs98mfc_4083_is_kind_of(fs98_addr self, fs98_addr record);

/* CException: mfc_exception.c */
fs98_addr fs98mfc_350_exception(fs98_addr self);
void fs98mfc_664_exception_destroy(fs98_addr self);
fs98_addr fs98mfc_219fd_delete_exception(fs98_addr self, uint32_t flags);
int fs98mfc_3126_get_error_message(fs98_addr text, uint32_t room, fs98_addr help);
fs98_addr fs98mfc_73d21_exception_base(void);
fs98_addr fs98mfc_3613_exception_class(void);
int fs98mfc_1199_message_box(uint32_t id, uint32_t type, uint32_t help);
int fs98mfc_5651_report_error(fs98_addr self, uint32_t type, uint32_t message);

/* the arrays: mfc_array.c */
fs98_addr fs98mfc_414_obarray(fs98_addr self);
fs98_addr fs98mfc_559_uintarray(fs98_addr self);
void fs98mfc_713_obarray_destroy(fs98_addr self);
void fs98mfc_812_uintarray_destroy(fs98_addr self);
void fs98mfc_5859_obarray_set_at_grow(fs98_addr self, int32_t index, uint32_t element);
void fs98mfc_5862_uintarray_set_at_grow(fs98_addr self, int32_t index, uint32_t element);
void fs98mfc_6141_obarray_set_size(fs98_addr self, int32_t size, int32_t grow);
void fs98mfc_6144_uintarray_set_size(fs98_addr self, int32_t size, int32_t grow);
fs98_addr fs98mfc_2225_create_obarray(void);
fs98_addr fs98mfc_73e7d_obarray_base(void);
fs98_addr fs98mfc_3662_obarray_class(void);
fs98_addr fs98mfc_73efd_uintarray_base(void);
fs98_addr fs98mfc_3735_uintarray_class(void);
fs98_addr fs98mfc_8e0e7_delete_obarray(fs98_addr self, uint32_t flags);
fs98_addr fs98mfc_8e4b0_delete_uintarray(fs98_addr self, uint32_t flags);

#endif
