---
title: 'Story 1.9, slice g2i: G3D''s lines, points and rows carry their values explicitly'
type: 'refactor'
created: '2026-12-09'
status: 'done'
baseline_commit: '9ebb190e8c0e130064848b5c4a671f0a7f1a6a0f'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/g3d.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9g2h-g3d-flat-surfaces-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

Pass coordinates, operand cursors, outcodes, projected pairs, counts, row tails and renderer arguments explicitly. Preserve retail-ABI behavior, including image stores, flags, the seven model registers, interpreter, thunks, import bridge and Linkage tables. Mirror live residues at their boundaries before the interpreter restores its registers at `0x206e25f0`.

## Boundaries & Constraints

Implement in `~/source/OpenFS98-19g2i` from the baseline above, in two ordered parts within one landing. Part 1 covers line producers, clipping, projection/cache and HG2D `+0x38`. Part 2 covers points, value-points, rows and HG2D `+0x28`, retaining typed `+0x24`. Run a paired bounded `N=200` check after each part, then one integrated full queue. Use the scope in trace §§A and C in `~/openfs98-verify/p19g2i/trace.out`.

Keep g2h's flat arms, indexed adapters and `0x27` continuation. g2j owns normalization, rotations, outcode arithmetic, point writers `0x0e/11/1a/29` and G3D `+0x3c`. g2k owns mesh traversal, G3D `+0x38` mesh compilation and the `+0x64` successor. Preserve G3D-6/7/8/9, inherited G3D-10, HG2D-6/9 and host divide repair.

### Compatibility

Keep HEAD's `import_call` and `import_depth_point` unchanged for retail ABI. Retain shared plane arithmetic and polygon callers. Keep `point_from_words` and `variable_at` behind narrow operand adapters with their existing register and image effects for other callers. Keep both `vertex_a_only` users and the larger-light caller. Size-one `0x28` uses `point_from_esi` (CD `0x206e1263`), distinct from the word decoder (`0x206e1411`). Any `decode_flat_stream` signature change preserves g2h surface start's outcode and saved XYZ and next's no-outcode decode.

**Decided (2026-12-09, user):** Checkpoint 1 approved with the full spec (about 2,360 words). Codex implements in `~/source/OpenFS98-19g2i` from `9ebb190`, in two parts, then one full queue.

**Decided (2026-12-10, user):** "Exact inherited g2h coverage" at N=20000 is replaced. g2h's archived footer was one non-reproducible sample: host ASLR moves what the random corpus's wild reads hit, and even g2h's own two trees differ. The N=20000 g3ddiff corpus runs under `setarch -R`, its coverage footer must be equal between baseline and candidate exactly, and the candidate footer becomes the reference for later slices. The exact N=200 archive match and all directed-lane totals stay.

**Decided (2026-12-11, user):** ANTILLES sound-on in run.jmyO6I is accepted as sound timing, not a g2i difference. Baseline was NONDETERMINISTIC (retail against retail differs) and candidate DIFFERS, both diverging at the same first line (2253, stretchblt, 1046 distinct frames), and the paired no-sound runs match identically (1315 frames). The software-flights gate accepts a candidate-only sound-on DIFFERS when the baseline is NONDETERMINISTIC for that flight with the identical first-difference text and the paired no-sound controls match.

</frozen-after-approval>

## Directed checkpoints

Freeze these 19 cases and their variants. Compare ordered events, image/GLOBAL, guards and stored/executed PC. Addresses are CD VAs. Source anchors refer to HEAD's `src/g3d/g3d.c` unless specified.

