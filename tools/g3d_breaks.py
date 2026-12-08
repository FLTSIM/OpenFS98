#!/usr/bin/env python3
"""Break OpenFS98's G3D on purpose, one place at a time, and check that
g3ddiff notices.

Each break is a small edit to a copy of src/g3d/g3d.c -- the kind of slip a
transliteration makes: a boundary, an offset, a flag, a dropped store.  The
copy is built as the harness's G3D_ours.dll and run for N scenarios (g3ddiff
exits non-zero when any differ).  At the end the real build goes back.  A
missed break is a gap in the harness or an equivalence; either way it is
reported, and docs/modules/g3d.md says which.

The list grows with the transliteration, a stage at a time.

Usage: tools/g3d_breaks.py [N] [name...]       (from the repository root,
       after tools/ofs g3ddiff)
       tools/g3d_breaks.py --portable [N]      the same for the portable mesh compiler
       (src/g3d/g3d_mesh.c, FS98_PORTABLE_FP) that g3ddiff-meshc-run builds into G3D_ours.dll
"""
from contextlib import nullcontext
import fcntl
import os
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import break_pool

N = next((int(a) for a in sys.argv[1:] if a.isdigit()), 2000)
ONLY = [a for a in sys.argv[1:] if not a.isdigit() and not a.startswith("--")]
SRC = "src/g3d/g3d.c"
TMP = "bin/difftest/g3d_break.c"
LIMIT = 900              # seconds a break's run may take before it counts as a hang

