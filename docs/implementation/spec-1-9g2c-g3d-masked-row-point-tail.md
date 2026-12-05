---
title: 'Story 1.9, slice g2c: G3D''s masked-row point tail (opcode 0x36) becomes explicit'
type: 'refactor'
created: '2026-12-05'
status: 'done'
baseline_commit: 'dd459c36733dfef4e02faf0d156ade89ab726657'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/g3d.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9g2b-g3d-flat-facet-continuation.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** opcode `0x36` (`op_row_mask`, `src/g3d/g3d.c:5706`, retail `206e3f2e`) sets its next PC to `op_start + 0x1e + ((tail + 15) >> 4)`, using wrapping arithmetic and a logical shift. `tail` is the EBX value at `206e3f6e`, as the row's last iteration left it (G3D-8):
- **Mask clear:** `row_ends`'s first-endpoint address (`206f9104` at the retail base) when the row has one point; otherwise `row_next`'s stepped Y.
- **Cone rejection:** the eye-space X (`point`, `206e2439`).
- **Software HG2D `+0x24` (`207313c3`):** screen X, because the software path restores EBX.
- **Device HG2D `+0x24` (`2078cf90`):** HG2D-9's lookup index `(shade << 8) | colour` when depth shading takes the lookup; otherwise screen X.

Ours carries the tail in `g3d_ebx`. Under the retail ABI, `import_call` restores the caller's EBX, so a device-lookup row lands at the screen-X PC where retail lands at the lookup PC. ABI-off builds have no contracted HG2D result.

**Approach:** the third slice of 1.9g2. The tail becomes an explicit C value:
- `row_ends` returns the address.
- `row_next` returns the stepped Y.
- `point` returns the selected tail.
- `op_row_mask` keeps the tail in a local.
- **Retail ABI:** `point` calls `+0x24` through a dedicated adapter that also returns the EBX HG2D leaves.
- **ABI-off:** typed software and device HG2D entries return the tail.

Trace: `~/openfs98-verify/p19g2b/trace.out`, sections A (`0x36`), C and E. Spec review: `~/openfs98-verify/p19g2c/spec-review.out`.

## Boundaries & Constraints

**Always:**
- **Base:** dd459c3, with 1.9g2b committed. Keep the contracts from 1.9e–1.9g2b and every kept retail bug:
  - **G3D-8:** keep the mask walk (`rol al,1; adc esi,1`) and the address-derived PC. The one-clear-point address stays base-dependent.
  - **HG2D-9:** keep it in both ABIs.
  - **G3D-9 and G3D-10:** untouched.
  - **Unchanged:** HG2D-6's unchecked point accesses, the host divide repairs, the x87 order and control word, and retail stack cleanup.
- **`point`:** it returns a `uint32_t`.
  - **Its result:** the eye-space X on cone rejection; otherwise HG2D's result.
  - **Screen X:** the zero-extended high word of the projected 16.16 X (`shr ebx,16`, `206e2517`). The surface is `GLOBAL[0x1194] + 0x80`.
  - **Effects:** its `+0x1286` highlight, its `206f9161` write, its scratch, and its EAX/ECX/EDX effects are unchanged.
- **`op_row_mask`:**
  - It takes its tail from these returns and from the row's walk.
  - `row_ends` and `row_next` keep their helper writes, which `0x31` uses.
  - It computes the PC from the local tail with a wrapping add and a logical shift, and leaves modelled EBX as retail does at handler exit (the shifted displacement).
  - `point`'s other callers discard the return, and their modelled registers are unchanged. They are `0x35`/`0x45`, `0x37`, `0x80`, `0x28`, and the strip helper at `:8472`.
- **Retail-ABI adapter:** a G3D-local asm entry for `point`'s `+0x24` call, with two outputs.
  - **Hardware EAX** goes to modelled `g3d_eax`, exactly as `HG2D_POINT` does today.
  - **The tail result** is the EBX HG2D leaves, captured before the C caller's EBX is restored. The adapter seeds hardware EBX with the screen X it pushes.
  - **The rest matches `import_call`:** EAX (the Linkage base), ECX/EDX in and out, the pushes and the cleanup. `import_call` itself is unchanged.
  - **Scope:** only `0x36` consumes the tail, so the retail-ABI behaviour change is confined to that opcode.
- **Retail-ABI identity:** build the baseline and the candidate from the same root. These must be byte-identical:
  - `bin/MAIN.DLL`
  - `bin/difftest/MAIN_ours.dll`
  - `bin/HG2D.DLL`

  The COFF timestamp, the PE checksum and the export timestamp are masked. The CD inputs are checked separately by hash, and the image hash gates pass. The G3D PE may change. HG2D's new executable code and bindings are gated to ABI-off.
