/* Story 2.4c: CWinApp and CWinThread, AfxWinInit, AfxWinMain, AfxWinTerm and the message-filter hook. Included by mfcdiff.c after
 * mfcdiff_24b.inc; the imports they reach are answered from s_env there. */

/* --- objects of the harness's whose virtuals log, and answer what the set_up chose --- */
static uint32_t s_answer[2][0x100 / 4];         /* by side and slot */
static uint32_t s_slot_throws;                  /* the slot whose call throws, or 0 */
static uint32_t slot_call(uint32_t slot)
{
    if (s_slot_throws == slot)
        _CxxThrowException(&s_thrown_cell, &s_unrelated_info);
    return s_answer[s_active][slot / 4];
}
#define SLOT0(n) static uint32_t __attribute__((thiscall)) slot0_##n(uint32_t self) \
    { note_message("slot " #n, "pv", self); return slot_call(n); }
#define SLOT1(tag, n, kind) static uint32_t __attribute__((thiscall)) tag##_##n(uint32_t self, uint32_t a) \
    { note_message("slot " #n, "p" kind "v", self, a); return slot_call(n); }
SLOT0(0x10) SLOT0(0x28) SLOT0(0x58) SLOT0(0x5c) SLOT0(0x60) SLOT0(0x70) SLOT0(0x7c) SLOT0(0x8c)
SLOT1(delete, 4, "n") SLOT1(delete, 0x14, "n") SLOT1(pass, 0x14, "n") SLOT1(pass, 0x24, "p") SLOT1(pass, 0x38, "p")
static uint32_t __attribute__((thiscall)) slot_add_path(uint32_t self, const char *path)     /* a buffer on the caller's stack */
{
    note_message("slot add", "pnv", self, hash(path));
    return slot_call(4);
}
static uint32_t __attribute__((thiscall)) slot_help(uint32_t self, uint32_t data, uint32_t command)
{
    note_message("slot 0x74", "pnnv", self, data, command);
    return slot_call(0x74);
}
static uint32_t __attribute__((thiscall)) slot_filter(uint32_t self, uint32_t code, const MSG *message)    /* the message, not its place: a copy */
{
    note_message("slot 0x78", "pnpv", self, code, place(message));        /* wine's copy is on the stack: its place says nothing */
    note_message("message", "nnnv", message->message, message->wParam, message->lParam);
    note_message("message rest", "nnnnv", message->hwnd, message->time, message->pt.x, message->pt.y);
    return slot_call(0x78);
}

static const void *s_app_vt[64] = {[1] = (void *)delete_4, [0x58 / 4] = (void *)slot0_0x58, [0x5c / 4] = (void *)slot0_0x5c, [0x60 / 4] = (void *)slot0_0x60,
                                  [0x70 / 4] = (void *)slot0_0x70, [0x78 / 4] = (void *)slot_filter, [0x7c / 4] = (void *)slot0_0x7c, [0x8c / 4] = (void *)slot0_0x8c};
static const void *s_window_vt[32] = {[1] = (void *)delete_4, [0x60 / 4] = (void *)slot0_0x60, [0x74 / 4] = (void *)slot_help};
static const void *s_list_vt[8] = {[1] = (void *)slot_add_path, [0x10 / 4] = (void *)slot0_0x10, [0x14 / 4] = (void *)delete_0x14};
static const void *s_recent_vt[8] = {[1] = (void *)delete_4};
static const void *s_manager_vt[16] = {[1] = (void *)delete_4, [0x14 / 4] = (void *)pass_0x14, [0x24 / 4] = (void *)pass_0x24, [0x28 / 4] = (void *)slot0_0x28,
                                       [0x38 / 4] = (void *)pass_0x38};

/* --- the callbacks and registry cells of the CD copy --- */
static struct { uint32_t fails, set_fails, calls[2]; } s_reg;          /* bit n of fails: the nth open or create fails */
static uint32_t reg_answer(uint32_t *result)
{
    uint32_t n = s_reg.calls[s_active]++;

    if (s_reg.fails >> n & 1)
        return 5;
    *result = 0x8000 + n;
    return 0;
}
static uint32_t __stdcall reg_create(uint32_t key, const char *sub, uint32_t reserved, uint32_t cls, uint32_t options, uint32_t access,
                                     uint32_t security, uint32_t *result, uint32_t *made)
{
    uint32_t failed;

    (void)made;
    failed = reg_answer(result);
    note_message("RegCreateKeyExA", "nnnnnn", key, hash(sub), reserved | cls | options, access, security, failed);
    return failed;
}
static uint32_t __stdcall reg_open(uint32_t root, const char *sub, uint32_t options, uint32_t access, uint32_t *result)
{
    uint32_t failed = reg_answer(result);

    note_message("RegOpenKeyExA", "nnnnn", root, hash(sub), options, access, failed);
    return failed;
}
static uint32_t __stdcall reg_close(uint32_t key) { note_message("RegCloseKey", "nn", key, 0); return 0; }
static uint32_t __stdcall reg_set(uint32_t key, const char *name, uint32_t reserved, uint32_t type, const uint32_t *data, uint32_t size)
{
    note_message("RegSetValueExA", "nnnnnn", key, hash(name), reserved, type << 8 | size, *data, s_reg.set_fails);
    return s_reg.set_fails;
}
static void __stdcall release_app_library(uint32_t force, uint32_t revoke) { note_message("release app library", "nnv", force, revoke); }
static void __stdcall unload_callback(void)
{
    note_message("unload", "v");
}
static void __stdcall one_callback(uint32_t a)
{
    note_message("callback", "pv", a);
    if (s_slot_throws == 1)
        _CxxThrowException(&s_thrown_cell, &s_unrelated_info);
}

/* --- fixtures --- */
static uint32_t mstate(int k) { return cd_module_state(k); }
static uint32_t mthread(int k) { cd_thread_state(k); return ((uint32_t (*)(void))IMAGE_AT(k, 0x10fd))(); }
static uint32_t named(int k, const char *text)
{
    uint32_t p = allocate(k, strlen(text) + 1, HEAP);

    strcpy((char *)p, text);
    declare(k, p, strlen(text) + 1, AS_BYTES);
    return p;
}
static uint32_t with_vtable(int k, uint32_t size, const void *vtable)
{
    uint32_t p = heap(k, size);

    AT32(p) = U(vtable);
    return p;
}
static void cells(int k)
{
    GLOBAL(k, 0xc9070) = U(reg_create);
    GLOBAL(k, 0xc9080) = U(reg_open);
    GLOBAL(k, 0xc9084) = U(reg_close);
    GLOBAL(k, 0xc9090) = U(reg_set);
    s_reg.calls[k] = 0;
}
/* an EXE's module state and its application, everything zero */
static uint32_t new_app(int k)
{
    uint32_t module = mstate(k), app = with_vtable(k, sizeof(struct fs98mfc_win_app), s_app_vt);

    AT32(app + 0x1c) = module;
    *(uint8_t *)(module + 0x14) = 0;
    AT32(module + 4) = app;
    memset(s_answer[k], 0, sizeof s_answer[k]);
    s_slot_throws = 0;
    memset(&s_env, 0, sizeof s_env);
    s_reg.fails = s_reg.set_fails = 0;
    s_env.path_ok = s_env.volume_ok = s_env.find_ok = s_env.profile_ok = 1;
    s_made[k][0] = app;
    s_made[k][1] = module;
    cells(k);
    return app;
}
static const char *const s_paths[] = {"C:\\dir\\file.fs98", "C:\\file", "\\\\server\\share\\dir\\file", "\\\\server\\share", "\\\\server", "C:", "file",
                                      "", "dir/more/last:x", "a\\", "\\", "//a//b", "x\\\\y\\z"};
#define SOME_PATH (s_paths[rnd(sizeof s_paths / sizeof *s_paths)])

/* --- construction --- */
static void construct_app(int k, struct call *call)
{
    uint32_t module = mstate(k);

    new_app(k);
    call->self = heap(k, sizeof(struct fs98mfc_win_app));
    memset((void *)call->self, 0xa5, sizeof(struct fs98mfc_win_app));
    s_made[k][0] = call->self;
    call->arguments[0] = rnd(2) ? text(k) : 0;
    AT32(module + 4) = 0;
}
static void constructed(const struct call *c)
{
    uint32_t module = s_made[RETAIL][1];

    CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x9fac4) && AT32(module + 4) == c->self && c->eax == c->self);
    CHECK(AT32(c->self + 0x2c) == 0xfffffffeu && AT32(c->self + 0x30) == 0x44 && AT32(mthread(RETAIL) + 4) == c->self);
    CHECK(calls_of("_strdup", ~0u) == (c->arguments[0] != 0) && AT32(c->self + 0xbc) == 0x200 && AT32(c->self + 0x28) == 1 && !AT32(c->self + 0xc0));
}
static void construct_thread(int k, struct call *call)
{
    new_app(k);
    call->self = heap(k, sizeof(struct fs98mfc_win_thread));
    memset((void *)call->self, 0xa5, sizeof(struct fs98mfc_win_thread));
}
static void thread_made(const struct call *c) { CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x9f964) && AT32(c->self + 0x28) == 1 && calls_of("GetCursorPos", ~0u) == 1); }
static void thread_initialised(const struct call *c) { CHECK(AT32(c->self + 0x28) == 1 && !AT32(c->self + 0x20) && AT32(c->self + 0x60) == 100); }

