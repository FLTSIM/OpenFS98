---
title: 'Cleanup 5c: cmake_verify checks break summaries with their exit status'
type: 'chore'
created: '2026-12-10'
status: 'done'
baseline_commit: '8536e5c6cceb1f1ad26dc18d5511a7039171ad38'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/AGENTS.md', '{project-root}/docs/implementation/spec-cleanup-5c-summary-forms.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** Deferred entry "Cleanup 5c: `cmake_verify` checks each break row's anchored, command-specific summary (WORLD `M / N mutations detected` and `M/N actual differences`, FLIGHTS `N/N caught`, PANELS' separate categories, CONTROLS' compact form, parseable HOST expectations) together with a runner completion status carried through CMake and `tools/ofs`, distinct from a failed build dependency." Today `break_counts` takes any matching text, with any exit but a timeout; it misses WORLD `detected`, PANELS categories and HOST's parenthetical, and accepts `0/0` or `2/2 caught` with exit 2. A runner's exit 1 is indistinguishable from a failed prerequisite (Make 2, Ninja 1).

**Approach:** Judge each break row from the runner's last anchored summary (forms in the companion) and the runner's own status, carried by a status record next to the build.

## Boundaries & Constraints

**Always:** Builds on the uncommitted 5a and 5b (diff reviewed against `/home/steve/openfs98-verify/cleanup5b/final-5a5b.patch`; baseline 8536e5c). Plain lines (`python3 tools/x_breaks.py`) use the process exit. Without the env vars the wrapper only runs the command. A row is PASS only when summary, counts, exit and (via CMake) record agree.
Rejected, even if the expected numbers appear elsewhere in the log: no summary on a count-bearing row; `T==0`; `C>T`; `C+E+M+U!=T`; a form foreign to the command; partial summary with exit 0; all-caught with exit 1; exit other than 0/1 (PANELS `BUILD ERRORS` is 2); status classes `dependency`, `prep`, `status-missing`.
Parentheticals (nested-aware) in an expectation are dropped before both the count parse and the needed-numbers check, so HOST reads `505 breaks, 467 caught, 15 proven equivalent` (remainder 23 = 21 crash + 2 missed) and HOST runtime `569, 557 caught, 10 proven equivalent` (2 missed); no figure changes.

**Never:** Change runner verdicts (5a), selectors (5b), harness C (5d), or any documented count. Run wine, a real break target or `tools/ofs` against a harness. Add a runner to the wrapper path other than `*-breaks` targets.

## I/O & Edge-Case Matrix

| Scenario | Input / State | Expected | Error Handling |
|---|---|---|---|
| Clean suite | F1 `12/12 caught`, runner rc 0, record 0 | PASS | N/A |
| Documented partial | F5 G3D `317 breaks, 278 caught, 7 proven equivalent (...); missed: <names>` vs its row, rc 1 | PASS | N/A |
| CONTROLS documented | F8 `78 caught, 0 missed` vs row 81/78/3 equiv, rc 0 | PASS | N/A |
| CONTROLS extra misses | F8 `78 caught, 3 missed`, rc 1 | FAIL | N/A |
| Counts lie | `0/0 caught` rc 0; `2/2 caught` rc 2 | FAIL | reason shown |
| Wrong form | WORLD row printing `C/T caught` | FAIL | `foreign summary` |
| Invalid selector | record `i=0 rc=2`, no runner record | FAIL `selector` | no summary needed |
| Dependency failure | cmake nonzero, no records | FAIL `dependency` | never read as exit 1 |
| Stale record | earlier run's file, other nonce | ignored | `status-missing` |
| PANELS | `200 mutants, 164 caught, 34 missed, 2 did not build`, rc 1 | PASS | `BUILD ERRORS` -> FAIL |

**Decided (2026-12-10, user):** No `[hist]` marker. Every count mismatch on a Baselines break row stays FAIL (AGENTS.md: any mismatch is a regression); rows awaiting the 5a strict-count remeasurement are updated by that remeasurement, not relaxed here.

**Decided (2026-12-10, user):** Runners with no summary (MDL normal/module, the MPDIALOG runners) need exit 0 and at least one `caught` case line; PASS only when a documented total equals the line count, otherwise UNCHECKED. No runner change.

