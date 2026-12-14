#!/usr/bin/env python3
"""Cleanup 6e6 self-test: SIGTERM must run a runner's cleanup, not kill it outright.

Three toy runners, each saving a file's content, overwriting it with MUTANT, then sleeping inside `try:`
and writing the original back in `finally:`:
  1. imports break_select (its bottom-of-module exit_on_sigterm turns SIGTERM into SystemExit(143)):
     the file must be restored and the exit code must be 143;
  2. control, the same toy without `import break_select`: Python's default SIGTERM action ends the process,
     the file keeps MUTANT and the exit code is -15, which proves the handler is what restored case 1;
  3. installs its own SIGTERM handler before `import break_select`: the runner's handler must win
     (exit_on_sigterm only installs over SIG_DFL), so the exit code is the runner's own, 99.
Exits 0 on success, non-zero on any failure."""
import os
import signal
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True

TOOLS = os.path.dirname(os.path.abspath(__file__))
TIMEOUT = 60          # the toy sleeps this long; SIGTERM arrives far earlier
WAIT = 30             # seconds to wait for the toy to write MUTANT, and for it to exit after SIGTERM

TOY = """import sys
import time
sys.dont_write_bytecode = True
%(signal)s%(import)s
path = sys.argv[1]
original = open(path).read()
open(path, 'w').write('MUTANT')
try:
    time.sleep(%(timeout)d)
finally:
    open(path, 'w').write(original)
"""


def toy_source(mode):
    """mode: 'handler' imports break_select; 'control' imports nothing; 'own' installs a handler first."""
    if mode == 'handler':
        import_line = "sys.path.insert(0, %r)\nimport break_select\n" % TOOLS
    elif mode == 'control':
        import_line = ""
    else:
        import_line = ("signal.signal(signal.SIGTERM, lambda *_: sys.exit(99))   # the runner's own handler\n"
                       "sys.path.insert(0, %r)\nimport break_select\n" % TOOLS)
    signal_line = "import signal\n" if mode == 'own' else ""
    return TOY % {'signal': signal_line, 'import': import_line, 'timeout': TIMEOUT}


def run_case(mode, expect_rc, expect_content):
    with tempfile.TemporaryDirectory(prefix='runner-sigterm-') as tmpdir:
        target = os.path.join(tmpdir, 'target.txt')
        toy = os.path.join(tmpdir, 'toy.py')
        with open(target, 'w') as stream:
            stream.write('ORIGINAL')
        with open(toy, 'w') as stream:
            stream.write(toy_source(mode))
        process = subprocess.Popen([sys.executable, '-B', toy, target], cwd=tmpdir)
        deadline = time.time() + WAIT
        while time.time() < deadline and open(target).read() != 'MUTANT':
            time.sleep(0.02)
        if open(target).read() != 'MUTANT':
            process.kill()
            process.wait()
            raise AssertionError('%s: the toy never wrote MUTANT' % mode)
        process.send_signal(signal.SIGTERM)
        try:
            rc = process.wait(timeout=WAIT)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            raise AssertionError('%s: the toy did not exit after SIGTERM' % mode)
        content = open(target).read()
        assert rc == expect_rc, '%s: exit code %s, expected %s' % (mode, rc, expect_rc)
        assert content == expect_content, '%s: the file holds %r, expected %r' % (mode, content, expect_content)
        print('%s: rc=%s, file restored=%s' % (mode, rc, content != 'MUTANT'))


def main():
    run_case('handler', 143, 'ORIGINAL')     # the shared handler runs the finally and exits 143
    run_case('control', -15, 'MUTANT')       # without it, SIGTERM kills the toy and leaves MUTANT
    run_case('own', 99, 'ORIGINAL')          # a runner's own handler wins over the shared one
    print('check_runner_sigterm: PASS')
    return 0


if __name__ == '__main__':
    sys.exit(main())