#!/usr/bin/env python3
"""Break the registers Stories 1.9j5a1's and 1.9j5a2's entries leave, one value a row: the row's harness must differ on every one.

Usage: tools/module_regs_breaks.py [N] [name...]   (from the repository root, after tools/ofs difftests; N scenarios for every
harness, default each harness's own in COUNTS)"""
import sys
sys.dont_write_bytecode = True
import os
import re
import shutil
import subprocess
from pathlib import Path
import break_select
import break_verdict as bv
import module_flags

SAVE3 = '"pushl %eax\\n\\tpushl %ecx\\n\\tpushl %edx\\n\\t"'
BACK3 = '"popl %edx\\n\\tpopl %ecx\\n\\tpopl %eax\\n\\t'


def keep_all(entry, symbol, size, spoil):
    """A FS98_KEEP_ALL line, and in its place one that spoils one register on the way out."""
    return ('FS98_KEEP_ALL(%s, "%s", %d)' % (entry, symbol, size),
            'FS98_ENTRY(%s, "%s", %d, 3, %s, %s%s\\n\\t")' % (entry, symbol, size, SAVE3, BACK3, spoil))


def keep_ecx_edx(entry, symbol, size, spoil):
    return ('FS98_KEEP_ECX_EDX(%s, "%s", %d)' % (entry, symbol, size),
            'FS98_ENTRY(%s, "%s", %d, 2, "pushl %%ecx\\n\\tpushl %%edx\\n\\t", "popl %%edx\\n\\tpopl %%ecx\\n\\t%s\\n\\t")'
            % (entry, symbol, size, spoil))


def atc_entry(function, spoil):
    """ATC's adapter for `function`, written out with one instruction more."""
    return ('ATC_ENTRY(%s_entry, %s);' % (function, function),
            '__asm__(".text\\n_%s_entry:\\n\\tpushl %%eax\\n\\tpushl %%edx\\n\\tpushl %%ecx\\n\\tpushl %%esp\\n\\tcall _%s\\n\\t'
            'addl $4, %%esp\\n\\tpopl %%ecx\\n\\tpopl %%edx\\n\\tpopl %%eax\\n\\t%s\\n\\tret\\n");\n    void %s_entry(void);'
            % (function, function, spoil, function))


def an_entry(function, spoil):
    return ('AN_ENTRY(%s_entry, %s);' % (function, function),
            '__asm__(".text\\n_%s_entry:\\n\\tpushl %%eax\\n\\tpushl %%edx\\n\\tpushl %%ecx\\n\\tpushl %%esp\\n\\tpushl 24(%%esp)\\n\\t'
            'pushl 24(%%esp)\\n\\tcall _%s@12\\n\\tpopl %%ecx\\n\\tpopl %%edx\\n\\tpopl %%eax\\n\\t%s\\n\\tret $8\\n");\n'
            '    void FS98_STDCALL %s_entry(uint32_t index, uint32_t at) __asm__("_%s_entry");' % (function, function, spoil, function, function))


AC, AN, ATC, CHAIN = 'src/acontain/acontain.c', 'src/analysis/analysis.c', 'src/atc/atc.c', 'src/chain/chain.c'
DYN, LAND, REAL = 'src/dynamic/dynamic.c', 'src/landme/landme.c', 'src/reality/reality.c'
SLEW, WM = 'src/slew/slew.c', 'src/winmsg/winmsg.c'
DEMO, MP, SND = 'src/demo/demo.c', 'src/multip/multip.c', 'src/sound/sound.c'
WX, FACIL, BSTH = 'src/weatherm/weatherm.c', 'src/facil/facil.c', 'tools/difftest/boosterdiff.c'
NO_RECORD = '    LEAVE(0, fs98_handle(a));\n    if (a == NULL || a->rec == NULL)\n'
CLOSE = ': "r"(&h), "0"((void *)FS98_HOST_FIND_CLOSE(HOST)) : "cc", "memory");'
FOUND = '    LEAVE(0, fs98_handle(a->rec));\n'
INITED = '        S_INITED = 1;\n    }\n#if defined(FS98_RETAIL_ABI)\n    ecx = left[1];\n#endif\n'

