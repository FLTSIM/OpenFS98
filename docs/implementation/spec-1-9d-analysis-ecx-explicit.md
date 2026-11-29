---
title: 'Story 1.9, slice d: ANALYSIS''s ecx becomes explicit'
type: 'refactor'
created: '2026-11-28'
status: 'done'
baseline_commit: 'fdc4bd2b22c753dbe716a6f1415e5c685bfa98ef'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/native-port/architecture/ARCHITECTURE-SPINE.md', '{project-root}/OpenFS98/docs/modules/analysis.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** ANALYSIS's C reads three register values through asm. `analysis.c:189-210` defines `call2_ecx`/`call3_ecx`, which return the ecx that CHAIN's add (`CHAIN_ADD_ECX`) and the host's memset (`H_MEMSET_ECX`) leave. The `_an_frame` stub (`:512-521`) passes CHAIN's entry ecx into `an_frame_ecx`. All three feed only ANA-3's change test (`sample`, `:367`), which uses ecx's top half. No native build can read those registers.

**Approach:** Replace each register read with the value it carries.
- **The frame:** CHAIN calls a callback with ecx equal to its first argument. Retail CHAIN reloads ecx and pushes it as `a` (`0x20661256-0x2066125c`), our `chain_call` does the same, and retail MAIN dispatches list 5 with `(0, 0)` (`0x207ed1f0-0x207ed1fb`). So `an_frame` becomes a plain stdcall C function `(a, b)` that takes ecx's role from `a` and returns `b` on every exit, as retail's epilogue does (`0x20631531-0x20631538`: `mov eax, b`, `ret 8`).
- **The memset:** the host's memset is `rep stosd`/`rep stosb`, which leaves ecx at 0. `reset()` returns 0.
- **The CHAIN add:** retail's add leaves the list's new count in ecx (`0x20661128-0x20661131`), and only the top half is read. The value becomes an explicit 0. This is exact for a successful add whose new count is below 65536. It differs at or above that count, and when a substitute host's allocator returns an error, which bypasses retail's count load. The stock host terminates or faults first. The bound is recorded in ANA-3 and in `open-differences.md`.
- **No asm is left that reads a register,** and ANA-3 stays reproduced for the frame's entry value.

## Boundaries & Constraints

**Always:**
- **`src/analysis/analysis.c`:**
  - Delete `call2_ecx`, `call3_ecx`, `CHAIN_ADD_ECX`, `H_MEMSET_ECX` and the `_an_frame` stub.
  - Call CHAIN `+0x18` and host `+0x218` through the module's ordinary call macros, as its other CHAIN/host calls do.
  - `an_frame` becomes `static uint32_t FS98_STDCALL an_frame(uint32_t a, uint32_t b)`, declared with that type before it is registered, and holding `an_frame_ecx`'s body with `ecx` initialised from `a`. Every exit returns `b`. Where a reset and its `ecx` assignment become two statements, the branch gets braces.
  - The add, flag and fault ordering at each add site stays as it is.
  - At each former `ecx = CHAIN_ADD_ECX(...)` site, the add is made, then `ecx = 0;`, with a one-line comment giving the count and the 65536 bound.
  - `reset()` keeps returning a value, now the constant 0, with a comment saying `rep stos` leaves ecx 0.
  - The ANA-3 and ANA-1 `RETAIL BUG (kept)` marks stay at their sites. The module's header comment (`:22-33`) is updated.
- **Harness** (`tools/difftest/analysisdiff.c`):
  - **Calling list 5:** `frames()` calls it as CHAIN does, with `a` equal to the chosen ecx and a distinct non-zero `b` per frame. The returned value must equal `b` on both sides, and a mismatch counts as a difference.
  - **Coverage:** measure position equality before the call. New counters must be non-zero at N=20000:
    - a wide-`a` frame that reached `sample` with the position unmoved;
    - a wide-`a` frame whose ecx was then cleared by each path: the entry reset, the armed reset, the trail add and the command add.
  - **Unchanged:** the memset (0), memmove (7) and CHAIN add (count) models.
  - **Baseline first:** run the revised harness against the unconverted module, then against the converted one.
- **Break runner** (`tools/analysis_breaks.py`):
  - **Anchor repairs:** repair the anchors on changed lines (`cmpsw-ecx-*`, `reset-scratch`, any others). Each repaired anchor must match exactly once, and each mutation keeps its meaning. For example, `cmpsw-ecx-add` deletes the `ecx = 0;` after the add, and `cmpsw-ecx-reset` deletes the entry reset's `ecx` assignment.
  - **Commutation:** `p19d/commute.py` applies a mutation-aware conversion, so a deleted assignment stays deleted. It shows that each mutation yields the same text whether applied before or after the conversion.
