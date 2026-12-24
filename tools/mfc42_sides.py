#!/usr/bin/env python3
"""The MFC42 of one side of an in-game comparison (tools/hg2d_frames.sh, main_dialogs.sh, flights_play.sh).

    python3 -B tools/mfc42_sides.py place COPY cd|ours [DLL]        before the run
    python3 -B tools/mfc42_sides.py check COPY cd|ours LOG [DLL]    after it, before COPY, LOG or $WINEPREFIX is deleted
    python3 -B tools/mfc42_sides.py --self-test

COPY is the side's own copy of the game, LOG its wine output with +loaddll, DLL ours (default bin/MFC42.DLL). The source game may have
ours installed, so place sets every side: cd is the CD's DLL as mfc42.dll and no MFC42CD.DLL, ours is our DLL and the CD's as
MFC42CD.DLL (docs/modules/mfc42.md). check prints one line and exits 1 unless exactly those files are there and wine loaded exactly
those, from COPY, each at its own base."""
import hashlib, os, re, shutil, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CD = os.path.join(ROOT, "cd/mfc42.dll")
CD_SHA256 = "59557efa9a9864d0a46fa41db45bd1ab9e4277a9e4d036f4184325a9a44cbff3"
NAMES = ("mfc42.dll", "mfc42cd.dll")


