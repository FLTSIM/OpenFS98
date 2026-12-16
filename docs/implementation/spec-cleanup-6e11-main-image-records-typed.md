---
title: 'Cleanup 6e11: MAIN image: radio retune records and dialog exchange data typed by structure'
type: 'cleanup'
status: 'done'
created: '2026-12-15'
baseline_commit: 'd1f373f'
---

# Cleanup 6e11: MAIN image: radio retune records and dialog exchange data typed by structure

## Intent

`src/main/main_image.inc` is MAIN's `.data` image as one typed value per macro. Apart from a few named tables, it is written
as raw `U32`/`U16`/`U8` runs marked "meaning not yet known". `docs/implementation/deferred-work.md` (source_spec
`spec-1-4o-main-data.md`, summary "Type more of `src/main/main_image.inc` by structure:") asks for two things:

- type the radio retune records, using `radio_retune()`'s layout;
- type the clock and other dialog descriptors, using `main_clockdlg.inc` and `main_dialogs.inc`.

This cleanup does both. The bytes do not change: the linked `bin/MAIN.DLL` must be identical before and after.

## Design

1. **Radio retune records.** `radio_retune(rec)` (`src/main/main_radios.inc:396`) reads six 24-byte records at `.data`
   +0x748a, +0x74a2, +0x74ba, +0x74d2, +0x74ea and +0x7502 (`radio_list3`, `main_radios.inc:459-464`). The fields are:
   +0 latitude, +4 longitude, +8 altitude (each compared against GLOBAL +0x564/+0x56c/+0x574), +0xc the horizontal box,
   +0x10 the altitude box, and +0x14 the retune routine (a retail `.text` address, kept raw and mapped by the `switch`).
   The +0xc and +0x10 words are the horizontal and altitude thresholds. Longitude is converted through UTIL `+0x48`
   before its comparison, and the retune is skipped when all three tests pass.
   The image currently splits them across `AT(0x7435)` and `AT(0x7496)` (`main_image.inc:2596-2617`):
   - Keep the `AT(0x7435)` run as it is. It ends at +0x747b, and the zero gap from there up to +0x748a stays unwritten.
   - Replace `AT(0x7496)`'s run with a six-record block at `AT(0x748a)` ending at +0x751a. The first record's first three
     dwords are zero, now written explicitly.
   - Use a new macro (for example `RETUNE(lat, lon, alt, box, box_alt, routine)`, six `U32`s), one record per line, each
     line naming its routine (`radio_tune_nav` and the others, from the `switch`).
   - Keep each "retail code address, kept raw" comment.
   (Codex spec review 2026-12-15 decoded all six against retail.)
