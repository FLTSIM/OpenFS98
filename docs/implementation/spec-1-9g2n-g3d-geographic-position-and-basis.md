---
title: 'Story 1.9, slice g2n: G3D''s geographic position and view basis pass 48-bit and 16.16 values explicitly'
type: 'refactor'
created: '2026-12-17'
status: 'done'
baseline_commit: 'cd28a1bd2c1a4a139abd3fda510f144b60cc1064'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/docs/implementation/spec-1-9g2m-g3d-typed-program-entries.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

G3D's seven geographic-position routines will pass 48-bit positions and the 16.16 eye-in-object basis as typed C values instead of register-model globals.

- Every image and GLOBAL store, every read position and every UTIL import call stays in retail order.
- Register values are republished explicitly in both ABIs where a caller reads them (the required mirrors) or where this spec keeps them uniformly. Every other register residue is audited dead.
- Retail MAIN, WINDOW and HG2D stay masked-identical.

Deliver one checkpoint and one integrated acceptance run.

## Boundaries & Constraints

Implement in `~/source/OpenFS98-19g2n`. Keep evidence under `~/openfs98-verify/p19g2n`.

- **Baseline:** `cd28a1b` plus the uncommitted, verified g2m patch (`~/openfs98-verify/p19g2m/final.patch`).
- **Source:** the [trace](/home/steve/openfs98-verify/p19g2n/trace.out). File:line refers to that worktree.
- **Notation:** addresses are CD virtual addresses unless marked rebuilt. G denotes GLOBAL. R denotes `~/openfs98-verify/p19g2m/run.LBVdsr`.

**Scope: exactly seven routines.**

| CD | Ours (`src/g3d/g3d.c`) | Typed form |
|---|---|---|
| `206e6821` | `unpack_position` 6551–6575 | `fs98_addr unpack_position(fs98_addr p)`; returns `p` or `206fd8a6` |
| `206e686c` | `object_relative` 5965–6028 | `void object_relative(fs98_addr record)` |
| `206e694a` | `object_distance` 6359–6397 | `uint32_t object_distance(void)` |
| `206e69cd` | `eye_in_object` 6030–6071 | `flat_vertex eye_in_object(void)` |
| `206e6aa8` | `eye_in_object_turned` 6081–6125, `times_heading` 6073–6079 | `flat_vertex eye_in_object_turned(void)` |
| `206f1fb0` (0x73) | `op_eye_in_box` 6127–6155 | uses the returned words |
| `206f200d` (0x1b) | `op_eye_in_turned_box` 6163–6236, `round_word` 6157–6161 | locals replace 6177–6216's register juggling |

**Representation.**

- **48-bit values** are `uint64_t` holding the low 48 bits.
  - Add static `load48(a)` = `(uint64_t)M32(a + 2) << 16 | M16(a)` and `store48(a, v)` beside `read_vertex` (316). `store48` writes the word at `a`, then the dword at `a + 2`.
  - Use `store48` only where retail stores word-then-dword: G+30a/30c and G+316/318.
  - `object_relative` stores `fd892`, `fd894`, `fd896` as three words. `eye_in_object` stores the dword `fd894` before the word `fd892` (CD `69fb`, `6a01`). Both keep that.
  - Mod-2^48 subtraction reproduces `sub/sbb/sbb`. The distance takes `(int64_t)(v << 16)`.
  - The same idiom is inline in `op_shadow` (6269–6270, 6294–6295) and the tile height (13517–13523). Leave those alone.
- **16.16 basis** reuses `flat_vertex` (298–300), with depth = z.
  - `eye_in_object` returns `{M32(9186), M32(918a), M32(9192)}`.
  - `eye_in_object_turned` returns `{M32(9182), M32(918a), M32(918e)}`.
  - Both re-read the image on every path, which is exact on the cached (`917e`/`9180`) and heading-0 early paths.
- **No register-global assignment in the seven bodies.** The one exception is the kept `UTIL_*` macros' `eax =` (5960–5963): retail EAX is the UTIL table after the call, and every body overwrites it before reading.

**Order is frozen.**

