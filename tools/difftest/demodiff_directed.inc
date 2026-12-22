/* Named Phase A fixtures. The parsing lane links both DEMOs to the same CD
 * CONTROLS dispatch, restoring its entire data image between fixtures. */
#define DG32(o) (*(uint32_t *)(global + (o)))
#define DG16(o) (*(uint16_t *)(global + (o)))
#define DD32(o) (*(uint32_t *)(cur->image + (o)))
#define CT32(o) (*(uint32_t *)(pair_controls_image + (o)))

static uint8_t *pair_controls_image;
static uint8_t pair_controls_pristine[0xc020];
void *pair_dispatch_target;
static uint32_t pair_sounds;
static int pair_own_writer;
int pair_trace;
extern char pair_trace_return;
static struct pair_step { uint32_t ip, ecx; } pair_steps[8192];
static uint32_t pair_step_count;

static LONG WINAPI pair_step_handler(EXCEPTION_POINTERS *e)
{
    CONTEXT *c = e->ContextRecord;
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP)
        return EXCEPTION_CONTINUE_SEARCH;
    if (pair_step_count == sizeof pair_steps / sizeof *pair_steps)
        ExitProcess(2);
    pair_steps[pair_step_count++] = (struct pair_step){c->Eip, c->Ecx};
    if (c->Eip == (uintptr_t)&pair_trace_return)
        c->EFlags &= ~0x100u;
    else
        c->EFlags |= 0x100u;
    return EXCEPTION_CONTINUE_EXECUTION;
}
/* Ours apart from the expected values, or the two sides apart; retail apart from the expected values;
 * and what makes the vector no evidence at all: a fixture assertion, or a call that was abandoned. */
static uint32_t directed_bad, directed_retail_bad, directed_fixture;
static const char *directed_vector;
static const char *directed_case;
static uint32_t directed_variant;

struct pair_result {
    uint32_t id, input, eax, ecx, value, keying, selection, select_timer;
    uint32_t axis[3], engine, flap, fill, writes, sounds, global_digest, data_digest;
    uint8_t bytes[0x200], flushed[0x200];
};
static struct pair_result pair_results[2];
static uint32_t pair_count;

void STDCALL pair_observe(uint32_t id, uint32_t input, uint32_t ax, uint32_t cx)
{
    struct pair_result *r;
    uint8_t *writer = (pair_own_writer ? cur : &retail)->image;
    if (pair_count >= 2) ExitProcess(2);
    if (pair_trace) {
        printf("steps %s %u call=%u", directed_case, directed_variant, pair_count + 1);
        for (uint32_t i = 0; i < pair_step_count; i++)
            printf(" %08x:%08x", pair_steps[i].ip, pair_steps[i].ecx);
        printf("\n");
        pair_step_count = 0;
    }
    r = &pair_results[pair_count++];
    r->id = id;
    r->input = input;
    r->eax = ax;
    r->ecx = cx;
    r->value = CT32(0xe0);
    r->keying = pair_controls_image[0x185];
    r->selection = DG32(0x888);
    r->select_timer = pair_controls_image[0xea];
    r->axis[0] = DG16(0xbb2);
    r->axis[1] = DG16(0xbb6);
    r->axis[2] = DG16(0xbba);
    r->engine = DG16(0x88c);
    r->flap = DG32(0xbdc);
    r->fill = *(uint32_t *)(writer + 0x4cc);
    r->writes = directed_writes;
    r->sounds = pair_sounds;
    r->global_digest = digest(global, sizeof global, 0x811c9dc5u);
    r->data_digest = digest(pair_controls_image + 0xd8, sizeof pair_controls_pristine - 0xd8, 0x811c9dc5u);
    memcpy(r->bytes, writer + 0x2c4, sizeof r->bytes);
    if (r->writes)
        memcpy(r->flushed, directed_flush, sizeof r->flushed);
}

/* Pass stack arguments through and sample the two result registers before
 * the logger runs. Restore all general registers across the logger. */
void STDCALL pair_dispatch(uint32_t id, uint32_t value);
__asm__(".text\n\t.p2align 4\n"
        "_pair_dispatch@8:\n\t"
        "pushl 8(%esp)\n\t"
        "pushl 8(%esp)\n\t"
        "cmpl $0, _pair_trace\n\t"
        "je 1f\n\t"
        "pushfl\n\t"
        "orl $0x100, (%esp)\n\t"
        "popfl\n\t"
        "1: call *_pair_dispatch_target\n\t"
        ".globl _pair_trace_return\n"
        "_pair_trace_return:\n\t"
        "pushal\n\t"
        "pushl %ecx\n\t"
        "pushl %eax\n\t"
        "pushl 48(%esp)\n\t"
        "pushl 48(%esp)\n\t"
        "call _pair_observe@16\n\t"
        "popal\n\t"
        "ret $8\n");

static uint32_t STDCALL pair_sound(uint32_t op, uint32_t value)
{
    if (op != 0x16 || value != 0) ExitProcess(2);
    pair_sounds++;
    return 0x5e8916u;
}

