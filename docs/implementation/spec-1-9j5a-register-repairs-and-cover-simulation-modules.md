---
title: 'Story 1.9j5a: registers of fourteen simulation modules, and the default register check passes'
type: 'refactor'
created: '2026-12-23'
status: 'in-progress'
baseline_commit: 'main after 1.9j2 and 1.9j4 land (traced at 88c8b5e; main is 6a1351b, same sources for these modules)'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/open-differences.md', '{project-root}/OpenFS98/docs/tools.md', '{project-root}/OpenFS98/docs/retail-bugs.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** `tools/reg_contracts.sh` exits 1 today. Three registers are lost: ACONTAIN `+0x3c` edx, DYNAMIC `+0x18` ecx, REALITY `+0x1c` eax. MAIN `+0x74` and `+0xa4` are called in ours only. And 35 more entries of these modules lose a register on some path, which the check does not show.

**Approach:** Repair the 39 entries of ACONTAIN, ANALYSIS, ATC, DEMO, DYNAMIC, FACIL, LANDME, MULTIP, REALITY, SLEW, SOUND, WEATHERM and WINMSG that lose a register, and four of WEATHERM's that leave a wrong value and share the same routines. Put every entry of those thirteen and BOOSTER behind 1.9j4's call wrapper. Let MAIN call its own two functions directly. The other wrong values are Story 1.9j5c's, by name.

Trace: `/media/steve/Data/openfs98/p19j5/trace-j5.md` and `inventory-j5c.md`. 38 losses were reproduced on main's code; FACIL `+0x20` is a reading. No repair has been written or run, except the MAIN change, which ran as a sketch.

## Boundaries & Constraints

**Always:**
- **The rule, call by call:** ours leaves in ecx and edx, and in eax where the function returns nothing, what retail leaves wherever that value is definite.
- **Definite** (see Ask First 1) means one of: the caller's own value; a constant; an argument; a value in memory, or the result, when the entry returns; what the last import left. What an internal loop or sum happened to leave is not definite, unless our C has that value anyway.
- The C repeats no work and no store to get a register.
- **Leftovers of an import are captured from the call that made them,** and belong to that call. They are never written as constants.
- **1.9j4's wrapper is used as it is** (`for-j4.md`): every returned call compared, scenario by scenario; a lost record fails the run; the popped bytes checked against the CD.
- Captured values live on the adapter's stack, one set per call, as in 1.9j2's `fe.c` (`LEFT`, `LEAVE`, `STEP`). MULTIP and BOOSTER have a second thread.
- **The comparison first asks what the CD defines on the path taken,** from the arguments and memory read before the call, never from the registers. Only then does it compare. Paths without a definite value are counted and printed.
- Results, side effects and call order do not change.
- **ABI off:** no adapter, no `left` parameter; each slot holds the plain C function.
- **DYN-5 stays** a kept retail bug, and becomes exact in the retail build if Ask First 2 is approved. The text below is written for a yes.
- MAIN: only `main_situation.inc` changes, and two comments in `main.c`. ADVDRV goes on calling MAIN `+0x74` through Linkage, as retail does.
- Only the thirteen repaired DLLs, `MAIN.DLL` and, for DYN-5, `CHAIN.DLL` change. Other shipped files equal the baseline's after masking the PE timestamp, checksum and export timestamp.
- Break suites run from a frozen copy. Wine runs use a private prefix. A catch is exit 1 with the harness's own mismatch record, after the unbroken build passed in the same runner.

