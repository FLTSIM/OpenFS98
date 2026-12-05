---
title: 'Story 1.9, slice g2b: G3D''s flat facet continuation (opcode 0x27) becomes explicit'
type: 'refactor'
created: '2026-12-04'
status: 'done'
baseline_commit: '0eba760'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/g3d.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9g2a-g3d-scale-and-native-dispatch.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** opcode `0x27` (`op_plane_facet`, `src/g3d/g3d.c:10630`, retail `206f1978`) carries its loop counter through a register.
- The first submission (`206f19f5`) can emit or reject. Retail then restores `CX`, decrements the word and zero-extends it (`206f19fb`–`206f19ff`), so that call's high half is discarded.
- Each later vertex goes `206f1a08 → 206e3aef → 206e1b30` through the flat clip stages to `emit`/`emit_raw` and HG2D `+0x44` (`206e1eaa`).
- The full ECX that comes back, whether or not anything was emitted, is merged at `pop cx` (`206f1a0e`) as `(result & 0xffff0000) | saved_low_count`. `loop` (`206f1a10`) decrements the whole dword (G3D-10).

Ours models this through `g3d_ecx` and `import_call`'s ECX capture. Under the retail ABI that matches retail on normal returns: a static composition check, trace section B. In an ABI-off build the HG2D call has no contracted result, so the counter is undefined.

**Approach:** the second slice of 1.9g2, `0x27` only. The user split `0x36` into 1.9g2c on 2026-12-04. The continuation becomes an explicit C value from the vertex submission back to the loop:
- **G3D:** the submission chain returns it, and `op_plane_facet` keeps the counter in a local.
- **HG2D, ABI-off only:** typed software and device vertex entries return what retail leaves in ECX.

Retail-ABI behaviour is unchanged. Trace: `~/openfs98-verify/p19g2b/trace.out`. Spec review: `~/openfs98-verify/p19g2b/spec-review.out`.

## Boundaries & Constraints

**Always:**
- **Base:** 0eba760 (1.9g2a committed). Keep 1.9e–1.9g2a's contracts and every kept retail bug:
  - **G3D-9:** a word test on first, next and close. It bypasses clipping and adjustment at `206e1a4d`/`206e1b4d` and skips the closing stages at `206e1fd8`.
  - **G3D-10:** the 16-bit restore then the 32-bit decrement, including rejected continuations. Its retail-bugs entry is updated to say so.
  - **G3D-8 and HG2D-9:** untouched here, and they are 1.9g2c's constraints.
  - The x87 order and control word, the host divide repairs and retail stack cleanup stay as they are.
- **Loop:** `op_plane_facet` keeps its counter in a local and mirrors every value to `g3d_ecx` where today's code writes it.
  - The values: the initial zero-extended word, each merged value, each decremented value, and zero before the close.
  - The body runs once before the first `loop` test, even with an initial counter of 0.
  - The facing-away branch (`206f1986`) skips every submission and the close, advances the PC by `uint16_t(2 * count + 0xe)` and does the final clears, unchanged.
  - Loop control comes from the local counter and `table_next`'s explicit result.
- **Return chain:** `table_next`, `polygon_next`, `stage1/2/3`, `first0/1/2` (when a later vertex first reaches them), `emit` and `emit_raw` return the `uint32_t` continuation, and the stages take the current Y explicitly.
  - Each stage returns its terminal continuation.
  - Inside→inside forwards the input.
  - Outside→outside, a first-stage rejection and a repeat rejection return the Y that reached the rejection.
  - Inside→outside forwards only the crossing.
  - Outside→inside forwards the crossing, then the reloaded current vertex; the second pass's result supersedes the first even if it rejects.
  - A crossing can be clipped again, rejected (returning the crossing's Y) or submitted (returning the renderer's result).
  - `emit` (`206e1e60`–`206e1ed2`) clamps X and Y with signed comparisons and wrapping 32-bit negation, and submits `(0,0,0x10000)` for zero depth.
- **Unchanged and void:** `cross_with`, `polygon_first`/`table_first` and `close0`–`close3`, with their state transitions.
  - The crossing helper (`206e1ed4/1f13/1f52/1f91`) restores EBX/ESI/EAX/ECX/EDX, leaves the six scratch dwords at `206f90c0`–`206f90d4` and leaves the quotient in EBP.
  - The closers can submit through `+0x44` before the optional `+0x40` at `206e20ea`. A later closer's load can replace an earlier result, and the first-bit and negative-count branches skip `+0x40`.
