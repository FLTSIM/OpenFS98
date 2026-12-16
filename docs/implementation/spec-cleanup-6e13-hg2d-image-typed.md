---
title: 'Cleanup 6e13: HG2D image: the "meaning not yet known" regions typed by structure from their readers'
type: 'cleanup'
status: 'in-progress'
created: '2026-12-16'
baseline_commit: 'e6225df'
---

# Cleanup 6e13: HG2D image: the "meaning not yet known" regions typed by structure from their readers

## Intent

`src/hg2d/hg2d_image.inc` is HG2D's `.data` image (0x28cd0 bytes), written one typed value per macro. 18 regions are
still labelled "meaning not yet known" or "layout not yet known". They include:

- the glyph bitmaps at +0x29d2;
- byte ramps and byte tables;
- halfword pairs;
- dword runs.

The open deferred entry in `docs/implementation/deferred-work.md` asks for this (source_spec
`spec-1-4n-g3d-data-strict-mixed.md`, summary starting "Revisit HG2D's `U8` regions"). It wants them typed "the way
G3D's image was typed in slice 14: by structure (names, counts, dwords, words, instruction lines) rather than by width
alone".

This cleanup does that for every region whose layout the HG2D code proves. A reader proves a layout when it shows the
element width, the count and the stride (a loop bound, an index scale or a table walk). The bytes do not change: the
linked `bin/HG2D.DLL` must be identical before and after. Cleanups 6e11/6e12 did the same for MAIN; follow their rules.

## Design

1. **Inventory (task 1, read-only).**
   - **Readers.** For each of the 18 regions, find every reader in `src/hg2d/*.c` and `*.inc`. The read paths are:
     - `BYTE(off)`, `HALF(off)` (`src/hg2d/hg2d_palette.inc:3-4`) and `WORD(off)` (`src/hg2d/hg2d.c:20`);
     - direct indexing `hg2d_image[...]` (e.g. `hg2d.c:44`);
     - casts `(T *)(hg2d_image + off)` (`hg2d.c:35`, `hg2d_affine.inc:270,282`, `hg2d_fill.inc:69,104-105`,
       `hg2d_device_palette.inc:10`);
     - asm `_hg2d_image+0x..` (`hg2d_device_commit.inc:21`, `hg2d_device_points.inc:72`, `hg2d_affine.inc:353`);
     - image words that hold a pointer into the image, which the code then dereferences (`WORD(0x4784 + r*4)` at
       `hg2d_disc.inc:64`, `WORD(0x1d88)` at `hg2d_fill.inc:212-218`); also every `hg2d_pointers.inc` target inside a
       region;
     - files read into the image (`hg2d_resource.inc:89,105`).
   - **Not image reads.** `GLOBAL_*(...)` (`hg2d_palette.inc:5-7`) reads another module's data, not this image. Do
     not count it.
   - **Run-time writes.** Also search for writes. Several regions are initial values that the code overwrites or
     remaps at run time:
     - +0x3280, overwritten at `hg2d_palette.inc:251`;
     - +0x4135, remapped at `hg2d_init.inc:50`;
     - +0x29a0..+0x29a3, four bytes remapped at `hg2d_init.inc:52` and read as bytes at `hg2d_blit.inc:43`. They are
       not one U32;
     - the +0x4e00 rows, remapped at `hg2d_init.inc:51`;
     - +0x4d40, written at `hg2d_disc.inc:43-46`; it is clip scratch;
     - +0x5ee8, reset at `hg2d_device_batch.inc:6` and decremented; it is a counter.

     Label such a region by its run-time role ("initial value of the ... counter/scratch/remap table"). Never call it
     a ramp, table or constant.
   - **Indexed reads.** A reader may index with a computed offset (`BYTE(0x3280 + i)`, `WORD(0x4de0 + 4 * k)`). Record
     the index range the code allows, from the loop bound or a mask.
   - **Columns of the inventory table:**
     - region (offset and current label);
     - readers (file:line);
     - element width;
     - count and stride, with the line that proves each;
     - what the code does with it (one line, e.g. "row phase added per scanline", "glyph rows for character c");
     - typed or not, and why.
     - overwritten at run time? (file:line of the write, or "no")
   - **Cross-checks.** Cross-check against `docs/modules/hg2d.md`, which already names some tables (row phases
     +0x45e4/+0x45f4, row tables +0x4de0/+0x4df0). Cross-check also against the CD disassembly
     (`objdump -d orig/Modules/HG2D.DLL`, image base 0x20730000, `.data` at RVA 0x62000) where our code's reader is
     unclear.
