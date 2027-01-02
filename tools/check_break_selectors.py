#!/usr/bin/env python3
"""Cleanup 5b self-check: every break runner and its public entries reject a bad selection with exit 2, before any
preparation, and answer --check-selection without side effects.  No Wine runs and nothing is written under the tree.

    python3 -B tools/check_break_selectors.py

A temporary copy of tools/, cmake/, CMakeLists.txt, include/ and src/ (no bin/, no orig/) is the working tree.  PATH is a shim
directory (i686-w64-mingw32-gcc, windres, ninja, timeout, wine, wine64, wineserver, cmake, make, flock: each only logs its
call) plus an allowlist directory of bash, python3 and the coreutils the wrappers use.  A bad selection must leave the
shim log empty and the tree's (path, size, mtime) digest unchanged.  The checks:

1. inventory   every tools/*_break*.py runner and every ofs_target(*breaks) is a row below; run_worlddiff.sh has 50
               `--*-breaks` flags and 26 `"${@:2}"` forwards
2. runners     per form: '', unknown, known+typo, duplicate, stray digit, stray tail, a bad --build-only CASE or DIR (exit 2),
               and --check-selection for the defaults and a subset (ids in table or argv order)
3. wrappers    every break flag of every run_*diff.sh with a bad tail, then bad COUNT / N
4. targets     the first COMMAND of every *breaks target is the check; run under `sh -c` with a bad N, COUNT or SUITE it is
               exit 2 (cmake's own exit code is never asserted: Make 2, Ninja 1)
5. tools/ofs   `main-breaks SUITE=x` and `world-priority-breaks SUITE=ui typo` are exit 2 with cmake never called
6. mpdialog    the static build-id table equals a full RECORDING run; overlay hashes of a selected id equal the all-case run,
               also with an unrelated HELP anchor removed; selecting a help id then fails
7. snapshot    tools/break_selection_snapshot.json holds, from the 5a tree (8536e5c plus final-5a.patch): every runner's default
               case ids in order (`ids`; options and simsui as unit.name, gauge_breaks as gauge-case, sim1r as suite:case), the
               MPDIALOG overlay hashes (`mpdialog`) and, for the runners Cleanup 5b restructured, a trapped-launch trace
               (`traces`: sorted launch argv and the bytes written, `baseline.dll` left out).  The ids from --check-selection, the
               overlay hashes and the traces of this tree must equal it
"""
import sys
sys.dont_write_bytecode = True
import glob
import hashlib
import json
import os
import re
import shutil
import subprocess
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC_ROOT = os.path.dirname(HERE)
FAILS = []
COUNTS = {}

# runner -> kind: A [N] names | B COUNT names | K COUNT only | C names | E none | and the special ones named below.
# bo: the runner has --build-only DIR [CASE...]
RUNNERS = {}
for _name in 'fe_chain module_regs regs analysis controls reality window winmsg mpchat host host_rt g3d panels mdl_crash mfc'.split():
    RUNNERS[_name + '_breaks.py'] = 'A'
for _name in 'flights options simsui sim'.split():
    RUNNERS[_name + '_breaks.py'] = 'B'
for _name in 'alerts alerts_object help views'.split():
    RUNNERS[_name + '_breaks.py'] = 'K'
for _name in ('help_ui sim_ui mpchat_ui world_advanced_core world_advanced_life world_advanced_native world_time world_weather world_ui '
              'world_priority world_wareas world_airport_native world_booster_native world_cache_native world_complexity_native '
              'world_copy_native world_dynamic_native world_facilities_native world_files_native world_list_native '
              'world_position_native world_search_native world_time_native world_weather_native gauges mpdialog_ui library_regs').split():
    RUNNERS[_name + '_breaks.py'] = 'C'
for _name in ('alerts_ui views_ui ftol mdl mdl_module sim1 sim1_air sim1_state mpdialog_common mpdialog_construction mpdialog_create_failure '
              'mpdialog_exception mpdialog_retained mpdialog_review world world_airport world_airport_life world_booster '
              'world_booster_life world_cache world_cache_life world_complexity world_complexity_init world_complexity_life '
              'world_copy world_copy_life world_dynamic world_dynamic_init world_dynamic_life world_facilities world_facilities_life '
              'world_files world_files_life world_init world_life world_list world_list_life world_position world_position_life '
              'world_search world_search_init world_search_life').split():
    RUNNERS[_name + '_breaks.py'] = 'E'
