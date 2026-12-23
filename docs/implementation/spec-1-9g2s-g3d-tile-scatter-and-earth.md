---
title: "Story 1.9, slice g2s: G3D's tile scatter and the earth pass typed values"
type: 'refactor'
created: '2026-12-21'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2r2 is committed
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** the buildings G3D scatters over ground tiles, opcode 0x7f, the native callback that turns the view for a tile's cofactors, and the earth (`+0x2c`) still pass values through the register-model globals (`eax`..`edi`, `SET_*`): about 210 lines of register use.

**Approach:** Give them typed parameters, results and locals. Nothing the game draws or stores changes. g2o's `publish_eye_offsets_cx` goes. The address adapters stay until g2ab (Ask First 1).

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`:**

| Family | CD | Ours |
|---|---|---|
| Scatter | `206eaf51`, `206eaffe`, `206eb17d`, `206eb385`, `206eb66b` 0x7f | `tile_scatter`, `tile_scatter_grid`, `tile_scatter_cell`, `tile_scatter_eye`, `op_scatter` |
| Generator | `206e98e7`, `206e98f7` | `tile_seed`, `tile_random` |
| Stubs | `206eb448`..`206eb544` (19) | `scattered_*`: one table of (address, colours, kind) |
| Eye, cofactors | `206eb552`, `206eb5dc` (0x8c) | `tile_eye`, `view_turned_cofactors` |
| Earth | `206f2140`, `+0x2c` | `frame_earth` |

**Always:**
- **Order:** image and GLOBAL reads and stores keep today's order and widths:
  - `206f931c` = `ffff` comes after the eye is computed; `206fdc59` and `206fdc5b` are stored before the quarter-cell `40` is added to them in place;
  - placing a cell writes `G+300` and `G+318` as two words each, low first; the grid puts them back as dwords. `G+2fe` and `G+316` are not touched;
  - `G+dca` goes up, and down again through a re-read GLOBAL;
  - the earth stores the PC before it calls the model, and passes on the pointer it reads back from there.
- **Nested runs:** the ground-lights program at `206fdf22` starts through `dispatch_program`, which does not reset `206f9125`, `G+c90` or `206fd6c8`, with EDI = GLOBAL. Its PC is restored. The earth's model starts with EDI = GLOBAL, through `draw_model`.
- **Put back:** `G+320`, `ce4`, `ce0`, `cdc` on both paths of the grid; `G+300`, `G+318` and the PC only after a walk; `G+dca` and `G+832` round the first walk only. Not put back: the tile's cell sizes, counts and origins, and `G+d4c`, the last building's distance.
- **Arithmetic:**
  - the cell's seed, positions and room are 16-bit and wrap; magnitudes are one's complement;
  - the room divide is the repaired unsigned one; the height test (`19`) is unsigned; the eye tests are signed and include their limits;
  - random numbers are drawn in retail's order: placement, height, then entry for a big building, or width, depth, entry for a small one;
  - the overflow count from `eye_from_offsets` is a return value; not 0 skips the walk;
  - the earth's borrow runs from the middle word to the high one, and its divide is the repaired unsigned one.
- **Stub dispatch:** the address is still read from the image's tables at `206fdbac` and `206fdbd8`. The 19 CD addresses go to the typed `building_kind`, after `206f931a` is stored. For any other address the cell publishes AX, BX, CX, DX, SI and EDI and calls `routine()`. The stubs and `building_0..3` stay there as adapters that read those registers once.
- **Building call:** base 0; EDI for the colour run is GLOBAL's high half with the depth below it, as g2q2 decided.
- **Walk:** the callback address `206eb17d` still goes through the image cell `206fd910`; `grid_cells` calls the typed cell for it. g2r1's branch for any other address stays.
- **Cofactors:** three *dword* angle stores; the turned eye is read before the saved state is popped and stored after it; `G+3a8` = 1 comes last. ECX and EDX still reach WINDOW through the import bridge as they do now.
- **`+0x2c` returns**, in both ABIs, with EBX, ESI, EDI and EBP as they came in:

  | The earth's model | EAX | ECX | EDX |
  |---|---|---|---|
  | first byte not `76`: not run | the dword `G+5c4` | entry's high half, `G+5bc` below | entry's high half, `G+5be` below |
  | ends at a stop | the stop cell `206fd204`, whole: 1 after 0x22, but any value except 0 stops the run and is returned | PC of the last opcode fetched; GLOBAL if that was the first | the program, `20708842` |
  | first opcode invalid | the opcode, over the high half of the program's address | GLOBAL | the same |
  | a later opcode invalid | the opcode, high half 0 | its PC | the same |

- **G3D-14 stays fixed:** the big table's entry 5 is a kind-1 building.
- **Residues:** static reading found no reader of any other register these routines leave (trace §D). That is not proof. `implementer.md` audits each routine and caller, 0x8c callbacks, the import bridge (it forwards ECX and EDX), the registers `interpret_program` passes to a nested program's first opcode, and carry and sign. If a read turns up, add a named mirror, record it and report it. Never leave it unpublished.

**Never:**
- Change `op_tile`, its modes or `tile_after` (g2r2), the walk itself or the drawing (g2r1), building bodies (g2q2), `draw_model` or the queues (g2x), approach lights (g2t) or runways (g2u, g2v).
- Run a kind-1 building on the CD with the eye inside it off the map.
- Change a pin, witness or existing lane key to pass, or edit helpers while a queue runs.

**Ask First:**
1. **One address rule for every G3D slice?** *Recommendation: yes, the rule at the top of `trace-g2t.md`:* known CD addresses go straight to typed code; any other goes to `routine()`, and only that branch publishes the registers retail's targets read; an address the CD stores as data keeps its `routine()` entry, because the startup count (`code_targets`) needs it; g2ab removes adapters, fallback branches and the count together. An address held only inside an instruction loses its entry with its last caller: here `206eb17d`, after a fresh search.

**Decided (2026-12-21, user):** approved at Checkpoint 1. Ask First 1: yes, one address rule for every G3D slice.

**Decided (2026-12-22, user):** the last slice, g2ab2, keeps the handling of unexpected addresses and the startup count in typed form, instead of removing them (its Ask First 1).

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; later slices move them. Recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2s/trace-g2s.md`.
- `src/g3d/g3d.c`: 12214-12268, 12304-12324, 12937-13230, 13502-13540. Outside: `grid_cells` 10290, `publish_eye_offsets_cx` and its call in `eye_from_offsets`, `routine()` 15429-15471, startup count 15643.
- **Shapes:** `uint16_t tile_random(void)`; `void tile_seed(uint16_t)`; `void tile_scatter_cell(uint16_t column, uint16_t row)`; `void tile_scatter_eye(uint16_t width, uint16_t depth)`. `tile_eye` becomes a plain `(void)eye_in_object_turned()`.
- **Reuse:** g2q2's `struct building` and `building_kind`, g2p's `transform_push`/`_pop`/`_turn`, `eye_from_offsets`, `object_distance`, `dispatch_program`, `fs98_div16`.
- **Inherited observations:** `POS_TILE` (`eb552`) and `POS_TILE_GRID` (`eaffe`) call our routines directly and record all seven registers at the end, and CX at `eb10b`. The observed build rebuilds them byte for byte from typed values and the entry registers; the game publishes none.
- **Harness:** `g3ddiff.c` 2620 (0x3d), 2683 (0x7f), 4570 (`+0x2c`), 4889 (the eye on a building). Raise `position_add`'s vector and trap-name caps; keep the guards.
- **Helpers with anchors in scope:** `observe_position.py` 172, 380-383, 398-420; `poison.py` 30.
- `tools/g3d_breaks.py`: 10 inherited rows need a baseline and a candidate form: `tile-seed`, `-lcg`, `-scatter-mask`, `-scatter-big`, `-scatter-eye`, `-scatter-clear`, `-scatter-scale`, `-scatter-map`, `tile-7f`, `tile-cofactor-heading`.
- **Queue:** derive it from 1.9g2r2's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2r2; re-derive line numbers, pins, totals and the identity reference.
- [ ] Reach first: count executions and branches of the scatter by kind, map pass, table entry and eye test, and of the earth, at N=20000, before any row is written. Look up the 10 rows' verdicts in 1.9g2r2's queue.
- [ ] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [ ] `g3d_position_suite.inc` -- new kinds, traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 10 rows and the 14 new rows of trace §F.
- [ ] Queue and helpers; `docs/tools.md`; `docs/modules/g3d.md` (the leftover `G+d4c`, the deleted mirror); in `deferred-work.md` close the g2n and g2o entries for g2s and add the adapters, owner g2ab.