void *pair_event_target;
static uint8_t pair_event_link[0x28];
static uint32_t event_ecx_before, event_trace_count;
static struct pair_event_observation {
    uint32_t which, value, caller, ecx_before, ecx_after;
} event_trace[16];

void STDCALL pair_event_observe(uint32_t before, uint32_t which, uint32_t value,
                                uint32_t continuation, uint32_t caller)
{
    if (before) {
        event_ecx_before = continuation;
        return;
    }
    if (event_trace_count >= sizeof event_trace / sizeof *event_trace) ExitProcess(2);
    event_trace[event_trace_count++] = (struct pair_event_observation){
        (uint16_t)which, (uint16_t)value, caller, event_ecx_before, continuation
    };
}

void STDCALL pair_event_entry(uint32_t which, uint32_t value);
#define OBSERVE_EVENT(phase) \
        "pushal\n\t" \
        "pushl %edi\n\t" \
        "pushl %ecx\n\t" \
        "pushl 48(%esp)\n\t" \
        "pushl 48(%esp)\n\t" \
        "pushl $" phase "\n\t" \
        "call _pair_event_observe@20\n\t" \
        "popal\n\t"
__asm__(".text\n\t.p2align 4\n"
        "_pair_event_entry@8:\n\t"
        OBSERVE_EVENT("1")
        "pushl 8(%esp)\n\t"
        "pushl 8(%esp)\n\t"
        "call *_pair_event_target\n\t"
        OBSERVE_EVENT("0")
        "ret $8\n");
#undef OBSERVE_EVENT

static void check_directed(const char *field, uint32_t got, uint32_t want)
{
    if (got == want) return;
    printf("%s %s %u %s mismatch %s got=%08x want=%08x\n",
           directed_vector, directed_case, directed_variant, cur->name, field, got, want);
    if (cur == &retail)
        directed_retail_bad++;
    else
        directed_bad++;
}

static void check_fixture(const char *field, uint32_t got, uint32_t want)
{
    if (got == want) return;
    printf("%s %s %u %s FIXTURE %s got=%08x want=%08x\n",
           directed_vector, directed_case, directed_variant, cur->name, field, got, want);
    directed_fixture++;
}

/* One call into DEMO: a fault in it, or a runaway, lands here, and the vector gives no verdict. */
#define DIRECTED_CALL(call) do { \
        op_reads = op_alerts = 0; \
        op_started = GetTickCount(); \
        if (!__builtin_setjmp(fault_jb)) { \
            in_demo = 1; \
            call; \
            in_demo = 0; \
        } else { \
            in_demo = 0; \
            check_fixture("abandoned", 1, 0); \
        } \
    } while (0)

static void directed_reset(struct side *s)
{
    cur = s;
    fault_side = s->name;
    fault_op = directed_variant;
    s->length = 0;
    memcpy(s->image, s->pristine, IMAGE_SIZE);
    memset(global, 0, sizeof global);
    memset(caller_edi_block, 0, sizeof caller_edi_block);
    memset(s->image + 0x2c4, 0xcc, 0x200);
    memset(directed_flush, 0xcc, sizeof directed_flush);
    directed_writes = 0;
    directed_write = 1;
    stub_edx = 0x3d000000u;
    sc.free_space = 0x200000u;
    DG32(0x634) = 100;
    set_precision(1);
}

static void check_event_bytes(uint32_t start, const uint8_t *bytes, uint32_t size)
{
    uint32_t i;
    printf("%s %s %u %s fill=%u bytes=", directed_vector, directed_case, directed_variant,
           cur->name, DD32(0x4cc));
    for (i = 0; i < size; i++)
        printf("%02x", cur->image[0x2c4 + start + i]);
    printf(" writes=%u complete\n", directed_writes);
    check_directed("fill", DD32(0x4cc), start + size);
    for (i = 0; i < size; i++)
        check_directed("byte", cur->image[0x2c4 + start + i], bytes[i]);
    check_directed("untouched", cur->image[0x2c4 + start + size], 0xcc);
}