**Ask First:**
1. **What counts as "definite": is the wording above right?** *Recommendation: yes.* It leaves out only what a loop, a product or the C runtime happened to leave. To match those, our C would have to copy retail's instructions, not its behaviour. Each such exit is listed in `open-differences.md`.
2. **DYN-5: take back the exception of 2026-11-28, count down retail's real ecx, and let DYNAMIC's own test baselines change with it?** *Recommendation: yes.* The adapter this entry needs anyway can hand the counter in. The cost is about 3 more lines here, an adapter for CHAIN `+0x18` with its failure exits, and new expected numbers in `dynamicdiff`: the five named under "DYN-5, if approved", and no others. Nothing was found against it: all 18 recorded flights that register stay under the limit where it shows. Details below the tables.
3. **Repair MAIN `+0x74` and `+0xa4` here, though MAIN is 1.9j5b's?** *Recommendation: yes.* The default check cannot reach exit 0 without it, and it is two calls and a harness stub.
4. **Two runs?** *Recommendation: yes.* 1.9j5a1 brings the check to exit 0; 1.9j5a2 has the 25 harder entries. They touch different modules.
5. **A loss that only the wider wrapping shows?** *Recommendation: repair it here if an adapter is enough; otherwise a named slice before Story 1.9 closes.* The rule of 1.9j2 and 1.9j4.

**Never:**
- Edit a comparison, baseline, pin or expected value to make a run pass, or weaken a lint. The baselines named under DYN-5 are the one exception, and only with a yes to Ask First 2.
- Add an exception to `reg_contracts.py`.
- Touch MAIN's own register entries; they are 1.9j5b's.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-23, user):** approved with every Ask First recommendation above, DYN-5 included: the exception of 2026-11-28 is taken back. Also decided: Story 1.9j5c, in four slices, for the definite written values that still differ. Implementer: Opus 5.6, after 1.9j4 is in main.

</frozen-after-approval>

## Repairs

38 confirmed on main: the loss was reproduced in two runs with opposite seeds, at the same calls. `lost` = calls where retail kept the register and ours did not. **K** = a plain `FS98_KEEP_*` line. **E** = one `FS98_ENTRY` that also sets a register from an argument. **L** = the adapter with captured values. Slots in `-` rows are wrong values, not losses (`inventory-j5c.md`).

### Checkpoint 1

| slot | CD | lost | retail leaves | change |
| --- | --- | --- | --- | --- |
| ACONTAIN `18` | `206022b0` | edx 123 | no record: ecx 0, edx kept. Record without a model: ecx = record, edx kept. No title: ecx = record, edx 0. Else what WINMSG `+0x38` left | L, `acontain.c:763` |
| ACONTAIN `20` | `20601060` | edx 52 | null, already loaded or no name: both kept. Else ecx = the record's `+8`, edx = what the last host call left | L, `:523` |
| ACONTAIN `3c` | `20601f80` | edx 725 | both kept | K ECX_EDX, `:755` |
| ANALYSIS `1c 20 24 28` | `206311b9` `206311e2` `20631207` `2063122c` | eax 96 86 105 99; edx 66 62 72 68 | eax, edx kept. ecx kept if the index is 1000 or more, else what host `+0x21c` left | L, `analysis.c:269 276 283 290`; the copies at `:210`, `:216` |
| ANALYSIS `30` | `20631259` | eax 437 | all three kept | K ALL, `:303` |
| ATC `18 1c` | `2064176f` `2064173f` | eax 289, 164 | eax kept; ecx, edx as CHAIN `+0x18` left them | L, `atc.c:912`, `:921` |
| ATC `28` | `20641b41` | ecx, edx 179 | both kept | K ECX_EDX, `:417` |
| DYNAMIC `08` | `206a1027` | eax 1 | not started: all kept. Else ecx, edx as the last import left them; eax 0 if the table was freed, else that import's | L, `dynamic.c:260` |
| DYNAMIC `18` | `206a1188` | eax 1516, ecx 533 | GLOBAL `+0x268` set: all kept. No scenery centre: eax 0 if nothing was started, with ecx, edx kept; else as `08`. No time to run: ecx as on entry to the loop. Busy: `loop` at `206a12fb` counts ecx down once a slice. With no object array it starts from the caller's ecx, or on the frame that registers from what CHAIN `+0x18` left; with objects `206a15b2` leaves 0 first, so it ends at ffffffff | L in place of `FS98_KEEP_EDX`, `:339`, `:2632`; see DYN-5 |
| LANDME `18` | `207d1080` | eax 202 | all kept | K ALL, `landme.c:754` |
| REALITY `18` | `208b178a` | all 510 | all kept | K ALL, `reality.c:483` |
| REALITY `1c` | `208b18b0` | eax 256 | not a cockpit view: eax, ecx kept, edx = the view pointer. Else ecx = the table's end mark, sign-extended; eax, edx captured from the last line call really made | L, `:533` |
| SLEW `18` | `208c1020` | all 187 | all kept | K ALL, `slew.c:81` |
| WINMSG `24` | `20911640` | edx 287 | ecx = the list's end node. edx kept if the list is empty, else the argument | L, `winmsg.c:739` |
| CHAIN `18`, only with DYN-5 | `20661070` | - | the table under DYN-5 | L, `chain.c:158`; after 1.9j2 |
| MAIN `74 a4`, not register losses | `207f40fe` `207f3b5f` | -- | retail calls both directly | `main_situation.inc:88-89`, `:662`, `:698` |