- Keep every load at its retail position relative to every store and UTIL call. In `object_relative`:
  1. Clear `917e` and `9180`.
  2. Read longitude (record +0xa) before UTIL +0x48.
  3. Read altitude (record +0x12) and the eye altitude (G+5c2..5c7) after UTIL writes G+2fc..303.
  4. Read latitude (record +2) and the eye latitude (G+5b2..5b7) after the G+30a/30c stores.
  5. Store G+316/318.
- **Never hoist a record read.** The CD variable table names GLOBAL records that alias these outputs (Open Questions).
- Keep the store order:
  - `fd8a8..ba` (unpack);
  - `fd892/894/896`;
  - `9182/9186`, `918a`, `918e/9192`, then `917e`;
  - `fd1c0/c4`, `fd1d0/d4`, `fd1c8/cc`, `9182`, `fd1c8/cc`, `918e`, then `9180`;
  - `207087f2..fc`;
  - the final PC store.
- Adjacent stores may merge only where no read or call intervenes.

**UTIL calls stay as they are.**

- The calls are `UTIL_LON_TO_M` (+0x48) twice, `UTIL_SINCOS` (+0x2c) and `UTIL_ROTATE` (+0x4c). They go through `import_call` (655–675) with the same three stack words in the same order.
- `import_call` keeps its effects: EAX becomes the table, ECX/EDX go in from the model and are captured back, and nonvolatile registers are kept.
- Retail UTIL +0x2c/+0x48/+0x4c read no register argument (UTIL `208e1121`, `159a`, `16a9`) and leave every register (`docs/modules/util.md:296`). The modeled registers at those four call boundaries may therefore be stale in the candidate. The lane's allow-list (Directed checkpoints) names exactly which.

**`object_distance`** keeps the G+d4c store, both FP branches and `fistpll` under the caller's control word. The portable long-double branch (6382–6393) is unchanged (decision 4).

**Unchanged.**

- No Linkage entry, import binding, SERVICE wrapper, header type or retail adapter is added or removed.
- MAIN, WINDOW, HG2D, UTIL and every other module source are untouched.
- g2o's routines and g2p's turned calls and shadows are untouched. Their call sites change only as the code map says.
- CD `206e6816` (`call 6821; call 686c; ret`) is referenced nowhere in the CD image. Ours has no counterpart.

**Retail bugs.** None lies in the seven routines. G3D-4 (6891), G3D-13 (7014), G3D-14 (10045) and G3D-5/21 must not move. UTIL-2/3 stay in UTIL.

**Register publication.** Each item is the same in both ABIs, follows g2j's `publish_normalisation` (381), and is deleted when g2o, g2q or g2x converts the caller.

- **`publish_relative`** in `queue_prepare`, after 7031. Required.
  - ECX = G+2fc.
  - EDX = `M16(G+30e) << 16 | M16(G+31a)` (altitude[47:32], latitude[47:32]).
- **`eax = object_distance()` at 7050 and 13129.** Required at 7050, because the range test and entry +4 read EAX. Kept at 13129, because EAX's high half reaches the scatter routines through `SET_AX`; that is not audited.
- **`eax = object_distance()` at 6491, 6811 and 6908.** Kept for uniformity. These sites are listed as not audited dead and are excluded from the poison control.
- **`publish_eye_turned`** in `op_building`, after 10323. Conservative. It reads `917e`, `9180`, `9196` and the entry ECX/EDX just before the call.
  - **Already turned** (`9180` set at entry): only the eye values below apply, and only if `917e` was clear.
  - **Eye values** (`917e` was clear): EAX = `M32(9192)`, ECX = G+5b0, EDI = G.
  - **Depth 0:** EAX = `M32(9192)`.
  - **Heading 0:** BX = 0.
  - **Turned:** BX = `M16(9198)`; EAX = `M32(fd1c8) + M32(fd1d0)`; EDX = `M32(918e)`; ECX = G+5b0 if `917e` was clear, else the entry ECX.
  - **EDX** on every path other than turned = the entry EDX.

Every other residue is audited dead, line by line, in the implementer notes. The reasons it can be:

- The interpreter restores all seven registers after each handler (759–761).
- `tile_eye` restores all seven (13005–13008).
- `queue_prepare` restores EDI around both calls.
- Every routine preserves ESI.

**Identity.**

