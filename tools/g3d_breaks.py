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
       after tools/ofs g3ddiff, with G3D_PROBE_SOURCE for focused checkpoints)
       tools/g3d_breaks.py --broad [N] [name...]  include the historical catalogue
       tools/g3d_breaks.py --portable [N]      the same for the portable mesh compiler
       (src/g3d/g3d_mesh.c, FS98_PORTABLE_FP) that g3ddiff-meshc-run builds into G3D_ours.dll
"""
import break_verdict as bv
from collections import Counter
import break_select
from contextlib import nullcontext
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import break_pool
import private_workers as private

_SEL = break_select.Sel("g3d_breaks.py", "[N] [--broad] [--line-matrix] [--jobs N] [NAME...] | [N] --portable")
_PORTABLE = _SEL.switch("--portable")
_BROAD = _SEL.switch("--broad")
_LINE_MATRIX = _SEL.switch("--line-matrix")
_PROGRAM_MATRIX = _SEL.switch("--program-matrix")
_JOBS_FLAG = _SEL.flag("--jobs")
if "--jobs" in _SEL.args:
    _SEL.die("duplicate --jobs")
if _PORTABLE and _JOBS_FLAG is not None:
    _SEL.die("--portable cannot use --jobs")
_JOBS_VALUE = _JOBS_FLAG if _JOBS_FLAG is not None else (None if _PORTABLE else os.environ.get("BREAK_JOBS") or None)
if _JOBS_VALUE is not None:
    if not re.fullmatch(r"[0-9]+", _JOBS_VALUE):
        _SEL.die("jobs must be a positive ASCII integer")
    try:
        _JOBS = int(_JOBS_VALUE)
    except ValueError:
        _SEL.die("jobs must be a positive ASCII integer")
    if not _JOBS:
        _SEL.die("jobs must be a positive ASCII integer")
else:
    _JOBS = 1
_N = _SEL.number()
N = 2000 if _N is None else _N
ONLY = _SEL.args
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
    ("import-ecx", '        "call *8(%ebp)\\n\\t"\n'
     "        \"movl %ecx, _g3d_ecx\\n\\tmovl %edx, _g3d_edx\\n\\t\"",
     '        "call *8(%ebp)\\n\\t"\n'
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


# Older and explicit producers have different spellings for some of the same
# operations. Limit those anchors to the function that owns the operation.
def surface_edit(source_text, name, function, before, after):
    definition = re.search(rf"^static [^\n]*\b{function}\([^;{{}}]*\)(?:[ \t]*/\*[^\n]*\*/)?\s*\{{", source_text, re.M)
    if definition is None:
        raise ValueError(f"{name}: missing definition of {function}")
    end = source_text.index("\n}", definition.end())
    body = source_text[definition.end():end]
    if body.count(before) != 1:
        raise ValueError(f"{name}: {body.count(before)} anchors in {function}")
    if source_text.count(before) != 1:
        prefix = source_text[definition.start():definition.end() + body.index(before)]
        before, after = prefix + before, prefix + after
    return name, before, after


# Checkpoint pins contain (variant, retail value, mutant value).
# Event and outcome pins below include the full record for the named variant.
SURFACE_WITNESSES = {
    "index-first-zext": ("indexed-negative-first-next",
        (0x206e3a6e, 0, 1, ((0, 0xfffffffe, 0xfffe), (1, 0xfffffffe, 0xfffe), (2, 0xfffffffe, 0xfffe))),
        (0x206e3aa1, 0, 1, ((0, 0x7, 0x33), (1, 0xb4, 0x33), (2, 0x7, 0x33))),
    ),
    "index-next-zext": ("indexed-negative-first-next",
        (0x206e3aef, 0, 1, ((0, 0xffffffff, 0xffff), (1, 0xffffffff, 0xffff), (2, 0xffffffff, 0xffff))),
        (0x206e3b13, 0, 4, ((0, 0x2b604, 0xf803), (1, 0xb604, 0xf803), (2, 0xb604, 0xf803))),
    ),
    "index-byte-metadata": ("indexed-negative-first-next",
        (0x206e3b13, 0, 4, ((0, 0x2b604, 0x20004), (1, 0xb604, 0x4), (2, 0xb604, 0x4))),
    ),
    "stream-next-outcode": ("stream-start-next",
        (0x206e38a0, 0, 7, ((1, 0x0, 0x4),)),
    ),
    "stream-first-copy": ("stream-start-next",
        (0x206e3822, 0, 4, ((0, 0x300000, 0x0), (1, 0x300000, 0x0))),
        (0x206e3822, 0, 5, ((0, 0xb00000, 0x0), (1, 0xb00000, 0x0))),
        (0x206e3822, 0, 6, ((0, 0x8000000, 0x0), (1, 0x8000000, 0x0))),
    ),
    "face-loop-merge": ("face-count-two",
        (0x206e40f4, 0, 0, ((0, 0x1, 0x12340001),)),
        (0xa06e40f4, 0, 2, ((0, 0x206e40f6, 0x206e40e8),)),
    ),
    "face-loop-word": ("face-count-one-edge",
        (0xa06e40f4, 0, 0, ((0, 0xffffffff, 0xffff),)),
    ),
    "face-loop-signed-branch": ("face-count-one-edge",
        (0xa06e40f4, 0, 2, ((0, 0x206e40e8, 0x206e40f6),)),
    ),
    "face-loop-stack-leak": ("face-count-one-edge",
        (0xa06e40f4, 0, 3, ((0, 0x0, 0xfffffffc),)),
    ),
    "face-skip-word": ("face-away-wide-pc",
        (0x206e4122, 0, 1, ((1, 0x1000e, 0xe),)),
    ),
    "facet-skip-word": ("facet-away-wide-pc",
        (0x206e4344, 0, 1, ((1, 0x1000c, 0xc),)),
    ),
    "plane-skip-dword": ("plane-facet-wrap-pc",
        (0x206f1a3e, 0, 1, ((0, 0x12, 0x10012),)),
        (0xa06f1a3e, 0, 0, ((0, 0x12, 0x10012),)),
    ),
    "map-dot-drop-carry": ("map-dot-carry",
        (0x206e744e, 0, 4, ((0, 0x1b5c0001, 0x1b5c0000),)),
    ),
    "face-scale-dword": ("face-scale-sign",
        (0x206e7dcd, 0, 1, ((5, 1, 0),)),
        (0x206e7dcd, 0, 5, ((1, 0xc2d90000, 0x42d90000), (2, 0xba90000, 0xf480000),
                            (5, 0x61f90000, 0xe1f90000))),
        (0x206e7dcd, 0, 7, ((1, 0xffffaf9c, 0xffffafd0), (5, 0xffffffe2, 0x15))),
    ),
    "plane-shade-dword": ("plane-facet-shade-gate",),
    "facet-gate-word": ("facet-map-no-close",
        (0x206e25f0, 0, 7, ((2, 1, 0),)),
    ),
    "surface-flag": ("surface-modifier-count",
        (0xa06e37c8, 0, 1, ((0, 0x0, 0xffff), (1, 0x0, 0xffff), (2, 0x0, 0xffff))),
        (0xa06e3960, 0, 1, ((0, 0x1, 0x0), (1, 0x1, 0x0), (2, 0x1, 0x0))),
    ),
    "shade-clamp": ("shade-word-wrap",
        (0x206e6caa, 0, 1, ((0, 0x206e8000, 0x206e0000), (1, 0x206e0002, 0x206e0000))),
    ),
    "shade-ambient": ("shade-ambient-twice",
        (0x206e6cda, 0, 3, ((0, 0x1b5c41b4, 0x1b5c4091), (1, 0x1b5ce9b4, 0x1b5cf891))),
        (0x206e6cda, 0, 7, ((0, 0x41b4, 0x4091), (1, 0xe9b4, 0xf891))),
    ),
    "map-sun": ("plane-map-alt-vector",
        (0x206e747e, 0, 2, ((1, 0x2c, 0x14), (2, 0xfff6, 0x14), (3, 0x2c, 0x14))),
        (0x206e747e, 0, 4, ((2, 0x1b5cffff, 0x1b5c0000),)),
    ),
    "plane-distance": ("separation-skip-pc",
        (0x206e7ca3, 0, 1, ((0, 0x0, 0x1),)),
        (0x206e7ca3, 0, 4, ((0, 0x0, 0xffffffff), (1, 0xffffffff, 0xfffffffe))),
        (0x206e25f0, 0, 0, ((0, 0xe, 0x12),)),
    ),
    "plane-scale": ("plane-scale-sign",
        (0x206e7ce4, 0, 2, ((1, 0x10000, 0x8000), (2, 0x2, 0x1), (3, 0x20000, 0x10000), (4, 0x0, 0x20000))),
    ),
    "face-eye-y": ("face-scale-sign",
        (0x206e7d63, 0, 3, ((0, 0xffffff3e, 0xfffffda2),)),
        (0x206e7d63, 0, 5, ((0, 0xba90000, 0x39d0000),)),
    ),
    "face-map-sbb": ("face-map-low-borrow",
        (0x206e7d0a, 0, 1, ((1, 0x1, 0x0),)),
        (0x206e7d0a, 0, 4, ((1, 0x1b5cffff, 0x1b5c0000), (2, 0x1b5c0000, 0x1b5c0001))),
    ),
    "face-skip": ("face-away-wide-pc",
        (0x206e4122, 0, 1, ((0, 0xe, 0xc), (1, 0x1000e, 0x1000c))),
        (0xa06e4122, 0, 0, ((0, 0xe, 0xc), (1, 0x1000e, 0x1000c))),
    ),
    "facet-1298": ("facet-map-no-close",),
    "separation-skip": ("separation-skip-pc",
        (0x206e25f0, 0, 0, ((0, 0xe, 0x10),)),
    ),
    "face-map-close": ("face-map-close",
        (0x206e4117, 0, 1, ((0, 0x6800, 0x1234), (1, 0x6800, 0x1234))),
    ),
}

SURFACE_INHERITED_WITNESSES = {
    "plane-facet-c90": ("plane-facet-shade-gate",
        (0x206f19e3, 0, 2, ((1, 2, 0x8001),)),
        (0xa06f19e3, 0, 1, ((1, 2, 0x8001),)),
    ),
}

SURFACE_EVENT_WITNESSES = {
    "plane-shade-dword": (
        (2, "missing", 2, 0x206e6caa, (0, 0x2000, 0xf000, 0, 0, 4, 3, 0x4321)),
        (2, "missing", 3, 0x206e6cda, (0, 0, 0xf000, 0x41b4, 0xfdb8, 4, 3, 0x41b4)),
        (3, "missing", 2, 0x206e6caa, (0, 0x2000, 0xf000, 0, 0, 4, 3, 0x4321)),
        (3, "missing", 3, 0x206e6cda, (0, 0, 0xf000, 0x41b4, 0xfdb8, 4, 3, 0x41b4)),
    ),
    "facet-gate-word": (
        (2, "extra", 16, 0x206e4315, (0x12, 0x6800, 0, 0x28440044, 0x10000, 0, 0, 0)),
    ),
    "facet-1298": (
        (0, "missing", 16, 0x206e4315, (0x12, 0x6800, 0, 0x28440044, 0, 0, 0, 0)),
        (1, "extra", 16, 0x206e4315, (0x12, 0x6800, 0, 0x28440044, 1, 0, 0, 0)),
        (2, "extra", 16, 0x206e4315, (0x12, 0x6800, 0, 0x28440044, 0x10000, 0, 0, 0)),
        (3, "missing", 16, 0x206e4315, (0x12, 0x6800, 0, 0x28440044, 0, 0, 0, 0)),
    ),
}
# Outcome pins can also require a vertex write count.
SURFACE_OUTCOME_WITNESSES = {
    "face-scale-dword": (
        (5, "retail", 1, 28, 0x19f1a733, "PASS", 2),
        (5, "ours", 0, 28, 0x19f1a733, "DIFF", 0),
    ),
    "facet-gate-word": (
        (2, "retail", 0, 26, 0x19f1a733, "PASS"),
        (2, "ours", 1, 26, 0x19f1a733, "DIFF"),
    ),
    "plane-skip-dword": (
        (0, "retail", 0, 0x1a, 0x19f1a733, "PASS"),
        (0, "ours", 0, 0x1001a, 0x18f0a632, "DIFF"),
    ),
    "face-skip": (
        (0, "retail", 0, 0xe, 0, "PASS"),
        (0, "ours", 0, 0xc, 0, "DIFF"),
        (1, "retail", 0, 0x1000e, 0, "PASS"),
        (1, "ours", 0, 0x1000c, 0, "DIFF"),
    ),
}

# The harness bounds these control-flow edits at their PC checkpoints.
SURFACE_FOCUS = {"face-skip", "plane-distance"}

# Flat anchors without equivalent plain-source edits need the flat observer.
FLAT_OBSERVER_ONLY = {"flat-close-stale-pair", "flat-loop-stack-leak"}
ENTRY_OBSERVERS = dict.fromkeys(FLAT_OBSERVER_ONLY, ("_g3dflb",))
ENTRY_OBSERVERS.update(dict.fromkeys(SURFACE_WITNESSES, ("_g3dflb", "_g3dsfb")))


def surface_entries(source_text):
    explicit = "static uint32_t face_facing_core(" in source_text
    observed = "_g3dsfb" in source_text
    entries = {}

    def add(name, function, before, after):
        entries[name] = surface_edit(source_text, name, function, before, after)

    for kind, function in (("first", "op_start_index"), ("next", "op_continue_index")):
        before = "(uint32_t)(int32_t)(int16_t)M16(operand)" if explicit else "(uint32_t)(int32_t)(int16_t)AX"
        add(f"index-{kind}-zext", function, before, "M16(operand)" if explicit else "(uint32_t)AX")

    if explicit:
        add("index-byte-metadata", "load_indexed_flat",
            "metadata = M16(entry + 12);\n"
            "    eax = (vertex.depth & 0xffff0000u) | metadata;",
            "metadata = first ? M16(entry + 12) : M8(entry + 12);\n"
            "    eax = (vertex.depth & (first ? 0xffff0000u : 0xffffff00u)) | metadata;")
        add("stream-next-outcode", "op_continue", "flat_stream_point point = decode_flat_stream(operand);",
            "flat_stream_point point = decode_flat_stream(operand);\n\n        " +
            ("outcode_a(point.vertex);" if "outcode_a(flat_vertex vertex)" in source_text else "outcode_a();"))
        add("stream-first-copy", "op_start", "        store_flat(0x206f90e4, point.vertex);\n", "")
        add("surface-flag", "op_surface", "(uint16_t)(modifier + 1u)", "modifier")
    else:
        add("index-byte-metadata", "table_next", "lods16();", "SET_AL(M8(esi));\n    esi += 2;")
        add("stream-next-outcode", "op_continue", "vertex_a_only();", "vertex_a_only();\n        outcode_a();")
        add("stream-first-copy", "op_start",
            "        eax = M32(V(0x206f90c0));\n        M32(V(0x206f90e4)) = eax;\n"
            "        eax = M32(V(0x206f90c4));\n        M32(V(0x206f90e8)) = eax;\n"
            "        eax = M32(V(0x206f90c8));\n        M32(V(0x206f90ec)) = eax;",
            "        eax = M32(V(0x206f90c8));")
        add("surface-flag", "op_surface", "M16(edi + 0x2f4) = AX;",
            "M16(edi + 0x2f4) = (uint16_t)(AX - 1u);")

    # Restore the continuation high half only on the post-next restore.
    if explicit:
        next_call = "        indexed_flat_next(index);\n"
        if observed:
            next_call += "        observe_surface(loop_pc - 2);\n"
        restore = next_call + "        esi = cursor;\n        ecx = count;"
        add("face-loop-merge", "face_vertices", restore, next_call +
            "        esi = cursor;\n        count = (ecx & 0xffff0000u) | (uint16_t)count;\n        ecx = count;")
        decrement = "        ecx = --count;\n    } while (count != 0);"
        add("face-loop-word", "face_vertices", decrement,
            "        ecx = count = (uint16_t)(count - 1u);\n    } while (count != 0);")
        add("face-loop-signed-branch", "face_vertices", "} while (count != 0);",
            "} while ((int32_t)count > 0);")
    else:
        next_call = "        table_next();\n"
        if observed:
            next_call += "        observe_surface(loop_pc - 2);\n"
        add("face-loop-merge", "face_vertices", next_call + "        esi = keep_esi, ecx = keep_ecx;",
            next_call + "        esi = keep_esi;\n        ecx = (ecx & 0xffff0000u) | (uint16_t)keep_ecx;")
        add("face-loop-word", "face_vertices", "} while (--ecx != 0);",
            "} while ((ecx = (uint16_t)(ecx - 1u)) != 0);")
        add("face-loop-signed-branch", "face_vertices", "} while (--ecx != 0);",
            "} while ((int32_t)--ecx > 0);")

    # Sample the taken edge with one extra stack word, then undo the push
    # if the observer returns. The uninstrumented source has no edge probe.
    name = "face-loop-stack-leak"
    before = "        SURFACE_EDGE(loop_pc | 0x80000000u, loop_pc - 12);"
    after = ('        __asm__ volatile("pushl $0" : : : "memory");\n' + before +
             '\n        __asm__ volatile("addl $4, %%esp" : : : "cc", "memory");')
    entries[name] = (name, before, after)

    if explicit:
        face_skip = "ecx = 2u * count + 0x10;"
        facet_skip = "eax = cursor + 2u * count;"
        plane_skip = "ecx = (uint16_t)(2u * count + 0xe);"
        add("face-skip-word", "op_face", face_skip, "ecx = (uint16_t)(2u * count + 0x10);")
        add("facet-skip-word", "op_facet", facet_skip, "eax = cursor - 0xa + (uint16_t)(0xau + 2u * count);")
        add("plane-skip-dword", "op_plane_facet", plane_skip, "ecx = 2u * count + 0xe;")
        add("face-skip", "op_face", face_skip, "ecx = 2u * count + 0xe;")
        add("plane-facet-skip", "op_plane_facet", plane_skip, "ecx = (uint16_t)(2u * count + 0xc);")
        add("shade-clamp", "shade_core", "(doubled & 0x8000) ?", "!(doubled & 0x8000) ?")
        add("plane-distance", "plane_facing_core", "- M32(plane + 6);", "- (M32(plane + 6) + 1u);")
        add("face-eye-y", "face_facing_core", "M32((scaled ? G : edi) + 0xce0)",
            "M32((scaled ? G : edi) + (scaled ? 0xce0 : 0xce4))")
        add("face-map-sbb", "face_facing_core", "SET_DX(0u - DX - borrow);", "(void)borrow;\n        SET_DX(0u - DX);")
        add("face-scale-dword", "face_facing_core", "(uint32_t)sar16(M16(face + 2), shift) << 16",
            "sar32((uint32_t)M16(face + 2) << 16, shift)")
    else:
        add("face-skip-word", "op_face", "ecx += 0x10;", "ecx = (uint16_t)(ecx + 0x10);")
        add("face-skip", "op_face", "ecx += 0x10;", "ecx += 0xe;")
        add("facet-skip-word", "op_facet", "eax = count;\n        eax += eax;\n        eax += esi;",
            "eax = esi - 0xa + (uint16_t)(0xau + 2u * count);")
        add("plane-skip-dword", "op_plane_facet", "ecx = CX;", "ecx = 2u * count + 0xe;")
        add("plane-distance", "plane_facing", "edx -= M32(esi + 6);", "edx -= M32(esi + 6) + 1u;")
        add("face-scale-dword", "face_facing", "SET_AX(sar16(M16(esi + 2), n));\n    eax <<= 16;",
            "eax = sar32((uint32_t)M16(esi + 2) << 16, n);")

    add("plane-scale", "plane_facing_core" if explicit else "plane_facing",
        "eax = sar32(eax, CL);", "eax = sar32(eax, CL + 1);")
    add("map-dot-drop-carry", "map_facing_core" if explicit else "map_facing",
        "SET_DX(DX + CX + (s1 >> 16));", "SET_DX(DX + CX);")
    add("plane-shade-dword", "op_plane_facet", "if (M16(edi + 0xcb6) == 0)",
        "if (M32(edi + 0xcb6) == 0)")
    add("facet-gate-word", "op_facet", "if (M32(edi + 0x1298) != 0)",
        "if (M16(edi + 0x1298) != 0)")
    # The surface observer sits between the doubling and its store.
    if "observe_surface(0x206f19e3);" in source_text:
        entries["plane-facet-c90"] = ("plane-facet-c90", "    SET_AX(AX + AX);\n    observe_surface(0x206f19e3);",
                                      "    observe_surface(0x206f19e3);")
    add("face-map-close", "op_face", "    if (M16(edi + 0xdca) != 0)\n        M32(edi + 0x3c0) = 0x6800;\n", "")
    for entry in BREAKS:
        if entry[0] in SURFACE_WITNESSES:
            entries.setdefault(entry[0], entry)
    return entries


# Inherited entries selected by the focused checkpoint suite.
FOCUSED_BREAKS = {
    "close-count", "close-stage3", "crossing-carry", "crossing-double",
    "emit-clamp-sign", "emit-zero-w", "facet-full-count", "facet-high-mask",
    "facet-reenter-result", "facet-software-y", "fast-12a4", "fast-depth",
    "fast-quad-order", "fast-ratio", "first-outside", "flat-close-skip-y-low",
    "flat-close-stale-pair", "flat-loop-signed-branch", "flat-loop-stack-leak", "flat-quotient-ebp",
    "flat-raw-clamp", "flat-reenter-stale", "highlight", "onto-x-high-sub",
    "onto-y-low-neg", "plane-facet-c90", "plane-facet-skip", "point-cone",
    "point-depth", "row-lookup-lost", "row-reject-tail", "row-step-tail",
    "shaded-close-skip", "shaded-count-width", "shaded-cross", "shaded-emit-word",
    "shaded-prev-shade", "shaded-reenter-reload", "st-close-input", "st-close-shade",
    "st-count-branch", "st-count-width", "st-cross-shade", "st-cross-u",
    "st-cross-v", "st-emit-offset", "st-emit-shade", "st-face-skip",
    "st-fast-depth", "st-fast-gate", "st-fast-mid", "st-fast-order",
    "st-fast-quad-pack", "st-fast-shade", "st-first-uv", "st-intersection-ebp",
    "st-intersection-edi", "st-pc-header-carry-face", "st-pc-header-carry-facet", "st-pc-width",
    "st-point-shade", "st-raw-clamp", "st-raw-close", "st-reenter-reload",
    "st-stage2", "stage-reenter", "stage2-plane", "textured-close-input",
    "textured-count-branch", "textured-count-width", "textured-cross-u", "textured-cross-v",
    "textured-cross-v2", "textured-fast-pack", "textured-intersection-ebp", "textured-next-wrap",
    "textured-observer-ebp", "textured-observer-esi", "textured-offset", "textured-pc-width",
    "textured-raw-clamp", "textured-raw-close", "textured-reenter-reload", "tile-diag",
    "tile-first-word", "tile-fit", "tile-lit", "tile-ret",
    "tile-uv-offset", "tile-uv-width",
}

# Focused controls are paired with directed fixtures.
LINE_NEW = {
    "line-index-new-sign": "index-exchange-signs",
    "line-index-old-sign": "index-exchange-signs",
    "line-save-clipped-b": "stream-cache-chain",
    "line-cache-byte": "stream-cache-chain",
    "line-mixed-priority": "line-planes",
    "line-b-swap-back": "line-planes",
}
LINE_NEW.update({
    "point-project-z-plus-one": "point-depth-repair",
    "text-point-effects": "value-text-gates",
    "row-step-sign-divisor": "row-step-width",
    "row-table-widen-end": "row-table-wrap",
    "row-mask-stride": "row-mask-tail",
})
LINE_PENDING = {}
LINE_BROAD = {
    "line-tries": "line-budget-five",
    "line-cached": "stream-cache-chain",
    "continue-gate": "stream-map-word",
    "continue-restore": "stream-cache-chain",
    "index-swap": "index-exchange-signs",
    "index-trivial": "index-common-reject",
    "start-slot": "stream-slot",
}
LINE_BROAD["point-map"] = "point-cone-edges"
LINE_BROAD_PENDING = {}
LINE_VARIANTS = {
    "stream-slot": 2,
    "stream-map-word": 3,
    "stream-cache-chain": 3,
    "index-exchange-signs": 2,
    "index-overlap": 2,
    "index-common-reject": 2,
    "line-planes": 10,
    "line-budget-five": 2,
    "line-budget-ten": 2,
    "line-raw": 2,
    "line-projected-pair": 4,
    "point-cone-edges": 9,
    "point-depth-repair": 3,
    "point-highlight-word": 3,
    "value-text-gates": 6,
    "row-step-width": 3,
    "row-table-wrap": 2,
    "row-highlight": 2,
    "row-mask-tail": 2,
}
LINE_PART2_CASES = (
    "point-cone-edges", "point-depth-repair", "point-highlight-word", "value-text-gates",
    "row-step-width", "row-table-wrap", "row-highlight", "row-mask-tail",
)
ENTRY_OBSERVERS.update(dict.fromkeys(LINE_NEW, ("_g3dlnb",)))


def line_entries(source_text):
    explicit = "static void line(line_end a, line_end b)" in source_text
    observed = "_g3dlnb" in source_text
    entries = {}

    def add(name, function, before, after):
        entries[name] = surface_edit(source_text, name, function, before, after)

    # Preserve the existing mutations' perturbations in both source forms.
    if explicit:
        add("line-both-out", "line", "    if ((a.code & b.code) != 0)\n        goto reject;\n",
            "")
        add("line-tries", "line", "budget = clipped_a ? 10 : 5;",
            "budget = clipped_a ? 10 : 4;")
        before = next(line for line in source_text.splitlines()
                      if "line_second(clipped_a ||" in line)
        add("line-cached", "line", before, "    line_second(line_project());")
        add("project-inc", "project", "    uint32_t divisor = depth + 1u;", "    uint32_t divisor = depth;")
        add("line-cache-y", "line_second", "M32(V(0x206f92ea)) = b.y;", "M32(V(0x206f92ea)) = b.x;")
        add("start-slot", "op_start", " + 0x3e70;", " + 0x3e60;")
        add("continue-gate", "op_continue", "M32(edi + 0x2ec) != 0x6900 && M16(edi + 0xdca) != 0",
            "M16(edi + 0xdca) != 0")
        add("continue-restore", "op_continue",
            "        SET_AL(M8(V(0x206f911d)));\n        M8(V(0x206f911c)) = AL;\n", "")
        add("index-swap", "op_continue_index", "    M16(V(0x206fd6ca)) = (uint16_t)index;\n", "")
        add("index-trivial", "table_line", "if (common != 0)", "if (common == 0xff)")
        add("line-index-new-sign", "op_continue_index", "uint32_t next = (uint16_t)index;",
            "uint32_t next = index;")
        add("line-index-old-sign", "op_continue_index", "uint32_t previous = (index & 0xffff0000u) | old;",
            "uint32_t previous = (uint32_t)(int32_t)(int16_t)old;")
        add("line-save-clipped-b", "op_continue", "line(a, (line_end){b.vertex, b.code});",
            "line(a, (line_end){b.vertex, b.code});\n"
            "    store_flat(0x206f90d8, load_flat(0x206f90cc));\n"
            "    M8(V(0x206f911d)) = M8(V(0x206f911e));")
        add("line-cache-byte", "line", before, before.replace("(M8(V(0x206f9120)) & 1)", "M8(V(0x206f9120))"))
        add("line-mixed-priority", "clip_line_plane", "if ((int8_t)code <= 3)",
            "if ((int8_t)code <= 3 || (code & 3))")
        add("line-b-swap-back", "clip_line_b", "    swap_ends(b.vertex, a);\n",
            "    b.vertex = a;\n")
    else:
        add("line-index-new-sign", "op_continue_index", "ebx = AX;", "ebx = (uint32_t)(int32_t)(int16_t)AX;")
        add("line-index-old-sign", "op_continue_index", "SET_AX(t);",
            "eax = (uint32_t)(int32_t)(int16_t)t;")
        add("line-save-clipped-b", "op_continue", "    line();",
            "    line();\n    store_flat(0x206f90d8, load_flat(0x206f90cc));\n"
            "    M8(V(0x206f911d)) = M8(V(0x206f911e));")
        add("line-cache-byte", "line", "if (M8(V(0x206f9120)) & 1)", "if (M8(V(0x206f9120)))")
        first = source_text.index("static void clip_line_a(void)\n{")
        second = source_text.index("static void clip_line_b(void)\n{", first)
        last = source_text.index("\n}", second) + 2
        before = source_text[first:last]
        gate = "if ((int8_t)AL <= 3)"
        assert before.count(gate) == 2
        entries["line-mixed-priority"] = ("line-mixed-priority", before,
                                           before.replace(gate, "if ((int8_t)AL <= 3 || (AL & 3))"))
        b = "    swap_ends();\n    outcode_b();"
        if observed:
            b += "\n    observe_flat(6, 1, 0);"
        add("line-b-swap-back", "clip_line_b", b, b.replace("    swap_ends();\n", ""))
        if observed:
            add("line-both-out", "line", "    if (CH != 0)\n        goto done;\n", "")
            add("line-cache-y", "line_second", "M32(V(0x206f92ea)) = edx;", "M32(V(0x206f92ea)) = ecx;")
            a = "    if (M32(edi + 0x2ec) != 0x6900 && M16(edi + 0xdca) != 0) {"
            add("continue-gate", "op_continue", a, "    if (M16(edi + 0xdca) != 0) {")
            add("continue-restore", "op_continue",
                "        SET_AL(M8(V(0x206f911d)));\n        M8(V(0x206f911c)) = AL;\n", "")
            add("index-trivial", "table_line", "if (AL != 0)", "if (AL == 0xff)")
    return entries


def point_row_entries(source):
    entries = {}
    explicit = "static uint32_t point(flat_vertex vertex)" in source
    observed = "_g3dlnb" in source

    def add(name, function, before, after):
        entries[name] = surface_edit(source, name, function, before, after)

    add("point-map", "op_point", "if (M16(edi + 0xdca) == 0)", "if (1)")
    if explicit:
        add("point-project-z-plus-one", "point", "project_point(vertex, globals)",
            "project_point((flat_vertex){vertex.x, vertex.y, vertex.depth + 1}, globals)")
        add("text-point-effects", "value_point",
            "uint32_t globals = G;\n    line_pair screen = project_point(vertex, globals);",
            "clear_point_scene_bit();\n    uint32_t globals = G;\n"
            "    line_pair screen = project_point(vertex, globals);\n    highlight_point(globals, screen);")
        add("row-step-sign-divisor", "row_steps", "uint32_t divisor = (uint16_t)(count - 1u);",
            "uint32_t divisor = (uint32_t)(int32_t)(int16_t)(count - 1u);")
        add("row-table-widen-end", "op_row_table",
            "(uint32_t)(int32_t)(int16_t)(uint16_t)((count - 1u) * 16u)", "(count - 1u) * 16u")
        add("row-mask-stride", "op_row_mask", "cursor += 1 + carry;", "cursor += 1;")
        add("point-cone", "point_in_cone", "x_bound >= (int32_t)vertex.depth",
            "x_bound > (int32_t)vertex.depth")
        add("point-depth", "point", "scale_point_depth(depth, shift, M32(globals + 0x320))",
            "{0};\n    scaled.quotient = fs98_idiv32(0, shl32(depth, shift), "
            "M32(globals + 0x320), &scaled.remainder);\n"
            "    eax = scaled.quotient;\n    edx = scaled.remainder")
        add("highlight", "highlight_colour", "? 0xf015 : 0xf000", "? 0xf014 : 0xf000")
        add("row-step-tail", "op_row_mask", "tail = current.y;",
            "if (tail == row.first)\n            tail = current.y;")
        # The X and Y reject paths share a return in the explicit point.
        add("row-reject-tail", "point", "return vertex.x;",
            "return (int32_t)(vertex.x ^ (0u - (vertex.x >> 31))) >= "
            "(int32_t)vertex.depth ? 0x800 : vertex.x;")
    else:
        add("point-project-z-plus-one", "point",
            "{ uint32_t t = ebp; ebp = ebx; ebx = t; }",
            "{ uint32_t t = ebp; ebp = ebx; ebx = t + 1; }")
        add("text-point-effects", "value_point", "    edi = G;",
            "    M8(M32(V(0x206f9161))) &= 0x7f;\n    edi = G;")
        original = entries["text-point-effects"]
        start = source.index("static void value_point(void)")
        end = source.index("\n}", start)
        before = source[start:end]
        after = before.replace("    edi = G;", "    M8(M32(V(0x206f9161))) &= 0x7f;\n    edi = G;")
        after = after.replace("    ebx = eax;\n", """    ebx = eax;
    if (M16(edi + 0x1286) & 0xff) {
        uint32_t b = ebx, c = ecx;
        ebx >>= 16;
        ecx >>= 16;
        highlight_colour();
        ebx = b;
        ecx = c;
    }
