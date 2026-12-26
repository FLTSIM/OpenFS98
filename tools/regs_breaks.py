#!/usr/bin/env python3
"""Break what the register cover of tools/difftest/regslots.h checks (Story 1.9j4), one thing a row: the row's harness must say so.

Usage: tools/regs_breaks.py [N] [name...]   (from the repository root, after tools/ofs advdrvdiff and mpchat-ui; N scenarios for
ADVDRV, OPTIONS and FLIGHTS, default 200)

A row's harness runs in a directory of its own that looks like the tree, so the mutant is at the path the harness loads."""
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

ADV, WORLD, OPTIONS = 'src/advdrv/advdrv.c', 'bin/world-diff/WORLD_area.dll', 'src/options/options_runtime.c'
FLOW = 'src/mpdialog/mpdialog_flow.c'
LEFT = '"popl %edx\\n\\tpopl %ecx\\n\\ttestl'
STOPPED = '%ecx\\n\\tmovl (%ecx), %ecx\\n1:\\t'


def shim(real, name, after, pops=8):
    """`name` calls `real` with the same arguments, does `after` and pops: the compiler would restore the register."""
    push = 'pushl {0}(%esp)\\n\\t'.format(pops) * (pops // 4)
    return '\n__asm__(".text\\n\\t.globl %s\\n%s:\\n\\t%scall %s\\n\\t%s");\n' % (name, name, push, real, after)


def entry(name, after):
    """The factory `name` under another symbol, and the shim in its place."""
    def change(text):
        return ('#include <stdint.h>\nextern uint32_t __attribute__((stdcall)) %s(uint32_t, void *) __asm__("_real_%s@8");\n' % (name, name) +
                text + shim('_real_%s@8' % name, '_%s@8' % name, after))
    return change


def swap(*pairs):
    def change(text):
        for old, new in pairs:
            if text.count(old) != 1:
                raise SystemExit('cannot apply, %d matches: %s' % (text.count(old), old))
            text = text.replace(old, new)
        return text
    return change


def renamed(function, result, after):
    """`function` of a module's own table under another name, and the shim in its place."""
    declared, real = 'static %s %s(void)' % (result, function), 'static %s __attribute__((used)) %s_real(void)\n' % (result, function)

    def change(text):
        text = text.replace(declared + ';\n', '')
        if text.count(declared + '\n') != 1:
            raise SystemExit('cannot apply: ' + declared)
        return ('extern %s %s(void);\n' % (result.replace('uint32_t', 'unsigned int'), function) +     # no header before the file's own macros
                text.replace(declared + '\n', shim('_%s_real' % function, '_' + function, after, 0) + real))
    return change


BLOCK = 'movl (%eax), %ecx\\n\\t'
SLOTS = ('{0x20611190, (void *)stop}', '{0x206111f0, (void *)restart}')
EBX = 'movl $0x5a5a5a5a, %ebx\\n\\tret $8'
LOST = r'registers: .*, ours, .*: %s [0-9a-f]{8}, was [0-9a-f]{8}'
MODAL = '(HWND)regs_factory((uint32_t)dialog->create, 0, s_descriptor_words)'

# harness: its executable, our module or None, its arguments ({n}: the scenario count), the directory it runs in
HARNESSES = {
    'advdrvdiff': ('bin/difftest/advdrvdiff.exe', 'bin/difftest/ADVDRV_ours.dll', ('{n}', '../../cd'), 'bin/difftest'),
    'alertsuidiff': ('bin/alerts-diff/alertsuidiff.exe', 'bin/alerts-diff/ALERTS_ours.dll', ('bin/alerts-diff/ALERTS_ours.dll', '3'), '.'),
    'helpuidiff': ('bin/help-diff/helpuidiff.exe', 'bin/help-diff/HELP_ours.dll', ('bin/help-diff/HELP_ours.dll', '5'), '.'),
    'simuidiff': ('bin/sim-diff/simuidiff.exe', 'bin/sim-diff/SIM_ours.dll', ('bin/sim-diff/SIM_ours.dll', '5'), '.'),
    'viewsuidiff': ('bin/views-diff/viewsuidiff.exe', 'bin/views-diff/VIEWS_ours.dll', ('bin/views-diff/VIEWS_ours.dll', '2'), '.'),
    'mpdialoguidiff': ('bin/mpdialog-diff/mpdialoguidiff.exe', 'bin/mpdialog-diff/MP_DIALOG_ours.dll', ('MP_DIALOG_ours.dll', '12', '--skip-flow-case', '7'), '.'),
    'mpchatuidiff': ('bin/mpchat-ui/mpchatuidiff.exe', 'bin/mpchat-ui/MPCHAT_ours.dll', ('bin/mpchat-ui/MPCHAT_ours.dll', '2'), '.'),
    'optionseventsdiff': ('bin/options-diff/optionseventsdiff.exe', 'bin/options-diff/OPTIONS_ours.dll', ('{n}',), '.'),
    'flightseventsdiff': ('bin/flights-diff/flightseventsdiff.exe', 'bin/flights-diff/FLIGHTS_ours.dll', ('{n}',), '.'),
}
WORLDS = {'world' + k + 'uidiff': (source, function) for k, source, function in (
    ('', 'objects', 'area_create_add'), ('advanced', 'advanced_objects', 'advanced_create'), ('airport', 'airport_objects', 'airport_create'),
    ('booster', 'booster_objects', 'booster_create_add'), ('cache', 'cache_objects', 'cache_create'),
    ('complexity', 'complexity_objects', 'complexity_create'), ('copy', 'copy_objects', 'copy_create'),
    ('dynamic', 'dynamic_objects', 'dynamic_create'), ('facilities', 'facilities_objects', 'facilities_create'),
    ('files', 'files_objects', 'files_create'), ('list', 'list_objects', 'list_create'), ('position', 'position_objects', 'position_create'),
    ('priority', 'priority_objects', 'priority_create'), ('search', 'search_objects', 'search_create'), ('time', 'time_objects', 'time_create'),
    ('wareas', 'wareas_objects', 'wareas_create'), ('weather', 'weather_objects', 'weather_create'))}
for _w in WORLDS:
    HARNESSES[_w] = ('bin/world-diff/%s.exe' % _w, WORLD, (WORLD, '2'), '.')
LIST = WORLDS['worldlistuidiff']

# name, harness, source, change, the record it must cause.  A source under tools/, or of a harness that links ours, breaks the harness's
# executable; any other breaks the module.
BREAKS = [
    ('running-edx', 'advdrvdiff', ADV, swap((LEFT, LEFT.replace('%edx', '%edx\\n\\tincl %edx'))), r'directed \+0x18, stopped, ours: edx .*'),
    ('running-ecx', 'advdrvdiff', ADV, swap((STOPPED, STOPPED.replace('\\n1:', '\\n\\tincl %ecx\\n1:'))), r'directed \+0x18, running, ours: ecx .*'),
    ('running-ecx-stopped', 'advdrvdiff', ADV,
     swap((STOPPED, STOPPED.replace('1:', '\\tjmp 2f\\n1:\\tcmpl $0, 4(%esp)\\n\\tje 2f\\n\\tincl %ecx\\n2:'))), r'directed \+0x18, stopped, ours: ecx .*'),
    ('running-ecx-null', 'advdrvdiff', ADV,
     swap((STOPPED, STOPPED.replace('1:', '\\tjmp 2f\\n1:\\tcmpl $0, 4(%esp)\\n\\tjne 2f\\n\\tincl %ecx\\n2:'))), r'directed \+0x18, no cell, ours: ecx .*'),
    ('running-eax', 'advdrvdiff', ADV, swap(('    *type = A_TYPE;\n    return 1;', '    *type = A_TYPE;\n    return 2;')), r'directed \+0x18, running, ours: eax .*'),
    ('running-cell', 'advdrvdiff', ADV, swap(('    *type = A_TYPE;\n    return 1;', '    *type = A_TYPE + 1;\n    return 1;')), r'directed \+0x18, running, ours: cell .*'),
    ('load-ecx', 'advdrvdiff', ADV, swap(('    LEAVE(size);\n', '')), r'registers: ADVDRV slot 1c, ours, .*: against this entry\'s own rule'),
    ('advdrv-init-ebx', 'advdrvdiff', ADV, renamed('adv_init', 'uint32_t', 'movl $0x5a5a5a5a, %ebx\\n\\tret'), LOST % 'ebx'),
    ('advdrv-stop-esi', 'advdrvdiff', ADV, renamed('stop', 'uint32_t', 'movl $0x5a5a5a5a, %esi\\n\\tret'), LOST % 'esi'),
] + [('factory-ebx-' + w[:-6], w, 'src/world/world_%s.c' % s, entry('fs98_world_' + f, EBX), LOST % 'ebx') for w, (s, f) in WORLDS.items()] + [
    ('factory-ebx-' + n, n + 'uidiff', s, entry(f, EBX), LOST % 'ebx') for n, s, f in (
        ('alerts', 'src/alerts/alerts_objects.c', 'fs98_alerts_modal_create'),
        ('help', 'src/help/help_objects.c', 'fs98_help_about_create'),
        ('sim', 'src/sim/sim_objects.c', 'fs98_sim_create_crash'),
        ('views', 'src/views/views_objects.c', 'fs98_views_create'),
        ('mpdialog', FLOW, 'fs98_mpdialog_flow_create'))] + [
    # its table is in the same file, so the definition is renamed instead
    ('factory-ebx-mpchat', 'mpchatuidiff', 'src/mpchat/mpchat.c',
     swap(('static uint32_t FS98_STDCALL create(uint32_t parent, uint32_t param)\n',
           'extern uint32_t FS98_STDCALL create(uint32_t parent, uint32_t param);' + shim('_create_real@8', '_create@8', EBX) +
           'static uint32_t __attribute__((used)) FS98_STDCALL create_real(uint32_t parent, uint32_t param)\n')), LOST % 'ebx'),
    ('factory-ebx-options', 'optionseventsdiff', 'src/options/options_objects.c', entry('fs98_options_book_create', EBX), LOST % 'ebx'),
    ('factory-ebx-flights', 'flightseventsdiff', 'src/flights/flights_objects.c', entry('fs98_flights_save_create', EBX), LOST % 'ebx'),
    ('factory-ret-more', 'worlduidiff', 'src/world/world_objects.c', entry('fs98_world_area_create_add', 'ret $12'), r'registers: .*, ours, .*: popped 12 bytes, not 8'),
    ('factory-ret-less', 'worlduidiff', 'src/world/world_objects.c', entry('fs98_world_area_create_add', 'ret $4'), r'registers: .*, ours, .*: popped 4 bytes, not 8'),
    ('deinit-edi', 'optionseventsdiff', OPTIONS, renamed('options_module_deinit', 'void', 'movl $0x5a5a5a5a, %edi\\n\\tret'), LOST % 'edi'),
    ('wrong-window', 'worldlistuidiff', 'src/world/world_%s.c' % LIST[0], entry('fs98_world_' + LIST[1], 'call _GetDesktopWindow@0\\n\\tret $8'), r'registers: .*: its answer [0-9a-f]{8} .*'),
    ('stale-window', 'worldlistuidiff', 'src/world/world_%s.c' % LIST[0],
     entry('fs98_world_' + LIST[1], 'xchgl %eax, s_last\\n\\ttestl %eax, %eax\\n\\tjne 1f\\n\\tmovl s_last, %eax\\n1:\\tret $8\\n\\t.lcomm s_last, 4\\n\\t.text'),
     r'registers: .*: its answer [0-9a-f]{8} .*'),
    ('unwind-undeclared', 'worlduidiff', 'tools/difftest/worlduidiff.c', swap(('    } else\n        regs_recover(s_probe_jump);\n', '    }\n')),
     r'registers: .*: neither returned nor claimed by a recovery place'),
    ('table-binding', 'helpuidiff', 'src/help/help_runtime_tables.inc',
     swap(('5639, fs98_help_about_create', '5639, fs98_help_credits_create'), ('369557505, fs98_help_credits_create', '369557505, fs98_help_about_create')),
     r"registers: HELP factory 1607 on our side is not the list's function"),
    ('slot-swapped', 'advdrvdiff', ADV, swap((SLOTS[0], SLOTS[0].replace('stop', 'restart')), (SLOTS[1], SLOTS[1].replace('restart', 'stop'))),
     r"registers: ADVDRV slot 20 on our side is not the list's function"),
    ('slot-null', 'advdrvdiff', ADV, swap((SLOTS[0], SLOTS[0].replace('stop', '0')), ('static uint32_t stop(void);', 'static uint32_t __attribute__((used)) stop(void);')),
     r"registers: ADVDRV slot 24 on our side is not the list's function"),
    ('block-copy', 'mpdialoguidiff', FLOW, entry('fs98_mpdialog_flow_create', ''.join(
        'movl %d(%%eax), %%ecx\\n\\tmovl %%ecx, s_copy+%d\\n\\t' % (n, n) for n in range(0, 24, 4)) + 'movl $s_copy, %eax\\n\\tret $8\\n\\t.lcomm s_copy, 24\\n\\t.text'),
     r'registers: MP_DIALOG factory 110a: its answer [0-9a-f]{8} is not its module\'s block'),
    ('block-one-window', 'mpdialoguidiff', FLOW, entry('fs98_mpdialog_flow_create', BLOCK + ''.join('movl %%ecx, %d(%%eax)\\n\\t' % n for n in range(4, 20, 4)) + 'ret $8'),
     r'registers: MP_DIALOG factory 110a: its answer [0-9a-f]{8} holds one window twice'),
    ('entry-omitted-both', 'alertsuidiff', 'tools/difftest/alertsuidiff.c',
     swap((MODAL, 's_dialog == 4 ? (HWND)dialog->create(0, s_descriptor_words) : ' + MODAL)), r'  ALERTS factory 04: .*  NOT CALLED'),
    ('entry-omitted-one', 'alertsuidiff', 'tools/difftest/alertsuidiff.c',
     swap((MODAL, 's_side && s_dialog == 4 ? (HWND)dialog->create(0, s_descriptor_words) : ' + MODAL)),
     r'registers: ALERTS factory 04, .*: the other side makes no such call'),
]
LANE = bv.lane('regs')
OUT = Path('bin/regs-breaks')


def recipe(output):
    """The command of cmake/ that links `output`."""
    name = {'bin/difftest/ADVDRV_ours.dll': 'bin/ADVDRV.DLL'}.get(output, output)
    for path in ('cmake/steps/all.cmake', 'cmake/steps/difftests.cmake', 'cmake/targets.cmake'):
        found = re.search(r'\[==\[(i686-w64-mingw32-gcc .* -o %s .*)\]==\]' % re.escape(name), Path(path).read_text())
        if found:
            world = ' '.join(Path('src/world/sources.txt').read_text().split())
            return found[1].replace('@MODULE_FLAGS@', ' '.join(module_flags.FLAGS)).replace('@WORLD_SOURCES@', world).replace('-o ' + name, '-o ' + output)
    raise SystemExit('no recipe for ' + output)


def run(name, harness, count, source=None, change=None):
    """The harness and its module in a tree of links; what `source` belongs to is built from the changed copy."""
    exe, module, args, cwd = HARNESSES[harness]
    where = OUT / name
    if where.exists():
        shutil.rmtree(where)
    for made in (exe, module):
        (where / made).parent.mkdir(parents=True, exist_ok=True)
    for path in ('orig', 'cd'):
        (where / path).symlink_to(Path(path).resolve())
    broken = None
    if source:
        broken = exe if source in recipe(exe) else module
        mutant = where / Path(source).name
        mutant.write_text(change(Path(source).read_text()))
        command = recipe(broken).replace('-o ' + broken, '-I%s -o %s' % (Path(source).parent, where / broken))
        if source.endswith('.inc'):             # its includer beside it, which finds this copy first
            includer = source.replace('_tables.inc', '.c')
            shutil.copy(includer, where)
            command = command.replace(' %s ' % includer, ' %s ' % (where / Path(includer).name))
        else:
            command = command.replace(' %s ' % source, ' %s ' % mutant)
        subprocess.run(command, shell=True, check=True)
    for path in {str(p) for made in (exe, module) for p in Path(made).parent.iterdir() if p.suffix.lower() in ('.exe', '.dll')}:
        if path != broken and (path in (exe, module) or '_retail' in path or '_host' in path):
            (where / path).symlink_to(Path(path).resolve())
    command = ['wine', os.path.relpath(exe, cwd)] + [a.format(n=count) for a in args]
    with open(where / 'result.log', 'w') as log:
        code = subprocess.run(command, cwd=where / cwd, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, timeout=3600,
                              env={**os.environ, 'WINEDEBUG': '-all'}).returncode
    return code, (where / 'result.log').read_text(errors='replace')


def main():
    select = break_select.Sel('regs_breaks.py', '[N] [NAME...]')
    count = select.number()
    count = 200 if count is None else count
    names = select.resolve([row[0] for row in BREAKS])
    rows = [row for row in BREAKS if row[0] in names]
    for harness in dict.fromkeys(row[1] for row in rows):
        code, out = run('unbroken-' + harness, harness, count)
        if not LANE.clean(code, out):
            raise SystemExit('unbroken %s: exit %d\n%s' % (harness, code, out[-3000:]))
    caught = 0
    for name, harness, source, change, record in rows:
        code, out = run(name, harness, count, source, change)
        word = LANE.word(code, out)
        if word == 'caught' and not any(re.fullmatch(record, line) for line in out.splitlines()):
            word = 'MISSED (another record)'
        caught += word == 'caught'
        print('%s: %s' % (name, word), flush=True)
    print('%d/%d caught' % (caught, len(rows)))
    return bv.runner_exit(caught, len(rows))


if __name__ == '__main__':
    sys.exit(main())