- **Other `g3d_ecx` consumers keep seeing today's values:** `STORE_VERTEX`, the traces, `import_call`, `op_shaded_facet`'s flat fallback (restores only `CX`), the close's forwarding of ECX/EDX into `+0x40`, the face-vertex and textured/shaded-textured map wrappers, and the interpreter's per-op snapshot. The `_s`/`_t`/`_st` clippers are out of scope.
- **Retail ABI:** `emit_raw` keeps calling HG2D `+0x44` through the existing bridge and returns the ECX it captured; the bridge's EAX/EDX effects are unchanged. Retail `MAIN.DLL`, `MAIN_ours.dll` and `HG2D.DLL` stay byte-identical (same-root, 1.9g2a's three-field PE mask). The G3D PE may change.
- **ABI-off:** `emit_raw` calls `+0x44` through a shared `FS98_STDCALL` type `uint32_t (record, x, y, w)` in `include/fs98/g3d.h`.
  - HG2D gates only its new entries and slot expressions.
  - **Software:** a typed entry around `polygon_vertex_body` returns the submitted Y in all 32 bits on every path: first vertex `20732b3e`, capacity rejection `20732bdf` (which still counts the vertex and updates the depth bounds), matrix edge `20732bc6`, plain edge `20732bd5`. It is bound in `DllMain` (`hg2d.c:286`).
  - **Device:** a typed entry calls `device_projected_vertex_body` once and returns `registers[1]`. The cases are:
    - the UV accumulator (`2078d5ce`–`d8`);
    - far diffuse, or the zero-extended fog maximum (`2078d471`/`2078d640`);
    - near: GLOBAL (fog off, threshold ≥ `0x7d00`, or zero scene distance), arithmetic `q >> 8` below the threshold (including a negative quotient), or the fog maximum at or above it (`2078d6b5`/`2078d73c`/`2078d74f`).

    It is bound through `hg2d_device_dispatch`'s lazy software snapshot (`+0x28c00`), device patch (`+0x28880+0x44`) and active-table copy.
  - Keep the public export `hg2d_device_projected_vertex`, its stdcall `@16` alias, the retail adapters and bodies, and the x87 projection and UV conversion.
- **Light builds and Wine:** `nice -n 19`, `-j 2`, `CMAKE_BUILD_PARALLEL_LEVEL=2`. Wine in `~/.wine` only under `flock ~/openfs98-verify/wine.lock`; never `wineserver -k` there. Break suites from frozen copies. Evidence in `~/openfs98-verify/p19g2b`.

**Ask first:** any retail-ABI behaviour change; a new or dropped retail bug; touching `0x36`, the other clippers or the register globals' removal; a verdict that differs from the baseline without a recorded reason.

**Never:** stage, commit or push; edit `AGENTS.md`; change tools only to make evidence pass; count a build failure, crash, fault, guard or timeout as a caught break.

**Decided (2026-12-04, user):** 1.9g2b is `0x27` only. `0x36` is 1.9g2c, where the retail-ABI row is to be fixed to use HG2D's Direct3D lookup index as retail does (`deferred-work.md`).

**Decided (2026-12-04, user):** Checkpoint 1 approved with the full spec (about 3,000 tokens, over the 1,600 target); Codex implements in `~/source/OpenFS98-19g2b`.

**Decided (2026-12-04, user):** two matrix rows corrected to retail after the implementer checked `orig/Modules/G3D.DLL`: the counts row (the encoded count is decremented before the first continuation, so the extra iteration from `CX=0` needs an encoded count of 2), and the re-entry rejection row (the rejected reloaded vertex makes no HG2D call).

## I/O & Edge-Case Matrix

The directed vectors are representative end-to-end `0x27` programs. The exhaustive renderer classes are checked directly in the HG2D lanes. Columns: what reaches HG2D, the terminal return, and the counter effect.

| Scenario | Submitted | Terminal return | Counter |
|---|---|---|---|
| Encoded counts 0, 1 and 2, signed table index | per vertex | per row below | the body runs once; the encoded count is decremented before the first continuation. Count 1: a nonzero returned high half makes an extra iteration start at `CX=0xffff`. Count 2 (initial loop counter 1): a nonzero high half takes an extra iteration that starts at `CX=0`, which decrements to `0xffffffff` when its terminal high half is zero |
| First submission emits or rejects | first vertex | discarded high half | `movzx` of the decremented word |
| Facing away | nothing | none | the PC advances `uint16_t(2*count+0xe)`; clears |
| Software, Y high half 0 / positive / negative | inside vertex | Y in 32 bits | high(Y) \| low count, then 32-bit decrement |
| First-stage, repeat, downstream-of-crossing rejection | none | the Y that reached the rejection | merged as above |
| Re-entry, second pass accepts | crossing (if it survives), then the reloaded vertex | the second pass's result | merged |
| Re-entry, second pass rejects | only the crossing, if it survives clipping | the reloaded vertex's Y (no HG2D call) | merged |
| Clamp, zero depth, G3D-9 raw (incl. zero depth) | clamped / `(0,0,0x10000)` / raw | the renderer's result | merged |
| Device, each class above | as submitted | `registers[1]`, high half ≠ Y | merged |

