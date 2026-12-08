---
title: 'Story 1.9, slice g2g: G3D''s flat clipper carries its vertices explicitly'
type: 'refactor'
created: '2026-12-07'
status: 'done'
baseline_commit: '223314313c814db4a80355329a3c746f27c67114'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/g3d.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9g2f-g3d-shaded-textured-clipper-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

Give G3D's flat clipper explicit XYZ inputs and intersection results and type HG2D's ABI-off flat close at `+0x40`. Preserve image-backed producers, the `0x27` continuation and retail ABI. See §3 of `~/openfs98-verify/p19g2g/trace.out` and landed run `~/openfs98-verify/p19g2f/run.8MxobA`.

## Boundaries & Constraints

- Implement in `~/source/OpenFS98-19g2g` from `2233143`. Use a three-dword `flat_vertex` in `first0/1/2`, `stage1/2/3`, `emit/emit_raw` and `close0/1/2/3`. Replace the flat clipper's `LOAD_VERTEX`/`STORE_VERTEX` with explicit image accesses. Preserve signed X-high, X-low, Y-high, Y-low tests against depth or wrapped negative depth, equality inside, first/previous slots, out flags and arithmetic first-bit shifts. Keep producers, line projection, other clippers, opcode consumers, the seven globals, `SERVICE`, interpreter and bridge.
- `crossing` takes dividend and divisor bit patterns and endpoint coordinates and returns free axis and depth. Form signed EDX:EAX by shifting the high dword arithmetically and rotating its low bit into the low dword's sign bit. Add the high halves of doubled signed products of the quotient and wrapped deltas to the current coordinates. The four `onto_*` helpers take endpoints and return intersections, storing depth, free axis, then constrained axis (wrapped negative depth on low planes). Adapt only the plane calls in `clip_line_a/b`, preserving swaps and outcodes.
- At first/next `0x206e1a1f/0x206e1b30`, load XYZ from `0x206f90c0`. At entry, intersection and re-entry loads mirror EDX/ECX/EAX/ESI = X/Y/depth/wrapped −depth. Wrappers `0x206e1ed4/0x206e1f13/0x206e1f52/0x206e1f91` retain current/other scratch at `0x206f90c0/0x206f90cc` and restore EBX/ESI/EAX/ECX/EDX with the quotient in EBP.
- Save the current vertex in the previous slot before dispatching the intersection. Inbound reloads that slot after downstream returns and uses the second pass's terminal ECX. Outbound uses its downstream terminal ECX. Rejection returns terminal Y and emission returns the writer continuation. `polygon_next` feeds that result via `table_next` to unchanged `op_plane_facet`. G3D-10 restores only CX, retaining the high half even on rejection, then decrements full ECX.
- At `0x206e1e60` compare signed wrapped absolute X/Y with signed depth, preserve signs on replacement and substitute `(0,0,0x10000)` for zero depth. G3D-9 selects raw `0x206e1e7c` when word `0x206f90f6` is 2. At raw submit, including after clamping, mirror EBX = submitted depth and EDI = record. Keep the ABI-off writer's C continuation.
- Retail `+0x44(record,x,y,depth)` at `0x206e1eaa` and `+0x40(record+0x80)` at `0x206e20ea` use the existing bridge. Hardware EAX is Linkage and ECX/EDX forward the model pair (submitted Y/X at `+0x44`). The bridge leaves hardware EDI under the C ABI. Compare CD hardware EDI with rebuilt model EDI and check actual stack arguments on both. Preserve nested scale writes to model globals separately from hardware nonvolatiles. Software writer `0x20732aa5` echoes Y and updates count and depth bounds even on capacity rejection. Device writer `0x2078d370` leaves cursor and path-dependent volatiles.

### Close tails

At `0x206e1fd0` normal close reloads first vertices in plane order from `0x206f90e4/0x206f926a/0x206f92b2/0x206f923a`, with the same XYZ mirrors. Keep the `0x206f9125` clear and crossing order. Raw goes straight to the gate. At `0x206e2071` decrement `GLOBAL+0x2f0` with wrap and skip on a signed negative result.

