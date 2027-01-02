#!/usr/bin/env python3
"""Check the break runners' verdicts without Wine (Cleanup 5a).

    python3 -B tools/check_break_verdicts.py [--preservation-base COMMIT] [--replay DIR]

1. Import gate: for every audited verdict entry a fresh `python3 -B` process (unrelated argv, empty working directory, no
   build artifacts, traps that fail on process creation or filesystem writes) imports break_verdict and builds the decision
   the live runner calls.  The runner's source (AST) must call it, with the lane the manifest names.
2. Production fixtures: break_verdict_manifest.LANES expanded into every status (1, 0, 2, 124, -11), every fatal / guard /
   fixture record alone and mixed with a positive in either stream, zero / missing / wrong-lane records, clean and dirty
   equivalents; break_verdict_manifest.SPECIAL for the spec's acceptance cases.  Each case also states the runner's exit
   status (0 only for a caught or proven-equivalent mutant).
3. Consistency of the tables with the harness sources they were read from.
4. Replay: per-invocation transcripts found under --replay (default ~/openfs98-verify): .log / .err / .status triples.
5. Preservation: with git, the module-level tables and function bodies of each touched runner against --preservation-base.
Exit 0 only when every check passes.
"""
import sys
sys.dont_write_bytecode = True
import ast
import hashlib
import json
import os
import re
import subprocess
import tempfile
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
sys.path.insert(0, str(TOOLS))
import break_verdict as bv
import break_verdict_manifest as mf

FAILURES = []
COUNTS = {}


def count(kind, n=1):
    COUNTS[kind] = COUNTS.get(kind, 0) + n


def fail(message):
    FAILURES.append(message)
    print('FAIL', message, flush=True)


# --- 1. import gate ------------------------------------------------------------------------------------------------------
CHILD = r'''
import sys, os, json, builtins, subprocess, shutil, pathlib
spec = json.loads(os.environ['BV_SPEC'])
sys.argv = ['unrelated-runner.py', '--build-only', '/nonexistent/dir', 'N=3', 'bogus']
def trap(name):
    def f(*a, **k):
        raise SystemExit('trap: ' + name)
    return f
for n in ('system', 'popen', 'fork', 'forkpty', 'posix_spawn', 'posix_spawnp', 'execv', 'execve', 'execvp', 'execl',
          'mkdir', 'makedirs', 'rename', 'replace', 'remove', 'unlink', 'rmdir', 'symlink', 'link', 'truncate', 'chmod'):
    if hasattr(os, n):
        setattr(os, n, trap('os.' + n))
subprocess.Popen.__init__ = trap('subprocess.Popen')
for n in ('copy', 'copy2', 'copyfile', 'copytree', 'move', 'rmtree'):
    setattr(shutil, n, trap('shutil.' + n))
pathlib.Path.write_text = trap('Path.write_text')
pathlib.Path.write_bytes = trap('Path.write_bytes')
pathlib.Path.mkdir = trap('Path.mkdir')
real_open = builtins.open
def guarded(file, mode='r', *a, **k):
    if set(mode) & set('wax+'):
        raise SystemExit('trap: open for write ' + str(file))
    return real_open(file, mode, *a, **k)
builtins.open = guarded
real_os_open = os.open
def guarded_os_open(path, flags, *a, **k):
    if flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND):
        raise SystemExit('trap: os.open for write ' + str(path))
    return real_os_open(path, flags, *a, **k)
os.open = guarded_os_open
sys.path.insert(0, spec['tools'])
import break_verdict
site = spec['site']
if site.startswith('fn:'):
    obj = getattr(break_verdict, site[3:])
    assert callable(obj), site
else:
    decision = break_verdict.lane(site, **spec['params'])
    assert callable(decision.caught) and callable(decision.clean), site
print('ok')
'''


def import_gate(site, params):
    spec = json.dumps({'tools': str(TOOLS), 'site': site, 'params': params})
    with tempfile.TemporaryDirectory() as empty:
        env = {'PATH': os.environ.get('PATH', ''), 'BV_SPEC': spec, 'PYTHONDONTWRITEBYTECODE': '1'}
        done = subprocess.run([sys.executable, '-B', '-c', CHILD], cwd=empty, env=env, capture_output=True, text=True)
    return done.returncode == 0 and done.stdout.strip() == 'ok', (done.stdout + done.stderr).strip()[-300:]


def literal_calls(path):
    """(lane literals, bv attribute names used, string constants) of a runner."""
    tree = ast.parse(Path(path).read_text())
    lanes, attrs, strings = set(), set(), set()
    for node in ast.walk(tree):
        if (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute) and isinstance(node.func.value, ast.Name)
                and node.func.value.id == 'bv'):
            attrs.add(node.func.attr)
            if node.func.attr == 'lane' and node.args:      # every literal in the argument: a runner may choose the lane
                lanes.update(c.value for c in ast.walk(node.args[0]) if isinstance(c, ast.Constant) and isinstance(c.value, str))
        if isinstance(node, ast.Constant) and isinstance(node.value, str):
            strings.add(node.value)
    imported = any(isinstance(n, ast.Import) and any(a.name == 'break_verdict' for a in n.names) for n in tree.body)
    return lanes, attrs, strings, imported


def runner_imports_delegate(path, delegate):
    """Require an absolute, module-level import of the audited delegate."""
    module = Path(delegate).stem
    tree = ast.parse(path.read_text())
    return any(
        (isinstance(node, ast.Import) and any(alias.name == module for alias in node.names))
        or (isinstance(node, ast.ImportFrom) and node.level == 0 and node.module == module)
        for node in tree.body
    )


def coverage_gate():
    """Every `tools/*_breaks.py` must be named by the manifest, and every manifest row's file must exist."""
    listed = {file for _, file, _, _ in mf.E}
    actual = {path.name for path in TOOLS.glob('*_breaks.py') if path.is_file()}
    for missing in sorted(actual - listed):
        fail('%s: not covered by the fixture manifest' % missing)
    for filename in sorted(listed - actual):
        if not (TOOLS / filename).is_file():
            fail('%s: manifest row names a file that is missing from the tree' % filename)
    count('coverage gate files', len(actual))


def entries_gate():
    for row, file, sites, extra in mf.E:
        path = TOOLS / file
        if not path.is_file():
            continue  # coverage_gate already reports missing manifest files.
        delegate = extra.get('delegate')
        holder = TOOLS / delegate if delegate else path
        if delegate and not holder.is_file():
            fail('%s: %s is missing its verdict delegate %s' % (row, file, delegate))
            continue
        if delegate and not runner_imports_delegate(path, delegate):
            fail('%s: %s does not import its verdict delegate %s' % (row, file, delegate))
        lanes, attrs, strings, imported = literal_calls(holder)
        if not imported:
            fail('%s: %s does not import break_verdict' % (row, holder.name))
        if 'marker' in extra:
            runner_strings = literal_calls(path)[2]
            if extra['marker'] not in runner_strings:
                fail('%s: %s does not name the marker %r' % (row, file, extra['marker']))
        for site, params in sites:
            ok, detail = import_gate(site, params)
            count('import gate processes')
            if not ok:
                fail('%s: import gate for %s%s: %s' % (row, site, params, detail))
                continue
            if site.startswith('fn:'):
                if site[3:] not in attrs:
                    fail('%s: %s does not call bv.%s' % (row, holder.name, site[3:]))
            elif 'delegate' in extra and holder.name == 'world_native.py':
                if 'lane' not in attrs:
                    fail('%s: %s does not call bv.lane' % (row, holder.name))
            elif site in lanes:
                pass
            else:
                fail('%s: %s never asks for the lane %s (literals: %s)' % (row, holder.name, site, sorted(lanes)))
            count('audited verdict sites')


# --- 2. fixtures -----------------------------------------------------------------------------------------------------------
FATAL_LINES = ['FAULT scenario=3 op=1 (op_fixed_step, 0xa460) side=1 code=c0000005 address=0x401000',
               'fixture failed at hg2ddiff.c:99, scenario 1 side 0 step 0', 'fixture guard damaged',
               'list fixture failed line=12', 'MPCHAT UI FAULT case=1 side=0 phase=2 code=c0000005 pc=0x1',
               'FAULT c0000005 at 0x401000 side=1 scenario=3 op=1 throw=0', 'MP_DIALOG UI FAIL side=1 case=2: fixture']
STATUSES = (0, 2, 124, -11)


def classify(site, params, rc, out, err, equiv=False, **call):
    decision = bv.lane(site, **params)
    if decision.caught(rc, out, err, **call):
        return 'caught'
    if decision.clean(rc, out, err):
        return 'equivalent' if equiv else 'missed'
    return 'crashed'


def runner_status(classification):
    return 0 if classification in ('caught', 'equivalent') else 1


def streams(pair):
    stream, text = pair
    return (text, '') if stream == 'out' else ('', text)


def check(name, site, params, rc, out, err, expect, equiv=False, **call):
    """expect: a classification, or 'not caught'.  The runner's status follows the classification."""
    got = classify(site, params, rc, out, err, equiv, **call)
    ok = (got != 'caught') if expect == 'not caught' else (got == expect)
    count('fixture cases')
    if not ok:
        fail('%s [%s %s rc=%s]: expected %s, classified %s' % (name, site, params, rc, expect, got))
        return
    if expect in ('caught', 'equivalent'):
        count('runner exit 0 cases')
    else:
        count('runner exit 1 cases')
    if runner_status(got) != (0 if expect in ('caught', 'equivalent') else 1):
        fail('%s: runner status disagrees with its classification' % name)