# (name, old, new[, why it cannot show]).  A fourth element marks a break
# proven equivalent (or unreachable), reported as such.
BREAKS = [
    # stage 1: the transform core and the small services
    ("norm-clamp", "    if (bit <= 3) {                             /* 0x206e13c7 */",
     "    if (bit <= 1) {                             /* 0x206e13c7 */"),
    ("norm-clamp-edge", "    if (bit <= 3) {                             /* 0x206e13c7 */",
     "    if (bit <= 2) {                             /* 0x206e13c7 */",
     "at bit 3 both branches shift by 25 (0x1c - 3 = 0x19)"),
    ("norm-shift", "        SET_CL(0x19);\n", "        SET_CL(0x18);\n"),
    ("norm-zero", "    edx = ecx;\n    if (ebx == 0)\n        return;",
     "    edx = ecx;\n    if (ebx == 0) {\n        M8(V(0x206f9122)) = 0;\n        return;\n    }"),
    ("sat-sign", "((int32_t)d < 0) != ((int32_t)edx < 0) ? 0x80000001u",
     "((int32_t)d < 0) == ((int32_t)edx < 0) ? 0x80000001u"),
    ("scale-shift", "    *shift = M16(G + 0xd42) + 8u;", "    *shift = M16(G + 0xd42) + 7u;"),
    ("scale-min-repair", "    return fs98_idiv32(high, low, M32(G + 0x320), remainder);",
     "    if (high == 0x80000000u && low == 0 && M32(G + 0x320) == UINT32_MAX) {\n"
     "        *remainder = 0x80000001u;\n"
     "        return 0x80000001u;\n"
     "    }\n"
     "    return fs98_idiv32(high, low, M32(G + 0x320), remainder);"),
    ("point-table-cell", "    return M32(V(0x206f912a));", "    return M32(V(0x206f9126));"),
    ("point-table-flags", r'"popl %edx\n\tpopl %ecx\n\tpopfl\n\tret\n");',
     r'"popl %edx\n\tpopl %ecx\n\tpopfl\n\ttestl %eax, %eax\n\tret\n");'),
    ("scale-mask-output", "    count = *shift & 31;", "    count = *shift &= 31;"),
    ("scale-swap-outputs", "    eax = scale_to_screen(arg[0], &ecx, &edx);",
     "    eax = scale_to_screen(arg[0], &edx, &ecx);"),
    ("scale-drop-model-ebx", "    eax = scale_to_screen(arg[0], &ecx, &edx);\n    ebx = M32(edi + 0x320);",
     "    eax = scale_to_screen(arg[0], &ecx, &edx);"),
    ("native-drop-destination",
     r'"movl _g3d_ebx, %ebx\n\tmovl _g3d_esi, %esi\n\tmovl _g3d_edi, %edi\n\t"',
     r'"movl _g3d_ebx, %ebx\n\tmovl _g3d_esi, %esi\n\tmovl _g3d_image+0xc, %edi\n\t"'),
    ("length-round", "            ebx &= 0xfffffffeu;\n", "\n"),
    ("length-0x15", "        if (SI == 0x15) {", "        if (SI == 0x16) {"),
    ("length-top", "    if (SI <= 0x93) {", "    if (SI < 0x93) {"),
    ("tick-reload", "    if (M8(V(0x206f915b)) & 0x80) {", "    if (M8(V(0x206f915b)) == 0xff) {"),
    ("leftover-ecx", "    if ((int32_t)ecx > 0)\n        eax = ecx + edi;\n    else\n        eax = 0;\n}",
     "    if ((int32_t)ecx > 0)\n        eax = ecx + edi;\n    else\n        eax = 0;\n    ecx = 0;\n}"),

    # stage 2: the interpreter, init, and the opcodes that do not draw
    ("stop-cleared", "            if (eax != 0) {\n                M32(V(0x206fd204)) = 0;\n                break;",
     "            if (eax != 0) {\n                break;"),
    ("top-opcode", "            if (AX > 0x93)\n                break;", "            if (AX >= 0x93)\n                break;"),
    ("run-c90", "    M8(V(0x206f9125)) = AL;\n    M16(ecx + 0xc90) = AX;\n    M16(V(0x206fd6c8)) = AX;\n    M32(V(0x206f9126)) = edx;",
     "    M8(V(0x206f9125)) = AL;\n    M16(V(0x206fd6c8)) = AX;\n    M32(V(0x206f9126)) = edx;"),
    ("context-scale", "    M16(V(0x206f9159)) = AX;\n    eax = arg[0];", "    eax = arg[0];"),
    ("model-v", "    if (M8(esi) != 0x76)", "    if (M8(esi) != 0x75)"),
    ("model-even", "    model &= 0xfffffffeu;\n", "\n"),
    ("model-eye", "    eax >>= 9;\n    M16(edi + 0xe06) = AX;", "    eax >>= 8;\n    M16(edi + 0xe06) = AX;"),
    ("counted-swap", "    SET_AL(M8(V(0x206f915c)));\n    M8(V(0x206f915d)) = AL;",
     "    SET_AL(M8(V(0x206f915b)));\n    M8(V(0x206f915d)) = AL;"),
    ("end-length", "    M32(V(0x206fd204)) = 1;\n    eax += 2;", "    M32(V(0x206fd204)) = 1;\n    eax += 4;"),
    ("jump-from", "    esi += eax;\n    M32(V(0x206f9126)) = esi;\n}", "    esi += eax + 2;\n    M32(V(0x206f9126)) = esi;\n}"),
    ("case-bound", "    if (BX >= CX)\n        SET_BX(0xffff);", "    if (BX > CX)\n        SET_BX(0xffff);"),
    ("case-16bit", "    ebx += ebx;\n    ebx = ebx + esi + 8;", "    ebx += ebx;\n    ebx &= 0xffff;\n    ebx = ebx + esi + 8;"),
    ("range-low", "(int16_t)BX < (int16_t)M16(at + 2)", "(int16_t)BX <= (int16_t)M16(at + 2)"),
    ("range-high", "(int16_t)BX > (int16_t)M16(at + 4)", "(int16_t)BX >= (int16_t)M16(at + 4)"),
    ("range-three", "    if (in_range(esi + 4) && in_range(esi + 0xa) && in_range(esi + 0x10))",
     "    if (in_range(esi + 4) && in_range(esi + 0xa))"),
    ("mask-length", "    if (AX != 0)\n        edx = 8;", "    if (AX != 0)\n        edx = 6;"),
    ("context-add", "    if (eax != 0) {\n        ebx += eax;\n        return;\n    }",
     "    if (eax != 0) {\n        ebx += eax + 2;\n        return;\n    }"),
    ("unmapped-hook", "    if (ebx != G)\n        return;\n    variable_unmapped();",
     "    if (ebx != G || 1)\n        return;\n    variable_unmapped();"),
    ("scratch-word", "    ebx = V(0x207087e0);\n    eax = 0;", "    ebx = V(0x207087e2);\n    eax = 0;"),
    ("set-byte", "    lods16();\n    M16(ebx) = AX;\n    M32(V(0x206f9126)) = esi;",
     "    lods16();\n    M8(ebx) = AL;\n    M32(V(0x206f9126)) = esi;"),
    ("move-direction", "    variable_at(esi + 2);\n    SET_AX(M16(edi));\n    M16(ebx) = AX;",
     "    variable_at(esi + 2);\n    SET_AX(M16(ebx));\n    M16(edi) = AX;"),
    ("move-unsigned", "    ebx = M16(esi + 4);\n    table_address();\n    SET_CX(M16(edi));",
     "    ebx = (uint32_t)(int32_t)(int16_t)M16(esi + 4);\n    table_address();\n    SET_CX(M16(edi));",
     "differs only for variable numbers from 0x8000, which index past the image on both sides"),
    ("no-context-kept", "    M16(ebx) = AX;\n    M32(V(0x206f91b7)) = keep;", "    M16(ebx) = AX;\n"),
    ("context-end", "    if (AX == 0)\n        M32(V(0x206f91b7)) = 0;", "    if (AX != 0)\n        M32(V(0x206f91b7)) = 0;"),
    ("scale-edge", "    if ((int16_t)operand < 0x20) {", "    if ((int16_t)operand < 0x1f) {"),
    ("scale-equal", "    if ((int16_t)operand < 0x20) {", "    if ((int16_t)operand <= 0x20) {",
     "at 0x20 the shift is by 0"),
    ("scale-count", "    SET_CL(0x20 - BL);", "    SET_CL(0x1f - BL);"),
    ("op17-test", "    if (M16(esi + 2) != AX)\n        SET_AX(M16(edi + 0xcb6));", "    if (M16(esi + 2) == AX)\n        SET_AX(M16(edi + 0xcb6));"),
    ("mirror", "    if (AX == 2) {\n        edi = G;", "    if (AX == 3) {\n        edi = G;"),
    ("level-equal", "    if (AX < M16(V(0x206fd720)))\n        return;", "    if (AX <= M16(V(0x206fd720)))\n        return;"),
    ("op87-step", "    if (M16(edi + 0xcbe) == 1)", "    if (M16(edi + 0xcbe) == 2)"),
    ("op81-and", "    SET_AX(AX & M16(edi + 0xcd0));", "    SET_AX(AX | M16(edi + 0xcd0));"),
    ("op04-reload", "        M32(V(0x206fd6d0)) = 0x64;", "        M32(V(0x206fd6d0)) = 0x63;"),
    ("op86-length", "    M32(V(0x206f9126)) += 3;", "    M32(V(0x206f9126)) += 2;"),
    ("op8f-field", "    M32(ecx + 0x1298) = eax;", "    M32(ecx + 0x129c) = eax;"),
    ("op92-field", "static void op_92(void) { op_word_to_global(0x324); }", "static void op_92(void) { op_word_to_global(0x326); }"),
    ("absolute-return", "    eax = keep;\n    eax += 6;", "    eax = keep;\n    eax += 4;"),
    ("via-return", "    interpret();\n    M32(V(0x206f9126)) = keep;\n}\n\n/* 0x206e4422",
     "    interpret();\n    M32(V(0x206f9126)) = keep + 2;\n}\n\n/* 0x206e4422"),
    ("queue-clamp", "    if (ebx > 4)\n        ebx = 4;", "    if (ebx > 3)\n        ebx = 3;"),
    ("queue-header", "    eax += ebx;\n    eax += 0x14;\n}", "    eax += ebx;\n    eax += 0x10;\n}"),
    ("table-size-word", "    M16(edi + 4) = (uint16_t)size;              /* pop word [edi+4] */\n", ""),
    ("oldest-ties", "!(AX > M16(ebx + 0x12))", "!(AX >= M16(ebx + 0x12))"),
    ("unloaded-flag", "            M8(ebx) = 0;\n            M8(ebx + 0xd) = 0;\n", "            M8(ebx) = 0;\n"),
    ("step-wrap", "    if (!(SI < 0x12))\n        SET_SI(0);", "    if (!(SI < 0x11))\n        SET_SI(0);"),
    ("haze-neg", "    SET_DX(-DX);\n    M16(V(0x206fdc3f)) = DX;", "    M16(V(0x206fdc3f)) = DX;"),
    ("queue-freed", "    deinit_parts();\n    queue_free();", "    deinit_parts();"),
    # stage 3: drawing
    ("line-both-out", "    SET_CH(CH & CL);\n    if (CH != 0)\n        goto done;\n    if (CL != 0)\n        goto clip_a;",
     "    SET_CH(CH & CL);\n    if (CL != 0)\n        goto clip_a;"),
    ("line-tries", "    M8(V(0x206f9167)) = 5;\nclip_b:", "    M8(V(0x206f9167)) = 4;\nclip_b:"),
    ("line-cached", "    if (M8(V(0x206f9120)) & 1)\n        line_project();\n    else\n        line_cached();",
     "    line_project();"),
    ("project-inc", "    ecx++;\n    idiv32(ecx);\n    ebp <<= 16;", "    idiv32(ecx);\n    ebp <<= 16;"),
    ("line-cache-y", "    M32(V(0x206f92ea)) = edx;\n    eax = G;", "    M32(V(0x206f92ea)) = ecx;\n    eax = G;"),
    ("point-cone", "    eax = ebx;\n    cdq();\n    eax ^= edx;\n    if ((int32_t)eax >= (int32_t)ebp)\n        return ebx;",
     "    eax = ebx;\n    cdq();\n    eax ^= edx;\n    if ((int32_t)eax > (int32_t)ebp)\n        return ebx;"),
    ("point-depth", "        div32(ecx);\n        ecx = c;\n    }\n    edi = M32(edi + 0x1194);\n    edi += 0x80;\n    ebx >>= 16;\n    ecx >>= 16;\n    esi = eax;\n#if defined(FS98_RETAIL_ABI)\n    return import_depth_point(",
     "        idiv32(ecx);\n        ecx = c;\n    }\n    edi = M32(edi + 0x1194);\n    edi += 0x80;\n    ebx >>= 16;\n    ecx >>= 16;\n    esi = eax;\n#if defined(FS98_RETAIL_ABI)\n    return import_depth_point("),
    ("highlight", "    if (SI == M16(V(0x206fd1fe)))\n        eax = 0xf015;\n    M32(edi + 0x2ec) = eax;",
     "    if (SI == M16(V(0x206fd1fe)))\n        eax = 0xf014;\n    M32(edi + 0x2ec) = eax;"),
    ("surface-flag", "    SET_AX(AX + 1);\n    M16(edi + 0x2f4) = AX;", "    M16(edi + 0x2f4) = AX;"),
    ("start-slot", "    esi += 0x3e70;", "    esi += 0x3e60;"),
    ("continue-gate", "    if (M32(edi + 0x2ec) != 0x6900 && M16(edi + 0xdca) != 0)\n        return;\n    if (M8(V(0x206f9120)) == 0) {",
     "    if (M16(edi + 0xdca) != 0)\n        return;\n    if (M8(V(0x206f9120)) == 0) {"),
    ("continue-restore", "        SET_AL(M8(V(0x206f911d)));\n        M8(V(0x206f911c)) = AL;\n    }\n    vertex_b();",
     "    }\n    vertex_b();"),
    ("close-map", '    face_vertices();\n    M32(V(0x206f9126)) = esi;\n    edi = G;\n    if (M16(edi + 0xdca) != 0)\n        M32(edi + 0x3c0) = 0x6800;\n    polygon_close();',
     '    face_vertices();\n    M32(V(0x206f9126)) = esi;\n    edi = G;\n    polygon_close();'),
    ("index-swap", "    ebx = AX;\n    { uint16_t t = M16(V(0x206fd6ca)); M16(V(0x206fd6ca)) = AX; SET_AX(t); }",
     "    ebx = AX;\n    { uint16_t t = M16(V(0x206fd6ca)); SET_AX(t); }"),
    ("index-trivial", "    SET_AL(AL & M8(V(0x206f911e)));\n    if (AL != 0)\n        return;", "    SET_AL(AL & M8(V(0x206f911e)));\n    if (AL == 0xff)\n        return;"),
    ("colour-word", "    SET_AX(M16(V(0x206f90f0)));\n    M16(ebx + 0xe) = AX;", "    SET_AX(M16(V(0x206f90f2)));\n    M16(ebx + 0xe) = AX;"),
    ("define-shift", "    SET_AL(M8(V(0x206f9122)));\n    M8(edi + 0xd) = AL;\n    M32(V(0x206f9126)) += 0xa;", "    M32(V(0x206f9126)) += 0xa;"),
    ("sphere-sqrt2", "    SET_DX(0xb504);", "    SET_DX(0xb505);"),
    ("sphere-behind", "    if ((int16_t)AX <= (int16_t)SI)\n        goto out;\n    SET_BP(DX);", "    if ((int16_t)AX < (int16_t)SI)\n        goto out;\n    SET_BP(DX);"),
    ("sphere-part", "    if ((int16_t)BX <= (int16_t)BP)\n        goto part;\n    SET_AX(2);", "    SET_AX(2);",
     "partly in (1) becomes wholly in (2), and both callers, 0x2c and 0x34, test only for 0"),
    ("reject-skip", "        if (in)\n            eax = 0xc;", "        if (in)\n            eax = 0xe;"),
    ("point-map", "    edi = G;\n    if (M16(edi + 0xdca) == 0) {\n        esi += 2;\n        edi = V(0x206f90c0);",
     "    edi = G;\n    if (1) {\n        esi += 2;\n        edi = V(0x206f90c0);"),
    ("import-ecx", "        \"movl %ecx, _g3d_ecx\\n\\tmovl %edx, _g3d_edx\\n\\t\"",
     "        \"movl %edx, _g3d_edx\\n\\t\""),

    # stage 4: backface tests, shading, the shaded, textured and shaded
    # textured clippers, the fast paths
    ("shade-clamp", "    if (!(AX & 0x8000))\n        SET_AX(0);\n    SET_AX(-AX);\n    edi = keep;", "    if (AX & 0x8000)\n        SET_AX(0);\n    SET_AX(-AX);\n    edi = keep;"),
    ("shade-ambient", "    SET_DX(DX + M16(V(0x206f91bb)));\n    SET_DX(DX + M16(V(0x206f91bb)));\n    edi = G;", "    SET_DX(DX + M16(V(0x206f91bb)));\n    edi = G;"),
    ("map-sun", "        a0 = V(0x206fd901), a1 = V(0x206fd905), a2 = V(0x206fd909);", "        a0 = V(0x206fd901), a1 = V(0x206fd903), a2 = V(0x206fd909);"),
    ("plane-distance", "        edx -= M32(esi + 6);\n        sf = edx >> 31;", "        edx -= M32(esi + 6) + 1;\n        sf = edx >> 31;"),
    ("plane-scale", "    eax = M32(esi + 6);\n    SET_CX(M16(V(0x206f9159)));\n    eax = sar32(eax, CL);", "    eax = M32(esi + 6);\n    SET_CX(M16(V(0x206f9159)));\n    eax = sar32(eax, CL + 1);"),
    ("face-eye-y", "        eax -= M32(edi + 0xce0);\n        SET_DX(M16(esi + 8));", "        eax -= M32(edi + 0xce4);\n        SET_DX(M16(esi + 8));"),
    ("face-map-sbb", "        SET_DX(DX + 1 - c);                     /* sbb dx,0xffff */", "        SET_DX(DX + 1);"),
    ("face-skip", "        ecx += ecx;                             /* 0x206e411d */\n        ecx += 0x10;", "        ecx += ecx;                             /* 0x206e411d */\n        ecx += 0xe;"),
    ("face-map-close", "    if (M16(edi + 0xdca) != 0)\n        M32(edi + 0x3c0) = 0x6800;\n    polygon_close();\n}", "    polygon_close();\n}"),
    ("facet-1298", "        if (M32(edi + 0x1298) != 0)\n            goto off;", "        if (M32(edi + 0x1298) == 0)\n            goto off;"),
    ("separation-skip", "    if (!sf)\n        eax = 0xe;", "    if (!sf)\n        eax = 0x10;"),
    ("shaded-cross",
     "    current.shade += shaded_step(quotient, previous.shade - current.shade);\n    M32(V(0x206ff7d0)) = current.shade;",
     "    current.shade -= shaded_step(quotient, previous.shade - current.shade);"),
    ("shaded-count-width",
     "        int again = count != 0;\n        if (g3d_shaded_facet_observer)",
     "        int again = ecx != 0;\n        if (g3d_shaded_facet_observer)"),
    ("shaded-prev-shade", "    M32(V(0x206ff7d4)) = previous.shade;\n    return onto(current, previous);",
     "    previous.shade = 0;\n    M32(V(0x206ff7d4)) = previous.shade;\n    return onto(current, previous);"),
    ("shaded-reenter-reload", "            stage1_s(load_shaded_slot(0x206f929a));",
     "            stage1_s(vertex);"),
    ("shaded-emit-word", "    uint32_t shade = (uint16_t)(vertex.shade >> 16);",
     "    uint32_t shade = (uint16_t)vertex.shade;"),
    ("shaded-close-skip", "    close3_s(load_shaded_slot(0x206f923a));",
     "    mirror_shaded(load_shaded_slot(0x206f923a));"),
    ("textured-cross-v", "    current.v += shaded_step(quotient, previous.v - current.v);\n    M32(V(0x206f9223)) = current.v;\n    current.x",
     "    current.v += (uint32_t)((uint64_t)((int64_t)(int32_t)quotient * "
     "(int32_t)(previous.v - current.v)) >> 32);\n    M32(V(0x206f9223)) = current.v;\n    current.x"),
    ("textured-cross-u",
     "    current.u += shaded_step(quotient, previous.u - current.u);\n    M32(V(0x206f921f)) = current.u;\n    current.v += shaded_step(quotient, previous.v - current.v);\n    M32(V(0x206f9223)) = current.v;\n    current.x",
     "    current.u += shaded_step(quotient, previous.u - current.u) & 0xffff0000u;\n    M32(V(0x206f921f)) = current.u;\n    current.v += shaded_step(quotient, previous.v - current.v);\n    M32(V(0x206f9223)) = current.v;\n    current.x"),
    ("textured-cross-v2",
     "    current.v += shaded_step(quotient, previous.v - current.v);\n    M32(V(0x206f9223)) = current.v;\n    current.x",
     "    current.v += shaded_step(quotient, previous.v - current.v) & 0xffff0000u;\n    M32(V(0x206f9223)) = current.v;\n    current.x"),
    ("textured-reenter-reload", "            stage1_t(load_textured_slot(0x206f929a));",
     "            stage1_t(vertex);"),
    ("textured-close-input", "        close3_t(load_textured_slot(0x206f923a));",
     "        close3_t(load_textured_slot(0x206f923a));\n        ecx = M32(V(0x206f923e));"),
    ("textured-raw-clamp", "static void emit_raw_t(textured_vertex vertex)\n{\n    submit_textured(vertex);",
     "static void emit_raw_t(textured_vertex vertex)\n{\n    uint32_t magnitude;\n"
     "    vertex.x = clamp_shaded_axis(vertex.x, vertex.depth, &magnitude);\n    submit_textured(vertex);"),
    ("textured-raw-close", "        close3_t(load_textured_slot(0x206f923a));\n    }\n    edi = G;",
     "        close3_t(load_textured_slot(0x206f923a));\n    } else {\n        goto done;\n    }\n    edi = G;"),
    ("textured-count-width", "        ecx = --count;\n        observe_textured(TEXTURED_LOOP, restored, count != 0);",
     "        ecx = count = (uint16_t)(count - 1);\n        observe_textured(TEXTURED_LOOP, restored, count != 0);"),
    ("textured-count-branch", "    } while (count != 0);\n    observe_textured(TEXTURED_LOOP_EDGE, 0, 0);",
     "    } while ((int32_t)count > 0);\n    observe_textured(TEXTURED_LOOP_EDGE, 0, 0);"),
    ("textured-pc-width",
     "        uint32_t p = (uint32_t)(uint16_t)count * 6;   /* 0x206f08dc */\n\n"
     "        SET_BX(6);\n        SET_AX(p);\n        SET_DX(p >> 16);\n"
     "        SET_AX(AX + 0xe);\n        eax = AX;\n        M32(V(0x206f9126)) += eax;",
     "        uint32_t p = (uint32_t)(uint16_t)count * 6;   /* 0x206f08dc */\n\n"
     "        SET_BX(6);\n        SET_AX(p);\n        SET_DX(p >> 16);\n"
     "        SET_AX(AX + 0xe);\n        eax = AX;\n        M32(V(0x206f9126)) += p + 0xe;"),
    ("textured-fast-pack", "        uint32_t slot = n - 1 - i;\n\n        eax = M16(cursor);",
     "        uint32_t slot = n == 3 ? i : n - 1 - i;\n\n        eax = M16(cursor);"),
    ("textured-observer-ebp", "    ebp = quotient;\n    observe_textured(TEXTURED_QUOTIENT",
     "    observe_textured(TEXTURED_QUOTIENT"),
    ("textured-intersection-ebp", "    mirror_textured(intersection);\n    observe_textured(TEXTURED_INTERSECTION",
     "    observe_textured(TEXTURED_INTERSECTION"),
    ("textured-observer-esi", "    esi = vertex.u;\n    if (vertex.depth == 0)",
     "    if (vertex.depth == 0)"),
    ("textured-offset", "    SET_BP(BP + M16(edi + 0xc9e));\n    return (struct textured_uv_pair)",
     "    SET_BP(BP + M16(edi + 0xc96));\n    return (struct textured_uv_pair)"),
    ("textured-next-wrap", "    eax = (uint16_t)(M16(cursor) << 4);",
     "    eax = (uint32_t)M16(cursor) << 4;"),
    ("fast-depth", "    M16(V(0x206ff948)) = depth;\n    if (M16(V(0x206ff948)) > 4)", "    M16(V(0x206ff948)) = depth;\n    if (M16(V(0x206ff948)) > 3)"),
    ("fast-ratio", "    if ((uint32_t)(((uint64_t)lo << 32) / hi) > M32(V(0x206f9178)))\n        return 1;\n    return 0;\n}\n\n/* 0x206f0d6e */",
     "    if ((uint32_t)(((uint64_t)lo << 32) / hi) >= M32(V(0x206f9178)))\n        return 1;\n    return 0;\n}\n\n/* 0x206f0d6e */"),
    ("fast-quad-order", "    for (i = 3; i >= 0; i--)\n        fast_quad(depth, q[i]);", "    for (i = 0; i < 4; i++)\n        fast_quad(depth, q[i]);"),
    ("fast-12a4", "        if (!(M32(edi + 0x12a4) & 8) && (count == 3 || count == 4)) {",
     "        if (!(M32(edi + 0x12a4) & 4) && (count == 3 || count == 4)) {"),
    ("plane-facet-c90", "    SET_AX(AX + AX);\n    M16(edi + 0xc90) = AX;\n    polygon_count();", "    M16(edi + 0xc90) = AX;\n    polygon_count();"),
    ("plane-facet-skip", "        SET_CX(CX + 0xe);\n        ecx = CX;", "        SET_CX(CX + 0xc);\n        ecx = CX;"),
    ("facet-high-mask",
     "merged = (continuation & 0xffff0000u) | (uint16_t)counter;",
     "merged = (continuation & 0u) | (uint16_t)counter;"),
    ("facet-full-count",
     "merged = (continuation & 0xffff0000u) | (uint16_t)counter;",
     "merged = (continuation & 0xffff0000u) | counter;"),
    ("row-lookup-lost", '"movl %ebx,%eax\\n\\t"',
     '"movl 16(%ebp),%eax\\n\\t"'),
    ("row-step-tail", "            tail = row_next();",
     "            if (tail == V(0x206f9104))\n                tail = row_next();\n            else\n                (void)row_next();"),
    ("row-reject-tail", "    eax = ebx;\n    cdq();\n    eax ^= edx;\n    if ((int32_t)eax >= (int32_t)ebp)\n        return ebx;",
     "    eax = ebx;\n    cdq();\n    eax ^= edx;\n    if ((int32_t)eax >= (int32_t)ebp)\n        return 0x800;"),
    ("st-cross-shade", "    current.shade += shaded_step(quotient, previous.shade - current.shade);\n    M32(V(0x206f9213)) = current.shade;",
     "    current.shade -= shaded_step(quotient, previous.shade - current.shade);\n    M32(V(0x206f9213)) = current.shade;"),
    ("st-emit-offset", "    ebp = vertex.v + M32(G + 0xc9c);", "    ebp = vertex.v + M32(G + 0xc9e);"),
    ("st-emit-shade", "    edi = vertex.shade;\n    esi = M32(G + 0x1194);",
     "    edi = ebx;\n    esi = M32(G + 0x1194);"),
    ("st-point-shade", "    lods32();\n    SET_AX(0);\n    M32(V(0x206f9213)) = eax;\n    edi = G;",
     "    lods32();\n    M32(V(0x206f9213)) = eax;\n    edi = G;"),
    ("st-close-shade", "        close0_st(load_st(0x206f90e4, 0x206f922f, 0x206f921b));",
     "        close0_st(load_st(0x206f90e4, 0x206f922f, 0x206f9213));"),
    ("st-first-uv", "    M32(V(0x206f922f)) = uv.u;\n    M32(V(0x206f9233)) = uv.v;",
     "    /* Skip the first UV scratch writes. */"),
    ("st-stage2", "        (int32_t)vertex.y > (int32_t)vertex.depth, onto_y_high_st, stage3_st)",
     "        (int32_t)vertex.y >= (int32_t)vertex.depth, onto_y_high_st, stage3_st)"),
    ("st-fast-depth", "    if (M16(V(0x206ff858)) > 4)", "    if (M16(V(0x206ff858)) > 3)"),
    ("st-fast-mid", "    m01 = st_mid(&v[0], &v[1], 0x206ff7f8);", "    m01 = st_mid(&v[0], &v[1], 0x206ff7fc);"),
    ("st-fast-order", "    for (i = 3; i >= 0; i--)\n        st_fast_triangle(depth, t[i]);", "    for (i = 0; i < 4; i++)\n        st_fast_triangle(depth, t[i]);"),
    ("st-fast-shade", "        eax = M32(ebx + 0xc);\n        SET_AX(0);\n        v[slot].c[0] = eax;", "        eax = M32(ebx + 0xc);\n        v[slot].c[0] = eax;"),
    ("st-face-skip", "        uint32_t p = (uint32_t)(uint16_t)count * 6;   /* 0x206ec5ce */",
     "        uint32_t p = (uint32_t)(uint16_t)count * 5;   /* 0x206ec5ce */"),
    ("st-cross-u", "    current.u += shaded_step(quotient, previous.u - current.u);\n    M32(V(0x206f921f)) = current.u;\n    current.v += shaded_step(quotient, previous.v - current.v);\n    M32(V(0x206f9223)) = current.v;\n    current.shade",
     "    current.u += shaded_step(quotient, previous.u - current.u) & 0xffff0000u;\n    M32(V(0x206f921f)) = current.u;\n    current.v += shaded_step(quotient, previous.v - current.v);\n    M32(V(0x206f9223)) = current.v;\n    current.shade"),
    ("st-cross-v", "    M32(V(0x206f921f)) = current.u;\n    current.v += shaded_step(quotient, previous.v - current.v);\n    M32(V(0x206f9223)) = current.v;\n    current.shade",
     "    M32(V(0x206f921f)) = current.u;\n    current.v += shaded_step(quotient, previous.v - current.v) & 0xffff0000u;\n    M32(V(0x206f9223)) = current.v;\n    current.shade"),
    ("st-intersection-ebp", "    mirror_st(intersection);\n    observe_st(ST_INTERSECTION",
     "    uint32_t saved_v = ebp;\n    mirror_st(intersection);\n    ebp = saved_v;\n    observe_st(ST_INTERSECTION"),
    ("st-intersection-edi", "    mirror_st(intersection);\n    observe_st(ST_INTERSECTION",
     "    uint32_t saved_shade = edi;\n    mirror_st(intersection);\n    edi = saved_shade;\n    observe_st(ST_INTERSECTION"),
    ("st-reenter-reload", "            stage1_st(load_st_slot(0x206f929a));", "            stage1_st(vertex);"),
    ("st-raw-clamp", "        emit_raw_st(vertex);\n        return;\n    }\n    if (outside != was_outside)",
     "        emit_st(vertex);\n        return;\n    }\n    if (outside != was_outside)"),
    ("st-raw-close", "        close3_st(load_st_slot(0x206f923a));\n    }\n    edi = G;",
     "        close3_st(load_st_slot(0x206f923a));\n    } else {\n        ecx = 0;\n    }\n    edi = G;"),
    ("st-close-input", "        close3_st(load_st_slot(0x206f923a));",
     "        close3_st(load_st_slot(0x206f923a));\n        ecx = M32(V(0x206f923e));"),
    ("st-count-width", "        ecx = --count;\n        observe_st(ST_LOOP,",
     "        ecx = count = (uint16_t)(count - 1);\n        observe_st(ST_LOOP,"),
    ("st-count-branch", "    } while (count != 0);\n    observe_st(ST_LOOP_EDGE, 0, 0);",
     "    } while ((int32_t)count > 0);\n    observe_st(ST_LOOP_EDGE, 0, 0);"),
    ("st-pc-width", "        eax = (uint32_t)AX + 0xe;\n        M32(V(0x206f9126)) += eax;\n        observe_st(ST_PC",
     "        eax = p + 0xe;\n        M32(V(0x206f9126)) += eax;\n        observe_st(ST_PC"),
    ("st-pc-header-carry-facet", "        eax = (uint32_t)AX + 0xe;\n        M32(V(0x206f9126)) += eax;\n        observe_st(ST_PC",
     "        eax = (uint16_t)(AX + 0xe);\n        M32(V(0x206f9126)) += eax;\n        observe_st(ST_PC"),
    ("st-pc-header-carry-face", "        eax = (uint32_t)AX + 0x10;\n        M32(V(0x206f9126)) += eax;\n        observe_st(ST_PC",
     "        eax = (uint16_t)(AX + 0x10);\n        M32(V(0x206f9126)) += eax;\n        observe_st(ST_PC"),
    ("st-fast-gate", "        M16(edi + 0x12a2) = 1;\n        if (!(M32(edi + 0x12a4) & 8u) && (count == 3 || count == 4)) {",
     "        if (!(M32(edi + 0x12a4) & 8u) && (count == 3 || count == 4)) {\n            M16(edi + 0x12a2) = 1;"),
    ("st-fast-quad-pack", "        uint32_t slot = n - 1 - i;\n\n        ebx = M16(cursor);",
     "        uint32_t slot = n == 4 ? i : n - 1 - i;\n\n        ebx = M16(cursor);"),
    ("texname-same", "    if (eax != 0) {\n        H_STRCPY(", "    if (eax == 0) {\n        H_STRCPY("),
    ("texname-cbe", "            M16(edi + 0xcbe) = 1;\n        }\n    }\n    H_STRLEN", "            M16(edi + 0xcbe) = 2;\n        }\n    }\n    H_STRLEN"),
    ("texname-step", "    esi += eax;\n    esi += 1;\n    M32(V(0x206f9126)) = esi;\n}", "    esi += eax;\n    M32(V(0x206f9126)) = esi;\n}"),
    ("texname-cbc", "    M16(edi + 0xcbc) = 0x40;\n    esi += 2;", "    M16(edi + 0xcbc) = 0x41;\n    esi += 2;"),
    ("library-dword3", "                M32(esi + 0xa) == M32(edi + 8) && M32(esi + 0xe) == M32(edi + 0xc))", "                M32(esi + 0xa) == M32(edi + 8))"),
    ("library-count", "    M16(edi + 0x14) = 3;\n    eax = M32(edi + 0x10);", "    M16(edi + 0x14) = 2;\n    eax = M32(edi + 0x10);"),
    ("library-fetch", "    if (eax != 0) {\n        H_ALLOC(2, frame[1], edi + 0x10, 1);", "    if (eax == 1) {\n        H_ALLOC(2, frame[1], edi + 0x10, 1);"),
    ("library-step", "    M32(V(0x206f9126)) = esi + 0x12;", "    M32(V(0x206f9126)) = esi + 0x14;"),
    ("library-clean", "    if (eax != 0)\n        run_program(eax);", "    if (eax != 0) {\n        M32(V(0x206f9126)) = eax;\n        interpret();\n    }"),
    ("bld-detail", "    if (BP < DX) {\n        M16(t + 0x10) = 0x5f;", "    if (BP <= DX) {\n        M16(t + 0x10) = 0x5f;"),
    ("bld-inside", "        (int16_t)M16(V(0x206f9190)) <= (int16_t)(uint16_t)(CX + DI))", "        (int16_t)M16(V(0x206f9190)) < (int16_t)(uint16_t)(CX + DI))"),
    ("bld-radius", "        if (BP < DI)\n            SET_BP(DI);", "        if (BP < DI)\n            SET_BP(SI);"),
    ("bld-size-colour", "    if (M16(V(0x206f931a)) >= 5 && M16(V(0x206f931a)) <= 6) {", "    if (M16(V(0x206f931a)) >= 5 && M16(V(0x206f931a)) <= 7) {"),
    ("bld-shade-sign", "    if (!(AX & 0x8000))\n        SET_AX(0);\n    SET_AX(-AX);\n    SET_BX(0x7fff - M16(V(0x206f91bb)));", "    if (AX & 0x8000)\n        SET_AX(0);\n    SET_AX(-AX);\n    SET_BX(0x7fff - M16(V(0x206f91bb)));"),
    ("bld-wall-min", "        len = limit;\n        if (len < 4)\n            len = 4;", "        len = limit;\n        if (len < 3)\n            len = 3;"),
    ("bld-wall-len", "    if (len >= 0x1e)\n        len = 0x1e;", "    if (len >= 0x1f)\n        len = 0x1f;", "the shade is a multiple of 0x20 and (shade + len) & 0xfffe is the same for 0x1e and 0x1f; len is used nowhere else"),
    ("bld-double", "    if (DI < 0x10)\n        SET_DI(DI + DI);\n    SET_BP(DX & 0xfffe);", "    if (DI < 0x0f)\n        SET_DI(DI + DI);\n    SET_BP(DX & 0xfffe);"),
    ("bld-quarter", "        SET_SI(SI - (SI >> 2));", "        SET_SI(SI - (SI >> 1));"),
    ("bld-ridge", "        M16(t + 0x4a) += SI;", "        M16(t + 0x4a) += SI >> 1;"),
    ("bld-oct-plus", "    SET_DI((DI >> 1) + 4);", "    SET_DI((DI >> 1) + 2);"),
    ("bld-oct-diag", "    building_wall(t, 1, 0x5a82, 0x5a82, t + 0x1e8);", "    building_wall(t, 0, 0x5a82, 0x5a82, t + 0x1e8);"),
    ("bld-colour-none", "    if (M16(V(0x206f931a)) == 0xffff) {\n        M8(V(0x206f9125)) = 0;", "    if (M16(V(0x206f931a)) == 0xffff) {\n        M8(V(0x206f9125)) = 1;", "the template's run (run_program) clears 0x206f9125 before anything reads it"),
    ("bld-colour-max", "        if (ebp > 7)\n            ebp = 7;", "        if (ebp > 6)\n            ebp = 6;"),
    ("bld-kind-neg", "        ebp = (uint32_t)(AX & 3) << 1;", "        ebp = (uint32_t)(AX & 2) << 1;"),
    ("bld-1174", "    if (M16(G + 0xdca) == 0)\n        M16(G + 0x1174) = 1;", "    M16(G + 0x1174) = 1;", "only G3D's buildings and MAIN write GLOBAL +0x1174, no module on the CD reads it, and it is cleared after the run"),
    ("bld-90f6", "    if (kind != 3)\n        M16(V(0x206f90f6)) = 1;", "    M16(V(0x206f90f6)) = 1;"),
    ("al-colour-flash", "    if (AX == 0xf016) {\n        M16(edi) = 0x30;", "    if (AX == 0xf015) {\n        M16(edi) = 0x30;"),
    ("al-row-past", "        if (!((int16_t)DX < (int16_t)LIGHTS_EYE) && (int16_t)CX > (int16_t)LIGHTS_EYE)", "        if (!((int16_t)DX <= (int16_t)LIGHTS_EYE) && (int16_t)CX > (int16_t)LIGHTS_EYE)"),
    ("al-row-neg", "        if (!((int16_t)DX > (int16_t)LIGHTS_EYE || (int16_t)CX > (int16_t)LIGHTS_EYE))", "        if (!((int16_t)DX > (int16_t)LIGHTS_EYE))"),
    ("al-bar-one", "    if (AL <= 1)\n        return;", "    if (AL < 1)\n        return;"),
    ("al-bar-count", "    SET_AX(AX - 1);\n    imul16(BP);", "    imul16(BP);"),
    ("al-header-red", "    if (CX & 0x8000) {\n        if (!((int16_t)CX > (int16_t)LIGHTS_EYE))\n            SET_DX(0xf00f);", "    if (CX & 0x8000) {\n        if (!((int16_t)CX >= (int16_t)LIGHTS_EYE))\n            SET_DX(0xf00f);"),
    ("al-header-round", "    SET_AX(AX + BX + BX - 1);", "    SET_AX(AX + BX + BX);"),
    ("al-end-gate", "    if (M16(G + 0x1204) == 0)\n        return;\n    SET_BX(M16(V(0x2070fe5e)));", "    SET_BX(M16(V(0x2070fe5e)));"),
    ("al-end-in", "        SET_BX(BX + 8);", "        SET_BX(BX + 9);"),
    ("al-seq-step", "    SET_BX(BX + DX);\n    M16(V(0x2070fe6c)) += BX;", "    M16(V(0x2070fe6c)) += BX;"),
    ("al-vasi-near", "    if (CX < M16(G + 0xce2)) {\n        SET_AX(0xf015);", "    if (CX <= M16(G + 0xce2)) {\n        SET_AX(0xf015);"),
    ("al-vasi-slope", "    SET_AX(AX > CX ? 0xf015 : 0xf00f);", "    SET_AX(AX >= CX ? 0xf015 : 0xf00f);"),
    ("al-vasi-two", "    if (M8(V(0x2070fe63)) != 1) {\n        M16(V(0x2070fe68)) += M16(V(0x2070fe6a));", "    if (M8(V(0x2070fe63)) == 2) {\n        M16(V(0x2070fe68)) += M16(V(0x2070fe6a));"),
    ("al-vasi-back", "    SET_AX(sar16(M16(V(0x2070fe6a)), 1));\n    M16(V(0x2070fe68)) -= AX;", "    SET_AX(sar16(M16(V(0x2070fe6a)), 2));\n    M16(V(0x2070fe68)) -= AX;"),
    ("al-p1-esi", "    if (M16(esi + 0x1204) != 0)\n        light_row_along();", "    if (M16(G + 0x1204) != 0)\n        light_row_along();"),
    ("al-p1-one", "    if (CX == 0) {\n        light_point();\n        SET_DX(BX);", "    if (CX == 0) {\n        light_point();\n        SET_DX(AX);"),
    ("al-rows-fifth", "        if (SI == 3) {\n            SET_AX(bar_x);", "        if (SI == 4) {\n            SET_AX(bar_x);"),
    ("al-bar-back", "        SET_BX(sar16(BP, 3));\n        SET_DX(DX + BX);\n        SET_DX(DX - BP);", "        SET_BX(sar16(BP, 2));\n        SET_DX(DX + BX);\n        SET_DX(DX - BP);"),
    ("al-p6-seven", "        if (SI == 0x14 && M8(V(0x2070fe61)) == 7) {", "        if (SI == 0x13 && M8(V(0x2070fe61)) == 7) {"),
    ("al-p6-sixth", "            sixth = DX;", "            sixth = DX + BP;"),
    ("al-p9-first", "    SET_BX(first);\n}", "    SET_BX(first + 1);\n}"),
    ("al-p10-spacing", "    SET_BP(BP << 3);\n    SET_CX(DX);", "    SET_BP(BP << 2);\n    SET_CX(DX);"),
    ("al-pattern-max", "    if ((int32_t)ebx >= 0 && ebx <= 9)", "    if ((int32_t)ebx >= 0 && ebx <= 8)"),
    ("al-header-flag", "    eax = M8(V(0x2070fe60)) & 1 ? V(0x2070fe82) : V(0x2070fe96);", "    eax = M8(V(0x2070fe60)) & 2 ? V(0x2070fe82) : V(0x2070fe96);"),
    ("al-127e", "        M16(G + 0x127e) = 0xffff;", "        M16(G + 0x127e) = 0xff00;"),
    ("al-view-heading", "    M16(edi + 0x5d2) = DX;\n    transform_turn();", "    M16(edi + 0x5d2) = DX + 1;\n    transform_turn();"),
    ("al-view-back", "    M32(eax + 0x5d0) = edx;\n    M16(V(0x206f9196)) -= 1;", "    M32(eax + 0x5d0) = edx;"),
    ("tile-seed", "    M16(V(0x206fdc08)) = 0;\n}", "    M16(V(0x206fdc08)) = 1;\n}"),
    ("tile-lcg", "* 0x343fdu + 0x269ec3u;", "* 0x343fdu + 0x269ec5u;"),
    ("tile-height-edge", "    else if (DX == 0)\n        bit = 0x04;", "    else if (DX == 0)\n        bit = 0x40;"),
    ("tile-height-add", "        SET_AL(AL + AH);\n        ebx = AL;", "        SET_AL(AL ^ AH);\n        ebx = AL;"),
    ("tile-step", "        M32(V(0x206fd940)) = eax;", "        M32(V(0x206fd940)) = eax + 1;"),
    ("tile-floor-height", "            (int16_t)M16(edi + 0xce2) <= (int16_t)M16(V(0x206fdbfa))) {", "            (int16_t)M16(edi + 0xce2) < (int16_t)M16(V(0x206fdbfa))) {"),
    ("tile-vertex-word", "            SET_DX((p >> 16) + M16(V(0x206fdc14)));", "            SET_DX((p >> 16) + M16(V(0x206fdc12)));"),
    ("tile-facing-sign", "    return (int32_t)ecx < 0;\n}\n\n/* A textured triangle", "    return (int32_t)ecx <= 0;\n}\n\n/* A textured triangle"),
    ("tile-uv-offset", "    vertex->c[1] = M32(V(0x206f921f)) + M32(g + 0xc94);", "    vertex->c[1] = M32(V(0x206f921f)) + M32(g + 0xc9c);"),
    ("tile-uv-width", "    vertex->c[1] = M32(V(0x206f921f)) + M32(g + 0xc94);",
     "    vertex->c[1] = M32(V(0x206f921f)) + M16(g + 0xc94);"),
    ("tile-first-word",
     "    if (first)\n        M16(V(0x206f921b)) = AX;\n    if (M16(V(0x206fdc31)) == 0)",
     "    if (first)\n        M16(V(0x206f921b)) = AX ^ 1;\n    if (M16(V(0x206fdc31)) == 0)"),
    ("tile-ret", "    M32(V(0x206fd968)) = ret;\n    observe_textured(TEXTURED_TILE_RETURN, 0, 0);\n    SET_AX(0);", "    M32(V(0x206fd968)) = ret + 1;\n    observe_textured(TEXTURED_TILE_RETURN, 0, 0);\n    SET_AX(0);"),
    ("tile-diag", "    SET_AX(AX ^ SI ^ DI);\n    base =", "    SET_AX(AX ^ SI);\n    base ="),
    ("tile-whole-one", "        SET_CL(BX == 0 ? 0xf0 : 0xf3);", "        SET_CL(BX == 0 ? 0xf0 : 0xfc);"),
    ("tile-fit", "    if (AX < M16(V(0x206fdc1a)))\n        tile_grid();", "    if (AX <= M16(V(0x206fdc1a)))\n        tile_grid();"),
    ("tile-sub4", "        M16(V(0x206fd928)) = 0x40;\n        M8(V(0x206fdc1d)) = 0;", "        M16(V(0x206fd928)) = 0x40;\n        M8(V(0x206fdc1d)) = 1;"),
    ("tile-flat-colour", "    SET_AL(AH);\n    SET_AH(0x69);\n    surface_colour();", "    SET_AL(AH);\n    SET_AH(0x68);\n    surface_colour();"),
    ("tile-hex", "        hex_byte();\n        M16(V(0x206fe508)) = AX;", "        hex_byte();\n        M16(V(0x206fe508)) = AX + 1;"),
    ("tile-name-season", "        eax = (uint32_t)M16(G + 0x248) * 0xc;", "        eax = (uint32_t)M16(G + 0x248) * 0xb;"),
    ("tile-detail", "        if ((int16_t)AX < (int16_t)BP)\n            break;\n        edi += 2;", "        if ((int16_t)AX <= (int16_t)BP)\n            break;\n        edi += 2;"),
    ("tile-height48", "    M16(edi + 0x30e) = (uint16_t)(M16(edi + 0x30e) + DX + carry);", "    M16(edi + 0x30e) = (uint16_t)(M16(edi + 0x30e) + DX);"),
    ("tile-mode-55", "    case 0x11:\n    case 0x55:\n        tile_mode_11();", "    case 0x11:\n    case 0x56:\n        tile_mode_11();"),
    ("tile-33-kind", "        SET_BX(BX | 0x10);\n    ebx = BX;", "        SET_BX(BX | 0x8);\n    ebx = BX;"),
    ("tile-season-south", "            SET_AL(AL + 2);\n            SET_AX(AX & 3);", "            SET_AL(AL + 1);\n            SET_AX(AX & 3);"),
    ("tile-scatter-mask", "    if (!(M16(V(0x206fdc6d)) & AX))\n        return;", "    if (!(M16(V(0x206fdc6d)) & AX & 0xfffe))\n        return;"),
    ("tile-scatter-big", "    if (DX > 0x19) {\n        SET_SI(0x14);", "    if (DX > 0x1a) {\n        SET_SI(0x14);"),
    ("tile-scatter-eye", "    M16(G + 0x832) = 6;", "    M16(G + 0x832) = 7;"),
    ("tile-scatter-clear", "    M16(G + 0x832) = 0;\n    if ((int16_t)M16(G + 0xce2) < 0)", "    if ((int16_t)M16(G + 0xce2) < 0)"),
    ("tile-scatter-scale", "        uint32_t v = M32(edi + 0x320) << 4;", "        uint32_t v = M32(edi + 0x320) << 3;"),
    ("tile-scatter-map", "        M16(edi + 0xdca) += 1;\n        tile_scatter_grid();", "        M16(edi + 0xdca) += 2;\n        tile_scatter_grid();"),
    ("tile-lit", "        M16(V(0x206fdbfa)) = 0x10;", "        M16(V(0x206fdbfa)) = 0x11;"),
    ("tile-origin", "    M16(edi + 0xca4) = 0x8000;", "    M16(edi + 0xca4) = 0x8001;"),
    ("tile-7f", "    M16(V(0x206fdc1c)) = 2;\n    tile_scatter();", "    M16(V(0x206fdc1c)) = 1;\n    tile_scatter();"),
    ("tile-out", "    }\n    return 1;\n}\n\n/* 0x206eaeea", "    }\n    return 0;\n}\n\n/* 0x206eaeea"),
    ("tile-cofactor-heading", "    M32(edi + 0x5d2) = 0x1536;", "    M32(edi + 0x5d2) = 0x1537;"),
    ("tile-retail-word", "        if (v - D < G3D_IMAGE_SIZE)\n            v = v - D + G3D_DATA_VA;", "        (void)G3D_DATA_VA;"),
    ("tile-cell-eye", "                M16(edi + 0x832) = 2;\n        }\n    }\n}", "                M16(edi + 0x832) = 3;\n        }\n    }\n}"),
    ("rw-length-clamp", "    if (AX > 0x61a8)\n        SET_AX(0x61a8);\n    RW(0xba) = AX;", "    if (AX > 0x61a9)\n        SET_AX(0x61a9);\n    RW(0xba) = AX;"),
    ("rw-width-clamp", "    if (AX > 0x258)\n        SET_AX(0x258);\n    RW(0xbc) = AX;", "    if (AX > 0x257)\n        SET_AX(0x257);\n    RW(0xbc) = AX;"),
    ("rw-record-len", "    eax = M8(V(0x2070ebc0)) & 1 ? 0x52 : 0x40;", "    eax = M8(V(0x2070ebc0)) & 2 ? 0x52 : 0x40;"),
    ("rw-short", "    if (RW(0xba) < 0xbb8)\n        SET_AL(AL & 0xf7);", "    if (RW(0xba) <= 0xbb8)\n        SET_AL(AL & 0xf7);"),
    ("rw-narrow", "    if (RW(0xbc) < 0x1c)\n        SET_AL(AL & 0xdf);", "    if (RW(0xbc) <= 0x1c)\n        SET_AL(AL & 0xdf);"),
    ("rw-heading-op", "    if (BX != 0)\n        SET_AX(0x33);", "    if (BX > 1)\n        SET_AX(0x33);"),
    ("rw-presence", "        SET_DL(DL << 1 | (AX != 0));", "        SET_DL(DL << 1 | (AX > 1));"),
    ("rw-surface-clamp", "    if (BL > 3)\n        SET_BL(3);\n    SET_AL(0x30 + BL);", "    if (BL > 2)\n        SET_BL(2);\n    SET_AL(0x30 + BL);"),
    ("rw-surface-lights", "    if (!(AX & 1) && (M8(V(0x2070ebc3)) & 3)) {", "    if (!(AX & 1) && (M8(V(0x2070ebc3)) & 1)) {"),
    ("rw-outline-shift", "    SET_AX(AX + RW(0xdc));\n    M16(V(0x2070f09a)) = AX;\n    M16(V(0x2070f0a0)) = AX;\n    SET_AX(sar16(AX, 4));", "    SET_AX(AX + RW(0xdc));\n    M16(V(0x2070f09a)) = AX;\n    M16(V(0x2070f0a0)) = AX;\n    SET_AX(sar16(AX, 3));"),
    ("rw-detail-cap", "    if (DX > 0x28)\n        SET_DX(0x28);", "    if (DX > 0x29)\n        SET_DX(0x29);"),
    ("rw-detail-near", "    SET_BX(AX >> 3);\n    RW(0xec) = BX;", "    SET_BX(AX >> 2);\n    RW(0xec) = BX;"),
    ("rw-stripes-count", "    SET_AX(AX - 0x294);\n    a = AX;\n    SET_BX(0xc8);", "    SET_AX(AX - 0x293);\n    a = AX;\n    SET_BX(0xc8);"),
    ("rw-stripes-room", "        } while (M16(V(0x2070f25a)) < 0x50);", "        } while (M16(V(0x2070f25a)) < 0x4f);"),
    ("rw-bar-near", "    if ((int16_t)BP <= (int16_t)RW(0xec) && (int16_t)BP >= (int16_t)RW(0xee)) {", "    if ((int16_t)BP < (int16_t)RW(0xec) && (int16_t)BP >= (int16_t)RW(0xee)) {"),
    ("rw-bar-narrow", "    narrower = DX < RW(0xbc);", "    narrower = DX <= RW(0xbc);"),
    ("rw-bar-mark", "        edi += 0xc;\n        SET_AL(0x82);", "        edi += 0xc;\n        SET_AL(0x02);"),
    ("rw-pairs-step", "        SET_CX(CX + SI + DX);\n    }\n}", "        SET_CX(CX + SI);\n    }\n}"),
    ("rw-colours-lea", "        SET_AX(M16(V(0x2070ebb4) + ebx));", "        SET_AX(M16(M32(V(0x2070ebb4)) + ebx));"),
    ("rw-surface-index", "    SET_BX(0xd3);\n    while (esi != M32(V(0x2070efb4))) {", "    SET_BX(0xd4);\n    while (esi != M32(V(0x2070efb4))) {"),
    ("rw-surface-bare", "            int own = !(AL & 0x80);", "            int own = !(AL & 0x40);"),
    ("rw-arrow-small", "    if ((int16_t)BP >= (int16_t)0xfff4) {\n        PT(0x2070ec02);", "    if ((int16_t)BP > (int16_t)0xfff4) {\n        PT(0x2070ec02);"),
    ("rw-threshold-max", "    if (AX > 7) {\n        SET_AX(RW(0xe4));", "    if (AX > 6) {\n        SET_AX(RW(0xe4));"),
    ("rw-threshold-wide", "            if ((int16_t)AX < 0x18) {\n                uint16_t d = AX;", "            if ((int16_t)AX < 0x17) {\n                uint16_t d = AX;"),
    ("rw-di16", "    SET_DI(DI + 0x18);\n    SET_AL(4);", "    edi += 0x18;\n    SET_AL(4);"),
    ("rw-dash-near", "    if ((int16_t)AX <= 0x578 && (int16_t)AX >= (int16_t)0xf830)\n        SET_CX(sar16(CX, 1));", "    if ((int16_t)AX < 0x578 && (int16_t)AX >= (int16_t)0xf830)\n        SET_CX(sar16(CX, 1));"),
    ("rw-dash-max", "    if (AX > 0xa)\n        SET_AX(0xa);\n    RW(0xe0) = CX;", "    if (AX > 0x9)\n        SET_AX(0x9);\n    RW(0xe0) = CX;"),
    ("rw-scaled-carry", "    c = AX >> 15;\n    SET_AX(AX + AX);\n    SET_DX(DX + c);\n}", "    c = AX >> 15;\n    SET_AX(AX + AX);\n    SET_DX(DX + DX + c);\n}"),
    ("rw-aiming-narrow", "    if (RW(0xbc) < 0x5a) {\n        SET_CX(CX - 3);", "    if (RW(0xbc) < 0x5b) {\n        SET_CX(CX - 3);"),
    ("rw-zone-left", "            if ((int16_t)(uint16_t)(BP - AX) < 0x1c2)\n                break;", "            if ((int16_t)(uint16_t)(BP - AX) <= 0x1c2)\n                break;"),
    ("rw-zone-pairs", "    runway_bar_pairs(M16(V(0x2070ebde)) > 2 ? 2 : 1);", "    runway_bar_pairs(M16(V(0x2070ebde)) > 3 ? 2 : 1);"),
    ("rw-number-in", "        SET_BP(BP - 0xf0);\n        if (AH != 0)\n            SET_BP(BP + 0x50);", "        SET_BP(BP - 0xf0);\n        if (AH != 0)\n            SET_BP(BP + 0x40);"),
    ("rw-number-eleven", "            if (AX == 0x101)\n                SET_CL(CL + 0xd);", "            if (AX == 0x101)\n                SET_CL(CL + 0xc);"),
    ("rw-number-one", "            if (AL == 1)\n                SET_AL(0xd);", "            if (AL == 1)\n                SET_AL(1);"),
    ("rw-number-swap", "            if (AL == 0xa)\n                SET_AL(0xb);\n            else if (AL == 0xb)\n                SET_AL(0xa);", "            if (AL == 0xa)\n                SET_AL(0xb);"),
    ("rw-number-narrow", "    if (RW(0xbc) <= 0x3c) {\n        ecx = M16(V(0x2070f25a));", "    if (RW(0xbc) < 0x3c) {\n        ecx = M16(V(0x2070f25a));"),
    ("rw-reciprocal", "    SET_AL(AL + 0x12);\n    if (AL > 0x24)\n        SET_AL(AL - 0x24);", "    SET_AL(AL + 0x12);\n    if (AL >= 0x24)\n        SET_AL(AL - 0x24);"),
    ("rw-designator-swap", "    if (AH != 0 && AH != 3)\n        SET_AH(AH ^ 3);", "    if (AH != 0)\n        SET_AH(AH ^ 3);"),
    ("rw-end-header", "    if (CX != 0) {\n        SET_AL(AL & 0xfe);\n        M8(V(0x2070ebf6)) = AL;\n    }", "    if (CX != 0) {\n        SET_AL(AL & 0xfd);\n        M8(V(0x2070ebf6)) = AL;\n    }"),
    ("rw-lights-on", "        int on = (M16(edi + 0x1172) & 6) != 0;", "        int on = (M16(edi + 0x1172) & 2) != 0;"),
    ("rw-light-spacing", "    if (AX == 0)\n        SET_AX(1);\n    SET_CX(AX + 1);", "    if (AX == 0)\n        SET_AX(2);\n    SET_CX(AX + 1);"),
    ("rw-light-split", "        } while ((int16_t)BX < (int16_t)BP);\n        runway_light_edges_near();", "        } while ((int16_t)BX <= (int16_t)BP);\n        runway_light_edges_near();"),
    ("rw-light-one", "    if (CX == 1) {\n        M16(edi) = 0x37;\n        edi += 8;\n        return;\n    }", "    if (CX == 2) {\n        M16(edi) = 0x37;\n        edi += 8;\n        return;\n    }"),
    ("rw-light-bar-side", "    if (!((int16_t)DX > (int16_t)RW(0xe8)))\n        SET_AX(BP);", "    if (!((int16_t)DX >= (int16_t)RW(0xe8)))\n        SET_AX(BP);"),
    ("rw-edge-colour", "    SET_DX(M16(V(0x2070fe12) + ebx));\n    M16(V(0x2070fe18)) = DX;", "    SET_DX(M16(V(0x2070fe14) + ebx));\n    M16(V(0x2070fe18)) = DX;"),
    ("rw-zone-lights", "            SET_DX(AX + RW(0xda) - 0x76c);", "            SET_DX(AX + RW(0xda) - 0x76d);"),
    # stage 6: the CHAIN callbacks
    ("cb-scene-on", "        if (M16(edi + 0xdce) == 0)\n            M32(edi + 0x394) = 1;", "        if (M16(edi + 0xdce) == 0)\n            M32(edi + 0x394) = 2;"),
    ("cb-11ec-view", "M32(eax + 0x14) == 0 || M32(eax + 0x14) == 1)", "M32(eax + 0x14) == 0 || M32(eax + 0x14) == 2)"),
    ("cb-off-free", "        if (M32(V(0x206fd72a)) != 0) {\n            H_FREE(V(0x206fd72a));\n            M32(V(0x206fd72a)) = 0;", "        if (M32(V(0x206fd72a)) != 0) {\n            M32(V(0x206fd72a)) = 0;"),
    ("cb-724", "    if (M16(V(0x206fd724)) != 0)\n        M8(edi + 0x11ec) = 0;", "    if (M16(V(0x206fd724)) != 0)\n        M8(edi + 0x11ec) = 2;"),
    ("cb-reference", "        M32(V(0x206f916c)) = edx;\n        M16(V(0x206f916a)) = AX;\n        scene_draw();", "        M32(V(0x206f916c)) = edx + 1;\n        M16(V(0x206f916a)) = AX;\n        scene_draw();"),
    ("cb-threshold", "    if (ebx > 2)\n        ebx = 0;\n    eax = M32(V(0x206fd784)", "    if (ebx > 1)\n        ebx = 0;\n    eax = M32(V(0x206fd784)"),
    ("cb-texture-halve", "    M16(V(0x206f91b5)) >>= 1;", "    M16(V(0x206f91b5)) >>= 2;"),
    ("sc-areas-type", "        if (M8(esi) == 0x65) {", "        if (M8(esi) == 0x66) {"),
    ("sc-areas-room", "            if (ebx < 0xff8) {", "            if (ebx < 0xff0) {"),
    ("sc-areas-v", "    SET_AX(0x76);\n    M16(edi) = AX;", "    SET_AX(0x77);\n    M16(edi) = AX;"),
    ("sc-far-level", "    } while (CL != 8);", "    } while (CL != 9);"),
    ("sc-far-edge", "    eax -= M32(V(0x206fd754));\n    eax -= 8;", "    eax -= M32(V(0x206fd754));\n    eax -= 9;"),
    ("sc-near-kind", "    M16(edi + 0x3e0) = 9;", "    M16(edi + 0x3e0) = 8;"),
    ("sc-take-pad", "        M16(eax) = 0x86;\n        M8(eax + 2) = 0;", "        M16(eax) = 0x86;\n        M8(eax + 2) = 1;"),
    ("sc-take-none", "        M32(V(0x206fd825)) -= 6;", "        M32(V(0x206fd825)) -= 4;"),
    ("sc-room", "- M32(V(0x206fd825)) - 0x10;", "- M32(V(0x206fd825)) - 0xc;"),
    ("sc-far-end", "    M16(eax) = 0x48;\n    M16(eax + 2) = 0;", "    M16(eax) = 0x48;\n    M16(eax + 2) = 2;"),
    ("sc-bands-widen", "    M32(V(0x206fd6ec)) -= 0x3e8;", "    M32(V(0x206fd6ec)) -= 0x3e0;"),
    ("sc-bands-lon", "    M32(V(0x206fd6fc)) = M32(V(0x206fd6fc)) - eax - c;", "    M32(V(0x206fd6fc)) = M32(V(0x206fd6fc)) - eax;"),
    ("sc-lon-ones", "        eax = ~eax;\n        SET_CX(~CX);", "        eax = ~eax;\n        SET_CX(-CX);"),
    ("sc-swap-1169", "    M8(eax + 0x1169) = 0;", "    M8(eax + 0x1169) = 1;"),
    ("sc-rebuild-bits", "    M8(edi + 0x444) &= 0xf3;", "    M8(edi + 0x444) &= 0xf7;"),
    ("sc-abort-reset", "    FE_RESET(0);", "    FE_RESET(1);"),
    ("sc-check-dist", "    if (ebx >= M32(V(0x206fd758))) {", "    if (ebx > M32(V(0x206fd758))) {"),
    ("sc-check-pieces", "    M16(V(0x206f9176)) = 0xf;\n    M32(V(0x206fd77a)) = 1;", "    M16(V(0x206f9176)) = 0xe;\n    M32(V(0x206fd77a)) = 1;"),
    ("sc-check-view", "    if (AX != M16(V(0x206fd782)) || M16(V(0x206fd736)) == 0) {", "    if (AX != M16(V(0x206fd782))) {"),
    ("sc-once", "        M8(V(0x206f9174)) = 0;\n    }", "        M8(V(0x206f9174)) = 1;\n    }"),
    ("sc-step-now", "    if (M16(edi + 0x444) & 4) {", "    if (M16(edi + 0x444) & 0x40) {"),
    ("sc-step-20", "    if ((M16(edi + 0x444) & 8) || (M16(edi + 0x444) & 0x20)) {", "    if ((M16(edi + 0x444) & 8) || (M16(edi + 0x444) & 0x10)) {"),
    ("sc-step-a0", "        M8(V(0x206f91a0)) -= 1;", "        M8(V(0x206f91a0)) -= 2;"),
    ("sc-step-off", "        if (M32(edi + 0x390) != 2) {\n            scene_abort();", "        if (M32(edi + 0x390) != 3) {\n            scene_abort();"),
    ("sc-state2-end", "    M32(V(0x206fd77e)) = ebx;", "    M32(V(0x206fd77e)) = ebx + 2;"),
    ("sc-state2-count", "        M32(V(0x206fd825)) += M32(V(0x206fd831));\n        SET_CX(--n);", "        M32(V(0x206fd825)) += M32(V(0x206fd831));\n        SET_CX(n -= 2);"),
    ("sc-state4-areas", "    scene_areas();\n    M32(V(0x206fd77a)) = 5;", "    M32(V(0x206fd77a)) = 5;"),
    ("sc-state1-view", "    M16(V(0x206fd782)) = AX;\n    scene_alloc();", "    M16(V(0x206fd782)) = AX + 1;\n    scene_alloc();"),
    ("gr-limit", "0x2ebae40 : 0x4d3f640", "0x2ebae40 : 0x4d3f000"),
    ("gr-pieces", "                SET_DX(0x19);", "                SET_DX(0x18);"),
    ("gr-near", "                if (eax <= 0x895440)", "                if (eax < 0x895440)"),
    ("gr-ellipse", "        ebx = M32(esi + 0x30) >> 1;", "        ebx = M32(esi + 0x30) >> 2;"),
    ("gr-ellipse-lat", "        ebx = M32(esi + 0x34) >> 1;", "        ebx = M32(esi + 0x34) >> 2;"),
    ("gr-f0", "        if (AH == 0xf0) {", "        if (AH == 0xf1) {"),
    ("gr-ease", "        if ((int32_t)M32(V(0x206fd74c)) < 0) {\n            SET_AX(M16(V(0x206fd73a)));", "        if ((int32_t)M32(V(0x206fd74c)) <= 0) {\n            SET_AX(M16(V(0x206fd73a)));"),
    ("gr-matrix", "    M16(edi + 0xcf0) = 0x7fff;", "    M16(edi + 0xcf0) = 0x7ffe;"),
    ("gr-height", "M32(edi + 0x20) = edx; edx = t; }", "M32(edi + 0x20) = edx + 1; edx = t; }"),
    ("gr-bit3", "    if (M8(edi + 0x444) & 8) {\n        M16(V(0x206fd736)) = 0;", "    if (M8(edi + 0x444) & 0x10) {\n        M16(V(0x206fd736)) = 0;"),
    ("gr-step-778", "        M16(V(0x206fd778)) -= 1;", "        M16(V(0x206fd778)) -= 2;"),
    ("dr-chain", "    CHAIN_SEND(0xf, 0, 0);", "    CHAIN_SEND(0xf, 1, 0);"),
    ("dr-c90", "    M16(edi + 0xc90) = 0;\n    M8(V(0x206f9125)) = 0;\n    M16(V(0x206f90f4)) = 0;\n    drain_lists();", "    M8(V(0x206f9125)) = 0;\n    M16(V(0x206f90f4)) = 0;\n    drain_lists();"),
    ("dr-context", "        M32(V(0x206f91b7)) = eax;\n                interpret();", "        M32(V(0x206f91b7)) = 0;\n                interpret();"),
    ("dr-second", "        queue_draw(0x7fffffff, 0x80000001, 1);\n        eax = M32(V(0x206fd87c));\n        M32(V(0x206fd880)) = eax;", "        queue_draw(0x7fffffff, 0x80000001, 1);\n        eax = M32(V(0x206fd87c));\n        M32(V(0x206fd880)) = 0;"),
    ("tf-height", "> 0x17d4 ? V(0x206fe628)", "> 0x17d0 ? V(0x206fe628)"),
    ("tf-cd2", "    if (M16(edi + 0xcd2) == 0) {\n        eax = V(0x206fea4c);", "    if (M16(edi + 0xcd2) == 1) {\n        eax = V(0x206fea4c);"),
    ("tf-kind22", "    if (BL == 0x22)\n        SET_AL(AL & 0xf);", "    if (BL == 0x22)\n        SET_AL(AL & 0x7);"),
    ("tf-seven", "    if (AL == 7) {\n        eax = V(0x206fe6b2);", "    if (AL == 6) {\n        eax = V(0x206fe6b2);"),
    ("tf-dce", "    if (M16(edi + 0xdce) == 1) {\n        eax = V(0x206fe472);", "    if (M16(edi + 0xdce) != 0) {\n        eax = V(0x206fe472);"),
    ("tf-switch", "    M16(V(0x206fdc35)) = M16(edi + 0x12a4);\n    if (M16(edi + 0xdce) == 1) {", "    M16(V(0x206fdc35)) = M16(edi + 0x12a6);\n    if (M16(edi + 0xdce) == 1) {"),
    ("tf-7000", "        M16(V(0x206fdc23)) = 0x7000;", "        M16(V(0x206fdc23)) = 0x7001;"),
    ("tf-ground", "            M32(V(ground[i]) + 2) = eax;", "            M32(V(ground[i]) + 2) = eax + 1;"),
]


