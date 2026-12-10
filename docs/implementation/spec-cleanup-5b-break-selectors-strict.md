---
title: 'Cleanup 5b: break-runner selections are validated'
type: 'bugfix'
created: '2026-12-10'
status: 'done'
route: 'dispatch'
baseline_commit: '8536e5c6cceb1f1ad26dc18d5511a7039171ad38'
review_loop_iteration: 0
context: ['{project-root}/AGENTS.md', '{project-root}/docs/tools.md', '{project-root}/docs/implementation/spec-cleanup-5b-entry-points.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** Break runners and their public entries (shell wrappers, CMake targets, `tools/ofs`, `--build-only`) accept bad selections. Tails are dropped (ALERTS, HELP, VIEWS, most WORLD), empty or `ONLY=,` means "all", `SUITE=` becomes `records`, unknown names fail after locks, copies, provenance or Wine start, `--build-only` builds before checking CASE, and a MULTIP `--start-index` at the end runs `0/0`. Deferred entry (`deferred-work.md`): "Cleanup 5b: every break runner and its public wrappers ... reject an explicit empty, unknown, or known-plus-typo selection with exit 2 before any preparation, forward `SUITE` (world-priority-breaks), select MPDIALOG cases before evaluating anchors with frozen overlay bytes, and drop the weather/time/copy native runners' unused baseline DLL copies." Source: review findings 5 and 8 (`~/openfs98-verify/cleanup5/spec-review.out`).

**Approach:** One shared `tools/break_select.py` resolves a selection against a runner's known IDs (exit 2, usage message) and serves `--check-selection` (print the selected IDs in order, exit 0, no side effects). Each runner calls it at the top, before any operational import or setup; wrappers call `--check-selection` before `mkdir`, `flock` and provenance; `tools/ofs` and CMake forward the selectors.

## Boundaries & Constraints

**Always:** The slice builds on the uncommitted 5a changes (diff reviewed against `~/openfs98-verify/cleanup5/final-5a.patch`). Omitted selectors keep today's defaults; valid case IDs and their order are unchanged. Each mode keeps its own ID form (`priority` live `name`, build-only `suite.name`). Rejected: explicit empty, unknown-only, known-plus-typo, duplicate, tail given to a runner without selectors, incompatible lane/case pairs (SUITE with a case of another suite, `--slice` with an out-of-range `--start-index`). Build-only bad CASE and duplicates move from exit 1 to 2 (update `docs/tools.md`); anchor and build failures stay 1. `world-priority-breaks` forwards `SUITE` (core/life/ui) by filtering rows; `main-breaks` uses `${SUITE-records}` so explicit empty reaches validation. `mpdialog_ui_breaks.py` resolves selected build IDs with their live witnesses (`flow-host-error-return` runs both `flow-host-error-return` and `-real-modal`) before evaluating anchors, in live and build-only paths; only anchors of selected IDs and inherited edits run; frozen overlay bytes, including cumulative Browser edits for `flow-browser-refresh-reentry-guard`, are identical to an all-case run. Weather, time and copy native runners stop copying the unused `baseline.dll` (`world_native.sources` parameter and three call sites).

**Never:** Verdict predicates (5a), `cmake_verify` (5c), harness C (5d), count changes, Wine runs. CMake and shell edits only forward or validate selectors. `hg2d_frames.sh` is a negative entry (inputs, not lane/case; runners calling it take no tail) and stays unchanged.

## I/O & Edge-Case Matrix

| Scenario | Input / State | Expected Output / Behavior | Error Handling |
|---|---|---|---|
| Default | no selector | all IDs, today's order | N/A |
| Valid subset | known IDs | exactly those, table order | N/A |
| Bad selection | `''`, `x`, `known x`, `known known`, `ONLY=,`, `SUITE=`, stray tail | exit 2, usage line naming the form | no build, copy, lock, provenance, Wine, output directory |
| Wrapper | bad flag tail | exit 2 before `mkdir`/`flock` | same |
| MPDIALOG `flow-browser-refresh-reentry-guard` | unrelated HELP anchor absent | overlay SHA-256 equals all-case run | unselected anchors not evaluated |
| Direct `cmake --build` | bad `SUITE` | first command exits 2 | builds may already have run (see Open Questions) |

**Decided (2026-12-10, user):** CMake ordering: accept and document. `tools/ofs` validates the selection before invoking `cmake`, and each break target's first command validates it again; a direct `cmake --build --target T` may build its `DEPENDS` first (compile only: no Wine, lock, output directory or harness run). No `ofs_selection_lint` target.

**Decided (2026-12-10, user):** Duplicate IDs are rejected with exit 2 everywhere, live and build-only alike.

**Decided (2026-12-10, user):** Checkpoint 1 approved, kept whole at about 2,300 tokens. A Claude Sonnet agent implements; a Sonnet agent reviews while Codex is at its usage limit.

</frozen-after-approval>

## Code Map

- `tools/break_select.py` -- new: `resolve`, `--check-selection`, usage text, and the target-to-selector-form table (every `tools/*_break*.py`, `*-breaks` target, wrapper flag).
- `tools/break_build_only.py` -- `build_only(argv, factory, ids=None)`: validate CASE from the I/O-free `ids()` hook, or after `factory()` and before any `overlay()` or build; exit 2.
- `tools/*_breaks.py`, `tools/world_native.py`, `tools/mpdialog_ui_breaks.py`, `tools/world_priority_breaks.py` (`--suite core|life|ui`) -- per form in the companion.
- `tools/run_*diff.sh`, `cmake/targets.cmake`, `tools/ofs` -- pre-check, forward, first-COMMAND check.
- `docs/implementation/spec-cleanup-5b-entry-points.md` -- forms, order, wrappers, targets, MPDIALOG ids.

## Tasks & Acceptance

**Execution:**
- [ ] `tools/break_select.py` -- helper; quote `"${SUITE-records}"`; non-numeric or empty COUNT/N is exit 2 in wrappers (`"${2:-400}"`) and `main-breaks` (`${N:-2000}`)
- [ ] runners, `break_build_only.py`, `world_native.py` -- per form; missing `--build-only` value exit 2 (analysis/controls/reality `argv[i+1]`, gauge/gauges `Path(argv[i+1])`); `main_breaks.py --build-only DIR SUITE...` its own form, exit 2; HG2D before import-time copies; MULTIP bound `0 <= i < len(variants)` before the source read; stray digits/flags (window/winmsg/mpchat 33-34, analysis/controls/reality 29-32, host_rt 727, g3d 32-33, gauges 30) are known-plus-typo
- [ ] `tools/mpdialog_ui_breaks.py` -- static build-id table with witnesses; live accepts build ids only; `baseline_gate()` still runs for a subset; inherited edits for `flow-browser-refresh-reentry-guard` are `show_browser`, `timer_browser`, `mouse_activate_browser` (also the base of `flow-browser-message-handlers`)
- [ ] `tools/world_native.py` plus the weather, time and copy native runners -- drop `baseline_dll` (lines 35, 79; three call sites): `inputs.json` loses one entry and case directories change; cases, order and bytes do not
- [ ] wrappers, `targets.cmake`, `tools/ofs` -- selection check before any `mkdir`/`flock`/provenance; first COMMAND of every `*-breaks` target (before `cp`; `main-breaks` has six `cp` first, lines 775-781); `tools/ofs` validates all listed targets before any `cmake` call; `world-priority-breaks` forwards `${SUITE+--suite "$SUITE"}`
- [ ] `tools/check_break_selectors.py` -- self-check; `docs/tools.md` lines 418, 420, 509, 511-512 (exit 1 becomes 2); `deferred-work.md` -- remove the 5b entry

**Acceptance Criteria:**
- Given a temp copy of `tools/`, `cmake/` and the needed `src/` (no `bin/`, `orig/`), shims for i686-w64-mingw32-gcc, windres, ninja, timeout, wine, wine64, wineserver, cmake, make, flock (PATH = shim dir plus an allowlist dir of bash, coreutils, python3), when `run_flightsdiff.sh --breaks 5 typo` runs, then exit 2, a usage line naming FLIGHTS, an empty shim log and an identical tree digest. Every inventory row and bad form (`''`, unknown, known+typo, duplicate, stray tail, stray digit) does the same.
- Given each target's `[==[...]==]` text extracted from `targets.cmake` and run under `sh -c` in that tree with a bad selector, then its first command is the check, exit 2, nothing launched (cmake's own exit code is never asserted: Make 2, Ninja 1).
- Given the 5a tree, when valid selectors run with `--check-selection` or `--build-only`, then IDs equal the snapshot, in table order or argv order per form (main build-only suites, sim1r, `gauge_breaks` iterate argv).
- Given `ONLY=`, `,`, `a,a`, `known,typo` for `gauge_breaks` and `sim1r`, and for multip a valid `--slice` with `--start-index <len>` (one past the end), and separately an unknown `--slice x`, then exit 2.
- Given a full in-process `RECORDING` run under the trap, then the static MPDIALOG table equals the recorded ids. Overlay hashes: pristine all-case; pristine selected-ID, same hash; unrelated HELP anchor removed, selecting reentry-guard exits 0 with the same hash, selecting a help ID exits 1.
- Given `check_break_selectors.py`'s mirror of the inventory, then every `tools/*_break*.py` and every `ofs_target(*breaks)` is covered; the 50 `--*-breaks` flags and 26 `"${@:2}"` forwards of `run_worlddiff.sh` match the counts.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Sonnet code review 2026-12-10 (Codex at its usage limit); all routed **patch** to the implementer's fix round.

