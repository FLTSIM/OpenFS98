/* Values read from retail by the retired tools/gen_multip_dispatch.py (from the retail jump table); now committed C. */
#ifdef MULTIP_DISPATCH_C
    case 0x1000: return multip_handle_1000(id, packet, size);
    case 0x1001: return multip_handle_1001(id, packet, size);
    case 0x1002: return multip_handle_1002(id, packet, size);
    case 0x1003: return multip_handle_1003(id, packet, size);
    case 0x1004: return multip_handle_1004(id, packet, size);
    case 0x1005: return multip_handle_1005(id, packet, size);
    case 0x1006: return multip_handle_1006(id, packet, size);
    case 0x1007: return multip_handle_1007(id, packet, size);
    case 0x1008: return multip_handle_1008(id, packet, size);
    case 0x1009: return multip_handle_1009(id, packet, size);
    case 0x100a: return multip_handle_100a(id, packet, size);
    case 0x100c: return multip_handle_100c(id, packet, size);
    case 0x100d: return multip_handle_100d(id, packet, size);
    case 0x100e: return multip_handle_100e(id, packet, size);
    case 0x100f: return multip_handle_100f(id, packet, size);
    case 0x1010: return multip_handle_1010(id, packet, size);
    case 0x1011: return multip_handle_1011(id, packet, size);
    case 0x1012: return multip_handle_1012(id, packet, size);
    case 0x1013: return multip_handle_1013(id, packet, size);
    case 0x1014: return multip_handle_1014(id, packet, size);
    case 0x1015: return multip_handle_1015(id, (void *)(uintptr_t)packet, size); /* consumes the count in place */
    case 0x1016: return multip_handle_1016(id, packet, size);
    case 0x1017: return multip_handle_1017(id, packet, size, timestamp);
    case 0x1018: return multip_handle_1018(id, packet, size);
    case 0x1019: return multip_handle_1019(id, packet, size);
    case 0x101a: return multip_handle_101a(id, packet, size);
    case 0x101b: return multip_handle_101b(id, packet, size);
    case 0x101c: return multip_handle_101c(id, packet, size);
    case 0x101d: return multip_handle_101d(id, packet, size);
    case 0x101e: return multip_handle_101e(id, packet, size);
    case 0x101f: return multip_handle_101f(id, packet, size);
#else
        "cmpl $0x1000, %ecx\n\tjne 2f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1000@12\n\t"
        "addl $12, %esp\n\tret $16\n\t2: "
        "cmpl $0x1001, %ecx\n\tjne 3f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1001@12\n\t"
        "addl $12, %esp\n\tret $16\n\t3: "
        "cmpl $0x1002, %ecx\n\tjne 4f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1002@12\n\t"
        "addl $12, %esp\n\tret $16\n\t4: "
        "cmpl $0x1003, %ecx\n\tjne 5f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1003@12\n\t"
        "addl $12, %esp\n\tret $16\n\t5: "
        "cmpl $0x1004, %ecx\n\tjne 6f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1004@12\n\t"
        "addl $12, %esp\n\tret $16\n\t6: "
        "cmpl $0x1005, %ecx\n\tjne 7f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1005@12\n\t"
        "addl $12, %esp\n\tret $16\n\t7: "
        "cmpl $0x1006, %ecx\n\tjne 8f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1006@12\n\t"
        "addl $12, %esp\n\tret $16\n\t8: "
        "cmpl $0x1007, %ecx\n\tjne 9f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1007@12\n\t"
        "addl $12, %esp\n\tret $16\n\t9: "
        "cmpl $0x1008, %ecx\n\tjne 10f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1008@12\n\t"
        "addl $12, %esp\n\tret $16\n\t10: "
        "cmpl $0x1009, %ecx\n\tjne 11f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1009@12\n\t"
        "addl $12, %esp\n\tret $16\n\t11: "
        "cmpl $0x100a, %ecx\n\tjne 12f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_100a@12\n\t"
        "addl $12, %esp\n\tret $16\n\t12: "
        "cmpl $0x100c, %ecx\n\tjne 14f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_100c@12\n\t"
        "addl $12, %esp\n\tret $16\n\t14: "
        "cmpl $0x100d, %ecx\n\tjne 15f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_100d@12\n\t"
        "addl $12, %esp\n\tret $16\n\t15: "
        "cmpl $0x100e, %ecx\n\tjne 16f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_100e@12\n\t"
        "addl $12, %esp\n\tret $16\n\t16: "
        "cmpl $0x100f, %ecx\n\tjne 17f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_100f@12\n\t"
        "addl $12, %esp\n\tret $16\n\t17: "
        "cmpl $0x1010, %ecx\n\tjne 18f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1010@12\n\t"
        "addl $12, %esp\n\tret $16\n\t18: "
        "cmpl $0x1011, %ecx\n\tjne 19f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1011@12\n\t"
        "addl $12, %esp\n\tret $16\n\t19: "
        "cmpl $0x1012, %ecx\n\tjne 20f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1012@12\n\t"
        "addl $12, %esp\n\tret $16\n\t20: "
        "cmpl $0x1013, %ecx\n\tjne 21f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1013@12\n\t"
        "addl $12, %esp\n\tret $16\n\t21: "
        "cmpl $0x1014, %ecx\n\tjne 22f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1014@12\n\t"
        "addl $12, %esp\n\tret $16\n\t22: "
        "cmpl $0x1015, %ecx\n\tjne 23f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1015@12\n\t"
        "addl $12, %esp\n\tret $16\n\t23: "
        "cmpl $0x1016, %ecx\n\tjne 24f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1016@12\n\t"
        "addl $12, %esp\n\tret $16\n\t24: "
        "cmpl $0x1017, %ecx\n\tjne 25f\n\t"
        "movl 28(%esp), %edx\n\tpushl %edx\n\t"
        "movl 28(%esp), %edx\n\tmovl 20(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1017@16\n\t"
        "addl $12, %esp\n\tret $16\n\t25: "
        "cmpl $0x1018, %ecx\n\tjne 26f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1018@12\n\t"
        "addl $12, %esp\n\tret $16\n\t26: "
        "cmpl $0x1019, %ecx\n\tjne 27f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_1019@12\n\t"
        "addl $12, %esp\n\tret $16\n\t27: "
        "cmpl $0x101a, %ecx\n\tjne 28f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_101a@12\n\t"
        "addl $12, %esp\n\tret $16\n\t28: "
        "cmpl $0x101b, %ecx\n\tjne 29f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_101b@12\n\t"
        "addl $12, %esp\n\tret $16\n\t29: "
        "cmpl $0x101c, %ecx\n\tjne 30f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_101c@12\n\t"
        "addl $12, %esp\n\tret $16\n\t30: "
        "cmpl $0x101d, %ecx\n\tjne 31f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_101d@12\n\t"
        "addl $12, %esp\n\tret $16\n\t31: "
        "cmpl $0x101e, %ecx\n\tjne 32f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_101e@12\n\t"
        "addl $12, %esp\n\tret $16\n\t32: "
        "cmpl $0x101f, %ecx\n\tjne 33f\n\t"
        "movl 24(%esp), %edx\n\tmovl 16(%esp), %ecx\n\t"
        "pushl %edx\n\tpushl %eax\n\tpushl %ecx\n\tcall _multip_handle_101f@12\n\t"
        "addl $12, %esp\n\tret $16\n\t33: "
#endif
