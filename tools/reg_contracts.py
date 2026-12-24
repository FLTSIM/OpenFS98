#!/usr/bin/env python3
"""Compare what each Linkage function leaves in the registers between two game runs.

    tools/reg_contracts.py retail/regs.txt ours/regs.txt [more pairs...] [--module NAME] [--require OFFSET,...]

Written by FRAMELOCK_REGS (tools/drive/framelock.c).  Run with one of our modules alone in a
retail game the callers are retail's, so the same call must leave the same thing:

  BREAKS   retail kept the register on every call and ours did not.  Retail's assembly callers
           are entitled to rely on this, as MAIN relies on UTIL's +0x60 for cx.
  LEAVES   retail changes the register, and ours came back with different values.  For eax it
           may be a result; otherwise a leftover that matters only if a caller reads it.  A
           pointer into the module's own data differs without meaning anything.
  x87      the depth of the x87 stack changed differently.
  CARRY    the carry flag came back differently; some assembly services return it.
  CALLS    the slot was called a different number of times.
  not called in ours, not called in retail   only the other side called the slot, so nothing was compared.

Where both logs have a regcalls.txt beside them (FE's), the services relation() names are also compared call by call: the way out,
and each register by what the CD defines of it, equal numbers or not:

  VALUES   ours broke that relation, or left the function another way.  The line shows the first.
  "N differ: relation"   how often it holds with different numbers, with the first pair.

LEAVES and BREAKS are only meaningful while the run has not diverged, which tools/reg_contracts.sh reports.
Registers holding unrelated leftovers reach a function without mattering, so differing input
registers are not held against it.

Exits 1 on a malformed, repeated or never called record, on a BREAKS, on unequal CALLS, on a slot only one side
called, when no slot was compared, on VALUES, and when a slot of --require (offsets in --module's Linkage) was not.
"""
import collections
import os
import re
import sys

NAMES = ("eax", "ecx", "edx", "ebx", "esi", "edi", "ebp", "x87", "carry")

# What follows these offsets is not services: DYNAMIC's interpreter dispatches through it.
INTERNAL_FROM = {"DYNAMIC": 0x20}


def read(path):
    table = {}
    for number, line in enumerate(open(path), 1):
        field = line.split()
        try:
            if len(field) != 4 + 2 * len(NAMES) or not line.endswith("\n"):
                raise ValueError("not a whole record")
            if not all(re.fullmatch("[0-9a-f]{8}", f) for f in field[1:]):      # framelock.c's put_hex
                raise ValueError("not eight hex digits")
            key, calls = (field[0], int(field[1], 16)), int(field[2], 16)
            kept = [int(k, 16) for k in field[5::2]]
            if key in table:
                raise ValueError("a second record of the slot")
            if not calls or max(kept) > calls:
                raise ValueError("no calls, or more kept than called")
        except ValueError as error:
            sys.exit("BAD RECORD %s:%d: %s" % (path, number, error))
        table[key] = {"calls": calls, "in": field[3], "out": field[4::2], "kept": kept}
    return table


def read_calls(path):
    """[(offset, exit, in, out, what the last import this call itself made left, or None)]"""
    calls, last = [], {}
    for number, line in enumerate(open(path), 1):
        kind, *field = line.split()
        if kind not in ("C", "I"):          # a module and where it is
            continue
        if len(field) != 5 + 2 * len(NAMES) or not line.endswith("\n"):
            sys.exit("BAD RECORD %s:%d: not a whole call" % (path, number))
        own, caller, offset, *word = [int(f, 16) for f in field]
        if kind == "I":
            last[caller] = word[3::2]
        else:
            calls.append((offset, tuple(word[:2]), word[2::2], word[3::2], last.get(own)))
    return calls


def relation(call, i):
    """What the CD defines of register i in retail's call, or None for a service not compared: "exact" (the same number), "half" (the
    high half kept), "left" (what the last import left; before any, as "either"), "either" (kept if retail's was, else exact), or
    the number of the register whose old value it takes.  ecx and edx by service; FE +0x18 and +0x40 by the way out."""
    relations = {0x28: ("exact", "exact"), 0x2c: ("exact", "exact"), 0x30: ("left", "exact"), 0x44: ("left", "left"), 0x50: ("left", "left"),
                 0x54: (1, "exact"), 0x5c: ("either", 2), 0x60: ("exact", 2), 0x68: ("half", 2), 0x6c: ("half", 2), 0x18: (), 0x40: ()}
    offset, (before, after), _, out, last = call
    before, after, result = before >> 16, after >> 16, out[0]
    if offset not in relations:
        return None
    if i in (0, 8):
        return "exact"
    if i > 2:
        if offset == 0x18 and before not in (5, 0x63) and after == 5:       # state 4 ran: FE-18-PUSH
            return {3: 4, 4: 5, 5: "exact", 6: 6}[i]
        return {3: 6, 4: 3, 5: 4, 6: 6}[i] if offset == 0x40 and result == 0xffffffff else i      # FE-40-CONVENTION
    if offset == 0x18:
        return i if before == 0x63 else "left" if before == 5 and result == 0 and last else "either"
    if offset == 0x40:
        return "left" if result else "either"
    if offset == 0x30 and i == 2 and out[2]:        # with areas the walk's multiplication clears it (206c32c9)
        return "left"
    return relations[offset][i - 1]


