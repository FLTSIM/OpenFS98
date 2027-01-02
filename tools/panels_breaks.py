#!/usr/bin/env python3
"""Break OpenFS98's PANELS on purpose, one place at a time, and check that
panelsdiff notices.

PANELS is 5,800 lines, so the breaks are generated rather than listed: the
kind of slip a transliteration makes -- an offset one field out, a boundary
off by one, a test inverted, && for ||, a sign, a constant -- is applied at
one place of one line of src/panels/panels.c at a time, from a fixed
sample.  Each mutant is built as the harness's ours and run: first the unit
mode for the routine it is in, if it is one of the image routines (fast),
then the whole-module mode for N scenarios.  A mutant that neither run
tells from retail is MISSED: dead code, an equivalence, or a gap in the
harness, and docs/modules/panels.md says which.  Strict (Story 1.10b2): a mutant is caught only
when a run exits 1 with a positive `N differ`; a hang (the watchdog's exit
4), a timeout, a crash or a divide-repair failure (6) is a miss, and a unit
mode that times out still leaves the whole-module mode its chance.  Every
PANELS_*, DIVREPAIR* and GAUGES_* variable is cleared before a run (--divmode then
pins PANELS_DIVMODE: legacy for a tree before 1.10b2, whose ours still divides
in asm).  The verdict reads the lane's own summary, anchored: `N scenarios, K
differ` and `lane module: ... compared N, skipped 0`, or the routine's `400
cases, K differ`, its lane line and `1 routines differ`.  Only the two
EXPECTED_UNBUILT cases may fail to build.  Exit: 0 none missed, 1 some missed,
2 the frozen sample does not fit the source, or a build error other than the
expected two (or one of them built).

The mutants of a run are independent, so they run in parallel, each in a
directory of its own (bin/difftest_brk<k>, beside bin/difftest so that the
game's path is the same).

Usage: tools/panels_breaks.py --registers [N] [name...]: the named register breaks of Story 1.9j5b1 alone (N 50).
       tools/panels_breaks.py [N] [COUNT] [SEED] [name...] [--freeze FILE | --cases FILE]
       [--build-only DIR]   (from the repository root, after tools/ofs panelsdiff panelsunit)
  N      scenarios of the whole-module mode per mutant (default 150)
  COUNT  how many mutants to try (default 200)
  SEED   which sample (default 1)
  name   try only these (names are printed)
  --freeze FILE      write the sampled cases (function, line, operation and which match on the line)
  --cases FILE       use a frozen sample: each case is the same operation at the same site of this
                     source, under the frozen name; the frozen line's text must match (as converted)
  --divmode MODE     run every mutant with PANELS_DIVMODE=MODE (default: the harness's own, converted)
  --build-only DIR   build every case's mutant DLLs, one at a time, as DIR/<case>-module and
                     DIR/<case>-unit (mutant.dll and meta.json), and run nothing.  A case that does
                     not build keeps only its meta.json ("unbuilt": true); a name matching nothing
                     exits non-zero
"""
import break_verdict as bv
import break_select
import concurrent.futures
import json
import os
import random
import re
import shutil
import subprocess
import sys

_SEL = break_select.Sel("panels_breaks.py", "[--registers] [N [COUNT [SEED]]] [NAME...] [--freeze FILE | --cases FILE] [--divmode MODE] [--build-only DIR]")


def _flag(name):
    return _SEL.flag(name)      # a missing, empty or flag-like value is exit 2


BUILD_ONLY = _flag("--build-only")
FREEZE = _flag("--freeze")
CASES = _flag("--cases")
DIVMODE = _flag("--divmode")
if FREEZE and CASES:
    _SEL.die("--freeze and --cases exclude each other")
REGISTERS = _SEL.switch("--registers")
args = _SEL.args[:]


def _leading_numbers(args):
    """N, COUNT and SEED: the leading digit tokens only (popped from args); a later digit is a typo."""
    found = []
    while args and len(found) < 3 and args[0].isdecimal() and args[0].isascii():
        found.append(int(args.pop(0)))
    return found