""")
        assert after != before and original[1] in before
        entries["text-point-effects"] = ("text-point-effects", before, after)
        add("row-step-sign-divisor", "row_steps", "ecx = CX;", "ecx = (uint32_t)(int32_t)(int16_t)CX;")
        add("row-table-widen-end", "op_row_table",
            "    SET_AX(AX - 1);\n    SET_AX(AX << 4);\n    eax = (uint32_t)(int32_t)(int16_t)AX;",
            "    eax = (ecx - 1u) * 16u;")
        add("row-mask-stride", "op_row_mask", "esi += 1 + carry;", "esi += 1;")
        if observed:
            base = "observe_line(0x206e2452);\n    if ((int32_t)eax >= (int32_t)ebp)\n        return ebx;"
            add("point-cone", "point", base, base.replace(">=", ">"))
            add("row-reject-tail", "point", base, base.replace("return ebx;", "return 0x800;"))
            add("point-depth", "point", "\n        div32(ecx);", "\n        idiv32(ecx);")
    return entries


# Checkpoint pins are (variant, phase, occurrence, field, CD value, mutant value).
LINE_FIELDS = {
    "point-project-z-plus-one": (
        (0, 0x206e24d7, 0, 1, 0x002b0000, 0x002af783),
        (0, 0x206e253f, 0, 2, 0x0000002b, 0x0000002a),
    ),
    "row-step-sign-divisor": (
        (0, 0x206e4049, 0, 1, 0x00000000, 0xffff0000),
        (0, 0x206e4049, 0, 4, 0xfffffffe, 0x00020000),
    ),
    "row-table-widen-end": (
        (0, 0x206e3f9f, 0, 2, 0x000000f0, 0x000100f0),
        (0, 0x206e3ff8, 0, 2, 0x000000f0, 0x000100f0),
    ),
    "row-mask-stride": (
        (0, 0x206e3f58, 8, 1, 0x00000027, 0x00000026),
    ),
    "line-index-new-sign": (
        (0, 0x206e3b4b, 0, 1, 0x00080020, 0xfff80020),
        (0, 0x206e2432, 0, 2, 0x002ed86f, 0x002d1e41),
    ),
    "line-index-old-sign": (
        (0, 0x206e3b29, 0, 1, 0xfff00010, 0x10),
        (1, 0x206e3b29, 0, 1, 0x80010, 0xfff80010),
        (1, 0x206e2432, 0, 4, 0x002c6d61, 0x002b6412),
    ),
    "line-save-clipped-b": (
        (0, 0x206e3903, 0, 2, 4, 0),
        (0, 0x206e38f4, 1, 1, 0x0c000000, 0x076aaaaa),
        (0, 0x206e2432, 1, 5, 0x0038c817, 0x00383c67),
    ),
    "line-cache-byte": (
        (1, 0x206e2432, 0, 4, 0x00120093, 0x0027cb4b),
        (1, 0x206e2432, 0, 5, 0x00245678, 0x00304dce),
    ),
    "line-mixed-priority": (
        (8, 0x206e16e7, 1, 1, 0xffffffac, 0xffffffaa),
        (8, 0x206e16e7, 1, 7, 9, 0xa),
        (8, 0x206e2432, 0, 4, 0x00155a5b, 0x001522cc),
    ),
    "line-b-swap-back": (
        (4, 0x206e170a, 0, 1, 3, 0xffffff9a),
        (4, 0x206e170a, 0, 4, 0xffffff9a, 3),
        (4, 0x206e2432, 0, 2, 0x00122f3a, 0x00258f0f),
    ),
    "line-tries": ((0, 0x206e2206, 0, 7, 0x000f0005, 0x000f0004),),
    "line-cached": ((1, 0x206e2432, 0, 4, 0x00120093, 0x0027cb4b),),
    "continue-restore": ((0, 0x206e38f4, 1, 4, 4, 0),),
    "index-swap": ((0, 0x206e3ae9, 0, 3, 0x8002, 1),),
    "index-trivial": ((0, 0x206e3b80, 0, 7, 0x00040407, 0x00040400),),
    "start-slot": ((0, 0x206e3888, 0, 7, 0x3e70, 0x3e60),),
}

# When a branch removes a checkpoint, pin the missing event in its entirety.
LINE_EVENTS = {
    "row-mask-stride": (
        (0, "missing", 19, 0x206e2452, (0, 0, 0, 0, 0xc0, 0x800, 0, 0)),
    ),
    "point-map": (
        (7, "extra", 0, 0x206e2452, (0, 0, 0, 0, 0, 0x800, 0, 0)),
        (7, "extra", 2, 0x206e2485, (0, 0xfffffff3, 0, 0, 0, 0, 0, 0)),
    ),
    "continue-gate": (
        (1, "missing", 1, 0x206e38c3, (1, 0xf, 0x1d, 0x65, 0x100, 0, 0, 0)),
    ),
    "line-mixed-priority": (
        (8, "missing", 13, 0x206e1978, (8, 0xffffff2d, 0xc9, 0x65, 0x17, 0x11, 0x67, 0x90a)),
    ),
    "line-cache-byte": (
        (1, "missing", 8, 0x206e2335, (8, 2, 0, 0, 0, 0, 0, 0)),
        (1, "extra", 8, 0x206e2347, (8, 2, 0, 0, 0, 0, 0, 0)),
    ),
}


def line_witness_rows(name):
    case = (LINE_NEW | LINE_BROAD)[name]
    fields = [f"G3D line {case} variant {variant} ours checkpoint {phase:08x} "
              f"occurrence {occurrence} field {field}: {before:08x} != {after:08x}"
              for variant, phase, occurrence, field, before, after in LINE_FIELDS.get(name, ())]
    events = [f"G3D line {case} variant {variant} ours {kind} event {position} phase {phase:08x} payload "
              + " ".join(f"{word:08x}" for word in values)
              for variant, kind, position, phase, values in LINE_EVENTS.get(name, ())]
    return fields + events


# The stub only logs its arguments. The transcript tags window and GLOBAL
# pointers by role and offset, and the effects are sampled after the call.
def text_effect_witness_rows():
    case = LINE_NEW["text-point-effects"]
    args = "vpoint(win+80,0x25,0x34,0x924,G+188,0x91a1)"
    return [
        f"G3D line {case} variant {variant} {side} text effects: scene {scene} "
        f"colour {colour} highlight {highlight}; submitted: {args}"
        for variant in (1, 2)
        for side, scene, colour, highlight in (("retail", "e5", "00006900", "1212"),
                                               ("ours", "65", "0000f015", "00ff"))
    ]


def line_witness(name, output):
    rows = output.splitlines()
    pins = line_witness_rows(name)
    if name == "text-point-effects":
        pins += text_effect_witness_rows()
        if not all(re.search(rf"^G3D line value-text-gates variant {variant} ours: .* DIFF$", output, re.M)
                   for variant in (1, 2)):
            return False
    return bool(pins) and all(rows.count(pin) == 1 for pin in pins)


def line_lane(output, focus=None):
    summaries = re.findall(r"^G3D line directed: (\d+) cases, (\d+) differ, (\d+) faults$", output, re.M)
    if len(summaries) != 1:
        return False
    cases, differ, faults = map(int, summaries[0])
    variants = {focus: LINE_VARIANTS[focus]} if focus else LINE_VARIANTS
    expected = {(name, str(variant), side) for name, count in variants.items()
                for variant in range(count) for side in ("retail", "ours")}
    rows = re.findall(r"^G3D line ([\w-]+) variant (\d+) (retail|ours): "
                      r"events \d+ draws \d+ pc \d+ marker [\da-f]{8} (PASS|DIFF)$", output, re.M)
    headers = re.findall(r"^G3D line [\w-]+ variant \d+ (?:retail|ours):", output, re.M)
    bad = {name for name, _, _, verdict in rows if verdict == "DIFF"}
    return (cases == len(variants) and differ == len(bad) and faults == 0
            and len(headers) == len(rows) == len(expected) and {row[:3] for row in rows} == expected
            and all(row[-1] == "PASS" for row in rows if row[2] == "retail"))


TRANSFORM_MUTATIONS = {
    "norm-absolute": "norm-boundaries",
    "relative-overflow-borrow": "relative-overflow",
    "rotate16-drop-carry": "rotate16-order",
    "rotate32-round": "rotate32-order",
    "rotate32-hoist-row": "rotate32-order",
    "outcode-inclusive": "four-plane-code",
    "table-code-depth": "table-code",
    "define-zext": "define-signed",
    "define-fresh-code": "define-signed",
    "colour-snapshot-xyz": "colour-overlap",
    "ground-count-word": "ground-stride",
    "shaded-wrong-stride": "shaded-stride",
}
TRANSFORM_BROAD = dict.fromkeys(("norm-clamp", "norm-clamp-edge", "norm-shift", "norm-zero"),
                               "norm-boundaries")

# Witnesses are full exact field pairs from the focused fixture. Keep
# identity and mutation edits independent of the observer implementation.
TRANSFORM_VARIANTS = {
    "stream-decode": 2, "relative-overflow": 6, "norm-boundaries": 9,
    "rotate16-order": 4, "rotate32-order": 6, "four-plane-code": 8,
    "table-code": 4, "define-signed": 2, "colour-overlap": 4,
    "ground-stride": 7, "shaded-stride": 8, "light-point": 3,
}

TRANSFORM_FIELDS = {
    "norm-absolute": ((1, "shift", "5a", "19"),),
    "norm-clamp": ((2, "shift", "19", "1a"),),
    "norm-shift": ((2, "shift", "19", "18"),),
    "norm-zero": ((0, "shift", "5a", "00"),),
    "relative-overflow-borrow": ((0, "half", "00001000/00000000/00000002",
                                          "0000f000/00000000/00000002"),
                                 (0, "xyz", "08000000/00000000/00010000",
                                          "f8000000/00000000/00010000"),
                                 (0, "code", "0004", "0008")),
    "rotate16-drop-carry": ((0, "xyz", "09230400/f1c6d200/0c74aa00",
                                      "09220400/f1c6d200/0c74aa00"),),
    "rotate32-round": ((0, "x", "000150c6", "000150c7"),
                       (0, "xyz", "000150c6/fffe71d0/000292d5", "000150c7/fffe71d0/000292d5")),
    "rotate32-hoist-row": ((4, "z", "ffffcd5b", "000292d5"),
                           (4, "xyz", "000150c6/fffe71d0/ffffcd5b", "000150c6/fffe71d0/000292d5"),
                           (4, "admitted", "0", "31")),
    "outcode-inclusive": ((4, "reduction", "0400", "0404"),
                          (4, "marker", "8b000504", "8b620024"),
                          (4, "admitted", "31", "0")),
    "table-code-depth": ((3, "eax", "11110004", "11110000"),),
    "define-zext": ((0, "metadata", "4a55016d", "4a55ff13"),),
    "define-fresh-code": ((0, "metadata", "4a55016d", "4a550100"),),
    "colour-snapshot-xyz": ((0, "y", "00014000", "0001c000"),),
    "ground-count-word": ((6, "remaining", "ffffffff", "0000ffff"),),
    "shaded-wrong-stride": ((1, "marker", "8b000a01", "8b290006"), (1, "shade", "7c78", "1234"),
                            (1, "next", "00014000/00024000/00078000/7c78b3b3",
                                        "0dd14000/0ff04000/0023c000/1234b3b3")),
}

TRANSFORM_COLLATERAL = {
    "norm-absolute": (8,), "norm-shift": (3,), "norm-zero": (1,),
    "relative-overflow-borrow": (1, 2, 3, 4, 5),
    "rotate16-drop-carry": (1, 2, 3),
    "rotate32-round": (1, 2, 3, 4, 5), "rotate32-hoist-row": (5,),
    "outcode-inclusive": (0, 1, 2, 3, 6), "table-code-depth": (0, 1, 2),
    "define-zext": (1,), "define-fresh-code": (1,),
    "colour-snapshot-xyz": (), "shaded-wrong-stride": (0, 2, 3, 4, 5, 6, 7),
}


# Story 1.9g2k: the reader and 0x38 compiler interface.  Plain source edits, scored on the random corpus
# (directed `mesh:` fixtures that name each witness are not built yet; see the story's implementer notes).
MESH_MUTATIONS = {
    "next-signed-count": "0x8002 successor",
    "next-grid-product": "grid successor",
    "mesh-compile-gate": "gate bit",
    "mesh-compile-pc": "redispatch at the rewritten opcode",
    "mesh-skip-next": "successor skips two bytes",
    "mesh-fan-last": "second triangle",
    "mesh-polygon-close": "inter-polygon close",
    "mesh-first-latch": "next submission",
    "mesh-map-width": "high-byte map word",
    "mesh-handler-align": "odd PC and count",
}


def mesh_baseline_entries(source_text):
    """The same ten edits in the b0a9114 text (registers and the +0x64 service body), for the paired run."""
    if "static void op_mesh(void)" not in source_text:
        return {}
    entries = {}

    def add(name, function, before, after):
        entries[name] = surface_edit(source_text, name, function, before, after)

    add("next-signed-count", "next_instruction_body", "SET_BX(M16(eax + edi));",
        "ebx = (uint32_t)(int32_t)(int16_t)M16(eax + edi);")
    add("next-grid-product", "next_instruction_body", "ecx += edx * 4;", "ecx += (uint16_t)edx * 4;")
    add("mesh-compile-gate", "op_compile_mesh", "M8(eax + 0x12a4) & 0x10", "M8(eax + 0x12a4) & 0x08")
    note = "        observe_program(0x206e26b3, eax, ecx);\n" if "observe_program(0x206e26b3" in source_text else ""
    add("mesh-compile-pc", "op_compile_mesh", "        M16(V(0x206fd6c8)) = 0;\n" + note + "        return;",
        "        M16(V(0x206fd6c8)) = 0;\n" + note + "        M32(V(0x206f9126)) += 2;\n        return;")
    macro = "#define g3d_compile_mesh(p) g3d_mesh_compile((p), M32(V(0x206f912a)), g3d_next_instruction)"
    assert source_text.count(macro) == 1
    entries["mesh-skip-next"] = ("mesh-skip-next", macro,
        "static uint32_t FS98_STDCALL mesh_skip_two(uint32_t p) { return p + 2; }\n"
        "#define g3d_compile_mesh(p) g3d_mesh_compile((p), M32(V(0x206f912a)), mesh_skip_two)")
    add("mesh-fan-last", "op_mesh", "                last = v;\n", "")
    add("mesh-polygon-close", "op_mesh", "                        mesh_close();\n                        M16(V(0x206fd6c8)) = 0xffff;",
        "                        M16(V(0x206fd6c8)) = 0xffff;")
    add("mesh-first-latch", "mesh_vertex", "        M32(V(0x206fd6cc)) = 0;\n", "")
    add("mesh-map-width", "mesh_facing", "        if (M16(edi + 0xdca) != 0)\n            goto map;\n        goto out;",
        "        if (M8(edi + 0xdca) != 0)\n            goto map;\n        goto out;")
    add("mesh-handler-align", "op_mesh", "eax = (count + M32(V(0x206f9126)) + 0x10) & ~1u;",
        "eax = count + M32(V(0x206f9126)) + 0x10;")
    return entries


def mesh_entries(source_text):
    if "static fs98_addr mesh_end(" not in source_text:
        return mesh_baseline_entries(source_text)
    entries = {}

    def add(name, function, before, after):
        entries[name] = surface_edit(source_text, name, function, before, after)

    add("next-signed-count", "instruction_next", "uint16_t count = M16(program + (uint32_t)offset);",
        "int16_t count = M16(program + (uint32_t)offset);")
    add("next-grid-product", "instruction_next", "result.length += 4u * result.detail;",
        "result.length += 4u * (uint16_t)result.detail;")
    add("mesh-compile-gate", "op_compile_mesh", "M8(eax + 0x12a4) & 0x10", "M8(eax + 0x12a4) & 0x08")
    note = "        observe_program(0x206e26b3, eax, ecx);\n" if "observe_program(0x206e26b3" in source_text else ""
    add("mesh-compile-pc", "op_compile_mesh", "        M16(V(0x206fd6c8)) = 0;\n" + note + "        return;",
        "        M16(V(0x206fd6c8)) = 0;\n" + note + "        M32(V(0x206f9126)) += 2;\n        return;")
    add("mesh-skip-next", "mesh_successor", "return instruction_next(program, 0).address;", "return program + 2;")
    add("mesh-fan-last", "mesh_fan", "        last = current;\n", "")
    add("mesh-polygon-close", "mesh_polygons", "                mesh_close();\n                M16(V(0x206fd6c8)) = 0xffff;",
        "                M16(V(0x206fd6c8)) = 0xffff;")
    add("mesh-first-latch", "mesh_vertex", "        M32(V(0x206fd6cc)) = 0;\n", "")
    add("mesh-map-width", "mesh_facing", "        if (M16(edi + 0xdca) != 0)\n            goto map;\n        goto out;",
        "        if (M8(edi + 0xdca) != 0)\n            goto map;\n        goto out;")
    add("mesh-handler-align", "mesh_end", "(late_program + count + 0x10u) & ~1u", "late_program + count + 0x10u")
    # The inherited length edits, re-anchored on the shared successor calculation (same substitutions).
    add("length-round", "instruction_next", "((uint32_t)product + 1u) & ~1u", "(uint32_t)product + 1u")
    add("length-0x15", "instruction_next", "if (opcode == 0x15) {", "if (opcode == 0x16) {")
    add("length-top", "instruction_next", "if (opcode <= 0x93) {", "if (opcode < 0x93) {")
    add("leftover-ecx", "next_instruction_body", "    ecx = next.length;\n", "    ecx = 0;\n")
    return entries


# Named directed witnesses of the `mesh:` lane: mutation -> the exact `case:variant` rows that must DIFF on ours
# (retail rows all PASS).  Rows are address-free case/variant names from the frozen inventory.
MESH_INVENTORY = {"mesh-map-word": 6, "mesh-fans": 7, "mesh-polygons": 7, "mesh-successor": 7, "mesh-compile": 9,
                  "mesh-fans@b": 7, "mesh-polygons@b": 7, "mesh-successor@b": 7, "mesh-compile@b": 9}
MESH_NEXT_LENGTHS = ("count-8002", "grid-wrap-3fff", "grid-wrap-ffff", "grid-1-2", "grid-large", "top-opcode-93", "invalid-190",
                     "invalid-ffff", "fixed-2-2-1-count4", "neg-offset-8-n2-1", "neg-mult-8-2-n1", "zero-mult-no-read")


def _rows(case, variants):
    return {f"{case}:{v}" for v in variants}


MESH_WITNESSES = {
    "next-signed-count": {"next-lengths:count-8002"},
    "next-grid-product": {"next-lengths:grid-large"},
    "mesh-compile-gate": {"mesh-compile:0", "mesh-compile:2", "mesh-compile:3", "mesh-compile:4", "mesh-compile:5", "mesh-compile:6", "mesh-compile:7", "mesh-compile:8", "mesh-compile@b:0", "mesh-compile@b:2", "mesh-compile@b:3", "mesh-compile@b:4", "mesh-compile@b:5", "mesh-compile@b:6", "mesh-compile@b:7", "mesh-compile@b:8"},
    "mesh-compile-pc": {"mesh-compile:0", "mesh-compile:2", "mesh-compile:3", "mesh-compile:4", "mesh-compile:5", "mesh-compile:6", "mesh-compile:7", "mesh-compile:8", "mesh-compile@b:0", "mesh-compile@b:2", "mesh-compile@b:3", "mesh-compile@b:4", "mesh-compile@b:5", "mesh-compile@b:6", "mesh-compile@b:7", "mesh-compile@b:8"},
    "mesh-skip-next": {"mesh-compile:2", "mesh-compile:3", "mesh-compile@b:2", "mesh-compile@b:3"},
    "mesh-fan-last": {"mesh-compile:0", "mesh-compile:2", "mesh-compile:3", "mesh-compile:5", "mesh-compile:6", "mesh-compile:7", "mesh-compile@b:0", "mesh-compile@b:2", "mesh-compile@b:3", "mesh-compile@b:5", "mesh-compile@b:6", "mesh-compile@b:7", "mesh-fans:0", "mesh-fans:4", "mesh-fans@b:0", "mesh-fans@b:4", "mesh-successor:3", "mesh-successor:5", "mesh-successor@b:3", "mesh-successor@b:5"},
    "mesh-polygon-close": {"mesh-polygons:0", "mesh-polygons@b:0"},
    "mesh-first-latch": {"mesh-map-word:0", "mesh-map-word:1", "mesh-map-word:2", "mesh-polygons:0", "mesh-polygons:2", "mesh-polygons:4", "mesh-polygons:5", "mesh-polygons@b:0", "mesh-polygons@b:2", "mesh-polygons@b:4", "mesh-polygons@b:5", "mesh-successor:0", "mesh-successor:2", "mesh-successor:4", "mesh-successor:6", "mesh-successor@b:0", "mesh-successor@b:2", "mesh-successor@b:4", "mesh-successor@b:6"},
    "mesh-map-width": {"mesh-map-word:2", "mesh-map-word:3"},
    "mesh-handler-align": {"mesh-fans:0", "mesh-fans:2", "mesh-fans:6", "mesh-fans@b:0", "mesh-fans@b:2", "mesh-fans@b:6", "mesh-map-word:0", "mesh-map-word:1", "mesh-map-word:2", "mesh-map-word:3", "mesh-map-word:4", "mesh-map-word:5", "mesh-polygons:3", "mesh-polygons:5", "mesh-polygons@b:3", "mesh-polygons@b:5", "mesh-successor:0", "mesh-successor:1", "mesh-successor:4", "mesh-successor:5", "mesh-successor:6", "mesh-successor@b:0", "mesh-successor@b:1", "mesh-successor@b:4", "mesh-successor@b:5", "mesh-successor@b:6"},
}
# The re-anchored inherited length edits: the next-lengths rows that must differ on ours, on both trees.  Both
# product parities appear (count 4 and 8002 are even and differ for length-round, count 3 is odd and does not);
# leftover-ecx is the terminal-ECX edit and shows on every valid vector.
LENGTH_WITNESSES = {
    "length-round": {"next-lengths:count-8002", "next-lengths:fixed-2-2-1-count4"},
    "length-0x15": {"next-lengths:grid-1-2", "next-lengths:grid-large", "next-lengths:grid-wrap-3fff"},
    "length-top": {"next-lengths:top-opcode-93"},
    "leftover-ecx": {"next-lengths:count-8002", "next-lengths:fixed-2-2-1-count4", "next-lengths:grid-1-2", "next-lengths:grid-large", "next-lengths:grid-wrap-3fff", "next-lengths:grid-wrap-ffff", "next-lengths:neg-mult-8-2-n1", "next-lengths:neg-offset-8-n2-1", "next-lengths:top-opcode-93", "next-lengths:zero-mult-no-read"},
}


# Retail rows of the next-lengths vectors, frozen: (eax, ecx, edx) with eax relative to the program.
MESH_NEXT_RETAIL = {
    "count-8002": ("00008011", "00008011", "00000001"), "grid-wrap-3fff": ("00000012", "00000012", "40000000"),
    "grid-wrap-ffff": ("00000012", "00000012", "00000000"), "grid-1-2": ("0000002a", "0000002a", "00000006"),
    "grid-large": ("00080012", "00080012", "00020000"), "top-opcode-93": ("00000004", "00000004", "00000000"),
    "invalid-190": ("00000000", "00000000", "44444444"), "invalid-ffff": ("00000000", "00000000", "44444444"),
    "fixed-2-2-1-count4": ("00000002", "00000002", "00000001"),
    "neg-offset-8-n2-1": ("0000000c", "0000000c", "00000001"),
    "neg-mult-8-2-n1": ("00000006", "00000006", "ffffffff"),
    "zero-mult-no-read": ("00000000", "fffffffe", "00000000"),
}


def mesh_witness(name, output, observed):
    """True unless the observed mesh lane fails its exact occurrence inventory (every case/variant/side row once,
    every next-lengths row once with the frozen retail fields), or fails to show exactly the pinned rows
    differing on ours, reconciled with both summaries."""
    if name not in MESH_WITNESSES or not observed:
        return True
    rows = re.findall(r"^G3D mesh (mesh-[\w@-]+) variant (\d+) (retail|ours): .* (PASS|DIFF)$", output, re.M)
    nrows = re.findall(r"^G3D mesh next-lengths ([\w-]+) (retail|ours): eax ([0-9a-f]{8}) ecx ([0-9a-f]{8}) "
                       r"edx ([0-9a-f]{8}) esp 0 (PASS|DIFF)$", output, re.M)
    want = Counter((c, str(v), side) for c, n in MESH_INVENTORY.items() for v in range(n) for side in ("retail", "ours"))
    nwant = Counter((n, side) for n in MESH_NEXT_LENGTHS for side in ("retail", "ours"))
    if Counter((c, v, side) for c, v, side, _ in rows) != want or Counter((n, side) for n, side, *_ in nrows) != nwant:
        return False
    if any(v != "PASS" for *_, side, v in rows if side == "retail"):
        return False
    for n, side, eax, ecx, edx, verdict in nrows:
        if side == "retail" and (verdict != "PASS" or (eax, ecx, edx) != MESH_NEXT_RETAIL[n]):
            return False
        if side == "ours" and (verdict == "PASS") != ((eax, ecx, edx) == MESH_NEXT_RETAIL[n]):
            return False                      # a DIFF row must show a different field, a PASS row the same ones
    differing = ({f"{c}:{i}" for c, i, side, v in rows if side == "ours" and v == "DIFF"}
                 | {f"next-lengths:{n}" for n, side, *_, v in nrows if side == "ours" and v == "DIFF"})
    cases = {w.split(":")[0] for w in differing}
    ndiff = len([w for w in differing if w.startswith("next-lengths")])
    summary = re.findall(r"^G3D mesh directed: (\d+) cases, (\d+) differ, (\d+) faults$", output, re.M)
    nsummary = re.findall(r"^G3D mesh next-lengths directed: (\d+) cases, (\d+) differ, (\d+) faults$", output, re.M)
    return (differing == MESH_WITNESSES[name]
            and summary == [(str(len(MESH_INVENTORY) + 1), str(len({c for c in cases if c != "next-lengths"})), "0")]
            and nsummary == [(str(len(MESH_NEXT_LENGTHS)), str(ndiff), "0")])


def transform_lane(output, focus=None, observer=True):
    summaries = re.findall(r"^G3D transform directed: (\d+) cases, (\d+) differ, (\d+) faults$", output, re.M)
    assert len(summaries) == 1, summaries
    cases, differences, faults = map(int, summaries[0])
    inventory = {focus: TRANSFORM_VARIANTS[focus]} if focus else TRANSFORM_VARIANTS
    expected = {(name, variant, side) for name, total in inventory.items()
                for variant in range(total - int(not observer and name in ("ground-stride", "shaded-stride")))
                for side in ("retail", "ours")}
    rows = re.findall(r"^G3D transform ([\w-]+) variant (\d+) (retail|ours): (.+) (PASS|DIFF)$",
                      output, re.M)
    fields = {}
    for name, variant, side, values, verdict in rows:
        items = values.split()
        assert len(items) % 2 == 0, (name, variant, side, values)
        assert len(items) == len(set(items[::2])) * 2, (name, variant, side)
        fields[name, int(variant), side] = dict(zip(items[::2], items[1::2]), verdict=verdict)
    assert len(fields) == len(rows) == len(expected) and fields.keys() == expected
    assert cases == len(inventory) and faults == 0
    assert all(row["verdict"] == "PASS" for (_, _, side), row in fields.items() if side == "retail")
    bad_cases = {name for (name, _, _), row in fields.items() if row["verdict"] == "DIFF"}
    assert differences == len(bad_cases), summaries
    return differences, fields


def transform_witness(name, output, observed):
    case = (TRANSFORM_MUTATIONS | TRANSFORM_BROAD)[name]
    try:
        differences, fields = transform_lane(output, case, observed)
        pins = TRANSFORM_FIELDS[name]
        allowed = {variant for variant, _, _, _ in pins} | set(TRANSFORM_COLLATERAL.get(name, ()))
        bad = {variant for (_, variant, side), row in fields.items()
               if side == "ours" and row["verdict"] == "DIFF"}
        return differences == 1 and bad <= allowed and all(
            fields[case, variant, "ours"]["verdict"] == "DIFF" and
            fields[case, variant, "retail"][field] == before and
            fields[case, variant, "ours"][field] == after for variant, field, before, after in pins)
    except (AssertionError, KeyError):
        return False


def transform_entries(source_text):
    entries = {}
    explicit = "static normalised_vertex normalise(" in source_text

    def add(name, owner, before, after):
        entries[name] = surface_edit(source_text, name, owner, before, after)

    if explicit:
        add("norm-absolute", "point_magnitude", "return value ^ sar32(value, 31);",
            "return (int32_t)value < 0 ? 0u - value : value;")
        for name, limit in (("norm-clamp", 1), ("norm-clamp-edge", 2)):
            add(name, "normalise", "bit <= 3 ? 25", f"bit <= {limit} ? 25")
        add("norm-shift", "normalise", "bit <= 3 ? 25", "bit <= 3 ? 24")
        add("norm-zero", "normalise", "result.shift = M8(V(0x206f9122));",
            "result.shift = 0; result.writes_shift = 1;")
        add("relative-overflow-borrow", "recover_half", "(difference.borrow ^ 1u)", "difference.borrow")
        add("rotate16-drop-carry", "rotate_row", "uint32_t doubled = (x + y + z) << 1;",
            "uint32_t sum = x + y + z;\n    uint32_t doubled = (sum << 1) - ((sum & 0x8000) << 1);")
        add("rotate32-round", "rotate_row32", "uint64_t sum = pair + (uint64_t)third;",
            "uint64_t sum = pair + (uint64_t)third + 0x4000;")
        add("outcode-inclusive", "outcode", "((x > high) << 2)", "((x >= high) << 2)")
        add("define-zext", "op_define_point", "(uint32_t)(int32_t)(int16_t)M16(cursor)", "M16(cursor)")
        destination = "destination"
        add("colour-word", "op_colour_point", "SET_AX(M16(V(0x206f90f0)));",
            "SET_AX(M16(V(0x206f90f2)));")
        add("define-shift", "op_define_point",
            "    SET_AL(M8(V(0x206f9122)));\n    M8(destination + 0xd) = AL;\n", "")
        first_copy = "eax = M32(V(0x206f90c0));"
        later_copy = "eax = M32(V(0x206f90c4));"
        last_copy = "eax = M32(V(0x206f90c8));"
        add("ground-count-word", "op_ground_points", "ecx = --count;", "ecx = count = (uint16_t)(count - 1u);")
        add("shaded-wrong-stride", "op_shaded_points", "cursor += 12;", "cursor += 20;")
    else:
        # Anchored on text that observer injection leaves alone.
        add("norm-zero", "normalise", "    edx = ecx;\n    if (ebx == 0)",
            "    edx = ecx;\n    if (ebx == 0)\n        M8(V(0x206f9122)) = 0;\n    if (ebx == 0)")
        anchor = ("    ecx = edx;\n    eax = ecx;\n    cdq();\n    eax ^= edx;\n"
                  "    ebx = eax;\n    eax = edi;\n    cdq();\n    eax ^= edx;\n    ebx |= eax;\n"
                  "    eax = ebp;\n    cdq();\n    eax ^= edx;\n    ebx |= eax;")
        add("norm-absolute", "normalise", anchor,
            "    ecx = edx;\n    ebx = (int32_t)edx < 0 ? 0u - edx : edx;\n"
            "    ebx |= (int32_t)edi < 0 ? 0u - edi : edi;\n"
            "    eax = (int32_t)ebp < 0 ? 0u - ebp : ebp;\n    ebx |= eax;")
        add("relative-overflow-borrow", "cmc_rcr", "((cf ^ 1) << 31)", "(cf << 31)")
        add("rotate16-drop-carry", "rotate_row", "SET_DX(DX + DX + (s >> 16));", "SET_DX(DX + DX);")
        add("rotate32-round", "rotate_row32", "eax = (uint32_t)s;\n    edx", "s += 0x4000;\n    eax = (uint32_t)s;\n    edx")
        add("outcode-inclusive", "outcode", "if ((int32_t)ebx > (int32_t)edx)",
            "if ((int32_t)ebx >= (int32_t)edx)")
        add("define-zext", "op_define_point", "eax = (uint32_t)(int32_t)(int16_t)AX;", "eax = AX;")
        destination = "edi"
        first_copy = "eax = M32(V(0x206f90c0));"
        later_copy = "eax = M32(V(0x206f90c4));"
        last_copy = "eax = M32(V(0x206f90c8));"
        if "_g3dtfb" in source_text:
            add("ground-count-word", "op_ground_points", "observe_transform_edge(--ecx,",
                "observe_transform_edge((ecx = (uint16_t)(ecx - 1u)),")
        else:
            add("ground-count-word", "op_ground_points", "} while (--ecx != 0);",
                "} while ((ecx = (uint16_t)(ecx - 1u)) != 0);")
        add("shaded-wrong-stride", "op_shaded_points", "ecx = c;\n        esi += 6;",
            "ecx = c;\n        esi += 14;")

    add("table-code-depth", "fast_outcode", "s -= 1;", "s -= 0;")
    fresh = ("int32_t x = (int32_t)M32(DEST);\n"
             "    int32_t y = (int32_t)M32(DEST + 4);\n"
             "    int32_t z = (int32_t)M32(DEST + 8);\n"
             "    int32_t low = (int32_t)(0u - (uint32_t)z);\n"
             "    SET_AL(((x < low) << 3) | ((x > z) << 2) | ((y < low) << 1) | (y > z));")
    add("define-fresh-code", "op_define_point", "SET_AL(M8(V(0x206f911c)));",
        fresh.replace("DEST", destination))
    copies = ("ebx" if not explicit else "destination")
    before = (f"{first_copy}\n    M32({copies}) = eax;\n    {later_copy}\n"
              f"    M32({copies} + 4) = eax;\n    {last_copy}")
    after = ("uint32_t x = M32(V(0x206f90c0));\n    uint32_t y = M32(V(0x206f90c4));\n"
             f"    eax = M32(V(0x206f90c8));\n    M32({copies}) = x;\n    M32({copies} + 4) = y;")
    add("colour-snapshot-xyz", "op_colour_point", before, after)

    owner_start = source_text.index("static " + ("uint32_t" if explicit else "void") + " rotate_row32(")
    reader = "static void transform_to(" if "static void transform_to(" in source_text else \
             "static flat_vertex transform_words(" if explicit else "static void point_from_words(void)"
    owner_end = source_text.index("\n}", source_text.index(reader, owner_start)) + 2
    before = source_text[owner_start:owner_end]
    after = before.replace("uint32_t row)" if explicit else "uint32_t m2)",
                           "uint32_t row, const uint32_t *input)" if explicit else
                           "uint32_t m2, const uint32_t *input)")
    split = after.index(reader)
    rotate, transform = after[:split], after[split:]
    for axis, scratch in enumerate((0x206fd210, 0x206fd214, 0x206fd218)):
        value = f"M32(V({scratch:#x}))"
        rotate = rotate.replace(value, f"input[{axis}]")
    after = rotate + transform
    first_row = "    row = rotate_row32(globals, 0);" if explicit else "    rotate_row32(0xce8, 0xcee, 0xcf4);"
    snapshot = "    uint32_t input[] = {M32(V(0x206fd210)), M32(V(0x206fd214)), M32(V(0x206fd218))};\n"
    after = after.replace(first_row, snapshot + first_row)
    after = re.sub(r"(rotate_row32\((?:globals|0x)[^\n;]+)\);", r"\1, input);", after)
    entries["rotate32-hoist-row"] = ("rotate32-hoist-row", before, after)
    if explicit:
        entries["norm-clamp-edge"] += ("bit 3 shifts by 25 in either arm",)
    return entries


# ---- the interpreter/variable/predicate lane (g2l) ----------------------------------------------
# Directed `program:` fixtures of g3ddiff (tools/difftest/g3d_program_suite.inc).  Re-anchored historical
# breaks run in a separate directed lane (--program-matrix); the 14 new controls are scored at N.
PROGRAM_TYPED = "static struct program_result interpret_program("

# name -> (before, after[, why]) on the typed (candidate) source.  The baseline keeps the BREAKS texts.
PROGRAM_CANDIDATE_EDITS = {
    "entry-drop-ecx": ("    ecx = result.return_ecx;", "    ecx = G;"),
    "entry-first-high": ("        eax |= result.pc & 0xffff0000u;", "        eax &= 0xffffu;"),
    "stop-cleared": ("        if (stop != 0) {\n            M32(PROGRAM_STOP) = 0;\n            return",
                     "        if (stop != 0) {\n            return"),
    "top-opcode": ("        if (opcode > 0x93)",
                   "        if (opcode > 0x93 || (opcode == 0x93 && invalid == PROGRAM_INVALID_OPCODE))"),
    "run-c90": ("    M16(ecx + 0xc90) = 0;\n    M16(V(0x206fd6c8)) = 0;\n}",
                "    M16(V(0x206fd6c8)) = 0;\n}"),
    "context-scale": ("    M16(V(0x206f9159)) = 0;\n    M32(V(0x206f91b7)) = context;",
                      "    M32(V(0x206f91b7)) = context;"),
    "case-bound": ("    if (index >= count)\n        index = 0xffff;", "    if (index > count)\n        index = 0xffff;"),
    "case-16bit": ("    offset_cell = opcode_pc + 8 + 2u * index;", "    offset_cell = opcode_pc + 8 + (uint16_t)(2u * index);"),
    "range-low": ("value < (int16_t)M16(at + 2)", "value <= (int16_t)M16(at + 2)"),
    "range-high": ("value > (int16_t)M16(at + 4)", "value >= (int16_t)M16(at + 4)"),
    "range-three": ("in_range(opcode_pc + 0xa) && in_range(opcode_pc + 0x10))", "in_range(opcode_pc + 0xa))"),
    "mask-length": ("    if ((mask & M16(address)) != 0)\n        delta = 8;", "    if ((mask & M16(address)) != 0)\n        delta = 6;"),
    "set-byte": ("    M16(destination) = value;\n    M32(PROGRAM_PC) = operand + 4;",
                 "    M8(destination) = (uint8_t)value;\n    M32(PROGRAM_PC) = operand + 4;"),
    "move-direction": ("    M16(destination) = M16(source);\n    M32(PROGRAM_PC) += 6;\n}\n\n/* 0x206f1c04",
                       "    M16(source) = M16(destination);\n    M32(PROGRAM_PC) += 6;\n}\n\n/* 0x206f1c04"),
    "move-unsigned": ("uint32_t source = table_variable_address(M16(esi + 4));",
                      "uint32_t source = table_variable_address((uint32_t)(int32_t)(int16_t)M16(esi + 4));",
                      "differs only for variable numbers from 0x8000, which index past the image on both sides"),
    "no-context-kept": ("    M32(V(0x206f91b7)) = saved_context;\n", ""),
    "context-end": ("    if (operand == 0)\n        M32(V(0x206f91b7)) = 0;", "    if (operand != 0)\n        M32(V(0x206f91b7)) = 0;"),
    "scale-count": ("shl32(1, 0x20u - (uint8_t)operand)", "shl32(1, 0x1fu - (uint8_t)operand)"),
    "op17-test": ("    if (M16(esi + 2) != 0)\n        drawing", "    if (M16(esi + 2) == 0)\n        drawing"),
    "mirror": ("    if (mirror == 2) {", "    if (mirror == 3) {"),
    "level-equal": ("    if (level < M16(V(0x206fd720)))", "    if (level <= M16(V(0x206fd720)))"),
    "op87-step": ("    if (M16(globals + 0xcbe) == 1)\n        M16(globals + 0xcbe) = M16(globals + 0xcbe) + 1;",
                  "    if (M16(globals + 0xcbe) == 2)\n        M16(globals + 0xcbe) = M16(globals + 0xcbe) + 1;"),
    "op81-and": ("operand & M16(globals + 0xcd0)", "operand | M16(globals + 0xcd0)"),
    "op8f-field": ("M32(globals + 0x1298) = M32(operand);", "M32(globals + 0x129c) = M32(operand);"),
    "absolute-return": ("    eax = opcode_pc + 6;\n    M32(PROGRAM_PC) = eax;", "    eax = opcode_pc + 4;\n    M32(PROGRAM_PC) = eax;"),
    "via-return": ("    dispatch_program(target, edi);\n    M32(PROGRAM_PC) = continuation;\n}",
                   "    dispatch_program(target, edi);\n    M32(PROGRAM_PC) = continuation + 2;\n}"),
    "context-add": ("    return context != 0 ? context + offset : table_variable_address(offset);",
                    "    return context != 0 ? context + offset + 2 : table_variable_address(offset);"),
    "unmapped-hook": ("    return address == G ? V(0x207087e0) : address;", "    return address == G && 0 ? V(0x207087e0) : address;"),
    "scratch-word": ("    return address == G ? V(0x207087e0) : address;", "    return address == G ? V(0x207087e2) : address;"),
    # inherited geometry rows re-anchored on the typed predicates (same substitutions)
    "separation-skip": ("    delta = behind ? skip : 0xe;", "    delta = behind ? skip : 0x10;"),
    "reject-skip": ("M32(PROGRAM_PC) += classification != 0 ? 0xc : skip;", "M32(PROGRAM_PC) += classification != 0 ? 0xe : skip;"),
    "sphere-part": ("    if ((int16_t)BX <= (int16_t)BP)\n        goto part;\n    return 2;", "    return 2;",
                    "partly in (1) becomes wholly in (2), and both callers, 0x2c and 0x34, test only for 0"),
    "library-clean": ("    if (eax != 0)\n        run_program(eax, edi);",
                      "    if (eax != 0) {\n        M32(V(0x206f9126)) = eax;\n        interpret();\n    }"),
    # new scored controls
    "fetch-byte": ("uint16_t opcode = M16(fetch_pc);", "uint16_t opcode = (uint8_t)M16(fetch_pc);"),
    "relative32-truncate": ("    uint32_t displacement = M32(operand);\n\n    esi = operand + 4;",
                            "    uint32_t displacement = (uint16_t)M32(operand);\n\n    esi = operand + 4;"),
    "nested-stop-leaks": ("    esi = operand + 2;\n    call_relative(displacement, 4, edi);",
                          "    esi = operand + 2;\n    call_relative(displacement, 4, edi);\n    M32(PROGRAM_STOP) = 1;"),
    "map-restore-depth": ("        saved_word = M16(global + 0x832);\n        M16(global + 0xdca) += 1;\n        dispatch_program(M32(PROGRAM_PC), global);\n        global = G;\n        edi = global;\n        M16(global + 0xdca) -= 1;",
                          "        saved_word = M16(global + 0x832);\n        uint16_t saved_depth = M16(global + 0xdca);\n        M16(global + 0xdca) += 1;\n        dispatch_program(M32(PROGRAM_PC), global);\n        global = G;\n        edi = global;\n        M16(global + 0xdca) = saved_depth;"),
        "range-eager-read": ("    if (in_range(opcode_pc + 0x4) && in_range(opcode_pc + 0xa) && in_range(opcode_pc + 0x10))\n        delta = 0x16;",
                         "    int first = in_range(opcode_pc + 0x4), second = in_range(opcode_pc + 0xa);\n"
                         "    int third = in_range(opcode_pc + 0x10);\n\n"
                         "    if (first && second && third)\n        delta = 0x16;"),
    "rgb-use-al": ("    M8(globals + 0xcc4) = dispatch_byte;\n    SET_AL(M8(operand + 1));\n    M8(globals + 0xcc5) = dispatch_byte;\n"
                   "    SET_AL(M8(operand + 2));\n    M8(globals + 0xcc6) = dispatch_byte;",
                   "    M8(globals + 0xcc4) = AL;\n    SET_AL(M8(operand + 1));\n    M8(globals + 0xcc5) = AL;\n"
                   "    SET_AL(M8(operand + 2));\n    M8(globals + 0xcc6) = AL;"),
    "ramp-zero-high": ("uint32_t colour = (eax & 0xffff0000u) | M16(esi + 2);", "uint32_t colour = M16(esi + 2);"),
    "weather-opcode-pointer": ("    uint32_t record = opcode_pc + 2;", "    uint32_t record = opcode_pc;"),
    "reject-index-wide": ("uint16_t offset = (uint16_t)((uint32_t)M16(cursor) << 4);", "uint32_t offset = (uint32_t)M16(cursor) << 4;"),
        "area-use-encoded-x": ("    x_bound = (uint16_t)view >> 1;", "    x_bound = M16(operand + 2) >> 1;"),
    "inside-no-exchange": ("    M32(V(0x206fd7ad)) = cursor;\n    esi = target;", "    esi = target;"),
    "size-use-abs": ("(int16_t)scale < 0 ? (uint16_t)~scale : scale;", "(int16_t)scale < 0 ? (uint16_t)-scale : scale;"),
    # anchored on the observer call that ends the observed body (the control exists only on observed source)
    "native-keep-child-pc": ("    M32(PROGRAM_PC) = continuation;\n    M32(PROGRAM_PC) += 6;\n    observe_program(0x206e37af, eax, ecx);",
                             "    M32(PROGRAM_PC) += 6;\n    observe_program(0x206e37af, eax, ecx);"),
    "native-omit-restore": ("eax = a, ecx = fetch_ecx, edx = d, ebx = b, ebp = p, esi = s, edi = i;",
                            "eax = a, edx = d, ebx = b, ebp = p, esi = s, edi = i;"),
}

# The 14 new controls on the baseline text, paired with the candidate edits above.
PROGRAM_BASELINE_EDITS = {
    "fetch-byte": ("    SET_AX(M16(eax));\n    if (AX <= 0x93) {", "    SET_AX((uint8_t)M16(eax));\n    if (AX <= 0x93) {"),
    "relative32-truncate": ("static void op_call32(void)\n{\n    uint32_t keep;\n\n    esi += 2;\n    lods32();\n",
                            "static void op_call32(void)\n{\n    uint32_t keep;\n\n    esi += 2;\n    lods32();\n    eax &= 0xffff;\n"),
    "nested-stop-leaks": ("    interpret();\n    M32(V(0x206f9126)) = keep;\n    M32(V(0x206f9126)) += 4;",
                          "    interpret();\n    M32(V(0x206fd204)) = 1;\n    M32(V(0x206f9126)) = keep;\n    M32(V(0x206f9126)) += 4;"),
    "map-restore-depth": ("        keep_832 = M16(edi + 0x832);\n        M16(edi + 0xdca) += 1;\n        interpret();\n        edi = G;\n        M16(edi + 0xdca) -= 1;",
                          "        keep_832 = M16(edi + 0x832);\n        uint16_t saved_depth = M16(edi + 0xdca);\n        M16(edi + 0xdca) += 1;\n        interpret();\n        edi = G;\n        M16(edi + 0xdca) = saved_depth;"),
        "range-eager-read": ("    if (in_range(esi + 4) && in_range(esi + 0xa) && in_range(esi + 0x10))\n        ecx = 0x16;",
                         "    {\n        int first = in_range(esi + 4);\n        int second = in_range(esi + 0xa);\n"
                         "        int third = in_range(esi + 0x10);\n\n        if (first && second && third)\n            ecx = 0x16;\n    }"),
    "rgb-use-al": ("M8(edi + 0xcc4) = AH;\n    SET_AL(M8(esi + 3));\n    M8(edi + 0xcc5) = AH;\n    SET_AL(M8(esi + 4));\n    M8(edi + 0xcc6) = AH;",
                   "M8(edi + 0xcc4) = AL;\n    SET_AL(M8(esi + 3));\n    M8(edi + 0xcc5) = AL;\n    SET_AL(M8(esi + 4));\n    M8(edi + 0xcc6) = AL;"),
    "ramp-zero-high": ("    SET_AX(M16(esi + 2));\n    ramp_from_colour();", "    eax = M16(esi + 2);\n    ramp_from_colour();"),
    "weather-opcode-pointer": ("    ebx = esi + 2;\n    WEATHERM_EFFECT(ebx);", "    ebx = esi;\n    WEATHERM_EFFECT(ebx);"),
    "reject-index-wide": ("        eax = M16(esi);\n        SET_CX(4);\n        SET_AX(AX << CL);",
                          "        eax = (uint32_t)M16(esi) << 4;\n        SET_CX(4);"),
        "area-use-encoded-x": ("    SET_BX(BX >> 1);\n    if ((int16_t)M16(edi + 0xce6) > (int16_t)AX)",
                           "    SET_BX(M16(esi - 6) >> 1);\n    if ((int16_t)M16(edi + 0xce6) > (int16_t)AX)"),
    "inside-no-exchange": ("        M32(V(0x206fd7ad)) = esi;\n        esi = t;", "        esi = t;"),
    "size-use-abs": ("    SET_AX(AX ^ DX);\n    p = (uint32_t)AX * BX;", "    SET_AX((AX ^ DX) - DX);\n    p = (uint32_t)AX * BX;"),
    "native-keep-child-pc": ("    M32(V(0x206f9126)) = keep;\n    M32(V(0x206f9126)) += 6;\n    observe_program(0x206e37af, eax, ecx);",
                             "    M32(V(0x206f9126)) += 6;\n    observe_program(0x206e37af, eax, ecx);"),
    "native-omit-restore": ("            eax = a, ecx = c, edx = d, ebx = b, ebp = p, esi = s, edi = i;",
                            "            eax = a, edx = d, ebx = b, ebp = p, esi = s, edi = i;"),
}

# Scored controls added by g2l (paired N=2000) and the 38 re-anchored rows of the directed lane.
PROGRAM_NEW = sorted([*PROGRAM_BASELINE_EDITS, "entry-drop-ecx", "entry-first-high"])
# Scored at N but run in the program lane only: with no PC restore the corpus's runway programs resume after an approach-
# light child's return into stale light rows and never end (the watchdog cut is a guard); the native-boundary fixture
# resumes at its tagged wrong continuation and ends there.
PROGRAM_FOCUSED = frozenset({"native-keep-child-pc"})
PROGRAM_DIRECTED = (
    "stop-cleared top-opcode end-length op86-length op04-reload run-c90 context-scale model-v model-even model-eye "
    "counted-swap jump-from absolute-return via-return context-add unmapped-hook scratch-word set-byte move-direction "
    "move-unsigned no-context-kept context-end range-low range-high range-three mask-length case-bound case-16bit "
    "scale-edge scale-equal scale-count op17-test mirror level-equal op87-step op81-and op8f-field op92-field").split()


def program_entries(source_text):
    """Select the g2l edits for typed source or the baseline with its optional pre-load observer."""
    typed = PROGRAM_TYPED in source_text
    entries = {}
    for name in PROGRAM_BASELINE_EDITS if not typed else PROGRAM_CANDIDATE_EDITS:
        edit = (PROGRAM_CANDIDATE_EDITS if typed else PROGRAM_BASELINE_EDITS)[name]
        entries[name] = (name, *edit)
    if not typed and "_g3dprg" in source_text:
        name, before, after, reason = next(entry for entry in BREAKS if entry[0] == "move-unsigned")
        load = "    SET_CX(M16(edi));"
        observed_load = "    observe_program(0x206f1c20, edi, ecx);\n" + load
        entries[name] = (name, before.replace(load, observed_load), after.replace(load, observed_load), reason)
    return entries

ENTRY_OBSERVERS.update(dict.fromkeys(PROGRAM_NEW, ("_g3dprg",)))   # the directed rows keep their plain-source broad entries

# tools/g3d_program_inventory.json: {"fixtures": {fixture: [pin fields]}, "clean": {"pins": sha256 of every normalized pin
# row of the clean run (both sides, equal values included) with each case row's dispatch count, the ordered access logs and
# the normalized import transcripts, "retail_edges": sha256 of every retail edge row with its
# normalized payload, "ours_edges": {tree: the same for ours}}}, frozen from the clean run of each tree.
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "g3d_program_inventory.json")) as _inventory:
    _frozen_inventory = json.load(_inventory)
PROGRAM_INVENTORY = _frozen_inventory["fixtures"]
PROGRAM_CLEAN = _frozen_inventory["clean"]
PROGRAM_RETAIL_EDGES = PROGRAM_CLEAN["retail_edges"]

# tools/g3d_program_witnesses.json: mutation -> tree -> the exact observation of that mutation on that build:
# {"pins": {"fixture|placement|side|field": [clean value, mutant value]} for every pin that differs (values normalized
# to arena/image offsets), "all": sha256 of every normalized pin row (so an equal-valued pin that changes is a different
# observation), "edges": sha256 of every ours edge row with its normalized payload, "cases": [differing cases]}.  Per tree,
# never an intersection or union of the two builds.
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "g3d_program_witnesses.json")) as _witnesses:
    PROGRAM_WITNESSES = json.load(_witnesses)
# The spec's named observation for each new control: (fixture, field) pins that must be among the differing ones.
PROGRAM_NAMED = {
    "entry-drop-ecx": ("admit-93", "ecx"), "entry-first-high": ("invalid-0094", "eax"),
    "fetch-byte": ("invalid-0193", "eax"), "relative32-truncate": ("relative-long", "child"),
    "nested-stop-leaks": ("relative-back", "marker"), "map-restore-depth": ("map-child", "depth"),
    "range-eager-read": ("range-reject-first", "guarded-read"), "rgb-use-al": ("rgb-dispatch", "rgb"),
    "ramp-zero-high": ("ramp-colour", "surface-colour"), "weather-opcode-pointer": ("weather-record", "record"),
    "reject-index-wide": ("reject-index", "point-x"), "area-use-encoded-x": ("area-address", "colour"),
    "inside-no-exchange": ("inside-exchange", "exchange"), "size-use-abs": ("size-complement", "marker"),
    "native-keep-child-pc": ("native-boundary", "marker"), "native-omit-restore": ("native-boundary", "restored-ecx"),
}

# tools/g3d_program_cross.json: inherited scored mutation -> tree -> observation of the program lane in its full run (same
# form as a witness), for the rows whose substitution reaches the program fixtures (mesh-compile-gate disables
# compile-enabled, mesh-compile-pc moves its 26b3 edge); every other row must leave the lane exactly clean.
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "g3d_program_cross.json")) as _cross:
    PROGRAM_CROSS = json.load(_cross)

PROGRAM_PIN = re.compile(r"^G3D program-pin ([\w-]+) ([01]) (retail|ours) ([\w-]+): ([0-9a-f]{8}) ([0-9a-f]{8})$", re.M)
PROGRAM_CASE = re.compile(r"^G3D program-case ([\w-]+) ([01]) (retail|ours): (\d+) differ, (\d+) dispatches$", re.M)
PROGRAM_SUMMARY = re.compile(r"^G3D program directed: (\d+) cases, (\d+) differ, (\d+) faults$", re.M)
PROGRAM_LAYOUT = re.compile(r"^G3D program-layout ([\w-]+) ([01]): pc ([0-9a-f]{8}) context ([0-9a-f]{8}) "
                            r"memory ([0-9a-f]{8}) retail ([0-9a-f]{8}) ours ([0-9a-f]{8})$", re.M)
PROGRAM_EDGE = re.compile(r"^G3D program-edge ([\w-]+) ([01]) (retail|ours) ([0-9a-f]{8}) (\d+): (.*)$", re.M)
PROGRAM_FOCUS = re.compile(r"^g3ddiff program focus ([\w-]+): (\d+) differ$", re.M)
PROGRAM_ACCESS = re.compile(r"^G3D program-access ([\w-]+) ([01]) (retail|ours): (.*)$", re.M)
PROGRAM_IMPORTS = re.compile(r"^G3D program-imports ([\w-]+) ([01]) (retail|ours): (.*)$", re.M)
_PROGRAM_WORD = re.compile(r"\b[0-9a-f]{8}\b")
_PROGRAM_HEX = re.compile(r"(?<![0-9a-f])[0-9a-f]{8}(?![0-9a-f])")   # import words follow a role letter (R206fd6c4)


def program_normalize(value, layout):
    """An address near the fixture's own PC (its program, wherever the fixture placed it: the arena or the guarded edge
    page), inside the fixture arena or inside either image becomes tag+offset; any other word stays as printed."""
    v = int(value, 16)
    pc, _, memory, retail, ours = (int(x, 16) for x in layout)
    if pc - 0x100 <= v < pc + 0x30000:
        return "P%+x" % (v - pc)
    for tag, base, size in (("M", memory, 0x46000), ("R", retail, 0x18450), ("O", ours, 0x18450)):
        if base <= v < base + size:
            return "%s+%x" % (tag, v - base)
    return value


def _digest(rows):
    return hashlib.sha256("\n".join(rows).encode()).hexdigest()


def program_observation(output):
    """Parse and validate one program-lane transcript against the frozen inventory.  Returns None for anything
    inconsistent: missing, duplicated or reordered rows, case counts that disagree with their pins, retail rows
    that differ, directed totals that do not add up.  Otherwise a dict of the differing pins and the digests of every
    normalized pin row and of every edge row with its payload, per side."""
    layouts = {(m[0], m[1]): m[2:] for m in PROGRAM_LAYOUT.findall(output)}
    if len(layouts) != len(PROGRAM_LAYOUT.findall(output)):
        return None
    want_keys = {(f, p, side) for f in PROGRAM_INVENTORY for p in "01" for side in ("retail", "ours")}
    if set(layouts) != {(f, p) for f, p, _ in want_keys}:
        return None
    rows = {}
    all_rows = []
    for fixture, placement, side, field, want, got in PROGRAM_PIN.findall(output):
        rows.setdefault((fixture, placement, side), []).append((field, want, got))
        layout = layouts.get((fixture, placement))
        if layout is None:
            return None
        all_rows.append(f"{fixture}|{placement}|{side}|{field}|{program_normalize(want, layout)}|"
                        f"{program_normalize(got, layout)}")
    cases = PROGRAM_CASE.findall(output)
    if set(rows) != want_keys or Counter((c[0], c[1], c[2]) for c in cases) != Counter(want_keys):
        return None
    pins, per_case = {}, Counter()
    for (fixture, placement, side), items in rows.items():
        if [field for field, _, _ in items] != PROGRAM_INVENTORY[fixture]:
            return None
        for field, want, got in items:
            if want != got:
                if side == "retail":
                    return None
                layout = layouts[fixture, placement]
                pins[f"{fixture}|{placement}|{side}|{field}"] = [program_normalize(want, layout),
                                                                 program_normalize(got, layout)]
                per_case[fixture, placement] += 1
    for fixture, placement, side, differ, dispatches in cases:
        if int(differ) != (per_case[fixture, placement] if side == "ours" else 0):
            return None
        all_rows.append(f"case|{fixture}|{placement}|{side}|{differ}|{dispatches}")
    # The raw ordered access logs (one per side and placement of every fixture with an `access` pin) and the import
    # transcripts are part of the observation too: an edited row is a different observation.
    access = PROGRAM_ACCESS.findall(output)
    if Counter((f, p, s) for f, p, s, _ in access) != Counter(
            (f, p, s) for f, fields in PROGRAM_INVENTORY.items() if "access" in fields for p in "01" for s in ("retail", "ours")):
        return None
    imported = PROGRAM_IMPORTS.findall(output)
    if any(n != 1 for n in Counter((f, p, s) for f, p, s, _ in imported).values()) or \
            any((f, p) not in layouts for f, p, _, _ in imported):
        return None
    all_rows += [f"access|{f}|{p}|{s}|{log}" for f, p, s, log in access]
    all_rows += [f"imports|{f}|{p}|{s}|" + _PROGRAM_HEX.sub(lambda w: program_normalize(w[0], layouts[f, p]), text)
                 for f, p, s, text in imported]
    summary = PROGRAM_SUMMARY.findall(output)
    if summary != [(str(len(PROGRAM_INVENTORY)), str(len(per_case)), "0")]:
        return None
    edges = Counter()
    keys = {"retail": [], "ours": []}
    for fixture, placement, side, at, occurrence, payload in PROGRAM_EDGE.findall(output):
        layout = layouts.get((fixture, placement))
        if layout is None:
            return None
        payload = _PROGRAM_WORD.sub(lambda word: program_normalize(word[0], layout), payload)
        keys[side].append(f"{fixture}|{placement}|{at}|{occurrence}|{payload}")
        edges[side, fixture, placement, at, occurrence] += 1
    if any(count != 1 for count in edges.values()) or not keys["retail"] or not keys["ours"]:
        return None
    return {"pins": pins, "all": _digest(all_rows), "edges": _digest(keys["ours"]),
            "retail_edges": _digest(keys["retail"]), "cases": [len(per_case)]}


def program_matches(seen, frozen):
    """The exact frozen observation: differing pins with their values, every pin row, every ours edge with payload."""
    return (seen is not None and seen["retail_edges"] == PROGRAM_RETAIL_EDGES and seen["pins"] == frozen["pins"]
            and seen["all"] == frozen["all"] and seen["edges"] == frozen["edges"] and seen["cases"] == frozen["cases"])


def program_tree(source_text):
    return "candidate" if PROGRAM_TYPED in source_text else "baseline"


def program_witness(name, output, observed=True, tree="candidate"):
    """True unless the transcript is inconsistent or differs from the frozen observation of this mutation on this build."""
    if not observed or name not in PROGRAM_WITNESSES:
        return True
    return program_matches(program_observation(output), PROGRAM_WITNESSES[name][tree])


def program_cross_ok(name, output, tree, required):
    """The program lane of an inherited scored row's run: exactly its frozen cross-lane observation, else exactly clean.
    `required` comes from the invocation (a full run of an observed build must carry the lane); only a run where the
    lane is not required (focused runs, the archived g2k logs) may lack it."""
    if "G3D program" not in output:
        return not required
    seen = program_observation(output)
    frozen = PROGRAM_CROSS.get(name, {}).get(tree) or {
        "pins": {}, "all": PROGRAM_CLEAN["pins"], "edges": PROGRAM_CLEAN["ours_edges"][tree], "cases": [0]}
    return program_matches(seen, frozen)


def program_verdict(entry, run, last, tree="candidate"):
    """The directed lane: exit 1 with exactly the frozen observation, except an equivalent row (exit 0, clean lane).
    The focus footer must report the directed lane's own differing count, and a nonzero one on exit 1."""
    if run.returncode not in (0, 1) or fatal(run):
        return "CRASHED (exit %d)" % run.returncode
    seen = program_observation(run.stdout)
    focus = PROGRAM_FOCUS.findall(run.stdout)
    if seen is None or len(last) != 1 or len(focus) != 1 or seen["retail_edges"] != PROGRAM_RETAIL_EDGES:
        return "MISSED"
    differing = int(focus[0][1])
    if differing != seen["cases"][0]:
        return "MISSED"
    if len(entry) > 3 and run.returncode == 0 and not seen["pins"] and differing == 0:
        return "equivalent"
    return ("caught" if run.returncode == 1 and differing > 0 and seen["pins"] and
            program_witness(entry[0], run.stdout, True, tree) else "MISSED")