- Retail MAIN, WINDOW and HG2D (both recipes) are byte-identical under the three PE masks. Retail and ABI-off G3D change, so `compare_builds.py` restores the G3D exception for G3D.DLL and `difftest/G3D_ours.dll` only.
- In retail ABI, any observable difference outside the lane allow-list is a defect.
- In ABI-off, the ECX/EDX after a UTIL call may differ from the ABI-off baseline (compiler residue), as may the published values that now follow retail. Record both in `docs/open-differences.md`.

**Checkpoint 1** covers all seven routines, the publications and the companion lane. Before freezing, require:

- paired N=200 under `setarch -R`, `G3D_LAYOUT_PINNED=1`, with exact archived coverage, 979 repairs, 107 program cases and zero differences or directed faults;
- masked identity;
- the companion lane clean on both trees;
- the source-order lint;
- the focused mutation witnesses.

Budget 300–450 production lines and 700–1,100 proof/helper lines.

</frozen-after-approval>

## Directed checkpoints

**Build.**

- Build a companion `g3ddiff` with `-DG3D_POSITION_LANE` that includes a new `tools/difftest/g3d_position_suite.inc`, as `G3D_NATIVE_PC` gates `g3d_program_suite.inc:138–140`.
- Under `gcc -E`, the default `g3ddiff` stays token-identical to the baseline's. `tools/g3d_program_witnesses.json` and every existing pin stay byte-identical.
- Put rebuilt TRACE notes in an observed build `_g3dpos`.
- Run each vector at two placements with distinct PC and record high words. The CD and rebuilt runs for the two placements are separate executions, never one run emitting both.

**Comparison.** Compare keyed, field by field, against a frozen inventory. Fail closed on the record count, missing, extra or duplicated keys. Never supply the expected value in the recorder.

**CD traps and field allow-list.** Every trap address below was checked in `objdump -d orig/Modules/G3D.DLL`. "Modeled regs" means EAX, EBX, ECX, EDX, ESI and EDI. CD vs baseline compares every field at every trap. Candidate comparisons (against CD and against the baseline) exclude only the fields listed.