nums = _leading_numbers(args)
N = nums[0] if len(nums) > 0 else 150
COUNT = nums[1] if len(nums) > 1 else 200
SEED = nums[2] if len(nums) > 2 else 1
ONLY = args
SRC = "src/panels/panels.c"
WORKERS = 8
UNIT_N = 400            # cases of the unit mode per mutant (pinned: printed in the header)
UNIT_FUNCS = {
    "scale_24", "scale_8", "smooth_8", "smooth_24", "shrink_24", "shrink_8", "shrink_8_to_8",
    "shrink_8_to_8_plain", "surface_from_bitmap", "to_8", "to_8_host", "to_555", "to_565",
    "light_24", "light_32", "mask_make", "copy_8", "surface_convert", "clip", "edges_24", "blit",
    "compose", "dib_new", "surface_over", "surface_over_free", "bitmap_size", "bitmap_load",
    "bounds_build", "colour_8",
}
# helpers the unit routines call, tried under the routine that matters most
# the only cases whose build may fail: the duplicate `case` values these two edits make in var_lookup (named as in
# the seed-1 sample of the old source, line 3509, and so in the frozen inventory)
EXPECTED_UNBUILT = {"var_lookup:3509:const9", "var_lookup:3509:const31"}
# how the slice-2 conversion rewrote a source line, so a frozen line can be matched against the converted source
RENAMES = [(r"\bRF\(", "PN_RF("), (r"\bRD\(", "PN_RD("), (r"\bRFL\(", "RF("), (r"\bADDR\(", "fs98_handle("),
           (r"\bP\(", "fs98_handle("), (r"\(uint32_t\)\(uintptr_t\)([A-Za-z_0-9]+);", r"fs98_handle(\1);")]


def converted(line):
    for pat, rep_ in RENAMES:
        line = re.sub(pat, rep_, line)
    return line


UNIT_FOR = {"colour_8": "shrink_8_to_8", "var_lookup": "var_lookup", "var_init": "var_lookup"}


def functions(lines):
    """(start line, end line, name) of each function body"""
    out = []
    i = 0
    while i < len(lines):
        m = re.match(r"static [^;{]*?\b(\w+)\(", lines[i])
        if m and not lines[i].rstrip().endswith(";"):
            j = i
            while j < len(lines) and "{" not in lines[j] and not lines[j].rstrip().endswith(";"):
                j += 1
            if j < len(lines) and lines[j].startswith("{"):
                k = j
                while k < len(lines) and lines[k] != "}":
                    k += 1
                out.append((j + 1, k, m.group(1)))
                i = k
        i += 1
    return out


# (what, pattern, replacement function)
OPS = [
    ("off4", re.compile(r"\b(R32|RFL|RF)\((\w+(?:\s*\+\s*\w+)?), 0x([0-9a-f]+)\)"),
     lambda m: "%s(%s, 0x%x)" % (m.group(1), m.group(2), int(m.group(3), 16) + 4)),
    ("off2", re.compile(r"\b(R16)\((\w+), 0x([0-9a-f]+)\)"),
     lambda m: "R16(%s, 0x%x)" % (m.group(2), int(m.group(3), 16) + 2)),
    ("off1", re.compile(r"\b(R8)\((\w+), 0x([0-9a-f]+)\)"),
     lambda m: "R8(%s, 0x%x)" % (m.group(2), int(m.group(3), 16) + 1)),
    ("eq", re.compile(r" == "), lambda m: " != "),
    ("ne", re.compile(r" != "), lambda m: " == "),
    ("lt", re.compile(r" < (?!<)"), lambda m: " <= "),
    ("gt", re.compile(r" > (?!>)"), lambda m: " >= "),
    ("le", re.compile(r" <= "), lambda m: " < "),
    ("ge", re.compile(r" >= "), lambda m: " > "),
    ("and", re.compile(r" && "), lambda m: " || "),
    ("or", re.compile(r" \|\| "), lambda m: " && "),
    ("add", re.compile(r"(?<=[\w)\]]) \+ (?=[\w(])"), lambda m: " - "),
    ("sub", re.compile(r"(?<=[\w)\]]) - (?=[\w(])"), lambda m: " + "),
    ("shr", re.compile(r" >> (\d+)"), lambda m: " >> %d" % (int(m.group(1)) + 1)),
    ("shl", re.compile(r" << (\d+)"), lambda m: " << %d" % (int(m.group(1)) + 1)),
    ("const", re.compile(r"(?<![\w.])0x([0-9a-f]{1,3})\b(?!\))"),
     lambda m: "0x%x" % (int(m.group(1), 16) ^ 1)),
]