**Decided (2026-12-10, user):** Summaries are matched by form from a table keyed by target covering all 91 `*-breaks` targets (an unknown target is FAIL); labels are free text, except MAIN's label must equal the row's `SUITE`.

**Decided (2026-12-10, user):** The transport is proven under Unix Makefiles; a scratch Ninja test runs when `ninja` is on PATH and prints SKIP otherwise; docs/tools.md says the proof is Make-only.

**Decided (2026-12-10, user):** Checkpoint 1 approved as written (about 1,800 tokens). A Claude Sonnet agent implements; a Sonnet agent reviews while Codex is at its usage limit.

</frozen-after-approval>

## Code Map

- `tools/cmake_verify.py` -- `break_counts`, `break_verdict`, `need`/`missing` (`execute`, ~1045), `plan`, `slot_env`, the module-level asserts (~180-215) that use the old forms, self-test.
- `cmake/OpenFS98.cmake` -- `ofs_target`: the wrapper hook.
- `tools/ofs` -- unchanged (cmake_verify calls `cmake --build` directly); a human running `tools/ofs x-breaks` on a partial suite still sees Make's exit 2.
- `docs/tools.md` -- HOST, HOST runtime and PANELS expectations (lines ~379, 412, 428); document `ofs_status.py`.
- Companion `spec-cleanup-5c-summary-forms.md` -- forms, target table, record table, test plan.

## Tasks & Acceptance

**Execution:**
- [ ] `tools/ofs_status.py` -- `TARGET I N -- sh -c CMD` wrapper -- transport
- [ ] `cmake/OpenFS98.cmake` -- wrap each command of a `*-breaks` target -- a record for every break row
- [ ] `tools/cmake_verify.py` -- status dir and nonce per attempt (in `e`, `slot_env` and the `ofs_install &&` path), form table for all 91 targets, stripped expectation for counts and `missing`, `reason` in record and report
- [ ] `docs/tools.md` -- the wrapper, Make-only proof; no figure changes, nothing dropped
- [ ] move the Cleanup 5c deferred entry to `deferred-work-resolved.md`

**Acceptance Criteria:**
- Given each matrix row, when `--self-test` runs, then it gives that verdict.
- Given the wrapper without env vars, when it runs a command, then it is a pure pass-through with the same rc.
- Given a stale or foreign-nonce record, then the row is FAIL `status-missing`.
- Given cmake nonzero and no records, then FAIL `prerequisite`.
- Given a `*-breaks` target absent from the table (or a table entry with no target), then the self-test fails.
- Given the stripped text of every Baselines break row, then parentheses balance and synthetic output of its own counts gives `missing == []`.

## Design Notes

Status dir lives under the results dir, outside the protected tree. Most families (WORLD, FLIGHTS, multip, alerts, help, sim, views, mpdialog, hg2d) have no Baselines row, so their forms are proven only synthetically; no rows are added. F8 `M` counts only undocumented misses and crashes. Summary-clause rules (whitespace before commas collapsed; first clause only; `sampled`=`mutants`, `do not build`=`did not build`, U parsed from the expectation) are in the companion.

## Verification

**Commands:**
- `python3 tools/cmake_verify.py --self-test` -- expected: ok; one synthetic case per form, target-table coverage, in-tree fixture text only (no `~/openfs98-verify` logs).
- scratch build per the companion test plan (Make; Ninja SKIPs without `ninja`) -- expected: all listed cases classify as the record table says.
- Compare `git diff` against `final-5a5b.patch` (`git diff --stat` cannot isolate 5c); nothing staged.

**Results (2026-12-10).** After the fix round: `python3 -B tools/cmake_verify.py --self-test` ok, `tools/check_break_selectors.py` PASS, `tools/check_break_verdicts.py` PASS (explicit allowlist for 5c's verifier changes). The scratch Make project ran 19 rows through the real `ofs_target` with the expected classifications; Ninja SKIPPED (not installed). A configure-only run of the real tree (Unix Makefiles, `orig/` linked read-only) wrapped all 91 `*-breaks` targets with `ofs_status.py` and no other target. No real break target, Wine or `tools/ofs` harness run.

