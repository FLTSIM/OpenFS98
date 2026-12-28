/* Story 2.4a: #1168 and the internals of the thread-local storage and the module, thread and module-thread states. Included by
 * mfcdiff.c after mfcdiff_23b.inc, whose witnesses and fixtures it uses. */

#define CD_MODULE_CELL 0xcbe9cu          /* the process module state's slot */
#define CD_LOCK(n) (0xcda48u + (n) * 24u)        /* a section; the stubs count entries in its third dword */
#define CD_MEMORY_OBJECT 0xcbd38u
#define CD_MEMORY_THROW_INFO 0xafcf0u

extern __declspec(noreturn) void __stdcall _CxxThrowException(void *object, const void *info);

static uint32_t s_thrown_cell;           /* one cell for both sides, so that a raw record compares as it stands */
static uint32_t s_factory_runs[2];
static const uint32_t *lock_count_at(int k, uint32_t n) { return (const uint32_t *)(s_sides[k].base + CD_LOCK(n) + 8); }
#define LOCK_WAS(k, n) (*(const uint32_t *)(s_start[k].data + (s_sides[k].base + CD_LOCK(n) + 8 - s_sides[k].data)))

/* --- factories of #3028: what it may throw --- */
static uint32_t __cdecl factory_cexception(void)
{
    s_factory_runs[s_active]++;
    s_thrown_cell = cd_of(s_active, CD_MEMORY_OBJECT);
    _CxxThrowException(&s_thrown_cell, (const void *)cd_of(s_active, CD_MEMORY_THROW_INFO));
}
static const struct { uint32_t vtable, spare; char name[16]; } s_unrelated_type = {0, 0, ".PAUnrelated@@"};
static const struct { uint32_t flags; const void *type; int32_t displacement, vbase, vdisplacement; uint32_t size, copy; } s_unrelated_catchable =
    {1, &s_unrelated_type, 0, -1, 0, 4, 0};
static const struct { uint32_t count; const void *first; } s_unrelated_types = {1, &s_unrelated_catchable};
static const struct { uint32_t attributes, destructor, compatibility; const void *types; } s_unrelated_info = {0, 0, 0, &s_unrelated_types};
static uint32_t __cdecl factory_unrelated(void)
{
    s_factory_runs[s_active]++;
    s_thrown_cell = 0x12345678u;
    _CxxThrowException(&s_thrown_cell, &s_unrelated_info);
}
static uint32_t __cdecl factory_faults(void)
{
    s_factory_runs[s_active]++;
    return *(volatile uint32_t *)(s_sides[s_active].arena + ARENA_SIZE + 8);
}

static void process_local_throwing(int k, struct call *call, uint32_t (__cdecl *factory)(void))
{
    *(uint32_t *)cd_of(k, CD_MODULE_CELL) = 0;
    s_factory_runs[k] = 0;
    call->self = cd_of(k, CD_MODULE_CELL);
    call->arguments[0] = U(factory);
}
static void throwing_cexception(int k, struct call *call) { process_local_throwing(k, call, factory_cexception); }
static void throwing_unrelated(int k, struct call *call) { process_local_throwing(k, call, factory_unrelated); }
static void throwing_fault(int k, struct call *call) { process_local_throwing(k, call, factory_faults); }

/* retail took lock 0x10, ran the factory once and left it as `held` says */
static void seen_locked(const struct call *c, uint32_t held)
{
    CHECK(s_factory_runs[RETAIL] == 1 && !*(uint32_t *)rt(CD_MODULE_CELL) && c->self == rt(CD_MODULE_CELL));
    CHECK(calls_of("EnterCriticalSection", rt(CD_LOCK(16))) == 1 && calls_of("LeaveCriticalSection", rt(CD_LOCK(16))) == !held);
    CHECK(*lock_count_at(RETAIL, 16) == LOCK_WAS(RETAIL, 16) + held);
}
static void seen_cexception(const struct call *c)        /* caught, unlocked, thrown on as a bare rethrow; then the record itself */
{
    CHECK(c->bare == 1 && c->rethrown[0] == 3 && c->rethrown[1] == 0x19930520 && !c->rethrown[2] && !c->rethrown[3]);
    CHECK(c->fault == CPP_THROW && c->magic == 0x19930520 && c->raw_object == U(&s_thrown_cell) && c->info == rt(CD_MEMORY_THROW_INFO));
    seen_locked(c, 0);
}
static void seen_unrelated(const struct call *c)         /* not caught: the record as thrown, the lock held */
{
    CHECK(c->fault == CPP_THROW && !c->bare && c->raw_object == U(&s_thrown_cell) && c->info == U(&s_unrelated_info) && !c->accepted);
    seen_locked(c, 1);
}
static void seen_access(const struct call *c)
{
    CHECK(c->fault == EXCEPTION_ACCESS_VIOLATION && !c->bare);
    seen_locked(c, 1);
}

/* --- helpers: the CD copy's functions of one side build what a fixture needs --- */
typedef uint32_t __attribute__((thiscall)) this0_fn(uint32_t);
typedef uint32_t __attribute__((thiscall)) this1_fn(uint32_t, uint32_t);
typedef uint32_t __attribute__((thiscall)) this2_fn(uint32_t, uint32_t, uint32_t);
#define IMAGE_AT(k, offset) (s_sides[k].base + (offset))
#define CD0(k, offset, self) ((this0_fn *)IMAGE_AT(k, offset))(self)
#define CD1(k, offset, self, a) ((this1_fn *)IMAGE_AT(k, offset))(self, a)
#define CD2(k, offset, self, a, b) ((this2_fn *)IMAGE_AT(k, offset))(self, a, b)
#define AT32(p) (*(uint32_t *)(p))
#define GLOBAL(k, offset) AT32(IMAGE_AT(k, offset))

static uint32_t s_made[2][4];            /* what a set_up made, per side */
static uint32_t s_throws[2];             /* how many of a fixture's next virtual calls throw, per side */
static int throws_once(void)
{
    int now = s_throws[s_active] != 0;

    s_throws[s_active] -= now;
    return now;
}