def candidates(lines):
    funcs = functions(lines)
    out = []
    for start, end, name in funcs:
        if name in ("main", "panels_install", "routine", "DllMain"):
            continue
        for ln in range(start, end):
            text = lines[ln]
            s = text.strip()
            if not s or s.startswith(("/*", "*", "//", "#")) or "(void)" in s:
                continue
            code = text
            for what, pat, rep in OPS:
                for nth, m in enumerate(pat.finditer(code)):
                    new = code[:m.start()] + rep(m) + code[m.end():]
                    if new != code:
                        out.append(("%s:%d:%s%d" % (name, ln + 1, what, m.start()), ln, new, name, (name, ln, what, nth)))
    return out


def clean_env():
    """the environment a mutant runs in: no harness selector, comparator or divide control inherited"""
    env = {k: v for k, v in os.environ.items() if not k.startswith(("PANELS_", "DIVREPAIR", "GAUGES_"))}
    env["WINEDEBUG"] = "-all"
    if DIVMODE:
        env["PANELS_DIVMODE"] = DIVMODE
    return env


def differs(flavour, unit_name, n, run):
    """True for a positive difference count from the lane's whole-line summary, its lane line, exit 1 and no fatal output
    (the live verdict is break_verdict's)"""
    return bv.lane("panels", flavour=flavour, unit=unit_name, n=n).caught(run.returncode, run.stdout, run.stderr)


def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, errors="replace", **kw)


def attempt(item, k, source_lines):
    name, ln, new, func = item[:4]
    d = "bin/difftest_brk%d" % k
    os.makedirs(d, exist_ok=True)
    for f in ("panelsdiff.exe", "PANELS_retail.dll"):    # every time: a copy kept from an earlier build is stale
        shutil.copy(os.path.join("bin/difftest", f), os.path.join(d, f))
    tmp = os.path.join(d, "panels_break.c")
    lines = list(source_lines)
    lines[ln] = new
    open(tmp, "w").write("\n".join(lines) + "\n")
    outs = []
    crashed = ""
    unit_name = UNIT_FOR.get(func, func)
    for flavour, dll, extra, deff in (("unit", "PANELS_unit.dll", "-DPANELS_UNIT", "src/panels/panels_unit.def"),
                                      ("module", "PANELS_ours.dll", "", "src/panels/panels.def")):
        if flavour == "unit" and unit_name not in UNIT_FUNCS and unit_name != "var_lookup":
            continue
        out = os.path.join(d, dll)
        if os.path.exists(out):
            os.remove(out)
        build = run(["tools/ofs", "panels-break-build", "PANELS_SRC=" + tmp, "PANELS_OUT=" + out,
                     "PANELS_DEF=" + deff, "PANELS_BREAK_FLAGS=" + extra])
        if BUILD_ONLY:
            d2 = os.path.join(BUILD_ONLY, "%s-%s" % (re.sub(r"[^\w.-]", "_", name), flavour))
            os.makedirs(d2, exist_ok=True)
            if build.returncode != 0 and name not in EXPECTED_UNBUILT:
                return name, "unbuilt", build.stderr[-300:]
            meta = {"name": name, "flavour": flavour, "unbuilt": build.returncode != 0}
            if build.returncode != 0:
                meta["stderr"] = build.stderr
            json.dump(meta, open(os.path.join(d2, "meta.json"), "w"), sort_keys=True)
            if build.returncode == 0:
                shutil.copy(out, os.path.join(d2, "mutant.dll"))
            outs.append((flavour, 0))
            continue
        if build.returncode != 0:
            return name, "unbuilt" if name in EXPECTED_UNBUILT else "BUILD-ERROR", build.stderr[-300:]
        if not os.path.exists(out):
            return name, "BUILD-ERROR", "the build succeeded but left no %s" % out
        env = clean_env()
        try:
            if flavour == "unit":
                env["PANELS_UNIT"] = unit_name
                r = run(["wine", "panelsdiff.exe", "unit", str(UNIT_N)], cwd=d, env=env, timeout=900)
            else:
                r = run(["wine", "panelsdiff.exe", str(N)], cwd=d, env=env, timeout=1800)
        except subprocess.TimeoutExpired:     # a miss for this flavour; the whole-module mode still gets its chance
            outs.append((flavour, "timeout"))
            crashed = crashed or "%s: TIMEOUT" % flavour
            continue
        outs.append((flavour, r.returncode))
        if r.returncode != 0:
            last = [l for l in r.stdout.splitlines() if "differ" in l or "HANG" in l or "fault" in l or "FAIL" in l]
            # caught only by exit 1 with a positive `N differ`; a hang (the watchdog's exit 4), a timeout, a crash,
            # a `cannot load` or guard (2), a harness fault (5) or a divide-repair failure (6) is a miss
            if differs(flavour, unit_name, UNIT_N if flavour == "unit" else N, r):
                return name, "caught", "%s: %s" % (flavour, (last[-1] if last else "exit %d" % r.returncode)[:100])
            crashed = crashed or "%s: exit %d %s" % (flavour, r.returncode, (last[-1] if last else "")[:80])
    if BUILD_ONLY:
        return name, "built", " ".join(f for f, _ in outs)
    if crashed:     # a crash in the unit mode still leaves the module mode its chance to differ
        return name, "CRASHED", crashed
    return name, "MISSED", " ".join("%s ok" % f for f, _ in outs)


