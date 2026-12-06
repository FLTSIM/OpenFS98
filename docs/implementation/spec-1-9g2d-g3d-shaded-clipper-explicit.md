---
title: 'Story 1.9, slice g2d: G3D''s shaded clipper family carries its vertices explicitly'
type: 'refactor'
created: '2026-12-05'
status: 'done'
baseline_commit: '1c7c3f7b66ee8d37a03baa2823091e30bc83eb47'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/g3d.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9g2b-g3d-flat-facet-continuation.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's shaded (Gouraud) clipper family passes its vertex through the modelled registers. These are `g3d_eax` = w, `g3d_edx` = x, `g3d_ecx` = y, `g3d_esi` = -w and `g3d_ebx` = shade << 16. They feed HG2D `+0x74` (vertex) and `+0x78` (close) through `import_call`.
- **The entry points:**
  - opcodes `0x0a`/`0x0b`/`0x0c`/`0x12`/`0x13`;
  - the facet `0x2a` (`op_shaded_facet`, retail `206e6e7d`);
  - untextured terrain triangles (`tile_vertex`/`tile_triangle_close`, `0x3d`).
- **What the family keeps in the image:** the shaded stages (`first0-2_s`, `stage1-3_s`, `close0-3_s`), the crossing (`crossing_shaded`, `onto_*_s`, `cross_with_s`) and the emitter (`emit_s`) keep the first and previous vertices in image slots, with the shade at slot `+0x14`.

Unlike `0x27`, no consumer reads a renderer register result. `0x2a` restores and decrements CX only, so ours matches retail today (trace A). Even so, ABI-off builds call the renderer slots without a typed contract, and the clipper cannot leave the register model.

**Approach:** the fourth slice of 1.9g2, and the first of plan slice 4's drawing families. Textured (`+0x48/+0x4c`) and shaded-textured (`+0x50/+0x54`) follow as their own slices.
- **The clipper:**
  - It passes a private shaded vertex value (x, y, depth and the full interpolated shade) through the stages, crossing and emitter.
  - `op_shaded_facet` owns its word count and saved cursor.
  - The image slots, scratch writes and retail mirrors stay.
- **ABI-off:** binds typed `FS98_STDCALL` software and device `+0x74`/`+0x78` entries.
- **Retail ABI:** behaviour is unchanged.

Trace: `~/openfs98-verify/p19g2d/trace.out`.

## Boundaries & Constraints

**Always:**
- **Base:** the landed commit holding 1.9g2c. It is the baseline for both identity and behaviour. Keep 1.9e–1.9g2c's contracts, the g2c row lane run strictly on both trees, its three row mutations and its `+0x24` probe checks. Keep every kept retail bug, plus these behaviours:
  - **`0x2a`'s count:** `206e6ea1`-`6eab` zero-extends the encoded count and pre-decrements CX. Each continuation restores CX and decrements it (`206e7009`-`700e`). After the first submission, counts 0 and 1 run 65,535 and 65,536 continuations.
  - **Facing away:** the signed-word skip, which advances the PC by the sign-extended wrapped 16-bit `2*count + 0xe`.
  - **The software capacity check:** retail's branch at `20785426` targets the next instruction, and the C body already omits it. Preserve the writes on both sides of the capacity threshold.
  - **The flat map fallback** with G3D-9 and colour `0x6800`.
  - **The host divide repair** in the crossing.
  - **The x87 order** and the control word.
- **Stages, closers and the emitter:**
  - **Inputs:** `first0-2_s`, `stage1-3_s`, `close0-3_s` and `emit_s` take the current vertex.
  - **Outputs:** they return `void`. There is no continuation here, unlike `0x27`.
  - **Crossings:** `crossing_shaded`, `onto_*_s` and `cross_with_s` take their operands and produce the intersection. They keep their scratch writes, including `206ff7d0` and both shade scratch dwords. They also keep retail's arithmetic (`206eb900`-`949`):
    - a signed dividend formed with `sar/rcr`;
    - the repaired quotient, saved in EBP;
    - the high dword of each doubled signed product;
    - a shade update that wraps at 32 bits.

    Only emission takes the upper 16 bits of the shade. At `206ec041`-`046`, the wrapper restores the five vertex registers and leaves EBP as the quotient: keep it mirrored to `g3d_ebp`.
  - **Re-entry:** the stage saves the current vertex and sends the intersection downstream. It then reloads the saved vertex and sends it downstream independently. Either pass can produce a further crossing.