def lane_fixtures():
    for spec in mf.L:
        site, params = spec['site'], spec['params']
        tag = '%s%s' % (site, params or '')
        pout, perr = streams(spec['pos'])
        check(tag + ' positive exit 1', site, params, 1, pout, perr, 'caught')
        for rc in STATUSES:
            check(tag + ' positive exit %d' % rc, site, params, rc, pout, perr, 'not caught')
        check(tag + ' missing record', site, params, 1, '', '', 'not caught')
        check(tag + ' missing record, exit 0', site, params, 0, '', '', 'not caught')
        if spec['zero']:
            zout, zerr = streams(spec['zero'])
            check(tag + ' zero count exit 1', site, params, 1, zout, zerr, 'not caught')
        if spec['wrong']:
            wout, werr = streams(spec['wrong'])
            check(tag + ' wrong lane', site, params, 1, wout, werr, 'not caught')
        for fatal in FATAL_LINES:
            check(tag + ' fatal alone: ' + fatal[:24], site, params, 1, fatal, '', 'not caught')
            check(tag + ' fatal alone (stderr): ' + fatal[:24], site, params, 1, '', fatal, 'not caught')
            # a valid record does not rescue a run that also reports a fatal diagnostic, in either stream
            check(tag + ' fatal in stdout beside the positive', site, params, 1, pout + '\n' + fatal, perr, 'not caught')
            check(tag + ' fatal in stderr beside the positive', site, params, 1, pout, perr + '\n' + fatal, 'not caught')
            check(tag + ' fatal first, positive after', site, params, 1, fatal + '\n' + pout, perr, 'not caught')
        if spec['clean']:
            cout, cerr = streams(spec['clean'])
            check(tag + ' clean equivalent', site, params, 0, cout, cerr, 'equivalent', equiv=True)
            check(tag + ' clean, not declared equivalent', site, params, 0, cout, cerr, 'missed')
            check(tag + ' clean but exit 1', site, params, 1, cout, cerr, 'not caught', equiv=True)
            for rc in (2, 124, -11):
                check(tag + ' clean but exit %d' % rc, site, params, rc, cout, cerr, 'crashed', equiv=True)
            for fatal in FATAL_LINES:
                check(tag + ' dirty equivalent: ' + fatal[:24], site, params, 0, cout + '\n' + fatal, cerr, 'crashed', equiv=True)
                check(tag + ' dirty equivalent (stderr): ' + fatal[:24], site, params, 0, cout, cerr + '\n' + fatal, 'crashed', equiv=True)
            check(tag + ' equivalent with no completion record', site, params, 0, '', '', 'crashed', equiv=True)
        if site in ('host_rt', 'sim1r', 'simsui'):
            check(tag + ' standalone timeout beside the positive', site, params, 1, pout, perr + '\nOURS:\ntimeout\n', 'crashed')


def special_fixtures():
    for s in mf.SPECIAL if hasattr(mf, 'SPECIAL') else mf.S:
        check(s['name'], s['site'], s['params'], s['rc'], s['out'], s['err'], s['expect'], s['equiv'], **s['call'])


def function_fixtures():
    """The predicates that are functions, not lanes."""
    unload = 'MP_DIALOG help comparison: 1 differing cases; modules deinitialized and unloaded'

    def eq(name, got, want):
        count('function cases')
        if got != want:
            fail('%s: expected %r, got %r' % (name, want, got))

    grp = 'MP_DIALOG 0x110a DIFFER cycle=0 case=2 groups timing=0 initial=0 child_controls=0 transitions=0 validation=1 callbacks=0 browser_dispatch=0 lifetime=0 host_update=0'
    eq('mpdialog group flow case', bv.mpdialog_group(1, grp + '\n' + unload, 'validation', 2, True), True)
    eq('mpdialog group wrong flow case', bv.mpdialog_group(1, grp, 'validation', 3), False)
    eq('mpdialog group other group', bv.mpdialog_group(1, grp, 'callbacks', 2), False)
    eq('mpdialog group exit 2', bv.mpdialog_group(2, grp, 'validation', 2), False)
    eq('mpdialog group fault beside', bv.mpdialog_group(1, grp + '\nMP_DIALOG UI FAULT side=1 case=2 code=c0000005 pc=0x1', 'validation', 2), False)
    eq('mpdialog group needs unload when asked', bv.mpdialog_group(1, grp, 'validation', 2, True), False)
    ui = 'MP_DIALOG UI DIFFER cycle=0 case=3\n groups create_checkpoint=0 controls=1 checks=0 buttons=0'
    eq('mpdialog UI two-line record', bv.mpdialog_group(1, ui, 'controls'), True)
    eq('mpdialog UI group not set', bv.mpdialog_group(1, ui, 'checks'), False)
    eq('mpdialog UI incidental DIFFER text', bv.mpdialog_group(1, 'a line with DIFFER and controls=1', 'controls'), False)
    render = ('MP_DIALOG RENDER DIFFER cycle=0 page=2 retail=640x480 hash=0a1b painted=3 replacement=640x480 hash=0a1c painted=3\n'
              'MP_DIALOG RENDER MUTATION DIFFER cycle=0 groups rendering=1\n' + unload)
    eq('mpdialog render', bv.mpdialog_render(1, render), True)
    eq('mpdialog render no group line', bv.mpdialog_render(1, render.replace('MP_DIALOG RENDER MUTATION DIFFER cycle=0 groups rendering=1\n', '')), False)
    eq('mpdialog render no unload', bv.mpdialog_render(1, render.replace(unload, '')), False)
    eq('mpdialog render exit 0', bv.mpdialog_render(0, render), False)
    help_line = 'MP_DIALOG HELP DIFFER page=1 case=2 retail calls=1 hwnd=0 cmd=1 result=0 words=0 valid=1 file=fs98.hlp replacement calls=0 hwnd=0 cmd=0 result=0 words=0 valid=0 file=x'
    eq('mpdialog help', bv.mpdialog_help(1, help_line + '\n' + unload), True)
    eq('mpdialog help fault', bv.mpdialog_help(1, help_line + '\n' + unload + '\nMP_DIALOG UI FAULT side=0 case=1 code=0 pc=0x0'), False)
    eq('mpdialog help repeat record is not a help difference', bv.mpdialog_help(1, 'MP_DIALOG RENDER REPEAT DIFFER x\n' + unload), False)
    clean = 'MP_DIALOG construction comparison: 0 differing classes; modules deinitialized and unloaded'
    eq('mpdialog clean', bv.mpdialog_clean(0, clean, r'MP_DIALOG construction comparison: 0 differing classes.*'), True)
    eq('mpdialog clean exit 1', bv.mpdialog_clean(1, clean, None), False)
    eq('mpdialog clean wrong record', bv.mpdialog_clean(0, clean, r'MP_DIALOG help comparison: .*'), False)
    # CONTROLS: a failed build that leaves a DLL is not a built mutant, and the harness is skipped
    eq('built: success with the DLL', bv.built(0, True), True)
    eq('built: failed build leaves a DLL', bv.built(1, True), False)
    eq('built: success without a DLL', bv.built(0, False), False)
    # SIM1R: misses propagate through the process status
    eq('runner exit all caught', bv.runner_exit(3, 3), 0)
    eq('runner exit one miss', bv.runner_exit(0, 1), 1)
    eq('runner exit completed suite with misses', bv.runner_exit(2, 3), 1)
    # the one-mutant suite with a standalone side-log timeout: zero catches, status 1
    for site in ('host_rt', 'sim1r'):
        transcript = mf.RVA_OP + '\nbyte offset=4 retail=00 ours=01\nRETAIL:\nok\nOURS:\ntimeout\n'
        caught = int(bv.lane(site).caught(1, '', transcript))
        eq('%s one-mutant suite with a timeout: catches' % site, caught, 0)
        eq('%s one-mutant suite with a timeout: exit status' % site, bv.runner_exit(caught, 1), 1)


