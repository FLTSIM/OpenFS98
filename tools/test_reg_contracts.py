#!/usr/bin/env python3
"""tools/reg_contracts.sh fails when it has nothing to show: a broken run exits 1, an unknown module 2 before any flight, the unbroken run 0.

    python3 -B tools/test_reg_contracts.py

The script and its reader run in a scratch tree where the flights are a stub that writes register logs."""
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
KEPT = ' '.join(['0badcafe 00000005'] * 9)
FLIGHT = r'''#!/bin/bash
f=$(basename "$1" .STN); f=${f##*\\}; regs=$HG2D_FRAMES_OUT
mkdir -p "$regs"/{retail-a,ours}
for side in retail-a ours; do
    for slot in 04 38; do echo "${LOGGED:-$HG2D_FRAMES_ONLY} 000000$slot 00000005 00000001 @KEPT@"; done > "$regs/$side/regs.txt"
done
echo "$HG2D_FRAMES_ONLY ${HG2D_FRAMES_SIM1:-none}" >> flown
echo "retail against ours : identical"
[ "$f" = PARIS ] || exit 0
case ${BROKEN:-} in
    missing-log) rm "$regs/ours/regs.txt" ;;
    empty-log) : > "$regs/retail-a/regs.txt" ;;
    diverged) exit 1 ;;
    failed) exit 2 ;;
    no-verdict) kill -9 $PPID ;;        # the shell that would have written it
    short-record) sed -i '2s/ [^ ]*$//' "$regs/retail-a/regs.txt" ;;
    cut-record) truncate -s -1 "$regs/retail-a/regs.txt" ;;
    repeated) sed -i '1p' "$regs/ours/regs.txt" ;;
    no-calls) sed -i '2s/ 00000005/ 00000000/g' "$regs"/*/regs.txt ;;
    bad-hash) sed -i '2s/0badcafe/0badcafg/' "$regs"/*/regs.txt ;;
    negative) sed -i '2s/ 00000005/ -0000005/g' "$regs"/*/regs.txt ;;
    retail-only) sed -i /00000038/d "$regs/ours/regs.txt" ;;
esac
exit 0
'''.replace('@KEPT@', KEPT)
MODULES = '#!/bin/bash\ncase $1 in modules-of) echo SOUND ADVDRV ;; english-modules-of) echo ALERTS ;; installed-name-of) echo "$2.DLL" ;; esac\n'


def check(root, modules, **env):
    done = subprocess.run(['bash', 'tools/reg_contracts.sh', *modules], cwd=root, capture_output=True, text=True,
                          env={**os.environ, 'REG_CONTRACTS_JOBS': '1', 'REG_CONTRACTS_OUT': 'out', **env})
    return done.returncode, done.stdout + done.stderr


def main():
    with tempfile.TemporaryDirectory() as scratch:
        root = Path(scratch)
        (root / 'tools').mkdir()
        for name in ('reg_contracts.sh', 'reg_contracts.py'):
            shutil.copy(TOOLS / name, root / 'tools')
        (root / 'tools/fly_scripts.py').write_text('')
        for name, text in (('hg2d_frames.sh', FLIGHT), ('modules.sh', MODULES)):
            (root / 'tools' / name).write_text(text)
            (root / 'tools' / name).chmod(0o755)
        code, text = check(root, ['SIM1'])
        assert code == 0 and 'compared: SIM1+0x04 SIM1+0x38' in text, text
        for broken, says in (('missing-log', 'no register log'), ('empty-log', 'no register log'), ('diverged', 'DIVERGED'),
                             ('failed', 'NO-VERDICT'), ('no-verdict', 'no verdict'), ('retail-only', 'not called in ours'),
                             ('short-record', 'BAD RECORD'), ('cut-record', 'BAD RECORD'), ('repeated', 'BAD RECORD'), ('no-calls', 'BAD RECORD'),
                             ('bad-hash', 'BAD RECORD'), ('negative', 'BAD RECORD')):
            code, text = check(root, ['SIM1'], BROKEN=broken)
            assert code == 1 and says in text, (broken, code, text)
            print(f'{broken}: exit 1')
        code, text = check(root, ['SIM1'], LOGGED='OTHER')
        assert code == 1 and 'NOTHING COMPARED' in text, text
        print('no slot: exit 1')
        logs = [str(root / 'out/SIM1/PARIS' / side / 'regs.txt') for side in ('retail-a', 'ours')]
        for args, want in ((logs, 0), (logs + logs[:1], 1), ([], 1)):
            done = subprocess.run(['python3', '-B', 'tools/reg_contracts.py', *args], cwd=root, capture_output=True)
            assert done.returncode == want, (args, done)
        print('an unpaired log: exit 1')
        (root / 'flown').unlink()
        for name in ('NOPE', '', 'SOUND ADVDRV'):
            code, text = check(root, [name])
            assert code == 2 and 'no module' in text and not (root / 'flown').exists(), (name, code, text)
        print('unknown module: exit 2, no flight')
        code, text = check(root, [])
        assert code == 0 and 'NOT CHECKED' in text and '=== ALERTS' not in text and '=== ADVDRV' not in text, text
        flown = set((root / 'flown').read_text().splitlines())
        assert flown == {'SOUND none', f'SIM1 {root.resolve()}/bin/SIM1.sim'}, flown
        print('unbroken, and the default list with SIM1: exit 0')


if __name__ == '__main__':
    main()
