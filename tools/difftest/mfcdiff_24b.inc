/* Story 2.4b: the ordinals and internals of the extension DLLs, CCmdTarget and AfxMessageBox. Included by mfcdiff.c after
 * mfcdiff_24a.inc, whose helpers and fixtures it uses. Each row asserts what retail did (`seen`). */

#define CD_CACHE 0xcbee8u
#define NO_ACCESS_AT(k) ((uint32_t)s_sides[k].arena + ARENA_SIZE + 0x40)

static uint32_t s_value[2];             /* what a fixture's handler or method returns */

static uint32_t side_export(int k, uint32_t ordinal)
{
    return U(GetProcAddress(k == OURS ? s_ours : s_sides[RETAIL].module, (const char *)ordinal));
}
static uint32_t slot_entry(int k, uint32_t data, uint32_t slot) { (void)k; return AT32(data + 0x10) + slot * 8; }
static uint32_t threads_record(int k, uint32_t thread) { return *tls_of(k, thread); }
static int in_list(uint32_t head, uint32_t item, uint32_t next_offset)
{
    for (; head; head = AT32(head + next_offset))
        if (head == item)
            return 1;
    return 0;
}

/* --- #266 and #342 --- */
static void class_init(int k, struct call *call)
{
    uint32_t state = cd_module_state(k);

    s_made[k][0] = state;
    AT32(state + 0x20) = rnd(2) ? heap(k, 0x18) : 0;
    s_made[k][1] = AT32(state + 0x20);
    call->self = heap(k, 4);
    call->arguments[0] = heap(k, 0x18);
}
static void seen_class_init(const struct call *c)
{
    uint32_t state = s_made[RETAIL][0];

    CHECK(c->eax == c->self && AT32(state + 0x20) == c->arguments[0] && AT32(c->arguments[0] + AT32(state + 0x24)) == s_made[RETAIL][1]);
    CHECK(calls_of("EnterCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(0))) == 1 && calls_of("LeaveCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(0))) == 1);
}
static uint32_t extension_block(int k, uint32_t initialized, uint32_t module)
{
    uint32_t block = heap(k, 0x14);

    AT32(block) = initialized;
    AT32(block + 4) = module;
    AT32(block + 8) = module + 1;
    AT32(block + 0xc) = 0x1111 + rnd(64);
    AT32(block + 0x10) = 0x2222 + rnd(64);
    return block;
}
static void new_library(int k, struct call *call)
{
    uint32_t state = cd_module_state(k);

    s_made[k][0] = state;
    AT32(state + 0x1048) = rnd(2) ? heap(k, 0x40) : 0;
    s_made[k][1] = AT32(state + 0x1048);
    call->self = heap(k, 0x40);
    memset((void *)call->self, 0xa5, 0x40);
    call->arguments[0] = extension_block(k, 1, 0x40000 + rnd(64));
    call->arguments[1] = rnd(3);
}
static void seen_library(const struct call *c)
{
    uint32_t state = s_made[RETAIL][0], block = c->arguments[0], s = c->self;

    CHECK(c->eax == s && AT32(s) == IMAGE_AT(RETAIL, 0xa833c) && AT32(s + 4) == 1 && AT32(s + 0x14) == 1 && AT32(s + 0x1c) == state);
    CHECK(AT32(s + 0x20) == AT32(block + 4) && AT32(s + 0x24) == AT32(block + 8) && AT32(s + 0x28) == AT32(block + 0xc) && AT32(s + 0x30) == AT32(block + 0x10));
    CHECK(AT32(s + 0x2c) == 0x14 && AT32(s + 0x34) == 0x20 && AT32(s + 0x38) == c->arguments[1] && AT32(s + 0x3c) == s_made[RETAIL][1]);
    CHECK(AT32(state + 0x1048) == s && calls_of("EnterCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(0))) == 1);
}
/* the list's next offset leads into the no-access page: #1000 faults and the funclet destroys the CCmdTarget */
static void library_faults(int k, struct call *call)
{
    new_library(k, call);
    AT32(s_made[k][0] + 0x104c) = NO_ACCESS_AT(k) - call->self;
}
static void seen_library_faults(const struct call *c)
{
    CHECK(c->fault == EXCEPTION_ACCESS_VIOLATION && AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4) && !AT32(c->self + 0x1c));
    CHECK(*lock_count_at(RETAIL, 0) == LOCK_WAS(RETAIL, 0) + 1);
}

/* --- #1182, #1183, #1637 --- */
static void new_extension(int k, struct call *call)
{
    uint32_t state = cd_module_state(k), i;

    s_made[k][0] = state;
    for (i = 0; i < 4; i++)
        AT32(state + 0x1c + 4 * i) = 0x500 + 16 * i + rnd(16);       /* +0x1c, +0x20, +0x24, +0x28 */
    AT32(state + 0x2c) = 0x600 + rnd(16);
    s_made[k][1] = AT32(state + 0x20);
    s_made[k][2] = AT32(state + 0x2c);
    call->arguments[0] = extension_block(k, 0, 0);
    call->arguments[1] = 0x40000 + rnd(64);
}
static void seen_extension(const struct call *c)
{
    uint32_t state = s_made[RETAIL][0], block = c->arguments[0];

    CHECK(c->eax == 1 && AT32(block) == 1 && AT32(block + 4) == c->arguments[1] && AT32(block + 8) == c->arguments[1]);
    CHECK(AT32(block + 0xc) == s_made[RETAIL][1] && AT32(block + 0x10) == s_made[RETAIL][2]);
    CHECK(AT32(state + 0x20) == AT32(state + 0x1c) && AT32(state + 0x2c) == AT32(state + 0x28));
}
/* two slots in use: one without an owner, one with; a third freed and without one */
static uint32_t owned_slots(int k)
{
    uint32_t data = cd_slot_data(k), i;

    for (i = 0; i < 3; i++)
        s_made[k][i] = cd_new_slot(k);
    AT32(slot_entry(k, data, s_made[k][0]) + 4) = 0;
    AT32(slot_entry(k, data, s_made[k][1]) + 4) = 0x50000;
    AT32(slot_entry(k, data, s_made[k][2]) + 4) = 0;
    AT32(slot_entry(k, data, s_made[k][2])) &= ~1u;
    s_made[k][3] = data;
    return data;
}
static void seen_owners(uint32_t module)
{
    uint32_t data = s_made[RETAIL][3];

    CHECK(AT32(slot_entry(RETAIL, data, s_made[RETAIL][0]) + 4) == module && AT32(slot_entry(RETAIL, data, s_made[RETAIL][1]) + 4) == 0x50000);
    CHECK(!AT32(slot_entry(RETAIL, data, s_made[RETAIL][2]) + 4));
    CHECK(calls_of("EnterCriticalSection", data + 0x1c) == 1 && calls_of("LeaveCriticalSection", data + 0x1c) == 1);
}
static void old_extension(int k, struct call *call)
{
    owned_slots(k);
    call->arguments[0] = extension_block(k, 1, 0x1234);
    call->arguments[1] = 0x40000 + rnd(64);
}
static void seen_old_extension(const struct call *c)
{
    CHECK(c->eax == 1 && AT32(c->arguments[0] + 4) == 0x1234);
    seen_owners(c->arguments[1]);
}
static void own_slots(int k, struct call *call) { owned_slots(k); call->arguments[0] = 0x40000 + rnd(64); }
static void seen_own_slots(const struct call *c) { seen_owners(c->arguments[0]); }
static void assign_module(int k, struct call *call) { call->self = owned_slots(k); call->arguments[0] = 0x40000 + rnd(64); }
static void own_no_slots(int k, struct call *call) { cd_slot_data(k); GLOBAL(k, 0xcbea0) = 0; call->arguments[0] = 0x40000; }
static void seen_no_slots(const struct call *c) { (void)c; CHECK(!calls_of("EnterCriticalSection", ~0u)); }

/* --- #1200 --- */
static int __attribute__((thiscall)) fake_message_box(uint32_t self, uint32_t text, uint32_t type, uint32_t help)
{
    note_message("virtual DoMessageBox", "ppnnv", self, text, type, help);
    return s_value[s_active];
}
static const void *s_app_vtable[41] = {[FS98MFC_WIN_APP_DO_MESSAGE_BOX / 4] = (void *)fake_message_box};
static void message_box(int k, struct call *call)
{
    uint32_t state = cd_module_state(k), app = heap(k, 8);

    s_value[k] = 1 + rnd(1000);
    AT32(app) = U(s_app_vtable);
    AT32(state + 4) = app;
    call->arguments[0] = heap(k, 8);
    call->arguments[1] = rnd(64);
    call->arguments[2] = 100 + rnd(1000);
}
static void seen_message_box(const struct call *c)
{
    CHECK(c->eax == s_value[RETAIL] && calls_of("virtual DoMessageBox", ~0u) == 1);
}

/* --- thread values of two modules on two threads: #2427, #2428, #1254, #1253 --- */
#define MODULE_A 0x40000u
#define MODULE_B 0x50000u
/* slot [0] is A's, [1] B's. Thread 0 has a value of each (and the CD's own, unowned); thread 1 has one of A alone. */
static uint32_t two_modules(int k)
{
    uint32_t data = cd_slot_data(k), thread;

    s_made[k][0] = cd_new_slot(k);
    s_made[k][1] = cd_new_slot(k);
    AT32(slot_entry(k, data, s_made[k][0]) + 4) = MODULE_A;
    AT32(slot_entry(k, data, s_made[k][1]) + 4) = MODULE_B;
    for (thread = 0; thread < 2; thread++) {
        s_sides[k].state.thread = thread;
        s_made[k][2 + thread] = fake(k, 8);
        CD2(k, 0x95d9, data, s_made[k][0], s_made[k][2 + thread]);
        if (!thread)
            CD2(k, 0x95d9, data, s_made[k][1], fake(k, 8));
    }
    s_sides[k].state.thread = 0;
    return data;
}
static uint32_t s_records[2][2];
static void keep_records(int k) { s_records[k][0] = threads_record(k, 0); s_records[k][1] = threads_record(k, 1); }
static uint32_t list_head(int k) { return AT32(GLOBAL(k, 0xcbea0) + 0x14); }
/* module A, every thread: thread 1's record goes, and the calling thread's TLS value is cleared though its record stays */
static void seen_a_gone_all(void)
{
    CHECK(calls_of("virtual delete", ~0u) == 2);
    CHECK(in_list(list_head(RETAIL), s_records[RETAIL][0], 4) && !in_list(list_head(RETAIL), s_records[RETAIL][1], 4));
    CHECK(!*tls_of(RETAIL, 0) && *tls_of(RETAIL, 1) == s_records[RETAIL][1]);
    CHECK(calls_of("TlsSetValue", ~0u) == 1 && !AT32(AT32(s_records[RETAIL][0] + 0xc) + 4 * s_made[RETAIL][0]));
    CHECK(AT32(AT32(s_records[RETAIL][0] + 0xc) + 4 * s_made[RETAIL][1]));
}
static void delete_values_all(int k, struct call *call)
{
    call->self = two_modules(k);
    keep_records(k);
    call->arguments[0] = MODULE_A;
    call->arguments[1] = 1;
}
static void seen_delete_all(const struct call *c) { (void)c; seen_a_gone_all(); }
static void delete_values_thread(int k, struct call *call) { delete_values_all(k, call); call->arguments[1] = 0; }
static void seen_delete_thread(const struct call *c)
{
    (void)c;
    CHECK(calls_of("virtual delete", ~0u) == 1 && in_list(list_head(RETAIL), s_records[RETAIL][0], 4) && in_list(list_head(RETAIL), s_records[RETAIL][1], 4));
    CHECK(!calls_of("TlsSetValue", ~0u) && *tls_of(RETAIL, 0) == s_records[RETAIL][0]);
}
static void delete_values_none(int k, struct call *call)
{
    delete_values_thread(k, call);
    *tls_of(k, 0) = 0;
}
static void seen_delete_none(const struct call *c) { (void)c; CHECK(!calls_of("virtual delete", ~0u) && calls_of("LeaveCriticalSection", ~0u) == 1); }
/* one record, of every module (0): the CD's own values are deleted too and the record goes */
static void delete_record(int k, struct call *call)
{
    call->self = two_modules(k);
    keep_records(k);
    call->arguments[0] = s_records[k][rnd(2)];
    call->arguments[1] = 0;
}
static void seen_delete_record(const struct call *c)
{
    CHECK(calls_of("virtual delete", ~0u) >= 1 && !in_list(list_head(RETAIL), c->arguments[0], 4) && !*tls_of(RETAIL, 0));
    CHECK(calls_of("LocalFree", ~0u) >= 2);
}
static void delete_record_kept(int k, struct call *call)
{
    delete_record(k, call);
    call->arguments[0] = s_records[k][0];
    call->arguments[1] = MODULE_A;
}
static void seen_record_kept(const struct call *c)
{
    CHECK(calls_of("virtual delete", ~0u) == 1 && in_list(list_head(RETAIL), c->arguments[0], 4) && !calls_of("TlsSetValue", ~0u));
}
static void delete_record_short(int k, struct call *call)     /* a count of 1: nothing to look at, freed */
{
    delete_record_kept(k, call);
    AT32(call->arguments[0] + 8) = 1;
}
static void seen_record_short(const struct call *c)
{
    CHECK(!calls_of("virtual delete", ~0u) && !in_list(list_head(RETAIL), c->arguments[0], 4));
}
static void delete_module(int k, struct call *call)
{
    two_modules(k);
    keep_records(k);
    call->arguments[0] = MODULE_A;
    call->arguments[1] = 1;
}
static void seen_delete_module(const struct call *c) { (void)c; seen_a_gone_all(); }
static void delete_module_none(int k, struct call *call) { delete_module(k, call); GLOBAL(k, 0xcbea0) = 0; }
static void seen_module_none(const struct call *c) { (void)c; CHECK(!calls_of("virtual delete", ~0u) && !calls_of("EnterCriticalSection", ~0u)); }

/* libraries of the two modules in the chain, thread values and a used message cache; fake libraries, whose delete is logged */
static void chain_of(int k, struct call *call, uint32_t all, uint32_t initialized)
{
    uint32_t state = cd_module_state(k), head = 0, i, n = 2 + rnd(3), of_a = 0;

    two_modules(k);
    keep_records(k);
    for (i = 0; i < n; i++) {
        uint32_t library = fake(k, 0x40), module = i == 0 ? MODULE_A : i == 1 || rnd(2) ? MODULE_B : MODULE_A;

        of_a += module == MODULE_A;
        AT32(library + 0x20) = module;
        AT32(library + 0x3c) = head;
        head = library;
    }
    AT32(state + 0x1048) = head;
    memset((void *)IMAGE_AT(k, CD_CACHE), 0x5a, 0x1800);
    s_made[k][3] = all ? n : of_a;
    call->arguments[0] = extension_block(k, initialized, MODULE_A);
    call->arguments[1] = all;
}
static void term_own(int k, struct call *call) { chain_of(k, call, 0, 1); }
static void term_all(int k, struct call *call) { chain_of(k, call, 1, 1); }
static void term_not_set_up(int k, struct call *call) { chain_of(k, call, rnd(2), 0); }
static void seen_term(const struct call *c)
{
    uint32_t i, libraries = 0;

    for (i = 0; i < s_sides[RETAIL].call_count; i++)       /* a library's delete has flag 1, as a thread value's: by the block's size */
        libraries += !strcmp(s_sides[RETAIL].calls[i].name, "virtual delete") && find_block(RETAIL, s_sides[RETAIL].calls[i].values[0])->size == 0x40;
    CHECK(libraries == s_made[RETAIL][3] && AT32(c->arguments[0]) == 1);
    CHECK(calls_of("virtual delete", ~0u) == libraries + 2 && !in_list(list_head(RETAIL), s_records[RETAIL][1], 4) && !*tls_of(RETAIL, 0));
    CHECK(!AT32(IMAGE_AT(RETAIL, CD_CACHE)) && !AT32(IMAGE_AT(RETAIL, CD_CACHE) + 0x17fc));
    CHECK(calls_of("LeaveCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(0))) == 1);
}
static void seen_not_set_up(const struct call *c)
{
    (void)c;
    CHECK(!calls_of("virtual delete", ~0u) && !calls_of("EnterCriticalSection", ~0u) && AT32(IMAGE_AT(RETAIL, CD_CACHE)) == 0x5a5a5a5a);
}
static void used_cache(int k, struct call *call) { (void)call; s_active = k; memset((void *)IMAGE_AT(k, CD_CACHE), 0x5a, 0x1804); }
static void seen_cache(const struct call *c)
{
    (void)c;
    CHECK(!AT32(IMAGE_AT(RETAIL, CD_CACHE)) && !AT32(IMAGE_AT(RETAIL, CD_CACHE) + 0x17fc) && AT32(IMAGE_AT(RETAIL, CD_CACHE) + 0x1800) == 0x5a5a5a5a);
}

/* --- #5589, #655, 413e69 --- */
static void list_of(int k, struct call *call, uint32_t n, uint32_t which)     /* which: n is none of them */
{
    uint32_t items[4], i;

    s_active = k;
    call->self = heap(k, 8);
    AT32(call->self + 4) = 8;
    for (i = 0; i < 4; i++) {
        items[i] = heap(k, 16);
        AT32(items[i] + 8) = 0;
    }
    for (i = n; i--;) {
        AT32(items[i] + 8) = AT32(call->self);
        AT32(call->self) = items[i];
    }
    call->arguments[0] = items[which < n ? which : 3];
    s_made[k][0] = which < n ? AT32(items[which] + 8) : 0;
    s_made[k][1] = which && which < n ? items[which - 1] : 0;
}
static void remove_from_empty(int k, struct call *call) { list_of(k, call, 0, 0); }
static void remove_first(int k, struct call *call) { list_of(k, call, 1 + rnd(3), 0); }
static void remove_later(int k, struct call *call) { uint32_t which = 1 + rnd(2); list_of(k, call, 3, which); }
static void remove_missing(int k, struct call *call) { list_of(k, call, 1 + rnd(3), 4); }
static void seen_not_removed(const struct call *c) { CHECK(!c->eax); }
static void seen_first_removed(const struct call *c) { CHECK(c->eax == 1 && AT32(c->self) == s_made[RETAIL][0]); }
static void seen_later_removed(const struct call *c) { CHECK(c->eax == 1 && AT32(s_made[RETAIL][1] + 8) == s_made[RETAIL][0]); }
/* libraries made by the CD's #342: the one to destroy is not the head */
static void destroy_library(int k, struct call *call)
{
    uint32_t state = cd_module_state(k), first = heap(k, 0x40), second = heap(k, 0x40);

    AT32(state + 0x1048) = 0;
    ((this2_fn *)IMAGE_AT(k, 0xb6f6))(first, extension_block(k, 1, MODULE_A), 0);
    ((this2_fn *)IMAGE_AT(k, 0xb6f6))(second, extension_block(k, 1, MODULE_B), 0);
    call->self = first;
    s_made[k][0] = state;
    s_made[k][1] = second;
}
static void delete_library(int k, struct call *call) { destroy_library(k, call); call->arguments[0] = rnd(2); }
static void seen_unlinked(const struct call *c)
{
    uint32_t state = s_made[RETAIL][0], second = s_made[RETAIL][1];

    CHECK(AT32(state + 0x1048) == second && !AT32(second + 0x3c));
    CHECK(calls_of("EnterCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(0))) == 1);
    (void)c;
}
static void seen_library_gone(const struct call *c)
{
    seen_unlinked(c);
    CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4) && !AT32(c->self + 0x1c));
}
static void seen_library_deleted(const struct call *c)
{
    CHECK(c->eax == c->self && calls_of("free", c->self) == c->arguments[0]);
    if (c->arguments[0])
        seen_unlinked(c);
    else
        seen_library_gone(c);
}
static void destroy_library_faults(int k, struct call *call) { destroy_library(k, call); AT32(s_made[k][0] + 0x1048) = NO_ACCESS_AT(k); }
static void seen_destroy_faults(const struct call *c)
{
    CHECK(c->fault == EXCEPTION_ACCESS_VIOLATION && AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4) && !AT32(c->self + 0x1c));
}

/* --- CCmdTarget: construction and destruction --- */
static void raw_target(int k, struct call *call)
{
    cd_module_state(k);
    call->self = heap(k, 0x20);
    memset((void *)call->self, 0xa5, 0x20);
}
static void seen_target_made(const struct call *c)
{
    CHECK(c->eax == c->self && AT32(c->self) == IMAGE_AT(RETAIL, 0x9dc3c) && AT32(c->self + 4) == 1 && !AT32(c->self + 0x10) && AT32(c->self + 0x14) == 1);
    CHECK(AT32(c->self + 0x1c) == GLOBAL(RETAIL, CD_MODULE_CELL));
}
static void raw_target_no_state(int k, struct call *call)       /* #1168 has to make the state, and cannot */
{
    uint32_t state = cd_thread_state(k);

    AT32(state + 4) = 0;
    GLOBAL(k, CD_MODULE_CELL) = 0;
    call->self = heap(k, 0x20);
    memset((void *)call->self, 0xa5, 0x20);
    call->fail_import = FAIL_LOCAL_ALLOC;
}
static void seen_target_thrown(const struct call *c)
{
    seen_memory_thrown(c);
    CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4) && AT32(c->self + 4) == 0xa5a5a5a5);
}
static const void *s_dispatch_vtable[8] = {[7] = (void *)fake_window};
static void target_of(uint32_t self, uint32_t dispatch)
{
    AT32(self) = 0x1234;
    AT32(self + 0x10) = dispatch ? U(s_dispatch_vtable) : 0;
    AT32(self + 0x1c) = 0x4321;
}
static void old_target(int k, struct call *call) { raw_target(k, call); target_of(call->self, 0); }
static void old_target_dispatch(int k, struct call *call) { raw_target(k, call); target_of(call->self, 1); }
static void old_target_throws(int k, struct call *call) { old_target_dispatch(k, call); s_throws[k] = 1; }
static void seen_destroyed(const struct call *c) { CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4) && !AT32(c->self + 0x1c) && !calls_of("virtual DestroyWindow", ~0u)); }
static void seen_dispatch_released(const struct call *c)
{
    CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4) && !AT32(c->self + 0x1c) && calls_of("virtual DestroyWindow", c->self + 0x10) == 1);
}
static void seen_destroy_thrown(const struct call *c)
{
    CHECK(c->fault == CPP_THROW && AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4) && AT32(c->self + 0x1c) == 0x4321);
}
static void targets(int k, struct call *call, uint32_t flags)
{
    uint32_t base, i, n = 1 + rnd(3);

    s_active = k;
    base = heap(k, 4 + 3 * 0x20);
    AT32(base) = n;
    for (i = 0; i < 3; i++)
        target_of(base + 4 + i * 0x20, 1);
    call->self = base + 4;
    call->arguments[0] = flags;
    s_made[k][0] = flags & 2 ? n : 1;
}
static void delete_target(int k, struct call *call) { raw_target(k, call); target_of(call->self, 1); call->arguments[0] = rnd(2); s_made[k][0] = 1; }
static void delete_targets(int k, struct call *call) { targets(k, call, 2 | rnd(2)); }
static void seen_targets_deleted(const struct call *c)
{
    uint32_t block = c->arguments[0] & 2 ? c->self - 4 : c->self;

    CHECK(c->eax == c->self && calls_of("virtual DestroyWindow", ~0u) == s_made[RETAIL][0]);
    CHECK(calls_of("free", block) == (c->arguments[0] & 2 ? 1 : c->arguments[0]));
}
static void delete_targets_throw(int k, struct call *call) { targets(k, call, 2); AT32(call->self - 4) = 3; s_throws[k] = 1; }
static void seen_targets_thrown(const struct call *c)        /* the first of the three throws: the others are destroyed all the same */
{
    CHECK(c->fault == CPP_THROW && calls_of("virtual DestroyWindow", ~0u) == 3 && !calls_of("free", ~0u) && AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4));
}

