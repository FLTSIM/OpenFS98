/* Story 2.3a: an operation for every ordinal of CString, new and delete and CRect, one for each internal function of theirs, strings
 * made by one DLL and changed and destroyed by the other, and allocations forced to fail. Included by mfcdiff.c.
 *
 * A row sweeps: after the comparison every block of the call is released, a leak having shown in compare_arena(). Its `seen`
 * witness states what retail must have done, so that two sides that both did nothing do not pass. */

enum { RES_NONE = 4 };          /* a module without any string: the harness itself */
#define RESOURCE_FIRST 100
#define RESOURCE_LAST 109
#define RESOURCE_MISSING 111            /* in the block of the others, with no text */
#define FORMAT_FIRST 300
static const uint16_t s_lengths[] = {7, 253, 254, 255, 256, 300, 511, 512, 700, 1023};     /* and in mfcdiff_res.py */
static const char *const s_formats[] = {"x=%d", "%s and %-8s|", "%*d|%.*s|", "%f %e %g %#x %c", "%-300d=%s"};

static HMODULE s_resources[5];
static uint32_t s_saved_handler[2];

/* what retail must show */
static struct want { uint32_t eax, length, string, has_eax, has_text, mallocs; char text[2200]; } s_want;

/* --- the new handler of the thread state: logs, then does what its kind does --- */
static int __cdecl handler_cd(uint32_t size)        /* calls the CD's, which throws */
{
    note_message("new handler", "nv", size);
    s_handler_ran[s_active]++;
    return ((int (__cdecl *)(uint32_t))s_saved_handler[s_active])(size);
}
static int __cdecl handler_zero(uint32_t size) { note_message("new handler", "nv", size); s_handler_ran[s_active]++; return 0; }
static int __cdecl handler_once(uint32_t size) { note_message("new handler", "nv", size); s_handler_ran[s_active]++; return 1; }
/* the thread's state is made by its first use, so a fixture that needs it asks #1169 itself */
static void set_handler(int k, uint32_t handler)
{
    uint32_t *place;

    s_active = k;
    place = (uint32_t *)(((uint32_t (*)(void))(s_sides[k].base + 0x10fd))() + offsetof(struct fs98mfc_module_thread_state, new_handler));
    CHECK(*place);              /* the CD's own, which throws */
    s_saved_handler[k] = *place;
    *place = handler;
}

/* --- fixtures --- */
static uint32_t bytes(int k, uint32_t size)             /* text that holds no address */
{
    uint32_t p = allocate(k, size, OBJECT);

    declare(k, p, size, AS_BYTES);
    return p;
}

static uint32_t random_text(int k, uint32_t length, uint32_t letters)
{
    uint32_t p = bytes(k, length + 1), i;

    for (i = 0; i < length; i++)
        ((uint8_t *)p)[i] = letters ? 'a' + rnd(letters) : 1 + rnd(255);
    ((uint8_t *)p)[length] = 0;
    return p;
}

/* a string with its own data: `text` of `length` bytes, which may hold NULs */
static uint32_t owned(int k, const void *content, uint32_t length, uint32_t room, int32_t references)
{
    uint32_t p = object(k, sizeof(struct fs98mfc_string)), data = allocate(k, sizeof(struct fs98mfc_string_data) + room + 1, HEAP);

    declare(k, data, sizeof(struct fs98mfc_string_data) + room + 1, AS_BYTES);
    *(struct fs98mfc_string_data *)data = (struct fs98mfc_string_data){references, length, room};
    memcpy((void *)(data + 12), content, length);
    *(char *)(data + 12 + length) = 0;
    *(uint32_t *)p = data + 12;
    return p;
}

static uint32_t empty_string_object(int k)
{
    uint32_t p = object(k, sizeof(struct fs98mfc_string));

    *(uint32_t *)p = *(uint32_t *)(s_sides[k].base + FS98MFC_CD_EMPTY_STRING);
    return p;
}

/* a string of letters; `kind`: 0 owned, 1 shared, 2 locked, 3 empty */
static uint32_t letters(int k, uint32_t kind, uint32_t length, uint32_t spare)
{
    char text[1100];
    uint32_t i;

    if (kind == 3)
        return empty_string_object(k);
    CHECK(length < sizeof text);
    for (i = 0; i < length; i++)
        text[i] = 'a' + rnd(5);
    return owned(k, text, length, length + spare, kind == 0 ? 1 : kind == 1 ? (int32_t)(2 + rnd(2)) : -1);
}

static const char *text_in(uint32_t string) { return *(const char **)string; }
static int32_t length_in(uint32_t string) { return *(int32_t *)(*(uint32_t *)string - 8); }
static int32_t references_in(uint32_t string) { return *(int32_t *)(*(uint32_t *)string - 12); }
static int32_t room_in(uint32_t string) { return *(int32_t *)(*(uint32_t *)string - 4); }

static void expect(const void *content, uint32_t length, uint32_t string_argument)
{
    CHECK(length < sizeof s_want.text);
    memcpy(s_want.text, content, length);
    s_want.length = length;
    s_want.string = string_argument;
    s_want.has_text = 1;
}

/* how many calls of `name` retail made with `first` as the first value (~0: any) */
static uint32_t calls_of(const char *name, uint32_t first)
{
    uint32_t i, n = 0;

    for (i = 0; i < s_sides[RETAIL].call_count; i++)
        n += !strcmp(s_sides[RETAIL].calls[i].name, name) && (first == ~0u || s_sides[RETAIL].calls[i].values[0] == first);
    return n;
}

static void seen_want(const struct call *call)
{
    if (s_want.has_eax)
        CHECK(call->eax == s_want.eax);
    if (s_want.has_text) {
        uint32_t string = s_want.string == 0xff ? call->self : call->arguments[s_want.string];
        CHECK(length_in(string) == (int32_t)s_want.length && !memcmp(text_in(string), s_want.text, s_want.length));
    }
    if (s_want.mallocs)
        CHECK(calls_of("malloc", ~0u) >= s_want.mallocs);
}

/* --- strings --- */
static void copy_of(int k, struct call *call)
{
    uint32_t kind = rnd(4), source = letters(k, kind, 1 + some_length(), rnd(8));

    string_new(k, call);
    call->arguments[0] = source;
    if (k == RETAIL)
        expect(text_in(source), length_in(source), 0xff);
}

static void copy_locked_nul(int k, struct call *call)    /* a\0b of length 3, locked: #535 stops at the NUL, #858 does not */
{
    string_new(k, call);
    call->arguments[0] = owned(k, "a\0b", 3, 3 + rnd(4), -1);
    if (k == RETAIL)
        expect("a", 1, 0xff);
}

static void assign_locked_nul(int k, struct call *call)
{
    call->self = letters(k, rnd(4), 1 + rnd(40), rnd(8));
    call->arguments[0] = owned(k, "a\0b", 3, 3 + rnd(4), -1);
    if (k == RETAIL)
        expect("a\0b", 3, 0xff);
}

static void assign(int k, struct call *call)
{
    uint32_t kind = rnd(4);

    call->self = letters(k, kind, 1 + some_length(), rnd(32));
    if (!rnd(8)) {                          /* the same data */
        call->arguments[0] = object(k, sizeof(struct fs98mfc_string));
        *(uint32_t *)call->arguments[0] = *(uint32_t *)call->self;
    } else
        call->arguments[0] = letters(k, rnd(4), 1 + some_length(), rnd(32));
    if (k == RETAIL)
        expect(text_in(call->arguments[0]), length_in(call->arguments[0]), 0xff);
}