2. **Dialog exchange data.** `main_dialogs.inc` and `main_clockdlg.inc` read `.data` through `V(0x208.....)`.
   - **Task 1 (read-only).** Make an inventory of every such address. Classify each as one of: an exchange descriptor
     table (UTIL `+0x8c`/`+0x90`, 20-byte descriptors; layout in the header comment of `src/util/util_exchange.c` and
     `docs/modules/util.md` "The exchange engine"), a dialog descriptor (passed to HOST `+0x10c`; answer at +0, callback
     at +4, installed by `main_install`, `src/main/main.c:241-275`), a field or callback table, a record array that the
     code fills at run time, or a scalar.
   - For each table, take its length from the code (an exchange table's `n` × 20). Do not infer it from the bytes.
     Expected (verify): `+0x1e0` × 1, `+0x1f8` × 5, `+0x6b8` × 5, `+0x1260` × 4 (`main_dialogs.inc`), and the clock's
     calls in `main_clockdlg.inc` (from :479).
   - **The clock's calls overlap.** `+0x430` × 15 and `+0x560` × 11 are the full runs. The shorter calls, including
     `+0x520` × 3 and `+0x628` × 1, are views into them. Emit each run once, as one initializer. List every view in
     the inventory and as a comment on the descriptor where it starts. Never write a byte twice: no overlapping
     designated initialisers. Preserve the unwritten gap at `+0x55c..+0x55f`.
   - Type every exchange descriptor table whose length the code proves. Use a new macro `XDESC(...)` that emits five
     `U32`s, in the field order and meaning that `src/util/util_exchange.c:77` documents. Name each block after its
     dialog (`dialog 0x1305 (command 0x1309)`).
   - **Dialog descriptors (parameter blocks passed to HOST `+0x10c`).** Type only the proven 8-byte prefix: +0 the
     answer, +4 the validate callback (a raw retail code address, kept raw; `main_install` overwrites it). Leave the
     mixed body after it as it is.
   - Also list in the inventory, without typing them:
     - the clock's five field callbacks at `+0x418`;
     - its inline strings and calendar tables;
     - the module-24 import link at `+0x2c`.
   - **Placeholders.** Keep the raw callback addresses and the zero pointer placeholders that `main_pointers.inc`
     installs (such as `+0x1ec` and `+0x43c`): same value and same "installed from main_pointers.inc" comment.
   - Where a typed block starts before an existing `AT(...)` (for example the zero bytes just before `AT(0x06bc)` and
     `AT(0x1264)`), replace the existing initialiser bytes rather than adding a second one.
   - Type a field the code never reads as a plain value with a one-line comment, not a guessed name.
   - Record any address that is not one of these kinds, or whose length the code does not prove, in the handoff. Leave
     it as it is.
3. **Comments and macros.**
   - Update the header comment of `main_image.inc`: the list of tables typed by structure, and the zero-run rule (a typed
     record is written whole, zeros included).
   - Each new macro gets a one-line description in the header's "Macros:" paragraph.
   - A block that is now typed loses its "meaning not yet known" line and gets a one-line comment naming its reader
     (file:line).
4. **Docs.** In `docs/implementation/deferred-work.md`:
   - If both bullets of the "Type more of `src/main/main_image.inc` by structure:" entry are done, move it to
     `docs/implementation/deferred-work-resolved.md`, under `## Resolved by cleanup 6e11 (2026-12-15)`, in the format of
     the 6e10 section.
   - If any part is left, keep the entry, narrowed to what is left.
   - On the entry whose summary starts "MAIN's `main_image.inc` types only", add one `evidence:` line naming what 6e11
     typed (offset ranges) and leave the entry open.

## Tasks

1. Task 1 above (read-only), plus the six radio records' field values decoded from the current image (each record's
   six words, in hex).
2. **Baseline build (the identity rule).** Write `/home/steve/openfs98-verify/cleanup6e11/build_main.sh`, which takes
   an output directory, and run it from the worktree root under `nice -n 19`. It runs MAIN's step in
   `cmake/steps/all.cmake` (`OUTPUTS bin/MAIN.DLL`, from :156) exactly, in order:
   1. `mkdir -p bin`.
   2. `gen_main_bitmap.py orig/Modules/MAIN.DLL bin/main_kneeboard.bmp`, keeping the literal `orig/Modules/MAIN.DLL`
      pin key.
   3. `windres -Ibin src/main/main.rc -O coff -o bin/main.res`.
   4. The gcc link. Pass the module flags as separate arguments, from
      `python3 -B -c 'import sys; sys.path.insert(0, "tools"); import module_flags; print(" ".join(module_flags.FLAGS))'`,
      expanded unquoted.
   5. `check_data_image.py --hash MAIN`, run with `UPDATE` unset.

   Record into `/home/steve/openfs98-verify/cleanup6e11/before.txt`:
   - the raw `sha256sum`;
   - the normalised hash (`python3 -B tools/norm_pe.py`; raw DLL identity is timestamp-sensitive);
   - the gcc warnings;
   - the hash-check rc.

   Build the baseline twice. The two normalised hashes must agree before you edit anything. Identity below means the
   normalised hash.
