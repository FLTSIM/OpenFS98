---
title: "Story 1.9, slice g2r1: G3D's grid and tile drawing pass typed values"
type: 'refactor'
created: '2026-12-21'
status: 'done'
route: 'dispatch'
baseline_commit: '7229fc1'   # with 1.9g2q2's patch
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's ground grids (0x15) and the drawing half of its ground tiles still pass values through the register-model globals (`eax`..`edi`, `SET_*`): 18 routines, about 350 lines of register use in 860 lines of source.

**Approach:** Give them typed parameters, results and locals. Nothing the game draws or stores changes. The grid and tile texture producers and the two facing tests stay separate. The scatter (g2s) keeps its registers behind one named adapter.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`:**

| Family | CD | Ours |
|---|---|---|
| Grid | `e8d73`, `e9706`, `e9796`, `e960a`, `e9508`, `e90c1` 0x15 | `grid_cells`, `grid_facing`, `grid_triangle`, `grid_cell_eye`, `grid_cell`, `op_grid` |
| Tile cells | `e99e2`, `ea4fd`, `e9e2f`, `ea3aa`/`ea456`, `ea4d3`, `ea1b4`/`a227`/`a2a5`/`a31c` | `tile_grid`, `tile_corner_height`, `tile_cell`, `tile_facing`, `tile_vertex`, `tile_triangle_close`, `tile_triangle` |
| Textured or flat | `ea5a6`, `ea7a1`, `ea6cb`, `e8af7`, `e1a02` | `tile_texture_grid`, `tile_whole`, `tile_flat`, `surface_colour`, `polygon_restart` |

**Always:**
- **Cell walk:**
  - the eleven words and the callback at `206fd910..206fd920` and `206fdbfe..206fdc04` are saved and put back in reverse;
  - the callback address stays in the image and is re-read for every cell, as are all bounds;
  - rows: from the high bound down to the eye's, then from the low bound up to it, then the eye's row. Columns in each row: from the *low* bound up, then from the *high* bound down, then the eye's column;
  - the eye's cell truncates toward zero, its divides are the repaired signed 16-bit ones, and it is clamped against the count.
- **Callback adapter:** `e9508` and `e9e2f` go straight to the typed cells. For every other address the walk publishes BX (column) and CX (row) and calls `routine()`, at all nine call sites. The scatter cell `eb17d` is the one that exists.
- **Facing:**
  - the grid multiplies signed 16 x 16 products by 32-bit eye offsets; the tile multiplies 16-bit differences `<< 16`. Do not merge them;
  - both keep 64-bit wrap and use only the sign;
  - odd grid cells draw when the sum is not negative, even ones when it is negative; tiles always draw when it is not negative;
  - `grid_cell` moves and negates `206fd926..206fd93e` in the image for the test and restores them before drawing.
- **Producers:** grid u and v are the texture word's two bytes with no offset. Tile u and v come from the `206fd940`/`944` steps plus `G+c94`/`c9c`, with the retail return addresses in `206fd968`. Untextured tiles go through the shaded polygon. Map fallbacks stay: `tile_flat` with its line colour `6900`, and the fast triangle's own.
- **Index widths, two rules:** the cells' corner addresses (`e9568`, `e9669`, `e9f01`, `ea05c`) shift the index by 4 as a word and then sign extend. The tile vertices (`ea3aa`, `ea456`) sign extend and then shift 32 bits. They differ from index `800` up.
- **Other widths:** vertex counts, cell products and 0x15's skip distance keep 16 bits, the last then sign extended. The corner-height table is indexed by byte. Shifts by `206fdc57` are signed words.
- **First tile vertex:** load each coordinate once and store it to `206f90c0+` and `206f90e4+` before loading the next, as `ea3ca..ea3e6` does. Ours reads the coordinates twice today. The block is a heap allocation, so no reachable case differs.
- **Differences between 0x15 and the tile grid that must survive:** 0x15 tests the floor's height first and clears `G+c90`; the tile tests it last and does not. 0x15 writes each slot's `+c` and `+e` before the transform. The tile always transforms into the first table slot and copies 12 bytes to the block. A tile out of view leaves `206f9122` as the last corner set it.
- **Outside callers:** `tile_scatter_grid` changes only at its call of `grid_cells`.
- **Retail bugs, kept (static readings, no scenery known to reach them):**
  - (a) 0x15's skip distance wraps from `2000` vertices, so the PC goes wrong;
  - (b) in a visible 0x15 grid a cell size of 0 never leaves the vertex loop, and a grid larger than the point table writes past it;
  - (c) the textured tile's vertex check keeps 16 bits, so `10000` vertices pass and overrun the block.
- **Residues:** static reading found no reader of any other register these routines leave (trace §D). That is not proof. `implementer.md` audits each routine and caller, 0x8c callbacks, the import bridge (it forwards ECX and EDX), the registers `interpret_program` passes to a nested program's first opcode, and carry and sign. If a read turns up, add a named mirror, record it and report it. Never leave it unpublished.

**Never:**
- Change `op_tile` and its modes (g2r2), scatter code, buildings, strips, runways or the queues.
- Share code between the grid and tile producers, or fix a size check.
- Let a vector run past the stop point of hazards (a), (b) and (c).
- Change a pin, witness or existing lane key to pass, or edit helpers while a queue runs.

**Ask First:**
1. **Delete helpers that lose their last caller?** `table_first`, `table_next`, `point_from_words`, `div32` and `idiv16`. *Recommendation: yes, after a fresh search for callers; queue helpers anchor on the first two.*

**Decided (2026-12-21, user):** approved at Checkpoint 1. Ask First 1: delete the five helpers, after a fresh search for callers.

**Decided (2026-12-26, user):** `g3ddiff.c`'s seed window starts at RVA 0x16000 (`SEED_IMAGE_RVA` 0x16000, `SEED_IMAGE_SPAN` 0x2a000), because this slice's `.data` lies at 0x1f000. The documented counts that move with it take their measured new values.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; later slices move them. Recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2q/trace-g2r.md`.
- `src/g3d/g3d.c`: 10283-10640, 12284-12302, 12326-12812. Out of scope between them: 12304-12324. Outside calls: 13181 and `routine()` 15407, 15430. Those two entries serve only `grid_cells` and the CD stores neither address as data, so they go.
- **Reuse:** `table_point` and `table_outcode` as g2q1 leaves them, `point_words`, `transform_words`, `struct fast_vertex`, `fast_triangle`, `textured_start`, `shaded_first`/`_next`/`_close`, `indexed_flat_first`/`_next`, `sar16`, `fs98_div32`, `fs98_div16`, `fs98_idiv16`.
- **Harness:** `g3ddiff.c` 2550 (0x15) and 2620 (0x3d); textured vectors 5567-5572 with traps `ea419`, `ea496`, `ea4e3`; `flat-producer-tile` 6817; surface wrappers 7538-7541.
- **Helpers with anchors in scope:** `observe_surface.py` and `observe_flat.py` (`table_first`, `table_next`), `audit_anchors.py`, `poison.py`, `measure_mapped_breaks.py`. `observe_textured(TEXTURED_TILE_RETURN, ...)` stays at both places.
- `tools/g3d_breaks.py`: 16 inherited `tile-*` rows need a baseline and a candidate form: height-edge, height-add, step, floor-height, vertex-word, facing-sign, uv-offset, uv-width, first-word, ret, diag, whole-one, fit, sub4, flat-colour, cell-eye. The 0x15 code and the cell walk have no other row.
- **Queue:** derive it from 1.9g2q2's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [x] Worktree from main after 1.9g2q2; re-derive line numbers, pins, totals and the identity reference.
- [x] Reach first: count executions and branches of 0x15 and the tile drawing by producer, cell parity and grid or flat at N=20000, before any row is written.
- [x] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [x] `docs/retail-bugs.md` and the source -- register hazards (a), (b) and (c) as "kept", one id each, and mark the code `RETAIL BUG (kept)` at `e93c2`, the vertex loop at `e948e` and `ea682`. The next free ids are G3D-25 to G3D-27 if g2q1 takes G3D-24.
- [x] `g3d_position_suite.inc` -- new kinds, traps and vectors; freeze the inventory with its negative controls; keep the vector and trap-name guards.
- [x] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 16 rows and about 18 new rows (trace §F), one for each hazard and one for each index rule among them.
- [x] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** Given both trees, when they run paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), then there are 0 differences and both footers equal 1.9g2q2's final counts.
- **Lane:** Given CD, baseline and candidate, when the extended lane runs, then there are 0 differences and every inherited key is byte-identical. It covers:
  - the walk: all nine eye regions around a 3 x 3 grid and the exact cell order, an eye less than one cell before the origin, 1 x 1, a cut range, divides by 0 and `8000` by -1, and the callback's BX and CX at each of the nine call sites;
  - a walk whose cell program starts another walk: the eleven saved words and the callback address are compared after both returns;
  - 0x15: in and out of view; each floor limit, one either side; both parities with a zero, a slightly negative and a carrying sum;
  - (a) the skip PC at `1fff` and `2000` vertices, stopped at `e93dc`; (b) a cell size of 0, stopped after a fixed number of arrivals at `e948e`; (c) sizes `ff00` x `ff00`, `10000` vertices, stopped at `ea68c`;
  - vertex counts `3ff`, `400`, `401`; a repaired count; flat on and off the map; textured and untextured;
  - all 256 edge-flag bytes on a 1 x 1 tile, and both nibbles with the `f3` and `fc` masks on 1 x n and n x 1, and on n x n;
  - detail shifts 0-5 with positive and negative origins;
  - the cell address and the vertex address at indices `7ff`, `800` and `1000`, observed before the memory is read.
