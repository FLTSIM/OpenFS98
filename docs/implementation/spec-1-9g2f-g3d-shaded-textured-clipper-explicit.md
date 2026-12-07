---
title: 'Story 1.9, slice g2f: G3D''s shaded-textured clipper carries its vertices explicitly'
type: 'refactor'
created: '2026-12-07'
status: 'done'
baseline_commit: 'ae350e8c36bca529237316c9dfb4eaf018c069d1'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/g3d.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9g2e-g3d-textured-clipper-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

G3D's shaded-textured clipper carries X, Y, depth, wrapped negative depth, U, V and shade in modelled EDX, ECX, EAX, ESI, EBX, EBP and EDI. The general and fast routes of `0x7a` (`op_st_facet`, retail `206ec310`) and `0x7b` (`op_st_face`, `206ec545`) converge in this clipper. Their draw loops restore their own inputs and the traced stock paths never branch on a renderer return register.

Reuse `struct st_vertex` to pass X, Y, depth, U, V and shade explicitly through the clipper. Give the indexed callers a local operand cursor and full-width count. Pass the fast draw's existing vertices through the same first/next entries. Bind typed ABI-off HG2D `+0x50` (vertex) and `+0x54` (close). This is one checkpoint, following g2e.

Trace evidence is in `~/openfs98-verify/p19g2f/trace.out`.

## Boundaries & Constraints

**Always**

- **Base.** Use landed g2e at `ae350e8` for identity and behaviour. Implement in `~/source/OpenFS98-19g2f`. Preserve the 15 facet, 19 row, 32 shaded and 53 textured directed vectors, their mutations and probe checks.
- **Clipper.** `st_first`, `st_next`, `first0_st`–`first2_st`, `stage1_st`–`stage3_st`, `close0_st`–`close3_st`, `emit_st` and `emit_raw_st` take a vertex and return `void`. Replace the `LOAD_ST`/`STORE_ST` chain with explicit image loads and stores. Keep first and previous vertex slots, out flags, and current/other/first scratch, including shade at `206f9213/17/1b` and UV at `206f921f/23/27/2b/2f/33`.
- **Crossing and re-entry.** `crossing_st`, `onto_*_st` and `cross_with_st` take explicit inputs and return the intersection with the existing scratch writes. Preserve the signed EDX:EAX dividend, divide repair, quotient in EBP after `206ee2b6`, and the high dword of each doubled signed product, including full U, V and shade. The wrapper restores all seven input registers. Mirror the quotient, restored input and loaded intersection at their existing points. On re-entry, save the current vertex to its stage slot, send the intersection downstream, then reload the slot and send that vertex independently.
- **Vertex submission.** `emit_st` compares each signed, wrapped absolute X/Y against signed depth, then applies the original sign to the replacement (`INT_MIN` negates to itself) and uses `(0,0,0x10000)` at zero depth. Preserve G3D-9's raw bypass at `206f90f6 == 2`. Both routes pass `(record, x, y, depth, u, v, shade)` with wrapped dword offsets `GLOBAL+0xc94/+0xc9c` added to U/V. At the retail bridge, modelled EAX is depth, ECX/EDX are submitted Y/X, ESI is the record, EBX/EBP are adjusted U/V and EDI is shade. `import_call` seeds hardware EAX with the HG2D Linkage base, forwards ECX/EDX and captures EAX/ECX/EDX. Observe modelled nonvolatiles before the bridge and hardware inputs at HG2D separately. Preserve model-global writes from the real device scale callback and re-entrant `SERVICE`.
- **Close.** `st_close` stays image-backed and reloads each plane's first vertex. At the retail `+0x54` call (`206eeeb2`), EDI and the argument are `record+0x80`. On a normal close ECX/EDX are the last (Y-low) closer's loaded Y/X or, if it crosses, its vertex call's returned pair. Later reloads replace earlier tags. Raw close goes straight to the count gate at `206eee7b`. Indexed raw draws carry ECX zero from `loop` and EDX from the last raw vertex call. Fast raw draws carry both tags and adjusted V in EBP from final `st_next` (`206ecef2/206ed6f2`) through `+0x54`. Keep the first-bit exits and byte shifts (arithmetic at `206eedd7/206eee0f/206eee47`), then the wrapped `GLOBAL+0x2f0` decrement and signed test. All exits set EAX to GLOBAL and clear the word at `GLOBAL+0x2f4`. Skips preserve ECX/EDX from their gate. Calls retain returned tags. Before caller reset, EDI holds the closer’s residue, GLOBAL or `record+0x80` on first-bit, count cutoff or called paths respectively.
- **Opcode callers.** Pass the six-byte operand cursor and full-width count explicitly to `st_vertices`, `st_vertex_first`, `st_vertex_next`, `st_fast` and `st_fast_shape`. `st_uv` takes the cursor and returns the pair. Keep point-copy order and scratch writes, first/fast dword index scaling and next index scaling in AX before zero-extension. Point `+0xc` supplies shade with its low word cleared. U/V words shift into 16.16. `0x18`/`0x5d` set the offsets, and `0x68` writes `+0xc96`, the high word of the U offset. Preserve the facing tests, texture-off `shade`/`shade_colour` into `GLOBAL+0xcc8`, and the flat map route with close colour `0x6800`.
  - Zero-extend the encoded count, test facing, run draw preparation and seed full ECX and ESI before the fast gate, with ESI at opcode start plus `0xe`/`0x10`. Only the general path calls `textured_start`, submits first, advances six bytes and decrements. The first next submission is unconditional. Each next submission restores full ECX/ESI before the six-byte advance and the full-width `loop`. Close before the opcode's PC write. Keep the register mirrors at their current points and clear the fast and texture state in `textured_off`. Write the PC as retail does (decided below).