# --- 2b. the runners' own decision paths, driven with mocked subprocess results -----------------------------------------------------
def runner_paths():
    """Production code, not the manifest: SIM1R's exit status, CONTROLS' build gate and equivalence accounting, PANELS' unit
    timeout -> module fallback, G3D's portable and surface summaries.  Nothing is launched: subprocess.run is replaced."""
    import contextlib
    import io
    import runpy
    import shutil
    from unittest import mock
    CP = subprocess.CompletedProcess

    def eq(name, got, want):
        count('runner path cases')
        if got != want:
            fail('%s: expected %r, got %r' % (name, want, got))

    here = os.getcwd()
    old_argv = sys.argv
    try:
        # SIM1R: the process status of main() through the real `sys.exit(main())`
        import sim1r_breaks
        suite, entry = next((su, e) for su, es in sim1r_breaks.BREAKS.items() for e in es if len(e) <= 4)
        rare = next(e for e in sim1r_breaks.BREAKS[suite] if len(e) == 4 and e[3] > 400 and e is not entry)     # its own argument list
        CLEAN_OUT = 'SIM1: 400 scenarios, 12 operations, 800 comparisons, 0 differ; seed=51e1 snapshots=3 faults=1 timeouts=0\n'
        base = RVA_TEXT = mf.RVA_OP + '\nbyte data+4 retail=00 ours=01 initial=00\nRETAIL:\nok\nOURS:\n'
        for label, err, want in (('valid mismatch', base + 'ok\n', 0), ('timeout in OURS', base + 'timeout\n', 1),
                                 ('fault beside a mismatch', mf.HOST_FAULT + '\n' + base, 1),
                                 ('unbroken differs', base + 'ok\n', (True, 1)),
                                 ('second unbroken differs', base + 'ok\n', (True, 2))):
            with tempfile.TemporaryDirectory() as tmp:
                (Path(tmp) / 'src/sim1').mkdir(parents=True)
                (Path(tmp) / 'src/sim1' / suite).write_text(entry[1] + rare[1])
                os.chdir(tmp)
                worker = type('W', (), {'root': tmp, 'env': {}, 'rec': {}})()

                def go(tool, entries, one, **kw):
                    return [one(item, worker)[0] for item in entries]

                runs = []

                def fake(cmd, **kw):            # the first harness run is the runner's unbroken one
                    if cmd[0] != 'wine':
                        return CP(cmd, 0, '', '')
                    runs.append(cmd)
                    return CP(cmd, 0, CLEAN_OUT, '') if len(runs) == 1 and label != 'unbroken differs' else CP(cmd, 1, '', err)
                sys.argv = ['sim1r_breaks.py', suite]
                with mock.patch.object(sim1r_breaks.break_pool, 'go', go), mock.patch('subprocess.run', fake), \
                        mock.patch.dict(os.environ, {'ONLY': ','.join([entry[0]] + [rare[0]] * label.startswith('second'))}), contextlib.redirect_stdout(io.StringIO()):
                    try:
                        runpy.run_path(str(TOOLS / 'sim1r_breaks.py'), run_name='__main__')
                        status = 'returned'
                    except SystemExit as stop:
                        status = stop.code
                if 'unbroken' in label:             # the runner stops there: a message, and no row is run
                    lists = [['400']] if want[1] == 1 else [[str(rare[3])], ['400']]     # each argument list once, as strings sort
                    status = (isinstance(status, str) and status.startswith('unbroken, ') and [r[2:] for r in runs] == lists, len(runs))
                eq('SIM1R sys.exit status, %s' % label, status, want)
                os.chdir(here)

        # CONTROLS: a failed build that leaves a DLL skips the harness; equivalence needs a clean complete run
        tree = ast.parse((TOOLS / 'controls_breaks.py').read_text())
        tables = {t.id: ast.literal_eval(n.value) for n in tree.body if isinstance(n, ast.Assign) for t in n.targets
                  if isinstance(t, ast.Name) and t.id in ('BREAKS', 'INPUT_BREAKS')}
        catch = next(b for b in tables['BREAKS'] if len(b) == 3)
        equivalent = next(b for b in tables['BREAKS'] if len(b) > 3)
        scenarios = (('failed build leaves a DLL', catch, 1, 1, '', 1, False),
                     ('caught', catch, 0, 1, 'controlsdiff: 2000 scenarios, 3 differ', 0, True),
                     ('crash is a miss', catch, 0, -11, 'controlsdiff: 2000 scenarios, 3 differ', 1, True),
                     ('clean equivalent', equivalent, 0, 0, 'controlsdiff: 2000 scenarios, 0 differ', 0, True),
                     ('equivalent with fatal output', equivalent, 0, 0, 'controlsdiff: 2000 scenarios, 0 differ\nFAULT scenario=1 op=1 (x) side=1 code=0', 1, True),
                     ('equivalent with no completion', equivalent, 0, 0, '', 1, True),
                     ('equivalent after a crash', equivalent, 0, -11, 'controlsdiff: 2000 scenarios, 0 differ', 1, True))
        for label, case, build_rc, run_rc, out, want, harness in scenarios:
            with tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                (root / 'bin/difftest').mkdir(parents=True)
                (root / 'bin/difftest/controlsdiff.exe').write_text('')
                (root / 'src/controls').mkdir(parents=True)
                (root / 'src/controls/controls.c').write_text(case[1] if case in tables['BREAKS'] else '')
                (root / 'src/controls/controls_input.c').write_text('')
                os.chdir(tmp)
                launched = []

                def fake(cmd, **kw):
                    if cmd[0] == 'wine':
                        launched.append(cmd)
                        return CP(cmd, run_rc, out, '')
                    if cmd[:2] == ['tools/ofs', 'controls-break-build']:
                        (root / 'bin/difftest/CONTROLS_ours.dll').write_text('x')       # present even after a failure
                        return CP(cmd, build_rc, '', 'build error')
                    return CP(cmd, 0, '', '')
                sys.argv = ['controls_breaks.py', '100', case[0]]
                with mock.patch('subprocess.run', fake), contextlib.redirect_stdout(io.StringIO()):
                    try:
                        runpy.run_path(str(TOOLS / 'controls_breaks.py'), run_name='__main__')
                        status = 'returned'
                    except SystemExit as stop:
                        status = stop.code
                eq('CONTROLS %s: exit status' % label, status, want)
                eq('CONTROLS %s: harness launched' % label, bool(launched), harness)
                os.chdir(here)

        # PANELS: a unit-mode timeout leaves the module mode its own catch
        import panels_breaks as pb
        unit = sorted(pb.UNIT_FUNCS)[0]
        n = pb.N
        module_lines = '%d scenarios, 3 differ: 7 12 19\nlane module: selected %d, executed %d, compared %d, skipped 0' % (n, n, n, n)
        wanted = {'module-positive': ('caught', module_lines, 1, ''), 'module-fatal': ('CRASHED', module_lines + '\nFAULT scenario=1 op=1 (x) side=1 code=0', 1, ''),
                  'module-no-lane-line': ('CRASHED', '%d scenarios, 3 differ: 7 12 19' % n, 1, ''),
                  'module-clean': ('CRASHED', '', 0, '')}      # the unit timeout is remembered as a crash
        for label, (verdict, out, rc, err) in wanted.items():
            with tempfile.TemporaryDirectory() as tmp:
                os.chdir(tmp)
                (Path(tmp) / 'bin/difftest').mkdir(parents=True)
                for f in ('panelsdiff.exe', 'PANELS_retail.dll'):
                    (Path(tmp) / 'bin/difftest' / f).write_text('')

                def fake(cmd, **kw):
                    if cmd[0] == 'tools/ofs':
                        target = next(a.split('=', 1)[1] for a in cmd if a.startswith('PANELS_OUT='))
                        Path(target).write_text('x')
                        return CP(cmd, 0, '', '')
                    if 'unit' in cmd:
                        raise subprocess.TimeoutExpired(cmd, 900)
                    return CP(cmd, rc, out, err)
                with mock.patch.object(pb, 'run', fake):
                    got = pb.attempt(('m', 0, 'x', unit), 0, ['a'])
                eq('PANELS unit timeout then %s' % label, got[1], verdict)
                os.chdir(here)

        # G3D: the portable parser and the surface summary, with the shared fatal veto
        import g3d_breaks as g3
        g3.PORTABLE_DIR = '/nonexistent'
        for label, rc, out, want in (('positive', 1, 'g3ddiff: 200 scenarios, 3 differ\n', True),
                                     ('fatal beside a positive', 1, 'g3ddiff: 200 scenarios, 3 differ\nFAULT scenario=1 op=1 (x) side=1 code=0\n', None),
                                     ('clean', 0, 'g3ddiff: 200 scenarios, 0 differ\n', False),
                                     ('exit 4', 4, 'g3ddiff: 200 scenarios, 3 differ\n', None)):
            with mock.patch('subprocess.run', lambda cmd, **kw: CP(cmd, rc, out, '')):
                eq('G3D portable run, %s' % label, g3.portable_run()[0], want)
        with mock.patch('subprocess.run', lambda cmd, **kw: (_ for _ in ()).throw(subprocess.TimeoutExpired(cmd, 1))):
            eq('G3D portable run, timeout', g3.portable_run()[0], None)
        inventory = {c: n for c, n in g3.SURFACE_VARIANTS.items()}
        rows = ['G3D surface %s variant %d %s: events 1 writes 1 closes 1 pc 1 marker 0000000a %s' % (c, v, side, 'DIFF' if (c, v, side) == (next(iter(inventory)), 0, 'ours') else 'PASS')
                for c, n in inventory.items() for v in range(n) for side in ('retail', 'ours')]
        text = '\n'.join(rows + ['G3D surface directed: %d cases, 1 differ, 0 faults' % len(inventory)])
        eq('G3D surface summary', g3.surface_lane(text, observed=True), (True, False))
        eq('G3D surface retail DIFF', g3.surface_lane(text.replace('retail: events 1 writes 1 closes 1 pc 1 marker 0000000a PASS', 'retail: events 1 writes 1 closes 1 pc 1 marker 0000000a DIFF', 1), observed=True)[0], False)
        eq('G3D surface fault line', g3.surface_lane(text + '\nG3D surface x variant 0 ours fault or guard', observed=True)[1], True)
        eq('G3D surface wrong difference count', g3.surface_lane(text.replace('1 differ', '2 differ'), observed=True)[0], False)
    finally:
        os.chdir(here)
        sys.argv = old_argv


