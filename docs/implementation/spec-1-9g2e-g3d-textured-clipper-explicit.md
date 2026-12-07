---
title: 'Story 1.9, slice g2e: G3D''s textured clipper family carries its vertices explicitly'
type: 'refactor'
created: '2026-12-06'
status: 'done'
baseline_commit: 'e15b45648016a690fa9be1ede8d7bacce6a995ee'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/g3d.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9g2d-g3d-shaded-clipper-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's textured clipper family passes its vertex through the modelled registers: `g3d_edx` = x, `g3d_ecx` = y, `g3d_eax` = depth, `g3d_esi` = -depth, `g3d_ebx` = U and `g3d_ebp` = V (full 16.16). They feed HG2D `+0x48` (vertex, six arguments) and `+0x4c` (close) through `import_call`.
- **The entry points:**
  - the facet `0x20` (`op_textured_facet`, retail `206f0850`) and face `0x60` (`op_textured_face`, `206f0bb7`), with their indexed vertex helpers, the flat map route and the fast triangle/quad gate (`0x7d`, `GLOBAL+0x12a4 & 8`);
  - terrain: `0x15`'s `grid_triangle` and `0x3d`'s `tile_vertex`/`tile_triangle`/`tile_triangle_close`, which reach the fast triangle.
- **What the family keeps in the image:** the stages (`first0-2_t`, `stage1-3_t`, `close0-3_t`), the crossing (`crossing_textured`, `onto_*_t`, `cross_with_t`) and the emitters (`emit_t`, `emit_raw_t`) keep the first and previous vertices in image slots, with U/V at slot `+0xc/+0x10` and the crossing's scratch U/V at `206f921f/206f9223`.

No stock textured loop or continuation reads a renderer register result (trace A): `0x20/0x60` restore their own count and cursor, and the fast subdivision already takes explicit vertices. Ours matches retail today. Even so, ABI-off builds call the renderer slots without a typed contract, and the clipper cannot leave the register model.

**Approach:** the fifth slice of 1.9g2, following 1.9g2d's pattern. Shaded-textured (`+0x50/+0x54`, `0x7a/0x7b`) follows as its own slice.
- **The clipper:** a private textured vertex value (x, y, depth, U, V) passes through the stages, crossing and emitters.
- **The facet and face:** `0x20`/`0x60` own their operand cursor and count; `textured_uv` produces the U/V pair from the cursor.
- **Terrain:** `tile_triangle` fills a local three-vertex array that `tile_triangle_close` takes.
- **ABI-off:** binds typed `FS98_STDCALL` software and device `+0x48`/`+0x4c` entries.
- **Retail ABI:** behaviour is unchanged.

Trace: `~/openfs98-verify/p19g2e/trace.out`.

## Boundaries & Constraints

**Always:**
- **Base:** the landed commit holding 1.9g2d. It is the baseline for both identity and behaviour. Keep 1.9e–1.9g2d's contracts: the 15 facet, 19 row and 32 shaded directed vectors run strictly on both trees, and their mutations and probe checks stay. Keep every kept retail bug, plus these behaviours:
  - **G3D-9:** the raw first/next/close bypass when `206f90f6 == 2` (`emit_raw_t` enters after the clamp and the ESI assignment).
  - **The general path's count:** full-width ECX. Count 1 starts its continuation with ECX zero and wraps to `0xffffffff` on the first `loop`; count 0 starts at `0xffffffff`.
  - **Index asymmetry:** the first index scales in a dword, the next in a word (`textured-next-wrap`); indexed UV adds `GLOBAL+0xc96/+0xc9e` as wrapped words before the shift into 16.16; `0x68` can set the U offset.
  - **G3D-11's existing fix** of the `0x60` fast triangle's packing (`206f0cec`). G3D-12 (`0x7b`) belongs to the next slice.
  - **Tile:** the dword offsets `GLOBAL+0xc94/+0xc9c`, the literal return-address words in `206fd968`, and texture-off tiles going through the shaded family.
  - **Software HG2D:** the ineffective capacity branch, the fallback close's register rotation (HG2D-4/HG2D-5 and the documented G3D bridge gap stay as they are).
  - **The host divide repair** in the crossing, the x87 order and the control word.