### Checkpoint 2

| slot | CD | lost | retail leaves | change |
| --- | --- | --- | --- | --- |
| DEMO `1c` | `20692b78` | ecx 246 | past the newer key: both kept. Else ecx = the fraction; edx from the last product, which the C's `edx` holds | L, `demo.c:1598` |
| DEMO `20` | `20692da8` | ecx 102, edx 192 | kept until the first record is read; then by the record handler | L, `:1688` |
| DEMO `24` | `20693927` | ecx 337, edx 453 | edx kept. ecx and eax only as the event's handler changes them; eax = the event number if it is 20 or more | L, `:2565`, bridge `:2592` |
| DEMO `3c` | `2069453f` | ecx 94, edx 99 | positive, or before the first record: both kept. Past the ring: ecx kept, edx = high half of the product. Found: ecx = GLOBAL `+0x20` >> 8, edx = the last dword stored | L, `:2930` |
| MULTIP `28` | `20859680` | ecx 417 | edx = argument. Local player or empty list: ecx kept. Found: ecx = record + 0x100. Not found: ecx = the list | L, `multip.c:1371` |
| MULTIP `30` | `2085b560` | edx 987 | not connected: both kept. No players: edx 0, ecx kept. Else edx = the index left, ecx = record + 0xc | L, `:1404` |
| MULTIP `34` | `2085b5b0` | ecx 4 | no lookup: both kept. Else as `28` for the active id; player found: ecx = its `+0x28` | L, `:1418` |
| MULTIP `38` | `2085b5f0` | ecx 152 | the same lookup; after a range: ecx = the distance, edx = argument | L, `:1462` |
| SOUND `24` | `208d3810` | edx 107 | busy: ecx = the flag, edx kept. Unknown code: ecx = the marker word, edx = GLOBAL. Others by case, table `208d3afc` | L, `sound.c:2066` |
| SOUND `2c` | `208d1400` | eax 57 | group outside 1 to 5: all kept. Else as host `+0x308` left them | L, `:783` |
| SOUND `30` | `208d1450` | ecx, edx 58 | both kept | K ECX_EDX, `:795` |
| FACIL `20` | `206b5540` | ecx, edx: reading | offset 0 (`206b5569`): both kept, eax 0. The CD reads `[base + offset + 0x10]` before that test (`206b5555`), so the case needs a readable cache header. Else as host `+0x20c` or `+0x21c` left them | L, `facil.c:1756` |
| WEATHERM `18` | `208f1c41`, `208f1e08` | - | as `20`, by its own call of the same routine; ax = the first result | L with `20`, `weatherm.c:1063` |
| WEATHERM `20` | `208f1d70` | eax, ecx 48 | no wind: eax, ecx kept; edx: high half kept, dx = the **second** stored word, base + swing (`208f1e08`). Wind: ecx and the high halves of eax and edx as UTIL `+0x2c` left them, ax = twice the product's low word, dx = the second stored word | L, `weatherm.c:402` |
| WEATHERM `24` | `208f1fb3` | ecx 22 | three calls of UTIL `+0x6c` are possible: `208f1ffc` if GLOBAL `+0xf12` is set, `208f2190` if `+0xfc0`, `208f22a8` if `+0x10a8`. ecx, edx as the last one left them; kept **only if none ran**. eax: the table below | L in place of `FS98_KEEP_EDX`, `:1086`, `:1080` |
| WEATHERM `34` | `208f2aba` to `208f2aee` | - | ecx = the new cell, 0 if none; edx as `44` and `4c` leave it | L, `:1508` |
| WEATHERM `3c` | `208f2bd0` | - | edx by the last step of `50` and `58`: the area, a type constant or host `+0x214`'s | L, `:1569` |
| WEATHERM `40`, `48` | `208f2c30` `208f2c80` | edx 71, 26 | ecx = the cell argument; edx kept | E, `:1242`, `:1273` |
| WEATHERM `44` | `208f2c50` | ecx 59 | null cell: ecx, edx kept, eax 0. Null area: ecx kept, edx 0 (`208f2c58`), eax = the cell. Empty list: ecx 0, edx = the area, eax = the cell (`208f2c79`). Else ecx = the last node, edx = the area, eax 0 | L, `:1253` |
| WEATHERM `4c` | `208f2cb0` | - | ecx = its stack slot; edx = the area, or host `+0x20c`'s on failure | L, `:1339` |
| WEATHERM `50` | `208f2e60` | ecx 15, edx 31 | by type and list; after a free, what host `+0x214` left | L, `:1414` |
| WEATHERM `54` | `208f2fc0` | edx 11 | as `50` and `58`, by the last step taken | L, `:1470` |
| WEATHERM `58` | `208f3130` | edx 50 | null: ecx = the area argument (null), edx kept. By type, table `208f321c`: 1, 4, 5, 6: ecx = the area. 2: edx = the area. 3: neither. With a next record: ecx = the type | L, `:1287` |
| WEATHERM `5c` | `208f3190` | edx 18 | null: both kept. Types as `58`; an unknown one leaves ecx = the type. After the walk ecx = the last node, 0 if the list was empty | L, `:1314` |