def g3d_live_paths():
    """Exercise the private orchestration with Wine and builds mocked."""
    import contextlib
    import io
    from unittest import mock
    import break_pool
    import g3d_breaks as g3
    import private_workers as private

    fixture_rows = [f'G3D line {case} variant {variant} {side}: events 1 draws 0 pc 1 marker 00000001 PASS'
                    for case, variants in g3.LINE_VARIANTS.items() for variant in range(variants)
                    for side in ('retail', 'ours')]
    fixture_summary = 'g3ddiff line focus all: 0 differ'
    fixture_footer = f'G3D line directed: {len(g3.LINE_VARIANTS)} cases, 0 differ, 0 faults'
    fixture = '\n'.join([*fixture_rows, fixture_footer, fixture_summary]) + '\n'
    surface_inventory = {case: count for case, count in g3.SURFACE_VARIANTS.items()
                         if case not in g3.SURFACE_BOUNDED_CASES}
    surface_rows = [f'G3D surface {case} variant {variant} {side}: events 1 writes 1 closes 1 pc 1 marker 00000001 PASS'
                    for case, variants in surface_inventory.items() for variant in range(variants)
                    for side in ('retail', 'ours')]
    surface_footer = f'G3D surface directed: {len(surface_inventory)} cases, 0 differ, 0 faults'
    scored_summary = '\n'.join([*fixture_rows, fixture_footer, *surface_rows, surface_footer,
                                 'g3ddiff: 2000 scenarios, 1 differ']) + '\n'
    fatal = 'FAULT scenario=1 op=1 (x) side=1 code=0\n'
    positive_fixture = (fixture.replace('ours: events 1 draws 0 pc 1 marker 00000001 PASS',
                                        'ours: events 1 draws 0 pc 1 marker 00000001 DIFF', 1)
                        .replace('0 differ', '1 differ'))
    guard = 'G3D st trap guard: failed\n'
    good_row = 'G3D row device-lookup ours: fields DIFF\n'
    scenarios = [
        (False, 'point-cone', False, 1, scored_summary, '', 'caught'),
        (False, 'point-cone', False, 1, scored_summary * 2, '', 'CRASHED (exit 1)'),
        (False, 'point-cone', False, 1, scored_summary, fatal, 'CRASHED (exit 1)'),
        (False, 'point-cone', False, None, scored_summary, '', 'CRASHED (exit 124)'),
        (False, 'row-lookup-lost', False, 1, scored_summary, '', 'MISSED'),
        (False, 'row-lookup-lost', False, 1, scored_summary + good_row, '', 'caught'),
        (False, 'point-cone', False, 0, scored_summary.replace('2000 scenarios, 1 differ', '2000 scenarios, 0 differ'), '', 'MISSED'),
        (False, 'point-cone', True, 0, scored_summary.replace('2000 scenarios, 1 differ', '2000 scenarios, 0 differ'), '', 'equivalent'),
        (True, 'point-cone', False, 0, fixture, '', 'complete'),
        (True, 'point-cone', False, 1, positive_fixture, '', 'complete'),
        (True, 'point-cone', False, 1, positive_fixture.replace(fixture_footer.replace('0 differ', '1 differ'),
                                                            fixture_footer), '', 'incomplete'),
        (True, 'point-cone', False, 0, fixture + fixture_summary + '\n', '', 'incomplete'),
        (True, 'point-cone', False, 0, fixture + fixture_footer + '\n', '', 'incomplete'),
        (True, 'point-cone', False, 0, fixture, guard, 'incomplete'),
        (True, 'point-cone', False, 0, fixture + fatal, '', 'incomplete'),
        (True, 'point-cone', False, 0, fixture.split('\n', 1)[1], '', 'incomplete'),
        (True, 'point-cone', False, 1, fixture, '', 'incomplete'),
        (True, 'point-cone', False, None, fixture, '', 'incomplete'),
    ]

    def banned(*args, **kwargs):
        raise AssertionError('private G3D entered legacy cleanup')

    def setup(worker, _):
        (worker.prefix / 'drive_c').mkdir(parents=True)

    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        tree = base / 'tree'
        staged = tree / 'bin/difftest'
        staged.mkdir(parents=True)
        (staged / 'g3ddiff.exe').touch()
        for i, (matrix, name, equivalent, rc, out, err, want) in enumerate(scenarios):
            evidence = base / str(i)
            evidence.mkdir()
            rec_path = evidence / 'records.json'
            entry = (name, 'old', 'new') + (('declared equivalent',) if equivalent else ())
            def fake_g3d(argv, cwd, **kwargs):
                if argv[0] == 'tools/ofs':
                    (Path(cwd) / 'bin/difftest/G3D_ours.dll').touch()
                    return subprocess.CompletedProcess(argv, 0, '', '')
                if argv[0] != 'wine':
                    raise AssertionError(f'unexpected command: {argv}')
                if rc is None:
                    raise subprocess.TimeoutExpired(argv, 1, out.encode(), err.encode())
                return subprocess.CompletedProcess(argv, rc, out, err)

            def private_run(worker, argv, cwd, path, timeout=None, **kwargs):
                if argv[0] != 'tools/ofs':
                    if argv[:3] != ['setarch', '-R', 'wine']:
                        raise AssertionError(f'unexpected private harness launcher: {argv}')
                    argv = argv[2:]
                try:
                    return fake_g3d(argv, cwd)
                except subprocess.TimeoutExpired as exc:
                    return subprocess.CompletedProcess(argv, 124, exc.stdout.decode(), exc.stderr.decode())

            with mock.patch.dict(os.environ, {'BREAK_POOL_RECORD': str(rec_path),
                                              'P19G_BREAK_EVIDENCE': str(evidence), 'P19G_WINE_LOCK': ''}), \
                    mock.patch.object(private, 'registry', return_value=base / 'registry'), \
                    mock.patch.object(private, 'capacity', return_value=(1, 1, 1)), \
                    mock.patch.object(g3, 'source', 'old', create=True), mock.patch.object(g3, 'N', 2000), \
                    mock.patch.object(g3, '_LINE_MATRIX', matrix), mock.patch.object(subprocess, 'run', fake_g3d), \
                    mock.patch.object(private, 'verify_seed', return_value=base), \
                    mock.patch.object(private.Worker, 'setup', setup), \
                    mock.patch.object(private.Worker, 'run', private_run), \
                    mock.patch.object(private.Worker, 'checked'), \
                    mock.patch.object(break_pool.Worker, 'kill_hang', banned), \
                    mock.patch.object(break_pool, 'cleanup', banned), \
                    mock.patch.object(break_pool, '_reap_stale', banned), \
                    mock.patch.object(break_pool, 'kill', banned), \
                    mock.patch.object(break_pool.slots, 'cleanup', banned), \
                    contextlib.redirect_stdout(io.StringIO()):
                break_pool.go_private([entry], g3.one, 1, tree, ['difftest'], [],
                                      g3.prepare, evidence / 'workers', base)
            rec = json.loads(rec_path.read_text())[0]
            count('G3D live lane cases')
            if rec['verdict'] != want or rec['build_exit'] != 0:
                fail(f'G3D private matrix={matrix} case {i}: expected {want}, got {rec}')


        (tree / 'source.c').write_text('old')
        original_dll = staged / 'G3D_ours.dll'
        for exit_code in (2, 3):
            original_dll.write_bytes(b'original DLL')
            def fail_after_write(*args, **kwargs):
                original_dll.write_bytes(b'interrupted build')
                if exit_code == 3:
                    raise private.Quarantine('mock quarantined worker')
                raise break_pool.SetupFailed('mock build failure')

            sel = g3.break_select.Sel('test', 'NAME', ['chosen'])
            with contextlib.chdir(tree), contextlib.redirect_stderr(io.StringIO()), \
                    mock.patch.object(g3, '_SEL', sel), mock.patch.object(g3, 'ONLY', sel.args), \
                    mock.patch.object(g3, '_PORTABLE', False), mock.patch.object(g3, '_LINE_MATRIX', False), \
                    mock.patch.object(g3, '_JOBS', 1), mock.patch.object(g3, '_BROAD', False), \
                    mock.patch.object(g3, 'entries_for_source', return_value=[('chosen', 'old', 'new')]), \
                    mock.patch.object(break_pool, 'go', fail_after_write), \
                    mock.patch.object(break_pool, 'go_private', fail_after_write), \
                    mock.patch.dict(os.environ, {'G3D_PROBE_SOURCE': 'source.c', 'P19G_WINE_LOCK': '',
                                                 'P19G_BREAK_EVIDENCE': str(base),
                                                 'BREAK_POOL_RECORD': str(base / 'unused.json'),
                                                 'G3D_BREAK_PRIVATE': '1'}):
                status = g3.main()
            count('G3D staged restore cases')
            if status != exit_code or original_dll.read_bytes() != b'original DLL':
                fail(f'G3D private: expected exit {exit_code} and restored staged DLL, got exit {status}')


def g3d_serial_baseline():
    """Compare direct runner behavior and every generated byte against 22b02c3."""
    import contextlib
    import io
    import types
    from unittest import mock

    historical = '22b02c3'
    original = {}
    for name in ('break_pool', 'g3d_breaks'):
        original[name] = subprocess.check_output(['git', 'show', f'{historical}:tools/{name}.py'], cwd=ROOT)
    current = (TOOLS / 'g3d_breaks.py').read_bytes()
    old_pool = types.ModuleType('break_pool')
    old_pool.__file__ = str(TOOLS / 'break_pool.py')
    exec(compile(original['break_pool'], old_pool.__file__, 'exec'), old_pool.__dict__)

    def invoke(program, old, argv, scenario):
        with tempfile.TemporaryDirectory() as tmp, contextlib.chdir(tmp):
            cwd = Path(tmp)
            folder = Path('bin/difftest')
            folder.mkdir(parents=True)
            (folder / 'g3ddiff.exe').write_bytes(b'staged harness')
            probe = Path('source.c')
            probe.write_bytes((ROOT / 'src/g3d/g3d.c').read_bytes())
            staged = folder / 'G3D_ours.dll'
            stdout, stderr = io.StringIO(), io.StringIO()
            env = dict(os.environ, G3D_PROBE_SOURCE=str(probe), P19G_BREAK_EVIDENCE='evidence',
                       BREAK_POOL_RECORD='records.json', P19G_WINE_LOCK='wine.lock')
            for key in ('BREAK_JOBS', 'G3D_BREAK_PRIVATE', 'G3D_BREAK_RESTORE_DLL'):
                env.pop(key, None)
            if scenario == 'lazy-restore':
                env['G3D_BREAK_RESTORE_DLL'] = 'late.dll'
            commands = []

            def stub(args, **kwargs):
                commands.append((args, kwargs.get('cwd'), kwargs.get('timeout')))
                if args[:2] == ['tools/ofs', 'g3d-break-build']:
                    assert not staged.exists()
                    if scenario == 'build-failure':
                        return subprocess.CompletedProcess(args, 1, '', 'cannot compile')
                    staged.write_bytes(b'mutant')
                elif args == ['tools/ofs', 'g3ddiff']:
                    staged.write_bytes(b'rebuilt')
                elif args[0] == 'wine':
                    assert staged.read_bytes() == b'mutant'
                    if scenario == 'timeout':
                        assert kwargs['timeout'] == 900
                        raise subprocess.TimeoutExpired(args, 900, b'partial output', b'partial error')
                    if scenario == 'lazy-restore':
                        Path('late.dll').write_bytes(b'late restore input')
                    if scenario == 'fixture':
                        return subprocess.CompletedProcess(args, 0, 'g3ddiff line focus all: 0 differ\n', '')
                    return subprocess.CompletedProcess(args, 1, 'g3ddiff: 4 scenarios, 1 differ\n',
                                                       'stub stderr\n')
                else:
                    raise AssertionError(args)
                return subprocess.CompletedProcess(args, 0, '', '')

            with contextlib.ExitStack() as stack:
                if old:
                    stack.enter_context(mock.patch.dict(sys.modules, {'break_pool': old_pool}))
                stack.enter_context(mock.patch.object(sys, 'argv', ['g3d_breaks.py', *argv]))
                stack.enter_context(mock.patch.dict(os.environ, env, clear=True))
                stack.enter_context(mock.patch.object(subprocess, 'run', stub))
                stack.enter_context(contextlib.redirect_stdout(stdout))
                stack.enter_context(contextlib.redirect_stderr(stderr))
                namespace = {'__file__': str(TOOLS / 'g3d_breaks.py'), '__name__': 'serial_stub'}
                exec(compile(program, namespace['__file__'], 'exec'), namespace)
                try:
                    result = namespace['main']()
                except SystemExit as exc:
                    result = exc.code
            outputs = {str(path.relative_to(cwd)): path.read_bytes() for path in cwd.rglob('*') if path.is_file()}
            if scenario == 'timeout':
                assert b'hung past 900 s' == outputs['evidence/fields/point-cone.log']
            return result, stdout.getvalue(), stderr.getvalue(), commands, outputs

    for scenario in ('no-staged-dll', 'lazy-restore', 'timeout', 'build-failure', 'fixture'):
        args = [*(['--line-matrix'] if scenario == 'fixture' else []), '4', 'point-cone']
        expected = invoke(original['g3d_breaks'], True, args, scenario)
        if expected[0] == 2 or not expected[3]:
            fail(f'G3D baseline did not run {scenario}: {expected[:4]!r}')
        for flags in ([], ['--jobs', '1']):
            actual = invoke(current, False, flags + args, scenario)
            count('G3D serial byte comparisons')
            if actual != expected:
                for label, before, after in zip(('exit', 'stdout', 'stderr', 'commands', 'files'), expected, actual):
                    if before != after:
                        fail(f'G3D serial {scenario}, {flags}, {label}: {before!r} != {after!r}')