BREAKS = [
    ('draw-edx-null', 'acontaindiff', AC, NO_RECORD, NO_RECORD.replace('    if', '    if (a == NULL || a->rec == NULL)\n        LEAVE(1, 0);\n    if')),
    ('draw-edx-title', 'acontaindiff', AC, '        LEAVE(1, 0);\n        return 0;', '        LEAVE(1, 1);\n        return 0;'),
    ('select-edx', 'acontaindiff', AC, FOUND, FOUND + '    LEAVE(1, 0);\n'),
    ('select-capture', 'acontaindiff', AC, '"=c"(left[0]), "=d"(left[1])\n                         ' + CLOSE,
     '"=c"(left[0]), "=d"((uint32_t){ 0 })\n                         ' + CLOSE),
    ('kind-edx', 'acontaindiff', AC, *keep_ecx_edx('ac_model_kind_entry', '_ac_model_kind@4', 4, 'incl %edx')),
    ('record-eax', 'analysisdiff', AN, *an_entry('get_record', 'incl %eax')),
    ('position-edx', 'analysisdiff', AN, *an_entry('get_position', 'incl %edx')),
    ('flag-eax', 'analysisdiff', AN, *an_entry('get_flag', 'incl %eax')),
    ('put-edx', 'analysisdiff', AN, *an_entry('put_record', 'incl %edx')),
    ('record-ecx-capture', 'analysisdiff', AN, 'sample_out(index, out, 0, 0x1c PASS);', 'sample_out(index, out, 0, 0x1c NOT_LEFT);'),
    ('count-eax', 'analysisdiff', AN, *keep_all('set_count_entry', '_set_count@4', 4, 'incl %eax')),
    ('takeoff-eax', 'atcdiff', ATC, *atc_entry('atc_takeoff', 'incl %eax')),
    ('landing-eax', 'atcdiff', ATC, *atc_entry('atc_landing', 'incl %eax')),
    ('busy-ecx', 'atcdiff', ATC, *keep_ecx_edx('atc_busy_entry', '_atc_busy', 0, 'incl %ecx')),
    ('busy-edx', 'atcdiff', ATC, *keep_ecx_edx('atc_busy_entry', '_atc_busy', 0, 'incl %edx')),
    ('teardown-idle-eax', 'dynamicdiff', DYN, '    if (S_INITED == 0)\n        return;\n    REMOVE',
     '    if (S_INITED == 0) {\n        LEAVE(0, 1);\n        return;\n    }\n    REMOVE'),
    ('teardown-edx', 'dynamicdiff', DYN, '        LEAVE(0, 0);\n    }\n    S_INITED = 0;\n', '        LEAVE(0, 0);\n    }\n    S_INITED = 0;\n    LEAVE(2, 0);\n'),
    ('frame-paused-eax', 'dynamicdiff', DYN, '    if (M32(G + 0x268) != 0)\n        return;\n',
     '    if (M32(G + 0x268) != 0) {\n        LEAVE(0, 0);\n        return;\n    }\n'),
    ('frame-idle-ecx', 'dynamicdiff', DYN, '        LEAVE(0, 0);\n#if defined(FS98_RETAIL_ABI)\n        dyn_teardown(left);',
     '        LEAVE(0, 0);\n        LEAVE(1, 1);\n#if defined(FS98_RETAIL_ABI)\n        dyn_teardown(left);'),
    ('frame-count', 'dynamicdiff', DYN, '    LEAVE(1, ecx);\n', '    LEAVE(1, ecx + 1);\n'),
    # the caller's ecx only on the frame that registers
    ('frame-entry-ecx', 'dynamicdiff', DYN, INITED, '        S_INITED = 1;\n        ecx = left[1];\n    }\n'),
    # CHAIN's K lost: the frame that registers counts from the caller's
    ('frame-list-ecx', 'dynamicdiff', DYN, '        ADD(3, dyn_players);\n',
     '        {\n            uint32_t caller = left[1];\n            ADD(3, dyn_players);\n            left[1] = caller;\n        }\n'),
    ('frame-small-ecx', 'dynamicdiff', DYN, '        if (--ecx == 0)\n            break;\n', '        --ecx;\n'),
    ('start-eax', 'landmediff', LAND, *keep_all('landme_start_entry', '_landme_start', 0, 'incl %eax')),
    ('damage-ecx', 'realitydiff', REAL, *keep_all('clear_damage_entry', '_clear_damage@0', 0, 'incl %ecx')),
    ('crack-eax', 'realitydiff', REAL, '    left[0] = eax;\n', '    left[0] = eax + 1;\n'),
    ('crack-edx-view', 'realitydiff', REAL, '        LEAVE(2, view);\n        return;\n', '        LEAVE(2, view + 1);\n        return;\n'),
    ('slew-edx', 'slewdiff', SLEW, *keep_all('slew_update_entry', '_slew_update', 0, 'incl %edx')),
    ('queued-empty-edx', 'winmsgdiff', WM, '    LEAVE(0, tail);\n', '    LEAVE(0, tail);\n    LEAVE(1, slot);\n'),
    ('queued-edx', 'winmsgdiff', WM, '    LEAVE(1, slot);\n    do {', '    LEAVE(1, slot + 1);\n    do {'),
    ('add-ecx', 'chaindiff', CHAIN, 'left[0] = l->count;', 'left[0] = l->count + 1;'),
    ('add-nomem-ecx', 'chaindiff', CHAIN, '        if (ADD_ALLOC(pp) != 0)\n            return -1;',
     '        if (ADD_ALLOC(pp) != 0) {\n            left[0] = 0;\n            return -1;\n        }'),
    ('add-nogrow-edx', 'chaindiff', CHAIN, '        if (ADD_REALLOC(l->capacity * 8 + 0x60, pp) != 0)\n            return -1;',
     '        if (ADD_REALLOC(l->capacity * 8 + 0x60, pp) != 0) {\n            left[1] = 0;\n            return -1;\n        }'),
    ('lerp-ecx', 'demodiff', DEMO, '    left[2] = interpolate(out);\n    left[0] = ecx;', '    left[2] = interpolate(out);\n    left[0] = ecx + 1;'),
    # past the newer key, where ecx is the caller's: only the adapter's copy, or the module's own loops lose their count
    ('lerp-late-ecx', 'demodiff', DEMO, '    left[2] = interpolate(out);\n    left[0] = ecx;', '    left[2] = interpolate(out);\n    left[0] = ecx == left[0] ? 0 : ecx;'),
    ('parse-edx', 'demodiff', DEMO, '    parse_memory(cursor, end, resync, done);\n    left[0] = ecx;\n    left[1] = edx;',
     '    parse_memory(cursor, end, resync, done);\n    left[0] = ecx;\n    left[1] = edx + 1;'),
    ('parse-early-ecx', 'demodiff', DEMO, '    ecx = left[0];\n    edx = left[1];\n    parse_memory(', '    ecx = 0;\n    edx = left[1];\n    parse_memory('),
    ('event-edx', 'demodiff', DEMO, '"popl %ecx\\n\\tpopl %edx\\n\\tpopl %eax\\n\\t"\n        "ret $8\\n");',
     '"popl %ecx\\n\\tpopl %edx\\n\\tpopl %eax\\n\\tincl %edx\\n\\t"\n        "ret $8\\n");'),
    ('event-eax', 'demodiff', DEMO, '    left[2] = eax;\n}', '    left[2] = eax + 1;\n}'),
    ('position-ring-edx', 'demodiff', DEMO, 'edx = (uint32_t)((uint64_t)((int64_t)index * 0x20) >> 32);',
     'edx = (uint32_t)((uint64_t)((int64_t)index * 0x20) >> 32) + 1;'),
    ('position-ecx', 'demodiff', DEMO, '    ecx = ground_hi;\n', '    ecx = ground_hi + 1;\n'),
    ('player-ecx', 'multipdiff', MP, 'ADDR(player) + 0x100 : M32(M_PLAYERS)', 'ADDR(player) + 0x104 : M32(M_PLAYERS)'),
    ('player-edx', 'multipdiff', MP, '    MP_LEAVE(1, player_id);\n', '    MP_LEAVE(1, player_id + 1);\n'),
    ('status-edx', 'multipdiff', MP, '        MP_LEAVE(1, count);\n        if', '        MP_LEAVE(1, count + 1);\n        if'),
    ('status-empty-edx', 'multipdiff', MP, '    MP_LEAVE(1, count);\n    while', '    MP_LEAVE(1, count + 1);\n    while'),
    ('collision-ecx', 'multipdiff', MP, 'MP_LEAVE(0, *(uint32_t *)(void *)(player + 0x28));', 'MP_LEAVE(0, *(uint32_t *)(void *)(player + 0x28) + 1);'),
    ('range-ecx', 'multipdiff', MP, 'MP_LEAVE(0, distance);', 'MP_LEAVE(0, distance + 1);'),
    ('range-edx', 'multipdiff', MP, 'MP_LEAVE(1, ADDR(result));', 'MP_LEAVE(1, ADDR(result) + 1);'),
    ('event-busy-edx', 'sounddiff', SND, '        LEAVE(0, S_OFF);\n', '        LEAVE(0, S_OFF);\n        LEAVE(1, 0);\n'),
    ('event-unknown-ecx', 'sounddiff', SND, '    default:\n        return 2;', '    default:\n        LEAVE(0, 0);\n        return 2;'),
    ('fader-eax', 'sounddiff', SND, 'LEAVE(2, snd_set_faders(f));', 'LEAVE(2, snd_set_faders(f) + 1);'),
    ('fader-get-ecx', 'sounddiff', SND, *keep_ecx_edx('snd_get_fader_entry', '_snd_get_fader@4', 4, 'incl %ecx')),
    ('wind-ecx', 'weathermdiff', WX, '(uint16_t)twice);\n', '(uint16_t)twice);\n            LEAVE(0, left[0] + 1);\n'),
    ('wind-dx', 'weathermdiff', WX, '| *temp);\n', '| dx);\n'),
    ('reset-ecx', 'weathermdiff', WX, '#undef WX_WINDS\n', '#undef WX_WINDS\n    LEAVE(0, left[0] + 1);\n'),
    ('next-edx', 'weathermdiff', WX, '    LEAVE(0, WX_AT(area));\n    if (area == NULL)\n        return NULL;\n    if (record',
     '    LEAVE(0, WX_AT(area));\n    LEAVE(1, left[1] + 1);\n    if (area == NULL)\n        return NULL;\n    if (record'),
    ('append-ecx', 'weathermdiff', WX, '        LEAVE(0, 0);\n        PPTR(cell, 0) = area;', '        LEAVE(0, 1);\n        PPTR(cell, 0) = area;'),
    ('append-last', 'weathermdiff', WX, '    LEAVE(0, WX_AT(last));\n    PPTR(last, 0) = area;', '    LEAVE(0, WX_AT(last) + 1);\n    PPTR(last, 0) = area;'),
    ('count-edx', 'weathermdiff', WX, '        a = wx_area_next(cell, a PASS);\n    }\n    return n;',
     '        a = wx_area_next(cell, a PASS);\n    }\n    LEAVE(1, left[1] + 1);\n    return n;'),
    ('free-edx', 'weathermdiff', WX, '        wx_free(&record PASS);\n', '        wx_free(&record PASS);\n        LEAVE(1, left[1] + 1);\n'),
    ('copy-edx', 'weathermdiff', WX, '            wx_record_copy(record, r PASS);\n        return r == NULL;',
     '            wx_record_copy(record, r PASS);\n        LEAVE(1, left[1] + 1);\n        return r == NULL;'),
    ('record-edx', 'weathermdiff', WX, '    LEAVE(1, last);\n', '    LEAVE(1, last + 1);\n'),
    ('record-type2', 'weathermdiff', WX, 'case 2: LEAVE(1, WX_AT(area));', 'case 2: LEAVE(1, WX_AT(area) + 1);'),
    ('recappend-edx', 'weathermdiff', WX, '        *head = record;\n        return WX_AT(head);',
     '        *head = record;\n        LEAVE(1, left[1] + 1);\n        return WX_AT(head);'),
    ('wind-high', 'weathermdiff', WX, 'LEAVE(2, (sin_eax & 0xffff0000u) |', 'LEAVE(2, ((sin_eax ^ 0x10000u) & 0xffff0000u) |'),
    ('reset-edx', 'weathermdiff', WX, '#undef WX_WINDS\n', '#undef WX_WINDS\n    LEAVE(1, left[1] + 1);\n'),
    ('reset-eax-first', 'weathermdiff', WX, 'G16(0xf28) = ax;\n        LEAVE(2, (left[2] & 0xffff0000u) | ax);',
     'G16(0xf28) = ax;\n        LEAVE(2, (left[2] & 0xffff0000u) | (uint16_t)(ax ^ 0x100u));'),
    ('reset-eax-swap', 'weathermdiff', WX, 'G16(0x10f8) = ax;\n        LEAVE(2, (left[2] & 0xffff0000u) | ax);',
     'G16(0x10f8) = ax;\n        LEAVE(2, (left[2] & 0xffff0000u) | (uint16_t)(ax ^ 0x100u));'),
    ('append-null-area', 'weathermdiff', WX, '    LEAVE(1, WX_AT(area));\n    if (area == NULL)\n        return WX_AT(cell);',
     '    LEAVE(1, area == NULL ? 1u : WX_AT(area));\n    if (area == NULL)\n        return WX_AT(cell);'),
    ('append-empty-eax', 'weathermdiff', WX, '        PPTR(cell, 0) = area;\n        return WX_AT(cell);', '        PPTR(cell, 0) = area;\n        return WX_AT(cell) + 1;'),
    ('convert-ax', 'weathermdiff', WX, 'LEAVE(2, (left[2] & 0xffff0000u) | temp);', 'LEAVE(2, (left[2] & 0xffff0000u) | (uint16_t)(temp + 1));'),
    ('convert-ax-no-wind', 'weathermdiff', WX, 'LEAVE(2, (left[2] & 0xffff0000u) | temp);',
     'LEAVE(2, (left[2] & 0xffff0000u) | (uint16_t)(temp + (G16(0xec2) == 0)));'),
    ('cell-ecx', 'weathermdiff', WX, '    LEAVE(0, WX_AT(cell));\n', '    LEAVE(0, WX_AT(cell) + 4);\n'),
    ('areacopy-edx', 'weathermdiff', WX, '    return wx_records_copy(src, dst, NULL, 0, 1 PASS);\n',
     '    {\n        const uint32_t r = wx_records_copy(src, dst, NULL, 0, 1 PASS);\n        LEAVE(1, left[1] + 1);\n        return r;\n    }\n'),
    ('recnew-ecx', 'weathermdiff', WX, 'LEAVE(0, WX_AT(r));', 'LEAVE(0, WX_AT(r) + 4);'),
    ('offset-zero-edx', 'facildiff-fe', FACIL, '    *record = NULL;\n    *size = 0;\n    if (offset != 0) {',
     '    *record = NULL;\n    *size = 0;\n#if defined(FS98_RETAIL_ABI)\n    if (offset == 0)\n        left[1] = 0;\n#endif\n    if (offset != 0) {'),
    # the harness, not a module: two places for one buffer, the check told as well
    ('fixture-moved', 'boosterdiff', BSTH, (('(fixed_at + 0x40eb20))', '(fixed_at + 0x40eb30))'),
                                            ('{ "arena", arena, 0xb5eb20,', '{ "arena", arena, 0xb5eb30,')), None),
    ('fixture-content', 'boosterdiff', BSTH, "    *(uint32_t *)(global + 0x2ac) = 1000;\n",
     "    *(uint32_t *)(global + 0x2ac) = 1000;\n    if (s == &ours)\n        global[0x2b0] ^= 1;\n"),
]
LANES = {'acontaindiff': bv.lane('chain'), 'analysisdiff': bv.lane('analysis'), 'atcdiff': bv.lane('chain'),
         'dynamicdiff': bv.lane('chain'), 'landmediff': bv.lane('chain'), 'realitydiff': bv.lane('reality'),
         'slewdiff': bv.lane('slew'), 'winmsgdiff': bv.lane('winmsg'), 'chaindiff': bv.lane('chain'),
         'demodiff': bv.lane('demo'), 'multipdiff': bv.lane('regs'), 'sounddiff': bv.lane('chain'), 'weathermdiff': bv.lane('chain'),
         'facildiff-fe': bv.lane('regs'), 'boosterdiff': bv.lane('booster')}
