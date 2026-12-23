---
title: "Story 1.9, slice g2w3: G3D's facing, shading, colours and mesh drawing drop the register model"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2w2 is committed
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** The facing tests, the shades, the face loops, the shaded clipper, the small colour opcodes, two ground-point opcodes and the mesh's drawing calls still compute in the register-model globals and return the sign in `sf`. About 365 lines. No slice of the plan owns them.

**Approach:** Typed products, typed results. Nothing drawn or stored changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (g2o lines):

| Family | Lines | Ours |
|---|---|---|
| Shade | 2847-2898 | `shade_core`, `shade`, `shade_colour_core`, `shade_colour` |
| Facing | 2900-3040 | `map_facing_core`, `plane_facing_core`, `face_facing_core` and their wrappers |
| Faces | 3043-3170 | `face_vertices`, `op_face`, `op_facet`, `op_separation` |
| Shaded clipper | 3195-3575 | `mirror_shaded`, `shaded_first`, `emit_s`, the closes, `op_shaded_*` |
| Ramps, shaded facet | 3583-3740 | `op_colour_ramp`, `op_ramp`, `op_variable_ramp`, `facet_vertex`, `op_shaded_facet` |
| Colours | 5260-5621 | `op_line_rgb` to `op_reject_points` (`apparent_size` went in g2q2) |
| Ground points | 7354-7420 | `op_ground_points` (0x1a), `op_shaded_points` (0x29), all but their call of `ground_words` (g2p) |
| Mesh drawing | 7498-7690 | `mesh_facing` to `mesh_close`, `op_mesh` |

**Always:**
- **Who can read a leftover.** The interpreter restores all seven registers after every opcode (`e25e7`, `e25f0`). So a register a handler leaves is read only by later code in the same handler, by an import through the bridge, or by a lane's observer. This is a static reading. The implementer audits each routine; a read that turns up gets a named mirror and is reported.
- **Calls to HG2D keep retail's incoming ECX and EDX in the retail-ABI build**, whole, because the lanes log them. They are arguments of g2w2's typed bridge. ABI-off calls stay as they are.
- **The observers' seven values become arguments** of the observer call, computed at the same place. The CD side reads real registers and is not changed. Keys and printed values stay byte-identical.
- **The address rule** (g2s, Ask First 1) holds here. Every handler that `code_targets` names keeps a `void f(void)` entry in `routine()` until g2ab2, thin where the typed routine takes parameters. Known direct callers call the typed routine. `g3d_unmapped_targets` is 0 after load.
- **Bridges to code converted later.** `vertex_a_only` (g2w2) goes here. Four stay as thin adapters over the typed cores, for the four textured facet and face opcodes, and go in g2w4:

  | Adapter | In | Out |
  |---|---|---|
  | `plane_facing`, `face_facing` | ESI | `sf` |
  | `shade` | ESI | AX |
  | `shade_colour` | AX | -- |

  `op_light` (g2q1) calls the typed core. g2w2's rule for mirrors holds.
- **Handlers take the opcode's address from the program counter** (`206f9126`) at entry. The interpreter's ESI is the same value there. A handler that is called as a function gets the address as a parameter.
- **Two handlers read the interpreter's EAX**, which holds the handler's own CD address, and must keep doing so with the CD's value as a constant, never an address of ours: 0x2e stores byte 1 of its address, `8a`, in all three colour cells (G3D-18, kept); 0x50 stores in dword `G+3c0` a colour whose high half is that of its address, `206e` (G3D-19, kept). HG2D `+70` gets only the low word. The interpreter and 0x8c always supply that address. Only a changed table of another kind could enter them with another EAX; g2ab2's Ask First 1 names that loss.
- **Facing:** the map core returns the whole 32-bit dot product. The face test negates it, all 32 bits (`e7cff-e7d05`), so 0 and 80000000 keep their sign; other callers take its sign. The plane and face cores return the sign bit. The widths differ and stay: the map test adds the low words with carry into 16-bit highs; the plane test adds 64-bit products and shifts the distance with a five-bit count; the face test shifts each word, extends it to the high half, and only then multiplies.
- **Shade:** three 16-bit products, their high halves added in 16 bits, doubled, and clamped as now. The colour scale is `7fff` minus `[f91bb]`, doubled.
- **The shaded facet's vertex** interpolates its shade in 16 bits and forces a change of the high byte when it would stay equal. Its PC tail is sign-extended from 16 bits.
- **0x1a, 0x29:** a count of 0 runs on, as today. In 0x29 the shade is the ambient level plus the light over the rest, the product doubled in 32 bits.
- **The mesh's calls** keep the caller's EBX, ESI, EDI and EBP because they are now values; `mesh_end` still gives the PC after the late program read.