- **Docs:**
  - `docs/modules/analysis.md` ("Retail behaviour") and `docs/modules/chain.md` state the convention: a CHAIN callback's entry ecx is its first argument.
  - `docs/retail-bugs.md` ANA-3 gains the 65536-entry bound for the add path.
  - `docs/open-differences.md` records the CHAIN-add bound.
  - `docs/implementation/deferred-work.md` resolves 1.9d and removes ANALYSIS from 1.9e's list. Its "follows DYNAMIC" note is closed, because DYNAMIC's `_dyn_frame` is a Linkage slot, not a CHAIN callback. DYNAMIC's own entry-ecx and CHAIN-add ecx dependencies stay in 1.9e.
- **Proof** (evidence in `~/openfs98-verify/p19d`; wine under `flock ~/openfs98-verify/wine.lock`; light jobs):
  - **Difftest:** `tools/ofs analysisdiff-run` at N=20000 with the revised harness gives 20000 scenarios and 0 differ, against the unconverted and the converted module. On the converted side, the comparison and coverage counts are at least the unconverted run's.
  - **Breaks:** from a frozen copy at N=20000, all 103 verdicts are compared by name with a baseline run of the unconverted tree under the revised harness. The counts must be 93 caught and 10 proven equivalent, with zero unexplained changes or misses.
  - **Registers:** `tools/reg_contracts.sh analysis` on both trees must show valid, non-diverged runs and a positive ANALYSIS slot count, and its named findings must equal the baseline's. The list-5 edx consumer audit is recorded separately: retail MAIN overwrites edx after the dispatch.
  - **Flights:** run with `FRAMES_MANY_JOBS=2`:
    - `HG2D_FRAMES_ONLY=analysis tools/frames_many.sh -`, our ANALYSIS alone over every flight;
    - `tools/frames_many.sh -`, all ours.

    Each flight's verdict must equal a baseline run on the unconverted tree, with no new difference, NONDETERMINISTIC or FEW FRAMES.
  - **Build identity:**
    - **Snapshots:** fresh `fdc4bd2` and candidate snapshots, built at one root with the same targets and toolchain (p19c pattern).
    - **What must match:** artifact and object inventories must be equal. Everything outside the allowlist (`bin/ANALYSIS.DLL`, `bin/difftest/analysisdiff.exe` and the ANALYSIS objects) is byte-identical outside the three masks.
    - **Staged copy:** if `bin/difftest/ANALYSIS_ours.dll` is present, it must equal its own side's `ANALYSIS.DLL`.
  - **Lints:** all must pass: `check_keep_entries.py --prior p19c/keep_prior.txt`, `check_arena.py`, `check_div_asm.py`, `check_retail_bugs.py`, and `check_data_image.py --hash ANALYSIS bin/ANALYSIS.DLL`.
  - **Earlier gates:** if `compare.py` changes, rerun p18b–p18i, p110b1 and 4b `--strict`.

**Never:**
- Change CHAIN, the host, MAIN or any other module, or what ANALYSIS does beyond these three values.
- Change `AN_MEMMOVE_ECX` (ANA-1, already explicit).
- Edit `AGENTS.md`, stage, or commit.

**Decided (2026-11-28, user):** the explicit 0 after a CHAIN add is accepted with its bound: exact for a successful add whose new count is below 65536, documented as a deviation in ANA-3 and `open-differences.md`. The flight proof runs in full as specified: ANALYSIS alone and all ours, on both trees.

**Decided (2026-11-28, user):** the flight runs use `FRAMES_MANY_JOBS=6` under `nice -n 19` (the user asked for faster flights), with 900 passes and identical settings on both trees.

</frozen-after-approval>

## Code Map

- **`src/analysis/analysis.c`:**
  - **The asm being removed:**
    - `:187-210`: the ecx thunks and macros;
    - `:245-256`: `reset()`, which returns memset's ecx;
    - `:261-265`: `analysis_init`, whose add result is unused;
    - `:398-510`: `an_frame_ecx` (`ecx = reset()` at `:408` and `:450`; the adds at `:453` and `:460`; `sample(ecx)` at `:478`);
    - `:512-521`: the `_an_frame` stub.
  - **`sample()`** at `:367-371` (ANA-3) reads only `ecx & 0xffff0000`.
  - **Other references to `an_frame`:** the list-5 add in `analysis_init`, and any remove.
