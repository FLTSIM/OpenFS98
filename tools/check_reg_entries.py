#!/usr/bin/env python3
"""Story 1.9j4's lint: tools/difftest/regs_entries.inc, the list regslots.h compares by, against the CD's binaries.

    python3 -B tools/check_reg_entries.py              needs orig/ and i686-w64-mingw32-objdump
    python3 -B tools/check_reg_entries.py --self-test  altered lists must fail

Every code cell of the module's Linkage (+4, +8 and +0x18 on) and every dialog table row is one row of the list and the other way round:
address, dialog id, order and flags, the table's end, and the bytes popped by every `ret` that the entry's code reaches. For a factory also:
the class (vtable) is stored by the module's code. Every row names a harness that is in tools/difftest."""
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIST = "tools/difftest/regs_entries.inc"
FILES = {"ADVDRV": "Modules/ADVDRV.DLL", "MPCHAT": "Modules/mpchat.DLL", "FE": "Modules/FE.DLL", "CHAIN": "Modules/CHAIN.DLL",
         "WINDOW": "Modules/WINDOW.DLL", "WORLD": "English/World.DLL", "ALERTS": "English/Alerts.DLL", "HELP": "English/Help.DLL",
         "SIM": "English/Sim.DLL", "VIEWS": "English/Views.DLL", "FLIGHTS": "English/Flights.DLL",
         "MP_DIALOG": "English/mpdialog.dll", "OPTIONS": "English/Options.DLL",
         "ACONTAIN": "Modules/ACONTAIN.DLL", "ANALYSIS": "Modules/ANALYSIS.DLL", "ATC": "Modules/ATC.DLL",
         "DYNAMIC": "Modules/DYNAMIC.DLL", "LANDME": "Modules/LANDME.DLL", "REALITY": "Modules/REALITY.DLL",
         "SLEW": "Modules/SLEW.DLL", "WINMSG": "Modules/WINMSG.DLL",
         "BOOSTER": "Modules/BOOSTER.DLL", "DEMO": "Modules/DEMO.DLL", "FACIL": "Modules/facil.dll", "MULTIP": "Modules/multip.dll",
         "SOUND": "Modules/SOUND.DLL", "WEATHERM": "Modules/WEATHERM.DLL",
         "NUMERIC": "Modules/NUMERIC.DLL", "UTIL": "Modules/UTIL.DLL", "HG2D": "Modules/HG2D.DLL", "PANELS": "Modules/PANELS.DLL",
         "GLOBAL": "Modules/GLOBAL.DLL", "SIMSUI": "SIMSUI.DLL",
         "CONTROLS": "Modules/CONTROLS.DLL"}
SERVICES = {"ADVDRV": 0x34, "FE": 0x8c, "CHAIN": 0x24, "WINDOW": 0x90,      # the Linkage's size; the others end at +0x18
            "ACONTAIN": 0x40, "ANALYSIS": 0x40, "ATC": 0x2c, "DYNAMIC": 0x1c, "LANDME": 0x1c, "REALITY": 0x20, "SLEW": 0x1c,
            "WINMSG": 0x28,
            "BOOSTER": 0x20, "DEMO": 0x40, "FACIL": 0x34, "MULTIP": 0x3c, "SOUND": 0x48, "WEATHERM": 0x60,
            "NUMERIC": 0x24, "UTIL": 0xcc, "HG2D": 0xc0, "PANELS": 0xac, "GLOBAL": 0xc, "SIMSUI": 0xc, "CONTROLS": 0x60}                                                      # DYNAMIC's +0x20 on is its dispatch table
ROW = re.compile(r'\{ "(\w+)", "(\w+)", (\w+), (\w+), (\d+), (\w+), "([\w,]+)", ([^"]*?), (NULL|"\w+"), (\w+), (\w+), (\w+), (\w+), (\w+) \},$')


class Image:
    def __init__(self, path):
        self.data = b = open(path, "rb").read()
        pe = struct.unpack_from("<I", b, 60)[0]
        self.base = struct.unpack_from("<I", b, pe + 52)[0]
        first = pe + 24 + struct.unpack_from("<H", b, pe + 20)[0]
        self.sections = [struct.unpack_from("<4I", b, first + 40 * i + 8) + struct.unpack_from("<I", b, first + 40 * i + 36)
                         for i in range(struct.unpack_from("<H", b, pe + 6)[0])]
        self.exports = struct.unpack_from("<I", b, pe + 24 + 96)[0]
        self.path, self.code, self.next = path, {}, {}
        self.read()

    def read(self, *start):
        text = subprocess.run(["i686-w64-mingw32-objdump", "-d", "--no-show-raw-insn", *start, self.path], capture_output=True, text=True,
                              check=True).stdout
        got = {int(m[1], 16): m[2] for m in re.finditer(r"^\s*([0-9a-f]+):\t(.*?)\s*$", text, re.M)}
        order = sorted(got)
        self.code.update(got)
        self.next.update(zip(order, order[1:]))

    def at(self, rva):
        for size, start, raw, where, _ in self.sections:
            if start <= rva < start + max(size, raw):
                return rva - start + where
        raise ValueError("%#x is in no section" % rva)

    def u32(self, rva):
        return struct.unpack_from("<I", self.data, self.at(rva))[0]

    def is_code(self, address):
        return any(s[1] <= address - self.base < s[1] + s[0] and s[4] & 0x20000000 for s in self.sections)

    def linkage(self):
        count, functions, names, ordinals = struct.unpack_from("<4I", self.data, self.at(self.exports) + 24)
        for i in range(count):
            name = self.at(self.u32(names + 4 * i))
            if self.data[name:name + 8] == b"Linkage\0":
                return self.u32(functions + 4 * struct.unpack_from("<H", self.data, self.at(ordinals) + 2 * i)[0])
        raise ValueError("no Linkage")

    def pops(self, rva):
        """The operands of every ret the code at rva reaches by jumps."""
        todo, seen, found = [rva + self.base], set(), set()
        while todo:
            pc = todo.pop()
            if pc not in self.code:         # a jump table before it: the linear disassembly ran over its start
                self.read("--start-address=%#x" % pc, "--stop-address=%#x" % (pc + 0x400))
            while pc in self.code and pc not in seen:
                seen.add(pc)
                text = self.code[pc]
                if text.startswith("ret"):
                    found.add(int(text.split("$")[1], 16) if "$" in text else 0)
                    break
                target = re.match(r"j\w+\s+0x([0-9a-f]+)$", text)
                if target:
                    todo.append(int(target[1], 16))
                if text.startswith("jmp"):
                    break
                pc = self.next.get(pc)
        return found