# Focused flat cases use separately built checkpoint instrumentation.
LEGACY_FLAT_BREAKS = [('crossing-carry',
  '    TRACE(0x206e18c0);\n    eax = 0;\n    eax = (edx & 1) << 31;',
  '    TRACE(0x206e18c0);\n    eax = 0;\n    eax = 0;'),
 ('crossing-double',
  '    p = (int64_t)((uint64_t)p << 1);            /* add eax,eax / adc edx,edx */\n'
  '    eax = (uint32_t)p;\n'
  '    edx = (uint32_t)((uint64_t)p >> 32);\n'
  '    esi += edx;',
  '    eax = (uint32_t)p;\n    edx = (uint32_t)((uint64_t)p >> 32);\n    esi += edx;'),
 ('onto-y-low-neg',
  '    M32(V(0x206f90c0)) = esi;\n    edx = (uint32_t)-(int32_t)edx;\n    M32(V(0x206f90c4)) = edx;',
  '    M32(V(0x206f90c0)) = esi;\n    M32(V(0x206f90c4)) = edx;'),
 ('onto-x-high-sub',
  '    ebx -= M32(V(0x206f90c0));\n'
  '    ebx -= M32(V(0x206f90d4));\n'
  '    edx -= M32(V(0x206f90c0));\n'
  '    ecx = M32(V(0x206f90d0));',
  '    ebx -= M32(V(0x206f90c0));\n'
  '    ebx -= M32(V(0x206f90d4));\n'
  '    edx += M32(V(0x206f90c0));\n'
  '    ecx = M32(V(0x206f90d0));'),
 ('first-outside',
  '    STORE_VERTEX(0x206f929a);\n    M8(V(0x206f92e4)) = 0;\n    if ((int32_t)edx > (int32_t)eax) {',
  '    STORE_VERTEX(0x206f929a);\n    M8(V(0x206f92e4)) = 0;\n    if ((int32_t)edx >= (int32_t)eax) {'),
 ('stage-reenter',
  '    if (M8(V(flag_out)) == 1) {                                               \\\n'
  '        if (out_test) {                                                       \\\n'
  '            STORE_VERTEX(prev);',
  '    if (M8(V(flag_out)) == 2) {                                               \\\n'
  '        if (out_test) {                                                       \\\n'
  '            STORE_VERTEX(prev);'),
 ('stage2-plane',
  'STAGE(stage2, 0x206f9238, first1, 0x206f92e5, 0x206f92ca,\n      (int32_t)y > (int32_t)eax,',
  'STAGE(stage2, 0x206f9238, first1, 0x206f92e5, 0x206f92ca,\n      (int32_t)y >= (int32_t)eax,'),
 ('emit-zero-w',
  '        eax = 0x10000;                          /* 0x206e1eb1 */',
  '        eax = 0x8000;                           /* 0x206e1eb1 */'),
 ('emit-clamp-sign',
  '    if ((int32_t)ebx > (int32_t)eax) {          /* 0x206e1ebc */\n'
  '        uint32_t neg = (int32_t)edx < 0;',
  '    if ((int32_t)ebx > (int32_t)eax) {          /* 0x206e1ebc */\n        uint32_t neg = 0;'),
 ('close-count',
  '    edi = G;                                    /* 0x206e2071 */\n    M32(edi + 0x2f0) -= 1;\n',
  '    edi = G;                                    /* 0x206e2071 */\n'),
 ('close-stage3', '        LOAD_VERTEX(0x206f923a);\n        close3();\n', ''),
 ('facet-software-y',
  '    HG2D_VERTEX(edi, edx, y, ebx);',
  '    HG2D_VERTEX(edi, edx, y, ebx);\n    return y;'),
 ('facet-reenter-result',
  '        (void)stage1(ecx);\n        LOAD_VERTEX(0x206f929a);\n        return stage1(ecx);',
  '        uint32_t crossing = stage1(ecx);\n'
  '        LOAD_VERTEX(0x206f929a);\n'
  '        (void)stage1(ecx);\n'
  '        return crossing;')]
