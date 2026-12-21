---
title: 'Cleanup 6e17: check_break_verdicts.py coverage gate and delegate-import check for every break runner'
type: 'chore'
created: '2026-12-21'
status: 'done'
route: 'oneshot'
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** The deferred-work entry "Break runners other than the nine already fixed may still count a harness crash as a caught break. Unverified; read each remaining `tools/*_breaks.py` verdict test" is open. Cleanup 5a landed the strict verdict helper and its fixture manifest, but the import gate does not prove that every break runner is covered: no check fails when a new `tools/*_breaks.py` appears that the manifest never names. And a delegate-style entry (the twelve `world_<area>_native_breaks.py` runners delegating to `world_native.py`, and four MPDialog runners delegating to `mpdialog_review_breaks.py`) is checked against the delegate's AST alone — a runner that stopped importing its delegate would still pass as long as the delegate imports `break_verdict`.

**Approach:** Audit the 16 runners that do not import `break_verdict` directly (all route through a shared delegate), then make `check_break_verdicts.py` enforce: (1) every `tools/*_breaks.py` file is named in the fixture manifest; (2) every delegate-style manifest row names a delegate that imports `break_verdict` AND whose module is imported by the audited runner. Resolve the deferred-work entry to `deferred-work-resolved.md` with evidence, and note the coverage gate in `docs/tools.md`.

</frozen-after-approval>

## Boundaries & Constraints

**Always:**
- No change to `tools/break_verdict.py`, `tools/break_verdict_manifest.py`, or any runner's verdict logic. The audit's evidence, not new lanes, is the deliverable.
- `check_break_verdicts.py` must remain import-safe, write nothing, and exit 0 only when every check passes.

**Never:**
- Do not rerun any break suite under Wine and do not re-measure published counts (cleanup 5a strict-count remeasurement is a separate open item).
- Do not edit published counts in `docs/tools.md` or `docs/modules/*.md`.

## Code Map

- `tools/check_break_verdicts.py` — the gate to extend: `entries_gate()`, `literal_calls()`.
- `tools/break_verdict_manifest.py` — `E` rows (audited runners); 16 rows carry `delegate=` (4 MPDialog + 12 WORLD native + `world_native.py` itself is not a runner).
- The 16 runners without a direct `break_verdict` import (see the Code Map evidence in the spec body): 4 `mpdialog_*_breaks.py` (delegate `mpdialog_review_breaks.py`) and 12 `world_*_native_breaks.py` (delegate `world_native.py`).

## Tasks & Acceptance

**Execution:** (audit done; both gates implemented and verified)
- [x] `tools/check_break_verdicts.py` — add a `coverage_gate()` run from `main()` before `entries_gate()`: fail when a `tools/*_breaks.py` file is absent from the manifest's file set, or when a manifest file is missing from the tree (both directions, for the `*_breaks.py` class only; delegate-only files like `world_native.py` and `*_render_break.py` are not required to be `*_breaks.py`-covered).
- [x] `tools/check_break_verdicts.py` — in `entries_gate()`, for each row with `delegate=`, require the audited runner's AST to import the delegate module (`import world_native` / `from mpdialog_review_breaks import compare`), independent of the holder-side check.
- [x] `docs/implementation/deferred-work.md` — resolve the open "Break runners other than the nine already fixed" entry (move to `deferred-work-resolved.md` with the audit's evidence).
- [x] `docs/tools.md` — one sentence noting the coverage gate beside the existing `check_break_verdicts.py` line.

**Acceptance Criteria:**
- Given a new `tools/zz_breaks.py` file added to the tree without a manifest row, when `python3 -B tools/check_break_verdicts.py` runs, then it reports a failure naming the file and exits 1.
- Given a delegate-style row whose runner no longer imports its delegate, when the gate runs, then it reports a failure naming the runner and its delegate.
- Given the tree as committed, when the gate runs, then it passes with the same PASS line as before (the strict verdicts are unchanged) and every `*_breaks.py` is covered.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py` — expected: `check_break_verdicts: PASS`
- `python3 -B tools/test_verdict_gate.py` — temporary-tree tests assert exit 1 and the diagnostic for an unlisted runner, a missing manifest file or delegate, and missing, unreachable, relative or submodule delegate imports.

**Manual checks:**
- Read the 16 delegate runners and confirm each imports its delegate with `import world_native` / `from mpdialog_review_breaks import compare` and that the runner's marker string matches the manifest row.