static void append(int k, struct call *call)
{
    uint32_t self = letters(k, rnd(4), 1 + some_length(), rnd(2) ? rnd(64) : 0), source = rnd(8) ? letters(k, rnd(4), 1 + rnd(40), rnd(8)) : self;
    char want[2200];
    int32_t a = length_in(self), b = length_in(source);

    call->self = self;
    call->arguments[0] = source;
    if (k == RETAIL) {
        memcpy(want, text_in(self), a);
        memcpy(want + a, text_in(source), b);
        expect(want, a + b, 0xff);
    }
}

static void append_char(int k, struct call *call)
{
    uint32_t self = letters(k, rnd(4), 1 + some_length(), rnd(2) ? rnd(64) : 0), c = rnd(8) ? 'a' + rnd(26) : 0;
    char want[1400];
    int32_t a = length_in(self);

    call->self = self;
    call->arguments[0] = c | (rnd(2) ? rnd(0x1000000) << 8 : 0);     /* only the low byte is the character */
    if (k == RETAIL) {
        memcpy(want, text_in(self), a);
        want[a] = c;
        expect(want, a + 1, 0xff);
    }
}

static void char_plus(int k, struct call *call)
{
    uint32_t string = letters(k, rnd(4), 1 + some_length(), rnd(8)), c = 'a' + rnd(26);
    char want[1400];
    int32_t n = length_in(string);

    call->arguments[0] = object(k, sizeof(struct fs98mfc_string));
    call->arguments[1] = c;
    call->arguments[2] = string;
    if (k == RETAIL) {
        want[0] = c;
        memcpy(want + 1, text_in(string), n);
        expect(want, n + 1, 0);
    }
}

/* a number below, at or past the length, and negative */
static int32_t position(int32_t length)
{
    static const int8_t close_by[] = {-3, -1, 0, 1, 2, 5};

    return rnd(2) ? close_by[rnd(6)] + (rnd(2) ? length : 0) : (int32_t)rnd(length + 4);
}

static void expect_part(uint32_t string, int32_t start, int32_t count)
{
    expect(text_in(string) + start, count > 0 ? count : 0, 0);
}

static uint32_t part_source(int k, struct call *call)
{
    call->self = letters(k, rnd(4), rnd(3) ? 1 + rnd(20) : 1 + some_length(), rnd(8));
    call->arguments[0] = object(k, sizeof(struct fs98mfc_string));
    return call->self;
}

static int32_t held(int32_t count, int32_t length) { return count < 0 ? 0 : count > length ? length : count; }

static void left(int k, struct call *call)
{
    uint32_t s = part_source(k, call);
    int32_t n = position(length_in(s));

    call->arguments[1] = n;
    if (k == RETAIL)
        expect_part(s, 0, held(n, length_in(s)));
}

static void right(int k, struct call *call)
{
    uint32_t s = part_source(k, call);
    int32_t n = position(length_in(s)), m = held(n, length_in(s));

    call->arguments[1] = n;
    if (k == RETAIL)
        expect_part(s, length_in(s) - m, m);
}

static void mid(int k, struct call *call)
{
    uint32_t s = part_source(k, call);
    int32_t first = position(length_in(s)), f = held(first, length_in(s));

    call->arguments[1] = first;
    if (k == RETAIL)
        expect_part(s, f, length_in(s) - (first < 0 ? 0 : first) > 0 ? length_in(s) - f : 0);
}

static void mid_count(int k, struct call *call)
{
    uint32_t s = part_source(k, call);
    int32_t first = position(length_in(s)), count = rnd(8) ? position(length_in(s)) : 0x7fff0000 + (int32_t)rnd(100);
    int32_t n = length_in(s), f = first < 0 ? 0 : first, c = count < 0 ? 0 : count;

    call->arguments[1] = first;
    call->arguments[2] = count;
    if (f + (int64_t)c > n)
        c = n - f;
    if (f > n)
        c = 0;
    if (k == RETAIL)
        expect_part(s, held(f, n), c);
}

static void empty(int k, struct call *call)
{
    uint32_t kind = rnd(4);

    call->self = rnd(5) ? letters(k, kind, 1 + some_length(), rnd(8)) : owned(k, "", 0, 4, rnd(2) ? 1 : -1);
    if (k == RETAIL) {
        expect("", 0, 0xff);
    }
}

static void find_fixture(int k, struct call *call)
{
    call->self = letters(k, rnd(4), 1 + some_length(), rnd(8));
}

static void find_char(int k, struct call *call)
{
    uint32_t c;
    const char *found;

    find_fixture(k, call);
    c = rnd(4) ? 'a' + rnd(8) : rnd(256);
    call->arguments[0] = c;
    if (k == RETAIL) {
        found = strchr(text_in(call->self), c);
        s_want.eax = found ? found - text_in(call->self) : -1;
        s_want.has_eax = 1;
    }
}

static void find_in(int k, struct call *call, int set)
{
    const char *found;

    find_fixture(k, call);
    call->arguments[0] = random_text(k, set ? 1 + rnd(3) : rnd(4), 8);
    if (k == RETAIL) {
        found = set ? strpbrk(text_in(call->self), (char *)call->arguments[0]) : strstr(text_in(call->self), (char *)call->arguments[0]);
        s_want.eax = found ? found - text_in(call->self) : -1;
        s_want.has_eax = 1;
    }
}
static void find_text(int k, struct call *call) { find_in(k, call, 0); }
static void find_one_of(int k, struct call *call) { find_in(k, call, 1); }

static void get_buffer(int k, struct call *call)
{
    uint32_t kind = rnd(4);
    int32_t length, room;

    call->self = letters(k, kind, 1 + some_length(), rnd(64));
    room = room_in(call->self);
    length = rnd(4) ? room + (int32_t)rnd(9) - 4 : rnd(2) ? -1 - (int32_t)rnd(3) : (int32_t)rnd(900);
    call->arguments[0] = length;
    if (k == RETAIL && (references_in(call->self) > 1 || length > room))
        s_want.mallocs = length > 0 || length_in(call->self) > 0;
}

static void release_buffer(int k, struct call *call)
{
    uint32_t kind = rnd(3);
    int32_t n, cut;

    call->self = letters(k, kind, 1 + some_length(), rnd(16));
    n = length_in(call->self);
    cut = rnd(3) ? (int32_t)rnd(n + 1) : -1;
    call->arguments[0] = cut;
    if (k == RETAIL) {
        expect(text_in(call->self), cut == -1 ? n : cut, 0xff);
        s_want.mallocs = kind == 1;
    }
}

/* --- new and delete, AfxIsValidAddress, CRect --- */
static void new_block(int k, struct call *call)
{
    (void)k;
    call->count = 1;
    call->arguments[0] = some_length() + (rnd(2) ? rnd(3000) : 0);
    s_want.mallocs = 1;
}