Read down to every exit: all but DEMO `20` and `24`, SOUND `24` and WEATHERM `3c`, `4c` and `54`, whose inner routines must still be read, case by case.

**WEATHERM `+0x24`, eax,** which the function does not return:

| last step that ran | eax |
| --- | --- |
| no call | high 24 bits kept, al = `+0xf12` or-ed with `+0xf13` (`208f20d4`) |
| only the call at `208f1ffc` | high half as UTIL left it; ah = the high byte of its ax, at most `d000`; al as above |
| the call at `208f2190` or `208f22a8`, the later one | high half as UTIL left it; ah = the low byte of its ax, al 0 (`208f2196-219a`, `208f22ae-22b2`) |

### DYN-5, if approved

- **Difference today:** with no object array, on the one frame that registers with CHAIN, retail stops after K slices and ours runs them all. K is 15 in every recorded flight. Our clock then runs ahead by the time retail skips. On every other frame only the final ecx differs.
- **Change:** `dyn_frame` starts from the ecx it is given, and after the list-3 add from the ecx that call left. The two `ecx = 0` lines go.
- **CHAIN `+0x18`, every exit, for every list:**

| exit | eax | ecx | edx |
| --- | --- | --- | --- |
| added, `20661131` | 0 | the new count K | the callback |
| no memory for a new list, `206610bf` | -1 | as host `+0x20c` left it | as host `+0x20c` left it |
| no memory to grow, `20661108` | -1 | as host `+0x210` left it | as host `+0x210` left it |

  The first exit in the code, for a null list, cannot be reached: `206613b0` always gives an address. Directed cases in `chaindiff` for both failures and for an add that grows the list.