- **Entry points:** `shaded_first`, `shaded_next` and `shaded_close` stay image-backed. The five opcode wrappers, `tile_vertex` and `tile_triangle_close` keep their bodies and signatures.
- **The close:**
  - It reloads the first vertex for each closer, and a later reload replaces an earlier result.
  - **Skipping `+0x78`:** a first-bit exit does so with its arithmetic shift and no count decrement. The signed cutoff runs after the decrement of `GLOBAL+0x2f0`. Every exit clears the word at `GLOBAL+0x2f4`.
  - **What reaches `+0x78` (`206ec1b7`-`20e`), under the retail ABI:**
    - a `close3_s` with no crossing leaves ECX/EDX from the stage's first vertex;
    - a crossing goes straight to `emit_s`, which leaves the ECX/EDX that `+0x74` returned.
  - **The calls:** `+0x74` receives the clamped Y/X in ECX/EDX and the record on the stack. `+0x78` receives `record + 0x80`.
  - **After the close:** G3D sets EAX to GLOBAL. `import_call` seeds hardware EAX with the Linkage base and captures EAX/ECX/EDX. The other modelled registers are internal residues, not hardware inputs.
- **`op_shaded_facet`:**
  - It keeps a `uint16_t` count and a saved bytecode cursor in locals.
  - `facet_vertex` takes the unsigned table index and the first-vertex flag.
  - The order is unchanged: count initialization, first submission, loop, PC write, close.
  - The low-word mirrors to `g3d_ecx` stay where today's code writes them, and the high half stays as retail's residue.
- **Unchanged here:** all seven `g3d_*` globals, `import_call`, `SERVICE`, `interpret`, the ramp and tile machinery, and the flat helpers.
- **Retail ABI:**
  - `emit_s` and `shaded_close` keep calling `+0x74`/`+0x78` through `import_call`, with today's register mirrors.
  - Same-root builds of `bin/MAIN.DLL`, `bin/difftest/MAIN_ours.dll`, `bin/HG2D.DLL` and `bin/hg2d-diff/HG2D_ours.dll` are byte-identical to the baseline's. The COFF timestamp, PE checksum and export timestamp are masked. The CD inputs are checked by hash, and the image-hash gates pass.
  - The G3D PE may change.
- **ABI-off:** `include/fs98/g3d.h` gains `fs98_hg2d_shaded_vertex` (`void (record, x, y, w, shade)`) and `fs98_hg2d_shaded_close` (`void (record)`). Both are `FS98_STDCALL`, with the record or surface as a 32-bit `fs98_addr`.
  - **G3D:** `emit_s` and `shaded_close` call through these types.
  - **HG2D, four new Linkage wrappers:** all are `FS98_STDCALL`, so they use caller cleanup and a plain `ret` on ABI-off PE32, and they take `fs98_addr` arguments. The existing local-`STDCALL` software wrappers are not bound directly.
    - **Software:** `DllMain` binds a vertex wrapper and a close wrapper. They convert the address inside and call the gouraud vertex and close bodies.
    - **Device:** `hg2d_device_dispatch` binds two separate wrappers, one around `device_palette_vertex_body` and one around `device_commit_body`. They are bound at the `+0x28880` patch, the lazy snapshot and the active copies.
  - **Unchanged:**
    - The public exports `hg2d_device_palette_vertex` and `hg2d_device_commit` still resolve to `_hg2d_device_palette_vertex@20` and `_hg2d_device_commit@4`.
    - The shared commit slots `+0x40`/`+0x4c`/`+0x54` stay as they are.
    - Every retail adapter stays as it is.
- **Light builds and Wine:**
  - Builds use `nice -n 19`, `-j 2` and `CMAKE_BUILD_PARALLEL_LEVEL=2`.
  - Wine runs in `~/.wine` only under `flock ~/openfs98-verify/wine.lock`. Never run `wineserver -k` there.
  - Break suites run from frozen copies.
  - Evidence goes in `~/openfs98-verify/p19g2d`.