3. Do Design 1 to 4.
4. **Identity.** Rebuild with the same lines and write `after.txt`. Require all of the following:
   - the same DLL hash (or `norm_pe` hash, as decided in task 2);
   - `check_data_image.py --hash MAIN` rc 0;
   - no gcc warning that is not already in `before.txt` (in particular no `-Woverride-init` from overlapping
     designated initialisers);
   - `src/main/main_pointers.inc` and `tools/data_images.txt` unchanged.
5. **Negative control.** `main.c` includes `main_image.inc` with a quoted include, so a scratch copy of the image alone
   is never picked up. Set up and run it as follows:
   1. Make a scratch directory holding copies of both `src/main/main.c` and the edited `main_image.inc`.
   2. Link from that `main.c`, keeping `-Isrc/main` for MAIN's other includes, into a scratch output.
   3. First build an unmodified scratch control. It must give the same normalised hash as `after.txt` and pass the hash
      check.
   4. Then, starting each time from the control copy, make two separate one-byte changes in the scratch image: one at
      +0x7496 (a radio record) and one at +0x6bc (a typed exchange descriptor).
   5. Each mutant must give a different hash. With `UPDATE` unset, `check_data_image.py --hash MAIN <scratch dll>`
      must print the `.data image … differs` diagnostic and exit rc 1.
   6. Confirm the worktree files are unchanged.
6. Run `python3 -B tools/check_raw_dumps.py` and `python3 -B tools/check_break_verdicts.py`, recording each exit code.
   `tools/main_breaks.py` anchors on MAIN source lines. Run
   `grep -n 'main_image' tools/main_breaks.py tools/*main*breaks*.py` and report whether any anchor names
   `main_image.inc`. If one does, stop and record it; do not edit runners.

## Boundaries

- Edit only:
  - `src/main/main_image.inc`;
  - `docs/implementation/deferred-work.md` and `docs/implementation/deferred-work-resolved.md`;
  - this spec's status line.
- Never edit:
  - any other file under `src/`, `include/` or `tools/`, including `main_pointers.inc`, `data_images.txt` and the break
    runners;
  - `cmake/`, `orig/` or AGENTS.md.
- Never write through the `orig` symlink.
- Never change a byte of the image. A value you believe is wrong is recorded in the handoff, not fixed.
- **No full build and no Wine** (another job is timing itself on this machine):
  - no `cmake --build`, no `tools/ofs`, no break runs;
  - only MAIN's four recipe lines, under `nice -n 19`.
- No git add, commit, push or stash. No `rm -rf` outside your own temporary directories, and no pkill.
- Do not touch `~/.wine`, `~/openfs98-verify/wine.lock` or `~/openfs98-verify/private-leases/`.

Codex reviewed this spec on 2026-12-15 (`~/openfs98-verify/cleanup6e11/spec-review.out`). Its six findings are folded in
above. No break-runner anchor names `main_image.inc`.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e11
cat /home/steve/openfs98-verify/cleanup6e11/before.txt /home/steve/openfs98-verify/cleanup6e11/after.txt
python3 -B tools/check_data_image.py --hash MAIN bin/MAIN.DLL; echo "hash rc=$?"
grep -c 'meaning not yet known' src/main/main_image.inc   # lower than at d1f373f
python3 -B tools/check_raw_dumps.py; echo "raw-dumps rc=$?"
python3 -B tools/check_break_verdicts.py; echo "break-verdicts rc=$?"
git status --short; git diff --check && echo diff-check-ok
```

**Expected:**

- the same DLL hash in `before.txt` and `after.txt`;
- the hash check, rc 0;
- fewer "meaning not yet known" lines than at d1f373f;
- both lints, rc 0;
- only Boundary files changed (plus the untracked `orig` symlink and this spec).

**Handoff file:** `/home/steve/openfs98-verify/cleanup6e11/implementer.md`. Include:

- the task 1 inventory table (address, kind, length and its proof as file:line, typed or not);
- the radio records decoded;
- the identity and negative-control output;
- the real verification output.
