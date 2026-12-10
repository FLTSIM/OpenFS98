---
title: 'Cleanup 5a: break-runner verdicts are strict'
type: 'bugfix'
created: '2026-12-10'
status: 'done'
route: 'dispatch'
baseline_commit: '8536e5c6cceb1f1ad26dc18d5511a7039171ad38'
review_loop_iteration: 0
context: ['{project-root}/AGENTS.md', '{project-root}/docs/tools.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem.** Python break runners can report catches for timeouts, fixture failures, or incidental text. SIM1R can also report misses while exiting successfully.

**Approach.** Judge each mutant from its harness invocation's exit status and existing terminal comparison record. Exercise the same verdict functions the live runners use.

## Boundaries & Constraints

**Always.** A catch requires exit 1 and a whole-line match for the selected lane's terminal mismatch record, with a positive count where the record carries one. An existing first-difference record qualifies when it terminates the comparison. Fatal faults, watchdogs, guards and fixture failures in either stream veto the catch, even alongside a valid match. Preserve compared exception outcomes, named witnesses, cleanup and baseline gates, and expected-unbuilt accounting. Use only evidence emitted by the current harness. If a record cannot distinguish a candidate difference from a fixture failure, leave it uncredited and record the outstanding diagnostic work under 5d. Propagate actionable misses through the Python runner's exit status.

**Never.** Keep harness C, shell wrappers, CMake and `cmake_verify` out of 5a. The [deferred entries](deferred-work.md) cover 5b (all selector validation, `SUITE` forwarding, MPDIALOG selection and unused DLL copies), 5c (`cmake_verify` summary and status through CMake), and 5d (harness diagnostics, WORLD ownership and retail guards, UI init, gauges, ADVDRV `BREAK=10` and FLIGHTS' alternate-DLL real-game route). ADVDRV's verdict is inline CMake at this baseline. It stays in 5d, where any Python verdict must require completion of the enabled directed lane as well as the main lane. Preserve comparison logic, mutant bytes and pinned vectors, including PANELS unit 400 and warning/suction 100. No Wine or documented count updates in 5a.

## I/O & Edge-Case Matrix

| Scenario | Input / State | Expected Output / Behavior | Error Handling |
|---|---|---|---|
| Incomplete invocation | Build failure, `TimeoutExpired`, missing record, wrong lane or nonpositive count | Zero catches from that invocation | Preserve build, timeout or miss result |
| Declared equivalent | Exit 0 with clean completed comparison for the selected lane | Equivalent | Missing completion, fatal output or build failure leaves a miss or build error |
| Independent fallback | Unit and module runs have separate statuses and transcripts | Each lane can establish its own catch | A failed lane supplies neither status nor evidence to the next |

**Decided (2026-12-10, user):** Cleanup 5 split into 5a (this spec) and deferred 5b/5c/5d; Checkpoint 1 approved as written. A Claude Sonnet agent implements (user's choice for the tooling fixes); Codex reviews.

</frozen-after-approval>

## Code Map

- The [runner audit](spec-cleanup-5a-runner-audit.md) inventories production verdict sites, existing records and 5d limits.
- `tools/host_breaks.py:651–662` accepts 124. `tools/host_rt_breaks.py:691–697` accepts any `DIFFER`. `tools/sim1r_breaks.py:1055–1077` ignores exit status and drops aggregate failure.
- `tools/hg2d_breaks.py:1908` matches incidental `differs:` text. `tools/main_breaks.py:2450–2455` needs a suite-bound summary for both catches and equivalence. `tools/world_native.py:116–129` owns shared native UI verdicts.

## Tasks & Acceptance

**Execution**

- [ ] `tools/*_breaks.py`, `tools/world_native.py` and Python render verdicts — apply the audit at the live decision sites. Keep timeout cleanup. Make SIM1R exit 1 after a completed suite with misses.
- [ ] `tools/check_break_verdicts.py` — exercise live verdicts through a checked-in fixture manifest keyed by verdict site and distinct lane, with expected classification and runner exit status. Run the audit's fresh-process import gate and replay available per-invocation logs with recorded statuses and streams.
- [ ] On frozen before/after copies, compare mutant overlay hashes by case wherever mutation code changes. For refactored launch paths also compare case IDs and order, emitted mutation inputs including resources, and build and harness arguments.
- [ ] Update the deferred-work logs as specified in the audit. Record the pending strict-count reruns, including warning and suction, and the case-level evidence gaps. Keep published counts intact.

**Acceptance Criteria**

- Given HOST exit 124 with `hostdiff: 3 differ`, when its live predicate is called, then it awards zero catches.
- For HOST runtime and SIM1R, a valid mismatch catches on exit 1. Add a standalone side-log `timeout` and the one-mutant suite reports zero catches and exits 1.
- A PANELS unit timeout followed by exit 1 with `400 scenarios, 3 differ: 7 12 19` and `lane module: selected 400, executed 400, compared 400, skipped 0` yields one catch. The unit fixture includes the first failing seed and unit completion records.
- Cover every distinct lane, including shared verdicts, aliases, fallbacks and named witnesses. Test genuine exit-1 positives, exits 0, 2, 124 and -11 with positive records, and missing, zero and wrong-lane records. Test fatal, guard and fixture records alone and mixed with positives in either stream. Test clean equivalence, dirty equivalents and preserved witness and cleanup gates.
- Exercise the audit's HG2D, MAIN, WORLD ownership, gauges and CONTROLS cases, including a failed CONTROLS build that leaves a DLL. Verify each WORLD paired record catches by itself before adding the ownership veto. For warning and suction, add the paired initial data witness to turn the bare initial failure into a catch.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Codex review 2026-12-10 (`~/openfs98-verify/cleanup5/review.out`); all routed **patch** to the implementer's fix round.

| # | Finding | Verdict | Evidence |
|---|---|---|---|
| 1 | SIM1 AIR/state slot width and x87 reasons | high | `Sim1Lane` slot `[0-9a-f]{2}` vs `slot=%02x` (sim1diff.c:51) with wider slots; x87 labels are multiword. Verified. |
| 2 | HG2D register record only for `drawing` | high | Shared helper emits the `drawing … register` record from polygons/gouraud callers. |
| 3 | Gauge `%#x` zero values | high | `%#x` prints `0`; regex requires `0x` (allgaugesdiff.c:149). Verified. |
| 4 | SIMSUI watchdog and `timeout side=` veto | medium | SIMSUI side-log timeout credited; optional location trace vetoes later genuine difference. |
| 5 | Gauge `retail_bad` and MDL both-side reasons credited | medium | Same exit-1 emitter for either side. |
| 6 | Missing FATAL forms (MPCHAT UI, WORLD lifetime, MP_DIALOG `UI FAIL`) | medium | Emitted forms not covered by generic fault regex. |
| 7 | Clean records accept incomplete/wrong-lane lines | medium | CONTROLS count, MDL model/mode, UI init-only summary. |
| 8 | Checker does not drive production decision paths | medium | AST name check and checker-local status mapping only; portable G3D lacks veto. |
| 9 | Baseline gates tightened; WORLD deferred wording | low | MULTIP/MP_DIALOG baselines routed through mutant predicates; ADVANCED labels credited by exit status. |

## Verification

- `python3 -B tools/check_break_verdicts.py` — the import gate, production fixtures and available per-invocation replays pass without Wine. Report synthetic coverage, replay coverage and gaps, and preservation results. Record later Wine counts separately.

**Results (2026-12-10).** `python3 -B tools/check_break_verdicts.py` PASS after the fix round: 4,232 fixture cases, 30 production runner-path cases with mocked subprocess results (SIM1R exit status, CONTROLS build skip and equivalents, PANELS fallback, G3D portable and surface), the import gate over 107 fresh processes, and replay of 2,464 saved G3D invocations (none differs from the old rule). No mutant bytes, launch arguments, case order, timeouts or cleanup changed (Codex review). Record formats other than G3D's come from the harness sources, not live runs; live counts are pending Wine (deferred entry).

