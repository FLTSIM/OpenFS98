#!/usr/bin/env python3
"""Break tools/difftest/mfctest.c, a test-only MFC42.DLL, one edit at a time: mfcdiff must count differences on every one. The
`order-` rows edit mfcdiff.c instead, so that both sides change alike, but only when ours runs first. The REAL_BREAKS rows run mode
`real` (mfctest.c built with -DFS98MFC_REAL); the runner starts itself again under `xvfb-run`, for a display of its own.

    python3 -B tools/mfc_breaks.py [N] [name...]

Needs bin/mfc-diff/mfcdiff.exe, cd/mfc42.dll and xvfb-run. Before the breaks, the DLL without an edit must give 0 differences with all its ordinals
called, and four builds that do not reach or run what they claim must fail the run. A break counts only if the harness exits 1 with a non-zero
`N differ` and names the area the break is in (`DIFFER ... <area>:`).
"""
import sys
sys.dont_write_bytecode = True
import os
import re
import shutil
import subprocess
from pathlib import Path
import break_select
import break_verdict as bv
import module_flags

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / 'bin/mfc-diff'
SOURCE = ROOT / 'tools/difftest/mfctest.c'
HARNESS = ROOT / 'tools/difftest/mfcdiff.c'
SELECT = break_select.Sel('mfc_breaks.py', '[N] [name...]')

RESULT = '    return result;\n}\n\n'


def after(function, code):
    """run `code` between the CD copy's return and ours"""
    return function, RESULT, '    ' + code + '\n' + RESULT