**Acceptance Criteria:**
- **Checkpoint and walk:** Given both trees, when they run paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), then there are 0 differences and both footers equal 1.9g2r2's final counts.
- **Lane:** Given CD, baseline and candidate, when the extended lane runs, then there are 0 differences and every inherited key is byte-identical. It covers, with the field compared, the stop and the store before it:
  - generator: the two words at `206fdc06`, at `eb19e`, after the seed; AX at `eb1a3`, after the first number;
  - position: `206fdc59` and `206fdc5b` at `eb1f4`, before the `40`s, and at `eb212`, after them, for the first number's low bits 1-7; `G+300` and `G+318` at `eb26c`, after both stores;
  - room and height: DX:AX and BX at `eb2b0`, before the divide; `206fdc5d` at `eb2c9`, after its store, for heights `19` and `1a`;
  - building: all 19 table entries, with EBP, AX, BX, CX, DX, SI and all of EDI at `eb331` or `eb374`, and `206f931a` at the building's entry. Entry 5 against the CD with the eye outside, and with it inside while `G+dca` is preset not 0; with it inside and `G+dca` 0, between our two trees only: `G+832` = `e` after the building returns (`eb37b`), before the scatter's eye test clears it;
  - fallback: one entry of each table replaced by a recorder outside the image, which notes the six registers;
  - eye: `G+832` at `eb447`, for each of the six limits and one step outside; kind `8e` with it preset, unchanged;
  - scatter: kinds 1, 2, `81` and `8e`; `206fdc6d` at `eaf8f`, after its store, for `G+b60` 0-5; `206f917c` 0; `G+1172` bit 0 set and clear, with the number of runs at `eafb0`; the four settings of `G+11b2` and `G+b34`, with `G+dca` inside the first walk and `G+dca`, `G+832` after it, at `eaffe`'s second entry;
  - grid: overflow and none, comparing the four GLOBAL dwords at `eb17c`, after they are put back, and `G+300`, `G+318` and the PC there too; the callbacks' order with the eye in a middle cell; `G+d4c` at both returns, the last building's;
  - `206eb5dc` through 0x8c, with the words at `G+5cc`, `5d0`, `5d4` preset not 0: the three angles at `eb605`, after their stores; the eye and `G+3a8` at `eb66a`;
  - earth: DX:AX at `f2185`; `2070882a` at `f2191`, after its store; all eight words, `G+c90`, `G+cb6` and the PC at `f2215`; EAX, ECX and EDX at the return. Latitudes at 0, both sides of the borrow, both poles, and one that overflows the divide; longitude `G+5be` `aaff` and `ab00`, where adding `5500` wraps; a model whose first byte is not `76`, with tagged high halves. EAX after an invalid first opcode is asserted on each side against its own program's address, since the images lie apart;
  - the ground-lights run (`eafb0`) and the earth's run (`e2574`) before, at entry and after, all of EDI compared. Each also with a program that records state and EDI, stops (for the earth also with 2 written to `206fd204`, so EAX is 2), or hits an invalid opcode, first and later. `206f9125`, `G+c90` and `206fd6c8` preset, and compared at the first run's entry.