2. **Type what the code proves.**
   - **Width:** use the element width the reader uses (`U8`, `U16`, `U32`).
   - **Layout:** one row per line, matching the reader's stride (e.g. a glyph's rows on one line, a 0x80-byte table row
     on one line).
   - **Labels:** name the table in its region comment after what the reader does, and cite the reader (file:line).
   - **Macros:** add a macro only when a record shape repeats and the reader proves its fields (as `XDESC`/`RETUNE` did
     in MAIN). Give each new macro a line in the header's "Macros:" paragraph.
   - **Leave as it is:**
     - a region with no reader, or with only an unbounded index;
     - a region whose count is not proven.
     Record each one in the handoff.
   - **The three retail-code-address select tables** (+0x4204, +0x467c, +0x473c) stay raw values; never change them.
     - +0x4204 (dispatched at `hg2d_matrix.inc:124`) and +0x467c (`hg2d_affine.inc:307`) have dispatchers in our source.
       That source names only two targets: 0x20784d41 (`hg2d_matrix.inc:100,151`) and 0x20787805
       (`hg2d_affine.inc:163,298`). You may name a slot only if it holds one of those two.
     - +0x473c has no dispatcher in our source; leave it as it is.
     - +0x46fc is a flags table (`hg2d_affine.inc:305`), not code.
   - **Region notes from the spec review** (Sonnet, 2026-12-16, `~/openfs98-verify/cleanup6e13/spec-review-sonnet.out`;
     verify each against the code before you rely on it):
     - **+0x5e10 and +0x5e50.** These are one table of 28 dwords ending at +0x5e80, read as `WORD(0x5e10 + index*4)` and
       unpacked as ARGB (`hg2d_device_palette.inc:76-87`). Type it as 28 `U32`, not as a byte table plus tuples.
     - **+0x4e08.** Its rows are 256 bytes, not 0x80: 16 initialised rows (`hg2d_resource.inc:5-6`).
       `hg2d_perspective_fill.inc:19-22` can index up to 32 rows, past +0x5e00 (RETAIL BUG HG2D-5). Type nothing past
       +0x5e00 as part of this table.
     - **+0x29d2 glyphs.** Stride 11 and 10 rows are proven (`hg2d_draw.inc:369,378,387-392`). The index
       `(uint8_t)(code - 0x20)` is unbounded, up to 224 glyphs, which would overlap +0x30a0, +0x31fc and +0x3280.
       - Type only the glyph slots that end below the next proven table, and state the count.
       - Cover the existing `AT(0x29d2) U8(0x04)` / `AT(0x29db)` split without writing +0x29d2 twice.
     - **+0x4844.** These are 48 variable-length profiles (a row count, then widths), not rising rows. The 48 starts
       are the `HG2D_DATA_POINTER` targets (`hg2d_pointers.inc:12-59`), consumed at `hg2d_disc.inc:64-98`. Write one
       profile per line, with no fixed stride, and keep every pointer-target comment.
     - **No readers in our source:** +0x0d4e, +0x1d72, +0x437e, +0x43e4, +0x459e and +0x5ef6. Only +0x3fee..about
       +0x3ffd of +0x3ff0 is read (`hg2d_palette.inc:269-275`). Expect these to stay untyped unless objdump shows the
       retail loop that reads them (cite its address). The handoff and the deferred-work entry must list them as open.
     - **Bug ids.** Keep the RETAIL BUG ids (HG2D-5, HG2D-7) on the regions they concern.
3. **Rules carried over from 6e11/6e12 (all binding).**
   - **Bytes:**
     - Never write a byte twice: no overlapping designated initialisers and no `-Woverride-init`.
     - Where a typed block starts before an existing `AT(...)` run, replace the existing bytes; do not add a second
       initialiser.
     - Preserve every unwritten gap. Zero runs of 16 bytes or more stay unwritten unless inside a typed table.
   - **Slots and comments:**
     - Keep every installed-slot placeholder and its comment (the 55 `hg2d_pointers.inc` data pointers and the
       Linkage/service `cset=` slots read zero here).
     - Keep every "retail code address" comment.
     - Do not claim more than the code proves. No "never read", "padding", "unused" or "filled at run time" unless
       shown. A table the code reads only partly is described by what it reads, with the rest as plain values.
   - **Labels:**
     - A region that is now typed loses its "meaning not yet known" / "layout not yet known" label. A remainder that
       stays unknown keeps the label.
     - Update the header's description of what is typed by structure.
4. **Docs.**
   - In `docs/implementation/deferred-work.md`, on the entry whose summary starts "Revisit HG2D's `U8` regions", add
     one `evidence:` line naming what 6e13 typed (offset ranges and names) and what stays unknown and why.
   - The entry stays open, with an explicit list of what remains. Six regions have no reader in our source, so
     resolving it is not expected here.
   - Where a reader shows a table's meaning that `docs/modules/hg2d.md` lacks, add one line there.

## Tasks