STRING = '(M32(self) - 12)'
COPY = '((void (*)(uint32_t, uint32_t, uint32_t))M32(%s + 0xd0150))(self, self, 4);'        # through a copy's import slot of memmove
# (name, area, (function, old, new)); the edit is made in that function only. Without a function it is made in mfcdiff.c
BREAKS = [
    ('result-return', 'result', after('fs98mfc_4083_is_kind_of', 'result = !result;')),
    ('result-hidden', 'result', after('fs98mfc_924_cstring_plus_text', 'result = string;')),
    ('result-hidden-text', 'heap', after('fs98mfc_924_cstring_plus_text', 'if (M32(M32(to) - 8)) M32(M32(to)) ^= 1;')),
    ('object-field', 'object', after('fs98mfc_567_wnd', 'M32(self + 0x20) = 1;')),
    ('heap-references', 'heap', after('fs98mfc_537_cstring_text', 'if (M32(M32(self) - 8)) M32(' + STRING + ')++;')),
    ('heap-byte', 'heap', after('fs98mfc_860_cstring_assign_text', 'if (M32(M32(self) - 8)) *(uint8_t *)M32(self) ^= 0x20;')),
    ('heap-missing-free', 'heap', ('fs98mfc_800_cstring_delete', '    CALL(800', '    if (M32(' + STRING + ') == 1) { M32(' + STRING + ')--; return; }\n    CALL(800')),
    ('state-data', 'state', after('fs98mfc_1168_module_state', 'M32(CD_IMAGE + 0xce000) ^= 1;')),
    ('state-module', 'state', after('fs98mfc_1168_module_state', '((struct fs98mfc_module_state *)result)->version ^= 1;')),
    ('state-thread', 'state', after('fs98mfc_1168_module_state',
                                    'M32(CALL(3030, uint32_t (THISCALL *)(uint32_t, uint32_t))(CD_IMAGE + 0xcbe98, CD_IMAGE + 0x9571) + 0x40) ^= 1;')),
    ('state-static', 'state', after('fs98mfc_567_wnd', 'static volatile uint32_t calls; calls++;')),
    ('state-runtime', 'state', after('fs98mfc_567_wnd', 'M32(M32(CD_IMAGE + 0xd0004)) ^= 1;')),       # _adjust_fdiv
    ('calls-self-copy', 'calls', after('fs98mfc_567_wnd', COPY % 'CD_IMAGE')),
    ('calls-extra', 'calls', after('fs98mfc_567_wnd', 'lstrlenA("");')),
    ('calls-argument', 'calls', ('fs98mfc_860_cstring_assign_text', '    uint32_t result', '    static char copy[1100]; uint32_t i;\n'
                                 '    if (text) { for (i = 0; (copy[i] = ((char *)text)[i]) != 0; i++) ; text = (uint32_t)copy; }\n    uint32_t result')),
    ('isolation-data', 'isolation', after('fs98mfc_1168_module_state', 'M32(fs98mfc_aid[0] + 0xce000) ^= 1;')),
    ('isolation-allocation', 'isolation', after('fs98mfc_1168_module_state', 'M32(fs98mfc_aid[1]) ^= 1;')),
    ('isolation-slot', 'isolation', after('fs98mfc_567_wnd', COPY % 'fs98mfc_aid[0]')),
    ('isolation-pointer', 'object', after('fs98mfc_567_wnd', 'M32(self + 0xc) = fs98mfc_aid[1];')),
    ('pointer-wrong-copy', 'object', after('fs98mfc_540_cstring', 'M32(self) = M32(fs98mfc_aid[0] + FS98MFC_CD_EMPTY_STRING);')),
    ('pointer-other-allocation', 'object', after('fs98mfc_860_cstring_assign_text', 'if (text && *(char *)text) M32(self) = text;')),
    ('pointer-inner', 'object', after('fs98mfc_537_cstring_text', 'if (M32(M32(self) - 8)) M32(self) += 4;')),
    ('pointer-handle', 'heap', after('fs98mfc_2864_wnd_from_handle', 'if (result) M32(result + 0x20) += 4;')),
    ('abi-esi', 'abi', after('fs98mfc_1168_module_state', '__asm__ volatile("incl %esi");')),
    ('abi-stack', 'abi', ('fs98mfc_export_4083', 'uint32_t record) {', 'uint32_t record, uint32_t extra) { (void)extra;')),
    ('fault-missing', 'fault', ('fs98mfc_540_cstring', '    uint32_t result', '    if (self - fs98mfc_aid[2] < 0x1000) return self;\n    uint32_t result')),
    ('fault-other', 'fault', ('fs98mfc_540_cstring', '    uint32_t result', '    (void)M32(self);\n    uint32_t result')),
    ('order-thread-state', 'order', (None, 'state.last_error = 0;', 'state.last_error = s_order;')),
    ('order-size', 'order', (None, 'return note("nnp", flags, n, p);', 'find_block(s_active, p)->size += s_order; return note("nnp", flags, n, p);')),
    ('order-fault', 'order', (None, 's_call->fault = record->ExceptionCode;', 's_call->fault = record->ExceptionCode + s_order;')),
    ('order-access', 'order', (None, 'record->ExceptionInformation[0];', 'record->ExceptionInformation[0] + s_order * 8;')),
]


# the record of #470's throw, changed in a copy of its ThrowInfo; `change` alters `type`, the copy of the CException entry that
# World's check reads (the third of five: CResourceException, CSimpleException, CException, CObject, void *)
def amended(change):
    return ('amend_throw', '    (void)record;\n',
            '    uint32_t *info = (void *)fs98mfc_aid[3], *types = info + 4, *type = info + 12;\n'
            '    const uint32_t *from = (void *)record->ExceptionInformation[2], *list = (void *)from[3]; uint32_t i;\n'
            '    for (i = 0; i < 4; i++) info[i] = from[i];\n'
            '    for (i = 0; i <= list[0] && i < 8; i++) types[i] = list[i];\n'
            '    for (i = 0; i < 7; i++) type[i] = ((uint32_t *)list[3])[i];\n'
            '    ' + change + '\n'
            '    types[3] = (uint32_t)type; info[3] = (uint32_t)types; record->ExceptionInformation[2] = (uint32_t)info;\n')


