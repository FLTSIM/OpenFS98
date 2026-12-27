/* CException and the message box under ReportError, as the CD's mfc42.dll has them (Story 2.3b, docs/modules/mfc42.md); addresses
 * are its own. #1200 (AfxMessageBox, Story 2.4a) and the application object are the CD copy's. */
#include <stddef.h>
#include <stdint.h>
#include "fs98/abi.h"
#include "fs98/arena.h"
#include "mfc_cstring.h"
#include "mfc_memory.h"
#include "mfc_object.h"
#include "mfc_private.h"
#ifdef FS98_RETAIL_ABI
#include "../../world/world_unwind.h"
#endif

#define DEFAULT_MESSAGE 0xf020          /* the string #5651 shows when it is given none */

typedef int __attribute__((thiscall)) error_message_fn(fs98_addr self, fs98_addr text, uint32_t room, fs98_addr help);
typedef int __attribute__((thiscall)) message_box_fn(fs98_addr self, fs98_addr text, uint32_t type, uint32_t help);

extern __declspec(dllimport) fs98_addr __stdcall fs98_mfc42cd_anchor(void);   /* #1168, AfxGetModuleState */
extern __declspec(dllimport) int __stdcall fs98_mfc42cd_1200(fs98_addr text, uint32_t type, uint32_t help);   /* AfxMessageBox */

fs98_addr fs98mfc_350_exception(fs98_addr self)    /* 5f4154f0: the dword at +4 is MFC's m_bAutoDelete */
{
    M32(self) = fs98mfc_cd + FS98MFC_PRIVATE_exception_vtable;
    M32(self + 4) = 1;
    return self;
}

void fs98mfc_664_exception_destroy(fs98_addr self)    /* 5f48f186 */
{
    M32(self) = fs98mfc_cd + FS98MFC_PRIVATE_object_vtable;
}

fs98_addr fs98mfc_219fd_delete_exception(fs98_addr self, uint32_t flags)    /* 5f4219fd */
{
    fs98mfc_664_exception_destroy(self);
    if (flags & 1)
        fs98mfc_825_delete(self);
    return self;
}

int fs98mfc_3126_get_error_message(fs98_addr text, uint32_t room, fs98_addr help)    /* 5f45ef64 */
{
    if (help)
        M32(help) = 0;
    if (room && text)
        M8(text) = 0;
    return 0;
}

fs98_addr fs98mfc_73d21_exception_base(void)    /* 5f473d21 */
{
    return fs98mfc_cd + FS98MFC_PRIVATE_object_class;
}

fs98_addr fs98mfc_3613_exception_class(void)    /* 5f473d27 */
{
    return fs98mfc_cd + FS98MFC_PRIVATE_exception_class;
}

/* 5f46aaae, funclet 5f491387. The loaded text is a string of its own while the application shows it, so it has a cleanup, as
 * #2817's. The owner stays out of line: its frame is what Windows unwinds. */
#ifdef FS98_RETAIL_ABI
struct message_frame { struct fs98_world_unwind unwind; uint32_t temp; };

static void delete_message(struct fs98_world_unwind *frame)
{
    fs98mfc_800_cstring_delete(fs98_handle(&((struct message_frame *)frame)->temp));
}
#endif

__attribute__((noinline)) int fs98mfc_1199_message_box(uint32_t id, uint32_t type, uint32_t help)
{
#ifdef FS98_RETAIL_ABI
    struct message_frame frame;
#else
    struct { uint32_t temp; } frame;
#endif
    fs98_addr t = fs98_handle(&frame.temp), app;
    int result;

    fs98mfc_540_cstring(t);
#ifdef FS98_RETAIL_ABI
    world_unwind_enter(&frame.unwind, delete_message);
#endif
    fs98mfc_4160_load_string(t, id);
    if (help == 0xffffffffu)
        help = id;
    app = M32(fs98_mfc42cd_anchor() + offsetof(struct fs98mfc_module_state, app));
    result = fs98_call(M32(M32(app) + FS98MFC_WIN_APP_DO_MESSAGE_BOX), message_box_fn)(app, frame.temp, type, help);
#ifdef FS98_RETAIL_ABI
    world_unwind_leave(&frame.unwind);
#endif
    fs98mfc_800_cstring_delete(t);
    return result;
}

int fs98mfc_5651_report_error(fs98_addr self, uint32_t type, uint32_t message)    /* 5f45ef85 */
{
    uint8_t text[0x200];
    uint32_t help;      /* as retail, whatever GetErrorMessage leaves there */

    if (fs98_call(M32(M32(self) + FS98MFC_EXCEPTION_GET_ERROR_MESSAGE), error_message_fn)(self, fs98_handle(text), sizeof text,
                                                                                          fs98_handle(&help)))
        return fs98_mfc42cd_1200(fs98_handle(text), type, help);
    return fs98mfc_1199_message_box(message ? message : DEFAULT_MESSAGE, type, help);
}