static void new_with_handler(int k, struct call *call, int (__cdecl *handler)(uint32_t))
{
    new_block(k, call);
    call->fail_at = 1;
    set_handler(k, (uint32_t)handler);
}
static void new_null_handler(int k, struct call *call) { new_with_handler(k, call, NULL); }
static void new_zero_handler(int k, struct call *call) { new_with_handler(k, call, handler_zero); }
static void new_once_handler(int k, struct call *call) { new_with_handler(k, call, handler_once); }
static void new_throwing(int k, struct call *call) { new_with_handler(k, call, handler_cd); }
static void seen_no_handler(const struct call *call) { CHECK(!call->eax && s_failed[RETAIL] == 1 && !s_handler_ran[RETAIL] && calls_of("malloc", ~0u) == 1); }
static void seen_zero(const struct call *call) { CHECK(!call->eax && s_failed[RETAIL] == 1 && s_handler_ran[RETAIL] == 1 && calls_of("malloc", ~0u) == 1); }
static void seen_once(const struct call *call) { CHECK(call->eax && s_failed[RETAIL] == 1 && s_handler_ran[RETAIL] == 1 && calls_of("malloc", ~0u) == 2); }

static void delete_block(int k, struct call *call)
{
    call->count = 1;
    call->arguments[0] = rnd(8) ? allocate(k, some_length() + 1, HEAP) : 0;
}
static void seen_delete(const struct call *call) { CHECK(calls_of("free", call->arguments[0]) == 1); }

static uint8_t s_read_only[PAGE] __attribute__((aligned(PAGE)));

static void valid_address(int k, struct call *call)
{
    uint32_t which = rnd(5), size = rnd(3) ? 1 + rnd(32) : 0, writable = rnd(2);

    call->arguments[0] = which == 0 ? 0 : which == 1 ? (uint32_t)s_sides[k].arena + ARENA_SIZE + rnd(64)
                         : which == 2 ? (uint32_t)s_read_only + rnd(64) : object(k, 64);
    call->arguments[1] = size;
    call->arguments[2] = writable;
    if (k == RETAIL) {
        s_want.eax = which == 0 ? 0 : !size || which > 2 || (which == 2 && !writable);
        s_want.has_eax = 1;
    }
}

static void normalize(int k, struct call *call)
{
    int32_t *r;
    uint32_t i;

    call->self = object(k, 16);
    declare(k, call->self, 16, AS_BYTES);
    r = (int32_t *)call->self;
    for (i = 0; i < 4; i++)
        r[i] = rnd(4) ? (int32_t)rnd(6) - 3 : (int32_t)(rnd(2) ? 0x80000000u : 0x7fffffffu);
    if (k == RETAIL) {
        int32_t *w = (int32_t *)s_want.text;
        for (i = 0; i < 2; i++) {
            w[i] = r[i] < r[i + 2] ? r[i] : r[i + 2];
            w[i + 2] = r[i] < r[i + 2] ? r[i + 2] : r[i];
        }
    }
}
static void seen_normalize(const struct call *call) { CHECK(!memcmp((void *)call->self, s_want.text, 16)); }

/* --- resources --- */
static void resource_text(uint32_t n, uint32_t id, char *to, uint32_t *length)
{
    uint32_t i, head, want = s_lengths[id - RESOURCE_FIRST];
    char first[16];

    head = snprintf(first, sizeof first, "%lu.%lu:", (unsigned long)n, (unsigned long)id);
    for (i = 0; i < want; i++)
        to[i] = i < head ? first[i] : (char)('a' + (i - head) % 26);
    *length = want;
}

struct library { int8_t resources, system; };
struct chain { uint8_t late; int8_t module; struct library libraries[2]; int8_t localised, winner; };
static const struct chain s_chains[] = {
    {0, 0, {{1, 0}, {2, 1}}, 3, 0},                                 /* everything has it: the module */
    {1, 0, {{1, 0}, {2, 1}}, 3, 1},                                 /* flag set: the first library of the program */
    {0, RES_NONE, {{RES_NONE, 0}, {2, 1}}, 3, 3},                   /* the extra library before the system's */
    {0, RES_NONE, {{RES_NONE, 0}, {2, 1}}, -1, 2},                  /* the system's alone */
    {1, 0, {{RES_NONE, 0}, {2, 1}}, -1, 0},                         /* the late module before the system's */
    {1, 0, {{RES_NONE, 0}, {2, 1}}, 3, 3},
    {0, RES_NONE, {{0, 1}, {1, 0}}, 3, 1},                          /* the second node is of the first pass */
    {0, RES_NONE, {{RES_NONE, 0}, {RES_NONE, 1}}, -1, -1},          /* nowhere */
    {0, RES_NONE, {{RES_NONE, 0}, {0, 0}}, -1, 0},
};
#define CHAINS (sizeof s_chains / sizeof *s_chains)

static uint32_t module_state(int k)
{
    s_active = k;
    return ((uint32_t (__stdcall *)(void))(void *)GetProcAddress(s_sides[k].module, (const char *)1168))();
}

/* the module state of the side holds one of s_chains; the last library has no handle now and then */
static const struct chain *set_chain_to(int k, uint32_t which)
{
    const struct chain *chain = &s_chains[which];
    struct fs98mfc_module_state *state = (void *)module_state(k);
    struct fs98mfc_dyn_link_library *node[2];
    uint32_t i;

    for (i = 0; i < 2; i++) {
        node[i] = (void *)object(k, sizeof **node);
        memset(node[i], 0, sizeof **node);
        declare(k, (uint32_t)node[i], sizeof **node, AS_BYTES);
        node[i]->resources = chain->libraries[i].resources == RES_NONE && rnd(2) ? 0 : (uint32_t)s_resources[chain->libraries[i].resources];
        node[i]->is_system = chain->libraries[i].system;
    }
    node[0]->next = (uint32_t)node[1];
    declare(k, (uint32_t)&node[0]->next, 4, BY_MEANING);
    state->resources = (uint32_t)s_resources[chain->module];
    state->resources_late = chain->late;
    state->libraries = (uint32_t)node[0];
    state->localised = chain->localised < 0 ? 0 : (uint32_t)s_resources[chain->localised];
    return chain;
}

static const struct chain *set_chain(int k) { return set_chain_to(k, s_seed % CHAINS); }

/* a chain in which some module has the strings */
static uint32_t winning_chain(void)
{
    uint32_t i = s_seed % CHAINS;

    while (s_chains[i].winner < 0)
        i = (i + 1) % CHAINS;
    return i;
}

static uint32_t some_resource(void)
{
    return rnd(10) ? RESOURCE_FIRST + rnd(RESOURCE_LAST - RESOURCE_FIRST + 1) : rnd(2) ? RESOURCE_MISSING : 500;
}

/* what the search must find; `string`: where the text goes */
static void expect_resource(const struct chain *chain, uint32_t id, uint32_t string)
{
    char text[1100];
    uint32_t length = 0;

    if (chain->winner >= 0 && id <= RESOURCE_LAST)
        resource_text(chain->winner, id, text, &length);
    expect(text, length, string);
    s_want.eax = length > 0;
}

static void load_resource(int k, struct call *call)
{
    const struct chain *chain = set_chain(k);
    uint32_t id = some_resource();

    call->self = empty_string_object(k);
    if (rnd(2))
        call->self = letters(k, rnd(3), 1 + rnd(20), rnd(300));
    call->arguments[0] = id;
    if (k == RETAIL) {
        expect_resource(chain, id, 0xff);
        s_want.has_eax = 1;
        if (!s_want.length)
            s_want.text[0] = 0;
    }
}