static uint32_t heap(int k, uint32_t size)
{
    uint32_t p = allocate(k, size, HEAP);

    memset((void *)p, 0, size);
    return p;
}
static uint32_t __cdecl cd_thread_state(int k)          /* makes the slot data too */
{
    s_active = k;
    return ((uint32_t (*)(void))IMAGE_AT(k, 0x14dc))();
}
static uint32_t cd_slot_data(int k)
{
    cd_thread_state(k);
    return GLOBAL(k, 0xcbea0);
}
static uint32_t cd_new_slot(int k) { uint32_t data = cd_slot_data(k); return CD0(k, 0xa74b, data); }
static uint32_t *tls_of(int k, uint32_t thread) { return &s_sides[k].state.tls[thread][AT32(GLOBAL(k, 0xcbea0))]; }
/* what a fixture's object does when its virtual is called: logged, and throws if asked */
static void __attribute__((thiscall)) fake_delete(uint32_t self, uint32_t flags)
{
    note_message("virtual delete", "pnv", self, flags);
    if (throws_once())
        _CxxThrowException(&s_thrown_cell, &s_unrelated_info);
}
static void __attribute__((thiscall)) fake_window(uint32_t self)
{
    note_message("virtual DestroyWindow", "pv", self);
    if (throws_once())
        _CxxThrowException(&s_thrown_cell, &s_unrelated_info);
}
static const void *s_fake_vtable[25] = {(void *)fake_delete, (void *)fake_delete, [24] = (void *)fake_window};
static uint32_t fake(int k, uint32_t size)
{
    uint32_t p = heap(k, size);

    AT32(p) = U(s_fake_vtable);
    return p;
}
/* a CMapPtrToPtr of `n` entries, as #394 leaves it, then filled; its values are fake objects unless `plain` */
static void fill_map(int k, uint32_t map, uint32_t n, uint32_t *values)
{
    uint32_t table, plex, i;

    CD1(k, 0x170a, map, 10);
    if (!n)
        return;
    table = heap(k, 17 * 4);
    plex = heap(k, 4 + 12 * n);
    AT32(map + 4) = table;
    AT32(map + 0xc) = n;
    AT32(map + 0x14) = plex;
    for (i = 0; i < n; i++) {
        uint32_t node = plex + 4 + 12 * i, key = 0x1000 + 0x10 * rnd(40) + i, *bucket = (uint32_t *)table + (key >> 4) % 17;

        AT32(node) = *bucket;
        AT32(node + 4) = key;
        AT32(node + 8) = values[i];
        *bucket = node;
    }
}
/* a CPtrList of `n` heap blocks */
static void fill_list(int k, uint32_t list, uint32_t n)
{
    uint32_t plex, i;

    CD1(k, 0x1731, list, 10);
    if (!n)
        return;
    plex = heap(k, 4 + 12 * n);
    AT32(list + 0x14) = plex;
    for (i = 0; i < n; i++) {
        uint32_t node = plex + 4 + 12 * i;

        AT32(node) = i + 1 < n ? node + 12 : 0;
        AT32(node + 4) = i ? node - 12 : 0;
        AT32(node + 8) = heap(k, 8);
    }
    AT32(list + 4) = plex + 4;
    AT32(list + 8) = plex + 4 + 12 * (n - 1);
    AT32(list + 0xc) = n;
}
static uint32_t handle_map(int k, uint32_t entries)
{
    uint32_t self = heap(k, 0x44), values[4], i;

    for (i = 0; i < entries; i++) {
        values[i] = fake(k, 0x24);
        AT32(values[i] + 0x18) = 0x100 + rnd(100);
        AT32(values[i] + 0x1c) = 0x100 + rnd(100);
    }
    fill_map(k, self, 0, values);
    fill_map(k, self + 0x1c, entries, values);
    AT32(self + 0x3c) = 0x18;
    AT32(self + 0x40) = 1 + rnd(2);
    return self;
}
static uint32_t thread_state_fixture(int k)
{
    uint32_t self = heap(k, 0x118), tooltip = fake(k, 0x40);

    s_active = k;
    AT32(self) = IMAGE_AT(k, 0x988ac);
    AT32(self + 0xc) = heap(k, 20);
    AT32(self + 0x2c) = 0x2c00 + rnd(100);
    AT32(self + 0x30) = 0x3000 + rnd(100);
    AT32(self + 0xcc) = tooltip;
    return self;
}
static uint32_t module_thread_fixture(int k)
{
    uint32_t self = heap(k, 0x84), i, n = 1 + rnd(4);

    s_active = k;
    AT32(self) = IMAGE_AT(k, 0x988c4);
    for (i = 0; i < 5; i++)
        AT32(self + 0x14 + 4 * i) = i == 1 || !rnd(3) ? handle_map(k, 1 + rnd(3)) : 0;
    fill_map(k, self + 0x30, 0, NULL);
    fill_map(k, self + 0x4c, 0, NULL);
    fill_list(k, self + 0x68, n);
    return self;
}
static uint32_t module_state_fixture(int k)
{
    uint32_t self = heap(k, 0x1090), map = fake(k, 0x1c), values[3], slot;

    s_active = k;
    AT32(self) = IMAGE_AT(k, 0x988bc);
    AT32(self + 0x1060) = fake(k, 0x10);
    values[0] = self + 0x1064;          /* not deleted */
    values[1] = heap(k, 8);
    values[2] = heap(k, 8);
    fill_map(k, map, 3, values);
    AT32(map) = U(s_fake_vtable);
    AT32(self + 0x1088) = map;
    slot = cd_new_slot(k);
    AT32(self + 0x108c) = slot;
    CD2(k, 0x95d9, GLOBAL(k, 0xcbea0), slot, fake(k, 8));
    return self;
}
static uint32_t __cdecl made_factory(void)
{
    s_factory_runs[s_active]++;
    s_made[s_active][0] = fake(s_active, 16);
    return s_made[s_active][0];
}
static uint32_t __cdecl zero_factory(void) { s_factory_runs[s_active]++; return 0; }

