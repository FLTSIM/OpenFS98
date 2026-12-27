/* Story 2.3b: an operation for every ordinal of CObject, the arrays and CException and one for each internal function of theirs,
 * arrays made by one DLL and grown and destroyed by the other, SetSize with its allocation forced to fail, and a throw from the
 * application's message box. Included by mfcdiff.c after mfcdiff_23a.inc, whose witnesses and fixtures it uses. */

#define CD_OBJECT_VTABLE 0x980c4u
#define CD_OBJECT_CLASS 0x98000u
#define CD_EXCEPTION_VTABLE 0x980a4u
#define CD_EXCEPTION_CLASS 0x98020u
#define CD_OBARRAY_VTABLE 0x985f4u
#define CD_OBARRAY_CLASS 0xc8440u
#define CD_UINTARRAY_VTABLE 0x9865cu
#define CD_UINTARRAY_CLASS 0x98630u
#define CD_THROW_MEMORY 0x5a505u        /* AfxThrowMemoryException */
#define ARRAY_SIZE sizeof(struct fs98mfc_array)

static uint32_t rt(uint32_t offset) { return s_sides[RETAIL].base + offset; }
static uint32_t word(uint32_t address) { return *(uint32_t *)address; }
static uint32_t cd_of(int k, uint32_t offset) { return s_sides[k].base + offset; }

/* --- constructors, class records, destructors --- */
static void plain_object(int k, struct call *call) { call->self = object(k, ARRAY_SIZE); }
static void seen_350(const struct call *c) { CHECK(c->eax == c->self && word(c->self) == rt(CD_EXCEPTION_VTABLE) && word(c->self + 4) == 1); }
static void seen_array_new(const struct call *c, uint32_t vtable)
{
    CHECK(c->eax == c->self && word(c->self) == rt(vtable) && !word(c->self + 4) && !word(c->self + 8) && !word(c->self + 12) && !word(c->self + 16));
}
static void seen_414(const struct call *c) { seen_array_new(c, CD_OBARRAY_VTABLE); }
static void seen_559(const struct call *c) { seen_array_new(c, CD_UINTARRAY_VTABLE); }
static void seen_object_class(const struct call *c) { CHECK(c->eax == rt(CD_OBJECT_CLASS)); }
static void seen_exception_class(const struct call *c) { CHECK(c->eax == rt(CD_EXCEPTION_CLASS)); }
static void seen_obarray_class(const struct call *c) { CHECK(c->eax == rt(CD_OBARRAY_CLASS)); }
static void seen_uintarray_class(const struct call *c) { CHECK(c->eax == rt(CD_UINTARRAY_CLASS)); }
static void seen_no_base(const struct call *c) { CHECK(!c->eax); }

/* --- arrays --- */
#define MOST 10000u
static struct array_was { uint32_t data, count, max, grow, contents[MOST]; } s_was;     /* retail's array before the call */

/* an array of the CD's with `max` elements of room, the first `count` of them in use */
static void make_array(int k, uint32_t self, uint32_t uint, uint32_t count, uint32_t max, uint32_t grow)
{
    uint32_t *a = (uint32_t *)self, data = 0, i;

    CHECK(count <= max && max <= MOST);
    if (max) {
        data = allocate(k, max * 4, HEAP);
        declare(k, data, max * 4, AS_BYTES);
        for (i = 0; i < max; i++)
            ((uint32_t *)data)[i] = 0x80000000u | rnd(0x1000000);
    }
    a[0] = cd_of(k, uint ? CD_UINTARRAY_VTABLE : CD_OBARRAY_VTABLE);
    a[1] = data;
    a[2] = count;
    a[3] = max;
    a[4] = grow;
    if (k == RETAIL) {
        s_was.data = data;
        s_was.count = count;
        s_was.max = max;
        s_was.grow = grow;
        if (max)
            memcpy(s_was.contents, (void *)data, max * 4);
    }
}

static void some_array(int k, uint32_t self, uint32_t uint)
{
    uint32_t max = rnd(4) ? rnd(40) : 0, count = max ? rnd(max + 1) : 0;

    make_array(k, self, uint, count, max, rnd(8));
}

static void destroy_ob(int k, struct call *call) { call->self = object(k, ARRAY_SIZE); some_array(k, call->self, 0); }
static void destroy_uint(int k, struct call *call) { call->self = object(k, ARRAY_SIZE); some_array(k, call->self, 1); }
static void seen_destroy(const struct call *c)
{
    CHECK(word(c->self) == rt(CD_OBJECT_VTABLE) && calls_of("free", s_was.data) == 1 && calls_of("free", ~0u) == 1);
}

/* what SetSize(size, grow) makes of s_was; contents[] is what the array then holds */
static struct after { uint32_t count, max, grow, bytes, new_block, freed; uint32_t contents[MOST]; } s_after;

