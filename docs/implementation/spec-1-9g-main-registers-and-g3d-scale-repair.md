---
title: 'Story 1.9, slice g: MAIN''s ecx/edx become explicit, and G3D''s +0x44 takes the host repair'
type: 'refactor'
created: '2026-11-30'
status: 'done'
baseline_commit: '7a139937ffda42abfbdff2bb93c25a6e4424b305'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/main.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9f2-hg2d-device-registers-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** MAIN still carries values in register globals.
- **The globals:** `main.c:77-90` defines `main_eax`..`main_ebp` and `#define ecx main_ecx` etc. About 126 `ecx`/`edx` uses (with `CX`/`DX`/byte aliases) in `src/main/*.inc` pass values between helpers, across imported calls, and out of the opcode callbacks. The outgoing bridges `main_xcall0`-`4` (`main.c:141`) inject and capture the pair.
- **Dead macros:** `SERVICE` (`main.c:121`) and `SAVE_ALL`/`RESTORE_ALL` have no expansions.
- **G3D `+0x44`:** `scale_to_screen` (`g3d.c:15144-15163`) divides through `idiv32`, which divides before its range check. For `(depth=INT32_MIN, d42=23, divisor=-1)` that is undefined behaviour in C, where retail `206e371e` takes the host repair and returns eax `0x7fffffff`, ecx `0x1f` and edx `0x7fffffff`.

**Approach:** Codex traced every use and caller (`~/openfs98-verify/p19g/plan-final.txt`).
- **Locals:** inside MAIN, every pair use becomes a named local, parameter or return value:
  - the cloud texel result, its CL/CH coordinates and BX map index (`clouds_9d57` `207ead57`, read by `faces_draw` at `207ea838-207ea848`);
  - the face helpers' components and offset vector;
  - the column coordinates across G3D `+0x40` (`207ea2ec`);
  - the tile position words and step (`207e9c7b`, `207e9c89`);
  - the radio bearing across UTIL `+0x6c` and `+0x60`;
  - the DME dividends, through `fs98_div16`/`fs98_div32` with MAIN-10 kept.
- **Opcode callbacks:** the 15 G3D opcode `0x8c` targets' ecx/edx outputs are dropped. Retail's interpreter kills both with `popa` at `206e25f0` before the next opcode, and ours restores them too. `207e9d47`'s genuine **EDI input** becomes a named destination pointer through a retail-ABI adapter.
- **Linkage outputs that stay:** `+0x94`'s forwarded edx and `+0xc0`'s conditional ecx/edx keep their existing retail-ABI adapters. `+0x98` keeps its binding.
- **G3D `+0x44`:** the divide becomes `fs98_idiv32` (`include/fs98/divide.h:66`), as `hg2d_scale.h` uses. Nothing else in G3D changes; its register globals are 1.9g2.

## Boundaries & Constraints

**Always:**
- **Order and base:** 1.9f3 is integrated and committed first; its SHA is `baseline_commit`. 1.9f3 touches HG2D only; the shared docs (`deferred-work.md`, `open-differences.md`, `retail-bugs.md`, `tools.md`) merge at integration. Proof runs in this order: the revised harness on the baseline, the G3D checkpoint, then MAIN and the combined runs.
- **MAIN, the pair:** `ecx`, `edx`, `CX`, `DX`, `CL`, `CH`, `DL`, `DH`, `SET_(CX|DX|CL|CH|DL|DH)`, `main_ecx` and `main_edx` leave `src/main`. Lowercase locals `dx`, `dl`, `dh`, `cl` are unrelated and stay. The `spot_*` locals spelled `ecx` become `count`. `eax`/`ebx`/`esi`/`edi`/`ebp` change only where a converted value needs a companion (texel index, buffer pointer, row counters).
  - Converted to locals, parameters or returns: the cloud texel result, CL/CH coordinates and BX index (`clouds_9d57` `207ead57`, read by `faces_draw` `207ea838-207ea848`, saved over HG2D lock/unlock and around UTIL `+0x48` at `207eae18`/`207eae9c`); the face helpers; the column coordinates across G3D `+0x40` (`207ea2ec`, which changes only eax); the tile words (`207e9c7b`, `207e9c89`) for both `+0x1c` calls (`207e9cdd` and single-block `207e9d40`); the radio bearing across UTIL `+0x6c` (RNG in eax) and `+0x60`; the DME divides and both NAV needle `div16` sites (`main_radios.inc:627,715`) through `fs98_div16`/`fs98_div32`.