MODULES = {'acontaindiff': 'ACONTAIN', 'analysisdiff': 'ANALYSIS', 'atcdiff': 'ATC', 'dynamicdiff': 'DYNAMIC', 'landmediff': 'LANDME',
           'realitydiff': 'REALITY', 'slewdiff': 'SLEW', 'winmsgdiff': 'WINMSG', 'chaindiff': 'CHAIN', 'demodiff': 'DEMO',
           'multipdiff': 'MULTIP', 'sounddiff': 'SOUND', 'weathermdiff': 'WEATHERM', 'facildiff-fe': 'FACIL', 'boosterdiff': 'BOOSTER'}
COUNTS = {'acontaindiff': 200, 'analysisdiff': 200, 'atcdiff': 500, 'dynamicdiff': 200, 'landmediff': 100, 'realitydiff': 200,
          'slewdiff': 2000, 'winmsgdiff': 200, 'chaindiff': 500, 'demodiff': 100, 'multipdiff': 300, 'sounddiff': 300,
          'weathermdiff': 2000, 'facildiff-fe': 200, 'boosterdiff': 40}
OUT = Path('bin/difftest/module-regs')


def copies(harness, where):
    """What `harness`'s run target copies into bin/difftest, copied into `where`."""
    block = re.search(r'ofs_target\(%s-run\n(.*?)\n  \)\n' % {'slewdiff': 'difftest'}.get(harness, harness), Path('cmake/targets.cmake').read_text(), re.S)[1]
    for command in re.findall(r'\[==\[((?:cp|mv|mkdir|for) .*?)\]==\]', block):
        if 'MULTIP_test' in command or 'MULTIP_ours' in command:    # run() builds that DLL itself, as MULTIP_ours.dll
            continue
        command = command.replace('@SEMI@', ';').replace('bin/difftest', str(where))
        subprocess.run(command, shell=True, check=True)