- **Ours leaves K + 1.** Without its repair an all-ours game would run 16 slices, not 15. 1.9j2, in the main checkout but not committed, leaves the entry alone and records it as not reproduced (`chain.c:155`, CHAIN-1); that record changes with it.
- **`dynamicdiff`'s baselines that may change, and no others:** the clamp goes (`:1670-1682`), so frames run longer and some end by the counter.
  1. `clamps 2736` in `docs/tools.md` goes, with its counter.
  2. The frame counters `934/199785/21502`. A registering frame that stops at K gets a counter of its own, which must not be zero.
  3. The count of repaired retail divides, 26879. The 12 addresses, and ours at 0, stay.
  4. The checksums and arena use of those of the ten directed scenarios that had a clamped frame. Each is named, with the clamp that explains it.
  5. The witness at K + 1 slices (`:1997-2060`): "must match" instead of "differs as documented".
  Scenario count, 0 differ, `list-3 adds asserted at K=15` and the breaks' verdicts stay. New values come from retail's side only, and are shown to the user with the old ones.
- **Directed cases, no object array:** the caller's ecx at 1, 2, 15 and 0 on a frame of three or more slices; a registering frame at K, K + 1 and with K below 15; the same with objects, where ecx must not matter. `one_frame`'s ecx stays an input when the entry is wrapped (`for-j4.md`, point 7).
- **Caller:** MAIN calls straight after CHAIN `+0x20`, and in today's build leaves ecx alone, as retail does (`207ed021-29`; ours `207ed6d2-dd`). That value is 0 or a heap pointer. A small positive number there would end any later frame early when there are no objects, so the acceptance looks at the value that really goes in.
- **ABI off** keeps the 0.

## Code Map

- **Model:** `src/fe/fe.c` and `src/chain/chain.c` of 1.9j2: `LEFT`, `LEFT_IN`, `LEFT_OUT`, `call0`, `call1`. Copy the few lines each module needs. Do not put them in `keep.h`, see "Shared files".
- **DEMO** already computes in statics named `eax`, `ecx`, `edx`. They hold what the CD leaves only if the caller's values are loaded on entry.
- **Linkage rows:** `facil.c`; `acontain.c:957-959`; `analysis.c:1256-1261`; `atc.c:943-946`; `demo.c:3522-3535`; `dynamic.c:2647`; `landme.c:920`; `multip.c:1535-1539`; `reality.c:1008-1009`; `slew.c:81`; `sound.c:2643`; `weatherm.c:1598-1603`; `winmsg.c:773`.
- **MAIN:** `/media/steve/Data/openfs98/p19j5/sketch-seam-main.diff` and `sketch-seam-maindiff.diff`. Out of `maindiff.c` go `seam_74`, `seam_a4`, `patch_call` and `seams`; in comes one seed for FE's season records per scenario.
- **BOOSTER pins:** `/media/steve/Data/openfs98/p19j5/bst/fixed.c`, and `-Wl,--image-base=0x200000 -Wl,--section-start=.fix=0x750000` in both `boosterdiff` recipes of `cmake/steps/difftests.cmake`.
- **Harnesses:** `tools/difftest/{acontain,analysis,atc,booster,demo,dynamic,facil,landme,multip,reality,slew,sound,weatherm,winmsg}diff.c`. `dynamicdiff` compares the table itself: its thunks go in at the call.

## Shared files

| file | how the two slices meet |
| --- | --- |
| `tools/keep_entries.txt` | rows are grouped by source file, so the hunks are apart. The second to land runs the lint again |
| `tools/difftest/regslots.h` | 1.9j4 leaves it complete (`for-j4.md`). If a run at full counts still needs a change, it lands first, by itself |
| `include/fs98/keep.h` | neither edits it |
| `tools/difftest/maindiff.c` | this slice removes the stubs and adds the seed; 1.9j5b adds the wrapper. Checkpoint 1 lands before 1.9j5b's MAIN part |
| `tools/main_breaks.py` | this slice retargets `season-call` and adds three rows; 1.9j5b2 adds its own after that |
| `cmake/steps/difftests.cmake` and the break targets | each slice adds its own recipes and runner; merge by hand |
| `src/chain/chain.c` | only with DYN-5, after 1.9j2 |
| `docs/open-differences.md`, `docs/tools.md`, `docs/retail-bugs.md`, `epics.md`, `deferred-work.md` | one block or row for each module; the second to land merges by hand |