# ---- geographic position and the eye basis (g2n) -------------------------------------------------
# Twenty rows, each with a baseline-form and a candidate-form edit of the same name and witness, chosen by the source
# itself (the typed relative routine marks the candidate); mirror-relative-edx is candidate-only, since the baseline
# has no publication.  D rows are scored here, in the default walk, on their witness; L rows run in the companion lane
# (-DG3D_POSITION_LANE, p19g2n helpers/position_breaks.py) under the same verdict.  rel-alt-early runs unscored in D.
POSITION_TYPED = "static void object_relative(fs98_addr record)"
_POSITION_SHARED = {
    "turn-shift16": ("    return (uint64_t)p << 17;", "    return (uint64_t)p << 16;"),
    "dist-constant": ('"m" (*(const double *)(uintptr_t)V(0x206fd8c0))', '"m" (*(const double *)(uintptr_t)V(0x206fd8c4))'),
    "dist-truncate": ('"fsqrt\\n\\tfistpll %0"', '"fsqrt\\n\\tfisttpll %0"'),
    "tbox-round": ("    return (uint16_t)(hi + ((int16_t)hi < 0 ? 0xffff : 0) + (lo >> 15));",
                   "    return (uint16_t)(hi + ((int16_t)hi < 0 ? 0xffff : 0));"),
    "tbox-half": ("uint16_t a = (uint16_t)((e >> 1) + v[i]);", "uint16_t a = (uint16_t)((e >> 2) + v[i]);"),
    "unpack-no-shift": ("    M16(V(0x206fd8be)) = w >> 1;", "    M16(V(0x206fd8be)) = w;"),
    "turn-depth-inverted": ("if (M16(V(0x206f9196)) == 0) {", "if (M16(V(0x206f9196)) != 0) {"),
}
POSITION_CANDIDATE_EDITS = {
    **_POSITION_SHARED,
    "rel-lon-borrow": ("    M16(V(0x206fd894)) = (uint16_t)(lon >> 16);",
                       "    M16(V(0x206fd894)) = (uint16_t)(M16(g + 0x5bc) - M16(record + 0xc));"),
    "rel-lon-high": ("    M16(V(0x206fd896)) = (uint16_t)(lon >> 32);",
                     "    M16(V(0x206fd896)) = (uint16_t)(M16(g + 0x5be) - M16(record + 0xe));"),
    "rel-alt-borrow": ("    store48(g + 0x30a, load48(g + 0x5c2) - load48(record + 0x12));",
                       "    store48(g + 0x30a, load48(g + 0x5c2) - load48(record + 0x12) +\n"
                       "                       ((uint64_t)(M16(g + 0x5c2) < M16(record + 0x12)) << 16));"),
    "rel-lat-shift": ("    store48(g + 0x316, load48(g + 0x5b2) - load48(record + 2));",
                      "    {\n        uint64_t lat = load48(g + 0x5b2) - load48(record + 2);\n\n"
                      "        M16(g + 0x316) = (uint16_t)lat;\n        M32(g + 0x318) = (uint32_t)(lat >> 15);\n    }"),
    "rel-keep-cache": ("    M16(V(0x206f917e)) = 0;\n    M16(V(0x206f9180)) = 0;\n    g = G;",
                       "    M16(V(0x206f9180)) = 0;\n    g = G;"),
    "eye-x-field": ("value = 0u - (M32(V(0x206fd89a)) - M32(g + 0x2fe));",
                    "value = 0u - (M32(V(0x206fd898)) - M32(g + 0x2fe));"),
    "eye-y-sign": ("value = 0u - (M32(g + 0x5c2) - M32(g + 0x572) - M32(g + 0x30a));",
                   "value = M32(g + 0x5c2) - M32(g + 0x572) - M32(g + 0x30a);"),
    "eye-once-ignored": ("    if (M16(V(0x206f917e)) == 0) {\n        uint32_t g = G, value;",
                         "    M16(V(0x206f917e)) = 0;\n    if (M16(V(0x206f917e)) == 0) {\n        uint32_t g = G, value;"),
    "turn-heading-zero-sets": ("            if (heading != 0) {",
                               "            M16(V(0x206f9180)) = heading == 0;\n            if (heading != 0) {"),
    "turn-add-sub": ("M32(V(0x206f918e)) = (uint32_t)((c + b) >> 32);", "M32(V(0x206f918e)) = (uint32_t)((c - b) >> 32);"),
    "box-exclusive": ("(int16_t)word[i] < (int16_t)M16(at) ||", "(int16_t)word[i] <= (int16_t)M16(at) ||"),
    "tbox-no-swap": ("    M16(V(0x207087f6)) = (uint16_t)-M16(opcode_pc + 0x14); /* xchg si,cx */\n"
                     "    M16(V(0x207087f8)) = x;\n    M16(V(0x207087fa)) = y;",
                     "    M16(V(0x207087f6)) = (uint16_t)-y;\n    M16(V(0x207087f8)) = x;\n"
                     "    M16(V(0x207087fa)) = M16(opcode_pc + 0x14);"),
    "mirror-relative-edx": ("    edx = (uint32_t)M16(g + 0x30e) << 16 | M16(g + 0x31a);", "    edx = M16(g + 0x31a);"),
    "rel-alt-early": ("    UTIL_LON_TO_M(V(0x206fd890), g + 0x5b0, g + 0x2fc);\n"
                      "    store48(g + 0x30a, load48(g + 0x5c2) - load48(record + 0x12));",
                      "    {\n        uint64_t alt = load48(g + 0x5c2) - load48(record + 0x12);\n\n"
                      "        UTIL_LON_TO_M(V(0x206fd890), g + 0x5b0, g + 0x2fc);\n        store48(g + 0x30a, alt);\n    }"),
}
POSITION_BASELINE_EDITS = {
    **_POSITION_SHARED,
    "rel-lon-borrow": ("    r = (uint32_t)CX - M16(esi + 0xc) - borrow;", "    r = (uint32_t)CX - M16(esi + 0xc);"),
    "rel-lon-high": ("    SET_DX(DX - M16(esi + 0xe) - borrow);", "    SET_DX(DX - M16(esi + 0xe));"),
    "rel-alt-borrow": ("        M32(edi + 0x30c) = eax;", "        M32(edi + 0x30c) = eax + (M16(edi + 0x5c2) < M16(esi + 0x12));"),
    "rel-lat-shift": ("        eax = (eax >> 16) | (edx << 16);\n        M32(edi + 0x318) = eax;",
                      "        eax = (eax >> 15) | (edx << 17);\n        M32(edi + 0x318) = eax;"),
    "rel-keep-cache": ("    esi = eax;\n    M16(V(0x206f917e)) = 0;\n", "    esi = eax;\n"),
    "eye-x-field": ("    SET_AX(M16(V(0x206fd89c)));\n    eax <<= 16;\n    SET_AX(M16(V(0x206fd89a)));",
                    "    SET_AX(M16(V(0x206fd89a)));\n    eax <<= 16;\n    SET_AX(M16(V(0x206fd898)));"),
    "eye-y-sign": ("    eax -= M32(edi + 0x30a);\n    eax = (uint32_t)-(int32_t)eax;\n", "    eax -= M32(edi + 0x30a);\n"),
    "eye-once-ignored": ("    if (M16(V(0x206f917e)) != 0)\n        return;\n    edi = G;",
                         "    M16(V(0x206f917e)) = 0;\n    if (M16(V(0x206f917e)) != 0)\n        return;\n    edi = G;"),
    "turn-heading-zero-sets": ("    SET_BX(M16(V(0x206f9198)));\n    if (BX == 0)",
                               "    SET_BX(M16(V(0x206f9198)));\n    if (BX == 0)\n        M16(V(0x206f9180)) = BX + 1;\n"
                               "    if (BX == 0)"),
    "turn-add-sub": ("    c += b;", "    c -= b;"),
    "box-exclusive": ("(int16_t)AX < (int16_t)M16(esi) ||", "(int16_t)AX <= (int16_t)M16(esi) ||"),
    "tbox-no-swap": ("    {\n        uint16_t t = CX;\n\n        SET_CX(SI);\n        SET_SI(t);\n    }\n", ""),
    "rel-alt-early": ("    ecx = edi + 0x2fc;\n    {\n        uint32_t s = esi;\n\n        UTIL_LON_TO_M(V(0x206fd890), ebx, ecx);\n        esi = s;\n    }\n    {\n        uint64_t v, w;\n\n        eax = M32(edi + 0x5c4);\n        edx = (edx << 16) | (eax >> 16);        /* shld edx,eax,0x10 */\n        eax <<= 16;\n        SET_AX(M16(edi + 0x5c2));\n        v = (uint64_t)DX << 32 | eax;\n        w = (uint64_t)M16(esi + 0x16) << 32 | M32(esi + 0x12);\n",
                      "    uint64_t early = (uint64_t)M16(esi + 0x16) << 32 | M32(esi + 0x12);\n\n    ecx = edi + 0x2fc;\n    {\n        uint32_t s = esi;\n\n        UTIL_LON_TO_M(V(0x206fd890), ebx, ecx);\n        esi = s;\n    }\n    {\n        uint64_t v, w;\n\n        eax = M32(edi + 0x5c4);\n        edx = (edx << 16) | (eax >> 16);        /* shld edx,eax,0x10 */\n        eax <<= 16;\n        SET_AX(M16(edi + 0x5c2));\n        v = (uint64_t)DX << 32 | eax;\n        w = early;\n"),
}
# (name, lane, witness): D witnesses are the default walk's first-difference report; L witnesses are fields of the
# companion lane's DIFF lines (position_compare.py: CD addresses of differing bytes, or a register at a key).
POSITION_ROWS = [
    ("rel-lon-borrow", "D", r"image \+0x489[45]:"), ("rel-lon-high", "D", r"image \+0x489[67]:"),
    ("rel-alt-borrow", "D", r"GLOBAL \+0x30[c-f]:"), ("rel-lat-shift", "D", r"GLOBAL \+0x31[89ab]:"),
    ("rel-keep-cache", "L", r"@[0-9a-f,]*\b6f918[2-5]\b"), ("eye-x-field", "D", r"image \+0x18[2-5]:"),
    ("eye-y-sign", "D", r"image \+0x18[a-d]:"), ("eye-once-ignored", "L", r"@[0-9a-f,]*\b6f918e\b"),
    ("turn-heading-zero-sets", "L", r"@[0-9a-f,]*\b6f9180\b"), ("turn-depth-inverted", "D", r"image \+0x18[2-5]:"),
    ("turn-shift16", "D", r"image \+0x18[2-5]:"), ("turn-add-sub", "D", r"image \+0x18[e-f]:|image \+0x19[01]:"),
    ("dist-constant", "D", r"GLOBAL \+0xd4[c-f]:"), ("dist-truncate", "L", r"dist-tie\S* \S+ \d+ gd4c:"),
    ("box-exclusive", "L", r"box-\S+ \S+ \d+ i9126:"), ("tbox-round", "L", r"tbox-\S+ \S+ \d+ i9126:"),
    ("tbox-no-swap", "L", r"@[0-9a-f,]*\b7087f6\b"), ("tbox-half", "L", r"tbox-\S+ \S+ \d+ i9126:"),
    ("unpack-no-shift", "D", r"image \+0x48b[ef]:"), ("mirror-relative-edx", "L", r"queue-\S+ end \d+ edx:"),
]
POSITION_UNSCORED = ("rel-alt-early",)
G2R2_TYPED = "static uint32_t tile_out(void)"
_CONTEXT = "M32(V(0x206f919c)) = 0;\n            run_nested(V(0x206fe47a), corner);"
G2R2_CANDIDATE_EDITS = {
    'tile-mode-context': ('            ' + _CONTEXT, '            run_nested(V(0x206fe47a), corner);'),
    'tile-mode-pc': ('            run_nested(M32(V(0x206ff4d2) + index * 4), corner);\n',
        '            run_nested(M32(V(0x206ff4d2) + index * 4), corner);\n            M32(V(0x206f9126)) = M32(V(0x206ff4d2) + index * 4);\n'),
    'tile-mode22-edi': ('run_nested(V(0x206fe4ac), g);', 'run_nested(V(0x206fe4ac), g + 2);'),
    'tile-corner-order': ('    slot = M32(V(0x206f912a));\n    for (i = 0; i < 4; i++, slot += 0x10) {',
        '    slot = M32(V(0x206f912a)) + 0x30;\n    for (i = 0; i < 4; i++, slot -= 0x10) {'),
    'tile-flag-undrawn': ('        tile_grid();\n    }\n    M16(V(0x206fdc37)) = 1;',
        '        tile_grid();\n        M16(V(0x206fdc37)) = 1;\n    }'),
    'tile-mode0-pc': ('    M32(V(0x206f9126)) = operand + 4;\n    if (mode == 0)\n        return;\n',
        '    if (mode == 0)\n        return;\n    M32(V(0x206f9126)) = operand + 4;\n'),
    'tile-unknown-mode': ('    case 0x44:\n        tile_mode_44();\n        break;\n    }',
        '    case 0x44:\n    default:\n        tile_mode_44();\n        break;\n    }'),
    'tile-scatter-gate': ('(kind >= 0x81 && kind <= 0x82)', '(kind >= 0x81 && kind <= 0x83)'),
}
G2R2_BASELINE_EDITS = {
    'tile-mode-context': ('        M32(V(0x206f919c)) = 0;\n        tile_program_at(V(0x206fe47a));',
        '        tile_program_at(V(0x206fe47a));'),
    'tile-mode-pc': ('        tile_program_at(M32(V(0x206ff4d2) + ebx * 4));\n',
        '        tile_program_at(M32(V(0x206ff4d2) + ebx * 4));\n        M32(V(0x206f9126)) = M32(V(0x206ff4d2) + ebx * 4);\n'),
    'tile-mode22-edi': ('            tile_program_at(V(0x206fe4ac));\n',
        '        {\n            edi += 2;\n            tile_program_at(V(0x206fe4ac));\n        }\n'),
    'tile-corner-order': ('    edi = M32(V(0x206f912a));\n    for (i = 0; i < 4; i++) {\n        if (i)\n            edi += 0x10;',
        '    edi = M32(V(0x206f912a)) + 0x30;\n    for (i = 0; i < 4; i++) {\n        if (i)\n            edi -= 0x10;'),
    'tile-flag-undrawn': G2R2_CANDIDATE_EDITS['tile-flag-undrawn'],
    'tile-mode0-pc': ('    M32(V(0x206f9126)) = esi;\n    if (BL == 0)\n        return;\n',
        '    if (BL == 0)\n        return;\n    M32(V(0x206f9126)) = esi;\n'),
    'tile-unknown-mode': G2R2_CANDIDATE_EDITS['tile-unknown-mode'],
    'tile-scatter-gate': ('(AL >= 0x81 && AL <= 0x82)', '(AL >= 0x81 && AL <= 0x83)'),
}
G2R2_ROWS = [
    ('tile-mode-context', "L", r"m(?:11|55)-\S+ native \d+ wimage:"),
    ('tile-mode-pc', "L", r"m44-\S+ (?:eabef|eae82|end) \d+ p9126:"),
    ('tile-mode22-edi', "L", r"m22-\S+ native \d+ ledi:"),
    ('tile-corner-order', "L", r"m(?:11|33|44)-\S+ (?:eaaff|eab6f|eabd2|native) \d+ ledi:"),
    ('tile-flag-undrawn', "L", r"m(?:11|55)-k8[89]-clear end \d+ wimage:"),
    ('tile-mode0-pc', "L", r"(?:dt|m00)-\S+ end \d+ p9126:"),
    ('tile-unknown-mode', "L", r"(?:m66|h)-\S+ end \d+ pdced:"),
    ('tile-scatter-gate', "L", r"m(?:11|44)-after-83 end \d+ wimage:"),
]
# the inherited tile rows whose anchors the typed code moved (scored as before)
G2R2_INHERITED_EDITS = {
    'tile-hex': ('        M16(V(0x206fe508)) = hex_byte(kind);', '        M16(V(0x206fe508)) = (uint16_t)(hex_byte(kind) + 1);'),
    'tile-name-season': ('(uint32_t)M16(G + 0x248) * 0xc + names', '(uint32_t)M16(G + 0x248) * 0xb + names'),
    'tile-detail': ('        if ((int16_t)magnitude < (int16_t)step)', '        if ((int16_t)magnitude <= (int16_t)step)'),
    'tile-height48': ('(uint16_t)(0 - borrow) + carry);', '(uint16_t)(0 - borrow));'),
    'tile-33-kind': ('        index |= 0x10;', '        index |= 0x8;'),
    'tile-season-south': ('        season = (uint16_t)((season + 2) & 3);', '        season = (uint16_t)((season + 1) & 3);'),
    'tile-origin': ('    M16(g + 0xca4) = 0x8000;', '    M16(g + 0xca4) = 0x8001;'),
    'tile-out': ('            return slot;\n    }\n    return 0;\n}', '            return slot;\n    }\n    return slot;\n}'),
}
POSITION_D = frozenset(name for name, lane, _ in POSITION_ROWS if lane == "D")
POSITION_WITNESS = {name: witness for name, _, witness in POSITION_ROWS}


