#!/usr/bin/env python3
"""ofs_install / ofs_revert with MFC42.DLL (cmake/install_run.cmake), on made-up game folders in a temporary directory.

    python3 -B tools/check_mfc42_install.py

Runs install_run.cmake itself, with a module, an English DLL and MFC42 (its row of tools/modules.txt, whatever its kind) and
stand-ins for bin/ and orig/. The CD's DLL is the real one, since its sha256 is checked, and ours is built here, since install runs
tools/check_mfc42.py on it. Needs orig/, cd/ and the mingw compiler; no wine."""
import hashlib, os, shutil, subprocess, sys, tempfile

import check_mfc42

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CD = os.path.join(ROOT, "cd/mfc42.dll")
RECORD, HEAD, HASH = "mfc42.dll.openfs98-sha256", b"OpenFS98: sha256 of each MFC42.DLL that ofs_install put here\n", b"0123456789abcdef" * 4
bad = 0


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def files(d):
    out = {}
    for top, dirs, names in os.walk(d):
        for n in dirs + names:
            p = os.path.join(top, n)
            out[os.path.relpath(p, d)] = "link to " + os.readlink(p) if os.path.islink(p) else "folder" if n in dirs else open(p, "rb").read()
    return out


def game_files(f):
    """without the backups and install's record of our builds"""
    return {k: v for k, v in f.items() if not k.endswith((".orig", ".openfs98-sha256"))}


class Case:
    """a source tree with bin/, orig/ and cd/, and a game folder as the CD leaves it"""
    def __init__(s, t, cd):
        s.src, s.game = os.path.join(t, "src"), os.path.join(t, "game dir")
        write(s.src + "/cd/mfc42.dll", cd)
        for name, inst in (("WINDOW", "Modules/WINDOW.DLL"), ("WORLD", "English/World.DLL")):
            write(s.src + "/bin/%s.DLL" % name, b"our " + name.encode())
            write(s.src + "/orig/" + inst, b"retail " + name.encode())
            write(s.game + "/" + inst, b"retail " + name.encode())
        write(s.src + "/bin/MFC42.DLL", OURS)
        write(s.game + "/mfc42.dll", cd)
        write(s.game + "/FLTSIM98.EXE", b"exe")

    def run(s, mode, stop_at=None):
        """stop_at: the copy to this name in the game folder fails, by a mktemp that refuses it"""
        env = dict(os.environ)
        env.pop("FS98_DIR", None)
        if stop_at:
            shim = os.path.join(os.path.dirname(s.src), "shim")
            write(shim + "/mktemp", ('#!/bin/sh\ncase "$*" in *"/%s".openfs98.*) exit 1;; esac\nexec %s "$@"\n'
                                     % (stop_at, shutil.which("mktemp"))).encode())
            os.chmod(shim + "/mktemp", 0o755)
            env["PATH"] = shim + ":" + env["PATH"]
        p = subprocess.run(["cmake", "-DMODE=" + mode, "-DFS98_DIR=" + s.game, "-DSRC=" + s.src,
                            "-DOFS_MODULES=WINDOW;Modules/WINDOW.DLL;Modules/WINDOW.DLL",
                            "-DOFS_ENGLISH=WORLD;English/World.DLL;English/World.DLL;" + MFC42_ROW,
                            "-P", os.path.join(ROOT, "cmake/install_run.cmake")], capture_output=True, text=True, env=env)
        return p.returncode, " ".join(p.stderr.split())


def check(what, ok, detail=""):
    global bad
    print("%s %s%s" % ("ok  " if ok else "FAIL", what, "" if ok else ": " + detail))
    bad += not ok