static void text_of_resource_number(int k, struct call *call)
{
    const struct chain *chain = set_chain(k);
    uint32_t id = some_resource();

    string_new(k, call);
    call->arguments[0] = id;
    if (k == RETAIL)
        expect_resource(chain, id, 0xff);
}

static void load_buffer(int k, struct call *call)
{
    const struct chain *chain = set_chain(k);
    uint32_t id = some_resource(), room = rnd(2) ? 256 : 2 + rnd(600), buffer = bytes(k, room);

    memset((void *)buffer, 0x77, room);
    call->arguments[0] = id;
    call->arguments[1] = buffer;
    call->arguments[2] = room;
    if (k == RETAIL) {
        expect_resource(chain, id, 0xff);
        s_want.has_text = 0;
        s_want.eax = s_want.length < room - 1 ? s_want.length : room - 1;
        s_want.has_eax = 1;
    }
}

/* --- Format --- */
struct formatted { char format[600]; uint32_t values[24], count, pointers; };       /* pointers: a bit for each value that is one */
static struct formatted s_formatted;

static void literal(char **to)
{
    uint32_t n = rnd(6);

    while (n--) {
        uint8_t c = 1 + rnd(255);
        *(*to)++ = c == '%' ? '.' : c;
    }
}

static const uint16_t *wide_text(int k)
{
    uint32_t n = rnd(10), i, p = bytes(k, 2 * n + 2);

    for (i = 0; i < n; i++)
        ((uint16_t *)p)[i] = 1 + rnd(127);
    ((uint16_t *)p)[n] = 0;
    return (const uint16_t *)p;
}

/* a format and its arguments. `room`: the free room of the destination, without which %E, counted as nothing, is left out */
static void random_format(int k, struct formatted *f)
{
    static const double numbers[] = {0.0, 1.0, -1.5, 3.14159265358979, 1e10, -1e30, 1e-7, 123456.789, 1e38};
    static const char *const conversions[] = {"d", "i", "u", "o", "x", "X", "c", "C", "s", "S", "hs", "hS", "ls", "lS", "hc", "lc", "hC", "lC",
                                              "hd", "ld", "p", "e", "f", "g", "G", "lf", "Lf", "Fs", "Nd", "E", "%"};
    char *to = f->format;
    uint32_t directives = rnd(5), i;

    f->count = f->pointers = 0;
    literal(&to);
    for (i = 0; i < directives && f->count < 16; i++) {
        const char *c = conversions[rnd(sizeof conversions / sizeof *conversions)];
        char last = c[strlen(c) - 1];
        int width, number = !strchr("cCsS%", last), real = last != 0 && strchr("efgGE", last) != NULL, flags = rnd(3);

        /* retail neither counts %E nor steps over its argument (MFC-2): only last */
        if (last == 'E' && i + 1 < directives)
            c = "d", last = 'd', real = 0;
        *to++ = '%';
        if (last == '%') {
            *to++ = '%';
            literal(&to);
            continue;
        }
        while (flags--)
            *to++ = "-+0 #"[rnd(number ? 5 : 3)];
        /* retail's estimate takes a character's or a string's precision as a limit on its width too, so never both */
        width = rnd(4);
        switch (width) {
        case 1: to += sprintf(to, "%lu", (unsigned long)(1 + rnd(20))); break;
        case 2:
            *to++ = '*';
            f->values[f->count++] = number && !rnd(4) ? 0u - rnd(20) : rnd(20);
            break;
        }
        switch (strchr("cC", last) || (!number && (width == 1 || width == 2)) ? 0 : rnd(4)) {
        case 1: to += sprintf(to, ".%lu", (unsigned long)rnd(20)); break;
        case 2: to += sprintf(to, ".*"); f->values[f->count++] = rnd(20); break;
        }
        strcpy(to, c);
        to += strlen(c);
        if (real) {
            double d = numbers[rnd(sizeof numbers / sizeof *numbers)];
            if (last == 'E' && (d > 1e20 || d < -1e20))
                d = 2.5;
            memcpy(&f->values[f->count], &d, 8);
            f->count += 2;
        } else if (last == 's' || last == 'S') {
            int wide = (last == 'S' && c[0] != 'h') || c[0] == 'l';
            f->pointers |= 1u << f->count;
            f->values[f->count++] = !rnd(8) ? 0 : wide ? (uint32_t)wide_text(k) : random_text(k, rnd(3) ? rnd(12) : rnd(200), 0);
        } else if (last == 'p')
            f->values[f->count++] = 0x1234abcd + rnd(100);
        else if (last == 'c' || last == 'C')
            f->values[f->count++] = 1 + rnd(127);
        else
            f->values[f->count++] = rnd(2) ? rnd(1000) : rnd(0x1000000) * 257u;
        literal(&to);
    }
    *to = 0;
    CHECK(to - f->format < (int)sizeof f->format);
}

/* what MSVCRT itself makes of them */
static void expect_format(const char *format, uint32_t *values, uint32_t string)
{
    char text[4096];
    int n = s_vsprintf(text, format, values);

    CHECK(n >= 0 && n < (int)sizeof s_want.text);
    expect(text, strlen(text), string);
}

/* Retail's length estimate (#2827, 5f401dfe), which sizes the block vsprintf writes into (MFC-2): a vector whose whole output is
 * longer than that block is refused before either DLL is called. seen_format() holds this against retail's own allocation. */
static int32_t estimate(const char *s, const uint32_t *a)
{
    int32_t total = 0;

    for (; *s; s++) {
        int32_t width = 0, precision = 0, item = 0, modifier = 0;
        char c;

        if (*s != '%' || *++s == '%') {
            total++;
            continue;
        }
        for (; *s && strchr("#*-+0 ", *s); s++) {
            total += *s == '#' ? 2 : 0;
            if (*s == '*')
                width = *a++;
        }
        if (!width)
            for (width = atoi(s); *s >= '0' && *s <= '9'; s++)
                ;
        if (*s == '.') {
            if (*++s == '*')
                precision = *a++, s++;
            else
                for (precision = atoi(s); *s >= '0' && *s <= '9'; s++)
                    ;
        }
        if (*s && strchr("hlFLN", *s)) {
            modifier = *s == 'h' || *s == 'l' ? *s : 0;
            s++;
        }
        c = *s;
        if (c == 's' || c == 'S') {
            int wide = modifier == 'l' || (c == 'S' && modifier != 'h');
            const void *text = (const void *)*a++;

            item = !text ? 6 : wide ? (int32_t)wcslen(text) : (int32_t)strlen(text);
            item = item < 1 ? 1 : item;
        } else if (c == 'c' || c == 'C')
            item = 2, a++;
        if (item) {
            item = item <= width ? width : item;
            total += precision && item >= precision ? precision : item;
            continue;
        }
        if (c && strchr("diopuxX", c))
            a++, item = 32;
        else if (c && strchr("efgG", c))
            a += 2, item = 128;
        else {
            a += c == 'n';
            continue;
        }
        total += precision + width < item ? item : precision + width;
    }
    return total;
}

static uint32_t s_too_long, s_want_block;     /* vectors refused; the size retail's one allocation must have, or 0 */