static void expect_size(int32_t size, int32_t grow)
{
    uint32_t i;

    s_after.grow = grow == -1 ? s_was.grow : (uint32_t)grow;
    s_after.count = size;
    s_after.max = s_was.max;
    s_after.bytes = s_after.new_block = s_after.freed = 0;
    if (!size) {
        s_after.max = 0;
        s_after.freed = 1;
    } else if (!s_was.data) {
        s_after.max = size;
        s_after.new_block = 1;
    } else if (size > (int32_t)s_was.max) {
        int32_t step = s_after.grow;

        if (!step) {
            step = (int32_t)s_was.count / 8;
            step = step < 4 ? 4 : step > 0x400 ? 0x400 : step;
        }
        s_after.max = size < (int32_t)s_was.max + step ? (uint32_t)((int32_t)s_was.max + step) : (uint32_t)size;
        s_after.new_block = s_after.freed = 1;
    }
    s_after.bytes = s_after.new_block ? s_after.max * 4 : 0;
    CHECK(s_after.count <= MOST);
    for (i = 0; i < s_after.count; i++)
        s_after.contents[i] = s_was.data && i < s_was.count ? s_was.contents[i] : 0;
}

static void check_array(uint32_t self)
{
    CHECK(word(self + 8) == s_after.count && word(self + 12) == s_after.max && word(self + 16) == s_after.grow);
    CHECK(!s_after.count || !memcmp((void *)word(self + 4), s_after.contents, s_after.count * 4));
    CHECK(calls_of("malloc", ~0u) == s_after.new_block && (!s_after.new_block || calls_of("malloc", s_after.bytes) == 1));
    CHECK(calls_of("free", ~0u) == s_after.freed && (!s_after.freed || calls_of("free", s_was.data) == 1));
    CHECK(s_after.new_block ? word(self + 4) != s_was.data : word(self + 4) == (s_after.count || s_after.max ? s_was.data : 0));
}
static void seen_size(const struct call *c) { check_array(c->self); }

enum { TO_NOTHING, FIRST_ROOM, SHRINK, WITHIN, PAST_DEFAULT, PAST_GIVEN, STEP_FOUR, STEP_MOST };

static void size_case(int k, struct call *call, uint32_t uint, uint32_t mode)
{
    uint32_t count = 1 + rnd(40), max = count + rnd(16), stored = rnd(3) ? rnd(6) : 0;
    int32_t size = 0, grow = rnd(2) ? -1 : (int32_t)rnd(10);

    switch (mode) {
    case TO_NOTHING:
        if (!rnd(4))
            count = max = 0;
        break;
    case FIRST_ROOM:
        count = max = 0;
        size = 1 + rnd(60);
        break;
    case SHRINK:
        count = 2 + rnd(40);
        max = count + rnd(16);
        size = 1 + rnd(count - 1);
        break;
    case WITHIN:
        max = count + 1 + rnd(16);
        size = count + 1 + rnd(max - count);
        break;
    case PAST_DEFAULT:
        count = rnd(3) ? rnd(100) + 1 : 200 + rnd(400);
        max = count + rnd(8);
        stored = rnd(2) ? 0 : 7;
        grow = stored ? 0 : rnd(2) ? 0 : -1;
        size = max + 1 + rnd(rnd(2) ? 4 : 200);
        break;
    case PAST_GIVEN:
        stored = 1 + rnd(30);
        grow = rnd(2) ? -1 : rnd(6) ? 1 + (int32_t)rnd(30) : -2 - (int32_t)rnd(3);
        size = max + 1 + rnd(40);
        break;
    case STEP_FOUR:                     /* an eighth of fewer than 32 is below 4 */
        count = 1 + rnd(31);
        max = count + rnd(4);
        stored = 0;
        grow = -1;
        size = max + 1;
        break;
    case STEP_MOST:                     /* an eighth of more than 0x2000 is above 0x400 */
        count = max = 8208 + rnd(64);
        stored = 0;
        grow = -1;
        size = max + 1;
        break;
    }
    call->self = object(k, ARRAY_SIZE);
    make_array(k, call->self, uint, count, max, stored);
    call->arguments[0] = size;
    call->arguments[1] = grow;
    if (k == RETAIL) {
        expect_size(size, grow);
        CHECK(mode != STEP_FOUR || s_after.max == max + 4);
        CHECK(mode != STEP_MOST || s_after.max == max + 0x400);
    }
}

