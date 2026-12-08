/* 0x2078da30: close a device vertex writer, publishing its current cursor.
 * EAX is the cursor, ECX the signed vertex delta, EDX remaining capacity. */
#if defined(FS98_RETAIL_ABI)
uint32_t hg2d_device_commit_count;
#endif
uint32_t STDCALL __attribute__((used)) device_commit_body(void)
{
    uint32_t next = WORD(0x8848), previous = WORD(0x5ee4);
    WORD(0x5ee4) = next;
    uint32_t count = (uint32_t)((int32_t)(next - previous) >> 5);
#if defined(FS98_RETAIL_ABI)
    hg2d_device_commit_count = count;
#endif
    WORD(0x5ee8) -= count;
    return next;
}
#if defined(FS98_RETAIL_ABI)
void hg2d_device_commit(void), hg2d_device_nop(void);
__asm__(".text\n.globl _hg2d_device_commit\n_hg2d_device_commit:\n\t"
        "call _device_commit_body@0\n\tmovl _hg2d_device_commit_count,%ecx\n\t"
        "movl _hg2d_image+0x5ee8,%edx\n\tret $4\n"
        ".globl _hg2d_device_nop\n_hg2d_device_nop:\n\tret $12\n");
#else
uint32_t STDCALL hg2d_device_commit(uint32_t surface)
{
    (void)surface;
    return device_commit_body();
}

void STDCALL hg2d_device_nop(uint32_t surface, uint32_t x, uint32_t y)
{
    (void)surface;
    (void)x;
    (void)y;
}
#endif

#if !defined(FS98_RETAIL_ABI)
static void FS98_STDCALL device_flat_close_native(fs98_addr surface)
{
    (void)surface;
    device_commit_body();
}

static void FS98_STDCALL device_textured_close_native(fs98_addr surface)
{
    (void)surface;
    device_commit_body();
}

static void FS98_STDCALL device_shaded_textured_close_native(fs98_addr surface)
{
    (void)surface;
    device_commit_body();
}

static void FS98_STDCALL device_shaded_close_native(fs98_addr surface)
{
    (void)surface;
    device_commit_body();
}
#endif