- **Stages, closers and emitters:**
  - **Inputs:** `first0-2_t`, `stage1-3_t`, `close0-3_t`, `emit_t` and `emit_raw_t` take the current vertex and return `void`.
  - **Crossings:** `crossing_textured`, `onto_*_t` and `cross_with_t` take explicit endpoints and return the intersection. They keep their scratch writes and retail's arithmetic (`206ed710`-`76d`): the signed dividend, the repaired quotient in EBP from `206ed71a`, the high dword of each doubled signed product, and both U and V fractions. At the wrapper's exit (`206edf76` and siblings), retail restores all six input registers, so EBP holds the **input** V; the following scratch load then installs the **intersection** V. Keep `g3d_ebp` mirrored at both points, as today.
  - **Mirrors before `+0x48`:** modelled EAX = submitted depth, ECX/EDX = submitted Y/X, EBX/EBP = U/V, EDI = record, and ESI = U on `emit_t` or the wrapped `-depth` on `emit_raw_t`. `import_call` seeds hardware EAX with the Linkage base and captures EAX/ECX/EDX; nonvolatiles are observed on the G3D side, and existing callback behaviour is preserved.
  - **Re-entry:** the stage saves the current vertex and sends the intersection downstream, then reloads the saved vertex from its stage slot and sends it downstream independently.
- **Entry points:** `textured_first`, `textured_next` and `textured_close` stay image-backed. `textured_start`, `textured_end`, `textured_off`, `fast_test`, `mid_vertex`, `fast_triangle`, `fast_quad`, `fast_draw`'s image-backed entry calls and `grid_triangle` keep their bodies and signatures.
- **The close:**
  - It reloads the first vertex for each closer; a later reload replaces an earlier result.
  - **Skipping `+0x4c`:** first-bit exits and the signed decrement of `GLOBAL+0x2f0` (`206ee166`), as today. Every exit sets EAX to GLOBAL and clears the word at `GLOBAL+0x2f4`.
  - **What reaches `+0x4c` under the retail ABI** (three cases):
    - **normal close, no crossing in the last (Y-low) closer:** that closer's loaded Y/X;
    - **normal close, the last closer crossed:** the ECX/EDX its `+0x48` call returned; an earlier closer's emitted tags are overwritten by a later reload;
    - **raw close** (`206ee0a2`, G3D-9): it jumps straight to the count gate with its entry ECX/EDX. On the general indexed route the final `loop` leaves ECX zero and the last raw `+0x48` supplies EDX.
  - **At close return:** EAX = GLOBAL, ECX/EDX from `+0x4c` on the called path, and the `+0x2f4` word cleared on every path.
  - **The calls:** `+0x48` receives `(record, x, y, depth, U, V)` with the clamped X/Y in EDX/ECX; `emit_t` leaves U in ESI, `emit_raw_t` does not. `+0x4c` receives `record + 0x80`.
- **`0x20`/`0x60`** (`206f0859`-`08eb`, `206f0bc0`-`0c67`): the six-byte operand cursor and full-width count become locals passed explicitly to `textured_vertices`, `textured_vertex_first`, `textured_vertex_next`, `textured_fast_shape` and `textured_fast`.
  - **Order, unchanged:** read and zero-extend the encoded count; facing test; on the draw route seed full ECX; first submission; each later submission restores full ECX/ESI and advances six bytes; `loop`; close; then the PC write.
  - **PC:** `PC += (uint16_t)(6 * encoded_count + header)`, with header `0xe` (`0x20`) and `0x10` (`0x60`), on both the draw and facing-away routes.
  - **Counts 0/1/2:** across the first `loop`, ECX goes `ffffffff→fffffffe`, `0→ffffffff` and `1→0`.
  - The low-word and full mirrors to `g3d_ecx`/`g3d_esi` stay where today's code writes them.
