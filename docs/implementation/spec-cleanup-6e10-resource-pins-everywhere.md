---
title: 'Cleanup 6e10: every resource: generator checks its retail inputs against the resource-view pins'
type: 'cleanup'
status: 'in-progress'
created: '2026-12-15'
baseline_commit: '2d4173b'
---

# Cleanup 6e10: every resource: generator checks its retail inputs against the resource-view pins

## Intent

Cleanup 6e9 added `tools/resource_view.py` (`scrub_pe`, `view_sha256`, `check_pin`) and `tools/resource_pins.txt`.
Four `resource:` generators (`gen_gauges.py`, `gen_simsui_native.py`, `gen_suction_data.py`, `gen_warning_data.py`)
call `resource_view.check_pin(path)` on every retail file before reading it, so another pressing fails the build with
`<path>: resource view differs from tools/resource_pins.txt (another pressing?)`.

The other 13 `resource:` generators in `tools/raw_dumps_allowed.txt` read `orig/` with no pin:
`gen_alerts_runtime.py`, `gen_flights_runtime.py`, `gen_help_runtime.py`, `gen_host_resources.py`,
`gen_main_bitmap.py`, `build_mdls.py`, `gen_mdl_crash.py`, `gen_mpdialog_runtime.py`, `gen_options_runtime.py`,
`gen_sim1_native.py`, `gen_sim_runtime.py`, `gen_views_runtime.py`, `gen_world_runtime.py`.
Give them the same check. This closes the Story 1.4 slice 16 entry about `gen_host_resources.py` and another pressing,
and narrows the slice 1.4d entry ("a pressing whose dialogs or other resources differ ... builds without error").

## Design

Codex reviewed this spec (2026-12-15, `~/openfs98-verify/cleanup6e10/spec-review.out`): the 13 scripts and their
recipes are right, all 22 new inputs are PE32, none needs prebuilt `bin/` files, and the expected total is 143 pins.

1. **Confirm the retail reads (task 1, no edits).** For each of the 13, list every file under `orig/` it opens at build
   time, with file:line of the open. Expected (verify, do not assume): the eight English runtime generators each read
   their own `orig/English/<Name>.DLL` and also `orig/SIMSUI.DLL` (already pinned); `gen_host_resources.py` reads
   `orig/FLTSIM98.EXE` (its argument is an output path); `gen_main_bitmap.py` reads `orig/Modules/MAIN.DLL` (its first
   argument); `gen_sim1_native.py` reads `orig/Sim/SIM1.sim` through an absolute path (`tools/gen_sim1_native.py:55`);
   `build_mdls.py` and `gen_mdl_crash.py` both read through `build_mdls.generate()` (`tools/build_mdls.py:41`,
   `Path('orig') / entry['installed']`), for the eight normal and three crash entries of `src/mdl/mdl_manifest.json`.
   If you find any other retail read, stop and record it in the handoff; do not pin it on your own.
2. **Pin the files.** Keep the two existing `PINNED` patterns in `tools/resource_view.py`. Add 22 literal paths: the
   eight English DLLs, `orig/FLTSIM98.EXE`, `orig/Modules/MAIN.DLL`, `orig/Sim/SIM1.sim`, and the eleven `orig/` paths
   from the normal and crash manifest `installed` fields. Make `write_pins()` fail if any literal path in `PINNED` matches
   no file. Run `python3 -B tools/resource_view.py --write-pins`. Verify: exactly 143 unique keys; every old row
   byte-identical to `git show 2d4173b:tools/resource_pins.txt`; the added key set exactly equal to those 22 paths. Leave
   scrub and hash behaviour unchanged. Update the module docstring and the `PINNED` comment to describe all 17
   `resource:` generators and the distinct missing-pin message.
3. **Check before reading.** Rules:
   - MAIN (`gen_main_bitmap.py`), Alerts, Help and Views: check the selected input argument (default or given), before
     the first read. A path that is not pinned must fail, exactly as `check_pin` already does. No bypass flag.
   - Each of the eight English runtime generators: check its English DLL and also `orig/SIMSUI.DLL` before opening each.
   - `gen_host_resources.py`: check `orig/FLTSIM98.EXE` (`REFERENCE`) before reading it.
   - SIM1: pass `orig/Sim/SIM1.sim` as the key. Add an optional `root=None` argument to `check_pin`; when given, it opens
     both the input file and `tools/resource_pins.txt` under that root (call it with `root=ROOT`). With `root=None` the
     behaviour is exactly today's, so the four 6e9 callers are unchanged.
   - MDLs: put one check in `build_mdls.generate()`, immediately before `Fs98Pe(path)`. It covers all eight normal and
     three crash entries. Leave `build()` (the MDL break tools call it on existing resources), `Fs98Pe` and
     `impscan.PE` alone.
   - Preserve every existing diagnostic after a pin passes. A pin failure comes first.
   - Change nothing else: same outputs (by the identity rule in task 2), same messages for existing failures. Update a
     script's module docstring by one line if it lists what it reads.
4. **Docs.**
   - `tools/raw_dumps_allowed.txt`: append `; the resource-view pin` to the 13 `resource:` reasons. No other allowlist
     edits unless `check_raw_dumps.py` asks.
   - `docs/tools.md`: update the `resource_view.py` / `resource_pins.txt` description (all 17 `resource:` generators,
     143 pins).
   - `docs/implementation/deferred-work.md`: move the slice 16 entry whose summary starts "Check whether
     `gen_host_resources.py`" to `docs/implementation/deferred-work-resolved.md` under
     `## Resolved by cleanup 6e10 (2026-12-15)`, in the format of the 6e9 section. On the 1.4d entry whose summary starts
     "With the image checks removed from the resource: scripts", add one `evidence:` line: "cleanup 6e10 (2026-12-15):
     every resource generator rejects a changed pinned view when its recipe runs; incremental CMake dependency tracking
     is outside that slice." Leave the entry open (Story 7.1 owns it).

