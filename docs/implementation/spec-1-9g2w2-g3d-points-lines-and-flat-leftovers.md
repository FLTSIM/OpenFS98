---
title: "Story 1.9, slice g2w2: G3D's points, lines and flat surfaces drop the register mirrors, and imports get a typed bridge"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2w1 is committed
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** 1.9g2g to 1.9g2j gave the point core, the lines and the flat clipper typed values. Their handlers still load the register-model globals, and the clipper still publishes mirrors for the lanes and the bridge. No slice of the plan owns these lines: about 320.

**Approach:** Remove the mirrors and the register scratch. Pass what is live as arguments and results. Nothing drawn or stored changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (g2o lines; addresses drop `206`):

| Family | Lines | Ours |
|---|---|---|
| Point core | 393-672 | `publish_normalisation`, `rotate_row`, `rotate_view`, `point_relative_into`, `point_from_stream`, `vertex_a_only`, `point_from_esi`, `outcode`, `sub_half`, `rotate_row32`, `transform_words`, `point_from_words` |
| Flat clipper | 1700-2110 | `vertex_b`, `decode_word_point`, `mirror_flat`, `crossing`, the crossing and stage macros, `cross_with`, `emit_raw`, the closes |
| Lines | 2101-2270 | `clip_line_plane`, `swap_ends`, `project`, `line_project`, `line_cached`, `line_second`, `line` |
| Points | 2274-2400 | `highlight_colour`, `point_in_cone`, `project_point*`, `scale_point_depth`, `clear_point_scene_bit`, `highlight_point`, `point` |
| Flat opcodes | 2404-2830 | `op_surface` to `op_point_index`, with `classify_sphere` and `sphere_in_view` |
| Plane facet, 0x27 | 10640-10724 | `op_plane_facet` |
| Service `+3c` | 15137-15150 | only its use of `publish_normalisation` |
| Bridge | 675-703 | the new entry beside the old |

**Always:**
- **Who can read a leftover.** The interpreter restores all seven registers after every opcode (`e25e7`, `e25f0`). So a register a handler leaves is read only by later code in the same handler, by an import through the bridge, or by a lane's observer. This is a static reading. The implementer audits each routine; a read that turns up gets a named mirror and is reported.
- **The typed import bridge is made here**, beside the old one, and used by g2w3 to g2aa. `import_registers(struct import_result *out, fn, args, n, linkage, ecx, edx)` enters the import with EAX = the module's Linkage address, ECX and EDX, and gives back EAX, ECX and EDX. The depth-point form (HG2D `+24`) also starts EBX with its x argument, as today, and gives EBX back. It reads and writes no global. The old bridge stays for code not yet converted; g2ab1 retires it.
- **ECX and EDX at a call** are retail's, whole, in the retail-ABI build: the lanes log them. No inherited observation is dropped. ABI-off calls stay as they are.
- **The observers' seven values become arguments** of the observer call, computed at the same place. The CD side reads real registers and is not changed. Keys and printed values stay byte-identical.
- **The address rule** (g2s, Ask First 1) holds here. Every handler that `code_targets` names keeps a `void f(void)` entry in `routine()` until g2ab2, thin where the typed routine takes parameters. Known direct callers call the typed routine. `g3d_unmapped_targets` is 0 after load.
- **Bridges to code converted later.** Each slice compiles and passes alone. Two are made here:

  | Adapter | Used by | Removed in |
  |---|---|---|
  | `vertex_a_only`: EBX in, calls the typed `point_from_stream` | `op_shaded_start`, `op_shaded_next` | g2w3 |
  | `value_point`: EDX = the remainder `scale_point_depth` returns, set before HG2D `+28` | itself | g2w4 |

  `sphere_in_view` goes: its one caller outside, `op_object_scale`, calls `classify_sphere` with a centre of 0. Callers in slices already done are changed here. If a later slice's import or observer still takes a register from a routine of this slice, that value gets a named mirror, listed in the import table with the slice that removes it.
- **Handlers take the opcode's address from the program counter** (`206f9126`) at entry. The interpreter's ESI is the same value there. A handler that is called as a function gets the address as a parameter.
- **0x27's count** (G3D-10, kept). The first vertex leaves nothing: `movzx ecx,cx` at `f19ff`. Each next vertex returns a whole ECX, and `f1a0e` puts back only CX, so its high half goes into `loop`. That ECX is HG2D `+44`'s after an emit, and the Y that was rejected on every path that emits nothing: outside, a crossing, a reloaded vertex. `indexed_flat_next` already returns it; it stays a value up to `f1a10`. When the facing fails, the PC moves by the word 2 * count + e.
- **`+3c`** returns the normaliser's EAX, ECX and EDX (`e1549`, then only pops): the x magnitude, the count, and the depth. The service body publishes them from `normalised_vertex`, and byte `[f9122]` is still stored. `publish_normalisation` goes.
- **The five-bit shift counts, the word truncations and the 48-bit borrows** stay as they are written now, as typed operations. `cf` disappears; the borrow is a result.
- **`classify_sphere`** takes the centre and the radius and returns the class, a word. Its arithmetic is 16-bit, with the products' high halves: radius times `b504`, doubled with carry, and comparisons against its negative.
- **The colour point writer** keeps its order: colour to `[f90f0]` first, then the point, the flags, the shift, the shade word.
- **Opcode 0x07's early return** outside a surface leaves the PC where it is now (G3D-6, kept).

