---
title: 'Story 1.9j1: SIM1''s entries leave retail''s registers, _ftol is explicit, and the register check cannot pass empty'
type: 'refactor'
created: '2026-12-21'
status: 'done'
baseline_commit: 'main after 1.10c1 lands (traced at 2744ad472481b87e1ac08f148b1426b04aedab99)'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/sim1.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9a-retail-abi-gates-register-wrappers.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:**
- **SIM1's services.** Five of the six Linkage services leave ecx or edx different from retail, in eight exits. Only the test build `SIM1_PARTIAL.DLL` follows retail, and `sim1diff` runs only that build. The three asm thunks have no retail ABI gate.
- **SIM1's init, deinit and CHAIN callbacks** differ from retail too. CHAIN hands a callback's edx to the next callback. No test sees these exits.
- **VIEWS and SIMSUI** call MSVCRT's `_ftol` through inline asm: the value goes in st0 and the result comes back in edx:eax. Native builds need plain C there.
- **`tools/reg_contracts.sh`** exits 0 when it compared nothing, when a register log is missing, and when a flight failed or diverged.

No visible bug is known. A search of the CD's code found nothing that reads one of the wrong registers.

**Approach:**
- Give SIM1's services, init, deinit and situation callback adapters that leave retail's registers, under `FS98_RETAIL_ABI`. Native builds bind the C functions directly.
- Test the shipped `SIM1.sim` and the real adapters.
- In VIEWS and SIMSUI, keep the asm for retail and use a shared C truncation elsewhere.
- Make the register check fail when it has nothing to show.

Trace: `/media/steve/Data/openfs98/p19j/trace.md`. All four parts were piloted there. The new register check was run on saved logs only.

## Boundaries & Constraints

**Always:**
- **The six services: all seven registers and ESP equal retail's.**

| slot | CD | exit |
| --- | --- | --- |
| `+0x18` | `2200ac0d` | all kept |
| `+0x28` | `2200ac2f` | ax = the word; eax's high half and the rest kept |
| `+0x2c` | `220117c0` | eax = 0, ecx = the pointer; the rest kept |
| `+0x30` | `220117e0` | eax = 0, ecx = the second pointer, edx = the third; the rest kept |
| `+0x34` | `22011750` | eax = the value; the rest kept |
| `+0x38` | `220096b8` | all kept, result in st0 |

- **Three other entries: all seven registers and ESP equal retail's on these paths.**

| entry | CD | exit |
| --- | --- | --- |
| `+0x04` init | `22001060` | edx = the high dword of the last `_ftol` (`22010caf`); ecx as today |
| `+0x08` deinit | `220010a0` | eax = GLOBAL; edx = `+0x1760`; ecx = `+0x1764`, or `+0x1c80` when GLOBAL `+0x604` is 1 |
| situation callback, message not `0x22` or `0x23` | `22010da0` | eax = the message; ecx, edx kept |
| situation callback, `0x22` with a tag not `0x5a` or `0x38e` | `22010da0` | eax = the tag, ecx = the event, edx kept |

- **Differences that stay are recorded.** `docs/open-differences.md` gains a SIM1 row for each: the tick when it ends at SOUND `+0x28`; every exit of the engines callback; the situation callback's restore and set. Each row says that CHAIN discards eax and ecx, and that no retail reader of edx was found.
- **The C bodies in `sim1_small.c` do not change.** The adapters call them. The only new C is one helper for init's high dword.
- **ABI off:** the Linkage and callback tables hold the C functions themselves. No SIM1 asm touches a general register.
- **`sim1diff`'s retail comparison does not change.** It gains an optional `native` argument, which compares the result, ebx, esi, edi, ebp and ESP, the x87 state, outputs and image, but not ecx, edx or an unused eax.
- **`_ftol`:** `include/fs98/ftol.h` holds one inline function, `fs98_ftol(long double)` returning `int64_t`. The contract is the same number as the CD's `_ftol` (`MSVCRT` `78001ebf`) with exceptions masked: truncated, and `0x8000000000000000` out of range or for NaN. The call leaves the x87 stack and control word as it found them. Exception flags are not part of it; that belongs to AD-20.
- **VIEWS and SIMSUI, retail build:** the asm and the import stay, and both DLLs are unchanged. `simsuidiff` counts `_ftol` calls on both sides.
- **VIEWS and SIMSUI, ABI off:** they call `fs98_ftol`. VIEWS keeps the low 16 bits (`223e3830`), SIMSUI the low 32 (`204823aa`). VIEWS no longer looks `_ftol` up.
- **The register check exits 1** when a named module had no slot compared, when either `regs.txt` is missing or empty, when a requested flight does not have exactly one verdict and that verdict `same` (a missing record fails too), or when retail called a slot and ours never did. It prints the slots it compared. SIM1 joins the default list, and `HG2D_FRAMES_SIM1` is set for SIM1's runs only.
- **Modules the default flights never call** (ADVDRV, WORLD, ALERTS, HELP, SIM, VIEWS, MP_DIALOG, OPTIONS) are printed as NOT CHECKED by the default run. Named on the command line, they fail. NOT CHECKED is not a pass: 1.9j2 (or a slice split from it) must cover them before Story 1.9 closes.
- **Only `SIM1.sim` changes.** Every other shipped file equals the baseline's after masking the PE timestamp, the checksum and the export directory's timestamp.
- Break suites run from a frozen copy. Wine runs use a private prefix. A catch is exit 1 with the harness's own mismatch record.

