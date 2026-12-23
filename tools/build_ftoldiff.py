#!/usr/bin/env python3
"""Build tools/difftest/ftoldiff.c around the real VIEWS and SIMSUI adapters, with the retail ABI and without.

    python3 -B tools/build_ftoldiff.py      bin/ftol-diff/{views,simsui}-{on,off}.exe

Each build is made in its own copy of the sources; without the ABI that copy's fs98/retail_abi.h is empty."""
import sys
sys.dont_write_bytecode = True
import re
import shutil
import subprocess
from pathlib import Path
import module_flags

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / 'bin/ftol-diff'
BUILDS = [(module, abi) for module in ('views', 'simsui') for abi in ('on', 'off')]


def build(tree, module, abi, edit=None):
    """The harness's path; edit is (file, before, after) for tools/ftol_breaks.py."""
    shutil.rmtree(tree, ignore_errors=True)
    for part in ('include/fs98', 'src/' + module):
        shutil.copytree(ROOT / part, tree / part)
    (tree / 'tools/difftest').mkdir(parents=True)
    for name in ('ftoldiff.c', 'argcount.h'):
        shutil.copy(ROOT / 'tools/difftest' / name, tree / 'tools/difftest')
    if abi == 'off':
        (tree / 'include/fs98/retail_abi.h').write_text('')
    if edit:
        path, before, after = edit
        text = (tree / path).read_text()
        if text.count(before) != 1:
            raise SystemExit(f'{path}: text not found once: {before!r}')
        (tree / path).write_text(text.replace(before, after))
    gcc = ['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-Iinclude']
    defines = ['-DFTOL_VIEWS'] if module == 'views' else []
    subprocess.run([*gcc, *defines, '-c', '-o', 'ftoldiff.o', 'tools/difftest/ftoldiff.c'], cwd=tree, check=True)
    # the rest of the module is never reached: what the unit needs of it is an empty label
    undefined = subprocess.run(['i686-w64-mingw32-nm', '-u', 'ftoldiff.o'], cwd=tree, check=True, capture_output=True, text=True).stdout
    names = re.findall(r'\S*fs98_\S*', undefined)
    (tree / 'rest.s').write_text(''.join(f'.globl "{name}"\n"{name}":\n' for name in names) + '.long 0\n')
    subprocess.run([*gcc, '-o', 'ftoldiff.exe', 'ftoldiff.o', 'rest.s', '-lgdi32'], cwd=tree, check=True)
    return tree / 'ftoldiff.exe'


if __name__ == '__main__':
    for module, abi in BUILDS:
        shutil.copy(build(OUTPUT / 'build' / f'{module}-{abi}', module, abi), OUTPUT / f'{module}-{abi}.exe')