REAL_BREAKS = [
    ('window-set-text-skipped', 'window', ('fs98mfc_6199_set_window_text', '    CALL(6199', '    return;\n    CALL(6199')),
    ('window-message-dropped', 'window', ('fs98mfc_6374_window_proc', '    uint32_t result', '    if (message == WM_SETTEXT) return 1;\n    uint32_t result')),
    ('window-id', 'window', ('fs98mfc_2124_wnd_create', '    uint32_t result', '    id ^= 1;\n    uint32_t result')),
    ('window-not-destroyed', 'window', ('fs98mfc_2446_destroy_window', '    uint32_t result', '    if (self) return 1;\n    uint32_t result')),
    ('throw-flag', 'throw', amended('type[0] ^= 1;')),
    ('throw-size', 'throw', amended('type[5] = 8;')),
    ('throw-displacement', 'throw', amended('type[2] = 4;')),
    ('throw-magic', 'throw', ('amend_throw', '    (void)record;\n', '    record->ExceptionInformation[0] = 0x19930521;\n')),
    ('throw-missing', 'throw', ('fs98mfc_470_paint_dc', '    frame.handler', '    if (wnd) return self;\n    frame.handler')),
    # these edit the harness: both sides alike, so that only what is expected of each side can see it
    ('window-title-not-set', 'window', (None, 'return note("n", SetWindowTextA(real_of(window), text));', 'return note("n", 1);')),
    ('window-title-not-read', 'window', (None, 'int length = GetWindowTextA(real_of(window), to, room);', 'int length = 0; if (room) *to = 0;')),
    # our #6374 is reached, with another message
    ('window-reach-message', 'window', (None, 'result = SendMessageA(real_of(window), message, wparam, lparam);',
                                        'result = SendMessageA(real_of(window), message + (message == WM_PROBE), wparam, lparam);\n'
                                        '    if (message == WM_PROBE) result = wparam * 31 + lparam;')),
    # posted by both sides: the same message with another payload, and ours to the other side's window
    ('window-post-payload', 'calls', (None, 'note("hnv", window, hash(text)); ',
                                      'note("hnv", window, hash(text)); PostMessageA(real_of(window), WM_USER + 1, 5 + s_active, 0); ')),
    ('window-post-other-side', 'isolation', (None, 'note("hnv", window, hash(text)); ',
                                             'note("hnv", window, hash(text)); PostMessageA(s_active == OURS ? FindWindowA(s_window_classes[RETAIL], "parent") : real_of(window), WM_USER + 1, 5, 0); ')),
    # by both sides, to a window that belongs to neither
    ('window-post-stray', 'isolation', (None, '    side->real_hook = NULL;\n}\n\nstatic void compare_seen',
                                        '    side->real_hook = NULL;\n    static HWND stray;\n'
                                        '    if (!stray) stray = CreateWindowExA(0, "STATIC", "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);\n'
                                        '    PostMessageA(stray, WM_USER + 1, 5, 0);\n}\n\nstatic void compare_seen')),
]


def edited(text, edit):
    function, old, new = edit
    if function is None:
        if text.count(old) != 1:
            raise SystemExit('mfc_breaks: %r is not once in the harness' % old)
        return text.replace(old, new)
    start = re.search(r'^\S.*\b%s\(.*(?:;|\n\{|\{ .*)$' % function, text, re.M)
    end = text.find('\n}\n', start.start()) + 4 if '{ ' not in start[0] else start.end()
    body = text[start.start():end]
    if body.count(old) != 1:
        raise SystemExit('mfc_breaks: %r is not once in %s' % (old, function))
    return text[:start.start()] + body.replace(old, new) + text[end:]