# Story 1.9j5b1: one register altered a row; `panelsdiff` must count it.  `--registers [N] [name...]`
REGISTER_N = 50         # the value rows are all met from 42 scenarios on
# module_regs_breaks.py's two helpers; importing that module would count this runner as reading the CD's files (check_raw_dumps)
def keep_ecx_edx(entry, symbol, size, spoil):
    return ('FS98_KEEP_ECX_EDX(%s, "%s", %d)' % (entry, symbol, size),
            'FS98_ENTRY(%s, "%s", %d, 2, "pushl %%ecx\\n\\tpushl %%edx\\n\\t", "popl %%edx\\n\\tpopl %%ecx\\n\\t%s\\n\\t")'
            % (entry, symbol, size, spoil))


_HELD = "        r[LEFT_EAX] = 0;\n}\n\nstatic __attribute__((unused)) uint32_t FS98_STDCALL "
_NULL = "static void %s(%s)\n{\n    uint32_t %s;\n\n    if (e == 0)\n        return;"


def _null(function, params, locals_, spoil):
    old = _NULL % (function, params, locals_)
    return (old, old.replace("        return;", "{\n        if (r)\n            %s\n        return;\n    }" % spoil)
            .replace("if (e == 0)\n{", "if (e == 0) {"))


REGISTER_ROWS = [
    ("unmark-edx",) + keep_ecx_edx("element_unmark_entry", "_element_unmark@4", 4, "incl %edx"),
    ("walk-null-eax",) + _null("tree_install_at", "uint32_t e, uint32_t a, uint32_t *r", "c", "r[LEFT_EAX] = 0;"),
    ("walk-edx",) + _null("tree_op4c_at", "uint32_t e, uint32_t a, uint32_t *r", "c", "r[LEFT_EDX] += 1;"),
    ("find-empty-eax", "    R32(v, 8) = 0;\n    for (rec = D32(0x10010e88);",
     "    R32(v, 8) = 0;\n    if (r && D32(0x10010e88) == 0)\n        r[LEFT_EAX] += 1;\n    for (rec = D32(0x10010e88);"),
    ("find-empty-ecx", "    R32(v, 8) = 0;\n    for (rec = D32(0x10010e88);",
     "    R32(v, 8) = 0;\n    if (r && D32(0x10010e88) == 0)\n        r[LEFT_ECX] += 1;\n    for (rec = D32(0x10010e88);"),
    ("find-edx", "r[LEFT_EDX] = R32(rec, 4);", "r[LEFT_EDX] = R32(rec, 4) + 1;"),
    ("failures-null-eax",) + _null("tree_failures_at", "uint32_t e, uint32_t *r", "c", "r[LEFT_EAX] = 0;"),
    ("operate-edx", "        r[LEFT_ECX] = EL_TYPE(e);\n    }\n    switch (EL_TYPE(e)) {\n    case 0: return e_9f20(e);",
     "        r[LEFT_ECX] = EL_TYPE(e);\n        if (EL_TYPE(e) == 0)\n            r[LEFT_EDX] += 1;\n    }\n"
     "    switch (EL_TYPE(e)) {\n    case 0: return e_9f20(e);"),
    ("redraw-edx",) + _null("tree_op50_at", "uint32_t e, uint32_t *r", "c, k", "r[LEFT_EDX] += 1;"),
    ("walk-array-eax", _HELD + "tree_install(", _HELD.replace("= 0;", "= 1;") + "tree_install("),
    ("walk-emptyarray-eax", "    while (M32(c) != 0) {\n        tree_op50_at(M32(c), r);\n        c += 4;\n    }\n    if (r)\n",
     "    while (M32(c) != 0) {\n        tree_op50_at(M32(c), r);\n        c += 4;\n    }\n    if (r && c != EL_CHILDREN(e))\n"),
    ("failures-mode-eax", "(flags & 0xff);", "((flags + 1) & 0xff);"),
    ("show-hidden-ecx", "r[LEFT_ECX] = f & 2 ? 0 : f & 0x80000000;", "r[LEFT_ECX] = (f & 2 ? 0 : f & 0x80000000) + 1;"),
    ("install-unknown-ecx", "        r[LEFT_ECX] = a;\n        r[LEFT_EDX] = EL_TYPE(e);",
     "        r[LEFT_ECX] = a + (EL_TYPE(e) > 7);\n        r[LEFT_EDX] = EL_TYPE(e);"),
    ("state-stop-edx", "        r[LEFT_ECX] = p;\n", "        r[LEFT_ECX] = p;\n        r[LEFT_EDX] = p;\n"),
    ("root-ecx", "    r[LEFT_EAX] = e;\n    tree_op17e0_at(e, r);\n", "    r[LEFT_EAX] = e;\n    tree_op17e0_at(e, r);\n    r[LEFT_ECX] += 1;\n"),
    ("element-failures-edx", "    element_failures_at(e, r);\n}\nFS98_LEFT", "    element_failures_at(e, r);\n    r[LEFT_EDX] += 1;\n}\nFS98_LEFT"),
    # the four of new code that only the register comparison sees (the inputs are directed_slots')
    ("value-left-ecx", "    case 0x21: c = M32(p + 4); d = M32(p); break;", "    case 0x20: c = M32(p + 4); d = M32(p); break;"),
    ("needle-table-edx", "r[LEFT_EDX] = tbl + 8 + 0x18 * (uint32_t)c;", "r[LEFT_EDX] = tbl - 8 + 0x18 * (uint32_t)c;"),
    ("needle-angle-eax", "        r[LEFT_EAX] = R32(e, 0x84);\n        r[LEFT_ECX] = R32(e, 0x88);",
     "        r[LEFT_EAX] = R32(e, 0x88);\n        r[LEFT_ECX] = R32(e, 0x88);"),
    ("frames-failed-eax", "(int32_t)R32(e, 0x70) > 0 ? R32(e, 0x70) : R32(e, 0x30);", "(int32_t)R32(e, 0x70) > 0 ? R32(e, 0x74) : R32(e, 0x30);"),
]