| Tail | ECX/EDX at skip or import entry | CD EDI / rebuilt model EDI |
|---|---|---|
| First bit `0x206e1fff` | `close0` residue, including downstream rejection or submission | Closer residue |
| First bit `0x206e2025` | `close1` residue, including downstream rejection or submission | Closer residue |
| First bit `0x206e204b` | `close2` residue, including downstream rejection or submission | Closer residue |
| Count cutoff | Pair entering gate | GLOBAL |
| Normal call, no Y-low crossing | Last reload's Y/X, even after earlier crossings | `record+0x80` |
| Normal call, Y-low crossing | Y-low writer's returned pair | `record+0x80` |
| Raw call | Caller's live pair, including ECX zero from `0x27` | `record+0x80` |

Seed modifier bit 7 and a nonzero `GLOBAL+0x2f4` word. Only called paths load EBX from `0x206f9161`, mask the pointed byte with `0x7f` and pass model EDI's value on the stack. Compare volatile returns immediately after `+0x40` at `0x206e20ed`. Software `0x20732697` preserves EAX/ECX/EDX. Device `0x2078da30` returns cursor, signed vertex delta and remaining capacity. At epilogue exit `0x206e20fe` every path has EAX = GLOBAL and a cleared `+0x2f4` word, with its ECX/EDX and EDI residues preserved.

### ABI-off binding

Add `fs98_hg2d_flat_close`, a void `FS98_STDCALL` function pointer taking one `fs98_addr` surface. G3D calls it without importing volatile results. At attach bind `polygon_close_native`, which converts the address and delegates to the pointer-taking `polygon_close` shared by affine and perspective fallback. That helper clears the colour flag and calls `polygon_close_body(surface, 0)`. Keep the retail adapter's entry ESP and `ret 4`, scratch, and fallback rotation. Bind `device_flat_close_native` in `hg2d_device_dispatch` using `device_commit_body`. Preserve the other commit cells and public `hg2d_device_commit` export backed by `_hg2d_device_commit@4` on ABI-off PE32. Private typed entries have no `@N` suffix and use plain `ret` with caller cleanup.

**Decided (2026-12-07, user):** Checkpoint 1 approved with the full spec (about 2,100 words). Codex implements in `~/source/OpenFS98-19g2g` from `2233143`. The rest of 1.9g2 keeps the traced slice order (no boundaries-first re-plan).

**Ask first** for a retail-ABI change, a new or dropped retail bug, or wider producer/renderer conversion.

**Never** stage, commit or push, edit `AGENTS.md`, kill the shared wineserver or change a gate to pass a regression.

</frozen-after-approval>

## Directed checkpoints

Use named G3D `+0x1c` programs, `ret 16`/`ret 4` stubs with distinct volatile tags, and equivalent CD hardware/rebuilt model checkpoints. Compare ordered calls, image/GLOBAL, PC, marker, guards and canaries. Pin new names and counts before running.