# ---- object placement and visibility (g2o) -----------------------------------------------
# The six object routines and seven handlers, typed in the candidate (the baseline keeps the
# register model).  G2O_TYPED marks the candidate (sphere_in_eye is typed only there), so the
# baseline gets the register-model edits and the candidate the typed ones.  The mirror-* rows are
# candidate-only: the baseline has no publication.  D rows score in the default walk on their
# witness; L rows in the companion lane (p19g2o helpers/position_breaks.py) under the same verdict.
G2O_TYPED = "static uint32_t sphere_in_eye(uint16_t radius)"
_G2O_SHARED = {
    "one-shot-xchg": ("    int32_t offset = (int32_t)(int16_t)M16(esi + 8);   /* xchg [esi+8],ax / cwde */",
                      "    int32_t offset = (int32_t)(int16_t)M16(esi + 8) + 1;   /* xchg [esi+8],ax / cwde */"),
}
G2O_CANDIDATE_EDITS = {
    **_G2O_SHARED,
    "place-scale-lo": ("    M32(g + 0x320) = scale;", "    M32(g + 0x320) = scale + 1;"),
    "place-scale-hi": ("    M8(g + 0x31c) = (uint8_t)scale;", "    M8(g + 0x31c) = (uint8_t)scale + 1;"),
    "queue-from-entry": ("    M16(g + 0x2fe) = M16(entry + 0xe);", "    M16(g + 0x2fe) = M16(entry + 0x10);"),
    "rel-range-count": ("    M16(G + 0xe04) -= 1;", "    M16(G + 0xe04) -= 2;"),
    "sphere-out": ("    b = x - z;\n    if ((int32_t)b >= (int32_t)r)\n        return publish_sphere_ax(0);",
                   "    b = x - z;\n    if ((int32_t)b > (int32_t)r)\n        return publish_sphere_ax(0);"),
    "sphere-part": ("    b = x - z;\n    if ((int32_t)b >= (int32_t)r)\n        return publish_sphere_ax(0);\n    if ((int32_t)b >= (int32_t)neg_r)\n        return publish_sphere_ax(1);",
                    "    b = x - z;\n    if ((int32_t)b >= (int32_t)r)\n        return publish_sphere_ax(0);\n    if ((int32_t)b > (int32_t)neg_r)\n        return publish_sphere_ax(1);"),
    "eye-scale-x": ("    M32(g + to[i]) = (uint32_t)u;", "    M32(g + to[i]) = (uint32_t)u + 1;"),
    "eye-carry": ("    M32(g + 0x1c) = (uint32_t)ov;", "    M32(g + 0x1c) = (uint32_t)ov ^ 1;"),
    "eye-from-overflow": ("                n++;", "                n += 2;"),
    "obj-scale-bsr": ("    bsr = m == 0 ? 0 : 31 - (uint32_t)__builtin_clz(m);   /* bsr leaves ecx when 0 */",
                      "    bsr = m == 0 ? 1 : 31 - (uint32_t)__builtin_clz(m);   /* bsr leaves ecx when 0 */"),
    "obj-scale-shift": ("    M32(g + 0x320) >>= M16(V(0x206f9159)) & 31;", "    M32(g + 0x320) >>= (M16(V(0x206f9159)) + 1) & 31;"),
    "obj-scale-view": ("    view = M32(g + 0x1198);\n    if (M32(view + 0x14) != 0) {",
                       "    view = M32(g + 0x1198);\n    if (M32(view + 0x14) == 0) {"),
    "obj-again-flag": ("    M32(g + 0x320) = M32(esi + 8);", "    M32(g + 0x320) = M32(esi + 8) + 1;"),
    "check-range": ("                uint16_t r4 = M16(p + 4);\n                uint16_t d4d = M16(g + 0xd4d);\n\n                if (r4 < d4d)",
                    "                uint16_t r4 = M16(p + 4);\n                uint16_t d4d = M16(g + 0xd4d);\n\n                if (r4 <= d4d)"),
    "mirror-sphere-ax": ("    SET_AX(in);", "    SET_AX(in + 1);"),
    "mirror-eye-cx": ("    SET_CX(n);\n}", "    SET_CX(n + 1);\n}"),
    "mirror-sphere-ecx": ("    ecx = y;\n}", "    ecx = y + 1;\n}"),
}
G2O_BASELINE_EDITS = {
    "place-scale-lo": ("    M32(edi + 0x320) = ebx;", "    M32(edi + 0x320) = ebx + 1;"),
    "place-scale-hi": ("    M16(edi + 0xe04) = 0;\n    M8(edi + 0x31c) = BL;",
                       "    M16(edi + 0xe04) = 0;\n    M8(edi + 0x31c) = BL + 1;"),
    "queue-from-entry": ("    M16(ebx + 0x2fe) = AX;", "    M16(ebx + 0x300) = AX;"),
    "rel-range-count": ("    M16(edi + 0xe04) -= 1;", "    M16(edi + 0xe04) -= 2;"),
    "sphere-out": ("    b = edx - eax;\n    ebx = b;\n    if ((int32_t)b >= (int32_t)ebp) OUT_",
                   "    b = edx - eax;\n    ebx = b;\n    if ((int32_t)b > (int32_t)ebp) OUT_"),
    "sphere-part": ("    b = edx - eax;\n    ebx = b;\n    if ((int32_t)b >= (int32_t)ebp) OUT_\n    if ((int32_t)b >= (int32_t)esi) PART_",
                    "    b = edx - eax;\n    ebx = b;\n    if ((int32_t)b >= (int32_t)ebp) OUT_\n    if ((int32_t)b > (int32_t)esi) PART_"),
    "eye-scale-x": ("        M32(edi + to[i]) = eax;", "        M32(edi + to[i]) = eax + 1;"),
    "eye-carry": ("    M32(edi + 0x1c) = eax;", "    M32(edi + 0x1c) = eax ^ 1;"),
    "eye-from-overflow": ("                n++;", "                n += 2;"),
    "obj-scale-bsr": ("    ecx = 0;\n    if (ebx != 0)", "    ecx = 1;\n    if (ebx != 0)"),
    "obj-scale-shift": ("    M32(eax + 0x320) >>= CL & 31;", "    M32(eax + 0x320) >>= (CL + 1) & 31;"),
    "obj-scale-view": ("    eax = M32(eax + 0x1198);\n    if (M32(eax + 0x14) != 0) {",
                       "    eax = M32(eax + 0x1198);\n    if (M32(eax + 0x14) == 0) {"),
    "obj-again-flag": ("    eax = M32(esi + 8);\n    M32(edi + 0x320) = eax;",
                       "    eax = M32(esi + 8);\n    M32(edi + 0x320) = eax + 1;"),
    "check-range": ("        if (AX < M16(edi + 0xd4d))", "        if (AX <= M16(edi + 0xd4d))"),
    "one-shot-xchg": ("    SET_AX(M16(esi + 8));                       /* xchg [esi+8],ax / cwde */",
                      "    SET_AX(M16(esi + 8) + 1);                       /* xchg [esi+8],ax / cwde */"),
}
G2O_ROWS = [
    ("place-scale-lo", "D", r"GLOBAL \+0x32[01]:"), ("place-scale-hi", "D", r"GLOBAL \+0x31c:"),
    ("queue-from-entry", "D", r"GLOBAL \+0x2f[ef]:"), ("rel-range-count", "D", r"GLOBAL \+0xe0[45]:"),
    ("sphere-out", "L", r"sphere-edge-r 1876 \d+ key:"), ("sphere-part", "L", r"sphere-edge-neg-r 187a \d+ key:"),
    ("eye-scale-x", "L", r"eyeoffs-\S+ \S+ \d+ gcdc:"), ("eye-carry", "D", r"GLOBAL \+0x1c:"),
    ("eye-from-overflow", "L", r"tile-\S+ \S+ \d+ ecx:"), ("obj-scale-bsr", "L", r"objscale-\S+ \S+ \d+ i9159:"),
    ("obj-scale-shift", "L", r"objscale-\S+ \S+ \d+ g320:"), ("obj-scale-view", "L", r"objscale-\S+ \S+ \d+ g320:"),
    ("obj-again-flag", "L", r"again-\S+ \S+ \d+ g320:"), ("check-range", "L", r"check-\S+ \S+ \d+ i9126:"),
    ("one-shot-xchg", "L", r"check-\S+ \S+ \d+ g2fc:"), ("mirror-sphere-ax", "L", r"queue-\S+ \S+ \d+ eax:"),
    ("mirror-eye-cx", "L", r"tile-\S+ \S+ \d+ ecx:"), ("mirror-sphere-ecx", "L", r"queue-\S+ \S+ \d+ ecx:"),
]
G2O_UNSCORED = ()