| Cases and source anchors | Required checkpoints |
|---|---|
| `stream-slot`, `stream-map-word`, `stream-cache-chain` · `vertex_a/b`, `point_from_stream`, `op_start/continue` | Trace `0x206e37f0/388c` publishing opcode+1 before the surface test, then the `0x206f9156` shift and opcode+8/+6 store at `0x206e123f/125b` before transform entry `0x206e127b`. Rejected `0x07` visits +1 without decoding. Vary map high byte and colour upper bits above `0x6900`. At `0x206e3888` pin saved A/code, cache 1, index `0x3e7`, XYZ-only slot, EAX=Z and ESI=slot. At `0x206e38c3/38f4/38fe/3903` pin restoration only for cache byte zero, B at `0x206f90cc`, uncut copy at `0x206f90d8`, saved AL at `0x206f911d` before clipping, and B's Z upper bits in EAX above the AL outcode. Decoder returns XYZ/successor and computed code, mirroring EBX/ECX/EDX=XYZ, ESI=wrapped −Z, EDI=destination. |
| `index-exchange-signs`, `index-overlap`, `index-common-reject` · `op_start_index`, `op_continue_index`, `table_line`, `strip_segment` | `0x0f/10` publish +4. Pin saved index and `0x206e3ae9` exchange residues (old low word over new sign half in EAX, new zero-extended word in EBX). Use opposite signs in both directions and distinct decoys for both sign mutations. Wrap 16-byte addressing, interleave XYZ loads/stores, reload table base for B after A's three stores. Pin effective addresses at `0x206e3b29/3b4b` and writes through `0x206e3b58`. Reseed aliases independently and guard slot metadata. Recompute both codes. At `0x206e3b72/3b80` common bits leave cache untouched, including raw mode. Admission sets cache 1. Strip passes 0,1. |
| `line-planes`, `line-budget-five`, `line-budget-ten`, `line-raw`, `line-projected-pair` · `line`, `clip_line_a/b`, `project`, `line_cached/project/second` | Test every plane on each end and mixed bits. Signed code ≤3 selects Y by bit 0, otherwise X by bit 2. Preserve upper ECX across CL/CH tests. Plane helpers store depth, free axis, constrained axis. B swaps, clips, swaps back and recomputes code. Pin shared byte budget (5 B-only, 10 A-first) at `0x206e16a2/16e7/170a/1732/173a`. A tests for zero outcode before decrementing the budget. B decrements before retesting and can reach zero outcode on its last attempt yet reject. Rejection clears cache. Distinguish word raw gate ==2 from the same low byte with a nonzero high byte. Raw mode bypasses `line`'s code tests and scene clear. Normal admission clears bit 7 via `0x206f9161`. Alias that pointer to a projected coordinate and require its reload. Cache bit 0 clear reuses A unless A was clipped. Use byte 2 to distinguish projection from restore. Project signed 16.16 with per-axis reads, wrapped Z+1 and repaired quotient/remainder before centre addition. Clear cache before B and pin B stores at `0x206e23f4/23fa` and payload (surface, B.x, B.y, A.x, A.y). |
| `point-cone-edges`, `point-depth-repair`, `point-highlight-word` · `point`, `highlight_colour`, `op_point`, `op_point_index`, `op_light_point`, `edge_lights` | Test signed `x ^ sign(x)` then `y ^ sign(y)` at `0x206e2452/245f`. For positive Z, +Z rejects, −Z passes, −Z−1 rejects. Reject with EBX/ECX=eye X/Y, EBP=Z and EAX/EDX=failed-axis residue. Alias scene clear to point Z so cone and Y-then-X signed projection use captured Z while unsigned shifted depth uses reloaded Z. Pin scratch order, distinct scales/centres, logical high-word XY and quotient/remainder at `0x206e250a`, with high-bit dividend/nonzero divisor and zero-divisor repair `0xffffffff/0xffffffff`. Test the low-byte enable with a high-byte-only value that skips highlight, and the full-word index with match/miss variants at `0x206e24d7/24ef`. Pin colour `0xf015/0xf000` and word `0xff` stores starting at `0x206f4373`. Point tail is eye X on reject or renderer EBX including lookup zero. Exercise each caller with distinct seeds. `0x37/80` use word map gates, `0x80` zero-extends index, and strip restores ECX. These callers and size-one light discard the tail. |
| `value-text-gates` · `op_value_point`, `value_point`, `variable_at` | Cover word map rejection, signed context/mapped-table/unmapped-scratch lookup, zero pointed dword and cone rejection. Trace address/flags stores to `0x206fd6d4/d8` before dereference at `0x206e45e6`. On admission pin all six arguments (surface, X, Y, depth, address of text pointer, flags). Seed highlight enabled and scene bit set to expose both unwanted effects. Pin PC seen by imports and late successor stores on all paths for `0x37/80/91` (+8/+4/+12 at `0x206e3ec6/4468/460b`) and saved-PC restore then +10 for size-one `0x28` at `0x206f5141/5147`. |
| `row-step-width`, `row-table-wrap`, `row-highlight`, `row-mask-tail` · `row_ends/steps/next`, `op_row`, `op_row_1286`, `op_row_table`, `op_row_mask`, `edge_lights` | Pin both destinations, cursor+12, restored count and first current XYZ as `row_steps` reads it after both decodes, including aliased ends. At `0x206e4049/406e/40a3` pin interleaved accesses, current/step cells and EAX/EDX (Z quotient/remainder or first Z/Y with zero steps for count one). Divisor is zero-extended `(uint16_t)(count-1)`, including 65535. `0x31` uses signed start and `(int16_t)(uint16_t)((count-1)*16)` (use `0x0801` for opposite destinations), signed `SUB CX,2/JLE`, XYZ-only interior writes and +0x12. `0x35` resets highlight index, draws, increments it and decrements full ECX. `0x45` decrements enable before the row and clears it after the +0x10 PC store. `0x36` preserves EAX/ECX/ESI around points and uses `ROL AL; ADC ESI,1`. At `0x206e3f58/3f6e/3f7d` pin ninth cursor and tail (first-end address, stepped Y, rejected eye X, screen X or lookup, including zero and lookup followed by clear). Exit EBX=(tail+15u)>>4, PC=opcode+0x1e+EBX, EAX=PC, ECX=0. Strip divides by original zero-extended CX and predecrements ECX. Trace CD `0x206f4f76–4fa4` all XYZ loads and sums before stores. HEAD uses interleaved `row_next`. Compare common XYZ store sequence and point boundary values across images, with EAX/EBX/EDX holding XYZ at each completed step. |