- **Comparison contract:** Given each new trap, then its live fields are listed. Typed arguments and results are captured directly, zero included, with a flag that says so. Each new field has a wrong-value and an equal-but-invalid control on each side, and all fail closed.
- **Rows:** Given a frozen manifest of exact row ids with a baseline and a candidate form, when it is scored, then every new row is caught (completed comparison, exit 1, nonzero count, its own witness), every inherited row keeps its verdict, and a totals gate counts each id once.
- **Residues:** Given poison of EAX, EBX, ECX, EDX, EBP, EDI and the modelled flags after every converted routine, and of everything but BX and CX before the scatter callback, when the lane, the walk (N=2000 and 20000) and g2m's stock pass run, then nothing changes; and a wrong BX or CX at that callback is caught. Each script asserts how many sites it changed.
- **Leftovers:** Given the scope table's routines, then no register-model global or `SET_*` remains, except the program pointer the interpreter hands each opcode and the named callback adapter.
- **Identity:** Given both builds, then only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the same serial steps and counts as 1.9g2q2's queue pass. Helpers are frozen before the smoke run; smoke, resume and full runs verify their seals.

## Implementation Notes

## Spec Change Log

- 2026-12-21: rewritten after the first review (REVISE); the first draft is `spec-draft1-r.md`. Split into two slices.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2q/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2q2's