**Ask first:**
- any retail-ABI behaviour change, including fixing a mismatch a directed witness exposes;
- a new or dropped retail bug;
- touching the textured or shaded-textured families, or removing the register globals;
- a verdict that differs from the baseline without a recorded reason.

**Never:**
- stage, commit or push;
- edit `AGENTS.md`;
- change tools only to make evidence pass;
- count a build failure, crash, fault, guard or timeout as a caught break.

**Decided (2026-12-05, user):** Checkpoint 1 approved with the full spec (about 3,400 tokens, over the 1,600 target). Codex implements in `~/source/OpenFS98-19g2d` once 1.9g2c is committed, from that commit.

## I/O & Edge-Case Matrix

The directed vectors are end-to-end shaded programs. Compare the following between retail and ours:
- the emitted arguments and their order;
- the ECX/EDX that reach `+0x78`, under the retail ABI;
- the image scratch and flags;
- the PC and a following marker;
- ESP and the canaries.

| Scenario | Expected |
|---|---|
| Each plane: equality, first rejection, repeat rejection, exit crossing | The retail submissions. |
| Re-entry, with either pass clipped further, accepted or rejected | The intersection processed downstream, then the reloaded vertex processed downstream independently. |
| A crossing clipped again; distinct first, current and previous shades | Retail's shade words. |
| Two crossings whose final shade changes if the first crossing's low 16 bits are truncated | Retail's shade words. |
| A repaired divide in the crossing | Retail's shade words. |
| Any crossing | EBP and both shade scratch dwords, observed at a boundary before a later crossing overwrites them. |
| Zero depth; signed X/Y clamp | `(0,0,0x10000)`; the clamped values. |
| Close with no crossing, and close with a crossing, using distinct coordinates and renderer tags | The ECX/EDX reaching `+0x78` come from the first vertex and from `+0x74` respectively. |
| Each first-bit exit; the negative-count cutoff | `+0x78` is skipped as retail skips it. The count decrement, shift and `+0x2f4` word clear are as retail's. |
| Inline (`0x0a-0x0c`) and indexed (`0x12/0x13`) vertices; an untextured `0x3d` cell | The retail sequence. |
| `0x2a`: the flat map branch | The retail sequence. |
| `0x2a`: facing away | The wrapped 16-bit PC skip. |
| `0x2a`, count 2, with a nonzero renderer ECX high half | Finishes through the close, on the same word-count branch. |
| `0x2a`, encoded counts 0 and 1 | A checkpoint records the restored CX, post-decrement CX, branch and saved cursor, then stops both sides before any further fetch. |

</frozen-after-approval>

## Code Map

- **`src/g3d/g3d.c`:**
  - `:3048-3360`: the shaded family:
    - `crossing_shaded`: `:3060`;
    - `first2/1/0_s`: `:3127`, `:3139`, `:3152`;
    - `shaded_first`: `:3167`;
    - `cross_with_s`: `:3187`;
    - `shaded_next`: `:3243`;
    - `emit_s`: `:3276`;
    - `shaded_close`: `:3329`.
  - `:3362-3460`: the opcode wrappers.
  - `:3520` `facet_vertex` and `:3558` `op_shaded_facet` (the `0x2a` body, with its restore and `dec/jne` at retail `206e7009`-`700e`).
  - `:7437`: `op_shaded_points`.
  - `:12526` `tile_vertex` and `:12583` `tile_triangle_close`.
  - `:665`: `import_call`.
  - `:2019`: g2b's ABI-off typed call, the pattern to follow.
- **HG2D:**
  - `src/hg2d/hg2d_gouraud.inc:2`, `:74`, `:200`: the software vertex, close and adapters.
  - `src/hg2d/hg2d_device_vertices.inc:23-92`: the device palette vertex.
  - `src/hg2d/hg2d_device_commit.inc:1`: the device commit.
  - `src/hg2d/hg2d.c:204-222` (the device exports) and `:309-310` (the `DllMain` bindings).
  - `src/hg2d/hg2d_device_scene.inc:2-31`: the dispatcher.
  - Patterns to follow: `polygon_vertex_native` and `device_projected_vertex_native`.
- **`include/fs98/g3d.h`:** the shared types.
- **`tools/difftest/g3ddiff.c`:**
  - `:739`, `:902`, `:1887`: shaded generation and the `+0x74/+0x78` stand-ins.
  - `:3764`: g2b's directed facet lane, the template.