- **Fast gate and packer.** With `0x7d` set and the map off, write `GLOBAL+0x12a2 = 1` before the bit-3 and count 3/4 tests. Pack reversed operand order, six dwords per vertex, with word-sized initial recursion depth. Keep G3D-12's existing fix for `0x7b`'s fast quad. `st_fast_draw` reads the mode from GLOBAL, as established by both callers and each draw tail, and keeps its image writes and close cleanup. Keep the bodies of `st_mid`, `st_fast_test`, `st_fast_triangle` and `st_fast_quad`.
- **Shared code.** Keep all seven register globals, `SERVICE`, `interpret`, `import_call`, `textured_start`, `textured_off` and the flat, shaded and textured families. Grid `0x15` and tile `0x3d` already use the earlier families.
- **Retail ABI.** Keep both HG2D calls through the bridge, the retail adapters and the existing fallback rotation gap. Keep all retained retail bugs, including the ineffective software capacity branch and HG2D-4/5. Hash the CD inputs and run the image hash gates. Same-root retail-ABI rebuilds of `bin/MAIN.DLL`, `bin/difftest/MAIN_ours.dll`, `bin/HG2D.DLL` and `bin/hg2d-diff/HG2D_ours.dll` are byte-identical to baseline with the COFF timestamp, PE checksum and export timestamp masked. The G3D PE may change.
- **ABI-off.** Add void `FS98_STDCALL` types `fs98_hg2d_shaded_textured_vertex` (`fs98_addr` and six `uint32_t` arguments) and `fs98_hg2d_shaded_textured_close` (one `fs98_addr`) in `include/fs98/g3d.h`. Route `emit_raw_st` and `st_close` through these types.
  - **Software.** Retype or replace file-local ABI-off pointer/`STDCALL` wrappers `perspective_vertex` and `perspective_close`. Bind `perspective_vertex_native` and `perspective_close_native` in `DllMain` with `FS98_STDCALL`, converting `fs98_addr` inside. Reuse the existing perspective bodies and keep the vertex and close fallbacks on the low word of `GLOBAL+0xcb6`. Keep software's V, U, shade attribute order and the close's surface-image write on both paths.
  - **Device.** Bind `device_intensity_vertex_native` and void `device_shaded_textured_close_native` in `hg2d_device_dispatch`. Use `FS98_STDCALL`, convert `fs98_addr` inside, and pass full shade to `device_uv_vertex_body` with `shaded=1` (mode 7). The body applies signed `shade >> 23`. Reuse `device_commit_body`. Check the lazy device table at `+0x28880`, the cached software table at `+0x28c00` and the active copies. Keep other commit slots (`+0x40/+0x4c/+0x78`) and the public undecorated `hg2d_device_intensity_vertex` and `hg2d_device_commit` exports mapped to their ABI-off PE32 `@28`/`@4` implementations.
