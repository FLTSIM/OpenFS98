---
title: 'Story 1.9, slice g2o: G3D''s object placement and visibility routines pass typed values'
type: 'refactor'
created: '2026-12-20'
status: 'done'
baseline_commit: 'f2532b81bc90c8a785a2f19c1a48440d876a754a'
route: 'dispatch'
review_loop_iteration: 3
context: ['{project-root}/OpenFS98/docs/implementation/spec-1-9g2n-g3d-geographic-position-and-basis.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's object placement and visibility code still moves its inputs and results through the register-model globals (`eax`, `ebx`, `ecx`, `edx`, `esi`, `edi`, `ebp`, `SET_*`). That covers six routines, their helper `eye_row`, and seven opcode handlers (eleven rows in the scope table). g2n also left three `eax = object_distance()` publications whose callers this slice converts.

**Approach:** Give the six routines typed parameters and return values, rewrite the seven handlers with locals, and delete the three publications. Keep exactly two register mirrors, because unconverted callers read them: CX after `eye_from_offsets` (the tile scatter, g2s) and AX after `sphere_in_eye` (`queue_prepare`, g2x).
- Every image and GLOBAL read and store stays in retail order.
- Retail MAIN, WINDOW and HG2D stay masked-identical.
- Deliver one checkpoint and one integrated acceptance run.

## Boundaries & Constraints

Implement in `~/source/OpenFS98-19g2o` and keep evidence under `~/openfs98-verify/p19g2o`. The baseline is main `f2532b8`, with 1.9g2n committed. The source is the [trace](/home/steve/openfs98-verify/p19g2o/trace.out). Addresses are CD virtual addresses, and G denotes GLOBAL. R denotes g2n's full run, `~/openfs98-verify/p19g2n/run.LoszO2`, with seal `37d2e2d850045517883b7904f61d3b9ef15e30550c74c1facc510a237bc9273a`.

**Scope: exactly these routines and handlers (in `src/g3d/g3d.c`).**

| CD | Ours | Typed form |
|---|---|---|
| `206e6189` | `object_from_queue` 6436 | `void object_from_queue(uint32_t offset)` |
| `206e6286` | `place_object` 6688 | `int place_object(fs98_addr position, uint32_t scale)`, 1 = not drawn |
| `206e62f4` | `object_tests` 6659 | `int object_tests(void)`, reading the program at `esi` |
| `206e6334` | `object_eye` 6592 | `int object_eye(void)` |
| `206e63ee` | `eye_from_offsets` 6555 | `uint32_t eye_from_offsets(void)`, returns n; keeps the CX mirror |
| `206e1774` | `sphere_in_eye` 6501, `eye_row` 6478 | `uint32_t sphere_in_eye(uint16_t radius)`, returns 0/1/2; keeps the AX mirror. `eye_row` takes G explicitly |
| `206e6606` 0x34 | `op_object_scale` 6313 | locals; the `bsr`-zero quirk and the 5-bit shift count stay exact; still reads AX from the unconverted `sphere_in_view` |
| `206e6260` 0x2f, `6bdf` 0x77, `6494` 0x4c, `6c28` 0x83 | `op_object`, `op_object_ground`, `op_object_var`, `op_object_again` 6727–6777 | locals |
| `206e64ed` 0x3a, `658a` 0x3c | `object_check` 6785 | locals; the G3D-4 one-shot exchange (kept retail bug) stays exactly |

- **Always:**
  - Delete `eax = object_distance()` at 6396, 6710 and 6807, keeping `(void)object_distance()` for its G+d4c store.
  - Keep 6961 (g2x) and 13069 (g2s).
  - Each mirror is a named helper in g2n's `publish_relative` style. It is the same in both ABIs, and the comment names the owner that deletes it.
  - Every other register residue is audited dead in `implementer.md`, per routine and per caller. Three unconverted paths are mandatory, each with a poison of EAX/EBX/ECX/EDX/EDI after the call:
    - the tile caller at 13178, through `grid_cells` (`206eb17d`) before EDI is reloaded;
    - the tile caller at 13464, through `tile_mode_22`/`tile_texture` (`ebx = AX` and `SET_BX`; is EBX's high word read?);
    - `queue_prepare` after the 6981 call (EBX and ECX are not restored there).
  - If the audit finds any residue read, add a named mirror for it like the two above, record it, and tell the verifier. Never leave it unpublished.
  - The program pointer stays the `esi` global: a read-only input to `place_object`, `object_tests`, `object_check` and the handlers, as the interpreter sets it. The handlers do not change its meaning.
- **Never:**
  - Touch `queue_prepare`/`queue_model` (g2x), `op_building` (g2q), turned calls or shadows (g2p), or the tile callers (g2s).
  - Change retail-ABI behaviour.
  - Change existing pins or witnesses to pass.
  - Edit helpers while a queue runs.

**Decided (2026-12-20, user)** Queue reuse is wired. T1 (mesh N=100000), T3 (HG2D 19 suites), T5 (MAIN stubbed-G3D suites) and T6 (WINDOW writer/redirect/old probes) are skipped only when the queue itself computes masked binary identity against R and the named hashes match. R's seal must verify first. A failed binding, or a failed R seal, runs that step fresh and logs why; it never fails the queue silently or passes it. The skip logic gets negative controls: a tampered R seal is refused, and a changed bound artifact runs fresh. The target is about 4–5 h.

**Decided (2026-12-20, user)** Two acceptance errata, intent unchanged:
- The CX mirror is caught at `eb106`, in `tile_scatter_grid` (13178), which reads CX. `ea9d0`, in `op_tile` (13464), discards it and is recorded as unread. The Mirrors criterion had the two addresses swapped.
- The g2o baseline tree already carries g2n's `mirror-relative-edx` row, which was candidate-only before. The baseline target is therefore (186+N)/(187+N), which is 201/202 with N=15.

**Decided (2026-12-20, verifier)** These follow from the trace and g2n precedent, and the user would not see them in the result:
- the mirrors stay inside the typed bodies, as named helpers;
- the companion lane grows inside `tools/difftest/g3d_position_suite.inc` with new kinds, under the same `-DG3D_POSITION_LANE`;
- `object_distance` is called as `(void)object_distance()`.

</frozen-after-approval>

## Code Map

- `src/g3d/g3d.c`:
  - **In scope:** 6313–6832, holding the six routines and seven handlers, with `eye_row` at 6478.
  - **Mirror readers:** 6981 (`queue_prepare`: `in = AX` after `sphere_in_eye`) and 13178 (tile: `if (CX == 0)` after `eye_from_offsets`). The tile caller at 13464 discards the value.
  - **Reuse:** `load48`/`store48` and the typed `object_relative`/`object_distance`, all from g2n.
  - **Don't change:** `queue_prepare`, `op_building`, the tile code, or `sphere_in_view` (`206e3d21`).
- `tools/difftest/g3d_position_suite.inc`:
  - add kinds `POS_OBJECT`, `POS_SCALE`, `POS_SPHERE`, `POS_EYE_OFFSETS` and `POS_CHECK`, about 40 vectors;
  - raise `POSITION_MAX_VECTORS` to 160 and keep the `exit(3)` guard;
  - add the trace's §D CD traps, including the mirror witnesses at `5f6c` and `ea9d0`/`eb106`.
- `tools/g3d_breaks.py` -- about 17 new rows (trace §D). Each has baseline and candidate forms, except `mirror-*`, which is candidate-only. Each row has a lane (D or L) and a named witness.
- `~/openfs98-verify/p19g2n/helpers/` -- the queue to derive from: masked pairing, `position_*`, `g2n_totals.py`, `preprocess_identity.py`, `poison*.py` and `reuse_plan.py`.

## Tasks & Acceptance

**Execution:**
- [x] `src/g3d/g3d.c` -- type the routines and handlers as in the scope table; add `publish_eye_offsets_cx` and `publish_sphere_ax`; delete the three publications -- do this first, then the checkpoint.
- [x] `tools/difftest/g3d_position_suite.inc` -- add the new lane kinds, vectors and traps. Re-measure the inventory on clean builds and freeze it, together with its six negative controls -- this is the directed proof.
- [x] `tools/g3d_breaks.py`, `tools/check_break_verdicts.py`, `tools/break_selection_snapshot.json` -- add the new rows. Declare their tables. Append only the new default ids, so the existing prefix stays unchanged.
- [x] `~/openfs98-verify/p19g2o/queue.sh` + `helpers/` -- derive from g2n's. The new rows' totals are checked by a `g2n_totals`-style gate. Reuse is wired per the user's decision, with T1's binding covering everything the g2n spec listed (recipes, `.o` hashes, masked disassembly), not only `g3d_mesh.c/.h`.
- [x] `docs/modules/g3d.md`, `docs/open-differences.md` (only if a difference arises; g2n's ABI-off ECX/EDX note stays unchanged), `docs/implementation/deferred-work.md` (the two mirrors and their owners), `docs/tools.md` (baselines) -- these are landing docs.
- [x] `~/openfs98-verify/p19g2o/implementer.md` -- running notes, the dead-residue audit and the poison results.

**Acceptance Criteria:**
- **Checkpoint:** Given both trees under `setarch -R` and `G3D_LAYOUT_PINNED=1`, when paired N=200 runs, then there are zero differences or directed faults, with 979 repairs, 232 retail faults and 107 program cases (g2n's checkpoint).
- **Default walk:** Given the full queue, when the default walk runs paired at N=20000 (observed x87, plain x87 and mesh-C), then baseline == candidate on the full footers, and the counts hold exactly: 32,196 programs, 23,464 retail faults, 77,677/77,668 repairs and 107 program cases.
- **Lane:** Given the extended lane on CD, baseline and candidate, when it runs, then every key is in the frozen inventory and there are 0 differences. The inventory includes the mirror witnesses at `5f6c`, `ea9d0` and `eb106` and the `bsr`-zero/shift vectors at `666b`. The g2n keys are byte-identical before and after the table resize. Its negative controls (lane switched off, dropped key, duplicated key, extra key, unmoved placement, control word not restored) fail closed on both trees.
- **Mirrors:** Given poison written after each mirror, when the lane runs, then it catches both at `5f6c` and `ea9d0`. `eb106` (13464, value discarded) is recorded as unread, not caught. The walk's catch or miss is recorded as a g2s/g2x fact. Every poison script exits nonzero if it hit zero sites, if a subprocess failed or a transcript is missing, or if an expected catch did not happen. Given poison at every audited-dead site, when the lane, default N=2000, g2m's stock pass and one N=20000 run, then all are unchanged.
- **Mutation rows:** Given the frozen manifest of N baseline rows plus the `mirror-*` rows (candidate-only), when it is scored, then every new row is caught with its witness. The targets are baseline (185+N)/(186+N) and candidate (186+N+M)/(187+N+M), where M is the number of mirror rows. A totals gate keyed by row id counts each row exactly once. A D row may move to L only before the freeze, and N and M are fixed at the freeze.
- **Inherited probes:** Given g2n's masked pairing (named, anchored fields only, resolved per side by function symbol and call site), when they run, then all 25 of its controls fail closed, including the equal-but-invalid pairs. The masked-token counts are 45/18, or any change is explained. Any new trap-keyed field gets per-side wrong-value and equal-but-invalid controls.
- **Identity:** Given `compare_builds.py` with the G3D-only exception, then retail MAIN, WINDOW and HG2D are masked-identical, with symmetric negatives. The default `g3ddiff` stays C-token-identical under `gcc -E`, with its controls.
- **Serial:** WINDOW paired N=20000; 74 software flight verdicts per tree per mode, with paired no-sound controls; 8 Direct3D flights per tree; `reg_contracts.sh G3D`.
- **Lints:** `check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, the source-order lint, and `git diff --check`.
- **Reuse:** Given the full queue, the reuse log shows each of T1/T3/T5/T6 bound or fresh with its reason. Both reuse controls behave: a tampered R seal is refused, and a changed bound artifact runs fresh.
- **Process:** freeze the helpers before smoke and recheck them after. Smoke and resume must both verify their seals. Report timing per phase against g2n's 10:49:13, and report a miss separately from functional acceptance.

## Implementation Notes

Running notes, the dead-residue audit and the poison results are in `~/openfs98-verify/p19g2o/implementer.md`. DeepSeek wrote the code and fix round 1; Sonnet did fix round 2 and Opus 5.6 fix round 3. Codex gpt-6.2-sol reviewed each round except the one it declined, which Sonnet reviewed.

## Verification

The full queue passed on 2026-12-22: `/media/steve/Data/openfs98/p19g2o/run.xSfrN9`, `queue.done` -> `acceptance.sha256` = `2aeb7ef41bf75716883b77522032d0bf891829266242a6d46ede97d708dcbf3f` (5,465 files, re-verified).

- **Totals:** baseline matrix 166/167 + new rows 35/35 = 201/202; candidate 166/167 + 38/38 = 204/205. The sole miss on both trees is the known `plane-facet-skip`.
- **Companion lane:** 133 vectors, 2,428 keys, 0 differences; g2n's keys are byte-identical.
- **Flights:** ANTILLES, LSVHIGH, STKITTS and SYDNEY differed with sound and matched without it.
- **Reuse:** the T1, T3 and T5 imports were used; T6 ran fresh because `window-opcode-evidence.txt` was missing.
- **Timing:** 09:15:24, on a machine shared with other tests, against 10:49:13 for g2n.
- **Landing:** tested on f2532b8 and merged onto 7272b5a. `src/g3d`, the lane and the rows equal the tested files; only `docs/` and `tools/check_break_verdicts.py` needed merging.

Known and not fixed: on a resume without `P19G2O_RUNS`, `queue.sh` checks free space on the home disk. The next slice's queue carries the fix.

Limit: "dead" residues are dead in the lane, the default walk at N=2000 and N=20000 and g2m's stock pass, not in every reachable state.
