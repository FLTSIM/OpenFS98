---
title: 'Cleanup 6e12: MAIN image: every remaining dialog exchange table and dialog descriptor typed by structure'
type: 'cleanup'
status: 'in-progress'
created: '2026-12-16'
baseline_commit: 'e6225df'
---

# Cleanup 6e12: MAIN image: every remaining dialog exchange table and dialog descriptor typed by structure

## Intent

Cleanup 6e11 (`docs/implementation/spec-cleanup-6e11-main-image-records-typed.md`) typed parts of
`src/main/main_image.inc`, MAIN's `.data` image:

- the radio retune records;
- the exchange tables and dialog descriptors read by `main_dialogs.inc` (dialogs 0x1203, 0x1304, 0x1305);
- the clock's exchange tables and descriptors (`main_clockdlg.inc`).

It added the `RETUNE` and `XDESC` macros. 126 regions are still marked "meaning not yet known". Many of them are
exchange tables and dialog descriptors for MAIN's other dialogs. The open deferred entry (summary starting "MAIN's
`main_image.inc` types only") asks to describe them as their readers settle their layout.

This cleanup does that for **every** remaining dialog exchange table and dialog descriptor that some MAIN source file
reads and whose length the code proves. The candidate readers are:

- `main_engines.inc`, `main_prefdlg.inc`, `main_limits.inc`, `main_radiodlg.inc`, `main_areas.inc`;
- `main_logbook.inc`, `main_flights.inc`, `main_start.inc`, `main_viewdlg.inc`, `main_wxdlg.inc`;
- `main_aircraft.inc`, `main_create.inc`;
- anything left in `main_dialogs.inc` beyond 6e11's three dialogs.

It also types any other callback-pointer table whose length the code proves. The bytes do not change: the linked
`bin/MAIN.DLL` must be identical before and after.

## Design

1. **Inventory (task 1, read-only).**
   - **What to list.** List every `.data` address that a MAIN source file reads through `V(0x208.....)` or a named
     macro (`VW_DLG`, `LB_DLG`, `WX_DEFAULT_BLOCK` and the like) and passes to:
     - UTIL `+0x8c`/`+0x90`, the exchange engine (`UTIL_PUT`/`UTIL_GET` or a direct `CALL(UTIL, 0x8c/0x90, ...)`);
     - HOST `+0x10c`, the dialog (`H_DIALOG` or `HOST_(0x10c, f2)`);
     - or a table walk.
   - **How to classify each one:**
     - an exchange descriptor table (20-byte descriptors, layout in `src/util/util_exchange.c:77` and
       `docs/modules/util.md` "The exchange engine");
     - a dialog parameter block (answer at +0, validate callback at +4, installed by `main_install`, `src/main/main.c`);
     - a field-callback or other pointer table installed by `main_install`;
     - a record array the code fills at run time;
     - a stack block (`ADDR(b)` of a local, so not image data);
     - a scalar.
   - **Lengths.** Take each table's length from the code (`n` × 20 for an exchange table, the loop bound for a walk).
     Never infer a length from the bytes. Where calls overlap, the longest run is the table and the shorter calls are
     views into it (as 6e11 did for the clock at +0x430/+0x560). Record every view and its call site.
2. **Type what the code proves.**
   - **Exchange tables:** `XDESC(...)`, one per descriptor.
   - **Dialog parameter blocks:** only the proven 8-byte prefix (`AT(x) U32(answer), U32(callback)`, with the raw
     retail callback address kept raw). The record array after the prefix is left as it is.
   - **Field-callback tables:** one raw code address per line, naming the routine `main_install` writes there
     (`main.c` file:line).
   - **Naming:** name each block after its dialog id and command, and cite its readers (file:line).
   - **What stays as it is:**
     - a value the code never reads gets a plain label (offset and "zero" or the value), not a guessed name;
     - an address whose length the code does not prove;
     - a region that belongs to something other than these kinds (menus, strings, state).
3. **Rules carried over from 6e11 (all binding).**
   - **Bytes:**
     - Never write a byte twice: no overlapping designated initialisers, and no `-Woverride-init`.
     - Where a typed block starts before an existing `AT(...)` run, replace the existing bytes rather than adding a
       second initialiser.
     - Preserve every unwritten gap; zero runs of 16 bytes or more stay unwritten unless inside a typed record.
   - **Retail addresses:**
     - Keep every "-> +0x...., installed from main_pointers.inc" placeholder: same value, same comment.
     - Keep every "retail code address, kept raw" comment.
   - **Comments:**
     - Do not claim more than the code proves. In particular, no "never reads" or "padding" unless a reader is shown.
       6e11's review removed such claims, because an unchecked index can reach them.
     - A block that is now typed loses its "meaning not yet known" line.
   - **Macros:**
     - New macros only if a new record shape needs one, each with a line in the header's "Macros:" paragraph.
     - Update the header's list of tables typed by structure.