# ---- the turned calls and the shadows (g2p) ----------------------------------------------
# Typed in the candidate, which G2P_TYPED marks; every row has both forms and the same witness.  Lanes and witnesses from
# the measured reach (the walk at N=20000, the D rows at N=2000 and the L rows in the lane, both trees).
G2P_TYPED = "static point_words onto_ground(point_words words)"
_G2P_SHARED = {
    "turn-shift": ("    uint64_t q = (uint64_t)p << 17;", "    uint64_t q = (uint64_t)p << 16;"),
    "turn-neg-sine": ("        M16(V(0x206f920b)) = (uint16_t)-M16(V(0x206f91f7));\n        turn_rows(",
                      "        M16(V(0x206f920b)) = M16(V(0x206f91f7));\n        turn_rows("),
    "turn-word-sat": ("        return (int32_t)twice < 0 ? 0x7fff : 0x8000;", "        return 0x7fff;"),
    "vec-magnitude": ("(uint32_t)(((uint64_t)m * wm) >> 16);", "(uint32_t)(((int64_t)(int32_t)m * wm) >> 16);"),
}
G2P_CANDIDATE_EDITS = {
    **_G2P_SHARED,
    "turn-pair-sign": ("    M32(a) = (uint32_t)((minus ?", "    M32(a) = (uint32_t)((!minus ?"),
    "vec-pair-sign": ("    store_words(a, minus ?", "    store_words(a, !minus ?"),
    "turn-rows-order": ("        M16(q + 2 * i) = turn_word(s2, M16(r + 2 * i), c, M16(q + 2 * i));\n"
                        "        M16(r + 2 * i) = M16(V(0x206f920d) + 2 * i);",
                        "        M16(r + 2 * i) = M16(V(0x206f920d) + 2 * i);\n"
                        "        M16(q + 2 * i) = turn_word(s2, M16(r + 2 * i), c, M16(q + 2 * i));"),
    "call-angle-order": ("    M16(g + 0x5ca) = M16(instruction + 4);\n    M16(g + 0x5ce) = M16(instruction + 6);",
                         "    M16(g + 0x5ce) = M16(instruction + 4);\n    M16(g + 0x5ca) = M16(instruction + 6);"),
    "moved-shift": ("    shift = (uint16_t)(0x10 - M16(V(0x206f9159)));", "    shift = (uint16_t)(0xf - M16(V(0x206f9159)));"),
    "pop-missing": ("    for (i = 3; i-- > 0; )\n        M32(g + 0xb28 + 4 * i) = t->sun[i];\n", ""),
    "col-order": ("        M16(row + 6 * i + b) = turn_word(s2, M16(row + 6 * i + a), c, M16(row + 6 * i + b));\n"
                  "        M16(row + 6 * i + a) = M16(V(0x206f920d) + 2 * i);",
                  "        M16(row + 6 * i + a) = M16(V(0x206f920d) + 2 * i);\n"
                  "        M16(row + 6 * i + b) = turn_word(s2, M16(row + 6 * i + a), c, M16(row + 6 * i + b));"),
    "run-restore": ("    for (i = 7; i-- > 0; )\n        M16(g + at[i]) = keep[i];",
                    "    for (i = 7; i-- > 3; )\n        M16(g + at[i]) = keep[i];"),
    "turn-dword-test": ("    if (M32(g + 0x5ca) != 0)\n        turn_pair(g + 0xce0,",
                        "    if (M32(g + 0x5ca) != 0) if (M16(g + 0x5ca) != 0)\n        turn_pair(g + 0xce0,"),
    "var-map-clear": ("        M32(g + 0x5ce) = 0;\n        M32(g + 0x5ca) = 0;",
                      "        M16(g + 0x5ce) = 0;\n        M16(g + 0x5ca) = 0;"),
    "var-alias": ("    M16(g + 0x5ca) = M16(record + 2);\n    M16(g + 0x5ce) = M16(record + 6);",
                  "    {\n        uint16_t next = M16(record + 6);\n\n        M16(g + 0x5ca) = M16(record + 2);\n"
                  "        M16(g + 0x5ce) = next;\n    }"),
    "push-eye-late": ("    angle_plus(g, 0x5d2, instruction + 0x12);\n    if ((",
                      "    angle_plus(g, 0x5d2, instruction + 0x12);\n    t.eye[0] = M32(g + 0xcdc);\n    if (("),
    "sun-row": ("(int16_t)M16(g + row[i] + 2));", "(int16_t)M16(g + row[i] + 4));"),
    "scale-byte": ("(int16_t)M16(V(0x206fd8e7))) >> 8);", "(int16_t)M16(V(0x206fd8e7))) >> 7);"),
    "ground-clamp": ("    if (moved < -0x7fff)", "    if (moved < -0x8000)"),
    "ground-sun-axis": ("    words.z = along_sun(g, words.z, 0xb32, words.y);",
                        "    words.z = along_sun(g, words.z, 0xb2a, words.y);"),
    "shadow-borrow": ("    M16(V(0x206f91c5)) = (uint16_t)(latitude >> 32);",
                      "    M16(V(0x206f91c5)) -= (uint16_t)((int32_t)quotient >> 31);"),
    "shadow-stop-1fff": ("    if (scale > 0x1fff)", "    if (scale > 0x1ffe)"),
    "shadow-stop-2400": ("    if (fade < 0x2400)", "    if (fade < 0x2401)"),
    "own-shadow-context": ("    M32(PROGRAM_PC) = keep_pc;\n    M32(V(0x206f91b7)) = keep_context;\n",
                           "    M32(PROGRAM_PC) = keep_pc;\n"),
    "own-shadow-length": ("    M32(V(0x206f91b7)) = keep_context;\n    M32(PROGRAM_PC) += 0x14;",
                          "    M32(V(0x206f91b7)) = keep_context;\n    M32(PROGRAM_PC) += 0x12;"),
    "obj-shadow-gate": ("(int16_t)M16(g + 0xe8a) <= 0xfa)", "(int16_t)M16(g + 0xe8a) < 0xfa)"),
    "obj-shadow-keep832": ("    M16(g + 0x832) = keep_832;\n", ""),
    "run-gate": ("    if ((int16_t)sun.y < -0x400)", "    if ((int16_t)sun.y < -0x3ff)"),
    "obj46-restore": ("    for (i = 3; i-- > 0; )\n        M32(g + 0xcdc + 4 * i) = keep_eye[i];\n", ""),
    "nested-destination": ("    run_nested(target, G);\n    M32(PROGRAM_PC) += len;",
                           "    run_nested(target, G + 4);\n    M32(PROGRAM_PC) += len;"),
}
G2P_BASELINE_EDITS = {
    **_G2P_SHARED,
    "turn-pair-sign": ("    c_a = minus ? c_a - s_b : c_a + s_b;", "    c_a = minus ? c_a + s_b : c_a - s_b;"),
    "vec-pair-sign": ("    M32(V(a)) = minus ? ca - sb : ca + sb;", "    M32(V(a)) = minus ? ca + sb : ca - sb;"),
    "turn-rows-order": ("        M16(edi + q + 2 * i) = turn_word(s2, M16(edi + r + 2 * i), c, M16(edi + q + 2 * i));\n"
                        "        M16(edi + r + 2 * i) = M16(V(0x206f920d) + 2 * i);",
                        "        M16(edi + r + 2 * i) = M16(V(0x206f920d) + 2 * i);\n"
                        "        M16(edi + q + 2 * i) = turn_word(s2, M16(edi + r + 2 * i), c, M16(edi + q + 2 * i));"),
    "call-angle-order": ("    M16(edi + 0x5ca) = AX;\n    lods16();\n    M16(edi + 0x5ce) = AX;",
                         "    M16(edi + 0x5ce) = AX;\n    lods16();\n    M16(edi + 0x5ca) = AX;"),
    "moved-shift": ("    SET_CX(CX + 0x10);\n    for (i = 0; i < 3; i++) {\n        lods16();",
                    "    SET_CX(CX + 0xf);\n    for (i = 0; i < 3; i++) {\n        lods16();"),
    "pop-missing": ("        M32(edi + 0xb28 + 4 * i) = t->sun[i];\n", ""),
    "col-order": ("        M16(edi + row[i] + b) = turn_word(s2, M16(edi + row[i] + a), c, M16(edi + row[i] + b));\n"
                  "        M16(edi + row[i] + a) = M16(V(0x206f920d) + 2 * i);",
                  "        M16(edi + row[i] + a) = M16(V(0x206f920d) + 2 * i);\n"
                  "        M16(edi + row[i] + b) = turn_word(s2, M16(edi + row[i] + a), c, M16(edi + row[i] + b));"),
    "run-restore": ("    for (i = 7; i-- > 0; )\n        M16(edi + at[i]) = keep[i];",
                    "    for (i = 7; i-- > 3; )\n        M16(edi + at[i]) = keep[i];"),
    "turn-dword-test": ("    if (M32(edi + 0x5ca) != 0)\n        turn_pair(edi + 0xce0,",
                        "    if (M32(edi + 0x5ca) != 0) if (M16(edi + 0x5ca) != 0)\n        turn_pair(edi + 0xce0,"),
    "var-map-clear": ("        M32(edi + 0x5ce) = 0;\n        M32(edi + 0x5ca) = 0;",
                      "        M16(edi + 0x5ce) = 0;\n        M16(edi + 0x5ca) = 0;"),
    "var-alias": ("    M16(edi + 0x5ca) = AX;\n    SET_AX(M16(ebx + 6));\n",
                  "    SET_CX(M16(ebx + 6));\n    M16(edi + 0x5ca) = AX;\n    SET_AX(CX);\n"),
    "push-eye-late": ("    angle_plus(0x5d2);\n    SET_AX(M16(edi + 0x5ca) |",
                      "    angle_plus(0x5d2);\n    t.eye[0] = M32(edi + 0xcdc);\n    SET_AX(M16(edi + 0x5ca) |"),
    "sun-row": ("(int16_t)M16(edi + row[i] + 2);", "(int16_t)M16(edi + row[i] + 4);"),
    "scale-byte": ("    SET_AX((uint32_t)t >> 8);\n    SET_DX((uint32_t)t >> 16);\n    SET_BP(AX);",
                   "    SET_AX((uint32_t)t >> 7);\n    SET_DX((uint32_t)t >> 16);\n    SET_BP(AX);"),
    "ground-clamp": ("    if ((int32_t)x < -0x7fff)", "    if ((int32_t)x < -0x8000)"),
    "ground-sun-axis": ("        z = along_sun(ebp, 0xb32);", "        z = along_sun(ebp, 0xb2a);"),
    "shadow-borrow": ("    M16(V(0x206f91c5)) = (uint16_t)(v >> 32);", "    M16(V(0x206f91c5)) -= (uint16_t)edx;"),
    "shadow-stop-1fff": ("    if (AX > 0x1fff)", "    if (AX > 0x1ffe)"),
    "shadow-stop-2400": ("    if (AX < 0x2400)", "    if (AX < 0x2401)"),
    "own-shadow-context": ("    M32(V(0x206f9126)) = keep_pc;\n    M32(V(0x206f91b7)) = keep_ctx;\n",
                           "    M32(V(0x206f9126)) = keep_pc;\n"),
    "own-shadow-length": ("    M32(V(0x206f91b7)) = keep_ctx;\n    M32(V(0x206f9126)) += 0x14;",
                          "    M32(V(0x206f91b7)) = keep_ctx;\n    M32(V(0x206f9126)) += 0x12;"),
    "obj-shadow-gate": ("(int16_t)M16(edi + 0xe8a) <= 0xfa)", "(int16_t)M16(edi + 0xe8a) < 0xfa)"),
    "obj-shadow-keep832": ("    M16(edi + 0x832) = keep_832;\n", ""),
    "run-gate": ("    if ((int16_t)BX < (int16_t)0xfc00) {\n        keep_pc",
                 "    if ((int16_t)BX < (int16_t)0xfc01) {\n        keep_pc"),
    "obj46-restore": ("        M32(edi + 0xcdc + 4 * i) = keep_eye[i];\n", ""),
    "nested-destination": ("    M32(V(0x206f9126)) = target;\n    interpret();\n    M32(V(0x206f9126)) = keep;",
                           "    M32(V(0x206f9126)) = target;\n    edi += 4;\n    interpret();\n    M32(V(0x206f9126)) = keep;"),
}
G2P_ROWS = [
    # every witness is a changed value, never a key alone: a mutation could remove or rename a key by itself
    # what the turns leave in the image's scratch cells, and the state a run did not put back
    ("turn-pair-sign", "D", r"image \+0x41[cd][0-9a-f]:"), ("turn-shift", "D", r"image \+0x41[cd][0-9a-f]:"),
    ("turn-rows-order", "D", r"image \+0x2(?:0[def]|1[0-2]):"), ("turn-neg-sine", "D", r"image \+0x20[bc]:"),
    ("call-angle-order", "D", r"image \+0x1f[3-9a-e]:"),
    # In all three scenarios the walk reports, the first differing byte is a point or the eye: the moved eye, in the lane.
    ("moved-shift", "L", r"call46-shift-\S+ ef25e \d+ gcdc:"),
    ("pop-missing", "D", r"GLOBAL \+0xb(?:2[89a-f]|3[0-3]):"), ("col-order", "D", r"image \+0x2(?:0[def]|1[0-2]):"),
    ("run-restore", "D", r"GLOBAL \+0x5(?:c[a-f]|d[0-3]):"),
    ("turn-word-sat", "L", r"(?:call33|shadow46)-saturate-\S+ \S+ \d+ (?:gce8|i91f3):"),
    ("turn-dword-test", "L", r"call\S+-next-\S+ ef4b4 \d+ ifd1c0:"), ("var-map-clear", "L", r"call3b-map-next-\S+ \S+ \d+ g5c8:"),
    ("var-alias", "L", r"call3b-(?:map-)?overlap \S+ \d+ g5c8:"), ("push-eye-late", "L", r"call46-\S+ end \d+ gcdc:"),
    ("sun-row", "L", r"ground-state-[37] e71d4 \d+ le[abd]x:"), ("scale-byte", "L", r"ground-state-[57] e89b3 \d+ ledx:"),
    ("ground-clamp", "L", r"ground-below-edge vertex \d+ [xz]:"), ("ground-sun-axis", "L", r"ground-\S+ e70be \d+ leax:"),
    ("shadow-borrow", "L", r"shadow40-lat-borrow \S+ \d+ i91bf:"), ("shadow-stop-1fff", "L", r"shadow40-far-1fff end \d+ ifd8dd:"),
    ("shadow-stop-2400", "L", r"shadow40-fade-2400 end \d+ ifd204:"), ("own-shadow-context", "L", r"shadow82-\S+ end \d+ p91b7:"),
    ("own-shadow-length", "L", r"shadow82-\S+ end \d+ p9126:"), ("obj-shadow-gate", "L", r"shadow41-gate-fa end \d+ ifd8dd:"),
    ("obj-shadow-keep832", "L", r"shadow41-nest-\S+ end \d+ [gh]832:"), ("run-gate", "L", r"shadow4a-sun-fc00 end \d+ i91bd:"),
    ("vec-pair-sign", "L", r"shadow4[16]-\S+ \S+ \d+ ifd8dd:"),
    ("vec-magnitude", "L", r"shadow4[16]-vector-magnitude\S* \S+ \d+ i91f3:"),
    ("obj46-restore", "L", r"shadow46-\S+ end \d+ [gh]cdc:"), ("nested-destination", "L", r"call\S+ e25c0 \d+ ledi:"),
]


