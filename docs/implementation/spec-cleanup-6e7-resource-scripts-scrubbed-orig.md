---
title: 'Cleanup 6e7: check that resource: generators read only resources'
type: 'cleanup'
status: 'in-progress'
created: '2026-12-14'
baseline_commit: '89d98ae'
---

# Cleanup 6e7: check that resource: generators read only resources

## Intent

`docs/implementation/deferred-work.md` (find it with `grep -n "self-declared" docs/implementation/deferred-work.md`) says:
"Story 1.4's 'only resources from orig/ at build time' rests on self-declared `resource:` lines in
`tools/raw_dumps_allowed.txt`; add an automated check that builds the converted modules against a copy of `orig/` with
their `.data`/`.rdata` overwritten and asserts identical outputs (done by hand for the MDLs in slice 18c)."

`tools/raw_dumps_allowed.txt` lists 17 `resource:<script>.py` entries. Each says the script reads only resources by type and
id, export tables by name, or (for some) relocation and layout facts from a retail file. Nothing checks those claims.

Add `tools/check_resource_scripts.py`. For each `resource:` script it runs the script twice in a scratch copy of the
tree: once against the real `orig/`, and once against a scrubbed copy of `orig/` in which every byte the script is not
allowed to read is overwritten. Then it compares the outputs. Record the verdict for all 17 scripts. This slice
**records**; it does not fix the generators or change any allowlist line.

## Design

### 1. Scrubbing a PE file

Write a small PE reader with `struct` in the new script. `pefile` is not installed. You may import an existing project
helper instead if one fits (look at `tools/norm_pe.py`, `tools/addon_survey/pe.py`, `tools/dumplinkage.py`), but do not
edit it.

For a PE file (`MZ` plus a `PE\0\0` signature), keep these byte ranges and fill every other byte with `0xA5`:
- the headers: offset 0 up to `SizeOfHeaders`;
- the resource directory and everything it points to. Walk the resource tree and keep every directory, entry, data
  entry, name string and data blob by its file offset. Do not keep the whole `.rsrc` section blindly;
- the export directory range (data directory 0, `VirtualAddress`/`Size`);
- the base relocation directory range (data directory 5).

Convert each RVA to a file offset through the section table. Keep the file size. A file that is not a PE (for example
the `.MDL`, `.sim` or `.gau` files, if they are not PE) is scrubbed the same way if it parses as PE. Otherwise fill all of
it with `0xA5` and say so in the report. Write the scrubbed tree to a temporary directory with the same relative paths as
`orig/`, and scrub only the files the script under test reads (see 2).

Self-test (`--self-test`, no `orig/` needed): build a tiny PE in memory with one section that holds a resource tree with
one data entry, an export directory and a reloc block, plus `.data` bytes. Assert that the scrub keeps exactly the
header, resource, export and reloc bytes and fills the rest. Also assert that a non-PE input is fully filled.

### 2. Which files a script reads, and how it is run

- **Command:** take the script's command line from the build recipes: `grep -rn '<script>.py' cmake/`. Recipes are
  `[==[ ... ]==]` strings, for example `cmake/steps/all.cmake:159`
  `python3 -B tools/gen_main_bitmap.py orig/Modules/MAIN.DLL bin/main_kneeboard.bmp` and `cmake/targets.cmake:63`
  `python3 -B tools/gen_suction_data.py`. If a script has more than one recipe, use each one. If a recipe uses CMake
  variables (`${...}`), substitute the values the default `win32-retail` configuration uses. If you cannot resolve one,
  record the script as `not runnable standalone` with the reason.
- **Inputs:** the `orig/` paths a script reads. Take them from its command line and from `orig/` strings in the script's
  source. If a script reads a directory or globs (for example `orig/Aircraft/**`), scrub every matching file.
- **Outputs:** the paths the command writes. Take them from the command line and the recipe's `OUTPUT`, and also by
  listing files under the scratch tree that are new or changed after the real-`orig/` run.

### 3. Running

1. Make one scratch tree per script with `git archive HEAD | tar -x -C <tmp>`, so nothing in the worktree is written.
   Add `orig` as a symlink.
2. Run the command with the real `orig/` (symlink to `/home/steve/source/OpenFS98-cl6e7/orig`). If it fails, the
   verdict is `not runnable standalone`, with the last lines of stderr. A script that needs a built artifact under
   `bin/` lands here. Do **not** run a build to provide it.