# --- 3. tables against their harness sources -----------------------------------------------------------------------------------
def consistency():
    def eq(name, got, want):
        count('consistency checks')
        if got != want:
            fail('%s: %s != %s' % (name, sorted(got) if hasattr(got, '__iter__') else got,
                                    sorted(want) if hasattr(want, '__iter__') else want))

    inc = ROOT / 'tools/difftest/hg2d_software_contract_suite.inc'
    if inc.exists():
        found = dict((m.group(2), m.group(1)) for m in re.finditer(r'\{"(\w+)", "([\w-]+)", software_\w+, \d', inc.read_text()))
        eq('HG2D software vectors vs hg2d_software_contract_suite.inc', {k: v for k, v in bv.HG2D_VECTORS.items()}, found)
    palette = ROOT / 'tools/difftest/hg2d_palette_suite.inc'
    if palette.exists():
        found = set(re.findall(r'active_suite = "([^"]+)"', palette.read_text()))
        eq('HG2D colour names vs hg2d_palette_suite.inc', set(bv.HG2D_COLOUR), found)
    # each credited exit-1 native label exists in a harness, as an exit s_side?1:2 check
    for prefix, labels in bv.NATIVE_CANDIDATE.items():
        harness = {p: p.read_text() for p in (ROOT / 'tools/difftest').glob('world*uidiff.c')}
        for label in labels:
            count('native label checks')
            found = [(p, t) for p, t in harness.items() if '%s UI DIFFER %s' % (prefix, label) in t]
            if not found:
                fail('%s UI DIFFER %s is not printed by any native harness' % (prefix, label))
                continue
            sources, text = found[0]
            pos = text.find('%s UI DIFFER %s' % (prefix, label))
            tail = text[pos:pos + 600]
            m = re.search(r'(return\s+[^;]*;|exit\([^)]*\)\s*;)', tail)
            if not m or 's_side?1:2' not in m.group(1):
                fail('%s UI DIFFER %s does not end in s_side?1:2 (%s)' % (prefix, label, m.group(1) if m else None))


# --- 4. replay ----------------------------------------------------------------------------------------------------------------
def replay(directory):
    triples = []
    for status in Path(directory).rglob('*.status'):
        base = status.with_suffix('')
        log, err = base.with_suffix('.log'), base.with_suffix('.err')
        if log.exists() and err.exists() and 'cleanup5' not in status.parts:
            triples.append((status, log, err))
    summary = {}
    lane = bv.lane('g3d')
    old = re.compile(r'g3ddiff: \d+ scenarios, [1-9]\d* differ')
    changed = []
    for status, log, err in triples:
        try:
            rc = int(status.read_text().split()[0])
            out, errors = log.read_text(errors='replace'), err.read_text(errors='replace')
        except (ValueError, IndexError, OSError):
            continue
        now = 'caught' if lane.caught(rc, out, errors) else 'clean' if lane.clean(rc, out, errors) else 'other'
        was = 'caught' if rc == 1 and any(old.fullmatch(l) for l in out.splitlines()) else 'other'
        summary[now] = summary.get(now, 0) + 1
        if (now == 'caught') != (was == 'caught'):
            changed.append((str(status), was, now))
        count('replayed invocations')
    return len(triples), summary, changed


# --- 5. preservation -------------------------------------------------------------------------------------------------------------
# verdict data the live decision replaced: mdl_crash_breaks.MARKERS is now break_verdict's mdl_crash whitelist
RETIRED = {'tools/mdl_crash_breaks.py': ('MARKERS',),
           'tools/controls_breaks.py': ('PINNED_VARIANTS',)}       # Story 1.9h2b2: every chain-edx variant is compared
# module-level names Cleanup 5b added on purpose: the ids a runner was asked to run (an empty list is all)
ADDED = {'tools/mpdialog_ui_breaks.py': ('SELECTED',)}
# Story 1.9j5b1: the --registers rows of panels_breaks.py
ADDED['tools/panels_breaks.py'] = ('REGISTERS', 'REGISTER_N', 'REGISTER_ROWS', '_HELD', '_NULL')
# Cleanup 5c, tools/cmake_verify.py: the new form and status tables, the retired break_counts() and the verdict functions it rewrote
ADDED['tools/cmake_verify.py'] = ('WANT_FORMS', 'TARGET_FORM', 'SCRIPT_FORM', 'CASE_RX', 'FORMS', 'STATUS_REASON', 'BREAK_VERSION', '_L', '_W', '_P', '_PN')
# Cleanup 6a, tools/check_data_image.py (a data-image checker, not a break verdict): its new owner, fold and tail tables
ADDED['tools/check_data_image.py'] = ('EXCEPTION', 'WINDOW_OWNERS', 'GAUGE_LAYOUT', 'SWITCH_WINDOWS', 'NO_WINDOW_GAUGES', 'FOLD_ROWS', 'ADV_ADD',
                                      'HEXFLOAT', 'FOLD_SOURCES', 'HG2D_TAILS', 'TAILS_ROWS')
RETIRED_FUNCTIONS = {'tools/cmake_verify.py': ('break_counts',),
                     'tools/g3d_breaks.py': ('run_line_matrix',)}
CHANGED_FUNCTIONS = {'tools/cmake_verify.py': ('need', 'break_verdict', 'is_break', 'execute')}
# Story 1.9g2i, tools/g3d_breaks.py: the new line-lane tables, the runner functions that wire them in, and the
# reviewed facet-gate-word re-pin (field 4 -> field 7, address-free) as the only changed SURFACE_WITNESSES entry
ADDED['tools/g3d_breaks.py'] = ('LINE_NEW', 'LINE_PENDING', 'LINE_BROAD', 'LINE_BROAD_PENDING', 'LINE_VARIANTS',
                                'LINE_PART2_CASES', 'LINE_FIELDS', 'LINE_EVENTS')
CHANGED_FUNCTIONS['tools/g3d_breaks.py'] = ('add', 'entries_for_source', 'main', 'one', 'surface_edit', 'surface_entries')
# Story 1.9g2j adds transform cases and reanchors unchanged inherited edits.
# No inherited witness entry changes in this slice.
ADDED['tools/g3d_breaks.py'] += ('TRANSFORM_MUTATIONS', 'TRANSFORM_BROAD', 'TRANSFORM_VARIANTS',
                                 'TRANSFORM_FIELDS', 'TRANSFORM_COLLATERAL', 'MAIN_PREREQ')
# dict tables whose named entries may change; every other entry, and the table's other keys, are still compared
# Story 1.9g2k adds the mesh reader/compiler mutations and the runner function wiring them in.
ADDED['tools/g3d_breaks.py'] += ('MESH_MUTATIONS', 'MESH_WITNESSES', 'MESH_INVENTORY', 'MESH_NEXT_LENGTHS', 'MESH_NEXT_RETAIL', 'LENGTH_WITNESSES', '_rows')
CHANGED_FUNCTIONS['tools/g3d_breaks.py'] += ('scored_verdict',)
# Story 1.9g2l: the interpreter/variable/predicate lane (program: directed fixtures), its frozen witnesses, the 14 new
# scored controls and the 38 re-anchored rows; classify_case and harness_spec gain the --program-matrix lane.
ADDED['tools/g3d_breaks.py'] += ('PROGRAM_TYPED', 'PROGRAM_CANDIDATE_EDITS', 'PROGRAM_BASELINE_EDITS', 'PROGRAM_NEW',
                                 'PROGRAM_DIRECTED', 'PROGRAM_INVENTORY', 'PROGRAM_WITNESSES', 'PROGRAM_NAMED',
                                 'PROGRAM_PIN', 'PROGRAM_CASE', 'PROGRAM_SUMMARY', '_PROGRAM_MATRIX', 'PROGRAM_RETAIL_EDGES',
                                 'PROGRAM_CROSS', 'PROGRAM_LAYOUT', 'PROGRAM_EDGE', 'PROGRAM_FOCUS')