# ---- the strips and the sized lights (g2q1) ----------------------------------------------
# Typed in the candidate, which G2Q1_TYPED marks; every row has both forms and the same witness, a changed value in the
# companion lane, where each of these paths has a vector of its own.
G2Q1_TYPED = "static uint8_t table_outcode(uint32_t slot)"
_G2Q1_SHARED = {
    "strip-marks-negative": ("M16(V(0x20710ab2)) != 0 || ", ""),
    "strip-joint-flag": ("    M16(V(0x20710aa8)) = 1;", "    M16(V(0x20710aa8)) = 0;"),
    "strip-lights-first": ("(uint16_t)(first_index << 4)", "((uint32_t)first_index << 4)"),
}
G2Q1_CANDIDATE_EDITS = {
    **_G2Q1_SHARED,
    "light-size-word": (" *= M16(V(0x206fd19e));", " *= M8(V(0x206fd19e));"),
    "strip-global-late": ("    g = G;\n    uint32_t reach", "    uint32_t reach"),
    "strip-global-early": ("switch (strip_form(g))", "switch (strip_form(G))"),
    "strip-far-3a98": ("M16(g + 0xd4d) >= 0x3a98)", "M16(g + 0xd4d) > 0x3a98)"),
    "strip-near-shift": ("M16(V(0x20710aa4)) << 18;", "M16(V(0x20710aa4)) << 17;"),
    "strip-near-inclusive": ("(int32_t)eye >= (int32_t)(low - reach)", "(int32_t)eye > (int32_t)(low - reach)"),
    "strip-first-late": ("    M32(V(0x20710ab4)) = distance;\n"
                         "    distance = eye_distance_sq(g, 0x20710ac4);\n"
                         "    if (distance < 0x200)\n        return STRIP_QUAD;\n",
                         "    uint32_t first = distance;\n"
                         "    distance = eye_distance_sq(g, 0x20710ac4);\n"
                         "    if (distance < 0x200)\n        return STRIP_QUAD;\n"
                         "    M32(V(0x20710ab4)) = first;\n"),
    "strip-ratio-signed": ("(uint32_t)(int32_t)(int16_t)M16(g + 0xce2)", "M16(g + 0xce2)"),
    "strip-ratio-6": ("ratio >= 6 ?", "ratio > 6 ?"),
    "strip-ratio-2": ("ratio >= 2 ?", "ratio > 2 ?"),
    "strip-offset-axis": ("M16(V(0x20710aaa)) = strip_offset(sine,", "M16(V(0x20710aaa)) = strip_offset(cosine,"),
    "strip-corner-order": ("strip_corner(0x20710ac4, 0x20710aae, 1, 2);\n    strip_corner(0x20710ac4, 0x20710aae, 0, 3);",
                           "strip_corner(0x20710ac4, 0x20710aae, 0, 2);\n    strip_corner(0x20710ac4, 0x20710aae, 1, 3);"),
    "strip-joint-order": ("strip_polygon(4, 5, 0, 1);", "strip_polygon(5, 4, 0, 1);"),
    "strip-joint-copy": ("= M32(table + 0x20 + 4 * i);", "= M32(table + 4 * i);"),
    "strip-marks-f00e": ("M32(g + 0x3c0) == 0xf00e)\n        return;", "M16(g + 0x3c0) == 0xf00e)\n        return;"),
    "strip-dash-shift": ("M16(V(0x20710aa4)) << 5), left;", "M16(V(0x20710aa4)) << 4), left;"),
    "strip-dash-count": ("spacing, &left) + 1);", "spacing, &left) + 2);"),
    "strip-dash-bx": ("        SET_BX(spacing), SET_DX(left);", "        SET_DX(left);"),
    "strip-dash-dx": ("        SET_BX(spacing), SET_DX(left);", "        SET_BX(spacing);"),
    "strip-dash-ecx": ("        ecx = 5;", "        ecx = 6;"),
    "strip-dash-edi": ("run_nested(V(0x20710ab8), g);", "run_nested(V(0x20710ab8), g + 4);"),
    "strip-end-early": ("        run_nested(V(0x20710ab8), g);",
                        "        store_strip_point(0x20710abe, read_point_words(V(0x20710ac4)));\n"
                        "        run_nested(V(0x20710ab8), g);"),
    "strip-lights-steps": ("    if (steps > 2) {", "    if (steps > 1) {"),
    "light-pc": ("    M32(PROGRAM_PC) += 0xa;", "    M32(PROGRAM_PC) += 8;"),
    "light-cap-signed": ("if ((int16_t)drawn > 0x60)", "if (drawn > 0x60)"),
    "light-axis-tie": ("if ((z >> 16) > (x >> 16))", "if ((z >> 16) >= (x >> 16))"),
}
_STRIP_ENDS = '''    M8(V(0x20710aa0)) = 0xff;
    SET_AX(M16(V(0x20710abe)));
    SET_BX(M16(V(0x20710ac0)));
    SET_CX(M16(V(0x20710ac2)));
    SET_DI(0);
    table_point();
    table_outcode();
    M8(V(0x20710aa0)) &= AL;
    SET_AX(M16(V(0x20710ac4)));
    SET_BX(M16(V(0x20710ac6)));
    SET_CX(M16(V(0x20710ac8)));
    SET_DI(1);
    table_point();
    table_outcode();
    M8(V(0x20710aa0)) &= AL;
    if (M8(V(0x20710aa0)) != 0)
        goto next;
'''
G2Q1_BASELINE_EDITS = {
    **_G2Q1_SHARED,
    "light-size-word": (" * M16(V(0x206fd19e));", " * M8(V(0x206fd19e));"),
    "strip-global-early": ("ecx = M16(edi + 0xd4d);", "ecx = M16(G + 0xd4d);"),
    # the pointer from before the transforms: put back in its cell, which each routine here reads for itself
    "strip-global-late": (_STRIP_ENDS + "    edi = G;\n", "    uint32_t stale = G;\n" + _STRIP_ENDS +
                          "    M32(V(0x206f900c)) = stale;\n    edi = G;\n"),
    "strip-far-3a98": ("if (ecx >= 0x3a98)", "if (ecx > 0x3a98)"),
    "strip-near-shift": ("M16(V(0x20710aa4)) << 18;", "M16(V(0x20710aa4)) << 17;"),
    "strip-near-inclusive": ("if ((int32_t)M32(edi + 0xcdc) >= lo &&", "if ((int32_t)M32(edi + 0xcdc) > lo &&"),
    "strip-first-late": ("    M32(V(0x20710ab4)) = eax;\n    if (eye_distance_sq(0x20710ac4) < 0x200)\n        goto quad;\n",
                         "    uint32_t first = eax;\n    if (eye_distance_sq(0x20710ac4) < 0x200)\n        goto quad;\n"
                         "    M32(V(0x20710ab4)) = first;\n"),
    "strip-ratio-signed": ("ebx = (uint32_t)(int32_t)(int16_t)M16(edi + 0xce2);", "ebx = M16(edi + 0xce2);"),
    "strip-ratio-6": ("    if (eax >= 6)\n        goto quad;", "    if (eax > 6)\n        goto quad;"),
    "strip-ratio-2": ("    if (eax >= 2)\n        goto line;", "    if (eax > 2)\n        goto line;"),
    "strip-offset-axis": ("M16(V(0x20710aaa)) = (uint16_t)((((int32_t)(int16_t)BX",
                          "M16(V(0x20710aaa)) = (uint16_t)((((int32_t)(int16_t)CX"),
    "strip-corner-order": ("int plus = i == 1 || i == 2;", "int plus = i == 1 || i == 3;"),
    "strip-joint-order": ("            eax = 4;\n            table_first();\n            eax = 5;",
                          "            eax = 5;\n            table_first();\n            eax = 4;"),
    "strip-joint-copy": ("            M32(edi + 4 * i) = M32(esi + 4 * i);\n        esi += 0x20;",
                         "            M32(edi + 4 * i) = M32(esi - 0x20 + 4 * i);\n        esi += 0x20;"),
    "strip-marks-f00e": ("M32(edi + 0x3c0) == 0xf00e)\n        goto next;", "M16(edi + 0x3c0) == 0xf00e)\n        goto next;"),
    "strip-dash-shift": ("SET_CX(5);\n            SET_BX(M16(V(0x20710aa4)) << CL);",
                         "SET_CX(5);\n            SET_BX(M16(V(0x20710aa4)) << 4);"),
    "strip-dash-count": ("SET_AX(AX + 1);\n            M16(V(0x20710aca)) = AX;",
                         "SET_AX(AX + 2);\n            M16(V(0x20710aca)) = AX;"),
    "strip-dash-ecx": ("                M32(V(0x206f9126)) = V(0x20710ab8);",
                       "                SET_CX(6);\n                M32(V(0x206f9126)) = V(0x20710ab8);"),
    "strip-dash-bx": ("                M32(V(0x206f9126)) = V(0x20710ab8);",
                      "                SET_BX(0);\n                M32(V(0x206f9126)) = V(0x20710ab8);"),
    "strip-dash-dx": ("                M32(V(0x206f9126)) = V(0x20710ab8);",
                      "                SET_DX(0);\n                M32(V(0x206f9126)) = V(0x20710ab8);"),
    "strip-dash-edi": ("                M32(V(0x206f9126)) = V(0x20710ab8);",
                       "                edi += 4;\n                M32(V(0x206f9126)) = V(0x20710ab8);"),
    "strip-end-early": ("                M32(V(0x206f9126)) = V(0x20710ab8);",
                        "                M16(V(0x20710abe)) = M16(V(0x20710ac4)), M16(V(0x20710ac0)) = M16(V(0x20710ac6));\n"
                        "                M16(V(0x20710ac2)) = M16(V(0x20710ac8));\n"
                        "                M32(V(0x206f9126)) = V(0x20710ab8);"),
    "strip-lights-steps": ("            if (CX > 2) {", "            if (CX > 1) {"),
    "light-pc": ("static void op_light_point(void)\n{\n    uint32_t keep_pc = M32(V(0x206f9126));",
                 "static void op_light_point(void)\n{\n    uint32_t keep_pc = M32(V(0x206f9126)) - 2;"),
    "light-cap-signed": ("if ((int16_t)AX > 0x60)", "if (AX > 0x60)"),
    "light-axis-tie": ("if ((b >> 16) > (a >> 16))", "if ((b >> 16) >= (a >> 16))"),
}
G2Q1_ROWS = [
    ("strip-far-3a98", "L", r"far-3a98 end 0 path:"), ("strip-near-shift", "L", r"box-\S+ f4b26 0 id0aa0:"),
    ("strip-near-inclusive", "L", r"box-x-low f4b26 0 id0aa0:"), ("strip-first-late", "L", r"next-16 f4b26 0 id0aa0:"),
    ("strip-ratio-signed", "L", r"ratio-negative f4ab9 0 leax:"), ("strip-ratio-6", "L", r"ratio-6\S* end 0 path:"),
    ("strip-ratio-2", "L", r"ratio-2 end 0 path:"), ("strip-offset-axis", "L", r"\S+ f4c0c \d+ id0aa0:"),
    ("strip-corner-order", "L", r"\S+ f4cb8 \d+ table:"), ("strip-joint-order", "L", r"(?:run|quad)\S* f4d27 \d+ drawn:"),
    ("strip-joint-flag", "L", r"\S+ f4d45 \d+ id0aa0:"), ("strip-joint-copy", "L", r"\S+ f4d45 \d+ table:"),
    ("strip-marks-negative", "L", r"marks-negative end 0 id0aa0:"), ("strip-marks-f00e", "L", r"marks-1f00e end 0 id0aa0:"),
    ("strip-dash-shift", "L", r"\S+ f4dee \d+ lebx:"), ("strip-dash-count", "L", r"\S+ f4df9 \d+ id0aa0:"),
    ("strip-dash-ecx", "L", r"(?:quad|line)-\S+ f4e09 0 lecx:"), ("strip-dash-edi", "L", r"(?:quad|line)-\S+ e25c0 0 ledi:"),
    ("strip-dash-bx", "L", r"(?:quad|line)-record callback 0 ebx:"), ("strip-dash-dx", "L", r"(?:quad|line)-record callback 0 edx:"),
    ("strip-end-early", "L", r"\S+ f4e09 \d+ id0aa0:"), ("strip-lights-steps", "L", r"lights-2 end 0 drawn:"),
    ("strip-lights-first", "L", r"edge-wide f4f75 0 i90c0:"), ("light-pc", "L", r"light-\S+ end 0 p9126:"),
    ("light-cap-signed", "L", r"light-cap-8000 f5138 0 s2:"), ("light-axis-tie", "L", r"light-tie f50db 0 lebp:"),
    ("light-size-word", "L", r"light-cap-60 f50f6 0 leax:"),
    ("strip-global-late", "L", r"global-by-table f4a34 0 leax:"), ("strip-global-early", "L", r"global-by-colour end 0 path:"),
]
# --- 1.9g2q2: the generic buildings (0x49, its four kinds, the scattered ones) -------------------------------------------
# Typed in the candidate, which G2Q2_TYPED marks.  The 17 bld- rows of BREAKS keep their names, order and reasons; their
# candidate forms are here, and all but bld-wall-len (equivalent) are scored in the companion lane with the new ones, each
# with its own witness.  bld-colour-none and bld-1174 are equivalent in the walk only: the lane stops inside the building.
G2Q2_TYPED = "static void building_registers(uint32_t kind)"
_G2Q2_SHARED = {
    "bld-size-colour": ("    if (M16(V(0x206f931a)) >= 5 && M16(V(0x206f931a)) <= 6) {",
                        "    if (M16(V(0x206f931a)) >= 5 && M16(V(0x206f931a)) <= 7) {"),
    "bld-90f6": ("    if (kind != 3)\n        M16(V(0x206f90f6)) = 1;", "    M16(V(0x206f90f6)) = 1;"),
    "bld-scatter-colours": ("SCATTERED(scattered_eb48e, 2, 1)", "SCATTERED(scattered_eb48e, 3, 1)"),
    "bld-scatter-kind": ("SCATTERED(scattered_eb48e, 2, 1)", "SCATTERED(scattered_eb48e, 2, 0)"),
}
G2Q2_CANDIDATE_EDITS = {
    **_G2Q2_SHARED,
    "bld-detail": ("    if (mean < height) {\n        M16(t + 0x10) = 0x5f;", "    if (mean <= height) {\n        M16(t + 0x10) = 0x5f;"),
    "bld-inside": ("(int16_t)M16(V(0x206f9190)) <= (int16_t)(b.z + depth))", "(int16_t)M16(V(0x206f9190)) < (int16_t)(b.z + depth))"),
    "bld-radius": ("    if (radius < depth)\n        radius = depth;", "    if (radius < depth)\n        radius = width;"),
    "bld-shade-sign": ("    if (!(light & 0x8000))\n        light = 0;", "    if (light & 0x8000)\n        light = 0;"),
    "bld-wall-min": ("        if (length < 4)\n            length = 4;", "        if (length < 3)\n            length = 3;"),
    "bld-wall-len": ("    if (length >= 0x1e)\n        length = 0x1e;", "    if (length >= 0x1f)\n        length = 0x1f;"),
    "bld-double": ("    if (d < 0x10)\n        d += d;", "    if (d < 0x0f)\n        d += d;"),
    "bld-quarter": ("        w = half.width - (half.width >> 2);", "        w = half.width - (half.width >> 1);"),
    "bld-ridge": ("        M16(t + 0x4a) += w;", "        M16(t + 0x4a) += w >> 1;"),
    "bld-oct-plus": ("    d = d2 + 4;", "    d = d2 + 2;"),
    "bld-oct-diag": ("building_wall(t, w, height, 0x5a82, 0x5a82, t + 0x1e8);", "building_wall(t, d, height, 0x5a82, 0x5a82, t + 0x1e8);"),
    "bld-colour-none": ("        M8(V(0x206f9125)) = 0;\n    } else {", "        M8(V(0x206f9125)) = 1;\n    } else {"),
    "bld-colour-max": ("        if (colour > 7)\n            colour = 7;", "        if (colour > 6)\n            colour = 6;"),
    "bld-kind-neg": ("        kind = colours & 3;", "        kind = colours & 2;"),
    "bld-1174": ("    if (M16(g + 0xdca) == 0)\n        M16(g + 0x1174) = 1;", "    M16(g + 0x1174) = 1;"),
    "bld-template-edi": ("    run_program(t + 4, g);", "    run_program(t + 4, (g & 0xffff0000u) | M16(t + 0xe));"),
    "bld-colour-edi": ("+ colour * 4), destination);", "+ colour * 4), G);"),
    "bld-colour-edi-kept": ("        destination = G;\n", "        destination = edi;\n"),
    "bld-colour-context": ("        M32(V(0x206f919c)) = 0;\n        run_nested(", "        run_nested("),
    "bld-context-lost": ("        M32(V(0x206f919c)) = keep_context;\n        M8(V(0x206f9125)) = 0;", "        M8(V(0x206f9125)) = 0;"),
    "bld-colour-global": ('        keep_context = M32(V(0x206f919c));\n        M32(V(0x206f919c)) = 0;\n        run_nested(M32(V(0x206fdb7c) + colour * 4), destination);\n        M32(V(0x206f919c)) = keep_context;\n        M8(V(0x206f9125)) = 0;\n    }\n    g = G;\n', '        keep_context = M32(V(0x206f919c));\n        M32(V(0x206f919c)) = 0;\n        g = G;\n        run_nested(M32(V(0x206fdb7c) + colour * 4), destination);\n        M32(V(0x206f919c)) = keep_context;\n        M8(V(0x206f9125)) = 0;\n    }\n    if (M16(V(0x206f931a)) == 0xffff)\n        g = G;\n'),
    "bld-size-height": ("scale = M32(M32(G + 0x1198) + 8);", "scale = M32(M32(G + 0x1198) + 4);"),
    "bld-scatter-sizes": ("        building_registers(kind);", "        ebp = esi, esi = edi, edi = ebp; building_registers(kind);"),
    "bld-scatter-base": ("        building_registers(kind);", "        ebp = ebx, ebx = edx, edx = ebp; building_registers(kind);"),
    "bld-entry-base": ("SET_DX(b.base), SET_SI(b.width);", "SET_DX(b.x), SET_SI(b.width);"),
    "bld-colour-ebx": ("        ebx = (uint32_t)b.ebx_high << 16 | b.base;\n", ""),
    "bld-colour-ecx": ("        ecx = (uint32_t)b.ecx_high << 16 | b.z;\n", ""),
    "bld-colour-edx": ("        edx = (uint32_t)b.edx_high << 16 | b.height;\n", ""),
    "bld-colour-ebp": ("        ebp = colour;\n", ""),
    "bld-template-ebx": ("    ebx = (scale & 0xffff0000u) | (uint16_t)((0x7fff - M16(V(0x206f91bb))) << 1);\n", ""),
    "bld-template-ebp": ("    ebp = (uint32_t)b.ebp_high << 16 | height;\n", ""),
    "bld-template-scale": ("        height = size_quotient(scale, height).quotient << 1;\n",
                           "        height = size_quotient(scale, height).quotient << 1;\n        scale = M32(M32(G + 0x1198));\n"),
    "bld-entry-high": ("        eax = far_eax, ecx = far_ecx, edx = far_edx, ebp = kind * 4;\n", ""),
}
G2Q2_BASELINE_EDITS = {
    **_G2Q2_SHARED,
    **{entry[0]: entry[1:3] for entry in BREAKS if entry[0].startswith("bld-")},
    "bld-colour-edi": ("+ ebp * 4);\n        interpret();", "+ ebp * 4);\n        edi = G;\n        interpret();"),
    "bld-colour-edi-kept": ("        ecx = G + 0x5b0;\n        edi = G;\n    }", "        ecx = G + 0x5b0;\n    }"),
    "bld-colour-context": ("        M32(V(0x206f919c)) = 0;\n        keep_pc = M32(V(0x206f9126));\n        M32(V(0x206f9126)) = M32(V(0x206fdb7c)",
                           "        keep_pc = M32(V(0x206f9126));\n        M32(V(0x206f9126)) = M32(V(0x206fdb7c)"),
    "bld-context-lost": ("        M32(V(0x206f919c)) = keep_context;\n        M8(V(0x206f9125)) = 0;\n        edi = G;", "        M8(V(0x206f9125)) = 0;\n        edi = G;"),
    "bld-colour-global": ("        interpret();\n        M32(V(0x206f9126)) = keep_pc;\n        M32(V(0x206f919c)) = keep_context;\n"
                          "        M8(V(0x206f9125)) = 0;\n        edi = G;\n",
                          "        uint32_t early = G;\n        interpret();\n        M32(V(0x206f9126)) = keep_pc;\n        M32(V(0x206f919c)) = keep_context;\n"
                          "        M8(V(0x206f9125)) = 0;\n        edi = early;\n"),
    "bld-size-height": ("ebx = M32(M32(G + 0x1198) + 8);", "ebx = M32(M32(G + 0x1198) + 4);"),
    "bld-scatter-sizes": ("        building_kind(kind);", "        ebp = esi, esi = edi, edi = ebp; building_kind(kind);"),
    "bld-scatter-base": ("        building_kind(kind);", "        ebp = ebx, ebx = edx, edx = ebp; building_kind(kind);"),
    "bld-entry-base": ("    SET_DX(M16(esi + 8));\n    SET_CX(M16(esi + 0xc));", "    SET_DX(M16(esi + 6));\n    SET_CX(M16(esi + 0xc));"),
    "bld-colour-ebx": ("+ ebp * 4);\n        interpret();", "+ ebp * 4);\n        ebx = 0;\n        interpret();"),
    "bld-colour-ecx": ("+ ebp * 4);\n        interpret();", "+ ebp * 4);\n        ecx = 0;\n        interpret();"),
    "bld-colour-edx": ("+ ebp * 4);\n        interpret();", "+ ebp * 4);\n        edx = 0;\n        interpret();"),
    "bld-colour-ebp": ("+ ebp * 4);\n        interpret();", "+ ebp * 4);\n        ebp = p;\n        interpret();"),
    "bld-template-ebx": ("    run_program(t + 4, edi);", "    ebx = 0;\n    run_program(t + 4, edi);"),
    "bld-template-ebp": ("    run_program(t + 4, edi);", "    ebp = 0;\n    run_program(t + 4, edi);"),
    "bld-template-scale": ("        SET_SI(s), SET_DI(d), SET_BP(p);\n    }\n    M16(t + 2) = AX;",
                           "        SET_SI(s), SET_DI(d), SET_BP(p);\n        ebx = M32(M32(G + 0x1198));\n    }\n    M16(t + 2) = AX;"),
    "bld-entry-high": ("    publish_eye_turned(eye_done, turned, depth, entry_ecx, entry_edx);\n    esi = keep_esi;\n    SET_AX(M16(esi + 4));",
                       "    publish_eye_turned(eye_done, turned, depth, entry_ecx, entry_edx);\n    ecx = entry_ecx, edx = entry_edx;\n    esi = keep_esi;\n    SET_AX(M16(esi + 4));"),
}
G2Q2_ROWS = [
    ("bld-detail", "L", r"detail-tie-\S+ (?:f5a0c|f626c|f6adc|f7930) \d+ template:"),
    ("bld-inside", "L", r"face\d-in-\S+ (?:f5a0c|f626c|f6adc|f7930) \d+ g832:"),
    ("bld-radius", "L", r"size\d-\S+ (?:f5a0c|f626c|f6adc|f7930) \d+ template:"),
    ("bld-size-colour", "L", r"build\d-7-\S+ (?:f5a0c|f626c|f6adc|f7930) \d+ template:"),
    ("bld-shade-sign", "L", r"build\d-\S+ (?:f5a0c|f626c|f6adc|f7930) \d+ template:"),
    ("bld-wall-min", "L", r"limit-\S+ (?:f5a0c|f626c|f6adc|f7930) \d+ template:"),
    ("bld-double", "L", r"size\d-\S+ (?:f5a0c|f626c|f6adc|f7930) \d+ template:"),
    ("bld-quarter", "L", r"build2-\S+ f6adc \d+ template:"),
    ("bld-ridge", "L", r"build1-\S+ f626c \d+ template:"),
    ("bld-oct-plus", "L", r"build3-\S+ f7930 \d+ template:"),
    ("bld-oct-diag", "L", r"build3-\S+ f7930 \d+ template:"),
    ("bld-colour-none", "L", r"\S+ e9801 \d+ i9125:"),
    ("bld-colour-max", "L", r"build\d-7-off e9850 \d+ p9126:"),
    ("bld-kind-neg", "L", r"build3-f-on e70\w+ \d+ i90f6:"),
    ("bld-1174", "L", r"build\d-\S+-on (?:f5a0c|f626c|f6adc|f7930) \d+ g1174:"),
    ("bld-90f6", "L", r"build3-\S+ f7930 \d+ i90f6:"),
    ("bld-template-edi", "L", r"build\d-\S+ (?:f5a0c|f626c|f6adc|f7930) \d+ ledi:"),
    ("bld-colour-edi", "L", r"build\d-\S+ e9850 \d+ ledi:"),
    ("bld-colour-edi-kept", "L", r"eye-computed\S* e9850 \d+ ledi:"),
    ("bld-colour-context", "L", r"build\d-\S+ e9850 \d+ i919c:"),
    ("bld-context-lost", "L", r"build\d-\S+ e9887 \d+ i919c:"),
    ("bld-colour-global", "L", r"colours-move-\S+ e9887 \d+ gc90:"),
    ("bld-size-height", "L", r"size\d-\S+ (?:f5a0c|f626c|f6adc|f7930) \d+ template:"),
    ("bld-scatter-colours", "L", r"scattered-\S+ e97d6 \d+ i931a:"),
    ("bld-scatter-kind", "L", r"scattered-b48e e70\w+ \d+ template:"),
    ("bld-scatter-sizes", "L", r"scattered-\S+ e97d6 \d+ lesi:"),
    ("bld-scatter-base", "L", r"scattered-\S+ e97d6 \d+ lebx:"),
    ("bld-entry-base", "L", r"recorder-\d recorder \d+ ledx:"),
    ("bld-colour-ebx", "L", r"colours\S+ native \d+ lebx:"),
    ("bld-colour-ecx", "L", r"colours\S+ native \d+ lecx:"),
    ("bld-colour-edx", "L", r"colours\S+ native \d+ ledx:"),
    ("bld-colour-ebp", "L", r"colours\S+ native \d+ lebp:"),
    ("bld-template-ebx", "L", r"template\S+ native \d+ lebx:"),
    ("bld-template-ebp", "L", r"template\S+ native \d+ lebp:"),
    ("bld-template-scale", "L", r"template[12]-copy native \d+ lebx:"),
    ("bld-entry-high", "L", r"entry-stub native \d+ l(?:ecx|edx):"),
]
# g2r1: the walk, the grids and the ground tiles.  Lane (L) rows with their witnesses; both trees' forms.
G2R1_TYPED = "static void tile_cell(uint16_t col, uint16_t row)"
G2R1_CANDIDATE_EDITS = {
    'grid-walk-order-rows': ('        for (r = (int16_t)M16(V(0x206fdc04)); r > (int16_t)M16(V(0x206fd91c)); r--)\n            ROW((uint16_t)r)\n        for (r = (int16_t)M16(V(0x206fdc02)); r < (int16_t)M16(V(0x206fd91c)); r++)\n            ROW((uint16_t)r)\n',
        '        for (r = (int16_t)M16(V(0x206fdc02)); r < (int16_t)M16(V(0x206fd91c)); r++)\n            ROW((uint16_t)r)\n        for (r = (int16_t)M16(V(0x206fdc04)); r > (int16_t)M16(V(0x206fd91c)); r--)\n            ROW((uint16_t)r)\n'),
    'grid-walk-order-cols': ('        for (c2 = (int16_t)M16(V(0x206fdbfe)); c2 < (int16_t)M16(V(0x206fd91a)); c2++) \\\n            cell_callback((uint16_t)c2, (row));                               \\\n        for (c2 = (int16_t)M16(V(0x206fdc00)); c2 > (int16_t)M16(V(0x206fd91a)); c2--) \\\n            cell_callback((uint16_t)c2, (row));                               \\\n',
        '        for (c2 = (int16_t)M16(V(0x206fdc00)); c2 > (int16_t)M16(V(0x206fd91a)); c2--) \\\n            cell_callback((uint16_t)c2, (row));                               \\\n        for (c2 = (int16_t)M16(V(0x206fdbfe)); c2 < (int16_t)M16(V(0x206fd91a)); c2++) \\\n            cell_callback((uint16_t)c2, (row));                               \\\n'),
    'grid-walk-clamp-count': ('        M16(V(to)) = (int16_t)sum > (int16_t)M16(V(top)) ? M16(V(top)) : sum;',
        '        M16(V(to)) = (int16_t)sum > (int16_t)M16(V(top)) ? M16(V(top)) + 1 : sum;'),
    'grid-walk-restore': ('    for (i = 11; i-- > 0; )\n        M16(V(at[i])) = keep[i];\n    M32(V(0x206fd910))',
        '    for (i = 10; i-- > 0; )\n        M16(V(at[i])) = keep[i];\n    M32(V(0x206fd910))'),
    'grid-walk-divide': ('    return fs98_idiv16(offset & 0x8000 ? 0xffff : 0, offset, size, NULL);',
        '    return fs98_idiv16(0, offset, size, NULL);'),
    'grid-walk-callback': ('        SET_BX(col);\n        SET_CX(row);\n        routine(at)();',
        '        SET_BX(col + 1);\n        SET_CX(row);\n        routine(at)();'),
    'grid-odd-sign': ('        if (!grid_facing(corner + 0x10, corner, below))',
        '        if (grid_facing(corner + 0x10, corner, below))'),
    'grid-even-sign': ('            M16(V(0x206fd926)) = k2, M16(V(0x206fd93c)) = k0;\n            if (back)',
        '            M16(V(0x206fd926)) = k2, M16(V(0x206fd93c)) = k0;\n            if (!back)'),
    'grid-restore': ('            M16(V(0x206fd93e)) = k1, M16(V(0x206fd93c)) = k0;\n            if (!back)',
        '            M16(V(0x206fd93e)) = k1;\n            if (!back)'),
    'grid-uv-swap': ('        v[2 - i].c[1] = (uint32_t)(uv & 0xff) << 16;\n        v[2 - i].c[0] = (uint32_t)(uv >> 8) << 16;',
        '        v[2 - i].c[0] = (uint32_t)(uv & 0xff) << 16;\n        v[2 - i].c[1] = (uint32_t)(uv >> 8) << 16;'),
    'grid-skip-sign': ('        M32(V(0x206f9126)) = p + (uint32_t)(int32_t)(int16_t)n;',
        '        M32(V(0x206f9126)) = p + n;'),
    'grid-loop-reset': ('            x = 0;\n            z = (uint16_t)(z + M16(V(0x206fd928)));',
        '            x = M16(V(0x206fd926));\n            z = (uint16_t)(z + M16(V(0x206fd928)));'),
    'grid-floor-c90': ('                M16(g + 0xc90) = 0;\n                polygon_count();',
        '                polygon_count();'),
    'grid-slot-height': ('            M16(slot + 0xe) = M16(p);\n            height = M16(p + 2);\n            M16(slot + 0xc) = height;\n            p += 4;\n            transform_to((point_words){x + M16(V(0x206f91ef)), height, z + M16(V(0x206f91f1))}, slot);\n',
        '            M16(slot + 0xe) = M16(p);\n            height = M16(p + 2);\n            p += 4;\n            transform_to((point_words){x + M16(V(0x206f91ef)), height, z + M16(V(0x206f91f1))}, slot);\n'),
    'tile-copy-slot': ('            for (i = 0; i < 12; i++)\n                M8(out + i) = M8(slot + i);',
        '            for (i = 0; i < 8; i++)\n                M8(out + i) = M8(slot + i);'),
    'tile-count-after': ('    if (vertices < M16(V(0x206fdc1a)))',
        '    if ((uint32_t)(uint16_t)(M16(V(0x206fd922)) + 1) * (uint16_t)(M16(V(0x206fd924)) + 1) < M16(V(0x206fdc1a)))'),
    'tile-restart': ('    polygon_restart();\n    indexed_flat_first(0);',
        '    indexed_flat_first(0);'),
    'tile-index-width': ('((uint32_t)(int32_t)(int16_t)index << 4) + M32(V(0x206fdc16))',
        '(uint32_t)(int32_t)(int16_t)(uint16_t)(index << 4) + M32(V(0x206fdc16))'),
    'grid-index-width': ('    corner = (uint32_t)(int32_t)(int16_t)(uint16_t)(M16(V(0x206fd93a)) << 4) + M32(V(0x206f912a));',
        '    corner = ((uint32_t)(int32_t)(int16_t)M16(V(0x206fd93a)) << 4) + M32(V(0x206f912a));'),
    'tile-cell-index-width': ('    base = (uint32_t)(int32_t)(int16_t)(uint16_t)(M16(V(0x206fd93a)) << 4) + M32(V(0x206fdc16));',
        '    base = (uint32_t)(uint16_t)(M16(V(0x206fd93a)) << 4) + M32(V(0x206fdc16));'),   # the word loses its sign
}
G2R1_BASELINE_EDITS = {
    'grid-walk-order-rows': G2R1_CANDIDATE_EDITS['grid-walk-order-rows'],
    'grid-walk-order-cols': ('        for (c2 = (int16_t)M16(V(0x206fdbfe)); c2 < (int16_t)M16(V(0x206fd91a)); c2++) \\\n            CELL((uint16_t)c2, (row))                                         \\\n        for (c2 = (int16_t)M16(V(0x206fdc00)); c2 > (int16_t)M16(V(0x206fd91a)); c2--) \\\n            CELL((uint16_t)c2, (row))                                         \\\n',
        '        for (c2 = (int16_t)M16(V(0x206fdc00)); c2 > (int16_t)M16(V(0x206fd91a)); c2--) \\\n            CELL((uint16_t)c2, (row))                                         \\\n        for (c2 = (int16_t)M16(V(0x206fdbfe)); c2 < (int16_t)M16(V(0x206fd91a)); c2++) \\\n            CELL((uint16_t)c2, (row))                                         \\\n'),
    'grid-walk-clamp-count': ('            SET_AX(M16(V(top)));                                              \\\n',
        '            SET_AX(M16(V(top)) + 1);                                          \\\n'),
    'grid-walk-restore': G2R1_CANDIDATE_EDITS['grid-walk-restore'],
    'grid-walk-divide': ('    SET_DX((int16_t)AX < 0 ? 0xffff : 0);\n    idiv16(M16(V(0x206fd926)));',
        '    SET_DX(0);\n    idiv16(M16(V(0x206fd926)));'),
    'grid-walk-callback': ('      SET_BX(b_); SET_CX(c_); routine(',
        '      SET_BX(b_ + 1); SET_CX(c_); routine('),
    'grid-odd-sign': ('        if (!grid_facing())\n            grid_triangle();\n        k0',
        '        if (grid_facing())\n            grid_triangle();\n        k0'),
    'grid-even-sign': G2R1_CANDIDATE_EDITS['grid-even-sign'],
    'grid-restore': G2R1_CANDIDATE_EDITS['grid-restore'],
    'grid-uv-swap': G2R1_CANDIDATE_EDITS['grid-uv-swap'],
    'grid-skip-sign': ('        eax = (uint32_t)(int32_t)(int16_t)AX;\n        esi += eax;',
        '        eax = AX;\n        esi += eax;'),
    'grid-loop-reset': G2R1_CANDIDATE_EDITS['grid-loop-reset'],
    'grid-floor-c90': ('                M16(edi + 0xc90) = 0;\n                polygon_count();',
        '                polygon_count();'),
    'grid-slot-height': ('            M16(edi + 0xe) = M16(esi);\n            SET_BX(M16(esi + 2));\n            M16(edi + 0xc) = BX;\n            esi += 4;\n            {\n                uint32_t s = esi;\n\n                SET_AX(x + M16(V(0x206f91ef)));\n                SET_DX(z + M16(V(0x206f91f1)));\n                point_from_words();\n                esi = s;\n            }\n',
        '            M16(edi + 0xe) = M16(esi);\n            SET_BX(M16(esi + 2));\n            esi += 4;\n            {\n                uint32_t s = esi;\n\n                SET_AX(x + M16(V(0x206f91ef)));\n                SET_DX(z + M16(V(0x206f91f1)));\n                point_from_words();\n                esi = s;\n            }\n'),
    'tile-copy-slot': ('            for (i = 0; i < 12; i++)\n                M8(edi + i) = M8(esi + i);',
        '            for (i = 0; i < 8; i++)\n                M8(edi + i) = M8(esi + i);'),
    'tile-count-after': ('    if (AX < M16(V(0x206fdc1a)))',
        '    if (p < M16(V(0x206fdc1a)))'),
    'tile-restart': ('    polygon_restart();\n    eax = 0;\n    table_first();',
        '    eax = 0;\n    table_first();'),
    'tile-index-width': ('    eax = (uint32_t)(int32_t)(int16_t)index << 4;\n    eax += M32(V(0x206fdc16));',
        '    eax = (uint32_t)(int32_t)(int16_t)(uint16_t)(index << 4);\n    eax += M32(V(0x206fdc16));'),
    'grid-index-width': ('    corner = (uint32_t)(int32_t)(int16_t)AX + M32(V(0x206f912a));',
        '    corner = ((uint32_t)(int32_t)(int16_t)M16(V(0x206fd93a)) << 4) + M32(V(0x206f912a));'),
    'tile-cell-index-width': G2R1_CANDIDATE_EDITS['tile-cell-index-width'],
}
G2R1_ROWS = [
    ('grid-walk-order-rows', "L", r"walk-\S+ walk \d+ lecx:"),
    ('grid-walk-order-cols', "L", r"walk-\S+ walk \d+ lebx:"),
    ('grid-walk-clamp-count', "L", r"walk-\S+ walk \d+ l(?:ebx|ecx):"),
    ('grid-walk-restore', "L", r"walk-\S+ end \d+ wimage:"),
    ('grid-walk-divide', "L", r"walk-before walk \d+ l(?:ebx|ecx):"),
    ('grid-walk-callback', "L", r"walk-\S+ walk \d+ lebx:"),
    ('grid-odd-sign', "L", r"(?:grid|floor|facing|eye)-\S+ end \d+ (?:draws|drawn):"),
    ('grid-even-sign', "L", r"(?:grid|floor|facing|eye)-\S+ end \d+ (?:draws|drawn):"),
    ('grid-restore', "L", r"(?:grid|floor|facing|eye)-\S+ end \d+ (?:wimage|wglobal|draws|drawn):"),
    ('grid-uv-swap', "L", r"(?:grid|floor|facing|eye)-\S+ end \d+ (?:draws|drawn):"),
    ('grid-skip-sign', "L", r"skip-2000 e93dc \d+ lesi:"),
    ('grid-loop-reset', "L", r"loop-dz-0 e948e \d+ l(?:eax|esi|edi):"),
    ('grid-floor-c90', "L", r"floor-\S+ end \d+ (?:draws|drawn|wglobal):"),
    ('grid-slot-height', "L", r"grid-\S+ end \d+ (?:block|draws|drawn|wglobal|wimage):"),
    ('tile-copy-slot', "L", r"(?:tile|detail)-\S+ end \d+ block:"),
    ('tile-count-after', "L", r"count-wrap end \d+ wimage:"),
    ('tile-restart', "L", r"tile-flat-\S+ end \d+ (?:draws|drawn|wglobal):"),
    ('tile-index-width', "L", r"vertex-800 ea3b4 \d+ leax:"),
    ('grid-index-width', "L", r"cell-\S+-800 e9(?:573|674) \d+ leax:"),
    ('tile-cell-index-width', "L", r"tcell-\S+-800 e(?:9f0c|a067) \d+ leax:"),
]
# the inherited tile rows whose anchors the typed code moved (scored as before)
G2R1_INHERITED_EDITS = {
    'tile-height-edge': ('    else if (row == 0)\n        bit = 0x04;',
        '    else if (row == 0)\n        bit = 0x40;'),
    'tile-height-add': ('(uint8_t)(p + (p >> 8))',
        '(uint8_t)(p ^ (p >> 8))'),
    'tile-step': ('        M32(V(0x206fd940)) = fs98_div32(0, 0xff0000, M16(V(0x206fd922)), NULL);',
        '        M32(V(0x206fd940)) = fs98_div32(0, 0xff0000, M16(V(0x206fd922)), NULL) + 1;'),
    'tile-floor-height': ('            (int16_t)M16(g + 0xce2) <= (int16_t)M16(V(0x206fdbfa))) {',
        '            (int16_t)M16(g + 0xce2) < (int16_t)M16(V(0x206fdbfa))) {'),
    'tile-vertex-word': ('M16(out + 0xe) = (uint16_t)((p >> 16) + M16(V(0x206fdc14)));',
        'M16(out + 0xe) = (uint16_t)((p >> 16) + M16(V(0x206fdc12)));'),
    'tile-facing-sign': ('    return (int32_t)(sum >> 32) < 0;\n}\n\n/* A textured triangle',
        '    return (int32_t)(sum >> 32) <= 0;\n}\n\n/* A textured triangle'),
    'tile-first-word': ('    if (first)\n        M16(V(0x206f921b)) = word;\n    if (M16(V(0x206fdc31)) == 0)',
        '    if (first)\n        M16(V(0x206f921b)) = word ^ 1;\n    if (M16(V(0x206fdc31)) == 0)'),
    'tile-ret': ('    M32(V(0x206fd968)) = ret;\n    observe_textured(TEXTURED_TILE_RETURN, 0, 0);\n    fast_triangle(0, vertices);',
        '    M32(V(0x206fd968)) = ret + 1;\n    observe_textured(TEXTURED_TILE_RETURN, 0, 0);\n    fast_triangle(0, vertices);'),
    'tile-diag': (' ^ sar16(M16(V(0x206fdc10)), shift);',
        ';'),
    'tile-whole-one': ('        mask = rows == 0 ? 0xf0 : 0xf3;',
        '        mask = rows == 0 ? 0xf0 : 0xfc;'),
    'tile-fit': ('    if (vertices < M16(V(0x206fdc1a)))\n        tile_grid();',
        '    if (vertices <= M16(V(0x206fdc1a)))\n        tile_grid();'),
    'tile-flat-colour': ('(0x6900 | M16(V(0x206fdc14)) >> 8)',
        '(0x6800 | M16(V(0x206fdc14)) >> 8)'),
    'tile-cell-eye': ('                M16(g + 0x832) = 2;\n        }\n    }\n}',
        '                M16(g + 0x832) = 3;\n        }\n    }\n}'),
}
POSITION_D = frozenset(name for name, lane, _ in POSITION_ROWS + G2O_ROWS + G2P_ROWS + G2Q1_ROWS + G2Q2_ROWS + G2R1_ROWS + G2R2_ROWS if lane == "D")
POSITION_WITNESS = {name: witness for name, _, witness in POSITION_ROWS + G2O_ROWS + G2P_ROWS + G2Q1_ROWS + G2Q2_ROWS + G2R1_ROWS + G2R2_ROWS}


