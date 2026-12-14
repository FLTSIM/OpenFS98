---
title: 'Cleanup 6e6: break runners undo their mutation on SIGTERM'
type: 'cleanup'
status: 'in-progress'
created: '2026-12-14'
baseline_commit: '65bb008'
---

# Cleanup 6e6: break runners undo their mutation on SIGTERM

## Intent

`docs/implementation/deferred-work.md` (about line 53) says: "the break runners should restore their mutation on
SIGTERM, and each runner should mutate its own tree copy, never the tree it was started from." Its evidence: "a runner
killed at a timeout still leaves its mutant in a tree it was started from."

Python's default SIGTERM action ends the process at once. No `finally:` block runs, no `with` block exits and no
`tempfile.TemporaryDirectory` is cleaned up. `timeout(1)` and systemd stop a runner with SIGTERM, so a runner that edits
a tracked file in place leaves the mutant there.

This slice does the SIGTERM half and audits the other half:
1. Audit all 91 `tools/*_breaks.py` runners: what each one writes, and whether an interrupted run leaves anything changed
   in the tree it was started from.
2. Make SIGTERM run the runners' cleanup: one shared handler, plus `try`/`finally` where a runner that writes into
   its tree has no cleanup at all.
3. Keep "mutate its own tree copy" open in deferred-work, with the audit as fresh evidence. Do not move any runner to a
   tree copy in this slice.

## Background (verified 2026-12-14 at 65bb008)

- 72 of the 91 runners `import break_select`. The other 19 are listed by
  `grep -L 'break_select' tools/*_breaks.py` (`mpdialog_*_breaks.py`, `multip_breaks.py`, `world_*_native_breaks.py`
  and others). `world_*_native_breaks.py` import `tools/world_native.py`.
- There are several write patterns. Classify each runner by what it does, not by its name:
  - **copy**: the mutant goes to a separate file, such as `open(TMP, "w")` in `window_breaks.py:200`,
    `host_breaks.py:629` (`BREAK`) or `g3d_breaks.py:2057` (`TMP`), and the original is never written. Find out
    whether that separate file is inside the tree (for example `src/...` or `bin/difftest/...`) and whether it is removed
    afterwards.
  - **work dir**: everything goes into a per-run directory (`sim_breaks.py:139` writes `work/key`;
    `world_native.py`; `tempfile.TemporaryDirectory` in `main_breaks.py:2407` and `multip_breaks.py:828`).
  - **in place**: a tracked file under `src/`, `include/` or `tools/` is overwritten with the mutant and written back
    later (`multip_breaks.py:715` `source_path.write_text(source)` is one site to check).
  - **staged binary**: a built DLL or EXE is copied over a shared name such as `bin/difftest/<X>_ours.dll`.
- Which runners have a `finally:`: `grep -l 'finally' tools/*_breaks.py` (only 9 do).

## Tasks

### 1. Audit (handoff first, before any code)

In the handoff, write one table row per runner, all 91, sorted by file name, with these columns:
- runner;
- imports `break_select` (y/n);
- write pattern (`copy` / `work dir` / `in place` / `staged binary`, more than one if needed);
- the path(s) written, with file:line;
- whether it is inside the tree the runner was started from (y/n);
- how it is undone today (`finally` file:line, `with` file:line, written back after the run at file:line, or `never`);
- verdict: `safe` (nothing in the tree changes, or the change is undone in a `finally`/`with`), `needs signal`
  (undone by a `finally`/`with`, which SIGTERM skips today), or `unguarded` (in-tree change undone only by straight-line
  code, or never).

Use `grep -n` and `sed -n` to read the code. Do not run any runner except with `--check-selection`.

### 2. Shared SIGTERM handler

In `tools/break_select.py`, add a module-level function:

```python
def exit_on_sigterm():
    """Turn SIGTERM into SystemExit(143) so finally blocks, with blocks and TemporaryDirectory cleanup run."""
```

- It installs the handler only when the current SIGTERM handler is `signal.SIG_DFL`, so a runner's own handler wins.
- The handler raises `SystemExit(128 + signal.SIGTERM)`.
- Call it once at import time, at the bottom of `break_select.py`, so all 72 importers get it without editing them.
  Add a one-line comment saying why.
- `subprocess.run` kills and reaps its child when an exception leaves it, so a SIGTERM during a harness run stops the
  harness too. Do not add any other child-process handling.

For the 19 runners that do not import `break_select`: if a runner's verdict is `needs signal` or `unguarded`, add
`import break_select` and call `break_select.exit_on_sigterm()`, both before the first write. Runners whose verdict is
`safe` stay unchanged. Explain in the audit why a `safe` runner stays safe without the handler.

### 3. Guard the unguarded runners

