---
title: 'Story 1.9, slice e: DYNAMIC''s ecx becomes explicit'
type: 'refactor'
created: '2026-11-28'
status: 'done'
baseline_commit: '7b76feff1fbbbfbdff48e3f5b92179f044eef6cc'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/dynamic.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9d-analysis-ecx-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** DYNAMIC's frame (`+0x18`) reads two register values through asm, and both feed only DYN-5's slice countdown, which runs when there is no object array:
- **Entry ecx:** the `_dyn_frame` thunk (`dynamic.c:388-394`) passes the caller's ecx into `dyn_frame_ecx`. It is pinned as `thunk-in:ecx` in `tools/keep_entries.txt`.
- **CHAIN-add ecx:** `chain_add_ecx` (`:331-338`) returns the ecx CHAIN's list-3 add leaves, on the frame that registers.

No native build can read either register.

**Approach:** Replace each register read with the value it carries.
- **The frame's entry:** retail MAIN calls `+0x18` at `0x207ed029` straight after CHAIN's list-1 dispatch (`0x207ed019-0x207ed024`), so ecx is what the dispatch returns.
  - Per CHAIN-1, MAIN's dispatch is top level, so it returns 0 (a missing list returns the third argument, 0; an empty list returns 0; a completed dispatch returns depth 0) or a compaction's heap pointer (at least `0x10000`). A nested dispatch could return a small depth, but MAIN's is not nested.
  - Let `R` be the sim rate `+0xc1a` (at most `0x8000`) and `F` the frame time `+0x2aa` (MAIN stores at most `0x7fff`). The total is `T = floor(R*F/256)`, at most `0x3fff80`, so a frame needs at most 171 slices. Even if both words reached `0xffff`, it would be at most 683.
  - So `--ecx` never reaches 0 before the time does, and an entry value of 0 is exact for every value retail MAIN passes.
  - `dyn_frame` becomes a plain C function with `ecx` starting at 0.
- **The CHAIN add:** retail's add leaves the list's new count `K` in ecx (`0x20661128-0x20661133`). DYNAMIC consumes it after the list-3 add at `0x206a1288`.
  - The value becomes an explicit 0.
  - With slice size `s = floor(T/(floor(T/0x6000)+1))+1`, this is exact when `T <= K*s`, the registering frame needing at most `K` slices. It differs otherwise: retail runs only `K` slices, so `S_CLOCK` advances less.
  - The condition is stated for each registration (`K` is that add's count, not a measured minimum), and is recorded in DYN-5 and `open-differences.md`.

## Boundaries & Constraints

**Always:**
- **`src/dynamic/dynamic.c`:**
  - Delete `chain_add_ecx` and the `_dyn_frame` thunk.
  - `dyn_frame_ecx`'s body becomes `static void __attribute__((used)) dyn_frame(void)` with `uint32_t ecx = 0;`. It keeps `used`, because the kept wrapper reaches `_dyn_frame` only through file-scope asm. Comment it with the MAIN-dispatch reason and the 171-slice bound.
  - The registration calls `CHAIN_ADD(3, dyn_players)`, then `ecx = 0;`, with a one-line comment naming `K` and the bound.
  - `FS98_KEEP_EDX(dyn_frame_entry, "_dyn_frame", 0)` and its `FS98_KEPT` slot stay.
  - `step_all`'s ecx parameter and result are already C and stay.
  - The DYN-5 `RETAIL BUG (kept)` mark stays.
  - `fe_probe` is FE's convention (1.9h) and is not touched.
- **`tools/keep_entries.txt`:**
  - The `dyn_frame` row becomes class `c`, targeting `dyn_frame`.
  - Its thunk row is deleted, so the `thunk-in` rows shrink from 2 to 1.
  - Run `check_keep_entries.py --prior ~/openfs98-verify/p19c/keep_prior.txt`.
- **Measuring `K`:**
  - Use a throwaway build of today's DYNAMIC, never committed, that logs `chain_add_ecx`'s result.
  - Fly with our DYNAMIC alone in a retail game, over `tools/frames_many.sh`'s flights.
  - Record `K` for each flight in `~/openfs98-verify/p19e/k.txt`, with the minimum.
- **Harness** (`tools/difftest/dynamicdiff.c`, with its header comment updated):
  - **The frame's ecx:** model it as MAIN's values, `o->b % 4 ? o->c | 0x10000 : 0`. The RNG draws stay the same.
  - **`c_add`:** it forwards CHAIN's ecx explicitly, through a register-preserving asm thunk rather than a C wrapper. Each successful list-3 registration asserts that the add returned the intended `K`.
  - **List 3:** after each scenario's `chain->init()`, register `K_min - 1` register-preserving stdcall no-op callbacks on list 3, so DYNAMIC's add returns the game's count. The prefill moves CHAIN's arena allocation, and the list still dispatches (and can compact) after DYNAMIC removes itself; those effects are accepted and covered by the re-pinning below.
  - **The registering frame:** apply the clamp inside `one_frame`, so it covers `OP_FRAME`, `OP_TICK` and re-registration.
    - **When:** only when `S_INITED == 0`, a switch is on, `+0x268` is clear, there is no object array, and `T > 0`.
    - **What:** lower GLOBAL `+0x2aa` so `T <= K*s`.
    - **Restore:** put the original value back after the call, including on fault unwind.
    - **Count** the clamps.
  - **Witnesses:** directed scenarios, retail against the converted side:
    - a registering frame at exactly `K` slices, which must match;
    - one at `K+1`, with the clamp off, which must show exactly the documented `S_CLOCK` and `S_DT` difference and nothing else.

    `S_CLOCK` and `S_DT` are logged for both.
  - **Coverage:** new counters are taken on both sides from the compared state, not inside the retail run alone. They must be non-zero at N=20000:
    - frames that end by time with no object array, entered with 0;
    - the same, entered with a pointer;
    - registering frames with no object array;
    - clamps.
  - **Baseline first:** run the revised harness against the unconverted module, then against the converted one.
  - **Directed fixtures:**
    - **Re-pinning:** the `DYN_DIRECTED` pins are re-derived from that baseline run, all four checked fields (transcript, image, GLOBAL and arena use).
    - **Repairs:** every retail repair VA and count must stay equal to today's pins. If the new layout moves a repair witness, keep a legacy run (today's harness against the unconverted module) as evidence that the old pins still hold.
    - **Evidence:** record the old and new values.