/* Two of the three throw: the second ends the program (retail: MSVCRT's terminate, stubbed to leave with TERMINATED). Each side
 * runs it once, in a process of its own (mode "second-throw"). */
#define TERMINATED 77
static void app_throws_twice(int k, struct call *call);        /* mfcdiff_24c.inc */
/* #815's case. Wine's builtin runtime lets an exception out of a funclet pass, so retail's frames are given the CD's own
 * __CxxFrameHandler (MSVCRT.DLL, copied beside the harness as MSVCRTCD.DLL). It calls that runtime's terminate(), which is not the
 * import, so its handler leaves the same way. */
static void __cdecl leave_terminated(void) { TerminateProcess(GetCurrentProcess(), TERMINATED); }
static void retail_on_the_cd_runtime(void)
{
    HMODULE runtime = LoadLibraryA("MSVCRTCD.DLL");
    IMAGE_IMPORT_DESCRIPTOR *import = directory(s_sides[RETAIL].module, IMAGE_DIRECTORY_ENTRY_IMPORT);
    uint8_t *base = (uint8_t *)s_sides[RETAIL].module;
    void (*(__cdecl *set_terminate)(void (__cdecl *)(void)))(void);
    uint32_t handler, found = 0;
    DWORD old;

    CHECK(runtime);
    handler = U(GetProcAddress(runtime, "__CxxFrameHandler"));
    set_terminate = (void *)GetProcAddress(runtime, "?set_terminate@@YAP6AXXZP6AXXZ@Z");
    CHECK(handler && set_terminate);
    for (; import->Name; import++) {
        uint32_t *names = (void *)(base + import->OriginalFirstThunk), *slots = (void *)(base + import->FirstThunk);

        for (; *names; names++, slots++)
            if (!(*names >> 31) && !strcmp((char *)base + *names + 2, "__CxxFrameHandler")) {
                CHECK(VirtualProtect(slots, 4, PAGE_READWRITE, &old));
                *slots = handler;
                found++;
            }
    }
    CHECK(found == 1);
    set_terminate(leave_terminated);
}
static void second_throw_child(int n)        /* n: the side, plus 2 for #815's case */
{
    struct call call;
    int k = n & 1;

    s_second_throw = 1;
    memset(&call, 0, sizeof call);
    s_active = k;
    if (n < 2) {
        targets(k, &call, 2);
        AT32(call.self - 4) = 3;
        s_throws[k] = 2;
        call.function = internal_function(0x8dc31, k);
        call.count = 1;
    } else {
        if (k == RETAIL)
            retail_on_the_cd_runtime();
        app_throws_twice(k, &call);
        call.function = U(GetProcAddress(k == OURS ? s_ours : s_sides[RETAIL].module, (const char *)815));
    }
    mfc_call(&call);
    TerminateProcess(GetCurrentProcess(), 1);
}
static uint32_t child_exit(int n)
{
    static uint32_t exited[4];          /* the exit code + 1 */
    int k = n;

    if (!exited[k]) {
        SECURITY_ATTRIBUTES inherit = {sizeof inherit, NULL, TRUE};
        STARTUPINFOA start = {.cb = sizeof start, .dwFlags = STARTF_USESTDHANDLES};
        PROCESS_INFORMATION child;
        char path[MAX_PATH], command[MAX_PATH + 32];
        DWORD code;

        start.hStdOutput = start.hStdError = CreateFileA("NUL", GENERIC_WRITE, FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, NULL);
        CHECK(GetModuleFileNameA(NULL, path, sizeof path));
        snprintf(command, sizeof command, "\"%s\" second-throw %d", path, k);
        CHECK(CreateProcessA(path, command, NULL, NULL, TRUE, 0, NULL, NULL, &start, &child));
        CHECK(WaitForSingleObject(child.hProcess, 60000) == WAIT_OBJECT_0 && GetExitCodeProcess(child.hProcess, &code));
        CloseHandle(child.hProcess);
        CloseHandle(child.hThread);
        CloseHandle(start.hStdOutput);
        exited[k] = code + 1;
    }
    return exited[k] - 1;
}
static uint32_t __cdecl second_throw(void) { return child_exit(s_active); }
static uint32_t __cdecl second_throw_app(void) { return child_exit(2 + s_active); }
static void nothing_set(int k, struct call *call) { (void)k; (void)call; }
static void seen_terminated(const struct call *c) { CHECK(c->eax == TERMINATED); }

