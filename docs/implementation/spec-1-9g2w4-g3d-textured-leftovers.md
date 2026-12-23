---
title: "Story 1.9, slice g2w4: G3D's textured and shaded-textured clippers, rows and value points drop the register mirrors"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2w3 is committed
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** 1.9g2e and 1.9g2f gave the textured and shaded-textured clippers typed vertices. The mirrors for the lanes and the bridge, the vertex loaders, the fast routines and the four opcodes still use the register-model globals, and so do the point rows and the value points. About 330 lines. No slice of the plan owns them.

**Approach:** Remove them in the way g2w2 and g2w3 did. Nothing drawn or stored changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (g2o lines):

| Family | Lines | Ours |
|---|---|---|
| Textured clipper | 3765-4080 | `mirror_textured`, `crossing_textured`, `submit_textured`, `emit_t`, `textured_first`, `cross_with_t`, the closes |
| Textured vertices | 4085-4180 | `textured_start`, `textured_uv`, `textured_vertex_first`, `_next`, `textured_end` |
| Textured fast path, opcodes | 4236-4535 | `fast_draw`, `textured_fast_shape`, `textured_vertices`, `textured_fast`, `textured_off`, `op_textured_facet`, `op_textured_face` |
| Shaded-textured | 4568-5250 | the same set with `_st` |
| Tile callers | 12569, 12588 | the two `TEXTURED_TILE_RETURN` observer calls (`206fd968`), nothing else of the tiles |
| Rows, value points | 5655-5865, 5907-5960 | `row_*`, `op_row*`, `value_point`, `op_value_point` |

**Always:**
- **Who can read a leftover.** The interpreter restores all seven registers after every opcode (`e25e7`, `e25f0`). So a register a handler leaves is read only by later code in the same handler, by an import through the bridge, or by a lane's observer. This is a static reading. The implementer audits each routine; a read that turns up gets a named mirror and is reported.
- **Calls to HG2D keep retail's incoming ECX and EDX in the retail-ABI build**, whole, because the lanes log them. They are arguments of g2w2's typed bridge. ABI-off calls stay as they are.
- **The observers' seven values become arguments** of the observer call, computed at the same place. The CD side reads real registers and is not changed. Keys and printed values stay byte-identical.
- **The address rule** (g2s, Ask First 1) holds here. Every handler that `code_targets` names keeps a `void f(void)` entry in `routine()` until g2ab2, thin where the typed routine takes parameters. Known direct callers call the typed routine. `g3d_unmapped_targets` is 0 after load.
- **Bridges end here:** `plane_facing`, `face_facing`, `shade` and `shade_colour` (g2w3), `value_point`'s EDX (g2w2), and every mirror g2w2 and g2w3 listed for this slice. The four opcodes call the typed cores.
- **Handlers take the opcode's address from the program counter** (`206f9126`) at entry. The interpreter's ESI is the same value there. A handler that is called as a function gets the address as a parameter.
- **The two families differ, and stay different:** the textured path adds `G+c96` and `G+c9e` to U and V as words while it loads a vertex; the shaded-textured path adds the dwords `G+c94` and `G+c9c` as it submits one. The first vertex's index is scaled in 32 bits, the next ones' in 16.
- **`G+c90`** is first 0. Only with `G+dca` = 0 does it get the word `G+cb6` or'd with itself after its low byte is rotated right by one bit (`f09cc-f09f0`, `ec773-ec797`).
- **The tile observer** compares only the return address in `[fd968]`, as today; its event stores nothing else. The two calls pass 0 for the registers. No other tile code changes.
- **HG2D `+28`** in `value_point` gets EDX = the remainder of the depth's divide and ECX = the projected Y.
- **0x36** keeps the mask in a byte across the drawing call, and its PC from the last mask bit (G3D-8, kept): EBX as the last point left it, HG2D `+24`'s included, is a value. `op_row_1286` puts `G+1286` back to 0 after the row.
- **The PC tails** multiply the count by 6 in 16 bits; the textured pair adds its header in 16 bits, the shaded-textured pair in 32.
- **Shade:** the low word of the shade dword is cleared, the high word is kept from the point record.
- **Order:** `G+12a2` is set to 1 before the test of `G+12a4` bit 3 on the fast path, and cleared at the end.
- **The unclipped path's first vertex** (G3D-9, kept) and the fixes of G3D-11 and G3D-12 stay.