- **Builds and evidence.** Use `nice -n 19`, `-j 2` and `CMAKE_BUILD_PARALLEL_LEVEL=2`. Keep the implementation queue and evidence in `~/openfs98-verify/p19g2f`. Use frozen copies for breaks and serialize shared-prefix Wine under `flock ~/openfs98-verify/wine.lock`. Never run `wineserver -k` there. Budget about 13 GB per full queue and 4½–5 hours.

**Decided (2026-12-07, user):** Checkpoint 1 approved with the full spec (about 2,100 words). Codex implements in `~/source/OpenFS98-19g2f` from `ae350e8`.

**Decided (2026-12-07, user):** fix the `0x7a`/`0x7b` PC advance to match retail in both ABIs. Retail `206ec3a5-206ec3b2` and `206ec5cf-206ec5dc` use `mul bx; movzx eax,ax; add eax,header; add [206f9126],eax`, so the advance is `(uint16_t)(6 * count) + header` as a dword (header `0xe`/`0x10`). Landed g2e adds the header in AX before widening: count `0x2aaa` advances `0x000a`/`0x000c` where retail advances `0x1000a`/`0x1000c`. This is a deliberate retail-ABI behaviour change; record the closed difference.

**Ask first** for a retail-ABI behaviour change, a new or dropped retail bug, expansion into other families or the subdivision bodies, or a changed verdict without a recorded reason.

**Never** stage, commit or push, edit `AGENTS.md`, change tools simply to pass a gate, or count a build failure, crash, fault, guard or timeout as a caught break.

</frozen-after-approval>

## Directed checkpoints

Directed G3D `+0x1c` programs run outside random generation. Compare argument order, image/GLOBAL, ESP/guards/canaries, PC/marker and fault status. `ret 28`/`ret 4` stubs log ECX/EDX and return distinct high halves. Read retail registers and rebuilt globals.

| Checkpoint | Coverage and assertion |
|---|---|
| Stages | All planes, equality, first/repeat rejection, exit crossing, downstream crossing on both re-entry halves. First downstream call rewrites saved X at `206f929a`. Assert reload. |
| Crossing | Fractional signed U/V/shade, both directions and successive crossings. Observe EBP/EDI separately at `206ee2ba` (quotient/input shade), after wrapper pops (input V/shade) and at the caller’s post-load breakpoint (intersection V/shade). Read rebuilt globals before downstream mirroring. Match retail repair at `206ee2b6` to software quotient and count for zero divisor and both overflow signs, with zero terminal faults. |
| Submit/close | Zero depth, `INT_MIN`, wrapped UV, indexed raw, both fast raw sizes with nonzero V offset. Normal close: no/earlier-only/Y-low crossing. All first-bit exits, signed cutoff including `0x80000000→0x7fffffff`. Sample frozen contracts before caller reset. |
| Decode/gate | Both draw/away, map, texture-off, indices `0x1000/0x8000`, nonzero low shade word and both offset halves. Assert route-time gate on/off, map, bit 3, wrong count, then leaves/rejection/splits/depth cap/cleanup. |
| First loop | Counts 0/1/2 at `206ec39d/206ec5c7`: `ffffffff→fffffffe`, `0→ffffffff`, `1→0`. Read full ECX/cursor/ESP at actual taken `206ec395/206ec5bf` and fallthrough `206ec39f/206ec5c9`. Unwind 0/1 before fetch with intact guards. Count 2 closes and reaches marker. |
| PC tails | Both ABIs/opcodes execute facing-away `0x8000/0x2aaa` through PC write and distinct markers. Dword advance uses saved encoded count and preserves BX/DX low-word multiply residues. `0x8000` advances `0xe/0x10`. For `0x2aaa` allow only landed `(start+0x000a, facet-short)`/`(start+0x000c, face-short)` versus retail `start+0x1000a/0x1000c` and their markers. All other fields strict. |
| Quads | Slow `0x7b`/fast `0x7a` versus CD. Explicitly pair rebuilt G3D-12 fast `0x7b` traces for depth word zero, reversed asymmetric six-field order, close, balanced ESP and marker. Random generation excludes all four-vertex `0x7b`. |