/* --- #2237: new CWnd --- */
static void new_wnd(int k, struct call *call) { (void)call; cd_module_state(k); }
static void seen_new_wnd(const struct call *c)
{
    CHECK(c->eax && AT32(c->eax) == IMAGE_AT(RETAIL, WND_VTABLE) && calls_of("malloc", 0x40) == 1);
}
static void new_wnd_throws(int k, struct call *call)         /* the constructor's #1168 cannot make the state */
{
    uint32_t state = cd_thread_state(k);

    AT32(state + 4) = 0;
    GLOBAL(k, CD_MODULE_CELL) = 0;
    call->fail_import = FAIL_LOCAL_ALLOC;
}
static void seen_new_wnd_thrown(const struct call *c) { seen_memory_thrown(c); CHECK(calls_of("malloc", 0x40) == 1 && calls_of("free", ~0u) == 1); }
static void new_wnd_none(int k, struct call *call)           /* no handler: #823 returns 0 and no constructor runs */
{
    cd_module_state(k);
    AT32(((uint32_t (*)(void))IMAGE_AT(k, 0x10fd))() + 0x28) = 0;
    call->fail_at = 1;
}
static void seen_new_wnd_none(const struct call *c) { CHECK(!c->eax && s_failed[RETAIL] == 1 && calls_of("malloc", ~0u) == 1); }