- **MAIN, the bridges:** `main_xcall0`-`3` stop injecting and capturing the pair; `main_xcall4` and the unused register helpers (`main.c:180-`) are deleted, as are `SERVICE`, `SAVE_ALL` and `RESTORE_ALL`. Each remaining call is typed with the callee's `ret N` arity and its live result is explicit: G3D `+0x24` (effects, and the no-texel eax high half), `+0x1c` (its residues are reloaded, restored or discarded by MAIN), `+0x40`; HG2D `+0xb4` (lock pointer in eax), `+0xb8` (memory); UTIL `+0x44`/`+0x48` (memory), `+0x60`, `+0x6c`. The ATC `+0x20` edi bridge (`main_call_edi1`) stays.
- **MAIN, the opcode callbacks** (15 targets, 53 operand cells, G3D opcode `0x8c`):
  - ecx/edx outputs are dropped: retail `206e37af` returns without reading them and `206e25f0` restores both with `popa`; ours restores them too.
  - The `NATIVE` wrapper (`main_natives.inc:34`) stays under `FS98_RETAIL_ABI` for the five other registers. Callbacks keep their eax high half (eax holds the target on entry; `207e9f34`, `207e9fb8` write only AX). `207e9d47`'s edi (writes at `edi+0xc94`, `edi+0xc9c`, MAIN-19) is the only register input that affects memory and becomes a named pointer to its body.
  - With the ABI off, the table holds typed entries: 14 `void (void)` and one `void (uint8_t *destination)`, with a typed table so each is called correctly.
- **MAIN, Linkage:** `+0x94` keeps its retail edx adapter (WEATHERM forwards edx at `208f1127`). `+0xc0`'s adapter keeps restoring incoming ecx/edx: retail preserves them on its guarded paths and can leave HG2D residues from `207e17ce`/`207e18b8` on drawing paths, which WINDOW (`209029fe`) overwrites or forwards to HG2D `+0xa0` with no confirmed consumer; this difference is recorded in `open-differences.md`. `+0x98` keeps its typed binding; WINDOW's forwarding is recorded. The keep rows stay and `check_keep_entries.py --prior <baseline table>` passes with 0 `thunk-in`.
- **MAIN, behaviour:** what MAIN computes, draws and stores is unchanged; MAIN-10, MAIN-15 and MAIN-19 stay kept.
- **G3D:** only `scale_to_screen`'s divide changes, to `fs98_idiv32(high, low, divisor, &remainder)` at the call site (`g3d.c:15141-15163`); the full shift stays in ecx.
- **Harness, MAIN (`tools/difftest/maindiff.c`):**
  - **Dispatch witness:** load retail G3D as `g3ddiff.c` does, reset its state, and enter `+0x1c` with a short `0x8c` program for each of the 15 targets followed by an observable opcode; run retail MAIN and ours through the same retail interpreter, checking each side's installed target address. Compare state, quad buffer, transcript and the post-dispatch registers. A control run changes only the callback-return ecx/edx and must give identical post-dispatch results. Per-side counters for each target and the control, equal and non-zero at N=20000.
  - **Direct fixtures stay:** the seven-register direct-return comparison stays for eax/ebx/esi/edi/ebp; ecx/edx there become diagnostic only.
  - **Edi and stack:** assert the ESP delta, both dword writes at `edi+0xc94`/`edi+0xc9c` with distinct seeds, and sentinels at the destination left alone, with edi set to GLOBAL and to an alternate buffer.
  - **Linkage probes:** seeded `+0x94` and `+0xc0` calls on guarded and drawing paths, and a named `+0x98` observation, on both trees.
  - The revised harness runs on the baseline first.
