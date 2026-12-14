#!/usr/bin/env python3
"""Cleanup 5b: one place that resolves a break runner's selection (exit 2 on a bad one) and answers --check-selection.

Runner side (`Sel`): a runner builds `Sel(label, form)` from sys.argv before any setup, takes its flags and count, and
`resolve()`s the names against its known ids.  An explicit empty, unknown, duplicate or stray token is exit 2 with a usage
line; `--check-selection` anywhere in argv prints the selected ids (one per line, in the order the runner would run them) and
exits 0, having touched nothing.

Command line, for wrappers, CMake targets and tools/ofs:
    break_select.py --wrapper run_X.sh ARGS...   the selection a wrapper would hand its break runner (0 for a flag that is not a
                                                 break entry); a count of 0 digits or a stray argument is exit 2
    break_select.py --target TARGET              the same for a CMake break target, read from cmake/targets.cmake with the
                                                 caller's environment (N, COUNT, SEED, SUITE); 0 for any other target, 2
                                                 for a name cmake/ does not mention at all
Both read the wrapper or target text, so there is no second table to keep in step; tools/check_break_selectors.py asserts that
every wrapper flag and every `*breaks` target is covered."""
import sys
sys.dont_write_bytecode = True
import os
import re
import shlex
import signal
import subprocess

CHECK = '--check-selection'
TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)


class Sel:
    def __init__(self, label, form, argv=None):
        self.label, self.form = label, form
        self.args = list(sys.argv[1:] if argv is None else argv)
        self.check = CHECK in self.args
        if self.check:
            self.args.remove(CHECK)

    def die(self, message):
        sys.stderr.write('%s: %s\nusage: %s %s\n' % (self.label, message, self.label, self.form))
        sys.exit(2)

    def flag(self, name):
        """`name VALUE` removed from the arguments; None when absent; a missing, empty or flag-like value is exit 2."""
        if name not in self.args:
            return None
        i = self.args.index(name)
        value = self.args[i + 1] if i + 1 < len(self.args) else ''
        if not value or value.startswith('--'):
            self.die('%s needs a value' % name)
        del self.args[i:i + 2]
        return value

    def switch(self, name):
        if name in self.args:
            self.args.remove(name)
            return True
        return False

    def build_only_tail(self):
        """None without --build-only; else the tokens after it (DIR [CASE...], plus --check-selection when asked).  Anything
        before --build-only is a stray token: the mode takes no count and no flags."""
        if '--build-only' not in self.args:
            return None
        i = self.args.index('--build-only')
        if i:
            self.die('%s before --build-only' % ' '.join(repr(a) for a in self.args[:i]))
        return self.args[1:] + ([CHECK] if self.check else [])

    def number(self, what='N'):
        """Form A: an optional leading digit token is the count; later digits are typos and fail in resolve()."""
        if self.args and self.args[0].isdecimal() and self.args[0].isascii():
            return int(self.args.pop(0))
        return None

    def number_first(self, default, what='COUNT'):
        """Form B: the first token, when there is one, is the count and must be digits."""
        if not self.args:
            return default
        token = self.args.pop(0)
        if not (token.isdecimal() and token.isascii()):
            self.die('%s must be a number, got %r' % (what, token))
        return int(token)

    def resolve(self, known, given=None, order='table', final=True):
        """The selected ids: all of `known` when nothing is given, else exactly the given ones (table order, or argv order)."""
        given = list(self.args if given is None else given)
        known = list(known)
        bad = [g for g in given if g not in known]
        if bad:
            self.die('unknown selection %s' % ' '.join(repr(b) for b in bad))
        dupes = sorted({g for g in given if given.count(g) > 1})
        if dupes:
            self.die('duplicate selection %s' % ' '.join(dupes))
        selected = known if not given else given if order == 'argv' else [k for k in known if k in given]
        return self.done(selected) if final else selected

    def none(self):
        """Form E: no selector at all."""
        if self.args:
            self.die('takes no arguments, got %s' % ' '.join(repr(a) for a in self.args))
        return self.done([])

    def done(self, selected):
        if self.check:
            sys.stdout.write(''.join('%s\n' % s for s in selected))
            sys.stdout.flush()
            sys.exit(0)
        return selected


def digits(token):
    return token.isdecimal() and token.isascii()


def exit_on_sigterm():
    """Turn SIGTERM into SystemExit(143) so finally blocks, with blocks and TemporaryDirectory cleanup run."""
    if signal.getsignal(signal.SIGTERM) is not signal.SIG_DFL:
        return                      # a runner's own handler wins; the shared one is not installed

    def handler(*_):
        raise SystemExit(128 + signal.SIGTERM)

    signal.signal(signal.SIGTERM, handler)