/* --- message maps: handlers that log, maps of the two sides, a target whose slots log --- */
static uint32_t s_maps[2][2], s_flag[2];
static uint32_t __cdecl base_of_first(void) { note_message("base map", "v"); return s_maps[s_active][1]; }
static uint32_t __cdecl base_of_last(void) { note_message("base map", "v"); return 0; }
static uint32_t __attribute__((thiscall)) handler0(uint32_t self) { note_message("handler0", "pv", self); return s_value[s_active]; }
static uint32_t __attribute__((thiscall)) handler1(uint32_t self, uint32_t a) { note_message("handler1", "ppv", self, a); return s_value[s_active]; }
static uint32_t __attribute__((thiscall)) handler2(uint32_t self, uint32_t a, uint32_t b) { note_message("handler2", "pppv", self, a, b); return s_value[s_active]; }
static uint32_t __attribute__((thiscall)) handler3(uint32_t self, uint32_t a, uint32_t b, uint32_t c)
{
    note_message("handler3", "ppppv", self, a, b, c);
    return s_value[s_active];
}
static uint32_t __attribute__((thiscall)) update1(uint32_t self, uint32_t ui)
{
    note_message("handler1", "ppv", self, ui);
    AT32(ui + 0x1c) = s_flag[s_active];
    return 0x99;
}
static uint32_t __attribute__((thiscall)) update2(uint32_t self, uint32_t ui, uint32_t id)
{
    note_message("handler2", "pppv", self, ui, id);
    AT32(ui + 0x1c) = s_flag[s_active];
    return 0x99;
}
static uint32_t __attribute__((thiscall)) get_message_map(uint32_t self) { note_message("virtual GetMessageMap", "pv", self); return s_maps[s_active][0]; }
static uint32_t __attribute__((thiscall)) get_interface_map(uint32_t self) { note_message("virtual GetInterfaceMap", "pv", self); return s_maps[s_active][0]; }
static uint32_t __attribute__((thiscall)) creator(uint32_t self, uint32_t target, uint32_t id, uint32_t extra, uint32_t info)
{
    note_message("virtual creator", "pppppv", self, target, id, extra, info);
    return s_value[s_active];
}
static const void *s_target_vtable[16] = {[1] = (void *)fake_delete, [12] = (void *)get_message_map, [13] = (void *)get_interface_map};
static const void *s_creator_vtable[2] = {0, (void *)creator};

