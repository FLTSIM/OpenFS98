---
title: 'Cleanup 6e3: tools/ofs fixture follows the 5b target validation'
type: 'cleanup'
status: 'done'
created: '2026-12-13'
baseline_commit: 'ede08b4'
---

# Cleanup 6e3: tools/ofs fixture follows the 5b target validation

## Intent

`python3 -B tools/check_modules_ofs.py` exits 1 on main (ede08b4) with two errors:

```text
error: ofs: two targets and VARs: exit 2, shim saw [], want [...]
error: ofs: unknown target: exit 2 (want 7), stderr "break_select: unknown target 'alpha' (not named in cmake/)\n", shim saw []
modules/ofs: 114 golden answers, FAIL
```

`python3 -B tools/check_modules_ofs.py --self-test` also fails (its first line asserts the plain check is clean).

Cause: cleanup 5b (commit ca40f7e) made `tools/ofs` run `tools/break_select.py --target T` for every target
before any cmake call (`tools/ofs` lines 20-23). A word not named in `cmake/` is rejected with exit 2
(`tools/break_select.py` `target()`, about line 165: "a stray word is not a target"). That behaviour is
intended. The fixture `check_ofs()` in `tools/check_modules_ofs.py` (about lines 91-125) predates it and still
uses the made-up targets `alpha`, `beta` and `nosuch`, so every call now stops in validation.

Update the fixture, not `tools/ofs`, so it tests the current, intended behaviour, keeping every property the old
cases tested.

## Boundaries

- Edit only `tools/check_modules_ofs.py`. Do not edit `tools/ofs`, `tools/break_select.py`,
  `tools/modules_golden.txt`, `tools/modules.sh` or anything under `cmake/`.
- Keep `check_candidates`, `check_modules`, `check_install_parse` and the 114 golden answers unchanged.
- Use target names that `break_select.py` accepts without depending on the project's real targets: its fixed
  built-in set (`all`, `clean`, `help`, `install`, `test`, `package`, `edit_cache`, `rebuild_cache`, `depend`, ...).
  Use `help` and `clean` for the two passing targets and `edit_cache` for a target the cmake shim fails.
- The shim keeps logging one argument per line. Change its failure trigger from `nosuch` to `edit_cache`,
  with exit 7 and a `No rule to make target 'edit_cache'` message.
- No git add/commit/push. Don't edit AGENTS.md. No Wine. No rm -rf.

## Required cases in check_ofs()

1. **Two targets and VARs:** `go("X=1", "help", "Y=two", "clean")`: exit 0, and the shim log equals
   `call("help") + call("clean")` exactly (the build dir contains a space).
2. **A failing cmake target stops the run and passes its exit code on:** `go("X=1", "help", "edit_cache", "clean", "Y=two")`:
   exit 7, the shim's message in stderr, and the log is `call("help") + call("edit_cache")` (so `clean` never ran).
   Name its error message `ofs: failing target`.
3. **A stray word is rejected before cmake runs:** `go("X=1", "help", "nosuch", "clean", "Y=two")`: exit 2,
   stderr contains `unknown target 'nosuch' (not named in cmake/)`, and the shim log is empty (not even `help` ran).
   Name its error message `ofs: stray word`.
4. Keep the existing missing-build-dir and usage cases as they are, except for target names that now need to be
   valid (use `help`).

## Self-test

- `tree()` copies only `modules.sh`, `modules.txt` and `ofs`. A mutated `tools/ofs` under the temp root runs
  `$root/tools/break_select.py`, which `break_select.py` resolves against its own location (`ROOT`, line 26)
  and which reads `cmake/targets.cmake`, `CMakeLists.txt`, `cmake/OpenFS98.cmake` and `cmake/install.cmake`.
  Make `tree()` also copy `tools/break_select.py` and those four files, so validation runs as on the real tree.
- Update the mutation table (about lines 175-183): the `|| exit $?` removal after `cmake --build` must be caught by
  case 2 (`ofs: failing target`). Add one mutation: remove `|| exit $?` from the `break_select.py` line in
  `tools/ofs`. Case 3 must catch it (`ofs: stray word`), because cmake then runs for `help`.
- Each mutation must be caught by the case named in its row.

## Tasks

1. Edit `tools/check_modules_ofs.py` as above.
2. Run the Verification and paste real output into the handoff.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e3
python3 -B tools/check_modules_ofs.py; echo "rc=$?"
python3 -B tools/check_modules_ofs.py --self-test; echo "self-test rc=$?"
git diff --stat
git diff --check && echo diff-check-ok
git status --short
```

Expected: `modules/ofs: 114 golden answers` with no `FAIL` and `rc=0`; `check_modules_ofs: self-test passed` and
`self-test rc=0`; the diff is `tools/check_modules_ofs.py` only; `git status --short` shows that file, this spec and
`orig` only.

Handoff file: `/home/steve/openfs98-verify/cleanup6e3/implementer.md`. In it, list each old case, the new case
that keeps its property, and each self-test mutation with the case that catches it.