CHANGED_FUNCTIONS['tools/g3d_breaks.py'] += ('classify_case', 'harness_spec', 'mesh_entries', 'mesh_baseline_entries')
# Story 1.9g2n: the geographic-position rows (D scored in the walk, L in the companion lane); no inherited verdict changed
ADDED['tools/g3d_breaks.py'] += ('POSITION_TYPED', '_POSITION_SHARED', 'POSITION_CANDIDATE_EDITS', 'POSITION_BASELINE_EDITS',
                                 'POSITION_ROWS', 'POSITION_UNSCORED')
# Story 1.9g2o: the object placement and visibility rows (D in the walk, L in the companion lane; three mirror rows are
# candidate-only); no inherited verdict changed.
ADDED['tools/g3d_breaks.py'] += ('G2O_TYPED', '_G2O_SHARED', 'G2O_CANDIDATE_EDITS', 'G2O_BASELINE_EDITS', 'G2O_ROWS',
                                 'G2O_UNSCORED')
CHANGED_FUNCTIONS['tools/g3d_breaks.py'] += ('position_entries',)
# Story 1.9g2p: the turned-call and shadow rows, both forms each; no inherited verdict changed.
ADDED['tools/g3d_breaks.py'] += ('G2P_TYPED', '_G2P_SHARED', 'G2P_CANDIDATE_EDITS', 'G2P_BASELINE_EDITS', 'G2P_ROWS')
# Story 1.9g2q1: the strip and light rows, both forms each, all in the companion lane; no inherited verdict changed.
ADDED['tools/g3d_breaks.py'] += ('G2Q1_TYPED', '_G2Q1_SHARED', '_STRIP_ENDS', 'G2Q1_CANDIDATE_EDITS', 'G2Q1_BASELINE_EDITS', 'G2Q1_ROWS')
CHANGED_FUNCTIONS['tools/g3d_breaks.py'] += ('transform_entries',)  # where rotate32-hoist-row finds the transform's body, no verdict effect
# Story 1.9g2q2: the building rows in the companion lane, both forms but for bld-template-edi (the baseline has that fault), and
# entries_for_source re-anchoring BREAKS' 17 bld- rows on the typed code; no inherited verdict changed.
ADDED['tools/g3d_breaks.py'] += ('G2Q2_TYPED', '_G2Q2_SHARED', 'G2Q2_CANDIDATE_EDITS', 'G2Q2_BASELINE_EDITS', 'G2Q2_ROWS')
# Story 1.9g2r1: the walk, grid and tile rows in the companion lane, both forms, and entries_for_source re-anchoring 13 inherited
# tile rows on the typed code; no inherited verdict changed.
ADDED['tools/g3d_breaks.py'] += ('G2R1_TYPED', 'G2R1_CANDIDATE_EDITS', 'G2R1_BASELINE_EDITS', 'G2R1_ROWS', 'G2R1_INHERITED_EDITS')
# Story 1.9g2r2: the ground tile opcode's rows in the companion lane, both forms, and 8 inherited tile rows re-anchored the same
# way; no inherited verdict changed.
ADDED['tools/g3d_breaks.py'] += ('G2R2_TYPED', '_CONTEXT', 'G2R2_CANDIDATE_EDITS', 'G2R2_BASELINE_EDITS', 'G2R2_ROWS',
                                 'G2R2_INHERITED_EDITS')
CHANGED_ENTRIES = {'tools/g3d_breaks.py': {'SURFACE_WITNESSES': ('facet-gate-word',)},
                   # Story 1.9h2b2: callback-edx-result without CONTROLS_EDX=1, and the new axis-reset-edx row's witness
                   'tools/controls_breaks.py': {'WITNESS': ('callback-edx-result', 'axis-reset-edx')},
                   'tools/check_break_verdicts.py': {'RETIRED': ('tools/controls_breaks.py',)},
                   # Story 1.9j1: ftoldiff's lane; 1.9j2: FE's and CHAIN's; 1.9j4: regslots.h's; 1.9j5a1: slewdiff's; Story 2.2: mfcdiff's
                   'tools/break_verdict.py': {'STATIC': ('ftol', 'fe', 'chain', 'fegrid', 'regs', 'mfc', 'slew', 'demo', 'booster')}}
# Story 1.10c1: the rows re-aimed from the private divide helpers onto their divide.h calls, as {elements that may change: {name:
# (pin of the base's, pin of the approved)}}. Every other element (name, order, reason, scenario count) and every other row is
# still compared; a row whose text matches neither pin is refused (reaimed_control). follow-repair's file moved with its helper.
REAIMED = {
    'tools/analysis_breaks.py': {
        # Story 1.9j5a1: the anchors follow the register adapters' arguments
        (1, 3): {
            'get-bound': ('aa8f5b57e5c3b6c3', '779cc9d7c9a25792'),
            'get-offset': ('5d61b3e4f571d137', 'a9a4794c6cec4ea6'),
            'extents-twice': ('a70fd285cb012f8d', '869d47e33ef7c24d'),
        },
        # Story 1.9j5a1: the register compare catches owrite-mode, so its reason for equivalence is gone
        (1, 4): {'owrite-mode': ('a1dd98ac03b73951', 'e2f463dd5593f0b9')},
    },
    'tools/reality_breaks.py': {
        # Story 1.9j5a1: the anchors follow the register adapters' arguments
        (1, 3): {
            'crack-shadow': ('d4eaead25dbac172', '15ceebe4d63fcd26'),
        },
    },
    'tools/sim1r_breaks.py': {
        (1, 3): {
            'scale-divisor': ('84440a5e081345af', 'e5122a0d88032df7'),
            'gs-shift': ('514188d53ab35395', '8d224ffc0ccd1175'),
            'air-fixed': ('cc283aa629f888de', '976cb59230cb06e4'),
            'jet-idiv': ('c21e7964af52ff53', 'e1520373b15a8783'),
            'jets-signed': ('9ced97cbe8bd9c23', '6d99060912ef667a'),
            'pist-torque': ('ff04bfdd651eec1e', '1a74f9ca4fc16cb9'),
        },
    },
    'tools/main_breaks.py': {
        (2, 4): {
            # Story 1.9j5a1: the season is a direct call of nav_season, not through MAIN +0x74
            'season-call': ('0e428c175d152e4f', '3f797e5f608e57c7'),
            'hm-mod': ('31762fdc2b70a5cd', '9646ad2cdc090fef'),
            'div-repair': ('b5b2685baf2f3e2b', 'ffcb83305ad810f7'),
            'idiv-sat': ('cda98edde9915337', 'a6aa29a55059de09'),
            'idiv-neg': ('0d6bffb71eda11d2', 'c7b9d0e13f2efbcd'),
            '9d57-shift': ('d1a749b8d2188b92', '60ad7ebed95b3890'),
            '9d57-sat': ('53fe7e8043d1ef25', '58bca991237c7a63'),
            '9d57-sat-sign': ('60d20848065babd1', '23797cae413c8c9a'),
            '9f39-third': ('af6ab93503bca547', 'c6086fa6a5f6bdbc'),
            'curve-repair': ('93600f13eaf4d137', '1c7c35f0da1be7a9'),
            'curve-zero': ('6ced6f4b48dcb992', '5a84819ae22f80a8'),
            'scatter-div': ('127b48e9c2df0d25', '37adba8e56f59a7e'),
            'follow-div': ('3a3269b27755aea2', 'f3e6292c2a549f22'),
        },
        (1, 4): {
            'follow-repair': ('9698693766dd190d', '5dc167970bb260a3'),
        },
    },
    'tools/hg2d_breaks.py': {
        (1, 3): {
            'depth divide saturation': ('dbcc3189f8b61635', '58f76bef333f46ca'),
            'depth zero divide': ('8e220dd26bba2c7e', '71352453b4aacf38'),
            'distance zero divide': ('7d138b01ae8512c6', '6a5dc8634174d941'),
            'projection signed depth': ('4f147bce86ee384e', 'faadb3ac27d6a5a2'),
            'projection zero repair sign': ('636f2bd4dd99a0e9', '5982ea3a4f02eb67'),
            'projection minimum quotient': ('195146d048f6483c', '99fdbb8af32c2c3a'),
            'projection positive saturation': ('5f8e1de3a66b459b', '1491f99fd5680d17'),
            'textured projection remainder': ('f4e46c422cb9ee24', 'dec71f107c778bf2'),
            'textured repaired remainder': ('726014d46697f181', '8438a5dbdd1a05ed'),
            'matrix signed quotient': ('22c63382287cb507', '75ba53d876319cd4'),
            'matrix repaired sign': ('d99d6bce3703c0c9', '2dc8dd7f02f9f924'),
            'projective signed denominator': ('d3d6fe917323f1af', '583e1be03b499a2a'),
            'projective valid minimum quotient': ('195146d048f6483c', 'cfc76d77f453c667'),
            'projective repaired sign': ('715129f9ad45ee4d', 'b3db7bb5d6c7546d'),
            'resource haze divisor': ('8e3b46b4ca652a63', 'e8d32a61a6d82d6d'),
            'affine low dividend shift': ('b0005b6229ad6276', '9cf14c1938a32174'),
            'affine signed high dividend': ('c7d9df0ca93784bd', 'ab08419a0fd748cf'),
            'affine quotient doubling': ('2829a498714e57b5', '997bfe6f4deeaa1b'),
            'blit zero divisor': ('7ba676e31d7c5605', '08b3c0feb4c687e6'),
        },
    },
}
# The rows hg2d_breaks.py builds from re-aimed ones (its perspective loop), pinned the same way on the table as built
REAIMED_GENERATED = {'tools/hg2d_breaks.py': {(1, 3): {
    'perspective projection remainder': ('f4e46c422cb9ee24', 'dec71f107c778bf2'),
    'perspective repaired remainder': ('726014d46697f181', '8438a5dbdd1a05ed')}}}