**Ask First:**
1. **Change the shipped `SIM1.sim` to match retail's ecx and edx in the six services?** *Recommendation: yes.* The values are definite, and your standing preference is to match them. It costs one 74-flight run.
2. **Match init, deinit and the situation callback's idle exits in the same slice?** *Recommendation: yes.* The values are definite, the fix is about 35 lines and is piloted, and `SIM1.sim` changes anyway. This replaces the first draft's advice to leave init's edx alone. The alternative is three more rows in `docs/open-differences.md`.
3. **Leave the tick, the engines and the situation restore and set as recorded differences?** *Recommendation: yes.* Their ecx and edx are leftovers of another module's service or of half-finished arithmetic. A few eax values are definite (0 on the engines' early exit), but CHAIN discards eax. Matching all of them means asm inside the C functions and copying the register use of retail's piston and jet code.
4. **Keep the `_ftol` import in the retail VIEWS and SIMSUI?** *Recommendation: yes.* The DLLs stay identical, so no dialog runs are needed.
5. **Leave SIMSUI's `_ftol` import row in place with the ABI off, and give it to Story 4.4?** `simsui_native.c:58` refuses to start if any import is missing. *Recommendation: yes.* Story 4.4's C runtime must provide `_ftol` in any case. The alternative is one line that skips the row when the ABI is off.
6. **Let the default register check skip the eight modules it cannot reach, and say so?** *Recommendation: yes.* If they stayed in the list the check could never exit 0. 1.9j2 takes over their coverage, mostly by adding register comparisons to difftests that already drive them, and Story 1.9 cannot close without it. The alternative is to do that work here.

**Never:**
- Weaken a comparison, a baseline or an expected register value.
- Change SIM1's divides (1.10c1), its other x87 helpers, or the test-only `sim1.c` and `sim1_*.S`.
- Fix the FE, CHAIN or WINDOW findings here. 1.9j2 owns them.
- Merge the existing `ftol` helpers of ADVDRV, BOOSTER, FACIL and others into the new header.
- Convert `__stdcall` in SIM1. That is a calling convention matter for Epic 4.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above. Where this spec gives later register coverage to 1.9j2, read 1.9j4 (see the 1.9j2 spec). The code starts after 1.10c1 lands.

</frozen-after-approval>

## Code Map