Single-step taken and exit edges before fetch or observer prologue. Pin restored ECX before decrement, ECX/cursor at actual destination, and ESP delta from iteration header before recovery at `0x206e3f24 → 3f11/3f26`, `0x206e3f67 → 3f4c/3f69`, `0x206e3fbc/3fbe → 3fac/3fc0` and `0x206f4fb1 → 4f76/4fb3`. Table DEC CX/JNE preserves upper ECX. Mask retains one saved ESI at both destinations and pops it at `0x206e3f69`. Count-zero ordinary/masked first edge leaves `0xffffffff`. Bound bad edges before operand fetch, map terminating markers or stop at the PC store, then unwind to the guarded probe frame. Probe-only wrong-target and leaked-stack controls must fail on taken edges.

## Mutation manifest

Inherit `anchors-baseline.tsv` and `anchors-candidate.tsv` from the frozen g2h run `~/openfs98-verify/p19g2h/run.DOnqqN`. At N=2000 require **129 entries and 128 catches per tree** (118 inherited plus 11 below, sole historical crash miss `plane-facet-skip`). Re-anchor and run separately in broad mode `line-tries`, `line-cached`, `continue-gate`, `continue-restore`, `index-swap`, `index-trivial`, `start-slot`, `point-map`. Preserve original perturbations, including dropping saved-code copy while retaining XYZ restoration for `continue-restore`.

| Added controls | Witness |
|---|---|
| Sign-extend new index, give old index its own sign half | Separate effective-address and submitted-endpoint verdicts at `0x206e3b29/3b4b`. |
| Save clipped B, substitute byte test for cache bit test | Saved B/code and next A, or wrong projected A with byte 2. |
| Reverse mixed-plane priority, omit B swap back | Plane or endpoint, XYZ/code and draw/reject. |
| Use Z+1 for points, apply point effects to text | Fractional XY and payload, or extra scene/highlight writes and six text arguments. |
| Sign-extend step divisor, widen table endpoint, change mask stride | Divisor/delta and next XYZ, endpoint/writes, or ninth cursor/payload/tail/PC. |