def definition(ordinals):
    """src/platform/mfc/mfc42.def with these rows ours; stdcall names carry their argument bytes"""
    text = (ROOT / 'src/platform/mfc/mfc42.def').read_text()
    for ordinal in ordinals:
        name = 'fs98mfc_export_%d%s' % (ordinal, {924: '@12', 1168: '@0', 2864: '@4'}.get(ordinal, ''))
        text, n = re.subn(r'(?m)^    fwd%d = .*$' % ordinal, '    %s @%d NONAME' % (name, ordinal), text)
        if n != 1:
            raise SystemExit('mfc_breaks: no row for #%d' % ordinal)
    return text + '\n    fs98mfc_calls @7000 NONAME DATA\n    fs98mfc_replaced @7001 NONAME DATA\n    fs98mfc_aid @7002 NONAME DATA\n'


def replaced(text, real=False):
    lists = re.findall(r'fs98mfc_replaced\[\] = \{(.*), 0\}', text)      # mode real's first
    return [int(n) for n in lists[0 if real else 1].split(',')]


def run(name, text, ordinals, n, harness=None, real=False):
    """build the DLL, and the harness if it is an edited one, in a folder of their own and run them there"""
    tree = OUTPUT / 'breaks' / name
    tree.mkdir(parents=True, exist_ok=True)
    for old in tree.glob('*.DLL'):
        old.unlink()
    (tree / 'mfctest.c').write_text(text.replace('"../../src/', '"%s/src/' % ROOT))
    (tree / 'mfctest.def').write_text(definition(ordinals))
    wanted = sorted({int(x) for x in re.findall(r'\bCD\((\d+)\);', text)})
    (tree / 'cd.def').write_text('LIBRARY MFC42CD.DLL\nEXPORTS\n' + ''.join('    fs98_mfc42cd_%d @%d NONAME\n' % (x, x) for x in wanted))
    subprocess.run(['i686-w64-mingw32-dlltool', '-d', 'cd.def', '-l', 'libcd.a'], cwd=tree, check=True)
    subprocess.run(['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-DFS98MFC_COUNT',
                    *(['-DFS98MFC_REAL'] if real else []), '-shared', '-nostdlib',
                    '-Wl,--entry=_DllMain@12', '-Wl,--disable-dynamicbase', '-Wl,--image-base=0x5f300000', '-o', 'MFC42.DLL', 'mfctest.c', 'mfctest.def',
                    'libcd.a', '-lkernel32'], cwd=tree, check=True)
    for copy in ('MFC42CD.DLL', 'MFC42RT.DLL'):
        shutil.copyfile(ROOT / 'cd/mfc42.dll', tree / copy)
    if harness:
        (tree / 'mfcdiff.c').write_text(harness.replace('"../../src/', '"%s/src/' % ROOT))
        subprocess.run(['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-O2', '-o', 'mfcdiff.exe', 'mfcdiff.c'], cwd=tree, check=True)
    else:
        shutil.copyfile(OUTPUT / 'mfcdiff.exe', tree / 'mfcdiff.exe')
    env = {**os.environ, 'WINEDEBUG': '-all', 'WINEDLLOVERRIDES': 'winedbg.exe=d'}     # a crash must end, not wait for a debugger
    if not real:
        env.pop('DISPLAY', None)
    done = subprocess.run(['setarch', '-R', 'wine', 'mfcdiff.exe', *(['real'] if real else []), str(n)], cwd=tree, capture_output=True, text=True,
                          errors='replace', timeout=600, env=env)
    (tree / 'result.log').write_text(done.stdout + done.stderr)
    return done