- **Docs:**
  - **`docs/modules/dynamic.md`:** its frame section (`:121-128`) and "The harness" are updated.
  - **`docs/modules/chain.md`:** gains the convention that MAIN's `+0x18` is entered with the list-1 dispatch's ecx.
  - **`docs/retail-bugs.md`:** DYN-5 gains the bound.
  - **`docs/open-differences.md`:** records the bound, and the register table's DYNAMIC row loses `thunk-in`.
  - **`docs/tools.md`:** the dynamicdiff baseline gains its new counts.
  - **`deferred-work.md`:** resolves 1.9e.
- **Proof** (evidence in `~/openfs98-verify/p19e`; wine under `flock ~/openfs98-verify/wine.lock`; light jobs):
  - **Difftest:** `dynamicdiff-run` at N=20000 gives 20000 scenarios, 0 differ, on both sides.
    - The `divrepair:` line must be equal on both sides.
    - The converted side's counts must be at least the baseline's.
    - `DYN_DIRECTED=1` must give 0 differ with every fixture matching its new pin.
  - **Registers:** `tools/reg_contracts.sh` for DYNAMIC on both trees must show valid runs and a positive DYNAMIC `+0x18` call count, with named findings equal to the baseline's.
  - **Flights:** `HG2D_FRAMES_ONLY=<DYNAMIC's name> tools/frames_many.sh -` and `tools/frames_many.sh -`, on both trees with identical settings.
    - Every verdict must equal the baseline's.
    - No run may be invalid, FEW FRAMES or NONDETERMINISTIC on either tree.
    - FRAMELOCK's fixed step does not reach the long-frame bound; the harness witnesses cover it.
  - **Build identity:** fresh baseline and candidate snapshots at one root (p19c pattern).
    - The inventories must be equal.
    - Only `bin/DYNAMIC.DLL`, `bin/difftest/dynamicdiff.exe`, the DYNAMIC objects and any staged `DYNAMIC_ours` copy (which must equal its side's DLL) may differ outside the three masks.
  - **Lints:** these must pass: `check_keep_entries.py` (as above, reporting 1 `thunk-in`), `check_arena.py`, `check_div_asm.py`, `check_retail_bugs.py` and `check_data_image.py --hash DYNAMIC bin/DYNAMIC.DLL`.

**Never:**
- Change CHAIN, MAIN, FE or any other module.
- Change `fe_probe`, or what DYNAMIC does beyond these two values.
- Edit `AGENTS.md`, stage, or commit.
- Commit the `K` probe.

**Decided (2026-11-28, user):** the explicit 0 after CHAIN's list-3 add is accepted with its bound. It is exact when the registering frame's `T <= K*s`, and is documented as a deviation in DYN-5 and `open-differences.md`. This is an explicit exception to the reproduce-retail policy, as in 1.9d.

</frozen-after-approval>

## Code Map

- **`src/dynamic/dynamic.c`:**
  - `:101`: `S_OBJECTS`.
  - `:286-295`: `step_all`, which returns ecx untouched with no array.
  - `:329-338`: `chain_add_ecx`.
  - `:340-384`: `dyn_frame_ecx`, with the registration at `:357-366` and the countdown at `:378-383`.
  - `:386-394`: the thunk.
  - `:~2627`: `FS98_KEEP_EDX`.
  - `:~2642`: the Linkage slot.
- **`tools/keep_entries.txt:27`:** the `dyn_frame` row.
- **Harness (`tools/difftest/dynamicdiff.c`):**
  - `:46-48`: the header.
  - `:315-321`: `c_add`.
  - `:849`: the pins.
  - `:1383`: `call_frame`.
  - `:1599`: `one_frame`.
  - `:1675`: `chain->init()`.
  - `:1710-1713`: the frame's ecx model.
  - `:1952`: retail CHAIN.
  - `:1980-2090`: the directed fixtures.
- **Retail and our MAIN:** `src/main/main_step.inc:131` calls `CALL(M6, 0x18, f0)()`. Our CHAIN's add leaves the compiler's ecx (CHAIN-1, `chain.c:142-146`), so all-ours today is not exact on the registering frame either.
- **GLOBAL:** `+0xc1a` is the sim rate, `0x40`-`0x8000` (`main_commands.inc:137-139`). `+0x2aa` is the frame time, which MAIN stores as at most `0x7fff` (`main_step.inc:162`).
- **Baselines:** `docs/tools.md:198`. There is no DYNAMIC break suite; the `world_dynamic_*` suites are WORLD's.

## Tasks & Acceptance

**Execution:**
- [x] `~/openfs98-verify/p19e/k.txt` -- measure `K` -- sets the harness and the bound.
- [x] `tools/difftest/dynamicdiff.c` -- MAIN's ecx, list-3 fill, clamp, counters, re-pinned fixtures -- baseline run first.
- [x] `src/dynamic/dynamic.c`, `tools/keep_entries.txt` -- the two values explicit, asm deleted.
- [x] `docs/modules/dynamic.md`, `docs/modules/chain.md`, `docs/retail-bugs.md`, `docs/open-differences.md`, `docs/tools.md`, `docs/implementation/deferred-work.md` -- the convention and the bound.
- [x] `~/openfs98-verify/p19e/` -- the proof runs.

**Acceptance Criteria:**
- **No ecx transfers:** given the converted tree, when `grep -n '"=c"\|"+c"\|%ecx\|_ecx' src/dynamic/dynamic.c` runs, then only `fe_probe`'s lines match.
- **Lint:** given the converted tree, when `check_keep_entries.py` runs, then it reports one `thunk-in` entry and exits 0.
- **Difftest:** given the revised harness at N=20000, when `dynamicdiff-run` finishes on each side, then both report 0 differ with equal `divrepair:` lines, and every new counter is non-zero.
- **Flights and registers:** given both trees, when `reg_contracts.sh` and the two `frames_many.sh` runs finish, then every verdict equals the baseline's.
- **Build identity:** given both snapshots, when the comparison runs, then only allowlisted DYNAMIC artifacts differ.

## Implementation Notes

- `K` = 15 in each of the 18 flights that register DYNAMIC (56 never do), measured by a throwaway probe (`~/openfs98-verify/p19e/k.txt`).
- `c_add` is a register-preserving asm thunk that forwards CHAIN's eax, ecx and edx, and asserts `K` on every list-3 add (43010 asserts, none off).
- The K+1 witness requires the documented difference by default. `DYN_EXPECT_SAME=1` is the unconverted baseline's mode, which requires equality.
- The `DYN_DIRECTED` pins include harness data addresses, so they were re-derived twice, after each harness data change. The repair VAs and counts never changed, and the legacy run holds the old pins (`pins.txt`, `legacy-directed.out`).
- The flights ran with `FRAMES_MANY_JOBS=4`, identical on both trees.

## Spec Change Log

## Review Triage Log

Codex three-layer review (`~/openfs98-verify/p19e/code-review.out`); no defect in `dynamic.c`:
- **medium, fixed:** the `S_DT` direction was reversed in the docs.
- **medium, fixed:** the K+1 witness accepted equality, so it now requires the difference by default, with an explicit baseline mode.
- **low, fixed:** the witnesses and the registering counter now assert that a real registration happened (`S_INITED` 0 to 1, a null array, the expected clock and step).
- **low, fixed:** the `deferred-work.md` and register-table pointers to 1.9f-1.9j, and the `COVERAGE FAIL` print in directed runs.
- **low, accepted:** two flights needed a no-sound retry on the baseline side only. All 74 verdicts match.

## Verification

**Commands:**
- `N=20000 tools/ofs dynamicdiff-run` and `DYN_DIRECTED=1 tools/ofs dynamicdiff-run` on the converted module -- expected: 0 differ and every fixture matching its pin; the K+1 witness must show the documented difference. Against the unconverted module add `DYN_EXPECT_SAME=1` (the K+1 witness must then match).
- `python3 -B tools/check_keep_entries.py --prior ~/openfs98-verify/p19c/keep_prior.txt` -- expected: pass, 1 `thunk-in`.
- `tools/reg_contracts.sh <DYNAMIC>` and both `frames_many.sh` runs -- expected: verdicts equal to the baseline's.