for _name in ('mdl_render mdl_crash_render').split():
    RUNNERS[_name + '_break.py'] = 'E'
RUNNERS.update({'gauge_breaks.py': 'G', 'sim1r_breaks.py': 'S', 'main_breaks.py': 'D', 'hg2d_breaks.py': 'H', 'multip_breaks.py': 'M'})
BUILD_ONLY = set('''analysis controls reality window winmsg mpchat host host_rt panels flights options simsui main mpchat_ui mpdialog_ui
mpdialog_common mpdialog_construction mpdialog_create_failure mpdialog_exception mpdialog_retained mpdialog_review gauge gauges
world_advanced_native world_ui world_priority world_wareas world_booster_native world_search world_search_init
world_airport_native world_cache_native world_complexity_native world_copy_native world_dynamic_native world_facilities_native
world_files_native world_list_native world_position_native world_search_native world_time_native world_weather_native'''.split())
# runners whose --build-only ids are not the live ids: suites / gauges (argv form) are derived below
NOT_RUNNERS = {'break_build_only.py', 'break_pool.py', 'break_select.py', 'break_verdict.py', 'break_verdict_manifest.py',
               'check_break_verdicts.py', 'check_break_selectors.py', 'world_native.py'}
SHIMS = 'i686-w64-mingw32-gcc i686-w64-mingw32-windres windres ninja timeout wine wine64 wineserver cmake make flock'.split()
ALLOW = 'bash sh python3 dirname basename cat env ls head tail sed grep sort uniq tr id cp mv rm mkdir touch readlink realpath expr test true false printf echo wc'.split()


def fail(message):
    FAILS.append(message)
    print('FAIL', message, flush=True)


def count(kind):
    COUNTS[kind] = COUNTS.get(kind, 0) + 1


class Tree:
    def __init__(self, scratch):
        self.scratch = scratch
        self.root = os.path.join(scratch, 'tree')
        for part in ('tools', 'cmake', 'include', 'src'):
            shutil.copytree(os.path.join(SRC_ROOT, part), os.path.join(self.root, part), ignore=shutil.ignore_patterns('__pycache__'))
        shutil.copy(os.path.join(SRC_ROOT, 'CMakeLists.txt'), self.root)
        self.shims = os.path.join(scratch, 'shims')
        self.allow = os.path.join(scratch, 'allow')
        self.log = os.path.join(scratch, 'shim.log')
        os.makedirs(self.shims)
        os.makedirs(self.allow)
        open(self.log, 'w').close()
        for name in SHIMS:
            path = os.path.join(self.shims, name)
            with open(path, 'w') as f:
                f.write('#!/bin/sh\necho "%s $*" >> "$SHIM_LOG"\nexit 0\n' % name)
            os.chmod(path, 0o755)
        for name in ALLOW:
            real = shutil.which(name)
            if real:
                os.symlink(real, os.path.join(self.allow, name))
        self.stub = os.path.join(scratch, 'ofs-build')
        os.makedirs(self.stub)
        open(os.path.join(self.stub, 'CMakeCache.txt'), 'w').close()
        self.outside = os.path.join(scratch, 'outside')       # a --build-only DIR: must never be made by a bad run
        self.env = {'PATH': self.shims + ':' + self.allow, 'SHIM_LOG': self.log, 'PYTHONDONTWRITEBYTECODE': '1', 'HOME': scratch,
                    'TMPDIR': os.path.join(scratch, 'tmp'), 'OFS_BUILD': self.stub}
        os.makedirs(self.env['TMPDIR'])

    def digest(self):
        entries = []
        for base, dirs, files in os.walk(self.root):
            for name in sorted(dirs) + sorted(files):
                path = os.path.join(base, name)
                st = os.lstat(path)
                entries.append((os.path.relpath(path, self.root), st.st_size, st.st_mtime_ns))
        for base in (self.scratch, self.env['TMPDIR']):       # HOME and TMPDIR: a stray file there is a side effect too
            if base == self.scratch:
                names = [n for n in os.listdir(base) if n not in ('tree', 'shim.log')]
                entries += [('HOME/' + n, os.lstat(os.path.join(base, n)).st_size, 0) for n in names]
            else:
                for path_, dirs_, files_ in os.walk(base):
                    entries += [('TMPDIR/' + os.path.relpath(os.path.join(path_, n), base), 0, 0) for n in dirs_ + files_]
        return hashlib.sha256(repr(sorted(entries)).encode()).hexdigest()

    def run(self, argv, env=None, shell=False):
        e = dict(self.env, **(env or {}))
        done = subprocess.run(argv, cwd=self.root, env=e, capture_output=True, text=True, shell=shell, timeout=300)
        return done.returncode, done.stdout, done.stderr

    def logged(self):
        return open(self.log).read()