#define SIZE_CASE(name, uint, mode) static void name(int k, struct call *call) { size_case(k, call, uint, mode); }
SIZE_CASE(ob_nothing, 0, TO_NOTHING) SIZE_CASE(ob_first, 0, FIRST_ROOM) SIZE_CASE(ob_shrink, 0, SHRINK) SIZE_CASE(ob_within, 0, WITHIN)
SIZE_CASE(ob_default, 0, PAST_DEFAULT) SIZE_CASE(ob_given, 0, PAST_GIVEN) SIZE_CASE(ob_four, 0, STEP_FOUR) SIZE_CASE(ob_most, 0, STEP_MOST)
SIZE_CASE(uint_nothing, 1, TO_NOTHING) SIZE_CASE(uint_first, 1, FIRST_ROOM) SIZE_CASE(uint_shrink, 1, SHRINK) SIZE_CASE(uint_within, 1, WITHIN)
SIZE_CASE(uint_default, 1, PAST_DEFAULT) SIZE_CASE(uint_given, 1, PAST_GIVEN) SIZE_CASE(uint_four, 1, STEP_FOUR) SIZE_CASE(uint_most, 1, STEP_MOST)

/* SetAtGrow within the count, and past it */
static void at_grow(int k, struct call *call, uint32_t uint, uint32_t past)
{
    uint32_t max = 1 + rnd(20), count = 1 + rnd(max), index, value = 0x80000000u | rnd(0x1000000);

    if (!past)
        index = rnd(count);
    else {
        if (!rnd(4))
            count = max = 0;
        index = count + rnd(rnd(2) ? 3 : 40);
    }
    call->self = object(k, ARRAY_SIZE);
    make_array(k, call->self, uint, count, max, rnd(2) ? 0 : 1 + rnd(8));
    call->arguments[0] = index;
    call->arguments[1] = value;
    if (k == RETAIL) {
        if (past)
            expect_size(index + 1, -1);
        else {
            expect_size(count, -1);
            CHECK(!s_after.new_block);
        }
        s_after.contents[index] = value;
    }
}
static void ob_at(int k, struct call *call) { at_grow(k, call, 0, 0); }
static void ob_past(int k, struct call *call) { at_grow(k, call, 0, 1); }
static void uint_at(int k, struct call *call) { at_grow(k, call, 1, 0); }
static void uint_past(int k, struct call *call) { at_grow(k, call, 1, 1); }

/* SetSize whose one allocation fails: the first one of an array, or a larger one */
static void fail_size(int k, struct call *call, uint32_t uint, uint32_t first, uint32_t given)
{
    uint32_t count = first ? 0 : 1 + rnd(20), max = first ? 0 : count + rnd(4), stored = 1 + rnd(8);

    call->self = object(k, ARRAY_SIZE);
    make_array(k, call->self, uint, count, max, stored);
    call->arguments[0] = max + 1 + rnd(20);
    call->arguments[1] = given ? stored + 1 + rnd(8) : ~0u;
    fail(k, call, 1);
    if (k == RETAIL)
        s_after.grow = given ? call->arguments[1] : stored;
}
#define FAIL_CASE(name, uint, first, given) static void name(int k, struct call *call) { fail_size(k, call, uint, first, given); }
FAIL_CASE(ob_fail_first, 0, 1, 0) FAIL_CASE(ob_fail_first_given, 0, 1, 1) FAIL_CASE(ob_fail_grow, 0, 0, 0) FAIL_CASE(ob_fail_grow_given, 0, 0, 1)
FAIL_CASE(uint_fail_first, 1, 1, 0) FAIL_CASE(uint_fail_first_given, 1, 1, 1) FAIL_CASE(uint_fail_grow, 1, 0, 0) FAIL_CASE(uint_fail_grow_given, 1, 0, 1)

static void seen_size_throw(const struct call *c)
{
    seen_throw(c);
    CHECK(word(c->self + 4) == s_was.data && word(c->self + 8) == s_was.count && word(c->self + 12) == s_was.max && word(c->self + 16) == s_after.grow);
    CHECK(!s_was.max || !memcmp((void *)s_was.data, s_was.contents, s_was.max * 4));
    CHECK(!calls_of("free", ~0u));
}