def sha256(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def present(copy):
    return sorted(n for n in os.listdir(copy) if n.lower() in NAMES)


def place(copy, side, dll):
    if sha256(CD) != CD_SHA256:
        sys.exit("mfc42_sides: %s is not the CD's MFC42.DLL" % CD)
    for n in present(copy):
        os.remove(os.path.join(copy, n))
    shutil.copyfile(CD if side == "cd" else dll, os.path.join(copy, "mfc42.dll"))
    if side == "ours":
        shutil.copyfile(CD, os.path.join(copy, "MFC42CD.DLL"))


def resolve(path):
    """the file a path of wine's names: each part as spelled, or the one entry that differs only in case; None if there is none"""
    at = "/"
    for part in path.strip("/").split("/"):
        exact = os.path.join(at, part)
        same = [part] if os.path.lexists(exact) else [n for n in os.listdir(at) if n.lower() == part.lower()] if os.path.isdir(at) else []
        if len(same) != 1:
            return None
        at = os.path.join(at, same[0])
    return at


def identity(path):
    s = os.stat(path)
    return s.st_dev, s.st_ino


def loaded(log, prefix):
    """[(path as wine names it, the file's identity or None, base)] of the two names' `Loaded` lines"""
    out = []
    for path, base in re.findall(rb'Loaded L"((?:[^"\\]|\\.)*)" at ([0-9A-Fa-f]+)', open(log, "rb").read()):
        path = path.decode("latin1").replace("\\\\", "\\")
        if path.lower().rsplit("\\", 1)[-1] in NAMES:
            path = os.path.join(os.path.realpath(os.path.join(prefix, "dosdevices", path[:2].lower())), path[3:].replace("\\", "/"))
            file = resolve(path)
            out.append((path, file and identity(file), int(base, 16)))
    return out


def check(copy, side, log, dll, prefix):
    """the errors, a list of strings"""
    files = {"mfc42.dll": CD_SHA256} if side == "cd" else {"mfc42.dll": sha256(dll), "MFC42CD.DLL": CD_SHA256}
    bases = {"mfc42.dll": 0x5f400000} if side == "cd" else {"mfc42.dll": 0x5f300000, "MFC42CD.DLL": 0x5f400000}
    errs = []
    if present(copy) != sorted(files):
        errs.append("the copy holds %r, not %r" % (present(copy), sorted(files)))
    errs += ["%s has the wrong sha256" % n for n, h in files.items() if n in present(copy) and sha256(os.path.join(copy, n)) != h]
    want = {(identity(os.path.join(copy, n)), b): n for n, b in bases.items() if n in present(copy)}
    got = loaded(log, prefix)
    errs += ["never loaded: %s at %08X" % (n, k[1]) for k, n in want.items() if k not in [g[1:] for g in got]]
    errs += ["loaded: %s at %08X" % (path, base) for path, file, base in got if (file, base) not in want]
    return errs


def self_test():
    with tempfile.TemporaryDirectory() as t:
        copy, prefix, dll, log = (os.path.join(t, n) for n in ("Game", "prefix", "MFC42.DLL", "log"))
        os.makedirs(copy)
        os.makedirs(prefix + "/dosdevices")
        os.symlink("/", prefix + "/dosdevices/z:")
        with open(dll, "wb") as f:
            f.write(b"ours")
        win = lambda name, d=copy: ("Z:" + d.replace("/", "\\") + "\\" + name).replace("\\", "\\\\")
        line = lambda name, base, d=copy: '0024:trace:loaddll:build_module Loaded L"%s" at %s: native\n' % (win(name, d), base)
        cd, ours = line("mfc42.dll", "5F400000"), line("MFC42.DLL", "5F300000") + line("MFC42CD.DLL", "5F400000")
        other = '0024:trace:loaddll:build_module Loaded L"C:\\\\windows\\\\system32\\\\kernel32.dll" at 7B600000: builtin\n'
        def case(placed, side, text, word, change=None):
            for n in ("mfc42.dll", "MFC42CD.DLL", "mfc42cd.dll"):       # the source game: ours installed, and a stray name
                open(os.path.join(copy, n), "wb").close()
            place(copy, placed, dll)
            if change:
                change()
            with open(log, "w") as f:
                f.write(other + text)
            errs = check(copy, side, log, dll, prefix)
            assert errs == [] if word is None else any(word in x for x in errs), (placed, side, word, errs)
        case("cd", "cd", cd, None)
        case("ours", "ours", ours, None)
        case("ours", "cd", ours, "the copy holds")                              # a retail side with ours
        case("cd", "ours", cd, "never loaded")                                  # our side with the CD's alone
        case("cd", "cd", "", "never loaded")
        case("cd", "cd", line("mfc42.dll", "01930000"), "at 01930000")
        case("cd", "cd", cd + line("mfc42.dll", "01930000", "/other"), "loaded: /other/mfc42.dll")
        case("ours", "ours", line("MFC42.DLL", "5F300000"), "never loaded: MFC42CD.DLL at 5F400000")
        other_dir = os.path.join(t, "game")                                     # the copy is Game: another folder, not another spelling
        os.makedirs(other_dir)
        shutil.copyfile(CD, other_dir + "/mfc42.dll")
        case("cd", "cd", line("mfc42.dll", "5F400000", other_dir), "loaded: %s/mfc42.dll" % other_dir)
        case("cd", "cd", cd + line("mfc42.dll", "5F400000", other_dir), "loaded: %s/mfc42.dll" % other_dir)
        shutil.rmtree(other_dir)
        case("cd", "cd", line("mfc42.dll", "5F400000", other_dir), None)        # now it is another spelling, as wine may give
        case("ours", "ours", ours, "wrong sha256", lambda: shutil.copyfile(CD, copy + "/mfc42.dll"))
    print("mfc42_sides: self-test passed")


def main():
    a = sys.argv[1:]
    if a == ["--self-test"]:
        return self_test()
    if len(a) < 3 or a[0] not in ("place", "check") or a[2] not in ("cd", "ours") or len(a) not in ((3, 4) if a[0] == "place" else (4, 5)):
        sys.exit(__doc__)
    ours = os.path.join(ROOT, "bin/MFC42.DLL")
    if a[0] == "place":
        return place(a[1], a[2], a[3] if len(a) > 3 else ours)
    errs = check(a[1], a[2], a[3], a[4] if len(a) > 4 else ours, os.environ.get("WINEPREFIX") or os.path.expanduser("~/.wine"))
    print("MFC42 loader check (%s): %s" % ("the CD's DLL alone" if a[2] == "cd" else "ours over the CD's", "FAILED: " + "; ".join(errs) if errs else "passed"))
    sys.exit(1 if errs else 0)


main()
