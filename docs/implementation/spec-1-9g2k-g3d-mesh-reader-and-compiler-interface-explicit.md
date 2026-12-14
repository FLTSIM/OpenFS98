---
title: 'Story 1.9, slice g2k: G3D''s mesh reader and 0x38 compiler interface carry their values explicitly'
type: 'refactor'
created: '2026-12-12'
status: 'done'
baseline_commit: 'b0a91140e1f2b6bab9f58c1ac85c03e8888f7382'
route: 'dispatch'
review_loop_iteration: 2
context: ['{project-root}/OpenFS98/docs/implementation/spec-1-9g2j-g3d-transform-and-point-writers-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

Pass plane, count, byte cursor and indices explicitly through the `0x90` reader and drawing wrappers. Give bytecode `0x38` an explicit program address, point table and typed successor callback shared with G3D Linkage `+0x64`. Add a typed ABI-off slot and matching MULTIP caller. Preserve retail ABI with two compatibility choices open for approval.

## Boundaries & Constraints

Implement in `~/source/OpenFS98-19g2k` at the pinned commit using sections A–C of `~/openfs98-verify/p19g2k/trace.out`. Run paired bounded N=200 after successor/ABI work and after traversal. Freeze once for the full queue.

- Decode the full opcode word and metadata at `0x206fd224 + 8*opcode`. Sign-extend the base word, offset byte and multiplier byte. For a nonzero multiplier add `(unsigned_count_word * multiplier + 1) & ~1`. For `0x15` also add four times the wrapped product of the unsigned grid words at +2/+4, each incremented. Retail `ret 4` returns EAX=successor for positive signed ECX=length, otherwise zero. EDX is the multiplier or unscaled wrapped grid product. Invalid opcode clears ECX and preserves incoming EDX. Preserve EBX/EBP/ESI/EDI.
- Use the shared calculation in the retail adapter, platform-default ABI-off `fs98_addr → fs98_addr` slot and typed internal compiler callback. Keep MULTIP’s retail typedef and call expression. Require masked retail DLL identity.
- Bit 4 of GLOBAL +0x12a4 gates `0x38`. Enabled compiles in place, clears modifier word `0x206fd6c8` and redispatches at image PC. Disabled sets the modifier to `0xffff` and advances PC by two. The compiler pass returns zero. Preserve builders, triangulation, packing and both FP implementations, including the `0xff` minimum seed, first triangle count after retry and zero-extended face dot product. G3D Linkage `+0x38` at `0x206e5d60` remains the model queue. HG2D Linkage `+0x38` remains line submission.
- Use typed facing/shade and full indices. Preserve surface advance/rollback, latch `0x206fd6cc`, modifier, draw state, ordered point reloads, close and HG2D bridges. Keep marker read-ahead, the encoded count across draws, late PC reload and G3D-9’s flat bypass. Log newly confirmed kept bugs with IDs and code markers.
- g2l receives the typed successor, explicit mesh count and PC handoff, plus inherited scalar, variable, predicate, sphere/plane/separation and nested-stream transform helpers including the `0x62` loop. g2m owns `+0x18/+0x1c`, initial destination EDI and MAIN/WINDOW program caller conversions. Keep Linkage layout, interpreter and unrelated adapters.

**Decided (2026-12-12, user):** Checkpoint 1 approved with the spec as written (2,904 words, 12 review findings applied). Codex implements in `~/source/OpenFS98-19g2k` from b0a9114; bounded checks after the successor/ABI part and after traversal, then one full queue on the cleanup-7 parallel pool.

**Decided (2026-12-12, user):** Retail `+0x64` flags: keep the existing adapter, with exact per-build gates (CD TEST/XOR flags, mask `0x8c5`; rebuilt ADD ESP,4 flags, mask `0x8d5`, from each matched stack operand). No flag-parity adapter.

**Decided (2026-12-12, user):** Unmarked first fan: keep the documented zero-seed difference, gated by bounded rebuilt zero-seed results and the fixed-stack CD characterization. No CD replication.

**Decided (2026-12-13, user):** After the first code-review fix round left findings 2–7 partly open, run a second fix round (Sonnet implementer) to build the remaining evidence before the full queue.

**Decided (2026-12-13, user):** After fix round 2, defer three gaps to deferred-work and run the full queue: (1) the relocated MULTIP `+42` walk and its controls, since a directed multipdiff walk overflowed the stack under Wine and was reverted; (2) the fixed-stack CD unmarked-fan characterization, leaving the bounded zero-seed pin `mesh-fan-unmarked` as the only fan gate; (3) direct mesh register checkpoints, meaning the late-PC alias update, the loop-edge/ESP residues at CD addresses, packer `ret 0x24` observed directly, field-by-field bridge payloads and the harness `0x18` surface compile. g3dmeshdiff covers the surface compile instead.

**Decided (2026-12-14, user):** Fix two never-run `compare_runs.py` gate bugs found by the full queue and resume run.XUPYCx at that check: the surface gate exempts the `mesh-fan-unmarked` characterization (its retail/ours checkpoint differences are the documented zero-seed difference, already pinned by the mesh lane), and the scored mesh-lane cross-fixture check skips the archived crash (`plane-facet-skip`) and focused runs that execute one selected lane.

**Decided (2026-12-14, user):** The serial `window-probe-old` negative control builds its legacy ABI-off G3D from b1da18c (before g2j's normalise rewrite) instead of the run's baseline tree, since baseline b0a9114 no longer has the old `+0x3c` caller cleanup the control expects; resume run.XUPYCx at the compare step.

**Decided (2026-12-14, user):** `compare_runs.py`'s candidate-only sound check reads each side's whole no-sound retry list (a retry run may hold several flights) and then takes the flight in question; finish run.XUPYCx with the final comparison only.

</frozen-after-approval>

## Directed checkpoints

PC denotes the address in image cell `0x206f9126`, the table address is in `0x206f912a`, and G is GLOBAL. CD checkpoints are pre-instruction unless marked post. Dispatch at `0x206e25ee` passes EAX=handler and ESI=PC. Sample returns at `0x206e25f0` before register restore and transfers before observer effects.

Require candidate/baseline parity for every register consumed before restore. Capture CD hardware, rebuilt hardware and rebuilt model separately. Record three existing or expected residue deltas independently. Each skipped record currently sends host registers through `_next_instruction` into G3D’s model, which the typed path bypasses. The rebuilt `0x38` discards the C return while CD leaves EAX=0 with path-dependent ECX/EDX. The rebuilt `0x90` omits final CD ECX=G and EDX=late old PC. Record exact discrepancies and document any approved change to a proven dead internal residue.

| Case and CD checkpoint | Required observations |
|---|---|
| `next-lengths` | `0x206e2871` after metadata load, `0x206e2897` after count adjustment, `0x206e28ae` with product before scaled add, `0x206e28b1` before length test and `0x206e28bb`/`0x206e28c3` before return. Pin EAX/ECX/EDX, ESP, nonvolatiles and defined flags. |
| `compile-gate` | Pin bit test at `0x206e2695`, compiler call at `0x206e26a5` and first rewrite at `0x206e35b4`. At `0x206e26aa` pin return and old modifier, then verify clear before redispatch. Disabled writes `0xffff` before the PC store at `0x206e26c5` and passes ECX/EDX through. Exercise bit 3 set/bit 4 clear and the reverse for both compiler and reader gates. |
| `compile-scan` | Chain `0x1e/7d/81` with operand decoys. Pin the record, EAX/ECX/EDX and ESP at `0x206e3612` before push, `0x206e3613` with pushed argument, immediately on return at `0x206e3618`, and on re-entry. Require all three successors in `4/2/4` order, taken branches at `0x206e35ec` and the actual word fetched at `0x206e35c0` post-load each time. Observe corresponding typed callback checkpoints including after caller cleanup and re-entry, and prove balanced ESP. |
| `mesh-facing` | At `0x206e26ef` pin unsigned EBP=count from PC+2, EAX and stack plane=PC+4, EDI=PC+0xe. At `0x206e26f4` pin EAX decision and ECX/EDX for zero, rejected, lit and map paths. Observe facing at `0x206e44c4`, signed `js` at `0x206e44c9` and return at `0x206e44ef`. Zero plane bypasses facing/lighting and still tests map. Cover front/back boundary, lit shade at G+0xcc8, high-byte-only word G+0xdca, independent G+0x1298 admission and map colour `0x6800` at G+0x3c0. |
| Fan call `0x206e2748` | Pin three stack indices, EAX=centre, ECX=last, EDX=raw current byte, EBP=current index, EBX=base, ESI=consumed count and EDI=stream. |
| Fan return `0x206e274d` | Pin EAX/ECX/EDX and ESP before ECX takes the current edge. Pin the taken loop edge at `0x206e2755` and the carried edge at re-entry. |
| Polygon wrappers | Pin pushes and index EAX at `0x206e2796`/`0x206e27a4`/`0x206e27b2`, opens at `0x206e2764`/`0x206e2787` consuming the modifier, and closes at `0x206e2779`/`0x206e27bb`. Latch is exactly 1 during first processing at `0x206e457e`, clears after the store at `0x206e4583`, and next uses `0x206e4571`. |
| `mesh-successor` | From `0x206e27c0`, pin ordered clear of byte `0x206f9125` then word G+0xc90 even on rejection, late PC reload at `0x206e27d8` post-load, store at `0x206e27e6` post-store, and EAX=published PC/ECX=G/EDX=old PC at `0x206e27ee`. Exercise a bounded alias or tagged bridge PC update. Draw or execute the successor. Cover odd/even counts and addresses. Reader computes `(late_PC + count + 0x10) & ~1`. The service adds `15 + round_up_even(count)`. Keep +22/+23 tests bounded by safe markers or a pre-fetch stop. Even PC/count seven gives +22/+23. |

**Length vectors.** Cover fixed length, odd product and zero length. Use isolated guarded overrides of (base, offset, multiplier). With count 4, `(-2,2,1)` gives length 2. With count 3, `(8,-2,1)` gives 12 and `(8,2,-1)` gives 6. Use `(-2,2,0)` with the count address inaccessible to prove the zero-multiplier no-read path and negative length returning zero. Restore the original metadata after each override. Invalid full word `0x0190` preserves seeded EDX. For `0x90` count `0x8002`, ECX=`0x8011`, EDX=1. For `0x15`, grid words `(0xffff,0x3fff)` give EDX=`0x40000000` with zero scaled contribution, and `(0xffff,0xffff)` wrap the product itself to zero. Use separate nonwrapping grid words (1,2) to reach an admitted `0x18` name at +42 in real MULTIP, with an invalid decoy at +18 and a terminating invalid/end record after the name.

**Compiler outcomes.** Cover adjacent `0x05` surface and facet cases that let the packer consume the preceding nop, a full `0x18` header, face, refusal and unsupported word. Packer `0x206e28d0` uses `ret 0x24` and returns end-or-zero in EAX. Builders pad from that end with `0x02` words and return status via `ret 4`. Face/facet counts below four succeed without packing. Pin pack acceptance with and without padding, refusal and short success separately. Observe status before the pass discards it at `0x206e35e8`. Check bytes, sentinels, exact redispatch and resulting draw or executed marker.

**Traversal vectors.** Rejection reads neither base nor indices, including rejected count `0x8002`. Admitted empty fan reads the base at +0xe and never opens. Admitted empty polygon reads the base, writes the modifier, opens/closes and leaves latch 1. In each mode put a marker at stream byte 0 with counts one and two. Pin reads of bytes 1 and 2, both beyond the encoded count for count one and byte 2 beyond it for count two. Use distinct mapped padding values. Base 250 and stream `81 02 03 04 85 06 07` yield triples (251,252,253), (251,253,254), (255,256,257), or two polygons. Add a high-bit unsigned second group byte. Distinguish XYZ and metadata per record, reseed overlap decoys between first/next and require actual vertices, clip rejection/re-entry and ordered draw payloads.

**Fixture bounds and layout.** Freeze case/variant/side/occurrence inventories. For directed reader/scan/catalogue fixtures cap each case at 32 index-byte loads, eight successor calls per walk, 32 interpreter dispatches and 64 bridge events. Stop before any out-of-range fetch, unapproved target or budget overflow and fail the fixture. Guard records and tables, map tagged read-ahead and check canaries. Keep raw addresses and normalize by field role, including aliased PC/table fields and ESP deltas. Replay the same pins at a second placement. Run observed `mesh:` after the random corpus with independent setup/counters. Focus requires every observer symbol. Plain DLLs retain the standard footer.

## Code map

| b0a9114 anchors | Change |
|---|---|
| `g3d.c:2512,2791,2876,7582,7687` | Reuse typed facing/shade cores, indexed first/next and surface setup. Keep facing/shade, surface, close and interpreter adapters, plus `table_first/next` for non-mesh callers at `8651,10618,12460,12781`. Indexed continuation ECX stays independent of count. |
| `g3d.c:7877`, `g3d_mesh.c:915`, `g3dmeshdiff.c:35` | Share typed internal callback across the pass, both FP builds and harness declarations. Keep CD shim callee cleanup. |
| `g3d.c:15258,15638`, `include/fs98/g3d.h`, `src/multip/multip_textures.inc:73` | Preserve the retail service adapter. Bind the typed ABI-off slot and use its shared type in the real ABI-off catalogue. Keep the `g3ddiff` direct lane on retail `ret 4`. |

## Mutation manifest

Inherit 141 scored rows per tree from g2j `run.8KPTVu/anchors-{baseline,candidate}.tsv`. Add all ten below as paired N=2000 scored runs with observed directed rows for **151 entries / 150 catches** per tree. Keep `plane-facet-skip` as sole crash miss. Use separate directed-only `0 mesh:<case>` calls for focused witness replay and cross-fixture checks. Inherited focus keeps its `0` argument. Re-anchor `length-round`. Keep eight broad line catches, three broad normalization catches and equivalent `norm-clamp-edge`. Use bit 2 for `norm-clamp`.

| Mutations | Scored witnesses |
|---|---|
| `next-signed-count`, `next-grid-product` | `0x8002` successor/terminal ECX, or grid successor/catalogue marker. |
| `mesh-compile-gate`, `mesh-compile-pc`, `mesh-skip-next` | Gate decision/bytes, missed rewritten opcode, or two-byte skip to decoy with named mesh output lost. |
| `mesh-fan-last`, `mesh-polygon-close`, `mesh-first-latch`, `mesh-map-width`, `mesh-handler-align` | Second triangle payload, inter-polygon close event, next submission, high-byte map colour/draw, or pre-fetch PC at odd PC/count two (+17 correct, +18 mutant). Stop both alignment arms before the overlapping fetch and score the PC row. Use separate executed-marker fixtures for dispatch proof. |

Audit exact equivalent substitutions in both frozen plain trees before observer injection. Exercise plain/observed selection, inherited mutants on new fixtures and new mutants on inherited fixtures. Keep inherited N=200 118-case and eight-control line matrices. Run selector snapshots, verdict preservation, anchor audit and cleanup-7 comparator. Freeze values, event positions/phases/payloads and allowed collateral rows. Derive inherited masked address tails from each loaded image’s first-end address. Catch only on exit 1, a unique positive `N differ`, complete inventory, zero directed faults and named changed rows contributing to that summary, including inherited whole-case checks. Replay raw verdicts with unrelated-only, missing-row and wrong-occurrence controls. Reject wrong focus, crashes, timeouts and guard exits. Match archived exits, verdicts and witnesses.

## Mixed PE32 probe

Test direct `+0x64` and real MULTIP catalogue with CD, rebuilt retail and relocated ABI-off pairings. Verify loaded slot RVAs. At CD `0x20852d95`/`0x20852d96` pin pushed EDI, ESP before setup, at CALL, immediately returned and fully restored, plus canaries, nonvolatiles and immediate retail volatiles/flags. Verify ABI-off plain return, caller cleanup and address result. Use convention-compatible wrong-slot and bounded old-`ret 4` controls with named failures.

Compose real HG2D software/device draws. At CD `0x206e1eaa` pin EAX=Linkage, EDI=record, EDX=x, ECX=y and EBX=depth plus stack arguments (record, x, y, depth). At `0x206e20ea` pin EAX=Linkage, EDI=G+0x1194’s record pointer plus 0x80, inherited ECX/EDX and the pushed surface. For both, pin the saved alignment word, EAX/ECX/EDX immediately at `0x206e1ead`/`0x206e20ed` and ESP after restoring alignment. After `0x206e20f0` EAX=G while ECX/EDX can retain bridge results. Pin rebuilt model equivalents. Typed ABI-off vertex result feeds model ECX. Typed close returns void and the wrapper sets model EAX=G. Compare tagged first/next and close/reopen sequences through subsequent inputs. Keep g2j WINDOW direct and actual `aim → look_vector` stack/result probes, exact `+0x3c` flag allowance, HG2D remap/indexed draw, writer-edge and close controls. Preserve software → device → software, independent `+0x3c/+0x44` reuse and sentinel-backed `+0x40`-only refresh with both wrong-cache-gate controls.

## Acceptance

- Under `setarch -R` both N=200 gates match g2j `prior-g3d-coverage-200.txt`, including 979 repairs. Exercise available focus, ABI controls and plain harness. At N=20000 match coverage exactly within each x87 and mesh-C pair, with zero differences and directed faults. Each pair uses byte-identical harness and reference DLLs. Publish candidate footers. Preserve 44 flat, 16 facet, 19 row, 32 shaded, 53 textured, 52 shaded-textured, 51 surface, 19 line and 12 observed transform cases. Archive PE sizes, SizeOfImage and image ranges plus harness, arena, program, context and heap bases. Image ranges affect PRNG redraws. For drift save rejected draws for the first divergent scenario and require controlled-placement replay to restore the same scenario stream and coverage.
- Three-way `g3dmeshdiff` runs 100,000 polygons at 24/53/64 bits. Share patched `4/6/8` test lengths between a CD stdcall shim and separately typed C callback. For both CD lanes, bind the relocated import slot at CD VA `0x20712070` to `_CIacos` from `MSVCRT_cd.dll`. Keep the C implementations’ existing acos arithmetic. Live CD keeps its real `4/2/4` decoder intact. Compare live CD, integrated x87 and integrated software float bytes and ensuing dispatch. In both proofs compare each side’s full returned control word with its seed. Use software precision 64 for `0x037f` corpus and 24 for live device `0x007f`. Portable N=2000 baseline needs clean exit 0 and exactly one zero-difference summary. Keep both arithmetic kills.
- Gate N=20000 `multipdiff` CD-backed texture catalogue/file fixture on zero differences and inherited faults. It uses CD `+0x64` for both walks. Require the real rebuilt/ABI-off pair separately through the mixed probe.
- Extend identity inventory for `MULTIP.DLL`, independently linked `MULTIP_test.dll` and its `MULTIP_ours.dll` copy. Compare `MULTIP_ours.dll` to its linked `MULTIP_test.dll` and the retail fixture copy to CD `multip.dll`. Across trees compare each build at its corresponding output path, including inherited MAIN/HG2D/WINDOW artifacts. Mask exactly COFF TimeDateStamp, PE CheckSum and export-directory TimeDateStamp. Hash CD inputs separately. Keep plain, observed, identity and flight artifacts separate. Run read-only lints/hashes and reconcile approved spec copies before freezing.
- Keep all 18 g2j HG2D N=20000 gates including polygons 1,576,250, fills 7,720,000, matrix_vertices 1,256,250, matrix_fills 4,600,000, device_projected 4,820,000, device_commit 1,920,000 and device_scene 6,880,000. Add device_batch 480,000. Each side independently requires `after == (seeded_control & ~0x0300)`, preserving other bits. Require zero differences and inherited fault/repair pins, including drawing 4,200,000 with 140,000 matching faults, device points 3,860,000, lines 4,820,000 with 189,998 CD repairs and text 2,580,000. Per tree require colours exit 0 with unique `263680 exhaustive/boundary operations, 0 differ` and WINDOW exit 0 with `20000 scenarios, 0 differ`.
- Adapt cleanup-7 `queue-template.sh` for real frozen baseline/candidate staging and new pins. Manifest each job’s frozen tree and compiled source, observer DLL, harness, reference DLLs and restore bytes by hash. Lease corpora, probes and scored/fixture matrices with `g3d_breaks.py --jobs` where applicable. Request `nproc` subject to shared RAM/disk cap. Set `G3D_BREAK_PRIVATE=1` even at width one and keep private matrix runs under `setarch -R`. Keep isolated mesh-C and disjoint CD-CRT compiler chunks. Give `--portable` its own lease without `--jobs`. Keep seed, cleanup and quarantine rules, mutation deadline 12 min plus 15 s grace and 900 s backstop, corpus 35 min plus 30 s grace. Require adapted selector/comparator width-one/wide parity on selections, verdicts, summaries, directed footers and coverage. Save raw argv, stdout, stderr and status for replay.
- Require the exclusive private-phase gate, empty registry and `~/openfs98-verify/wine.lock` together for serial flights, frames, Direct3D, sound and registers. Require 74 software verdicts per tree per mode, eight Direct3D flights per tree at 640×480×16, early-ended retail one-flight retry derived from saved verdicts before comparison, and register findings/slot parity. Preserve sound-on verdicts and paired no-sound controls for LSVOBST in G3D-alone and EFIS7, TOKYOC and fs6N in all-ours. Archive raw verdicts, requested/capped/observed width, overlap, peak RAM/scratch and phase/total times in `~/openfs98-verify/p19g2k`. Compare with g2j’s 11:03:23 overall. Cleanup-7’s private proofs took 12,153 s at width one and 3,741 s at width 12. Report contention and any miss of the 3–4 h target without failing functional acceptance. Record proof in module/baseline docs, open differences and deferred work.

## Open Questions

1. **Retail `+0x64` flags.** Retained behavior gates final binaries on exact CD positive-path TEST ECX,ECX or zero-path XOR EAX,EAX flags (mask `0x8c5`) and exact rebuilt ADD ESP,4 flags (mask `0x8d5`) computed from each matched stack operand. The CD compiler re-tests EAX at `0x206e35ea` and MULTIP re-tests EDI at `0x20852d9b`. A separately approved parity adapter would gate immediate rebuilt flags on CD’s defined mask for both paths plus unchanged consumer, register and stack results.
2. **Unmarked first fan.** The documented default seeds centre and last to zero and excludes this input from the random corpus. Gate retention with bounded rebuilt zero-seed results and a fixed-stack CD characterization seeding both the centre slot and incoming last-edge ECX. Bound both indices before drawing. Separately approved replication would gate on matching the CD characterization across distinct seed pairs, including triangle inputs and draw results.

## Review Triage Log

**2026-12-12 · `spec-review.out`.** Applied all 12 findings after checking b0a9114, CD disassembly and archived evidence. No findings rejected.

- 1–4 record compiler and reader residue deltas, pin the skip loop and stack, cover empty/rejected/read-ahead cases, and trace facing, vertex and close returns through the next call.
- 5–8 add signed metadata and grid-wrap vectors, leave both ABI choices open with gates, name retained callers and MULTIP artifacts, and pin packer/builder results separately from the live decoder and FP proofs.
- 9–12 freeze selector modes, witness bounds and replay controls, account for PRNG redraws and pointer placement, require private-job manifests and the serial gate, and pin each HG2D batch control word independently. The odd-PC mutant uses a pre-fetch PC witness.

**2026-12-12 · code review `~/openfs98-verify/p19g2k/review.out` (Codex, verdict fix).** Production C confirmed against the CD (successor arithmetic, `ret 4`, compiler gate, traversal, ABI-off slot/MULTIP signatures; identity of MAIN/HG2D/WINDOW/MULTIP). All nine findings are harness or queue defects; routed as patch to one fix round.
- 1 high: private-phase `difftests` needs `window-baseline.status`, which only the serial phase writes. Real (queue.sh:245, compare_runs.py:358).
- 2 high: the directed fixtures fall short of the spec: the odd-PC pre-fetch witness, compiler byte/PC pins, scan/builder/residue/bridge checkpoints, count-one and rejected wide-count reads, budgets, second placement. Real; listed open in implementer.md.
- 3 high: the mesh witness classifier accepts a duplicated row in place of a missing occurrence (reproduced by the reviewer on both trees); unknown `mesh:` focus exits clean. Real.
- 4 high: template `run` mode skips the archived exit/witness checks; the broad lane lacks the normalization catches and equivalent; no cross-fixture or width parity. Real.
- 5 medium: the candidate's `length-round` drops `+1`, so the two trees' mutants differ on opposite parities; the audit omits the re-anchored length edits. Real.
- 6 high: the probe launcher doesn't assert RVAs, exits or the exact inventory; there is no dynamic MULTIP `+42` walk; the zero-seed/fixed-stack fan characterizations are not gated. Real.
- 7 high: `g3d-a`/`g3d-b` stage the same DLL; the live mesh harness uses the CD decoder for the C lanes without dispatch; the portable kills are missing. Real.
- 8 medium: the MULTIP gate greps for one line and ignores exit, duplicates and the fault pin. Real.
- 9 medium: `P19G2K_SERIAL=1` bypasses the gate; the `ps` filter; live script overlay; no input hashes; no end-to-end timing. Real.

**2026-12-13 to 2026-12-14 · fix rounds and full queue.** The first
round split the private and WINDOW verdicts, tightened the witness
inventory and probe assertions, corrected the length-round edit, and
staged a distinct software mesh-C corpus. The second round added byte
and PC pins, read-ahead and second-placement fixtures, the zero-seed
fan pin, the normalization and width-parity runs, the integrated
successor comparison, and the isolated portable controls. The full
queue passed with the user-approved deferrals recorded in
[deferred work](deferred-work.md#story-19g2k-deferred-by-user-decision-2026-12-13).
See the two Fix round sections and Full-queue attempts in
`~/openfs98-verify/p19g2k/implementer.md` and the original findings in
`~/openfs98-verify/p19g2k/review.out`.

## Spec Change Log

| Date | Change |
| --- | --- |
| 2026-12-13 | Recorded the decision to run the second review fix round and the deferrals approved after it. |
| 2026-12-14 | Resumed the full run after extending the mesh differential deadline to six hours and applying the approved gate fixes. Pinned the legacy WINDOW control's G3D to `b1da18c` and corrected the final no-sound retry lookup. The frozen helper hashes were re-recorded as listed in `run.XUPYCx/helpers.rehash-note`. |
| 2026-12-14 | Closed the story after the full acceptance queue passed. |

## Verification

The full queue passed on 2026-12-14 in
`~/openfs98-verify/p19g2k/run.XUPYCx`. `queue.done` records
`All acceptance gates passed`. Evidence filenames below are relative
to that run directory.

- **Identity.** Same-root builds compared 1,234 artifacts with zero unexpected differences, including the MAIN, HG2D, WINDOW and MULTIP outputs and fixture copies. The six allowlisted differences were `G3D.DLL`, `difftest/G3D_ours.dll`, `difftest/g3d_mesh_hw.o`, `difftest/g3d_mesh_soft.o`, `difftest/g3ddiff.exe` and `difftest/g3dmeshdiff.exe`. See `identity.log` and `cd-*.sha256`.
- **G3D and HG2D.** Paired N=200 G3D smoke matched the archived coverage with 979 divide repairs. The x87 and 64-bit software mesh-C G3D corpora passed at N=20000 on both trees. The observed lane reports 10 mesh cases and 12 `next-lengths` vectors, all with zero differences and directed faults. The `mesh-fan-unmarked` characterization pins the zero-seed case. All 19 HG2D suites passed at N=20000 on both trees, including 480,000 device-batch operations per tree. The separate colours runs passed 263,680 exhaustive and boundary operations per tree. See `g3d-smoke-*.log`, `private-{baseline,candidate}/corpora/g3d-{a,b}.log`, `hg2d-*.log` and `comparison.log`.
- **MULTIP and mesh compiler.** The CD-backed MULTIP texture fixture matched 20,000 scenarios and 34,958 pointer faults per tree. Both trees matched the 100,000-polygon patched-length comparison at 24-, 53- and 64-bit precision with zero differences in x87 C and software C. The expanded candidate harness passed the live-decoder and integrated-successor lanes with zero differences. Its integrated lane walks successor offsets through the resulting bytecode. The successor-plus2 control reported 62 differences in x87 C and 62 in software C. See `multip-*.log` and `g3dmeshdiff-*.log`.
- **Private workers and breaks.** The paired private phases had identical `compare.tsv` files across 307 rows. The reduced width-one and width-12 runs matched across 15 rows. Each tree caught 150 of 151 scored breaks. The sole miss was the historical `plane-facet-skip` crash. All 118 inherited and all eight broad line runs completed. Normalization caught three of four breaks, with `norm-clamp-edge` proven equivalent. Each portable run had a clean N=2000 baseline and caught both arithmetic breaks. See `manifest.log`, `queue.log`, `comparison.log`, `portable-*.out` and the `compare.tsv` files in `private-{baseline,candidate}` and `parity-{1,12}`.
- **WINDOW and mixed PE32.** WINDOW matched all 20,000 scenarios per tree. Mixed PE32 and the surface composition passed, with seven surface cases per ABI and the named surface, close and writer controls caught. The `window-probe-old` negative control caught the old ABI-off caller cleanup with its G3D pinned to `b1da18c`. The `+0x64` probe matched 624 vectors across CD, retail ABI and ABI-off with the approved per-build flag gates. Its old-ret4 control failed the stack check on all 624. See `window-*.log`, `abi-off*.log`, `writers-probe*.log`, `next-*.log` and `queue.log`.
- **Software flights.** Both 74-flight modes passed on each tree with the original sound-on verdicts retained. The paired no-sound controls matched for CATALINA in G3D-alone and FS98 and LSVCANY in all-ours. The 1.9g2d prior record covers the candidate-only all-ours ANTILLES sound-on difference, and its paired no-sound retries matched. See `flights-*/summary.txt`, `sound-extra-*/summary.txt` and `comparison.log`.
- **Direct3D and registers.** Both trees passed all eight Direct3D flights at 640×480×16 with empty retry lists. The register-contract reports and per-slot hit files matched. See `d3d-*.log`, `d3d-*-retry.list`, `regs-*.log`, `reg-hits-*.txt` and `comparison.log`.
- **Timing.** Measured phases totaled about 9:12 against g2j's 11:03:23. Preparation through private width parity took 3:59:38, the mesh differential through private comparison took 3:32:05, and serial verification took 1:38:24. The run took 14:23:00 wall-clock including three stopped attempts and idle gaps. See `queue.log` and `helpers.rehash-note`.