- **Harness, G3D (`tools/difftest/g3ddiff.c`):** the expanded 1.9f2 lane runs nine vectors on retail and ours with five expected retail repairs at `206e371e`, zero repairs on ours, equal eax/ecx/edx, stack balance, and any mismatch counted in the final `g3ddiff: ... N differ` line.
- **Breaks** (frozen copies, both trees; a break counts only with exit 1 and a positive final `N differ`, judged from the logs whatever a runner prints):
  - `tools/ofs main-breaks` families `natives` (98), `radios` (120), `clouds` (53) and `spot` (50) at N=2000: each anchor matches once; mutations whose target moved are re-expressed by effect (`mask-rnd` still discards the RNG return, `9d57-keep` still corrupts the draw's coordinates); a mutation whose old behaviour no longer exists is recorded as a named equivalence.
  - `tools/g3d_breaks.py`: `scale-shift`, plus a new candidate-only mutation of the minimum-numerator repair result, both caught with exit 1 (a timeout is a miss).
- **Docs:** `docs/modules/main.md` (register boundaries; fix the `0x8c` register-lifetime text at `:1233`), `docs/modules/g3d.md` (`+0x44`, and the same lifetime), `docs/open-differences.md` (`+0xc0`, the dropped callback outputs), `docs/tools.md` (counts), `deferred-work.md` (1.9g resolved).
- **Proof** (`~/openfs98-verify/p19g`; a reviewed `queue.sh`; each step under `flock ~/openfs98-verify/wine.lock` with a timeout and a log; light builds; a missing log or verdict fails):
  - **Identity:** same-root build identity with an artifact allowlist; retail oracle hashes equal across trees.
  - **G3D checkpoint:** `N=20000 tools/ofs g3ddiff-run` on both trees (~5 min each).
  - **MAIN difftests:** every one of the 44 `SUITE=` values in `docs/tools.md` at N=20000, both trees, 0 differ with equal per-suite scenario and coverage totals (~3.5 h per tree).
  - **Dialogs:** `tools/ofs main-dialogs` on both trees: 47 steps, identical normalized controls, 41 identical pictures (~30 min; rerun a FAIL once per `tools.md`).
  - **Breaks:** as above (~4 h per tree).
  - **Flights:** `tools/frames_many.sh -`, MAIN alone and all ours, 74 valid verdicts per mode and tree (`NONDETERMINISTIC`, `FEW FRAMES`, `NO-RUN` rerun once and recorded); the 1.9f2 all-ours Direct3D recipe (`p19f2/d3d-rerun.sh`, `HG2D_FRAMES_MODE=640x480x16`), eight flights, four 0-pixel captures each and the documented scene and draw counts.
  - **Registers:** `tools/reg_contracts.sh MAIN` on both trees, four flight logs present, findings and per-slot coverage compared.
  - **ABI-off probe:** all 53 cells and the affected Linkage entries resolve to typed C entries; typed calls balance the stack.
  - **Lints:** `check_arena.py`, `check_div_asm.py`, `check_retail_bugs.py` (in the worktree; it needs git), `check_data_image.py` for MAIN and G3D, and the keep lint.

**Never:**
- Change G3D beyond `+0x44`'s divide (its register globals are 1.9g2), or touch HG2D.
- Change what MAIN computes, or fix a kept retail bug.
- Weaken a comparison other than making the direct-return ecx/edx diagnostic, which the dispatch witness and its control replace.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-11-30, user):** 1.9g is MAIN's ecx/edx plus G3D's `+0x44` repair; G3D's register globals are deferred as 1.9g2.

**Decided (2026-12-02, user):** cross-tree totals may move by memory layout where code walks off into harness memory. G3D needs 0 differ and its directed lane on each tree, not equal totals (its scenario stream diverges from scenario 14967; retail and ours agree within each tree). MAIN `create` may differ only in its fault categories (6,174 vs 6,173: walk-offs 3,766/3,769, access violations 2,228/2,224); its summary, command coverage and other counts must match. The other 43 MAIN suites stay exactly equal. Evidence `~/openfs98-verify/p19g/run.5eFsg0`, trace `g3d-coverage.FzGYOo`.

**Decided (2026-12-03, user):** the dialog check requires 47 commands and identical normalized controls on both buttons and both trees, and at least 39 of 47 identical pictures, not 41. Over three runs each tree scored 39-41: the same six timing-driven pictures always move and a seventh (c1403, c1407 or c1104) sometimes moves by about 12 pixels, on the baseline too. The time-of-day combo box (id 6877) is normalized with the clock fields it follows. Evidence `~/openfs98-verify/p19g/run.xcDZzN`.

</frozen-after-approval>

## Code Map