**Never:**
- Change what is drawn, a clipping order, a divide or its repair.
- Change the interpreter, `SERVICE`, or the bridge's own code (g2ab1).
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:** nothing. Every value here is definite in retail and is reproduced. The slice itself is g2w2's Ask First 1.

**Decided (2026-12-22, user):** approved at Checkpoint 1. No open questions.

</frozen-after-approval>

## Code Map

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2w.md`, section F, with the table of handlers that read EAX. The CD readings are g2d's, g2h's, g2k's and g2l's.
- `src/g3d/g3d.c`: lines above. The interpreter publishes the handler's CD address in EAX at 766; after this slice only 0x8c reads a register there.
- **The lights are g2q1's** (`op_light`, `op_light_6e`, `op_light_point`, `light_distance`). Here they are only verified: their inherited rows and keys pass.
- **Shapes:** `struct flat_registers` of g2w2 in the observer calls. `int32_t map_dot(fs98_addr normal)`; `plane_facing_core` and `face_facing_core` return 0 or 1.
- **Harness:** the shaded lane's events (`_g3dscb`, `_g3dshb`); the mesh lane; the transform lane for 0x1a and 0x29; `g3d_program_suite.inc` for 0x2e, 0x50, 0x55, 0x57, 0x5f, 0x62, 0x6d.
- **Rows inherited:** the families shade-, map-, plane- (but not those of `op_plane_facet`), face-, facet-1298, facet-gate-word, facet-skip-word, separation-skip, shaded-, ramp-zero-high, rgb-use-al, weather-opcode-pointer, reject-index-wide, area-use-encoded-x, inside-no-exchange, size-, map-restore-depth, mesh-. See `rows.out`.
- **Queue:** derive it from 1.9g2w2's final helpers.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2w2; recount; split off the mesh drawing if the slice is above 350 lines.
- [ ] The import table of g2w2, extended to `+70`, `+74`, `+78`, `+88`, UTIL `+3c` (`op_inside`) and WEATHERM `+28`.
- [ ] `src/g3d/g3d.c` -- facing and shade first, then faces, shaded, colours, ground points, mesh. A paired N=200 checkpoint after each.
- [ ] `tools/difftest` -- our side's observers take values.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms, and new rows: map-facing-carry, map-face-sign-only, map-face-neg16, plane-shift-mask, face-extend-late, shade-high-sum, facet-shade-equal-byte, facet-tail-zext, rgb-own-address, ramp-own-address, points-shade-high, shaded-call-ecx, shaded-call-edx, separation-eax-order.
- [ ] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal the previous slice's final counts.
- **Lanes:** the shaded, surface, mesh and program lanes give 0 differences between CD, baseline and candidate, and every inherited key is byte-identical.
- **New vectors:**
  - the map core's dword, and the sign the face test makes of it at `e7d09`, for dot products 0, 1, ffffffff, 80000000 and 00010000;
  - the sign the other cores return, with a validity flag, for: a product of 0, 1 and -1 in the last bit; a carry out of the low word in the map test; a plane distance shifted by 0, 1f, 20 and ff (`[f9159]`); a face with scale 0 and f and words 8000 and 7fff;
  - shade: AX at the return for normals that make the doubled sum 0, 7fff, 8000 and wrap, and `G+cc8` for `[f91bb]` 0, 3fff and 7fff;
  - shaded facet: `[f90f0]` and `[f921b]` after each vertex, with equal and different high bytes; counts 3, 3ff9 and 4000, whose PC tails cross 8000. The larger two have a facing that skips the loop;
  - 0x2e and 0x50 with every byte of the operand different from `8a`, `20` and `6e`: the three cells; dword `G+3c0`, whole, at `e89ca`; the word argument of HG2D `+70`;
  - 0x1a and 0x29: each record's 16 bytes and the PC, in the map and out, counts 1 and 3, `[f91bb]` 0, 3fff and 7fff, a shade product that is negative;
  - ECX and EDX, whole, at every `+74`, `+78` and `+70` call.
- **Comparison contract:** each new trap lists its live fields. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict and its witness.
- **Residues:** poison of all seven registers and the modelled flags after every converted routine changes nothing in the lanes, the walk (N=2000 and 20000) and g2m's stock pass. Live values, not poisoned, are the ones this spec names. As a control, poison of each named live value is caught. Each script asserts its site count.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2w2's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.
- **Leftovers:** in the scoped lines no register-model global, `sf` or `SET_*` remains, except the four adapters above and the listed mirrors, and `imul16`, `imul32`, `cdq` have no caller here.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Second review (`review2-w.md`): 15 and 16 accepted. Third (`review3.md`): the constants stay, the loss is named.

Codex, 2026-12-22 (`review-w.md`): 5 accepted (dword `G+3c0`, word at `+70`); 6 accepted (full map product); 7 accepted; 13 accepted (0x1a and 0x29 here, lights stay g2q1's).

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2v's
