#!/usr/bin/env python3
"""Build isolated warning-gauge mutations and require explicit mismatches.

A compile failure, crash or timeout is a failed check, never a caught break.
The accepted source, DLL and extracted resources stay untouched.

    gauges_breaks.py [--suction] [--build-only DIR] [case...]   (environment N=scenarios, default 100)

N is the scenario count passed to gaugesdiff.exe/suctiondiff.exe; the default 100 stays pinned until the
cleanup 5a strict-count remeasurement reruns the published counts. --build-only builds each case's mutant
DLL, keeps it as DIR/<case>/mutant.dll with meta.json, and runs nothing; a case name matching nothing
exits non-zero.
"""
import break_verdict as bv
import break_select
import json
import module_flags
import os
import shutil
from pathlib import Path
import subprocess
import struct
import sys


def main():
    sel = break_select.Sel('gauges_breaks.py', '[--suction] [--build-only DIR] [CASE...]   (environment N=scenarios, default 100)')
    build_only = sel.flag('--build-only')
    build_only = Path(build_only) if build_only else None
    suction = sel.switch('--suction')
    scenario_arg = os.environ.get('N', '100')
    if not break_select.digits(scenario_arg):
        sel.die('N must be a number, got %r' % scenario_arg)
    scenarios = int(scenario_arg)
    timeout = max(30, 180 * scenarios // 20000)   # run_gaugesdiff.sh budgets 180 s for 20000 scenarios
    breaks = [
        ('failures-service', 'panel_service(0x60)', 'panel_service(0x68)'),
        ('install-service', 'panel_service(0x64)', 'panel_service(0x70)'),
        ('unmark-service', 'panel_service(0x68)', 'panel_service(0x6c)'),
        ('prepare-service', 'panel_service(0x6c)', 'panel_service(0x7c)'),
        ('update-service', 'panel_service(0x70)', 'panel_service(0x64)'),
        ('draw-service', 'panel_service(0x74)', 'panel_service(0x68)'),
        ('release-service', 'panel_service(0x7c)', 'panel_service(0x74)'),
        ('failure-indirection', 'panel_service(0x60))(*root)',
         'panel_service(0x60))(*root ^ 1)'),
        ('failure-root-address', 'warning_image.words[0x28 / 4]',
         'fs98_handle(warning_image.bytes + 0xc0)'),
        ('install-context', 'warning_image.words[0xc0 / 4], context);',
         'warning_image.words[0xc0 / 4], context ^ 1);'),
        ('root-value', 'warning_image.words[0xc0 / 4]);',
         '(warning_image.words[0xc0 / 4] ^ 1));'),
        ('return-value', 'return ((panel_two)', 'return 0 * ((panel_two)'),
        ('noop-state', 'warning_noop(void) { }',
         'warning_noop(void) { warning_image.words[0x4c / 4] ^= 1; }'),
        ('initial-data', '        DisableThreadLibraryCalls(instance);',
         '        warning_image.words[0x4c / 4] ^= 1;\n        DisableThreadLibraryCalls(instance);'),
    ]
    if suction:
        breaks = [(name, before.replace('warning_', 'suction_').replace('0xc0', '0x1d0').replace('0x28', '0x20'),
                   after.replace('warning_', 'suction_').replace('0xc0', '0x1d0').replace('0x28', '0x20'))
                  for name, before, after in breaks]
        breaks += [
            ('clamp-upper', 'value > 8.0', 'value > 9.0'),
            ('clamp-lower', 'value = 2.0;', 'value = 3.0;'),
            ('clamp-nan', '!(value >= 2.0)', 'value < 2.0'),
            ('mouse-point-step', 'suction_image.words[0x1bc / 4] + 4',
             'suction_image.words[0x1bc / 4] + 8'),
            ('mouse-point-field', 'suction_image.words[0x1bc / 4] + 4',
             'suction_image.words[0x1b8 / 4] + 4'),
            ('mouse-record', 'suction_image.bytes + 0x1d8', 'suction_image.bytes + 0x1dc'),
            ('mouse-header', 'suction_image.bytes + 0x18', 'suction_image.bytes + 0x1c'),
            ('mouse-add-service', 'panel_service(0x84)', 'panel_service(0x88)'),
            ('mouse-remove-service', 'panel_service(0x88)', 'panel_service(0x84)'),
            ('skip-install', '((panel_two)(uintptr_t)panel_service(0x64))(suction_image.words[0x1d0 / 4], context);',
             '(void)context;'),
        ]
    cases = breaks + [('bitmap', '', '')] + ([('bitmap-second', '', '')] if suction else [])
    only = sel.resolve([c[0] for c in cases])
    gauge = 'suction' if suction else 'warning'
    directory = Path('bin/gauges-diff/suction-breaks' if suction else 'bin/gauges-diff/breaks')
    directory.mkdir(parents=True, exist_ok=True)
    source = Path(f'src/gauges/{gauge}.c').read_text()
    passed = 0
    cases = [c for c in cases if c[0] in only]
    for name, before, after in cases:
        text = source
        if before:
            if before not in source:
                raise ValueError(f'{name}: mutation site missing')
            text = source.replace(before, after, 1)
        path = directory / f'{name}.c'
        path.write_text(text)
        dll = directory / f'{name}.dll'
        resource = Path(f'bin/gauges-diff/{gauge}-res.o')
        if name.startswith('bitmap'):
            data = bytearray(Path(f'bin/gauges-diff/{gauge}.res').read_bytes())
            offset = 32
            if name == 'bitmap-second':
                size, header = struct.unpack_from('<II', data, offset)
                offset = (offset + header + size + 3) & ~3
            size, header = struct.unpack_from('<II', data, offset)
            data[offset + header + 40] ^= 1  # first palette byte of the selected bitmap
            res = directory / f'{name}.res'
            res.write_bytes(data)
            resource = directory / f'{name}-res.o'
            subprocess.run(['i686-w64-mingw32-windres', '-J', 'res', '-O', 'coff',
                            str(res), str(resource)], check=True)
        subprocess.run([
            'i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-Iinclude', '-Isrc/gauges', '-Ibin/gauges-diff', '-shared', '-nostdlib',
            '-Wl,--entry=_DllMain@12', '-Wl,--disable-dynamicbase',
            '-Wl,--disable-nxcompat', '-Wl,--image-base=' + ('0x32010000' if suction else '0x32000000'),
            '-o', str(dll), str(path), f'src/gauges/{gauge}.def', str(resource),
            '-lkernel32'], check=True, capture_output=True, text=True)
        if build_only:
            kept = build_only / name
            kept.mkdir(parents=True, exist_ok=True)
            shutil.copy(dll, kept / 'mutant.dll')
            (kept / 'meta.json').write_text(json.dumps({'name': name, 'gauge': gauge}, sort_keys=True))
            passed += 1
            continue
        run = subprocess.run(['wine', 'bin/gauges-diff/' + ('suctiondiff.exe' if suction else 'gaugesdiff.exe'), str(scenarios), str(dll)],
                             capture_output=True, text=True, timeout=timeout)
        output = run.stdout + run.stderr
        caught = bv.lane('gauges').caught(run.returncode, run.stdout, run.stderr)   # the bare `initial data/bitmap` line is uncredited (5d)
        (directory / f'{name}.log').write_text(output)
        print(f'{name}: {"caught" if caught else "FAILED"}', flush=True)
        if not caught:
            raise RuntimeError(f'{name}: exit {run.returncode}\n{output}')
        passed += 1
    if build_only:
        print(f'{passed} mutants built into {build_only}')
        return
    print(f'{passed} deliberate gauge breaks at {scenarios} scenarios each, all caught')


if __name__ == '__main__':
    main()