def position_entries(source_text, lane="D"):
    """The g2n, g2o, g2p, g2q1, g2q2, g2r1 and g2r2 rows of one lane for this source's form (D: scored here, plus rel-alt-early)."""
    typed = POSITION_TYPED in source_text
    edits = POSITION_CANDIDATE_EDITS if typed else POSITION_BASELINE_EDITS
    names = [name for name, row_lane, _ in POSITION_ROWS if row_lane == lane]
    if lane == "D":
        names += list(POSITION_UNSCORED)
    rows = {name: (name, *edits[name]) for name in names if name in edits}
    typed_o = G2O_TYPED in source_text
    g2o = G2O_CANDIDATE_EDITS if typed_o else G2O_BASELINE_EDITS
    for name, row_lane, _ in G2O_ROWS:
        if row_lane != lane or name not in g2o:
            continue
        rows[name] = (name, *g2o[name])
    g2p = G2P_CANDIDATE_EDITS if G2P_TYPED in source_text else G2P_BASELINE_EDITS
    rows.update((name, (name, *g2p[name])) for name, row_lane, _ in G2P_ROWS if row_lane == lane)
    g2q1 = G2Q1_CANDIDATE_EDITS if G2Q1_TYPED in source_text else G2Q1_BASELINE_EDITS
    rows.update((name, (name, *g2q1[name])) for name, row_lane, _ in G2Q1_ROWS if row_lane == lane)
    g2q2 = G2Q2_CANDIDATE_EDITS if G2Q2_TYPED in source_text else G2Q2_BASELINE_EDITS
    rows.update((name, (name, *g2q2[name])) for name, row_lane, _ in G2Q2_ROWS if row_lane == lane and name in g2q2)
    g2r1 = G2R1_CANDIDATE_EDITS if G2R1_TYPED in source_text else G2R1_BASELINE_EDITS
    rows.update((name, (name, *g2r1[name])) for name, row_lane, _ in G2R1_ROWS if row_lane == lane)
    g2r2 = G2R2_CANDIDATE_EDITS if G2R2_TYPED in source_text else G2R2_BASELINE_EDITS
    rows.update((name, (name, *g2r2[name])) for name, row_lane, _ in G2R2_ROWS if row_lane == lane)
    return rows


