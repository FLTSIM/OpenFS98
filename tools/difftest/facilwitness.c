/* Story 1.9h1 Phase A: an unpainted witness for FE +0x84's and +0x88's
 * leftover stack words (FE-84-LEFTOVER, FE-88-LEFTOVER, FACIL-8).
 *
 * Retail FE and retail FACIL only, loaded together at their own bases, over
 * facildiff's real CD index.  Unlike facildiff's dialog phase there is no
 * painting (dialog_invoke) and no FE wrapper (dialog_fe84, dialog_fe88_thunk):
 * the stand-in for World calls FACIL's callbacks with a plain C call, so FACIL
 * calls FE directly.  The tracing is done from outside (gdb over ptrace, see
 * ~/openfs98-verify/p19h1/phaseA.sh), which never writes the process's memory.
 *
 *   facilwitness.exe fixture-root case [airports [FE.dll FACIL.dll]]
 *     case 1: Airport dialog (0x1309) -> runways callback -> FE +0x84, for the
 *             first `airports` airports of the list (40 by default)
 *     case 2: Facilities dialog (0x1307) apply -> airport rows -> FE +0x88
 *     case 3: FE +0x88 called directly from C with an airport's source
 * The DLLs default to retail's (FE_facil_retail.dll, FACIL_retail.dll); Story
 * 1.9h1's Phase B runs case 2 with OpenFS98's pair too and compares the rows,
 * which must include runway ends (a real FE +0x88 hit). */
#define ARENA_SIZE (64u << 20)
#define FACILDIFF_MAIN facildiff_reference_main
#include "facildiff.c"

static uint32_t wit_case;
static uint32_t wit_airports = 40;
static uint32_t wit_airport_node;

static uint32_t wit_cb(uint8_t *block, uint32_t slot)
{
    return ((dialog_callback_fn)*(void **)(block + slot))(block);
}

/* The first airport record (0x50001) whose region, country and state exist. */
static uint32_t wit_pick_airport(void)
{
    uint32_t index;

    for (index = 0; index < dialog_name_count; index++) {
        uint32_t node = dialog_names[index];
        if (DNODE(node, 0x0c) == 0x50001 && DNODE(node, 0x1c) != 0 &&
            dialog_ancestor_name(node, 0x10001) != NULL &&
            dialog_ancestor_name(node, 0x20001) != NULL &&
            dialog_ancestor_name(node, 0x30001) != NULL)
            return node;
    }
    return 0;
}

static void wit_airport(uint8_t *block)
{
    static const uint32_t modes[] = { 0x1000, 0x1001 };
    uint32_t mode;
    uint32_t index;

    wit_cb(block, 0x10);
    wit_cb(block, 0x0c);
    for (mode = 0; mode < 2; mode++) {
        uint32_t count;
        *(uint32_t *)(block + 0x28) = modes[mode];
        wit_cb(block, 0x20);
        count = *(uint32_t *)(block + 0x74);
        printf("airport mode %#x: %u airports, %u visited\n", modes[mode],
               count, count < wit_airports ? count : wit_airports);
        for (index = 0; index < count && index < wit_airports; index++) {
            *(uint32_t *)(block + 0x7c) = index;
            wit_cb(block, 0x24);
            if (index < 40)
                printf("  airport %u: %u runway rows\n", index,
                       *(uint32_t *)(block + 0xa0));
        }
        if (count != 0)
            break;
    }
    *(uint32_t *)block = 0;
}

static const char *wit_places[3][1];