/* --- accessors and their cells --- */
static void cleared_cells(int k, struct call *call)          /* nothing made yet: #3030 constructs the slot data */
{
    (void)call;
    GLOBAL(k, 0xcbea0) = 0;
    GLOBAL(k, 0xcbe98) = 0;
}
static void seen_constructed(const struct call *c)
{
    (void)c;
    CHECK(calls_of("TlsAlloc", ~0u) == 1 && GLOBAL(RETAIL, 0xcbea0) == IMAGE_AT(RETAIL, 0xcbea8) && GLOBAL(RETAIL, 0xcbe98));
    CHECK(GLOBAL(RETAIL, 0xcbea8) == s_sides[RETAIL].state.tls_count - 1 && calls_of("InitializeCriticalSection", IMAGE_AT(RETAIL, 0xcbea8 + 0x1c)) == 1);
}
static void cleared_thread_slot(int k, struct call *call)
{
    (void)call;
    cd_slot_data(k);
    GLOBAL(k, 0xcbe98) = 0;
}
static void seen_slot_taken(const struct call *c)
{
    (void)c;
    CHECK(!calls_of("TlsAlloc", ~0u) && GLOBAL(RETAIL, 0xcbe98) && calls_of("LocalAlloc", 0x40) >= 1);
}
static void no_module_state(int k, struct call *call)        /* the process's is made through #3028 */
{
    uint32_t state = cd_thread_state(k);

    (void)call;
    AT32(state + 4) = 0;
    GLOBAL(k, 0xcbe9c) = 0;
}
static void seen_module_made(const struct call *c)
{
    CHECK(c->eax && c->eax == GLOBAL(RETAIL, 0xcbe9c) && calls_of("EnterCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(16))) == 1);
}
static void own_module_state(int k, struct call *call)
{
    uint32_t state = cd_thread_state(k);

    (void)call;
    s_made[k][0] = AT32(state + 4) = heap(k, 0x1090);
}
static void seen_own_module(const struct call *c) { CHECK(c->eax == s_made[RETAIL][0]); }
static uint32_t cd_module_state(int k) { cd_thread_state(k); return ((uint32_t (*)(void))IMAGE_AT(k, 0x1083))(); }
static void fresh_module_thread(int k, struct call *call)
{
    (void)call;
    s_made[k][0] = cd_module_state(k) + 0x108c;
    AT32(s_made[k][0]) = 0;
}
static void seen_module_thread_made(const struct call *c)
{
    CHECK(c->eax && calls_of("LocalAlloc", 0x40) == 1 && AT32(c->eax) == IMAGE_AT(RETAIL, 0x988c4) && AT32(s_made[RETAIL][0]));
}
static void set_state_argument(int k, struct call *call)
{
    uint32_t state = cd_thread_state(k);

    AT32(state + 4) = rnd(2) ? heap(k, 8) : 0;
    s_made[k][0] = AT32(state + 4);
    s_made[k][1] = state;
    call->arguments[0] = heap(k, 8);
}
static void seen_swapped(const struct call *c) { CHECK(c->eax == s_made[RETAIL][0] && AT32(s_made[RETAIL][1] + 4) == c->arguments[0]); }
static void restore_state(int k, struct call *call)
{
    s_made[k][1] = cd_thread_state(k);
    AT32(s_made[k][1] + 4) = 0;
    call->self = heap(k, 4);
    AT32(call->self) = heap(k, 8);
}
static void seen_restored(const struct call *c) { CHECK(AT32(s_made[RETAIL][1] + 4) == AT32(c->self)); }
static void set_new_handler(int k, struct call *call)
{
    cd_thread_state(k);
    s_made[k][1] = ((uint32_t (*)(void))IMAGE_AT(k, 0x10fd))();
    s_made[k][0] = AT32(s_made[k][1] + 0x28);
    call->arguments[0] = heap(k, 4);
}
static void seen_handler(const struct call *c)
{
    CHECK(c->arguments[0] != s_made[RETAIL][0] && c->eax == s_made[RETAIL][0] && AT32(s_made[RETAIL][1] + 0x28) == c->arguments[0]);
}

/* --- #3030 --- */
static void local_holder(int k, struct call *call)          /* no slot yet, then a value made */
{
    cd_slot_data(k);
    s_factory_runs[k] = 0;
    call->self = heap(k, 4);
    call->arguments[0] = U(made_factory);
}
static void seen_local_made(const struct call *c)
{
    CHECK(s_factory_runs[RETAIL] == 1 && AT32(c->self) && c->eax == s_made[RETAIL][0]);
}
static void local_holder_set(int k, struct call *call)      /* the value is there: the factory is not called */
{
    uint32_t data = cd_slot_data(k);

    local_holder(k, call);
    AT32(call->self) = cd_new_slot(k);
    s_made[k][1] = fake(k, 8);
    CD2(k, 0x95d9, data, AT32(call->self), s_made[k][1]);
}
static void seen_local_found(const struct call *c) { CHECK(!s_factory_runs[RETAIL] && c->eax == s_made[RETAIL][1]); }
static void local_holder_canary(int k, struct call *call)   /* a record below the slot and a factory of 0: written past its count */
{
    uint32_t data = heap(k, 0x10), values = heap(k, 64 * 4), slot;

    local_holder(k, call);
    call->arguments[0] = U(zero_factory);
    AT32(call->self) = slot = cd_new_slot(k);
    CHECK(slot >= 2 && slot < 64);
    AT32(data) = IMAGE_AT(k, 0x988d4);
    AT32(data + 8) = 1;
    AT32(data + 0xc) = values;
    AT32(values + slot * 4) = 0xcafef00d;
    *tls_of(k, 0) = data;
    s_made[k][1] = values + slot * 4;
}
static void seen_canary(const struct call *c) { CHECK(s_factory_runs[RETAIL] == 1 && !c->eax && !AT32(s_made[RETAIL][1])); }

/* a second thread: #3030 makes that thread's record and value, #2854 frees both threads', #2428 cleans up */
static uint32_t __cdecl two_threads(void)
{
    int k = s_active;
    uint32_t holder = s_made[k][2], data = GLOBAL(k, 0xcbea0), find = internal_function(3030, k), release_slot = internal_function(2854, k), clean = internal_function(2428, k), t, got = 0;

    for (t = 0; t < 2; t++) {
        s_sides[k].state.thread = t;
        got += ((this1_fn *)find)(holder, U(made_factory)) != 0;
    }
    s_sides[k].state.thread = 0;
    ((this1_fn *)release_slot)(data, AT32(holder));
    ((void (__attribute__((thiscall)) *)(uint32_t, uint32_t, uint32_t))clean)(data, 0, 1);
    return got;
}
static void second_thread(int k, struct call *call)
{
    (void)call;
    cd_slot_data(k);
    s_factory_runs[k] = 0;
    s_made[k][2] = heap(k, 4);
    s_sides[k].state.thread = 0;
}
static void seen_two_threads(const struct call *c)
{
    CHECK(c->eax == 2 && s_factory_runs[RETAIL] == 2 && calls_of("virtual delete", ~0u) == 2 && calls_of("LocalAlloc", 0x40) >= 1);
}

/* --- locks --- */
static uint32_t s_lock;
static void fresh_locks(int k, struct call *call, uint32_t version)
{
    s_lock = rnd(17);
    s_version[k] = version;
    GLOBAL(k, 0xcda40) = 0;
    GLOBAL(k, 0xcdbe0) = !(version >> 31);       /* the other answer, so that the write is seen */
    GLOBAL(k, 0xcdc00 + s_lock * 4) = 0;
    call->arguments[0] = s_lock;
}
static void lock_nt(int k, struct call *call) { fresh_locks(k, call, 0x05650004); }
static void lock_win32s(int k, struct call *call) { fresh_locks(k, call, 0x80000003); }
typedef void __stdcall lock_fn(uint32_t);
static void lock_started(int k, struct call *call)          /* the CD's own takes and releases it: initialised, free */
{
    s_active = k;
    s_lock = rnd(17);
    ((lock_fn *)IMAGE_AT(k, 0x1271))(s_lock);
    ((lock_fn *)IMAGE_AT(k, 0x12e2))(s_lock);
    call->arguments[0] = s_lock;
}
static void lock_held(int k, struct call *call)
{
    lock_started(k, call);
    ((lock_fn *)IMAGE_AT(k, 0x1271))(s_lock);
}
static void seen_locked_new(const struct call *c)
{
    (void)c;
    s_version[0] = s_version[1] = 0x05650004;
    CHECK(GLOBAL(RETAIL, 0xcda40) == 1 && !GLOBAL(RETAIL, 0xcdbe0) && GLOBAL(RETAIL, 0xcdc00 + s_lock * 4) == 1);
    CHECK(calls_of("GetVersion", ~0u) == 1 && calls_of("EnterCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(s_lock))) == 1);
}
static void seen_locked_none(const struct call *c)
{
    (void)c;
    s_version[0] = s_version[1] = 0x05650004;
    CHECK(calls_of("GetVersion", ~0u) == 1 && GLOBAL(RETAIL, 0xcdbe0) == 1 && !calls_of("EnterCriticalSection", ~0u) && !calls_of("InitializeCriticalSection", ~0u));
}
static void seen_entered(const struct call *c)
{
    (void)c;
    CHECK(calls_of("EnterCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(s_lock))) == 1 && !calls_of("InitializeCriticalSection", ~0u) && *lock_count_at(RETAIL, s_lock) == 1);
}
static void seen_left(const struct call *c) { (void)c; CHECK(calls_of("LeaveCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(s_lock))) == 1 && !*lock_count_at(RETAIL, s_lock)); }
static void unlock_none(int k, struct call *call)
{
    lock_started(k, call);
    cd_thread_state(k);
    GLOBAL(k, 0xcdbe0) = 1;
}
static void seen_not_left(const struct call *c) { (void)c; CHECK(!calls_of("LeaveCriticalSection", ~0u)); }
static void init_nt(int k, struct call *call) { fresh_locks(k, call, 0x05650004); }
static void init_win32s(int k, struct call *call) { fresh_locks(k, call, 0x80000003); }
static void init_again(int k, struct call *call) { lock_started(k, call); cd_thread_state(k); }
static void seen_init_nt(const struct call *c)
{
    s_version[0] = s_version[1] = 0x05650004;
    CHECK(c->eax == 1 && calls_of("GetVersion", ~0u) == 1 && calls_of("InitializeCriticalSection", IMAGE_AT(RETAIL, 0xcdbe8)) == 1);
    CHECK(!GLOBAL(RETAIL, 0xcdbe0) && !calls_of("EnterCriticalSection", ~0u));
}
static void seen_init_win32s(const struct call *c)
{
    s_version[0] = s_version[1] = 0x05650004;
    CHECK(c->eax == 1 && calls_of("GetVersion", ~0u) == 1 && GLOBAL(RETAIL, 0xcdbe0) == 1 && !calls_of("InitializeCriticalSection", ~0u));
    CHECK(!calls_of("EnterCriticalSection", ~0u));
}
static void seen_init_again(const struct call *c) { CHECK(c->eax == 1 && !calls_of("GetVersion", ~0u)); }

/* --- the slot data --- */
static void new_slot_data(int k, struct call *call) { s_active = k; call->self = heap(k, 0x34); memset((void *)call->self, 0xa5, 0x34); }
static void new_slot_data_no_tls(int k, struct call *call) { new_slot_data(k, call); call->fail_import = FAIL_TLS_ALLOC; }
static void seen_slot_data_made(const struct call *c)
{
    CHECK(c->eax == c->self && calls_of("TlsAlloc", ~0u) == 1 && AT32(c->self) == s_sides[RETAIL].state.tls_count - 1);
    CHECK(!AT32(c->self + 4) && AT32(c->self + 8) == 1 && !AT32(c->self + 0xc) && !AT32(c->self + 0x10) && !AT32(c->self + 0x14) && AT32(c->self + 0x18) == 4);
}
static void seen_memory_thrown(const struct call *c) { CHECK(c->fault == CPP_THROW && c->info == IMAGE_AT(RETAIL, CD_MEMORY_THROW_INFO)); }
static uint32_t fresh_slot_data(int k) { s_active = k; return CD0(k, 0xa70a, heap(k, 0x34)); }
static void alloc_first(int k, struct call *call) { call->self = fresh_slot_data(k); }
static void seen_first_slot(const struct call *c) { CHECK(c->eax == 1 && calls_of("GlobalAlloc", 0x2002) == 1 && !calls_of("GlobalReAlloc", ~0u)); }
static void alloc_next(int k, struct call *call)
{
    uint32_t i, n = 1 + rnd(20);

    call->self = fresh_slot_data(k);
    for (i = 0; i < n; i++)
        CD0(k, 0xa74b, call->self);
    s_made[k][0] = n;
}
static void seen_next_slot(const struct call *c) { CHECK(c->eax == s_made[RETAIL][0] + 1 && !calls_of("GlobalAlloc", ~0u) && !calls_of("GlobalReAlloc", ~0u)); }
static void alloc_freed(int k, struct call *call)
{
    uint32_t i, n = 31, freed = 1 + rnd(31);    /* the block is full, so the search starts again */

    call->self = fresh_slot_data(k);
    for (i = 0; i < n; i++)
        CD0(k, 0xa74b, call->self);
    CD1(k, 0x14160, call->self, freed);
    s_made[k][0] = freed;
}
static void seen_reused(const struct call *c) { CHECK(c->eax == s_made[RETAIL][0]); }
static void alloc_grow(int k, struct call *call)
{
    uint32_t i;

    call->self = fresh_slot_data(k);
    for (i = 0; i < 31; i++)
        CD0(k, 0xa74b, call->self);
}
static void seen_grown(const struct call *c) { CHECK(c->eax == 32 && calls_of("GlobalReAlloc", ~0u) == 1 && AT32(c->self + 4) == 0x40); }
static void alloc_no_memory(int k, struct call *call) { alloc_first(k, call); call->fail_import = FAIL_GLOBAL_ALLOC; }
static void seen_alloc_failed(const struct call *c)
{
    seen_memory_thrown(c);
    CHECK(calls_of("GlobalAlloc", 0x2002) == 1 && calls_of("LeaveCriticalSection", c->self + 0x1c) == 1 && !AT32(c->self + 4));
}
/* a record on the first thread for `slot` (none when `slot` is 0), in slot data with `count` slots taken */
static void set_fixture(int k, struct call *call, uint32_t record, uint32_t slot, uint32_t value)
{
    uint32_t data = fresh_slot_data(k), i;

    for (i = 0; i < 8; i++)
        CD0(k, 0xa74b, data);
    if (record)
        CD2(k, 0x95d9, data, record, fake(k, 8));
    call->self = data;
    call->arguments[0] = slot;
    call->arguments[1] = value ? heap(k, 8) : 0;
    s_made[k][0] = data;
}
static uint32_t record_of(int k, uint32_t data) { return s_sides[k].state.tls[0][AT32(data)]; }
static void set_new(int k, struct call *call) { set_fixture(k, call, 0, 1 + rnd(8), 1); }
static void set_new_null(int k, struct call *call) { set_fixture(k, call, 0, 1 + rnd(8), 0); }
static void set_inside(int k, struct call *call)        /* a marker in the place, so that storing null is seen */
{
    set_fixture(k, call, 8, 1 + rnd(8), rnd(2));
    AT32(AT32(record_of(k, call->self) + 0xc) + call->arguments[0] * 4) = 0x5eed;
}
static void set_grow(int k, struct call *call)          /* the record was made when 8 slots existed: 20 more now */
{
    uint32_t i;

    set_fixture(k, call, 8, 9 + rnd(20), 1);
    for (i = 0; i < 20; i++)
        CD0(k, 0xa74b, call->self);
}
static void set_null_past(int k, struct call *call) { set_fixture(k, call, 8, 9, 0); }       /* MFC-3 */
static void seen_record_made(const struct call *c)
{
    uint32_t record = record_of(RETAIL, c->self);

    CHECK(record && calls_of("LocalAlloc", 0x40) == 1 && calls_of("LocalAlloc", 0) == 1 && AT32(AT32(record + 0xc) + c->arguments[0] * 4) == c->arguments[1]);
}
static void seen_stored(const struct call *c)
{
    CHECK(!calls_of("LocalAlloc", ~0u) && !calls_of("LocalReAlloc", ~0u) && AT32(AT32(record_of(RETAIL, c->self) + 0xc) + c->arguments[0] * 4) == c->arguments[1]);
}
static void seen_regrown(const struct call *c)
{
    uint32_t record = record_of(RETAIL, c->self), count = AT32(record + 8), i;

    CHECK(calls_of("LocalReAlloc", ~0u) == 1 && calls_of("memset", ~0u) == 1 && count == AT32(c->self + 0xc) && count > 9);
    for (i = 9; i < count; i++)         /* the record had 9: everything past it was zeroed, then one value stored */
        CHECK(AT32(AT32(record + 0xc) + 4 * i) == (i == c->arguments[0] ? c->arguments[1] : 0));
}
static void set_no_record_memory(int k, struct call *call) { set_new(k, call); call->fail_import = FAIL_LOCAL_ALLOC; }
static void set_no_values_memory(int k, struct call *call) { set_grow(k, call); call->fail_import = FAIL_LOCAL_REALLOC; }
static void seen_no_record(const struct call *c) { seen_memory_thrown(c); CHECK(!record_of(RETAIL, c->self) && calls_of("LocalAlloc", 0x40) == 1); }
static void seen_no_values(const struct call *c)
{
    seen_memory_thrown(c);
    CHECK(calls_of("LocalReAlloc", ~0u) == 1 && !AT32(record_of(RETAIL, c->self) + 0xc) && !calls_of("TlsSetValue", ~0u));
}
static void free_values(int k, struct call *call)          /* two records, one too short for the slot */
{
    uint32_t data = fresh_slot_data(k), first = CD0(k, 0xa74b, data), slot, i;

    s_sides[k].state.thread = 1;                /* its record is made while one slot exists */
    CD2(k, 0x95d9, data, first, fake(k, 8));
    s_sides[k].state.thread = 0;
    for (i = 0; i < 3; i++)
        slot = CD0(k, 0xa74b, data);
    CD2(k, 0x95d9, data, slot, fake(k, 8));
    call->self = data;
    call->arguments[0] = rnd(2) ? slot : first;
}
static void seen_values_freed(const struct call *c)
{
    uint32_t short_record = s_sides[RETAIL].state.tls[1][AT32(c->self)];

    CHECK(AT32(short_record + 8) == 2 && calls_of("virtual delete", ~0u) == 1 && calls_of("EnterCriticalSection", c->self + 0x1c) == 1);
    CHECK(!(AT32(AT32(c->self + 0x10) + c->arguments[0] * 8) & 1));
}
static void add_head(int k, struct call *call)
{
    call->self = heap(k, 8);
    AT32(call->self) = rnd(2) ? heap(k, 16) : 0;
    AT32(call->self + 4) = 4;
    call->arguments[0] = heap(k, 16);
    memset((void *)call->arguments[0], 0xa5, 16);
    s_made[k][0] = AT32(call->self);
}
static void seen_added(const struct call *c) { CHECK(AT32(c->self) == c->arguments[0] && AT32(c->arguments[0] + 4) == s_made[RETAIL][0]); }
static void holder_with_slot(int k, struct call *call)
{
    uint32_t data = cd_slot_data(k);

    call->self = heap(k, 4);
    AT32(call->self) = cd_new_slot(k);
    CD2(k, 0x95d9, data, AT32(call->self), fake(k, 8));
}
static void seen_holder_freed(const struct call *c) { CHECK(!AT32(c->self) && calls_of("virtual delete", ~0u) == 1); }
static void holder_empty(int k, struct call *call)      /* no slot, or a slot but no slot data */
{
    cd_slot_data(k);
    call->self = heap(k, 4);
    if (rnd(2)) {
        AT32(call->self) = 5;
        GLOBAL(k, 0xcbea0) = 0;
    }
}
static void seen_holder_empty(const struct call *c) { CHECK(!AT32(c->self) && !calls_of("virtual delete", ~0u) && !calls_of("EnterCriticalSection", ~0u)); }

/* --- the collections --- */
static void free_chain(int k, struct call *call)
{
    uint32_t i, n = rnd(4), next = 0;

    s_active = k;
    for (i = 0; i < n; i++) {
        uint32_t block = heap(k, 8);

        AT32(block) = next;
        next = block;
    }
    call->self = next;
    s_made[k][0] = n;
}
static void seen_chain(const struct call *c) { (void)c; CHECK(calls_of("free", ~0u) == s_made[RETAIL][0]); }
static void construct_collection(int k, struct call *call)
{
    call->self = heap(k, 0x1c);
    memset((void *)call->self, 0xa5, 0x1c);
    call->arguments[0] = 1 + rnd(20);
}
static void seen_map_made(const struct call *c) { CHECK(c->eax == c->self && AT32(c->self) == IMAGE_AT(RETAIL, 0x9874c) && AT32(c->self + 8) == 0x11); }
static void seen_list_made(const struct call *c) { CHECK(c->eax == c->self && AT32(c->self) == IMAGE_AT(RETAIL, 0x986e4) && AT32(c->self + 0x18) == c->arguments[0]); }
static void full_map(int k, struct call *call)
{
    uint32_t values[4] = {0x11, 0x22, 0x33, 0x44};

    s_active = k;
    call->self = heap(k, 0x1c);
    fill_map(k, call->self, 1 + rnd(4), values);
    AT32(call->self + 0x10) = heap(k, 4);
}
static void seen_emptied(const struct call *c)
{
    CHECK(!AT32(c->self + 4) && !AT32(c->self + 0xc) && !AT32(c->self + 0x10) && !AT32(c->self + 0x14) && calls_of("free", ~0u) == 2);
}
static void seen_map_gone(const struct call *c) { seen_emptied(c); CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4)); }
static void map_step(int k, struct call *call)          /* from the start, or from a node */
{
    uint32_t i;

    full_map(k, call);
    for (i = 0; i < 3; i++)
        call->arguments[i] = heap(k, 4);
    AT32(call->arguments[0]) = rnd(2) ? 0xffffffffu : AT32(call->self + 0x14) + 4;
}
static void seen_stepped(const struct call *c) { CHECK(AT32(c->arguments[1]) >= 0x1000 && AT32(c->arguments[2])); }
static void kept_handle_map(int k, struct call *call, uint32_t entries)     /* and the values, which retail frees the way to */
{
    uint32_t i;

    s_active = k;
    s_made[k][0] = entries;
    call->self = handle_map(k, entries);
    for (i = 0; i < entries; i++)
        s_made[k][1 + i] = AT32(AT32(call->self + 0x1c + 0x14) + 4 + 12 * i + 8);
}
static void temporaries(int k, struct call *call) { kept_handle_map(k, call, rnd(4)); }
static void seen_temporaries(const struct call *c)
{
    uint32_t i, two = AT32(c->self + 0x40) == 2;

    CHECK(calls_of("virtual delete", ~0u) == s_made[RETAIL][0]);
    for (i = 0; i < s_made[RETAIL][0]; i++)
        CHECK(!AT32(s_made[RETAIL][1 + i] + 0x18) && (AT32(s_made[RETAIL][1 + i] + 0x1c) == 0) == two);
}
static void handle_map_gone(int k, struct call *call) { kept_handle_map(k, call, 1 + rnd(3)); }
static void seen_handle_map(const struct call *c) { seen_temporaries(c); CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4) && AT32(c->self + 0x1c) == IMAGE_AT(RETAIL, 0x980c4)); }
static void handle_map_throws(int k, struct call *call) { handle_map_gone(k, call); s_throws[k] = 1; }
static void seen_handle_map_thrown(const struct call *c)
{
    CHECK(c->fault == CPP_THROW && AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4) && AT32(c->self + 0x1c) == IMAGE_AT(RETAIL, 0x980c4));
}
static void full_list(int k, struct call *call)
{
    s_active = k;
    call->self = heap(k, 0x1c);
    s_made[k][0] = 1 + rnd(4);
    fill_list(k, call->self, s_made[k][0]);
    AT32(call->self + 0x10) = heap(k, 4);
}
static void seen_list_emptied(const struct call *c)
{
    CHECK(!AT32(c->self + 4) && !AT32(c->self + 8) && !AT32(c->self + 0xc) && !AT32(c->self + 0x10) && !AT32(c->self + 0x14) && calls_of("free", ~0u) == 1);
}
static void seen_list_gone(const struct call *c) { seen_list_emptied(c); CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x980c4)); }
static void free_node(int k, struct call *call)
{
    full_list(k, call);
    call->arguments[0] = AT32(call->self + 4);
}
static void seen_node_freed(const struct call *c)
{
    CHECK(AT32(c->self + 0xc) == s_made[RETAIL][0] - 1 && calls_of("free", ~0u) == (s_made[RETAIL][0] == 1));
}
static void remove_head(int k, struct call *call)
{
    full_list(k, call);
    s_made[k][1] = AT32(AT32(call->self + 4) + 8);
}
static void seen_removed(const struct call *c) { CHECK(c->eax == s_made[RETAIL][1] && AT32(c->self + 0xc) == s_made[RETAIL][0] - 1); }

/* --- constructors and factories --- */
static void raw_object_of(int k, struct call *call, uint32_t size)
{
    s_active = k;
    call->self = heap(k, size);
    memset((void *)call->self, 0xa5, size);
}
static void raw_thread_state(int k, struct call *call) { raw_object_of(k, call, 0x118); }
static void raw_module_thread(int k, struct call *call) { raw_object_of(k, call, 0x84); }
static void raw_module(int k, struct call *call)
{
    raw_object_of(k, call, 0x1090);
    call->arguments[0] = rnd(2);
    call->arguments[1] = heap(k, 4);
    call->arguments[2] = 0x400 + rnd(64);
    call->arguments[3] = rnd(2);
}
#define SEEN_MADE(name, offset) static void name(const struct call *c) { CHECK(c->eax == c->self && AT32(c->self) == IMAGE_AT(RETAIL, offset)); }
SEEN_MADE(seen_thread_made, 0x988ac)
SEEN_MADE(seen_module_thread_built, 0x988c4)
SEEN_MADE(seen_module_built, 0x988bc)
static void nothing_to_give(int k, struct call *call) { (void)call; cd_thread_state(k); }
static void no_local_memory(int k, struct call *call) { nothing_to_give(k, call); call->fail_import = FAIL_LOCAL_ALLOC; }
#define SEEN_FACTORY(name, offset, bytes) static void name(const struct call *c) { CHECK(c->eax && AT32(c->eax) == IMAGE_AT(RETAIL, offset) && \
    calls_of("LocalAlloc", 0x40) == 1 && find_block(RETAIL, c->eax)->size == bytes); }
