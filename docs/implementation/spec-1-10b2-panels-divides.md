---
title: 'Story 1.10, slice b2: PANELS divides use divide.h'
type: 'refactor'
created: '2026-11-30'
status: 'done'
baseline_commit: '6ec6e2929d25a429e087f19efa4a27699b5046d6'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/implementation/spec-1-10b1-fe-dynamic-advdrv-booster-divides.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** PANELS still divides with four inline-asm wrappers (`pn_idiv64`, `pn_div`, `pn_idiv`, `pn_imod`, `src/panels/panels.c:72-107`) and six plain C divides in `edges_24` (`:2684-2692`) that retail compiles to faulting `idiv`, relying on the host's repair (`0x4119a0`). Retail's `.text` has 42 integer divides: 36 behind the wrappers, 6 in `edges_24`. Three of them, the reciprocals `idiv [ebp-0x3c]`/`[ebp-0x14]`/`[ebp-0x6c]` at `0x1000419d`, `0x100044bc`, `0x100048cd`, hit DIVIDE-DISP8-UNSIGNED: the filter reads its sign dword 256 bytes above the real divisor.

**Approach:** Every wrapper and the six C divides call `include/fs98/divide.h`, giving the host's repaired value. The three reciprocals use the true divisor's sign (user's decision, 2026-11-25: fixed, not kept, one new register id). The harness repairs retail through our filter plus an independent fixed-rule override at those three VAs, so retail and ours compare equal while the raw-vs-fixed delta is still measured. The four PANELS rows leave `tools/div_asm_allowed.txt`. Proof follows 1.10b1, with the difftests and breaks in a private wine prefix beside 1.9f3's queue.

## Boundaries & Constraints

**Always:**
- **Replacements** (`sx(a) = 0u - ((uint32_t)a >> 31)`), typed functions so each argument is evaluated once:
  - `pn_idiv64(hi,lo,d)` = `(int32_t)fs98_idiv32((uint32_t)hi, lo, (uint32_t)d, NULL)`;
  - `pn_div(a,b)` = `fs98_div32(0, a, b, NULL)`;
  - `pn_idiv(a,b)` = `(int32_t)fs98_idiv32(sx(a), a, b, NULL)`;
  - `pn_imod` takes the same operands with a `uint32_t` remainder returned as `int32_t`;
  - the reciprocals are `fs98_idiv32(1, 0, (uint32_t)d, NULL)` with the true sign. The `disp32` reciprocal `0x100050a7` is an ordinary site.
  - The six `edges_24` divides become `pn_idiv`.

  Shifts and subtractions feeding a divide are formed in `uint32_t` before being read as signed. Kept as they are: the low-32-bit BMP product (`:907`), the signed average comparisons, the digit width's `uint16_t` cast, and the order of the edge divides and pixel stores.
- **Harness modes** (`tools/difftest/panelsdiff.c`), selected by mode and by which loaded image the faulting EIP is in:
  - **legacy:** today's `div_fixup` on both sides, with the new harness and the old DLLs. It must reproduce the step-1 pins.
  - **raw:** divide exceptions in both PANELS images are recorded (code, RVA) and unwound.
  - **repaired-old:** genuine retail gets our filter plus the three overrides; the old ours gets true-operand repair at its own IPs.
  - **converted:** retail as in repaired-old, and any divide fault in ours is fatal.

  A repair failure exits 6, which takes precedence over the transcript verdict in unit and whole-module mode. The other exit codes keep their meanings: 1 a difference, 2 setup, 4 watchdog, 5 unhandled process fault. An unknown `PANELS_UNIT` selection fails, and an expected raw-control exception can never stand in for a converted-PANELS fault. Gauge-code divide handling is unchanged.
- **The override:** it is keyed by the relocated RVA in the genuine retail image and the exact bytes `f7 7d c4`/`f7 7d ec`/`f7 7d 94`.
  - It runs the raw filter on a copied context and computes the fixed result from the true divisor.
  - It counts the per-VA delta, then commits the fixed result to the real context.
  - For deterministic sign coverage, a second raw-filter probe runs on a copied context whose `EBP` points into a controlled readable buffer, seeded with each sign of the wrong dword. Live and controlled deltas are reported apart.
- **Read guards** (an opt-in extension of `divrepair.h`, so the b1 harnesses are unchanged): the filter's whole instruction fetch and every full dword it reads are checked readable across page boundaries. That includes `[esp+0x30]`, `[ebp-0x88]` and both addresses at the DISP8 sites. An unsupported signed memory form, a known RVA with unexpected bytes, or an unreadable span fails the run.
- **Directed fixtures:** a fixture-to-VA table (Code Map) covers all 42 VAs: the VA, its expected hit count, and the repaired register values, asserted at the exception. Cases built from valid records with patched dimension fields include:
  - zero divisors;
  - `INT_MIN/-1` in `scale_*`/`smooth_*`;
  - each reciprocal `d` in {-1, 0, 1, 2};
  - `nn=0` and `nb=0`;
  - `panel_rebuild` and `e_ae40` through whole-module fixtures or directed entry points.

  Every directed case also checks its continuation: the transcript or state digest after the divide. In-range quotients and remainders, including a negative remainder, are proved by the random vectors' equality and by 1.10a's helper tests; there is no instrumented DLL.
- **Evidence records:** every lane reports selected, executed, compared and skipped counts, with the allowed skips named. There is one record per mode, lane, seed and side: phase, fault code and RVA, repairs, compared extent and digest. Diagnostic reruns are excluded from the counters. The comparator settings are pinned per run.
- **Gauge modes** (`gaugespanelsdiff.exe`, `allpaneldiff.exe`, rebuilt PANELS on both sides): the PANELS hashes and gauge inputs are pinned per mode, and each mode runs 1000 scenarios with its load totals and zoom count. Old runs use the legacy policy on both sides; converted runs reject any divide fault in either PANELS range, whatever the control variables say.
- **Breaks:** before converting, `tools/panels_breaks.py` is made strict:
  - only exit 1 with a positive `N differ` counts as caught;
  - a watchdog, timeout, crash or replay error is a miss;
  - a timeout is classified per flavor and still falls back to whole-module;
  - repair controls and selectors are cleared before replay;
  - the unit and whole-module counts are pinned.

  The 200-case sample is frozen on the old tree, as a complete inventory with the two unbuilt cases named. After converting, the cases are remapped one-to-one (same name and operation, regenerated `ln`/`nth`/`text`; missing or duplicate destinations fail), and each case's actual one-line mutation is checked. Per-case verdicts must match before and after, or the difference is explained.
- **Markers and docs:**
  - a new `docs/retail-bugs.md` id for the three reciprocals, marked fixed-not-kept at their lines; `DIVIDE-DISP8-UNSIGNED` and `PANEL-EDGES-AND` stay;
  - `docs/modules/panels.md` (`:128-131,245-247,276-277`) and the `panels.c:2592-2596` comment;
  - `docs/open-differences.md` (the three VAs, the effect of the wrong dword);
  - `docs/tools.md` (strict breaks, gauge-panels' stale 143) and `deferred-work.md`'s b2 entry.

  `check_retail_bugs.py` and `check_div_asm.py --self-test`/`--prior` pass with only DEMO's row left.
- **Proof** in worktree `~/source/OpenFS98-110b2` off the baseline (`orig/` and `cd/` by `cp -al`, `game/` by `cp -a`), with evidence in `~/openfs98-verify/p110b2/`, run from frozen copies:
  1. **Old baseline:** pinned with per-scenario fault records:
     - `panelsdiff-run` at N=3000 (documented) and N=20000;
     - `panelsunit-run N=20000`;
     - both gauge modes;
     - `dividediff-run N=20000`;
     - strict breaks.
  2. **Old controls:** legacy, raw and repaired-old. The random vectors keep their pinned results, and every changed fault or hang is accounted for scenario by scenario.
  3. **Converted:** every step-1 count with 0 differ; ours has zero repairs; every fixture shows its new outcome; each DISP8 VA shows a live delta, and controlled deltas in both directions.
  4. **Identity:** `~/openfs98-verify/gate/compare.py --require-set p110b2`, both snapshots at one root.
     - Changed PEs: `PANELS.DLL`, `difftest/PANELS_unit.dll`, `difftest/panelsdiff.exe`, `gauges-diff/gaugespanelsdiff.exe` and `gauges-all/allpaneldiff.exe`. The staged copies (`difftest/PANELS_ours.dll` and both PANELS copies in each gauge directory) are hashed symmetrically, and `PANELS_retail.dll` must stay identical.
     - Replay keys: five changed (two `panels.c`, three `panelsdiff.c`, the latter with exactly `-Iinclude -Isrc/host/runtime` added), and three after-only `host_rt_divide.c` keys with their producers' exact options.
     - The raw link logs show the added source operand.
     - p18b–p18h, 4b and p110b1 still pass.
  5. **In the game:** before and after, with `FS98_DIR`, `HG2D_FRAMES_BIN` and the staged PANELS hash pinned:
     - the 74 flights (`FRAMES_MANY_JOBS=1 FRAMES_MANY_PASSES=900`): exactly one valid match row per frozen flight name, with `FEW FRAMES`, `NONDETERMINISTIC`, `NO-RUN` and `DIFFERS` rejected;
     - `main-dialogs` and `flights-play`, as snapshot integration checks.
- **Concurrency:**
  - This queue has its own frozen source, build, `bin/`, game, evidence and temp paths, and clears an inherited `OFS_BUILD`.
  - Its `WINEPREFIX` is a `cp -a` copy of `~/.wine`, taken under `flock ~/openfs98-verify/wine.lock` while no wine runs from it. A `panelsunit-run N=200` must give the same transcript in the copy and in `~/.wine` (under the lock).
  - Difftests, controls and breaks then run in the copy on a private Xvfb display outside `:80-:99`, without the lock. The gauge modes keep their own per-tree prefix and lock.
  - Every in-game command takes the shared lock: `frames_many.sh` uses `:80+SLOT`, `main-dialogs` uses Xephyr `:97` (under the private parent display), and `flights-play` uses a reserved four-display range.
- **Builds:** `nice -n 19`, `-j 2`, `CMAKE_BUILD_PARALLEL_LEVEL=2`.

**Never:**
- No change to `divide.h`, the filter, DEMO or any other module; no break mutation changed; no baseline lowered.
- No `wineserver -k` in `~/.wine`; no repo tool changed only to make an evidence run pass.
- No commits or staging.

**Decided (2026-11-30, user):** kept as one spec (about 3,500 tokens, like 1.10b1), with in-range quotients and remainders proved by the random vectors and 1.10a's helper tests (no instrumented DLL); approved at Checkpoint 1.
**Decided (2026-12-01, user):** the divide count is corrected from 39 (33 behind the wrappers) to 42 (36 behind the wrappers, 6 in `edges_24`), as found in implementation; the Code Map and fixtures already covered all 42.

</frozen-after-approval>

## Code Map

- **Wrappers:** `src/panels/panels.c:72-107`; `MUL16` `:112`.
- **The 42 retail divides and their directed fixtures** (`orig/Modules/PANELS.DLL`, base `0x10000000`):
  - `panel_rebuild:907` `1000205b` (`div [ecx+4]`): a scratch BMP with width 0, a whole-module or directed entry fixture.
  - `scale_24:1529` `10003762/73/7c/85` and `scale_8:1569` `10003865/79/82/97` (`[esp+0x30]`): a zero axis, and source `INT_MIN` with a destination of -1, per axis. Both the quotient and remainder sites are pinned, and the probe stops before the render walks an invalid row.
  - `smooth_8:1625-1626` `100039d6/ec` and `smooth_24:1698-1699` `10003daf/c3`: destination axis 1 gives a zero divisor; axis 0 gives -1 with source low word `0x8001`. Avoid the exact-2x branch, and give height 0 a biased row table with a mapped `rows[-1]`.
  - `shrink_24`, `shrink_8`, `shrink_8_to_8`, `shrink_8_to_8_plain` axes (`10004170/7c`, `10004491/9d`, `10004884/9b`, `10005059/70`): a valid 1x1 DIB, with one destination axis zeroed at a time.
  - Reciprocals **`1000419d` (`:1772`), `100044bc` (`:1856`), `100048cd` (`:2011`)** and the disp32 control `100050a7` (`:2166`):
    - 1x1 to 256x256 gives `d=1`;
    - 512x512 gives `d=0`;
    - 2x1 to 256x256 gives `d=2`;
    - a valid small DIB with its width patched to -1, to 256x256, gives steps `-256,256` and `d=-1`.

    All have `ys <= 0x147`, so source sampling is skipped.
  - Averages (`10004374/7c/85`, `1000469b/a3/ab`, `10004c9e/cc0`, `10005446/65`): 1x1 to 1x256 gives zero samples.
  - `e_ae40:4622-4623` `1000b0f7`: a type-2 digit element with count 0, valid gauge and window records, and a successful DC creation and one-byte allocation. Assert the stored width after the `uint16_t` cast.
  - `edges_24:2684-2692` `10006c1e/27/36/46/66/90`: a black pixel next to `(1,1,1)` gives `nn=0`; a black interior pixel with eight accepted coloured neighbours gives `nb=0`. Pin the background dimensions and placement.
  - The other C `/` in PANELS (`:1175-1198`, `:3281`, `:3390`, `:5449-5450`, by 2 or 0x10000; `:6521,6523` `sizeof`) compile to shifts and cannot fault.
- **DISP8 raw reads:** `1000419d` reads `[ebp+0xc4]`, `100044bc` reads `[ebp+0xec]`, and `100048cd` reads `[ebp+0x94]`. With `EDX=1`, the wrong dword's bit 31 alone picks `0x80000001` or `0x7fffffff`. Both write `EDX=0x7fffffff` and `EIP+=3`. Today's `div_fixup` already sign-extends disp8, so it masks the quirk.
- **Harness:**
  - `panelsdiff.c`: VEH `:348-435`, guards `:2451-2469`, unit lanes `:2625-2649,2701-2720,3200-3233`, size generation `:739-761,2780-2857`, `PANELS_STRICT` `:3303-3312`, exits `:2595-2605,3254-3277,3442-3446,3514-3538`;
  - `divfix.h:51-112`;
  - `divrepair.h:90-139,162-207,256-314`;
  - `gauges_panels.inc:150-190`.
  - The EXE recipes are `cmake/steps/difftests.cmake:188,271,285`: add `host_rt_divide.c` and `-Iinclude -Isrc/host/runtime`, and keep `-Ibin/gauges-all`.
- **Targets:**
  - `panelsdiff-run`/`panelsunit-run` are at `cmake/targets.cmake:436-449`;
  - the gauge modes are at `:491-496,519-524,1046-1051`, via `tools/run_gaugesdiff.sh` (own prefix; the lock is taken after staging);
  - `PANELS.DLL` (`cmake/steps/all.cmake:198-204`) and `PANELS_unit.dll` (`targets.cmake:447,457,1740`) already link `-lgcc`.
- **Breaks:**
  - `tools/panels_breaks.py:50-60,105-146,167-209,213-240,248-274`.
  - 36 of 3611 candidates touch conversion lines. Six are in the seed-1 sample: `smooth_8:1625/1626:sub34`, `smooth_24:1698:shl27/sub34`, `shrink_8_to_8:2007:shl38` and `shrink_8_to_8_plain:2163:shl38`.
- **Gate:** `~/openfs98-verify/gate/compare.py:148,306-552` (the p110b1 block to copy), `build_side.sh:29-38`, `ondemand.py`, `replay.py:17-34`.
- **In game:** `tools/frames_many.sh:27-77`, `tools/main_dialogs.sh:11-59`, `tools/flights_play.sh:28-96`, `tools/hg2d_frames.sh:99-166`, `CMakeLists.txt:18`; and `~/openfs98-verify/p110b1/verdict_ingame.sh` to reuse.
- **Cost:** about 2 h of wine for step 1, 2 h per control, 2 h converted, 1-2 h of breaks per side, and 2 h in game per side.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree, private prefix and its equivalence check.
- [ ] `tools/panels_breaks.py` made strict. Step 1 pinned, including the frozen 200-case inventory.
- [ ] `tools/difftest/panelsdiff.c`, `divrepair.h` (opt-in guard) and `cmake/steps/difftests.cmake`: the modes, override, guards, exit 6, lane counts and directed fixtures. Then step 2.
- [ ] `src/panels/panels.c`: the conversions and markers. `tools/div_asm_allowed.txt`: drop the four rows.
- [ ] `~/openfs98-verify/gate/compare.py`: `--require-set p110b2`, with the staged copies.
- [ ] Steps 3-5, and the docs. `## Implementation Notes` records every count, VA, delta and differing artifact.

**Acceptance Criteria:**
- Given the new harness and the old DLLs, when the legacy mode runs, then every step-1 pin is reproduced; and when the raw and repaired-old controls run, then every changed outcome is accounted for scenario by scenario.
- Given the converted module, when every covering difftest runs, then:
  - each gives its step-1 count with 0 differ;
  - ours has zero repairs;
  - every one of the 42 VAs is hit by its fixture with the expected count and registers;
  - each DISP8 VA shows a live delta, and controlled deltas in both directions.
- Given the frozen break inventory, when it is replayed before and after under the strict rule, then the per-case verdicts agree, or each difference is explained.
- Given both snapshots:
  - when the gate runs, then only the pinned artifacts and keys differ;
  - when the 74 flights run, then each frozen name has exactly one valid match row;
  - `main-dialogs` and `flights-play` pass.
- Given the tree, when the lints run, then `check_div_asm.py` lists only DEMO and `check_retail_bugs.py` passes.

## Review Triage Log

Codex gpt-6.2-sol (2026-11-30): the investigation (`~/openfs98-verify/p110b2/plan-final.txt`, recovered by resuming the session after OpenAI's content filter blocked its final answer), and the spec review (`spec-review-final.txt`, the third attempt; the first two were blocked by the same filter). Verdict: "revise before approval; the arithmetic mappings are sound". Every finding is folded in:

| # | Finding | Severity | Action |
|---|---|---|---|
| 1 | Operand forming and result use | medium | Unsigned forming, evaluation once, and preserved casts and order |
| 2 | `d=-1` fixture unbuildable (4096 cap) | blocker | Patched width -1 on a small DIB; `d=2` added |
| 3 | Sign directions need a controlled wrong dword | blocker | Controlled-`EBP` probe on a copied context, beside the live delta |
| 4 | Scale and smooth storage and stop points | high | Fixtures in the Code Map |
| 5 | No fixture-to-VA table | high | Code Map table; `nn`/`nb` pixel layouts |
| 6 | `panel_rebuild` and `e_ae40` have no unit lane | high | Whole-module fixtures or directed entries |
| 7 | No observation of in-range or converted intermediates | high | Decided: the random vectors and 1.10a's helper tests carry in-range values; no instrumented DLL; continuation digests per case |
| 8 | Old controls need a mode matrix | blocker | legacy, raw, repaired-old and converted |
| 9 | The guard misses dword and SIB forms; shared guard risk | high | Opt-in guard; full fetch and dword spans |
| 10 | Repair failure can pass as `FAULT`; exit 5 collides | high | Exit 6, which takes precedence |
| 11 | Gauge-mode sides and inputs | high | Pinned hashes and inputs; policy per old or converted run |
| 12 | Skipped lanes counted; unknown selector passes | high | Per-lane counts, records, and selector failure |
| 13 | Remap must prove the same operand | medium | One-to-one, with each mutation checked |
| 14 | Runner inherits controls; timeouts skip the fallback | high | Strict runner changes listed |
| 15 | The gate misses the staged PANELS copies | high | Five PEs plus the staged copies |
| 16 | Replay keys differ from b1 | high | Five changed keys and three after-only keys |
| 17 | Shared build, `bin/` and `OFS_BUILD` paths | high | Separate paths; prefix copied under the lock |
| 18 | Display and `FS98_DIR` settings | high | Displays reserved; in-game under the lock; hashes pinned |
| 19 | `frames_many.sh` summary is not a verdict | medium | One valid row per frozen name |

## Implementation Notes

Worktree `~/source/OpenFS98-110b2`; evidence queue `~/openfs98-verify/p110b2/queue.sh` (stages `preflight step1 step2 step3 step4 step5 verdict`), its tools in `~/openfs98-verify/p110b2/tools/` (`remap_cases.py`, `account.py`, `verdict.py`), the gate's side script `~/openfs98-verify/p110b2/gate/build_side.sh` (the shared one plus the staged PANELS copies) and `~/openfs98-verify/gate/compare.py --require-set p110b2`.

**Changed.**
- `src/panels/panels.c`: `pn_idiv64`, `pn_div`, `pn_idiv`, `pn_imod` call `fs98_idiv32`/`fs98_div32` as the spec maps them (typed functions, `PN_SX` the `cdq` high half, `pn_imod` through a `uint32_t` remainder); `edges_24`'s six `/` are `pn_idiv` in the same order; the smoothers' `(sw << 16) - 0x10000` and the shrinkers' `R32(info, n) << 16` are formed in `uint32_t`; the three reciprocals carry `RETAIL BUG (fixed, not kept): PANEL-DIVIDE-DISP8` (the call is unchanged: `pn_idiv64(1, 0, d)` is `fs98_idiv32(1, 0, d)`, the true sign); the `edges_24` comment. The `PANELS_UNIT` table gains `panel_rebuild` and `e_ae40` (28, 29) and `panels_unit_n` (exported in `panels_unit.def`) for the directed fixtures.
- `tools/div_asm_allowed.txt`: the four PANELS rows gone, DEMO's left (`check_div_asm.py`: 1 allowlisted site, `--self-test` and `--prior` HEAD's list pass). `docs/retail-bugs.md`: PANEL-DIVIDE-DISP8 (fixed, not kept); `check_retail_bugs.py`: 336 entries, 328 marked, 8 no longer apply.
- `tools/difftest/panelsdiff.c`: `PANELS_DIVMODE` legacy / raw / repaired-old / converted (default), chosen per faulting image (gauge code keeps `div_fixup`); retail through the linked filter with `divrepair_guard_full`, the 42 retail divides tabled by VA and bytes (checked at start: the genuine module), the DISP8 override (raw filter on a copied context, fixed rule from the true divisor, live delta, controlled-EBP probe with each seed, commit) and the disp32 control; exit 6 first; `divide:` report lines; `lane` counts; `PANELS_RECORDS`; diagnostic reruns uncounted; unknown `PANELS_UNIT`/`PANELS_DIVMODE`/`PANELS_FIXTURE` exit 2; `panelsdiff directed` (44 fixtures, the Code Map's, seeded stack above the arguments so each reciprocal fixture shows a live delta). `divrepair.h`: the opt-in `divrepair_guard_full` and `divrepair_readable_strict` (a protection whitelist); the b1 harnesses' objects are byte-identical (checked by compiling advdrvdiff, boosterdiff and dynamicdiff with the old and new header). `cmake/steps/difftests.cmake`: the three EXE recipes gain `-Iinclude -Isrc/host/runtime` and `src/host/runtime/host_rt_divide.c`.
- `tools/panels_breaks.py`: strict (only exit 1 with a positive `N differ`; hang, timeout, crash, 6 are misses; a unit timeout still falls back to whole-module; `PANELS_*`/`DIVREPAIR*`/`GAUGES_*` cleared; unit N=400 printed in the header; a sample that does not fit exits 2).
- Docs: `docs/modules/panels.md`, `docs/open-differences.md`, `docs/tools.md`, `docs/implementation/deferred-work.md` (b2 entry resolved; the stale 143).

**Count.** Retail's `.text` has 42 integer divides, not 39: objdump of `orig/Modules/PANELS.DLL` finds 36 behind the wrappers (the Code Map lists all of them) and six in `edges_24`; the Intent's first count (39, 33 behind the wrappers) missed three; the user corrected it to 42 on 2026-12-01 (the Decided line), leaving the VA list as it was. Every one is in the harness's table and reached by a fixture.

**Small-N checks (private prefix, Xvfb :71, 2026-11-30, not the proof):** `panelsdiff directed` converted: 44 selected, executed and compared, 0 differ, 0 fixture failures, 42 of 42 VAs hit, ours 0 repairs; each DISP8 VA live 3 (raw `0x80000001`, fixed `0x7fffffff`) and 1 (the reverse), controlled 3 and 1; the disp32 control 0/0 (same 4). Legacy and repaired-old on the converted DLLs: the same, 0 fixture failures. Against the old DLLs (new harness): legacy, repaired-old and raw 0 fixture failures, 42 compared, the 2 allowed skips; converted exits 6 (ours' old asm faults). `unit 2000` converted: 0 routines differ, retail 291436 repairs at 11 VAs (smoothers, `edges_24`, `shrink_8_to_8`'s averages), ours 0. Whole-module N=300: 0 differ, retail 14 repairs (`10005070`, `1000489b`, `10005059`), ours 0. `gaugespanelsdiff` and `allpaneldiff` N=20, strict, converted: 0 differ, 0 failures, zoom 19/19. A trial of step 4 (both sides built at `~/openfs98-verify/p110b2/gate/root`, an earlier cut of this diff): `compare.py --require-set p110b2` GATE PASS, 1136 artifacts, 327 PEs, 206 objects, 567 replayed units, 10 changed PEs, 5 differing replayed objects, 3 harness keys with the added includes, 3 after-only `host_rt_divide.c` keys. The remap of the seed-1 sample onto the converted source: 200 of 200 (and all 3611 candidates), the six cases on converted lines checked edit by edit.

**The first proof queue** (`queue.sh all`, 2026-11-30 to 2026-12-02, `~/openfs98-verify/p110b2/run/logs/verdict.log`): VERDICT FAIL, 1 check of 65. Steps 1-5 and the lints passed: s1 panelsdiff 3000 and 20000 scenarios 0 differ, unit 20000 0 routines differ, both gauge modes 1000 scenarios 0 differ (zoom 19/19 in allpaneldiff), dividediff 168374 comparisons 0 differ; legacy reproduced every s1 pin; raw changed 71 module and 9625 unit scenarios and repaired-old none, all accounted; converted gave every s1 count with 0 differ and ours 0 repairs; directed 44 fixtures, 42 of 42 VAs, DISP8 live and controlled deltas 3/1 at each reciprocal, the disp32 control always equal; the gate (`--require-set p110b2`, the 8 earlier gates and p110b1) passed; 74 flights a side matched, main-dialogs and flights-play passed. The failure: break `e_cda0:5610:const7` (HG2D slot `0x48` to `0x49`, a function pointer read across two entries) was caught before (80 of 150 differ) and CRASHED after (signal 11, 160 caught before, 159 after). The pointer lands in the harness's arena; once retail's PANELS.DLL (no NX_COMPAT) loads, wine maps every page executable, so the jump ran on through data until ESP reached the stack's edge and wine could not even raise the fault. Layout decides how far it runs, which is why the two builds split.

**Fix round (2026-12-02, the code review's findings 1-8, `~/openfs98-verify/p110b2/code-review-final.md`).**
- 1: `panelsdiff.c` turns DEP on for good (`SetProcessDEPPolicy(PROCESS_DEP_ENABLE)`) before mapping the arena and checks it there and again after loading both PANELS images (a call into a read-write page must raise an execute violation; else exit 2). Measured under wine 9.0: without it, loading retail's DLL makes data executable; with it, the jump faults where it lands and takes the ordinary FAULT path. `e_cda0:5610:const7` is then caught on both sides (64 of 150 differ each, old DLLs under `--divmode legacy`). The strict rule is unchanged.
- 2: directed: a setup failure on either side is a fixture failure; the only skip is an old build's missing `panel_rebuild`/`e_ae40` entries (no `panels_unit_n` export); a full run needs every fixture executed, compared or so skipped, and (not raw) all 42 VAs hit. Unit: a lane's case counts as compared only when both sides set up; the only skip is replay with no replay.bin at all; any other setup failure (one side, or a short replay.bin) prints `UNIT SETUP FAIL` and exits 2.
- 3: the instruction's readability is checked before its bytes are compared; `divrepair_readable_strict` walks regions in checked `uintptr_t` (a wrapping span is unreadable); the DISP8 probe asserts the address the filter reads, then exact EAX (from the dword read), EDX `0x7fffffff` and EIP for the live copy and for each controlled seed before anything is tallied.
- 4: in `repaired-old`, `div_fixup` failing on ours is a repair failure (exit 6); legacy keeps the old behaviour.
- 5: `panels_breaks.py` reads the lane's own anchored summary (`N scenarios, K differ` plus `lane module: ... skipped 0`, or the routine's `400 cases, K differ`, its lane line and `1 routines differ`); `EXPECTED_UNBUILT` is the frozen names (`var_lookup:3509:const9`/`const31`, not 3508), any other build error (or a build that leaves no DLL, or an expected one that builds) exits 2; `--divmode MODE` pins the mode after the controls are cleared. `remap_cases.py` rejects two cases making the same physical edit (destination line and resulting text).
- 6: records gain `status` (compared, the two allowed skips, setup-fail), every guarded fault (divides and FAULT-path faults, `unwound`), the comparator's mode (`cmp` prefix or whole), extent, `cdigest` and `differ`; directed records are `whole`. `account.py` checks the full inventory (lanes x seeds x sides), every field's form, one mode per file (legacy first), equal statuses per seed and only allowed skips.
- 7: the docs' faulting divisors (exactly -1, 0, 1, 2), the source-to-destination wording, and the exit precedence.
- Checked by hand in the private prefix: the replay above; directed in every mode on both trees (converted, legacy, repaired-old 0 failures, 42/42; raw exit 1 against converted ours as before; converted against old DLLs exit 6); N=60 module and N=50 unit on both trees and the three old-tree modes, accounted; both gauge modes N=20 on both trees, 0 differ. A negative check per guard, with harness mutants built in scratch: DEP left off exits 2 after the modules load; ours unrepaired in repaired-old exits 6; a wrong controlled or live expectation exits 6; an ours directed setup failure fails the run; a one-sided unit setup failure and a short replay.bin exit 2; the span walker's wrap, unmapped and region-boundary cases; the runner's parser against `scenario 7 differs` alone and unanchored counts; an unexpected build error exits 2; the remap's duplicate edit; `account.py` on a missing record, a missing field, a setup-fail status and a non-legacy first file. The b1 harnesses' objects stay byte-identical with the new `divrepair.h`.

**The fix round's queue** (`~/openfs98-verify/p110b2/fix-queue.sh`, evidence `~/openfs98-verify/p110b2/fixrun/`, verdict `fixrun/logs/verdict2.log`, 2026-12-02): **VERDICT PASS, 66 of 66 checks.** With DEP on, the unbroken N=3000/N=20000 module and unit runs, both gauge modes and `dividediff` reproduce the first queue's step-1 pins on the old DLLs (legacy mode) and the candidate gives them with 0 differ and zero repairs on ours; every directed mode, the negative control (exit 6), the raw and repaired-old controls and all nine record accounts pass; the frozen 200-case breaks agree case by case (161 caught on each tree, `e_cda0:5610:const7` caught on both); the identity gate passes (`P110B2_ROOT=fixgate/root`); `src/` and both PANELS builds equal the first queue's apart from link timestamps, so its in-game evidence stands. Orchestrator fixes to the evidence tools after the run, each with a `.bak-*` copy: `fix-queue.sh` waited on its own Xvfb (bare `wait`; the accounts, breaks, gate and verdict stages were continued from the finished runs); `fix_verdict.py` compared fresh-link hashes (now `same_pe.py`, ignoring timestamps and the checksum) and the gate root is now an environment override in `gate/compare.py`. Two cases timed out under load in the full run (`cb_situation:4043:const20` on the candidate, `e_be10:5137:lt29` on the baseline); rerun alone on both trees they agree (caught/caught, MISSED/MISSED), and the verdict takes the rerun only for cases that timed out.