static void wit_facilities(uint8_t *block)
{
    uint32_t node = wit_airport_node;
    uint32_t rows;
    uint32_t index;
    uint32_t ends = 0;
    uint8_t *data;

    wit_places[0][0] = dialog_ancestor_name(node, 0x10001);
    wit_places[1][0] = dialog_ancestor_name(node, 0x20001);
    wit_places[2][0] = dialog_ancestor_name(node, 0x30001);
    printf("facilities place: %s / %s / %s\n", wit_places[0][0],
           wit_places[1][0], wit_places[2][0]);
    *(uint32_t *)(block + 0x10) = 1;
    *(uint32_t *)(block + 0x14) = fe_ptr(wit_places[0]);
    *(uint32_t *)(block + 0x18) = fe_ptr(wit_places[1]);
    *(uint32_t *)(block + 0x1c) = fe_ptr(wit_places[2]);
    *(uint32_t *)(block + 0x20) = 1;
    wit_cb(block, 0x04);
    wit_cb(block, 0x08);
    wit_cb(block, 0x0c);
    rows = *(uint32_t *)(block + 0x24);
    data = (uint8_t *)(uintptr_t)*(uint32_t *)(block + 0x28);
    for (index = 0; data != NULL && index < rows; index++)
        ends += *(uint32_t *)(data + index * 0x64 + 0x5c);
    printf("facilities apply: %u airport rows, %u runway ends\n", rows, ends);
    /* each row's text fields and runway ends, for the pair comparison */
    for (index = 0; data != NULL && index < rows; index++) {
        uint8_t *row = data + index * 0x64;
        uint32_t count = *(uint32_t *)(row + 0x5c);
        uint8_t *end = (uint8_t *)(uintptr_t)*(uint32_t *)(row + 0x60);
        printf("row %u: %.11s|%.21s|%.21s|%.8s|%.11s ends %u %08x\n", index,
               (char *)row + 0x14, (char *)row + 0x1f, (char *)row + 0x34,
               (char *)row + 0x49, (char *)row + 0x51, count,
               end != NULL && count < 0x100 ? fe_digest(end, count * 0x2c) : 0);
    }
    *(uint32_t *)block = 0;
}

static int32_t STDCALL wit_host_run(uint32_t id, void *param)
{
    if (id == 0x1309 && wit_case == 1)
        wit_airport((uint8_t *)param);
    else if (id == 0x1307 && wit_case == 2)
        wit_facilities((uint8_t *)param);
    else
        return -1;
    return 0;
}

static __attribute__((noinline)) void wit_standalone(void)
{
    uint32_t node = wit_airport_node;
    uint8_t *source = dialog_cache + node + 0x20 + DNODE(node, 0x18);
    uint32_t block = 0;
    uint32_t size = 0;
    uint32_t result;

    result = ((fe_fn5)fe_slot(&retail, 0x88))(
        fe_ptr(source), *(uint32_t *)(source + 0x10), 1, fe_ptr(&block),
        fe_ptr(&size));
    printf("standalone +0x88: result %#x, block %s, size %#x\n", result,
           block != 0 ? "set" : "null", size);
}