FLAT_BREAKS = [('crossing-carry',
  'sar32(numerator, 1), numerator << 31, divisor, &remainder',
  'sar32(numerator, 1), 0, divisor, &remainder'),
 ('crossing-double',
  '(int32_t)(previous.axis - current.axis)) << 1;',
  '(int32_t)(previous.axis - current.axis));'),
 ('onto-y-low-neg',
  'ONTO_FLAT(onto_y_low, y, x, 0x206f90c0, 0x206f90c4, 1, +, -)',
  'ONTO_FLAT(onto_y_low, y, x, 0x206f90c0, 0x206f90c4, 1, +, +)'),
 ('onto-x-high-sub',
  'ONTO_FLAT(onto_x_high, x, y, 0x206f90c4, 0x206f90c0, 0, -, +)',
  'ONTO_FLAT(onto_x_high, x, y, 0x206f90c4, 0x206f90c0, 0, +, +)'),
 ('first-outside',
  '    store_flat(0x206f929a, vertex);\n'
  '    M8(V(0x206f92e4)) = 0;\n'
  '    if ((int32_t)vertex.x > (int32_t)vertex.depth)',
  '    store_flat(0x206f929a, vertex);\n'
  '    M8(V(0x206f92e4)) = 0;\n'
  '    if ((int32_t)vertex.x >= (int32_t)vertex.depth)'),
 ('stage-reenter',
  '    if (M8(V(flag_out)) == 1) { \\\n'
  '        if (out_test) { \\\n'
  '            store_flat(prev, vertex);',
  '    if (M8(V(flag_out)) == 2) { \\\n'
  '        if (out_test) { \\\n'
  '            store_flat(prev, vertex);'),
 ('stage2-plane',
  'STAGE(stage2, 0x206f9238, first1, 0x206f92e5, 0x206f92ca,\n'
  '      (int32_t)vertex.y > (int32_t)vertex.depth,',
  'STAGE(stage2, 0x206f9238, first1, 0x206f92e5, 0x206f92ca,\n'
  '      (int32_t)vertex.y >= (int32_t)vertex.depth,'),
 ('emit-zero-w',
  '        return emit_raw((flat_vertex){0, 0, 0x10000});',
  '        return emit_raw((flat_vertex){0, 0, 0x8000});'),
 ('emit-clamp-sign',
  'vertex.x = (int32_t)vertex.x < 0 ? 0u - vertex.depth : vertex.depth;',
  'vertex.x = vertex.depth;'),
 ('close-count',
  '    edi = G;                                    /* 0x206e2071 */\n    M32(edi + 0x2f0) -= 1;\n',
  '    edi = G;                                    /* 0x206e2071 */\n'),
 ('close-stage3',
  '        vertex = load_flat(0x206f923a);\n        mirror_flat(vertex);\n        close3(vertex);\n',
  ''),
 ('facet-software-y',
  '    HG2D_VERTEX(edi, vertex.x, vertex.y, vertex.depth);',
  '    HG2D_VERTEX(edi, vertex.x, vertex.y, vertex.depth);\n    return vertex.y;'),
 ('facet-reenter-result',
  '        (void)stage1(intersection);\n'
  '        vertex = load_flat(0x206f929a);\n'
  '        mirror_flat(vertex); observe_flat(4, 0x206f929a, 0);\n'
  '        return stage1(vertex);',
  '        uint32_t first_result = stage1(intersection);\n'
  '        vertex = load_flat(0x206f929a);\n'
  '        mirror_flat(vertex); observe_flat(4, 0x206f929a, 0);\n'
  '        (void)stage1(vertex);\n'
  '        return first_result;'),
 ('flat-quotient-ebp',
  '    ebp = quotient;\n    observe_flat(0x206e18ca',
  '    observe_flat(0x206e18ca'),
 ('flat-reenter-stale', '        vertex = load_flat(prev);', '        vertex = intersection;'),
 ('flat-raw-clamp',
  '        (void)emit_raw(vertex);\n        return;',
  '        (void)emit(vertex);\n        return;'),
 ('flat-close-stale-pair',
  '    observe_flat(0x206e20ea, 0, 0);',
  '    ecx = flat_writer_ecx; edx = flat_writer_edx;\n    observe_flat(0x206e20ea, 0, 0);'),
 ('flat-close-skip-y-low', '        close3(vertex);', '        (void)close3;'),
 ('flat-loop-stack-leak',
  '        FLAT_EDGE(0x206f1a03, 0);',
  '        FLAT_EDGE(0x206f1a03, 4);'),
 ('flat-loop-signed-branch',
  '    } while (counter != 0);\n    FLAT_EDGE(0x206f1a12, 0);',
  '    } while ((int32_t)counter > 0);\n    FLAT_EDGE(0x206f1a12, 0);')]

