#!/usr/bin/env python3
"""Break the registers Story 1.9j5a1's entries leave, one value a row: the row's harness must differ on every one.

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
]
LANES = {'acontaindiff': bv.lane('chain'), 'analysisdiff': bv.lane('analysis'), 'atcdiff': bv.lane('chain'),
         'dynamicdiff': bv.lane('chain'), 'landmediff': bv.lane('chain'), 'realitydiff': bv.lane('reality'),
         'slewdiff': bv.lane('slew'), 'winmsgdiff': bv.lane('winmsg'), 'chaindiff': bv.lane('chain')}
MODULES = {'acontaindiff': 'ACONTAIN', 'analysisdiff': 'ANALYSIS', 'atcdiff': 'ATC', 'dynamicdiff': 'DYNAMIC', 'landmediff': 'LANDME',
           'realitydiff': 'REALITY', 'slewdiff': 'SLEW', 'winmsgdiff': 'WINMSG', 'chaindiff': 'CHAIN'}
COUNTS = {'acontaindiff': 200, 'analysisdiff': 200, 'atcdiff': 500, 'dynamicdiff': 200, 'landmediff': 100, 'realitydiff': 200,
          'slewdiff': 2000, 'winmsgdiff': 200, 'chaindiff': 500}
OUT = Path('bin/difftest/module-regs')


def run(name, harness, count, path, text):
    """`text` built as `path`'s module, by cmake/steps/all.cmake's recipe, and run in a directory of its own, which holds
    everything bin/difftest does but our module."""
    where, module = OUT / name, MODULES[harness]
    shutil.rmtree(where, ignore_errors=True)
    where.mkdir(parents=True)
    (where / 'mutant.c').write_text(text)
    recipe = re.search(r'\[==\[(i686-w64-mingw32-gcc [^\n]* -o bin/%s\.DLL [^\n]*)\]==\]' % module, Path('cmake/steps/all.cmake').read_text())[1]
    recipe = recipe.replace('@MODULE_FLAGS@', ' '.join(module_flags.FLAGS)).replace('-o bin/%s.DLL' % module, '-o %s/%s_ours.dll' % (where, module))
    assert ' %s ' % path in recipe, path
    subprocess.run(recipe.replace(' %s ' % path, ' -I%s %s/mutant.c ' % (Path(path).parent, where)), shell=True, check=True)
    for target in Path('bin/difftest').iterdir():
        if target != OUT and not (where / target.name).exists():
            (where / target.name).symlink_to('../../' + target.name)
    (where / 'tools').symlink_to('../../../../tools')
    args = [str(count)] + (['../../../../orig'] if harness == 'landmediff' else [])
    done = subprocess.run(['wine', harness + '.exe'] + args, cwd=where, capture_output=True, text=True, errors='replace', timeout=3600,
                          env={**os.environ, 'WINEDEBUG': '-all'})
    (where / 'result.log').write_text(done.stdout + done.stderr)
    return done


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
        if sources[path].count(old) != 1:
            print('%s: cannot apply, %d matches' % (name, sources[path].count(old)))
            continue
        done = run(name, harness, COUNTS[harness] if given is None else given, path, sources[path].replace(old, new))
        word = LANES[harness].word(done.returncode, done.stdout, done.stderr)
        caught += word == 'caught'
        print('%s: %s' % (name, word), flush=True)
    print('%d/%d caught' % (caught, len(rows)))
    return bv.runner_exit(caught, len(rows))


if __name__ == '__main__':
    sys.exit(main())