static uint32_t event_context(void)
{
    static const uint32_t events[] = { 10, 12, 17, 0x13, 0x14 };
    static const uint8_t modes[] = { 0x60, 0x64, 0x61, 0x62, 0x63 };
    uint32_t side, v, e, fill, before;
    uint32_t differences = 0;
    directed_vector = "demo-event-context";
    for (side = 0; side < 2; side++) {
        for (v = 0; v < 6; v++) {
            directed_case = "context";
            directed_variant = v;
            directed_reset(side ? &ours : &retail);
            for (e = 0; e < sizeof events / sizeof *events; e++) {
                uint32_t present;
                uint32_t word = e == 0 ? (v < 2 ? 0xffff : v - 2) : e == 2 ? v : 0x2345 + v;
                for (present = 0; present < 2; present++) {
                    uint8_t bytes[4];
                    uint32_t size = 0;
                    /* Change both fields in the same live DEMO instance. */
                    caller_edi_block[0x468] = present ? (v & 1 ? 0x10000 : 1) : 0;
                    DG32(0x11a0) = present ? 0 : 0x20000;
                    fill = DD32(0x4cc);
                    if (present && e == 0) {
                        uint16_t tag = (uint16_t)(0x80 + word);
                        bytes[0] = (uint8_t)(tag >> 8); bytes[1] = (uint8_t)tag; size = 2;
                    } else if (present && e == 2 && v < 5) {
                        bytes[0] = 0; bytes[1] = modes[v]; size = 2;
                    } else if ((present && e == 1) || e == 3) {
                        bytes[0] = 0x20; bytes[1] = e == 1 ? 7 : 0x17;
                        bytes[2] = (uint8_t)word; bytes[3] = (uint8_t)(word >> 8); size = 4;
                    }
                    before = directed_bad;
                    DIRECTED_CALL(call_event(0xa51e0000u | events[e], 0x5ea10000u | word));
                    printf("event=%02x value=%04x caller=%08x demo=%08x ",
                           events[e], word, caller_edi_block[0x468], DG32(0x11a0));
                    check_event_bytes(fill, bytes, size);
                    check_directed("unexpected flush", directed_writes, 0);
                    differences += directed_bad != before;
                }
            }
        }
        directed_case = "flush";
        directed_variant = 0;
        directed_reset(side ? &ours : &retail);
        caller_edi_block[0x468] = 0x10000;
        DD32(0x29c) = (uint32_t)(uintptr_t)files;
        DD32(0x4cc) = 0x1fe;
        before = directed_bad;
        DIRECTED_CALL(call_event(0xf00d000c, 0xdead2345));
        check_directed("flush-count", directed_writes, 1);
        check_directed("flushed-tag", (directed_flush[0x1fe] << 8) | directed_flush[0x1ff], 0x2007);
        check_directed("fill", DD32(0x4cc), 2);
        check_directed("resumed-word", *(uint16_t *)(cur->image + 0x2c4), 0x1357);
        printf("%s flush %s tag=%02x%02x resumed=%02x%02x fill=%u writes=%u complete\n",
               directed_vector, cur->name, directed_flush[0x1fe], directed_flush[0x1ff],
               cur->image[0x2c4], cur->image[0x2c5], DD32(0x4cc), directed_writes);
        differences += directed_bad != before;
    }
    printf("directed %s: 122 calls, %u differ\n", directed_vector, differences);
    return differences != 0;
}

static const uint32_t pair_ids[16][2] = {
    { 0x10095, 0x10098 }, { 0x10096, 0x10099 }, { 0x10097, 0x1009a }, { 0x10098, 0x10044 },
    { 0x10099, 0x10042 }, { 0x1009a, 0x10040 }, { 0x10044, 0x1003e }, { 0x10042, 0x1003c },
    { 0x10040, 0x1003b }, { 0x1003e, 0x1003d }, { 0x1003c, 0x1003f }, { 0x1003b, 0x10041 },
    { 0x1003d, 0x10043 }, { 0x1003f, 0 }, { 0x10041, 3 }, { 0x10043, 1 },
};
static const uint32_t pair_kind[16][2] = {
    {0,4}, {0,0}, {0,4}, {4,4}, {0,4}, {4,4}, {4,4}, {4,4},
    {4,4}, {4,0}, {4,0}, {4,0}, {0,4}, {0,0}, {0,4}, {4,4},
};
enum pair_case { PAIR_MIDDLE, PAIR_LOW, PAIR_HIGH, PAIR_CRASH, PAIR_DISABLED,
                 PAIR_SHIFT, PAIR_FLAPS, PAIR_RECORD, PAIR_SCRIPT, PAIR_DIRTY, PAIR_WORD };

static void pair_setup(struct side *s, enum pair_case c)
{
    struct import *im;
    struct side *writer = pair_own_writer ? s : &retail;
    if (writer != s) directed_reset(writer);
    directed_reset(s);
    memcpy(pair_controls_image, pair_controls_pristine, sizeof pair_controls_pristine);
    for (im = (struct import *)pair_controls_image; im->id; im++) {
        switch (im->id) {
        case 2: im->link = global; break;
        case 7: im->link = writer->link; break;
        case 39: im->link = sound; break;
        }
    }
    DG32(0x74c) = c != PAIR_DISABLED;
    DG32(0x2b8) = (c == PAIR_LOW ? 50 : c == PAIR_HIGH ? 250 : 150) << 7;
    DG16(0xc02) = DG16(0xc06) = 0x100;
    DG16(0xbb2) = 0x0100;
    DG16(0xbb6) = 0x0200;
    DG16(0xbba) = 0x0300;
    DG16(0x88c) = 0x1000;
    DG32(0x888) = 1;
    DG16(0xaec) = 4;
    global[0x288] = 0x0d;
    global[0x838] = c == PAIR_CRASH;
    DG32(0x328) = c == PAIR_SHIFT;
    DG32(0x32c) = 0x9abc0001;
    DG32(0x778) = c == PAIR_FLAPS || c == PAIR_RECORD;
    DG32(0xbdc) = 0x1000;
    DG32(0x760) = c == PAIR_RECORD ? 0x10000 : 0;
    if (c == PAIR_RECORD) {
        *(uint32_t *)(writer->image + 0x29c) = (uint32_t)(uintptr_t)files;
        *(uint32_t *)(writer->image + 0x4cc) = 0x1fe;
    }
    *(uint16_t *)(pair_controls_image + 0x113) = 0x0800;
    *(uint16_t *)(pair_controls_image + 0xf3) = 200;
    *(uint16_t *)(pair_controls_image + 0xf5) = 100;
    *(uint16_t *)(pair_controls_image + 0xf7) = 200;
    *(uint16_t *)(pair_controls_image + 0xf9) = 100;
    CT32(0xfb) = CT32(0xff) = CT32(0x103) = 1;
    CT32(0xe4) = 1;
    pair_controls_image[0xea] = 1;
    pair_controls_image[0x185] = 1;
    pair_count = pair_sounds = event_trace_count = 0;
    if (c == PAIR_RECORD && getenv("DEMO_PAIR_TRACE")) {
        pair_event_target = (void *)writer->link->event;
        SET_SLOT(pair_event_link, 0x24, pair_event_entry);
        ((struct import *)pair_controls_image)[6].link = pair_event_link;
    }
    memset(pair_results, 0, sizeof pair_results);
}