def rejects(tree, label, argv, env=None, shell=False):
    """A bad selection: exit 2, a usage or error line, nothing launched, nothing made."""
    before = tree.digest()
    rc, out, err = tree.run(argv, env, shell)
    count('bad selections')
    problems = []
    if rc != 2:
        problems.append('exit %d, expected 2' % rc)
    if not (out + err).strip():
        problems.append('no message')
    if tree.logged():
        problems.append('launched: %s' % tree.logged().strip().splitlines()[0])
        open(tree.log, 'w').close()
    if tree.digest() != before:
        problems.append('the tree changed')
    if os.path.exists(tree.outside):
        problems.append('the --build-only directory was made')
    if problems:
        fail('%s: %s\n    %s' % (label, '; '.join(problems), (err or out).strip()[-300:]))


def accepts(tree, label, argv, env=None):
    rc, out, err = tree.run(argv, env)
    count('check-selection runs')
    if rc != 0:
        fail('%s: --check-selection exit %d\n    %s' % (label, rc, (err or out).strip()[-300:]))
        return []
    if tree.logged():
        fail('%s: --check-selection launched %s' % (label, tree.logged().strip()))
        open(tree.log, 'w').close()
    return out.split('\n')[:-1] if out else []


def snapshot():
    with open(os.path.join(HERE, 'break_selection_snapshot.json')) as f:
        return json.load(f)


TRACED = ['sim_breaks.py', 'gauges_breaks.py', 'world_copy_native_breaks.py', 'world_weather_native_breaks.py',
          'world_time_native_breaks.py', 'world_airport_native_breaks.py']
TRACE_DRIVER = r'''
import sys, os, json, hashlib, subprocess, runpy, threading
tree, runner = sys.argv[1], sys.argv[2]
os.chdir(tree)
sys.path.insert(0, os.path.join(tree, 'tools'))
sys.argv = [runner] + sys.argv[3:]
log, lock = [], threading.Lock()
def canned(argv):
    argv = [str(a) for a in argv]
    with lock:
        log.append(' '.join(argv).replace(tree, '<T>'))
    if '-o' in argv and argv.index('-o') + 1 < len(argv):
        out = argv[argv.index('-o') + 1]
        if os.path.isdir(os.path.dirname(os.path.abspath(out))):
            open(out, 'wb').write(b'canned')
    wine = argv[0] == 'wine'
    return subprocess.CompletedProcess(argv, 1 if wine else 0, 'canned: 1 scenarios, 1 differ\n' if wine else '', 'DIFFER scenario=0\n' if wine else '')
class Popen:
    def __init__(self, argv, *a, **k):
        self.done = canned(argv); self.returncode = self.done.returncode; self.pid = 1; self.stdout = self.stderr = None
    def communicate(self, *a, **k): return self.done.stdout, self.done.stderr
    def wait(self, *a, **k): return self.returncode
    def kill(self): pass
    def poll(self): return self.returncode
subprocess.run = lambda argv, *a, **k: canned(argv)
subprocess.Popen = Popen
def snap():
    out = {}
    for base, dirs, files in os.walk(tree):
        for n in files:
            p = os.path.join(base, n)
            out[os.path.relpath(p, tree)] = hashlib.sha256(open(p, 'rb').read()).hexdigest()
    return out
before = snap()
exc = None
try:
    runpy.run_path(os.path.join(tree, 'tools', runner), run_name='__main__')
except SystemExit as e:
    exc = 'exit %s' % (e.code,)
except BaseException as e:
    exc = type(e).__name__
written = {}
for path, digest in snap().items():
    if before.get(path) == digest or '__pycache__' in path or os.path.basename(path) == 'baseline.dll':
        continue
    if path.endswith('inputs.json'):
        data = json.load(open(os.path.join(tree, path)))
        data.pop('baseline.dll', None)
        digest = hashlib.sha256(json.dumps(data, sort_keys=True).encode()).hexdigest()
    written[path] = digest
print(json.dumps({'launches': sorted(log), 'written': written, 'ended': exc}))
'''