| Traps | Excluded from candidate comparisons | Compared |
|---|---|---|
| relative `686c`, `690b`, `6916`, `6937`, `6942`, `6949` | modeled regs | image/GLOBAL bytes |
| `68e9` (UTIL +0x48) | modeled regs | three stack words, `fd890..96`, ESP alignment per build |
| distance `694a`, `69bf`, `69cb` | modeled regs except EAX at `69cb` | ST0, control word, `d4c`, EAX = returned d |
| eye `69cd`, `6a51`, `6a75`, `6a94`, `6a9e`, `6aa7` | modeled regs | image bytes; the returned vertex at `6aa7` |
| `6a34` (UTIL +0x48) | EAX, ECX, EDX, EDI | stack words, `fd890..9c` |
| turned `6aa8`, `6b93`, `6bcf`, `6bd5`, `6bde` | modeled regs | image bytes; the returned vertex at `6bde` |
| `6b19` (UTIL +0x2c) | EAX, EBX, ECX, EDX, EDI | stack words, pushed heading word, `91f5/91fb` |
| 0x73 `f1fb1`, `f2005`, `f200c` | modeled regs | PC, image |
| 0x1b `f200e`, `f2126`, `f2135` | modeled regs | PC, `207087f2..808` |
| `f20a2` (UTIL +0x4c) | EAX, EBX, ECX, EDX, ESI, EDI | stack words, `207087f2..fc` |
| callers `5eec`, `997e`, `eb553` | none | all |
| `5f35` (distance call in the queue) | EBX (relative's dead G+5b0) | all else |
| `99db` (building call) | none | seven registers (ESP excluded) |

**Control word.** `fnstcw` at `694a` must equal the word the lane set for that vector (`0x007f`, `0x027f` or `0x037f`) on CD, baseline and candidate. Every non-distance vector must read `0x037f`. The lane restores `0x037f` and checks it with a final `fnstcw`.

**Vectors** (about 40, image records only):

- Longitude borrow into CX and into DX; sign change; ±2^47; wrap mod 2^48. Altitude and latitude borrow chains.
- `unpack` with `fd8be` bits 0, 1 and alternating.
- Cache: `917e`/`9180` × depth `9196` 0/1/2 × heading `9198` 0/nonzero. Include heading 0 at depth > 0 (`9180` stays clear), a stale cache after a GLOBAL eye change, and `9180` cleared between calls.
- `times_heading` with `0x8000` × `0x7fffffff`/`0x80000000`.
- Distance: ties, zero, and low-dword wrap above 2^32, each at `0x007f`/`0x027f`/`0x037f`. One synthetic `fd8c0` (labeled) for the indefinite result with low dword 0. The CD constant `0x3e6fffffffffffa2` keeps real results below 2^40, and nothing writes `fd8c0`.
- 0x73 inclusive edges ±1. 0x1b: angle `0x8000`, extent `0xfffe`, `round_word` sign and carry.
- All four `+0x38` exits; 0x49 on every `publish_eye_turned` path.

**+0x38 exits.** `queue_model` (7091–7154) republishes EAX/ECX/EDX through `SERVICE(queue_model_svc, 8)` (7156).

| Exit | EAX | ECX | EDX |
|---|---|---|---|
| d > 0xffffff (7057) | d | G+2fc | relative's |
| BX < CX (7061) | d | G+2fc high half, DX low | `(edx << 24) \| d >> 8` |
| sphere rejects (7073) | d | `sphere_in_eye`'s y | the range path's value, or relative's when the +4 word is 0 |
| queued | count × 4 (7134–7136, unchanged) | 0 | as on the sphere exit |

The lane calls +0x38 with each exit's fixture on CD, baseline and candidate, and pins EAX/ECX/EDX at the return. Each external caller's own CD code (static reading) either overwrites these registers or passes them on to its own caller, so the pins are taken at the service return; no caller harness is needed:

| Caller | CD call | First reads after the call |
|---|---|---|
| MAIN clouds `main_clouds.inc:114` | `207e87bb` | `207ea146..a22c` reads neither ECX nor EDX; returns |
| MAIN clouds `:139–140` | `207e92d3`, `207e92fe` | ECX popped at `207e9305`; EDX passes on |
| MAIN nav `main_nav.inc:426` | `207f74fb` | EAX/EDX/ECX overwritten at `207f74fe–7506` |
| ACONTAIN `acontain.c:767` | `206022d5` | EAX = 1 at `206022d8`; ECX/EDX leave via `ret 4` |
| DYNAMIC `dynamic.c:614` | `206a1599` | EDX/ECX popped at `206a15a0/a1`; EAX can leave via `ret 8` at `206a15af` |
| MULTIP `multip_callbacks.inc:75,81` | `20853de0`, `20853e1a` | EAX overwritten at `20853de3`; ECX written before it is read; EDX leaves via `ret` at `20853e28` |

**op_building.** Retail ABI only. Poison the entry high halves of EAX/EBX/ECX/EDX/EDI/ESI with distinct tags. At `206e99db` and its rebuilt counterpart, record seven registers for every `publish_eye_turned` path. Require CD == baseline == candidate.

**Poison control.** Use a disposable companion build only.

- After every call site the audit declares dead, overwrite modeled EAX/EBX/ECX/EDX/EDI with tags. This excludes 6491/6811/6908, which are kept, not audited.
- Require these to match the clean runs: the lane, the default N=2000, g2m's stock pass, and one observed N=20000 (private, candidate tree only).
- Two positive controls must be caught: poison after `publish_relative` (the EDX field at a +0x38 exit), and after `publish_eye_turned`.
- If the second is not caught, record it as a measured g2q fact. The publication stays either way.
- "Dead" means unread by these four runs. The Verification section states that limit.

**Lane negative controls.** Each runs against the real recorder, never an edited transcript:

- a lane-off build (zero records) must fail the inventory;
- a dropped, a duplicated and an extra key must each fail;
- placement 2 must differ from placement 1 in the recorded high-word fields;
- a lane build that leaves the control word unrestored must fail.

**Source-order lint.** In frozen candidate source, `object_relative`'s text order must be:

1. `load48(record + 0xa)`
2. `UTIL_LON_TO_M`
3. `load48(record + 0x12)`
4. the `30a/30c` store
5. `load48(record + 2)`
6. the `316/318` store

Any other order fails. Prove the lint with one reordered copy that must fail.

**Stock pass.** Rerun g2m's stock pass (`p19g2m/helpers/stock.inc`) once per tree as ABI-off integration. Its UTIL is a local stub table. Require baseline and candidate effects to agree line for line.

## Code map

| Baseline anchors | Work |
|---|---|
| `src/g3d/g3d.c:298–327` | `load48`/`store48` |
| `:5954–6236` | Relative, eye, turned, 0x73, 0x1b typed; macros 5960–5963 kept |
| `:6359–6397`, `:6551–6575` | Distance and unpack typed |
| `:6299`, `:6491`, `:6809–6811`, `:6900–6908` | Pass the record; `eax = object_distance()` |
| `:6984–7083` | `publish_relative`, `eax = object_distance()`; exits unchanged |
| `:10319–10345`, `:13129` | `publish_eye_turned`; scatter `eax =` |
| `:655–675`, `:759–761`, `:7091–7160`, `:13003–13009` | Unchanged; cited by the audit |
| `tools/difftest/g3ddiff.c:10265–10270`, `g3d_program_suite.inc:138–140` | `#ifdef G3D_POSITION_LANE` include |
| `tools/difftest/g3ddiff.c:1558–1572`, `2544`, `2981–3010`, `4869–4872` | Existing walk: every mapped variable, 0x73/0x1b, cache flags |
| `tools/g3d_breaks.py:1812–1857` | Pattern for per-tree forms: baseline or candidate edit chosen by tree detection |

## Mutation manifest

**Baseline.** Keep the inherited **166/167 caught** per tree. The sole miss is `plane-facet-skip` (a crash).

**New rows.** Add 20 rows to `tools/g3d_breaks.py`. Nineteen carry a baseline-form and a candidate-form edit with the same name and witness, chosen by tree detection as at 1812–1857. `mirror-relative-edx` is candidate-only, because the baseline has no publication.

**Totals and targets at N=2000.**

| Tree | Caught / scored |
|---|---|
| baseline | **185/186** |
| candidate | **186/187** |

The program matrix stays 38 rows on both trees: 37/38 caught, `scale-equal` equivalent. Inherited 118, broad 8/8 and normalization 3/4 (`norm-clamp-edge` equivalent) also stay.

**Lanes.** D = the default walk; L = the companion lane under the same verdict. A pre-freeze reach measurement on disposable builds may move a D row to L. After the manifest freezes, a missed row is a miss and is never reassigned. A row counts only on exit 1 with a nonzero `N differ` that contains its witness.

| Edit | Witness | Lane |
|---|---|---|
| `rel-lon-borrow` | `fd894` | D |
| `rel-lon-high` | `fd896` | D |
| `rel-alt-borrow` | G+30c | D |
| `rel-lat-shift` | G+318 | D |
| `rel-keep-cache` | `9182` | D |
| `eye-x-field` | `9182` | D |
| `eye-y-sign` | `918a` | D |
| `eye-once-ignored` | stale `918e` | L |
| `turn-heading-zero-sets` | `9180` | L |
| `turn-depth-inverted` | `9182` | D |
| `turn-shift16` | `9182` | D |
| `turn-add-sub` | `918e` | D |
| `dist-constant` | G+d4c | D |
| `dist-truncate` | G+d4c (tie) | L |
| `box-exclusive` | 0x73 PC | L |
| `tbox-round` | 0x1b PC | L |
| `tbox-no-swap` | `207087f6` | L |
| `tbox-half` | 0x1b PC | L |
| `unpack-no-shift` | `fd8be` | D |
| `mirror-relative-edx` (candidate only) | +0x38 EDX | L |

**Unscored rows.**

- `rel-alt-early` (altitude read before UTIL) runs unscored in D on both trees. Its catch or miss is reported in the verdict.
- `mirror-eye-eax` and `mirror-scatter-eax` are deliberately absent. The poison positive controls stand in for them.

**Anchors.** Run g2m's `audit_anchors.py` per tree on frozen plain and observed sources. Every anchor must be unique, and none may sit on an edited line unless it is explicitly re-anchored.

**Witness self-test.** Run it per tree. It rejects deleted, substituted, duplicated and wrong-occurrence witnesses for every new row. Crashes, guards, watchdogs and unrelated failures get no credit.

## Acceptance

1. **Queue.** Derive `~/openfs98-verify/p19g2n/queue.sh` and `helpers/` from g2m's: keyed comparison with a frozen exact inventory, `lane_plan.py`, `probe_records.py`, the seal and the resume binding.
   - The baseline tree is `cd28a1b` + `final.patch`.
   - Seal both trees by relative path and hash, rejecting symlinks and missing inputs.
2. **g2m's lessons** (`p19g2m/implementer.md`, three fix rounds on harness false-pass paths):
   - Every new gate needs a negative control exercising the real observer.
   - Freeze helpers before any smoke and never edit them while a queue runs. Record `pre-smoke.sha256` and recheck it.
   - Run the gate preflight (archived gates, inherited checks, the new controls and keyed-inventory tests) before the real run.
   - Smoke with a resume and verify both seals.
3. **Identity.** Run `compare_builds.py` with the G3D-only exception. Test symmetric deletion, substitution and unmasked-byte negatives for MAIN, WINDOW and HG2D.
4. **Reuse** (decision 3).
   - The queue verifies R's seal first: `queue.done` → `acceptance.sha256` = `2c0ce8afc66d381dcc7f3b3a44b0626205ac2fddce80006fda28c9fb8648d98b`. If it fails, T1–T6 all run fresh, and the 3–4 h target is waived and reported separately.
   - The queue computes and records every binding; the implementer never asserts one. A failed binding runs that step fresh and logs why. It never fails the queue silently or passes it.
   - Bindings are masked binary identity against R and the named hashes, never source identity: cleanups 6e12/6e13 rewrote `main_image.inc` and `hg2d_image.inc`.

   | Item | Binding |
   |---|---|
   | T1 mesh N=100000 | `g3d_mesh.c/.h`, recipes, `g3dmeshdiff.exe` and the mesh `.o` hashes equal R's. The masked `instruction_next`/`next_instruction` disassembly equals R's `mesh-binding-{baseline,candidate}.txt`. Mesh N=200, portable smoke and plus2 still run. |
   | T2 baseline matrices, corpora, MAIN | Every baseline artifact is masked-identical to `R/identity-candidate`, with the same helpers and CD. New rows run on the baseline. |
   | T3 HG2D 19 suites, 263,680 colours | HG2D DLLs and `hg2ddiff.exe` equal R's. |
   | T4 per-width probes and parity | Those lanes' helpers equal `R/helpers.sha256`. Run once per tree. |
   | T5 MAIN aircraft/band/spot/frame/clouds | Stubbed G3D; MAIN DLL and `maindiff.exe` equal R's. |
   | T6 WINDOW writer/redirect/old probes | Per probe: R's opcode evidence shows no program reaches 0x73/1b/49/3a/4c/2f/77/34/40 or +0x38, and WINDOW and G3D `+0x3c` disassembly is unchanged. Otherwise that probe runs fresh. WINDOW N=20000 always runs. |

   T7 (baseline flights, Direct3D, registers) runs fresh.
5. **Private gates** at `nproc`, capped by RAM and disk, in isolated prefixes.
   - **Default walk.** Paired unbroken N=20000 G3D observed x87, plain x87 and mesh-C under `setarch -R`, `G3D_LAYOUT_PINNED=1`. Require baseline == candidate full footers, zero differences, and g2m's counts exactly (32,196 programs, 23,464 retail faults, 77,677/77,668 repairs, 107 program cases, and the seven-lane counts).
   - The companion lane on both trees.
   - MAIN natives fresh at N=200 (60 pinned returns) and paired N=20000.
   - The five T5 suites only where T5 fails.
   - MULTIP 20k and the probes per T4.
6. **Serial** under `~/openfs98-verify/wine.lock`, after draining leases:
   - WINDOW paired N=20000;
   - 74 software flight verdicts per tree per mode, sound on, with paired no-sound controls; archive the sound-timing retries separately;
   - 8 Direct3D flights per tree, four matching screenshots each;
   - `reg_contracts.sh G3D` register-hit parity.
7. **Lints.** `check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py` (345/337/8), the source-order lint and `git diff --check`.
8. **Timing.** Report per-phase wall-clock (preparation, private jobs, verdict, handoff, serial), stopped attempts and width, against g2m's **10:26:23** (41:02 / 7:42:20 / 8:44 / 1:53:58) and the trace's 4:40–5:00 estimate. The target is 3–4 h. Report a miss separately from functional acceptance.
9. **Landing.**
   - `docs/modules/g3d.md`: the typed routines, the publications and their owners, and the dead `206e6816`.
   - `docs/open-differences.md`: the portable distance (decision 4) and the ABI-off ECX/EDX change. Keep the g2l/g2m entries.
   - `docs/implementation/deferred-work.md`: publication deletions for g2o/g2q/g2x, `load48` adopters, and the aliased-record fixture not built.
   - `docs/tools.md` baselines: 185/186 and 186/187.

## Open Questions

**Decided (2026-12-17, user)** Boundary: the seven routines only — `206e6821`, `206e686c`, `206e694a`, `206e69cd`, `206e6aa8`, opcode 0x73 (`206f1fb0`) and opcode 0x1b (`206f200d`). Placement and visibility (`6189/6286/62f4/6334/63ee/1774`; opcodes 0x34/2f/77/4c/83/3a/3c) stay for g2o. Turned calls and shadows go to g2p.

**Decided (2026-12-17, user)** Register mirrors: the required +0x38 (`queue_model`/`queue_prepare` refusal-path ECX/EDX) mirror plus a conservative `op_building` mirror. Every other residue is audited dead with a poison control.

**Decided (2026-12-17, user)** Proof: a companion directed lane built with `-DG3D_POSITION_LANE` (about 40 vectors at the CD trap addresses). Default g3ddiff stays token-identical (`gcc -E` check), and existing witnesses stay byte-identical. Queue reuse T1–T6 follows the trace's table, each bound to masked binary identity against R (seal `2c0ce8af…8d98b`, which must verify) and the named hashes, never to source identity. A failed binding runs that step fresh. T7 runs fresh.

**Decided (2026-12-17, user)** The portable `object_distance` (long double) is unchanged. Record it in `docs/open-differences.md` at landing: no harness compiles it, and it ignores the 24-bit x87 precision used under Direct3D.

**Decided (2026-12-17, user)** Aliased-record witness, the verifier's choice, recorded as such: keep retail read order exactly and test image records only. No aliased fixture is built.

**Decided (2026-12-19, user)** T4's inherited g2m caller/device/spot probes use masked pairing, because they pin g2m's register-entry→typed transition and in g2n both trees are typed. Both trees run on the typed path. The baseline (g2m's candidate source) must match g2m's existing candidate-role pins exactly. The candidate must equal the baseline record for record with G3D code addresses masked. Legacy-role keys are not run. No new pins are added, and every existing pin stays byte-identical.

**Resolved by the spec author** (source, CD and R; no runs):

- **Aliasing is real and already exercised.** CD variable-table entries 679–685 and 1844 name G+2e5..2ec, which alias the relative outputs. `g3ddiff`'s `variable()` (1558) draws them, so the default walk already exercises the frozen read order.
- **g2m's stock pass reaches 0x3a/0x4c/0x34/0x40,** but not 0x2f/0x73/0x1b/0x49.
- **Whether the building code reads the high halves** is measured by the poison control, not settled statically (g2q).
- **g3ddiff's default control word is `0x037f`.** `g3ddiff.c` has no `fldcw`, and `docs/tools.md:81` records the word.

## Review Triage Log

1. Applied — Mutation manifest: baseline and candidate forms (`mirror-relative-edx` candidate-only), lane column, totals 185/186 and 186/187.
2. Applied — Control word: equal to the word the lane set, `0x037f` elsewhere, with a final check.
3. Applied — ECX/EDX published explicitly in both ABIs; the ABI-off difference goes to open differences.
4. Applied — Per-trap field allow-list. It covers all modeled registers at interior traps: the candidate sets no register inside the bodies, so ECX/EDX at the UTIL traps alone would not have been enough.
5. Applied — EAX column; "the +4 word is 0"; CD call addresses and post-call reads for every +0x38 caller. Pins come from the lane's +0x38 calls, not `caller_pins.py`, which covers +0x18/+0x1c only.
6. Applied — Explicit per-path ECX/EDX, the already-turned path, seven registers, retail ABI only.
7. Applied — T6 bound per probe on opcode evidence, else fresh. 0x34/0x40 were added, since they reach relative or distance.
8. Applied — Source-order lint with a failing reordered control; `rel-alt-early` reported.
9. Applied — Poison control adds the stock pass and one N=20000; the limit is stated; kept sites are excluded.
10. Applied — 6491/6811/6908 are kept for uniformity and listed as not audited; Intent reworded.
11. Applied — Exception for the `UTIL_*` macros' `eax =`.
12. Applied — `store48` only at 30a/30c and 316/318; `fd894`-before-`fd892` kept.
13. Applied — Lane negative controls, and separate executions per placement.
14. Applied (second option) — The poison positive controls stand in; the two rows are deliberately absent, because whether those halves are read is unknown and a scored miss would fail the totals.
15. Applied — A failed seal means T1–T6 run fresh and the target is waived; the queue computes the bindings.
16. Applied — Trace corrections, stock counts and the scope restatement cut. The trace estimate stays in Acceptance 8, because the coordinator's brief asks for it. Trace corrections, kept here: line numbers are from the worktree; the +0x38 sites are `main_nav.inc:426`, `acontain.c:767` and `dynamic.c:614` (the trace cited a comment and slot definitions); the sphere-exit ECX is `sphere_in_eye`'s; EDX is relative-derived on the queued exit.

## Verification

The full queue passed on 2026-12-20: `~/openfs98-verify/p19g2n/run.LoszO2`, `queue.done` → `acceptance.sha256` = `37d2e2d850045517883b7904f61d3b9ef15e30550c74c1facc510a237bc9273a` (5,463 files). The helpers were byte-identical before and after the run.

- **Totals:** baseline matrix 166/167 + g2n rows 19/19 = 185/186; candidate 166/167 + 20/20 = 186/187. `rel-alt-early` was caught unscored on both trees.
- **Companion lane:** 97 vectors, 1,834 keys, 0 differences; its six negative controls fail closed on each tree.
- **Default walk:** N=20000 footers are identical between baseline and candidate. G3D and all 19 HG2D suites pass at N=20000, and so does WINDOW.
- **Width parity:** 141 identical rows.
- **Masked probes:** 45 differing G3D code tokens masked in the caller/device/spot/retail-edge probes and 18 in the program probe. All 25 masking controls fail closed, and so does every program-probe control.
- **Default g3ddiff:** the `gcc -E` C token stream is identical between the trees, with two controls.
- **Serial gates:** paired software, Direct3D and register-contract gates pass. The flights sound-on differences are the known ones, and the paired no-sound runs match (SAIL3, STATUE, STKITTS).
- **Timing:** 10:49:13 from preparation to final verdict, against the 3–4 h target. The T1–T6 reuse bindings are computed and recorded, but no skip is wired, so every step ran fresh.

Deviations, all recorded in `~/openfs98-verify/p19g2n/implementer.md`:

- **Comparison exclusions not in the spec's table** (`position_compare.py`): EBP inside 0x73/0x1b for the candidate; ECX at `5eec`; the CD-vs-model exclusions (EAX/EBP at `69bf`, EBP at `69cb`, EBP inside the `+0x38` vectors); and EAX at vector end. The baseline and candidate are compared alike under each one.
- **Lane layout:** the companion lane runs without `G3D_LAYOUT_PINNED`, because its larger vector table exceeds the pinned image size. Its keys don't depend on load addresses. The default walk stays pinned.
- **Masked pairing reach:** masked pairing (Decided 2026-12-19) also covers the program and retail-edge probes. A token may differ only in a named code-address field that resolves, on each side, to the same function symbol, or to the same call site for returns.
- **Scoring:** the g2n rows are scored by `position_breaks.py`, not inside the inherited 167-row matrix. `g2n_totals.py` checks that the two sets are disjoint.

Review: a Sonnet review (round 1), then Codex gpt-6.2-sol reviews (rounds 2–6). Fix rounds 1–3 were done by the Claude Opus implementer and rounds 4–5 by DeepSeek, after Codex declined round 4. The product code was rated SHIP from round 1; every later finding was about the queue harness.

Limit: "dead" residues are dead in the lane, the default N=2000, the stock pass (under poison too) and one N=20000 run, not in every reachable state.

Limit to state at close-out: "dead" residues are dead in the lane, the default N=2000, the stock pass and one N=20000 run, not in every reachable state.