def position_witness(name, output):
    """A D row counts only with its witness in the default walk's difference report."""
    witness = POSITION_WITNESS.get(name)
    return witness is None or re.search(rf"^scenario \d+: after op \d+, {witness}", output, re.M) is not None


def entries_for_source(source_text, broad=False):
    observed_flat = "_g3dflb" in source_text
    flat = {entry[0]: entry for entry in FLAT_BREAKS}
    legacy = "static void crossing(void)" in source_text
    if legacy:
        flat.update((entry[0], entry) for entry in LEGACY_FLAT_BREAKS)
        if observed_flat:
            flat.update((entry[0], entry) for entry in LEGACY_FLAT_OVERRIDES)
    if not observed_flat:
        for name, before, after in flat.values():
            flat[name] = (name, *(anchor.replace("&remainder", "NULL").replace(
                " observe_flat(4, 0x206f929a, 0);", "") for anchor in (before, after)))
        before = "    ebp = eax;\n" if legacy else "    ebp = quotient;\n"
        flat["flat-quotient-ebp"] = surface_edit(source_text, "flat-quotient-ebp", "crossing", before, "")
        flat["flat-loop-signed-branch"] = surface_edit(source_text, "flat-loop-signed-branch", "op_plane_facet",
                                                       "} while (counter != 0);", "} while ((int32_t)counter > 0);")
    if "_g3dlnb" in source_text:
        for name, function, address in (("onto-y-low-neg", "onto_y_low", "0x206e18ee"),
                                        ("onto-x-high-sub", "onto_x_high", "0x206e19be")):
            before = f"ONTO_FLAT({function},"
            flat[name] = (name, *(anchor.replace(before, f"{before} {address},") for anchor in flat[name][1:]))
    surface = surface_entries(source_text)
    available = {entry[0]: entry for entry in BREAKS}
    available.update(flat)
    available.update(surface)
    available.update(line_entries(source_text))
    available.update(point_row_entries(source_text))
    transforms = transform_entries(source_text)
    available.update((name, transforms[name]) for name in TRANSFORM_MUTATIONS)
    available.update((name, entry) for name, entry in transforms.items() if name not in TRANSFORM_MUTATIONS)
    available.update(mesh_entries(source_text))
    available.update(program_entries(source_text))
    available.update(position_entries(source_text))
    if G2Q2_TYPED in source_text:   # the inherited building rows, re-anchored on the typed code; reasons kept
        available.update((entry[0], (entry[0], *G2Q2_CANDIDATE_EDITS[entry[0]], *entry[3:])) for entry in BREAKS if entry[0].startswith("bld-"))
    if G2R1_TYPED in source_text:
        available.update((entry[0], (entry[0], *G2R1_INHERITED_EDITS[entry[0]], *entry[3:])) for entry in BREAKS if entry[0] in G2R1_INHERITED_EDITS)
    if G2R2_TYPED in source_text:
        available.update((entry[0], (entry[0], *G2R2_INHERITED_EDITS[entry[0]], *entry[3:])) for entry in BREAKS if entry[0] in G2R2_INHERITED_EDITS)
    return [entry for name, entry in available.items()
            if all(observer in source_text for observer in ENTRY_OBSERVERS.get(name, ()))
            and (name != "ground-count-word" or "_g3dtfb" in source_text)
            and (broad or name in FOCUSED_BREAKS or name in surface or name in LINE_NEW or name in TRANSFORM_MUTATIONS or name in MESH_MUTATIONS or name in PROGRAM_NEW
                or name in POSITION_D or name in POSITION_UNSCORED)]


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


SURFACE_VARIANTS = {
    "stream-start-next": 2,
    "stream-forced-two-word": 1,
    "surface-modifier-count": 3,
    "indexed-negative-first-next": 3,
    "indexed-overlap": 1,
    "line-map-return": 2,
    "line-index-exchange": 2,
    "wrapper-0a": 1,
    "wrapper-0b": 1,
    "wrapper-2a": 4,
    "wrapper-20": 5,
    "wrapper-60": 5,
    "wrapper-7a": 5,
    "wrapper-7b": 5,
    "wrapper-mesh_triangle": 2,
    "wrapper-mesh_vertex": 1,
    "wrapper-strip_segment": 2,
    "wrapper-op_grid": 2,
    "wrapper-tile_grid": 2,
    "wrapper-tile_flat": 1,
    "face-scale-sign": 6,
    "plane-scale-sign": 5,
    "face-map-low-borrow": 3,
    "plane-map-alt-vector": 4,
    "map-dot-carry": 2,
    "facing-overflow": 2,
    "shade-word-wrap": 3,
    "shade-ambient-twice": 2,
    "separation-skip-pc": 2,
    "face-count-zero-edge": 1,
    "face-count-one-edge": 1,
    "face-count-two": 1,
    "facet-count-zero-edge": 1,
    "facet-count-one-edge": 1,
    "facet-count-two": 1,
    "face-away-wide-pc": 2,
    "facet-away-wide-pc": 2,
    "face-map-close": 2,
    "facet-map-no-close": 4,
    "plane-facet-shade-gate": 5,
    "plane-facet-wrap-pc": 1,
    "wrapper-25": 3,
    "wrapper-29": 2,
    "wrapper-2d": 1,
    "wrapper-30": 2,
    "wrapper-68": 2,
    "wrapper-69": 2,
    "wrapper-6b": 2,
    "wrapper-6e": 2,
    "wrapper-84": 2,
    "wrapper-mesh_facing": 6,
}
SURFACE_CASES = len(SURFACE_VARIANTS)
# Without the observer the two sides cannot stop on these loop edges.
SURFACE_BOUNDED_CASES = {
    "face-count-zero-edge", "face-count-one-edge",
    "facet-count-zero-edge", "facet-count-one-edge",
}
SURFACE_ROW_HEADER = r"^G3D surface \S+ variant \S+ \S+:"
SURFACE_ROW = (
    r"^G3D surface ([\w-]+) variant (\d+) (retail|ours): events (\d+) writes (\d+) "
    r"closes (\d+) pc (\d+) marker ([0-9a-f]{8}) (PASS|DIFF)$"
)


def surface_witness(name, output, observed=True):
    pins = SURFACE_WITNESSES.get(name)
    if pins is None and observed:
        pins = SURFACE_INHERITED_WITNESSES.get(name)
    if pins is None:
        return True
    case, *rows = pins
    who = rf"^G3D surface {re.escape(case)} variant (\d+) ours "
    for at, occurrence, field, values in rows:
        pattern = who + (rf"checkpoint {at:08x} occurrence {occurrence} field {field} "
                         r"expected ([0-9a-f]{8}), got ([0-9a-f]{8})$")
        found = [(int(variant), int(old, 16), int(new, 16))
                 for variant, old, new in re.findall(pattern, output, re.M)]
        if sorted(found) != sorted(values):
            return False
    events = SURFACE_EVENT_WITNESSES.get(name, ())
    if events:
        pattern = who + (r"(missing|extra) event (\d+) phase ([0-9a-f]{8}) "
                         r"payload ((?:[0-9a-f]{8} ){7}[0-9a-f]{8})$")
        found = [(int(variant), kind, int(position), int(phase, 16),
                  tuple(int(word, 16) for word in payload.split()))
                 for variant, kind, position, phase, payload in re.findall(pattern, output, re.M)]
        if sorted(found) != sorted(events):
            return False
    for variant, side, closes, pc, marker, verdict, *writes in SURFACE_OUTCOME_WITNESSES.get(name, ()):
        write_count = str(writes[0]) if writes else r"\d+"
        if not re.search(rf"^G3D surface {re.escape(case)} variant {variant} {side}: events \d+ writes {write_count} "
                         rf"closes {closes} pc {pc} marker {marker:08x} {verdict}$", output, re.M):
            return False
    return True


def surface_lane(output, observed=True, focus=None):
    """Check each case, variant and side once, plus the case-level summary."""
    fault = re.search(r"^G3D surface [\w-]+ variant \d+ \w+ fault or guard", output, re.M) is not None
    summary = re.findall(r"^G3D surface directed: (\d+) cases, (\d+) differ, (\d+) faults$", output, re.M)
    if len(summary) != 1:
        return False, fault
    cases, differ, faults = map(int, summary[0])
    inventory = {case: count for case, count in SURFACE_VARIANTS.items()
                 if observed or case not in SURFACE_BOUNDED_CASES}
    if focus in SURFACE_FOCUS:
        case = SURFACE_WITNESSES[focus][0]
        inventory = {case: inventory[case]}
    expected = {(case, str(variant), side) for case, count in inventory.items()
                for variant in range(count) for side in ("retail", "ours")}
    rows = re.findall(SURFACE_ROW, output, re.M)
    actual = {row[:3] for row in rows}
    differences = {case for case, *_, verdict in rows if verdict == "DIFF"}
    fault = fault or faults > 0
    retail_passed = all(row[2] != "retail" or row[-1] == "PASS" for row in rows)
    return (not fault and cases == len(inventory) and differ == len(differences)
            and retail_passed and len(re.findall(SURFACE_ROW_HEADER, output, re.M)) == len(rows)
            and len(rows) == len(actual) and actual == expected), fault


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


MAIN_PREREQ = ["bin/difftest/" + file for file in
               ("maindiff.exe", "MAIN_retail.dll", "MAIN_ours.dll", "NUMERIC_retail.dll")]


def prepare(w):
    # its own copy, so a hang can be killed without touching other runs
    shutil.copy(os.path.join(w.root, "bin/difftest/g3ddiff.exe"), os.path.join(w.root, "bin/difftest/g3ddiff_break.exe"))


def prepare_main(w):
    w.checked(["tools/ofs", "maindiff"], w.root, "prepare-maindiff", timeout=None)
    if not all(Path(w.root, file).is_file() for file in MAIN_PREREQ):
        raise break_pool.SetupFailed(f"{w.root}: Wine-free maindiff build did not stage its inputs")
    prepare(w)


# A watchdog cut (g3ddiff's dispatch bound on a looping ours scenario) is a harness guard, never a catch.
G3D_FATAL = re.compile(
    r"^G3D (?:(?:facet fault|(?:row|shaded|textured|st|flat) fault or guard|st trap guard|watchdog):"
    r"|(?:surface|line|transform) [\w-]+ variant [0-9]+ \w+ fault or guard\b)", re.M)
DIRECTED = re.compile(r"G3D .* directed: .*")
COVERAGE = re.compile(r"  (?:ops \(.*|\+3c by magnitude bits: .*|\+44 with .*|\+64 opcodes covered: .*|"
                      r"programs .*|opcodes emitted: .*|drawn: .*)")


def fatal(run):
    return bv.fatal(run.stdout, run.stderr) or G3D_FATAL.search(run.stdout) or G3D_FATAL.search(run.stderr)


def fixture_verdict(run, summaries, legacy=False):
    footer = re.findall(r"^G3D line directed: \d+ cases, (\d+) differ, 0 faults$", run.stdout, re.M)
    complete = ((legacy or not fatal(run)) and line_lane(run.stdout) and len(summaries) == 1
                and [summaries[0].split()[-2]] == footer
                and run.returncode == int(int(footer[0]) > 0))
    return "complete" if complete else "incomplete"


def scored_verdict(entry, run, last, dispatch, line_focus, transform_focus, source_text, legacy=False, archive=False):
    name = entry[0]
    # only a finished comparison that reports differences is a catch: a crash, a load failure
    # or a harness guard (exit 2-6) is not, as main_breaks.py learnt from 27 hidden misses
    surface_consistent, surface_fault = ((True, False) if dispatch or line_focus or transform_focus else
                                         surface_lane(run.stdout, observed="_g3dsfb" in source_text, focus=name))
    line_ok = (dispatch or transform_focus or name in SURFACE_FOCUS or line_lane(run.stdout, line_focus))
    if line_focus:
        line_ok = line_ok and line_witness(name, run.stdout)
    transform_ok = True
    if transform_focus and name != "norm-clamp-edge":
        transform_ok = transform_witness(name, run.stdout, "_g3dtfb" in source_text)
    elif transform_focus:
        try:
            transform_ok = transform_lane(run.stdout, transform_focus, "_g3dtfb" in source_text)[0] == 0
        except AssertionError:
            transform_ok = False
    guard = (re.search(r"^G3D (?:facet fault|(?:row|shaded|textured|st|flat) fault or guard):",
                       run.stdout, re.M) or bv.fatal(run.stdout, run.stderr)) if legacy else fatal(run)
    lane_fault = surface_fault or guard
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
    completed_difference = (run.returncode == 1 and len(last) == 1 and
                            re.search(r" [1-9][0-9]* differ$", last[-1]) is not None)
    flat_fields = flat_witness(name, run.stdout) if "_g3dflb" in source_text or name.startswith("facet-") else True
    # the lane is required on a full run of an observed build (eligibility from the invocation, not the transcript)
    full_run = not (dispatch or line_focus or transform_focus or name in SURFACE_FOCUS or name in PROGRAM_FOCUSED)
    program_ok = (program_witness(name, run.stdout, "_g3dprg" in source_text, program_tree(source_text))
                  if name in PROGRAM_WITNESSES else
                  program_cross_ok(name, run.stdout, program_tree(source_text),
                                   required=full_run and "_g3dprg" in source_text and not archive))
    caught = (not lane_fault and program_ok and position_witness(name, run.stdout) and completed_difference and transform_ok and line_ok and bool(witnessed) and bool(flat_fields) and
              st_pc_marker_witness(name, run.stdout) and surface_consistent and
              mesh_witness(name, run.stdout, "_g3dsfb" in source_text) and
              surface_witness(name, run.stdout, observed="_g3dsfb" in source_text))
    crashed = lane_fault or (not completed_difference and run.returncode != 0)
    same = (run.returncode == 0 and surface_consistent and transform_ok
            and len(last) == 1 and last[0].endswith(" 0 differ"))
    return ("caught" if caught else "CRASHED (exit %d)" % run.returncode if crashed
            else "equivalent" if len(entry) > 3 and same else "MISSED")


def harness_spec(name, n, line_matrix, source_text, *, private_lane=False, program=None):
    program = _PROGRAM_MATRIX if program is None else program
    dispatch = name == "native-drop-destination"
    line_focus = (LINE_NEW | LINE_BROAD).get(name) if "_g3dlnb" in source_text else None
    transform_focus = (TRANSFORM_MUTATIONS | TRANSFORM_BROAD).get(name)
    args = ["wine", "g3ddiff_break.exe", str(n)]
    if line_matrix:
        args += ["0", "line:all"]
        prefix = "g3ddiff line focus all:"
    elif program or name in PROGRAM_FOCUSED:
        args += ["0", "program:all"]
        prefix = "g3ddiff program focus all:"
    elif dispatch:
        args = ["wine", "maindiff.exe", str(n), "natives"]
        prefix = f"maindiff natives: {n} scenarios,"
    elif transform_focus:
        args += ["0", f"transform:{transform_focus}"]
        prefix = f"g3ddiff transform focus {transform_focus}:"
    elif line_focus:
        args += ["0", f"line:{line_focus}"]
        prefix = f"g3ddiff line focus {line_focus}:"
    elif name in SURFACE_FOCUS:
        args += ["0", name]
        prefix = f"g3ddiff surface focus {name}:"
    else:
        prefix = f"g3ddiff: {n} scenarios,"
    if private_lane:
        args = ["setarch", "-R", *args]
    return args, prefix, dispatch, line_focus, transform_focus


def classify_case(entry, run, spec, line_matrix, source_text, legacy=False, program=None, archive=False):
    """archive: replaying a log recorded before the program lane existed (the g2k archive): the lane is not required."""
    program = _PROGRAM_MATRIX if program is None else program
    _, prefix, dispatch, line_focus, transform_focus = spec
    rows = run.stdout.splitlines() if legacy else run.stdout.split("\n")
    number = r"\d+" if legacy else "[0-9]+"
    summaries = [line for line in rows if re.fullmatch(rf"{prefix} ({number}) differ", line)]
    if program or entry[0] in PROGRAM_FOCUSED:
        return summaries, program_verdict(entry, run, summaries, program_tree(source_text))
    verdict = (fixture_verdict(run, summaries, legacy) if line_matrix
               else scored_verdict(entry, run, summaries, dispatch, line_focus, transform_focus, source_text, legacy,
                                   archive))
    return summaries, verdict


def serial_harness(w, argv, cwd):
    folder = os.environ["P19G_BREAK_EVIDENCE"] if _LINE_MATRIX else w.env.get("P19G_BREAK_EVIDENCE")
    if _LINE_MATRIX:
        os.makedirs(folder, exist_ok=True)
    lock_path = w.env["P19G_WINE_LOCK"] if _LINE_MATRIX else w.env.get("P19G_WINE_LOCK")
    with open(lock_path, "a") if lock_path or _LINE_MATRIX else nullcontext() as lock:
        if lock is not None:
            fcntl.flock(lock, fcntl.LOCK_EX)
        return subprocess.run(argv, cwd=cwd, capture_output=True, text=True, errors="replace",
                              timeout=LIMIT, env=dict(w.env, WINEDEBUG="-all"))


def serial_case(entry, w, rec, spec, cwd):
    try:
        run = serial_harness(w, spec[0], cwd)
    except subprocess.TimeoutExpired as exc:
        if not _LINE_MATRIX:
            detail = f"hung past {LIMIT} s"
            run = subprocess.CompletedProcess([], 124, detail, "")
        else:
            run = subprocess.CompletedProcess([], 124, (exc.stdout or b"").decode(errors="replace"),
                                              (exc.stderr or b"").decode(errors="replace"))
    else:
        detail = None
    if _LINE_MATRIX:
        folder = os.environ["P19G_BREAK_EVIDENCE"]
        _, verdict = classify_case(entry, run, spec, True, source, legacy=True)
    else:
        folder = w.env.get("P19G_BREAK_EVIDENCE")
        if detail is None:
            last, verdict = classify_case(entry, run, spec, False, source, legacy=True)
            rec.update(exit=run.returncode, summary=last[-1] if last else None,
                       differ=break_pool.first_differ(run.stdout))
            detail = last[0] if last else run.stdout.strip()[-200:]
        else:
            verdict = "CRASHED (exit 124)"
            rec.update(exit=124, summary=detail)
        if folder:
            folder = os.path.join(folder, "fields")
    if folder:
        os.makedirs(folder, exist_ok=True)
        for suffix, contents in (("log", run.stdout), ("err", run.stderr), ("status", f"{run.returncode}\n")):
            with open(os.path.join(folder, f"{entry[0]}.{suffix}"), "w") as report:
                report.write(contents)
    return case_result(entry, verdict, run.returncode, None if _LINE_MATRIX else detail)


def case_result(entry, verdict, status, detail):
    name = entry[0]
    if _LINE_MATRIX:
        return (name, verdict), f"{name:<28} {verdict} (exit {status})\n"
    reason = "  (" + entry[3] + ")" if len(entry) > 3 and verdict != "caught" else ""
    return (name, verdict.lower()), f"{name:<20} {verdict}  {detail}{reason}\n"


def one(entry, w):
    """Apply, build, run and classify one mutation through either lane."""
    name, old, new = entry[:3]
    private_lane = hasattr(w, "prefix")
    rec = dict(name=name, unit="g3d.c", build_exit=None, exit=None, summary=None, differ=None)
    if private_lane:
        rec.update(directed=[], coverage=[], verdict="unapplied")
    w.rec = rec
    before_harness = getattr(w, "before_first_harness", None)
    if old == new or source.count(old) != 1:
        if before_harness is not None:
            before_harness()
        return (name, "unapplied"), "%-20s cannot apply: %d matches\n" % (name, source.count(old))
    Path(w.root, TMP).write_text(source.replace(old, new))
    ours = Path(w.root, "bin/difftest/G3D_ours.dll")
    ours.unlink(missing_ok=True)
    build_args = ["tools/ofs", "g3d-break-build", "G3D_SRC=" + TMP]
    if private_lane:
        evidence = Path(w.env.get("P19G_BREAK_EVIDENCE") or w.path, "cases", name)
        build = w.run(build_args, w.root, evidence.with_name(name + ".build"))
    else:
        build = subprocess.run(build_args, capture_output=True, text=True, cwd=w.root, env=w.env)
    rec["build_exit"] = build.returncode
    if before_harness is not None:
        before_harness()
    if build.returncode != 0 or not ours.exists():
        if private_lane:
            rec["verdict"] = "unbuilt"
        return (name, "unbuilt"), "%-20s does not build:\n%s\n" % (name, build.stderr[-2000:])
    spec = harness_spec(name, N, _LINE_MATRIX, source, private_lane=private_lane)
    if not private_lane:
        return serial_case(entry, w, rec, spec, os.path.join(w.root, "bin/difftest"))
    run = w.run(spec[0], ours.parent, evidence, min(720, LIMIT), grace=15, backstop=LIMIT)
    last, verdict = classify_case(entry, run, spec, _LINE_MATRIX, source)
    rec.update(exit=run.returncode, summary=last[0] if len(last) == 1 else None,
               directed=[line for line in run.stdout.split("\n") if DIRECTED.fullmatch(line)],
               coverage=[line for line in run.stdout.split("\n") if COVERAGE.fullmatch(line)],
               differ=break_pool.first_differ(run.stdout), verdict=verdict)
    return case_result(entry, verdict, run.returncode, last[0] if last else run.stdout.strip()[-200:])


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
    if run.returncode not in (0, 1) or differ is None or bv.fatal(run.stdout, run.stderr):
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


def run_private(entries):
    prereq = PREREQ
    prepare_worker = prepare
    staged = Path("bin/difftest/G3D_ours.dll")
    restore = Path(os.environ.get("G3D_BREAK_RESTORE_DLL") or staged)
    saved = restore.read_bytes()
    mode = restore.stat().st_mode & 0o777
    private.private_path(staged)
    evidence = os.environ.get("P19G_BREAK_EVIDENCE")
    if evidence:
        private.private_path(evidence)
    else:
        evidence = tempfile.mkdtemp(prefix="g3d-evidence-", dir=Path("bin").resolve())
        os.environ["P19G_BREAK_EVIDENCE"] = evidence
    os.environ.setdefault("BREAK_POOL_RECORD", str(Path(evidence, "records.json")))
    private.private_path(os.environ["BREAK_POOL_RECORD"])
    if not _LINE_MATRIX and any(entry[0] == "native-drop-destination" for entry in entries):
        if all(os.path.isfile(file) for file in MAIN_PREREQ):
            prereq = PREREQ + MAIN_PREREQ
        else:
            prepare_worker = prepare_main

    error = None
    try:
        return break_pool.go_private(
            entries, one, _JOBS, Path.cwd(), POOL_BIN, prereq, prepare_worker,
            os.environ.get("G3D_BREAK_SCRATCH", "bin/g3d-private"),
            os.environ.get("G3D_BREAK_SEED"))
    except BaseException as exc:
        error = exc
        raise
    finally:
        with private.preserve_quarantine(error):
            if not staged.is_file() or staged.read_bytes() != saved:
                with tempfile.NamedTemporaryFile(dir=staged.parent, prefix=".g3d-restore-", delete=False) as stream:
                    temporary = Path(stream.name)
                    try:
                        stream.write(saved)
                        stream.close()
                        temporary.chmod(mode)
                        temporary.replace(staged)
                    finally:
                        temporary.unlink(missing_ok=True)


def main():
    global source, ONLY
    if _PORTABLE:
        if _BROAD or ONLY:
            _SEL.die("--portable takes only N")
        _SEL.done([name for name, _, _ in PORTABLE_BREAKS])
        return portable_main()
    with open(os.environ.get("G3D_PROBE_SOURCE") or SRC) as source_file:
        source = source_file.read()
    available = entries_for_source(source, broad=_BROAD or _PROGRAM_MATRIX)
    if _PROGRAM_MATRIX:
        available = [entry for entry in available if entry[0] in PROGRAM_DIRECTED]
    ONLY = _SEL.resolve([entry[0] for entry in available], ONLY)
    entries = [entry for entry in available if entry[0] in ONLY]
    explicit_private = os.environ.get("G3D_BREAK_PRIVATE") == "1"
    private_lane = explicit_private or _JOBS > 1
    if private_lane and os.environ.get("P19G_WINE_LOCK"):
        _SEL.die("private workers cannot use P19G_WINE_LOCK")
    if not private_lane:
        prepare(break_pool.Serial())
        prereq = PREREQ
        if not _LINE_MATRIX and any(entry[0] == "native-drop-destination" for entry in entries):
            if not all(os.path.isfile(file) for file in MAIN_PREREQ):
                subprocess.run(["tools/ofs", "maindiff"], check=True)
            prereq = PREREQ + MAIN_PREREQ
        try:
            results = break_pool.go("g3d", entries, one, pool_bin=POOL_BIN, prereq=prereq, prepare=prepare, jobs=1)
        finally:
            restore = os.environ.get("G3D_BREAK_RESTORE_DLL")
            if restore:
                shutil.copyfile(restore, "bin/difftest/G3D_ours.dll")
            else:
                subprocess.run(["tools/ofs", "g3ddiff"], check=True)
    else:
        try:
            results = run_private(entries)
        except private.Quarantine as exc:
            private.report_quarantine(f"g3d_breaks: {exc}")
            return 3
        except (private.Cancelled, break_pool.SetupFailed, OSError, ValueError, RuntimeError,
                subprocess.SubprocessError) as exc:
            print(f"g3d_breaks: {exc}", file=sys.stderr)
            return 2
    if _LINE_MATRIX:
        complete = sum(result == "complete" for _, result in results)
        print(f"{complete}/{len(entries)} mutation runs completed every new fixture")
        return complete != len(entries)
    missed = [n for n, r in results if r not in ("caught", "equivalent")]
    same = [n for n, r in results if r == "equivalent"]
    print("%d breaks, %d caught, %d proven equivalent (%s); missed: %s" %
          (len(results), len(results) - len(missed) - len(same), len(same), " ".join(same),
           " ".join(missed) or "none"))
    return 1 if missed else 0


if __name__ == "__main__":
    sys.exit(main())