SEEN_FACTORY(seen_new_thread_state, 0x988ac, 0x118)
SEEN_FACTORY(seen_new_module_thread, 0x988c4, 0x84)
SEEN_FACTORY(seen_new_module, 0x988cc, 0x1090)
static void seen_alloc_thrown(const struct call *c) { seen_memory_thrown(c); CHECK(calls_of("LocalAlloc", 0x40) == 1); }
static void local_size(int k, struct call *call) { nothing_to_give(k, call); call->arguments[0] = 1 + rnd(64); }
static void local_size_fails(int k, struct call *call) { local_size(k, call); call->fail_import = FAIL_LOCAL_ALLOC; }
static void seen_block(const struct call *c) { CHECK(c->eax && find_block(RETAIL, c->eax)->size == c->arguments[0]); }
static void local_delete_block(int k, struct call *call) { s_active = k; call->arguments[0] = rnd(4) ? heap(k, 16) : 0; }
static void seen_deleted(const struct call *c) { CHECK(calls_of("LocalFree", ~0u) == !!c->arguments[0]); }

/* --- destructors --- */
static void destroy_thread_state(int k, struct call *call) { call->self = thread_state_fixture(k); }
static void destroy_thread_state_throws(int k, struct call *call) { destroy_thread_state(k, call); s_throws[k] = 1; }
static void destroy_bare_thread_state(int k, struct call *call)
{
    s_active = k;
    call->self = heap(k, 0x118);
}
static void seen_thread_destroyed(const struct call *c)
{
    CHECK(calls_of("virtual DestroyWindow", ~0u) == 1 && calls_of("virtual delete", ~0u) == 1 && calls_of("UnhookWindowsHookEx", ~0u) == 2
          && calls_of("free", ~0u) == 1 && AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4));
}
static void seen_thread_thrown(const struct call *c)
{
    CHECK(c->fault == CPP_THROW && !calls_of("UnhookWindowsHookEx", ~0u) && AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4));
}
static void seen_bare_destroyed(const struct call *c) { CHECK(!calls_of("free", ~0u) && AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4)); }
static void destroy_module_thread(int k, struct call *call) { call->self = module_thread_fixture(k); }
static void destroy_module_thread_throws(int k, struct call *call) { destroy_module_thread(k, call); s_throws[k] = 1; }
static void seen_module_thread_destroyed(const struct call *c)
{
    CHECK(calls_of("virtual delete", ~0u) >= 1 && AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4) && AT32(c->self + 0x30) == IMAGE_AT(RETAIL, 0x980c4)
          && AT32(c->self + 0x68) == IMAGE_AT(RETAIL, 0x980c4));
}
static void seen_module_thread_thrown(const struct call *c) { CHECK(c->fault == CPP_THROW); seen_module_thread_destroyed(c); }
static void destroy_module(int k, struct call *call) { call->self = module_state_fixture(k); }
static void destroy_module_throws(int k, struct call *call) { destroy_module(k, call); s_throws[k] = 1; }
static void seen_module_destroyed(const struct call *c)
{
    CHECK(calls_of("virtual delete", ~0u) == 3 && calls_of("free", ~0u) >= 2 && !AT32(c->self + 0x108c) && AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4));
}
static void seen_module_thrown(const struct call *c)        /* the first delete throws: the holder is still freed */
{
    CHECK(c->fault == CPP_THROW && !AT32(c->self + 0x108c) && AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4));
}
static void no_track(int k, struct call *call) { raw_object_of(k, call, 16); }
static void seen_no_track(const struct call *c) { CHECK(AT32(c->self) == IMAGE_AT(RETAIL, 0x988b4)); }
#define DELETING_FIXTURE(name, build)                                                           \
    static void name(int k, struct call *call) { build(k, call); call->arguments[0] = rnd(2); }
