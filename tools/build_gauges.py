#!/usr/bin/env python3
"""Build the complete gauge collection and a metadata-only harness include."""
import check_data_image
import module_flags
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import time

ROOT = Path('bin/gauges-all')
MANIFEST = Path('src/gauges/gauges_manifest.json')
IMAGE_FILES = ('layout.h', 'data.inc', 'rdata.inc', 'rebind.inc')


# the gauges whose manifest row carries an rdata= window
WINDOWED = {r['module'] for r in check_data_image.read_manifest('tools/data_images.txt') if isinstance(r, dict) and r['rdata'] and r['ours'].startswith('bin/gauges-all/Gauges/')}


def build(item):
    index, gauge = item
    directory = ROOT / gauge['name']
    output = ROOT / 'Gauges' / gauge['installed']
    # the hand-written gauge, src/gauges/<name>.c, over its committed image (src/gauges/images/<NAME>/)
    source = Path('src/gauges') / (gauge['name'].lower() + '.c')
    image = Path('src/gauges/images') / gauge['name']
    # gauge.h emits the end marker of gauge_rdata only for a gauge with an rdata= window in tools/data_images.txt; the stamp changes only when that does
    marker = directory / 'rdata_marker'
    wanted = '1\n' if gauge['name'] in WINDOWED else '0\n'
    if not marker.exists() or marker.read_text() != wanted:
        marker.write_text(wanted)
    dependencies = [source, marker, directory / 'gauge.def', directory / 'gauge.res', *(image / file for file in IMAGE_FILES),
                    Path('src/gauges/gauge.h'), Path('include/fs98/arena.h'), Path('include/fs98/image_end.h'), Path('include/fs98/abi.h'), Path('include/fs98/retail_abi.h'), module_flags.TOOLCHAIN]
    if output.exists() and output.stat().st_mtime >= max(path.stat().st_mtime for path in dependencies):
        return gauge['name'] + ' up to date'
    resource = directory / 'resource.o'
    subprocess.run(['i686-w64-mingw32-windres', '-J', 'res', '-O', 'coff',
                    str(directory / 'gauge.res'), str(resource)], check=True, capture_output=True)
    # a cast or assignment to double rounds, as retail's stores do
    command = ['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-Werror', '-std=gnu99', '-O2', '-Wall', '-Wextra',
               '-Wno-unused-function', '-Wno-unused-label',
               '-fno-asynchronous-unwind-tables', *(['-DGAUGE_RDATA_END'] if wanted == '1\n' else []), '-Iinclude', '-Isrc/gauges', f'-I{image}', '-shared', '-nostdlib',
               '-Wl,--entry=_DllMain@12', '-Wl,--disable-dynamicbase', '-Wl,--disable-nxcompat',
               f'-Wl,--image-base={0x30000000 + index * 0x200000:#x}', '-o', str(output),
               str(source), str(directory / 'gauge.def'), str(resource),
               '-luser32', '-lkernel32', '-lmsvcrt', '-lgcc']
    run = subprocess.run(command, capture_output=True, text=True)
    (directory / 'build.log').write_text(run.stdout + run.stderr)
    if run.returncode:
        raise RuntimeError(f'{gauge["name"]}: {run.stderr}')
    return gauge['name'] + ' built'


def harness_include(gauges):
    lines = ['/* Generated gauge ABI metadata; no retail payload. */']
    for index, gauge in enumerate(gauges):
        lines.append(f'static const struct function_spec functions_{index}[] = {{')
        for function in gauge['functions']:
            lines.append(f'{{0x{function["rva"]:x}, {function["args"]}, {function["fp"]}, {function["pointer"]}, {int(function["is_void"])}, {int(function["arg_pointer"])}}},')
        lines.append('};')
        for field in ['relocs', 'float_slots', 'print_slots', 'bitmaps', 'indirect_slots', 'int_slots']:
            if field == 'relocs':
                values = [offset for offset, target in gauge[field]]
            elif field == 'int_slots':   # (offset, width) pairs
                values = [value for slot in gauge.get(field, []) for value in slot]
            elif field == 'bitmaps':
                values = [value for bitmap in gauge[field] for value in bitmap]
            else:
                values = gauge[field]
            lines.append(f'static const uint32_t {field}_{index}[] = {{' + ','.join(str(value) for value in values or [0]) + '};')
    lines.append('static const struct module_spec modules[] = {')
    for index, gauge in enumerate(gauges):
        lines.append('{' + f'"{gauge["name"]}", "{gauge["installed"]}", '
                     f'0x{gauge["base"]:x}, {gauge["data_size"]}, {gauge["imports"]}, {gauge["linkage"]}, {gauge["header"]}, '
                     f'functions_{index}, {len(gauge["functions"])}, '
                     f'relocs_{index}, {len(gauge["relocs"])}, '
                     f'float_slots_{index}, {len(gauge["float_slots"])}, '
                     f'print_slots_{index}, {len(gauge["print_slots"])}, '
                     f'bitmaps_{index}, {len(gauge["bitmaps"])}, '
                     f'indirect_slots_{index}, {len(gauge["indirect_slots"])}, '
                     f'int_slots_{index}, {len(gauge.get("int_slots", []))}' + '},')
    lines.append('};')
    (ROOT / 'all_gauges.inc').write_text('\n'.join(lines) + '\n')
    panels = ['/* Generated callback pointer pairs for whole-PANELS comparison. */']
    for index, gauge in enumerate(gauges):
        pairs = [(int(offset), target) for offset, target in gauge['code_pointers'].items()]
        if len(pairs) > 64:
            raise ValueError('increase the PANELS gauge code-pointer capacity')
        panels.append(f'static const uint32_t code_offsets_{index}[] = {{' + ','.join(str(offset) for offset, target in pairs) + '};')
        panels.append(f'static const uint32_t code_rvas_{index}[] = {{' + ','.join(str(target) for offset, target in pairs) + '};')
        mask = [int(offset in gauge['pointer_words']) for offset in range(0, gauge['data_size'], 4)]
        panels.append(f'static const uint8_t pointer_mask_{index}[] = {{' + ','.join(str(value) for value in mask) + '};')
    panels.append('static const struct gauge_spec gauge_specs[] = {')
    for index, gauge in enumerate(gauges):
        panels.append('{' + f'"{gauge["installed"]}", {gauge["data_size"]}, {gauge["linkage"]}, '
                      f'code_offsets_{index}, code_rvas_{index}, {len(gauge["code_pointers"])}, pointer_mask_{index}' + '},')
    panels.append('};')
    (ROOT / 'all_panels.inc').write_text('\n'.join(panels) + '\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    gauges = json.loads(MANIFEST.read_text())
    (ROOT / 'Gauges').mkdir(exist_ok=True)
    harness_include(gauges)
    start = time.monotonic()
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for result in pool.map(build, enumerate(gauges)):
            print(result, flush=True)
    print(f'{len(gauges)} gauges ready in {time.monotonic() - start:.1f}s')


if __name__ == '__main__':
    main()
