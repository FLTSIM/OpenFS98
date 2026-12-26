---
title: "Story 1.9, slice g2q1: G3D's strips and lights pass typed values"
type: 'refactor'
created: '2026-12-21'
status: 'done'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2p is committed
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's strips (taxiways and roads) and its sized lights still pass values through the register-model globals (`eax`..`edi`, `SET_*`): 13 routines, about 270 lines of register use in 555 lines of source.

**Approach:** Give them typed parameters, results and locals. Nothing the game draws or stores changes, except the operand order in Ask First 1.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`:**

| Family | CD | Ours |
|---|---|---|
| Lights | `f4820` 0x69/0x6b, `f4ed8` 0x6e, `f4ff0` 0x28, `f514f` | `op_light`, `op_light_6e`, `op_light_point`, `light_distance` |
| Strips | `f4888` 0x6a/0x6c, `f4ede` 0x6f, `f4fb4` 0x78/0x79, `f48f0`, `f4f06`, `f48c4` | `op_strip_next`, `op_strip_lights`, `op_strip_width`, `strip_segment`, `edge_lights`, `rough_length`, `eye_distance_sq` |
| Shared | `e3d04`, `e187f` | `table_point`, `table_outcode` |

**Always:**
- **Order:** image and GLOBAL reads and stores keep today's order, apart from Ask First 1. In particular:
  - the first distance is stored at `20710ab4` before the second is tested, and stays there when the second gives a quad;
  - all four corner offsets are stored before the first corner is made; `20710aa8` is set after the joint polygon, before points 2 and 3 are copied to 4 and 5;
  - `20710aca` is stored before the dash program runs, and the "next becomes last" copy comes after it, on every path: the program's 0x35 reads those same cells;
  - `edge_lights` stores each axis's step before it loads the next axis, and makes all three sums before it stores any.
- **Strip arithmetic:**
  - the word at the odd address `G+d4d` is zero extended; `3a98` itself goes to the line path;
  - the near box is the signed width `<< 18` with 32-bit wrap, and includes both ends;
  - `rough_length` compares magnitudes unsigned but shifts them signed, and `80000000` stays itself;
  - the ratio keeps the low dword of an unsigned product of a zero-extended width and a sign-extended eye height;
  - the first light index is shifted by 4 as a word, the last as a dword; the edge-light count must be above 2.
- **Light arithmetic:** `f514f` compares high words, unsigned, and ties go to x. The size cap `60` is a signed compare. The multiplier is the *word* at `206fd19e`. 0x28 puts back the PC it entered with, plus `0xa`.
- **Divides:** all are ones the host repairs. Use `fs98_div32`, `fs98_div16`, `fs98_idiv32` and `fs98_idiv16`. A divisor of 0 in the dash count must still give a count of 0.
- **Dash program:** it starts with EDI = GLOBAL and CX = 5, both passed explicitly, and its PC is restored. After a quad all of ECX is 5.
- **Calls out:** UTIL `+1c`, `+2c`, `+3c` and HG2D `+84` keep their arguments and order.
- **Outside callers:** `op_grid`, `tile_grid`, `tile_out`, `tile_flat` and `op_tile` (g2r) change only where they call `table_point` or `table_outcode`.
- **Retail bug, kept:** a half width of 0, or a multiple of `800`, makes the dash count 0, and 0x35 then draws about 2^32 points. Every path to the dashes can reach it, the far-line path included. It is a static reading. A pattern search of all 2,409 BGL and MDL files on the CD found no strip with such a width.
- **Residues:** static reading found no reader of any other register these routines leave (trace §D). That is not proof. `implementer.md` audits each routine and caller, 0x8c callbacks, the import bridge (it forwards ECX and EDX), the registers `interpret_program` passes to a nested program's first opcode, and carry and sign. If a read turns up, add a named mirror, record it and report it. Never leave it unpublished.

**Never:**
- Change buildings (g2q2), grids or tiles (g2r), approach lights or runways, `row_delta`, `op_row` or the queues.
- Run the dash program with a count of 0.
- Change a pin, witness or existing lane key to pass, or edit helpers while a queue runs.

**Ask First:**
1. **Operand order in 0x6a/0x6c and 0x78/0x79.** Retail loads all operand words, then stores (`f4888..f48ae`, `f4fb4..f4fd8`); ours interleaves. It shows only if the program lies on the strip cells. *Recommendation: load first, as retail does.* The old tree then differs from the CD in the two overlap vectors, in exactly the cells they name, and the lane allows that and nothing else.
2. **High half of ECX into the dash program after a line.** Retail leaves what the line code left there: point 1's y, or whatever the clipper and HG2D left once a line was drawn. *Recommendation: pass 5, and leave the high half out of the comparison on that path only.* This is a deviation. Reproducing it would mean carrying a register out of the line code and an HG2D call, and no opcode in that program reads it.

**Decided (2026-12-21, user):** approved at Checkpoint 1. Ask First 1: load first, as retail does. Ask First 2: pass 5 in all of ECX, and leave bits 16-31 out of the CD comparison after a line only.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; later slices move them. Recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2q/trace-g2q.md`.
- `src/g3d/g3d.c`: 5617-5650, 7686-7820, 8345-8732. Outside calls: 10562, 12414, 12740-12755, 12853, 13472-13487.
- **Reuse:** `point_words`, `transform_words`, `fast_outcode`, `read_vertex`, `store_flat`, `indexed_flat_first`/`_next`, `table_line`, `point`, `row_delta`, `shade_colour_core`, `point_from_esi`, `dispatch_program`.
- **Shapes:** `table_point(point_words, uint16_t index)` returning the slot; `table_outcode(uint32_t slot)` returning the code.
- `g3d_position_suite.inc`: new kinds, with g2p's direct typed results. Guard the vector table and trap-name cap. UTIL keys by call site for `f4b65`, `f4b9d`, `f4dd7`, `f4e8c`.
- `observe_surface.py` anchors in `op_light_point` and appends `_g3dtoc`, which calls `table_outcode()` with no argument. Both must accept both trees.
- **Inherited observations:** the transform lane's `table-code` vectors compare all seven registers after `_g3dtoc` (`g3d_transform_suite.inc` 569-576, 621). The appended helper rebuilds EBX, ECX, EDX and EBP from the vertex, by the formulas in today's `table_outcode`, and EAX from the typed result. The game's code publishes none of them.
- `light-point` is three directed vectors, not break rows. No existing row edits the code in scope.
- **Queue:** derive it from 1.9g2p's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [x] Worktree from main after 1.9g2p; re-derive line numbers, pins, totals and the identity reference.
- [x] Reach first: count executions and branches of 0x28, 0x69-0x6c, 0x6e, 0x6f, 0x78, 0x79 at N=20000, before any row is written.
- [x] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [x] `docs/retail-bugs.md` and the source -- register the zero dash count as "kept" with the next free id and mark the code `RETAIL BUG (kept)` at the divide and count. G3D-24 is the next free id today; G3D-23 is taken in the g2p tree's source, whose register row was not there yet.
- [x] `g3d_position_suite.inc` -- traps and vectors; freeze the inventory with its negative controls.
- [x] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- about 22 new rows (trace §F).
- [x] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** Given both trees, when they run paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), then there are 0 differences and both footers equal 1.9g2p's final counts.
- **Lane:** Given CD, baseline and candidate, when the extended lane runs, then CD and candidate have 0 differences outside Ask First 2's field, the baseline differs only where Ask First 1 says, and every inherited key is byte-identical. It covers:
  - every path (skip, line, quad with and without the joint, marks, edge lights), and three segments in a row;
  - the near box's limits, one either side; integer distances `16` and `17` at each end (squares `1e4` and `211`, the nearest to `200`); the second distance below, equal and above;
  - ratios 1, 2, 5, 6 and a repaired overflow; `3a97`/`3a98`; widths `7fff`, `8000`, `ffff`, `2000`; edge-light steps 2 and 3;
  - divisor 0 by the far-line path and by a quad: `20710aca` seeded with a nonzero word, the run stopped at `f4df9` after the store, the count 0 there;
  - 0x6a and 0x78 with the program lying on the strip cells, stopped at `f48be` and `f4fe8`;
  - the dash program before, at entry (EDI and all of ECX, with a wrong-EDI and a wrong-ECX control) and after. After a quad ECX equals 5 on all sides. After a line with a nonzero high half, the candidate's ECX equals 5 and the CD may differ from it in bits 16-31 only (Ask First 2);
  - the same run with programs that record state and EDI, stop, and hit an invalid opcode;
  - 0x28: size bytes 0, 1, 2, `ff`; both bounds; both divides repaired; equal high words; distance 0; the cap at `60` and `61`; and with the byte at `206fd19f` seeded, a size word of `8000` or more, which the signed cap lets through.