## Mutation Manifest

| ids | harness |
| --- | --- |
| `draw-edx-null`, `draw-edx-title`, `select-edx`, `select-capture`, `kind-edx` | `acontaindiff` |
| `record-eax`, `position-edx`, `flag-eax`, `put-edx`, `record-ecx-capture`, `count-eax` | `analysisdiff` |
| `takeoff-eax`, `landing-eax`, `busy-ecx`, `busy-edx` | `atcdiff` |
| `teardown-idle-eax`, `teardown-edx`, `frame-paused-eax`, `frame-idle-ecx`, `frame-count`, `frame-entry-ecx`, `frame-list-ecx`, `frame-small-ecx` | `dynamicdiff` |
| `start-eax`; `damage-ecx`; `crack-eax`, `crack-edx-view`; `slew-edx`; `queued-empty-edx`, `queued-edx` | `landmediff`; `realitydiff`; `slewdiff`; `winmsgdiff` |
| `add-ecx` (CHAIN `+0x18` leaves K + 1), `add-nomem-ecx`, `add-nogrow-edx` | `chaindiff` |
| `offset-zero-edx`, with a readable header at the cache base | `facildiff-fe` |
| `day-zero`, `season-omitted`, `clock-omitted` (caught at N=200 in the sketch) | `maindiff situations` |
| `lerp-ecx`, `lerp-late-ecx`, `parse-edx`, `parse-early-ecx`, `event-edx`, `event-eax`, `position-ring-edx`, `position-ecx` | `demodiff` |
| `player-ecx`, `player-edx`, `status-edx`, `status-empty-edx`, `collision-ecx`, `range-ecx`, `range-edx` | `multipdiff` |
| `event-busy-edx`, `event-unknown-ecx`, `fader-eax`, `fader-get-ecx` | `sounddiff` |
| `wind-ecx`, `wind-dx`, `reset-ecx`, `next-edx`, `append-ecx`, `append-last`, `count-edx`, `free-edx`, `copy-edx`, `record-edx`, `record-type2`, `recappend-edx`, `wind-high`, `reset-edx`, `reset-eax-first`, `reset-eax-swap`, `append-null-area`, `append-empty-eax`, `convert-ax`, `cell-ecx`, `areacopy-edx`, `recnew-ecx` | `weathermdiff` |
| `fixture-moved`: one of the nine buffers 16 bytes on | `boosterdiff`, by its pins |
| `fixture-content`: one byte in one buffer changed on our side only | `boosterdiff`, by its transcript |

80 rows, 74 without DYN-5's six. MAIN's existing `season-call` is retargeted to `nav_season` and is not counted: it is the sketch's `season-args`. Each alters the one register or value it names. A row that must lose a register does it in a small asm shim, since the compiler might restore it.

## Tasks & Acceptance

**Checkpoint 1 (1.9j5a1):**
- [x] Wrap the tables in the eight harnesses of these modules. **Before any repair, this checkpoint pins its modules' part of two lists,** made on the unchanged DLLs at the full counts. The files are shared by all slices of 1.9j5: `tools/regs_lost.txt` (retail keeps the register, ours does not) and `tools/regs_values.txt` (retail leaves a definite value, ours another). Each row has module, slot, register and **the slice that owns it.**
  - A checkpoint may add rows for its own modules only, and removes rows it owns only. When it ends, it owns no row any more; every other row is as before, and still fails as listed.
  - A run fails if a slot differs without a row, or has a row and does not differ.
  - One more difference that the full counts show gets a row: a loss by Ask First 5, a value for 1.9j5c, and is reported by name.
  - 1.9j5c's slices retire their own rows. At the final gate both files hold no row.