For each `unguarded` runner, wrap the existing write-back in `try:`/`finally:` so the original content is written back
however the run ends. Keep the restore code itself the same: move it, do not rewrite it. Do not change mutation
tables, anchors, verdict code, selection code or output text.

If more than 12 runners are `unguarded`, fix the 12 that write under `src/` first, list the rest in the handoff and in
deferred-work, and stop there.

### 4. Self-test

Add `tools/check_runner_sigterm.py`, a small script with no arguments that exits 0 on success:
- It writes a temporary toy runner (in a `tempfile.TemporaryDirectory`) that does `sys.path.insert(0, <tools dir>)`,
  `import break_select`, saves a file's content, overwrites it with `MUTANT`, then sleeps inside `try:` and writes the
  original back in `finally:`.
- It starts the toy runner with `subprocess.Popen` and waits until the file reads `MUTANT`. It sends SIGTERM, waits,
  and asserts exit code 143 and that the file again holds the original content.
- Control: the same toy runner without `import break_select` must leave `MUTANT` and exit -15 (signal), which proves
  the handler is what restored the file.
- A second case: a toy that installs its own SIGTERM handler before `import break_select` keeps it, so
  `exit_on_sigterm` did not replace it.

Add the script's row to `docs/tools.md` next to the other `check_*` rows, in the same format.

### 5. Lints and docs

- `tools/check_break_verdicts.py` compares every changed `tools/*.py` with base `ca40f7e`. Declare this slice's changes
  the way the existing "Cleanup 6c" and "Cleanup 6e3" blocks do: `ADDED[...]` for new module-level names and
  `CHANGED_FUNCTIONS[...]` for changed functions, one entry per changed file, in a new `# Cleanup 6e6` block. Add
  exactly what the lint names, nothing more. A new file (`check_runner_sigterm.py`) may need an entry too; follow
  what the lint says.
- `docs/implementation/deferred-work.md`, the entry at about line 53: remove "the break runners should restore their
  mutation on SIGTERM, and". Keep the tree-copy half. Add an `evidence:` line "cleanup 6e6 audit (2026-12-14):"
  listing the runners that still write inside the tree they were started from (`copy` into the tree, `in place` or
  `staged binary`), by name, with the counts. If you stopped at 12 in task 3, list the rest there too.
- `docs/implementation/deferred-work-resolved.md`: add a section `## Resolved by cleanup 6e6 (2026-12-14)` with one
  block for the SIGTERM half, in the format of the "cleanup 6e4 audit" section.

## Boundaries

- Edit only:
  - `tools/break_select.py`;
  - the runners named in tasks 2 and 3 (`tools/*_breaks.py`, and `tools/world_native.py` only if a `world_*_native`
    runner's write lives there);
  - new `tools/check_runner_sigterm.py`;
  - `tools/check_break_verdicts.py`;
  - `docs/tools.md`;
  - `docs/implementation/deferred-work.md` and `docs/implementation/deferred-work-resolved.md`.
- Never edit `src/`, `include/`, `tools/difftest/`, `orig/` or AGENTS.md.
- No Wine, no builds, no break runs, no `tools/ofs` targets. `--check-selection` runs nothing and is allowed. No git
  add/commit/push. No rm -rf. No pkill.
- The Wine queue of another story is running on this machine. Do not touch `~/.wine`, `~/openfs98-verify/wine.lock`
  or `~/openfs98-verify/private-leases/`.
- If a lint fails in a way that changing its expectations would fix, stop and report the exact message. Do not edit
  expectations to pass.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e6
python3 -B tools/check_runner_sigterm.py; echo "sigterm rc=$?"
for f in tools/*_breaks.py tools/break_select.py tools/world_native.py tools/check_runner_sigterm.py; do python3 -B -m py_compile "$f" || echo "COMPILE FAIL $f"; done; echo compile-done
python3 -B tools/check_break_verdicts.py 2>&1 | tail -3; echo "verdicts rc=$?"
timeout 1200 python3 -B tools/check_break_selectors.py 2>&1 | tail -3; echo "selectors rc=$?"   # slow: several minutes
for f in $(git diff --name-only -- 'tools/*_breaks.py'); do echo "== $f"; python3 -B "$f" --check-selection 2>&1 | tail -1; done
git diff --stat
git diff --check && echo diff-check-ok
git status --short
```

Expected:
- the sigterm self-test `rc=0`;
- no `COMPILE FAIL`;
- `check_break_verdicts: PASS`;
- `check_break_selectors` passing (rc=0);
- each changed runner's `--check-selection` output is the same as before your edit. Record it for every runner you
  plan to change before you edit it (in the handoff), then compare. Never use `git stash`;
- the diff covers only the files under Boundaries.

Handoff file: `/home/steve/openfs98-verify/cleanup6e6/implementer.md`. It must contain the 91-row audit table, the list
of changed runners with what changed in each, and the real verification output.
