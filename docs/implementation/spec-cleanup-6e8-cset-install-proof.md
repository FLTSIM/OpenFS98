---
title: 'Cleanup 6e8: prove cset= and ptrs= slots are installed at attach'
type: 'cleanup'
status: 'in-progress'
created: '2026-12-14'
baseline_commit: '048f3f1'
---

# Cleanup 6e8: prove cset= and ptrs= slots are installed at attach

## Intent

`tools/data_images.txt` has three `--mixed` rows with a `cset=` field: HG2D (`cset=0x3c,0x40,0x50..0xc0,0xd4..0xf4`, 40
slots), G3D (`cset=0x5c,0x60,0x70..0xbc`, 22 slots) and MAIN (`cset=0xc4..0xc8,0xd8..0x188`, 47 slots). `cset=` means
"this word is zero in the image and the module sets it in C at attach". `tools/check_data_image.py` only proves the
word is zero in the file, so deleting the C assignment still passes. The same holds for the `ptrs=` lists
(`src/hg2d/hg2d_pointers.inc`, `src/g3d/g3d_pointers.inc`, `src/main/main_pointers.inc`): the checker proves each entry
against retail, but nothing proves the DLL's attach code actually stores every one of them.

`docs/implementation/deferred-work.md` holds two entries for this (find them with
`grep -n "installed at attach\|installed by .main_install" docs/implementation/deferred-work.md`):
- slice 14: "Prove that each `cset=` slot is installed at attach (... G3D's 22 and HG2D's 40 `cset=` slots)";
- slice 15: "Prove that MAIN's 47 `cset=` Linkage slots are installed by `main_install()`, and that each module's
  compiled pointer arrays (`data_pointers`, `retail_linkage`) match the checked `.inc`."

Add `tools/check_cset_install.py`. It loads each of the three built DLLs under Wine in a private prefix, lets
`DllMain(DLL_PROCESS_ATTACH)` run, reads back the image window, and checks every `cset=` and `ptrs=` slot. A mutant
mode proves the check catches a missing store.

## Design

### 1. The probe (`tools/difftest/csetprobe.c`, new)

A small Win32 console program built by the script itself with `i686-w64-mingw32-gcc -O1 -o <tmp>/csetprobe.exe`
(no CMake target). Usage: `csetprobe.exe <dll> <rva> <len> <outfile>`.
- `LoadLibraryA(dll)`; on failure print `load failed <GetLastError()>` and exit 2.
- Print one line `base 0x%08x` (the module handle).
- Write `len` bytes from `base + rva` to `outfile` (binary), then exit 0 without `FreeLibrary`.

### 2. Where the image window is

Import, do not edit, `tools/check_data_image.py`. Its rows come from `tools/data_images.txt` (its row parser
handles `cset=`, `ptrs=`, `off=`, `len=`). The image start RVA in our DLL is the `ImportTable` export's RVA minus the
row's `off=` (see `our_image()` and `export()` in that file; the three rows have no `at=`). The window length is the
row's `len=`.

### 3. The checks (per module, default build `bin/<M>.DLL`)

Let `base` be the probe's printed base, `img = base + start_rva`, `file` the window from the DLL file and `live` the
window the probe wrote. Let `delta = base - ImageBase` (the PE optional header's ImageBase). Then:
- **A. cset=**: every listed slot's live word is non-zero, and `word - base` lies inside a section of the same DLL whose
  characteristics include `IMAGE_SCN_MEM_EXECUTE` (0x20000000). Report the first failing slot by offset.
- **B. ptrs=**: parse the module's pointer list (reuse `parse_ptrs()` from `check_data_image.py` if it returns
  `(at, target)` pairs; otherwise parse the `*_DATA_POINTER(at, target)` lines). Every entry's live word equals
  `img + target`. Report the count checked and the first failure.
