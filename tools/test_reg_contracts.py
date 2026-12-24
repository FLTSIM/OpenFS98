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
CALL = '00050000 00050000 ' + '00000001 00000001 %s %s ' + ' '.join(['00000003 00000003'] * 7)     # the way out, eax, ecx in and out, the rest
# +0x40 with an area rebuild: FACIL (2) calls FE (3, which frees) and frees (5) before it returns to 1.  @..@ differs between the sides.
NESTED = ['I 4 3 214 ' + CALL % ('7', '1111'), 'C 3 2 40 ' + CALL % ('7', '1111'), 'I 5 2 214 ' + CALL % ('7', '2222'),
          'I 2 1 2c ' + CALL % ('7', '@a@'), 'C 1 0 40 ' + CALL % ('7', '@a@')]
# +0x30 with no areas: edx is what FACIL left as well.
NO_AREAS = [line + (CALL % ('7', '7')).replace('00000003 00000003', '00000003 @a@', 1) for line in ('I 7 6 2c ', 'C 6 0 30 ')]
HALF = 'C 1 0 68 ' + CALL % ('@b@0000', '@b@0008')
FLIGHT = r'''#!/bin/bash
f=$(basename "$1" .STN); f=${f##*\\}; regs=$HG2D_FRAMES_OUT
mkdir -p "$regs"/{retail-a,ours}
for side in retail-a ours; do
    for slot in ${SLOTS:-04 38}; do
        keep="C 9 0 $slot @K@"; first=$keep; second=$keep
        case $slot in 40) first='@NESTED@'; second= ;; 68) first='@HALF@' ;; 30) first='@NO_AREAS@' ;; esac
        [ "$HG2D_FRAMES_ONLY" != FE ] || printf '%s\n' "$first" ${second:+"$second"} "$keep" "$keep" "$keep" >> "$regs/$side/regcalls.txt"
        echo "${LOGGED:-$HG2D_FRAMES_ONLY} 000000$slot 00000005 00000001 @KEPT@"; done > "$regs/$side/regs.txt"
done
[ "$HG2D_FRAMES_ONLY" != FE ] || { sed -i 's/@a@/aaaa/g; s/@b@/034d/g' "$regs/retail-a/regcalls.txt"; sed -i 's/@a@/bbbb/g; s/@b@/0000/g' "$regs/ours/regcalls.txt"; }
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
    lost-call) sed -i '2s/ 00000005/ 00000004/g' "$regs/ours/regs.txt" ;;
    bad-hash) sed -i '2s/0badcafe/0badcafg/' "$regs"/*/regs.txt ;;
    negative) sed -i '2s/ 00000005/ -0000005/g' "$regs"/*/regs.txt ;;
    retail-only) sed -i /00000038/d "$regs/ours/regs.txt" ;;
    no-call-log) rm "$regs"/*/regcalls.txt ;;
    one-call-log) rm "$regs/retail-a/regcalls.txt" ;;
    value) sed -i '/^C 1 0 40/s/bbbb/bbbc/' "$regs/ours/regcalls.txt" ;;
    nested) sed -i '/^C 1 0 40/s/bbbb/2222/' "$regs/ours/regcalls.txt" ;;            # what FACIL's own free left
    no-areas) sed -i '/^C 6 0 30/s/bbbb/aaaa/' "$regs/ours/regcalls.txt" ;;          # retail's number, not FACIL's
    half) sed -i 's/00000008/034d0008/' "$regs/ours/regcalls.txt" ;;                    # retail's number, not the caller's high half
    constant) sed -i '1s/ 7 7 / 7 1 /' "$regs/ours/regcalls.txt" ;;
    exit) sed -i '1s/00050000/00060000/2' "$regs/ours/regcalls.txt" ;;
    order) sed -i '1{h;d};$G' "$regs/ours/regcalls.txt" ;;
    call-missing) sed -i 1d "$regs"/*/regcalls.txt ;;
    ours-only) sed -i /00000038/d "$regs/retail-a/regs.txt" ;;
    ours-only-elsewhere) sed '2s/SIM1/G3D/' "$regs/ours/regs.txt" > "$regs/x"; mv "$regs/x" "$regs/ours/regs.txt"; sed -i 2d "$regs/retail-a/regs.txt" ;;
esac
exit 0
'''.replace('@KEPT@', KEPT).replace('@K@', CALL % (7, 7)).replace('@NESTED@', '\n'.join(NESTED)).replace('@HALF@', HALF).replace('@NO_AREAS@', '\n'.join(NO_AREAS))
MODULES = '#!/bin/bash\ncase $1 in modules-of) echo SOUND FE CHAIN WINDOW ADVDRV ;; english-modules-of) echo ALERTS ;; installed-name-of) echo "$2.DLL" ;; esac\n'