</frozen-after-approval>

## Code Map

- `src/g3d/g3d.c:665` `import_call`; `:730-751` interpreter snapshot; `:1576` `HG2D_VERTEX`; `:1671-2049` flat stages, `cross_with` (`:1887`), `polygon_next` (`:1949`), `emit` (`:1986`), `emit_raw` (`:2019`), closers (`:2030`); `:2393` `polygon_count`; `:2434-2460` `table_first`/`table_next`; `:2914`, `:3575`, `:4003`, `:4787` other ECX restorers; `:10630` `op_plane_facet`.
- `src/hg2d/hg2d_polygon.inc:41` software body; `src/hg2d/hg2d_device_projected.inc:34-84` device body; `src/hg2d/hg2d.c:204-286` exports, Linkage and `DllMain`; `src/hg2d/hg2d_device_scene.inc:2` `hg2d_device_dispatch`.
- `include/fs98/g3d.h` -- shared typed declarations (1.9g2a).
- `tools/difftest/g3ddiff.c:374` register wrappers, `:926`/`:1654`/`:1822` facet generation, `:3764` directed lanes, `:4311` final summary; `tools/difftest/hg2d_polygon_suite.inc`, `hg2d_device_projected_suite.inc:83-105`.
- `tools/g3d_breaks.py:132-164` drawing cases, `:212-213` facet cases, `:454-475` verdicts.
- `~/openfs98-verify/p19g2a/*` (queue, comparator, identity, G3D probe) and `~/openfs98-verify/p19f3/build_abi_probe.sh` (staged ABI-off HG2D build).

## Tasks & Acceptance

**Execution:**
- [x] `src/g3d/g3d.c` -- the return chain and local counter as above; ABI-off `emit_raw` calls the typed entry.
- [x] `src/hg2d/*`, `include/fs98/g3d.h` -- typed ABI-off software and device entries, bound in `DllMain` and through the dispatcher.
- [x] `tools/difftest/g3ddiff.c` -- a directed facet lane covering the matrix:
  - seed the point table through image `+0x12a`, and run fixed programs through G3D `+0x1c`, kept out of the random generator;
  - use a four-argument stub (`ret 16`) that logs the call and returns a chosen full ECX;
  - on retail, capture `206f1a0d`/`206f1a10` and the actual branch to `206f1a02` or `206f1a12`; on ours, capture the same values at the C boundary;
  - use a controlled stop for overrun vectors, and let safe vectors finish through a marked successor and the close;
  - add guards and canaries, and use the real numeric GLOBAL where it is an operand;
  - count lane failures in the final `N differ`.
- [x] `tools/difftest/hg2d_*_suite.inc` -- per-class counters for the device projected ECX, and a directed real-HG2D witness for the software matrix exit.
- [x] `tools/g3d_breaks.py` -- new cases, each with a witness vector:
  - `facet-high-mask` (nonzero terminal high half with saved `CX=1`);
  - `facet-full-count` (incoming and returned high halves differ);
  - `facet-software-y` (submitted Y and device ECX high halves differ);
  - `facet-reenter-result` (the second pass still runs but its result is discarded).

  Re-anchor by effect `first-outside`, `stage-reenter`, `stage2-plane`, `emit-zero-w`, `emit-clamp-sign`, `close-stage3`, `close-count`, the `crossing-*`/`onto-*` cases, `plane-facet-c90`, `plane-facet-skip`, `point-cone`, `point-depth` and `highlight`, each anchor matching once. N=2000.
- [x] `~/openfs98-verify/p19g2b/` -- the mixed PE32 probe and the queue:
  - Combine 1.9g2a's ABI-off G3D build with 1.9f3's staged `src/hg2d`/`include` build, at distinct bases, checking the actual ABI and export aliases. Cross-wire the import tables and GLOBAL. Seed the record/view, edge buffer, batch/fan storage, `GLOBAL+0xc10` and any COM stubs.
  - Go software → device → software through the real dispatcher. The host `+0x21c` move stub copies, returns the destination and leaves ECX = 7.
  - Use direct typed calls for the renderer table and bounded `0x27` programs for propagation, plus a retail-ABI composition check. Check ESP after caller cleanup, return values, side effects and canaries. A dropped-result mutation must exit 1 with a positive `N differ`.
  - Adapt `queue.sh`/`compare_runs.py` from 1.9g2a.