## Code map

`src/g3d/g3d.c` (`st_first/next/close`, `op_st_facet/face`), `include/fs98/g3d.h`, HG2D `DllMain`/`hg2d_device_dispatch`, `g3ddiff.c`, `g3d_breaks.py`.

## Mutation manifest

Runner, comparator and anchor audit share exact vector/mutation inventories, applicability, checkpoints and counts. Keep inherited cases. Re-anchor the twelve `st-*` breaks once per applicable tree. New breaks apply to both unless specified.

- `st-cross-u`, `st-cross-v`, `st-intersection-ebp`, `st-intersection-edi` → `st-fractional-crossings` (lost fraction or immediate mirror).
- `st-reenter-reload` → `st-reenter-rewrite` (second submission). `st-raw-clamp` → `st-raw-indexed` (submission). `st-raw-close` → `st-raw-fast` (pair). `st-close-input` → `st-close-y-low-crossing` (pair).
- `st-count-width` narrows ECX and `st-count-branch` tests it as signed. Witnesses: `st-facet-count-one` and `st-facet-count-zero` respectively (loop edge/ECX).
- `st-pc-width` widens the product → `st-facet-high-count-pc` (PC/marker). `st-pc-header-carry` truncates after adding the header → `st-facet-header-carry-pc` and `st-face-header-carry-pc` (PC/marker, candidate only, one mutation per tail).
- `st-fast-gate` → `st-fast-gate-bit-three` (route state). `st-fast-quad-pack` → `st-fast-face-quad-fixed` (rebuilt trace).

## Mixed PE32 probe

CD, rebuilt retail-ABI and relocated ABI-off pairs use real scale and software→device→software dispatch, host `memmove` leaving ECX=7. Compare ordered arguments, edge/canvas and UV/fan/diffuse/specular/batch. Cover active software, fallback `+0xcb6=0x10000`, fog bypass/below/equal/rescale, device flags and intensities 253/254/255.

Check four typed RVAs in active/cached tables, ESP after caller cleanup and plain `ret`. Separately verify public export RVAs and public/retail `ret 28`/`ret 4`. Include four independent same-arity ABI-off redirects in the manifest, each requiring its witness and intact stack guards.

- `st-bind-software-vertex` → `st-probe-software-vertex` (V/U/shade edge).
- `st-bind-software-close` → `st-probe-software-close` (canvas).
- `st-bind-device-vertex` → `st-probe-device-vertex` (UV/fan/diffuse).
- `st-bind-device-close` → `st-probe-device-close` (batch).