- `src/sim1/sim1_native.c` -- `:14-17` the comment that says three entries differ; `:33-37` declarations; `:39-51` the Linkage table; `:66-71` the callback table, init and deinit; `:73-101` the thunks to replace.
- `src/sim1/sim1_small.c` -- `:806` record words, `:2548` deinit, `:2704` situation callback, `:5968` init, `:5981-6038` the six services. `:6001` calls `+0x152f0` "(1/2)"; it is 2^-15. Fix that comment.
- `src/sim1/sim1_internal.h:143` -- `sim1_ftol` returns 32 bits. Split out `sim1_ftol64` for init's high dword.
- `/media/steve/Data/openfs98/p19j/sim1run/cand2/` -- the piloted SIM1 sources. The init, deinit and situation adapters sit at the end of `sim1_small.c`, because `sim1rdiff` links that file and not `sim1_native.c`.
- `tools/difftest/sim1rdiff.c`, `sim1r_operations.inc` -- today every one of our routines runs through an adapter that returns the entry's ecx and edx. The probe that enters them directly is `p19j/cb/tools/difftest/cbprobe.c`.
- `tools/difftest/sim1diff.c` -- the `native` argument is piloted in `p19j/sim1run/sim1diff_native.c`, 7 added or changed lines.
- `src/views/views_runtime.c:27,110-115,198,201` -- `s_ftol`, the call, the lookup and its check. `src/views/views_events.c:418` is the only use.
- `src/simsui/simsui_textart.c:51-58,205` -- `call_ftol` and its only use. The import row is `simsui_tables.inc:280`.
- `/media/steve/Data/openfs98/p19j/adapt/` -- the piloted `ftol.h`, both changed sources, the adapter test `adapt.c` and its `build.sh`.
- `tools/reg_contracts.sh:22-23,45-52`, `tools/reg_contracts.py:78` -- the piloted versions are in `p19j/regs/tools/`; `regs/sh.diff` shows the script's change.
- `cmake/targets.cmake:103,1885,1960` -- `sim1-regression-run`, `sim1-breaks`, `sim1diff-run`; none runs the shipped file. `cmake/steps/all.cmake:454` builds it.
- `tools/sim1_breaks.py:22-46`, `tools/sim1r_breaks.py` -- the row tables.

## Mutation Manifest

Every row was caught in the pilot, by exit 1 or by a counted difference.

**`sim1-breaks`, 18 retail rows** (edit `sim1_native.c`, build `SIM1.sim`, `sim1diff` N=24 `relocate`, record `integer registers/ESP`):

| ids | slot |
| --- | --- |
| `native-desc-eax`, `native-desc-ecx`, `native-desc-edx` | `18` |
| `native-word-eax-high`, `native-word-ax`, `native-word-ecx`, `native-word-edx` | `28` |
| `native-scaled-ecx`, `native-scaled-edx`, `native-slot-swap` | `2c` |
| `native-vector-ecx`, `native-vector-edx`, `native-vector-stack` | `30` |
| `native-reset-ecx`, `native-reset-edx` | `34` |
| `native-wind-eax`, `native-wind-ecx`, `native-wind-edx` | `38` |

`native-word-ecx`, `native-wind-ecx` and `native-wind-edx` clear the register after the pops. Only dropping the save would go unseen, because the compiler leaves those registers alone there today.

**`sim1-breaks`, 2 ABI-off rows** (`sim1diff ... native`): `off-reset-result` at `34`, `off-scaled-result` at `2c`.

**`sim1r-breaks`, 9 rows:** `deinit-edx`, `deinit-ecx-branch`, `deinit-ecx-1764`, `deinit-ecx-1c80`, `init-edx`, `message-edx`, `message-ecx` (swap the two pops), `message-event`, `message-tag`.

**`ftoldiff`, 11 rows:** VIEWS with the ABI off: a leaked x87 value, an extra pop, a 32-bit result, rounding, a changed control word. SIMSUI with the ABI off: a leaked value, rounding. Each retail adapter: a double load. The header: 0 for the indefinite value, and the upper bound halved.

**Register check, 7 rows** (saved logs through a stub flight): missing log, empty log, diverged flight, failed flight, module with no slot, missing verdict record, slot that only retail called. Each must exit 1, and the unbroken log 0.

## Tasks & Acceptance