- **Comparison contract:** Given each new trap, then its live fields are listed. Typed arguments and results are captured directly, zero included, with a flag that says so. Each new field has a wrong-value and an equal-but-invalid control on each side, and all fail closed.
- **Rows:** Given a frozen manifest of exact row ids with a baseline and a candidate form, when it is scored, then every new row is caught (completed comparison, exit 1, nonzero count, its own witness), every inherited row keeps its verdict, except that one now missed may become caught with a named witness, and a totals gate counts each id once.
- **Residues:** Given poison of EAX, EBX, ECX, EDX, EBP, EDI and the modelled flags after every converted routine (for `+0x2c`, before its results are published), before each building and before both nested runs (EDI excepted there, since it is compared), when the lane, the walk (N=2000 and 20000) and g2m's stock pass run, then nothing changes; and a wrong EDI at either run or at the colour run, and a wrong value in each of `+0x2c`'s three results, are caught. Each script asserts how many sites it changed.
- **Leftovers:** Given the scope table's routines, then no register-model global or `SET_*` remains, except the named adapters, the fallback branch and `+0x2c`'s results. `publish_eye_offsets_cx` is gone. `g3d_unmapped_targets` is 0 after load.
- **Identity:** Given both builds, then only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the same serial steps and counts as 1.9g2r2's queue pass. Helpers are frozen before the smoke run; smoke, resume and full runs verify their seals.

## Implementation Notes

## Spec Change Log

- 2026-12-21: revised after the first review (REVISE); the first draft is `spec-draft1-g2s-g3d-tile-scatter-and-earth.md`.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2s/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2r2's