def make_tree(src_root, dest):
    """A bare copy of a tree's sources plus the dummy inputs the traced runners read from bin/."""
    for part in ('tools', 'cmake', 'include', 'src'):
        shutil.copytree(os.path.join(src_root, part), os.path.join(dest, part), ignore=shutil.ignore_patterns('__pycache__'))
    for name in ('bin/world-diff/world-res.o', 'bin/world-diff/libworld-simsui.a', 'bin/world-diff/WORLD_area.dll', 'bin/gauges-diff/warning.res',
                 'bin/gauges-diff/suction.res'):
        os.makedirs(os.path.dirname(os.path.join(dest, name)), exist_ok=True)
        with open(os.path.join(dest, name), 'wb') as f:
            f.write(bytes(4096))


def trace(root, runner, extra=()):
    done = subprocess.run(['python3', '-B', '-c', TRACE_DRIVER, root, runner, *extra], cwd=root, capture_output=True, text=True,
                          timeout=600, env={'PATH': os.environ['PATH'], 'PYTHONDONTWRITEBYTECODE': '1', 'HOME': root})
    return json.loads(done.stdout.strip().splitlines()[-1]) if done.stdout.strip() else {'error': done.stderr[-300:]}


def traces(src_root, scratch):
    """The traced runners' default paths in a fresh copy of `src_root`: {key: trace}."""
    out = {}
    for runner, extra in [(r, ()) for r in TRACED] + [('gauges_breaks.py', ('--suction',))]:
        root = os.path.join(scratch, 'trace-' + runner + ''.join(extra))
        make_tree(src_root, root)
        out[runner + ''.join(' ' + e for e in extra)] = trace(root, runner, extra)
        shutil.rmtree(root)
    return out


def inventory():
    files = {os.path.basename(p) for p in glob.glob(os.path.join(HERE, '*_break*.py'))} - NOT_RUNNERS
    if files != set(RUNNERS):
        fail('runner inventory: files not in the check %s; rows without a file %s' % (sorted(files - set(RUNNERS)), sorted(set(RUNNERS) - files)))
    text = open(os.path.join(SRC_ROOT, 'cmake/targets.cmake')).read()
    targets = re.findall(r'^ofs_target\(([\w-]*breaks)$', text, re.M)
    firsts = {}
    for m in re.finditer(r'^ofs_target\(([\w-]*breaks)\n(.*?)^  \)', text, re.S | re.M):
        cmds = re.findall(r'\[==\[(.*?)\]==\]', m.group(2), re.S)
        firsts[m.group(1)] = cmds[0] if cmds else None
    if sorted(firsts) != sorted(targets) or len(targets) != 97:
        fail('target inventory: %d breaks targets, %d read' % (len(targets), len(firsts)))
    for name, first in firsts.items():
        if first != 'python3 -B tools/break_select.py --target %s' % name:
            fail('%s: the first COMMAND is %r, not the selection check' % (name, first))
        count('targets with the check first')
    world = open(os.path.join(HERE, 'run_worlddiff.sh')).read()
    flags = re.findall(r'== (--[\w-]*breaks) \]\]', world)
    forwards = world.count('"${@:2}"')
    if len(flags) != 50 or forwards != 26:
        fail('run_worlddiff.sh: %d --*-breaks flags (want 50), %d "${@:2}" forwards (want 26)' % (len(flags), forwards))
    return firsts


def good_ids(tree, script, extra=()):
    return accepts(tree, script, ['python3', '-B', 'tools/' + script, '--check-selection', *extra])


SNAP = {}