3. Save the outputs. Point `orig` at the scrubbed tree (unscrubbed files are copied or symlinked unchanged) and run
   again in a fresh scratch tree.
4. Verdict:
   - `resources only`: both runs succeed and the outputs are byte-identical;
   - `reads more`: the scrubbed run fails, or any output differs. Record the failing assertion or the first differing
     output with the offset of the first differing byte.
5. Run each command with `timeout 300`. Never more than 4 scripts at once.

### 4. Output

- The script prints one line per script, `<script>: <verdict>  (<detail>)`, then a summary line
  `resource scripts: N resources only, N reads more, N not runnable standalone`. It exits 0 when every script is
  `resources only`, otherwise 1. A non-zero exit is the expected result of this slice if any claim is false. Record it,
  do not "fix" it.
- Options: `--self-test`; `--only <script>` (repeatable); `--keep` (keep the scratch trees and print where they are).

## Tasks

1. Write `tools/check_resource_scripts.py` and its self-test.
2. Run it on all 17 scripts. In the handoff, write a table with one row per script: the command(s) used, the files
   scrubbed, the verdict, and the detail. For every `reads more` script, read its source and say which non-resource bytes it
   reads (file:line of the read) and whether the allowlist reason already admits it. For example, "checks its layout and
   relocations" may already describe a read of section headers or relocated `.data` words.
3. Docs:
   - `docs/tools.md`: add a row for the new script next to the other `check_*` rows, in the same format, with the
     summary line from your run as its baseline.
   - `docs/implementation/deferred-work.md`: replace that entry's `evidence:` with "cleanup 6e7 (2026-12-14):" plus the
     summary counts and the names of the scripts that are not `resources only`. If all 17 are `resources only`, move the
     entry to `docs/implementation/deferred-work-resolved.md` in a section `## Resolved by cleanup 6e7 (2026-12-14)` in
     the format of the 6e6 section, instead.
   - Do **not** edit any generator or any existing line of `tools/raw_dumps_allowed.txt`. The user decides what to do about a false claim.
4. `tools/check_break_verdicts.py` checks changed `tools/*.py` against a base. A brand-new file normally needs nothing.
   Run it, and if it names something, declare exactly that in a `# Cleanup 6e7` block, the way earlier cleanups did.

## Boundaries

- Edit only: new `tools/check_resource_scripts.py`, `tools/raw_dumps_allowed.txt` (one new line), `docs/tools.md`, `docs/implementation/deferred-work.md`,
  `docs/implementation/deferred-work-resolved.md`, and `tools/check_break_verdicts.py` (only if the lint asks).
- Never edit `orig/`, `src/`, `include/`, `cmake/`, any `tools/gen_*.py` or `tools/build_mdls.py`, or AGENTS.md. In
  `tools/raw_dumps_allowed.txt`, add only the one `oracle:` line from Verification.
- Never write inside the worktree except the files above. All runs happen in temporary scratch trees, removed at the end
  unless `--keep`. Never write into `orig/` or through the `orig` symlink. Open retail files read-only.
- No Wine, no CMake builds, no `tools/ofs` targets, no break runs. No git add/commit/push, no git stash, no rm -rf
  outside your own temporary directories, no pkill.
- Another story's Wine queue may be running. Do not touch `~/.wine`, `~/openfs98-verify/wine.lock` or
  `~/openfs98-verify/private-leases/`.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e7
python3 -B tools/check_resource_scripts.py --self-test; echo "self-test rc=$?"
python3 -B tools/check_resource_scripts.py; echo "check rc=$?"
python3 -B tools/check_raw_dumps.py | tail -1
python3 -B tools/check_break_verdicts.py 2>&1 | tail -1
git diff --stat; git status --short
git diff --check && echo diff-check-ok
```

Expected:
- the self-test `rc=0`;
- the check prints 17 script lines and the summary line, with rc 0 or 1 per the verdicts;
- `check_raw_dumps` passes and still says `none new`. The new script reads `orig/`, so the lint will require an
  allowlist line for it: add exactly one line, `oracle:check_resource_scripts.py  # cleanup 6e7: runs the resource:
  generators against real and scrubbed copies of orig/ and compares their outputs` (one line), next to the other
  `oracle:` entries. Add nothing else to that file;
- `check_break_verdicts: PASS`;
- only the files under Boundaries are changed, and `git status` shows no stray outputs.

Handoff file: `/home/steve/openfs98-verify/cleanup6e7/implementer.md`. It must contain the 17-row table, the reads-more
analysis, and the real verification output.