- **C. other writes (informational)**: apply the DLL's base relocations inside the window to `file` with `delta`, then
  list every 4-byte-aligned offset where `live` differs and that is not a `cset=` or `ptrs=` slot. Print the count and
  the first 10 offsets. This does not change the exit status; explain any non-zero count in the handoff (read the
  module's attach code).

Output: one line per module,
`<M>: cset N/N installed, ptrs N/N installed, other writes N` (or the first failure), then
`cset install: N of 3 modules pass`. Exit 0 only when A and B pass for all three.

Options: `--bin DIR` (default `bin`; lets the user point it at another build's DLLs), `--only M` (repeatable),
`--mutants` (section 5), `--keep`.

### 4. Wine

- Make a fresh private prefix in a temporary directory: `WINEPREFIX=$tmp/prefix WINEDEBUG=-all
  WINEDLLOVERRIDES="mscoree,mshtml=" wineboot -i`, then
  `wine reg add 'HKCU\Software\Wine\WineDbg' /v ShowCrashDialog /t REG_DWORD /d 0 /f`.
- Run every Wine command with that `WINEPREFIX`, `WINEDEBUG=-all`, and `DISPLAY` set to your own `Xvfb :2NN
  -nolisten tcp` (pick a free NN in 210..299 by checking `/tmp/.X11-unix/X2NN`). Start Xvfb yourself, remember its PID,
  and kill it by that PID at the end.
- Each probe run uses `timeout 120`. After the last run, `WINEPREFIX=$tmp/prefix wineserver -w` (wait, never `-k`),
  then remove `$tmp` unless `--keep`.
- Copy the DLL under test into the temporary directory and load it from there.

### 5. Mutants (`--mutants`)

Prove the check fails when a store is missing. For each module, in a scratch tree made with
`git archive HEAD | tar -x -C <tmp>/tree` plus an `orig` symlink to the worktree's `orig` target, apply one edit with
a Python string replace (assert the anchor occurs exactly once), build only that DLL, and run checks A and B on it:
1. **cset mutant**, one per module: delete one Linkage store.
   - HG2D (`src/hg2d/hg2d.c`): the line `WORD(0x38 + 0x20) = ADDRESS(draw_nop);`.
   - G3D (`src/g3d/g3d.c`, `g3d_install`): make the service loop store 19 services instead of 20 (`for (i = 0; i < 20;
     i++)` in that function only), so `+0x64` (image +0xbc, a listed `cset=` slot) is never installed.
   - MAIN (`src/main/main.c`, `main_install`): delete the `{ 0xc4, (void *)flight_open },` row.
2. **ptrs mutant**, one per module: skip the first pointer store.
   - G3D and MAIN: start the `data_pointers` loop in the install function at `i = 1`. `g3d.c` has two such loops; edit
     only the one inside `g3d_install` (anchor on a longer string that includes a neighbouring line).
   - HG2D: redefine the include's macro so the first entry of `hg2d_pointers.inc` is skipped, for example
     `#define HG2D_DATA_POINTER(at, target) if ((at) != 0x<first at>) WORD(at) = ADDRESS(hg2d_image + (target));`.

Build the scratch tree with `cmake -S <tree> -B <tree>/build/win32-retail
-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/win32-retail.cmake` and `cmake --build ... --target <the module's DLL target> -j
$(nproc)` (find the target names in `cmake/`). Configure once, then apply mutants one at a time, rebuilding and
restoring the file in between. Each mutant must make its check fail naming the right slot (the deleted Linkage slot,
or the first `ptrs=` entry's offset). Print `mutants: N of 6 caught` and fail the run if any is missed. A mutant
that fails to build is a tool bug: fix the edit, do not count it.

If a mutant changes the file image so that the build's own data-image hash check stops it (the cset and loop edits
should not, they touch code only), record that and use another edit of the same kind.

## Tasks

1. Write `tools/difftest/csetprobe.c` and `tools/check_cset_install.py`. Add `--self-test` covering the pure parts
   without Wine: the `cset=` range expansion (`0x70..0xbc` gives 20 slots), relocation application on a toy buffer,
   and check A/B logic on synthetic `live` windows (one passing, one with a zero cset slot, one with a wrong pointer).
2. The worktree is already built (`bin/` and `build/win32-retail`, by the orchestrator; build log in
   `/home/steve/openfs98-verify/cleanup6e8/build.log`). Do not rebuild the worktree. Run the check on `bin/`, then
   `--mutants`.
3. In the handoff, for each module: the slot counts, the base and image RVA, the "other writes" list with an
   explanation of each, and the six mutant lines.
4. Docs:
   - `docs/tools.md`: a row for `check_cset_install.py` next to the other `check_*` rows, with this run's summary lines
     as its baseline, and a note that it needs Wine (private prefix, its own Xvfb).
   - `docs/implementation/deferred-work.md`: if all three modules pass and all six mutants are caught, move the slice
     14 and slice 15 entries to `docs/implementation/deferred-work-resolved.md` under
     `## Resolved by cleanup 6e8 (2026-12-14)`, in the format of the 6e6 section there, with the summary lines as
     evidence. Otherwise replace each entry's `evidence:` with `cleanup 6e8 (2026-12-14):` plus the result. The slice
     15 entry's `retail_linkage` half: say what the check proves about it (it is retail's own Linkage words, not a
     store target; read `src/main/main.c` for how it is used) and resolve or keep that half accordingly.
   - The slice 6 entry whose summary starts "Guard part RESOLVED by slice 8" stays open (it is about HG2D's 112 raw
     code addresses and a symbol-per-slot check); append one `evidence:` line saying cleanup 6e8 proves HG2D's 40
     `cset=` slots are installed and point into code at attach.
5. Run `python3 -B tools/check_break_verdicts.py` and `python3 -B tools/check_raw_dumps.py`. If either names your new
   files, add exactly what it asks for (a `# Cleanup 6e8` block in `check_break_verdicts.py`, or one `oracle:`/other
   line in `tools/raw_dumps_allowed.txt`), and say so in the handoff.

## Boundaries

- Edit only: new `tools/check_cset_install.py`, new `tools/difftest/csetprobe.c`, `docs/tools.md`,
  `docs/implementation/deferred-work.md`, `docs/implementation/deferred-work-resolved.md`, and only if a lint asks,
  `tools/check_break_verdicts.py` or `tools/raw_dumps_allowed.txt`.
- Never edit `src/`, `include/`, `cmake/`, `orig/`, `tools/data_images.txt`, `tools/check_data_image.py` or AGENTS.md
  in the worktree. Mutants are applied only inside scratch trees.
- Never write in the worktree except the files above; `bin/` and `build/` in the worktree are read-only for you.
- Wine only as in section 4: your own fresh prefix and your own Xvfb. Never use `~/.wine`, `~/openfs98-verify/wine.lock`
  or `~/openfs98-verify/private-leases/`. Never `wineserver -k`, never `pkill`/`pgrep -f`; kill only PIDs you started.
- No git add/commit/push, no git stash, no `rm -rf` outside your own temporary directories, no `tools/ofs` targets,
  no break runs.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e8
python3 -B tools/check_cset_install.py --self-test; echo "self-test rc=$?"
python3 -B tools/check_cset_install.py; echo "check rc=$?"
python3 -B tools/check_cset_install.py --mutants; echo "mutants rc=$?"
python3 -B tools/check_raw_dumps.py | tail -1
python3 -B tools/check_break_verdicts.py 2>&1 | tail -1
git diff --stat; git status --short
git diff --check && echo diff-check-ok
ls /tmp/.X11-unix/; ps -eo pid,args | awk '/Xvfb :2[1-9][0-9]/ && !/awk/'
```

Expected: self-test rc=0; check prints three module lines and `cset install: 3 of 3 modules pass`, rc=0 (a failure
is a finding to record, not to hide); mutants `6 of 6 caught`, rc=0; both lints pass; only Boundary files changed
(plus the untracked `orig` symlink, `bin/` and `build/` are ignored); no Xvfb of yours left running.

Handoff file: `/home/steve/openfs98-verify/cleanup6e8/implementer.md`: per-module results, other-writes analysis,
mutant lines, and the real verification output.