def runners(tree):
    for script, kind in sorted(RUNNERS.items()):
        base = script.replace('_breaks.py', '').replace('_break.py', '')
        py = ['python3', '-B', 'tools/' + script]
        ids = good_ids(tree, script)
        expected = SNAP['ids'].get(script, [])
        if ids != expected:
            fail('%s: --check-selection gave %d ids, the 5a snapshot has %d (first difference %s)' % (
                script, len(ids), len(expected), next(((a, b) for a, b in zip(ids, expected) if a != b), None)))
        count('snapshot ids compared')
        first = ids[0] if ids else 'x'
        bad = []
        if kind in ('A', 'C'):
            bad = [[''], ['x'], [first, 'x'], [first, first], ['5', '7'], ['5', '']] if script != 'panels_breaks.py' else [[''], ['x'], ['5', 'x'], ['5', first, first]]
            if script == 'mdl_crash_breaks.py':
                bad = [[''], ['x'], ['N=', first], ['N=abc'], ['N=5', 'N=7', first], [first, first]]
            if script == 'gauges_breaks.py':
                bad += [['--suction', 'x'], ['--build-only']]
            if script == 'world_priority_breaks.py':
                bad += [['--suite', 'nosuch'], ['--suite', ''], ['--suite'], ['--suite', 'core', first if first.startswith('x') else 'x']]
            if script == 'panels_breaks.py':
                bad += [['5', '6', '7', '8'], ['--cases'], ['--freeze', ''], ['--freeze', 'f', '--cases', 'g']]
            if script == 'g3d_breaks.py':
                bad += [['--portable', 'x'], ['--portable', '--broad'],
                        ['--jobs'], ['--jobs', ''], ['--jobs', '0'], ['--jobs', '-1'],
                        ['--jobs', '+2'], ['--jobs', '٢'], ['--jobs', '1.0'],
                        ['--jobs', '1', '--jobs', '2'], ['--portable', '--jobs', '1'],
                        ['--jobs', '2', 'x']]
                for jobs in ('1', '2', '008'):
                    selected = accepts(tree, script + ' jobs ' + jobs,
                                       py + ['--check-selection', '--jobs', jobs], {'BREAK_JOBS': 'bad'})
                    if selected != expected:
                        fail(script + ': --jobs changed the stored selection')
                selected = accepts(tree, script + ' BREAK_JOBS', py + ['--check-selection'], {'BREAK_JOBS': '2'})
                if selected != expected:
                    fail(script + ': BREAK_JOBS changed the stored selection')
                for env in ({'BREAK_JOBS': '0'}, {'BREAK_JOBS': 'bad'},
                            {'P19G_WINE_LOCK': tree.outside, 'BREAK_JOBS': '2'}):
                    rejects(tree, '%s %s' % (script, env), py, env)
        elif kind == 'B':
            bad = [[''], ['abc'], ['100', ''], ['100', 'x'], ['100', first, first], ['100', first, 'x']]
        elif kind == 'K':
            bad = [[''], ['abc'], ['100', 'x'], ['100', '200']]
        elif kind == 'E':
            bad = [[''], ['x'], ['5'], ['--build-only', tree.outside]] if base not in BUILD_ONLY else [[''], ['x'], ['5']]
        elif kind == 'D':
            suite = ids[0].split('.')[0] if ids else 'x'
            bad = [[''], ['x'], ['100', ''], ['100', 'nosuch'], ['100', 'records', 'x'], ['100', 'records', first, first], ['abc'], ['5', '7']]
        elif kind == 'H':
            bad = [[''], ['x'], ['64', ''], ['64', 'nosuch'], ['64', first, 'y'], ['abc']]
        elif kind == 'M':
            bad = [['--slice', 'x'], ['--slice', ''], ['x'], ['--sl', 'send'], ['--start-index', '-1']]
            slice_ids = good_ids(tree, script, ['--slice', 'send'])
            if slice_ids:
                bad.append(['--slice', 'send', '--start-index', str(len(slice_ids))])
        elif kind in ('G', 'S'):
            bad = [[''], ['x'], [first.split('-' if kind == 'G' else ':')[0], 'x'], ['5']]
        for args in bad:
            rejects(tree, '%s %s' % (script, args), py + args)
        if kind in ('G', 'S'):
            for env in ({'ONLY': ''}, {'ONLY': ','}, {'ONLY': 'a,a'}, {'ONLY': 'x'}, {'ONLY': (first.split('-', 1)[-1] if kind == 'G' else first.split(':')[-1]) + ',x'}, {'N': 'abc'}, {'N': ''}):
                rejects(tree, '%s %s' % (script, env), py, env)
            if kind == 'G':
                rejects(tree, script + ' ONLY= --check', py + ['--check-selection'], {'ONLY': ''})
            only_ok = first.split('-', 1)[-1] if kind == 'G' else first.split(':', 1)[-1]
            ok = accepts(tree, script + ' ONLY', py + ['--check-selection'], {'ONLY': only_ok})
            if len(ok) < 1:
                fail('%s ONLY=%s selected nothing' % (script, only_ok))
        if kind == 'H':
            for env in ({'HG2D_MUTATION_NAME': ''}, {'HG2D_MUTATION_NAME': 'x'}, {'HG2D_RESUME_AFTER': ''}, {'HG2D_RESUME_AFTER': 'x'}):
                rejects(tree, '%s %s' % (script, env), py, env)
        # build-only
        if base in BUILD_ONLY:
            bo = py + ['--build-only']
            bids = accepts(tree, script + ' --build-only', py + ['--check-selection', '--build-only', tree.outside])
            bfirst = bids[0] if bids else 'x'
            if kind == 'D':
                bfirst = bfirst.split('.')[0]
            if kind == 'G':
                bfirst = bfirst.split('-')[0]
            forms = [[], [tree.outside, 'x'], [tree.outside, ''], [tree.outside, bfirst, bfirst], [tree.outside, bfirst, 'x']]
            if script in ('main_breaks.py', 'gauge_breaks.py', 'gauges_breaks.py'):
                pass
            for args in forms:
                rejects(tree, '%s --build-only %s' % (script, args), bo + args)
            if kind in ('A', 'B', 'C', 'D') and script not in ('panels_breaks.py',):
                rejects(tree, script + ' stray before --build-only', py + ['x', '--build-only', tree.outside] if kind in ('B', 'C', 'D') else py + ['x', '--build-only', tree.outside])
        # subsets in table order / argv order
        if kind in ('A', 'C', 'B') and len(ids) >= 3 and script not in ('panels_breaks.py', 'mdl_crash_breaks.py', 'gauges_breaks.py'):
            names = [ids[2], ids[0]]
            pre = ['100'] if kind == 'B' else []
            if script in ('simsui_breaks.py', 'options_breaks.py'):     # bare names, printed as unit.name: a name can repeat across units
                continue
            got = accepts(tree, script + ' subset', py + ['--check-selection', *pre, *names])
            if got != [ids[0], ids[2]]:
                fail('%s: subset %s came back as %s, not table order' % (script, names, got))
            count('subset order checks')
        if kind in ('G', 'S') and len(ids) >= 2:
            pass