/* --- destruction --- */
static void thread_fixture(int k, struct call *call, int mine, int handle)
{
    new_app(k);
    call->self = with_vtable(k, sizeof(struct fs98mfc_win_thread), s_app_vt);
    AT32(call->self + 0x1c) = mstate(k);
    AT32(call->self + 0x2c) = handle ? 0x2c00 + rnd(100) : 0;
    s_made[k][2] = mthread(k);
    AT32(s_made[k][2] + 4) = mine ? call->self : heap(k, 4);
}
static void destroy_thread(int k, struct call *call) { thread_fixture(k, call, rnd(2), rnd(2)); }
static void destroy_own_thread(int k, struct call *call) { thread_fixture(k, call, 1, 1); }
static void thread_gone(const struct call *c)
{
    CHECK(calls_of("CloseHandle", AT32(c->self + 0x2c)) == 1 && !AT32(s_made[RETAIL][2] + 4));
}
static void thread_destroyed(const struct call *c)
{
    uint32_t handle = AT32(c->self + 0x2c);

    CHECK(calls_of("CloseHandle", ~0u) == (handle != 0) && (!handle || calls_of("CloseHandle", handle) == 1));
    CHECK(AT32(s_made[RETAIL][2] + 4) != c->self && AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4));
}
static void delete_thread(int k, struct call *call)
{
    new_app(k);
    call->self = with_vtable(k, sizeof(struct fs98mfc_win_thread), s_app_vt);
    AT32(call->self + 0x28) = rnd(3) != 0;
}
static void thread_deleted(const struct call *c) { CHECK(calls_of("slot 4", c->self) == (AT32(c->self + 0x28) != 0)); }

static uint32_t s_cells[2][2];                 /* the two statics as the fixture left them */
/* every optional member of the application, `all` present or each at random */
static void app_members(int k, struct call *call, int all, int dll)
{
    uint32_t app = new_app(k), module = s_made[k][1], i, on[16];

    for (i = 0; i < 16; i++)
        on[i] = all || rnd(2);
    *(uint8_t *)(module + 0x14) = dll;
    call->self = app;
    AT32(app + 0x84) = on[0] ? with_vtable(k, 0x20, s_recent_vt) : 0;
    AT32(app + 0xac) = on[1] ? with_vtable(k, 0x20, s_list_vt) : 0;
    AT32(app + 0xb0) = on[2] ? with_vtable(k, 0x20, s_recent_vt) : 0;
    GLOBAL(k, 0xcdc74) = on[3] ? with_vtable(k, 0x20, s_recent_vt) : 0;
    GLOBAL(k, 0xcdc70) = on[4] ? with_vtable(k, 0x20, s_recent_vt) : 0;
    AT32(app + 0x98) = on[5] ? 0x9800 : 0;
    AT32(app + 0x9c) = on[6] ? 0x9c00 : 0;
    *(uint16_t *)(app + 0xb4) = on[7] ? 0xc0b4 : 0;
    *(uint16_t *)(app + 0xb6) = on[8] ? 0xc0b6 : 0;
    AT32(app + 0x2c) = on[9] ? 0x2c00 : 0;
    AT32(app + 0x7c) = on[10] ? named(k, "the name") : 0;
    AT32(app + 0x80) = on[11] ? named(k, "the key") : 0;
    AT32(app + 0x8c) = on[12] ? named(k, "the exe") : 0;
    AT32(app + 0x90) = on[13] ? named(k, "the help") : 0;
    AT32(app + 0x94) = on[14] ? named(k, "the profile") : 0;
    s_cells[k][0] = GLOBAL(k, 0xcdc74);
    s_cells[k][1] = GLOBAL(k, 0xcdc70);
    s_env.global_locks = rnd(3);
    if (all) {
        s_env.global_locks = 2;
        AT32(module + 0x10) = AT32(app + 0x7c);
    } else {
        AT32(module + 0x10) = rnd(2) ? AT32(app + 0x7c) : 0x1234;
        AT32(module + 4) = rnd(2) ? app : 0x5678;
    }
    s_made[k][2] = mthread(k);
    AT32(s_made[k][2] + 4) = all || rnd(2) ? app : 0;
}
static void destroy_app(int k, struct call *call) { app_members(k, call, 0, rnd(2)); }
static void destroy_full_app(int k, struct call *call) { app_members(k, call, 1, 0); }
static void destroy_dll_app(int k, struct call *call) { app_members(k, call, 1, 1); }
/* every member that is there is deleted, unlocked, freed or closed */
static void app_destroyed(const struct call *c)
{
    static const uint32_t strings[] = {0x7c, 0x80, 0x8c, 0x90, 0x94};
    uint32_t a = c->self, module = s_made[RETAIL][1], dll = *(uint8_t *)(module + 0x14), i;
    uint32_t deletes = !!AT32(a + 0x84) + !!AT32(a + 0xb0) + (dll ? 0 : !!s_cells[RETAIL][0] + !!s_cells[RETAIL][1]);
    uint32_t globals = !!AT32(a + 0x98) + !!AT32(a + 0x9c);

    CHECK(calls_of("slot 4", ~0u) == deletes && calls_of("slot 0x14", ~0u) == !!AT32(a + 0xac) && calls_of("free", ~0u) == 5);
    for (i = 0; i < 5; i++)
        CHECK(!AT32(a + strings[i]) || calls_of("free", AT32(a + strings[i])) == 1);
    CHECK(calls_of("GlobalFree", ~0u) == globals && calls_of("GlobalUnlock", ~0u) == globals * s_env.global_locks);
    CHECK(calls_of("CloseHandle", ~0u) == !!AT32(a + 0x2c));
    CHECK(calls_of("GlobalDeleteAtom", ~0u) == (uint32_t)(!!*(uint16_t *)(a + 0xb4) + !!*(uint16_t *)(a + 0xb6)));
    CHECK(AT32(module + 4) != a && (!AT32(a + 0x7c) || AT32(module + 0x10) != AT32(a + 0x7c)) && AT32(s_made[RETAIL][2] + 4) != a);
    CHECK(GLOBAL(RETAIL, 0xcdc74) == (dll ? s_cells[RETAIL][0] : 0) && GLOBAL(RETAIL, 0xcdc70) == (dll ? s_cells[RETAIL][1] : 0));
}
static void full_app_destroyed(const struct call *c)
{
    CHECK(calls_of("slot 4", ~0u) == 4 && calls_of("GlobalFree", ~0u) == 2 && calls_of("GlobalUnlock", ~0u) == 4);
    CHECK(calls_of("GlobalDeleteAtom", ~0u) == 2);
    app_destroyed(c);
}
static void dll_app_destroyed(const struct call *c)
{
    CHECK(calls_of("slot 4", ~0u) == 2 && GLOBAL(RETAIL, 0xcdc74) && GLOBAL(RETAIL, 0xcdc70));
    app_destroyed(c);
}
static void destroy_app_throws(int k, struct call *call)
{
    app_members(k, call, 1, 0);
    s_slot_throws = 0x14;                       /* the recent file list's: the funclet destroys the thread */
}
/* the recent file list's delete throws, then the thread's destructor deletes a dispatch object that throws: terminate */
static void app_throws_twice(int k, struct call *call)
{
    app_members(k, call, 1, 0);
    AT32(call->self + 0x10) = U(s_dispatch_vtable);
    s_throws[k] = 1;
    s_slot_throws = 0x14;
    call->count = 0;
}
static void destroy_throwing(const struct call *c)
{
    CHECK(c->fault == CPP_THROW && calls_of("CloseHandle", ~0u) == 1 && !calls_of("free", ~0u) && !AT32(s_made[RETAIL][2] + 4));
}
static void flagged_thread(int k, struct call *call) { destroy_thread(k, call); call->arguments[0] = rnd(4); }
static void flagged_app(int k, struct call *call) { destroy_app(k, call); call->arguments[0] = rnd(4); }
static void flagged_freed(const struct call *c)       /* destroyed, and freed only for bit 0 */
{
    CHECK(c->eax == c->self && calls_of("free", c->self) == (c->arguments[0] & 1));
    CHECK((c->arguments[0] & 1) || AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4));
}