Extend `tools/difftest/g3ddiff.c` and `tools/g3d_breaks.py`. Share exact case/variant/side inventory and checkpoint occurrence, field, expected and mutated values, and event position/phase/full payload across runner, comparator and anchor audit. Require one lane summary, mismatches in `N differ` and faults failing the run. Normalize new and inherited g2h address pins to offsets or tagged roles. Compute one-clear expected PC from each loaded image's actual first-end address before normalization. Audit exact anchors and unchanged perturbations on both frozen trees, plain and observed, default and broad, including multiline anchors and observer selection. Require clean focused runs with zero bound hits. Exercise inherited mutants through every new fixture on both frozen trees before the full queue. Catch requires exit 1, positive `N differ`, named witness and zero directed faults. Crashes, guards, timeouts and unrelated differences are misses.

## Mixed PE32 probe

Direct and composed line chains, depth points (lookup then clear mask) and value text exercise both backends on CD, rebuilt retail and relocated ABI-off. Compare pixels/glyphs, vertices, batch state, ordered COM/GDI effects, row markers and guarded stack. Tag input and return distinctly in stubs.

- At CD call sites `0x206e2432/253f/4706` and rebuilt counterparts, pin separate CD hardware, HEAD model and rebuilt hardware snapshots. For line pin EBX=surface, ECX/EDX=B XY, ESI/EDI=A XY, EBP=shifted Y centre. For point and text pin EBX/ECX=screen XY, EDX=depth remainder, ESI=quotient, EDI=surface, EBP=eye X. These are CD hardware and HEAD model inputs. Pre-bridge model EAX is GLOBAL for line and depth quotient for point/text. In hardware CD and the rebuilt bridge load EAX=Linkage and carry ECX/EDX. Record rebuilt EBX/ESI/EDI/EBP separately under the bridge's existing contract. Its depth adapter also loads EBX and captures the separate tail while model EBX stays screen X. Sample actual EAX/ECX/EDX returns immediately and pin the corresponding post-call model residues. Software and disabled device lines preserve input triple. Admitted device lines return count/cursor/capacity from submission state. Keep CD dither CX decrement at `0x20731432` and HEAD's input-Y ECX residue. Retain software text ECX/EDX and device volatile stack-address exclusions. ABI-off void checks use arguments and effects.
- Pin ESP before setup, on immediate return (`0x206e2435/2542/4709` or counterparts) and after restoration. CD saves adjustment `4+(ESP&3)` at `(ESP&~3)-4` using pre-setup ESP. Line/point/text pop 20/16/24 argument bytes back to that word, then add it. CD text reserves two padding bytes and pushes word flags. Check their low word. HEAD pushes zero-extended flags in the full slot and restores its independent bridge frame after callee cleanup. ABI-off slots use plain `ret` and caller cleanup. Canary slots sit outside arguments because CD device text can rewrite X/Y at `0x2078e366/373`.
- Add ABI-off-only `draw_fixed_line_native`, `device_fixed_line_native` (+0x38) and `draw_text_native`, `device_text_native` (+0x28), using `fs98_addr` and `FS98_STDCALL` types in `include/fs98/g3d.h`, with word-valued flags in a full slot. Wrap the existing renderer bodies. Bind in HG2D `DllMain` and `hg2d_device_dispatch`. Retain existing `STDCALL` bodies, exports and +0x24 adapters. Check distinct RVAs and verify `ret 20/24` for CD line `0x20732f28/2078d0e0` and text `0x20731480/2078e2e0` and rebuilt entries. Require four named address-check failures before invocation, one redirect per slot/backend, with other rows passing.
- Check active slots and lazy software snapshot +0x28c00 and device cache +0x28880 through software → device → software. Vary +0x3c and +0x44 independently for reuse and +0x40 alone for refresh with a sentinel in the full 0xc0-byte comparison. Retain `flat-cache-gate` and `flat-cache-gate-3c` controls.

## Acceptance