def wrappers(tree):
    for path in sorted(glob.glob(os.path.join(HERE, 'run_*diff.sh'))):
        name = os.path.basename(path)
        text = open(path).read()
        if 'break_select.py --wrapper %s' % name not in text:
            if re.search(r'tools/\w*breaks?\w*\.py', text):
                fail('%s runs a break runner and has no selection stanza' % name)
            continue
        if text.index('break_select.py') > min(i for i in (text.find('mkdir'), text.find('flock'), text.find('mpdialog_provenance')) if i >= 0):
            fail('%s: the selection stanza comes after mkdir/flock/provenance' % name)
        for m in re.finditer(r'if \[\[ "\$\{1:-\}" == (--[\w-]+) \]\]; then\n(.*?)\nfi\n', text, re.S):
            if not re.search(r'python3 -B tools/\w*breaks?\w*\.py', m.group(2)):
                continue
            flag, block = m.group(1), m.group(2)
            counted = bool(re.search(r'\$\{2:-', block))
            forwards = '"${@:2}"' in block or '"${@:3}"' in block
            forms = [[flag, 'x'], [flag, '', 'x']] if not counted else [[flag, ''], [flag, 'abc'], [flag, '100', 'x'] if forwards else [flag, '100', 'x']]
            if counted and forwards:
                forms.append([flag, '100', 'typo', 'typo'])
            for args in forms:
                rejects(tree, '%s %s' % (name, args), ['bash', 'tools/' + name] + args)
            if not counted and not forwards:
                pass