/* an array's life across the two DLLs, as mixed() for strings */
static uint32_t __stdcall mixed_array(uint32_t uint, uint32_t reverse, uint32_t self, uint32_t size)
{
    typedef void (__attribute__((thiscall)) *one)(uint32_t);
    typedef void (__attribute__((thiscall)) *three)(uint32_t, uint32_t, uint32_t);
    HMODULE cd = s_sides[s_active].module, under = s_active == OURS ? s_ours : s_sides[RETAIL].module;
    HMODULE maker = reverse ? under : cd, changer = reverse ? cd : under;
#define EXPORT(module, n) ((void *)GetProcAddress(module, (const char *)(n)))
    uint32_t i, h = 2166136261u;

    ((one)EXPORT(maker, uint ? 559 : 414))(self);
    ((three)EXPORT(maker, uint ? 6144 : 6141))(self, size, ~0u);
    for (i = 0; i < size; i++)
        ((uint32_t *)word(self + 4))[i] = 0x80000000u | i * 37;
    ((three)EXPORT(changer, uint ? 6144 : 6141))(self, size * 2 + 1, ~0u);
    ((three)EXPORT(changer, uint ? 5862 : 5859))(self, size * 3 + 5, 0x80000001u);
    ((three)EXPORT(changer, uint ? 6144 : 6141))(self, size + 1, 3);
    ((three)EXPORT(maker, uint ? 5862 : 5859))(self, size * 2, 0x80000002u);
    for (i = 0; i < word(self + 8); i++)
        h = (h ^ ((uint32_t *)word(self + 4))[i]) * 16777619u;
    h = (h ^ word(self + 8)) * 16777619u;
    h = (h ^ word(self + 12)) * 16777619u;
    h = (h ^ word(self + 16)) * 16777619u;
    ((one)EXPORT(maker, uint ? 812 : 713))(self);
    return h;
#undef EXPORT
}
static void mix_array(int k, struct call *call, uint32_t reverse)
{
    call->arguments[0] = rnd(2);
    call->arguments[1] = reverse;
    call->arguments[2] = object(k, ARRAY_SIZE);
    call->arguments[3] = 1 + rnd(30);
}
static void mix_array_cd(int k, struct call *call) { mix_array(k, call, 0); }
static void mix_array_under(int k, struct call *call) { mix_array(k, call, 1); }
static void seen_mix_array(const struct call *c)
{
    CHECK(calls_of("malloc", ~0u) >= 3 && calls_of("free", ~0u) == calls_of("malloc", ~0u) && word(c->arguments[2]) == rt(CD_OBJECT_VTABLE));
}

/* --- deleting destructors --- */
static uint32_t s_flags;

static void delete_one(int k, struct call *call, uint32_t uint)
{
    call->self = allocate(k, ARRAY_SIZE, HEAP);
    some_array(k, call->self, uint);
    call->arguments[0] = rnd(2);
    if (k == RETAIL)
        s_flags = call->arguments[0];
}
static void delete_one_ob(int k, struct call *call) { delete_one(k, call, 0); }
static void delete_one_uint(int k, struct call *call) { delete_one(k, call, 1); }
static void seen_delete_one(const struct call *c)
{
    CHECK(c->eax == c->self && calls_of("free", s_was.data) >= 1 && calls_of("free", ~0u) == 1 + s_flags && calls_of("free", c->self) == s_flags);
    CHECK(s_flags || word(c->self) == rt(CD_OBJECT_VTABLE));
}

/* their number, then the arrays; the last one's data is what s_was keeps */
static void delete_many(int k, struct call *call, uint32_t uint)
{
    uint32_t n = rnd(4), block = allocate(k, 4 + n * ARRAY_SIZE, HEAP), i;

    *(uint32_t *)block = n;
    for (i = 0; i < n; i++)
        some_array(k, block + 4 + i * ARRAY_SIZE, uint);
    call->self = block + 4;
    call->arguments[0] = 2 + rnd(2);
    if (k == RETAIL)
        s_flags = n;
}
static void delete_many_ob(int k, struct call *call) { delete_many(k, call, 0); }
static void delete_many_uint(int k, struct call *call) { delete_many(k, call, 1); }
static void seen_delete_many(const struct call *c)
{
    uint32_t i;

    CHECK(c->eax == c->self && calls_of("free", ~0u) == s_flags + 1 && calls_of("free", c->self - 4) == 1);
    for (i = 0; s_flags && i < s_sides[RETAIL].call_count && strcmp(s_sides[RETAIL].calls[i].name, "free"); i++)
        ;
    CHECK(!s_flags || s_sides[RETAIL].calls[i].values[0] == s_was.data);       /* the last is destroyed first */
}

static void delete_plain(int k, struct call *call)
{
    call->self = allocate(k, 16, HEAP);
    memset((void *)call->self, 0x80 | rnd(128), 16);
    call->arguments[0] = rnd(2);
    if (k == RETAIL)
        s_flags = call->arguments[0];
}
static void seen_delete_plain(const struct call *c)
{
    CHECK(c->eax == c->self && calls_of("free", ~0u) == s_flags && calls_of("free", c->self) == s_flags);
    CHECK(s_flags || word(c->self) == rt(CD_OBJECT_VTABLE));
}
static void seen_vtable_back(const struct call *c) { CHECK(word(c->self) == rt(CD_OBJECT_VTABLE)); }

static void operator_delete_case(int k, struct call *call) { call->arguments[0] = rnd(8) ? allocate(k, 1 + some_length(), HEAP) : 0; }
static void seen_operator_delete(const struct call *c) { CHECK(calls_of("free", c->arguments[0]) == 1); }

static void seen_nothing(const struct call *c) { (void)c; CHECK(!s_sides[RETAIL].call_count); }
static void dump_case(int k, struct call *call) { call->arguments[0] = object(k, 8); }