- Adapt g2h queue, comparator, anchor/observer, probe, identity and symbol-check scripts under `~/openfs98-verify/p19g2i`. Retain hashes, lints, separate observed/identity/flight builds, two jobs, `nice -n 19`, shared Wine lock and inherited layout (six hours, 9 GB evidence, 13 GiB free).
- Hash CD inputs separately. At identical absolute roots compare clean baseline/candidate rebuilt retail `MAIN.DLL`, `MAIN_ours.dll`, `HG2D.DLL` and `HG2D_ours.dll` with only COFF timestamp, PE checksum and export timestamp masked.
- Use one harness on both frozen trees. After its last edit require paired clean N=20000, zero differences/faults, random layout and exact inherited g2h coverage and PC/marker parity, with 44 flat, 16 facet, 19 row, 32 shaded, 53 textured, 52 shaded-textured and 51 surface cases plus the new lane. Per tree retain all sixteen HG2D suites with g2h `compare_runs.py`'s exact totals and coverage gates. Add `device_lines` 4,820,000 operations with 189,998 CD divide repairs and `device_text` 2,580,000 operations. Require zero differences across all 18 HG2D gates per tree.
- Require manifest and mixed-probe verdicts, 74 software verdicts per tree per mode (G3D-alone and all-ours), paired sound-on/no-sound evidence and Direct3D at 640x480x16 on PARIS, NEWYORK, STGEORGE, CVINSON, HONGKONG, KAUAI, FS98 and fs6N. Require paired `tools/reg_contracts.sh G3D` report parity. Record landed proof in module docs, tools baselines, open differences and deferred work.

## Open Questions

If verification exposes a stable retail-ABI discrepancy, record CD/HEAD/candidate values and the consumer. Approval options are to preserve HEAD with an exact allowance or separately authorize CD parity and revise any affected identity gate.

## Review Triage Log

**Spec review (Codex, 2026-12-09, p19g2i/spec-review.out)**

1. Preserved HEAD's bridge and pinned three snapshots, actual volatile returns and the separate EBX tail.
2. Distinguished CD alignment, HEAD's bridge frame and ABI-off cleanup, with canaries outside mutable arguments.
3. Named the 118-entry manifest and moved eight broad controls outside the 129 scored entries.
4. Ordered early and late PC stores, including the import-visible PC and size-one restore.
5. Pinned effective addresses, alias reloads, clipping budget order, raw gates and repaired projection.
6. Distinguished point cone, depth and highlight gates and text lookup, stores and arguments.
7. Pinned post-decode row inputs, wrapped displacement, highlight sequencing and strip stepping.
8. Added taken/exit register and stack checks and two probe-only taken-edge controls.
9. Named compatibility adapters and preserved out-of-slice callers and effects.
10. Made binding, cache, inventory and inherited-mutant checks executable and normalized address pins.
11. Retained exact g2h coverage, added line/text totals and CD repairs, and tightened identity and register parity.

**Implementer stop (Codex, 2026-12-09, p19g2i/implementer-stop1.md):** Acceptance pinned `device_lines` at 1,849,742 CD divide repairs, the projected-vertex suite's figure (`docs/modules/hg2d.md:1651`). The documented `device_lines` count is 189,998 (`docs/modules/hg2d.md:1610`), and the N=200 smoke gave the matching 1,898. Corrected the pin, outside the frozen block.

**Code review and fix round (2026-12-10).** `~/openfs98-verify/p19g2i/review.out` records six findings from `run.rASgkS`. The fixes and their bounded proof are in the Fix round section of `implementer.md` and `fix-round.IH9Sc7` under the same directory.

1. Re-pinned `facet-gate-word` to the address-independent flag at `0x206e25f0`, alongside the existing extra-close event and outcome.
2. Removed observer assignments to the model registers. Indexed line checks read the actual A/B addresses from model EAX/EBX. The row-table check samples inside `row_ends` after both decodes and recovers the input cursor from the 12-byte advance. Exact EBX/EDI/ESI/ECX residency at `0x206e3f9f` is deferred because the rebuilt call passes those values as C arguments.
3. Captured each line call in the chain, checked the rebuilt text bridge registers and depth-point immediate returns and stack restoration, and composed a lookup followed by a clear mask bit.
4. Compared strip geometry at each store, including the completed EAX/EBX/EDX values, and added the wrong-Y probe control.
5. Pinned `text-point-effects` to the scene byte, colour, highlight word and all six submitted arguments. Added the inherited and broad mutation matrices across the new lane on both frozen trees.
6. Restored the exact N=200 archive comparison in the integrated differential gate.