def holds(rule, i, r, o):
    """Ours keeps to the rule, and so does retail, or the rule is wrong."""
    same = r[3][i] == o[3][i]
    if rule == "exact":
        return same
    if rule == "half":
        return r[3][i] & 0xffff == o[3][i] & 0xffff and all(c[3][i] >> 16 == c[2][i] >> 16 for c in (r, o))
    if rule == "left" and r[4]:
        return bool(o[4]) and all(c[3][i] == c[4][i] for c in (r, o))
    old = i if rule in ("left", "either") else rule
    kept = [c[3][i] == c[2][old] for c in (r, o)]
    return all(kept) or same and rule in ("left", "either") and not kept[0]


def compare_calls(retail_path, ours_path):
    """[(offset, finding)] and {(offset, register, rule): [values that differ, calls, first retail value, first of ours]}"""
    retail, ours = read_calls(retail_path), read_calls(ours_path)
    found, why = [], {}
    if [c[0] for c in retail] != [c[0] for c in ours]:
        return [(None, "VALUES: other calls, or in another order")], why
    for number, (r, o) in enumerate(zip(retail, ours)):
        if relation(r, 0) is None:
            continue
        if r[1] != o[1]:
            found.append((r[0], "VALUES exit, call %d: %08x>%08x, ours %08x>%08x" % ((number,) + r[1] + o[1])))
        for i, name in enumerate(NAMES):
            if name == "x87":
                continue
            rule = relation(r, i)
            if not holds(rule, i, r, o):
                found.append((r[0], "VALUES %s, call %d (%s): %08x, ours %08x" % (name, number, rule, r[3][i], o[3][i])))
            elif r[3][i] != o[3][i]:
                rule = "the caller's " + NAMES[rule] if isinstance(rule, int) else rule
                why.setdefault((r[0], name, rule), [0, r[3][i], o[3][i]])[0] += 1
    return found, why


def main():
    args = sys.argv[1:]
    module = None
    if "--module" in args:
        at = args.index("--module")
        module = args[at + 1].upper()
        del args[at:at + 2]
    required = []
    if "--require" in args:
        at = args.index("--require")
        required = [int(offset, 16) for offset in args[at + 1].split(",") if offset]
        del args[at:at + 2]
    if module == "" or required and not module or not args or len(args) % 2:
        sys.exit("reg_contracts.py: needs pairs of logs, and a name after --module")
    found = collections.defaultdict(set)
    calls = collections.Counter()
    explained = []
    for retail_path, ours_path in zip(args[0::2], args[1::2]):
        retail, ours = read(retail_path), read(ours_path)
        each = [os.path.join(os.path.dirname(path), "regcalls.txt") for path in (retail_path, ours_path)]
        if module in (None, "FE") and any(map(os.path.exists, each)):
            if not all(map(os.path.exists, each)):
                sys.exit("BAD RECORD: only one of " + " ".join(each))
            values, why = compare_calls(*each)
            for offset, finding in values:
                key = ("FE", offset or 0)
                if finding.split(",")[0] not in " ".join(found.get(key, ())):       # the first of each kind
                    found[key].add(finding)
            explained += [(offset, "%s: %s +0x%02x %s, %d differ: %s (%08x, ours %08x)" % ((retail_path, "FE", offset, name, n, reason, a, b)))
                          for (offset, name, reason), (n, a, b) in why.items()]
            for path, table in zip(each, (retail, ours)):
                counts = collections.Counter(c[0] for c in read_calls(path))
                if any(counts[key[1]] != row["calls"] for key, row in table.items() if key[0] == "FE"):
                    sys.exit("BAD RECORD %s: not the calls of regs.txt" % path)
        for key in sorted(retail.keys() | ours.keys()):
            if module and key[0] != module:
                continue
            if key[1] >= INTERNAL_FROM.get(key[0], 1 << 30):
                continue
            r, o = retail.get(key), ours.get(key)
            if r is None or o is None:
                found[key].add("not called in " + ("retail" if r is None else "ours"))
                continue
            calls[key] += r["calls"]
            if o["calls"] != r["calls"]:        # the frame lock makes them equal, retail with retail and with ours
                found[key].add("CALLS %d, ours %d" % (r["calls"], o["calls"]))
            for i, name in enumerate(NAMES):
                if i < 7 and r["kept"][i] == r["calls"] and o["kept"][i] != o["calls"]:
                    found[key].add("BREAKS " + name)
                if r["out"][i] != o["out"][i]:
                    if name in ("x87", "carry"):
                        found[key].add(name.upper())
                    elif not (i < 7 and r["kept"][i] == r["calls"]):
                        found[key].add("LEAVES " + name)
    for key in sorted(found):
        order = sorted(found[key], key=lambda s: (not s.startswith("BREAKS"), s))
        print("%s +0x%02x (%d calls): %s" % (key[0], key[1], calls[key], ", ".join(order)))
    print("%d of %d slots called have a finding" % (len(found), len(calls) + len([k for k in found if k not in calls])))
    for _, line in explained:
        print(line)
    print("compared: " + " ".join("%s+0x%02x" % key for key in sorted(calls)))
    if not calls:
        print("NOTHING COMPARED: no slot%s was called on both sides" % (" of " + module if module else ""))
        return 1
    missing = [offset for offset in required if (module, offset) not in calls]
    if missing:
        print("REQUIRED, not compared: " + " ".join("%s+0x%02x" % (module, offset) for offset in missing))
        return 1
    return 1 if any(s.startswith(("BREAKS", "CALLS", "VALUES", "not called")) for v in found.values() for s in v) else 0


if __name__ == "__main__":
    sys.exit(main())