- **Comparison contract:** Given each new trap, then its live fields are listed. Typed arguments and results are captured directly, zero included, with a flag that says so. Each new field has a wrong-value and an equal-but-invalid control on each side, and all fail closed.
- **Rows:** Given a frozen manifest of exact row ids with a baseline and a candidate form, when it is scored, then every new row is caught (completed comparison, exit 1, nonzero count, its own witness), every inherited verdict and all three `light-point` vectors are unchanged, and a totals gate counts each id once.
- **Residues:** Given poison of EAX, EBX, ECX, EDX, EBP, EDI and the modelled flags after every converted routine and before each import, when the lane, the walk (N=2000 and 20000) and g2m's stock pass run, then nothing changes. Each script asserts how many sites it changed.
- **Leftovers:** Given the scope table's routines, then no register-model global or `SET_*` remains, except the program pointer the interpreter hands each opcode and the dash program's CX.
- **Identity:** Given both builds, then only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the same serial steps and counts as 1.9g2p's queue pass. Helpers are frozen before the smoke run; smoke, resume and full runs verify their seals.

## Implementation Notes

- **Decided (2026-12-23, user):** 1.9g2q1 runs the full queue, because it changes the shared point routine `transform_words` (`transform_to` is split out of it). g2q2 and g2r1 may then be quick unless they change shared code themselves; the next full run is g2r2 at the latest.
- **Decided (2026-12-23, user):** quick queue for the G3D slices after g2p (`P19G2Q1_QUICK=1`, one mode of the same queue). g2q2 is its first user, by the decision above.
  - Runs: identity builds and lints; N=200; program and MAIN probes; the lane and its negatives; the slice's own break rows on both trees and its own poison modes; the candidate's N=20000 walk, Direct3D and register checks. Mesh, HG2D, MAIN and MULTIP results are reused only while their bindings hold.
  - Leaves out: the 74 flights and the sound extras, the inherited break rows and matrices, WINDOW N=20000, the mutated probe builds and width parity. The verdict says QUICK and lists them, and a full run takes from a quick seal only what that run did itself.
  - Full queue: at least every third slice, any slice that changes interpreter code every opcode uses, and the last slice. It was first planned as g2q1 quick, g2q2 quick, g2r1 full; the decision above replaces that.
    The queue's own check (`quick_rule.py`, coordinator 2026-12-23) also asks for a full run when the point arithmetic changes (`read_vertex` to `point_from_words`), unless `P19G2Q1_QUICK_REASON` gives a reason, which the verdict prints. g2q1 changes it (`transform_to` split out of `transform_words`), hence the decision above.
  - The baseline's results may come from the previous slice's sealed run where images, harness and row texts are identical, now also its walk and matrices; flights only if no other module changed.
