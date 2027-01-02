#!/usr/bin/env python3
"""Break the registers Story 1.9j5b1's NUMERIC, UTIL and CONTROLS +0x5c entries leave, one value a row: the row's harness must differ on every one.

Usage: tools/library_regs_breaks.py [NAME...]   (from the repository root, after tools/ofs difftests)"""
import sys
sys.dont_write_bytecode = True
import os
import shutil
import subprocess
from pathlib import Path
import break_select
import break_verdict as bv
from module_regs_breaks import build, keep_ecx_edx, mutate

NUM, UMATH, UEX = 'src/numeric/numeric.c', 'src/util/util_math.c', 'src/util/util_exchange.c'
UFILE, UALERT = 'src/util/util_files.c', 'src/util/util_alert.c'
FORCE, FORCED = 'src/controls/controls_input.c', '    r[LEFT_EAX] = controls_force(op, blk);\n'
PARSE = 'r[LEFT_EAX] = (uint32_t)fs98_numeric_parse_body(text, format, output, 0, &r[LEFT_EDX]);'
INTERNAL = 'r[LEFT_EAX] = (uint32_t)fs98_numeric_parse_body(text, format, output, range, &r[LEFT_EDX]);'
GET = '    r[LEFT_EAX] = fs98_util_exchange_get_body(descs, n, base, r[LEFT_EAX]);\n'


def after(line, more):
    return (line, line + more)


BREAKS = [
    ('format-edx', 'NUMERIC', NUM, *after('    r[LEFT_EAX] = (uintptr_t)start;\n', '    r[LEFT_EDX] += 1;\n')),
    ('format-ecx', 'NUMERIC', NUM, 'else if ((id == 0x14 || id == 0x15) && FS98_NUMERIC_U32(0x19c) == 0)\n        r[LEFT_ECX] = 0;\n',
     'else if ((id == 0x14 || id == 0x15) && FS98_NUMERIC_U32(0x19c) == 0)\n        r[LEFT_ECX] = 0;\n    else\n        r[LEFT_ECX] += 1;\n'),
    ('parse-edx', 'NUMERIC', NUM, *after(PARSE, ' r[LEFT_EDX] += 1;')),
    ('internal-edx', 'NUMERIC', NUM, *after(INTERNAL, ' r[LEFT_EDX] += 1;')),
    ('parse-value-edx', 'NUMERIC', NUM, '*edx = (uint32_t)parsed_value;\n', '*edx = (uint32_t)parsed_value + 1;\n'),
    ('put-ecx', 'UTIL', UEX, *keep_ecx_edx('fs98_util_exchange_put_entry', '_fs98_util_exchange_put@16', 16, 'incl %ecx')),
    ('put-edx', 'UTIL', UEX, *keep_ecx_edx('fs98_util_exchange_put_entry', '_fs98_util_exchange_put@16', 16, 'incl %edx')),
    ('get-empty-eax', 'UTIL', UEX, *after(GET, '    r[LEFT_EAX] += n == 0;\n')),
    ('get-ecx', 'UTIL', UEX, *after(GET, '    r[LEFT_ECX] += 1;\n')),
    ('get-edx', 'UTIL', UEX, *after(GET, '    r[LEFT_EDX] += 1;\n')),
    ('catalogue-null-edx', 'UTIL', UFILE,
     *after('r[LEFT_EAX] = (uint32_t)fs98_util_catalogue_body(stock_id, user_id, ext, count, data, name_cb, cb100, cb500, sort, r);\n',
            '    r[LEFT_EDX] += !stock_id && !user_id;\n')),
    ('init-eax', 'UTIL', UMATH, *after('    fs98_util_init_body(r);\n', '    r[LEFT_EAX] += 1;\n')),
    ('tree-ecx', 'UTIL', UFILE, 'r[LEFT_ECX] = (uintptr_t)data;\n', 'r[LEFT_ECX] = (uintptr_t)data + 1;\n'),
    ('alert-ecx', 'UTIL', UALERT, 'r[LEFT_ECX] = (uintptr_t)o;', 'r[LEFT_ECX] = (uintptr_t)o + 1;'),
    ('force-ecx', 'CONTROLS', FORCE, *after(FORCED, '    r[LEFT_ECX] += op > 2;\n')),
    ('force-edx', 'CONTROLS', FORCE, *after(FORCED, '    r[LEFT_EDX] += op > 2;\n')),
]
EXE = {'NUMERIC': 'numericdiff', 'UTIL': 'utildiff', 'CONTROLS': 'controlsdiff'}
# what controlsdiff loads beside CONTROLS_retail.dll (as the controlsdiff target copies it), and its scenario count here
BESIDE = {'CONTROLS': {'GLOBAL_retail.dll': 'orig/Modules/GLOBAL.DLL', 'GLOBAL_ours.dll': 'bin/GLOBAL.DLL',
                       'UTIL_retail.dll': 'orig/Modules/UTIL.DLL', 'NUMERIC_retail.dll': 'orig/Modules/NUMERIC.DLL',
                       'ENGLISH.FLL': 'orig/ENGLISH.FLL', 'FLTSIM98_host.exe': 'orig/FLTSIM98.EXE'}}
ARGS = {'CONTROLS': ['100']}
OUT = Path('bin/difftest/library-regs')


def run(name, module, path, text):
    """`path` replaced by `text` in `module`'s own build recipe, and its harness run in a folder of its own."""
    where = OUT / name
    shutil.rmtree(where, ignore_errors=True)
    where.mkdir(parents=True)
    (where / 'mutant.c').write_text(text)
    shutil.copy('bin/difftest/%s.exe' % EXE[module], where)
    shutil.copy('orig/Modules/%s.DLL' % module, where / ('%s_retail.dll' % module))
    for there, here in BESIDE.get(module, {}).items():
        shutil.copy(here, where / there)
    build('cmake/steps/all.cmake', 'bin/%s.DLL' % module, path, where / 'mutant.c', '%s/%s_ours.dll' % (where, module))
    (where / 'tools').symlink_to('../../../../tools')
    done = subprocess.run(['wine', EXE[module] + '.exe'] + ARGS.get(module, []), cwd=where, capture_output=True, text=True, errors='replace', timeout=1800,
                          env={**os.environ, 'WINEDEBUG': '-all'})
    (where / 'result.log').write_text(done.stdout + done.stderr)
    return done


def main():
    select = break_select.Sel('library_regs_breaks.py', '[NAME...]')
    names = select.resolve([row[0] for row in BREAKS])
    rows = [row for row in BREAKS if row[0] in names]
    sources = {row[2]: Path(row[2]).read_text() for row in rows}
    lane = bv.lane('regs')
    for module, path in sorted({row[1]: row[2] for row in rows}.items()):
        done = run('unbroken-' + module, module, path, sources[path])
        if not lane.clean(done.returncode, done.stdout, done.stderr):
            raise SystemExit('unbroken %s: exit %d\n%s' % (module, done.returncode, (done.stdout + done.stderr)[-3000:]))
    caught = 0
    for name, module, path, old, new in rows:
        text = mutate(sources[path], old, new)
        if text is None:
            print('%s: cannot apply' % name)
            continue
        done = run(name, module, path, text)
        word = lane.word(done.returncode, done.stdout, done.stderr)
        caught += word == 'caught'
        print('%s: %s' % (name, word), flush=True)
    print('%d/%d caught' % (caught, len(rows)))
    return bv.runner_exit(caught, len(rows))


if __name__ == '__main__':
    sys.exit(main())