static const uint32_t s_signatures[] = {0x02, 0x0c, 0x0d, 0x23, 0x26, 0x27, 0x28, 0x29, 0x2c, 0x2d, 0x2e, 0x2f};
static const uint32_t s_unknown[] = {1, 3, 0x0b, 0x0e, 0x22, 0x24, 0x25, 0x2a, 0x2b, 0x30, 0x1000, 0xffffffffu};
static uint32_t handler_of(uint32_t signature)
{
    switch (signature) {
    case 0x0c: case 0x23: return U(handler0);
    case 0x02: case 0x0d: case 0x2e: case 0x2f: return U(handler1);
    case 0x26: case 0x27: return U(handler2);
    case 0x28: case 0x29: return U(handler3);
    case 0x2c: return U(update1);
    case 0x2d: return U(update2);
    default: return U(handler0);
    }
}
static int takes_value(uint32_t signature) { return signature == 2 || signature == 0x23 || signature == 0x27 || signature == 0x29 || signature == 0x2f; }
static uint32_t handler_calls(void)
{
    return calls_of("handler0", ~0u) + calls_of("handler1", ~0u) + calls_of("handler2", ~0u) + calls_of("handler3", ~0u);
}
static void entry_of(uint32_t at, uint32_t message, uint32_t code, uint32_t id, uint32_t last, uint32_t signature)
{
    AT32(at) = message;
    AT32(at + 4) = code;
    AT32(at + 8) = id;
    AT32(at + 0xc) = last;
    AT32(at + 0x10) = signature;
    AT32(at + 0x14) = handler_of(signature);
}
/* the extra a signature reads: two dwords, or a CCmdUI-like block */
static uint32_t extra_block(int k)
{
    uint32_t extra = heap(k, 0x34);

    AT32(extra) = 0x100 + rnd(100);
    AT32(extra + 4) = 0x200 + rnd(100);
    AT32(extra + 0x1c) = 7;
    return extra;
}
enum miss { HIT, HIT_IN_BASE, MISS_ID, MISS_CODE, MISS_MESSAGE };
/* two maps of one entry each and a decoy; `where` puts the wanted one into the derived map, the base map or neither.
 * s_made: [0] signature, [1] the handler's id, [2] its code and [3] its message */
static void command_maps(int k, uint32_t signature, uint32_t message, uint32_t code, enum miss where)
{
    uint32_t id = 100 + rnd(100), first = rnd(2) ? id : id - rnd(5), last = rnd(2) ? id : id + rnd(5), map, m;

    s_value[k] = 0x7000 + rnd(1000);
    s_flag[k] = rnd(2);
    s_made[k][0] = signature;
    s_made[k][1] = where != MISS_ID ? id : rnd(2) ? first - 1 : last + 1;
    for (m = 0; m < 2; m++) {
        uint32_t entries = heap(k, 0x18 * 3);

        map = heap(k, 8);
        s_maps[k][m] = map;
        AT32(map) = U(m ? base_of_last : base_of_first);
        AT32(map + 4) = entries;
        entry_of(entries, message ^ 1, code, first, last, 0x0c);            /* a decoy of another message */
        if (where == (m ? HIT_IN_BASE : HIT) || (where >= MISS_ID && m == 0))
            entry_of(entries + 0x18, message ^ (where == MISS_MESSAGE ? 2 : 0), code ^ (where == MISS_CODE), first, last, signature);
        else
            entry_of(entries + 0x18, message, code + 1, first, last, 0x0c);
    }
}
static void command_target(int k, struct call *call)
{
    s_active = k;
    cd_module_state(k);
    call->self = heap(k, 0x20);
    AT32(call->self) = U(s_target_vtable);
}
/* #4424: the notification as `message` above `code`; -1 for itself; message 0 is WM_COMMAND */
static void on_cmd(int k, struct call *call, uint32_t signature, uint32_t message, uint32_t code, enum miss where)
{
    uint32_t packed = code == 0xffffffffu ? code : message << 16 | code;

    command_target(k, call);
    command_maps(k, signature, message ? message : WM_COMMAND, code, where);
    call->arguments[0] = s_made[k][1];
    call->arguments[1] = packed;
    call->arguments[2] = extra_block(k);
    call->arguments[3] = 0;
}
static void seen_dispatched(const struct call *c)       /* the handler ran, once, with its signature's result */
{
    uint32_t signature = s_made[RETAIL][0];

    CHECK(handler_calls() == 1 && calls_of("virtual GetMessageMap", c->self) == 1);
    if (signature == 0x2c || signature == 0x2d)
        CHECK(c->eax == !s_flag[RETAIL] && !AT32(c->arguments[2] + 0x1c));
    else
        CHECK(c->eax == (takes_value(signature) ? s_value[RETAIL] : 1));
}
static void seen_silent(const struct call *c) { CHECK(!handler_calls() && !c->eax && calls_of("virtual GetMessageMap", c->self) == 1); }
static void seen_in_base(const struct call *c) { seen_dispatched(c); CHECK(calls_of("base map", ~0u) == 1); }
static void seen_missed(const struct call *c) { seen_silent(c); CHECK(calls_of("base map", ~0u) == 2); }
#define SIGNATURE(s) static void cmd_##s(int k, struct call *call) { on_cmd(k, call, 0x##s, 0, rnd(3), HIT); }
SIGNATURE(02) SIGNATURE(0c) SIGNATURE(0d) SIGNATURE(23) SIGNATURE(26) SIGNATURE(27) SIGNATURE(28) SIGNATURE(29) SIGNATURE(2c) SIGNATURE(2d)
SIGNATURE(2e) SIGNATURE(2f)
static void cmd_unknown(int k, struct call *call) { on_cmd(k, call, s_unknown[rnd(sizeof s_unknown / sizeof *s_unknown)], 0, 0, HIT); }
static uint32_t any_signature(void) { return s_signatures[rnd(sizeof s_signatures / sizeof *s_signatures)]; }
static void cmd_base(int k, struct call *call) { on_cmd(k, call, any_signature(), 0, rnd(3), HIT_IN_BASE); }
static void cmd_miss(int k, struct call *call) { on_cmd(k, call, any_signature(), 0, rnd(3), MISS_ID + rnd(3)); }
static void cmd_notify(int k, struct call *call) { on_cmd(k, call, any_signature(), 0x4e + rnd(3) * 0x101, 1 + rnd(0x300), HIT); }
static void cmd_minus_one(int k, struct call *call) { on_cmd(k, call, any_signature(), 0, 0xffffffffu, HIT); }
static void cmd_info(int k, struct call *call)
{
    on_cmd(k, call, any_signature(), 0, rnd(3), HIT);
    call->arguments[3] = heap(k, 8);
}
static void seen_named(const struct call *c)       /* no handler: the target and the member are written */
{
    CHECK(!handler_calls() && c->eax == 1 && AT32(c->arguments[3]) == c->self && AT32(c->arguments[3] + 4) == handler_of(s_made[RETAIL][0]));
}
static void cmd_creator(int k, struct call *call)     /* code -2: the object at module state +0x1054 */
{
    uint32_t state = cd_module_state(k), object = heap(k, 8);

    command_target(k, call);
    s_value[k] = 1 + rnd(1000);
    AT32(object) = U(s_creator_vtable);
    AT32(state + 0x1054) = object;
    s_made[k][0] = object;
    call->arguments[0] = rnd(1000);
    call->arguments[1] = 0xfffffffeu;
    call->arguments[2] = heap(k, 4);
    call->arguments[3] = heap(k, 8);
}
static void seen_creator(const struct call *c)
{
    CHECK(c->eax == s_value[RETAIL] && calls_of("virtual creator", s_made[RETAIL][0]) == 1 && !calls_of("virtual GetMessageMap", ~0u));
}
/* code -3: interface maps of {iid, id, offset} entries. kind: 0 no iid wanted or listed, 1 by its 16 bytes, 2 in the base map,
 * 3 nowhere. A second match follows each first one. */