DELETING_FIXTURE(delete_no_track_block, no_track)
DELETING_FIXTURE(delete_thread_state_block, destroy_thread_state)
DELETING_FIXTURE(delete_module_thread_block, destroy_module_thread)
DELETING_FIXTURE(delete_module_block, destroy_module)
static void seen_deleting(const struct call *c) { CHECK(c->eax == c->self && calls_of("LocalFree", c->self) == c->arguments[0]); }
/* an array of three, or one; the count is before the array */
static void collections_array(int k, struct call *call, uint32_t is_list, uint32_t flags)
{
    uint32_t base, i;

    s_active = k;
    base = heap(k, 4 + 3 * 0x1c);
    AT32(base) = 1 + rnd(3);
    for (i = 0; i < 3; i++) {
        uint32_t values[2] = {1, 2};

        if (is_list)
            fill_list(k, base + 4 + i * 0x1c, rnd(3));
        else
            fill_map(k, base + 4 + i * 0x1c, rnd(3), values);
    }
    if (flags & 2)
        call->self = base + 4;
    else {
        call->self = heap(k, 0x1c);
        memcpy((void *)call->self, (void *)(base + 4), 0x1c);
    }
    call->arguments[0] = flags;
}
static void delete_list(int k, struct call *call) { collections_array(k, call, 1, rnd(2)); }
static void delete_lists(int k, struct call *call) { collections_array(k, call, 1, 2 | rnd(2)); }
static void delete_map(int k, struct call *call) { collections_array(k, call, 0, rnd(2)); }
static void delete_maps(int k, struct call *call) { collections_array(k, call, 0, 2 | rnd(2)); }
static void seen_collection_deleted(const struct call *c)
{
    CHECK(c->eax == c->self && (c->arguments[0] & 2 ? calls_of("free", c->self - 4) == 1 : calls_of("free", c->self) == (c->arguments[0] & 1)));
}
/* the object is constructed, then filled with hooks, or with handle maps and list entries, then destroyed by the other */
static uint32_t cross_fill(uint32_t which, uint32_t ours_makes)
{
    int k = s_active;
    uint32_t self = s_made[k][0], source = s_made[k][1], make, destroy, i;

    make = ours_makes ? internal_function(which ? 271 : 262, k) : IMAGE_AT(k, which ? 0x97bf : 0x95c2);
    destroy = ours_makes ? IMAGE_AT(k, which ? 0x139de : 0x1393f) : internal_function(which ? 601 : 595, k);
    ((this0_fn *)make)(self);
    if (which) {
        for (i = 0; i < 5; i++)
            AT32(self + 0x14 + 4 * i) = AT32(source + 0x14 + 4 * i);
        memcpy((void *)(self + 0x68), (void *)(source + 0x68), 0x1c);
    } else {
        AT32(self + 0xc) = AT32(source + 0xc);
        AT32(self + 0x2c) = AT32(source + 0x2c);
        AT32(self + 0x30) = AT32(source + 0x30);
        AT32(self + 0xcc) = AT32(source + 0xcc);
    }
    ((this0_fn *)destroy)(self);
    return self;
}
static uint32_t __cdecl ours_thread_cross(void) { return cross_fill(0, 1); }
static uint32_t __cdecl cd_thread_cross(void) { return cross_fill(0, 0); }
static uint32_t __cdecl ours_module_cross(void) { return cross_fill(1, 1); }
static uint32_t __cdecl cd_module_cross(void) { return cross_fill(1, 0); }
static void cross_thread(int k, struct call *call) { (void)call; s_made[k][1] = thread_state_fixture(k); s_made[k][0] = heap(k, 0x118); }
static void cross_module(int k, struct call *call) { (void)call; s_made[k][1] = module_thread_fixture(k); s_made[k][0] = heap(k, 0x84); }
static void seen_cross_thread(const struct call *c)
{
    CHECK(calls_of("UnhookWindowsHookEx", ~0u) == 2 && calls_of("free", ~0u) == 1 && AT32(c->eax) == IMAGE_AT(RETAIL, 0x988b4));
}
static void seen_cross_module(const struct call *c)
{
    CHECK(calls_of("virtual delete", ~0u) >= 1 && calls_of("free", ~0u) >= 2 && AT32(c->eax) == IMAGE_AT(RETAIL, 0x988b4));
}
static void no_arguments(int k, struct call *call) { (void)call; s_active = k; }
static void any_size(int k, struct call *call) { s_active = k; call->arguments[0] = rnd(100); call->count = 1; }
static void seen_class_map(const struct call *c) { CHECK(c->eax == IMAGE_AT(RETAIL, 0x98720)); }
static void seen_class_list(const struct call *c) { CHECK(c->eax == IMAGE_AT(RETAIL, 0x986b8)); }