static uint32_t expected_first(uint32_t v, enum pair_case c, uint32_t input)
{
    static const uint32_t flap[] = { 0, 0x800, 0x1000, 0x1800, 0x3fff };
    if (c == PAIR_CRASH) return input;
    if (v == 0 || v == 2 || v == 3 || v == 5)
        return c == PAIR_LOW || c == PAIR_HIGH ? input : (input & 0xffff0000u) | 0x3000;
    if (v < 6) return input;
    if (v < 11)
        return c == PAIR_SHIFT && (v == 7 || v == 8) ? 0x9abc0000 : input & 0xffff0000u;
    return c == PAIR_FLAPS || c == PAIR_RECORD ? flap[v - 11] : input;
}

uint32_t STDCALL pair_script_observe(uint32_t id, uint32_t input)
{
    uint32_t index = pair_count, result = index ? 0x62u : 0x51u;
    controls_ecx = index ? 0xc299318du : 0xa157063bu;
    pair_observe(id, input, result, controls_ecx);
    return result;
}
void STDCALL pair_script_dispatch(uint32_t id, uint32_t value);
__asm__(".text\n\t.p2align 4\n"
        "_pair_script_dispatch@8:\n\t"
        "pushl 8(%esp)\n\t"
        "pushl 8(%esp)\n\t"
        "call _pair_script_observe@8\n\t"
        "movl _controls_ecx, %ecx\n\t"
        "ret $8\n");

