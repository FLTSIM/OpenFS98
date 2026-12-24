#!/usr/bin/env python3
"""Break the registers FE's and CHAIN's services leave (Story 1.9j2), one value a row: the row's harness must differ on every one.

Usage: tools/fe_chain_breaks.py [N] [name...]   (from the repository root, after tools/ofs difftests; N scenarios, default 200)"""
import sys
sys.dont_write_bytecode = True
import os
import re
import subprocess
from pathlib import Path
import break_select
import break_verdict as bv
import module_flags

FE, CHAIN = 'src/fe/fe.c', 'src/chain/chain.c'
MOVED = ': "1"(d), "2"(s), "r"(n) : "cc", "memory");\n'
HALF = '    LEAVE(2, eax < half);\n    eax -= half;\n    M32(edi + 0xc) = eax;\n'
LAT = '    LEAVE(0, ecx);\n    if (south)'
LON = 'LEAVE(0, (left[0] & 0xffff0000u) | cx);\n    LEAVE(2, cx & 31'
BANDLON = 'LEAVE(0, (left[0] & 0xffff0000u) | cx);\n    M32(out + 4)'
AREA = '    cf = STEP(boxes_apart);\n'
ILS, BEACON = "/* the area walk's mul, or the search box's */", 'LEAVE(1, M32(S_NAREAS) ? 0 : pos);\n            eax'
ROTATION = 'movl %esi, %edi\\n\\t"\n        "movl %ebx, %esi\\n\\t"'
DONE = "done:\n    LeaveCriticalSection(CS);\n    RESTORE_REGS;\n    return eax;\n}\n\n#if defined(FS98_RETAIL_ABI)\n/* +0x18's"
SCENE_IN = '    for (;;) {\n        uint16_t st = M16(D + 0x922);'
OUT_LEN = '        M32(len) = ecx;\n        M32(area) = M32(D + 0x2bd);\n'
DRAWN = '        esi++;\n    } while (--ecx != 0);\n}'
AT = '    M32(D + 0x932) = at;\n    STEP(begin);\n'
FACIL = 'eax = CALL0(FACIL_INDEX);'
GROUND = '    STEP(begin);\n    while (!STEP(next_file))'
DYN_BEGIN = '    M8(D + 0xa21) = kind <= 1 ? 4 : 5;\n    if (kind == 0)\n        STEP(begin);\n'
GRID = '    STEP(begin);\n    M32(D + 0x2cd) = 0;\n'
READ_KEPT = '                ecx = n;\n                READ_FILE(buf, ecx);\n'
LON_WIDTH = '    UTIL_TO_LON(ADDR(in), edx, D + 0xa2b);\n'
SCENE_ROTATION = '"movl %edi, %esi\\n\\t"\n        "movl 4(%esp), %edi'
INIT = 'popl %edx\\n\\txorl %ecx, %ecx\\n\\txorl %eax, %eax\\n\\t'


def also(old, new):
    """old, and new after it."""
    return old, old + new


