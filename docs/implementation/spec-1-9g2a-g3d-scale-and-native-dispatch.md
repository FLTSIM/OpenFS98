---
title: 'Story 1.9, slice g2a: G3D''s +0x40/+0x44 boundary and opcode 0x8c''s destination become explicit'
type: 'refactor'
created: '2026-12-03'
status: 'done'
baseline_commit: 'da1ad2e'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/g3d.md', '{project-root}/OpenFS98/docs/modules/main.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9g-main-registers-and-g3d-scale-repair.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D has no `FS98_RETAIL_ABI` gating. Every Linkage service enters through the `SERVICE`/`SERVICE_RAW` asm adapters (`src/g3d/g3d.c:252-294`), which copy all seven hardware registers into `g3d_eax`..`g3d_ebp` and hand EAX/ECX/EDX back. Opcode `0x8c` (`op_native`, `g3d.c:1023`) calls an out-of-image address (MAIN's) through `native_thunk` (`g3d.c:15234`), which loads all seven modeled registers into hardware and captures what the callee leaves. In an ABI-off build:
- **`+0x40`** (`get_912a`, retail `206e36e7`, 0 args) returns the point-table pointer in EAX. Retail MAIN (`207ea2ec`) goes on using its own ECX/EDX across the call, so the retail entry must keep them; a native caller needs only the pointer.
- **`+0x44`** (`scale_to_screen`, `206e36f3`, 1 arg) returns the quotient in EAX, the full shift count `GLOBAL+0xd42 + 8` in ECX and the remainder in EDX. HG2D's four retail callers (`2078d6b2`, `2078d947`, `2078db95`, `2078dddb`) consume EAX and can forward ECX/EDX on bypass paths; native HG2D already derives the secondary values itself.
- **`0x8c`** calls MAIN's callback with the destination in EDI and pushes nothing. 1.9g's ABI-off MAIN binds `+0x8d47` (cells `+0x243c`, `+0x2674`, `+0x26e4`, `+0x278e`) as `void (uint8_t *destination)` and the other 14 targets as `void (void)`; an ABI-off G3D calling through `native_thunk` passes no argument, so the colour callback reads a stray stack word (deferred-work.md, 1.9g2 entry).

**Approach:** the first slice of 1.9g2, as cut by the user on 2026-12-03 from Codex's trace (`~/openfs98-verify/p19g2/plan.out`, slices 1 and 2). The 1.9f2/1.9f3/1.9g contract applies:
- **Outputs a retail caller may read or forward** stay `FS98_RETAIL_ABI` adapters with unchanged behaviour.
- **ABI-off builds bind retail-arity C entries** that return the named result and discard the rest.
- **Register inputs become explicit values:** `0x8c`'s destination is passed as an argument to a typed callback.

The interpreter, the general `SERVICE`/`SERVICE_RAW` adapters, `import_call` and the `g3d_*` register globals otherwise stay as they are. They are later 1.9g2 slices: `0x27`/`0x36` next, then the drawing families, then queue, scene, CHAIN and final removal.

## Boundaries & Constraints

**Always:**
- **Base:** da1ad2e (1.9g committed). Keep 1.9e-1.9h1's contracts and every kept retail bug: G3D-3 (the program's absolute address still goes through `routine()`, its in-image mappings and trap unchanged; the new ABI-off indirect call carries the G3D-3 marker too) and MAIN-19 (the colour callback's folded DI read and destination writes).
- **Calling convention (AD-4):** every new ABI-off entry and callback type uses `FS98_STDCALL` (stdcall under the retail ABI, the platform default otherwise), declared once in a shared header that G3D, MAIN and HG2D include. Native HG2D's G3D `+0x44` call type (`call_one`, `src/hg2d/hg2d.c:20`, used at `hg2d_device_vertices.inc:23` and `hg2d_device_projected.inc:34`) moves from its unconditional `__attribute__((stdcall))` to that declaration; under the retail ABI it is the same type, so retail HG2D does not change.
- **`+0x40`** (retail `206e36e7`-`206e36f2`): changes only EAX, loading `[206f912a]`; EFLAGS and every other register are preserved, `ret` with no arguments.
  - The C body returns the pointer as `uint32_t` (the type MAIN's `f0` expects) and reads no register global.
  - Retail ABI: its own adapter (not `SERVICE`) returns the pointer in EAX and preserves EFLAGS and EBX/ECX/EDX/ESI/EDI/EBP; the current `SERVICE` adapter's `addl` changes the flags (both MAIN callers, `207ea2ec` and `207eaa3b`, overwrite them at once).
  - ABI-off: the cell binds the 0-argument C entry.
- **`+0x44`** (`206e36f3`-`206e3724`, `ret 4`):
  - The C body is `quotient = f(x, &shift, &remainder)` with today's arithmetic (`cdq`, doubled, 64-bit shift by `(d42 + 8) & 31`, `fs98_idiv32` with the host repair). `shift` is the zero-extended full `word [GLOBAL+0xd42] + 8`. The body reads no register global.
  - Retail ABI: an adapter returns quotient/shift/remainder in EAX/ECX/EDX and preserves EBX/ESI/EDI/EBP in hardware. It also keeps today's modeled scratch writes, `g3d_edi = GLOBAL` and `g3d_ebx = divisor`. They are dropped with the register globals in a later slice. Arithmetic flags stay as today: undefined after `idiv` in retail, and HG2D's four continuations overwrite them.
  - ABI-off: the cell binds the 1-argument C entry returning the quotient.
- **`0x8c`:**
  - Retail ABI: `native_thunk` is unchanged and remains the only path.
  - ABI-off: `op_native` calls the out-of-image target through the shared callback type `void FS98_STDCALL (uint8_t *destination)`, passing the modeled EDI at the opcode (`g3d_edi`). This path uses no asm and loads no hardware register.
  - ABI-off MAIN: all 15 native callbacks take that type; the 14 that do not use the destination ignore it. The installer binds all 53 cells with it, and `native_pointers[]` has one function column under ABI-off. The retail-ABI `NATIVE`/`NATIVE_DEST` adapters, the table and the installer compile exactly as before.
- **Supported ABI-off entry (narrow):** the claim is for the stock model-draw path. Retail MAIN `207e83d0` goes through G3D `+0x24`, then `draw_model` (`g3d.c:844`) sets EDI = GLOBAL and runs the model's program; models `208023f8` and `20802712` reach colour cells `2080243c` and `2080278e`. The other two colour cells (`20802674`, `208026e4`) have no verified stock entry and are covered by fixtures. `+0x18`/`+0x1c` keep their `SERVICE` adapters, so an ABI-off C caller cannot set the destination there. Typed `+0x18`/`+0x1c` entries carrying the destination are a later 1.9g2 slice, and the deferred colour item stays open for them.
- **Gating:** only these paths get `#if defined(FS98_RETAIL_ABI)`. G3D's other cells stay bound to their `SERVICE` adapters in every build (asm, so this stays an x86 PE32 partial-module experiment).
- **Light builds:** `nice -n 19`, `-j 2`, `CMAKE_BUILD_PARALLEL_LEVEL=2`. Wine in `~/.wine` only under `flock ~/openfs98-verify/wine.lock`; never `wineserver -k` there. Break suites from a frozen copy. Evidence in `~/openfs98-verify/p19g2a`.

**Ask first:** any other change to retail-ABI behaviour (a register, flag or stack effect at a retail boundary); any new retail bug, or a kept one dropped; touching the interpreter's register model beyond `op_native`; any verdict that differs from the baseline without a recorded reason.

**Never:** stage, commit or push; edit `AGENTS.md`; change tools only to make evidence pass; count a crash, timeout or load guard as a caught break.

**Decided (2026-12-03, user):** 1.9g2 is sliced as Codex's plan proposes. 1.9g2a combines plan slices 1 (`+0x40`/`+0x44`) and 2 (`0x8c`) so one proof run covers both.

**Decided (2026-12-03, user, after the spec review):**
- The ABI-off destination is proved for the stock `+0x24` model-draw path plus fixtures; typed `+0x18`/`+0x1c` entries are deferred.
- `+0x40`'s retail adapter preserves EFLAGS to match retail. This intentionally changes the retail build's flags, unobserved by both callers.
- `+0x44`'s retail adapter keeps the modeled `g3d_edi`/`g3d_ebx` scratch writes for now.

**Decided (2026-12-03, user):** Checkpoint 1 approved; Codex implements in `~/source/OpenFS98-19g2a`.

**Decided (2026-12-03, user):** G3D's `CharLowerA` import (`g3d.c:8899`) is declared `WINAPI` instead of `FS98_STDCALL`: it is a Win32 API, stdcall in every Win32 build, and the ABI-off PE32 probe's stock models reach it through opcode `0x18`. The retail build is unchanged.

</frozen-after-approval>

## Code Map

- `src/g3d/g3d.c:252-294` -- `SERVICE`/`SERVICE_RAW` adapters (unchanged).
- `src/g3d/g3d.c:844-870` -- `draw_model` and the `+0x20`/`+0x24`/`+0x28` entries (the supported stock path; unchanged).
- `src/g3d/g3d.c:1023-1036` -- `op_native` (`0x8c`).
- `src/g3d/g3d.c:15134-15160` -- `get_912a` (`+0x40`), `scale_to_screen` (`+0x44`).
- `src/g3d/g3d.c:15234-15250` -- `native_thunk`, `g3d_native_target`; `:15450` `routine()`'s out-of-image fallback; `:15536-15537` Linkage cells `+0x40`/`+0x44`.
- `src/main/main_natives.inc:30-58` -- `NATIVE_ADAPTER`, `NATIVE`, `NATIVE_DEST`; `:669` `native_8d47`; `:770-828` `native_pointers[]`; `src/main/main.c:309` its installer.
- `src/hg2d/hg2d.c:8,20`, `src/hg2d/hg2d_device_vertices.inc:23`, `src/hg2d/hg2d_device_projected.inc:34` -- native HG2D's `+0x44` call type and its two call sites.
- `include/fs98/abi.h:24-31` -- `FS98_STDCALL`.
- `tools/difftest/g3ddiff.c:3460-` -- the `+0x44` directed lane; `:38` and `:1647` the generator's `0x8c`/facet exclusions.
- `tools/difftest/maindiff.c:8145-` -- the natives witness loader (retail G3D at a fixed base today).
- `~/openfs98-verify/p19g/{abi_probe.c, build_abi_probe.sh, compare_builds.py}` -- the 1.9g ABI-off probe and PE comparator.

## Tasks & Acceptance

**Tasks:**
1. **`+0x40` and `+0x44`:** split each into a C body plus a retail adapter as above, and bind the ABI-off entries. Add the shared declaration header and move HG2D's `call_one` onto it.
2. **`0x8c`:** add the shared native-callback type. Move ABI-off MAIN's 15 callbacks, `native_pointers[]` and the installer onto it, and give `op_native` its ABI-off typed call.
3. **`g3ddiff`:**
   - A directed `+0x40` check on both DLLs: the pointer returned, EFLAGS (seed CF/ZF/SF/OF set and clear), ESP and EBX/ECX/EDX/ESI/EDI/EBP preserved, seeded with distinct values. Retail and candidate must agree.
   - Keep the nine `+0x44` vectors pinned, all three outputs compared, preserved registers seeded.
4. **Candidate-G3D dispatch lane** (in `maindiff`'s natives suite or a new `g3ddiff` lane):
   - Load each G3D image (retail and candidate) and use the actually installed MAIN cell addresses, not retail-only constants.
   - Reset both sides, and compare the retail-G3D oracle against candidate G3D with each MAIN.
   - Cover all 15 targets and the four colour cells with a destination distinct from GLOBAL, plus the stock `+0x24` model path for `208023f8` and `20802712`.
   - Assert the exact destination writes, untouched GLOBAL and canaries, a following opcode that changes state, and ESP balance.
5. **ABI-off probe:** a PE32 partial-module experiment.
   - Build G3D (with `g3d_mesh.c`, its resource, `.def`, libraries) and MAIN with the retail macro off, through the 1.9g shadow-include pattern, at distinct load bases. Supply the fixture imports and initialisation they need, and carry the CD `memmove` ECX residue into any stub that reaches it.
   - Call `+0x40` and `+0x44` (the nine vectors) through their typed entries and check results and stack balance.
   - Drive `0x8c` through ABI-off G3D into ABI-off MAIN: all four colour cells (by fixture program) with a sentinel destination, checking `[dest+0xc94]`/`[dest+0xc9c]`, all 15 targets, and the stock `+0x24` path, called from the probe with the shared `FS98_STDCALL` type.
   - Check all 53 installer bindings.
   - The probe prints an `N differ` summary and exits 1 on a completed mismatch.
6. **Identity gates:**
   - Build baseline and candidate from the same root and compare `MAIN.DLL`, `MAIN_ours.dll`, `HG2D.DLL` and the unaffected dependencies with the 1.9g comparator, masking only the three PE metadata fields. MAIN and HG2D must be identical.
   - Keep `tools/check_data_image.py --hash` for MAIN and G3D as a separate gate.
   - If MAIN or HG2D is not identical, stop and report; the broad MAIN reruns then come back.
7. **Mutations** (strict rule, from a frozen copy):
   - `g3d_breaks.py` cases: `+0x40` returning the wrong cell or clobbering flags, `+0x44` masking the shift output or swapping remainder/shift, and `0x8c` dropping the destination in the dispatch lane.
   - An ABI-off mutation (`op_native` passing GLOBAL instead of the destination), judged by the ABI-off probe's exit and summary.
   - Run the revised unbroken baseline at N=20000 before judging.
8. **Docs:**
   - `docs/modules/g3d.md`, `docs/modules/main.md`, `docs/modules/hg2d.md` (the call type) and `docs/open-differences.md`.
   - `docs/tools.md`: the new lanes and counts.
   - `deferred-work.md`: in the 1.9g2 entry, mark g2a done. Narrow the colour item to the deferred `+0x18`/`+0x1c` typed entries, list the remaining slices, and record the call-site and bytecode traces separately.

**Acceptance Criteria:**
- **Scope:**
  - In the diff, `get_912a`'s and `scale_to_screen`'s C bodies read no hardware register and no `g3d_*` global; only their retail adapters do.
  - ABI-off `op_native` uses no asm.
  - Only the named paths are newly gated.
  - `tools/check_keep_entries.py` (prior table) and `check_retail_bugs.py` pass, with G3D-3 and MAIN-19 still marked.
- **Identity:** retail-ABI `MAIN.DLL`, `MAIN_ours.dll` and `HG2D.DLL` are identical to the baseline's, apart from the masked PE fields. G3D differs only as intended, and `check_data_image.py --hash` passes for MAIN and G3D.
- **G3D:**
  - `N=20000 tools/ofs g3ddiff-run` gives 0 differ on the baseline and on the candidate.
  - The `+0x44` lane runs 9 vectors (retail 5 repairs, ours 0).
  - The new `+0x40` check passes on both DLLs of the candidate tree, with flags preserved on both. On the baseline tree it prints the known flags difference as an observation line, which does not count in `N differ` and is recorded. A mutation clobbering the candidate's flags must still be caught.
  - Cross-tree totals follow the 1.9g layout decision.
- **Dispatch:** `N=20000 SUITE=natives tools/ofs maindiff-run` gives 0 differ on both trees, and the candidate-G3D lane passes for all 15 targets, the four colour cells and the stock `+0x24` path, with both MAINs.
- **ABI-off:** in the probe, every typed call balances the stack, and `+0x40`/`+0x44` return the retail values. `0x8c` writes the colour pair through the sentinel destination for all four cells and the `+0x24` path, and runs all 15 targets. All 53 bindings are typed.
- **Breaks:**
  - The G3D families covering transform/scalar and interpreter/init, plus the new cases, run on both trees under the strict rule. Verdicts are equal by name except the new cases, which the candidate catches.
  - The ABI-off mutation is caught by the probe.
  - The full G3D sweep (~4 h a tree) waits for the final G3D slice.
- **In the game:**
  - `tools/frames_many.sh -` with G3D alone and with all ours, software, gives 74 valid verdicts per mode and tree. `NONDETERMINISTIC`, `FEW FRAMES` and `NO-RUN` are rerun once and recorded. A one-sided no-sound retry passes only if no-sound controls of that flight match on both trees.
  - The 1.9g Direct3D recipe (eight flights, `HG2D_FRAMES_MODE=640x480x16`) gives four zero-pixel captures per flight and equal scene/draw counts.
  - `tools/reg_contracts.sh G3D` on both trees gives equal findings and per-slot coverage.
  - With MAIN identical, the 44 MAIN suites, MAIN breaks and `main-dialogs` are not rerun.

## Implementation Notes

## Spec Change Log

## Review Triage Log

- **Spec review (Codex, 2026-12-03, `p19g2a/spec-review.out`):** 11 findings, all folded in.
  - **High:** 1 and 2 (destination provenance; narrowed to the stock `+0x24` path plus fixtures by the user), 4 (`+0x40` flags: the user chose to match retail), 6 (`FS98_STDCALL` pinned in a shared declaration; HG2D's call type moves onto it), 7 (the ABI-off probe as a PE32 partial-module build with its link recipe and entries).
  - **Medium:** 3 (one callback type for all 53 cells; G3D-3/MAIN-19 kept), 5 (`+0x44` scratch writes kept by the user), 8 (PE identity gates replace the broad MAIN reruns), 9 (focused G3D breaks; flights kept), 10 (dispatch lane and mutation wiring).
  - **Low:** 11 (code map and wording).
- **Code review (Codex, 2026-12-03, `p19g2a/review-codex.md`):** no arithmetic or calling-convention defect on the supported paths. One fix round (`p19g2a/fix-codex.md`, resumed after a Codex usage limit) took every finding.
  - **Medium:** `main-breaks` did not stage the G3D DLLs the natives lane loads (now staged); dispatch counts did not prove each target ran (now counted after its effect is checked, `native_a04a` by a call-count wrapper); `frames_many.sh`'s internal retry hid first attempts (the queue keeps first attempts and retries separately and gates on them).
  - **Low:** retail `+0x44` read `GLOBAL+0x320` before `+0xd42`, so a bad GLOBAL faulted at another access (order restored, checked in the PE); `+0x40` seeds never set PF/AF and the `+0x44` lane did not see the modeled scratch values (both added, with `scale-drop-model-ebx`); two stale doc lines.

## Verification

**Results (`~/openfs98-verify/p19g2a/run.kHVs3y`, 2026-12-03/04):**
- Identity: 1,108 artifacts compared with no unexpected difference; retail `MAIN.DLL`, `MAIN_ours.dll` and `HG2D.DLL` identical to the baseline's apart from the masked PE fields; MAIN and G3D image hashes and the lints pass.
- `g3ddiff` N=20000 and `maindiff SUITE=natives` N=20000: 0 differ on both trees with every directed witness (`+0x40` flags preserved on the candidate, the baseline's `00000202 -> 00000206` and `00000ad7 -> 00000206` recorded as observations; `+0x44` 9 vectors, retail 5 repairs, ours 0; the candidate-G3D dispatch lane for all 15 targets, four colour cells and both stock models).
- ABI-off probe: 0 differ; its destination mutation exits 1.
- G3D breaks (N=2000, strict): baseline 58 cases, 49 caught, 3 equivalent, 6 missed; candidate 64 cases, 55 caught, the same 3 equivalent and the same 6 missed (`jump-from case-bound case-16bit mask-length context-add via-return`). All six new cases are caught (`point-table-cell`, `point-table-flags`, `scale-mask-output`, `scale-swap-outputs`, `scale-drop-model-ebx`, `native-drop-destination`).
- Flights: G3D alone and all ours, software, 74 valid verdicts per mode and tree. ANTILLES (both trees) and BELLSFR (baseline, G3D alone) were retried without sound, with paired no-sound controls matching. Direct3D: eight flights pass on both trees. `reg_contracts.sh G3D`: findings and per-slot coverage equal.
- Not rerun, by the identity gate: the 44 MAIN suites, MAIN breaks, `main-dialogs`.

**Commands:**
- Same-root PE comparison of MAIN, MAIN_ours, HG2D; `check_data_image.py --hash MAIN|G3D` -- expected: identical / pass.
- `N=20000 tools/ofs g3ddiff-run` (~5 min a tree) -- expected: 0 differ, the `+0x44` lane and `+0x40` check passing.
- `N=20000 SUITE=natives tools/ofs maindiff-run` (~4 min a tree) -- expected: 0 differ, the candidate-G3D lane passing.
- ABI-off probe -- expected: typed calls balance; `0x8c` writes through the sentinel destination; `0 differ`.
- `python3 tools/g3d_breaks.py 2000 <families and new cases>` -- expected: verdicts equal by name; new cases caught.
- `tools/frames_many.sh -` (G3D alone, all ours; ~80 min for both trees), the Direct3D recipe (~8-16 min), `tools/reg_contracts.sh G3D` (~2-6 min) -- expected: as in Acceptance.