/* #3126 CException::GetErrorMessage: each of the text, its room and the help may be nothing */
static void error_message(int k, struct call *call)
{
    uint32_t text = rnd(4) ? bytes(k, 8) : 0, help = rnd(4) ? bytes(k, 4) : 0;

    if (text)
        memset((void *)text, 'm', 8);
    if (help)
        *(uint32_t *)help = 0x77777777u;
    call->self = object(k, 8);
    call->arguments[0] = text;
    call->arguments[1] = rnd(4) ? 8 : 0;
    call->arguments[2] = help;
}
static void seen_error_message(const struct call *c)
{
    uint32_t text = c->arguments[0], help = c->arguments[2];

    CHECK(!c->eax && (!help || !word(help)) && (!text || *(uint8_t *)text == (c->arguments[1] ? 0 : 'm')));
}

static void seen_created(const struct call *c)
{
    CHECK(c->eax && calls_of("malloc", ARRAY_SIZE) == 1 && word(c->eax) == rt(CD_OBARRAY_VTABLE) && !word(c->eax + 4) && !word(c->eax + 8));
}
static void create_no_memory(int k, struct call *call) { call->fail_at = 1; set_handler(k, (uint32_t)handler_zero); }
static void seen_not_created(const struct call *c) { CHECK(!c->eax && s_failed[RETAIL] == 1 && s_handler_ran[RETAIL] == 1); }

/* --- CObject::IsKindOf: a chain of derived records in the arena over the CD's CObject, and the harness's getters --- */
static uint32_t s_chain[2][5], s_getter_calls[2], s_first_record[2];

static uint32_t next_record(uint32_t i)
{
    note_message("base getter", "nv", i);
    s_getter_calls[s_active]++;
    return s_chain[s_active][i + 1];
}
static uint32_t getter_0(void) { return next_record(0); }
static uint32_t getter_1(void) { return next_record(1); }
static uint32_t getter_2(void) { return next_record(2); }
static uint32_t (*const s_getters[])(void) = {getter_0, getter_1, getter_2};

/* every other slot of the harness's vtables, so that a call of a wrong one shows as a difference and not as a crash */
static uint32_t __attribute__((thiscall)) wrong_slot_0(uint32_t self) { note_message("wrong slot", "pv", self); return 0; }
static uint32_t __attribute__((thiscall)) wrong_slot_3(uint32_t self, uint32_t a, uint32_t b, uint32_t c)
{
    (void)a; (void)b; (void)c;
    note_message("wrong slot", "pv", self);
    return 0;
}

static uint32_t vtable_of(int k, uint32_t slots, uint32_t wrong, uint32_t offset, uint32_t right)
{
    uint32_t vtable = object(k, slots * 4), i;

    for (i = 0; i < slots; i++)
        ((uint32_t *)vtable)[i] = wrong;
    ((uint32_t *)vtable)[offset / 4] = right;
    return vtable;
}

static uint32_t __attribute__((thiscall)) record_slot(uint32_t self)
{
    note_message("slot 0", "pv", self);
    return s_first_record[s_active];
}

static uint32_t record(int k)
{
    uint32_t p = object(k, sizeof(struct fs98mfc_runtime_class));

    memset((void *)p, 0, sizeof(struct fs98mfc_runtime_class));
    return p;
}

/* s_seed % 4 derived records; returns how many */
static uint32_t make_chain(int k)
{
    uint32_t n = s_seed % 4, i;

    for (i = 0; i < n; i++) {
        s_chain[k][i] = record(k);
        ((struct fs98mfc_runtime_class *)s_chain[k][i])->base_class = (uint32_t)s_getters[i];
    }
    s_chain[k][n] = cd_of(k, CD_OBJECT_CLASS);
    s_getter_calls[k] = 0;
    return n;
}

enum { MATCH, MISS, NO_RECORD };
static uint32_t s_kind_result, s_kind_getters;

/* returns the record to look for; the object's own record is s_first_record */
static uint32_t kind_case(int k, uint32_t what)
{
    uint32_t n = make_chain(k), at = rnd(n + 1), target;

    s_first_record[k] = what == NO_RECORD ? 0 : s_chain[k][0];
    target = what == MATCH ? s_chain[k][at] : what == MISS ? rnd(2) ? record(k) : cd_of(k, 0x98d40) : rnd(2) ? 0 : s_chain[k][at];
    if (k == RETAIL) {
        s_kind_result = what == MATCH;
        s_kind_getters = what == MATCH ? at : what == MISS ? n : 0;
    }
    return target;
}