LEGACY_REENTER_CALL = (
    "        (void)next(ecx);".ljust(78) + "\\\n"
    "        LOAD_VERTEX(prev); observe_flat(4, prev, 0);"
)

LEGACY_FLAT_OVERRIDES = [
    ("facet-reenter-result",
     "        (void)stage1(ecx);\n"
     "        LOAD_VERTEX(0x206f929a); observe_flat(4, 0x206f929a, 0);\n"
     "        return stage1(ecx);",
     "        uint32_t first_result = stage1(ecx);\n"
     "        LOAD_VERTEX(0x206f929a); observe_flat(4, 0x206f929a, 0);\n"
     "        (void)stage1(ecx);\n"
     "        return first_result;"),
    ("flat-quotient-ebp",
     "    ebp = eax;\n"
     "    observe_flat(0x206e18ca, numerator, ebx);\n"
     "    ecx -= esi;\n"
     "    p = (int64_t)(int32_t)eax * (int32_t)ecx;\n"
     "    p = (int64_t)((uint64_t)p << 1);            /* add eax,eax / adc edx,edx */\n"
     "    eax = (uint32_t)p;\n"
     "    edx = (uint32_t)((uint64_t)p >> 32);\n"
     "    esi += edx;\n"
     "    ecx = eax;\n"
     "    eax = M32(V(0x206f90d4)) - M32(V(0x206f90c8));\n"
     "    p = (int64_t)(int32_t)eax * (int32_t)ebp;",
     "    uint32_t quotient = eax;\n"
     "    observe_flat(0x206e18ca, numerator, ebx);\n"
     "    ecx -= esi;\n"
     "    p = (int64_t)(int32_t)eax * (int32_t)ecx;\n"
     "    p = (int64_t)((uint64_t)p << 1);            /* add eax,eax / adc edx,edx */\n"
     "    eax = (uint32_t)p;\n"
     "    edx = (uint32_t)((uint64_t)p >> 32);\n"
     "    esi += edx;\n"
     "    ecx = eax;\n"
     "    eax = M32(V(0x206f90d4)) - M32(V(0x206f90c8));\n"
     "    p = (int64_t)(int32_t)eax * (int32_t)quotient;"),
    ("flat-reenter-stale",
     LEGACY_REENTER_CALL,
     "".join(line + " \\\n" for line in (
         "        uint32_t stale_x = edx, stale_y = ecx, stale_depth = eax, stale_esi = esi;",
         "        (void)next(ecx);",
     )) + "        edx = stale_x; ecx = stale_y; eax = stale_depth; esi = stale_esi; observe_flat(4, prev, 0);"),
    ("flat-raw-clamp",
     "        (void)emit_raw(ecx);\n        return;",
     "        (void)emit(ecx);\n        return;"),
    ("flat-close-skip-y-low", "        close3();", "        (void)close3;"),
]