/* --- small members --- */
static void wait_step(int k, struct call *call)        /* calls in a row: the count and the saved cursor carry over */
{
    static const int32_t changes[2][5] = {{1, 1, 0, -1, -1}, {0, -1, 1, 0, -1}};
    int32_t change;
    uint32_t row, random = s_random;

    if (!s_step) {
        new_app(k);
        AT32(s_made[k][0] + 0xa8) = 0x5a5a;
        s_sides[k].state.cursor = 0x6000 + rnd(100);
        GLOBAL(k, 0xcda0c) = 0x7000 + rnd(100);
    }
    s_random = s_seed;                          /* one sequence for the five steps */
    row = rnd(3);
    change = row < 2 ? changes[row][s_step] : 0;
    s_random = random + s_step;
    if (row == 2)
        change = (int32_t)rnd(3) - 1;
    call->self = s_made[k][0];
    call->arguments[0] = change;
}
static void waited(const struct call *c) { CHECK(calls_of("SetCursor", ~0u) == 1 && calls_of("EnterCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(2))) == 1 && (int32_t)AT32(c->self + 0xa4) >= 0); }
static void main_window(int k, struct call *call)
{
    call->self = heap(k, sizeof(struct fs98mfc_win_thread));
    new_app(k);
    AT32(call->self + 0x24) = rnd(2) ? 0x2400 : 0;
    AT32(call->self + 0x20) = rnd(2) ? 0x2000 : 0;
    s_env.active_window = rnd(2) ? 1 + rnd(3) : 0;
}
static void got_window(const struct call *c)
{
    uint32_t has = AT32(c->self + 0x24) ? AT32(c->self + 0x24) : AT32(c->self + 0x20);

    CHECK(calls_of("GetActiveWindow", ~0u) == !has && (!has || c->eax == has));
}
static void just_app(int k, struct call *call) { call->self = new_app(k); }
static void class_returned(const struct call *c) { CHECK(c->eax == IMAGE_AT(RETAIL, 0x9fa98)); }
static void one_returned(const struct call *c) { CHECK(c->eax == 1); }
static void manager_call(int k, struct call *call, int present)
{
    uint32_t app = new_app(k);

    call->self = app;
    AT32(app + 0x84) = present ? with_vtable(k, 0x20, s_manager_vt) : 0;
    GLOBAL(k, 0xcdc70) = rnd(2) ? with_vtable(k, 0x20, s_manager_vt) : 0;
    GLOBAL(k, 0xc9438) = 0x9438;
    s_answer[k][0x28 / 4] = rnd(100);
    s_answer[k][0x38 / 4] = rnd(100);
    s_answer[k][0x24 / 4] = rnd(100);
    call->arguments[0] = rnd(1000);
}
static void with_manager(int k, struct call *call) { manager_call(k, call, 1); }
static void maybe_manager(int k, struct call *call) { manager_call(k, call, rnd(2)); }
static void initialised(const struct call *c)
{
    CHECK(c->eax == 1 && !GLOBAL(RETAIL, 0xcdc70) && (calls_of("slot 0x14", ~0u) == 1) == (AT32(c->self + 0x84) != 0));
    CHECK(AT32(c->self + 0x84) || !GLOBAL(RETAIL, 0xc9438));
}
static void dde(const struct call *c)
{
    uint32_t has = AT32(c->self + 0x84) != 0;

    CHECK(calls_of("slot 0x38", ~0u) == has && c->eax == (has ? s_answer[RETAIL][0x38 / 4] : 0));
}
static void opened(const struct call *c) { CHECK(calls_of("slot 0x24", ~0u) == 1 && c->eax == s_answer[RETAIL][0x24 / 4]); }
static void saved_all(const struct call *c) { CHECK(calls_of("slot 0x28", ~0u) == (AT32(c->self + 0x84) != 0) && c->eax == (AT32(c->self + 0x84) ? s_answer[RETAIL][0x28 / 4] : 1)); }
static void help(int k, struct call *call)
{
    uint32_t app = new_app(k), thread = with_vtable(k, 0x40, s_app_vt), window = with_vtable(k, 0x40, s_window_vt);

    AT32(mthread(k) + 4) = thread;
    s_answer[k][0x7c / 4] = window;
    AT32(window + 0x20) = 0x00660000 + rnd(100);
    AT32(app + 0x88) = 77;
    call->self = app;
    call->arguments[0] = rnd(1000);
    call->arguments[1] = rnd(10);
}
static void helped(const struct call *c) { CHECK(!AT32(c->self + 0x88) && calls_of("PostMessageA", AT32(s_answer[RETAIL][0x7c / 4] + 0x20)) == 1 && calls_of("slot 0x74", ~0u) == 1); }

/* --- the current thread --- */
static void threads(int k, struct call *call, int thread, int app_too)
{
    uint32_t app = new_app(k);

    AT32(mthread(k) + 4) = thread ? with_vtable(k, 0x40, s_app_vt) : 0;
    if (!app_too)
        AT32(s_made[k][1] + 4) = 0;
    s_made[k][2] = thread ? AT32(mthread(k) + 4) : app_too ? app : 0;
    s_answer[k][0x7c / 4] = rnd(1000);
    (void)call;
}
static void any_thread(int k, struct call *call) { threads(k, call, rnd(2), rnd(3) != 0); }
static void current(const struct call *c) { CHECK(c->eax == s_made[RETAIL][2]); }
static void window_of_thread(const struct call *c) { CHECK(calls_of("slot 0x7c", ~0u) == (s_made[RETAIL][2] != 0) && c->eax == (s_made[RETAIL][2] ? s_answer[RETAIL][0x7c / 4] : 0)); }

/* --- the hook procedure --- */
static void filter(int k, struct call *call, int32_t code, int thread, int app, int dll)
{
    uint32_t message = heap(k, sizeof(MSG));

    threads(k, call, thread, app);
    *(uint8_t *)(s_made[k][1] + 0x14) = dll;
    AT32(cd_thread_state(k) + 0x30) = 0x3000 + rnd(100);
    ((MSG *)message)->message = 0x100 + rnd(100);
    ((MSG *)message)->wParam = rnd(1000);
    ((MSG *)message)->lParam = rnd(1000);
    ((MSG *)message)->hwnd = (HWND)(0x00660000u + rnd(100));
    ((MSG *)message)->time = 1 + rnd(1000);
    ((MSG *)message)->pt.x = 1 + rnd(1000);
    ((MSG *)message)->pt.y = 1 + rnd(1000);
    s_made[k][3] = cd_thread_state(k);
    s_answer[k][0x78 / 4] = rnd(1000);
    call->count = 3;
    call->arguments[0] = code;
    call->arguments[1] = rnd(1000);
    call->arguments[2] = message;
}
static void filter_thread(int k, struct call *call) { filter(k, call, rnd(3), 1, 1, 0); }
static void filter_app(int k, struct call *call) { filter(k, call, rnd(3), 0, 1, 0); }
static void filter_next(int k, struct call *call)
{
    static const int32_t codes[] = {-1, 0x8001, 0, 5, -0x7fff, 2};
    int32_t code = codes[rnd(6)];
    uint32_t how = rnd(3);

    filter(k, call, how == 0 && code >= 0 ? -1 : code, how != 1, how != 1, how == 2);
}
/* the first entry of retail's log with this name */
static const struct call_entry *logged(const char *name)
{
    uint32_t i;

    for (i = 0; i < s_sides[RETAIL].call_count; i++)
        if (!strcmp(s_sides[RETAIL].calls[i].name, name))
            return &s_sides[RETAIL].calls[i];
    CHECK(0);
    return NULL;
}
static void filtered_thread(const struct call *c)
{
    CHECK(logged("slot 0x78")->values[2] == c->arguments[2]);
    CHECK(calls_of("slot 0x78", s_made[RETAIL][2]) == 1 && s_made[RETAIL][2] != AT32(s_made[RETAIL][1] + 4) && c->eax == s_answer[RETAIL][0x78 / 4]);
}
static void filtered_app(const struct call *c)
{
    CHECK(calls_of("slot 0x78", AT32(s_made[RETAIL][1] + 4)) == 1 && c->eax == s_answer[RETAIL][0x78 / 4] && logged("slot 0x78")->values[2] == c->arguments[2]);
}
static void passed_on(const struct call *c)
{
    CHECK(c->eax == 0x1234u + c->arguments[0] && !calls_of("slot 0x78", ~0u) && calls_of("CallNextHookEx", AT32(s_made[RETAIL][3] + 0x30)) == 1);
    CHECK(logged("CallNextHookEx")->values[3] == c->arguments[2]);
}

/* --- paths --- */
static void file_title(int k, struct call *call)
{
    static const char letters[] = "a.\\/:b";
    uint32_t i, n = rnd(12);
    uint32_t path = heap(k, 32);

    new_app(k);
    for (i = 0; i < n; i++)
        ((char *)path)[i] = letters[rnd(6)];
    declare(k, path, 32, AS_BYTES);
    call->count = 3;
    call->arguments[0] = path;
    call->arguments[1] = rnd(3) ? heap(k, 32) : 0;
    call->arguments[2] = 1 + rnd(31);
    if (call->arguments[1])
        declare(k, call->arguments[1], 32, AS_BYTES);
}
static void titled(const struct call *c)
{
    uint32_t has = c->arguments[1] != 0;

    CHECK(calls_of("_mbsinc", ~0u) >= strlen((char *)c->arguments[0]));
    CHECK(calls_of("lstrcpynA", ~0u) == has && calls_of("lstrlenA", ~0u) == !has && (has ? !c->eax : c->eax >= 1));
}
static void root(int k, struct call *call)
{
    uint32_t string = object(k, 4), path;

    new_app(k);
    AT32(string) = AT32(s_sides[k].base + FS98MFC_CD_EMPTY_STRING);
    path = named(k, SOME_PATH);
    call->count = 2;
    call->arguments[0] = path;
    call->arguments[1] = string;
}
/* the roots of s_paths */
static const char *const s_roots[] = {"C:\\", "C:\\", "\\\\server\\share\\", "\\\\server\\share", "\\\\server", "C:", "file",
                                      "", "dir/", "a\\", "\\", "//a//", "x\\\\y\\z"};
_Static_assert(sizeof s_roots / sizeof *s_roots == sizeof s_paths / sizeof *s_paths, "a root for each path");
static void rooted(const struct call *c)
{
    const char *root = (const char *)AT32(c->arguments[1]);
    uint32_t i;

    for (i = 0; i < sizeof s_paths / sizeof *s_paths && strcmp((char *)c->arguments[0], s_paths[i]); i++)
        ;
    CHECK(i < sizeof s_paths / sizeof *s_paths && !strcmp(root, s_roots[i]) && AT32(root - 8) == strlen(root));
}
static void full_path_env(int k)
{
    const char *path = SOME_PATH;

    strcpy(s_env.full, *path ? path : "C:\\empty");
    s_env.path_ok = rnd(5) != 0;
    s_env.volume_ok = rnd(5) != 0;
    s_env.volume_flags = rnd(8);
    s_env.find_ok = rnd(3) != 0;
    (void)k;
}
static void full_path(int k, struct call *call)
{
    new_app(k);
    full_path_env(k);
    call->count = 2;
    call->arguments[0] = heap(k, 0x104);
    declare(k, call->arguments[0], 0x104, AS_BYTES);
    call->arguments[1] = named(k, "rel\\name.txt");
}
static void pathed(const struct call *c)
{
    uint32_t all = s_env.path_ok && s_env.volume_ok, folds = all && !(s_env.volume_flags & 2), looks = all && !(s_env.volume_flags & 4);

    CHECK(calls_of("GetFullPathNameA", ~0u) == 1 && c->eax == all && calls_of("GetVolumeInformationA", ~0u) == s_env.path_ok);
    CHECK(calls_of("CharUpperA", ~0u) == folds && calls_of("FindFirstFileA", ~0u) == looks);
    CHECK(calls_of("FindClose", ~0u) == (looks && s_env.find_ok) && calls_of("free", ~0u) == s_env.path_ok);
}
static void throw_now(void) { _CxxThrowException(&s_thrown_cell, &s_unrelated_info); }
static void full_path_throws(int k, struct call *call)     /* the volume call throws: the funclet frees the CString */
{
    full_path(k, call);
    s_env.path_ok = 1;
    s_env.thrower = throw_now;
}
static void path_threw(const struct call *c) { CHECK(c->fault == CPP_THROW && calls_of("free", ~0u) == 1); }
static void recent_file(int k, struct call *call)
{
    uint32_t app = new_app(k);

    full_path_env(k);
    AT32(app + 0xac) = rnd(3) ? with_vtable(k, 0x20, s_list_vt) : 0;
    call->self = app;
    call->arguments[0] = named(k, "rel\\name.txt");
}
static void added(const struct call *c)
{
    uint32_t has = AT32(c->self + 0xac) != 0;

    CHECK(calls_of("slot add", ~0u) == has && calls_of("GetFullPathNameA", ~0u) == has);
}

/* --- the registry and the profile file --- */
static uint32_t profile_app(int k, uint32_t key, uint32_t profile)
{
    uint32_t app = new_app(k);

    AT32(app + 0x80) = key ? named(k, "company") : 0;
    AT32(app + 0x94) = profile ? named(k, "profile.ini") : 0;
    return app;
}
static void registry_key(int k, struct call *call)
{
    call->self = profile_app(k, 1, 1);
    s_reg.fails = rnd(3) ? 0 : 1u << rnd(3);
}
/* retail closes these keys, in this order */
static void closed(uint32_t count, const uint32_t *keys)
{
    uint32_t i, n = 0;

    for (i = 0; i < s_sides[RETAIL].call_count; i++)
        if (!strcmp(s_sides[RETAIL].calls[i].name, "RegCloseKey")) {
            CHECK(n < count && s_sides[RETAIL].calls[i].values[0] == keys[n]);
            n++;
        }
    CHECK(n == count);
}
static const uint32_t s_keys[] = {0x8000, 0x8001, 0x8002, 0x8003};
/* one value set in the section's key, as a DWORD, and that key closed next */
static void set_and_closed(const char *entry, uint32_t value)
{
    const struct call_entry *set = logged("RegSetValueExA");

    CHECK(calls_of("RegSetValueExA", 0x8003) == 1 && set->values[1] == hash(entry) && !set->values[2]);
    CHECK(set->values[3] == (REG_DWORD << 8 | 4) && set->values[4] == value);
    CHECK(!strcmp(set[1].name, "RegCloseKey") && set[1].values[0] == 0x8003);
    closed(4, s_keys);
}
static void key_opened(const struct call *c)
{
    CHECK(calls_of("RegOpenKeyExA", ~0u) == 1);
    if (!s_reg.fails) {
        CHECK(c->eax == 0x8002);
        closed(2, s_keys);
    }
}
static void section_key(int k, struct call *call)
{
    call->self = profile_app(k, 1, 1);
    s_reg.fails = rnd(3) ? 0 : 1u << rnd(4);
    call->arguments[0] = named(k, "Section");
}
static void section_opened(const struct call *c)
{
    CHECK(calls_of("RegOpenKeyExA", ~0u) == 1);
    if (!s_reg.fails) {
        CHECK(c->eax == 0x8003);
        closed(3, s_keys);
    }
}
static void profile_int(int k, struct call *call)
{
    call->self = profile_app(k, rnd(2), 1);
    s_reg.fails = rnd(4) ? 0 : 1u << rnd(4);
    s_reg.set_fails = !rnd(4);
    s_env.profile_ok = rnd(4) != 0;
    call->arguments[0] = named(k, "Section");
    call->arguments[1] = named(k, "Entry");
    call->arguments[2] = rnd(2) ? rnd(100) : 0x80000000u + rnd(100);
}
/* the profile file got this entry, as text */
static void filed(const char *section, const char *entry, uint32_t value, uint32_t file)
{
    const struct call_entry *write = logged("WritePrivateProfileStringA");
    char text[16];

    sprintf(text, "%d", (int)value);
    CHECK(write->values[0] == hash(section) && write->values[1] == hash(entry) && write->values[2] == hash(text));
    CHECK(write->values[3] == hash((const char *)file));
}
static void written(const struct call *c)
{
    CHECK(calls_of("WritePrivateProfileStringA", ~0u) == !AT32(c->self + 0x80) && calls_of("wsprintfA", ~0u) == !AT32(c->self + 0x80));
    if (!AT32(c->self + 0x80))
        filed((char *)c->arguments[0], (char *)c->arguments[1], c->arguments[2], AT32(c->self + 0x94));
    else if (!s_reg.fails) {
        set_and_closed((char *)c->arguments[1], c->arguments[2]);
        CHECK(c->eax == !s_reg.set_fails);
    }
}

/* #2725 and #5750: the application the module state names is the one whose preview pages are read */
static void exit_app(int k, struct call *call, uint32_t shell, uint32_t dll, uint32_t key, uint32_t pages)
{
    uint32_t app = profile_app(k, key, 1), info = shell ? heap(k, 0x20) : 0;

    call->self = app;
    if (info)
        AT32(info + 0x10) = shell == 5 ? 5 : rnd(5);
    AT32(app + 0xb0) = info;
    *(uint8_t *)(s_made[k][1] + 0x14) = dll;
    AT32(app + 0xb8) = pages;
    AT32(app + 0x3c) = rnd(1000);
    AT32(app + 0xac) = rnd(2) ? with_vtable(k, 0x20, s_list_vt) : 0;
    AT32(app + 0xc0) = rnd(2) ? U(unload_callback) : 0;
}
static void exit_registry(int k, struct call *call) { exit_app(k, call, rnd(2), 0, 1, 1 + rnd(9)); }
static void exit_file(int k, struct call *call) { exit_app(k, call, rnd(2), 0, 0, 1 + rnd(9)); }
static void exit_shell(int k, struct call *call) { exit_app(k, call, 5, 0, rnd(2), 1 + rnd(9)); }
static void exit_random(int k, struct call *call)
{
    uint32_t other, pages = rnd(2) ? 1 + rnd(9) : 0;

    exit_app(k, call, rnd(6), rnd(2), rnd(2), pages);
    other = heap(k, sizeof(struct fs98mfc_win_app));
    AT32(other + 0xb8) = 100 + rnd(100);
    AT32(s_made[k][1] + 4) = rnd(2) ? other : call->self;
    s_reg.fails = rnd(3) ? 0 : 1u << rnd(4);
}
static void exit_code(const struct call *c)
{
    CHECK(c->eax == AT32(c->self + 0x3c) && calls_of("unload", ~0u) == (AT32(c->self + 0xc0) != 0));
}
/* the application the module state names is the one the pages are read from */
static uint32_t pages(void) { return AT32(AT32(s_made[RETAIL][1] + 4) + 0xb8); }
static void exited_registry(const struct call *c)
{
    exit_code(c);
    set_and_closed("PreviewPages", pages());
    CHECK(!calls_of("WritePrivateProfileStringA", ~0u));
}
static void exited_file(const struct call *c)
{
    exit_code(c);
    CHECK(calls_of("WritePrivateProfileStringA", ~0u) == 1 && !calls_of("RegSetValueExA", ~0u));
    filed("Settings", "PreviewPages", pages(), AT32(c->self + 0x94));
}
static void exited_shell(const struct call *c)
{
    exit_code(c);
    CHECK(!calls_of("WritePrivateProfileStringA", ~0u) && !calls_of("RegSetValueExA", ~0u) && !calls_of("slot 0x10", ~0u));
}
static void save_profile(int k, struct call *call) { exit_random(k, call); }
static void saved_profile(const struct call *c)
{
    CHECK(calls_of("slot 0x10", ~0u) == (AT32(c->self + 0xac) != 0));
    if (!s_reg.fails)
        CHECK(calls_of("RegSetValueExA", ~0u) + calls_of("WritePrivateProfileStringA", ~0u) == (AT32(c->self + 0xb8) != 0));
}
static void exited(const struct call *c)
{
    uint32_t info = AT32(c->self + 0xb0), saves = (!info || AT32(info + 0x10) != 5) && !*(uint8_t *)(s_made[RETAIL][1] + 0x14);

    exit_code(c);
    CHECK(calls_of("slot 0x10", ~0u) == (saves && AT32(c->self + 0xac)));
    if (!saves)
        CHECK(!calls_of("RegSetValueExA", ~0u) && !calls_of("WritePrivateProfileStringA", ~0u));
    else if (!s_reg.fails)
        CHECK(calls_of("RegSetValueExA", ~0u) + calls_of("WritePrivateProfileStringA", ~0u) == (AT32(c->self + 0xb8) != 0));
}

/* --- start-up and exit --- */
/* the application's names: preset or empty, its title a resource's or not; `instance` is the module that holds it */
static uint32_t named_app(int k)
{
    uint32_t app = new_app(k), preset = rnd(3);

    AT32(app + 0x7c) = preset == 2 || (preset == 1 && rnd(2)) ? named(k, "given name") : 0;
    AT32(app + 0x8c) = preset == 2 || (preset == 1 && rnd(2)) ? named(k, "given exe") : 0;
    AT32(app + 0x90) = preset == 2 || (preset == 1 && rnd(2)) ? named(k, "given help") : 0;
    AT32(app + 0x94) = preset == 2 || (preset == 1 && rnd(2)) ? named(k, "given profile") : 0;
    AT32(s_made[k][1] + 0x10) = 0;
    return app;
}
static uint32_t some_instance(void) { return rnd(2) ? U(s_resources[rnd(4)]) : U(s_resources[RES_NONE]); }
static const char *const s_modules[] = {"C:\\FS98\\MFC42.DLL", "C:\\My.Dir\\flight.sim98.exe", "D:\\a.b\\name.v1.2.dll",
                                        "\\\\srv\\sh.are\\x.y.exe", "C:\\dir.d\\plain", "E:\\.hidden"};
static void some_module(void) { s_env.module_path = s_modules[rnd(sizeof s_modules / sizeof *s_modules)]; }
static void set_handles(int k, struct call *call)
{
    call->self = named_app(k);
    AT32(call->self + 0x6c) = some_instance();
    some_module();
}
/* the names made from the module's path, where none was given: cut at its last '.' */
static void named_after_module(uint32_t app)
{
    char path[0x104], name[0x104];
    const char *title, *slash;

    strcpy(path, s_env.module_path);
    *strrchr(path, '.') = 0;
    slash = strrchr(path, '\\');
    title = slash ? slash + 1 : path + 2;               /* "E:" has no separator after its colon */
    if (strncmp((char *)AT32(app + 0x8c), "given", 5))
        CHECK(!strcmp((char *)AT32(app + 0x8c), title));
    if (strncmp((char *)AT32(app + 0x90), "given", 5)) {
        sprintf(name, "%s.HLP", path);
        CHECK(!strcmp((char *)AT32(app + 0x90), name));
    }
    if (strncmp((char *)AT32(app + 0x94), "given", 5)) {
        sprintf(name, "%s.INI", title);
        CHECK(!strcmp((char *)AT32(app + 0x94), name));
    }
}
static void handles_set(const struct call *c)
{
    named_after_module(c->self);
    CHECK(AT32(c->self + 0x7c) && AT32(c->self + 0x8c) && AT32(c->self + 0x90) && AT32(c->self + 0x94));
    CHECK(AT32(s_made[RETAIL][1] + 0x10) == AT32(c->self + 0x7c) && AT32(s_made[RETAIL][1] + 8) == AT32(c->self + 0x6c));
}
static void installable(int k, uint32_t dll, int with_callback)
{
    uint32_t module = mstate(k), object = 0;

    *(uint8_t *)(module + 0x14) = dll;
    AT32(module + 8) = 0x00400000;
    GLOBAL(k, 0xcdc78) = 0;
    if (with_callback) {
        object = heap(k, 0x30);
        AT32(object) = IMAGE_AT(k, 0x98e7c);
        AT32(object + 0x14) = U(one_callback);
        CD1(k, 0x10ab, GLOBAL(k, 0xcbea0), 0);
    }
    (void)object;
    AT32(cd_thread_state(k) + 0x30) = 0;
}
static void install(int k, struct call *call)
{
    new_app(k);
    installable(k, 0, 0);
    s_made[k][2] = cd_thread_state(k);
    (void)call;
}
static void installed(const struct call *c)
{
    (void)c;
    CHECK(calls_of("SetWindowsHookExA", ~0u) == 1 && AT32(s_made[RETAIL][2] + 0x30) == 0x5f0000f4u && GLOBAL(RETAIL, 0xcdc78));
}
static void install_dll(int k, struct call *call) { install(k, call); *(uint8_t *)(s_made[k][1] + 0x14) = 1; }
static void not_installed(const struct call *c) { (void)c; CHECK(!calls_of("SetWindowsHookExA", ~0u) && !GLOBAL(RETAIL, 0xcdc78)); }
static void install_with_callback(int k, struct call *call)        /* the filter state is there, with a function to call */
{
    uint32_t cell, object;

    install(k, call);
    /* made as the CD's own installer makes it, then given its function */
    cell = IMAGE_AT(k, 0xcdc78);
    CD1(k, 0x10ab, cell, IMAGE_AT(k, 0xb906));
    object = AT32(cell);
    AT32(object + 0x14) = U(one_callback);
}
static void called_back(const struct call *c) { (void)c; CHECK(calls_of("callback", 0x00400000) == 1 && calls_of("SetWindowsHookExA", ~0u) == 1); }
static void factory(int k, struct call *call) { new_app(k); (void)call; }
static void filter_state_made(const struct call *c) { CHECK(c->eax && AT32(c->eax) == IMAGE_AT(RETAIL, 0x98e7c) && calls_of("LocalAlloc", 0x40) == 1); }
static void filter_data_made(const struct call *c) { CHECK(c->eax && AT32(c->eax) == IMAGE_AT(RETAIL, 0x9f9ec) && calls_of("LocalAlloc", 0x40) == 1); }

static void start(int k, struct call *call, int app, uint32_t dll)
{
    uint32_t self = named_app(k);

    AT32(s_made[k][1] + 4) = app ? self : 0;
    installable(k, dll, 0);
    s_sides[k].state.error_mode = rnd(2) ? 2 : 0;
    call->arguments[0] = some_instance();
    call->arguments[1] = 0;
    call->arguments[2] = named(k, "/switch");
    call->arguments[3] = rnd(10);
    some_module();
}
static void win_init(int k, struct call *call) { start(k, call, rnd(4) != 0, rnd(2)); }
static void started(const struct call *c)
{
    CHECK(c->eax == 1 && calls_of("SetErrorMode", 0) == 1 && AT32(s_made[RETAIL][1] + 8) == c->arguments[0]);
    CHECK(calls_of("SetWindowsHookExA", ~0u) == !*(uint8_t *)(s_made[RETAIL][1] + 0x14));
    CHECK(calls_of("GetModuleFileNameA", ~0u) == (AT32(s_made[RETAIL][1] + 4) != 0));
    CHECK((s_sides[RETAIL].state.error_mode & 0x8001) == 0x8001);
    if (AT32(s_made[RETAIL][1] + 4))
        named_after_module(AT32(s_made[RETAIL][1] + 4));
}
static void run_app(int k, struct call *call, int init, int instance, int window)
{
    start(k, call, 1, rnd(2));
    s_answer[k][0x8c / 4] = init;
    s_answer[k][0x58 / 4] = instance;
    s_answer[k][0x5c / 4] = 100 + rnd(100);
    s_answer[k][0x70 / 4] = 200 + rnd(100);
    AT32(s_made[k][0] + 0x20) = window ? with_vtable(k, 0x40, s_window_vt) : 0;
}
static void main_runs(int k, struct call *call) { run_app(k, call, 1, 1, rnd(2)); }
static void main_no_application(int k, struct call *call) { run_app(k, call, 0, 1, 1); }
static void main_no_instance(int k, struct call *call) { run_app(k, call, 1, 0, 1); }
static void main_no_window(int k, struct call *call) { run_app(k, call, 1, 0, 0); }
/* AfxWinTerm removes the filter hook AfxWinInit installed; a DLL has neither */
static void unhooked(void)
{
    uint32_t dll = *(uint8_t *)(s_made[RETAIL][1] + 0x14);

    CHECK(calls_of("SetWindowsHookExA", ~0u) == !dll && calls_of("UnhookWindowsHookEx", ~0u) == !dll);
    CHECK(dll || calls_of("UnhookWindowsHookEx", 0x5f0000f4u) == 1);
}
static void ran(const struct call *c) { unhooked(); CHECK(c->eax == s_answer[RETAIL][0x5c / 4] && calls_of("slot 0x5c", ~0u) == 1 && !calls_of("slot 0x70", ~0u)); }
static void ran_nothing(const struct call *c) { unhooked(); CHECK(c->eax == ~0u && !calls_of("slot 0x58", ~0u) && !calls_of("slot 0x70", ~0u)); }
static void ran_exit(const struct call *c)
{
    unhooked();
    CHECK(c->eax == s_answer[RETAIL][0x70 / 4] && !calls_of("slot 0x5c", ~0u) && calls_of("slot 0x70", ~0u) == 1);
    CHECK(calls_of("slot 0x60", ~0u) == (AT32(s_made[RETAIL][0] + 0x20) != 0));
}

static struct { uint32_t message_hook, cbt_hook, release, tooltip, mine, app; } s_term[2];
static void term(int k, struct call *call)
{
    uint32_t app = new_app(k), module = s_made[k][1], thread = cd_thread_state(k), tooltip = 0, i, n = rnd(4), at = 0;
    char *list = (char *)module + 0x3c;

    (void)call;
    for (i = 0; i < n; i++)
        at += sprintf(list + at, "Afx:%lu:%lu\n", (unsigned long)rnd(100), (unsigned long)i);
    list[at] = 0;
    declare(k, U(list), 64, AS_BYTES);
    AT32(module + 8) = 0x00400000;
    *(uint8_t *)(module + 0x14) = !rnd(3);
    AT32(app + 0x58) = rnd(2) ? U(release_app_library) : 0;
    if (!rnd(3))
        AT32(module + 4) = 0;
    if (rnd(2)) {
        tooltip = with_vtable(k, 0x40, s_window_vt);
        AT32(tooltip + 0x1c) = rnd(2) ? module : 0x1234;
    }
    AT32(thread + 0xcc) = tooltip;
    AT32(thread + 0x30) = rnd(2) ? 0x3000 : 0;
    AT32(thread + 0x2c) = rnd(2) ? 0x2c00 : 0;
    s_made[k][2] = thread;
    s_made[k][3] = n;
    s_term[k].message_hook = AT32(thread + 0x30);
    s_term[k].cbt_hook = AT32(thread + 0x2c);
    s_term[k].release = AT32(app + 0x58);
    s_term[k].tooltip = tooltip;
    s_term[k].mine = tooltip && AT32(tooltip + 0x1c) == module;
    s_term[k].app = AT32(module + 4) != 0;
}
static void terminated(const struct call *c)
{
    uint32_t module = s_made[RETAIL][1], thread = s_made[RETAIL][2], dll = *(uint8_t *)(module + 0x14);
    uint32_t hook = s_term[RETAIL].message_hook, cbt = s_term[RETAIL].cbt_hook, mine = s_term[RETAIL].mine;

    (void)c;
    CHECK(calls_of("UnregisterClassA", ~0u) == s_made[RETAIL][3] && !*(char *)(module + 0x3c));
    CHECK(calls_of("release app library", ~0u) == (s_term[RETAIL].app && s_term[RETAIL].release));
    CHECK(calls_of("slot 0x60", ~0u) == mine && calls_of("slot 4", ~0u) == mine && AT32(thread + 0xcc) == (mine ? 0 : s_term[RETAIL].tooltip));
    if (dll)            /* a DLL's: the hooks stay */
        CHECK(!calls_of("UnhookWindowsHookEx", ~0u) && AT32(thread + 0x30) == hook && AT32(thread + 0x2c) == cbt);
    else {
        CHECK(calls_of("UnhookWindowsHookEx", ~0u) == (uint32_t)(!!hook + !!cbt) && !AT32(thread + 0x30) && !AT32(thread + 0x2c));
        CHECK((!hook || calls_of("UnhookWindowsHookEx", hook) == 1) && (!cbt || calls_of("UnhookWindowsHookEx", cbt) == 1));
    }
}
static void temporary(int k, struct call *call)
{
    uint32_t module;

    new_app(k);
    module = s_made[k][1];
    call->self = with_vtable(k, 0x40, s_window_vt);
    AT32(call->self + 0x1c) = rnd(2) ? module : 0x1234;
}
static void deleted_temporary(const struct call *c)
{
    CHECK(c->eax == (AT32(c->self + 0x1c) == s_made[RETAIL][1]) && calls_of("slot 0x60", ~0u) == c->eax && calls_of("slot 4", ~0u) == c->eax);
}

/* --- the two objects the installer makes --- */
static void filter_state(int k, struct call *call)
{
    new_app(k);
    call->self = heap(k, 0x30);
    AT32(call->self + 8) = rnd(2) ? 0x10000000 : 0;
    AT32(call->self + 0x10) = rnd(2) ? U(one_callback) : 0;
}
static void filter_state_gone(const struct call *c)
{
    CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4) && calls_of("FreeLibrary", ~0u) == (AT32(c->self + 8) != 0) && calls_of("callback", 0) == (AT32(c->self + 0x10) != 0));
}
static void filter_state_throws(int k, struct call *call)
{
    filter_state(k, call);
    AT32(call->self + 0x10) = U(one_callback);
    s_slot_throws = 1;
}
static void state_threw(const struct call *c) { CHECK(c->fault == CPP_THROW && AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4)); }
static void __stdcall throwing_release(void) { _CxxThrowException(&s_thrown_cell, &s_unrelated_info); }
static void __stdcall plain_release(void) { note_message("data release", "v"); }
static void filter_data_with(int k, struct call *call, uint32_t release)
{
    uint32_t state = 0;

    new_app(k);
    call->self = heap(k, 4);
    if (release != 1) {
        state = heap(k, 0x30);
        AT32(state + 0x18) = release;
    }
    GLOBAL(k, 0xcdc78) = state;
}
static void filter_data(int k, struct call *call) { filter_data_with(k, call, rnd(3) ? U(plain_release) : rnd(2)); }
static void filter_data_gone(const struct call *c)
{
    uint32_t state = GLOBAL(RETAIL, 0xcdc78);

    CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4) && calls_of("data release", ~0u) == (state && AT32(state + 0x18) == U(plain_release)));
}
static void filter_data_throws(int k, struct call *call) { filter_data_with(k, call, U(throwing_release)); }
static void flagged_state(int k, struct call *call) { filter_state(k, call); call->arguments[0] = rnd(4); }
static void flagged_data(int k, struct call *call) { filter_data(k, call); call->arguments[0] = rnd(4); }
static void flagged_local(const struct call *c)
{
    CHECK(c->eax == c->self && calls_of("LocalFree", c->self) == (c->arguments[0] & 1));
    CHECK((c->arguments[0] & 1) || AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4));
}
static void global_handle(int k, struct call *call)
{
    new_app(k);
    s_env.global_locks = rnd(4);
    call->count = 1;
    call->arguments[0] = 0x9000 + rnd(100);
}
static void no_global(int k, struct call *call) { global_handle(k, call); call->arguments[0] = 0; }      /* eax is nobody's */
static void global_freed(const struct call *c)
{
    CHECK(calls_of("GlobalFree", c->arguments[0]) == (c->arguments[0] != 0) && calls_of("GlobalUnlock", ~0u) == (c->arguments[0] ? s_env.global_locks : 0));
}

