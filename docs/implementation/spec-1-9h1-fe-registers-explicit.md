---
title: 'Story 1.9, slice h1: FE''s register entries become explicit'
type: 'refactor'
created: '2026-12-01'
status: 'done'
baseline_commit: '7a139937ffda42abfbdff2bb93c25a6e4424b305'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/fe.md', '{project-root}/OpenFS98/docs/modules/dynamic.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9f3-hg2d-software-drawing-registers-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** FE binds four Linkage cells through asm entries that read or rewrite the caller's machine registers or stack, and native builds bind them too:
- **`+0x18` scene** (`fe.c:3368`, retail `206c3b7b`, 4 args): saves hardware ebx/esi/edi; after state 4 it returns ebx = incoming esi, esi = incoming edi, edi = columns/2 (FE-18-PUSH).
- **`+0x40` dynamic block** (`fe.c:4638`, `206c5b24`, 4 args): saves ebx/esi/edi/ebp. On the too-big path retail reads the block's first byte to the **caller's edi**, returns -1 with the size in `*out`, and returns edi = old esi, esi = old ebx, ebx = old ebp (FE-40-CONVENTION). DYNAMIC's `fe_probe` (`dynamic.c:475`) depends on it with inline asm that passes its real edi/esi/ebx.
- **`+0x84` and `+0x88`** (`fe.c:1849-1872`, `206cc850`, `206cc9d0`, 5 args each): read the word at entry `esp - 0x120` / `esp - 0x11c` as a never-written local (FE-84-LEFTOVER, FE-88-LEFTOVER; FACIL-8 builds runway rows on `+0x88`'s nonzero word).

**Approach:** Codex traced the callers (`~/openfs98-verify/p19h/plan-final.txt`, sections C and E). The user split 1.9h on 2026-12-01: FE first (this slice), CONTROLS later (1.9h2). It follows 1.9f3's contract:
- **Forwarded outputs** (`+0x18`'s rotation and `+0x40`'s rotation) stay `FS98_RETAIL_ABI` adapters with retail behaviour unchanged; ABI-off builds bind retail-arity stdcall C entries that discard them.
- **Live inputs become explicit values:**
  - `+0x40`'s oversize destination (the caller's edi) is a parameter of the C body. DYNAMIC's probe edi is live (GLOBAL); its returned esi/ebx are overwritten before use, except that old `S_BLOCK` (esi) becomes the declaration handlers' edi (plan C; zero on first load).
  - `+0x84`/`+0x88`'s leftover word is a parameter of the C body. The spec review found that on FACIL's runway path the `+0x88` slot (`esp-0x11c`) holds `+0x84`'s lookup file cursor (written at `entry esp-0x140` by `206cc880`), because FACIL's two calling frames (`206b1590`, `206b1651`) differ by `0x24`: the word depends on the caller's stack history.
- FE's internal `SAVE_REGS`/`RESTORE_REGS` model (`fe.c:475-489`, modeled ebx/esi/edi, not hardware) is out of scope.

## Boundaries & Constraints