# The ordinary broad suite has no extra flat instrumentation. Keep the
# inherited mutations callable there as well as in the focused manifest.
for name, before, after in FLAT_BREAKS:
    if not name.startswith("flat-"):
        BREAKS.append((name, before.replace("&remainder", "NULL").replace(
            " observe_flat(4, 0x206f929a, 0);", ""), after.replace("&remainder", "NULL").replace(
            " observe_flat(4, 0x206f929a, 0);", "")))


def entries_for_source(source_text):
    if "_g3dflb" not in source_text:
        return BREAKS
    flat = {entry[0]: entry for entry in FLAT_BREAKS}
    if "static void crossing(void)" in source_text:
        flat.update((entry[0], entry) for entry in LEGACY_FLAT_BREAKS + LEGACY_FLAT_OVERRIDES)
    return [entry for entry in BREAKS if entry[0] not in flat] + list(flat.values())


# The first odd X-high and Y-low crossings are outbound. The saved-slot
# witness is the second pass of the inbound Y-high crossing.
# Each field pins its occurrence and the retail/mutant values.
FLAT_WITNESSES = {
    "crossing-carry": ("flat-x-high-odd", ("206e18ca EBP event 0", 0x2398FE7C, 0x245AE338)),
    "crossing-double": ("flat-x-high-odd", ("00000003 Y event 0", 0x3C, 0x45)),
    "onto-x-high-sub": ("flat-x-high-odd", ("206e18ca EBP event 0", 0x2398FE7C, 0x80000001)),
    "onto-y-low-neg": ("flat-y-low-crossing", ("00000003 Y event 0", 0xFFFFFF81, 0x7F)),
    "first-outside": ("flat-x-high-equality", ("flags plane 0 event 1", 0, 1)),
    "stage2-plane": ("flat-y-high-equality", ("00000008 Y-high_flag event 0", 0, 1)),
    "stage-reenter": ("flat-reenter-reload", ("00000044 order event 1", 3, 1)),
    "emit-zero-w": ("flat-clamped-zero", ("206e1eaa depth event 0", 0x10000, 0x8000)),
    "emit-clamp-sign": ("flat-clamp-negative-x", ("206e1eaa X event 1", 0xFFFFFF80, 0x80)),
    "close-count": ("flat-close-cutoff", ("206e20fe count event 0", 0xFFFFFFFF, 0)),
    "facet-software-y": ("safe-signed-index", ("terminal ECX event 0", 0x1234, 0xB)),
    "facet-reenter-result": ("reenter-accept", ("terminal ECX event 0", 0xB, 0x67890000)),
    "flat-quotient-ebp": ("flat-x-high-odd", ("206e18ca EBP event 0", 0x2398FE7C, 0x77777777)),
    "flat-reenter-stale": ("flat-reenter-reload", ("00000004 X event 0", 0x2B, 5),
                           ("00000004 Y event 0", 0x1F, 0x80),
                           ("00000004 depth event 0", 149, 128),
                           ("206f1a0d terminal_ECX event 0", 0x762B, 0x7605)),
    "flat-raw-clamp": ("flat-raw-zero", ("206e1eaa X event 0", 4, 0),
                       ("206e1eaa Y event 0", 7, 0), ("206e1eaa depth event 0", 0, 0x10000)),
    "flat-close-stale-pair": ("flat-close-last-reload", ("206e20ea ECX event 0", 0xB, 0x7780),
                              ("206e20ea EDX event 0", 7, 0x28440044)),
    "flat-loop-stack-leak": ("count-one", ("taken loop_sp_delta event 0", 0, 0xFFFFFFFC)),
    "flat-loop-signed-branch": ("count-one-zero-high", ("target event 0", 0x206F1A02, 0x206F1A12)),
}


