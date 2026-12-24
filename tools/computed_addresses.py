"""The addresses the sources in src/ compute: a data image plus an offset, whatever the source calls it. address_scan.py cannot see them.

computed(module, start) compiles the module's sources as cmake/steps/all.cmake does and reads the relocations against its data image,
which stands for retail's .data at `start`: {address: {(file, line, '', text of the line)}}, and how many lead to each other object
in the image's section (the compiler names a static object by section and offset; the symbols say which one it is).
An address outside .data is the start of an indexed run, or the compiler moved it there: it says nothing about one place. A number
past the whole section is one of these too; one inside the section belongs to the object that the symbols put there.
It does not see: an offset known only at run time (its table's start is seen), an access that the optimiser removed or that goes
through a pointer (the host's runtime, src/host/runtime), an image of something else than .data, and the harnesses, whose offsets
start at a loaded module.
"""
import bisect, collections, os, re, shlex, struct, subprocess, sys, tempfile
sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from module_flags import FLAGS
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GCC = 'i686-w64-mingw32-gcc'


def compiled(module):
    """[(source, its flags)] from the build's one recipe that makes the module."""
    name = module.lower(); makes = r'-c src/host/host\.c ' if name == 'host' else rf'-o bin/{module}\.DLL '
    with open(ROOT + '/cmake/steps/all.cmake') as f: recipe, = re.findall(rf'\[==\[{GCC} (.*{makes}.*)\]==\]', f.read())
    words = shlex.split(recipe.replace('@MODULE_FLAGS@', ' '.join(FLAGS)))
    # the shared image is a pointer; without this the same source has the image itself
    flags = [w for w in words if re.match(r'-(std|O|f|I|D|W(?!l)|m)', w) and w != '-DHOST_IMAGE_SHARED']
    return [(w, flags) for w in words if re.fullmatch(rf'src/{name}/\w+\.c', w)]


def relocations(path):
    """(section, offset, distance into the image, the object if it is not the image) of each reference to the image or its section."""
    with open(path, 'rb') as f: d = f.read()
    _, n, _, table, count, optional, _ = struct.unpack_from('<HHIIIHH', d); strings = table + 18 * count; symbols = {}; i = 0
    text = lambda b, base: d[base + struct.unpack('<I', b[4:])[0]:].split(b'\0', 1)[0] if b[:4] == bytes(4) else b.rstrip(b'\0')
    while i < count:
        o = table + 18 * i; value, section, _, _, more = struct.unpack_from('<IhHBB', d, o + 8); symbols[i] = text(d[o:o + 8], strings).decode(), value, section; i += 1 + more
    images = [s for s in symbols.values() if re.fullmatch(r'_(s_)?[a-z0-9]+_image', s[0]) and s[0] != '_fs98_host_rt_image']
    if not images: return                                         # this source has no reference to it
    image, = images; whole = struct.unpack_from('<I', d, 20 + optional + 40 * image[2] - 24)[0] if image[2] else 0
    end = next((v for s, v, _ in symbols.values() if s == image[0] + '_end'), 0)
    objects = [(0, '_(no symbol)')] + sorted(((v, s) for s, v, n in symbols.values() if n == image[2] > 0 and s[0] == '_'), key=lambda x: (x[0], not x[1].endswith('_end'))); starts = [v for v, _ in objects]
    for i in range(n):
        o = 20 + optional + 40 * i; size, start, relocs, _, many, _, flags = struct.unpack_from('<IIIIHHI', d, o + 16); name = d[o:o + 8].rstrip(b'\0').decode()
        if name[0] == '/': continue                               # debug information
        first = 0
        if flags & 0x01000000: many = struct.unpack_from('<I', d, relocs)[0]; first = 1      # more than 65535
        for at, symbol, kind in (struct.unpack_from('<IIH', d, relocs + 10 * r) for r in range(first, many)):
            s = symbols[symbol]; to = struct.unpack_from('<I', d, start + at)[0]
            if kind == 6 and s == image: yield name, at, to, None
            elif kind == 6 and s[0][0] == '.' and s[2] == image[2] > 0: yield name, at, to - image[1], None if image[1] <= to < end or to >= whole else objects[bisect.bisect_right(starts, to) - 1][1]


def use(source, line):
    """addr2line's file:line as address_scan.py's (file, line, '', text); a pointer in the image has no line."""
    file, _, n = line.split(' ')[0].rpartition(':')
    if not n.isdigit() or n == '0': return source, 0, '', 'a pointer in the image'
    with open(os.path.join(ROOT, file), errors='replace') as f: return os.path.relpath(os.path.join(ROOT, file), ROOT), int(n), '', ' '.join(f.read().split('\n')[int(n) - 1].split())


def computed(module, start):
    out = {}; n = 0; others = collections.Counter()
    with tempfile.TemporaryDirectory() as work:
        for source, flags in compiled(module):
            subprocess.run([GCC, *flags, '-w', '-g', '-c', source, '-o', f'{work}/o'], cwd=ROOT, check=True)
            found = list(relocations(f'{work}/o')); others.update(o[1:] for *_, o in found if o); found = [x[:3] for x in found if not x[3]]; n += len(found)
            for section in {s for s, _, _ in found}:
                mine = [(at, to) for s, at, to in found if s == section]
                lines = subprocess.run(['i686-w64-mingw32-addr2line', '-e', f'{work}/o', '-j', section], input='\n'.join(hex(at) for at, _ in mine), capture_output=True, text=True, check=True).stdout.split('\n')
                for (at, to), l in zip(mine, lines): out.setdefault((start + to) & 0xffffffff, set()).add(use(source, l))
    if not n: sys.exit(f'{module}: no reference to its data image')
    return out, others
