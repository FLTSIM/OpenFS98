#!/usr/bin/env python3
"""Story 1.9i1: MULTIP's 32 stack and register shims exist only in the retail build.

  python3 -B tools/check_multip_gates.py              the naked functions of the retail, native-body and ABI-off
                                                      builds, each as shipped and as the test build
  python3 -B tools/check_multip_gates.py --self-test  the same check with one gate moved, then with a naked function in the
                                                      shipped build only: each must fail
"""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

import module_flags

ROOT = Path(__file__).resolve().parents[1]
SHIMS = ''' app_dispatch command_callback control_callback control_changes control_publish handle_1013 handle_1019 init_callback
 interval_callback lobby_apply lobby_host lobby_join lobby_start lobby_start_connection maintenance_callback message_1000
 message_1014 message_1018 message_1019 model_send_callback options_sync player_create_local player_start receive_callback
 receive_dispatch selection_follow session_complete session_toggle shutdown_callback state_publish sync_callback
 texture_send_callback'''.split()
NAKED = re.compile(r'__attribute__\s*\(\(naked\b[^;{]*?\bmultip_(\w+)\s*\(')


def naked(source, *options):
    text = subprocess.run(['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-E', '-P', *options, str(source / 'multip.c')], check=True, capture_output=True, text=True).stdout
    if text.count('naked') != len(NAKED.findall(text)):
        sys.exit('a naked function this check does not recognise')
    return sorted(NAKED.findall(text))


def check(source):
    include = '-I' + str(ROOT / 'include')
    with tempfile.TemporaryDirectory() as temp:
        shutil.copytree(ROOT / 'include', temp, dirs_exist_ok=True)
        (Path(temp) / 'fs98/retail_abi.h').write_text('')    # a copy, since abi.h includes its own neighbour
        builds = {'retail': (SHIMS, include), 'native bodies': ([], include, '-DMULTIP_NATIVE_BODIES'), 'ABI off': ([], '-I' + temp)}
        want, found = {}, {}
        for name, (shims, *options) in builds.items():
            for test, define in (('', ()), (' (test build)', ('-DMULTIP_DIFFTEST',))):
                want[name + test], found[name + test] = shims, naked(source, *options, *define)
    for name in want:
        extra, missing = set(found[name]) - set(want[name]), set(want[name]) - set(found[name])
        print(f'MULTIP {name}: {len(found[name])} naked functions'
              + (f'; unexpected {sorted(extra)}' if extra else '') + (f'; missing {sorted(missing)}' if missing else ''))
    return found == want


if sys.argv[1:] == ['--self-test']:
    if not check(ROOT / 'src/multip'):
        sys.exit('self-test: the clean source fails')
    for name, old, new in (('multip_toggle.inc', 'defined(MULTIP_RETAIL_SHIMS)', 'defined(FS98_RETAIL_ABI)'),
                           ('multip_toggle.inc', '#if defined(MULTIP_RETAIL_SHIMS)', '#ifndef MULTIP_DIFFTEST\n__attribute__((naked)) void '
                            'multip_shipped_only(void) { __asm__("ret"); }\n#endif\n#if defined(MULTIP_RETAIL_SHIMS)')):
        with tempfile.TemporaryDirectory() as temp:
            shutil.copytree(ROOT / 'src/multip', temp, dirs_exist_ok=True)
            path = Path(temp) / name
            text = path.read_text()
            assert text.count(old) == 1
            path.write_text(text.replace(old, new))
            if check(Path(temp)):
                sys.exit(f'self-test: not reported: {new}')
    sys.exit(print('self-test: PASS'))
elif sys.argv[1:]:
    sys.exit(__doc__)
sys.exit(0 if check(ROOT / 'src/multip') else 1)