- **Fast gate:** with `0x7d` set and the map off, `GLOBAL+0x12a2 = 1` is written **before** the bit-3 and count tests, and the epilogue clears it. Index scaling: the general first index and every fast-packer index scale in a dword; the general next shifts AX, then zero-extends.
- **Tile:** `tile_vertex` fills an explicit destination slot of `tile_triangle`'s local array, in reverse order (`2 - i`); `tile_triangle_close` takes the array. The private `tile_tri` accumulator and the one-use `tile_triangle_start` wrapper go: retail `206ea396` always calls `textured_start` (`206ec76d`), and its `0x206fdc31` compare is dead. Keep the signed-16 index extension before scaling, the wrapped dword U/V additions, and the four `206fd968` return-address writes per triangle (one per vertex and one at close, `206ea413/206ea490/206ea4dd`).
- **Unchanged here:** all seven `g3d_*` globals, `import_call`, `SERVICE`, `interpret`, the shaded and flat families, the fast subdivision's recursion and the grid generator.
- **Retail ABI:**
  - `emit_t`, `emit_raw_t` and `textured_close` keep calling `+0x48`/`+0x4c` through `import_call` with today's register mirrors.
  - Same-root builds of `bin/MAIN.DLL`, `bin/difftest/MAIN_ours.dll`, `bin/HG2D.DLL` and `bin/hg2d-diff/HG2D_ours.dll` are byte-identical to the baseline's, with the COFF timestamp, PE checksum and export timestamp masked. The CD inputs are checked by hash, and the image-hash gates pass. The G3D PE may change.
- **ABI-off:** `include/fs98/g3d.h` gains `fs98_hg2d_textured_vertex` (`void (record, x, y, depth, u, v)`) and `fs98_hg2d_textured_close` (`void (surface)`), both `FS98_STDCALL` with a 32-bit `fs98_addr` record or surface.
  - **G3D:** `emit_t`, `emit_raw_t` and `textured_close` call through these types.
  - **HG2D, four Linkage wrappers,** all `FS98_STDCALL` (caller cleanup, plain `ret` on ABI-off PE32) taking `fs98_addr`:
    - **Software:** `DllMain` binds a vertex wrapper around `textured_vertex_body` and a close wrapper around the affine close, converting `fs98_addr` inside. The existing ABI-off `textured_vertex` and `affine_close` (`void *`, file-local `STDCALL`) are not bound directly. The close still calls plain polygon close when the low word of `GLOBAL+0xcb6` is zero, and the ABI-off optimized-capability probe (`hg2d_init.inc:57`) keeps pointing at the bound software close.
    - **Device:** `hg2d_device_dispatch` binds private entries: a vertex wrapper around the UV vertex body and a void close wrapper around `device_commit_body`, at the `+0x28880` patch, the lazy snapshot and the active copies. The existing ABI-off `hg2d_device_uv_vertex`/`hg2d_device_commit` (`STDCALL`, commit returns a cursor) stay as the exports.
  - **Unchanged:** the public undecorated device exports mapped to their `@24`/`@4` implementations, the other commit slots (`+0x40/+0x54/+0x78`) and every retail adapter.
- **Light builds and Wine:** `nice -n 19`, `-j 2`, `CMAKE_BUILD_PARALLEL_LEVEL=2`; Wine in `~/.wine` only under `flock ~/openfs98-verify/wine.lock`, never `wineserver -k` there; breaks from frozen copies; evidence in `~/openfs98-verify/p19g2e`. A full queue takes about 13 GB: check free space before starting one.