- **`tools/g3d_breaks.py`:**
  - `:204`: `shaded-cross`.
  - `:303`: `tile-first-word`.
  - The flat drawing cases at `:132-167` and `:212-226`.
  - The verdict at `:479`.
- **`~/openfs98-verify/p19g2c/*`:** the queue, comparator, identity check, anchor audit and mixed PE32 probe, adapted from g2b.

## Tasks & Acceptance

**Execution:**
- [ ] **`src/g3d/g3d.c`:** the explicit shaded vertex through the stages, crossing, emitter and closers; the facet locals; and the ABI-off typed calls.
- [ ] **`src/hg2d/*` and `include/fs98/g3d.h`:** typed ABI-off software and device `+0x74`/`+0x78` entries and their bindings. All new HG2D code is ABI-off only.
- [ ] **`tools/difftest/g3ddiff.c`:** a directed shaded lane covering the matrix.
  - Run fixed programs through G3D `+0x1c`, kept out of the random generator.
  - Use five-argument and one-argument stubs (`ret 20`/`ret 4`). They log the arguments and incoming ECX/EDX, and leave distinct ECX/EDX with different high halves.
  - Add guards, canaries, a bounded stop and a separate fault status.
  - Count failures in the final `N differ`.
- [ ] **`tools/g3d_breaks.py`:** new cases, each with a named witness vector that must produce a completed mismatch, at N=2000:
  - `shaded-count-width`;
  - `shaded-prev-shade` (the previous shade is lost);
  - `shaded-reenter-reload`;
  - `shaded-emit-word` (the wrong shade word);
  - `shaded-close-skip` (a skipped closing crossing).

  Re-anchor `shaded-cross` and `tile-first-word` by effect, each matching once. Keep the flat cases as controls.
- [ ] **`~/openfs98-verify/p19g2d/`:** adapt the g2c queue, comparator, identity check and anchor audit, keeping g2c's checks, and extend the mixed PE32 probe.
  - **Setup:** real G3D and HG2D at distinct bases, with a real scale callback. Go software → Direct3D → software. The host move stub leaves ECX = 7.
  - **Real-renderer oracle:** run the same shaded programs on the CD pair, the rebuilt retail-ABI pair and the ABI-off pair. Check the renderer state (software edge and canvas state; device fan and batch state; close effects) and the retail-ABI volatile tails. Check ESP after caller cleanup for both slots in both renderer modes. Use the fog-bypass, below-threshold, equal-threshold and rescale classes.
  - **Symbol check:** check the export RVAs separately from the active and cached Linkage RVAs. The typed entries end in a plain `ret`, and the exports end in `ret 20`/`ret 4`.
  - **Mutations:** a vertex mutation and a close mutation, each producing a named, completed renderer-state mismatch: exit 1 with a positive `N differ`. A slot-address assertion alone does not count.
- [ ] **Docs:**
  - `docs/modules/{g3d,hg2d}.md` and `docs/tools.md`;
  - `docs/open-differences.md` (the ABI-off `+0x74/+0x78` statements);
  - `deferred-work.md`: mark g2d done, and add textured and shaded-textured as the next entries.

**Acceptance Criteria:**
- **Lints:** given the diff, when the lints run, then the keep, arena, divide and retail-bug lints pass.
- **Identity:** given same-root builds, then the identity gate above holds, and the image hashes pass.
- **g3ddiff:** given `N=20000 tools/ofs g3ddiff-run` on the unbroken baseline and on the candidate, both with the new harness, then:
  - both report 0 differ;
  - the shaded lane, the 15 facet vectors and the g2c row lane pass;
  - shaded close and vertex totals are recorded, and cross-tree totals follow 1.9g's layout decision.
- **hg2ddiff:** given these suites at N=20000 on both trees, then every count matches and each reports 0 differ:
  - `gouraud`: 1,821,250 operations, 0 faults;
  - `device_vertices`: 7,700,000;
  - `device_commit`: 1,920,000;
  - `device_scene`: 6,880,000.
- **Probe:** given the mixed probe, then it reports 0 differ, and the mutation is caught.
- **Breaks:** given G3D breaks from frozen copies, then:
  - the verdicts are equal by name on the common set;
  - `plane-facet-skip`'s historical crash counts as a miss;
  - all five new cases are caught on the candidate.
