/* Primitive pixel comparison. Includes the entire 64 KB canvas and padding,
 * nonlinear row tables, negative pitch, and recoverable retail faults. */
#define CANVAS_SIZE 0x10000u
static uint8_t *canvas;
static uint8_t span_map[256], text_bytes[64];
static uint32_t surface[5], row_storage[160];
static const uint8_t *text_pointer;
static uint32_t draw_fault_code, draw_fault_address, draw_fault_access;
static volatile uint32_t draw_active;
static uint32_t draw_faults, draw_div_repairs, draw_calls[42];
enum { SOFTWARE_LINKAGE_SLOTS = 0xc0 / 4 };
static int software_contract_active;
static uint32_t software_calls[2][SOFTWARE_LINKAGE_SLOTS];
uint32_t draw_recover_sp, draw_entry_function;
uint32_t draw_entry_flags, draw_return_sp, draw_entry_sp;
uint32_t draw_entry_ecx = 0xc0c0c0c0;
uint32_t draw_registers[7];
static uint32_t register_states[STATE_CAPACITY][7];
static uint32_t draw_ecx_pointer;
void draw_resume(void);
uint32_t invoke_draw(uint32_t function, const uint32_t *arguments, uint32_t count, uint32_t entry_eax);
__asm__(".text\n_invoke_draw:\n\tpushl %ebp\n\tmovl %esp,%ebp\n\t"
        "pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\t"
        "movl %esp,_draw_recover_sp\n\tmovl 8(%ebp),%eax\n\t"
        "movl %eax,_draw_entry_function\n\tmovl 12(%ebp),%esi\n\t"
        "movl 16(%ebp),%ecx\n\ttestl %ecx,%ecx\n\tjz 2f\n"
        "1:\n\tpushl -4(%esi,%ecx,4)\n\tloop 1b\n"
        "2:\n\tleal -4(%esp),%eax\n\tmovl %eax,_draw_entry_sp\n\tpushfl\n\tcmpl $0,_draw_entry_flags\n\tje 3f\n\t"
        "movl _draw_entry_flags,%eax\n\tmovl %eax,(%esp)\n"
        "3:\n\tpopfl\n\tmovl 20(%ebp),%eax\n\t"
        "movl $0xb0b0b0b0,%ebx\n\tmovl _draw_entry_ecx,%ecx\n\t"
        "movl $0xd0d0d0d0,%edx\n\tmovl $0xe0e0e0e0,%esi\n\t"
        "movl $0xf0f0f0f0,%edi\n\tmovl $0xbebebebe,%ebp\n\t"
        "call *_draw_entry_function\n"
        ".globl _draw_resume\n_draw_resume:\n\t"
        "movl %eax,_draw_registers\n\tmovl %ebx,_draw_registers+4\n\t"
        "movl %ecx,_draw_registers+8\n\tmovl %edx,_draw_registers+12\n\t"
        "movl %esi,_draw_registers+16\n\tmovl %edi,_draw_registers+20\n\t"
        "movl %ebp,_draw_registers+24\n\tpushfl\n\tpopl _returned_flags\n\t"
        "movl %esp,_draw_return_sp\n\tcmpl $0,_draw_entry_flags\n\tje 4f\n\t"
        "movl _draw_recover_sp,%esp\n"
        "4:\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\tpopl %ebp\n\tret\n");