The full queue passed on 2026-12-27: `/media/steve/Data/openfs98/p19g2r1/run.NhBdH6`, `queue.done` -> `acceptance.sha256` = `07313b5adf400d771b8a8554173971e0efb8b3ddc79c8bc5f1fe16f73b8b60a7` (5,508 files). It tests 1.9g2q2 and this slice together, against 1.9g2q1.

- **Totals:** baseline matrix 166/167 + position rows 152/152 = 318/319; candidate 166/167 + 153/153 = 319/320. The sole miss is the known `plane-facet-skip`.
- **Companion lane:** 44,910 keys, 0 differences; 1.9g2q1's keys are unchanged. Self-test: 174 traps, 17,325 controls caught. Poison changed nothing.
- **Walk:** N=20000 with observed x87, plain x87 and mesh-C, 0 differ. The totals moved only with the seed range decided above (`docs/tools.md`).
- **Flights:** all per tree and mode. With sound, ANTILLES (all four), STKITTS (candidate, both modes; baseline, all ours), WAIKIKI (candidate, G3D only), EFIS1 and NASDA (baseline, all ours) and OAHUTOUR (candidate, all ours) were nondeterministic or differed; without it they matched. This covers 1.9g2q2's flights, which its quick queue left out.
- **Reuse:** T1, T3, T5 and T8 came from 1.9g2q1's run; T6 and T9 ran fresh.
- **Time:** 17:32 from preparation to verdict, on a machine shared with other work.
- **Known, not from this slice:** `grid_cells` re-reads `206fd91c` at each cell of the eye's row, where the CD holds it in CX (`deferred-work.md`).
- **Landing:** tested on 7272b5a plus g2o to g2q2, merged onto bfb5219. `src/g3d`, the lane, the walk and the rows equal the tested files; only `docs/` and `tools/check_break_verdicts.py` needed merging.