/* 0: the output would not fit; else notes what retail must allocate */
static int fits(uint32_t destination, const char *format, uint32_t *values)
{
    char text[4096];
    int32_t n = s_vsprintf(text, format, values), guess = estimate(format, values), length = length_in(destination);
    int32_t room = references_in(destination) <= 1 ? room_in(destination) : length;    /* a shared string gets a block for its old length */

    CHECK(n >= 0 && n < (int32_t)sizeof text);
    if (n > (guess > room ? guess : room))
        return 0;
    if (references_in(destination) > 1 || guess > room_in(destination))
        s_want_block = (guess > length ? guess : length) ? (guess > length ? guess : length) + 13 : 0;
    else
        s_want_block = 0;
    return 1;
}

/* a destination and the format's copy in the arena; `values` become the arguments from `first` on */
static void format_call(int k, struct call *call, uint32_t destination, uint32_t first)
{
    uint32_t p, i;

    for (;;) {
        random_format(k, &s_formatted);
        if (fits(destination, s_formatted.format, s_formatted.values))
            break;
        s_too_long += k == RETAIL;
    }
    p = bytes(k, strlen(s_formatted.format) + 1);
    strcpy((char *)p, s_formatted.format);
    call->arguments[first] = p;
    for (i = 0; i < s_formatted.count; i++)
        call->arguments[first + 1 + i] = s_formatted.values[i];
    call->self = destination;
    if (k == RETAIL)
        expect_format((char *)p, s_formatted.values, first == 0 ? 0xff : first - 1);
}

static uint32_t destination(int k)
{
    uint32_t kind = rnd(4);

    return letters(k, kind, 1 + rnd(30), rnd(2) ? rnd(8) : 300 + rnd(300));
}

static void format(int k, struct call *call)
{
    uint32_t s = destination(k);

    call->arguments[0] = s;
    format_call(k, call, s, 1);
    call->count = 24;
}
static void seen_format(const struct call *call)
{
    uint32_t i;

    seen_want(call);
    CHECK(length_in(call->self) <= room_in(call->self) && calls_of("vsprintf", ~0u) == 1);      /* no overrun of retail's block */
    CHECK(calls_of("malloc", ~0u) == (s_want_block != 0));
    for (i = 0; i < s_sides[RETAIL].call_count; i++)
        if (!strcmp(s_sides[RETAIL].calls[i].name, "malloc"))
            CHECK(s_sides[RETAIL].calls[i].values[0] == s_want_block);
}

/* two safe cases of what random_format() leaves out: a precision above a width into an estimated block, and %E, whose argument
 * retail does not step over, before a number, into an owned buffer large enough */
static void fixed_format(int k, struct call *call, uint32_t destination, const char *format, const uint32_t *values, uint32_t count)
{
    uint32_t p = bytes(k, strlen(format) + 1), i;

    strcpy((char *)p, format);
    call->arguments[0] = destination;
    call->arguments[1] = p;
    for (i = 0; i < count; i++)
        call->arguments[2 + i] = values[i];
    call->self = destination;
    call->count = 2 + count;
    CHECK(fits(destination, format, (uint32_t *)&call->arguments[2]));
    if (k == RETAIL)
        expect_format((char *)p, &call->arguments[2], 0xff);
}
static void format_short_text(int k, struct call *call)
{
    uint32_t abc = bytes(k, 4);

    strcpy((char *)abc, "abc");
    fixed_format(k, call, empty_string_object(k), "%5.8s", &abc, 1);
}
static void format_skipped_double(int k, struct call *call)
{
    uint32_t values[3];
    double d = 1.5 + rnd(1000);

    memcpy(values, &d, 8);
    values[2] = rnd(1000);
    fixed_format(k, call, letters(k, 0, 1 + rnd(8), 600), "%E%d", values, 3);
}

static void format_internal(int k, struct call *call)
{
    uint32_t s = destination(k), block, i;

    format_call(k, call, s, 0);
    block = allocate(k, 23 * 4, OBJECT);
    for (i = 0; i < 23; i++) {
        uint32_t v = call->arguments[1 + i];
        ((uint32_t *)block)[i] = v;
        declare(k, block + 4 * i, 4, i < s_formatted.count && s_formatted.pointers >> i & 1 ? BY_MEANING : AS_BYTES);
    }
    call->arguments[1] = block;
}

static void format_arguments(int k, struct call *call, uint32_t which, uint32_t first, uint32_t *values)
{
    uint32_t a = random_text(k, rnd(12), 26), b = random_text(k, rnd(6), 26), n = 0, i;
    double d = 1.5 + rnd(100), e = -0.25 * rnd(1000);

    switch (which) {
    case 0: values[n++] = rnd(100000); break;
    case 1: values[n++] = a; values[n++] = b; break;
    case 2: values[n++] = rnd(20); values[n++] = rnd(1000); values[n++] = rnd(12); values[n++] = a; break;
    case 3: memcpy(values + n, &d, 8); n += 2; memcpy(values + n, &e, 8); n += 2; memcpy(values + n, &d, 8); n += 2; values[n++] = rnd(1000); values[n++] = 'z'; break;
    case 4: values[n++] = rnd(1000); values[n++] = a; break;
    }
    for (i = 0; i < n; i++)
        call->arguments[first + i] = values[i];
}

static void format_resource(int k, struct call *call)
{
    const struct chain *chain = set_chain(k);
    uint32_t which = rnd(6), values[16] = {0};

    call->arguments[0] = destination(k);
    call->arguments[1] = which < 5 ? FORMAT_FIRST + which : RESOURCE_MISSING;
    format_arguments(k, call, which, 2, values);
    call->self = call->arguments[0];
    call->count = 12;
    CHECK(fits(call->self, chain->winner >= 0 && which < 5 ? s_formats[which] : "", values));
    if (k == RETAIL)
        expect_format(chain->winner >= 0 && which < 5 ? s_formats[which] : "", values, 0xff);
}

/* --- allocations forced to fail: the CD's handler throws --- */
static uint32_t some_letters(int k, uint32_t shortest)
{
    return random_text(k, shortest + rnd(40), 26);
}

static void fail(int k, struct call *call, uint32_t nth)
{
    call->fail_at = nth;
    set_handler(k, (uint32_t)handler_cd);
}
static void fail_537(int k, struct call *call) { string_new(k, call); call->arguments[0] = some_letters(k, 1); fail(k, call, 1); }
static void fail_860(int k, struct call *call) { call->self = letters(k, rnd(2) ? 1 : 0, 1 + rnd(8), 0); call->arguments[0] = some_letters(k, 9); fail(k, call, 1); }
static void fail_2915(int k, struct call *call) { call->self = letters(k, rnd(2), 1 + rnd(8), rnd(4)); call->arguments[0] = room_in(call->self) + 1 + rnd(100); fail(k, call, 1); }
static void fail_5572(int k, struct call *call) { call->self = letters(k, 1, 1 + rnd(30), rnd(4)); call->arguments[0] = rnd(2) ? ~0u : rnd(length_in(call->self) + 1); fail(k, call, 1); }
static void fail_924(int k, struct call *call)
{
    call->arguments[0] = object(k, sizeof(struct fs98mfc_string));
    call->arguments[1] = letters(k, rnd(4), 1 + rnd(20), rnd(4));
    call->arguments[2] = some_letters(k, 1);
    fail(k, call, 1);
}
static void fail_941(int k, struct call *call) { call->self = letters(k, 1, 1 + rnd(20), rnd(4)); call->arguments[0] = some_letters(k, 1); fail(k, call, 1); }
static void fail_535(int k, struct call *call) { string_new(k, call); call->arguments[0] = letters(k, 2, 1 + rnd(20), rnd(4)); fail(k, call, 1); }
static void fail_4278(int k, struct call *call)
{
    call->self = letters(k, 0, 5 + rnd(20), rnd(4));
    call->arguments[0] = object(k, sizeof(struct fs98mfc_string));
    call->arguments[1] = rnd(2);
    call->arguments[2] = 1 + rnd(4);
    fail(k, call, 1);
}