def untouched(c, t, what, cd, ours):
    """install and revert work, and change no file but the game's own; nothing of theirs is left behind"""
    user = {k: v for k, v in files(c.game).items() if k.endswith(".openfs98")}
    source, users = files(c.src), open(t + "/users", "rb").read()
    start = {k: v for k, v in files(c.game).items() if k not in ("MFC42CD.DLL", "mfc42.dll.orig")}
    for mode, want in (("install", dict(start, **ours)), ("revert", start)):
        rc, err = c.run(mode)
        f = files(c.game)
        check("%s with %s: nothing of the user's changed" % (mode, what), rc == 0 and game_files(f) == want and
              {k: v for k, v in f.items() if ".openfs98" in k and k != "mfc42.dll.openfs98-sha256"} == user and
              files(c.src) == source and open(t + "/users", "rb").read() == users, "exit %d, %s; now %s" % (rc, err, sorted(f)))


def refused(cd, what, mode, change, word):
    with tempfile.TemporaryDirectory() as t:
        c = Case(t, cd)
        change(c)
        before = files(c.game)
        rc, err = c.run(mode)
        check("%s refused, nothing changed: %s" % (mode, what), rc != 0 and word in err and files(c.game) == before,
              "exit %d, %s" % (rc, err))


def main():
    global MFC42_ROW, OURS
    if not os.path.isfile(CD):
        sys.exit("check_mfc42_install: missing " + CD)
    cd = open(CD, "rb").read()
    rows = [l.split() for l in open(os.path.join(ROOT, "tools/modules.txt")) if l.startswith("MFC42 ")]
    assert len(rows) == 1 and rows[0][1] in ("shared", "shared-candidate"), rows
    MFC42_ROW = ";".join([rows[0][0]] + rows[0][2:])

    with tempfile.TemporaryDirectory() as t:
        OURS = open(check_mfc42.build(t, lambda s: s)[0], "rb").read()
    stamp = check_mfc42.u32(OURS, 0x3c) + 8         # another build: only the PE timestamp differs
    later = OURS[:stamp] + b"\1\2\3\4" + OURS[stamp + 4:]
    ours = {"mfc42.dll": OURS, "MFC42CD.DLL": cd, "Modules/WINDOW.DLL": b"our WINDOW", "English/World.DLL": b"our WORLD"}
    with tempfile.TemporaryDirectory() as t:
        c = Case(t, cd)
        start = files(c.game)
        r1, first = c.run("install"), files(c.game)
        r2, second = c.run("install"), files(c.game)
        check("install", r1[0] == 0 and game_files(first) == dict(start, **ours), r1[1])
        check("install again: the same files", r2[0] == 0 and second == first, r2[1])
        check("the record of our build", first.get(RECORD) == HEAD + hashlib.sha256(OURS).hexdigest().encode() + b"\n")
        check("the game's own copy is kept as mfc42.dll.orig", first.get("mfc42.dll.orig") == cd)
        write(c.src + "/bin/MFC42.DLL", later)
        rc, err = c.run("install")
        check("install of a later build over an older one", rc == 0 and files(c.game)["mfc42.dll"] == later and
              files(c.game)["mfc42.dll.orig"] == cd, err)
        os.remove(c.game + "/MFC42CD.DLL")
        before = files(c.game)
        rc, err = c.run("install")
        check("install refused, nothing changed: ours without MFC42CD.DLL", rc != 0 and files(c.game) == before, err)
        os.remove(c.src + "/bin/MFC42.DLL")
        r1, first = c.run("revert"), files(c.game)
        r2, second = c.run("revert"), files(c.game)
        check("revert, without bin/MFC42.DLL and MFC42CD.DLL: the starting files", r1[0] == 0 and
              {k: v for k, v in first.items() if not k.endswith(".orig")} == start, r1[1])
        check("revert again: the same files", r2[0] == 0 and second == first, r2[1])

    # a stop between the two copies
    with tempfile.TemporaryDirectory() as t:
        c = Case(t, cd)
        rc, err = c.run("install", "mfc42.dll")
        f = files(c.game)
        check("install stopped between the copies: the CD's DLL is still the game's",
              rc != 0 and f["mfc42.dll"] == cd and f.get("MFC42CD.DLL") == cd, "exit %d, %s" % (rc, err))
        rc, err = c.run("install")
        check("the next install completes", rc == 0 and game_files(files(c.game)) == dict(start, **ours), err)
        write(c.src + "/bin/MFC42.DLL", later)      # the same stop with ours installed: the older build is still known
        rc, err = c.run("install", "mfc42.dll")
        rc2, err2 = c.run("install")
        check("stopped over an older build of ours, the next install completes",
              rc != 0 and rc2 == 0 and files(c.game)["mfc42.dll"] == later, err + err2)
        # and in a revert: the CD's DLL is back, its second copy still there
        write(c.game + "/mfc42.dll", cd)
        rc, err = c.run("revert")
        check("revert completes after a stop between its two steps", rc == 0 and game_files(files(c.game)) == start, err)

    # a stop in the backup
    with tempfile.TemporaryDirectory() as t:
        c = Case(t, cd)
        rc, err = c.run("install", "mfc42.dll.orig")
        f = files(c.game)
        rc2, err2 = c.run("install")
        check("install stopped in the backup: no backup, and the next install completes", rc != 0 and f["mfc42.dll"] == cd and
              "mfc42.dll.orig" not in f and rc2 == 0 and game_files(files(c.game)) == dict(start, **ours) and
              files(c.game)["mfc42.dll.orig"] == cd, err + err2)

    # the names the copies once had on their way (<name>.openfs98) are the user's, whatever is there
    names = ["MFC42CD.DLL", "mfc42.dll", "mfc42.dll.orig", "mfc42.dll.openfs98-sha256", "Modules/WINDOW.DLL", "English/World.DLL"]
    for what in ("a file", "a link to a file", "a link to MFC42CD.DLL", "a hard link", "a hard link to the CD's DLL"):
        with tempfile.TemporaryDirectory() as t:
            c = Case(t, cd)
            write(t + "/users", b"the user's own")
            for n in names:
                at = c.game + "/" + n + ".openfs98"
                if what == "a file":
                    write(at, b"the user's own")
                elif what.startswith("a link"):
                    os.symlink(c.game + "/MFC42CD.DLL" if "MFC42CD" in what else t + "/users", at)
                else:
                    os.link(c.src + "/cd/mfc42.dll" if "CD's" in what else t + "/users", at)
            untouched(c, t, "%s at each old temporary name" % what, cd, ours)
    with tempfile.TemporaryDirectory() as t:    # the CD's DLL, the game's and both copies: one file with four names
        c = Case(t, cd)
        write(t + "/users", b"")
        os.remove(c.game + "/mfc42.dll")
        for n in ("mfc42.dll", "mfc42.dll.orig", "MFC42CD.DLL"):
            os.link(c.src + "/cd/mfc42.dll", c.game + "/" + n)
        untouched(c, t, "the CD's DLL and the game's copies hard-linked", cd, ours)

    def spoil(c): write(c.src + "/cd/mfc42.dll", cd[:-1] + bytes([cd[-1] ^ 1]))
    def add(name, data): return lambda c: write(c.game + "/" + name, data)
    def two_copies(c): add("MFC42CD.DLL", cd)(c); add("mfc42cd.dll", cd)(c)
    def link(name, data):
        def change(c):
            write(c.src + "/elsewhere.dll", data)
            if os.path.lexists(c.game + "/" + name):
                os.remove(c.game + "/" + name)
            os.symlink(c.src + "/elsewhere.dll", c.game + "/" + name)
        return change
    def folder(name):
        def change(c):
            if os.path.lexists(c.game + "/" + name):
                os.remove(c.game + "/" + name)
            os.makedirs(c.game + "/" + name)
        return change
    for mode in ("install", "revert"):
        for what, change, word in (
                ("a file of the user's in the record's place", add(RECORD, b"the user's own\n"), "is not ofs_install's record"),
                ("a sha256sum list in the record's place", add(RECORD, b"%s  mfc42.dll\n" % HASH), "is not ofs_install's record"),
                ("bare hashes in the record's place", add(RECORD, HASH + b"\n"), "is not ofs_install's record"),
                ("an empty record", add(RECORD, b""), "is not ofs_install's record"),
                ("a record without a hash", add(RECORD, HEAD), "is not ofs_install's record"),
                ("a record with a short hash", add(RECORD, HEAD + HASH[1:] + b"\n"), "is not ofs_install's record"),
                ("a record with more after it", add(RECORD, HEAD + HASH + b"\nnote\n"), "is not ofs_install's record"),
                ("a record with a NUL and more after it", add(RECORD, HEAD + HASH + b"\n\0note"), "is not ofs_install's record"),
                ("a cut-off record", add(RECORD, HEAD + HASH), "is not ofs_install's record"),
                ("a folder in the record's place", folder(RECORD), "is not a plain file"),
                ("cd/mfc42.dll missing", lambda c: os.remove(c.src + "/cd/mfc42.dll"), "no "),
                ("one byte of cd/mfc42.dll wrong", spoil, "is not the CD's"),
                ("another version of mfc42.dll", add("mfc42.dll", b"the user's own"), "/mfc42.dll is neither"),
                ("ours, but never installed by us", add("mfc42.dll", OURS), "/mfc42.dll is neither"),
                ("mfc42.dll a folder", folder("mfc42.dll"), "/mfc42.dll is not a plain file"),
                ("mfc42.dll a link to the CD's", link("mfc42.dll", cd), "/mfc42.dll is not a plain file"),
                ("a foreign mfc42.dll.orig", add("mfc42.dll.orig", b"the user's own"), "/mfc42.dll.orig is neither"),
                ("a cut-off mfc42.dll.orig", add("mfc42.dll.orig", cd[:-1]), "/mfc42.dll.orig is neither"),
                ("mfc42.dll.orig a folder", folder("mfc42.dll.orig"), "/mfc42.dll.orig is not a plain file"),
                ("a foreign MFC42CD.DLL", add("MFC42CD.DLL", b"foreign"), "/MFC42CD.DLL is neither"),
                ("MFC42CD.DLL a folder", folder("MFC42CD.DLL"), "/MFC42CD.DLL is not a plain file"),
                ("MFC42CD.DLL a link to the CD's", link("MFC42CD.DLL", cd), "/MFC42CD.DLL is not a plain file"),
                ("the CD's DLL as mfc42cd.dll", add("mfc42cd.dll", cd), "spelled so"),
                ("MFC42CD.DLL and mfc42cd.dll", two_copies, "spelled so"),
                ("mfc42.dll and MFC42.DLL", add("MFC42.DLL", cd), "spelled so"),
                ("only MFC42.DLL", lambda c: os.rename(c.game + "/mfc42.dll", c.game + "/MFC42.DLL"), "spelled so"),
                ("no mfc42.dll", lambda c: os.remove(c.game + "/mfc42.dll"), "spelled so")):
            refused(cd, what, mode, change, word)
    def candidate(data): return lambda c: write(c.src + "/bin/MFC42.DLL", data)
    entry = check_mfc42.u32(OURS, 0x3c) + 24 + 16
    for what, change, word in (
            ("missing", lambda c: os.remove(c.src + "/bin/MFC42.DLL"), "missing "),
            ("empty", candidate(b""), "no MZ header"),
            ("cut off", candidate(OURS[:len(OURS) // 8]), "is cut off"),
            ("the CD's", candidate(cd), "not a forward"),
            ("with SizeOfImage 0", candidate(OURS[:entry + 40] + bytes(4) + OURS[entry + 44:]), "SizeOfImage 0x0"),
            ("without data directories", candidate(OURS[:entry + 76] + bytes(4) + OURS[entry + 80:]), "0 data directories"),
            ("without an entry point", candidate(OURS[:entry] + bytes(4) + OURS[entry + 4:]), "is not in code")):
        refused(cd, "bin/MFC42.DLL " + what, "install", change, word)
    print("mfc42 install: %s" % ("%d FAILED" % bad if bad else "ok"))
    sys.exit(1 if bad else 0)


main()
