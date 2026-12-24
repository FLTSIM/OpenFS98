---
title: 'Story 1.9j2: FE, CHAIN and WINDOW leave retail''s registers, so the register check passes'
type: 'refactor'
created: '2026-12-22'
status: 'done'
baseline_commit: 'main after 1.9h2b2 and 1.9j1 land (traced at 2744ad472481b87e1ac08f148b1426b04aedab99)'
route: 'dispatch'
review_loop_iteration: 2
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/open-differences.md', '{project-root}/OpenFS98/docs/modules/chain.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** Story 1.9 cannot close until `tools/reg_contracts.sh` passes. It fails on nine slots: seven in FE, CHAIN `+0x1c` and WINDOW `+0x20`. No caller was found that reads a wrong register, so no visible bug is known.

In five of the nine, retail writes the register and it only happened to equal its old value. Merely keeping it would pass the check and still be wrong.

**Approach:** Give each slot an adapter under `FS98_RETAIL_ABI` that leaves what the CD's code leaves. Make the four existing difftests compare eax, ecx, edx and carry there. Make the check fail if one of the nine was never called.

Trace: `/media/steve/Data/openfs98/p19j2/trace.md`. The source change there compiles with the ABI on and off and passes three lints. It has not run.

## Boundaries & Constraints

**Always:**
- **Exits equal the CD's:**

| slot | CD | ecx | edx | carry |
| --- | --- | --- | --- | --- |
| FE `+0x28` | `206c40dd` | 0 | 0; argument 3 if no areas | 0 |
| FE `+0x2c` | `206c48cb` | 0 | 0; argument 2 if no areas | 0 |
| FE `+0x40` | `206c5b24` | table below | table below | 0 |
| FE `+0x54` | `206c3238` | kept | argument 1 | borrow of longitude dword minus half-width |
| FE `+0x60` | `206c30eb` | latitude's magnitude << 7 | kept | 0 |
| FE `+0x68` | `206c31e9` | high half kept, cx = 0x10 - argument 2 | kept | last bit shifted out |
| FE `+0x6c` | `206c320a` | high half kept, cx = 0x10 - argument 2 | kept | 0 |
| CHAIN `+0x1c` | `20661140` | below | below | 1 if it returns 0, else 0 |
| WINDOW `+0x20` | `209063c0` | high half kept, cx = high word of `[+0xcea] * [+0xcee]` | the dword stored at GLOBAL `+0xd14` | bit 0 of ax |

- "No areas": the count at `.data+0x2d9` is 0 on return.
- **eax:** FE `+0x6c` returns the band shifted into the high half. WINDOW `+0x20` keeps the high half, and ax is the low word of the last difference.
- **CHAIN `+0x1c`:** not found, or removed during a dispatch: ecx = the callback, edx kept. Last entry removed: ecx = its index + 1, edx kept. Entries after it: both as host `+0x21c` left them.
- **FE `+0x40`, what is compared:**

| path | ecx | edx | compared |
| --- | --- | --- | --- |
| state 0x63, kind not 0 | kept | kept | yes |
| no more files, no rebuild in `begin` | last of: caller's, close leftover, area test | 0 if the last `next_file` multiplies (`206c32c9`); else as it was: caller's, or close leftover | yes |
| no more files, kind 0, after `begin` reloaded boosters or rebuilt areas | with a file in an area, the area test; else what the rebuild's last service (FACIL `+0x2c`) left | with areas, 0; with none, that service's | yes. Boosters alone never show: the area walk or the rebuild comes after them |
| block too big or fits, file open | close leftover | close leftover | yes |
| kind not 0, state 2 or 3, no file open | unknown | unknown | no; counted. Retail's host ends the game here; only the harness gets this far |

- `next_file` skips the multiplication when the area index is at or past the area count (`206c32be`), whether or not areas exist.
- The one excluded path (no file open) is recorded in `docs/modules/fe.md` and `docs/open-differences.md`. Its result and output bytes are still compared.
- **Decided (2026-12-23, user):** the registers of `+0x40` after a rebuild are compared with the CD.
- **Leftovers are captured from the call,** never computed or written as constants.
- **The captured pair lives on the adapter's stack,** one per call, in FE and in CHAIN. BOOSTER's thread also calls FE. Only `+0x40`'s own closes capture.
- Results, side effects, call order and the FE-40-CONVENTION rotation do not change.
- **ABI off, the Linkage tables hold:** `fe_ils`, `fe_beacon`, `fe_search`, `fe_lat_band`, `fe_lon_band`, `fe_band_lon`, `chain_remove` and `cofactors` themselves, and FE `+0x40` still `dynamic_entry`, which adds the fifth argument. The register model, its parameter and its storage do not exist in FE or CHAIN.
- **The keep-entry lint is not changed.** WINDOW, CHAIN and FE `+0x40` use dedicated adapters. FE's other six are `FS98_ENTRY` rows.
- **Only `FE.DLL`, `CHAIN.DLL` and `WINDOW.DLL` change.** Other shipped files equal the baseline's after masking the PE timestamp, checksum and export timestamp.
- Break suites run from a frozen copy. Wine runs use a private prefix. A catch is exit 1 with the harness's own mismatch record.