- Exercise all four planes inbound, outbound and on equality, first/repeat and downstream rejection, and both re-entry passes. In `flat-reenter-reload`, rewrite the saved slot during the first downstream call on a later plane to prove independent reload through the shared stage. Retain X-high facet re-entry. Compare endpoint/first/previous slots.
- Check EBP at `0x206e18ca` after the quotient move, wrapper returns at `0x206e1f12/0x206e1f51/0x206e1f90/0x206e1fcf`, then intersection reload. The odd X-high case exposes quotient and axis fraction. For zero divisor and both overflow signs, observe a CD repair or equivalent modeled repair at `0x206e18c6`, then check quotient (`0x80000001` if divisor and high dividend signs differ, otherwise `0x7fffffff`), remainder (`0x7fffffff`) at `0x206e18c8` and completed crossing.
- For direct plane returns, before A's outcode or B's swap-back, check EAX/ECX = low halves of doubled depth/axis products, EBX = divisor, EBP = quotient, ESI = interpolated free axis and EDX = constrained coordinate. After `SET_AL`, A retains upper EAX from the plane result and B from clipped endpoint B's depth, which the swap-back at `0x206e231f–0x206e232a` leaves in EAX.
- Cover clamped zero, raw zero, signed clamp and wrapped `INT_MIN`, two distinct writer ECX tags and rejected reload. Exercise every close tail above, including earlier-only crossing, count wrap and ordered closing submissions. Count repair, early-close and producer witnesses separately.
- Prove flat entry, ordered submissions and close or skip for stream, indexed, shaded map, textured map, shaded-textured map, mesh and one procedural caller. Existing vectors qualify with those observations. Include an ABI-off composition that executes a later command after typed close to check independence from incidental ECX/EDX.
- Keep `count-zero`, `count-one` (first merge `0x10000`) and terminating vectors. Add `count-one-zero-high` for `0→0xffffffff`. Check continuation at `0x206f1a0d`, merged ECX at `0x206f1a10` and full decrement. On both frozen trees replace counter-inferred observation with probes at the iteration header and each executed post-branch edge, matching CD `0x206f1a02/0x206f1a12` before the next instruction. Compare target, cursor, counter and `loop_sp_delta` against each iteration's header ESP. Sample before observer prologue or normalize its frame. Require zero clean deltas. Record injected leakage with intact guards before restoring ESP and unwinding at the witnessed edge, before any out-of-range fetch.

The part A inventory has 44 flat and 16 facet vectors. The three added close
fixtures seed the selected first bit after downstream rejection or submission
and check the closer's ECX, EDX and EDI at the epilogue. The six added line
fixtures cover both ends against X-low, Y-high and Y-low.

## Code map