static void cmd_interface(int k, struct call *call, uint32_t kind)
{
    uint32_t id = 100 + rnd(100), iid = 0, m, i, extra, offset = 0x1000 + rnd(1000);

    command_target(k, call);
    extra = extra_block(k);
    if (kind) {
        iid = heap(k, 16);
        for (i = 0; i < 4; i++)
            AT32(iid + 4 * i) = 0x10203040 + i;
    }
    for (m = 0; m < 2; m++) {
        uint32_t map = heap(k, 8), entries = heap(k, 12 * 6), at = entries, listed = 0, other = 0;

        s_maps[k][m] = map;
        AT32(map) = U(m ? base_of_last : base_of_first);
        AT32(map + 4) = entries;
        if (kind) {
            listed = heap(k, 16);
            memcpy((void *)listed, (void *)iid, 16);
            other = heap(k, 16);
            memcpy((void *)other, (void *)iid, 16);
            AT32(other + 12) ^= 0x80000000u;        /* the last byte alone differs */
        }
#define ENTRY(p, i_, o) (AT32(at) = (p), AT32(at + 4) = (i_), AT32(at + 8) = (o), at += 12)
        ENTRY(kind ? 0 : heap(k, 16), id, 1);       /* an iid on one side only */
        ENTRY(other, kind ? id : id + 1, 2);
        if (kind != 3 && (kind != 2 || m == 1)) {
            ENTRY(listed, id, offset);
            ENTRY(listed, id, offset + 1);
        }
        ENTRY(0, 0, 0);
#undef ENTRY
    }
    AT32(extra + 0x30) = iid;
    AT32(extra + 4) = 0xfeed;
    s_made[k][0] = offset;
    s_made[k][1] = kind;
    call->arguments[0] = id;
    call->arguments[1] = 0xfffffffdu;
    call->arguments[2] = extra;
    call->arguments[3] = 0;
}
static void interface_plain(int k, struct call *call) { cmd_interface(k, call, 0); }
static void interface_iid(int k, struct call *call) { cmd_interface(k, call, 1); }
static void interface_base(int k, struct call *call) { cmd_interface(k, call, 2); }
static void interface_none(int k, struct call *call) { cmd_interface(k, call, 3); }
static void seen_interface(const struct call *c)
{
    CHECK(c->eax == 1 && !handler_calls() && AT32(c->arguments[2] + 4) == s_made[RETAIL][0] && calls_of("virtual GetInterfaceMap", c->self) == 1);
    CHECK(calls_of("base map", ~0u) == (s_made[RETAIL][1] == 2 ? 2 : 1));
}
static void seen_no_interface(const struct call *c) { CHECK(!c->eax && !handler_calls() && AT32(c->arguments[2] + 4) == 0xfeed && calls_of("base map", ~0u) == 2); }

/* #4037f3 itself: (target, id, code, handler, extra, signature, info), cdecl */
static void dispatch(int k, struct call *call, uint32_t signature, uint32_t info)
{
    s_active = k;
    s_value[k] = 0x7000 + rnd(1000);
    s_flag[k] = rnd(2);
    s_made[k][0] = signature;
    call->arguments[0] = heap(k, 8);
    call->arguments[1] = rnd(1000);
    call->arguments[2] = rnd(1000);
    call->arguments[3] = handler_of(signature);
    call->arguments[4] = extra_block(k);
    call->arguments[5] = signature;
    call->arguments[6] = info ? heap(k, 8) : 0;
    call->count = 7;
}
static void dispatch_known(int k, struct call *call) { dispatch(k, call, any_signature(), 0); }
static void dispatch_unknown(int k, struct call *call) { dispatch(k, call, rnd(4) ? s_unknown[rnd(sizeof s_unknown / sizeof *s_unknown)] : 0, 0); }
static void dispatch_info(int k, struct call *call) { dispatch(k, call, any_signature(), 1); }
static void seen_dispatch(const struct call *c)
{
    uint32_t signature = s_made[RETAIL][0];

    CHECK(handler_calls() == 1);
    CHECK(c->eax == (signature == 0x2c || signature == 0x2d ? !s_flag[RETAIL] : takes_value(signature) ? s_value[RETAIL] : 1));
}
static void seen_dispatch_none(const struct call *c) { CHECK(!handler_calls() && !c->eax); }
static void seen_dispatch_named(const struct call *c)
{
    CHECK(!handler_calls() && c->eax == 1 && AT32(c->arguments[6]) == c->arguments[0] && AT32(c->arguments[6] + 4) == c->arguments[3]);
}

/* --- an extra that cannot be read: the fault is at its first word --- */
static void dispatch_unreadable(int k, struct call *call)
{
    dispatch(k, call, 0x26 + rnd(4), 0);
    call->arguments[4] = NO_ACCESS_AT(k);
}
static void seen_unreadable(const struct call *c)
{
    CHECK(c->fault == EXCEPTION_ACCESS_VIOLATION && !c->access && c->address == NO_ACCESS_AT(RETAIL) && !handler_calls());
}

/* --- #1145: (entries, message, code, id) --- */
static void find_entry(int k, struct call *call, uint32_t kind)
{
    uint32_t entries, id = 100 + rnd(100);

    s_active = k;
    entries = heap(k, 0x18 * 4);
    entry_of(entries, 0x112, 5, id, id + 3, 0x0c);
    entry_of(entries + 0x18, 0x111, 6, id, id + 3, 0x0c);
    entry_of(entries + 0x30, 0x111, 5, id, id + 3, 0x0c);
    s_made[k][0] = entries + 0x30;
    call->arguments[0] = entries;
    call->arguments[1] = kind == 5 ? 0x113 : 0x111;
    call->arguments[2] = kind == 4 ? 7 : 5;
    call->arguments[3] = kind == 0 ? id : kind == 1 ? id + 3 : kind == 2 ? id - 1 : kind == 3 ? id + 4 : id;
}
static void find_first_id(int k, struct call *call) { find_entry(k, call, 0); }
static void find_last_id(int k, struct call *call) { find_entry(k, call, 1); }
static void find_nothing(int k, struct call *call) { find_entry(k, call, 2 + rnd(4)); }
static void seen_entry(const struct call *c) { CHECK(c->eax == s_made[RETAIL][0]); }
static void seen_no_entry(const struct call *c) { CHECK(!c->eax); }