- **ABI-off:** `include/fs98/g3d.h` gains `fs98_hg2d_depth_point`, a `uint32_t FS98_STDCALL (record, x, y, depth)`. `point` calls `+0x24` through it. HG2D gates only its new entries, slot expressions and result path.
  - **Software:** a typed entry calls the existing `draw_depth_point` body once, with the pixel and dither writes unchanged. It returns the full `x` argument, whatever colour the body produces. Retail restores the caller's EBX on both exits (`20731418`, `2073143f`). The entry is bound in `DllMain` (`hg2d.c:278`).
  - **Device:** a separate typed Linkage entry calls `device_point_body` once. It uses a plain `ret`, because ABI-off PE32 has caller cleanup.
    - **When the drawing path took the lookup,** the entry returns `(value << 8) | colour`, derived from the same calculation that selects the output colour. `colour` is the palette-translated byte before depth-table translation, and an index of 0 is valid.
    - **The lookup's conditions:** `+0x390`, an unsigned dword, `>= 2`; the signed-word depth `>=` the threshold; unsigned divides with the host repair.
    - **Otherwise,** including when drawing is off, the entry returns `x`.
    - **Binding:** through `hg2d_device_dispatch`, meaning the `+0x28880+0x24` patch and the lazy snapshot and active copies.
    - **The export `hg2d_device_depth_point`** stays a separate `ret 16` wrapper, with its `@16` alias.
    - **The retail shim** keeps its EBX override conditional on a lookup, and `DEVICE_POINT_RESULT` is unchanged.
- **Light builds and Wine:**
  - Builds use `nice -n 19`, `-j 2` and `CMAKE_BUILD_PARALLEL_LEVEL=2`.
  - Wine runs in `~/.wine` only under `flock ~/openfs98-verify/wine.lock`. Never run `wineserver -k` there.
  - Break suites run from frozen copies.
  - Evidence goes in `~/openfs98-verify/p19g2c`.

**Ask first:**
- any retail-ABI change beyond the decided device-lookup row;
- a new or dropped retail bug;
- touching the other clippers or `+0x28`, or removing the register globals;
- a verdict that differs from the baseline without a recorded reason.

**Never:**
- stage, commit or push;
- edit `AGENTS.md`;
- change tools only to make evidence pass;
- count a build failure, crash, fault, guard or timeout as a caught break.

**Decided (2026-12-04, user):** `0x36` is 1.9g2c. The retail-ABI row is fixed to use HG2D's Direct3D lookup index, as retail does. This is the slice's one intended retail-ABI behaviour change, and it is on the device-lookup path only.

**Decided (2026-12-05, user):** Checkpoint 1 approved with the full spec (about 3,200 tokens, over the 1,600 target); Codex implements in `~/source/OpenFS98-19g2c`.

## I/O & Edge-Case Matrix

The tail is EBX before `add ebx,0xf`. The PC is `op_start + 0x1e + ((tail + 15) >> 4)`.