- G3D [planes and flat clipper](../../src/g3d/g3d.c#L1684), [line callers](../../src/g3d/g3d.c#L2109), [table continuation](../../src/g3d/g3d.c#L2477), [facet loop](../../src/g3d/g3d.c#L10697) and [types](../../include/fs98/g3d.h#L10).
- HG2D [software close](../../src/hg2d/hg2d_fill.inc#L262), [attach](../../src/hg2d/hg2d.c#L289), [device dispatch](../../src/hg2d/hg2d_device_scene.inc#L4) and [commit](../../src/hg2d/hg2d_device_commit.inc#L6).
- Harness [facet observer](../../tools/difftest/g3ddiff.c#L3551), [flat mutations](../../tools/g3d_breaks.py#L140) and [facet mutations](../../tools/g3d_breaks.py#L274).

## Mutation manifest

Run frozen N=2000 breaks. Re-anchor all 83 landed perturbations and add the seven below for **90 cases and 89 catches per tree**. `plane-facet-skip` is the sole historical crash miss. Runner, comparator and anchor audit agree on names, unique substitutions, applicability, checkpoints, fields and counts. Require completed exit 1, positive `N differ` and the named mismatch. Crashes, timeouts, guard failures and unrelated differences fail the catch. Pin golden and mutated results by plane, direction and event occurrence. Preserve `st-face-skip` as count × 5, the two `ST_INTERSECTION` field checks and both header-carry mutations on both trees. Save per-case statuses and field reports.

| Re-anchored cases | Effect and witness |
|---|---|
| `crossing-carry`, `crossing-double`, `onto-x-high-sub` | Drop odd carry, drop axis doubling, change only EDX numerator from depth−X to depth+X with divisor intact. `flat-x-high-odd` checks EBP, axis, EBP respectively. |
| `onto-y-low-neg`, `first-outside`, `stage2-plane` | Drop negation or make the strict test inclusive. Check Y on `flat-y-low-crossing`, flags on `flat-x-high-equality` and `flat-y-high-equality` respectively. |
| `stage-reenter`, `emit-zero-w`, `emit-clamp-sign` | Test flag 2, substitute `0x8000`, drop X's negative sign. Check ordered submissions on `flat-reenter-reload`, depth on `flat-clamped-zero` and X on `flat-clamp-negative-x`. |
| `close-count`, `close-stage3` | Omit decrement or both Y-low reload and closer. Check count on `flat-close-cutoff`, submission on `flat-close-y-low`. |
| `facet-software-y`, `facet-reenter-result` | Return input Y or first X-high downstream pass's terminal ECX (rejection or writer), keeping the second pass and its effects. Check terminal ECX on `safe-signed-index` and `reenter-accept`. |

| New case | Perturbation, witness and field |
|---|---|
| `flat-quotient-ebp` | Keep old EBP, `flat-x-high-odd` quotient EBP |
| `flat-reenter-stale` | Reuse intersection, `flat-reenter-reload` second-pass XYZ and terminal ECX |
| `flat-raw-clamp` | Clamp raw, `flat-raw-zero` submitted XYZ |
| `flat-close-stale-pair` | Use prior emission, `flat-close-last-reload` pre-close ECX/EDX |
| `flat-close-skip-y-low` | Suppress crossing emission after reload, `flat-close-y-low` ordered submission |
| `flat-loop-stack-leak` | Leave one word, `count-one` taken-edge `loop_sp_delta` |
| `flat-loop-signed-branch` | Treat the full-width count as signed in the loop branch, `count-one-zero-high` destination changes from `0x206f1a02` to `0x206f1a12` |

## Mixed PE32 probe

Use real CD, rebuilt retail-ABI and relocated ABI-off pairs, real scale, and host memmove ECX=7. Check distinct writer continuations, edge/canvas and surface writes and g2f fallback/composition. At software attach, snapshot `+0x28c00`, device activation `+0x28880`, cache reuse and restored software execution, verify callable addresses and neighboring slots. `+0x40` equality gates copying the entire active table. Assert both cleanup conventions and balanced ESP.

For positive and negative signed device deltas assert cursor `+0x5ee4` updated from `+0x8848` and capacity `+0x5ee8` decremented by the arithmetic right shift of the wrapped cursor difference by five. Compare direct ordinary/flat matrix scratch `+0x4164` against each callee's own entry ESP minus 64/68 bytes respectively. ABI-off retains the sentinel.

Track binding breaks separately. Independently redirect each ABI-off slot to a probe-only `void FS98_STDCALL(fs98_addr)` no-op and execute it through G3D after dispatch. Require balanced ESP and intact guards. `flat-bind-software-close` must mismatch canvas on `flat-software-close`. `flat-bind-device-close` must mismatch both cursor and capacity on `flat-device-close`.

## Acceptance

- Keep queue/evidence in `~/openfs98-verify/p19g2g`. Adapt g2f's queue, comparators, anchor audit, mixed probes, identity build and symbol check. Use `nice -n 19`, `-j 2`, `CMAKE_BUILD_PARALLEL_LEVEL=2`, frozen break trees and shared-prefix Wine under `flock ~/openfs98-verify/wine.lock`. Budget five hours and 13 GB.
- Preflight CD/image hashes, keep/arena/divide/retail-bug lints and same-root inventory. Compare identity builds with only COFF timestamp, PE checksum and export timestamp masked. Require identity for `MAIN.DLL`, `difftest/MAIN_ours.dll`, `HG2D.DLL` and `hg2d-diff/HG2D_ours.dll`. Allow G3D and its harness changes. Independently require ABI-off HG2D to change.
- Build observation instrumentation separately from identity and flight builds. Smoke then run both frozen trees at N=20000 after harness edits. Require zero unexpected differences and directed faults, 44 flat, 16 facet, 19 row, 32 shaded, 53 textured and 52 shaded-textured vectors. Retire the pre-fix baseline PC allowance and require landed g2f PC/marker and fallback parity on both trees. Keep repair and matched drawing-fault accounting and 1.9g's random draw layout rule. Require manifest verdicts and a clean mixed probe.
- Keep g2f HG2D gates at N=20000 per tree. Pin `polygons` 1,576,250, `fills` 7,720,000, `matrix_vertices` 1,256,250, `matrix_fills` 4,600,000, `device_projected` 4,820,000, `device_commit` 1,920,000 and `device_scene` 6,880,000. Require zero differences and unrepaired faults, matrix scratch witnesses and equal nonzero device counters.
- Require 74 software flight verdicts per tree per mode (G3D alone and all ours), eight Direct3D flights per tree at `640x480x16`, paired sound-on/no-sound evidence and `reg_contracts.sh G3D` parity. Record proof in G3D/HG2D module docs, tools, open differences and deferred work.

## Review Triage Log

**Spec review (Codex, 2026-12-07, p19g2g/spec-review.out)**

1. Folded in model mirrors, bridge inputs and nested scale effects.
2. Folded in close tails and observable epilogue writes.
3. Folded in wrapper, direct line and divide-repair checkpoints.
4. Folded in zero-high count-one and actual edge observations.
5. Folded in exact perturbations and event-specific verdicts.
6. Folded in shared helper, cleanup and cache lifecycle.
7. Folded in executable redirects, signed commit delta and entry-relative scratch.
8. Folded in observed producer routes and post-close composition.
9. Folded in manifest totals, landed PC parity and artifact identity.

**Implementer stop (Codex, 2026-12-07, p19g2g/implementer.md):** the direct-line B checkpoint named endpoint A's restored depth as EAX's upper bits; the CD swap-back at `0x206e231f–0x206e232a` leaves clipped endpoint B's depth there (and `swap_ends` already matches). Corrected the checkpoint text, outside the frozen block.

**Queue comparator (2026-12-07, run.S0bLmO):** Acceptance pinned HG2D `fills` at 2,720,000 operations, an older figure; the current suite (wide fixtures, `docs/modules/hg2d.md:1712`) runs 7,720,000, and both trees matched it with 0 differences. Corrected the pin and resumed the queue from its comparison step.

**Code review (Codex, 2026-12-07, `p19g2g/review-codex.md`):** seven findings (four medium, three low), all verification gaps; no production defect. All were fixed in one round in two parts (`p19g2g/fix-codex.md`):
- The rebuilt facet observer reported the taken edge from an added `if` (1). It now samples destination, cursor, counter and ESP at the loop branch's real target, with a signed-branch control for `count-one-zero-high`.
- The cache probe could not tell a `+0x40` gate from a `+0x44` gate (2). Reuse now perturbs `+0x44` alone, and a `+0x40`-only change must restore the full `0xc0` bytes.
- The real close's return registers were unobserved (3). The probe captures EAX/ECX/EDX after both real closes, and a tagged ABI-off close wrapper proves G3D keeps its modelled pair.
- Several verdicts accepted another field (4). `flat-close-skip-y-low`, `stage2-plane` and `st-face-skip` now require their exact submission, flag occurrence and PC/marker transition in the runner, anchor audit and comparator.
- `flat-reenter-stale` perturbed the two trees differently (5). Both snapshot the intersection before dispatch, and the fixture pins a distinct depth.
- Tail and line paths were unpinned (6). Three first-bit close fixtures with downstream residue and six direct-line fixtures (X-low, Y-high, Y-low) bring the flat lane to 44 vectors.
- `G3D_TRACE` logged stale crossing-entry registers (7). Trace builds take an explicit entry snapshot; the trace matches retail and the normal DLL is unchanged.

## Implementation Notes

Codex implemented it in `~/source/OpenFS98-19g2g` (`p19g2g/implementer.md`). The full proof passed on 2026-12-08 (`~/openfs98-verify/p19g2g/run.yMGB6e`):
- **Directed vectors:** g3ddiff N=20000 is 0 differ on both trees, with 44 flat vectors, 16 facet, 19 row, 32 shaded, 53 textured and 52 shaded-textured.
- **HG2D:** all sixteen suites match at N=20000, including the pinned flat totals.
- **Breaks:** 89/90 on both trees. The one miss is `plane-facet-skip`'s historical crash; every new case is caught on its named witness.
- **Flights and registers:** every sound-on difference matched on its no-sound retry. The candidate-only ANTILLES sound-on nondeterminism is accepted on the g2f baseline precedent recorded in `prior-sound-outcomes.txt`. Direct3D and the register contracts pass.

## Verification

Run `P19G2G_PREPARE_ONLY=1 bash ~/openfs98-verify/p19g2g/queue.sh` for preflight. Run without the flag for `All acceptance gates passed`.