static LONG WINAPI draw_exception(EXCEPTION_POINTERS *exception)
{
    if (!draw_active) return EXCEPTION_CONTINUE_SEARCH;
    if (exception->ExceptionRecord->ExceptionCode == EXCEPTION_INT_DIVIDE_BY_ZERO ||
        exception->ExceptionRecord->ExceptionCode == EXCEPTION_INT_OVERFLOW) {
        CONTEXT *context = exception->ContextRecord;
        const uint8_t *instruction = (const uint8_t *)(uintptr_t)context->Eip;
        if (context->Eip == 0x20761b6c ||
            context->Eip == 0x20761c31 ||
            context->Eip == 0x20761e39 ||
            context->Eip == 0x20762fda ||
            context->Eip == 0x207642ac ||
            context->Eip == 0x2076515d ||
            context->Eip == 0x20769581 ||
            context->Eip == 0x20769646 ||
            context->Eip == 0x2076984e ||
            context->Eip == 0x2076a9ef ||
            context->Eip == 0x2076bcc1 ||
            context->Eip == 0x2076cb72 ||
            context->Eip == 0x2075e6b2 ||
            context->Eip == 0x2075e75a ||
            context->Eip == 0x2075e91c ||
            context->Eip == 0x2075f622 ||
            context->Eip == 0x20760459 ||
            context->Eip == 0x20760f7f ||
            context->Eip == 0x207660c9 ||
            context->Eip == 0x20766171 ||
            context->Eip == 0x20766333 ||
            context->Eip == 0x20767039 ||
            context->Eip == 0x20767e70 ||
            context->Eip == 0x20768996 ||
            context->Eip == 0x2074e510 ||
            context->Eip == 0x2074e5d5 ||
            context->Eip == 0x2074e7dd ||
            context->Eip == 0x207500ae ||
            context->Eip == 0x20751ce1 ||
            context->Eip == 0x20752eb2 ||
            context->Eip == 0x20758961 ||
            context->Eip == 0x20758a26 ||
            context->Eip == 0x20758c2e ||
            context->Eip == 0x2075a4ff ||
            context->Eip == 0x2075c132 ||
            context->Eip == 0x2075d303 ||
            context->Eip == 0x20749e08 ||
            context->Eip == 0x20749eb0 ||
            context->Eip == 0x2074a072 ||
            context->Eip == 0x2074b2c7 ||
            context->Eip == 0x2074c87e ||
            context->Eip == 0x2074d5d3 ||
            context->Eip == 0x2075425f ||
            context->Eip == 0x20754307 ||
            context->Eip == 0x207544c9 ||
            context->Eip == 0x2075571d ||
            context->Eip == 0x20756cd3 ||
            context->Eip == 0x20757a27 ||
            context->Eip == 0x2073c481 || context->Eip == 0x2073c537 ||
            context->Eip == 0x2073c6eb || context->Eip == 0x2073d667 ||
            context->Eip == 0x2073f7ee || context->Eip == 0x2073f8a4 ||
            context->Eip == 0x2073fa58 || context->Eip == 0x207409d4 ||
            context->Eip == 0x20735323 || context->Eip == 0x207353d9 ||
            context->Eip == 0x2073558d || context->Eip == 0x20736861 ||
            context->Eip == 0x20738c80 || context->Eip == 0x20738d36 ||
            context->Eip == 0x20738eea || context->Eip == 0x2073a1be ||
            context->Eip == 0x2073aefa || context->Eip == 0x2073af90 ||
            context->Eip == 0x2073b0fb || context->Eip == 0x2073bbed ||
            context->Eip == 0x2073e269 || context->Eip == 0x2073e2ff ||
            context->Eip == 0x2073e46a || context->Eip == 0x2073ef5c ||
            context->Eip == 0x20784d97 || context->Eip == 0x20784dc8 || context->Eip == 0x20784df9 ||
            context->Eip == 0x207415d8 ||
            context->Eip == 0x20741680 ||
            context->Eip == 0x20741812 ||
            context->Eip == 0x20742733 ||
            context->Eip == 0x207459f7 ||
            context->Eip == 0x20745a9f ||
            context->Eip == 0x20745c31 ||
            context->Eip == 0x20746b51 ||
            context->Eip == 0x20743226 ||
            context->Eip == 0x207432eb ||
            context->Eip == 0x207434c3 ||
            context->Eip == 0x20744a8a ||
            context->Eip == 0x20747641 ||
            context->Eip == 0x20747706 ||
            context->Eip == 0x207478de ||
            context->Eip == 0x20748ea5 ||
            context->Eip == 0x2076dae0 ||
            context->Eip == 0x2076db88 ||
            context->Eip == 0x2076dd69 ||
            context->Eip == 0x2076f2ba ||
            context->Eip == 0x20770b6d ||
            context->Eip == 0x20771afe ||
            context->Eip == 0x20779449 ||
            context->Eip == 0x207794f1 ||
            context->Eip == 0x207796d2 ||
            context->Eip == 0x2077ac22 ||
            context->Eip == 0x2077c4d4 ||
            context->Eip == 0x2077d464 ||
            context->Eip == 0x20772c77 ||
            context->Eip == 0x20772d3c ||
            context->Eip == 0x20772f63 ||
            context->Eip == 0x20774b2d ||
            context->Eip == 0x20776a59 ||
            context->Eip == 0x20777e63 ||
            context->Eip == 0x2077e5da ||
            context->Eip == 0x2077e69f ||
            context->Eip == 0x2077e8c6 ||
            context->Eip == 0x20780490 ||
            context->Eip == 0x207823bc ||
            context->Eip == 0x207837c6 ||
            context->Eip == 0x20733c3a || context->Eip == 0x20733cd0 ||
            context->Eip == 0x20733e3b || context->Eip == 0x20734a66 ||
            context->Eip == 0x2073759b || context->Eip == 0x20737631 ||
            context->Eip == 0x2073779c || context->Eip == 0x207383c6 ||
            context->Eip == 0x20733426 || context->Eip == 0x20733457 ||
            context->Eip == 0x20733488 || context->Eip == 0x207334b9 ||
            context->Eip == 0x2073374c || context->Eip == 0x2073377d ||
            context->Eip == 0x207337ae || context->Eip == 0x207337df ||
            context->Eip == 0x20732aea || context->Eip == 0x20732af6 ||
            context->Eip == 0x20787a98 || context->Eip == 0x20787aa4 || context->Eip == 0x207853b7 || context->Eip == 0x207853c3 || context->Eip == 0x207886ec || context->Eip == 0x207886f8) {
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)context->Ebx < 0);
            CHECK(instruction[0] == 0xf7 && instruction[1] == 0xfb);
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu;
            context->Eip += 2;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        {
            static const uint32_t affine_divides[] = {
                0x20761d75, 0x20761d8f, 0x20761da9, 0x207625ce, 0x207625e1, 0x207625f6,
                0x20762f16, 0x20762f30, 0x20762f4a, 0x2076376f, 0x20763782, 0x20763797,
                0x207641e8, 0x20764202, 0x2076421c, 0x20764751, 0x20764764, 0x20764779,
                0x20765099, 0x207650b3, 0x207650cd, 0x20765602, 0x20765615, 0x2076562a,
                0x2076978a, 0x207697a4, 0x207697be, 0x20769fe3, 0x20769ff6, 0x2076a00b,
                0x2076a92b, 0x2076a945, 0x2076a95f, 0x2076b184, 0x2076b197, 0x2076b1ac,
                0x2076bbfd, 0x2076bc17, 0x2076bc31, 0x2076c166, 0x2076c179, 0x2076c18e,
                0x2076caae, 0x2076cac8, 0x2076cae2, 0x2076d017, 0x2076d02a, 0x2076d03f,

                0x2075e862, 0x2075e87c, 0x2075e896, 0x2075ee55, 0x2075ee68, 0x2075f568,
                0x2075f582, 0x2075f59c, 0x2075fb5b, 0x2075fb6e, 0x2076039f, 0x207603b9,
                0x207603d3, 0x207607b2, 0x207607c5, 0x20760ec5, 0x20760edf, 0x20760ef9,
                0x207612d8, 0x207612eb, 0x20766279, 0x20766293, 0x207662ad, 0x2076686c,
                0x2076687f, 0x20766f7f, 0x20766f99, 0x20766fb3, 0x20767572, 0x20767585,
                0x20767db6, 0x20767dd0, 0x20767dea, 0x207681c9, 0x207681dc, 0x207688dc,
                0x207688f6, 0x20768910, 0x20768cef, 0x20768d02,

                0x2074e719, 0x2074e733, 0x2074e74d, 0x2074f7a2, 0x2074f7b5, 0x2074f7ca,
                0x2074ffea, 0x20750004, 0x2075001e, 0x207512a4, 0x207512b7, 0x207512cc,
                0x20751c1d, 0x20751c37, 0x20751c51, 0x207525a6, 0x207525b9, 0x207525ce,
                0x20752dee, 0x20752e08, 0x20752e22, 0x20753898, 0x207538ab, 0x207538c0,
                0x20758b6a, 0x20758b84, 0x20758b9e, 0x20759bf3, 0x20759c06, 0x20759c1b,
                0x2075a43b, 0x2075a455, 0x2075a46f, 0x2075b6f5, 0x2075b708, 0x2075b71d,
                0x2075c06e, 0x2075c088, 0x2075c0a2, 0x2075c9f7, 0x2075ca0a, 0x2075ca1f,
                0x2075d23f, 0x2075d259, 0x2075d273, 0x2075dce9, 0x2075dcfc, 0x2075dd11,

                0x20749fb8, 0x20749fd2, 0x20749fec, 0x2074abfa, 0x2074ac0d, 0x2074b20d,
                0x2074b227, 0x2074b241, 0x2074c080, 0x2074c093, 0x2074c7c4, 0x2074c7de,
                0x2074c7f8, 0x2074cf06, 0x2074cf19, 0x2074d519, 0x2074d533, 0x2074d54d,
                0x2074dd7c, 0x2074dd8f, 0x2075440f, 0x20754429, 0x20754443, 0x20755050,
                0x20755063, 0x20755663, 0x2075567d, 0x20755697, 0x207564d5, 0x207564e8,
                0x20756c19, 0x20756c33, 0x20756c4d, 0x2075735a, 0x2075736d, 0x2075796d,
                0x20757987, 0x207579a1, 0x207581cf, 0x207581e2,

                0x2073c627, 0x2073c641, 0x2073c65b, 0x2073ce72, 0x2073ce85, 0x2073ce9a,
                0x2073d5a3, 0x2073d5bd, 0x2073d5d7, 0x2073dace, 0x2073dae1, 0x2073daf6,
                0x2073f994, 0x2073f9ae, 0x2073f9c8, 0x207401df, 0x207401f2, 0x20740207,
                0x20740910, 0x2074092a, 0x20740944, 0x20740e3b, 0x20740e4e, 0x20740e63,
                0x207354c9, 0x207354e3, 0x207354fd, 0x20736164, 0x20736177, 0x2073618c,
                0x2073679d, 0x207367b7, 0x207367d1, 0x20736ef8, 0x20736f0b, 0x20736f20,
                0x20738e26, 0x20738e40, 0x20738e5a, 0x20739ac1, 0x20739ad4, 0x20739ae9,
                0x2073a0fa, 0x2073a114, 0x2073a12e, 0x2073a855, 0x2073a868, 0x2073a87d,
                0x2073b041, 0x2073b05b, 0x2073b075, 0x2073b626, 0x2073b639,
                0x2073bb33, 0x2073bb4d, 0x2073bb67, 0x2073bf08, 0x2073bf1b,
                0x2073e3b0, 0x2073e3ca, 0x2073e3e4, 0x2073e995, 0x2073e9a8,
                0x2073eea2, 0x2073eebc, 0x2073eed6, 0x2073f277, 0x2073f28a,
                0x20741758,
                0x20741772,
                0x2074178c,
                0x20742150,
                0x20742163,
                0x20742679,
                0x20742693,
                0x207426ad,
                0x20742c91,
                0x20742ca4,
                0x20745b77,
                0x20745b91,
                0x20745bab,
                0x2074656e,
                0x20746581,
                0x20746a97,
                0x20746ab1,
                0x20746acb,
                0x207470ae,
                0x207470c1,
                0x207433ff,
                0x20743419,
                0x20743433,
                0x20744279,
                0x2074428c,
                0x207442c6,
                0x207449c6,
                0x207449e0,
                0x207449fa,
                0x20745240,
                0x20745253,
                0x2074528d,
                0x2074781a,
                0x20747834,
                0x2074784e,
                0x20748694,
                0x207486a7,
                0x207486e1,
                0x20748de1,
                0x20748dfb,
                0x20748e15,
                0x2074965b,
                0x2074966e,
                0x207496a8,
                0x2076dcaf,
                0x2076dcc9,
                0x2076dce3,
                0x2076ead3,
                0x2076eae6,
                0x2076f200,
                0x2076f21a,
                0x2076f234,
                0x20770255,
                0x20770268,
                0x20770ab3,
                0x20770acd,
                0x20770ae7,
                0x20771317,
                0x2077132a,
                0x20771a44,
                0x20771a5e,
                0x20771a78,
                0x207723c9,
                0x207723dc,
                0x20779618,
                0x20779632,
                0x2077964c,
                0x2077a43b,
                0x2077a44e,
                0x2077ab68,
                0x2077ab82,
                0x2077ab9c,
                0x2077bbbc,
                0x2077bbcf,
                0x2077c41a,
                0x2077c434,
                0x2077c44e,
                0x2077cc7d,
                0x2077cc90,
                0x2077d3aa,
                0x2077d3c4,
                0x2077d3de,
                0x2077dd2e,
                0x2077dd41,
                0x20772e9f,
                0x20772eb9,
                0x20772ed3,
                0x20774107,
                0x2077411a,
                0x20774154,
                0x20774a69,
                0x20774a83,
                0x20774a9d,
                0x20775f02,
                0x20775f15,
                0x20775f4f,
                0x20776995,
                0x207769af,
                0x207769c9,
                0x2077743d,
                0x20777450,
                0x2077748a,
                0x20777d9f,
                0x20777db9,
                0x20777dd3,
                0x20778968,
                0x2077897b,
                0x207789b5,
                0x2077e802,
                0x2077e81c,
                0x2077e836,
                0x2077fa6a,
                0x2077fa7d,
                0x2077fab7,
                0x207803cc,
                0x207803e6,
                0x20780400,
                0x20781865,
                0x20781878,
                0x207818b2,
                0x207822f8,
                0x20782312,
                0x2078232c,
                0x20782da0,
                0x20782db3,
                0x20782ded,
                0x20783702,
                0x2078371c,
                0x20783736,
                0x207842cb,
                0x207842de,
                0x20784318,
                0x20733d81, 0x20733d9b, 0x20733db5, 0x20734597, 0x207345aa,
                0x207349ac, 0x207349c6, 0x207349e0, 0x20734ea2, 0x20734eb5,
                0x207376e2, 0x207376fc, 0x20737716, 0x20737ef7, 0x20737f0a,
                0x2073830c, 0x20738326, 0x20738340, 0x20738801, 0x20738814,
                0x20785970, 0x20785985, 0x20785b5a, 0x20785b6f,
                0x20785dcf, 0x20785de4, 0x20786005, 0x2078601a,
                0x207862b5, 0x207862ca, 0x20786559, 0x2078656e,
                0x2078690f, 0x20786924, 0x20786fa3, 0x20786fb8, 0x20785679, 0x20788d62, 0x20788d80, 0x20788d95
            };
            uint32_t index;
            for (index = 0; index < sizeof affine_divides / sizeof affine_divides[0]; index++)
                if (context->Eip == affine_divides[index]) {
                    int negative = ((int32_t)context->Edx < 0) != ((int32_t)context->Ebp < 0);
                    CHECK(instruction[0] == 0xf7 && instruction[1] == 0xfd);
                    context->Eax = negative ? 0x80000001u : 0x7fffffffu;
                    context->Edx = 0x7fffffffu;
                    context->Eip += 2;
                    draw_div_repairs++;
                    return EXCEPTION_CONTINUE_EXECUTION;
                }
        }
        if (context->Eip == 0x2078b052 || context->Eip == 0x2078b079) {
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)context->Esi < 0);
            CHECK(instruction[0] == 0xf7 && instruction[1] == 0xfe);
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu;
            context->Eip += 2;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x20733161 || context->Eip == 0x20733171 ||
            context->Eip == 0x2073317f || context->Eip == 0x207332a2) {
            CHECK(instruction[0] == 0xf7 && instruction[1] == 0xf3);
            context->Eax = context->Edx = 0xffffffffu;
            context->Eip += 2;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x2078d1ce || context->Eip == 0x2078d1f2) {
            uint32_t denominator = context->Eip == 0x2078d1ce ? context->Ebx : *(uint32_t *)(uintptr_t)(context->Ebp + 0x10);
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)denominator < 0);
            CHECK(instruction[0] == 0xf7 && (instruction[1] == 0xfb || (instruction[1] == 0x7d && instruction[2] == 0x10)));
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu;
            context->Eip += instruction[1] == 0xfb ? 2 : 3;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x2078de2d || context->Eip == 0x2078de51) {
            uint32_t denominator = context->Eip == 0x2078de2d ? context->Edi : *(uint32_t *)(uintptr_t)(context->Ebp + 0x14);
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)denominator < 0);
            CHECK(instruction[0] == 0xf7 && (instruction[1] == 0xff || (instruction[1] == 0x7d && instruction[2] == 0x14)));
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu;
            context->Eip += instruction[1] == 0xff ? 2 : 3;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x2078d55a || context->Eip == 0x2078d57e) {
            uint32_t denominator = context->Eip == 0x2078d55a ? context->Edi : *(uint32_t *)(uintptr_t)(context->Ebp + 0x08);
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)denominator < 0);
            CHECK(instruction[0] == 0xf7 && (instruction[1] == 0xff || (instruction[1] == 0x7d && instruction[2] == 0x08)));
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu;
            context->Eip += instruction[1] == 0xff ? 2 : 3;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x2078d638 || context->Eip == 0x2078d65c) {
            uint32_t denominator = context->Eip == 0x2078d638 ? context->Edi : *(uint32_t *)(uintptr_t)(context->Ebp + 0x14);
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)denominator < 0);
            CHECK(instruction[0] == 0xf7 && (instruction[1] == 0xff || (instruction[1] == 0x7d && instruction[2] == 0x14)));
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu;
            context->Eip += instruction[1] == 0xff ? 2 : 3;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x2078d747 || context->Eip == 0x2078d76b) {
            uint32_t denominator = context->Eip == 0x2078d747 ? context->Esi : *(uint32_t *)(uintptr_t)(context->Ebp + 0x08);
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)denominator < 0);
            CHECK(instruction[0] == 0xf7 && (instruction[1] == 0xfe || (instruction[1] == 0x7d && instruction[2] == 0x08)));
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu;
            context->Eip += instruction[1] == 0xfe ? 2 : 3;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x20784fc8 || context->Eip == 0x20784fee || context->Eip == 0x20785150) {
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)context->Ebx < 0);
            CHECK(instruction[0] == 0xf7 && instruction[1] == 0xfb);
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu; context->Eip += 2; draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x20785229) {
            CHECK(instruction[0] == 0xf7 && instruction[1] == 0xb6);
            context->Eax = context->Edx = 0xffffffffu;
            context->Eip += 6; draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x2078d999 || context->Eip == 0x2078d9bd) {
            uint32_t denominator = context->Eip == 0x2078d999 ? context->Edi : *(uint32_t *)(uintptr_t)(context->Ebp + 0x1c);
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)denominator < 0);
            CHECK(instruction[0] == 0xf7 && (instruction[1] == 0xff || (instruction[1] == 0x7d && instruction[2] == 0x1c)));
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu;
            context->Eip += instruction[1] == 0xff ? 2 : 3;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x2078dbec || context->Eip == 0x2078dc10) {
            uint32_t denominator = context->Eip == 0x2078dbec ? context->Ecx : *(uint32_t *)(uintptr_t)(context->Ebp + 0x1c);
            int negative = ((int32_t)context->Edx < 0) != ((int32_t)denominator < 0);
            CHECK(instruction[0] == 0xf7 && (instruction[1] == 0xf9 || (instruction[1] == 0x7d && instruction[2] == 0x1c)));
            context->Eax = negative ? 0x80000001u : 0x7fffffffu;
            context->Edx = 0x7fffffffu;
            context->Eip += instruction[1] == 0xf9 ? 2 : 3;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x207880da || context->Eip == 0x207880f3) {
            CHECK(instruction[0] == 0x66 && instruction[1] == 0xf7 && instruction[2] == 0xf1);
            context->Eax |= 0xffff;
            context->Edx |= 0xffff;
            context->Eip += 3;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (context->Eip == 0x20788057 || context->Eip == 0x2078806d) {
            CHECK(instruction[0] == 0xf7 && instruction[1] == 0xf1);
            context->Eax = context->Edx = 0xffffffffu;
            context->Eip += 2;
            draw_div_repairs++;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    draw_fault_code = exception->ExceptionRecord->ExceptionCode;
    draw_fault_access = 0;
    draw_fault_address = 0;
    if (draw_fault_code == EXCEPTION_ACCESS_VIOLATION) {
        draw_fault_access = (uint32_t)exception->ExceptionRecord->ExceptionInformation[0];
        draw_fault_address = (uint32_t)exception->ExceptionRecord->ExceptionInformation[1];
    }
    exception->ContextRecord->Esp = draw_recover_sp;
    exception->ContextRecord->Eip = ADDRESS(draw_resume);
    exception->ContextRecord->Eax = 0;
    draw_active = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void software_expect_slot(const char *check, uint32_t slot, uint32_t actual, uint32_t expected)
{
    char label[64];
    if (actual == expected) return;
    snprintf(label, sizeof label, "Linkage +0x%02x %s", slot, check);
    scalar_expect(label, actual, expected);
}

static uint32_t drawing_seeded(uint32_t slot, const uint32_t *arguments, uint32_t count, uint32_t seed)
{
    uint32_t result, reg;
    int clean_flush = slot == 0x18 && !HALF(images[side], 0x36c0);
    draw_fault_code = draw_fault_address = draw_fault_access = 0;
    touched = canvas;
    check_carry = 0;
    draw_active = 1;
    {
        /* eax: a seed of the fixture's own is given; the linkage, this side's own address, goes straight. */
        const uint32_t target = WORD(images[side], 0x38 + slot);
        const int straight = seed == linkage_address();
        const uint32_t thunk = straight ? target : hg2d_thunk(slot, target);
        if (!straight) regs_give(REGS_EAX, seed);              /* the fixtures check a kept eax against it */
        if (!straight && (software_contract_active)) regs_give(REGS_EDX, 0xd0d0d0d0);
        if (!straight && (software_contract_active || draw_entry_ecx != 0xc0c0c0c0)) regs_give(REGS_ECX, draw_entry_ecx);
        regs_mark((const void *)&draw_active);                        /* a fault leaves by _draw_resume */
        result = invoke_draw(thunk, arguments, count, seed);
        regs_recover((const void *)&draw_active);
    }
    draw_active = 0;
    if (software_contract_active) {
        software_expect_slot("fault", slot, draw_fault_code, 0);
        software_calls[side][slot / 4]++;
    }
    if (slot == 0xa4) {
        uint16_t control, status;
        __asm__ volatile("fnstcw %0; fnstsw %1" : "=m"(control), "=m"(status));
        event(control); event(status & 0x3f);
    }
    if (slot == 0x20 && draw_entry_flags) {
        const uint32_t status_mask = 0x8d5;
        scalar_expect("software no-op fault", draw_fault_code, 0);
        scalar_expect("software no-op status flags", returned_flags & status_mask, draw_entry_flags & status_mask);
        scalar_expect("software no-op stack cleanup", draw_return_sp, draw_recover_sp);
    }
    event(draw_fault_code); event(draw_fault_access); event(draw_fault_address);
    if (!draw_fault_code) {
        if (slot == 0x18) scalar_counts[clean_flush ? FLUSH_CLEAN : FLUSH_DIRTY][side]++;
        if (slot == 0xa4) {
            if (arguments[1] != 6 || arguments[2] != 100)
                scalar_counts[FAN_REJECTED][side]++;
            else if (GLOBAL_HALF(0xcb6) && !GLOBAL_HALF(0xca0) && (int32_t)(arguments[4] - 1) > 1)
                scalar_counts[FAN_ACCEPTED][side]++;
        }
        if (side == 0)
            memcpy(register_states[step], draw_registers, sizeof draw_registers);
        else for (reg = 0; reg < 7; reg++) {
            /* MAIN discards a clean flush's result. */
            if (clean_flush && reg == 0) continue;
            /* These entries expose unspecified caller-saved leftovers. */
            if ((slot == 0x18 || slot == 0x24 || slot == 0x28 || slot == 0xa4) && (reg == 2 || reg == 3)) continue;
            uint32_t expected = register_states[step][reg], actual = draw_registers[reg];
            if (draw_ecx_pointer && reg == 2) {
                expected -= ADDRESS(images[0]); actual -= ADDRESS(images[1]);
            }
            if (expected != actual) {
                printf("drawing scenario %u step %u slot %x differs: register %u %08x/%08x\n",
                       scenario, step, slot, reg, expected, actual);
                exit(1);
            }
        }
    }
    compare(clean_flush ? 0 : result);
    if (slot >= 0x18) draw_calls[(slot - 0x18) / 4]++;
    if (draw_fault_code) draw_faults++;
    return result;
}

static uint32_t drawing_arguments(uint32_t slot, const uint32_t *arguments, uint32_t count)
{
    return drawing_seeded(slot, arguments, count, 0xaabbccdd);
}

static uint32_t drawing(uint32_t slot, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f)
{
    uint32_t arguments[6] = {a, b, c, d, e, f}, count;
    switch (slot) {
    case 0x08: case 0x18: count = 0; break;
    case 0x40: case 0x4c: case 0x54: case 0x78: count = 1; break;
    case 0x1c: case 0x20: count = 3; break;
    case 0x24: case 0x2c: case 0x30: case 0x44: count = 4; break;
    case 0x28: case 0x48: case 0xa4: count = 6; break;
    default: count = 5; break;
    }
    return drawing_arguments(slot, arguments, count);
}

static uint32_t draw_surface(void) { return ADDRESS(surface); }
#define DRAW(slot, x, y, z, w) drawing(slot, draw_surface(), (uint32_t)(x), (uint32_t)(y), (uint32_t)(z), (uint32_t)(w), 0)

static void draw_reset(void)
{
    uint32_t index, origin;
    int32_t pitch;
    palette_reset();
    layout((uint16_t)(scenario % 12));
    for (index = 0; index < CANVAS_SIZE; index++)
        canvas[index] = (uint8_t)(index * 13 + scenario * 7);
    for (index = 0; index < sizeof span_map; index++)
        span_map[index] = (uint8_t)(index * 37 + scenario + 1);
    /* Seed every wrapped glyph index, including control codes. This overlaps
     * the first palette words, just as retail's out-of-range glyphs do. */
    for (index = 0; index < 256 * 11; index++)
        images[side][0x29d2 + index] = (uint8_t)random_word();
    for (index = 0; index < 0x1000; index++)
        images[side][0xd70 + index] = (uint8_t)(index * 3 + (index >> 8) * 19 + scenario);
    pitch = (int32_t)(128 + (scenario % 5) * 8);
    if (scenario & 1) pitch = -pitch;
    origin = pitch > 0 ? 4096 : 50000;
    surface[0] = 0x12345678;
    surface[1] = 64;
    surface[2] = 48;
    surface[3] = (uint32_t)pitch;
    surface[4] = ADDRESS(row_storage + 16);
    for (index = 0; index < 160; index++) {
        int32_t row = (int32_t)index - 16;
        row_storage[index] = ADDRESS(canvas) + origin + row * pitch;
        if (scenario % 3 == 0 && row >= 0)
            row_storage[index] += (row & 1) ? 7 : 0;
    }
    global[0xcc6] = (uint8_t)random_word();
    GLOBAL_HALF(0xcc2) = (uint16_t)random_word();
    GLOBAL_HALF(0xe88) = 100;
    GLOBAL_HALF(0x30c) = 200;
    GLOBAL_HALF(0xcd4) = 150;
    WORD(global, 0x390) = 2;
    WORD(global, 0xd4c) = (scenario % 25) * 100 * 256;
    WORD(images[side], 0x1d88) = ADDRESS(span_map);
    WORD(global, 0x2ec) = 0x6900 | (scenario & 0xff);
    GLOBAL_HALF(0xdce) = 0;
    GLOBAL_HALF(0x127e) = 0;
    WORD(global, 0x1298) = 0;
}

static void run_drawing(void)
{
    static const uint32_t lengths[] = {1, 2, 3, 4, 7, 8, 9, 15, 16, 17, 31, 32, 33};
    static const int32_t offsets[9][2] = {{0,0}, {8,3}, {3,8}, {-8,3}, {-3,8}, {8,-3}, {3,-8}, {-8,-3}, {-3,-8}};
    static const uint16_t depths[] = {0, 99, 100, 101, 1499, 1500, 0x7fff, 0x8000, 0xffff};
    uint32_t index, alignment, sx, sy, ex, ey, depth, choice;
    draw_reset();
    { const uint32_t got = DRAW(0x1c, 2, 2, 0, 0); CHECK(got == hg2d_in[0]); }
    { const uint32_t got = DRAW(0x20, 0xffffffff, 0xffffffff, 0, 0); CHECK(got == hg2d_in[0]); }
    DRAW(0x1c, surface[1] + 1, surface[2], 0, 0);
    DRAW(0x1c, 0xffffffff, 0xffffffff, 0, 0);
    DRAW(0x2c, -1, 1, 2, 0);
    DRAW(0x2c, 1, -1, 3, 0);
    DRAW(0x2c, -4, -2, 4, 0);
    DRAW(0x2c, 0x8001, 1, 2, 0); /* Positive dword, negative low word. */
    DRAW(0x2c, 20, 1, surface[2], 0); /* Row rejection before a reversed span. */
    DRAW(0x2c, 1, 9, 0xffffffff, 0);
    DRAW(0x2c, surface[1] + 1, surface[1] + 8, 2, 0);
    for (alignment = 0; alignment < 4; alignment++)
        for (index = 0; index < sizeof lengths / sizeof lengths[0]; index++)
            DRAW(0x2c, alignment, alignment + lengths[index] - 1, 5 + alignment, 0);
    DRAW(0x30, 3, 3, 3, 0);
    DRAW(0x30, 4, 2, 10, 0);
    DRAW(0x30, 5, 10, 2, 0);
    DRAW(0x30, surface[1] + 1, 0, surface[2], 0);
    for (index = 0; index < 9; index++) {
        sx = sy = 16;
        ex = sx + offsets[index][0]; ey = sy + offsets[index][1];
        DRAW(0x34, sx, sy, ex, ey);
        DRAW(0x34, ex, ey, sx, sy);
        sx = (sx << 16) | (random_word() & 0xffff);
        sy = (sy << 16) | (random_word() & 0xffff);
        ex = (ex << 16) | (random_word() & 0xffff);
        ey = (ey << 16) | (random_word() & 0xffff);
        DRAW(0x38, sx, sy, ex, ey);
        DRAW(0x38, ex, ey, sx, sy);
    }
    DRAW(0x34, 8, 8, 16, 8);
    DRAW(0x34, 8, 8, 8, 16);
    DRAW(0x34, 8, 8, 16, 16);
    DRAW(0x38, 8u << 16, 8u << 16, 8u << 16, 8u << 16);
    DRAW(0x38, 8u << 16, 8u << 16, (8u << 16) + 1, (8u << 16) + 1);
    DRAW(0x38, 16u << 16, 16u << 16, (16u << 16) - 2, 18u << 16);
    DRAW(0x38, (16u << 16) + 2, 16u << 16, (17u << 16) + 1, 17u << 16);
    DRAW(0x3c, 3, 3, 0, 8);
    DRAW(0x3c, 3, 3, 8, 0);
    DRAW(0x3c, 3, 3, 1, 1);
    DRAW(0x3c, 3, 3, 2, 2);
    DRAW(0x3c, 3, 3, 30, 14);
    for (index = 0; index < sizeof depths / sizeof depths[0]; index++) {
        GLOBAL_HALF(0x127e) = (uint16_t)(index % 3 == 0 ? 0x100 : index % 3);
        depth = depths[index];
        DRAW(0x24, index & 1 ? surface[1] - 1 : 2, index & 2 ? 0 : 2, depth, 0);
    }
    GLOBAL_HALF(0x127e) = 1;
    DRAW(0x24, 2, 1, 100, 0);
    for (index = 0; index < 32; index++) {
        choice = random_word() % 5;
        sx = 3 + random_word() % 24; sy = 3 + random_word() % 24;
        ex = 3 + random_word() % 24; ey = 3 + random_word() % 24;
        WORD(global, 0x2ec) = random_word();
        if (choice == 0) DRAW(0x1c, sx, sy, 0, 0);
        if (choice == 1) DRAW(0x30, sx, sy, ey, 0);
        if (choice == 2) DRAW(0x34, sx, sy, ex, ey);
        if (choice == 3) DRAW(0x38, (sx << 16) | 0xffff, (sy << 16) | 1, ex << 16, ey << 16);
        if (choice == 4) {
            GLOBAL_HALF(0xdce) = (uint16_t)(index % 2);
            DRAW(0x24, sx, sy, random_word(), 0);
        }
    }
    /* The host resumes after unsigned divides with a saturated quotient.
     * Signed comparisons can select the word division with negative scales. */
    {
        static const uint16_t thresholds[] = {0, 1, 0x7cff, 0x7d00, 0x8000, 0xffff};
        static const uint16_t values[] = {0, 1, 0x7fff, 0x8000, 0xffff};
        uint32_t threshold_index, value_index;
        GLOBAL_HALF(0xdce) = 0;
        WORD(global, 0xd4c) = 0x007d0000;
        GLOBAL_HALF(0x30c) = (uint16_t)(scenario % 3 == 0 ? 200 : scenario % 3 == 1 ? 0 : 0x7fff);
        GLOBAL_HALF(0xcd4) = (uint16_t)(scenario % 3 == 0 ? 150 : scenario % 3 == 1 ? 0xffff : 0x8000);
        for (threshold_index = 0; threshold_index < 6; threshold_index++) {
            GLOBAL_HALF(0xe88) = thresholds[threshold_index];
            for (value_index = 0; value_index < 5; value_index++)
                DRAW(0x24, 3, 3, values[value_index], 0);
            DRAW(0x38, 8u << 16, 8u << 16, 10u << 16, 12u << 16);
        }
    }
    /* Short text, empty strings, substitutions, centering and strict gates. */
    text_pointer = text_bytes;
    text_bytes[0] = 0;
    drawing(0x28, draw_surface(), 10, 10, 0x12345678, ADDRESS(&text_pointer), 0);
    text_bytes[0] = 'A'; text_bytes[1] = 0xe1; text_bytes[2] = 0xfd; text_bytes[3] = 1; text_bytes[4] = 0;
    drawing(0x28, draw_surface(), 10, 10, 0x12345678, ADDRESS(&text_pointer), 0);
    drawing(0x28, draw_surface(), 32, 22, 0, ADDRESS(&text_pointer), 0xffff0001);
    text_bytes[1] = 0;
    drawing(0x28, draw_surface(), surface[1] - 8, 10, 0, ADDRESS(&text_pointer), 0);
    drawing(0x28, draw_surface(), surface[1] - 9, surface[2] - 12, 0, ADDRESS(&text_pointer), 0);
    drawing(0x28, draw_surface(), surface[1] - 9, surface[2] - 13, 0, ADDRESS(&text_pointer), 0);
    drawing(0x28, draw_surface(), 0xffffffff, 0xffffffff, 0, ADDRESS(&text_pointer), 0);
    /* MAIN supplies Linkage or WINDOW +0x1c's zero, one, or list pointer. */
    const uint32_t flush_seeds[] = {linkage_address(), 0, 1, ADDRESS(row_storage)};
    uint32_t flush_seed = flush_seeds[scenario % 4];
    HALF(images[side], 0x36c0) = 0;
    drawing_seeded(0x18, NULL, 0, flush_seed);
    HALF(images[side], 0x36c0) = 1;
    scalar_expect("dirty flush", drawing_seeded(0x18, NULL, 0, flush_seed), 0);
    /* Both short loops execute before decrementing a zero-length span. A
     * reversed nonnegative pair writes/maps until the canvas guard faults. */
    DRAW(0x2c, 5, 4, 1, 0);
    CHECK(draw_fault_code == EXCEPTION_ACCESS_VIOLATION && draw_fault_access == 1 &&
          draw_fault_address == ADDRESS(canvas) + CANVAS_SIZE);
    WORD(global, 0x1298) = 1;
    DRAW(0x2c, 5, 4, 1, 0);
    CHECK(draw_fault_code == EXCEPTION_ACCESS_VIOLATION && draw_fault_access == 0 &&
          draw_fault_address == ADDRESS(canvas) + CANVAS_SIZE);
    /* Retail remaps pixels successfully, then faults through its lost EBP. */
    WORD(global, 0x1298) = 1;
    for (alignment = 0; alignment < 4; alignment++) {
        DRAW(0x2c, alignment, alignment + 32, 1, 0);
        CHECK(draw_fault_code == EXCEPTION_ACCESS_VIOLATION && draw_fault_address == 0 && draw_fault_access == 0);
    }
    alignment = (4 - row_storage[17]) & 3;
    WORD(images[side], 0x1d88) = row_storage[17] + alignment;
    for (index = 0; index < 256; index++)
        *(uint8_t *)(uintptr_t)(WORD(images[side], 0x1d88) + index) = (uint8_t)index;
    *(uint8_t *)(uintptr_t)WORD(images[side], 0x1d88) = 1;
    *(uint8_t *)(uintptr_t)(WORD(images[side], 0x1d88) + 1) = 0;
    DRAW(0x2c, alignment, alignment + 32, 1, 0); /* Aliased map and pixels. */
    CHECK(draw_fault_code == EXCEPTION_ACCESS_VIOLATION);
    CHECK(*(uint8_t *)(uintptr_t)WORD(images[side], 0x1d88) == 0);
    CHECK(*(uint8_t *)(uintptr_t)(WORD(images[side], 0x1d88) + 1) == 1);
}
