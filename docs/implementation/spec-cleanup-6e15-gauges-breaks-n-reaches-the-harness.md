---
title: 'Cleanup 6e15: gauges_breaks.py takes the scenario count N and passes it to the harness'
type: 'chore'
created: '2026-12-18'
status: 'in-progress'
route: 'oneshot'
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** `tools/gauges_breaks.py` (the warning and suction test-gauge break runners) runs every mutant through `gaugesdiff.exe`/`suctiondiff.exe` at a hardcoded `100` scenarios, so the Story 1.8b deferred item stays open for its gauges half: the strict verdict lane arrived with cleanup 5a (`bv.lane('gauges')`) and PANELS was resolved by Story 1.10b2, but the scenario count never reaches the harness, so a mutant's verdict cannot be compared at a larger N.

**Approach:** Give the runner an environment scenario count `N=` (the `gauge_breaks.py` pattern, digits-validated via `break_select.digits`), passed to `gaugesdiff.exe`/`suctiondiff.exe` in place of the hardcoded `100`; keep the default pinned at 100 so the published counts in `docs/tools.md` stay until the cleanup 5a strict-count remeasurement reruns them; print the count in the runner's summary (the `panels_breaks.py` "printed as pinned" pattern); scale the per-case watchdog with N the way `run_gaugesdiff.sh` budgets 180 s for 20000 scenarios, so a larger N is usable and a hang still ends the case; and move the deferred-work entry to deferred-work-resolved.md with evidence.

</frozen-after-approval>

## Implementation Notes
- Interface: environment `N=` (the `gauge_breaks.py` pattern) rather than a positional count — the runner's positional args are case names resolved by `Sel.resolve`, so a positional N would collide with case selection. Validation mirrors `gauge_breaks.py:155-157` (`break_select.digits`, `sel.die` exit 2) and runs before `resolve()`, so `--check-selection` rejects a bad N too.
- Default stays `'100'` (pinned): the published counts in `docs/tools.md` and `docs/modules/gauges.md` (15 warning / 26 suction mutations) are unchanged per the repo policy that counts stay until the cleanup 5a strict-count remeasurement reruns them. The summary line now prints the count, the `panels_breaks.py` "printed as pinned" pattern.
- Watchdog: `timeout=max(30, 180 * int(scenarios) // 20000)` mirrors `run_gaugesdiff.sh`'s 180 s budget for 20000 scenarios; at the default N=100 it stays 30 s, so default-path behaviour is unchanged. The harness's own guards (count 0 or > 1000000 -> exit 2) remain the error path and are never credited.
- `bitmap`/`bitmap-second` stay FAILED (the documented uncredited miss pending cleanup 5d) — this slice deliberately does not touch verdict crediting; parity with the baseline is the arbiter.
- Files touched: `tools/gauges_breaks.py` (N env, digits validation, scaled timeout, harness argv, summary line, docstring/usage), `docs/tools.md` (the two break-count lines note `N=`), `docs/modules/gauges.md` (runner note), `docs/implementation/deferred-work.md` (Story 1.8b entry removed), `docs/implementation/deferred-work-resolved.md` (entry moved with evidence).
- Verification (logs in ~/openfs98-verify/cleanup6e15/): baseline warning and suction suites captured before the edit; candidate parity at default N (warning 14 caught + bitmap FAILED, suction 24 caught + bitmap FAILED — verdict lines identical); `N=0` witness (harness guard "'0' is not a positive count", exit 2 — impossible with the hardcoded 100, proves the count reaches argv); `N=500` warning rerun (verdict lines identical); `--check-selection` 15/26 ids unchanged; `N=abc` and `N=` exit 2.
