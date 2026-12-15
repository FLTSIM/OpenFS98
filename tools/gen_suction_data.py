#!/usr/bin/env python3
"""Extract Cessna suction's two bitmaps and re-assert its layout; the image is committed C (src/gauges/suction_*.inc).

Build mode reads only the bytes the resource view keeps (gen_warning_data.extract: the headers,
the export directory, the relocation directory's entries and the bitmaps). `--check` also reads
the .data image, the relocation-target words and the two clamp-bound doubles at RVA 0x2000, and
writes nothing under bin/.
"""
import argparse
import struct
from dialogmap import Fs98Pe, SurveyError
from gen_warning_data import extract


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--check', action='store_true', help='every assert against retail, nothing written')
    args = parser.parse_args()
    if args.check:
        pe = Fs98Pe('orig/Gauges/CESSSUC.GAU')
        if struct.unpack('<dd', pe.read_bytes(pe.file_offset(0x2000, 16), 16)) != (8.0, 2.0):
            raise SurveyError('reference suction clamp bounds changed')
    extract('suction', 'orig/Gauges/CESSSUC.GAU', 0x214c0000, 0x298, 0x260, 0x270, {
        0x1020: 'suction_clamp', 0x1060: 'suction_install',
        0x10b0: 'suction_unmark', 0x10c0: 'suction_prepare',
        0x10d0: 'suction_update', 0x10f0: 'suction_draw',
        0x1100: 'suction_release', 0x1130: 'suction_noop',
        0x1140: 'suction_failures',
    }, 19, [(0x1000, 0x409, 0x16ac8), (0x2000, 0x409, 0x1148)], args.check)


if __name__ == '__main__':
    main()