- **Flights and registers:** given 1.9g2b's flight and register criteria, then all pass with equal findings:
  - G3D alone and all ours, in software: 74 valid verdicts per mode and tree, with recorded retries and paired no-sound controls;
  - Direct3D on eight flights at `640x480x16`;
  - `reg_contracts.sh G3D`.

## Implementation Notes

## Spec Change Log

## Review Triage Log

**Spec review (Codex, 2026-12-05, `p19g2d/spec-review.out`):** eight findings (four high, two medium, two low). All were folded in before Checkpoint 1:
- both register tails into `+0x78`;
- a completed count-width comparison, with exact `0x2a` count semantics;
- re-entry described as downstream processing, plus the close exits;
- the crossing arithmetic and an observed EBP/shade residue;
- caller cleanup and `fs98_addr` for all four wrappers, with the export resolution;
- a real-renderer oracle and renderer-state mutations for both slots;
- pinning the landed g2c baseline and carrying its checks;
- `HG2D_ours.dll` added to the identity gate, and the capacity wording.

**Code review (Codex, 2026-12-05, `p19g2d/review-codex.md`):** no production defect; the crossing arithmetic, stage and close order, emitter registers and Win32 cleanup were confirmed. Five findings (three medium, two low) plus a doc wording item.
- Fixed in one round (`p19g2d/fix-codex.md`), tools and docs only; `src/` and `include/` byte-identical to the first passing queue:
  - the directed shaded lane compares modelled EBP at a crossing and modelled CX after `0x2a`'s decrement with retail's hardware registers (throwaway mutations removing `ebp = quotient` and the post-decrement `SET_CX` were caught: 12 and 5 differ, `fix.NKc3CI/register-breaks`);
  - a reload witness `x-high-reentry-reload` whose first `+0x74` call rewrites the saved X; `shaded-reenter-reload` now replaces the reload with the cached vertex and is caught on it;
  - boundary vectors: an `INT_MIN` vertex at emit, a zero divisor, a `0x2a` count and index of `0x8000`, `GLOBAL+0x2f0 = 0x80000000`, and a re-entry crossing Y-high on both halves (32 shaded vectors);
  - `docs/open-differences.md`: ours counts in a local `uint16_t` mirrored to CX.
- Dismissed: a candidate-only STKITTS mismatch with sound on, matched without sound with paired controls; STKITTS differed with sound on the baseline in earlier queues (1.9g2c), so it is the known sound-timing nondeterminism.
- Proof-script follow-ups (mine): the fix round left `compare_runs.py`'s shaded vector count at 26 and `audit_anchors.py`'s reload witness at `reentry-accept`; two queues stopped at those comparisons and were corrected (backups `.bak-26`, `.bak-reentry`). One further queue died when the disk filled.

## Design Notes

These renderer calls only have side effects. Their register results reach no shaded consumer (trace A), so the typed entries return nothing, and the family needs no register-result struct. The modelled register mirrors stay at the retail-ABI import boundary until the globals' removal slice.

## Verification

**Commands:**
- `bash ~/openfs98-verify/p19g2d/queue.sh`: expected output `All acceptance gates passed`.

**Results (2026-12-06):**
- First full queue (`run.euTYPQ`, before the review fixes): all gates passed.
- Final full queue after the fix round (`run.GqP1up`): `All acceptance gates passed`.
  - Same-root identity of MAIN, MAIN_ours, HG2D and HG2D_ours; lints with 1c7c3f7 ratchets.
  - g3ddiff N=20000: 0 differ on both trees; 32 shaded, 15 facet and 19 row directed vectors pass; shaded closes 24984, vertices 127766 on both.
  - HG2D gouraud, device_vertices, device_commit and device_scene (plus drawing and device_points) at N=20000: 0 differ on both trees.
  - Mixed PE32 probe (CD, retail-ABI and ABI-off pairs): 0 differ; renderer-state mutations caught.
  - G3D breaks: baseline 24/25, candidate 29/30; the one miss on both is `plane-facet-skip`'s historical crash; all five shaded cases caught.
  - Flights (74 software, 8 Direct3D) matched; sound-dependent retries matched without sound with paired controls; software, Direct3D and G3D register contracts pass.