- **Decided (2026-12-23, user):** a narrow exemption for the poison control, on the condition that the callback cases with a clipped and a wholly rejected line and quad match the CD.
  - Exempt: EBX bits 16-31 up to where the dash spacing is set, with BX still poisoned; EBP through the strip's own table points, corners, polygons and marks; the whole EBX at the dash dispatch. `table_point` is exempt only as `strip_segment` and `strip_corner` call it, never for the tile callers. Nothing wider.
  - Condition met on `g3d.c` b98bcfd2: 9 callback vectors (record, clipped, rejected and zero width after a line and after a quad; a line with differences past a dword's sign) equal the CD in all seven registers, but for Ask First 2's ECX bits 16-31 after a line.
  - The later slices that convert the clip, polygon and line code must remove the exemption (`CARRY` and `STRIP_CARRY` in `poison_turned.py`).

## Spec Change Log

- 2026-12-21: rewritten after the first review (REVISE); the first draft is `spec-draft1-q.md`. Split into two slices.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2q/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2p's

The full queue passed on 2026-12-26: `/media/steve/Data/openfs98/p19g2q1/run.lm3JA8`, `queue.done` -> `acceptance.sha256` = `78f77a3cc6f05999414145da4cb598a66d98a122f26fe80bf099dedd49ebcc52` (5,479 files).

- **Totals:** on both trees matrix 166/167 + position rows 97/97 = 263/264. The sole miss is the known `plane-facet-skip`.
- **Companion lane:** 16,022 keys, 0 differences; 1.9g2p's keys are unchanged. Poison ran with the narrow exemption decided above.
- **Flights:** 74 of 74 per tree and mode. With sound, ANTILLES (all four), COVER and ROME (candidate, G3D only), STKITTS and fs6N (baseline, all ours) were nondeterministic or differed; without it they matched.
- **Reuse:** T1, T3, T4, T5 and T8 came from 1.9g2p's run; T2, T6, T7 and T9 ran fresh.
- **Stopped once:** the first attempt failed on 2026-12-24 because another test's X servers held the displays its workers probed. It resumed from `private-jobs`; sources and helpers were unchanged.
- **Landing:** tested on 7272b5a plus g2o and g2p, merged onto 5ca9ae6. `src/g3d`, the lane and the rows equal the tested files; only `docs/` and `tools/check_break_verdicts.py` needed merging.