/* --- #3028 without a throw --- */
static uint32_t __cdecl factory_plain(void) { s_factory_runs[s_active]++; return 0x5a5a; }
static void process_first(int k, struct call *call) { process_local_throwing(k, call, factory_plain); cd_thread_state(k); }
static void seen_first_use(const struct call *c)
{
    CHECK(c->eax == 0x5a5a && GLOBAL(RETAIL, CD_MODULE_CELL) == 0x5a5a && calls_of("LeaveCriticalSection", IMAGE_AT(RETAIL, CD_LOCK(16))) == 1);
}
static void process_made(int k, struct call *call) { process_first(k, call); GLOBAL(k, CD_MODULE_CELL) = 0x1234; }
static void seen_already(const struct call *c) { CHECK(c->eax == 0x1234 && !s_factory_runs[RETAIL] && !calls_of("EnterCriticalSection", ~0u)); }

#define THROWING(name, set, witness) {name, 0, 4, 'v', 1, 0, set, 1, {0}, NULL, NULL, 3028, witness, 0, 1}
#define ROWS_24A \
    THROWING("internal #3028 CException", throwing_cexception, seen_cexception), \
    THROWING("internal #3028 other throw", throwing_unrelated, seen_unrelated), \
    THROWING("internal #3028 access fault", throwing_fault, seen_access), \
    {"internal #1176 constructs the slot data", 0, 0, 'p', 0, 0, cleared_cells, 1, {0}, NULL, NULL, 1176, seen_constructed, 1}, \
    {"internal #1176 takes its slot", 0, 0, 'p', 0, 0, cleared_thread_slot, 1, {0}, NULL, NULL, 1176, seen_slot_taken, 1}, \
    {"#1168 makes the process state", 1168, 0, 'p', 0, 0, no_module_state, 1, {0}, NULL, NULL, 0, seen_module_made, 1}, \
    {"#1168 the thread's own state", 1168, 0, 'p', 0, 0, own_module_state, 1, {0}, NULL, NULL, 0, seen_own_module, 1}, \
    {"internal #1169 makes its state", 0, 0, 'p', 0, 0, fresh_module_thread, 1, {0}, NULL, NULL, 1169, seen_module_thread_made, 1}, \
    {"internal #1243", 0, 4, 'p', 0, 0, set_state_argument, 1, {0}, NULL, NULL, 1243, seen_swapped, 1}, \
    {"internal #599", 0, 0, 'v', 0, 0, restore_state, 1, {0}, NULL, NULL, 599, seen_restored, 1}, \
    {"internal #1244", 0, 4, 'p', 0, 0, set_new_handler, 1, {0}, NULL, NULL, 1244, seen_handler, 1}, \
    {"internal #3030 makes the value", 0, 4, 'p', 0, 0, local_holder, 1, {0}, NULL, NULL, 3030, seen_local_made, 1}, \
    {"internal #3030 finds the value", 0, 4, 'p', 0, 0, local_holder_set, 1, {0}, NULL, NULL, 3030, seen_local_found, 1}, \
    {"internal #3030 zero past the count", 0, 4, 'p', 0, 0, local_holder_canary, 1, {0}, NULL, NULL, 3030, seen_canary, 1}, \
    {"#3030 and #2854 on two threads", 0, 0, 'n', 0, 0, second_thread, 1, {0}, NULL, two_threads, 0, seen_two_threads, 1}, \
    {"internal #3028 first use", 0, 4, 'p', 0, 0, process_first, 1, {0}, NULL, NULL, 3028, seen_first_use, 1}, \
    {"internal #3028 already made", 0, 4, 'p', 0, 0, process_made, 1, {0}, NULL, NULL, 3028, seen_already, 1}, \
    {"internal #1196 first lock NT", 0, 4, 'v', 0, 0, lock_nt, 1, {0}, NULL, NULL, 1196, seen_locked_new, 1}, \
    {"internal #1196 first lock Win32s", 0, 4, 'v', 0, 0, lock_win32s, 1, {0}, NULL, NULL, 1196, seen_locked_none, 1}, \
    {"internal #1196 again", 0, 4, 'v', 0, 0, lock_started, 1, {0}, NULL, NULL, 1196, seen_entered, 1}, \
    {"internal #1569", 0, 4, 'v', 0, 0, lock_held, 1, {0}, NULL, NULL, 1569, seen_left, 1}, \
    {"internal #1569 Win32s", 0, 4, 'v', 0, 0, unlock_none, 1, {0}, NULL, NULL, 1569, seen_not_left, 1}, \
    {"internal #1118 NT", 0, 0, 'n', 0, 0, init_nt, 1, {0}, NULL, NULL, 1118, seen_init_nt, 1}, \
    {"internal #1118 Win32s", 0, 0, 'n', 0, 0, init_win32s, 1, {0}, NULL, NULL, 1118, seen_init_win32s, 1}, \
    {"internal #1118 again", 0, 0, 'n', 0, 0, init_again, 1, {0}, NULL, NULL, 1118, seen_init_again, 1}, \
    {"internal #546", 0, 0, 'p', 0, 0, new_slot_data, 1, {0}, NULL, NULL, 546, seen_slot_data_made, 1}, \
    {"internal #546 no TLS index", 0, 0, 'p', 1, 0, new_slot_data_no_tls, 1, {0}, NULL, NULL, 546, seen_memory_thrown, 1}, \
    {"internal #1599 first block", 0, 0, 'n', 0, 0, alloc_first, 1, {0}, NULL, NULL, 1599, seen_first_slot, 1}, \
    {"internal #1599 next slot", 0, 0, 'n', 0, 0, alloc_next, 1, {0}, NULL, NULL, 1599, seen_next_slot, 1}, \
    {"internal #1599 reuses a slot", 0, 0, 'n', 0, 0, alloc_freed, 1, {0}, NULL, NULL, 1599, seen_reused, 1}, \
    {"internal #1599 grows", 0, 0, 'n', 0, 0, alloc_grow, 1, {0}, NULL, NULL, 1599, seen_grown, 1}, \
    {"internal #1599 no memory", 0, 0, 'n', 1, 0, alloc_no_memory, 1, {0}, NULL, NULL, 1599, seen_alloc_failed, 1}, \
    {"internal #6184 new record", 0, 8, 'v', 0, 0, set_new, 1, {0}, NULL, NULL, 6184, seen_record_made, 1}, \
    {"internal #6184 new record, null", 0, 8, 'v', 0, 0, set_new_null, 1, {0}, NULL, NULL, 6184, seen_record_made, 1}, \
    {"internal #6184 in place", 0, 8, 'v', 0, 0, set_inside, 1, {0}, NULL, NULL, 6184, seen_stored, 1}, \
    {"internal #6184 grows", 0, 8, 'v', 0, 0, set_grow, 1, {0}, NULL, NULL, 6184, seen_regrown, 1}, \
    {"internal #6184 null past the count (MFC-3)", 0, 8, 'v', 0, 0, set_null_past, 1, {0}, NULL, NULL, 6184, seen_stored, 1}, \
    {"internal #6184 no record memory", 0, 8, 'v', 1, 0, set_no_record_memory, 1, {0}, NULL, NULL, 6184, seen_no_record, 1}, \
    {"internal #6184 no values memory", 0, 8, 'v', 1, 0, set_no_values_memory, 1, {0}, NULL, NULL, 6184, seen_no_values, 1}, \
    {"internal #2854", 0, 4, 'v', 0, 0, free_values, 1, {0}, NULL, NULL, 2854, seen_values_freed, 1}, \
    {"internal #1000", 0, 4, 'v', 0, 0, add_head, 1, {0}, NULL, NULL, 1000, seen_added, 1}, \
    {"internal #805", 0, 0, 'v', 0, 0, holder_with_slot, 1, {0}, NULL, NULL, 805, seen_holder_freed, 1}, \
    {"internal #805 empty", 0, 0, 'v', 0, 0, holder_empty, 1, {0}, NULL, NULL, 805, seen_holder_empty, 1}, \
    {"internal #2841", 0, 0, 'v', 0, 0, free_chain, 1, {0}, NULL, NULL, 2841, seen_chain, 1}, \
    {"internal #394", 0, 4, 'p', 0, 0, construct_collection, 1, {0}, NULL, NULL, 394, seen_map_made, 1}, \
    {"internal #501", 0, 4, 'p', 0, 0, construct_collection, 1, {0}, NULL, NULL, 501, seen_list_made, 1}, \
    {"internal #5590", 0, 0, 'v', 0, 0, full_map, 1, {0}, NULL, NULL, 5590, seen_emptied, 1}, \
    {"internal #696", 0, 0, 'v', 0, 0, full_map, 1, {0}, NULL, NULL, 696, seen_map_gone, 1}, \
    {"internal #3435", 0, 12, 'v', 0, 0, map_step, 1, {0}, NULL, NULL, 3435, seen_stepped, 1}, \
    {"internal #2420", 0, 0, 'v', 0, 0, temporaries, 1, {0}, NULL, NULL, 2420, seen_temporaries, 1}, \
    {"internal 413ae3", 0, 0, 'v', 0, 0, handle_map_gone, 1, {0}, NULL, NULL, 0x13ae3, seen_handle_map, 1}, \
    {"internal 413ae3 throwing delete", 0, 0, 'v', 1, 0, handle_map_throws, 1, {0}, NULL, NULL, 0x13ae3, seen_handle_map_thrown, 1, 1}, \
    {"internal #5600", 0, 0, 'v', 0, 0, full_list, 1, {0}, NULL, NULL, 5600, seen_list_emptied, 1}, \
    {"internal #773", 0, 0, 'v', 0, 0, full_list, 1, {0}, NULL, NULL, 773, seen_list_gone, 1}, \
    {"internal #2851", 0, 4, 'v', 0, 0, free_node, 1, {0}, NULL, NULL, 2851, seen_node_freed, 1}, \
    {"internal #5621", 0, 0, 'p', 0, 0, remove_head, 1, {0}, NULL, NULL, 5621, seen_removed, 1}, \
    {"internal #262", 0, 0, 'p', 0, 0, raw_thread_state, 1, {0}, NULL, NULL, 262, seen_thread_made, 1}, \
    {"internal #271", 0, 0, 'p', 0, 0, raw_module_thread, 1, {0}, NULL, NULL, 271, seen_module_thread_built, 1}, \
    {"internal #270", 0, 16, 'p', 0, 0, raw_module, 1, {0}, NULL, NULL, 270, seen_module_built, 1}, \
    {"internal #269", 0, 12, 'p', 0, 0, raw_module, 1, {0}, NULL, NULL, 269, seen_module_built, 1}, \
    {"internal #2202", 0, 0, 'p', 0, 0, nothing_to_give, 1, {0}, NULL, NULL, 2202, seen_new_thread_state, 1}, \
    {"internal #2202 no memory", 0, 0, 'p', 1, 0, no_local_memory, 1, {0}, NULL, NULL, 2202, seen_alloc_thrown, 1}, \
    {"internal #2204", 0, 0, 'p', 0, 0, nothing_to_give, 1, {0}, NULL, NULL, 2204, seen_new_module_thread, 1}, \
    {"internal #2204 no memory", 0, 0, 'p', 1, 0, no_local_memory, 1, {0}, NULL, NULL, 2204, seen_alloc_thrown, 1}, \
    {"internal #2188", 0, 0, 'p', 0, 0, nothing_to_give, 1, {0}, NULL, NULL, 2188, seen_new_module, 1}, \
    {"internal #2188 no memory", 0, 0, 'p', 1, 0, no_local_memory, 1, {0}, NULL, NULL, 2188, seen_alloc_thrown, 1}, \
    {"internal #824", 0, 4, 'p', 0, 0, local_size, 1, {0}, NULL, NULL, 824, seen_block, 1}, \
    {"internal #824 no memory", 0, 4, 'p', 1, 0, local_size_fails, 1, {0}, NULL, NULL, 824, seen_alloc_thrown, 1}, \
    {"internal #826", 0, 4, 'v', 0, 0, local_delete_block, 1, {0}, NULL, NULL, 826, seen_deleted, 1}, \
    {"internal #1265", 0, 0, 'v', 1, 0, no_arguments, 1, {0}, NULL, NULL, 1265, seen_memory_thrown, 1}, \
    {"internal #1201", 0, 0, 'v', 1, 0, any_size, 1, {0}, NULL, NULL, 1201, seen_memory_thrown, 1}, \
    {"internal #595", 0, 0, 'v', 0, 0, destroy_thread_state, 1, {0}, NULL, NULL, 595, seen_thread_destroyed, 1}, \
    {"internal #595 empty state", 0, 0, 'v', 0, 0, destroy_bare_thread_state, 1, {0}, NULL, NULL, 595, seen_bare_destroyed, 1}, \
    {"internal #595 throwing tooltip", 0, 0, 'v', 1, 0, destroy_thread_state_throws, 1, {0}, NULL, NULL, 595, seen_thread_thrown, 1, 1}, \
    {"internal #600", 0, 0, 'v', 0, 0, destroy_module, 1, {0}, NULL, NULL, 600, seen_module_destroyed, 1}, \
    {"internal #600 throwing delete", 0, 0, 'v', 1, 0, destroy_module_throws, 1, {0}, NULL, NULL, 600, seen_module_thrown, 1, 1}, \
    {"internal #601", 0, 0, 'v', 0, 0, destroy_module_thread, 1, {0}, NULL, NULL, 601, seen_module_thread_destroyed, 1}, \
    {"internal #601 throwing delete", 0, 0, 'v', 1, 0, destroy_module_thread_throws, 1, {0}, NULL, NULL, 601, seen_module_thread_thrown, 1, 1}, \
    {"internal #712", 0, 0, 'v', 0, 0, no_track, 1, {0}, NULL, NULL, 712, seen_no_track, 1}, \
    {"internal 413b9c", 0, 0, 'v', 0, 0, no_track, 1, {0}, NULL, NULL, 0x13b9c, seen_no_track, 1}, \
    {"internal 413b81", 0, 4, 'p', 0, 0, delete_no_track_block, 1, {0}, NULL, NULL, 0x13b81, seen_deleting, 1}, \
    {"internal 421cce", 0, 4, 'p', 0, 0, delete_no_track_block, 1, {0}, NULL, NULL, 0x21cce, seen_deleting, 1}, \
    {"internal 413924", 0, 4, 'p', 0, 0, delete_thread_state_block, 1, {0}, NULL, NULL, 0x13924, seen_deleting, 1}, \
    {"internal 4139c3", 0, 4, 'p', 0, 0, delete_module_thread_block, 1, {0}, NULL, NULL, 0x139c3, seen_deleting, 1}, \
    {"internal 4143c1", 0, 4, 'p', 0, 0, delete_module_block, 1, {0}, NULL, NULL, 0x143c1, seen_deleting, 1}, \
    {"internal 474165", 0, 4, 'p', 0, 0, delete_module_block, 1, {0}, NULL, NULL, 0x74165, seen_deleting, 1}, \
    {"internal 417349", 0, 4, 'p', 0, 0, delete_list, 1, {0}, NULL, NULL, 0x17349, seen_collection_deleted, 1}, \
    {"internal 417349 array", 0, 4, 'p', 0, 0, delete_lists, 1, {0}, NULL, NULL, 0x17349, seen_collection_deleted, 1}, \
    {"internal 48decb", 0, 4, 'p', 0, 0, delete_map, 1, {0}, NULL, NULL, 0x8decb, seen_collection_deleted, 1}, \
    {"internal 48decb array", 0, 4, 'p', 0, 0, delete_maps, 1, {0}, NULL, NULL, 0x8decb, seen_collection_deleted, 1}, \
    {"internal #3643", 0, 0, 'p', 0, 0, no_arguments, 1, {0}, NULL, NULL, 3643, seen_class_map, 1}, \
    {"internal #3702", 0, 0, 'p', 0, 0, no_arguments, 1, {0}, NULL, NULL, 3702, seen_class_list, 1}, \
    {"thread state: ours made, CD destroys", 0, 0, 'p', 0, 0, cross_thread, 1, {0}, NULL, ours_thread_cross, 0, seen_cross_thread, 1}, \
    {"thread state: CD made, ours destroys", 0, 0, 'p', 0, 0, cross_thread, 1, {0}, NULL, cd_thread_cross, 0, seen_cross_thread, 1}, \
    {"module-thread state: ours made, CD destroys", 0, 0, 'p', 0, 0, cross_module, 1, {0}, NULL, ours_module_cross, 0, seen_cross_module, 1}, \
    {"module-thread state: CD made, ours destroys", 0, 0, 'p', 0, 0, cross_module, 1, {0}, NULL, cd_module_cross, 0, seen_cross_module, 1}
#define EXPECTED_24A 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, \
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, \
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, \
    1, 1, 1, 1, 1, 1