**Execution:**
- [x] Run `sim1diff` on the unchanged `bin/SIM1.sim`, and the new `sim1rdiff` on the unchanged routines. Record the failures. The first is slot `18`, `integer registers/ESP`.
- [x] `src/sim1/sim1_native.c`, `sim1_small.c`, `sim1_internal.h`, `sim1_routines.h`: the nine adapters under `FS98_RETAIL_ABI`, direct binding otherwise, and the comments.
- [x] `tools/difftest/sim1rdiff.c`: enter init, deinit and the situation callback directly on our side, and compare eax, ecx and edx whole on the paths in the second table. Seed `+0x1760`, `+0x1764` and `+0x1c80` with three different nonzero values in at least half of deinit's cases; the snapshots mostly hold zeros. Fail if a path in the table was not reached.
- [x] `tools/difftest/sim1diff.c`: the `native` argument.
- [x] `include/fs98/ftol.h`; use it in VIEWS and SIMSUI when the ABI is off. Gate `s_ftol` and its lookup with the asm.
- [x] `tools/difftest/ftoldiff.c` and a `ftoldiff-run` target. It compiles the real `views_runtime.c` and `simsui_textart.c`, with the ABI on and off, and calls their adapters with three live x87 values. It fails if no value was negative, or if VIEWS had none past 32 bits or none indefinite.
- [x] `tools/reg_contracts.py`, `tools/reg_contracts.sh`, and a small test with the seven broken cases. The pilot only searched for verdicts other than `same`, so a missing one passed; count one `same` per requested flight instead.
- [x] `cmake/targets.cmake`: `sim1diff-run` and `sim1-regression-run` also run the shipped `SIM1.sim` in all three orders, and an ABI-off build with `native`.
- [x] `tools/sim1_breaks.py`, `tools/sim1r_breaks.py`: the rows above, with an unbroken run first.
- [x] Docs:
  - `docs/modules/sim1.md`: the exits; correct `:590-601`.
  - `docs/open-differences.md`: the remaining SIM1 rows. Also say that the 2026-11-01 register sweep never saw CHAIN, FE or WINDOW.
  - `docs/tools.md`: new counts, and what the register check's exit code means.
  - `docs/implementation/deferred-work.md`: 1.9j1 done; 1.9j2 and 1.9j3 added; the empty passes of ALERTS, HELP, SIM and VIEWS (`bin/reg-contracts-dialogs.log`) withdrawn; the exception-flag limit, given to AD-20.

**Acceptance Criteria:**
- **Services:** given the shipped `SIM1.sim` and retail's, when `sim1diff` runs at N=20000 in `retail-first`, `ours-first` and `relocate`, then all seven registers, ESP, x87 state, outputs and image are equal in every case.
- **Lifecycle and callback:** when `sim1rdiff-run` runs, then every path in the second table was reached, all seven registers are equal on it, and every other routine keeps its baseline from `docs/tools.md`, 0 differ.
- **ABI off:** given an empty `retail_abi.h`, SIM1 builds and passes `sim1diff ... native` at N=200 in all three orders. `views_runtime.c` and `simsui_textart.c` compile without a new warning, and their adapters pass `ftoldiff-run`. None of the three has asm that names a general register. VIEWS still does not link; 1.9j3 owns that.
- **Bindings:** with the ABI on and off, a check reads the built SIM1's Linkage and callback tables and finds the intended function in all nine places (the six services, init, deinit, the situation callback): the adapter with the ABI on, the C function with it off. Swapping two entries must fail it.
- **`_ftol`:** `ftoldiff-run` gives 0 differ for both adapters, ABI on and off, over all 12 x87 modes, with the x87 depth, tags, live values and control word equal.
- **Breaks:** every new row is caught, and the existing rows keep the verdicts in `docs/tools.md`: `sim1r-breaks` 881 of 882, with `gpass-steer` the one known miss.
- **Register check:** the seven broken cases exit 1. `tools/reg_contracts.sh SIM1` exits 0 with four `same` flights, at least `+0x04` and `+0x38` compared, and no finding.
- **Identity:** given both trees built with the same flags, every shipped file except `SIM1.sim` is equal under the three masks.
- **Flights:** `sim1native-flights`, 74 match.
- **Lints:** `check_keep_entries.py`, `check_arena.py`, `check_retail_bugs.py`, `check_div_asm.py`, `check_break_verdicts.py`, `check_break_selectors.py`, `check_build_wiring.py`, `check_codegen_overrides.py`, and `check_data_image.py --hash SIM1 bin/SIM1.sim`.

## Verification

- `tools/ofs sim1diff-run`, `sim1-regression-run`, `sim1rdiff-run`, `sim1-breaks`, `sim1r-breaks`, `ftoldiff-run`, `sim1native-flights`, `tools/reg_contracts.sh SIM1`, the register check's test, the identity check, the ABI-off builds, the lints.
- VIEWS and SIMSUI need no dialog run, because their DLLs do not change.
- The default `tools/reg_contracts.sh` still exits 1 after this slice, on FE, CHAIN and WINDOW. That is 1.9j2's work.
- **Known limits:**
  - The CPU flags at SIM1's exits are not compared. Retail's copies leave them alone and the adapters do not.
  - Init's ecx matches because both sides leave the host copy's leftover there. GCC could change that; the new `sim1rdiff` comparison would then fail.
  - Third-party modules were not searched for a reader of a callback's edx.