/* --- mode real: both pointers set, a CBT hook installed, then #1184 and a message of MSGF_DIALOGBOX --- */
static void filter_real_shim(void)
{
    int k = s_active;
    MSG message = {0};

    message.message = 0x100 + s_seed % 100;
    message.wParam = s_seed % 1000;
    message.lParam = s_seed % 997;
    message.hwnd = (HWND)(0x00660000u + s_seed % 89);
    message.time = 1 + s_seed % 83;
    message.pt.x = 1 + s_seed % 79;
    message.pt.y = 1 + s_seed % 73;
    /* the CBT hook beside it: installed here, as its stub would; no window is made, so it is not called */
    s_sides[k].state.hook = new_handle(k);
    s_sides[k].state.hook_procedure = IMAGE_AT(k, 0x2eb2);
    CHECK((s_sides[k].real_hook = SetWindowsHookExA(WH_CBT, hook_thunk, NULL, GetCurrentThreadId())) != NULL);
    ((void (*)(void))internal_function(1184, k))();
    note_message("filtered", "nv", CallMsgFilterA(&message, MSGF_DIALOGBOX));
}
static void filter_real(int k, struct call *call)
{
    uint32_t app = new_app(k);

    installable(k, 0, 0);
    AT32(mthread(k) + 4) = with_vtable(k, 0x40, s_app_vt);
    s_made[k][2] = AT32(mthread(k) + 4);
    s_answer[k][0x78 / 4] = 1;
    (void)app;
    (void)call;
}
static void really_filtered(const struct call *c)
{
    const struct call_entry *message, *rest;

    (void)c;
    CHECK(calls_of("SetWindowsHookExA", WH_MSGFILTER) == 1 && calls_of("slot 0x78", s_made[RETAIL][2]) == 1 && calls_of("filtered", 1) == 1);
    CHECK(logged("slot 0x78")->values[1] == MSGF_DIALOGBOX);
    message = logged("message");
    rest = logged("message rest");
    CHECK(message->values[0] == 0x100 + s_seed % 100 && message->values[1] == s_seed % 1000 && message->values[2] == s_seed % 997);
    CHECK(rest->values[0] == 0x00660000u + s_seed % 89 && rest->values[1] == 1 + s_seed % 83 && rest->values[2] == 1 + s_seed % 79
          && rest->values[3] == 1 + s_seed % 73);
}