BREAKS = [
    ('scene-ecx', 'fediff', FE, DONE, DONE.replace('done:', 'done:\n    ecx = 1;')),
    ('scene-edx', 'fediff', FE, DONE, DONE.replace('done:', 'done:\n    edx = 1;')),
    # the rest of +0x18: one value of each kind of exit (docs/modules/fe.md)
    ('scene-kept-ecx', 'fediff', FE, SCENE_IN, '    ecx = 0;\n' + SCENE_IN),
    ('scene-kept-edx', 'fediff', FE, SCENE_IN, '    edx = 0;\n' + SCENE_IN),
    ('scene-no-grid', 'fediff', FE, '                goto end;\n            M16(D + 0x922) = 4;', '            {\n                LEAVE(1, 1);\n                goto end;\n            }\n            M16(D + 0x922) = 4;'),
    ('scene-freed', 'fediff', FE, 'CALL1(H_FREE, D + 0xa5d)', 'FREE(D + 0xa5d)'),
    ('scene-worked', 'fediff', FE, *also('            M16(D + 0x922) = 5;\n', '            LEAVE(1, 1);\n')),
    ('scene-block-big', 'fediff', FE, DRAWN, DRAWN[:-1] + '    LEAVE(0, 1);\n}'),
    ('scene-block-big-edx', 'fediff', FE, DRAWN, DRAWN[:-1] + '    LEAVE(1, 1);\n}'),
    ('scene-big', 'fediff', FE, "LEAVE(1, 0);                            /* the mul's */", ';'),
    ('scene-big-13-ecx', 'fediff', FE, '    LEAVE(0, M32(D + 0x0ec));\n', ''),
    ('scene-big-13-edx', 'fediff', FE, 'LEAVE(1, hi << 16 | rest);', 'LEAVE(1, lo << 16 | rest);'),
    ('scene-record-ecx', 'fediff', FE, *also(OUT_LEN, '        LEAVE(0, ecx ^ 1);\n')),
    ('scene-record-edx', 'fediff', FE, '"+c"(n), "+d"(edx)\n', '"+c"(n), "+d"((uint32_t){ edx })\n'),
    ('scene-block', 'fediff', FE, '    LEAVE(1, dx);\n', ''),
    ('scene-row-ecx', 'fediff', FE, '        } while ((int32_t)--n >= 0);\n        ecx = n;\n', '        } while ((int32_t)--n >= 0);\n'),
    ('scene-row-edx', 'fediff', FE, '            LEAVE(1, (edx & 0xffffff00u) | dl);\n', ''),
    ('scene-rows', 'fediff', FE, '            eax = (eax & 0xffff0000u) | 1;\n            return 2;', '            eax = (eax & 0xffff0000u) | 1;\n            LEAVE(0, 0);\n            return 2;'),
    ('scene-rotation', 'fediff', FE, SCENE_ROTATION, SCENE_ROTATION.replace('edi, %esi', 'ebx, %esi')),
    ('search-ecx', 'fediff', FE, *also(LON_WIDTH, '    LEAVE(0, edx);\n')),
    ('search-edx', 'fediff', FE, *also(LON_WIDTH, '    LEAVE(1, 0);\n')),
    ('search-carry', 'fediff', FE, HALF, HALF.replace('<', '>=')),
    ('search-late', 'fediff', FE, HALF, HALF.split('\n', 1)[1] + '    LEAVE(2, M32(esi + 0xc) < M32(D + 0xa2f));\n'),
    ('ils-ecx', 'fediff', FE, "LEAVE(0, 0);                        /* the copy's */", 'LEAVE(0, 1);'),
    ('ils-no-areas', 'fediff', FE, 'LEAVE(1, M32(S_NAREAS) ? 0 : pos);  ' + ILS, 'LEAVE(1, M32(S_NAREAS) ? 0 : out);'),
    ('beacon-edx', 'fediff', FE, BEACON, BEACON.replace('? 0', '? 1')),
    ('beacon-no-areas', 'fediff', FE, BEACON, BEACON.replace(': pos', ': out')),
    ('dynamic-seed', 'fediff', FE, '"pushl %edx\\n\\t"\n        "pushl %ecx\\n\\t"\n        "pushl %esp\\n\\t"\n        "pushl %edi', '"pushl %edx\\n\\t"\n        "pushl %edx\\n\\t"\n        "pushl %esp\\n\\t"\n        "pushl %edi'),
    ('dynamic-close', 'fediff', FE, *also('        eax = CALL1(H_CLOSE_F, M32(S_FILE));\n', '        LEAVE(0, 0);\n')),
    ('dynamic-area', 'fediff', FE, AREA, '    cf = boxes_apart_left((uint32_t[2]){ 0 });\n'),
    ('dynamic-end-edx', 'fediff', FE, "    LEAVE(1, 0);                                    /* its muls'", "    /* its muls'"),
    ('dynamic-rotation', 'fediff', FE, ROTATION, ROTATION.replace('ebx, %esi', 'edi, %esi')),
    ('inbox-ecx', 'fediff', FE, '    r = STEP(point_out) ? 0 : 1;', '    r = point_out_left((uint32_t[2]){ 0 }) ? 0 : 1;'),
    ('inbox-latitude', 'fediff', FE, '    r = STEP(point_out)', '    LEAVE(0, 0);\n    r = STEP(point_out)'),
    ('inbox-edx', 'fediff', FE, *also('    LEAVE(2, !r);\n', '    LEAVE(1, 0);\n')),
    ('inbox-carry', 'fediff', FE, 'LEAVE(2, !r)', 'LEAVE(2, r)'),
    ('ground-edx', 'fediff', FE, 'while (!STEP(next_file))', 'while (!next_file_left((uint32_t[2]){ 0 }))'),
    ('ground-ecx', 'fediff', FE, '            M16(D + 0x9f9) = STEP(height_sample);\n        }\n        STEP(close_file);', '            M16(D + 0x9f9) = STEP(height_sample);\n        }\n        close_file_left((uint32_t[2]){ 0 });'),
    ('reset-freed', 'fediff', FE, '        STEP(free_grid);\n    } else', '        free_grid_left((uint32_t[3]){ 0 });\n    } else'),
    ('listat-ecx', 'fediff', FE, *also(AT, '    LEAVE(0, 0);\n')),
    ('listat-edx', 'fediff', FE, *also(AT, '    LEAVE(1, 0);\n')),
    ('listat-close', 'fediff', FE, AT, AT.replace('STEP(begin)', 'begin_left((uint32_t[2]){ 0 })')),
    ('listat-boosters', 'fediff', FE, '        CALL1(H_CLOSE_F, M32(S_WORLD));', '        H_CLOSE_F(M32(S_WORLD));'),
    # what a rebuild's last service leaves, and a pair of its own for every call
    ('rebuild-facil', 'fediff', FE, FACIL, 'eax = FACIL_INDEX();'),
    ('rebuild-fails', 'fediff', FE, FACIL, 'if ((eax = CALL0(FACIL_INDEX)) != 0)\n        LEAVE(1, 0);'),
    ('ground-rebuild', 'fediff', FE, GROUND, GROUND.replace('STEP(begin)', 'begin_left((uint32_t[2]){ 0 })')),
    ('dynamic-rebuild', 'fediff', FE, DYN_BEGIN, DYN_BEGIN.replace('STEP(begin)', 'begin_left((uint32_t[2]){ 0 })')),
    ('dynamic-empty-area', 'fediff', FE, DYN_BEGIN, DYN_BEGIN.replace('STEP(begin);', '{ STEP(begin); if (M32(S_NAREAS)) LEAVE(0, 0); }')),
    ('scene-rebuild', 'fediff', FE, GRID, GRID.replace('STEP(begin)', 'begin_left((uint32_t[2]){ 0 })')),
    ('scene-nested', 'fediff', FE, READ_KEPT, READ_KEPT.replace('ecx = n;', '*(volatile uint32_t *)&eax = n;').replace('ecx);\n', 'n);\n                ecx = *(volatile uint32_t *)&eax;\n')),
    ('listat-carry', 'fediff', FE, *also(AT, '    LEAVE(2, 1);\n')),
    ('lat-ecx', 'fegriddiff', FE, LAT, LAT.replace('ecx)', 'ecx >> 1)')),
    ('lat-edx', 'fegriddiff', FE, LAT, LAT.replace('    if', '    LEAVE(1, ecx);\n    if')),
    ('lon-result', 'fegriddiff', FE, 'return shr16(lon, cx);', 'return shr16(lon, cx + 1u);'),
    ('lon-cx', 'fegriddiff', FE, LON, LON.replace('| cx', '| (cx ^ 1)')),
    ('lon-ecx-high', 'fegriddiff', FE, LON, LON.replace('(left[0] & 0xffff0000u) | ', '')),
    ('lon-edx', 'fegriddiff', FE, LON, LON.replace(';', '; LEAVE(1, cx);', 1)),
    ('lon-carry', 'fegriddiff', FE, '(cx & 31) - 1) & 1', '(cx & 31) - 1) & 1 ^ 1'),
    ('bandlon-eax', 'fegriddiff', FE, '    return M32(out + 4);', '    return M32(out + 4) >> 16;'),
    ('bandlon-cx', 'fegriddiff', FE, BANDLON, BANDLON.replace('| cx', '| (cx ^ 1)')),
    ('bandlon-edx', 'fegriddiff', FE, BANDLON, BANDLON.replace(';', '; LEAVE(1, cx);', 1)),
    ('init-eax', 'chaindiff', CHAIN, INIT, INIT.replace('xorl %eax, %eax', 'incl %eax')),
    ('init-ecx', 'chaindiff', CHAIN, INIT, INIT.replace('xorl %ecx, %ecx\\n\\t', '')),
    ('init-edx', 'chaindiff', CHAIN, INIT, INIT + 'xorl %edx, %edx\\n\\t'),
    ('init-carry', 'chaindiff', CHAIN, INIT, INIT + 'stc\\n\\t'),
    ('remove-callback', 'chaindiff', CHAIN, '"pushl %edx\\n\\tpushl 12(%esp)', '"pushl %edx\\n\\tpushl 8(%esp)'),
    ('remove-last', 'chaindiff', CHAIN, 'left[0] = i + 1;', 'left[0] = i;'),
    ('remove-moved', 'chaindiff', CHAIN, *also(MOVED, '    left[0] = 0;\n')),
    ('remove-edx', 'chaindiff', CHAIN, '"pushl %edx\\n\\tpushl 12(%esp)', '"pushl %ecx\\n\\tpushl 12(%esp)'),
    ('remove-carry', 'chaindiff', CHAIN, 'cmpl $1, %eax\\n\\tret $8', 'cmpl $0, %eax\\n\\tret $8'),
]
LANES = {'fediff': bv.lane('fe'), 'fegriddiff': bv.lane('fegrid'), 'chaindiff': bv.lane('chain')}
MODULES = {'fediff': 'FE', 'fegriddiff': 'FE', 'chaindiff': 'CHAIN'}
OUT = Path('bin/difftest/fe-chain')