4. **Docs.**
   - On the `docs/implementation/deferred-work.md` entry whose summary starts "MAIN's `main_image.inc` types only",
     add one `evidence:` line naming what 6e12 typed (offset ranges, by dialog).
   - Leave the entry open unless no "meaning not yet known" region remains that is a dialog exchange table or
     descriptor; in that case say so in the evidence line, and still leave the entry open for menus, strings and state.

## Tasks

1. **Task 1 inventory** (read-only), as a table with these columns:
   - address;
   - kind;
   - length and its proof (file:line);
   - dialog id;
   - typed or not, and why.
2. **Baseline build (the identity rule).**
   - Reuse 6e11's tools from `/home/steve/openfs98-verify/cleanup6e11/`. Copy them into
     `/home/steve/openfs98-verify/cleanup6e12/` and change only paths. The tools are:
     - `build_main.sh`, MAIN's step from `cmake/steps/all.cmake`, `UPDATE` unset;
     - `parse_image.py`, which expands `main_image.inc` and reports runs, overlaps and an exact byte match against a
       built DLL;
     - `dump_image.py`.
   - Build the baseline twice under `nice -n 19`. Save to `before.txt`:
     - the raw hash and the normalised hash (`python3 -B tools/norm_pe.py`);
     - the gcc warnings;
     - the `check_data_image.py --hash MAIN` rc.
   - The two normalised hashes must agree before you edit. Identity below means the normalised hash.
3. **Do Design 2 to 4, one dialog at a time.** After each dialog's blocks:
   - rebuild;
   - run `parse_image.py`;
   - check the normalised hash.
   A block that changes the hash is fixed or undone before the next dialog. Record each dialog's result in the
   handoff as you go.
4. **Identity.** Rebuild and write `after.txt`. Require all of the following:
   - the same normalised hash as `before.txt`;
   - `check_data_image.py --hash MAIN` rc 0;
   - no new gcc warning;
   - `parse_image.py`: 0 overlaps and an exact match;
   - `src/main/main_pointers.inc` and `tools/data_images.txt` unchanged.
5. **Negative control** (as in 6e11; `main.c` includes the image with a quoted include).
   - **Setup:** make a scratch directory holding copies of `src/main/main.c` and the edited image. Link from there,
     with `-Isrc/main` for MAIN's other includes, into a scratch output.
   - **Control:** first build an unmodified scratch control. It must match `after.txt` and pass the hash check.
   - **Mutants:** then, each time starting from the control copy, make a one-byte change in three newly typed blocks:
     - an exchange descriptor;
     - a dialog prefix;
     - a callback table (if one was typed).
   - **Required result for each mutant:** a different hash, and the `.data image … differs` diagnostic with rc 1 under
     `check_data_image.py --hash MAIN` (`UPDATE` unset).
   - **Afterwards:** confirm the worktree files are unchanged.
6. **Lints and anchors.**
   - Run `python3 -B tools/check_raw_dumps.py` and `python3 -B tools/check_break_verdicts.py`, recording each rc.
   - Run `grep -n main_image tools/*breaks*.py` and report the result. If any anchor names `main_image.inc`, stop and
     record it.

## Boundaries

- **Edit only:**
  - `src/main/main_image.inc`;
  - `docs/implementation/deferred-work.md`;
  - this spec's status line. Leave it `in-progress`; the user flips it.
- **Never edit:**
  - any other file under `src/`, `include/` or `tools/`, including `main_pointers.inc`, `data_images.txt` and the break
    runners;
  - `cmake/`, `orig/` or AGENTS.md.
- **Never change a byte of the image.** A value you believe is wrong is recorded in the handoff, not fixed.
- **No full build and no Wine.** Other jobs are using the machine.
  - No `cmake --build`, no `tools/ofs`, no break runs.
  - Run only MAIN's recipe lines and Python, under `nice -n 19`.
- **Git:** no add, commit, push or stash.
- **Files and processes:** no `rm -rf` outside your own temporary directories, and no pkill.
- **Do not touch** `~/.wine`, `~/openfs98-verify/wine.lock` or `~/openfs98-verify/private-leases/`.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e12
cat /home/steve/openfs98-verify/cleanup6e12/before.txt /home/steve/openfs98-verify/cleanup6e12/after.txt
python3 -B tools/check_data_image.py --hash MAIN bin/MAIN.DLL; echo "hash rc=$?"
grep -c 'meaning not yet known' src/main/main_image.inc   # 126 at e6225df; lower now
python3 -B tools/check_raw_dumps.py; echo "raw-dumps rc=$?"
python3 -B tools/check_break_verdicts.py; echo "break-verdicts rc=$?"
git status --short; git diff --check && echo diff-check-ok
```

**Expected:**

- the same normalised hash in `before.txt` and `after.txt`;
- the hash check, rc 0;
- fewer than 126 "meaning not yet known" lines;
- both lints, rc 0;
- only Boundary files changed (plus the untracked `orig` symlink and this spec).

**Handoff:** `/home/steve/openfs98-verify/cleanup6e12/implementer.md`. Include:

- the inventory table;
- the per-dialog results;
- the identity and negative-control output;
- the real verification output.