# Story 1.9i1: the native lane and the shim rows; the 456 inherited rows are unchanged
ADDED['tools/multip_breaks.py'] = ('SHIM_MUTATIONS', 'NATIVE_MUTATIONS')
CHANGED_FUNCTIONS['tools/multip_breaks.py'] = ('build_variant', 'check_variant', 'main')
# Story 1.9j1: the shipped SIM1's rows, and the rows added to a REAIMED runner's suite: their names, in order, and
# the pin of their contents (the runner's other rows, as built, are compared)
ADDED['tools/sim1_breaks.py'] = ('REGISTERS', 'SHIPPED')
CHANGED_FUNCTIONS['tools/sim1_breaks.py'] = ('main',)
ADDED['tools/sim1r_breaks.py'] = ('LINKAGE',)
ADDED_ROWS = {'tools/sim1r_breaks.py': (('deinit-edx', 'deinit-ecx-branch', 'deinit-ecx-1764', 'deinit-ecx-1c80', 'init-edx', 'message-edx',
                                         'message-ecx', 'message-event', 'message-tag', 'message-order', 'message-reread', 'message-fault'), 'c1989e213cf175ad')}
CHANGED_FUNCTIONS['tools/sim1r_breaks.py'] = ('main', 'one', 'operation_index')
# Story 1.9j5a1: MAIN's direct calls, three rows in the situations suite
ADDED['tools/main_breaks.py'] = ADDED.get('tools/main_breaks.py', ()) + ('DIRECT_CALLS',)
ADDED_ROWS['tools/main_breaks.py'] = (('day-zero', 'season-omitted', 'clock-omitted'), 'c83e9ca05f62acf0')
# Story 1.9j5b1: HG2D's register rows
ADDED['tools/hg2d_breaks.py'] = ADDED.get('tools/hg2d_breaks.py', ()) + ('register_mutations',)
ADDED_ROWS['tools/hg2d_breaks.py'] = (('texture-ecx', 'texture-ecx-set', 'texture-edx', 'texture-eax', 'texture-eax-byte', 'texture-pixel', 'destroy-eax', 'palette-eax', 'pixels-ecx', 'begin-edx'), '2408ed6eeb5fa937')
# Story 1.9g2i, this gate itself: CHANGED_ENTRIES, added-table subscripts, and the preservation base moved to ca40f7e
ADDED['tools/check_break_verdicts.py'] = ('CHANGED_ENTRIES', 'REAIMED', 'REAIMED_GENERATED', 'ADDED_ROWS', 'PINNED_TABLES', 'ADDED', 'CHANGED_FUNCTIONS', 'RETIRED_FUNCTIONS')  # allowlists grow per story by design
CHANGED_FUNCTIONS['tools/check_break_verdicts.py'] = ('main', 'preservation', 'tables_of', 'effective_changes', 'runner_paths')
CHANGED_FUNCTIONS['tools/break_pool.py'] = ('go',)
CHANGED_FUNCTIONS['tools/controls_breaks.py'] = ('witness_change',)     # Story 1.9h2b2: no pinned variants, the calibrate witness
CHANGED_FUNCTIONS['tools/check_break_selectors.py'] = ('runners',)
# Cleanup 6c, tools/check_data_image.py (a data-image checker, not a break verdict): the MAIN G3D span re-parse
ADDED['tools/check_data_image.py'] += ('MAIN_IMAGE_INC', 'MAIN_G3D_SPAN', 'MAIN_G3D_COMMANDS', 'MAIN_G3D_DATA', 'MAIN_G3D_DATA_LINES',
                                       'MAIN_G3D_ATS', 'MAIN_G3D_MARKERS', 'MAIN_G3D_LINE', 'MAIN_G3D_AT')
CHANGED_FUNCTIONS['tools/check_data_image.py'] = ('bytecode_problems', 'check', 'self_test')
# Cleanup 6e3, tools/check_modules_ofs.py (a tools/ofs fixture, not a break verdict): built-in target names after 5b's validation
ADDED['tools/check_modules_ofs.py'] = ('SHIM',)
CHANGED_FUNCTIONS['tools/check_modules_ofs.py'] = ('check_ofs', 'self_test', 'tree')
# Cleanup 6e5, tools/check_raw_dumps.py (a raw-dumps lint, not a break verdict): the scanned-path table, and the
# HEAD-rules run returning HEAD's SCANNED for the scope-aware flag check
ADDED['tools/check_raw_dumps.py'] = ('SCANNED',)
CHANGED_FUNCTIONS['tools/check_raw_dumps.py'] = ('head_flags', 'real_stricter', 'rules_flags')
# Story 1.9g2k full queue: concurrent lanes start their private-display probe at a random offset (no verdict effect)
ADDED['tools/private_workers.py'] = ('DISPLAY_SPREAD',)
CHANGED_FUNCTIONS['tools/private_workers.py'] = ('display',)
# Story 1.9g2p smoke: a worker was quarantined when pidfd_open said EINVAL for a process being reaped (no verdict effect)
CHANGED_FUNCTIONS['tools/private_workers.py'] += ('send', 'self_test')
# Cleanup 6e6, the break runners (SIGTERM cleanup): the serial write-back moved into a finally block, nothing else
CHANGED_FUNCTIONS['tools/window_breaks.py'] = ('main',)
ADDED['tools/window_breaks.py'] = ('REGISTERS', 'STOPS', 'run_harness')      # Stories 1.9j2, 1.9j4: the new rows, each pinned; every inherited one is compared.  main judges nothing before a clean unbroken run
PINNED_TABLES = {'tools/window_breaks.py': {'REGISTERS': (
    ('cofactor-ax', '5ebd64e0b4a7bf8e'),
    ('cofactor-cx', '272acbf13b832038'),
    ('cofactor-edx', 'c53d83790936252f'),
    ('cofactor-high', '05439640c644c48a'),
    ('cofactor-carry', '9db8c78d769697a6'),
    ('kind-eax', '3d5b5a57aa4192ce'),
    ('kind-ecx', '85d6d44f5ac81efb'),
    ('kind-ecx-none', '8c98fd280093e9b2'),
    ('kind-edx', 'e573f7113ef19d97'),
), 'STOPS': (
    ('stop-aspect-ecx', 'f7d76a7f672bd90d'),
    ('stop-aspect-high', 'e5b59c3513928bc7'),
    ('stop-aspect-eax', 'd6f5ce58724371dd'),
    ('stop-step-inactive', '52c2af9ab995e106'),
    ('stop-step-mode', '3c52747725a651ab'),
    ('stop-step-view', '7b78bed0020fb6e9'),
    ('stop-step-back', '128725811553fa18'),
    ('stop-step-order', '705e641f191a46ea'),
    ('stop-active-inactive', '683c351a060fd0a8'),
    ('stop-active-order', '7dd3e0b023abbc48'),
    ('stop-active-window', '2abc51a1da210ca3'),
    ('stop-active-view', '85f4ddb5450379ec'),
    ('stop-mode-view', '68115115ead1306c'),
    ('stop-mode-window', 'da8fae7733951c4d'),
    ('stop-maximise-null', '91bcfd0266b84299'),
    ('stop-maximise-flag', '47a80794eb7f7bc7'),
    ('stop-unmaximise-eax', 'c476ad17f561171d'),
    ('stop-unmaximise-null', 'c559d5592af7a9d0'),
    ('stop-toggle-edx', '86e9c719d0aa4dc3'),
)}}
# Story 2.2 M2: mode `forwarded`'s three rows, added and each pinned; the thirteen old rows stay compared
ADDED['tools/world_booster_life_breaks.py'] = ('forwarded_mutations',)
PINNED_TABLES['tools/world_booster_life_breaks.py'] = {'forwarded_mutations': (
    ('second-cleanup', '1293537c0b1b46bf'),
    ('wrong-exit-object', '8442bfe53fff653c'),
    ('missing-exit', 'd8bc661896db2939'),
)}
CHANGED_FUNCTIONS['tools/winmsg_breaks.py'] = ('main',)
CHANGED_FUNCTIONS['tools/mpchat_breaks.py'] = ('main',)
CHANGED_FUNCTIONS['tools/host_breaks.py'] = ('main',)
CHANGED_FUNCTIONS['tools/main_breaks.py'] = ('main',)
# Cleanup 6e9, the four resource: generators (build/check split): build mode narrowed to the
# resource view's kept bytes, the image reads and whole-file hashes moved to --check;
# no break verdict changed
CHANGED_FUNCTIONS['tools/gen_gauges.py'] = ('__init__', 'layout', 'main')
CHANGED_FUNCTIONS['tools/gen_simsui_native.py'] = ('main',)
CHANGED_FUNCTIONS['tools/gen_suction_data.py'] = ('main',)
CHANGED_FUNCTIONS['tools/gen_warning_data.py'] = ('extract', 'main')


def reaim(name, tree, side):
    """Take the pinned elements out of name's REAIMED rows in tree (side 0 the base, 1 the approved); the rows not found as pinned."""
    missing = []
    for (first, last), rows in REAIMED.get(name, {}).items():
        for row_name, pins in rows.items():
            hits = [row for row in ast.walk(tree) if isinstance(row, ast.Tuple) and row.elts and all(isinstance(e, ast.Constant) for e in row.elts)
                    and row.elts[0].value == row_name
                    and hashlib.sha256(repr([e.value for e in row.elts[first:last]]).encode()).hexdigest()[:16] == pins[side]]
            if len(hits) != 1:
                missing.append(row_name)
            else:
                del hits[0].elts[first:last]
    return missing


def effective(name, text, tamper=''):
    """The runner's rows as its own code builds them, each with its suite last; tamper runs after the construction."""
    if name == 'tools/hg2d_breaks.py':
        text = text[:text.index('\n_SEL = ')]      # it has no main guard: the table is complete here, the run starts
    argv, sys.argv = sys.argv, [name]
    try:
        space = {'__file__': str(ROOT / name), '__name__': 'effective_rows'}
        exec(compile(text + '\n' + tamper, name, 'exec'), space)
    finally:
        sys.argv = argv
    if 'mutations' in space:
        return [tuple(row) for row in space['mutations']]
    if isinstance(space['BREAKS'], list):
        return [tuple(row) for row in space['BREAKS']]
    return [(*row, suite) for suite, rows in space['BREAKS'].items() for row in rows]