## Tasks

1. Task 1 above (read-only).
2. **Output baseline before edits (the identity rule).** Make a scratch copy of the worktree at a fixed absolute path
   (`cp -a` without `build/` and `bin/`; keep the `orig` symlink to the same target). Run only the 13 Python command
   lines from `cmake/steps/all.cmake` (lines 159, 282-371, 443-444, 452, 464), with their arguments and environment,
   in all.cmake order, from the scratch repo root under `nice -n 19`. Create `bin/` before MAIN. Allow the two MDL
   scripts' own `i686-w64-mingw32-gcc` and `i686-w64-mingw32-windres` subprocesses. Each pass starts with an empty
   `bin/` at the same absolute scratch path. Require exit 0 from every command and at least one output per command.
   Hash every generated file under `bin/`, applying `tools/norm_pe.py` only to the linked MDLs, and save a sorted,
   relative-path manifest as `/home/steve/openfs98-verify/cleanup6e10/outputs-before.sha256`.
3. Do Design 2 to 4.
4. **Identity.** Repeat task 2 after the edits, at the same absolute scratch path with an empty `bin/`; write
   `outputs-after.sha256`. `diff` must be empty.
5. Run `python3 -B tools/check_resource_scripts.py` (under `nice -n 19`). Expected:
   `resource scripts: 17 resources only, 0 reads more, 0 not runnable standalone`, rc 0, and its detail lines must show
   all 13 in-scope scripts' recipes ran (only the pre-existing SIMSUI object-link recipe may be skipped). Also
   `--self-test`, rc 0.
6. **Mutation checks.** Never write through the `orig` symlink: use a scratch repo whose `orig/` is a directory of
   symlinks to the real files, with the target replaced by a private regular copy at the same path.
   - Payload/`.text` pairs for `gen_host_resources.py` (FLTSIM98.EXE), `gen_main_bitmap.py` (MAIN.DLL), one
     `gen_*_runtime.py` (its English DLL), `build_mdls.py` (one MDL) and `gen_sim1_native.py` (SIM1.sim). For each pair,
     record both byte offsets and prove the first lies inside a resource payload and the second outside every
     `scrub_pe` kept range. XOR each byte in a separate run, starting from the original bytes. Run an unmodified control
     with the private copy too. Require exit 1 and the exact "<key>: resource view differs from tools/resource_pins.txt
     (another pressing?)" message for the payload mutation; exit 0 and identity (task 2 rule) with the control for the
     `.text` mutation.
   - Remove one pin row at a time (in a scratch copy of `tools/resource_pins.txt`) and rerun every recipe that consumes
     that row, including all eight users of SIMSUI and all eleven MDL entries. Require exit 1 and the exact missing key.
   - For MAIN, Alerts, Help and Views, also pass an existing unlisted copy as the explicit input and require the
     missing-pin message for that argument.
7. Run `python3 -B tools/check_raw_dumps.py` and `python3 -B tools/check_break_verdicts.py`, recording each exit code.
   Declare only what they ask for, in a `# Cleanup 6e10` block.

## Boundaries

- Edit only: the 13 scripts above, `tools/resource_view.py`, `tools/resource_pins.txt` (via `--write-pins`),
  `tools/raw_dumps_allowed.txt` (as in Design 4), `docs/tools.md`, `docs/implementation/deferred-work.md`,
  `docs/implementation/deferred-work-resolved.md`, `tools/check_break_verdicts.py` (only if the lint asks), and this spec's
  status line.
- Never edit `src/`, `include/`, `orig/`, `cmake/`, `tools/data_images.txt`, `tools/dialogmap.py`, the four 6e9 scripts,
  `tools/check_resource_scripts.py`, any other tool, or AGENTS.md. Never write through the `orig` symlink.
- **No full build** (another job is timing itself on this machine): no `cmake --build`, no `tools/ofs`, no Wine, no break
  runs. Run the Python recipes only, in scratch copies, with `nice -n 19`.
- No git add/commit/push, no git stash, no `rm -rf` outside your own temporary directories, no pkill. Do not touch
  `~/.wine`, `~/openfs98-verify/wine.lock` or `~/openfs98-verify/private-leases/`.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e10
git show 2d4173b:tools/resource_pins.txt > /tmp/old-pins.txt
comm -23 /tmp/old-pins.txt <(sort tools/resource_pins.txt) | wc -l     # 0: every old row kept
wc -l < tools/resource_pins.txt                                         # 143
python3 -B tools/check_resource_scripts.py --self-test; echo "self-test rc=$?"
nice -n 19 python3 -B tools/check_resource_scripts.py; echo "check rc=$?"
diff /home/steve/openfs98-verify/cleanup6e10/outputs-before.sha256 /home/steve/openfs98-verify/cleanup6e10/outputs-after.sha256 && echo identity-ok
python3 -B tools/check_raw_dumps.py; echo "raw-dumps rc=$?"
python3 -B tools/check_break_verdicts.py; echo "break-verdicts rc=$?"
git status --short; git diff --check && echo diff-check-ok
```

Expected: 0; 143; self-test rc 0; `17 resources only, 0 reads more, 0 not runnable standalone`, rc 0, all 13 recipes
ran; identity-ok; both lints rc 0; only Boundary files changed (plus the untracked `orig` symlink).

Handoff file: `/home/steve/openfs98-verify/cleanup6e10/implementer.md`. Include the task 1 table (script, retail files,
file:line), the pin inventory check, the mutation results (offsets, exit codes, messages) and the real verification
output.