| Final iteration | Tail |
|---|---|
| Mask clear, one point | The first-endpoint address. It is base-dependent: each DLL's actual image `+0x104`, observed before the PC fetch. |
| Mask clear after a step, including after an earlier lookup | The stepped Y (`old + step`). |
| Mask set, X or Y cone rejection (one's-complement magnitude `>=` depth) | The eye-space X. No HG2D call is made. |
| Software: plain, dither, or with a depth lookup | Screen X. |
| Device with drawing off (`0x28a04 & 0x20` clear) | Screen X. |
| Device with any no-lookup gate: `0xdce` nonzero, `0x390 < 2`, or signed depth `<` threshold | Screen X. |
| Device lookup: threshold equality; a rescale (`0x30c > 0xcd4`, signed) that changes the quotient; saturation at 15; index 0 | `(shade << 8) \| pre-depth colour`. Its PC differs from screen X's. |
| Mask carry: nine points, with opposite bits at the two candidate ninth offsets (retail's is `op_start + 0x27`) | Per the final point above. |
| Encoded count 0 (the body runs and ECX becomes `0xffffffff`) | A bounded observation, with no full walk. |
| A negative tail (wrapping add, logical shift) | Its PC. |

</frozen-after-approval>

## Code Map

- **`src/g3d/g3d.c`:**
  - `:665-694`: `import_call` and the `IMPn` macros.
  - `:1572`: `HG2D_POINT`.
  - `:2212`: `point`, whose callers are at `:2679`, `:2698`, `:5677`, `:5722`, `:7762` and `:8472`.
  - `:5625`: `row_ends`. `:5650`: `row_next`.
  - `:5706`: `op_row_mask`. `:5751`: `op_row_table` (`0x31`).
  - `:2019`: g2b's ABI-off typed call, the pattern to follow.
- **HG2D:**
  - `src/hg2d/hg2d_device_points.inc:1-85`: `device_point_body`, with the lookup under `#if FS98_RETAIL_ABI` today. Also the shim, `DEVICE_POINT_RESULT` and the ABI-off stdcall entries.
  - `src/hg2d/hg2d_draw.inc:25-90`: `draw_divide_word`, `draw_depth` and `draw_depth_point`.
  - `src/hg2d/hg2d.c:204-300`: the device export directives, `draw_depth_point_entry` and `DllMain`.
  - `src/hg2d/hg2d_device_scene.inc:2-31`: `hg2d_device_dispatch`.
  - The patterns to follow are `polygon_vertex_native` (`hg2d_polygon.inc:83`) and `device_projected_vertex_native` (`hg2d_device_projected.inc:98`).
- **`include/fs98/abi.h:24`:** `FS98_STDCALL`. **`include/fs98/g3d.h`:** the typed declarations.
- **`tools/difftest/g3ddiff.c`:**
  - `:2455`: the `0x36` generator. Its stub preserves EBX; leave it as it is.
  - `:3764-3850`: g2b's directed facet lane, the template.
  - `:3454`: `call_directed`.
- **`tools/g3d_breaks.py`:** `:163-167` (`point-*`, `highlight`), `:215-226` (the facet cases), `:479` (the facet-fault verdict).
- **Docs:** `docs/open-differences.md:75` and `:89-92`; `docs/retail-bugs.md:483` (G3D-8) and `:505` (HG2D-9).
- **`~/openfs98-verify/p19g2b/*`:** the queue, `compare_runs.py`, `compare_builds.py`, the anchor audit, the mixed ABI-off PE32 probe (`abi_probe.c`, `build_abi_probe.sh`) and `check_abi_symbols.py`.

## Tasks & Acceptance

**Execution:**
- [ ] **`src/g3d/g3d.c`:**
  - explicit returns from `row_ends`, `row_next` and `point`;
  - `op_row_mask`'s local tail;
  - the retail-ABI two-output adapter;
  - the ABI-off typed call.
- [ ] **`src/hg2d/*` and `include/fs98/g3d.h`:** the typed ABI-off software and device entries, the ABI-off lookup result, and the bindings. All new HG2D code is ABI-off only.
- [ ] **`tools/difftest/g3ddiff.c`:** a directed row lane that isolates G3D's propagation.
  - **Programs:** fixed `0x36` programs through G3D `+0x1c`, with the point table and the scene seeded. They are kept out of the random generator.
  - **The `+0x24` stub:** four arguments (`ret 16`). It logs its stack arguments and its incoming EBX separately and leaves distinct ECX/EDX. It leaves a chosen EBX: either preserved, or a lookup value whose PC lands at a distinct marker.
  - **Capture:** the pre-add tail and the landing PC. On retail, capture at `206e3f6e`; on ours, at the C boundary.
  - **Checks:** stack cleanup, guards, canaries and a bounded stop.
  - **Faults and guards:** these get their own failure status. They are a miss, never a caught break.
  - **Verdicts:** the candidate must be strict: 0 differ. On the baseline, the named device-lookup vectors are reported separately, with their pinned old tail and PC. Every inherited lane and every other vector must have 0 unexpected differences.
- [ ] **`tools/g3d_breaks.py`:** new cases, each with a named witness vector that must produce a completed mismatch, at N=2000:
  - **`row-lookup-lost`:** the adapter returns the seeded EBX.
  - **`row-step-tail`:** the step itself is intact, but the tail keeps the earlier point's result.
  - **`row-reject-tail`:** the early return and the absence of an HG2D call are intact, but the tail is different.

  The runner treats row-lane faults as misses. Re-anchor `point-cone`, `point-depth` and `highlight` by effect, each matching once.
- [ ] **`~/openfs98-verify/p19g2c/`:** adapt g2b's queue, comparator, identity check and anchor audit, and extend the mixed PE32 probe.
  - **Real-renderer compositions:** run bounded `0x36` programs and check the successor marker and the renderer writes. Retail G3D with retail HG2D is compared against our retail-ABI G3D with our HG2D:
    - software, including dither with a depth lookup;
    - device, including the retail shim's lookup;
    - and the ABI-off pair.

    One real-device witness is pinned: the baseline lands at the screen-X marker and the candidate at the lookup marker.
  - **Direct typed `+0x24` calls:** through the real dispatcher (software, then device, then software, including the lazy snapshot).
    - Cover each device class, with the index computed independently in the probe.
    - Fixtures: threshold equality, a rescale that changes the quotient, saturation, and index 0. X, the index and the output colour must be distinguishable.
  - **Checks:** ESP after cleanup, canaries and side effects.
  - **Symbol check:** the export's target RVA, a plain `ret` for both typed entries, and `ret 16` for the export.
  - **Mutation:** "the device entry returns `x`" must exit 1 with a positive `N differ`.
- [ ] **Docs:**
  - `docs/modules/{g3d,hg2d}.md` and `docs/tools.md`.
  - `docs/open-differences.md`: retire the `0x36` gap but keep the base-dependent one-point note.
  - `docs/retail-bugs.md`: G3D-8 and HG2D-9 now say both ABIs reproduce them.
  - `deferred-work.md`: mark g2c done.

**Acceptance Criteria:**
- **Lints:** given the diff, when the lints run, then the keep, arena, divide and retail-bug lints pass, and G3D-8 and HG2D-9 are still marked.
- **Identity:** given same-root builds, then the identity gate above holds, and the image hashes pass.
- **g3ddiff:** given `N=20000 tools/ofs g3ddiff-run` on both trees with the new harness:
  - the candidate shows 0 differ, with every row-lane vector passing;
  - the baseline's only differences are the named device-lookup vectors, at their pinned values, as checked by the queue.
- **hg2ddiff:** given `drawing` and `device_points` at N=20000 on both trees, then they match their pinned totals with 0 differ:
  - `drawing`: 4,200,000 operations, with 140,000 matching faults;
  - `device_points`: 3,860,000 operations.
- **Probe:** given the mixed probe, then it reports 0 differ, the pinned witness holds, and the mutation is caught.
- **Breaks:** given G3D breaks run from frozen copies:
  - the verdicts are equal by name on the common set;
  - `plane-facet-skip`'s historical crash counts as a miss;
  - all three new cases are caught on the candidate.
- **Flights and registers:** given 1.9g2b's flight and register criteria, then all pass with equal findings:
  - G3D alone and all ours, in software, with 74 valid verdicts per mode and tree, recorded retries and paired no-sound controls;
  - Direct3D on eight flights at `640x480x16`;
  - `reg_contracts.sh G3D`.

## Implementation Notes

## Spec Change Log

## Review Triage Log

**Spec review (Codex, 2026-12-05, `p19g2c/spec-review.out`):** eight findings (three high, four medium, one low), all folded in before Checkpoint 1:
- real-renderer compositions alongside the stub lane;
- the adapter's two outputs, with the change confined to `0x36`;
- separate verdicts for the baseline and for mutations;
- calling conventions;
- the lookup's operand widths and fixtures;
- boundary vectors for the row walk;
- an ABI-off Linkage entry separate from the export;
- naming the identity gate's binaries.

**Code review (Codex, 2026-12-05, `p19g2c/review-codex.md`):** no wrong `0x36` landing; seven findings (two medium, five low).
- Fixed in one round (`p19g2c/fix-codex.md`), tools only; `src/` and `include/` byte-identical to the first passing queue:
  - the row verdict reads G3D's stored PC, not the observer's argument;
  - a lookup index of 0 with screen X `0x140` (directed row and mixed probe);
  - boundary vectors: tail `0xfffffff0`/`0xfffffff1`, negative cone equality -64/-65 at depth 64;
  - the queue's arena and divide lints ratchet against dd459c3's allowlists (`--prior`).
- Dismissed:
  - ABI-off `point` leaves modelled EAX/ECX/EDX at their pre-call values; this is 1.9g2b's accepted typed-call pattern (`g3d.c` `+0x44`) and nothing reads them;
  - the retail adapter passes different entry flags to `+0x24`; neither HG2D point entry reads entry flags.
- Close-out: deferred-work's "full queue pending" updated.

## Design Notes

`point` always calls through the new adapter under the retail ABI, since HG2D never reads incoming EBX. Only `0x36` consumes the tail. The other callers' EBX is never read: the interpreter restores it after each handler, and `row_next` overwrites it in the strip loop. So the retail-ABI change stays on the decided row.

## Verification

**Commands:**
- `bash ~/openfs98-verify/p19g2c/queue.sh`: expected output, `All acceptance gates passed`.

**Results (2026-12-05):**
- First full queue (`run.kSorob`, before the review fixes): all gates passed.
- Final full queue after the fix round (`run.uUIJuu`): `All acceptance gates passed`.
  - Same-root identity of MAIN, MAIN_ours and HG2D; lints with dd459c3 ratchets.
  - g3ddiff N=20000: 0 differ; `G3D row directed: 19 vectors, 3 baseline differences, 0 differ` (device-lookup, device-lookup-zero, carry-ninth-lookup).
  - HG2D drawing and device_points at N=20000: 0 differ on both trees.
  - Mixed PE32 probe: 0 differ; return-X mutation caught.
  - G3D breaks: baseline 19/20, candidate 22/23; the one miss on both is `plane-facet-skip`'s historical crash; all three row cases caught.
  - Flights (74 software, 8 Direct3D) matched, sound-dependent retries matched without sound with paired controls; software, Direct3D and G3D register contracts pass.