**Decided (2026-12-06, user):** Checkpoint 1 approved with the full spec (about 4,400 tokens). Codex implements in `~/source/OpenFS98-19g2e` once 1.9g2d is committed, from that commit.

**Decided (2026-12-06, user):** `textured-cross-v` is not a no-op (it removes the V product's `<< 1` doubling and is caught at the baseline, 15 differ); the spec-review claim was wrong. Keep it live on both trees and add `textured-cross-v2`.

**Ask first:**
- any retail-ABI behaviour change, including fixing a mismatch a directed witness exposes (for example a live consumer of the fallback rotation);
- a new or dropped retail bug;
- touching the shaded-textured family, the fast subdivision's recursion, or removing the register globals;
- a verdict that differs from the baseline without a recorded reason.

**Never:**
- stage, commit or push;
- edit `AGENTS.md`;
- change tools only to make evidence pass;
- count a build failure, crash, fault, guard or timeout as a caught break.

## I/O & Edge-Case Matrix

The directed vectors are end-to-end textured programs. Compare between retail and ours: the emitted arguments and their order; the ECX/EDX reaching `+0x4c` under the retail ABI; the image scratch and flags; GLOBAL; the PC and a following marker; ESP and the canaries. At crossing and emit hooks, compare the modelled registers (EBP as the quotient during the crossing and as V after; ESI before `+0x48`) with retail's hardware registers; the landed baseline gets equivalent observation points that read its actual modelled registers. Bounded vectors require the stop checkpoint and intact canaries in place of a following marker.

| Scenario | Expected |
|---|---|
| Each plane: equality, first rejection, repeat rejection, exit crossing | The retail submissions. |
| Re-entry, with either pass clipped further, accepted or rejected | The intersection processed downstream, then the reloaded vertex. |
| X-high re-entry where the first downstream `+0x48` rewrites saved X at `0x206f929a` from 4 to 8 | The second submission uses 8. |
| Two crossings whose final U/V change if the first crossing's fractions are truncated | Retail's U/V. |
| A repaired divide in the crossing | Retail's U/V. |
| Zero depth; signed X/Y clamp; raw `206f90f6 == 2` | `(0,0,0x10000)`; the clamped values; the raw path's arguments and its skipped clamp. |
| Close: no crossing; crossing in the last closer; an earlier closer emitting before a later reload; raw close after an indexed route | The three `+0x4c` input cases above; EAX = GLOBAL and the `+0x2f4` clear on return. |
| Each first-bit exit; the negative-count cutoff | `+0x4c` skipped as retail skips it; the decrement and `+0x2f4` clear as retail's. |
| `0x20`/`0x60`: first/next index `0x1000` asymmetry; wrapped word UV offsets; facing away; the flat map route | The retail sequence and PC. |
| `0x20`/`0x60`, count 2 with a nonzero renderer ECX high half | Finishes through the close. |
| `0x20`/`0x60`, encoded counts 0 and 1 | Modelled ECX on both sides of the first `loop` and the actual branch (`0→ffffffff`, `ffffffff→fffffffe`); then a checkpoint stops both sides before any further fetch, with intact canaries. |
| `0x20`/`0x60`: high-bit encoded count and index (`0x8000`) | Retail's PC and scaling. |
| Fast gate: `0x7d` on/off, bit 3, count 3/4, the map | The retail route, with `GLOBAL+0x12a2` observed at the route decision. `0x20` triangle/quad and `0x60` quad against the CD. |
| `0x60` fast triangle (G3D-11 fix), both rebuilt trees | An asymmetric ordered vertex/UV sequence, depth word zero, a balanced stack and a following marker. |
| `0x15` both diagonals; `0x3d` tile modes, lit `0x88/0x89`, texture-off and mode `0x22` oversized-flat controls | The retail sequence; the four ordered `206fd968` values per triangle; a texture-off sentinel that survives; U/V offsets with distinct nonzero upper and lower halves. |
| Boundaries (g2d's set): a second downstream crossing on both re-entry halves; `INT_MIN` signed magnitude; a zero divisor and both overflow-repair signs; the close counter `0x80000000 → 0x7fffffff` | Retail's submissions, with exact repair and submission counts. |

</frozen-after-approval>

## Code Map

- **`src/g3d/g3d.c`:**
  - `:3632-3975`: the textured clipper: `crossing_textured` `:3652`, `ONTO_TEXTURED` `:3689`, `emit_raw_t` `:3719`, `first2/1/0_t` `:3726/:3738/:3751`, `textured_first` `:3766`, `cross_with_t` `:3791`, `STAGE_T` `:3807`, `textured_next` `:3849`, `emit_t` `:3886`, `CLOSE_T` `:3921`, `textured_close` `:3939`.
  - `:3976-4060`: `textured_start`, `textured_uv`, `textured_vertex_first/next`.
  - `:4136` `fast_draw`; `:4271` `textured_fast_shape`; `:4308` `textured_vertices`; `:4325` `textured_fast`; `:4352` `op_textured_facet`; `:4387` `op_textured_face`.
  - `:12547` `tile_vertex`, `:12604` `tile_triangle_close`, `:12619` `tile_triangle`.
  - `:665` `import_call`; g2d's shaded family (`:3062-3360`) and `op_shaded_facet` are the pattern to follow.
- **HG2D:**
  - `src/hg2d/hg2d_textured.inc:37`, `:80-90`: the software vertex body, adapter and ABI-off wrapper.
  - `src/hg2d/hg2d_affine.inc:265-330`: the software close and its fallback.
  - `src/hg2d/hg2d_device_vertices.inc:107`: the device UV vertex; `hg2d_device_commit.inc`: the commit and g2d's `device_shaded_close_native`.
  - `src/hg2d/hg2d.c:296-297` (the `DllMain` bindings) and `hg2d_device_scene.inc:28` (the dispatcher).
- **`include/fs98/g3d.h`:** the shared types.
- **`tools/difftest/g3ddiff.c`:** the textured generator and `+0x48/+0x4c` stand-ins (`:764`, `:1842`); grid and tile steering (`:2498`); g2d's directed shaded lane and observers (`:4900-5250`), the template.
- **`tools/g3d_breaks.py`:** `textured-cross-v`, `textured-offset`, `textured-next-wrap`, `fast-*` (`:219-227`), `tile-*` (`:314-338`); the verdict at `:487`.
- **`~/openfs98-verify/p19g2d/*`:** the queue, comparator, identity check, anchor audit and mixed PE32 probe, to adapt.

## Tasks & Acceptance

**Execution:**
- [x] **`src/g3d/g3d.c`:** the explicit textured vertex through the stages, crossing, emitters and closers; the `0x20`/`0x60` cursor and count locals; the tile array; the ABI-off typed calls.
- [x] **`src/hg2d/*` and `include/fs98/g3d.h`:** typed ABI-off software and device `+0x48`/`+0x4c` entries and their bindings. All new HG2D code is ABI-off only.
- [x] **`tools/difftest/g3ddiff.c`:** a directed textured lane covering the matrix, run through G3D `+0x1c` and kept out of the random generator. Six-argument and one-argument stubs (`ret 24`/`ret 4`) log the arguments and incoming ECX/EDX and leave distinct ECX/EDX with different high halves. Observers compare modelled registers with retail's hardware ones. Guards, canaries, a bounded stop and a separate fault status; failures count in the final `N differ`.
- [x] **`tools/g3d_breaks.py`:** new cases at N=2000, each with a named witness vector that must produce a completed mismatch:
  - `textured-cross-u` (a lost U fraction) and `textured-cross-v2` (a lost V fraction; the existing `textured-cross-v`, which drops the V product's doubling, stays a live mutation compared by name on both trees);
  - `textured-reenter-reload` (the cached vertex instead of the reload; witness: the X-high rewrite vector);
  - `textured-close-input` (the wrong last close input);
  - `textured-raw-clamp` (the raw path clamps) and `textured-raw-close` (the raw path skips the close), separately;
  - `textured-count-width` (a word-sized loop count; witness: count 1, since a zero-extended 16-bit counter passes count 2);
  - `textured-fast-pack` (the `0x60` fast triangle's packing order);
  - `tile-uv-width` (a word instead of a dword tile UV offset);
  - observer mutations removing the EBP and the ESI mirrors, each caught on a named vector.

  Re-anchor `textured-offset`, `textured-next-wrap`, the `fast-*` cases, `tile-uv-offset`, `tile-first-word` and `tile-ret` by effect, each matching once. Pin the mutation-to-witness mapping in the runner, the queue's comparator and the anchor audit together. Require the exact directed vector set and zero directed faults on both clean trees, and extend the runner's fault/guard rejection to the textured lane.
- [x] **`~/openfs98-verify/p19g2e/`:** adapt the g2d queue, comparator (with the new directed counts and witness names), identity check and anchor audit; extend the mixed PE32 probe.
  - **Setup:** real G3D and HG2D at distinct bases with the real scale callback; software → Direct3D → software through the real dispatcher; the host move stub leaves ECX = 7.
  - **Real-renderer oracle:** the same textured programs on the CD pair, the rebuilt retail-ABI pair and the ABI-off pair. Check software edge and canvas state, device UV/fan/batch state, ESP after caller cleanup for six and one arguments, the fog classes, active and fallback closes and PANELS' preserved EBX. Pin the fallback rotation at the HG2D boundary separately from the known G3D bridge gap.
  - **Symbol check:** export RVAs separately from the active and cached Linkage RVAs; typed entries end in a plain `ret`, the exports in `ret 24`/`ret 4`.
  - **Cross-ABI comparison:** shared edge, canvas, fan and batch state across all three pairs. Retail paths assert the fallback rotation and the optimized scratch relative to each actual entry ESP; ABI-off asserts caller cleanup and unchanged scratch sentinels at `+0x4164` and `+0x5e04`. The documented HG2D-5 pixel exception stands if that sequence is exercised.
  - **Mutations:** a vertex and a close mutation, each finishing with a named active-software, fallback or device state mismatch and intact stack guards.
- [x] **Docs:** `docs/modules/{g3d,hg2d}.md`, `docs/tools.md`, `docs/open-differences.md` (the ABI-off `+0x48/+0x4c` statements), `deferred-work.md` (mark g2e done; shaded-textured next).

**Acceptance Criteria:**
- **Lints:** given the diff, then the keep, arena (ratcheted against the baseline), divide and retail-bug lints pass.
- **Identity:** given same-root builds, then the identity gate above holds and the image hashes pass.
- **g3ddiff:** given `N=20000 tools/ofs g3ddiff-run` on the unbroken baseline and the candidate, both with the new harness, then both report 0 differ; the textured lane, the 15 facet, 19 row and 32 shaded vectors pass; textured close and vertex totals are recorded per tree under 1.9g's layout decision (g2d: 139,954 closes, 532,441 vertices).
- **hg2ddiff:** given these suites at N=20000 on both trees, then every count matches and each reports 0 differ: `textured` 1,336,250 (0 faults); `affine` 3,120,000 (0 faults); `optimized` 4,120,000 (0 faults); `device_vertices` 7,700,000; `device_commit` 1,920,000; `device_scene` 6,880,000. The affine fallback rotation vector and both optimized saved-stack vectors stay pinned.
- **Probe:** given the mixed probe, then it reports 0 differ and both mutations are caught.
- **Breaks:** given G3D breaks from frozen copies, then the verdicts are equal by name on the common set; `plane-facet-skip`'s historical crash counts as a miss; every new case is caught on the candidate on its named witness.
- **Flights and registers:** given 1.9g2b's criteria, then all pass with equal findings: G3D alone and all ours in software (74 valid verdicts per mode and tree, recorded retries, paired no-sound controls); Direct3D on eight flights at `640x480x16`; `reg_contracts.sh G3D`. The report keeps both the sound-on and the no-sound outcome; a candidate-only sound-on mismatch where both retail captures agree needs a recorded explanation (for example the same flight differing on a baseline in an earlier queue) or the user's approval.

## Implementation Notes

Codex implemented it in `~/source/OpenFS98-19g2e` (`p19g2e/implementer.md`). The full proof passed on 2026-12-06 (`~/openfs98-verify/p19g2e/run.IrbG8h`):
- **Directed vectors:** g3ddiff N=20000 is 0 differ on both trees. It ran 53 textured vectors, plus 15 facet, 19 row and 32 shaded.
- **Totals:** textured totals are 138,820 closes and 527,797 vertices on both trees.
- **HG2D:** all nine suites match at N=20000.
- **Breaks:** baseline 41/42, candidate 55/56. The one miss is `plane-facet-skip`'s historical crash on both. The inherited `fast-ratio`, `tile-diag` and `tile-fit` are caught on both at N=2000.
- **Flights and registers:** every sound-on difference matched on its no-sound retry. The candidate-only STKITTS sound-on difference also occurred on the 1.9g2d baseline. Direct3D and the register contracts pass.

## Spec Change Log

## Review Triage Log

**Spec review (Codex, 2026-12-06, `p19g2e/spec-review.out`):** eleven findings (one high, nine medium, one low).
- Folded in: the three `+0x4c` input cases including raw close (2); the register mirrors and observation points (3); the actual `0x20/0x60` order, PC formula and count transitions (4); the fast-gate write and index scaling (5); tile packing, return-address writes and controls (6); the existing HG2D wrappers and the fallback branch (7); falsifiable witnesses and g2d's boundary set (8); the V crossing mutations, split raw mutations, observer mutations and fault rejection (9); the probe's cross-ABI comparison (10); keeping both flight outcomes (11).
- Dismissed (1): "the texture-off tile start already differs from retail". The CD bytes at `206ea396` are `cmpw $0,0x206fdc31; call 206ec76d; ret`: nothing reads the compare, and `206ea3a4` (`call polygon_count`) has no callers, so retail runs `textured_start` on both branches, as ours does.

**Code review (Codex, 2026-12-06, `p19g2e/review-codex.md`):** five findings (three medium, two low), all verification gaps; no code defect. All were fixed in one round (`p19g2e/fix-codex.md`):
- A bounded-count loop-condition change passed (1). Fixed with the `TEXTURED_LOOP_EDGE` observer and the `textured-count-branch` break (witness `facet-count-zero`).
- The `0x8000` vectors stopped before the PC write (2). Fixed with `facet-high-count-pc` and the `textured-pc-width` break.
- The intersection-V EBP mirror was unobserved (3). Fixed with the `TEXTURED_INTERSECTION` observer and the `textured-intersection-ebp` break (witness `fractional-crossings`).
- The mixed probe now checks the retail fallback's `+0x4164` write (4).
- The anchor audit maps `shaded-cross` to `fractional-crossings`, as the runner does (5).

The queue's comparator also expected one software operation too few per vector; both trees count 5/5/4. That was corrected in `compare_runs.py`, not in the repo.

## Design Notes

The textured renderer calls only have side effects that G3D's loops never read, so the typed entries return nothing. The fast subdivision already passes explicit vertices, so it stays; only its entry from `0x20`/`0x60` and the tile packer change. The fallback close's hardware register rotation is an HG2D-internal effect the G3D bridge already loses (documented); this slice neither fixes nor widens that gap.

## Verification

**Commands:**
- `bash ~/openfs98-verify/p19g2e/queue.sh`: expected output `All acceptance gates passed`.