## Spec Change Log

| Date | Change |
|---|---|
| 2026-12-09 | Corrected the `device_lines` acceptance pin to 189,998 CD divide repairs after the bounded check. |
| 2026-12-10 | Applied the Decided line for N=20000. The corpus runs under `setarch -R` and the baseline and candidate footers must match exactly. The N=200 gate still requires an exact match to the g2h archive. |
| 2026-12-11 | Applied the Decided line accepting the ANTILLES sound-on result with the identical first difference and matching paired no-sound controls. Closed the story after the full acceptance queue passed. |

## Verification

The full queue passed on 2026-12-11 in `~/openfs98-verify/p19g2i/run.jmyO6I`. `queue.done` records `All acceptance gates passed`. The filenames below are relative to that run unless specified.

- **Identity.** Same-root builds compared 1,110 artifacts with zero unexpected differences. `MAIN.DLL`, `MAIN_ours.dll`, `HG2D.DLL` and `HG2D_ours.dll` matched after masking only COFF timestamp, PE checksum and export timestamp. The only allowlisted differences were `G3D.DLL`, `G3D_ours.dll` and `g3ddiff.exe`. The separate CD and `orig` hash inventories matched. See `identity.log`, `cd-*.sha256` and `orig-*.sha256`.
- **G3D.** Both N=200 smoke runs had zero differences and matched `prior-g3d-coverage-200.txt` exactly. Both N=20000 runs under `setarch -R` had zero differences and zero directed faults with exactly equal coverage footers. The candidate footer is the later-slice reference in `~/openfs98-verify/p19g2i/g3d-coverage-20000-norandom.txt`. All 128 rows in the new 19-case `line` lane passed on each tree, alongside 44 flat, 16 facet, 19 row, 32 shaded, 53 textured, 52 shaded-textured and 51 surface vectors. See `g3d-smoke-{baseline,candidate}.log` and `g3d-{baseline,candidate}.log`.
- **HG2D and mixed PE32.** All 18 HG2D suites had zero differences on both trees at N=20000. `device_lines` recorded 4,820,000 operations and 189,998 CD divide repairs, and `device_text` recorded 2,580,000 operations per tree. The clean probe passed on CD, rebuilt retail ABI and relocated ABI-off, including the inherited seven surface cases per ABI and the line, point, text and row compositions. The four binding redirects, row-edge target and stack controls, and first-line ECX, text ESI, depth return and strip Y controls failed on their named checks as expected. See `hg2d-*.log`, `abi-off.log`, `probe-bindings.tsv`, the individual control logs and `comparison.log`.
- **Breaks.** At N=2000 both trees caught 128/129 scored cases. The sole miss was the historical `plane-facet-skip` crash. All 11 additions were caught on their named witnesses, as were the eight separate broad controls. See `manifest.log`, `breaks-{baseline,candidate}-g3d.log` and `breaks-{baseline,candidate}-line-broad.log`.
- **Software flights.** All 74 verdicts per tree per mode passed in G3D-alone and all-ours with sound-on results retained and no-sound retries and paired controls checked. In G3D-alone, ANTILLES was `NONDETERMINISTIC` on the baseline and `DIFFERS` on the candidate, with identical first-difference text at line 2253 (`stretchblt`, 1,046 distinct frames). Both no-sound retries matched identically at 1,315 frames. The 2026-12-11 Decided line accepts this as sound timing. The all-ours ANTILLES and STKITTS sound-on differences matched on no-sound retries, and JERUSA passed its paired no-sound control. See `flights-*/summary.txt`, `sound-extra-all-*/summary.txt` and `comparison.log`.
- **Direct3D and registers.** Direct3D passed 8/8 per tree at 640x480x16. Candidate NEWYORK was judged on the one-flight `d3d-candidate-retry` after the original retail reference ended early. Frame and capture comparisons passed, and scene and draw totals matched across both trees. G3D register-contract findings and per-slot call coverage were equal for PARIS, LEARLON, NEWYORK and KAUAI. See `d3d-*.log`, `regs-{baseline,candidate}.log`, `reg-hits-{baseline,candidate}.txt` and `comparison.log`.