def run(name, harness, count, path, text):
    """`text` built as `path`'s module, by cmake/steps/all.cmake's recipe, and run in a directory of its own."""
    where, module = OUT / name, MODULES[harness]
    where.mkdir(parents=True, exist_ok=True)
    (where / 'mutant.c').write_text(text)
    recipe = re.search(r'\[==\[(i686-w64-mingw32-gcc .* -o bin/%s\.DLL .*)\]==\]' % module, Path('cmake/steps/all.cmake').read_text())[1]
    recipe = recipe.replace('@MODULE_FLAGS@', ' '.join(module_flags.FLAGS)).replace('-o bin/%s.DLL' % module, '-o %s/%s_ours.dll' % (where, module))
    subprocess.run(recipe.replace(' %s ' % path, ' -I%s %s/mutant.c ' % (Path(path).parent, where)), shell=True, check=True)
    for link, target in ((harness + '.exe', '../../%s.exe' % harness), (module + '_retail.dll', '../../%s_retail.dll' % module), ('UTIL_retail.dll', '../../UTIL_retail.dll')):
        (where / link).unlink(missing_ok=True)
        (where / link).symlink_to(target)
    fixture = next((d for d in ('orig', 'game') if Path(d, 'Scenery/world.vis').exists()), 'orig')
    done = subprocess.run(['wine', harness + '.exe', str(count)] + (['../../../../' + fixture] if harness == 'fediff' else []), cwd=where,
                          capture_output=True, text=True, errors='replace', timeout=3600, env={**os.environ, 'WINEDEBUG': '-all'})
    (where / 'result.log').write_text(done.stdout + done.stderr)
    return done


def main():
    select = break_select.Sel('fe_chain_breaks.py', '[N] [NAME...]')
    count = select.number()
    count = 200 if count is None else count
    names = select.resolve([row[0] for row in BREAKS])
    rows = [row for row in BREAKS if row[0] in names]
    sources = {path: Path(path).read_text() for path in (FE, CHAIN)}
    for harness, path in sorted({row[1:3] for row in rows}):
        done = run('unbroken-' + harness, harness, count, path, sources[path])
        if not LANES[harness].clean(done.returncode, done.stdout, done.stderr):
            raise SystemExit('unbroken %s: exit %d\n%s' % (harness, done.returncode, (done.stdout + done.stderr)[-3000:]))
    caught = 0
    for name, harness, path, old, new in rows:
        if sources[path].count(old) != 1:
            print('%s: cannot apply, %d matches' % (name, sources[path].count(old)))
            continue
        done = run(name, harness, count, path, sources[path].replace(old, new))
        word = LANES[harness].word(done.returncode, done.stdout, done.stderr)
        caught += word == 'caught'
        print('%s: %s' % (name, word), flush=True)
    print('%d/%d caught' % (caught, len(rows)))
    return bv.runner_exit(caught, len(rows))


if __name__ == '__main__':
    sys.exit(main())