def build(recipe_file, output, path, new_path, to):
    """The one compile command of `recipe_file` that writes `output`, on `new_path` in `path`'s place, writing `to`."""
    recipe = re.search(r'\[==\[(i686-w64-mingw32-gcc [^\n]* -o %s [^\n]*?)\]==\]' % re.escape(output), Path(recipe_file).read_text())[1]
    recipe = recipe.replace('@MODULE_FLAGS@', ' '.join(module_flags.FLAGS)).replace('-o %s' % output, '-o %s' % to)
    assert ' %s' % path in recipe, path
    subprocess.run(recipe.replace(' %s' % path, ' -I%s %s' % (Path(path).parent, new_path)), shell=True, check=True)


def run(name, harness, count, path, text):
    """`text` built as `path`'s module (or harness), by the build's own recipe, and run in a directory of its own, which
    holds everything bin/difftest does but what the row changes."""
    where, module = OUT / name, MODULES[harness]
    exe = harness.split('-')[0]
    shutil.rmtree(where, ignore_errors=True)
    where.mkdir(parents=True)
    (where / 'mutant.c').write_text(text)
    copies(harness, where)
    ours = '%s/%s_ours.dll' % (where, module)
    if path.startswith('tools/'):
        build('cmake/steps/difftests.cmake', 'bin/difftest/%s.exe' % exe, path, where / 'mutant.c', where / (exe + '.exe'))
    elif module == 'MULTIP':
        build('cmake/targets.cmake', 'bin/difftest/MULTIP_test.dll', path, where / 'mutant.c', ours)
    else:
        build('cmake/steps/all.cmake', 'bin/%s.DLL' % module, path, where / 'mutant.c', ours)
    for target in Path('bin/difftest').iterdir():
        if target != OUT and not (where / target.name).exists():
            (where / target.name).symlink_to('../../' + target.name)
    (where / 'tools').symlink_to('../../../../tools')
    args = [str(count)]
    if harness == 'landmediff':
        args += ['../../../../orig']
    elif harness in ('demodiff', 'boosterdiff'):
        args += ['../../../../cd']
    elif harness == 'facildiff-fe':
        args = ['FACIL_retail.dll', 'FACIL_ours.dll', '../../../../orig', str(count), str(count)]
    done = subprocess.run(['wine', exe + '.exe'] + args, cwd=where, capture_output=True, text=True, errors='replace', timeout=3600,
                          env={**os.environ, 'WINEDEBUG': '-all'})
    (where / 'result.log').write_text(done.stdout + done.stderr)
    return done