def targets(tree, firsts):
    text = open(os.path.join(tree.root, 'cmake/targets.cmake')).read()
    for name in sorted(firsts):
        m = re.search(r'^ofs_target\(%s\n(.*?)^  \)' % re.escape(name), text, re.S | re.M)
        cmds = re.findall(r'\[==\[(.*?)\]==\]', m.group(1), re.S)
        body = ' '.join(cmds)
        envs = []
        if '${N' in body:
            envs.append({'N': 'abc'})
        if 'main-breaks' == name:
            envs += [{'N': ''}, {'SUITE': ''}, {'SUITE': 'x'}]
        if name == 'world-priority-breaks':
            envs += [{'SUITE': 'x'}, {'SUITE': ''}]
        if '${COUNT' in body:
            envs.append({'COUNT': 'abc'})
        if '${SEED' in body:
            envs.append({'SEED': 'abc'})
        for env in envs:
            rejects(tree, '%s first command %s' % (name, env), ['sh', '-c', cmds[0]], env)
        accept = tree.run(['sh', '-c', cmds[0]])
        count('target checks')
        if accept[0] != 0:
            fail('%s: the check fails on the default selection (exit %d): %s' % (name, accept[0], (accept[2] or accept[1]).strip()[-200:]))
        if tree.logged():
            fail('%s: the check launched %s' % (name, tree.logged().strip()))
            open(tree.log, 'w').close()


def ofs(tree):
    ofs_path = ['sh', 'tools/ofs']
    rejects(tree, 'tools/ofs main-breaks SUITE=x', ofs_path + ['main-breaks', 'SUITE=x'])
    rejects(tree, 'tools/ofs world-priority-breaks SUITE=ui typo', ofs_path + ['world-priority-breaks', 'SUITE=ui', 'typo'])
    rejects(tree, 'tools/ofs world-priority-breaks SUITE=nosuch', ofs_path + ['world-priority-breaks', 'SUITE=nosuch'])
    rejects(tree, 'tools/ofs window-breaks N=abc', ofs_path + ['window-breaks', 'N=abc'])
    rejects(tree, 'tools/ofs window-breaks main-breaks SUITE=x (every target first)', ofs_path + ['window-breaks', 'main-breaks', 'SUITE=x'])


DRIVER = r'''
import sys, os, json, hashlib, subprocess, io, contextlib
sys.path.insert(0, 'tools')
os.chdir(os.environ['TREE'])
mode = sys.argv[1]
def trap(*a, **k):
    raise SystemExit('trap: a process was started')
subprocess.run = subprocess.Popen = trap
import mpdialog_ui_breaks as ui
ui.RECORDING = []
selected = sys.argv[2:]
if hasattr(ui, 'SELECTED'):
    ui.SELECTED[:] = selected
try:
    ui.run_suite()
except RuntimeError as error:
    print('RuntimeError', error)
    sys.exit(1)
rows = {}
for case in ui.RECORDING:
    rows[case.id] = {k: hashlib.sha256(v if isinstance(v, bytes) else v.encode()).hexdigest() for k, v in case.overlay().items()}
print(json.dumps({'ids': [c.id for c in ui.RECORDING], 'hashes': rows, 'table': list(ui.build_ids()) if hasattr(ui, 'build_ids') else []}))
'''


def mpdialog_hashes(root, env):
    done = subprocess.run(['python3', '-B', '-c', DRIVER, 'x'], cwd=root, env=dict(env, TREE=root), capture_output=True, text=True, timeout=300)
    return json.loads(done.stdout.strip())['hashes'] if done.returncode == 0 else None