**Ask First:**
1. **Match the real values, not just the check?** *Recommendation: yes.* Plain wrappers would be wrong in five slots.
2. **Lift 1.9h2b2's "never" rule for CHAIN remove?** *Recommendation: yes, for remove only, after 1.9h2b2 lands.* Keeping edx alone passes but is wrong when later entries move down.
3. **Model FE `+0x40`, or record it?** It costs about 45 lines, not 15, and leaves two paths excluded. *Recommendation: still model it.* Recording it needs an exception in `reg_contracts.py`, for good.
4. **Run the register check for 900 passes instead of 300?** `views` opens windows only after pass 330. *Recommendation: yes.* It adds six WINDOW slots, and may show new BREAKS.
5. **Who owns a new BREAK from the longer run?** *Recommendation: 1.9j2 fixes it if it is in FE, CHAIN or WINDOW and needs only a register adapter. Any other gets a named slice in `deferred-work.md` and `epics.md` before j2 closes.*
6. **Split the ten modules the check cannot see into 1.9j4?** *Recommendation: yes.* See "Later slice and closing Story 1.9".
7. **Cover the other uncalled FE, CHAIN and WINDOW entries in the difftests?** *Recommendation: yes, by the check's own rule:* where retail always kept a register, ours must too. A loss follows question 5.

**Never:**
- Edit a comparison, baseline or expected value to make a run pass, or weaken a lint.
- Add an exception to `reg_contracts.py`, unless question 3 decides so.
- Undo CHAIN-2, or change CHAIN's add or dispatch.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above. 1.9j4 is added. The code starts after 1.9h2b2 and 1.9j1 land.

</frozen-after-approval>

## Code Map

- `/media/steve/Data/openfs98/p19j2/evidence/asm/sketch-{fe,window,chain,keep-rows}.diff` -- the full source change. FE adds 79 lines, WINDOW 17, CHAIN 37.
- `include/fs98/keep.h` -- `FS98_ENTRY` has no ABI-off form; guard its uses.
- `src/fe/fe.c` -- `:284`, `:370`, `:377`, `:3418`, `:3854`, `:4031` the six bodies; `:770` `begin`; `:1052` `boxes_apart`; `:4574` `fe_dynamic`; `:4664` its adapter; `:4783` the table.
- `src/window/window.c:3351`, `:3916`; `src/chain/chain.c` `chain_remove_from`, `chain_remove`.
- `tools/difftest/fegriddiff.c`, `fediff.c` (`:704` stubs, `:1331`, `:2037` the `+0x40` runs), `chaindiff.c` (`:200-209` removes inside callbacks, `:347` the loop), `windowdiff.c:2137`.

## Mutation Manifest

| ids | harness |
| --- | --- |
| `search-ecx`, `search-edx`, `search-carry`, `ils-ecx`, `ils-no-areas`, `beacon-edx`, `beacon-no-areas` | `fediff` |
| `dynamic-seed`, `dynamic-close`, `dynamic-area`, `dynamic-end-edx` | `fediff` |
| `lat-ecx`, `lat-edx`, `lon-cx`, `lon-ecx-high`, `lon-edx`, `lon-carry`, `bandlon-eax`, `bandlon-cx`, `bandlon-edx` | `fegriddiff` |
| `remove-callback`, `remove-last`, `remove-moved`, `remove-edx`, `remove-carry` | `chaindiff` |
| `cofactor-ax`, `cofactor-cx`, `cofactor-edx`, `cofactor-high`, `cofactor-carry` | `windowdiff` |
| `check-required`: a log without one required slot | the register check's test |

31 rows, each altering the one value it names.

## Tasks & Acceptance

**Execution:**
- [x] Harnesses first: one call wrapper seeds eax, ecx and edx and records all three and carry. Every CHAIN remove goes through it, callback removes included. On the unchanged DLLs each harness must fail.
- [x] Seeds and stub leftovers come from the scenario number and restart for each side. Host `+0x140` and `+0x21c` stubs leave values that vary by call in directed cases. Normal `chaindiff` runs keep the CD `memmove`'s values (edx 0; ecx the dword count under 8, else 0).
- [x] Directed cases: every compared row above; no areas for `+0x28` and `+0x2c` after a rebuild that finds none; `+0x50` with the area count as its area index and areas present, then `+0x40` with kind 1 (both registers kept).
- [x] `fediff` decides an excluded `+0x40` path from the result and values read before the call, never from the registers. Rebuild: kind 0, result 0, and GLOBAL `+0x444` has a bit of 0x31 or the area count is 0. No file: kind not 0, state 2 or 3, no file open.
- [x] Source as in the sketch; `keep_entries.txt` rows; break rows, with one small new runner for FE and CHAIN.
- [x] `reg_contracts`: a required-slot list for the default runs, the nine slots, and with 900 passes WINDOW `+0x34 38 3c 40 48 84`. A missing one exits 1. Default 900 passes with a 300 s limit per game, as `frames_many.sh` uses.
- [x] Docs: `open-differences.md`, `retail-bugs.md` CHAIN-1, `modules/{chain,fe,window}.md`, `tools.md`, `deferred-work.md`, `epics.md`.