- [x] **The import stubs leave the same values on both sides.** Today they leave what their compiler left, often the address of the side under test, and that hides or fakes a difference. After each import returns, its thunk puts seeded values into ecx and edx: the same pair on both sides for the same call, and a new pair for each call. The repeat complements them like the entry seeds. A stub that has a register result keeps it. With that, a slot that only passes on an import's registers matches, and one that does not is a D slot. The helper goes into `regslots.h` first, by itself, if 1.9j4 has not made one.
- [x] The 18 repairs. MAIN's two calls and the situations suite.
- [x] One new runner, `tools/module_regs_breaks.py`, for the rows above. MAIN's three go into `main_breaks.py`.
- [x] DYN-5 and CHAIN `+0x18`, if approved.

**Checkpoint 2 (1.9j5a2):**
- [ ] **First, before code: read to every exit** DEMO `+0x20`'s record handlers and `+0x24`'s event handlers (table `20697710`), SOUND `+0x24`'s cases (`208d3afc`), WEATHERM `3c 4c 54`. Their rows go into the tables above.
- [ ] Its own part of the two lists: ANALYSIS, BOOSTER, DEMO, FACIL, MULTIP, SOUND, WEATHERM and what checkpoint 1 did not wrap.
- [ ] **Verify the two slots that depend on the stubs,** DEMO `2c` and FACIL `28` (`inventory-j5c.md`). One that still differs gets a value row for 1.9j5c.
- [ ] The 25 repairs: 21 losses and WEATHERM `18 34 3c 4c`. BOOSTER and FACIL wrapped.
- [ ] BOOSTER's nine buffers fixed in place first. The harness checks at start each one's real address, size and alignment, and that none overlap. The nine pins hold before the wrapper goes in, and after. Its transcript and memory comparisons stay as they are.
- [ ] Directed calls for ANALYSIS `18`, SLEW `08`, DEMO `38`, and for each path of the tables that random scenarios miss.

**Both:**
- [ ] Docs: `open-differences.md` (every entry of the fourteen modules: called by the flights or compared by which harness; each path without a definite value), `modules/*.md`, `modules/main.md:290` on the seam, `retail-bugs.md` DYN-5, `tools.md`, `epics.md`.

**1.9j5c's slots in these modules, with their rows in `regs_values.txt`:** ACONTAIN `04 1c 30`; ANALYSIS `08 34 38 3c`; ATC `04 08`; BOOSTER `04 08 1c`; DEMO `04 18 28 30`; FACIL `08 24`; MULTIP `18 1c 20 24`; SOUND `18 20 28 38`; WEATHERM `04 28`; WINMSG `08 18 1c 20`. 32 slots.

**Acceptance Criteria:**
- **Register check:** after checkpoint 1 the default `tools/reg_contracts.sh` exits 0, with no BREAKS and no slot called on one side only. MAIN `+0x74` and `+0xa4` are called on neither.
- **Difftests:** the fourteen harnesses and `maindiff` `situations`, `quicksave`, `flights`, `start` keep the full counts of `docs/tools.md`, 0 differ, registers included but for the 32 slots above.
- **Coverage:** for each of the 120 slots, calls tried, returned and unwound balance and are equal on both sides. Each path of the tables has a non-zero count, or its row in `open-differences.md` says why not.
- **Pins:** `boosterdiff`'s nine vectors pass with the pins as they are now.
- **DYN-5:** in the register check's flights the ecx that really enters DYNAMIC `+0x18` is recorded, with our MAIN and CHAIN. It is 0 or above ffff on every call.
- **Breaks:** all 80 rows caught.
- **Flights:** all 74 match. One run may serve 1.9j5a and 1.9j5b together, after the second lands.
- **ABI off:** with an empty `retail_abi.h` the thirteen modules and MAIN compile, except SOUND's and FACIL's known `FS98_RETAIL_PTR` errors, and each slot holds the plain function.
- **Identity** under the masks, and **lints**: keep entries, arena, retail bugs, divides, break verdicts, break selectors, build wiring.