def effective_changes(name, before, after):
    """The names of the rows that differ between two effective tables, other than from a pinned base text to its approved one."""
    added, pin = ADDED_ROWS.get(name, ((), None))
    rows = [row for row in after if row[0] in added]
    if tuple(row[0] for row in rows) != added or added and hashlib.sha256(repr(rows).encode()).hexdigest()[:16] != pin:
        return ['the rows of ADDED_ROWS are not as pinned']
    after = [row for row in after if row[0] not in added]
    if [row[0] for row in before] != [row[0] for row in after]:
        return ['a row was added, dropped or moved']
    pinned = {}
    for table in (REAIMED, REAIMED_GENERATED):
        for (first, last), rows in table.get(name, {}).items():
            pinned.update({row_name: (first, last, pins) for row_name, pins in rows.items()})
    bad, met = [], set()
    for old, new in zip(before, after):
        if old == new:
            continue
        first, last, pins = pinned.get(old[0], (0, 0, None))
        found = tuple(hashlib.sha256(repr(list(row[first:last])).encode()).hexdigest()[:16] for row in (old, new))
        if found != pins or old[:first] + old[last:] != new[:first] + new[last:]:
            bad.append(old[0])
        met.add(old[0])
    return bad + sorted(set(pinned) - met)


def pinned_tables_changed(name, tree):
    """The rows of name's PINNED_TABLES that are not as pinned, by name; a row added, dropped or moved counts."""
    bad = []
    for table, pins in PINNED_TABLES.get(name, {}).items():
        rows = [ast.literal_eval(n.value) for n in tree.body if isinstance(n, ast.Assign) and getattr(n.targets[0], 'id', None) == table]
        found = [(row[0], hashlib.sha256(repr(row).encode()).hexdigest()[:16]) for row in (rows[0] if len(rows) == 1 else [])]
        bad += sorted({a[0] for a in set(found) ^ set(pins)}) or ([table] if found != list(pins) else [])
    return bad


def pinned_tables_control():
    """Every row of PINNED_TABLES, its new text replaced by an unrelated mutation, must be refused."""
    for name, tables in PINNED_TABLES.items():
        for row_name in [row[0] for pins in tables.values() for row in pins]:
            tree = ast.parse((ROOT / name).read_text())
            for row in ast.walk(tree):
                if isinstance(row, ast.Tuple) and row.elts and isinstance(row.elts[0], ast.Constant) and row.elts[0].value == row_name:
                    row.elts[-1] = ast.Constant('return 0;')
            if pinned_tables_changed(name, tree) != [row_name]:
                fail('%s: an unrelated replacement is accepted: %s' % (name, row_name))


def reaimed_control():
    """Every pinned row, its old or its new text replaced by an unrelated mutation, must be refused."""
    for name, slices in REAIMED.items():
        text = (ROOT / name).read_text()
        if missing := reaim(name, ast.parse(text), 1):
            fail('%s: re-aimed rows are not as pinned: %s' % (name, missing))
            continue
        wanted = [row_name for rows in slices.values() for row_name in rows]
        for column in (-2, -1):
            tree = ast.parse(text)
            for (first, last), rows in slices.items():
                for row in ast.walk(tree):
                    if isinstance(row, ast.Tuple) and len(row.elts) > first + 1 and isinstance(row.elts[0], ast.Constant) and row.elts[0].value in rows:
                        row.elts[min(last + column, len(row.elts) - 1)] = ast.Constant('return 0;')     # a row may have lost its last element
            refused = reaim(name, tree, 1)
            COUNTS['re-aimed rows refused'] = COUNTS.get('re-aimed rows refused', 0) + len(refused)
            if refused != wanted:
                fail('%s: an unrelated replacement is accepted: %s' % (name, sorted(set(wanted) - set(refused))))


def preservation(base):
    try:
        names = subprocess.run(['git', 'diff', '--name-only', base, '--', 'tools'], cwd=ROOT, capture_output=True, text=True,
                               check=True).stdout.split()
    except (OSError, subprocess.CalledProcessError) as error:
        return None, ['git unavailable: %s' % error]
    notes, tables = [], 0
    for name in names:
        if not name.endswith('.py') or not (ROOT / name).exists():
            continue
        old = subprocess.run(['git', 'show', '%s:%s' % (base, name)], cwd=ROOT, capture_output=True, text=True)
        if old.returncode:
            continue
        before, after = ast.parse(old.stdout), ast.parse((ROOT / name).read_text())
        if name in REAIMED:
            rows, current = effective(name, old.stdout), (ROOT / name).read_text()
            if changed := effective_changes(name, rows, effective(name, current)):
                notes.append('%s: a module-level table or constant changed, as built: %s' % (name, ', '.join(changed)))
            for row_name in [n for part in REAIMED_GENERATED.get(name, {}).values() for n in part]:      # negative control: each made a no-op
                tamper = 'mutations = [(m[0], m[1], m[1], *m[3:]) if m[0] == %r else m for m in mutations]' % row_name
                if row_name not in effective_changes(name, rows, effective(name, current, tamper)):
                    fail('%s: a no-op is accepted for the generated row %s' % (name, row_name))
                else:
                    print('generated row made a no-op, refused: %s' % row_name)
        if changed := pinned_tables_changed(name, after):
            notes.append('%s: a row of a pinned table changed: %s' % (name, ', '.join(changed)))
        for side, tree in enumerate((before, after)):
            if missing := reaim(name, tree, side):
                notes.append('%s: a module-level table or constant changed: %s of the re-aimed rows not as pinned: %s' % (
                    name, ('the base', 'the approved text')[side], ', '.join(missing)))

        def tables_of(tree):
            def literal(value):       # list() and friends are tables too: a call must not hide one
                return isinstance(value, (ast.List, ast.Tuple, ast.Dict, ast.Constant, ast.Set)) or (
                    isinstance(value, ast.Call) and isinstance(value.func, ast.Name) and value.func.id in ('list', 'dict', 'tuple', 'set'))
            def dump(n):
                target = next((t.id for t in getattr(n, 'targets', []) if isinstance(t, ast.Name)), None)
                keep = CHANGED_ENTRIES.get(name, {}).get(target)
                if keep and isinstance(n.value, ast.Dict):   # drop only the declared keys, by constant key
                    pairs = [(k, v) for k, v in zip(n.value.keys, n.value.values)
                             if not (isinstance(k, ast.Constant) and k.value in keep)]
                    return ast.dump(ast.Dict(keys=[k for k, _ in pairs], values=[v for _, v in pairs]))
                return ast.dump(n)
            return [dump(n) for n in tree.body if isinstance(n, (ast.Assign, ast.AnnAssign))
                    and literal(getattr(n, 'value', None))
                    and not any(isinstance(t, ast.Name) and t.id in RETIRED.get(name, ()) + ADDED.get(name, ())
                                or isinstance(t, ast.Subscript) and isinstance(t.value, ast.Name)
                                and t.value.id in ADDED.get(name, ())     # an entry set into an added table
                                for t in getattr(n, 'targets', []))]

        def functions_of(tree):
            return {n.name: ast.dump(n) for n in ast.walk(tree) if isinstance(n, ast.FunctionDef)}
        if tables_of(before) != tables_of(after):
            notes.append('%s: a module-level table or constant changed' % name)
        tables += len(tables_of(after))
        fb, fa = functions_of(before), functions_of(after)
        changed = sorted(n for n in fa if n in fb and fa[n] != fb[n])
        if set(fb) - set(fa) - set(RETIRED_FUNCTIONS.get(name, ())):
            notes.append('%s: functions removed: %s' % (name, sorted(set(fb) - set(fa) - set(RETIRED_FUNCTIONS.get(name, ())))))
        changed = [n for n in changed if n not in CHANGED_FUNCTIONS.get(name, ())]
        if changed:
            notes.append('%s: functions changed (verdict code): %s' % (name, ' '.join(changed)))
    return tables, notes


def main():
    args = sys.argv[1:]
    base = args[args.index('--preservation-base') + 1] if '--preservation-base' in args else 'b0a9114'  # cleanup 7, committed (story 1.9g2k)
    replay_dir = Path(args[args.index('--replay') + 1]) if '--replay' in args else Path.home() / 'openfs98-verify'
    coverage_gate()
    entries_gate()
    if FAILURES:
        print('%d FAILURES' % len(FAILURES))
        return 1
    lane_fixtures()
    special_fixtures()
    function_fixtures()
    runner_paths()
    g3d_live_paths()
    g3d_serial_baseline()
    consistency()
    pinned_tables_control()
    reaimed_control()
    for key, value in sorted(COUNTS.items()):
        print('%-28s %d' % (key, value))
    total, summary, changed = (0, {}, [])
    if replay_dir.exists():
        total, summary, changed = replay(replay_dir)
        print('replay: %d per-invocation triples under %s: %s' % (total, replay_dir, summary or 'none'))
        for item in changed[:20]:
            print('  replay verdict differs from the baseline rule:', item)
        if not total:
            print('replay: no per-invocation .log/.err/.status triples found')
    else:
        print('replay: %s not found' % replay_dir)
    tables, notes = preservation(base)
    if tables is None:
        print('preservation: skipped (%s)' % notes[0])
    else:
        print('preservation against %s: %d module-level tables/constants compared' % (base[:8], tables))
        for note in notes:
            print('  ' + note)
        FAILURES.extend(n for n in notes if 'table or constant changed' in n or 'functions removed' in n)
    if FAILURES:
        print('%d FAILURES' % len(FAILURES))
        return 1
    print('check_break_verdicts: PASS')
    return 0


if __name__ == '__main__':
    sys.exit(main())