/* --- #6309 and #4622 --- */
static uint32_t __stdcall fake_release(uint32_t self) { note_message("release", "pv", self); return 0; }
static const void *s_com_vtable[3] = {0, 0, (void *)fake_release};
static uint32_t cache_of(int k, uint32_t references, uint32_t interfaces)
{
    uint32_t cache = heap(k, 0x24), i;

    AT32(cache + 0x20) = references;
    for (i = 0; i < 2; i++)
        if (interfaces >> i & 1) {
            uint32_t object = heap(k, 4);

            AT32(object) = U(s_com_vtable);
            AT32(cache + (i ? 8 : 0x1c)) = object;
        }
    s_made[k][0] = cache;
    s_made[k][1] = references;
    s_made[k][2] = (interfaces & 1) + (interfaces >> 1 & 1);
    return cache;
}
static void release_cache(int k, struct call *call) { s_active = k; call->self = cache_of(k, 1, rnd(4)); }
static void release_cache_shared(int k, struct call *call) { s_active = k; call->self = cache_of(k, 2, 3); }
static void seen_released(const struct call *c)
{
    CHECK(!AT32(c->self + 0x20) && !AT32(c->self + 0x1c) && !AT32(c->self + 8) && calls_of("release", ~0u) == s_made[RETAIL][2]);
}
static void seen_still_shared(const struct call *c) { CHECK(AT32(c->self + 0x20) == 1 && AT32(c->self + 0x1c) && !calls_of("release", ~0u)); }
/* the cache getter swaps the object's vtable: retail deletes through the one it read before */
static uint32_t s_cache[2];
static const void *s_other_vtable[11];
static uint32_t __attribute__((thiscall)) get_cache(uint32_t self)
{
    note_message("virtual GetTypeInfoCache", "pv", self);
    AT32(self) = U(s_other_vtable);
    return s_cache[s_active];
}
static const void *s_final_vtable[11] = {[1] = (void *)fake_delete, [10] = (void *)get_cache};
static void final_release(int k, struct call *call, uint32_t references)
{
    s_active = k;
    cd_thread_state(k);
    call->self = heap(k, 0x20);
    AT32(call->self) = U(s_final_vtable);
    s_cache[k] = references ? cache_of(k, references, 3) : 0;
    s_made[k][1] = references;
}
static void final_one(int k, struct call *call) { final_release(k, call, 1); }
static void final_two(int k, struct call *call) { final_release(k, call, 2); }
static void final_none(int k, struct call *call) { final_release(k, call, 0); }
static void seen_final(const struct call *c)
{
    CHECK(calls_of("virtual delete", c->self) == 1 && calls_of("release", ~0u) == (s_made[RETAIL][1] == 1 ? 2u : 0));
    CHECK(calls_of("InterlockedDecrement", ~0u) == !!s_made[RETAIL][1] && calls_of("EnterCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(13))) == 1
          && calls_of("LeaveCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(13))) == 1);
}

/* --- the 29 slot bodies --- */
static void slot_body(int k, struct call *call)
{
    call->self = object(k, 0x20);
    call->arguments[0] = object(k, 16);
    call->arguments[1] = object(k, 16);
}
#define SLOT_ADDRESS(name, offset) static void name(const struct call *c) { CHECK(c->eax == IMAGE_AT(RETAIL, offset)); }
SLOT_ADDRESS(seen_9dbf0, 0x9dbf0) SLOT_ADDRESS(seen_9dbe0, 0x9dbe0) SLOT_ADDRESS(seen_9db50, 0x9db50) SLOT_ADDRESS(seen_9db80, 0x9db80)
SLOT_ADDRESS(seen_9dbb8, 0x9dbb8) SLOT_ADDRESS(seen_9db30, 0x9db30) SLOT_ADDRESS(seen_a82f8, 0xa82f8) SLOT_ADDRESS(seen_9dc10, 0x9dc10)
SLOT_ADDRESS(seen_98000, 0x98000)
static void seen_slot_zero(const struct call *c) { CHECK(!c->eax); }
static void seen_slot_one(const struct call *c) { CHECK(c->eax == 1); }
static void seen_type_lib(const struct call *c) { CHECK(c->eax == 0x80029c4au); }

/* --- built by one copy, removed by the other: the string only the library holds. Retail's side is the CD's throughout --- */
static uint32_t cross_library(int ours_makes)
{
    int k = s_active;
    uint32_t library = s_made[k][0], block = s_made[k][1], string = s_made[k][2], before, after, own = s_sides[k].base;
    this2_fn *make = (this2_fn *)(ours_makes ? side_export(k, 342) : own + 0xb6f6);
    this1_fn *destroy = (this1_fn *)(ours_makes ? own + 0x13e69 : internal_function(0x13e69, k));    /* the other copy's */
    this1_fn *load = (this1_fn *)side_export(k, 4160);

    make(library, block, 0);
    before = load(string, 105);
    destroy(library, 1);
    after = load(string, 105);
    return before * 2 + after;
}
static uint32_t __cdecl ours_library(void) { return cross_library(1); }
static uint32_t __cdecl cd_library(void) { return cross_library(0); }
static void cross_libraries(int k, struct call *call)
{
    uint32_t state = cd_module_state(k), block = extension_block(k, 1, MODULE_A), string = heap(k, 4);

    (void)call;
    AT32(state + 0xc) = U(s_resources[RES_NONE]);
    AT32(state + 0x1048) = 0;
    AT32(state + 0x1050) = 0;
    ((uint8_t *)state)[0x15] = 0;
    AT32(block + 8) = U(s_resources[rnd(4)]);
    AT32(string) = AT32(IMAGE_AT(k, FS98MFC_CD_EMPTY_STRING));
    s_made[k][0] = heap(k, 0x40);
    s_made[k][1] = block;
    s_made[k][2] = string;
    s_made[k][3] = state;
}
static void seen_cross_library(const struct call *c)
{
    CHECK(c->eax == 2 && calls_of("free", s_made[RETAIL][0]) == 1 && !AT32(s_made[RETAIL][3] + 0x1048));
}

#define EXPORT(name, ordinal, popped, result, set, seen) {name, ordinal, popped, result, 0, 0, set, 1, {0}, NULL, NULL, 0, seen, 1}
#define INTERNAL(name, popped, result, internal, set, seen) {name, 0, popped, result, 0, 0, set, 1, {0}, NULL, NULL, internal, seen, 1}
#define FAULTS(name, ordinal, popped, internal, set, seen) {name, ordinal, popped, 'v', 1, 0, set, 1, {0}, NULL, NULL, internal, seen, 1}
#define BODY(name, ordinal, popped, seen) EXPORT(name, ordinal, popped, 'p', slot_body, seen)
#define CMD(name, set, seen) EXPORT("#4424 " name, 4424, 16, 'n', set, seen)
#define ROWS_24B \
    EXPORT("#266 AFX_CLASSINIT", 266, 4, 'p', class_init, seen_class_init), \
    EXPORT("#342 CDynLinkLibrary", 342, 8, 'p', new_library, seen_library), \
    FAULTS("#342 the list faults", 342, 8, 0, library_faults, seen_library_faults), \
    EXPORT("#1182 a new block", 1182, 8, 'n', new_extension, seen_extension), \
    EXPORT("#1182 set up before", 1182, 8, 'n', old_extension, seen_old_extension), \
    EXPORT("#1200 AfxMessageBox", 1200, 12, 'n', message_box, seen_message_box), \
    EXPORT("#1253 its module's", 1253, 8, 'v', term_own, seen_term), \
    EXPORT("#1253 all", 1253, 8, 'v', term_all, seen_term), \
    EXPORT("#1253 not set up", 1253, 8, 'v', term_not_set_up, seen_not_set_up), \
    BODY("#2976", 2976, 0, seen_9dbf0), \
    BODY("#2982", 2982, 4, seen_slot_zero), \
    BODY("#2985", 2985, 0, seen_9dbe0), \
    BODY("#3079", 3079, 4, seen_slot_zero), \
    BODY("#3081", 3081, 0, seen_9db50), \
    BODY("#3136", 3136, 0, seen_9db80), \
    BODY("#3147", 3147, 4, seen_slot_zero), \
    BODY("#3259", 3259, 4, seen_slot_zero), \
    BODY("#3262", 3262, 0, seen_9dbb8), \
    BODY("#3825", 3825, 0, seen_slot_zero), \
    BODY("#3830", 3830, 8, seen_type_lib), \
    BODY("#3831", 3831, 0, seen_slot_zero), \
    BODY("#4080", 4080, 4, seen_slot_one), \
    BODY("#4465", 4465, 0, seen_slot_one), \
    INTERNAL("internal #3353", 0, 'p', 3353, slot_body, seen_9db30), \
    INTERNAL("internal #3609", 0, 'p', 3609, slot_body, seen_a82f8), \
    INTERNAL("internal #3579", 0, 'p', 3579, slot_body, seen_9dc10), \
    INTERNAL("internal 40bdd8", 0, 'p', 0xbdd8, slot_body, seen_9dc10), \
    INTERNAL("internal 4784b7", 0, 'p', 0x784b7, slot_body, seen_9dc10), \
    INTERNAL("internal 40bdde", 0, 'p', 0xbdde, slot_body, seen_98000), \
    INTERNAL("internal 473fbd", 0, 'p', 0x73fbd, slot_body, seen_98000), \
    INTERNAL("internal 474024", 0, 'p', 0x74024, slot_body, seen_98000), \
    INTERNAL("internal #3954", 0, 'n', 3954, slot_body, seen_slot_zero), \
    INTERNAL("internal 401a50", 0, 'n', 0x1a50, slot_body, seen_slot_zero), \
    INTERNAL("internal 4027d5", 0, 'n', 0x27d5, slot_body, seen_slot_zero), \
    INTERNAL("internal 461878", 0, 'n', 0x61878, slot_body, seen_slot_zero), \
    INTERNAL("internal 461881", 0, 'n', 0x61881, slot_body, seen_slot_zero), \
    INTERNAL("internal 4618bc", 0, 'n', 0x618bc, slot_body, seen_slot_zero), \
    INTERNAL("internal 4618cf", 0, 'n', 0x618cf, slot_body, seen_slot_zero), \
    CMD("sig 02", cmd_02, seen_dispatched), \
    CMD("sig 0c", cmd_0c, seen_dispatched), \
    CMD("sig 0d", cmd_0d, seen_dispatched), \
    CMD("sig 23", cmd_23, seen_dispatched), \
    CMD("sig 26", cmd_26, seen_dispatched), \
    CMD("sig 27", cmd_27, seen_dispatched), \
    CMD("sig 28", cmd_28, seen_dispatched), \
    CMD("sig 29", cmd_29, seen_dispatched), \
    CMD("sig 2c", cmd_2c, seen_dispatched), \
    CMD("sig 2d", cmd_2d, seen_dispatched), \
    CMD("sig 2e", cmd_2e, seen_dispatched), \
    CMD("sig 2f", cmd_2f, seen_dispatched), \
    CMD("unknown signature", cmd_unknown, seen_silent), \
    CMD("base map", cmd_base, seen_in_base), \
    CMD("miss", cmd_miss, seen_missed), \
    CMD("notification", cmd_notify, seen_dispatched), \
    CMD("code -1", cmd_minus_one, seen_dispatched), \
    CMD("handler info", cmd_info, seen_named), \
    CMD("code -2", cmd_creator, seen_creator), \
    CMD("code -3", interface_plain, seen_interface), \
    CMD("code -3 by iid", interface_iid, seen_interface), \
    CMD("code -3 in the base map", interface_base, seen_interface), \
    CMD("code -3 miss", interface_none, seen_no_interface), \
    EXPORT("#4622 OnFinalRelease", 4622, 0, 'v', final_one, seen_final), \
    EXPORT("#4622 shared", 4622, 0, 'v', final_two, seen_final), \
    EXPORT("#4622 no type info", 4622, 0, 'v', final_none, seen_final), \
    INTERNAL("internal 4037f3", 0, 'n', 0x37f3, dispatch_known, seen_dispatch), \
    INTERNAL("internal 4037f3 unknown", 0, 'n', 0x37f3, dispatch_unknown, seen_dispatch_none), \
    INTERNAL("internal 4037f3 info", 0, 'n', 0x37f3, dispatch_info, seen_dispatch_named), \
    INTERNAL("internal #1145 first id", 16, 'p', 1145, find_first_id, seen_entry), \
    INTERNAL("internal #1145 last id", 16, 'p', 1145, find_last_id, seen_entry), \
    INTERNAL("internal #1145 nothing", 16, 'p', 1145, find_nothing, seen_no_entry), \
    INTERNAL("internal #6309 last", 0, 'v', 6309, release_cache, seen_released), \
    INTERNAL("internal #6309 shared", 0, 'v', 6309, release_cache_shared, seen_still_shared), \
    INTERNAL("internal #290", 0, 'p', 290, raw_target, seen_target_made), \
    FAULTS("internal #290 no memory", 0, 0, 290, raw_target_no_state, seen_target_thrown), \
    INTERNAL("internal #614", 0, 'v', 614, old_target, seen_destroyed), \
    INTERNAL("internal #614 dispatch", 0, 'v', 614, old_target_dispatch, seen_dispatch_released), \
    {"internal #614 throwing", 0, 0, 'v', 1, 0, old_target_throws, 1, {0}, NULL, NULL, 614, seen_destroy_thrown, 1, 1}, \
    INTERNAL("internal 48dc31", 4, 'p', 0x8dc31, delete_target, seen_targets_deleted), \
    INTERNAL("internal 48dc31 array", 4, 'p', 0x8dc31, delete_targets, seen_targets_deleted), \
    {"internal 48dc31 array throwing", 0, 4, 'v', 1, 0, delete_targets_throw, 1, {0}, NULL, NULL, 0x8dc31, seen_targets_thrown, 1, 1}, \
    {"internal 48dc31 second throw", 0, 0, 'n', 0, 0, nothing_set, 1, {0}, NULL, second_throw, 0, seen_terminated, 1}, \
    FAULTS("internal 4037f3 extra unreadable", 0, 0, 0x37f3, dispatch_unreadable, seen_unreadable), \
    INTERNAL("internal #2237", 0, 'p', 2237, new_wnd, seen_new_wnd), \
    FAULTS("internal #2237 the constructor throws", 0, 0, 2237, new_wnd_throws, seen_new_wnd_thrown), \
    INTERNAL("internal #2237 no memory", 0, 'p', 2237, new_wnd_none, seen_new_wnd_none), \
    INTERNAL("internal #5589 empty", 4, 'n', 5589, remove_from_empty, seen_not_removed), \
    INTERNAL("internal #5589 head", 4, 'n', 5589, remove_first, seen_first_removed), \
    INTERNAL("internal #5589 later", 4, 'n', 5589, remove_later, seen_later_removed), \
    INTERNAL("internal #5589 missing", 4, 'n', 5589, remove_missing, seen_not_removed), \
    INTERNAL("internal #655", 0, 'v', 655, destroy_library, seen_library_gone), \
    FAULTS("internal #655 the list faults", 0, 0, 655, destroy_library_faults, seen_destroy_faults), \
    INTERNAL("internal 413e69", 4, 'p', 0x13e69, delete_library, seen_library_deleted), \
    INTERNAL("internal #2428 all", 8, 'v', 2428, delete_values_all, seen_delete_all), \
    INTERNAL("internal #2428 this thread", 8, 'v', 2428, delete_values_thread, seen_delete_thread), \
    INTERNAL("internal #2428 no record", 8, 'v', 2428, delete_values_none, seen_delete_none), \
    INTERNAL("internal #2427 every module", 8, 'v', 2427, delete_record, seen_delete_record), \
    INTERNAL("internal #2427 keeps the record", 8, 'v', 2427, delete_record_kept, seen_record_kept), \
    INTERNAL("internal #2427 count 1", 8, 'v', 2427, delete_record_short, seen_record_short), \
    INTERNAL("internal #1254", 8, 'v', 1254, delete_module, seen_delete_module), \
    INTERNAL("internal #1254 no slot data", 8, 'v', 1254, delete_module_none, seen_module_none), \
    INTERNAL("internal #1235", 0, 'v', 1235, used_cache, seen_cache), \
    INTERNAL("internal #1183", 4, 'v', 1183, own_slots, seen_own_slots), \
    INTERNAL("internal #1183 no slot data", 4, 'v', 1183, own_no_slots, seen_no_slots), \
    INTERNAL("internal #1637", 4, 'v', 1637, assign_module, seen_own_slots), \
    {"library: ours made, CD removes", 0, 0, 'n', 0, 0, cross_libraries, 1, {0}, NULL, ours_library, 0, seen_cross_library, 1}, \
    {"library: CD made, ours removes", 0, 0, 'n', 0, 0, cross_libraries, 1, {0}, NULL, cd_library, 0, seen_cross_library, 1}
#define EXPECTED_24B 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, \
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, \
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, \
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