FLAT_MISSING_SUBMISSIONS = {
    "close-stage3": ("flat-close-y-low", 2, 1, 21, 0xFFFFFF80, 128),
    "flat-close-skip-y-low": ("flat-close-y-low", 2, 1, 21, 0xFFFFFF80, 128),
}


def flat_witness(name, output):
    if name in FLAT_MISSING_SUBMISSIONS:
        vector, position, phase, x, y, depth = FLAT_MISSING_SUBMISSIONS[name]
        witness = f"G3D flat {vector} ours missing submission {position}: phase {phase} XYZ {x:08x}/{y:08x}/{depth:08x}"
        return output.splitlines().count(witness) == 1
    if name not in FLAT_WITNESSES:
        return True
    vector, *fields = FLAT_WITNESSES[name]
    lane = "flat" if vector.startswith("flat-") else "facet"
    for field, before, after in fields:
        values = re.findall(rf"^G3D {lane} {vector} ours {re.escape(field)}: "
                            r"([0-9a-f]{2,8}) != ([0-9a-f]{2,8})$", output, re.M)
        if [(int(old, 16), int(new, 16)) for old, new in values] != [(before, after)]:
            return False
    return True


SHADED_WITNESSES = {
    "shaded-cross": "fractional-crossings",
    "shaded-count-width": "facet-count-two",
    "shaded-prev-shade": "fractional-crossings",
    "shaded-reenter-reload": "x-high-reentry-reload",
    "shaded-emit-word": "x-high-equal",
    "shaded-close-skip": "y-low-close-crossing",
}

TEXTURED_WITNESSES = {
    "textured-cross-v": "fractional-crossings",
    "textured-cross-u": "fractional-crossings",
    "textured-cross-v2": "fractional-crossings",
    "textured-reenter-reload": "x-high-reentry-reload",
    "textured-close-input": "y-low-close-crossing",
    "textured-raw-clamp": "raw-indexed",
    "textured-raw-close": "raw-indexed",
    "textured-count-width": "facet-count-one",
    "textured-count-branch": "facet-count-zero",
    "textured-pc-width": "facet-high-count-pc",
    "textured-fast-pack": "fast-face-triangle",
    "tile-uv-width": "tile-textured",
    "textured-observer-ebp": "fractional-crossings",
    "textured-intersection-ebp": "fractional-crossings",
    "textured-observer-esi": "x-high-equal",
}


ST_WITNESSES = {
    "st-cross-shade": "st-fractional-crossings",
    "st-emit-offset": "st-raw-indexed",
    "st-emit-shade": "st-raw-indexed",
    "st-point-shade": "st-facet-count-two",
    "st-close-shade": "st-close-earlier-crossing",
    "st-first-uv": "st-close-earlier-crossing",
    "st-stage2": "st-y-high-equal",
    "st-fast-depth": "st-fast-split",
    "st-fast-mid": "st-fast-split",
    "st-fast-order": "st-fast-split",
    "st-fast-shade": "st-fast-facet-triangle",
    "st-face-skip": "st-face-count-two",
    "st-cross-u": "st-fractional-crossings",
    "st-cross-v": "st-fractional-crossings",
    "st-intersection-ebp": "st-fractional-crossings",
    "st-intersection-edi": "st-fractional-crossings",
    "st-reenter-reload": "st-reenter-rewrite",
    "st-raw-clamp": "st-raw-indexed",
    "st-raw-close": "st-raw-fast",
    "st-close-input": "st-close-y-low-crossing",
    "st-count-width": "st-facet-count-one",
    "st-count-branch": "st-facet-count-zero",
    "st-pc-width": "st-facet-high-count-pc",
    "st-pc-header-carry-facet": "st-facet-header-carry-pc",
    "st-pc-header-carry-face": "st-face-header-carry-pc",
    "st-fast-gate": "st-fast-gate-bit-three",
    "st-fast-quad-pack": "st-fast-face-quad-fixed",
}

ST_INTERSECTION_FIELDS = {
    "st-intersection-ebp": "EBP",
    "st-intersection-edi": "EDI",
}


ST_PC_MARKER_WITNESSES = {
    "st-face-skip": ((36, "00481e4c"), (28, "00000000")),
}


def st_pc_marker_witness(name, output):
    if name not in ST_PC_MARKER_WITNESSES:
        return True
    vector = ST_WITNESSES[name]
    for dll, verdict, (pc, marker) in zip(("retail", "ours"), ("PASS", "DIFF"), ST_PC_MARKER_WITNESSES[name]):
        rows = re.findall(rf"^G3D st {vector} {dll}: .* pc (\d+) marker ([0-9a-f]{{8}}) "
                          rf"digest [0-9a-f]{{8}} {verdict}$", output, re.M)
        if rows != [(str(pc), marker)]:
            return False
    return True


