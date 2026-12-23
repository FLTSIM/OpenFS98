#!/usr/bin/env python3
"""Break the VIEWS and SIMSUI float-to-integer adapters and fs98/ftol.h: ftoldiff must differ on every one."""
import sys
sys.dont_write_bytecode = True
import os
import subprocess
import break_select
import break_verdict as bv
import build_ftoldiff

VIEWS, SIMSUI, HEADER = 'src/views/views_runtime.c', 'src/simsui/simsui_textart.c', 'include/fs98/ftol.h'
VIEWS_OFF, SIMSUI_OFF = '    return fs98_ftol(value);', '    return (int32_t)fs98_ftol(value);'
ROUND = 'value + (value < 0 ? -0.5L : 0.5L)'
BREAKS = [
    ('views-off-leak', 'views', 'off', VIEWS, VIEWS_OFF, '    __asm__ volatile("fld1");' + VIEWS_OFF),
    ('views-off-pop', 'views', 'off', VIEWS, VIEWS_OFF, '    __asm__ volatile("fstp %st(0)");' + VIEWS_OFF),
    ('views-off-32bit', 'views', 'off', VIEWS, VIEWS_OFF, '    return (int32_t)fs98_ftol(value);'),
    ('views-off-round', 'views', 'off', VIEWS, VIEWS_OFF, '    return fs98_ftol(' + ROUND + ');'),
    ('views-off-control', 'views', 'off', VIEWS, VIEWS_OFF,
     '    uint16_t control = 0xf7f; int64_t result = fs98_ftol(value); __asm__ volatile("fldcw %0" : : "m"(control)); return result;'),
    ('simsui-off-leak', 'simsui', 'off', SIMSUI, SIMSUI_OFF, '    __asm__ volatile("fld1");' + SIMSUI_OFF),
    ('simsui-off-round', 'simsui', 'off', SIMSUI, SIMSUI_OFF, '    return (int32_t)fs98_ftol(' + ROUND + ');'),
    ('views-on-double-load', 'views', 'on', VIEWS, '"fldt %3\\n\\tcall', '"fldt %3\\n\\tfldt %3\\n\\tcall'),
    ('simsui-on-double-load', 'simsui', 'on', SIMSUI, '"fldt %1\\n\\tcall', '"fldt %1\\n\\tfldt %1\\n\\tcall'),
    ('header-indefinite', 'views', 'off', HEADER, 'return INT64_MIN;', 'return 0;'),
    ('header-bound', 'views', 'off', HEADER, 'value < 9223372036854775808.0L', 'value < 4611686018427387904.0L'),
]


def run(name, module, abi, edit=None):
    exe = build_ftoldiff.build(build_ftoldiff.OUTPUT / 'breaks' / name, module, abi, edit)
    done = subprocess.run(['wine', str(exe)], capture_output=True, text=True, timeout=300, env={**os.environ, 'WINEDEBUG': '-all'})
    (exe.parent / 'result.log').write_text(done.stdout + done.stderr)
    return done


def main():
    break_select.Sel('ftol_breaks.py', '(no arguments)').none()
    lane = bv.lane('ftol')
    for module, abi in build_ftoldiff.BUILDS:
        done = run(f'unbroken-{module}-{abi}', module, abi)
        if not lane.clean(done.returncode, done.stdout, done.stderr):
            raise SystemExit(f'unbroken {module}, ABI {abi}: exit {done.returncode}\n{done.stdout}{done.stderr}')
    caught = 0
    for name, module, abi, *edit in BREAKS:
        done = run(name, module, abi, edit)
        word = lane.word(done.returncode, done.stdout, done.stderr)
        caught += word == 'caught'
        print(f'{name}: {word}', flush=True)
    print(f'{caught}/{len(BREAKS)} caught')
    return bv.runner_exit(caught, len(BREAKS))


if __name__ == '__main__':
    sys.exit(main())