**Never:**
- Change what is drawn, a clipping order, a divide or its repair.
- Change the interpreter, `SERVICE`, or the old bridge (g2ab1).
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:**
1. **This slice and g2w3 and g2w4 are not in the approved plan as separate slices. Add them?** *Recommendation: yes.* The plan put these lines in g2w as "producer mirrors" and in g2ab. Together they are about 1,000 lines, against 450 to 700 planned for all of g2w. Without them g2ab would have to convert the drawing code and delete the register model in one step.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Code Map

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2w.md`, sections 0 and F. The CD readings behind this code are g2g's to g2j's; this slice does not repeat them.
- **Moved from the first draft:** the rows (0x36 and its kin) and the value points went to g2w4, to make room for 0x27.
- `src/g3d/g3d.c`: lines above. Callers outside: 0x18 and 0x5d (g2w1) call `op_surface`. `import_depth_point` is the old depth-point form.
- **Shapes:** exist already (`flat_vertex`, `flat_stream_point`, `line_pair`, `point_words`, `row_start`). New: `struct flat_registers { uint32_t eax, ecx, edx, ebx, esi, edi, ebp; }`, built only in the observer calls, inside `#if` of the observed build.
- **Harness:** the flat lane reads `_g3d_*` at `tools/difftest/g3ddiff.c` 7328, the facet lane at 3792 (`_g3dfcb`), `g3d_transform_suite.inc` twice. The calls log ECX and EDX at 7114-7118.
- **Rows inherited:** the families line-, point-, project-inc, sphere-, continue-, crossing-, onto-, first-outside, stage-, emit-, close-, flat-, facet-software-y, facet-reenter-result, index-, stream-, reject-skip, facet-full-count, facet-high-mask, the plane- rows that edit `op_plane_facet`, row-lookup-lost (it breaks the EBX result of the depth point's bridge) and row-reject-tail (it breaks `point`'s rejected result). `rows.out` in the trace folder gives ids and functions. Rows that patch a mirror need a candidate form that patches the argument instead.
- **Queue:** derive it from 1.9g2w1's final helpers.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2w1; recount the register lines with `fn.py`; split again if this slice is above 350.
- [ ] A table of every import call in scope: which of ECX and EDX retail has there, and the expression that gives it. Compare it with the lanes' frozen logs before any code changes.
- [ ] `src/g3d/g3d.c` -- the bridge first, with one caller; then point core and `+3c`, lines, points, flat clipper, flat opcodes, 0x27. A paired N=200 checkpoint after each.
- [ ] `tools/difftest` -- our side's observers take values. The CD side does not change.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms, and new rows: flat-call-ecx, flat-call-edx, flat-close-ecx, line-call-edx, emit-raw-ecx-lost, sphere-radius-high, colour-point-order, colour-point-alias, facet-first-ecx, facet-reject-ecx, svc3c-ecx, bridge-linkage, bridge-ecx, bridge-edx, bridge-ebx.
- [ ] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal the previous slice's final counts.
- **Lanes:** the flat, facet, surface, row, depth, transform and point lanes give 0 differences between CD, baseline and candidate, and every inherited key is byte-identical, including the seven observed registers.
- **New vectors:**
  - every HG2D call in scope, once each through every route that reaches it: ECX and EDX, whole, at the call. The route list is the one of g2g's lane (seven producers, eight early closes, nine repaired divides);
  - 0x27: ECX, whole, at `f1a02` after the first vertex, and at `f1a10` before each `loop`. Next vertices that emit, are outside, cross, and are rejected after a reload, each with a Y whose high half is 0, 1 and ffff. Encoded counts 1, 2 and 3; a run whose high half is not 0 stops after its third call. A failed facing with count 7ff9 and ffff: the PC;
  - `+3c`: the inherited vectors, all seven registers at the return, and `[f9122]`;
  - the bridge: a stub that logs EAX, ECX, EDX (and EBX for `+24`) and leaves tags; one that keeps all of them; 0 to 7 arguments, all different; EAX, ECX, EDX and EBX of the result, field by field; ESP after the call for a callee that pops and one that does not;
  - `classify_sphere`: AX at its return for radius 0, 1, 5a82, 7fff, 8000 and ffff, and a centre on each of the comparisons;
  - 0x11, the colour point (`e3b81`): `[f90f0]` and the stored fields at the return, with the record at `206f90c4`, so that the store of X changes the scratch Y before it is copied (g2j's `colour-overlap`). g2j's other alias cases stay.
- **Comparison contract:** each new trap lists its live fields. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict and its witness.
- **Residues:** poison of all seven registers and the modelled flags after every converted routine changes nothing in the lanes, the walk (N=2000 and 20000) and g2m's stock pass. Live values, not poisoned, are the ones this spec names. As a control, poison of each named live value is caught. Each script asserts its site count.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2w1's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.
- **Leftovers:** in the scoped lines no register-model global, `cf`, `sf` or `SET_*` remains, except the two bridges above, the listed mirrors, and `+3c`'s publication of its exit.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Second review (`review2-w.md`): 14, 15, 16 and 17 accepted.

Codex, 2026-12-22 (`review-w.md`): 2 accepted (0x27 here); 3 accepted (`+3c` here); 4 accepted (typed bridge here, old one until g2ab1); 7 accepted; 14 accepted (0x11, partial overlap).

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2v's