static void kind_of_case(int k, struct call *call, uint32_t what)
{
    uint32_t vtable = vtable_of(k, 2, (uint32_t)wrong_slot_0, 0, (uint32_t)record_slot);

    call->self = object(k, sizeof(struct fs98mfc_object));
    *(uint32_t *)call->self = vtable;
    call->arguments[0] = kind_case(k, what);
}
static void kind_match(int k, struct call *call) { kind_of_case(k, call, MATCH); }
static void kind_miss(int k, struct call *call) { kind_of_case(k, call, MISS); }
static void kind_none(int k, struct call *call) { kind_of_case(k, call, NO_RECORD); }
static void seen_kind(const struct call *c)
{
    CHECK(c->eax == s_kind_result && s_getter_calls[RETAIL] == s_kind_getters && calls_of("slot 0", ~0u) == 1);
}

static void derived_from(int k, struct call *call)      /* #4045: `this` is the record itself */
{
    uint32_t target = kind_case(k, rnd(3));

    call->self = s_first_record[k];
    call->arguments[0] = target;
}
static void seen_derived_from(const struct call *c) { CHECK(c->eax == s_kind_result && s_getter_calls[RETAIL] == s_kind_getters); }

/* --- #5651 ReportError and #1199, with an application object of the harness's at module state +4 --- */
static struct message { uint32_t answer, help, throws, result, id; char text[64]; } s_message;
static struct box { uint32_t count, type, help, block; char text[1100]; } s_box[2];

static uint32_t __attribute__((thiscall)) get_message(uint32_t self, char *text, uint32_t room, uint32_t *help)
{
    note_message("GetErrorMessage", "ppnpv", self, place(text), room, place(help));
    strcpy(text, s_message.text);
    *help = s_message.help;
    return s_message.answer;
}

static uint32_t __attribute__((thiscall)) app_box(uint32_t self, const char *text, uint32_t type, uint32_t help)
{
    struct box *box = &s_box[s_active];

    note_message("app box", "ppnnnv", self, place(text), strlen(text) < sizeof box->text ? hash(text) : 0, type, help);
    CHECK(strlen(text) < sizeof box->text);
    box->count++;
    box->type = type;
    box->help = help;
    box->block = (uint32_t)text - sizeof(struct fs98mfc_string_data);
    strcpy(box->text, text);
    if (s_message.throws)
        ((void (*)(void))(s_sides[s_active].base + CD_THROW_MEMORY))();
    return s_message.result;
}

/* an application object with that message box, and the resources of a chain that has the strings */
static const struct chain *app_fixture(int k)
{
    const struct chain *chain = set_chain_to(k, winning_chain());
    uint32_t app = object(k, sizeof(struct fs98mfc_win_app));

    *(uint32_t *)app = vtable_of(k, FS98MFC_SLOTS_WIN_APP, (uint32_t)wrong_slot_3, FS98MFC_WIN_APP_DO_MESSAGE_BOX, (uint32_t)app_box);
    ((struct fs98mfc_module_state *)module_state(k))->app = app;
    memset(&s_box[k], 0, sizeof s_box[k]);
    return chain;
}

/* what the message box must get */
static struct box s_box_want;

static void want_resource(const struct chain *chain, uint32_t id)
{
    uint32_t length = 0;

    if (id == 0xf020)
        length = snprintf(s_box_want.text, sizeof s_box_want.text, "F020.%d", chain->winner);
    else if (id <= RESOURCE_LAST)
        resource_text(chain->winner, id, s_box_want.text, &length);
    s_box_want.text[length] = 0;
}

static uint32_t some_help(void) { return rnd(3) ? (rnd(2) ? ~0u : rnd(1000)) : 0; }
static uint32_t shown_resource(void) { return RESOURCE_FIRST + rnd(RESOURCE_LAST - RESOURCE_FIRST + 1); }

/* one message for both sides: each side draws the same numbers */
static void message_setup(uint32_t answer, uint32_t throws)
{
    uint32_t i, n;

    s_message.answer = !answer ? 0 : rnd(2) ? 1 : 0x100;
    s_message.throws = throws;
    s_message.help = some_help();
    s_message.result = rnd(1000);
    n = 1 + rnd(40);
    for (i = 0; i < n; i++)
        s_message.text[i] = 'a' + rnd(26);
    s_message.text[n] = 0;
}

/* #5651 with an exception whose slot +0x14 is the harness's */
static void report(int k, struct call *call, uint32_t answer, uint32_t throws)
{
    const struct chain *chain = app_fixture(k);
    uint32_t vtable, type = rnd(0x100), id;

    id = !rnd(3) ? 0 : throws || rnd(4) ? shown_resource() : RESOURCE_MISSING;
    message_setup(answer, throws);
    vtable = vtable_of(k, FS98MFC_SLOTS_EXCEPTION, (uint32_t)wrong_slot_3, FS98MFC_EXCEPTION_GET_ERROR_MESSAGE, (uint32_t)get_message);
    call->self = object(k, sizeof(struct fs98mfc_exception));
    *(uint32_t *)call->self = vtable;
    call->arguments[0] = type;
    call->arguments[1] = id;
    if (k != RETAIL)
        return;
    s_box_want.type = type;
    s_box_want.help = s_message.help;
    if (answer)
        strcpy(s_box_want.text, s_message.text);
    else {
        want_resource(chain, id ? id : 0xf020);
        if (s_message.help == ~0u)
            s_box_want.help = id ? id : 0xf020;
    }
}
static void report_true(int k, struct call *call) { report(k, call, 1, 0); }
static void report_false(int k, struct call *call) { report(k, call, 0, 0); }
static void report_throws(int k, struct call *call) { report(k, call, 0, 1); }