def main():
    n = SELECT.number()
    n = 200 if n is None else n
    selected = SELECT.resolve([b[0] for b in BREAKS + REAL_BREAKS])
    if not os.environ.get('MFC_BREAKS_DISPLAY'):    # mode real opens windows: never on the user's display
        os.environ['MFC_BREAKS_DISPLAY'] = '1'
        sys.stdout.flush()
        os.execvp('xvfb-run', ['xvfb-run', '-a', '-n', '180', sys.executable, '-B', __file__, *sys.argv[1:]])
    lane = bv.lane('mfc')
    text, harness = SOURCE.read_text(), HARNESS.read_text()
    ordinals = replaced(text)
    real_ordinals = replaced(text, True)

    def unbroken():
        done = run('unbroken', text, ordinals, n)
        # 15 comparisons for a seed in each order, and start-up
        if (not lane.clean(done.returncode, done.stdout, done.stderr) or 'reach: %d replaced ordinals, 0 bad\n' % len(ordinals) not in done.stdout
                or 'mfcdiff: %d scenarios, 0 differ\n' % (30 * n + 1) not in done.stdout):
            raise SystemExit('unbroken: exit %d\n%s%s' % (done.returncode, done.stdout, done.stderr))
        print('unbroken: 0 differ, %d ordinals ours and called' % len(ordinals))

    def unbroken_real():
        done = run('unbroken-real', text, real_ordinals, n, real=True)
        # for a seed in each order six steps of one window and #470, and start-up
        if (not lane.clean(done.returncode, done.stdout, done.stderr) or 'reach: %d replaced ordinals, 0 bad\n' % len(real_ordinals) not in done.stdout
                or 'mfcdiff: %d scenarios, 0 differ\n' % (14 * n + 1) not in done.stdout):
            raise SystemExit('unbroken real: exit %d\n%s%s' % (done.returncode, done.stdout, done.stderr))
        print('unbroken real: 0 differ, %d ordinals ours and called' % len(real_ordinals))

    unbroken()
    unbroken_real()
    # reach: an ordinal no operation calls, one that is still a forward though the DLL lists it, one that is counted at load and not when
    # it is called; and an operation that lost its last step
    never = text.replace('fs98mfc_replaced[] = {', 'fs98mfc_replaced[] = {939, ') + 'uint32_t THISCALL fs98mfc_export_939(uint32_t self, uint32_t other) { MFC_ENTRY(939); return self + other; }\n'
    loaded = edited(text, ('fs98mfc_export_860', 'MFC_ENTRY(860); ', '')).replace('    (void)reserved;\n', '    (void)reserved;\n    MFC_ENTRY(860);\n')
    short = edited(harness, (None, 'window, 4, {5, 5, 6, 6}', 'window, 3, {5, 5, 6}'))
    for name, source, rows, words, other in (
            ('never-called', never, ordinals + [939], '#939 is replaced and was never called', None),
            ('still-forwarded', text, [o for o in ordinals if o != 860], '#860 is listed as ours, but its address is not in our DLL', None),
            ('counted-at-load', loaded, ordinals, '#860 was called and did not count itself', None),
            ('missing-step', text, ordinals, 'comparisons in the two orders, not', short)):
        done = run(name, source, rows, n, other)
        if done.returncode != 2 or words not in done.stderr or 'mfcdiff:' in done.stdout:
            raise SystemExit('%s: not refused, exit %d\n%s%s' % (name, done.returncode, done.stdout, done.stderr))
        print('%s: the run fails: %s' % (name, words))
    caught = 0
    for real, name, area, edit in [(False, *b) for b in BREAKS] + [(True, *b) for b in REAL_BREAKS]:
        if name not in selected:
            continue
        done = run(name, text if edit[0] is None else edited(text, edit), real_ordinals if real else ordinals, n,
                   edited(harness, edit) if edit[0] is None else None, real)
        word = lane.word(done.returncode, done.stdout, done.stderr)
        if word == 'caught' and not re.search(r'^DIFFER .* %s: ' % area, done.stdout, re.M):
            word = 'MISSED (differs, but not in %s)' % area
        caught += word == 'caught'
        count = re.search(r'^mfcdiff: .*$', done.stdout, re.M)
        print('%s: %s (%s)' % (name, word, count[0] if count else (done.stderr.strip().splitlines() or ['no output'])[-1]), flush=True)
    unbroken()
    unbroken_real()
    print('%d/%d caught' % (caught, len(selected)))
    return bv.runner_exit(caught, len(selected))


if __name__ == '__main__':
    sys.exit(main())