- **CHAIN's convention:** `src/chain/chain.c:23-27,248-262` (`chain_call` sets ecx to `a`) and `:142-146` (our add leaves the compiler's ecx; CHAIN-1 "not reproduced").
- **Harness:** `tools/difftest/analysisdiff.c` has the callback at `:1007-1015` and `frames()` at `:1024-1050`. Its register models are memset at `:417-431` and the add's count at `:646-657`.
- **Breaks:** `tools/analysis_breaks.py:39-45,82`.
- **Targets:** `cmake/targets.cmake:392-409` (`analysisdiff-run`, `analysis-breaks`) and `:1054` (the break build). The baselines are in `docs/tools.md:334-335`.

## Tasks & Acceptance

**Execution:**
- [x] `src/analysis/analysis.c` -- the three values explicit, asm deleted -- no register reads.
- [x] `tools/difftest/analysisdiff.c` -- list 5 called with `a` = ecx -- same entry value both sides.
- [x] `tools/analysis_breaks.py` -- anchor repairs, with `commute.py` evidence -- the suite still applies.
- [x] `docs/modules/analysis.md`, `docs/modules/chain.md`, `docs/retail-bugs.md`, `docs/implementation/deferred-work.md` -- the convention and the bound.
- [x] `~/openfs98-verify/p19d/` -- the proof runs above.

**Acceptance Criteria:**
- **No ecx transfers:** given the converted tree, when `grep -n '"=c"\|"+c"\|%ecx\|_ecx' src/analysis/analysis.c` runs, then nothing matches outside comments and the `AN_MEMMOVE_ECX` constant.
- **Difftest:** given the revised harness at N=20000, when `analysisdiff-run` finishes on each side, then both report 0 differ. Every new coverage counter is non-zero, and the converted side's counts are at least the unconverted side's.
- **Breaks:** given both frozen copies, when `analysis-breaks` runs at N=20000, then the 103 verdicts by name equal the baseline's (93 caught, 10 equivalent).
- **Registers and flights:** given both trees, when `reg_contracts.sh analysis` and the two `frames_many.sh` runs finish, then every verdict equals the baseline's, and the reg_contracts slot count is positive.
- **Build identity:** given both snapshots built, when the whole-build comparison runs, then the inventories are equal and only allowlisted ANALYSIS artifacts differ.

## Implementation Notes

- `an_frame` is registered and removed through `fs98_handle(an_frame)`; a `CHAIN_ADD` macro joins `CHAIN_REMOVE`.
- The existing `cover_wide_sample` now compares the position before the frame (it compared after), so its count is 19,176, not 106,366; `docs/modules/analysis.md` gives both it and the five new counters.
- Ten break anchors were repaired; `commute.py` shows all 103 mutations commute with the conversion.
- The list-5 edx audit is `~/openfs98-verify/p19d/edx-audit.txt`: retail MAIN overwrites edx after the dispatch.

## Spec Change Log

## Review Triage Log

Codex three-layer review (`~/openfs98-verify/p19d/code-review.out`), no material code finding:
- **medium, false:** "converted-side coverage unproven" (counters count the retail run only). The spec compares the converted run's counts with the unconverted run's, which are identical; with 0 differ, both sides' transcripts and compared state are equal.
- **low, dismissed:** `b` repeats across `frames()` batches. The return check still catches any wrong or constant return; only a stale previous-batch `b` would slip, which nothing produces. A harness change would force the 8-hour break reruns.
- **low, fixed:** the counters are proxies, and `analysis.md` quoted the old 106,366 count. The doc is updated.
- **low, fixed:** the list-5 edx audit is recorded; the jobs=6 deviation is recorded as a Decided line; the `fv-*` extracts omit two lines, but `fm-*.out` show 74 of 74.

## Verification

**Commands:**
- `tools/ofs analysisdiff-run` -- expected: 20000 scenarios, 0 differ.
- `N=20000 tools/ofs analysis-breaks` (frozen copy) -- expected: 103 breaks, 93 caught, 10 proven equivalent, by name equal to the baseline.
- `tools/reg_contracts.sh analysis` -- expected: no new broken contract.
- `FRAMES_MANY_JOBS=2 HG2D_FRAMES_ONLY=analysis tools/frames_many.sh -` and `FRAMES_MANY_JOBS=2 tools/frames_many.sh -` -- expected: verdicts equal to the baseline's.