- [x] Docs:
  - `docs/modules/{g3d,hg2d}.md`, `docs/tools.md`;
  - `docs/open-differences.md`: update both ABI-off `0x27` statements; keep the stack-scratch and `0x36` entries;
  - `docs/retail-bugs.md`: G3D-10;
  - `deferred-work.md`: mark g2b done.

**Acceptance Criteria:**
- Given the diff, when the lints run, then keep, arena, divide and retail-bug lints pass, G3D-8/9/10 and HG2D-9 are still marked, and `op_plane_facet`'s loop control comes from its local counter and `table_next`'s result.
- Given same-root builds, then retail `MAIN.DLL`, `MAIN_ours.dll` and `HG2D.DLL` are identical apart from the masked PE fields, and the MAIN and G3D image hashes pass.
- Given `N=20000 tools/ofs g3ddiff-run` on the unbroken baseline and on the candidate (after the harness change), then 0 differ, with the directed facet lane passing every matrix row and its observations equal across trees. Cross-tree random-walk totals follow 1.9g's layout decision.
- Given `hg2ddiff` `polygons` and `device_projected` at N=20000 on both trees, then 1,576,250 operations, 0 faults, 0 differ, and 4,820,000 operations, 0 differ, with every projected class counter nonzero.
- Given the mixed probe, then it reports 0 differ, and the dropped-result mutation is caught.
- Given the G3D breaks from frozen copies, then verdicts are equal by name on the common set, `plane-facet-skip`'s historical crash is recorded as a miss, and all four new cases are caught on the candidate.
- Given 1.9g2a's flight and register criteria (G3D alone and all ours, software, 74 valid verdicts per mode and tree with recorded retries and paired no-sound controls; eight-flight Direct3D at `640x480x16`; `reg_contracts.sh G3D`), then all pass with equal findings.

## Review Triage Log

- **Spec review (Codex, 2026-12-04, `p19g2b/spec-review.out`):** 11 findings, all folded in before Checkpoint 1. Two matrix rows were then corrected to retail at the implementer's request (counts; re-entry rejection), decided by the user.
- **Code review (Codex, 2026-12-04, `p19g2b/review-codex.md`):** no production defect; every matrix path and every remaining `g3d_ecx` reader checked. One fix round (`p19g2b/fix-codex.md`; Codex's content filter cut it short after the edits, so I ran the verification through the queue) and one narrow harness follow-up (`p19g2b/fix2-codex.md`).
  - **Medium:** a facet-lane fault could count as a caught break (now reported separately and judged a miss); the break runner's time limit included the Wine-lock wait (the runner now takes the lock first); the stubs rebuilt ECX from the stack Y (now forward the incoming ECX; the close's ECX 0 is checked); width-sensitive fixtures missing (fog maximum `0x8000`, result `0xfffeffff` added).
  - **Low:** re-entry with a submitted crossing then a rejected vertex, and a facing-away count `0x8002`, added (15 vectors); MAIN's native witness now compares flags (inherited); G3D-10's text covers the zero-CX underflow.
  - **Found by the queue:** after the observation stop our side kept walking unplaced program bytes, so two new mutants timed out; the stop now ends the walk on both sides. The comparator now records an exit-1 crash with no summary as `CRASHED (exit 1)`.

## Verification

**Results (`~/openfs98-verify/p19g2b/run.LMLhcV`, 2026-12-04):**
- Identity: retail `MAIN.DLL`, `MAIN_ours.dll` and `HG2D.DLL` identical to the baseline's apart from the masked PE fields; image hashes and lints pass.
- `g3ddiff` N=20000: 0 differ on both trees, the facet lane 15 vectors, 0 differ. `hg2ddiff` `polygons` 1,576,250 operations, 0 faults, 0 differ and `device_projected` 4,820,000 operations, 0 differ, on both trees, every projected class counter nonzero.
- Mixed PE32 probe (ABI-off and retail-ABI compositions, software → device → software): 0 differ; the dropped-result mutation exits 1.
- G3D breaks (N=2000, strict): baseline 16 cases, 15 caught; candidate 20 cases, 19 caught. The one miss on both is `plane-facet-skip`'s historical crash. All four new cases are caught.
- Flights: G3D alone and all ours, software, 74 valid verdicts per mode and tree. ANTILLES (both trees), EFIS4 and SANFRAN (baseline, G3D alone) and STKITTS (baseline, all ours) were retried without sound; paired no-sound controls matched. Direct3D eight flights and `reg_contracts.sh G3D` equal.


**Commands:**
- `bash ~/openfs98-verify/p19g2b/queue.sh` -- expected: `All acceptance gates passed`.