static void report_exception(int k, struct call *call)      /* the CD's own CException: #3126 answers FALSE and writes help 0 */
{
    const struct chain *chain = app_fixture(k);
    uint32_t type = rnd(0x100), id = rnd(2) ? 0 : shown_resource();

    message_setup(0, 0);
    call->self = object(k, sizeof(struct fs98mfc_exception));
    *(uint32_t *)call->self = cd_of(k, CD_EXCEPTION_VTABLE);
    call->arguments[0] = type;
    call->arguments[1] = id;
    if (k == RETAIL) {
        s_box_want.type = type;
        s_box_want.help = 0;
        want_resource(chain, id ? id : 0xf020);
    }
}

static void load_and_show(int k, struct call *call, uint32_t throws)     /* #1199 */
{
    const struct chain *chain = app_fixture(k);
    uint32_t id = throws || rnd(4) ? (rnd(5) ? shown_resource() : 0xf020) : RESOURCE_MISSING, type = rnd(0x100), help;

    message_setup(0, throws);
    help = some_help();
    call->arguments[0] = id;
    call->arguments[1] = type;
    call->arguments[2] = help;
    if (k == RETAIL) {
        s_box_want.type = type;
        s_box_want.help = help == ~0u ? id : help;
        want_resource(chain, id);
    }
}
static void box_resource(int k, struct call *call) { load_and_show(k, call, 0); }
static void box_throws(int k, struct call *call) { load_and_show(k, call, 1); }

static void check_box(void)
{
    const struct box *box = &s_box[RETAIL];

    CHECK(box->count == 1 && box->type == s_box_want.type && box->help == s_box_want.help && !strcmp(box->text, s_box_want.text));
}
static void seen_box(const struct call *c) { check_box(); CHECK(c->eax == s_message.result); }
/* the throw reached the caller, and the loaded text was freed once on the way */
static void seen_box_threw(const struct call *c)
{
    check_box();
    CHECK(c->fault == CPP_THROW && c->thrown == rt(0xcbd38) && c->info == rt(0xafcf0));
    CHECK(s_box[RETAIL].text[0] && calls_of("free", s_box[RETAIL].block) == 1);
}

/* #5651 asked the exception for its message, through slot +0x14 */
static void check_asked(const struct call *c) { CHECK(calls_of("GetErrorMessage", c->self) == 1); }
static void seen_report(const struct call *c) { check_asked(c); seen_box(c); }
static void seen_report_threw(const struct call *c) { check_asked(c); seen_box_threw(c); }