def mutate(text, old, new):
    """`text` with the row's replacement, or None if a part of it does not match exactly once."""
    for was, now in old if new is None else ((old, new),):
        if text.count(was) != 1:
            return None
        text = text.replace(was, now)
    return text


def main():
    select = break_select.Sel('module_regs_breaks.py', '[N] [NAME...]')
    given = select.number()
    names = select.resolve([row[0] for row in BREAKS])
    rows = [row for row in BREAKS if row[0] in names]
    sources = {row[2]: Path(row[2]).read_text() for row in rows}
    for harness, path in sorted({row[1:3] for row in rows}):
        count = COUNTS[harness] if given is None else given
        done = run('unbroken-' + harness, harness, count, path, sources[path])
        if not LANES[harness].clean(done.returncode, done.stdout, done.stderr):
            raise SystemExit('unbroken %s: exit %d\n%s' % (harness, done.returncode, (done.stdout + done.stderr)[-3000:]))
    caught = 0
    for name, harness, path, old, new in rows:
        text = mutate(sources[path], old, new)
        if text is None:
            print('%s: cannot apply' % name)
            continue
        done = run(name, harness, COUNTS[harness] if given is None else given, path, text)
        word = LANES[harness].word(done.returncode, done.stdout, done.stderr)
        caught += word == 'caught'
        print('%s: %s' % (name, word), flush=True)
    print('%d/%d caught' % (caught, len(rows)))
    return bv.runner_exit(caught, len(rows))


if __name__ == '__main__':
    sys.exit(main())