def mutate(text, old, new):
    """`text` with the row's replacement, or None if it does not match exactly once."""
    return text.replace(old, new) if text.count(old) == 1 else None


def register_run(name, text, k, n):
    """`text` as ours, run in the whole-module mode: (word, the harness's register lines)"""
    d = "bin/difftest_brk%d" % k
    os.makedirs(d, exist_ok=True)
    for f in ("panelsdiff.exe", "PANELS_retail.dll"):
        shutil.copy(os.path.join("bin/difftest", f), os.path.join(d, f))
    tmp, out = os.path.join(d, "panels_break.c"), os.path.join(d, "PANELS_ours.dll")
    open(tmp, "w").write(text)
    if os.path.exists(out):
        os.remove(out)
    build = run(["tools/ofs", "panels-break-build", "PANELS_SRC=" + tmp, "PANELS_OUT=" + out,
                 "PANELS_DEF=src/panels/panels.def", "PANELS_BREAK_FLAGS="])
    if build.returncode != 0 or not os.path.exists(out):
        return "BUILD-ERROR", build.stderr[-600:]
    r = run(["wine", "panelsdiff.exe", str(n)], cwd=d, env=clean_env(), timeout=1800)
    lines = [l for l in r.stdout.splitlines() if l.startswith("registers: ") and "comparison" not in l and "pinned" not in l]
    lane = bv.lane("regs")
    if lane.clean(r.returncode, r.stdout, r.stderr):
        return "clean", ""
    return lane.word(r.returncode, r.stdout, r.stderr), " | ".join(lines)[:200]