**Acceptance Criteria:**
- **Register check:** the default run exits 0: every flight `same` and run to its last pass, every required slot compared on both sides, no BREAKS. A BREAK sent to another slice under question 5 must be named.
  - *Result 2026-12-22: the default run still exits 1, and does so until 1.9j5a.* FE, CHAIN and WINDOW have no BREAKS. Three remain in other modules, all owned by slice 1.9j5a: ACONTAIN `+0x3c` edx, DYNAMIC `+0x18` ecx and REALITY `+0x1c` eax. `reg_contracts.py` has no exception for them.
  - *Result 2026-12-23 (fe.c `2681a2e1`):* FE, CHAIN and WINDOW, four flights, 900 passes: exit 0. FE `+0x30` and `+0x44` got register adapters too (question 5): each kept a register only by the compiler's choice.
  - *Result 2026-12-23, after the third review (fe.c `83b59e8e`):* the same exit 0, with FE's calls also compared one by one.
  - *Result 2026-12-23, after the fourth review (fe.c `2665f001`):* the same exit 0; each of FE's calls is checked against what the CD defines of its registers, and leftovers against the import that call made.
  - **Decided (2026-12-23, user):** in place of "Only `+0x40`'s own closes capture": `+0x18`, `+0x30`, `+0x44` and `+0x50` capture what their own services leave too. The pair stays on the adapter's stack, one per call, for all of them.
- **Difftests:** `fegriddiff-run`, `fediff-run`, `fesldiff-run`, `chaindiff-run` and `windowdiff-run` keep the counts in `docs/tools.md`, 0 differ, with eax, ecx, edx and carry compared.
- **Coverage:** each path, each excluded path and the number of register comparisons is printed for both sides. The two sides are equal, and no compared path is 0.
- **Every entry accounted for:** `docs/open-differences.md` lists all 68 Linkage entries (FE 31, CHAIN 5, WINDOW 32, init and deinit included) against the final 900-pass run. Each is called there, or compared by a named difftest with a non-zero count on both sides, or excluded with its reason.
- **Breaks:** all 31 rows are caught. Existing WINDOW rows keep their documented result.
- **Flights:** all 74 match.
- **ABI off:** with an empty `retail_abi.h` the three modules compile and each slot holds the function named above. `CHAIN`'s `.text`, and FE's `fe_dynamic` and `dynamic_entry`, equal the baseline's ABI-off code. The preprocessed `chain.c` contains no `*left`, `left[` or `chain_move`.
- **Identity** under the masks, and **lints**: keep entries, arena, retail bugs, divides, break verdicts, break selectors, build wiring.

## Verification

- **Known limits.** Add-ons and the host EXE were not checked as callers. With our own host, captured leftovers are our host's.

## Later slice and closing Story 1.9

**Story 1.9 closes only when** 1.9j4 and every slice named under question 5 are done, besides the conditions in 1.9j1's spec.

**1.9j4, register cover for the modules the check cannot see.** The check sees nothing of ADVDRV, WORLD, ALERTS, HELP, SIM, VIEWS, MP_DIALOG and OPTIONS, nor the dialog factories of FLIGHTS and MPCHAT: 65 factories, ADVDRV's 7 services and the lifecycle calls.

- **Work:** one shared call wrapper in the harnesses that already make these calls. It compares ebx, esi, edi, ebp and ESP, and for ADVDRV ecx and edx. (The factories' only retail caller, host `40979b`, reads neither.) Results go through each harness's existing handle normalisation, not as raw eax. eax of a `void` lifecycle call is not compared.
- **Coverage:** every entry has a non-zero count on both sides, or its own exclusion with a reason.
- **One fix is known.** ADVDRV `+0x18`: retail keeps edx and ours does not. No reader was found. Test it running, stopped and with a null pointer.
- **Estimate:** about 250 lines of tests, 10 of source. Slowest reruns: `advdrvdiff` 40 minutes, `optionseventsdiff` 1 hour.
- **Stays untested unless added:** OPTIONS and FLIGHTS init, deinit and the table's own pointers. Their harnesses call the factories by address.