def _fail(message):
    sys.stderr.write('break_select: %s\n' % message)
    return 2


def _runner(script, argv):
    """Ask a runner for --check-selection; its exit code is the answer."""
    return subprocess.run([sys.executable, '-B', os.path.join(TOOLS, script), CHECK] + argv, cwd=ROOT,
                          stdout=subprocess.DEVNULL).returncode


def wrapper(name, args):
    """The break runner a wrapper's flag runs, called with the arguments the wrapper would forward."""
    text = open(os.path.join(TOOLS, name)).read()
    if not args:
        return 0
    for m in re.finditer(r'if \[\[ "\$\{1:-\}" == (--[\w-]+) \]\]; then\n(.*?)\nfi\n', text, re.S):
        if m.group(1) != args[0]:
            continue
        r = re.search(r'python3 -B tools/(\w*breaks?\w*\.py)([^\n|]*)', m.group(2))
        if not r:
            return 0
        fixed = re.sub(r'\s+2>&1.*$', '', r.group(2))
        template = shlex.split(fixed)
        out, used, rest = [], 0, False
        for t in template:
            d = re.fullmatch(r'\$\{(\d+):-([^}]*)\}', t)
            f = re.fullmatch(r'\$\{@:(\d+)\}', t)
            if d:
                k = int(d.group(1))
                used = max(used, k)
                out.append(args[k - 1] if len(args) >= k else d.group(2))
            elif f:
                rest = True
                out.extend(args[int(f.group(1)) - 1:])
            else:
                out.append(t)
        if not rest and len(args) > max(used, 1):
            return _fail('%s %s takes no argument %s' % (name, args[0], ' '.join(repr(a) for a in args[max(used, 1):])))
        return _runner(r.group(1), out)
    return 0


def target(name):
    """The break command of a CMake target, its text run with the runner or wrapper swapped for its check."""
    text = open(os.path.join(ROOT, 'cmake/targets.cmake')).read()
    cmake = text + ''.join(open(os.path.join(ROOT, p)).read() for p in ('CMakeLists.txt', 'cmake/OpenFS98.cmake', 'cmake/install.cmake'))
    bare = name[:-5] if name.endswith('/fast') else name           # Makefile meta forms: T/fast, preinstall, install/strip, install/local
    if not re.search(r'(?<![\w-])%s(?![\w-])' % re.escape(bare), cmake) and bare not in (
            'all', 'clean', 'help', 'install', 'test', 'package', 'edit_cache', 'rebuild_cache', 'depend', 'preinstall',
            'install/strip', 'install/local'):
        return _fail('unknown target %r (not named in cmake/)' % name)      # tools/ofs: a stray word is not a target
    m = re.search(r'^ofs_target\(%s\n(.*?)^  \)' % re.escape(bare), text, re.S | re.M)
    if not m:
        return 0
    for cmd in re.findall(r'\[==\[(.*?)\]==\]', m.group(1), re.S):
        if cmd.startswith('python3 -B tools/break_select.py'):
            continue
        w = re.fullmatch(r'bash tools/(run_\w+\.sh) (.*)', cmd)
        if w and re.search(r'-breaks\b', w.group(2).split()[0]):
            line = '%s %s --wrapper %s %s' % (sys.executable, os.path.join(TOOLS, 'break_select.py'), w.group(1), w.group(2))
        else:
            r = re.fullmatch(r'(?:PYTHONDONTWRITEBYTECODE=1 )?python3 (?:-B )?tools/(\w*_breaks?\w*\.py)(.*)', cmd)
            if not r:
                continue
            line = '%s -B %s %s %s' % (sys.executable, os.path.join(TOOLS, r.group(1)), CHECK, r.group(2))
        return subprocess.run(['sh', '-c', line], cwd=ROOT, stdout=subprocess.DEVNULL).returncode
    return 0


def main(argv):
    if len(argv) >= 2 and argv[0] == '--wrapper':
        return wrapper(argv[1], argv[2:])
    if len(argv) == 2 and argv[0] == '--target':
        return target(argv[1])
    return _fail('usage: break_select.py --wrapper run_X.sh ARGS... | --target TARGET')


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

# Cleanup 6e6: installed at import, so every runner that imports break_select turns SIGTERM into SystemExit
# and its finally/with cleanup runs instead of Python's default kill.
exit_on_sigterm()