def mpdialog(tree, snap):
    def drive(*selected):
        done = subprocess.run(['python3', '-B', '-c', DRIVER, 'x', *selected], cwd=tree.root, env=dict(tree.env, TREE=tree.root),
                              capture_output=True, text=True, timeout=300)
        return done.returncode, done.stdout.strip(), done.stderr.strip()
    rc, out, err = drive()
    count('mpdialog recordings')
    if rc:
        fail('mpdialog: the all-case recording failed: %s' % (out or err)[-300:])
        return
    full = json.loads(out)
    if full['hashes'] != snap['mpdialog']:
        fail('mpdialog: the all-case overlay bytes differ from the 5a snapshot: %s' % sorted(set(full['hashes']) ^ set(snap['mpdialog'])
                                                                                          or [k for k in full['hashes'] if full['hashes'][k] != snap['mpdialog'].get(k)]))
    if full['ids'] != full['table']:
        fail('mpdialog: the static table differs from the recorded ids: %s' % sorted(set(full['ids']) ^ set(full['table'])))
    for chosen in ('flow-browser-refresh-reentry-guard', 'flow-browser-message-handlers', 'flow-host-error-return', 'help-wrong-table', 'render-font-selector'):
        rc, out, err = drive(chosen)
        count('mpdialog recordings')
        if rc:
            fail('mpdialog %s: %s' % (chosen, (out or err)[-300:]))
            continue
        one = json.loads(out)
        if one['ids'] != [chosen] or one['hashes'][chosen] != full['hashes'][chosen]:
            fail('mpdialog %s: the selected overlay differs from the all-case run (%s)' % (chosen, one['ids']))
    session = os.path.join(tree.root, 'src/mpdialog/mpdialog_session.c')
    original = open(session).read()
    anchor = '0x3fa, 0x40b42a9,'
    if original.count(anchor) != 1:
        fail('mpdialog: the unrelated HELP anchor %r is not in the tree once' % anchor)
        return
    open(session, 'w').write(original.replace(anchor, '0x3fa, 0x40b42aa,'))
    try:
        rc, out, err = drive('flow-browser-refresh-reentry-guard')
        count('mpdialog recordings')
        mutated = lambda hashes: {k: v for k, v in hashes.items() if not k.endswith('mpdialog_session.c')}     # the file this test edited
        if rc or mutated(json.loads(out)['hashes']['flow-browser-refresh-reentry-guard']) != mutated(full['hashes']['flow-browser-refresh-reentry-guard']):
            fail('mpdialog: an absent help anchor changed the reentry-guard run: %s' % (out or err)[-300:])
        rc, out, err = drive('help-wrong-table')
        count('mpdialog recordings')
        if rc != 1:
            fail('mpdialog: selecting a help id with its anchor gone exited %d, not 1' % rc)
    finally:
        open(session, 'w').write(original)
    # the six sibling runners and the ids of --build-only: bad ids are exit 2 before the recording runs
    rejects(tree, 'mpdialog_ui_breaks.py unknown id', ['python3', '-B', 'tools/mpdialog_ui_breaks.py', 'flow-host-error-return-real-modal'])
    rejects(tree, 'mpdialog_ui_breaks.py witness as build id', ['python3', '-B', 'tools/mpdialog_ui_breaks.py', '--build-only', tree.outside, 'flow-host-error-return-real-modal'])


def main():
    with tempfile.TemporaryDirectory(prefix='break-selectors-', dir=os.environ.get('TMPDIR') or '/tmp') as scratch:
        tree = Tree(scratch)
        SNAP.update(snapshot())
        firsts = inventory()
        runners(tree)
        wrappers(tree)
        targets(tree, firsts)
        ofs(tree)
        mpdialog(tree, SNAP)
        for key, got in traces(SRC_ROOT, scratch).items():
            count('traces compared')
            if got != SNAP['traces'].get(key):
                fail('trace of %s differs from the 5a snapshot: launches %s, written %s, ended %s vs %s' % (
                    key, got.get('launches') == SNAP['traces'][key].get('launches'), got.get('written') == SNAP['traces'][key].get('written'),
                    got.get('ended'), SNAP['traces'][key].get('ended')))
    for key, value in sorted(COUNTS.items()):
        print('%-28s %d' % (key, value))
    if FAILS:
        print('%d FAILURES' % len(FAILS))
        return 1
    print('check_break_selectors: PASS')
    return 0


if __name__ == '__main__':
    sys.exit(main())