def register_main():
    import queue
    names = _SEL.resolve([row[0] for row in REGISTER_ROWS], ONLY)
    rows = [row for row in REGISTER_ROWS if row[0] in names]
    n = nums[0] if nums else REGISTER_N
    source = open(SRC).read()
    word, note = register_run("unbroken", source, 0, n)
    if word != "clean":
        print("unbroken: %s %s" % (word, note))
        return 2
    slots = queue.Queue()
    for k in range(WORKERS):
        slots.put(k)

    def task(row):
        name, old, new = row
        text = mutate(source, old, new)
        if text is None:
            return name, "cannot apply", ""
        k = slots.get()
        try:
            return (name,) + register_run(name, text, k, n)
        finally:
            slots.put(k)

    caught = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=WORKERS) as ex:
        for name, word, note in ex.map(task, rows):
            caught += word == "caught"
            print("%-22s %-8s %s" % (name, word, note), flush=True)
    print("%d/%d caught" % (caught, len(rows)))
    return bv.runner_exit(caught, len(rows))


def main():
    if REGISTERS:
        return register_main()
    import queue
    lines = open(SRC).read().split("\n")
    cands = candidates(lines)
    if ONLY:        # names are the sample's: the candidates', or the frozen file's
        _SEL.resolve([f["name"] for f in json.load(open(CASES))] if CASES else [c[0] for c in cands], ONLY, final=False)
    if CASES:
        by_key = {c[4]: c for c in cands}
        picked = []
        for f in json.load(open(CASES)):
            c = by_key.get((f["func"], f["ln"], f["what"], f["nth"]))
            if c is None:
                print("frozen case %s has no site in this source" % f["name"]); return 2
            if lines[c[1]].strip() not in (f["text"].strip(), converted(f["text"]).strip()):
                print("frozen case %s: the site's text differs\n  frozen: %s\n  now:    %s" % (f["name"], f["text"].strip(), lines[c[1]].strip()))
                return 2
            picked.append((f["name"],) + c[1:])
    elif ONLY:
        picked = [c for c in cands if c[0] in ONLY]
    else:
        rnd = random.Random(SEED)
        rnd.shuffle(cands)
        picked = cands[:COUNT]
    if ONLY and CASES:
        picked = [c for c in picked if c[0] in ONLY]
    if not picked:
        print("no case matches"); return 1
    _SEL.done([c[0] for c in picked])
    if FREEZE:
        json.dump([{"name": c[0], "func": c[4][0], "ln": c[4][1], "what": c[4][2], "nth": c[4][3], "text": lines[c[1]]} for c in picked],
                  open(FREEZE, "w"), indent=0)
    print("%d candidate mutants, %d tried; unit mode %d cases, whole-module mode %d scenarios; strict: caught only by exit 1 "
          "with a positive `N differ`, harness controls cleared; divide mode %s" % (len(cands), len(picked), UNIT_N, N,
                                                                              DIVMODE or "the harness default"))
    sys.stdout.flush()
    workers = 1 if BUILD_ONLY else WORKERS      # builds only, one case at a time
    slots = queue.Queue()
    for k in range(workers):
        slots.put(k)

    def task(item):
        k = slots.get()
        try:
            return attempt(item, k, lines) + (item,)
        finally:
            slots.put(k)

    results = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        for name, verdict, note, item in ex.map(task, picked):
            print("%-34s %-8s %s" % (name, verdict, note))
            sys.stdout.flush()
            results.append((name, verdict, item))
    if BUILD_ONLY:
        bad = [n for n, v, i in results if v != "built"]
        print("%d cases built into %s; failed: %s" % (len(results), BUILD_ONLY, " ".join(bad) or "none"))
        return 1 if bad else 0
    missed = [(n, i) for n, v, i in results if v in ("MISSED", "CRASHED")]
    unbuilt = [n for n, v, i in results if v == "unbuilt"]
    errors = [n for n, v, i in results if v == "BUILD-ERROR"]
    built_anyway = sorted(n for n, v, i in results if n in EXPECTED_UNBUILT and v != "unbuilt")
    print("%d mutants, %d caught, %d missed, %d did not build" %
          (len(results), sum(v == "caught" for _, v, _ in results), len(missed), len(unbuilt)))
    for n, i in missed:
        print("  MISSED %-30s %s" % (n, lines[i[1]].strip()[:100]))  # CRASHED ones included
    if errors or built_anyway:
        print("BUILD ERRORS: %s; expected unbuilt but built: %s" % (" ".join(errors) or "none", " ".join(built_anyway) or "none"))
        return 2
    return 1 if missed else 0


if __name__ == "__main__":
    sys.exit(main())