**Never:**
- Change what is drawn, a clipping order, a divide or its repair.
- Change the interpreter, `SERVICE`, or the bridge's own code (g2ab1).
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:** nothing. Every value here is definite in retail and is reproduced. The slice itself is g2w2's Ask First 1.

**Decided (2026-12-22, user):** approved at Checkpoint 1. No open questions.

</frozen-after-approval>

## Code Map

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2w.md`, section F. The CD readings are g2e's and g2f's.
- `src/g3d/g3d.c`: lines above.
- **Harness:** the textured lane reads all seven `_g3d_*` symbols at `tools/difftest/g3ddiff.c` 6006, the shaded-textured lane at 6588; the row and depth lanes at 3974, 4103 (`_g3drcb`) and 4226; the calls are logged with ECX and EDX at 5764-5791 and 6449-6477. The tile lane of g2r1 shares the textured observer.
- **Rows inherited:** the families row- and value-, and textured-, fast- and st-, about 100 ids with their two forms. row-lookup-lost and row-reject-tail were re-anchored in g2w2 and only run here. The ids textured-observer-ebp, textured-observer-esi, textured-intersection-ebp, st-intersection-ebp and st-intersection-edi patch a mirror: their candidate forms patch the observer's argument.
- **Queue:** derive it from 1.9g2w3's final helpers.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2w3; recount the register lines.
- [ ] The import table of g2w2, extended to `+28`, `+48`, `+4c`, `+50`, `+54`.
- [ ] `src/g3d/g3d.c` -- the textured family with the tile callers, a paired N=200 checkpoint, the shaded-textured one, another, then rows and value points.
- [ ] `tools/difftest` -- our side's observers take values.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms, and new rows: textured-call-ecx, textured-call-edx, textured-close-edx, textured-mode-rotate, textured-next-scale32, st-call-ecx, st-call-edx, st-close-edx, st-offset-word, st-tail-word, textured-mode-map, row-mask-kept, row-1286-reset, value-call-ecx.
- [ ] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal the previous slice's final counts.
- **Lanes:** both directed lanes, g2r1's tile lane, and the row and depth lanes give 0 differences between CD, baseline and candidate, and every inherited key is byte-identical, including every register an event stores.
- **New vectors:**
  - ECX and EDX, whole, at every `+48`, `+4c`, `+50` and `+54` call through each route: normal emit, raw emit, each crossing, the close after a loop, the raw close, the fast path;
  - `G+c90` at `f09f7` and `ec79e`, before any drawing, for `G+cb6` = 0, 1, 80, 81 and 0101, each with `G+dca` 0 and 1, and `G+c90` preset to ffff;
  - U and V in the first vertex with offsets that wrap a word, for both families. For the shaded-textured one the low words of `G+c94` and `G+c9c` are not 0 (`8001`, `ffff`), and U and V are compared just after `eeb9b` and again as the arguments of `+50`, for a whole vertex and for one made by a crossing, whose U has a fraction;
  - both tile observer calls: `[fd968]`, for the three vertices of a triangle and its close, as g2r1's lane has them;
  - 0x36: the mask byte before and after the call of each bit, eight bits set, none set, and a last byte used in part; the PC at the return;
  - 0x91 and its kin: ECX and EDX, whole, at each call;
  - indices fff, 1000 and 1001 as the first and as a later vertex, with point records placed at both addresses;
  - counts 2aaa and 8000 with a facing that skips the loop: PC;
  - a point's shade dword with a low word that is not 0.
- **Comparison contract:** each new trap lists its live fields. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict and its witness.
- **Residues:** poison of all seven registers and the modelled flags after every converted routine changes nothing in the lanes, the walk (N=2000 and 20000) and g2m's stock pass. Live values, not poisoned, are the ones this spec names. As a control, poison of each named live value is caught. Each script asserts its site count.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2w3's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.
- **Leftovers:** in the scoped lines no register-model global, `sf` or `SET_*` remains. After this slice no drawing code from 393 to 5960 names one, and no bridge or mirror of g2w2 or g2w3 is left.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Second review (`review2-w.md`): 15 to 18 accepted; `tile-return-esi` dropped.

Codex, 2026-12-22 (`review-w.md`): 7 accepted; 8 accepted (both tile callers); 11 accepted (low halves not 0, stop before `+50`); 12 accepted (map gate). Rows and value points came from g2w2.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2v's
