/* Mode `forwarded` of a World lifetime harness: every throw is MFC's, CPaintDC() (#470) failing, through our MFC42.DLL in
 * bin/world-diff/mfc/ with the CD's behind it (tools/run_worlddiff.sh puts them there). Include after world_exceptions.h. */
static int s_forwarded;
static void *s_thrown;                  /* what the last throw of #470 threw */
static uint32_t s_mfc_throws;           /* retail's */
static void *(FS98_WORLD_THISCALL *s_paint_dc)(void *dc, void *window);
static int forwarded_load(void)
{
    char path[MAX_PATH];
    HMODULE mfc;
    if (!GetFullPathNameA("bin/world-diff/mfc/MFC42.DLL", sizeof path, path, NULL)) return 0;
    mfc = LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    s_paint_dc = mfc ? (void *)GetProcAddress(mfc, (const char *)470) : NULL;
    return s_paint_dc != NULL;
}
static void __attribute__((noreturn)) forwarded_throw(void)
{
    uint32_t dc[0x54 / 4], window[0x40 / 4] = {0};  /* a CWnd without a window: BeginPaint fails */
    s_paint_dc(dc, window);
    exit(2);
}
/* from a vectored handler: World's record check must take every throw of #470 and give the object that was thrown */
static void forwarded_record(EXCEPTION_RECORD *record, int side)
{
    void *object = NULL;
    if (!s_forwarded || record->ExceptionCode != 0xe06d7363) return;
    if (!world_exception_pointer(record, &object) || object != *(void **)record->ExceptionInformation[1]) {
        fprintf(stderr, "DIFFER side=%d: World's record check does not give what #470 threw\n", side);
        ExitProcess(1);
    }
    s_thrown = object;
    if (!side) ++s_mfc_throws;
}