NINE = '28 2c 40 54 60 68 6c'
LATE = '20 34 38 3c 40 48 84'      # WINDOW's, the last six only after pass 330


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
                             ('failed', 'NO-VERDICT'), ('no-verdict', 'no verdict'), ('retail-only', 'not called in ours'), ('ours-only', 'not called in retail'), ('lost-call', 'CALLS 5, ours 4'),
                             ('short-record', 'BAD RECORD'), ('cut-record', 'BAD RECORD'), ('repeated', 'BAD RECORD'), ('no-calls', 'BAD RECORD'),
                             ('bad-hash', 'BAD RECORD'), ('negative', 'BAD RECORD')):
            code, text = check(root, ['SIM1'], BROKEN=broken)
            assert code == 1 and says in text, (broken, code, text)
            print(f'{broken}: exit 1')
        code, text = check(root, ['FE'], SLOTS=NINE + ' 30')
        assert code == 0 and '+0x30 edx, 1 differ: left (0000aaaa, ours 0000bbbb)' in text and '+0x40 ecx, 1 differ: left (0000aaaa, ours 0000bbbb)' in text and '+0x68 ecx, 1 differ: half (034d0008, ours 00000008)' in text, text
        for broken, says in (('no-call-log', 'no register log'), ('one-call-log', 'only one of'), ('value', 'VALUES ecx'), ('nested', '(left): 0000aaaa, ours 00002222'),
                             ('half', '(half): 034d0008, ours 034d0008'), ('no-areas', 'edx, call 35 (left): 0000aaaa, ours 0000aaaa'), ('constant', 'VALUES ecx'),
                             ('exit', 'VALUES exit'), ('order', 'other calls'), ('call-missing', 'not the calls of')):
            code, text = check(root, ['FE'], SLOTS=NINE + ' 30', BROKEN=broken)
            assert code == 1 and says in text, (broken, code, text)
            print(f'FE {broken}: exit 1')
        code, text = check(root, ['SIM1'], BROKEN='ours-only-elsewhere')
        assert code == 0 and 'G3D' not in text, text
        print("a slot of another module, called by ours only: exit 0")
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
        for module, slots in (('FE', NINE), ('CHAIN', '1c'), ('WINDOW', LATE)):
            assert check(root, [module], SLOTS=slots)[0] == 0
            for slot in slots.split():
                code, text = check(root, [module], SLOTS=slots.replace(slot, '04'))
                assert code == 1 and f'REQUIRED, not compared: {module}+0x{slot}' in text, text
        assert check(root, ['WINDOW'], SLOTS='20', REG_CONTRACTS_PASSES='300')[0] == 0
        assert check(root, ['FE'], REG_CONTRACTS_RUNS='PARIS:controls')[0] == 0
        print('check-required: exit 1 for each required slot left out, on the default flights only')
        (root / 'flown').unlink()
        code, text = check(root, [], SLOTS=f'{NINE} 1c {LATE}'.replace(' 40', '', 1))
        assert code == 0 and 'NOT CHECKED' in text and '=== ALERTS' not in text and '=== ADVDRV' not in text, text
        flown = set((root / 'flown').read_text().splitlines())
        assert flown == {'SOUND none', 'FE none', 'CHAIN none', 'WINDOW none', f'SIM1 {root.resolve()}/bin/SIM1.sim'}, flown
        print('unbroken, and the default list with SIM1: exit 0')


if __name__ == '__main__':
    main()