int main(int argc, char **argv)
{
    static struct dialog_state state;
    uint8_t *arena_image;
    char temp[MAX_PATH * 2];
    char path[MAX_PATH * 2];
    struct fs98_import *import;
    uint8_t *util;
    const char *fe_dll = "FE_facil_retail.dll";
    const char *facil_dll = "FACIL_retail.dll";

    setvbuf(stdout, NULL, _IONBF, 0);
    SetUnhandledExceptionFilter(fe_unhandled);
    if (argc < 3) {
        printf("usage: facilwitness.exe fixture-root case [airports]\n");
        return 2;
    }
    wit_case = (uint32_t)strtoul(argv[2], NULL, 0);
    if (argc > 3)
        wit_airports = (uint32_t)strtoul(argv[3], NULL, 0);
    if (argc > 5) {
        fe_dll = argv[4];
        facil_dll = argv[5];
    }
    if (GetFullPathNameA(argv[1], sizeof(fixture), fixture, NULL) == 0 ||
        GetCurrentDirectoryA(sizeof(original_dir), original_dir) == 0 ||
        !fe_validate_fixture(fixture) || GetTempPathA(sizeof(temp), temp) == 0)
        return 2;
    snprintf(cache_root, sizeof(cache_root), "%sOpenFS98-facilwitness-%lu",
             temp, (unsigned long)GetCurrentProcessId());
    if (!CreateDirectoryA(cache_root, NULL) &&
        GetLastError() != ERROR_ALREADY_EXISTS)
        return 2;

    facil_build_stubs();
    util = fe_load_support("UTIL_retail.dll", 20);
    SET_SLOT(util, 0x0a8, facil_util_alert);
    SET_SLOT(util, 0x0ac, facil_util_alert_close);
    if (!fe_load_side(&retail, fe_dll, "FE", util) ||
        !facil_load_side(&facil_retail, facil_dll, "FACIL", &retail, util))
        return 2;
    printf("FE at %p, FACIL at %p\n", (void *)retail.module,
           (void *)facil_retail.module);
    if ((uintptr_t)retail.module != 0x206c0000u ||
        (uintptr_t)facil_retail.module != 0x206b0000u) {
        printf("retail modules not at their own bases\n");
        return 2;
    }
    arena_image = (uint8_t *)malloc(ARENA_SIZE);
    if (arena_image == NULL || !SetCurrentDirectoryA(fixture))
        return 2;

    /* The real index, as facildiff's dialog phase builds it. */
    dialog_copy_boosters();
    dialog_reset_side(&facil_retail);
    facil_delete_cache();
    facil_index_active = 1;
    facil_retail.link->rebuild();
    facil_index_active = 0;
    if (!facil_read_cache(dialog_cache, &dialog_cache_size) ||
        dialog_cache_size == 0) {
        printf("no INDEX_FILE\n");
        return 2;
    }
    dialog_finish_side(&facil_retail, state.facil, state.fe, state.global,
                       arena_image, &state.arena_size);
    dialog_index_pools();
    snprintf(path, sizeof(path), "%s\\INDEX_FILE", cache_root);
    if (!fe_write_fixture_file(path, dialog_cache, dialog_cache_size))
        return 2;
    wit_airport_node = wit_pick_airport();
    if (wit_airport_node == 0) {
        printf("no airport record\n");
        return 2;
    }

    /* Real NUMERIC for the rows' formatting, bound to retail FACIL only. */
    dialog_load_numeric(util);
    for (import = (struct fs98_import *)facil_retail.image; import->id != 0;
         import++)
        if (import->id == 17)
            import->link = numeric_retail;
    memcpy(facil_retail.pristine, facil_retail.image, FACIL_IMAGE_SIZE);
    import = (struct fs98_import *)GetProcAddress(
        GetModuleHandleA("UTIL_retail.dll"), "ImportTable");
    for (; import != NULL && import->id != 0; import++)
        if (import->id == 17)
            import->link = numeric_retail;
    memset(sim_stub, 0, sizeof(sim_stub));
    SET_SLOT(sim_stub, 0x1c, dialog_sim_1c);
    SET_SLOT(sim_stub, 0x34, dialog_sim_34);
    SET_SLOT(main_stub, 0x1c, dialog_main_1c);
    SET_SLOT(main_stub, 0xb0, dialog_main_b0);
    SET_SLOT(main_stub, 0xc4, dialog_main_c4);
    SET_SLOT(chain, 0x20, dialog_chain_dispatch);
    SET_SLOT(host, 0x10c, wit_host_run);
    SET_SLOT(host, 0x2b8, query_host_strlen);
    SET_SLOT(host, 0x2c0, query_host_stricmp);
    SET_SLOT(host, 0x228, query_host_memcmp);
    query_logging = 0;

    dialog_reset_side(&facil_retail);
    *(uint32_t *)(global + 0x11d4) = fe_ptr(sim_stub);
    facil_index_active = 1;
    printf("WITNESS case %u begin\n", wit_case);
    if (wit_case == 1)
        printf("airport dialog: %#x\n", facil_retail.link->airport_dialog(0));
    else if (wit_case == 2)
        printf("facilities dialog: %#x\n", facil_retail.link->scenery_dialog());
    else if (wit_case == 3)
        wit_standalone();
    printf("WITNESS case %u end\n", wit_case);
    facil_index_active = 0;
    SetCurrentDirectoryA(original_dir);
    facil_delete_cache();
    dialog_remove_boosters();
    RemoveDirectoryA(cache_root);
    ExitProcess(0);
}