**Results (2026-12-23, `SIM1.sim` 2a292908, all evidence in `/media/steve/Data/openfs98/p19j1`):**
- **In the game:** `sim1native-flights` 74 match, 0 differ, 0 nondeterministic, 0 did not run. `tools/reg_contracts.sh SIM1`: `+0x04` and `+0x38` compared, 0 findings, exit 0 (`ingame/`).
- **Harnesses:** `sim1diff-run` and `sim1-regression-run` pass at N=20000, shipped and ABI-off, in three orders. `sim1rdiff-run`: 372000 comparisons, 0 differ. `ftoldiff-run`: 0 differ.
- **`sim1rdiff` at N=20000:** the same 22 of 3,720,000 comparisons differ before and after this story, none in the situation callback (`docs/open-differences.md`).
- **Breaks:** `sim1-breaks` 36/36, `ftoldiff-breaks` 11/11, `sim1r-breaks` 892 of 893 (`gpass-steer`). The last review then changed `sim1rdiff.c` and added `message-fault`. The 12 added rows and the four `smsg` rows were run on that version, 16/16; the other 878 rows were not run again.
- **Identity:** `SIM1.sim` is the only shipped file that differs. The register check's test and the lints pass.

## Implementation Notes

- The ABI-off criterion says that none of the three files has asm that names a general register. SIM1's existing `_CIpow`, `_CIasin` and `_CIacos` helpers (`sim1_internal.h`) do name eax, ecx and edx, as clobbers only. GCC needs them, because the C runtime's functions may change those registers; no value passes through them. They are unchanged.
- `sim1r-breaks` has a tenth row, `message-order`: the event's tag read before `+0x1778` is set. Retail sets it first (`22010dad`, then `22010db7`). `sim1rdiff` puts some events on that word, and some at an address that cannot be read.
- An eleventh row, `message-reread`: the tag read again after the handler. Retail reads it once, and a load clears or sets memory that the event may lie on. `sim1rdiff` puts some events there. The adapter stores `+0x1778` and picks the exit before it jumps to the C body, which stores the same 1 again. So that the adapter's store cannot hide a C body without its own (row `smsg-mark`), `sim1rdiff` also enters the C body directly and compares its state, services, faults, stack and x87 with retail's. A twelfth row, `message-fault`, is a C body that faults only when entered directly.

## Later slices

**1.9j2, the register check passes.** FE, CHAIN and WINDOW. It has its own trace and spec in `/media/steve/Data/openfs98/p19j2/`, and starts after this slice and after 1.9h2b2. It must drive the roughly 40 functions that the flights do not call, or record each one as not covered. It, or a slice split from it, also covers the eight NOT CHECKED modules.

**1.9j3, the last register entries get native bodies.**
- **Entries:** the crash and normal MDL entries, VIEWS' and HELP's stack entries, MAIN's `menu_listener`, `main_call_edi1` and `aircraft_box_entry`, the turn gauges' thunk and HG2D's `module_deinit`.
- **Check:** it commits the ABI-off build of every shipped image as a check. FACIL and SOUND do not compile there, because `FS98_RETAIL_PTR` has no native form. They stay on that check's list of known failures, and Story 4.3 owns them. MULTIP is 1.9i1's. HELP, VIEWS and the three crash MDLs are fixed here.
- **Retail images** stay identical.
- **Order:** it starts after 1.9i1 and 1.9g2.

**Story 1.9 closes when all of these hold:**
- 1.9j1, 1.9j2, 1.9j3, 1.9g2, 1.9h2b2 and 1.9i1 are done.
- The default `tools/reg_contracts.sh` exits 0 under this slice's rules.
- Every Linkage function it did not call, and the eight modules it cannot reach, are covered by a named difftest that compares registers, or are listed one by one as not covered, with the reason.
- FACIL and SOUND are the only ABI-off build failures left, with Story 4.3 as their owner.
