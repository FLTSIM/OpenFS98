#!/usr/bin/env python3
"""The string resources of tools/difftest/mfcdiff.c (#4160, #1194, #2817): writes res0.rc .. res3.rc into the folder given.
Resource `id` of file n reads "n.id:" and the alphabet repeated to LENGTHS[id] characters; the formats of #2817 are FORMATS. The same
lengths and formats stand in mfcdiff.c, which computes each text again."""
import os, sys

LENGTHS = {100: 7, 101: 253, 102: 254, 103: 255, 104: 256, 105: 300, 106: 511, 107: 512, 108: 700, 109: 1023}
ALPHABET = "abcdefghijklmnopqrstuvwxyz"
FORMATS = {300: "x=%d", 301: "%s and %-8s|", 302: "%*d|%.*s|", 303: "%f %e %g %#x %c", 304: "%-300d=%s"}


def text(n, ident):
    head = "%d.%d:" % (n, ident)
    return head + "".join(ALPHABET[i % 26] for i in range(LENGTHS[ident] - len(head))) if LENGTHS[ident] > len(head) else head[:LENGTHS[ident]]


for n in range(4):
    rows = ['%d "%s"' % (i, text(n, i)) for i in sorted(LENGTHS)]
    rows += ['%d "%s"' % (i, f) for i, f in sorted(FORMATS.items())]
    rows += ['57344 "Title.%d"' % n]                                  # 0xe000: the application's title (#5923)
    rows += ['61472 "F020.%d"' % n, '61473 "F021.%d"' % n]    # #5651's default 0xf020, and its neighbour
    with open(os.path.join(sys.argv[1], "res%d.rc" % n), "w") as f:
        f.write("STRINGTABLE\nBEGIN\n" + "".join("    %s\n" % r for r in rows) + "END\n")