| # | Finding | Verdict | Evidence |
|---|---|---|---|
| 1 | Snapshot acceptance row not met | medium | `check_break_selectors.py` asserts non-empty and subset order only; no comparison with the 5a tables. |
| 2 | Restructured live paths unproven (sim, gauges, `ui_main`, mpdialog UI) | medium | Reviewer found no semantic change by reading; no executed comparison. |
| 3 | `SELECTED = list()`, `nums = list()` evade the preservation gate | medium | `tables_of()` ignores `Call` values (`check_break_verdicts.py:504-508`). |
| 4 | `--check-selection` prints bare repeated names for options/simsui | low | Accurate but ambiguous; build-only prints `unit.name`. |
| 5 | Wrappers, first COMMANDs, quoting, `tools/ofs` | false | Verified correct; no change. |
| 6 | `tools/ofs foo/fast` now exits 2 | low | Meta-target allowlist lacks Makefile `/fast` forms. |
| 7 | Self-check digest misses scratch HOME/TMPDIR | low | Digest covers the tree root only. |

## Verification

**Commands:**
- `python3 -B tools/check_break_selectors.py` -- expected: exit 0
- `python3 -B tools/check_break_verdicts.py` -- expected: exit 0
- `OFS_BUILD=<dir with CMakeCache.txt> tools/ofs main-breaks SUITE=x` and `tools/ofs world-priority-breaks SUITE=ui typo` (stub cache, `cmake` shimmed) -- expected: exit 2, empty shim log

**Results (2026-12-10).** After the fix round, `python3 -B tools/check_break_selectors.py` and `python3 -B tools/check_break_verdicts.py` PASS. The selector check rejects every bad selection through every runner, wrapper flag, CMake target command and `tools/ofs` with exit 2, an empty shim log and unchanged tree, HOME and TMPDIR digests; every runner's default `--check-selection` list equals `tools/break_selection_snapshot.json`, taken from the 5a tree (46 runners, 7,734 ids; generator in `~/openfs98-verify/cleanup5b`); trapped-launch traces of `sim_breaks`, `gauges_breaks` (first compile and run only), four `world_native` runners and all 45 MPDIALOG UI overlays equal the 5a tree's. Live Wine runs of the restructured runners are still pending.