static void fail_load(int k, struct call *call, uint32_t id)
{
    set_chain_to(k, winning_chain());
    call->self = empty_string_object(k);
    call->arguments[0] = id;
    fail(k, call, 1);
}
static void fail_4160_short(int k, struct call *call) { fail_load(k, call, RESOURCE_FIRST); }
static void fail_4160_long(int k, struct call *call) { fail_load(k, call, 106); }

static void fail_2817(int k, struct call *call)         /* the second allocation: the formatting's, after the resource's */
{
    uint32_t values[16] = {0};

    set_chain_to(k, winning_chain());
    call->arguments[0] = empty_string_object(k);
    call->arguments[1] = FORMAT_FIRST;                  /* "x=%d" */
    format_arguments(k, call, 0, 2, values);
    call->self = call->arguments[0];
    call->count = 3;
    fail(k, call, 2);
}

/* that the chosen allocation failed, the handler ran and retail raised the CD's memory exception */
static void seen_throw(const struct call *call)
{
    CHECK(s_failed[RETAIL] == 1 && s_handler_ran[RETAIL] == 1 && call->fault == CPP_THROW);
    CHECK(call->thrown - s_sides[RETAIL].base == 0xcbd38 && call->info - s_sides[RETAIL].base == 0xafcf0);
}

static void seen_throw_in_format(const struct call *call)
{
    uint32_t i, temporary = 0;

    seen_throw(call);
    CHECK(s_mallocs[RETAIL] == 2);
    for (i = 0; i < s_sides[RETAIL].call_count; i++)
        if (!strcmp(s_sides[RETAIL].calls[i].name, "malloc")) {
            temporary = s_sides[RETAIL].calls[i].values[1];
            break;
        }
    CHECK(temporary && calls_of("free", temporary) == 1);   /* the loaded format, freed by the unwind */
}

/* --- internals --- */
static void i_nothing(int k, struct call *call) { (void)k; (void)call; }
static void seen_empty_address(const struct call *call) { CHECK(call->eax == s_sides[RETAIL].base + FS98MFC_CD_EMPTY_STRING); }
static void i_1584(int k, struct call *call) { call->self = letters(k, rnd(4), 1 + rnd(20), rnd(8)); call->arguments[0] = rnd(2) ? rnd(40) : 0; }
static void seen_1584(const struct call *call) { CHECK(references_in(call->self) <= 1 && room_in(call->self) >= (int32_t)call->arguments[0]); }
static void i_1585(int k, struct call *call) { string_new(k, call); call->arguments[0] = rnd(4) ? 1 + some_length() : 0; }
static void seen_1585(const struct call *call)
{
    CHECK(length_in(call->self) == (int32_t)call->arguments[0] && room_in(call->self) >= (int32_t)call->arguments[0]
          && calls_of("malloc", ~0u) == (call->arguments[0] != 0));
}
static void i_1589(int k, struct call *call)
{
    uint32_t s = letters(k, rnd(3), 8 + rnd(20), rnd(8));
    int32_t n = length_in(s), start = rnd(n), count = rnd(n - start + 1), extra = rnd(3) ? 0 : rnd(8);

    call->self = s;
    call->arguments[0] = empty_string_object(k);
    call->arguments[1] = count;
    call->arguments[2] = start;
    call->arguments[3] = extra;
}
static void seen_1589(const struct call *call)
{
    uint32_t to = call->arguments[0];

    CHECK(length_in(to) == (int32_t)(call->arguments[1] + call->arguments[3]));
    CHECK(!call->arguments[1] || !memcmp(text_in(to), text_in(call->self) + call->arguments[2], call->arguments[1]));
}
static void i_1636(int k, struct call *call)
{
    call->self = letters(k, rnd(4), 1 + rnd(20), rnd(8));
    call->arguments[0] = rnd(40);
    call->arguments[1] = random_text(k, 40, 26);
    if (k == RETAIL)
        expect((void *)call->arguments[1], call->arguments[0], 0xff);
}
static void i_2027(int k, struct call *call)
{
    call->self = empty_string_object(k);
    call->arguments[0] = rnd(4) ? rnd(20) : 0;
    call->arguments[1] = random_text(k, 20, 26);
    call->arguments[2] = rnd(4) ? rnd(20) : 0;
    call->arguments[3] = random_text(k, 20, 26);
}
static void seen_2027(const struct call *call) { CHECK(length_in(call->self) == (int32_t)(call->arguments[0] + call->arguments[2])); }
static void i_2028(int k, struct call *call)
{
    call->self = letters(k, rnd(4), 1 + rnd(20), rnd(2) ? rnd(32) : 0);
    call->arguments[0] = rnd(4) ? rnd(20) : 0;
    call->arguments[1] = random_text(k, 20, 26);
    if (k == RETAIL) {
        char want[64];
        int32_t n = length_in(call->self);

        memcpy(want, text_in(call->self), n);
        memcpy(want + n, (void *)call->arguments[1], call->arguments[0]);
        expect(want, n + call->arguments[0], 0xff);
    }
}
static void i_2068(int k, struct call *call)
{
    call->self = letters(k, rnd(3), 1 + some_length(), rnd(8));
    if (k == RETAIL)
        expect(text_in(call->self), length_in(call->self), 0xff);
}
static void seen_2068(const struct call *call) { seen_want(call); CHECK(references_in(call->self) <= 1); }
static void i_5513(int k, struct call *call) { call->self = letters(k, rnd(4), 1 + some_length(), rnd(8)); }
static void seen_5513(const struct call *call)
{
    CHECK(*(uint32_t *)call->self == *(uint32_t *)(s_sides[RETAIL].base + FS98MFC_CD_EMPTY_STRING));
}
static void i_5514(int k, struct call *call)
{
    uint32_t s;

    if (rnd(4)) {
        s = letters(k, rnd(3), 1 + some_length(), rnd(8));
        call->arguments[0] = *(uint32_t *)s - 12;
    } else
        call->arguments[0] = *(uint32_t *)(s_sides[k].base + FS98MFC_CD_EMPTY_DATA);
}
static void seen_5514(const struct call *call)
{
    CHECK(calls_of("InterlockedDecrement", ~0u) == (call->arguments[0] != *(uint32_t *)(s_sides[RETAIL].base + FS98MFC_CD_EMPTY_DATA)));
}
static void seen_1194(const struct call *call)
{
    const char *got = (const char *)call->arguments[1];

    CHECK(call->eax == s_want.eax && !memcmp(got, s_want.text, call->eax) && !got[call->eax]);
}

/* --- a string's life across the two DLLs: the maker and the destroyer are the CD's copy and the changer is under test, or the
 * reverse. Retail's side does all of it in the CD's. --- */
