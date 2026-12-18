# cleanup 6e15 — blind hunter review prompt

Run this whole prompt in a fresh pi session, then paste the findings back.

---

Conduct a review of CONTENT.
Look for what's missing, not only what's wrong.
Compute your finding floor N from the size of the changes: N = min(floor(sqrt(kB) + 1), 10), where kB is the changed content's size in kilobytes. State the arithmetic in one line, then find at least N issues to fix or improve.
Output a Markdown list of findings only — no severity, priority, or ranking.
If the content is empty, stop and say so.
If you have zero findings, re-check and keep thinking; do not stop with an empty list.

CONTENT:

The cleanup 6e15 slice in the OpenFS98 repo at `/home/steve/source/OpenFS98`, uncommitted in the worktree. Inspect the files directly before reviewing, and read `git diff` for the modified ones.

Files in this slice (review these only — `tools/gen_window_data.py` is also modified in the worktree but belongs to another contributor and is out of scope):

- `tools/gauges_breaks.py` (modified) — the change itself. Previously the script hardcoded the scenario count `100` in the argv passed to `bin/gauges-diff/gaugesdiff.exe` / `suctiondiff.exe`. Now it reads the `N` environment variable (default `'100'`), validates it with `break_select.digits` (exits 2 via `sel.die` before any work), passes it to the harness binaries, scales the per-run subprocess timeout as `max(30, 180 * int(scenarios) // 20000)` (mirroring `tools/run_gaugesdiff.sh`'s 180 s / 20000-scenario budget), and prints the count in the summary line.
- `docs/implementation/spec-cleanup-6e15-gauges-breaks-n-reaches-the-harness.md` (new) — the spec: frozen Intent, implementation notes, acceptance criteria.
- `docs/tools.md` (modified) — the two break-count table rows now note the `N=` override and that the default 100 stays pinned until the cleanup 5a strict-count remeasurement reruns the published counts.
- `docs/modules/gauges.md` (modified) — runner note updated.
- `docs/implementation/deferred-work.md` (modified) — the Story 1.8b entry about gauges breaks hardcoding 100 scenarios was removed (gauges half resolved; the PANELS half was already resolved by Story 1.10b2).
- `docs/implementation/deferred-work-resolved.md` (modified) — new "Resolved by cleanup 6e15 (2026-12-18)" section appended with source_spec / summary / evidence.

Useful surrounding context to consult while reviewing (do not review these files, they are unchanged):

- `tools/run_gaugesdiff.sh` — the shell wrapper that invokes `tools/gauges_breaks.py` (`--breaks` and `--suction-breaks` paths) and budgets 180 s per 20000 scenarios.
- `tools/gauge_breaks.py` — the precedent for env `N` handling (default `4000`, validated via `break_select.digits`, dies with `'N must be a number, got %r'`).
- `tools/panels_breaks.py` — the sibling strict runner with positional N (default 150) and the "printed as pinned" doc convention.
- `tools/difftest/gaugesdiff.c` — the harness: `unsigned count = argc > 1 ? (unsigned)arg_count(argv[1]) : 20000;`, rejects `!count || count > 1000000` with exit 2.
- `tools/break_select.py` — `Sel.die`, `digits`, `--check-selection` machinery.
- `tools/break_verdict.py` — `bv.lane('gauges').caught(...)` verdict logic; the runner's verdict behavior must be unchanged by this slice (parity with the pre-change baseline is the arbiter).
- `AGENTS.md` — repo policy, including: do not stage, commit or push; differential testing is the arbiter; transliterate, don't rewrite.

Do not invoke any skill, and do not spawn subagents of your own — you are the reviewer. Return your findings as text in your final message; do not route them through any findings-reporting tool the host may offer.