**Always:**
- **Base:** 1.9g's commit if it lands first, otherwise 7a13993; set as `baseline_commit` at start, and game evidence is re-pinned if 1.9g lands mid-slice. Keep 1.9e-1.9f3's contracts. Shared docs (`deferred-work.md`, `open-differences.md`, `tools.md`, `retail-bugs.md`) are reconciled with 1.9g and 1.10b2 at integration.
- **Two phases.** **Phase A** (harness only, no `src/` change): the leftover provenance trace below, reported to the user; the user then decides the native value for `+0x84` and `+0x88` and it is recorded here as "**Decided (date, user):**". **Phase B** implements the rest. Phase B's `src/fe` leftover code waits for that decision.
- **`src/fe/fe.c`:**
  - The four asm entries move under `#if defined(FS98_RETAIL_ABI)`, unchanged in effect: `+0x18`'s and `+0x40`'s saves and rotations, `+0x84`/`+0x88`'s stack-word reads. Only these adapters read hardware registers or `%esp`.
  - The C bodies take the inputs explicitly: `fe_dynamic` gains the oversize destination; `fe_facil_read`/`fe_facil_close` gain the leftover word. The globals `fe_in_*`, `fe_shifted`, `fe_scene_in_*`, `fe_scene_out_edi`, `fe_scene_shifted`, `fe_facil_read_word`, `fe_facil_close_word` exist only under the retail ABI (an adapter may still need a per-call flag; then it is set by the body's return or an out-parameter, not by a hidden global, in ABI-off builds).
  - **ABI-off entries:** each cell binds a plain stdcall C entry with its retail arity (`+0x18` 4, `+0x40` 4, `+0x84` 5, `+0x88` 5):
    - `+0x18`: runs the body and returns its status; no rotation.
    - `+0x40`: the oversize path does everything retail does (the read of the caller's byte count via `read_block`, FE `+0xa3b`, `S_GOT`, the `GLOBAL+0x3e0` skip test and close) with the destination = the `buf` argument instead of the caller's edi, returns -1 and the size, and no rotation. No new export or binding.
    - `+0x84`/`+0x88`: the value decided after Phase A. No `%esp` read.
  - **Native DYNAMIC:** `fe_probe`'s ABI-off path calls the ordinary `+0x40` cell with `buf` = GLOBAL (the address retail's edi holds) and size 1, so the byte lands where retail puts it; on the oversize path it passes old `S_BLOCK` explicitly as the declaration handlers' edi (zero on first load). It keeps the one-byte write, the bit-0 behaviour and the second read. `FS98_STDCALL` and the project's address types throughout; the proof covers the Win32 ABI-off boundary build, as in 1.9f3.
- **`src/dynamic/dynamic.c`:** `fe_probe`'s inline asm stays only under the retail ABI; the `#else` path is as above. **`src/facil/facil.c`:** unchanged unless the Phase A decision makes the word depend on FACIL's call sequence; then FACIL carries it per row through its ABI-off call, tested with the real modules, and FACIL-8 stays kept.
- **Phase A, leftover provenance:** with retail FE and retail FACIL loaded together and called through FACIL's real code on an unpainted stack (no interposed C frame; a stack-neutral tracer, e.g. write watchpoints on the slots), record the last writer (PC, address, value, the calls in between) of: `+0x84`'s slot (`esp-0x120`) on the Airport dialog's runway-list path; `+0x88`'s slot (`esp-0x11c`) on `facil_row_runways` after the frequency call; and a standalone `+0x88` as a control. Report whether each value is reproducible from FE's own state, from FACIL's sequence, or neither.
- **Keep table:** FE has no rows today; `check_keep_entries.py --prior <base table>` passes with 0 `thunk-in`. The evidence adds an adapter inventory: cell, adapter, ABI-off C entry, arity.
- **Harness** (every register, stack word and image compared as now; baseline first on both trees):
  - `fediff`: keep its guard's eax/esp/ebp/ebx/esi/edi checks and the two painted stack words. Add directed vectors counted per slot, branch and side, with a fault check after each call and exact bytes, status, size, rotation and cleanup asserted on both sides: `+0x18` state-4 rotation; `+0x40` oversize with a guarded destination distinct from `buf` and distinct seeded edi/esi/ebx/ebp, plus fit and exhausted paths; `+0x84` non-type-1 and type-1; `+0x88` match and header mismatch, with distinct neighbouring stack words so an off-by-four read is seen. ebp is seeded independently, and the five-argument wrapper checks cleanup before restoring esp.
  - **Native DYNAMIC:** directed cases for both bit-0 values, first load and reload, a distinguishable destination byte, the second read and the handlers' actual base.
  - **FACIL:** a new unpainted witness through the facilities airport-row path needing a real `FE_EXTRACT` hit and concrete runway rows; the painted suite stays.
  - `dynamicdiff`: the 1.9e directed pins, K/K+1 witnesses and FE probe/read counters unchanged; its FE stub keeps shifting registers under the retail ABI.
- **Mutations** (FE has no repo break runner): an evidence-side script in `~/openfs98-verify/p19h1/` (no shared CMake change) applies named mutations to frozen copies of both trees, verifies each edit applied and rebuilt, requires a clean unmutated run first, and counts a catch only as exit 1 with a positive `N differ` tied to the intended vector; ABI-off mutations run against the ABI-off probe and are candidate-only: `+0x18` rotation order; `+0x40` destination, size, status and each rotated register; `+0x84`/`+0x88` stack offset off by four and size/status swapped; native DYNAMIC's `buf` and declaration base. Each must be caught by its intended vector on the candidate; on the baseline the same mutations (where the code exists) give equal verdicts.
- **Docs:** `docs/modules/fe.md` (entries, inputs, native values, producer), `docs/modules/dynamic.md` (native probe), `docs/retail-bugs.md` (FE-18-PUSH, FE-40-CONVENTION, FE-84/88-LEFTOVER, FACIL-8 gain the native note), `docs/open-differences.md` (register table; ABI-off `+0x40` oversize reads into `buf`, not the caller's edi), `docs/tools.md` (counts), `deferred-work.md` (1.9h split: 1.9h1 resolved, 1.9h2 CONTROLS entry added; the leftover "natural carry-over unverified" note closed or kept per the proof).
- **Proof** (`~/openfs98-verify/p19h1`; wine steps in a reviewed `queue.sh` under `flock ~/openfs98-verify/wine.lock`, light jobs, frozen copies):
  - **Difftests, both trees:** `fediff-run N=20000` (fresh totals pinned after the harness change: opens, records, texture loads, oversize probes, FACIL reads); `dynamicdiff-run N=20000` with the DYN-5 K/K+1 witnesses (K+1 differs as documented), repair and coverage pins; `dynamicdiff-run DYN_DIRECTED=1` (10 pins, 19,374 generated); `facildiff-fe-run Q=2000 D=2000`; `fegriddiff-run N=2000000` (7,742,499 comparisons, 0 mismatches); `fesldiff-run N=20000` (FE's Scenery Library proof). 0 differ, equal totals and counters.
  - **Pairs:** a fresh paired FE+DYNAMIC `NEWYORK` run that observes the oversize status, the destination write and the full read; the unpainted FACIL runway witness.
  - **Mutations:** as above.
  - **Flights:** `tools/frames_many.sh -` (all ours) on both trees: one valid result per named flight, 74 `match`; `FEW FRAMES`, missing and nondeterministic results fail; one-sided no-sound retries are allowed only by name. `flights-play` and `main-dialogs` PASS as game regressions (they do not prove FE's Library).
  - **Registers:** `tools/reg_contracts.sh FE DYNAMIC` on both trees: valid named runs, findings equal, positive raw per-side slot counts for the four cells, or a named directed vector for each cell missed. Not used for leftover provenance (FRAMELOCK's wrapper disturbs the stack).
  - **ABI-off probe:** the four cells resolve to C entries; no scoped adapter label or `%esp` read; typed calls with fully seeded fixtures (every table the path reads, listed) check cleanup, outputs and stack sentinels; native FE→DYNAMIC and FE→FACIL value passing exercised.
  - **ABI-off export set:** equal to retail's (no export added).
  - **Lints:** `check_arena.py`, `check_div_asm.py`, `check_retail_bugs.py`, `python3 -B tools/check_data_image.py --hash FE bin/FE.DLL`, keep lint.

**Never:**
- Change FE's, DYNAMIC's or FACIL's behaviour under the retail ABI, or any module but FE, DYNAMIC and FACIL (harness code excepted).
- Touch CONTROLS, DEMO, MAIN or G3D (1.9h2 / 1.9g / 1.9g2).
- Weaken a register, stack or image comparison; lower a baseline.
- Edit `AGENTS.md`, stage or commit.

**Carried over (user, 2026-11-29):** forwarded outputs stay retail-ABI adapters and native builds discard them; deleting unused adapters is deferred.

**Decided (2026-12-01, user):** 1.9h split, FE first (CONTROLS is 1.9h2). Approved at Checkpoint 1 with the two-phase leftover plan (Phase A provenance, then the user's native-value decision) and `buf` as the ABI-off `+0x40` oversize destination, with native DYNAMIC passing GLOBAL.

**Decided (2026-12-01, user), after Phase A (`~/openfs98-verify/p19h1/phaseA-report.md`):** the leftover words are stack residue that no native build can reproduce (on FACIL's runway path, 12 of 14 rows hold residue of the HOST free call FACIL makes first, 2 hold FE's return address `0x206cc9b1`; the review's file-cursor theory does not hold). The ABI-off `+0x88` and `+0x84` (non-type-1 container) entries return a fixed **1**: FACIL, which only tests for nonzero (FACIL-8), behaves as retail on every traced row; the raw eax, and `+0x88`'s size on a header mismatch, differ and are documented. FACIL is unchanged.

</frozen-after-approval>

## Code Map

- **FE entries:** `+0x18` `fe.c:3366-3386` (state-4 flag set at `:3134`); `+0x40` `fe.c:4531-4657` (`fe_dynamic` at `:4545`, oversize branch `:4598`, `read_block` `:4525`, read count `:494`); `+0x84`/`+0x88` `fe.c:1847-1874` (`+0x84` lookup `:1611`, `+0x88` body `:1807-1846`); register globals `fe.c:481-485`, `:4533`; modeled save/restore `:489-490`; Linkage `fe.c:4736-4743`; `DllMain` `:4852`.
- **Callers:** DYNAMIC `fe_probe` `dynamic.c:475-485`, `load_block` `:489-532` (`FE_READ` `:157`); FACIL `+0x84` users near `facil.c:2010`, airport-row sequence `:2204`, `facil_row_runways` `:2138` (`FE_EXTRACT` binding `:1880`, call `:2150`); DYNAMIC imports `dynamic.c:127`; G3D `+0x18` at `g3d.c:13805` (typed `IMP4`, no change).
- **Retail:** FE Linkage `206ce048`; DYNAMIC probe `206a3ca9`/`206a3caf`, full read `206a3d20`, declarations `206a3b0f`; FACIL `+0x88` `206b1651`; lookup helper `206ccba0`.
- **Harness:** `tools/difftest/fediff.c` guard `:1124`, four-argument guard `:188`, oversize vector `:1310`, five-argument wrapper `:1526`, side accounting `:2074`; `facildiff.c` wrappers `:1835`, `:2433`; `dynamicdiff.c` FE stub `:799`; facildiff-fe in `docs/tools.md:86`.
- **Baselines:** `docs/tools.md:201-207`.

## Tasks & Acceptance

**Execution:**
- [x] Phase A: the leftover provenance trace, reported; stop for the user's decision.
- [x] Harness: fediff, DYNAMIC and FACIL directed vectors (full runs on both trees are in the queue).
- [x] `src/fe/fe.c`: gated adapters, explicit inputs, ABI-off entries.
- [x] `src/dynamic/dynamic.c` (FACIL unchanged, per the decision): native callers.
- [x] Mutation script, queue and adapter inventory in `~/openfs98-verify/p19h1/`.
- [x] Docs as listed.

**Acceptance Criteria:**
- **No hidden inputs:** given the converted tree, ABI-off FE and DYNAMIC contain no `%esp`/hardware-register read and no `fe_in_*`/`fe_scene_*`/`fe_facil_*_word` symbol; every such read is inside an `FS98_RETAIL_ABI` block, as the evidence lists.
- **Provenance:** Phase A names the writer of each traced slot; the native value is the user's recorded decision, and the evidence shows where it equals retail and where it differs.
- **Difftests:** both trees, all listed runs 0 differ with equal totals and counters.
- **Verdicts:** mutations, flights, dialogs and `reg_contracts` give every expected verdict, equal to the baseline's; exceptions named.
- **ABI-off:** the probe passes with stack balance, sentinels and outputs checked.

## Implementation Notes

- **Native FACIL proof (user, 2026-12-02):** the ABI-off FACIL witness builds the unchanged `facil.c` with an evidence-only `FS98_RETAIL_PTR` definition (FACIL does not compile ABI-off on its own); accepted, follow-up in `deferred-work.md`.

- **FE, retail ABI.** The four asm adapters sit under `#if defined(FS98_RETAIL_ABI)`; their effect is unchanged.
  - `+0x18` passes the address of `fe_scene_rotation[2]` (state 4 ran, the edi it leaves) as `fe_scene`'s fifth argument.
  - `+0x40` pushes the caller's edi as `fe_dynamic`'s oversize destination and rotates when the status is -1. Only the too-big path returns -1, so `fe_shifted` is gone.
  - `+0x84`/`+0x88` push the stack word as the bodies' sixth argument. `fe_facil_*_word` are gone.
  - `fe_in_ebx/esi/ebp` and `fe_scene_in_*` remain, retail-only.
- **FE, ABI-off.** `FE_ENTRY(retail, native)` binds the C entries `scene_entry`, `dynamic_entry` (destination `buf`), `facil_read_entry` and `facil_close_entry` (word 1), each with retail's arity and `FS98_STDCALL`, which is the platform default off the retail ABI like every other FE cell. No export is added.
- **DYNAMIC.** `fe_probe`'s asm is retail-only. The native path calls `FE_READ(0, G, 1, size)`, and on -1 sets edi = the old block (old esi) and esi = 0.
- **Harness.**
  - `fediff.c` ends with directed vectors, per cell, branch and side; `STDCALL` is overridable for the ABI-off probe.
  - `facilwitness.c` loads either FE/FACIL pair and prints rows.
  - The evidence side (`~/openfs98-verify/p19h1/`): `abi/` (build, export/symbol check, probe, comparison), `mutations.py`, `queue.sh`, `verdicts.py`.
- **The declarations' base.** The CD's Chicago block never shows it: its declarations do not use edi. The ABI-off probe therefore interposes DYNAMIC's view of FE `+0x40`:
  - The 1-byte probe tail-jumps to FE untouched.
  - On the reload it rewrites the new block's declarations to one `0x31` (a write at `edi + 0x30`).
  - Retail writes it into the old block, and so does native DYNAMIC; GLOBAL as the base is caught.

## Spec Change Log

## Review Triage Log

- **Spec review (Codex gpt-6.2-sol, 2026-12-01, `p19h1/spec-review-final.txt`):** 10 findings, all folded in. Blocker 1 (the runway leftover is `+0x84`'s cursor aligned by FACIL's frames) made provenance Phase A with a user decision; blocker 2 (no binding path for a new FE export) and major 3 replaced the typed helper with `buf` as the ABI-off oversize destination; 4-8 tightened the FACIL witness, directed vectors, mutation runner, register and flight gates, and target invocations; 9 fixed the code map; 10 added the shared-docs reconciliation.

- **Code review (Codex, 2026-12-01, `p19h1/code-review-final.md`):** 9 findings. Fix round: 1 the `+0x40` adapter again leaves the old flag test's flags (CF/SF clear, ZF per rotation; fediff samples EFLAGS); 2 a pinned state-4 call, exact oversize and fit payloads against a reference pass, the five-argument wrapper checking ebx/esi/edi/ebp from absolute storage; 3 size-0 vectors, `+0x40` rows per bit-0 value, the probe observing the declarations' base at the full read on first load and reload; 4 a stack-neutral gdb trace of NEWYORK's load (`p19h1/nytrace/`); 5 the ABI-off FACIL witness (FACIL's unchanged source, with Story 1.7's `FS98_RETAIL_PTR` bridge supplied by the evidence build); 6 mutation verdicts counted per directed row, probes required to finish, exact inventory and runner statuses in `verdicts.py`; 7 FRAMELOCK's `+0x10` blind spot recorded in `deferred-work.md`; 8 fe.md's read length and counts; 9 fediff's memmove stub leaves ecx = 7 (so facildiff and landmediff are rerun too).

## Verification

**Commands:**
- `N=20000 tools/ofs fediff-run`, `tools/ofs dynamicdiff-run`, `tools/ofs facildiff-fe-run`, `tools/ofs fegriddiff-run`, `N=20000 tools/ofs fesldiff-run` -- expected: 0 differ, baseline totals.
- `tools/frames_many.sh -` -- expected: 74 named matches.
- `tools/reg_contracts.sh FE DYNAMIC` -- expected: findings equal to the baseline's.

**Results (2026-12-02, `~/openfs98-verify/p19h1/run.RvUsuE`, after the fix round):** on both trees `fediff` N=20000, `dynamicdiff` N=20000 and `DYN_DIRECTED=1`, `facildiff-fe`, `facildiff`, `landmediff` N=20000 and `fesldiff` identical, `fegriddiff` 7,742,499 comparisons 0 mismatches; every directed row hit on both sides; mutations 18/18 (candidate) and 14/14 plus 4 n/a (baseline), verdicts equal; the ABI-off probe and the native FACIL witness match retail apart from the three decided leftover results; the NEWYORK trace ties the -1 status, the GLOBAL byte and the full read to one load; 74 flights matched on both trees (SANFRAN and LSVCANY had one-sided no-sound retries, accepted because their no-sound control runs matched on both trees), `flights-play` and `main-dialogs` pass; `reg_contracts` findings equal (FE cells via directed vectors, FRAMELOCK's `+0x10` blind spot deferred); lints pass with 0 `thunk-in`. The verdict script's no-sound rule was changed after the run to require those controls (`verdicts.py.bak-nosound`).