#define MIX_CHANGES 9
static uint32_t __stdcall mixed(uint32_t kind, uint32_t change, uint32_t text, uint32_t reverse, uint32_t strings)
{
    typedef uint32_t (__attribute__((thiscall)) *one)(uint32_t);
    typedef uint32_t (__attribute__((thiscall)) *two)(uint32_t, uint32_t);
    HMODULE cd = s_sides[s_active].module, under = s_active == OURS ? s_ours : s_sides[RETAIL].module;
    HMODULE maker = reverse ? under : cd, changer = reverse ? cd : under;
#define EXPORT(module, n) ((void *)GetProcAddress(module, (const char *)(n)))
    uint32_t a = strings, b = strings + 4, c = strings + 8, length;

    if (kind == 0)
        ((one)EXPORT(maker, 540))(a);
    else
        ((two)EXPORT(maker, 537))(a, text);
    if (kind == 2)
        ((two)EXPORT(maker, 535))(c, a);
    else
        ((one)EXPORT(maker, 540))(c);
    if (kind == 3)
        *(int32_t *)(*(uint32_t *)a - 12) = -1;                 /* locked */
    ((two)EXPORT(maker, 537))(b, text + 1);
    switch (change) {
    case 0: ((two)EXPORT(changer, 860))(a, text + 2); break;
    case 1: ((two)EXPORT(changer, 858))(a, b); break;
    case 2: ((two)EXPORT(changer, 941))(a, text); break;
    case 3: ((two)EXPORT(changer, 940))(a, 'q'); break;
    case 4: ((two)EXPORT(changer, 939))(a, b); break;
    case 5: {
        char *p = (char *)((two)EXPORT(changer, 2915))(a, 40);
        p[0] = 'Z';
        p[1] = 0;
        ((two)EXPORT(changer, 5572))(a, -1);
        break;
    }
    case 6: ((one)EXPORT(changer, 2614))(a); break;
    case 7: ((one)EXPORT(changer, 800))(c); ((two)EXPORT(changer, 535))(c, a); break;
    case 8: ((two)EXPORT(changer, 858))(b, a); break;
    }
    length = *(uint32_t *)(*(uint32_t *)a - 8);
    ((one)EXPORT(maker, 800))(a);
    ((one)EXPORT(maker, 800))(b);
    ((one)EXPORT(maker, 800))(c);
    return length;
#undef EXPORT
}

static void mix(int k, struct call *call, uint32_t reverse)
{
    uint32_t strings = object(k, 16), i;

    call->arguments[0] = rnd(4);
    call->arguments[1] = rnd(MIX_CHANGES);
    call->arguments[2] = some_letters(k, 8);
    call->arguments[3] = reverse;
    call->arguments[4] = strings;
    for (i = 0; i < 3; i++)
        ((uint32_t *)strings)[i] = *(uint32_t *)(s_sides[k].base + FS98MFC_CD_EMPTY_STRING);
}
static void mix_cd(int k, struct call *call) { mix(k, call, 0); }
static void mix_under(int k, struct call *call) { mix(k, call, 1); }
static void seen_mix(const struct call *call)
{
    (void)call;
    CHECK(calls_of("malloc", ~0u) >= 1 && calls_of("free", ~0u) >= 1);
}

/* --- the rows --- */
#define TEXT_OP(name_, ordinal_, popped_, result_, set_up_, seen_) {name_, ordinal_, popped_, result_, 0, 0, set_up_, 1, {0}, NULL, NULL, 0, seen_}
#define INTERNAL_OP(name_, internal_, popped_, result_, set_up_, seen_) {name_, 0, popped_, result_, 0, 0, set_up_, 1, {0}, NULL, NULL, internal_, seen_}
#define THROW_OP(name_, ordinal_, popped_, set_up_, seen_) {name_, ordinal_, popped_, 'v', 1, 0, set_up_, 1, {0}, NULL, NULL, 0, seen_}
#define ROWS_23A \
    TEXT_OP("#535 CString(CString)", 535, 4, 'p', copy_of, seen_want), \
    TEXT_OP("#535 locked a\\0b", 535, 4, 'p', copy_locked_nul, seen_want), \
    TEXT_OP("#537 CString(resource)", 537, 4, 'p', text_of_resource_number, seen_want), \
    TEXT_OP("#823 new", 823, 0, 'p', new_block, seen_want), \
    TEXT_OP("#823 no handler", 823, 0, 'p', new_null_handler, seen_no_handler), \
    TEXT_OP("#823 handler returns 0", 823, 0, 'p', new_zero_handler, seen_zero), \
    TEXT_OP("#823 handler retries", 823, 0, 'p', new_once_handler, seen_once), \
    THROW_OP("#823 handler throws", 823, 0, new_throwing, seen_throw), \
    TEXT_OP("#825 delete", 825, 0, 'v', delete_block, seen_delete), \
    TEXT_OP("#858 CString = CString", 858, 4, 'p', assign, seen_want), \
    TEXT_OP("#858 locked a\\0b", 858, 4, 'p', assign_locked_nul, seen_want), \
    TEXT_OP("#925 char + CString", 925, 12, 'p', char_plus, seen_want), \
    TEXT_OP("#939 CString += CString", 939, 4, 'p', append, seen_want), \
    TEXT_OP("#940 CString += char", 940, 4, 'p', append_char, seen_want), \
    TEXT_OP("#1187 AfxIsValidAddress", 1187, 12, 'n', valid_address, seen_want), \
    TEXT_OP("#2614 Empty", 2614, 0, 'v', empty, seen_want), \
    TEXT_OP("#2763 Find(char)", 2763, 4, 'n', find_char, seen_want), \
    TEXT_OP("#2764 Find(text)", 2764, 4, 'n', find_text, seen_want), \
    TEXT_OP("#2784 FindOneOf", 2784, 4, 'n', find_one_of, seen_want), \
    TEXT_OP("#2817 Format(resource)", 2817, 0, 'v', format_resource, seen_want), \
    TEXT_OP("#2818 Format", 2818, 0, 'v', format, seen_format), \
    TEXT_OP("#2818 Format %5.8s", 2818, 0, 'v', format_short_text, seen_format), \
    TEXT_OP("#2818 Format %E%d", 2818, 0, 'v', format_skipped_double, seen_format), \
    TEXT_OP("#2915 GetBuffer", 2915, 4, 'p', get_buffer, seen_want), \
    TEXT_OP("#4129 Left", 4129, 8, 'p', left, seen_want), \
    TEXT_OP("#4160 LoadString", 4160, 4, 'n', load_resource, seen_want), \
    TEXT_OP("#4277 Mid", 4277, 8, 'p', mid, seen_want), \
    TEXT_OP("#4278 Mid(count)", 4278, 12, 'p', mid_count, seen_want), \
    TEXT_OP("#4317 NormalizeRect", 4317, 0, 'v', normalize, seen_normalize), \
    TEXT_OP("#5572 ReleaseBuffer", 5572, 4, 'v', release_buffer, seen_want), \
    TEXT_OP("#5710 Right", 5710, 8, 'p', right, seen_want), \
    THROW_OP("#537 out of memory", 537, 4, fail_537, seen_throw), \
    THROW_OP("#860 out of memory", 860, 4, fail_860, seen_throw), \
    THROW_OP("#2915 out of memory", 2915, 4, fail_2915, seen_throw), \
    THROW_OP("#5572 out of memory", 5572, 4, fail_5572, seen_throw), \
    THROW_OP("#924 out of memory (#2027)", 924, 12, fail_924, seen_throw), \
    THROW_OP("#941 out of memory", 941, 4, fail_941, seen_throw), \
    THROW_OP("#535 out of memory", 535, 4, fail_535, seen_throw), \
    THROW_OP("#4278 out of memory", 4278, 12, fail_4278, seen_throw), \
    THROW_OP("#4160 out of memory", 4160, 4, fail_4160_short, seen_throw), \
    THROW_OP("#4160 long, out of memory", 4160, 4, fail_4160_long, seen_throw), \
    THROW_OP("#2817 out of memory in Format", 2817, 0, fail_2817, seen_throw_in_format), \
    INTERNAL_OP("internal #1158", 1158, 0, 'p', i_nothing, seen_empty_address), \
    INTERNAL_OP("internal #1194", 1194, 12, 'n', load_buffer, seen_1194), \
    INTERNAL_OP("internal #1584", 1584, 4, 'v', i_1584, seen_1584), \
    INTERNAL_OP("internal #1585", 1585, 4, 'v', i_1585, seen_1585), \
    INTERNAL_OP("internal #1589", 1589, 16, 'v', i_1589, seen_1589), \
    INTERNAL_OP("internal #1636", 1636, 8, 'v', i_1636, seen_want), \
    INTERNAL_OP("internal #2027", 2027, 16, 'v', i_2027, seen_2027), \
    INTERNAL_OP("internal #2028", 2028, 8, 'v', i_2028, seen_want), \
    INTERNAL_OP("internal #2068", 2068, 0, 'v', i_2068, seen_2068), \
    INTERNAL_OP("internal #2827", 2827, 8, 'v', format_internal, seen_format), \
    INTERNAL_OP("internal #5513", 5513, 0, 'v', i_5513, seen_5513), \
    INTERNAL_OP("internal #5514", 5514, 4, 'v', i_5514, seen_5514), \
    {"strings made by the CD's", 0, 20, 'n', 0, 0, mix_cd, 1, {0}, NULL, mixed, 0, seen_mix}, \
    {"strings made by ours", 0, 20, 'n', 0, 0, mix_under, 1, {0}, NULL, mixed, 0, seen_mix}