def parse(text):
    rows = []
    for line in text.splitlines():
        if line.startswith("{"):
            m = ROW.match(line)
            if not m:
                raise ValueError("unreadable row: " + line)
            module, kind, ident, rva, pops, flags, harness, compare, function, dialog, vtable, *_ = m.groups()
            rows.append(dict(module=module, kind=kind, id=int(ident, 0), rva=int(rva, 0), pops=int(pops), flags=int(flags, 0),
                             harness=harness.split(","), function=function, vtable=int(vtable, 0)))
    return rows


def check(rows, images):
    errors = ["%s: no image is known" % m for m in {r["module"] for r in rows} - set(FILES)]
    for module in FILES:
        image, mine = images[module], [r for r in rows if r["module"] == module]
        link = image.linkage()
        want = {off: image.u32(link + off) - image.base for off in range(4, SERVICES.get(module, 0x18), 4)
                if off not in (0xc, 0x10, 0x14) and image.is_code(image.u32(link + off))}
        have = [(r["id"], r["rva"]) for r in mine if r["kind"] != "factory"]
        if sorted(want.items()) != sorted(have):
            errors.append("%s: Linkage %s, listed %s" % (module, sorted(want.items()), sorted(have)))
        if any(r["kind"] != {4: "init", 8: "deinit"}.get(r["id"], "slot") for r in mine if r["kind"] != "factory"):
            errors.append(module + ": a wrong kind")
        table, dialogs = image.u32(link + 0x14), []
        while table and image.u32(table - image.base):
            ident, create, flags = (image.u32(table - image.base + 4 * i) for i in range(3))
            dialogs.append((ident, create - image.base, flags))
            table += 12
        listed = [(r["id"], r["rva"], r["flags"]) for r in mine if r["kind"] == "factory"]
        if dialogs != listed:
            errors.append("%s: dialogs %s, listed %s" % (module, dialogs, listed))
        stored = {int(x, 16) for t in image.code.values() for x in re.findall(r"movl\s+\$0x([0-9a-f]+),", t)}
        for r in mine:
            name = "%s %s %#x" % (module, r["kind"], r["id"])
            if image.pops(r["rva"]) != {r["pops"]}:
                errors.append("%s: pops %s, listed %d" % (name, sorted(image.pops(r["rva"])), r["pops"]))
            if r["function"] == "NULL":
                errors.append(name + ": our function is not named")
            if r["vtable"] and r["vtable"] + image.base not in stored:
                errors.append(name + ": no code stores the class")
            errors += ["%s: no harness %s" % (name, h) for h in r["harness"]
                       if not os.path.exists(os.path.join(ROOT, "tools/difftest", h + ".c"))]
    return errors


def main():
    with open(os.path.join(ROOT, LIST)) as f:
        text = f.read()
    images = {m: Image(os.path.join(ROOT, "orig", p)) for m, p in FILES.items()}
    errors = check(parse(text), images)
    if "--self-test" in sys.argv[1:] and not errors:
        lines = [n for n, line in enumerate(text.splitlines()) if line.startswith("{")]

        def altered(change):
            all_lines = text.splitlines()
            change(all_lines)
            return check(parse("\n".join(all_lines)), images)

        def sub(n, a, b):
            def change(all_lines):
                new = re.sub(a, b, all_lines[n], count=1)
                assert new != all_lines[n], (a, all_lines[n])
                all_lines[n] = new
            return change

        def swap(all_lines):
            n = next(i for i in lines if '"WORLD", "factory"' in all_lines[i])
            all_lines[n], all_lines[n + 1] = all_lines[n + 1], all_lines[n]
        factory = next(i for i in lines if '"WORLD", "factory"' in text.splitlines()[i])
        cases = {"a row left out": lambda a: a.pop(lines[2]), "a factory left out": lambda a: a.pop(factory), "two factories swapped": swap,
                 "a row twice": lambda a: a.insert(lines[0], a[lines[0]]), "another address": sub(lines[2], "0x00001160", "0x00001161"),
                 "other bytes": sub(lines[2], "0x00001160, 4", "0x00001160, 8"), "other flags": sub(factory, "8, 0,", "8, 4,"),
                 "another class": sub(factory, "0x1e390", "0x1e394"), "no function of ours": sub(lines[2], '"adv_running_entry"', "NULL"),
                 "no such harness": sub(lines[2], "advdrvdiff", "advdrvdif")}
        errors = ["self-test: %s passes" % name for name, change in cases.items() if not altered(change)]
        if not errors:
            print("self-test: %d altered lists fail" % len(cases))
    for error in errors:
        print("check_reg_entries: " + error)
    if not errors:
        print("register entries: %d rows as on the CD" % len(parse(text)))
    return bool(errors)


if __name__ == "__main__":
    sys.exit(main())
