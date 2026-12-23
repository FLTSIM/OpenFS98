#!/usr/bin/env python3
"""Which function a built SIM1 has in the nine places where retail's registers matter: the six services, init and deinit in
its Linkage and the situation message in its CHAIN callbacks.

    python3 -B tools/check_sim1_bindings.py IMAGE on|off

With the retail ABI (on) each is the adapter of sim1_native.c or sim1_small.c, without it (off) the C function itself.  Every
run also checks that no two of the nine could be swapped unseen."""
import sys
sys.dont_write_bytecode = True
import struct
from check_data_image import coff_symbol_in, sec_headers

# place: (table symbol, offset, the adapter, the C function)
PLACES = {
    'Linkage +0x04 init': ('_sim1_native_image', 0x58 + 0x04, '_sim1_linkage_init', '_sim1_init_core'),
    'Linkage +0x08 deinit': ('_sim1_native_image', 0x58 + 0x08, '_sim1_linkage_deinit', '_sim1_deinit_core'),
    'Linkage +0x18 descriptor': ('_sim1_native_image', 0x58 + 0x18, '_sim1_linkage_descriptor', '_sim1_service_descriptor@4'),
    'Linkage +0x28 word': ('_sim1_native_image', 0x58 + 0x28, '_sim1_linkage_word', '_sim1_service_word@4'),
    'Linkage +0x2c scaled': ('_sim1_native_image', 0x58 + 0x2c, '_sim1_linkage_scaled', '_sim1_service_scaled@4'),
    'Linkage +0x30 vector': ('_sim1_native_image', 0x58 + 0x30, '_sim1_linkage_vector', '_sim1_service_vector@12'),
    'Linkage +0x34 reset': ('_sim1_native_image', 0x58 + 0x34, '_sim1_linkage_reset', '_sim1_service_reset@4'),
    'Linkage +0x38 wind': ('_sim1_native_image', 0x58 + 0x38, '_sim1_linkage_wind', '_sim1_service_wind'),
    'CHAIN list 0x14': ('_sim1_callbacks', 8, '_sim1_linkage_situation@8', '_sim1_situation_message@8'),
}


def rva_of(image, name):
    rva, _, error = coff_symbol_in(image, None, name)
    if error:
        raise SystemExit('check_sim1_bindings: %s' % error)
    return rva


def wrong(image, abi):
    pe = struct.unpack_from('<I', image, 0x3c)[0]
    base = struct.unpack_from('<I', image, pe + 24 + 28)[0]
    out = []
    for place, (table, offset, adapter, function) in PLACES.items():
        want = adapter if abi == 'on' else function
        if word(image, table, offset)[0] != base + rva_of(image, want):
            out.append('%s does not hold %s' % (place, want))
    return out


def word(image, table, offset):
    """(value, file offset) of a table's word"""
    rva = rva_of(image, table) + offset
    at = next(raw + rva - start for size, start, _, raw in sec_headers(image) if start <= rva < start + size)
    return struct.unpack_from('<I', image, at)[0], at


def main():
    if len(sys.argv) != 3 or sys.argv[2] not in ('on', 'off'):
        raise SystemExit(__doc__)
    image, abi = open(sys.argv[1], 'rb').read(), sys.argv[2]
    bad = wrong(image, abi)
    if bad:
        print('\n'.join('%s: %s' % (sys.argv[1], b) for b in bad))
        return 1
    places = list(PLACES.values())
    for i, first in enumerate(places):
        for second in places[i + 1:]:
            (a, at), (b, bt) = word(image, *first[:2]), word(image, *second[:2])
            swapped = bytearray(image)
            struct.pack_into('<I', swapped, at, b)
            struct.pack_into('<I', swapped, bt, a)
            assert len(wrong(bytes(swapped), abi)) == 2, (first, second)
    print('%s: %d entries bound as intended, retail ABI %s; every swap of two is refused' % (sys.argv[1], len(places), abi))
    return 0


if __name__ == '__main__':
    sys.exit(main())
