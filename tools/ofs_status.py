#!/usr/bin/env python3
"""Run one command of a `*-breaks` CMake target and carry its exit status to tools/cmake_verify.py.

usage: ofs_status.py TARGET I N -- sh -c CMD     (command I of N, counting from 0)

Without OFS_STATUS_DIR and OFS_STATUS_NONCE it only runs the command (exec: same status, same signals). With both it
runs the command, writes <dir>/<TARGET>.<I>.json atomically ({"nonce","target","i","n","rc"}; a signal is 128+sig)
and exits with the same status. A failed write never changes the status: the verifier then reports `status-missing`.
"""
import json, os, signal, subprocess, sys


def main(argv):
    if len(argv) < 6 or argv[4] != '--':
        sys.exit('usage: ofs_status.py TARGET I N -- COMMAND...')
    target, i, n, cmd = argv[1], int(argv[2]), int(argv[3]), argv[5:]
    d, nonce = os.environ.get('OFS_STATUS_DIR'), os.environ.get('OFS_STATUS_NONCE')
    if not (d and nonce):
        for sig in (signal.SIGPIPE, signal.SIGXFSZ):    # Python ignores these and exec would pass that on to the command
            signal.signal(sig, signal.SIG_DFL)
        os.execvp(cmd[0], cmd)
    try:
        rc = subprocess.run(cmd).returncode
    except OSError as e:
        print('ofs_status.py: %s: %s' % (cmd[0], e), file=sys.stderr)
        rc = 127
    rc = 128 - rc if rc < 0 else rc
    try:
        d = os.path.abspath(d)
        os.makedirs(d, exist_ok=True)
        path = os.path.join(d, '%s.%d.json' % (target, i))
        tmp = '%s.%d.tmp' % (path, os.getpid())
        with open(tmp, 'w') as f:
            json.dump(dict(nonce=nonce, target=target, i=i, n=n, rc=rc), f)
        os.replace(tmp, path)
    except OSError as e:
        print('ofs_status.py: no record: %s' % e, file=sys.stderr)
    return rc


if __name__ == '__main__':
    sys.exit(main(sys.argv))
