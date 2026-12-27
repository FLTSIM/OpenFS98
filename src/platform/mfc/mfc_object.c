/* CObject as the CD's mfc42.dll has it (Story 2.3b, docs/modules/mfc42.md); addresses are its own. The vtables and class records
 * are the CD's (mfc_private.h): there is one record for each class. */
#include <stddef.h>
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "mfc_memory.h"
#include "mfc_object.h"
#include "mfc_private.h"

typedef fs98_addr __attribute__((thiscall)) object_class_fn(fs98_addr self);     /* vtable slot 0 */
typedef fs98_addr base_class_fn(void);

int fs98mfc_4045_is_derived_from(fs98_addr record, fs98_addr base)    /* 5f40297a */
{
    while (record) {
        if (record == base)
            return 1;
        record = fs98_call(M32(record + offsetof(struct fs98mfc_runtime_class, base_class)), base_class_fn)();
    }
    return 0;
}

fs98_addr fs98mfc_bde4_no_base(void)    /* 5f40bde4: CObject's record's base */
{
    return 0;
}

fs98_addr fs98mfc_219d7_delete_object(fs98_addr self, uint32_t flags)    /* 5f4219d7 */
{
    M32(self) = fs98mfc_cd + FS98MFC_PRIVATE_object_vtable;
    if (flags & 1)
        fs98mfc_825_delete(self);
    return self;
}

void fs98mfc_1635_assert_valid(void)    /* 5f4219f9: empty in a release build */
{
}

void fs98mfc_2596_dump(uint32_t context)    /* 5f4219fa: empty too */
{
    (void)context;
}

void fs98mfc_827_operator_delete(fs98_addr block)    /* 5f421a51 */
{
    fs98mfc_825_delete(block);
}

void fs98mfc_714_object_destroy(fs98_addr self)    /* 5f48f1d2 */
{
    M32(self) = fs98mfc_cd + FS98MFC_PRIVATE_object_vtable;
}

fs98_addr fs98mfc_3663_get_runtime_class(void)    /* 5f45ef39 */
{
    return fs98mfc_cd + FS98MFC_PRIVATE_object_class;
}

int fs98mfc_4083_is_kind_of(fs98_addr self, fs98_addr record)    /* 5f402968 */
{
    return fs98mfc_4045_is_derived_from(fs98_call(M32(M32(self)), object_class_fn)(self), record);
}