/* the comparisons for each seed and order of the rows above, one each */
#define EXPECTED_23A 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
/* the internals' places in the CD's DLL (docs/implementation/inventory-2-3.md), 2.3b's from #4045 on */
static const struct { uint32_t ordinal, offset; } s_internal_offsets[] = {
    {1158, 0x141d}, {1194, 0x1754}, {1584, 0x368a}, {1585, 0x33a5}, {1589, 0xf803}, {1636, 0x365d}, {2027, 0xe7a9}, {2028, 0xe7e8},
    {2068, 0x28e3}, {2827, 0x1dfe}, {5513, 0x2c46}, {5514, 0x2896},
    {4045, 0x297a}, {0xbde4, 0xbde4}, {0x219d7, 0x219d7}, {1635, 0x219f9}, {2596, 0x219fa}, {0x219fd, 0x219fd}, {827, 0x21a51},
    {3126, 0x5ef64}, {0x73d21, 0x73d21}, {3613, 0x73d27}, {2225, 0x73e4b}, {0x73e7d, 0x73e7d}, {3662, 0x73e83}, {0x73efd, 0x73efd},
    {3735, 0x73f03}, {0x8e0e7, 0x8e0e7}, {0x8e4b0, 0x8e4b0}, {664, 0x8f186}, {714, 0x8f1d2}, {1199, 0x6aaae},
    {3028, 0x10ab},
    {1169, 0x10fd}, {1243, 0x1253}, {1196, 0x1271}, {1569, 0x12e2}, {599, 0x1338}, {2841, 0x1429}, {1176, 0x14dc}, {1244, 0x15fd}, {394, 0x170a}, {501,
    0x1731}, {2420, 0x92e2}, {5590, 0x9347}, {3435, 0x9374}, {2202, 0x9571}, {824, 0x95a5}, {262, 0x95c2}, {6184, 0x95d9}, {1000, 0x96a2}, {2204, 0x978b},
    {271, 0x97bf}, {1118, 0xa6c7}, {546, 0xa70a}, {1599, 0xa74b}, {270, 0xaa0f}, {2188, 0xb780}, {269, 0xb7cc}, {5600, 0x10c0f}, {773, 0x10c2f}, {2851,
    0x10d92}, {3030, 0x1000}, {0x13924, 0x13924}, {595, 0x1393f}, {826, 0x139af}, {0x139c3, 0x139c3}, {601, 0x139de}, {696, 0x13ab0}, {0x13ae3, 0x13ae3},
    {0x13b81, 0x13b81}, {0x13b9c, 0x13b9c}, {805, 0x13faf}, {600, 0x14100}, {2854, 0x14160}, {0x143c1, 0x143c1}, {5621, 0x16204}, {0x17349, 0x17349},
    {0x21cce, 0x21cce}, {1265, 0x5a505}, {1201, 0x5efea}, {3702, 0x73fc3}, {3643, 0x7402a}, {0x74165, 0x74165}, {0x8decb, 0x8decb}, {712, 0x8f82f},
    /* 2.4b's (docs/implementation/inventory-2-4.md) */
    {290, 0x1441}, {614, 0x13c5}, {0x8dc31, 0x8dc31}, {1145, 0x278f}, {0x37f3, 0x37f3}, {2237, 0x2f6e}, {3353, 0x3cfa}, {3609, 0x784bd},
    {3579, 0x754fc}, {0xbdd8, 0xbdd8}, {0x784b7, 0x784b7}, {0xbdde, 0xbdde}, {0x73fbd, 0x73fbd}, {0x74024, 0x74024}, {0x1a50, 0x1a50},
    {0x27d5, 0x27d5}, {3954, 0x61998}, {0x61878, 0x61878}, {0x61881, 0x61881}, {0x618bc, 0x618bc}, {0x618cf, 0x618cf}, {6309, 0x74195},
    {5589, 0x10c62}, {2427, 0x1389a}, {2428, 0x13841}, {1254, 0x13f17}, {1235, 0x13f31}, {1183, 0x7420b}, {1637, 0x741ca}, {655, 0x13e85},
    {0x13e69, 0x13e69},
    /* 2.4c's */
    {1175, 0x1114}, {0x29fb, 0x29fb}, {0x2eb2, 0x2eb2}, {1160, 0x44ec}, {3761, 0x9e51}, {2890, 0x9e97}, {565, 0xb3e7}, {2020, 0xb424},
    {1575, 0xb4a4}, {5923, 0xb507}, {1184, 0xb8ae}, {2191, 0xb906}, {2201, 0xb91c}, {1152, 0xc72a}, {1174, 0xc7c3}, {817, 0x137f2},
    {0x13b24, 0x13b24}, {586, 0x13b3f}, {5750, 0x13c06}, {1577, 0x13c27}, {0x141e5, 0x141e5}, {585, 0x14200}, {0x184ee, 0x184ee},
    {1178, 0x188f1}, {6402, 0x18c1b}, {2442, 0x22183}, {0x7571f, 0x7571f}, {3953, 0x7573b},
};
