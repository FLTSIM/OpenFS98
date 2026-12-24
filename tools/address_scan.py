"""The modules the 446 patch changes, and every retail address our tree writes down. Shared by address_map.py and check_layout.py; knows neither."""
import collections, functools, os, re
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MODULES = {m: f'Modules/{m}.DLL' for m in 'ADVDRV CONTROLS FE G3D HG2D MAIN PANELS SOUND WINMSG'.split()} | {'MULTIP': 'Modules/multip.dll', 'HOST': 'FLTSIM98.EXE'}
# files whose numbers are no addresses of these modules, though some lie in a module's range
SKIP = re.compile(r'src/mdl/images/|src/sim1/sim1_data\.inc|src/simsui/simsui_image\.inc|tools/stage_scenery\.py|tools/(address_scan|check_layout|check_delta_446)\.py')     # data; Setup.exe; the tools for the patch
NUMBERS = {('src/demo/demo.c', 0x418938): 'a factor', ('src/host/host.c', 0x20746d66): "'fmt '",
           **{('src/main/main_image.inc', n): 'image data' for n in (0x404040, 0x1000ffa6, 0x10020000)}}
# 0x..., with or without u, or the bare digits that a macro pastes or a table holds
HEX = re.compile(r'(?<![0-9A-Za-z_.])(?:0[xX]([0-9a-fA-F]{6,8})(?:[uUlL]*)|([0-9a-f]{6}|[0-9a-f]{8}))(?![0-9A-Za-z_])')


@functools.cache
def numbers():
    """{number: {(file, line, as written, text of the line)}} of src/, include/, tools/ and cmake/, without comments."""
    out = collections.defaultdict(set)
    for top in ('src', 'include', 'tools', 'cmake'):
        for d, _, names in os.walk(f'{ROOT}/{top}'):
            for n in names:
                f = os.path.relpath(f'{d}/{n}', ROOT)
                if not re.search(r'\.(c|h|S|inc|def|rc|py|sh|json|txt|cmake)$', n) or SKIP.match(f): continue
                t = open(f'{ROOT}/{f}', errors='replace').read()
                if re.search(r'\.(c|h|S|inc|rc)$', n): t = re.sub(r'//.*', '', re.sub(r'/\*.*?\*/', lambda m: '\n' * m[0].count('\n'), t, flags=re.S))
                if n.endswith(('.py', '.sh', '.cmake')): t = re.sub(r'^\s*#.*', '', t, flags=re.M)
                for i, l in enumerate(t.split('\n'), 1):
                    for m in HEX.finditer(l):
                        v = int(m[1] or m[2], 16)
                        if (f, v) not in NUMBERS: out[v].add((f, i, m[0] if m[1] else '0x' + m[2], ' '.join(l.split())))
    return out


def scan(sections):
    """{address: {(file, line, as written, text of the line)}} for the addresses inside these (start, end) pairs."""
    return {a: w for a, w in numbers().items() if any(lo <= a < hi for lo, hi in sections)}