static void pair_row(struct side *s, enum pair_case c, uint32_t v)
{
    uint8_t payload[] = { 0, (uint8_t)(0x40 | v), 0x89, 0, 0x89 };
    if (c == PAIR_WORD) {
        payload[0] = 0x20;
        payload[1] = 0x04;
        payload[2] = 0x56;
        payload[3] = 0x34;
    }
    uint32_t cursor = (uint32_t)(uintptr_t)payload, done = 0;
    uint32_t input = c == PAIR_DIRTY ? 0xbeef7b19u : c == PAIR_WORD ? 0x3456 : v;
    uint32_t want_count = c == PAIR_DISABLED ? 0 : c == PAIR_DIRTY ? 1 : 2;
    uint32_t k;
    const struct side *writer = pair_own_writer ? s : &retail;
    pair_setup(s, c);
    /* TF exceptions perturb CD's below-ESP alignment scratch at the SOUND
     * and DEMO import wrappers. Trace local paths only. */
    pair_trace = s == &retail && c != PAIR_SCRIPT && c != PAIR_WORD &&
                 c != PAIR_FLAPS && c != PAIR_RECORD && getenv("DEMO_PAIR_TRACE") != NULL;
    if (c == PAIR_DIRTY) {
        DIRECTED_CALL(pair_dispatch(pair_ids[v][0], input));
    } else {
        DIRECTED_CALL(s->link->parse((uint32_t)(uintptr_t)&cursor, cursor + sizeof payload, 1,
                                     (uint32_t)(uintptr_t)&done));
        check_directed("cursor", cursor - (uint32_t)(uintptr_t)payload, c == PAIR_WORD ? 4 : 2);
        check_directed("end", done, 0);
    }
    pair_trace = 0;
    check_directed("dispatch-count", pair_count, want_count);
    for (k = 0; k < pair_count; k++) {
        const struct pair_result *r = &pair_results[k];
        uint32_t reject = c == PAIR_CRASH && pair_ids[v][k] >= 0x10000;
        uint32_t first = c == PAIR_SCRIPT ? 0xa157063bu : expected_first(v, c, input);
        uint32_t arg = k && c != PAIR_WORD ? first : input;
        uint32_t id = c == PAIR_WORD ? 0x1009f + k : pair_ids[v][k];
        check_directed(k ? "second-id" : "first-id", r->id, id);
        check_directed(k ? "second-input" : "first-input", r->input, arg);
        if (c == PAIR_SCRIPT || c == PAIR_WORD) {
            check_directed("scripted-eax", r->eax, k ? 0x62u : 0x51u);
            check_directed("scripted-ecx", r->ecx, k ? 0xc299318du : 0xa157063bu);
        } else {
            check_directed("S_VALUE", r->value, arg);
            check_directed("S_KEYING", r->keying, reject);
            check_directed("eax", r->eax, reject ? pair_ids[v][k] : pair_kind[v][k]);
            if (!k || reject) check_directed("continuation", r->ecx, first);
            if (reject) {
                check_directed("rejected-flap", r->flap, 0x1000);
                check_directed("rejected-engine", r->engine, 0x1000);
                check_directed("rejected-elevator", r->axis[0], 0x100);
                check_directed("rejected-aileron", r->axis[1], 0x200);
                check_directed("rejected-rudder", r->axis[2], 0x300);
                check_directed("rejected-sound", r->sounds, 0);
            }
            if (k && v == 14) {
                check_directed("selection", r->selection, 2);
                check_directed("select-timer", r->select_timer, 3);
                check_directed("select-CL", r->ecx, (arg & 0xffffff00u) | 0xff);
            }
        }
        printf("%s %s %u %s call=%u id=%05x input=%08x eax=%08x ecx=%08x S_VALUE=%08x "
               "keying=%u select=%x/%u axes=%04x/%04x/%04x engine=%04x flap=%04x "
               "sounds=%u writes=%u fill=%03x global=%08x data=%08x bytes=",
               directed_vector, directed_case, v, s->name, k + 1, r->id, r->input, r->eax, r->ecx,
               r->value, r->keying, r->selection, r->select_timer, r->axis[0], r->axis[1], r->axis[2],
               r->engine, r->flap, r->sounds, r->writes, r->fill, r->global_digest, r->data_digest);
        for (uint32_t b = 0; b < r->fill && b < sizeof r->bytes; b++) printf("%02x", r->bytes[b]);
        printf(" flushed=");
        if (r->writes)
            for (uint32_t b = 0; b < sizeof r->flushed; b++) printf("%02x", r->flushed[b]);
        printf("\n");
    }
    for (k = 0; k < event_trace_count; k++) {
        const struct pair_event_observation *r = &event_trace[k];
        printf("flap-event %u %s index=%u which=%04x value=%04x caller=%u ecx-before=%08x ecx-after=%08x\n",
               v, s->name, k, r->which, r->value, r->caller == (uintptr_t)global,
               r->ecx_before, r->ecx_after);
        check_directed("flap-event-id", r->which, 0x13);
        check_directed("flap-event-caller", r->caller, (uint32_t)(uintptr_t)global);
        check_directed("flap-event-input", r->ecx_before, r->value);
        if (!pair_own_writer)
            check_directed("flap-event-return", r->ecx_after, r->ecx_before);
    }
    if (c == PAIR_RECORD && v >= 11) {
        check_directed("flap-write-count", directed_writes, 1);
        check_directed("flushed-flap-tag", (directed_flush[0x1fe] << 8) | directed_flush[0x1ff], 0x2017);
        check_directed("resumed-flap-word", *(uint16_t *)(writer->image + 0x2c4), 0x1357);
    }
    printf("%s %s %u %s calls=%u complete\n", directed_vector, directed_case, v, s->name, pair_count);
}

static uint32_t demo_pair(void)
{
    static const char *const cases[] = {
        "middle", "below", "above", "crash", "disabled", "shift", "flaps", "record-flush",
        "scripted", "dirty-direct", "word-scripted"
    };
    HMODULE m = LoadLibraryA("CONTROLS_retail.dll");
    uint8_t *link = m ? (uint8_t *)GetProcAddress(m, "Linkage") : NULL;
    struct pair_result reference[2];
    uint32_t c, v, variants = 0, differences = 0;

    pair_controls_image = m ? (uint8_t *)GetProcAddress(m, "ImportTable") : NULL;
    if (m != (HMODULE)(uintptr_t)0x20670000 || !pair_controls_image ||
        link != pair_controls_image + 0x78 || *(uint32_t *)link != 16)
        return 2;
    memcpy(pair_controls_pristine, pair_controls_image, sizeof pair_controls_pristine);
    pair_dispatch_target = *(void **)(link + 0x44);
    directed_vector = "demo-40-pair";
    pair_own_writer = getenv("DEMO_PAIR_OWN_WRITER") != NULL;
    if (getenv("DEMO_PAIR_TRACE")) AddVectoredExceptionHandler(1, pair_step_handler);
    SET_SLOT(sound, 0x24, pair_sound);
    for (c = 0; c < sizeof cases / sizeof *cases; c++) {
        directed_case = cases[c];
        SET_SLOT(controls, 0x44, c == PAIR_SCRIPT || c == PAIR_WORD ? pair_script_dispatch : pair_dispatch);
        for (v = 0; v < 16; v++) {
            uint32_t count, before = directed_bad;
            if (c == PAIR_WORD && v != 0) continue;
            if (c == PAIR_DIRTY && v != 0 && v != 1 && v != 6) continue;
            directed_variant = v;
            pair_row(&retail, c, v);
            count = pair_count;
            memcpy(reference, pair_results, sizeof reference);
            pair_row(&ours, c, v);
            if (count != pair_count || memcmp(reference, pair_results, sizeof reference)) {
                printf("%s %s %u pair transcript mismatch\n", directed_vector, directed_case, v);
                directed_bad++;
            }
            variants++;
            differences += directed_bad != before;
        }
    }
    printf("directed %s: %u variants, %u differ\n", directed_vector, variants, differences);
    return differences != 0;
}