## Results of checkpoint 1, 1.9j5a1 (2026-12-27)

- **Difftests:** the nine harnesses at N=20000 (SLEW 2000) and `maindiff` `situations`, `quicksave`, `flights`, `start`: 0 differ, registers included. 24 rows for 1.9j5c are left in `regs_values.txt`. The final `analysisdiff` and `dynamicdiff` do not run on the DLLs from before the repairs, because the slot tables name functions only ours has; that comparison was made with earlier versions of the harnesses.
- **Breaks:** module registers 33 of 33, registers 47 of 47, FE and CHAIN 70 of 70, ANALYSIS 94 caught and 9 equivalent, REALITY 61 and 6, WINMSG 58 and 4 (2 crash, as documented), MAIN situations 66 and 6.
- **Register check:** passes, in two runs. In the first, run beside the flights and a build, a retail game hung at exit after its last pass in LANDME's and MAIN's `PARIS`, so these two had no verdict; both modules were run again alone on all four flights and exit 0. MAIN `+0x74` and `+0xa4` are called on neither side.
- **DYN-5:** the ecx entering DYNAMIC `+0x18`, with our MAIN and CHAIN, was 0 or above ffff on all 3600 calls of the four flights.
- **Flights:** 73 of 74 match. `KENNEDY` differs by the known effect of the test directory's name: in five directories the DLLs before and after this checkpoint gave identical logs (`docs/open-differences.md`). `main-dialogs` and `flights-play` pass.
- **Identity:** ten DLLs differ from main, all of them this checkpoint's, and they equal the tested ones. Lints pass.
- **Codex reviews:** three; no finding in the modules, all in the harnesses, break runners and docs, and fixed.

## Closing Story 1.9

This slice does not close it. **The final gate belongs to the last slice, 1.9j3, on the final tree:** all difftests, all 74 flights, the register check at 900 passes, and all lints, after the last change of Story 1.9 has landed, with no row left in the two register lists. 1.9j5c lands before that. The runs here do not replace it.

The written values of FE, CHAIN and WINDOW have not been sorted yet: 1.9j5c's first slice, c1, owns them. G3D's belong to 1.9g2ab2.

## Verification

Wine runs with a private `WINEPREFIX`; flights and the register check under the game lock.

| command | expected |
| --- | --- |
| `python3 -B tools/check_keep_entries.py` | exit 0 |
| `tools/ofs acontaindiff-run`, and the same for `analysisdiff atcdiff dynamicdiff landmediff realitydiff winmsgdiff demodiff multipdiff sounddiff weathermdiff facildiff-fe chaindiff`; `tools/ofs difftest-run` for SLEW | the counts of `docs/tools.md`, 0 differ |
| `tools/ofs boosterdiff-run` | 20000 scenarios, 0 differ; `directed: 9 vectors run of 9, 0 differ`; 37 repairs |
| `tools/ofs maindiff-run SUITE=situations` (then `quicksave`, `flights`, `start`) | 20000 scenarios, 0 differ. A lone hang on one side only: run that scenario again by itself, unloaded, and report it |
| `python3 -B tools/module_regs_breaks.py`; `tools/ofs main-breaks SUITE=situations` | 77 caught of 77; situations 72 rows, 66 caught and the 6 known equivalents (today 69, 63 and 6) |
| `tools/reg_contracts.sh` | exit 0 |
| the 74 flights (`tools/frames_many.sh`) | 74 match |

- **Size, estimated:** checkpoint 1 about 170 lines of source and 500 of tests; checkpoint 2 about 230 and 450. Checkpoint 2 is the uncertain one: whole event dispatchers and captured imports. The slowest reruns: `boosterdiff` 75 minutes, `sounddiff` 40, `acontaindiff` and `demodiff` 25.
- **Known limits.** The caller survey is a hint, not a proof: it looks at ecx and edx only, stops at the next call or return, and leaves out add-ons. With our own host, captured leftovers are our host's.