1. **Task 1 inventory** (read-only).
2. **Baseline build (the identity rule).**
   - Write `/home/steve/openfs98-verify/cleanup6e13/build_hg2d.sh OUTDIR`. Model it on
     `/home/steve/openfs98-verify/cleanup6e12/build_main.sh`. It runs HG2D's step from `cmake/steps/all.cmake`
     (`OUTPUTS bin/HG2D.DLL`, around line 136) exactly, in order:
     1. `mkdir -p`;
     2. `windres src/hg2d/hg2d.rc -O coff -o OUTDIR/hg2d.res`;
     3. the full gcc link line copied verbatim, with `@MODULE_FLAGS@` expanded from
        `tools/module_flags.py` as separate arguments and the output and `.res` paths under OUTDIR;
     4. `check_data_image.py --hash HG2D OUTDIR/HG2D.DLL` with `UPDATE` unset.
   - Write `parse_image.py` for HG2D, adapted from `/home/steve/openfs98-verify/cleanup6e12/parse_image.py`. It expands
     `hg2d_image.inc` with `gcc -E -P -x c` and reports runs, overlaps, and an exact byte match against the image
     window in a built DLL.
   - Build the baseline twice under `nice -n 19`. Save to `before.txt`:
     - the raw hash and the normalised hash (`python3 -B tools/norm_pe.py`);
     - the gcc warnings;
     - the hash-check rc.
   - The two normalised hashes must agree before you edit. Identity below means the normalised hash.
3. **Do Design 2 to 4, one region at a time.** After each region:
   - rebuild;
   - run `parse_image.py`;
   - check the normalised hash.
   A region that changes the hash is fixed or undone before the next. Record each region's result in the handoff as
   you go.
4. **Identity.** Rebuild and write `after.txt`. Require all of the following:
   - the same normalised hash as `before.txt`;
   - the hash check, rc 0;
   - no new gcc warning;
   - `parse_image.py`: 0 overlaps and an exact match;
   - `src/hg2d/hg2d_pointers.inc` and `tools/data_images.txt` unchanged.
5. **Negative control.** `hg2d.c` includes the image with a quoted include, so a scratch copy of the image alone is
   never picked up.
   - **Setup:** make a scratch directory holding copies of every `src/hg2d/*.{c,inc,h,def,rc}`, with the edited image.
     `hg2d.c` includes `../../include/fs98/...` (lines 4 and 7), so the scratch copy must sit two levels below a tree
     that has `include/` (or link `include/` there). Link from that `hg2d.c` into a scratch output.
   - **Control:** first build an unmodified scratch control. It must match `after.txt` (record both the raw and the
     normalised hash) and pass the hash check.
   - **Mutants:** then, each time starting from the control copy, make a one-byte change in three newly typed regions:
     - a glyph row;
     - a byte table;
     - a halfword or dword table.
   - **Required result for each mutant:** a different hash, and the hash check failing with rc 1 (`UPDATE` unset).
   - **Afterwards:** confirm the worktree files are unchanged.
6. **Lints and anchors.**
   - Run `python3 -B tools/check_raw_dumps.py` and `python3 -B tools/check_break_verdicts.py`, recording each rc.
   - Run `grep -n hg2d_image tools/*breaks*.py tools/difftest/*.c` and report the result. If a break anchor or harness
     names a line of `hg2d_image.inc`, stop and record it.

## Boundaries

- **Edit only:**
  - `src/hg2d/hg2d_image.inc`;
  - `docs/implementation/deferred-work.md` and `docs/implementation/deferred-work-resolved.md`;
  - `docs/modules/hg2d.md` (one line per newly explained table, at most);
  - this spec's status line. Leave it `in-progress`; the user flips it.
- **Never edit:**
  - any other file under `src/`, `include/` or `tools/`, including `hg2d_pointers.inc`, `hg2d_projective_tables.inc`,
    `data_images.txt` and the break runners;
  - `cmake/`, `orig/` or AGENTS.md.
- **Never change a byte of the image.** A value you believe is wrong is recorded in the handoff, not fixed.
- **No full build and no Wine.** Other jobs use the machine.
  - No `cmake --build`, no `tools/ofs`, no break runs.
  - Run only HG2D's recipe lines, objdump and Python, under `nice -n 19`.
- **Git:** no add, commit, push or stash.
- **Files and processes:** no `rm -rf` outside your own temporary directories, and no pkill.
- **Do not touch** `~/.wine`, `~/openfs98-verify/wine.lock` or `~/openfs98-verify/private-leases/`.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e13
cat /home/steve/openfs98-verify/cleanup6e13/before.txt /home/steve/openfs98-verify/cleanup6e13/after.txt
grep -c 'not yet known' src/hg2d/hg2d_image.inc   # 18 at e6225df; lower now
python3 -B tools/check_raw_dumps.py; echo "raw-dumps rc=$?"
python3 -B tools/check_break_verdicts.py; echo "break-verdicts rc=$?"
git status --short; git diff --check && echo diff-check-ok
```

**Expected:**

- the same normalised hash in `before.txt` and `after.txt`;
- the hash check, rc 0;
- fewer than 18 "not yet known" labels;
- both lints, rc 0;
- only Boundary files changed (plus the untracked `orig` symlink and this spec).

**Handoff:** `/home/steve/openfs98-verify/cleanup6e13/implementer.md`. Include:

- the inventory table;
- the per-region results;
- the identity and negative-control output;
- the real verification output.