/* demo-divides (Story 1.10b3): one frame of a recording through +0x20 for every way DEMO's divides
 * fault, and their neighbours in range.  The frame tag 0x80 adds 1000 ticks scaled by the replay speed
 * (0x640001 and above: none; 0x10000: one, dt 32; 0: 0x3e7ffff after the repair, dt 0x8000013f); the
 * newer key is the seeded one plus the row's differences.  The expected values are worked out from the
 * inputs with integer arithmetic, apart from either DLL and from divide.h. */
#define DV_NONE 0x5e417e1u              /* nothing stored: the seeded value stays */
static const struct dv_row {
    const char *name;
    uint32_t speed;                     /* GLOBAL +0x634 */
    uint32_t given;                     /* by the video: 1 the airspeed, 2 the vertical speed */
    uint32_t move[3], pitch;            /* newer key less older; move[1] is the height */
    uint32_t ticks, airspeed;           /* added to the key's time; entering the average */
    uint32_t climb, pitch_rate;         /* GLOBAL +0x2c8, +0x37c */
    struct { uint32_t rva, high, low, divisor; } fault[4];     /* retail's, in order */
} dv_rows[] = {
    { "ordinary", 0x64, 0, { 0x12c, 0x2000, 0x4b0 }, 0x123, 0x3e8, 0x205c, 0x4000, 0x246,
      { { 0, 0, 0, 0 } } },
    { "ordinary-back", 0x64, 0, { 0xfffffed4, 0xffffe000, 0x4b0 }, 0xff00, 0x3e8, 0x205c, 0xffffc000, 0xfe00,
      { { 0, 0, 0, 0 } } },
    { "ordinary-fast", 0xfa, 0, { 0xffffdcd8, 0xffffffb3, 0x11170 }, 0x8000, 0x18f, 0x2b2f8, 0xfffffe7f, 0x7e60,
      { { 0, 0, 0, 0 } } },
    { "short-interval", 0x10000, 0, { 0x5, 0xfffffffd, 0x9 }, 0x7fff, 0x1, 0x2800, 0xffffe800, 0xf800,
      { { 0, 0, 0, 0 } } },
    { "speed-0", 0x0, 0, { 0x1000, 0x0, 0x0 }, 0x100, 0x3e7ffff, 0x0, 0x0, 0x0,
      { { 0x2f2f, 0x0, 0x640000, 0x0 } } },
    { "zero-up-up", 0x640001, 0, { 0x12c, 0x2000, 0x4b0 }, 0x123, 0x0, DV_NONE, 0x7fffffff, 0xffff,
      { { 0x35d0, 0x0, 0x102e0000, 0x0 }, { 0x3637, 0x0, 0x20000000, 0x0 }, { 0x3651, 0x0, 0x1230000, 0x0 } } },
    { "zero-up-down", 0x640001, 0, { 0x12c, 0x2000, 0x4b0 }, 0xff00, 0x0, DV_NONE, 0x7fffffff, 0x1,
      { { 0x35d0, 0x0, 0x102e0000, 0x0 }, { 0x3637, 0x0, 0x20000000, 0x0 }, { 0x3651, 0xffffffff, 0xff000000, 0x0 } } },
    { "zero-down-up", 0x640001, 0, { 0x12c, 0xffffe000, 0x4b0 }, 0x123, 0x0, DV_NONE, 0x80000001, 0xffff,
      { { 0x35d0, 0x0, 0x102e0000, 0x0 }, { 0x3637, 0xffffffff, 0xe0000000, 0x0 }, { 0x3651, 0x0, 0x1230000, 0x0 } } },
    { "zero-down-down", 0x640001, 0, { 0x12c, 0xffffe000, 0x4b0 }, 0xff00, 0x0, DV_NONE, 0x80000001, 0x1,
      { { 0x35d0, 0x0, 0x102e0000, 0x0 }, { 0x3637, 0xffffffff, 0xe0000000, 0x0 }, { 0x3651, 0xffffffff, 0xff000000, 0x0 } } },
    { "airspeed-one-past", 0x10000, 0, { 0x400000, 0x0, 0x0 }, 0x0, 0x1, DV_NONE, 0x0, 0x0,
      { { 0x35d0, 0x20, 0x0, 0x20 } } },
    { "airspeed-unsigned", 0x0, 0, { 0x40000000, 0x0, 0x0 }, 0x0, 0x3e7ffff, 0x3fff, 0x0, 0x0,
      { { 0x2f2f, 0x0, 0x640000, 0x0 } } },
    { "root-carry", 0x0, 0, { 0x80000000, 0x80000000, 0x80000000 }, 0x0, 0x3e7ffff, 0xddb3, 0x10000, 0x0,
      { { 0x2f2f, 0x0, 0x640000, 0x0 } } },
    { "vspeed-one-past", 0x10000, 0, { 0x0, 0x100000, 0x0 }, 0x0, 0x1, DV_NONE, 0x7fffffff, 0x0,
      { { 0x3637, 0x10, 0x0, 0x20 } } },
    { "vspeed-large", 0x10000, 0, { 0x0, 0x40000000, 0x0 }, 0x0, 0x1, DV_NONE, 0x7fffffff, 0x0,
      { { 0x35d0, 0x2000, 0x0, 0x20 }, { 0x3637, 0x4000, 0x0, 0x20 } } },
    { "vspeed-large-down", 0x10000, 0, { 0x0, 0xc0000000, 0x0 }, 0x0, 0x1, DV_NONE, 0x80000001, 0x0,
      { { 0x35d0, 0x2000, 0x0, 0x20 }, { 0x3637, 0xffffc000, 0x0, 0x20 } } },
    { "vspeed-down-last", 0x10000, 0, { 0x0, 0xfff00000, 0x0 }, 0x0, 0x1, DV_NONE, 0x80000000, 0x0,
      { { 0, 0, 0, 0 } } },
    { "vspeed-down-one-past", 0x10000, 0, { 0x0, 0xffefffff, 0x0 }, 0x0, 0x1, DV_NONE, 0x80000001, 0x0,
      { { 0x3637, 0xffffffef, 0xffff0000, 0x20 } } },
    { "negative-dt-up", 0x0, 0, { 0x0, 0x40000000, 0x0 }, 0x8000, 0x3e7ffff, 0x3fff, 0xffff8000, 0x1,
      { { 0x2f2f, 0x0, 0x640000, 0x0 } } },
    { "negative-dt-down", 0x0, 0, { 0x0, 0xc0000000, 0x0 }, 0x7fff, 0x3e7ffff, 0x3fff, 0x8000, 0x0,
      { { 0x2f2f, 0x0, 0x640000, 0x0 } } },
    { "speed-given", 0x640001, 1, { 0x12c, 0x2000, 0x4b0 }, 0xff00, 0x0, DV_NONE, 0x7fffffff, 0x1,
      { { 0x3637, 0x0, 0x20000000, 0x0 }, { 0x3651, 0xffffffff, 0xff000000, 0x0 } } },
    { "vspeed-given", 0x640001, 2, { 0x12c, 0x2000, 0x4b0 }, 0xff00, 0x0, DV_NONE, DV_NONE, DV_NONE,
      { { 0x35d0, 0x0, 0x102e0000, 0x0 } } },
};
#define DV_ROWS (sizeof dv_rows / sizeof *dv_rows)