#define E(name, ordinal, popped, result, set, seen) {name, ordinal, popped, result, 0, 0, set, 1, {0}, NULL, NULL, 0, seen, 1}
#define I(name, popped, result, internal, set, seen) {name, 0, popped, result, 0, 0, set, 1, {0}, NULL, NULL, internal, seen, 1}
#define T(name, ordinal, popped, internal, set, seen) {name, ordinal, popped, 'v', 1, 0, set, 1, {0}, NULL, NULL, internal, seen, 1, 1}
#define ROWS_24C \
    E("#561 CWinApp(name)", 561, 4, 'p', construct_app, constructed), \
    I("5f40b3e7 CWinThread()", 0, 'p', 565, construct_thread, thread_made), \
    I("5f40b424 thread init", 0, 'v', 2020, construct_thread, thread_initialised), \
    I("5f4137f2 ~CWinThread", 0, 'v', 817, destroy_thread, thread_destroyed), \
    I("5f4137f2 its own thread", 0, 'v', 817, destroy_own_thread, thread_gone), \
    E("#2396 CWinThread::Delete", 2396, 0, 'v', delete_thread, thread_deleted), \
    E("#815 ~CWinApp", 815, 0, 'v', destroy_app, app_destroyed), \
    E("#815 all members", 815, 0, 'v', destroy_full_app, full_app_destroyed), \
    E("#815 a DLL's", 815, 0, 'v', destroy_dll_app, dll_app_destroyed), \
    T("#815 a member throws", 815, 0, 0, destroy_app_throws, destroy_throwing), \
    {"#815 second throw", 0, 0, 'n', 0, 0, nothing_set, 1, {0}, NULL, second_throw_app, 0, seen_terminated, 1}, \
    I("5f4184ee delete a thread", 4, 'p', 0x184ee, flagged_thread, flagged_freed), \
    I("5f47571f delete an app", 4, 'p', 0x7571f, flagged_app, flagged_freed), \
    {"#2554 DoWaitCursor", 2554, 4, 'v', 0, 0, wait_step, 5, {0}, NULL, NULL, 0, waited, 1}, \
    E("#3346 GetMainWnd", 3346, 0, 'p', main_window, got_window), \
    E("#3738 GetRuntimeClass", 3738, 0, 'p', just_app, class_returned), \
    I("5f47573b returns 1", 0, 'n', 3953, just_app, one_returned), \
    E("#3922 InitApplication", 3922, 0, 'n', maybe_manager, initialised), \
    E("#4486 OnDDECommand", 4486, 4, 'n', maybe_manager, dde), \
    E("#5199 OpenDocumentFile", 5199, 4, 'n', with_manager, opened), \
    E("#5731 SaveAllModified", 5731, 0, 'n', maybe_manager, saved_all), \
    E("#6375 WinHelp", 6375, 8, 'v', help, helped), \
    I("5f401114 current thread", 0, 'p', 1175, any_thread, current), \
    I("5f4029fb main window", 0, 'p', 0x29fb, any_thread, window_of_thread), \
    I("5f402eb2 the thread's", 12, 'n', 0x2eb2, filter_thread, filtered_thread), \
    I("5f402eb2 the app's", 12, 'n', 0x2eb2, filter_app, filtered_app), \
    I("5f402eb2 passed on", 12, 'n', 0x2eb2, filter_next, passed_on), \
    I("5f4044ec file title", 12, 'n', 1160, file_title, titled), \
    I("5f40c7c3 root", 8, 'v', 1174, root, rooted), \
    I("5f40c72a full path", 8, 'n', 1152, full_path, pathed), \
    T("5f40c72a the volume throws", 0, 8, 1152, full_path_throws, path_threw), \
    E("#1089 AddToRecentFileList", 1089, 4, 'v', recent_file, added), \
    I("5f409e97 registry key", 0, 'n', 2890, registry_key, key_opened), \
    I("5f409e51 section key", 4, 'n', 3761, section_key, section_opened), \
    I("5f418c1b write profile int", 12, 'n', 6402, profile_int, written), \
    E("#2725 registry", 2725, 0, 'n', exit_registry, exited_registry), \
    E("#2725 profile file", 2725, 0, 'n', exit_file, exited_file), \
    E("#2725 shell command 5", 2725, 0, 'n', exit_shell, exited_shell), \
    E("#2725 ExitInstance", 2725, 0, 'n', exit_random, exited), \
    I("5f413c06 save profile", 0, 'v', 5750, save_profile, saved_profile), \
    I("5f40b507 set handles", 0, 'v', 5923, set_handles, handles_set), \
    I("5f40b8ae install filter", 0, 'v', 1184, install, installed), \
    I("5f40b8ae a DLL", 0, 'v', 1184, install_dll, not_installed), \
    I("5f40b8ae with a callback", 0, 'v', 1184, install_with_callback, called_back), \
    I("5f40b906 filter state", 0, 'p', 2191, factory, filter_state_made), \
    I("5f40b91c filter data", 0, 'p', 2201, factory, filter_data_made), \
    I("5f40b4a4 AfxWinInit", 16, 'n', 1575, win_init, started), \
    E("#1576 AfxWinMain", 1576, 16, 'n', main_runs, ran), \
    E("#1576 InitApplication fails", 1576, 16, 'n', main_no_application, ran_nothing), \
    E("#1576 InitInstance fails", 1576, 16, 'n', main_no_instance, ran_exit), \
    E("#1576 no main window", 1576, 16, 'n', main_no_window, ran_exit), \
    I("5f413c27 AfxWinTerm", 0, 'v', 1577, term, terminated), \
    I("5f422183 delete temporary", 0, 'n', 2442, temporary, deleted_temporary), \
    I("5f414200 filter state gone", 0, 'v', 585, filter_state, filter_state_gone), \
    T("5f414200 its callback throws", 0, 0, 585, filter_state_throws, state_threw), \
    I("5f413b3f filter data gone", 0, 'v', 586, filter_data, filter_data_gone), \
    T("5f413b3f its release throws", 0, 0, 586, filter_data_throws, state_threw), \
    I("5f4141e5 delete the state", 4, 'p', 0x141e5, flagged_state, flagged_local), \
    I("5f413b24 delete the data", 4, 'p', 0x13b24, flagged_data, flagged_local), \
    I("5f4188f1 free a global", 4, 'n', 1178, global_handle, global_freed), \
    I("5f4188f1 free none", 4, 'v', 1178, no_global, global_freed)
#define EXPECTED_24C 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 5, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
#define ROWS_24C_REAL {"5f40b8ae filter, real", 0, 0, 'v', 0, 0, filter_real, 1, {0}, NULL, filter_real_shim, 1184, really_filtered, 1}
#define EXPECTED_24C_REAL 1
