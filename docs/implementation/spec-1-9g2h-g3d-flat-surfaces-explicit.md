---
title: 'Story 1.9, slice g2h: G3D''s flat surface producers and face loops carry their values explicitly'
type: 'refactor'
created: '2026-12-08'
status: 'done'
baseline_commit: '880685706ef6c280bff6b0c1ac5f39547b44de12'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/g3d.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9g2g-g3d-flat-clipper-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

Pass vertices, cursors, indices, counts, facing results and light explicitly through G3D's flat producers and face loops. Preserve retail ABI behavior and g2g's landed [close-tail table](spec-1-9g2g-g3d-flat-clipper-explicit.md#close-tails) and [mixed-probe gates](spec-1-9g2g-g3d-flat-clipper-explicit.md#mixed-pe32-probe), including saved cache and return controls in `~/openfs98-verify/p19g2g/run.yMGB6e`.

## Boundaries & Constraints

Implement in `~/source/OpenFS98-19g2h` from `8806857`, in two ordered parts within one landing. Part 1 covers `0x05/06/07/08/09/0f/10`, explicit flat clipper inputs and indexed helpers. Part 2 covers facing, shade and `0x1d/3e/27`, including the `0x27` cursor handoff. This split supersedes trace §E in `~/openfs98-verify/p19g2h/trace.out`. Run paired bounded `N=200` after each part, then one full queue. Retain register globals, flags, interpreter, thunks, bridge and image state. Reuse HG2D's two entries. Defer line arms to g2i, transforms to g2j and mesh traversal to g2k.

- Stream flat arms publish opcode+1 at `0x206e37f0/388c`. Pass that operand to the decoder, retain the shift of byte `0x206f9156`, and return the vertex and opcode-relative successor +8/+6. Observe the successor stores at `0x206e123f/125b` before transform reuses EBX. Never republish after clipping. Both write current XYZ at `0x206f90c0`. Start computes outcode and copies first XYZ to `0x206f90e4` before `0x206e3822`. Next retains outcode and discards the semantic clip result at `0x206e38a0`.
- At `0x206e3a52/3aad`, EAX already holds signed word [opcode+2], ESI is opcode+4. Sample PC before and after each indexed and streamed publication store. Index with wrapped `table + 16*index`. Interleave each XYZ read with its current and, on first, corresponding first-slot store. Read the full metadata word at entry+12. At `0x206e3aa1/3b13` pin EAX = (depth & 0xffff0000) | metadata, ESI = entry+14 and outcode = AL. First has no semantic result. Next returns terminal ECX from rejection or the last writer, including re-entry.
- `0x05` increments the drawing byte, takes and clears the pending word, writes its wrapped increment to GLOBAL+0x2f4 and advances PC by two last. `0x09` advances PC by two before `polygon_count`, which increments +0x2f4 in place. Both copy dword +0xc10 to +0xc14, leave it in EAX, leave EDI = GLOBAL and set +0x2f0 to −1. Map means word GLOBAL+0xdca is nonzero. Map `0x08` sets dword +0x3c0 to 0x6800 before close. After close in either mode, zero EAX, restore EDI = GLOBAL, clear +0x2f4, drawing, +0xc90 and pending modifier, and advance PC by two. Keep the returned ECX/EDX model.
- `face_vertices(cursor, count)` returns the successor. Face draws on SF set, facet on SF clear. Sign-extend the count, shade off-map and preserve the interim `0x05` PC write. Restore full ECX and ESI after each indexed call. Decrement after first, execute mandatory next, then use full-width LOOP semantics. Publish the final cursor before close with ECX zero and live EDX. Map face sets +0x3c0 to 0x6800. `0x1d` has no further teardown and raw close can leave drawing set. Map facet reads dword +0x1298 after the walk. Only zero allows the colour write and close. Suppression bypasses the closer's +0x2f4 clear. All facet exits reload EDI = GLOBAL and clear AX alone, +0xc90, drawing, fast word and pending modifier.
- `0x27` restores CX at `0x206f1986`, after the pop at `0x206f1984`. Draw shades iff word +0xcb6 is zero, copies five plane words, rereads +0xcb6 and stores its doubled value modulo 16 bits at +0xc90 before `polygon_count`. After first, restore cursor, decrement saved CX and zero-extend at `0x206f1a02` before fetching. After next, sample terminal ECX at `0x206f1a0d`, restore cursor and merge saved CX at `0x206f1a10`, then step the dword LOOP to `0x206f1a02/1a12`. Publish PC before close and clear drawing and +0xc90 on both exits. Preserve G3D-6/7/9/10 and malformed ordinary counts.

### Facing and shade

Take operand addresses explicitly and return facing predicates and light. Accumulate signed products modulo 64 bits off-map. Shift by `CL & 31`, with word sign-fill for 16–31. Plane shifts the distance dword. Face shifts point words before expansion and eye subtraction. Preserve ESI. Both outer helpers preload EDI = GLOBAL, including the alternate map path.

| Return | SF and residues |
|---|---|
| Map `0x206e744e/747e` | SF from DX of wrapped DX:AX, CX:BX holds first two products' sum, upper halves survive. Sun loads EDI = GLOBAL, alternate preserves its input. Outer plane returns at `0x206e7c62`. Map face `0x206e7d0a` negates DX:AX with the low-word borrow and takes SF from DX. |
| Plane `0x206e7ca3/7ce4` | Unscaled SF from EDX = dot high minus distance, EAX = dot low, ECX:EBX = first two products' sum. Scaled SF from EBX = dot high minus shifted distance, EAX = shifted distance, ECX = dot low with CX replaced by scale, EDX = third product high. |
| Face `0x206e7d63/7dcd` | SF from ECX unscaled or EDI scaled (dot high), EBX = dot low, EDX:EAX = third product. Scaled replaces CX alone with scale. |

At `0x206e6caa`, CX is the undoubled wrapped sum of the signed products' high words, DX the third high word. Let t be the doubled sum modulo 16 bits. AX is −t modulo 16 bits when t's sign bit is set, otherwise zero. Preserve upper halves and ESI/EDI. Colour doubles light and range as words, multiplies unsigned, adds ambient twice to DX and writes +0xcc8. At `0x206e6cda` pin the completed store, AX product low, BX doubled range, DX shade, their upper halves and EDI = GLOBAL.

### Compatibility wrappers

| Consumers | Contract to witness |
|---|---|
| Shaded `0x0a/0b` | Keep the `vertex_a_only` EBX/image adapter and decoder successor. CD dispatch at `0x206fd220` selects `0x206e397e/39ca` for these callers. Entries `0x17/18` select separate handlers. |
| `0x2a`, textured and shaded-textured map routes | Keep image-backed flat first/next fallbacks and existing cursor/count restoration. |
| `mesh_triangle`, `mesh_vertex`, `strip_segment`, `op_grid`, `tile_grid`, `tile_flat` | Keep full-EAX adapters to indexed first/next. |
| Facing `0x25/2a/20/60/7a/7b`, mesh | `0x25` uses signed operand skip on SF set, 14 otherwise. `0x2a` skips on SF set using sign-extended wrapped word length. `0x20/7a` draw on SF clear with plane cursor +10, `0x60/7b` on SF set with face cursor +12. Keep g2f PC widths. Mesh keeps zero-plane and map gates, EAX decision and restored EBX/ESI/EDI. |
| Shade `0x29/2d/30/68/69/6b/6e/84`, textured families, mesh | `0x29` uses raw AX and restored table EDI for point+0xe. `0x2d` supplies zero light. `0x30/84` republish DX to +0xcc2. `0x68` derives +0xc96 from inverted DX. Lights keep sun magnitude and state writes. Textured and mesh routes keep shade gates, cursor and outputs. |

**Decided (2026-12-08, user):** Checkpoint 1 approved with the full spec (about 2,300 words). Codex implements in `~/source/OpenFS98-19g2h` from `8806857`, in two parts, then one full queue.

</frozen-after-approval>

## Directed checkpoints

Freeze the 51-case `surface` lane below. Keep branch and seed variants as subchecks in each named case. Compare named occurrences, golden and mutated values, PC/marker, ordered raw/clipped submissions including rejection and re-entry, image/GLOBAL and guards. Use trace-only entry snapshots and a return or output witness for each wrapper contract.

| Inventory | Fixture and checkpoints |
|---|---|
| Producers | `stream-start-next`, `stream-forced-two-word`, `surface-modifier-count`, `indexed-negative-first-next`, `indexed-overlap`, `line-map-return`, `line-index-exchange`. Map signed/unsigned decoys. Set entry to current XYZ−4 so each store changes the next load, including metadata. Observe the following marker after close. Line returns are opcode+1 for `0x07` and opcode+4 for `0x10`. At `0x206e3ae9`, EAX holds old index over the new sign half, EBX the zero-extended new index. |
| Facing/light | `face-scale-sign`, `plane-scale-sign`, `face-map-low-borrow`, `plane-map-alt-vector`, `map-dot-carry`, `facing-overflow`, `shade-word-wrap`, `shade-ambient-twice`, `separation-skip-pc`. Cover both selectors, zero and both signs, masked shifts and carries. For overflow use plane normals 0x8000 and eye dwords 0x80000000 on all axes, giving dot 0xc000000000000000. |
| Ordinary loops | `face-count-{zero,one}-edge`, `face-count-two`, and the corresponding three `facet-count-*` cases. Sample terminal ECX at `0x206e40f2/42e4`, restored count/cursor at `0x206e40f4/42e6`, then actual taken `0x206e40e8/42da` or exit `0x206e40f6/42e8`. First LOOP results are 0xfffffffe, 0xffffffff and zero respectively. |
| Exits/gates | `face-away-wide-pc`, `facet-away-wide-pc`, `face-map-close`, `facet-map-no-close`, `plane-facet-shade-gate`, `plane-facet-wrap-pc`. Pin stores `0x206e4122/4344` and `0x206f1a3e`. Test signed −1 and positive 0x7fff for both ordinary skips. Test zero/low-only/high-only gates, including +0xcb6=0 with adjacent word +0xcb8 nonzero, requiring the exact shade event/value. Change +0x1298 in the last writer in both directions. Pin colour, close, AX/EAX and cleanup or retained seeds. |
| Wrappers | Use `wrapper-<opcode>` for the 16 distinct opcodes and `wrapper-<function>` for the six indexed callers and `mesh_facing`. Cover both branches where applicable and pin matching return/output rows. |

Single-step CD LOOP and observe rebuilt actual destinations before fetch or observer prologue. Compare restored ECX, destination, cursor and iteration-header-relative ESP. Stop malformed vectors and the count-two merge mutant at the first sampled edge, including wrong taken destinations, before fetch. Normalize injected stack leakage, unwind saved probe frames with intact guards and finish comparisons normally.

## Mutation manifest

Frozen `N=2000` expects **118 cases and 117 catches per tree**, comprising 90 saved + 14 draft + 11 controls + one map-close alias + two ordinary-loop controls. Keep `plane-facet-skip` as the sole historical crash miss. Keep g2e–g2g intersection, re-entry, header-carry and PC/marker checks.

| Added cases | Required exact witnesses |
|---|---|
| `index-first-zext`, `index-next-zext`, `index-byte-metadata` | Signed-index fixture's selected entry/XYZ or full next EAX after byte-only metadata. |
| `stream-next-outcode`, `stream-first-copy` | Recomputed continuation outcode or missing saved first XYZ at its clip call. |
| `face-loop-merge`, `face-loop-word`, `face-loop-signed-branch`, `face-loop-stack-leak` | Count two with terminal high tag 0x1234 restores ECX 1→0x12340001 and exits→takes. Word mutant zero-extends only the post-next decrement (count one gives 0xffff). Signed mutant exits on 0xffffffff. Stack mutant pins taken-edge ESP delta 0→−4. |
| `face-skip-word`, `facet-skip-word`, `plane-skip-dword` | Ordinary lengths are 16+2*count relative to PC or 10+2*count relative to operand cursor. Mutants zero-extend each wrapped word length. Plane uses zero-extended wrapped word 14+2*count. Widen unsigned count before mutant arithmetic (0x8002 gives 0x12→0x10012). Map distinct safe markers at all competing PCs. |
| `map-dot-drop-carry`, `face-scale-dword`, `plane-shade-dword`, `facet-gate-word` | Final carry in DX, scaled EDI/SF and dispatch, missing high-only shade, extra high-only close. |
| `surface-flag`, `shade-clamp`, `shade-ambient`, `map-sun`, `plane-distance`, `plane-scale`, `face-eye-y`, `face-map-sbb` | `surface-modifier-count` +0x2f4, `shade-word-wrap` AX, `shade-ambient-twice` DX/store, `plane-map-alt-vector` DX:AX, `plane-scale-sign` unscaled EDX and scaled EAX respectively, `face-scale-sign` unscaled dot with distinct eye Y/Z, `face-map-low-borrow` DX/SF. |
| `face-skip`, `facet-1298`, `separation-skip`, `face-map-close` | `face-away-wide-pc` header, `facet-map-no-close` inverted gate event, `separation-skip-pc` clear-sign successor and `face-map-close` colour before close. Drop alias `close-map`. |

Register the lane explicitly in runner, comparator and anchor audit. Emit `G3D surface directed: 51 cases, D differ, F faults` and require both runner and comparator to check it against the per-case rows. Freeze inventory, occurrence, expected/mutated values and substitution counts on both trees. Add lane mismatches to `N differ` and route faults/guards to exit 2. Require completed exit 1, positive `N differ`, zero directed faults and the named mismatch. Pin position, phase and payload for missing/extra events.

## Mixed PE32 probe

Extend inherited software → device → software gates on CD, rebuilt retail ABI and relocated ABI-off with a stream/indexed pair, shaded face and suppressed map facet. Pin PC/marker, shade/count, ordered arguments, edges/canvas and device cursor/capacity. For bounded count-two raw `0x27`, select writer `0x2078d370`'s non-UV near-scale branch (+0xd4c below 0xc35000, word +0xdce nonzero), which leaves GLOBAL in ECX at `0x2078d6b5`. Pin its nonzero high half through CD and retail-ABI ECX and ABI-off's typed result. With saved CX=1, require merged high|1 and decremented high at taken `0x206f1a02` or its rebuilt counterpart. Capture cursor and ESP before fetch, then test-only unwind to saved probe frame on all three.

Use separate terminating ordinary face cases for software and device closes. Sample hardware returns immediately at `0x206e20ed` or via the rebuilt trampoline and observe modeled registers around the ABI-off typed close before its caller's tail. Keep hardware EAX/ECX/EDX/EDI separate from modeled residues. Verify CD EDI and modeled EDI per g2g and retail bridge EAX=Linkage at imports. Keep the tagged ABI-off close control. Assert the bounded vector's close is absent and the terminating cases reach one real close with balanced ESP.

## Acceptance

- Adapt g2g's queue, comparators, anchor audit, observers, mixed probe, identity and symbol scripts under `~/openfs98-verify/p19g2h`. Retain preflight lints/hashes and separate observation, identity and flight builds. Use `nice -n 19`, `-j 2`, `CMAKE_BUILD_PARALLEL_LEVEL=2` and shared-prefix `flock ~/openfs98-verify/wine.lock`. Budget five hours and 13 GB.
- Use identical absolute build roots and build inputs per pair. Require masked equality of `MAIN.DLL`, `difftest/MAIN_ours.dll`, `HG2D.DLL`, `hg2d-diff/HG2D_ours.dll` and clean `HG2D_abi_off.dll` (use `compare_builds.py --one` for ABI-off). Mask only COFF timestamp, PE checksum and export timestamp.
- Bounded checks and paired post-harness `N=20000` require zero unexpected differences and zero directed faults. Keep the 44 flat, 16 facet, 19 row, 32 shaded, 53 textured and 52 shaded-textured vectors plus the pinned surface inventory. Preserve random draw layout, divide repair and matched drawing-fault accounting and strict g2f PC/marker and fallback parity.
- Require all manifest verdicts, clean mixed probes, and g2g's sixteen HG2D suite totals at `N=20000`, 74 software verdicts per tree per mode, eight Direct3D flights per tree at 640x480x16, paired sound-on/no-sound evidence and G3D register parity. Record proof in module docs, tools, open differences and deferred work.

## Open Questions

None open. The overflow vector matched on retail, 8806857 and the worktree (`p19g2h/cont4-report.md`), so no baseline discrepancy needed a decision.

## Review Triage Log

**Spec review (Codex, 2026-12-08, p19g2h/spec-review.out)**

1. Listed all promoted cases and retained one map-close alias.
2. Bounded wrong destinations and added ordinary signed-branch and stack controls.
3. Pinned PC store phases, full metadata and overlapping reads.
4. Specified per-opcode tails and varied the post-walk gate.
5. Pinned facing and shade residues and the overflow approval checkpoint.
6. Enumerated wrapper contracts and corrected shaded caller IDs from CD dispatch.
7. Defined skip widths, mapped markers, shade gate and line residues.
8. Pinned counter phases, real device continuation, bounded unwind and close sampling.
9. Registered lane verdicts and required clean same-root masked identity.
10. Referenced landed g2g proof and clarified split and clean-run gates.

**Manifest (Claude Sonnet subagent, 2026-12-08, user-approved while Codex was at its usage limit; `p19g2h/manifest-report.md`):** built the 118-entry manifest. To get catches it gated `plane-distance`, `face-skip` and `plane-skip-dword` on the observer; the code review flagged this and fix A restored the original edits.

**Code review (Codex, 2026-12-08, `p19g2h/review-codex.md`):** ten findings (six medium, four low), all verification gaps; no production defect. All were fixed in one round in four parts (`p19g2h/fixA.md`, `fixB.md`, `fixC.md`, `fixD.md`):
- The plain-source runner failed on multiline anchors and applied the surface verdict to `maindiff` runs (1). Fixed anchor parsing, per-entry observer requirements and lane-specific verdicts.
- Surface verdicts lost variant identity and event payload (2). Witnesses now pin variant, checkpoint occurrence and field, missing and extra events by position, phase and payload, and the exact case, variant and side row inventory.
- `face-scale-dword` proved only a residue (3). A shift-one variant pins EDI, SF and whether the face walks and closes.
- Wrapper rows left their contracts untested (4). Shade-enabled draw and facing-away variants for `0x20/0x60/0x7a/0x7b` and a wrapped signed `0x2a` skip with mapped signed and unsigned destinations.
- `plane-skip-dword` (5), `plane-distance` (7) and `face-skip` (8) depended on the observer. The original edits are restored unconditionally, with bounded successors and exact PC pins.
- The cache probe could not tell a `+0x3c` gate from the `+0x40` gate (6). Reuse changes `+0x3c` or `+0x44` alone, refresh changes only `+0x40` with an independent sentinel, and a `+0x3c` control joins the `+0x44` control.
- The indexed overlap could not catch eager loads in the next path (9). Aliased words are reseeded between first and next, and both trees perturb byte metadata with a byte load.
- ECX/EDX after the `0x08` close and ECX at `0x206f1986` were unsampled, and the map observer read a byte selector (10). Added a tagged close, both checkpoints and a 16-bit selector with a high-byte-only variant.

**Queue (2026-12-09, run.1ue9Mr):** fix B's wrapped `0x2a` fixture let the inherited `shaded-count-width` mutant run past its program and fault, a miss on both trees. Fix D bounds a facet loop at the fixture's end and reports it as a difference; the mutant is caught with 363 differences on both trees.

## Implementation Notes

Codex implemented it in `~/source/OpenFS98-19g2h` in two parts (`p19g2h/implementer-out.md`, `part2.md`). Production code changed only in `src/g3d/g3d.c`; HG2D reuses g2g's `+0x40`/`+0x44` entries. The full proof passed on 2026-12-09 (`~/openfs98-verify/p19g2h/run.DOnqqN`):
- **Directed vectors:** g3ddiff N=20000 is 0 differ on both trees, with 51 surface cases, 44 flat, 16 facet, 19 row, 32 shaded, 53 textured and 52 shaded-textured vectors.
- **HG2D:** all sixteen suites match at N=20000. The mixed PE32 probe passes its seven surface cases per ABI and every control.
- **Breaks:** 117/118 on both trees. The one miss is `plane-facet-skip`'s historical crash; every new case is caught on its named witness.
- **Flights and registers:** every sound-on difference matched on its no-sound retry, on both trees alike (STKITTS sound-on DIFFERS and ANTILLES nondeterministic on both; EFIS2 baseline-only and CVINSON candidate-only nondeterministic). Direct3D and the register contracts pass.
- **Known fragility:** some surface pins include address-dependent upper halves (`0x1b5c....`) that move if the harness layout changes; re-pin them if a harness edit shifts them.

## Verification

Run `P19G2H_PREPARE_ONLY=1 bash ~/openfs98-verify/p19g2h/queue.sh` for preflight. After both bounded checks run without the flag and require `All acceptance gates passed`.
