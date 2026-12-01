---
title: 'Story 1.9, slice g: MAIN''s ecx/edx become explicit, and G3D''s +0x44 takes the host repair'
type: 'refactor'
created: '2026-11-30'
status: 'ready-for-dev'
baseline_commit: ''
route: 'dispatch'
review_loop_iteration: 0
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
- **Harness, G3D (`tools/difftest/g3ddiff.c`):** the 1.9f2 lane runs its seven vectors on retail and ours: retail with four repairs at `206e371e`, ours with zero, equal eax/ecx/edx, stack balance, and a mismatch counted in the final `g3ddiff: ... N differ` line rather than an early exit.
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

## Review Triage Log

- **Spec review (Codex, 2026-11-30, `p19g/spec-review.out`):** 11 findings, all folded in.
  - **High:** 1 (a concrete dispatch witness through retail G3D's interpreter, with a control), 2 (the callback ABI narrowed: the five-register wrapper stays under the ABI; eax high half kept; edi the only memory-affecting input; typed ABI-off table).
  - **Medium:** 3 (edi and stack assertions), 4 (the bridge ledger with arities and live results), 5 (`+0xc0`'s conditional residues recorded, Linkage path probes), 6 (two-sided lane, repairs counted, no early exit), 7 (catch rule judged from logs; mutations re-expressed by effect), 8 (every suite named; evidence that fails when missing), 9 (order, base, budget).
  - **Low:** 10 (grep AC fixed; dead helpers and NAV divides named), 11 (code map and MAIN-19).

## Verification

**Commands:**
- `N=20000 tools/ofs g3ddiff-run` -- expected: 0 differ, the directed lane passing on both DLLs.
- `N=20000 SUITE=<each of the 44> tools/ofs maindiff-run` -- expected: 0 differ, totals equal to the baseline's.
- `tools/ofs main-dialogs` -- expected: 47 steps, identical controls, 41 identical pictures.
- `python3 tools/main_breaks.py <family>` and `python3 tools/g3d_breaks.py <case>` -- expected: verdicts equal by name.