/* +0x20 with the dword at [ebp+0xfc] of derive_speeds' frame, which the host's filter reads for the
 * divisor's sign, planted: [esp+0xc8] here, before the arguments. */
void STDCALL dv_parse(void *fn, uint32_t *cursor, uint32_t end, uint32_t *done, uint32_t planted);
__asm__(".text\n\t.p2align 4\n"
        "_dv_parse@20:\n\t"
        "pushl %ebp\n\t"
        "movl %esp, %ebp\n\t"
        "subl $0x100, %esp\n\t"
        "movl 24(%ebp), %eax\n\t"
        "movl %eax, 0xc8(%esp)\n\t"
        "pushl 20(%ebp)\n\t"
        "pushl $0\n\t"
        "pushl 16(%ebp)\n\t"
        "pushl 12(%ebp)\n\t"
        "call *8(%ebp)\n\t"
        "leave\n\t"
        "ret $20\n");

static void dv_run(struct side *s, const struct dv_row *t, uint32_t planted)
{
    static const uint32_t old[3] = { 0x11111111u, 0xfffffff0u, 0x7fffff00u };
    static uint8_t payload[24];
    uint32_t cursor = (uint32_t)(uintptr_t)payload, done = 7, n = 0, k;
    uint32_t sum = 1000, speed = DV_NONE;

    directed_reset(s);
    DG32(0x74c) = 1;
    DG32(0x634) = t->speed;
    DG32(0x2b8) = DG32(0x2bc) = DG32(0x2c8) = DV_NONE;
    DG16(0x37c) = (uint16_t)DV_NONE;
    DD32(0x2a4) = t->given & 1;
    DD32(0x2a8) = t->given >> 1;
    DD32(0x2b4) = 0;                    /* short keys, none pending or replacing the older too */
    cur->image[0x63a] = cur->image[0x63b] = 0;
    DD32(0x550) = 5000;
    memcpy(cur->image + 0x554, old, sizeof old);
    *(uint16_t *)(cur->image + 0x564) = 0xff80;
    DD32(0x5f0) = 4;                    /* the average: the next slot is 8, holding 300 of 1000 */
    DD32(0x5f4) = sum;
    DD32(0x600) = 300;
    payload[n++] = 0x80;
    payload[n++] = 0x82;
    for (k = 0; k < 3; k++)
        put32le(payload, &n, old[k] + t->move[k]);
    put16le(payload, &n, 0);
    put16le(payload, &n, 0);
    put16le(payload, &n, (uint16_t)(0xff80 + t->pitch));
    payload[n] = 0x80;                  /* the next frame, not taken */

    dv_nseen = 0;
    dv_on = 1;
    DIRECTED_CALL(dv_parse((void *)s->link->parse, &cursor, cursor + n + 1, &done, planted));
    dv_on = 0;
    put("cursor %#x end %u", cursor - (uint32_t)(uintptr_t)payload, done);
    put_state();

    check_directed("end", done, 0);
    check_directed("cursor", cursor - (uint32_t)(uintptr_t)payload, n);
    check_directed("old-time", DD32(0x568), 5000);
    check_directed("time", DD32(0x550), 5000 + t->ticks);
    if (t->airspeed != DV_NONE) {
        sum += t->airspeed - 300;
        speed = sum / 5;
    }
    check_directed("average-slot", DD32(0x5f0), t->airspeed != DV_NONE ? 8 : 4);
    check_directed("average-entry", DD32(0x600), t->airspeed != DV_NONE ? t->airspeed : 300);
    check_directed("average-sum", DD32(0x5f4), sum);
    check_directed("airspeed", DG32(0x2b8), speed);
    check_directed("airspeed-2", DG32(0x2bc), speed);
    check_directed("vertical-speed", DG32(0x2c8), t->climb);
    check_directed("pitch-rate", DG16(0x37c), (uint16_t)t->pitch_rate);
    if (s == &retail) {
        for (k = 0; k < 4 && t->fault[k].rva != 0; k++) {
            struct dv_fault f = k < dv_nseen ? dv_seen[k] : (struct dv_fault){ 0, 0, 0, 0, 0 };

            check_fixture("fault-site", f.rva, t->fault[k].rva);
            check_fixture("fault-edx", f.high, t->fault[k].high);
            check_fixture("fault-eax", f.low, t->fault[k].low);
            check_fixture("fault-divisor", f.divisor, t->fault[k].divisor);
            if (t->fault[k].rva != 0x2f2f)
                check_fixture("fault-ebp+fc", f.above, planted);
        }
        check_fixture("faults", dv_nseen, k);
    }
}