- **MAIN globals and bridges:** `src/main/main.c:73-190` (globals at `:77-90`, `SERVICE` `:121`, `main_xcall*` `:141`, `main_call_edi1` `:169`), opcode table `main_natives.inc:770`.
- **Converted sites:** `main_clouds.inc:144` (`clouds_9d57`), `:414` (`+0x98`); `main_natives.inc:51` (face helpers), `:107`, `:210` (column, rows), `:274`, `:330` (`face_scale`, `faces_draw`), `:507`, `:529`, `:557`, `:639`, `:676` (tiles, `207e9d47`); `main_radios.inc:185`, `:508`, `:589`; `main_spot.inc:62`, `:237`.
- **Adapters kept:** `main.c:319-325` (`+0x94` body at `main_clouds.inc:561`, called from init at `main_frame.inc:437`; `+0xc0` at `main_eye.inc:22`); rows in `tools/keep_entries.txt:24`, macros in `include/fs98/keep.h:25`.
- **G3D:** `src/g3d/g3d.c:15141-15163` (`scale_to_screen`), `idiv32` at `:187`, the interpreter at `:710`, `native_thunk` at `:15233`. Reuse `include/fs98/divide.h:53,66`.
- **Harness:** `tools/difftest/maindiff.c:1313` (CHAIN probe), `:3152` (state digest), `:6481` (CLEAN thunks), `:6503` (`native_call`), `:6566` (natives' G3D/HG2D/UTIL stubs), `:6659` (native register seeds), `:6981` (radio UTIL stubs), `:8140` (counters), `:4222` (eye fixture); `tools/difftest/g3ddiff.c:3446-3460` (directed lane), `:4201` (its early exit); `tools/main_breaks.py:1153,1433,2445`, `tools/g3d_breaks.py:46,436-444`.
- **Baselines:** `docs/tools.md:212-311,340` (44 maindiff suites, ~3.5 h per tree; `main-breaks` natives 65 min, radios 75 min, clouds 50 min, spot 45 min; `main-dialogs` ~30 min; G3D ~5 min). `maindiff-run` with no `SUITE` runs only `records` (`cmake/targets.cmake:767`).
- **Not touched by 1.9f3:** every file above (the plan checked; shared docs merge at integration).

## Tasks & Acceptance

**Execution:**
- [ ] `tools/difftest/maindiff.c`, `g3ddiff.c`: the dispatch witness and control, the edi/stack assertions, the Linkage probes, the two-sided `+0x44` lane; run on the baseline first.
- [ ] `src/g3d/g3d.c`: `scale_to_screen` through `fs98_idiv32`.
- [ ] `src/main/main.c` and `src/main/*.inc`: the conversion, the typed bridges, the `207e9d47` pointer, the typed ABI-off table, the dead macros and helpers removed.
- [ ] `tools/main_breaks.py`, `tools/g3d_breaks.py`: anchors and the new mutation.
- [ ] Docs, as listed.
- [ ] `~/openfs98-verify/p19g/`: `queue.sh`, the adapter inventory, the proof.

**Acceptance Criteria:**
- **No pair left in MAIN:** given the converted tree, when `grep -rnwE 'ecx|edx|CX|DX|CL|CH|DL|DH|main_ecx|main_edx|SET_(CX|DX|CL|CH|DL|DH)' src/main` runs, then it prints only comments.
- **`+0x44` repair:** given the directed lane, when both G3Ds take `(INT32_MIN, 23, -1)`, then both return eax `0x7fffffff`, ecx `0x1f`, edx `0x7fffffff`, retail with one repair and ours with none; and the new repair mutation is caught on the candidate.
- **Dropped outputs are dead:** given the dispatch witness, when the control changes only callback-return ecx/edx, then post-dispatch results are identical on both trees, with all 15 targets counted.
- **Behaviour unchanged:** given both trees, when the difftests, dialogs, flights, breaks and `reg_contracts` finish, then each verdict equals the baseline's or has a recorded reason; a run with no valid verdict fails.

## Implementation Notes

## Spec Change Log

- **Fix round.** The G3D `+0x44` lane grows from seven to nine vectors and from four to five expected retail repairs. With `d42 = 24`, ECX is 32 and the effective shift is zero. The doubled negative depth `-74` divided by zero repairs to `0x80000001` / `0x7fffffff`. The doubled positive depth `0x80000000` divided by `-1` gives `INT32_MIN` / `0` without repair.

## Review Triage Log

- **Spec review (Codex, 2026-11-30, `p19g/spec-review.out`):** 11 findings, all folded in.
  - **High:** 1 (a concrete dispatch witness through retail G3D's interpreter, with a control), 2 (the callback ABI narrowed: the five-register wrapper stays under the ABI; eax high half kept; edi the only memory-affecting input; typed ABI-off table).
  - **Medium:** 3 (edi and stack assertions), 4 (the bridge ledger with arities and live results), 5 (`+0xc0`'s conditional residues recorded, Linkage path probes), 6 (two-sided lane, repairs counted, no early exit), 7 (catch rule judged from logs; mutations re-expressed by effect), 8 (every suite named; evidence that fails when missing), 9 (order, base, budget).
  - **Low:** 10 (grep AC fixed; dead helpers and NAV divides named), 11 (code map and MAIN-19).
- **Code review (Codex, 2026-12-02, `p19g/review-codex.md`):** three passes; no arithmetic defect in the changed C. One fix round (`p19g/fix-codex.md`) took every finding.
  - **Medium:** the `+0x94` texture probe's unlock stub returned the seeded EDX (made distinct, which exposed retail's dead EDX residue on the rebuild path; see Verification); the dispatch probe checked one cell per target (now all 53 against exact targets); the ECX control reads after retail's reload (limitation documented); dialog, flight and `mk-next` evidence (resolved by the fix-round run and the decisions above).
  - **Low:** the `+0x8d47` adapter's stack cleanup changed flags (now `lea`; three adapters whose retail paths keep flags save them); `g3d_breaks.py` accepted a missing summary as equivalent; two scale boundaries added; the ABI-off G3D thunk gap went to 1.9g2 in `deferred-work.md`; doc corrections.

## Verification

The dispatch control sees ECX after retail reloads it at `206e25fa`. The instruction trace at `206e25f0` (`popa`) is the evidence for ECX restoration.

The `+0x94` probe checks incoming EDX (`0x33333333`) on the guard and submit-only cases on both sides. The guard skips both texture calls, and the G3D `+0x24` stub preserves EDX for the submit-only case. On a successful rebuild, retail returns the HG2D unlock stub's EDX (`0x22220008`) from the call at `207e8bb5`. OpenFS98's adapter restores the incoming seed. The retail ImportTable audit found only WEATHERM calling the slot. It forwards EDX, which ATC restores from its stack and MAIN overwrites before using it. MAIN's direct init call also discards the residue at `207e1048`.

**Results (fix-round run `~/openfs98-verify/p19g/run.xcDZzN`, MAIN break verdicts from the pre-fix run `run.5eFsg0`):**
- G3D at N=20000: 0 differ on both trees, directed lane 9 vectors (retail 5 repairs, ours 0). All 44 MAIN suites at N=20000: 0 differ, paired totals equal except `create`'s layout-moved fault categories (decided 2026-12-02).
- Breaks: MAIN natives 94/98, radios 114/120, clouds 51/53, spot 47/50, the rest equivalent, identical by name on both trees. `mk-next` crashed under the break shim's 12-minute per-call cap on both trees; with 90 minutes it is caught on both (1292 of 2000 differ). G3D: `scale-shift` caught on both; `scale-min-repair` caught on the candidate.
- Dialogs: 47 commands, identical controls; baseline 40/40, candidate 40/41 after one retry (the first candidate run's time-of-day combo flaked).
- Flights: 74 valid verdicts per mode and tree. One-sided no-sound retries (MAIN-only EFIS6) matched in no-sound controls on both trees; STKITTS and ANTILLES controls matched. Direct3D: eight flights match on both trees. `reg_contracts` findings and per-slot coverage equal. ABI-off: 53 cells and Linkage `+0x94`, `+0x98`, `+0xc0` balance the stack.

**Commands:**
- `N=20000 tools/ofs g3ddiff-run` -- expected: 0 differ, the directed lane passing on both DLLs.
- `N=20000 SUITE=<each of the 44> tools/ofs maindiff-run` -- expected: 0 differ, totals equal to the baseline's.
- `tools/ofs main-dialogs` -- expected: 47 steps, identical controls, at least 39 identical pictures (decided 2026-12-03).
- `python3 tools/main_breaks.py <family>` and `python3 tools/g3d_breaks.py <case>` -- expected: verdicts equal by name.