/* --- the rows --- */
#define KEEPS_OP(name_, ordinal_, popped_, result_, set_up_, seen_) {name_, ordinal_, popped_, result_, 0, 0, set_up_, 1, {0}, NULL, NULL, 2225, seen_, 1}
#define SIZE_ROWS(number, o, prefix) \
    TEXT_OP(number " to 0", o, 8, 'v', prefix##_nothing, seen_size), TEXT_OP(number " first", o, 8, 'v', prefix##_first, seen_size), \
    TEXT_OP(number " shrink", o, 8, 'v', prefix##_shrink, seen_size), TEXT_OP(number " within room", o, 8, 'v', prefix##_within, seen_size), \
    TEXT_OP(number " past room, default", o, 8, 'v', prefix##_default, seen_size), \
    TEXT_OP(number " past room, given", o, 8, 'v', prefix##_given, seen_size), TEXT_OP(number " step 4", o, 8, 'v', prefix##_four, seen_size), \
    TEXT_OP(number " step 0x400", o, 8, 'v', prefix##_most, seen_size), \
    THROW_OP(number " no memory, first", o, 8, prefix##_fail_first, seen_size_throw), \
    THROW_OP(number " no memory, first, given", o, 8, prefix##_fail_first_given, seen_size_throw), \
    THROW_OP(number " no memory, grow", o, 8, prefix##_fail_grow, seen_size_throw), \
    THROW_OP(number " no memory, grow, given", o, 8, prefix##_fail_grow_given, seen_size_throw)
#define ROWS_23B \
    TEXT_OP("#350 CException()", 350, 0, 'p', plain_object, seen_350), \
    TEXT_OP("#414 CObArray()", 414, 0, 'p', plain_object, seen_414), \
    TEXT_OP("#559 CUIntArray()", 559, 0, 'p', plain_object, seen_559), \
    TEXT_OP("#713 ~CObArray", 713, 0, 'v', destroy_ob, seen_destroy), \
    TEXT_OP("#812 ~CUIntArray", 812, 0, 'v', destroy_uint, seen_destroy), \
    TEXT_OP("#3663 GetRuntimeClass", 3663, 0, 'p', plain_object, seen_object_class), \
    TEXT_OP("#4083 match", 4083, 4, 'n', kind_match, seen_kind), \
    TEXT_OP("#4083 miss", 4083, 4, 'n', kind_miss, seen_kind), \
    TEXT_OP("#4083 no record", 4083, 4, 'n', kind_none, seen_kind), \
    TEXT_OP("#5651 message TRUE", 5651, 8, 'n', report_true, seen_report), \
    TEXT_OP("#5651 message FALSE", 5651, 8, 'n', report_false, seen_report), \
    TEXT_OP("#5651 CException", 5651, 8, 'n', report_exception, seen_box), \
    THROW_OP("#5651 the box throws", 5651, 8, report_throws, seen_report_threw), \
    TEXT_OP("#5859 SetAtGrow within", 5859, 8, 'v', ob_at, seen_size), \
    TEXT_OP("#5859 SetAtGrow past", 5859, 8, 'v', ob_past, seen_size), \
    TEXT_OP("#5862 SetAtGrow within", 5862, 8, 'v', uint_at, seen_size), \
    TEXT_OP("#5862 SetAtGrow past", 5862, 8, 'v', uint_past, seen_size), \
    SIZE_ROWS("#6141", 6141, ob), \
    SIZE_ROWS("#6144", 6144, uint), \
    INTERNAL_OP("internal #4045", 4045, 4, 'n', derived_from, seen_derived_from), \
    INTERNAL_OP("internal 40bde4", 0xbde4, 0, 'n', i_nothing, seen_no_base), \
    INTERNAL_OP("internal 4219d7", 0x219d7, 4, 'p', delete_plain, seen_delete_plain), \
    INTERNAL_OP("internal #1635", 1635, 0, 'v', i_nothing, seen_nothing), \
    INTERNAL_OP("internal #2596", 2596, 4, 'v', dump_case, seen_nothing), \
    INTERNAL_OP("internal 4219fd", 0x219fd, 4, 'p', delete_plain, seen_delete_plain), \
    INTERNAL_OP("internal #827", 827, 4, 'v', operator_delete_case, seen_operator_delete), \
    INTERNAL_OP("internal #3126", 3126, 12, 'n', error_message, seen_error_message), \
    INTERNAL_OP("internal 473d21", 0x73d21, 0, 'p', i_nothing, seen_object_class), \
    INTERNAL_OP("internal #3613", 3613, 0, 'p', i_nothing, seen_exception_class), \
    KEEPS_OP("internal #2225", 0, 0, 'p', i_nothing, seen_created), \
    KEEPS_OP("internal #2225 no memory", 0, 0, 'p', create_no_memory, seen_not_created), \
    INTERNAL_OP("internal 473e7d", 0x73e7d, 0, 'p', i_nothing, seen_object_class), \
    INTERNAL_OP("internal #3662", 3662, 0, 'p', i_nothing, seen_obarray_class), \
    INTERNAL_OP("internal 473efd", 0x73efd, 0, 'p', i_nothing, seen_object_class), \
    INTERNAL_OP("internal #3735", 3735, 0, 'p', i_nothing, seen_uintarray_class), \
    INTERNAL_OP("internal 48e0e7 one", 0x8e0e7, 4, 'p', delete_one_ob, seen_delete_one), \
    INTERNAL_OP("internal 48e0e7 array", 0x8e0e7, 4, 'p', delete_many_ob, seen_delete_many), \
    INTERNAL_OP("internal 48e4b0 one", 0x8e4b0, 4, 'p', delete_one_uint, seen_delete_one), \
    INTERNAL_OP("internal 48e4b0 array", 0x8e4b0, 4, 'p', delete_many_uint, seen_delete_many), \
    INTERNAL_OP("internal #664", 664, 0, 'v', plain_object, seen_vtable_back), \
    INTERNAL_OP("internal #714", 714, 0, 'v', plain_object, seen_vtable_back), \
    INTERNAL_OP("internal #1199", 1199, 12, 'n', box_resource, seen_box), \
    {"internal #1199, box throws", 0, 12, 'v', 1, 0, box_throws, 1, {0}, NULL, NULL, 1199, seen_box_threw}, \
    {"arrays made by the CD's", 0, 16, 'n', 0, 0, mix_array_cd, 1, {0}, NULL, mixed_array, 0, seen_mix_array}, \
    {"arrays made by ours", 0, 16, 'n', 0, 0, mix_array_under, 1, {0}, NULL, mixed_array, 0, seen_mix_array}

/* one comparison for each seed and order */
#define EXPECTED_23B 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