static uint32_t demo_divides(void)
{
    static const uint32_t planted[2] = { 0x12345678u, 0x87654321u };
    uint32_t p, k, differences = 0;

    directed_vector = "demo-divides";
    for (p = 0; p < 2; p++) {
        memset(disp8_seen, 0, sizeof disp8_seen);
        for (k = 0; k < DV_ROWS; k++) {
            directed_case = dv_rows[k].name;
            directed_variant = p;
            uint32_t bad = directed_bad;

            dv_run(&retail, &dv_rows[k], planted[p]);
            dv_run(&ours, &dv_rows[k], planted[p]);
            /* a row differs when the two sides do; sides that agree on an unexpected value mean a wrong row, and so
             * does retail missing one whether or not the sides differ (directed_retail_bad) */
            if (retail.length != ours.length || memcmp(retail.transcript, ours.transcript, retail.length) != 0) {
                printf("%s %s %u state mismatch\n", directed_vector, directed_case, p);
                differences++;
            } else if (directed_bad != bad) {
                check_fixture("expected values", directed_bad - bad, 0);
            }
        }
        /* where the planted dword is negative and the divisor is not, the filter alone is wrong for
         * either sign of the dividend; elsewhere it is right */
        cur = &retail;
        directed_case = "disp8";
        for (k = 0; k < 2; k++) {
            printf("%s planted=%08x site=%s disagree=%lu/%lu agree=%lu\n", directed_vector, planted[p],
                   k ? "3651" : "3637", disp8_seen[k][0], disp8_seen[k][1], disp8_seen[k][2]);
            check_fixture("disagree-positive", disp8_seen[k][0] != 0, p);
            check_fixture("disagree-negative", disp8_seen[k][1] != 0, p);
            check_fixture("agree", disp8_seen[k][2] != 0, !p);
        }
    }
    printf("directed %s: %u calls, %u differ\n", directed_vector, (uint32_t)(2 * DV_ROWS), differences);
    return differences != 0;
}

static int demo_directed(const char *name)
{
    int status;

    if (strcmp(name, "demo-40-pair") == 0) status = (int)demo_pair();
    else if (strcmp(name, "demo-event-context") == 0) status = (int)event_context();
    else if (strcmp(name, "demo-divides") == 0) status = (int)demo_divides();
    else {
        fprintf(stderr, "unknown DEMO_DV %s\n", name);
        return 2;
    }
    if (directed_fixture + directed_retail_bad != 0) {
        printf("NO VERDICT: %u fixture failures, %u values of retail's not as expected\n",
               directed_fixture, directed_retail_bad);
        return 2;
    }
    return status;
}