# bin/ paths a worker copies (BREAK_JOBS): the harness and its staged retail DLLs (difftest/, with WINDOW_retail.dll),
# and what g3d-break-build links: G3D.DLL (its prerequisite) and g3d.res.
POOL_BIN = ["difftest", "G3D.DLL", "g3d.res"]
PREREQ = ["bin/difftest/" + f for f in ("g3ddiff.exe", "G3D_retail.dll", "UTIL_retail.dll", "G3D_ours.dll", "WINDOW_retail.dll")] + ["bin/g3d.res", "bin/G3D.DLL"]


def prepare(w):
    # its own copy, so a hang can be killed without touching other runs
    shutil.copy(os.path.join(w.root, "bin/difftest/g3ddiff.exe"), os.path.join(w.root, "bin/difftest/g3ddiff_break.exe"))


def one(entry, w):
    """One break rooted at w.root -> ((name, result), text)."""
    name, old, new = entry[:3]
    rec = dict(name=name, unit="g3d.c", build_exit=None, exit=None, summary=None, differ=None)
    w.rec = rec
    if old == new or source.count(old) != 1:
        return (name, "unapplied"), "%-20s cannot apply: %d matches\n" % (name, source.count(old))
    open(os.path.join(w.root, TMP), "w").write(source.replace(old, new))
    ours = os.path.join(w.root, "bin/difftest/G3D_ours.dll")
    if os.path.exists(ours):
        os.remove(ours)
    build = subprocess.run(["tools/ofs", "g3d-break-build", "G3D_SRC=" + TMP],
                           capture_output=True, text=True, cwd=w.root, env=w.env)
    rec["build_exit"] = build.returncode
    if build.returncode != 0 or not os.path.exists(ours):
        return (name, "unbuilt"), "%-20s does not build:\n%s\n" % (name, build.stderr[-2000:])
    # The destination break is compared through the real MAIN callback.
    dispatch = name == "native-drop-destination"
    args = ["maindiff.exe", str(N), "natives"] if dispatch else ["g3ddiff_break.exe", str(N)]
    prefix = "maindiff natives" if dispatch else "g3ddiff"
    summary = rf"{prefix}: {N} scenarios, (\d+) differ"
    # Wait in the runner so the Wine timeout starts only after acquiring the lock.
    lock_path = w.env.get("P19G_WINE_LOCK")
    try:
        with open(lock_path, "a") if lock_path else nullcontext() as lock:
            if lock is not None:
                fcntl.flock(lock, fcntl.LOCK_EX)
            run = subprocess.run(["wine", *args], cwd=os.path.join(w.root, "bin/difftest"),
                                 capture_output=True, text=True, errors="replace", timeout=LIMIT,
                                 env=dict(w.env, WINEDEBUG="-all"))
        last = [l for l in run.stdout.splitlines() if re.fullmatch(summary, l)]
        rec.update(exit=run.returncode, summary=last[-1] if last else None, differ=break_pool.first_differ(run.stdout))
        # only a finished comparison that reports differences is a catch: a crash, a load failure
        # or a harness guard (exit 2-6) is not, as main_breaks.py learnt from 27 hidden misses
        lane_fault = re.search(r"^G3D (?:facet fault|row fault or guard|shaded fault or guard|textured fault or guard|st fault or guard|flat fault or guard):", run.stdout, re.M) is not None
        witness = {
            "row-lookup-lost": "device-lookup",
            "row-step-tail": "step-after-lookup",
            "row-reject-tail": "reject-x-equality",
        }.get(name)
        witnessed = not witness or re.search(rf"^G3D row {witness} ours: .* DIFF$", run.stdout, re.M)
        shaded_witness = SHADED_WITNESSES.get(name)
        if shaded_witness:
            witnessed = re.search(rf"^G3D shaded {shaded_witness} ours: .* DIFF$", run.stdout, re.M)
        textured_witness = TEXTURED_WITNESSES.get(name)
        if textured_witness:
            witnessed = re.search(rf"^G3D textured {textured_witness} ours: .* DIFF$", run.stdout, re.M)
        st_witness = ST_WITNESSES.get(name)
        if st_witness:
            witnessed = re.search(rf"^G3D st {st_witness} ours: .* DIFF$", run.stdout, re.M)
            field = ST_INTERSECTION_FIELDS.get(name)
            if field:
                values = re.findall(
                    rf"^G3D st {st_witness} ours ST_INTERSECTION {field} event \d+: "
                    r"([0-9a-f]{8}) != ([0-9a-f]{8})$", run.stdout, re.M)
                witnessed = witnessed and any(expected != actual for expected, actual in values)
        completed_difference = (run.returncode == 1 and bool(last) and
                                re.search(r" [1-9][0-9]* differ$", last[-1]) is not None)
        flat_fields = flat_witness(name, run.stdout) if "_g3dflb" in source or name.startswith("facet-") else True
        caught = (not lane_fault and completed_difference and bool(witnessed) and bool(flat_fields) and
                  st_pc_marker_witness(name, run.stdout))
    except subprocess.TimeoutExpired:
        if w.pooled:
            w.kill_hang()
        run = subprocess.CompletedProcess([], 124, "hung past %d s" % LIMIT, "")
        caught = lane_fault = completed_difference = False
        last = ["hung past %d s" % LIMIT]
        rec.update(exit=124, summary=last[0])
    crashed = lane_fault or (not completed_difference and run.returncode != 0)
    same = last and last[-1] == f"{prefix}: {N} scenarios, 0 differ"
    verdict = ("caught" if caught else "CRASHED (exit %d)" % run.returncode if crashed
               else "equivalent" if len(entry) > 3 and same else "MISSED")
    evidence = w.env.get("P19G_BREAK_EVIDENCE")
    if evidence:
        evidence = os.path.join(evidence, "fields")
        os.makedirs(evidence, exist_ok=True)
        for suffix, contents in (("log", run.stdout), ("err", run.stderr), ("status", f"{run.returncode}\n")):
            with open(os.path.join(evidence, f"{name}.{suffix}"), "w") as report:
                report.write(contents)
    return (name, verdict.lower()), "%-20s %s  %s%s\n" % (name, verdict, last[0] if last else run.stdout.strip()[-200:],
                                                          "  (" + entry[3] + ")" if len(entry) > 3 and not caught else "")


# Breaks of the portable (software x87) mesh arithmetic, built as g3ddiff-meshc-run builds it.
MESH_SRC = "src/g3d/g3d_mesh.c"
PORTABLE_BREAKS = [
    ("mul64-high", "r.hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);",
     "r.hi = (p01 >> 32) + (p10 >> 32) + (mid >> 32);"),
    ("mul-normalise", "    if (p.hi >> 63)\n        e++;\n    else\n        p = shl128(p, 1);\n    return fx_round(a.s ^ b.s, e, p, 0,",
     "    if (p.hi >> 62)\n        e++;\n    else\n        p = shl128(p, 1);\n    return fx_round(a.s ^ b.s, e, p, 0,"),
]


PORTABLE_DIR = None                        # a private harness directory per invocation (mkdtemp): the shared bin/difftest is never touched
PORTABLE_LIMIT = 1800                      # seconds one portable run may take; a timeout is a miss, never a catch


def portable_build(text):
    """The two compile lines of g3ddiff-meshc-run, on text as g3d_mesh.c, into PORTABLE_DIR; True when linked."""
    import module_flags
    mf = module_flags.FLAGS
    cc = "i686-w64-mingw32-gcc"
    common = ["-std=c99", "-Os", "-Wall", "-Wextra", "-Iinclude", "-ffreestanding", "-fno-builtin",
              "-fno-asynchronous-unwind-tables", "-fomit-frame-pointer"]
    src = PORTABLE_DIR + "/g3d_mesh_break.c"
    open(src, "w").write(text)
    ours = PORTABLE_DIR + "/G3D_ours.dll"
    if os.path.exists(ours):
        os.remove(ours)
    steps = [[cc, *mf, *common, "-DFS98_PORTABLE_FP", "-DG3D_MESH_PRECISION_DEFAULT=64", "-Isrc/g3d", "-c",
              "-o", PORTABLE_DIR + "/g3d_mesh_portable.o", src],
             [cc, *mf, *common, "-fno-ipa-icf", "-Isrc/g3d", "-shared", "-nostdlib", "-Wl,--enable-stdcall-fixup",
              "-Wl,--entry=_DllMain@12", "-Wl,--disable-dynamicbase", "-Wl,--disable-nxcompat",
              "-Wl,--image-base=0x206e0000", "-o", ours, "src/g3d/g3d.c", PORTABLE_DIR + "/g3d_mesh_portable.o",
              "bin/g3d.res", "src/g3d/g3d.def", "-lkernel32", "-luser32", "-lgcc"]]
    return all(subprocess.run(s, capture_output=True).returncode == 0 for s in steps) and os.path.exists(ours)


def portable_run():
    """g3ddiff against the portable build in PORTABLE_DIR: (caught, summary line)."""
    try:
        run = subprocess.run(["wine", "g3ddiff.exe", str(N)], cwd=PORTABLE_DIR, capture_output=True, text=True,
                             errors="replace", timeout=PORTABLE_LIMIT, env=dict(os.environ, WINEDEBUG="-all"))
    except subprocess.TimeoutExpired:
        return None, "hung past %d s" % PORTABLE_LIMIT
    last = [l for l in run.stdout.splitlines() if l.startswith("g3ddiff:")]
    differ = re.search(r" ([0-9]+) differ$", last[-1]) if last else None
    if run.returncode not in (0, 1) or differ is None:
        return None, "exit %d: %s" % (run.returncode, (last[-1] if last else run.stdout.strip()[-200:]))
    return (run.returncode == 1 and int(differ.group(1)) > 0), last[-1]


def portable_main():
    """Each portable-path break must make g3ddiff (the meshc build) report differences, and only after the
    unmodified portable build has passed; all of it in PORTABLE_DIR, removed afterwards."""
    global PORTABLE_DIR
    import tempfile
    PORTABLE_DIR = tempfile.mkdtemp(prefix="difftest-portable-", dir="bin")
    try:
        shutil.copy("bin/difftest/g3ddiff.exe", PORTABLE_DIR)
        for a, b in (("orig/Modules/G3D.DLL", "G3D_retail.dll"), ("orig/Modules/UTIL.DLL", "UTIL_retail.dll"),
                     ("orig/Modules/WINDOW.DLL", "WINDOW_retail.dll")):
            shutil.copy(a, PORTABLE_DIR + "/" + b)
        source = open(MESH_SRC).read()
        if not portable_build(source):
            print("the unmodified portable build does not build")
            return 2
        ok, line = portable_run()
        print("%-14s %s  %s" % ("baseline", "passes" if ok is False else "FAILS", line))
        if ok is not False:
            return 2        # no mutant counts against a baseline that differs, hangs or crashes
        missed = []
        for name, old, new in PORTABLE_BREAKS:
            if source.count(old) != 1:
                print("%-14s cannot apply: %d matches" % (name, source.count(old)))
                missed.append(name)
                continue
            if not portable_build(source.replace(old, new)):
                print("%-14s does not build" % name)
                missed.append(name)
                continue
            caught, line = portable_run()
            print("%-14s %s  %s" % (name, "caught" if caught else "MISSED", line))
            if not caught:
                missed.append(name)
        print("%d portable breaks, %d caught; missed: %s" % (len(PORTABLE_BREAKS), len(PORTABLE_BREAKS) - len(missed),
                                                             " ".join(missed) or "none"))
        return 1 if missed else 0
    finally:
        shutil.rmtree(PORTABLE_DIR, ignore_errors=True)


def main():
    global source
    if "--portable" in sys.argv:
        return portable_main()
    # its own copy, so a hang can be killed without touching other runs
    shutil.copy("bin/difftest/g3ddiff.exe", "bin/difftest/g3ddiff_break.exe")
    with open(os.environ.get("G3D_PROBE_SOURCE") or SRC) as source_file:
        source = source_file.read()
    available = entries_for_source(source)
    missing = sorted(set(ONLY) - {entry[0] for entry in available})
    if missing:
        sys.exit("Unavailable G3D mutation(s): " + ", ".join(missing))
    entries = [entry for entry in available if not ONLY or entry[0] in ONLY]
    prereq = PREREQ
    if any(entry[0] == "native-drop-destination" for entry in entries):
        main_files = ["bin/difftest/" + file for file in
                      ("maindiff.exe", "MAIN_retail.dll", "MAIN_ours.dll", "NUMERIC_retail.dll")]
        if not all(os.path.isfile(file) for file in main_files):
            subprocess.run(["tools/ofs", "maindiff"], check=True)
        prereq = PREREQ + main_files
    results = break_pool.go("g3d", entries, one, pool_bin=POOL_BIN, prereq=prereq, prepare=prepare)
    subprocess.run(["tools/ofs", "g3ddiff"], check=True)
    missed = [n for n, r in results if r not in ("caught", "equivalent")]
    same = [n for n, r in results if r == "equivalent"]
    print("%d breaks, %d caught, %d proven equivalent (%s); missed: %s" %
          (len(results), len(results) - len(missed) - len(same), len(same), " ".join(same),
           " ".join(missed) or "none"))
    return 1 if missed else 0


if __name__ == "__main__":
    sys.exit(main())