At standalone `+0x54` assert preserved EBP, EBX/ESI/EDI = incoming ESI/EDI/entry ESP−4, and `+0x4164 = entry ESP−88`. Count `shaded-fallback-rotation-and-scratch` (`+0x44×3/+0x54×1`) and `affine-to-shaded-row-16` (`+0x48×2/+0x4c×1/+0x50×8/+0x54×4`). Check row-16 bytes 4–7 on active closes against each retail run’s preceding optimized `+0x4c` stack write at `+0x5e04` (entry ESP−44). ABI-off pixels use its sentinel, with both scratch sentinels intact.

## Acceptance

- Inherit g2e’s queue, same-root inventory/three PE masks, flight/register gates and HG2D counters (`p19g2e/compare_runs.py`). Preflight checks keep/arena/divide/retail-bug lints and CD/image hashes. ABI-off probe HG2D must change. [g2e](spec-1-9g2e-g3d-textured-clipper-explicit.md#tasks--acceptance)
- Smoke, then clean N=20000 on both trees with zero unexpected differences and zero directed faults. Record shaded-textured totals per 1.9g’s layout (g2e: 29,255 closes/101,733 vertices). Add fault-free HG2D `perspective` 1,321,250 and `perspective_fill` 3,900,000 with named witnesses.
- Probe 0 differ, four binding mutations caught. Frozen N=2000 breaks need exit 1, completed nonzero `N differ` and checkpoint mismatch. Extend directed fault/guard rejection. Match common verdicts including `plane-facet-skip` crash miss.
- Document types, closed PC difference and proof in `docs/modules/{g3d,hg2d}.md`, `docs/{tools,open-differences}.md` and `docs/implementation/deferred-work.md`.

## Review Triage Log

**Spec review (Codex, 2026-12-07, p19g2f/spec-review.out)**

1. Folded in adjusted V at fast raw close.
2. Folded in PC cases, exception and mutations.
3. Folded in crossing checkpoints and repair.
4. Folded in submission, close and re-entry.
5. Folded in loop and G3D-12 proof.
6. Folded in wrappers and four binding mutations.
7. Folded in manifest, verdicts and probe witnesses.
8. Folded in consolidation and identity.

**Code review (Codex, 2026-12-07, `p19g2f/review-codex.md`):** three findings (two medium, one low), all verification gaps; no code defect. All were fixed in one round (`p19g2f/fix-codex.md`):
- `st-face-skip` had been narrowed to `0x8000` counts (1). Its inherited `count * 5` meaning is restored, with witness `st-face-count-two`.
- Stack balance at the bounded loop edge was unchecked (2). `_st_observer` now samples ESP, and `loop_sp_delta` is part of the compared `st_seen` record. No dedicated leak mutation was run.
- Intersection verdicts accepted a mismatch at any checkpoint (3). `st-intersection-ebp`/`-edi` now require the field's `ST_INTERSECTION` line.

## Implementation Notes

Codex implemented it in `~/source/OpenFS98-19g2f` (`p19g2f/implementer.md`). The full proof passed on 2026-12-07 (`~/openfs98-verify/p19g2f/run.8MxobA`):
- **Directed vectors:** g3ddiff N=20000 is 0 differ on both trees. It ran 52 shaded-textured vectors, plus 15 facet, 19 row, 32 shaded and 53 textured.
- **Totals:** shaded-textured totals are 29,078 closes and 101,350 vertices on the baseline, and 29,076 and 101,340 on the candidate. Cross-tree variation in random-walk totals is permitted by 1.9g's layout rule.
- **HG2D:** all eleven suites match at N=20000.
- **Breaks:** baseline 80/81, candidate 82/83. The one miss is `plane-facet-skip`'s historical crash on both. Both `st-pc-header-carry` cases are candidate-only and caught.
- **Flights and registers:** every sound-on difference matched on its no-sound retry. Direct3D and the register contracts pass.

## Verification

Run `P19G2F_PREPARE_ONLY=1 bash ~/openfs98-verify/p19g2f/queue.sh` for preflight. Run the same script without the flag for `All acceptance gates passed`.
