---
title: 'Story 1.9, slice g2j: G3D''s transform core and point writers carry their values explicitly'
type: 'refactor'
created: '2026-12-10'
status: 'done'
baseline_commit: 'abe6653cfa68e34af85786ec122831029c95e5fc'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/docs/implementation/spec-1-9g2i-g3d-lines-points-rows-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

Pass operands, XYZ, destinations, successors, shifts, outcodes, indices and counts explicitly through G3D's transform core and four point writers. Preserve retail-ABI behavior, ordered image effects, model register and flag contracts, and the interpreter, thunks and import bridge.

## Boundaries & Constraints

Implement in `~/source/OpenFS98-19g2j` from the g2i landing. Part 1 covers transforms, drawing handoffs and G3D Linkage `+0x3c`. Part 2 covers `0x0e/11/1a/29`. Run paired bounded `N=200` after each part, then one full queue for the landing. Use trace §§A–C in `~/openfs98-verify/p19g2j/trace.out`.

- Reuse `flat_vertex`. Return XYZ, shift and shift-write indication from normalization, and committed XYZ and cursor from decoders taking explicit operands and destination. Preserve ordered reloads, including first row XYZ after both decodes. Preserve `flat_stream_point`, `line_end`, `line_pair`, point tail, row results, g2h indexed first/next and `0x27` terminal ECX. Surface start computes A's code and saves XYZ. Surface next skips the code.
- Retain `point_from_words` for `sphere_in_view`, `table_point`, `op_grid` and `tile_grid`, with AX/BX/DX/EDI, ordered scratch/XYZ stores and the word-transform residues below. Keep `vertex_a_only` for shaded `0x0a/0x0b` with EBX operand, A destination, stream PC and transform residues. `table_point` takes AX/BX/CX and unsigned DI, copies CX to DX, transforms at table+DI×16 and stores current shift through AL at +0xd. `table_outcode` takes EDI, clears AH, preserves upper EAX and returns AL, biased X/Y in EBX/ECX, biased −Z in EDX and biased Z−1 in EBP. Retain procedural AL reductions and direct `fast_test`/`st_fast_test` users of `fast_outcode`.
- g2k gets the 16-byte point record, table base/getter and indexed flat interface for mesh traversal, `0x38` and `+0x64` successor work. g2l gets explicit XYZ, word operands, successors, shifts and outcodes for variables, sphere/plane/separation and scalar/stream control. Change only the outcode handoff inside `0x62`, preserving its wrapped word index and AND/OR branch loop.
- Use local wrapped arithmetic, explicit borrow and masked x86 shift counts. Keep G3D-6/7/8/9/10, HG2D dither, fallback and stack scratch, and host divide repair. Preserve zero-count underflow. The G3D-4 opcode self-write remains independent of Linkage `+0x3c`. Retain the existing omissions for unreachable helpers.

**Decided (2026-12-10, user):** Checkpoint 1 approved with the spec as written (about 2,500 words). Codex implements in `~/source/OpenFS98-19g2j` once 1.9g2i is integrated (baseline_commit is filled in then), in two parts, then one full queue. The `+0x3c` EFLAGS Open Question is decided after measurement: the implementer samples CD, g2i and candidate flags and looks for a consumer, and the numbers come back to the user before either option is chosen.

**Decided (2026-12-11, user):** G3D `+0x3c` EFLAGS: keep g2i's behaviour, with an exact allowance for the measured CD flag difference. The evidence is Codex's matched-operand measurement (`~/openfs98-verify/p19g2j/part1.kGTNkb/flags-mapped/`), where g2i and the candidate are identical, and the no-consumer finding: the only shipped caller, WINDOW `0x209061bd`, executes `add (%esp),%esp` immediately after the call, which overwrites the flags. No CD-parity adapter.

**Decided (2026-12-11, user):** The bounded N=200 smoke runs under `setarch -R` on both trees, with the same exact archived-footer check. Plain runs showed an ASLR-dependent `divides repaired` count (979 vs 980, once in about 16 runs), as at N=20000.

</frozen-after-approval>

## Directed checkpoints

Freeze cases and variants. Shortened CD VA suffixes share the preceding prefix. Compare registers at live boundaries, ordered image/GLOBAL stores, submissions or rejection, PC, executed markers and guards.

| Case | Required observations |
|---|---|
| `stream-decode` | At `0x206e121e` EBX is operand, EDI destination. Read X at +1, SHR flag `0x206f9156`, then read inline Y/Z at +3/+5 or image Y at `0x206f9157` and Z at +3. Force an odd flag with distinct inline/image Y. Pin successor in EBX and PC at `0x206e123f/125b` before XYZ enters `0x206e127b` in EBP/EDI/EDX. Preserve ESI. Include surface start/next, chained lines and both shaded wrappers. `0x206e1263` advances ESI six before the eye-relative transform and leaves PC to the caller. Separately `decode_word_point` uses `0x206e1411` and advances ESI six afterward for `0x37`, `0x91` and each row endpoint. |
| `relative-overflow`, `norm-boundaries` | With `0x0100` at `0x206f9159`, pin the relative word gate at `0x206e1283/12cd` and prove the unconditional byte read at `0x206e142a`. Either width gives masked count zero. Also test a nonzero low byte. Subtract GLOBAL eye at +0xcdc/+0xce0/+0xce4. Hit each first-overflow axis at `0x206e12dc/12f3/130d`, both borrow polarities and odd later operands. Pin shift 0xfd, normalization bypass and Z/Y/X upper-word stores at `0x206e12ab/12b5/12bf`. Normalization ORs `v ^ sign(v)` magnitudes. Zero OR (including 0/−1 mixtures) retains shift and ECX=original Z. Top bits 0–3 shift left 25, 4–27 by 28−bit, 28 publishes 0, 29/30 shift right 1/2 and publish 0xff/0xfe. Bit 31 is unreachable. Pin ordered shift/XYZ effects, EAX=X magnitude, EBX=OR, ECX=left count or high-bit index and preserved ESI at `0x206e13dc/13e4/13f2/1403`. Include bits 2/3/4/27/28 and INT_MIN. |
| `rotate16-order`, `rotate32-order` | Use distinct signed GLOBAL coefficients `(ce8,cee,cf4)`, `(cea,cf0,cf6)`, `(cec,cf2,cf8)`, and separate output aliases to later-row scratch and coefficients. At `0x206e1069` double each signed word-product sum modulo 32 bits, store low/high words separately, then SAR stored Z by GLOBAL +0xd42. At `0x206e114f` pin EBP=zero-extended upper word of normalized or overflow-recovered X, restored ESI, EDI=destination, AX/DX=doubled pre-SAR Z, BX=low first-two Z sum and CX=depth-shift word. Pin full upper halves, including EAX's from eye Z loaded at `0x206e12fc` then halved on X/Y overflow. At `0x206e1412/146b/1470/1476` pin shift 1 and independently halved differences with overflow recovery. Sum signed 16×32 products, SHRD 15, store X/Y/shifted Z at `0x206e14b5/14ee/1531`. At `0x206e1535` pin ESI/EDI preserved, EBP=half X, EAX=depth, EBX/ECX=first-two Z sum with CX replaced by depth-shift word, EDX=full Z sum high. Test shifts 0/31/32/33 and a draw or reject. |
| `four-plane-code`, `table-code` | Signed strict comparisons against Z and wrapped −Z give bits 3/2/1/0 for X-low/X-high/Y-low/Y-high. Test equality, adjacent values and nonpositive Z. At `0x206e1186/11c2` pin byte stores, AL, EBX/ECX/EDX=XYZ and ESI=−Z, preserving other bits/registers. Exercise both reclips and common-bit line decision at `0x206e3b72`. For `0x62` use distinct point codes and a wrapping word index (e.g. 0x1001). Pin AND/OR at `0x207087f0/f1` and execute both successors. At `0x206e18b6` pin five-bit code and procedural reduction. Append the carry from biasing wrapped Z−1, then unsigned X<lower, X>upper, Y<lower, Y>upper using biased X/Y, −Z and Z−1. With X=Y=0 require Z=0 → 0x15 and Z=INT_MIN → 0. For positive Z with Y inside require X=Z−1/Z → 0/4. |
| `define-signed`, `colour-overlap` | `0x0e` transforms to signed index×16. After XYZ read current A code from `0x206f911c` and store at +0xc, then read shift and store at +0xd. Keep +0xe/+0xf. Add 10 to image PC `0x206f9126` at `0x206e3a44`. ESI=opcode+10, EDI=record, AL=shift over depth's upper bits. For unsigned `0x11` pin remap at `0x206e3bb0`, full scratch load/store, transform to A, then add 12 to image PC at `0x206e3bdb` before reloading table base. Pin interleaved XYZ at `0x206e3bf0–3c04`, late A code and shift, and word reload from `0x206f90f0` at `0x206e3c17`. Exit EBX=record, EDI=A, ESI=opcode+12, EAX=copied Z upper half over reloaded colour. Separately target A+4, `0x206f90e8` (Z overwrites colour) and a metadata alias changing the late shift. Seed distinct stale/computed codes, decoys and scratch high word. Execute markers and read through a signed surface index for `0x0e` and a rebased table for `0x11`'s high-bit index. |
| `ground-stride`, `shaded-stride` | Seed distinct records, normals, ambient and metadata. `onto_ground` takes/returns AX/BX/DX, preserves EDI, passes through off-map and otherwise projects with divide repair. Independently vary map (GLOBAL +0xdca), sun (`0x206f91bd`) and shadow scale (`0x206fd8dd`) word selectors, holding the others fixed. Pin returns at `0x206e3e77/6e3f`. Unsigned start/count, output stride 16. `0x1a` steps six and writes only +0xd at `0x206e3e81`. `0x29` clears shift before projection, then transforms and reads normal at cursor+6 after XYZ stores. Alias XYZ onto the normal to prove the reload. Pin light AX at `0x206e6caa`, BX=wrapped 0x7fff−ambient and full EAX/EDX with AX/DX from signed multiply, doubling and ambient added to DX. Write only +0xe at `0x206e6e68` and step twelve. Terminal ECX=0, AL=shift for `0x1a`, AX/DX=shade residues for `0x29`. Publish final ESI to PC at `0x206e3e8e/6e76`. |

Sample and single-step CD LOOP at `0x206e3e8c` and both DEC/JNE instructions at `0x206e6e73/74`. Sample the compiled rebuilt transfers before observer code and map live values to the same contract. Pin restored ECX, decremented ECX, ESI/EDI, actual destination (`0x206e3e65/3e8e`, `0x206e6e26/6e76` or rebuilt equivalents) and ESP delta zero from iteration entry. Count two takes then exits, count one exits. Count zero takes with `0xffffffff` (`0x0000ffff` for the word-count mutant) and unpublished PC. Bound both transfers before next fetch, then unwind. Require named wrong-target and stack-leak failures per writer via captured-context perturbations.

For eye overflow, apply SAR 2 after CMC/RCR on the overflowing axis, SAR 3 on already-subtracted axes, and SAR 2 after subtracting separately halved later inputs. Seed original X magnitude separately from normalized X and observe depth readback.

For `0x06/07`, pin early opcode+1 at `0x206e37f0/388c` and admitted opcode+8/+6. Independently vary map high byte, colour upper bits and cache byte 0/1/2. On rejected `0x07` bound the +1 fetch and require no decode. Keep the cache bit checks. For `0x28` test sizes 0, 1 and >1, both ESI decoder calls at `0x206f5014/502d`, ESI restore at `0x206f5065` for >1, and saved-PC restore then +10 at `0x206f5141/5147` for all three.

Seed writer entries `0x206e3a0b/3b81/3e4b/6e0b` independently. Map decoys and alternate markers, guard fixture memory and keep metadata sentinels through setup.

## Code map

Source anchors use g2i.

| Anchor | Change |
|---|---|
| [g3d.c:309](../../src/g3d/g3d.c#L309), [g3d.c:392](../../src/g3d/g3d.c#L392), [g3d.c:460](../../src/g3d/g3d.c#L460), [g3d.c:523](../../src/g3d/g3d.c#L523), [g3d.c:607](../../src/g3d/g3d.c#L607) | Explicit rotation, decode, normalization and four-bit code values. Retain store order and mirror live residues at adapters. |
| [g3d.c:1588](../../src/g3d/g3d.c#L1588) | Reuse decoded vertices through surface, line, point/text, row and light handoffs. Retain saved B, indexed reloads and existing cache-byte/bit and raw-word gates. |
| [g3d.c:2058](../../src/g3d/g3d.c#L2058), [g3d.c:2585](../../src/g3d/g3d.c#L2585), [g3d.c:5578](../../src/g3d/g3d.c#L5578), [g3d.c:8415](../../src/g3d/g3d.c#L8415) | Pass explicit XYZ to the four-bit outcode wrappers from reclip, indexed line and reject paths. Retain the procedural writer and five-bit adapters. |
| [g3d.c:2476](../../src/g3d/g3d.c#L2476), [g3d.c:2639](../../src/g3d/g3d.c#L2639), [g3d.c:7447](../../src/g3d/g3d.c#L7447), [g3d.c:7478](../../src/g3d/g3d.c#L7478) | Local writer indices/cursors/counts, narrow ground adapter and direct `shade_core(normal)`. Retain other shade callers and `shadow_object_46`'s ground call at [g3d.c:8375](../../src/g3d/g3d.c#L8375) with its AX/BX/DX, EDI and image selector contract. |
| [g3d.c:15170](../../src/g3d/g3d.c#L15170), [g3d.c:15608](../../src/g3d/g3d.c#L15608), [window.c:3236](../../src/window/window.c#L3236) | Keep retail service binding. Declare ABI-off `void FS98_STDCALL(fs98_addr)` type in `include/fs98/g3d.h`, bind plain C in-place entry and adapt ABI-off WINDOW `G3D_NORMAL` and `look_vector`. |

## Mutation manifest

At frozen `N=2000` inherit the 129 rows in g2i `run.qbys4F/anchors-{baseline,candidate}.tsv` and add exactly these twelve per tree for **141 entries / 140 catches**. `plane-facet-skip` is the sole scored crash miss. Re-anchor broad `norm-clamp`, `norm-shift`, `norm-zero` and equivalent `norm-clamp-edge`. Use bit 2 for `norm-clamp`. Bit 3 shifts 25 in both clamp-edge arms. Keep separate broad `line-tries`, `line-cached`, `continue-gate`, `continue-restore`, `index-swap`, `index-trivial`, `start-slot` and `point-map` plus probe controls outside the score.

| Additions | Named witnesses |
|---|---|
| `norm-absolute`, `relative-overflow-borrow` | `norm-boundaries` zero magnitude retains shift, `relative-overflow` half-word and draw/reject change. |
| `rotate16-drop-carry`, `rotate32-round`, `rotate32-hoist-row` | Respective rotate cases pin carry, discarded bits or overlap-driven later row, plus submitted XYZ. |
| `outcode-inclusive`, `table-code-depth` | `four-plane-code` equality changes byte and line admission, `table-code` Z versus Z−1 changes reduction. |
| `define-zext`, `define-fresh-code`, `colour-snapshot-xyz` | `define-signed` changes selected record or stale metadata, `colour-overlap` changes copied coordinate. Pin indexed output. |
| `ground-count-word`, `shaded-wrong-stride` | `ground-stride` zero edge width, `shaded-stride` second normal, shade and final marker. |

Freeze case/variant/side inventories, allowed collateral rows, checkpoint field/occurrence/values and event position/phase/payload across runner, comparator and anchor audit. Audit each unconditional edit before observer injection, including anchors, substitution counts and plain/observed lane selection on both trees. Derive the inherited masked-row address tail from each loaded image's first-end address before normalization. Use relative offsets or tagged roles. Rerun inherited mutants. Require exit 1, positive `N differ`, zero directed faults and each named field or event witness contributing to that difference, including inherited whole-case DIFF checks. Reject crashes, timeouts, guard failures and unrelated differences. Reconcile lane summaries with rows.

## Mixed PE32 probe

Exercise direct `+0x3c` and actual WINDOW `aim → look_vector` on CD (`0x20905ec8 → 0x209060fa`), rebuilt retail and relocated ABI-off. Verify each loaded slot against its own symbol RVA, canaries, in-place XYZ and shift. Pin ESP before setup, at the argument before CALL, immediately on return, and fully restored, separately per build. CD pushes `0x20909350` at `0x209061b1`, calls at `0x209061bd`, returns via `ret 4` to the saved adjustment, and adds it at `0x209061c0`. Retain rebuilt retail service binding and compiled cleanup contract. Check CD XYZ stores at `0x206e154f/1551/1554`. Capture immediate retail EAX/ECX/EDX and preserved EBX/ESI/EDI/EBP. Compare both UTIL hypot argument pairs and downstream heading/pitch across builds. CD forwards normalized Z in EDX into the first hypot at `0x209061fa`. Require ABI-off plain `ret`, caller cleanup and void argument/effects. Bound the old ABI-off `ret 4` pairing as a negative control. Require a named convention-compatible redirect failure.

Compose real HG2D `+0x88` → `0x11` → indexed draw. At CD `0x2073263b` pin low colour word, output pointer `0x206fd6c4`, word-only write, preserved ECX/EDX and nonvolatiles, and EAX=Linkage high half plus remapped AX. After `ret 8`, ESP points to the saved alignment adjustment at `0x206e3bb6`, then returns to the saved index before `pop bx`. For rebuilt retail pin zero-extended colour slot, immediate hardware EAX/ECX/EDX, corresponding post-bridge model values and restored bridge frame. HG2D binds the EDX-preserving wrapper in retail and the stdcall body in ABI-off. Check each existing contract with its own volatile expectations. Retain software → device → software, independent HG2D +0x3c/+0x44 reuse and +0x40-only refresh with sentinel, and `flat-cache-gate`/`flat-cache-gate-3c`.

## Acceptance

- Adapt the queue, observers, comparators, audit, probe, identity and symbol scripts from `~/openfs98-verify/p19g2i`, plus `tools/difftest/g3ddiff.c` and `tools/g3d_breaks.py`. Store evidence in `~/openfs98-verify/p19g2j`. Keep hashes, lints, separate observed, identity and flight builds, two build jobs, `nice -n 19` and the shared Wine lock. Budget six hours, 9 GB of evidence and 13 GiB free.
- “The N=20000 g3ddiff corpus runs under `setarch -R`, its coverage footer must be equal between baseline and candidate exactly, and the candidate footer becomes the reference for later slices. The exact N=200 archive match and all directed-lane totals stay.” Use one byte-identical harness against both frozen DLLs after the last edit. Match `prior-g3d-coverage-200.txt` at each paired bounded gate.
- Record PE sizes/SizeOfImage and DLL, harness, arena, program, context and heap bases. Preserve inherited setup. Place new directed setup after the corpus and isolate its state and counters from the coverage footer. On drift, replay the first divergent seed under controlled placement before attributing it to the transform.
- At identical absolute build roots require paired retail identity for `MAIN.DLL`, `HG2D.DLL`, `WINDOW.DLL` and their differential `_ours` artifacts. Byte-check MAIN and WINDOW copies against their rebuilt DLLs. Compare independently linked HG2D harness DLLs between trees. Mask exactly COFF TimeDateStamp, PE CheckSum and export-directory TimeDateStamp. Hash CD inputs separately.
- Retain exact inherited directed inventories (44 flat, 16 facet, 19 row, 32 shaded, 53 textured, 52 shaded-textured, 51 surface and 19 line), zero differences and zero directed faults. Keep all 18 g2i HG2D suite gates at N=20000, including drawing 4,200,000 with 140,000 matching faults, device points 3,860,000, device lines 4,820,000 with 189,998 CD repairs, device text 2,580,000 and device scene 6,880,000. Per tree run `SUITE=colours tools/ofs hg2ddiff-run` separately, exit zero with unique `263680 exhaustive/boundary operations, 0 differ` footer. Run `N=20000 tools/ofs windowdiff-run` per tree, exit zero with `20000 scenarios, 0 differ`.
- Require scored breaks, mixed probes, 74 software verdicts per tree per mode, paired sound controls, eight Direct3D flights per tree at 640×480×16 and G3D register-contract parity. Record landed proof in module docs, tools baselines, open differences and deferred work.

## Open Questions

Raw retail `+0x3c` EFLAGS parity remains open. Sample immediately on return for CD, g2i and candidate. CD arithmetic masks are `0x8c5` for zero OR (`0x206e13b7`) and one-bit final Z shifts (bits 27/29), `0x040` for bit-28 BSR (`0x206e13bd`, ZF only), and `0x0c5` for longer shifts. Sample final Z shift flags from `0x206e13d4/13e9/13f9`. The rebuilt `SERVICE` returns `addl $4,%esp` flags (mask `0x8d5`). Record stack operands and gate candidate against g2i with matched operands. Record CD discrepancies and consumer evidence or an explicit finding of no consumer. Options remain preserving g2i with an exact allowance or separately authorizing a CD-parity adapter and revising affected gates.

## Review Triage Log

**Code review and fix round (2026-12-11).** The seven findings are in
`~/openfs98-verify/p19g2j/review.out`. The fixes and bounded proof are in
the Fix round section of `implementer.md` and in `bounded.iSX54W`,
`run.6nvXE5`, `short-breaks4.log` and `short-probes2.log` under that
directory.

1. Gated the transform lane on `_g3dtoc`. The paired plain DLL smoke runs retained their normal corpus footers.
2. Pinned line admission and submitted XYZ, overflow draw or reject, second-normal effects and modeled writer-edge values. Added ordered writer events and the `0x28` light case. Restored the retail ESI and EDI setup in `op_light_point` before both decoder calls.
3. Tagged guard-fixture addresses in record, decoy and checkpoint fields, including the overlapping PC in `colour-overlap`.
4. Wired the one-flight Direct3D retry for early-ended retail references. The full run completed both batches on the first attempt.
5. Gated the exact `+0x3c` flag allowance with eight immediate-return samples per ABI.
6. Reconciled the two approved spec copies with the EFLAGS and `setarch -R` smoke decisions.
7. Ran the break-verdict preservation check against `abe6653` in preflight and audited the transform edits on plain source before observer injection.

## Spec Change Log

| Date | Change |
|---|---|
| 2026-12-11 | Applied the Decided lines retaining g2i's `+0x3c` arithmetic flags with the exact measured CD allowance and running the paired N=200 archived-footer gate under `setarch -R`. |
| 2026-12-12 | Closed the story after the full acceptance queue passed. |

## Verification

The full queue passed on 2026-12-12 in `~/openfs98-verify/p19g2j/run.8KPTVu`.
`queue.done` records `All acceptance gates passed`, and
`~/openfs98-verify/p19g2j/queue-run.log` records queue exit 0. The filenames
below are relative to the run unless specified.

- **Identity.** Same-root builds compared 1,231 artifacts with zero unexpected differences. The allowlisted differences were `G3D.DLL`, `difftest/G3D_ours.dll` and `difftest/g3ddiff.exe`. The paired CD and `orig` hash inventories matched. See `identity.log`, `cd-*.sha256` and `orig-*.sha256`.
- **G3D.** Both N=200 runs under `setarch -R` matched `prior-g3d-coverage-200.txt` exactly, including 979 divide repairs. Both N=20000 runs under `setarch -R` had zero differences and zero directed faults with exactly equal coverage footers. The candidate footer is saved as `~/openfs98-verify/p19g2j/g3d-coverage-20000-norandom.txt`. The 12 transform cases passed alongside 44 flat, 16 facet, 19 row, 32 shaded, 53 textured, 52 shaded-textured, 51 surface and 19 line cases. See `g3d-smoke-{baseline,candidate}.log` and `g3d-{baseline,candidate}.log`.
- **HG2D and WINDOW.** All 18 HG2D suites passed on both trees at N=20000. The separate HG2D colours run matched all 263,680 exhaustive and boundary operations per tree. WINDOW matched all 20,000 scenarios per tree. See `hg2d-*.log`, `window-{baseline,candidate}.log` and `comparison.log`.
- **Mixed PE32 and writers.** The clean mixed probe passed on CD, rebuilt retail ABI and relocated ABI-off, including the HG2D `+0x88` → `0x11` → indexed draw composition and seven inherited surface cases per ABI. All five surface controls and the inherited close controls caught their named differences. The WINDOW direct and `aim` → `look_vector` probes passed, and the redirect and old-cleanup controls failed on their named checks. The CD and rebuilt retail writer-edge probe passed for `0x1a` and `0x29`, and the wrong-target and stack controls each produced the four expected differences. See `abi-off.log`, `window-probe*.log`, `writers-probe*.log` and `comparison.log`.
- **G3D `+0x3c` EFLAGS.** The 2026-12-11 Decided line retains g2i's service-adapter flags with an exact CD allowance. For the eight vectors, the CD masks were `8c5/0c5/0c5/0c5/8c5/040/8c5/0c5` and the masked results were `044/004/004/004/000/000/005/084`. The rebuilt retail gate checks `addl $4,%esp` against the recorded stack operand under mask `0x8d5`, including PF and AF. The ABI-off rows are observational. Matched-operand g2i and candidate measurements both returned `0x202`. The only shipped caller at `0x209061bd` overwrites the arithmetic flags at `0x209061c0`. See `window-probe.log` and `~/openfs98-verify/p19g2j/part1.kGTNkb/flags-mapped/samples.log`.
- **Breaks.** At N=2000 both trees caught 140/141 scored cases. All 12 additions were caught on their named witnesses. The historical `plane-facet-skip` crash was the sole miss on both trees. Each separate broad transform run caught three of four breaks, with `norm-clamp-edge` proven equivalent. All eight separate broad line controls were caught per tree. See `manifest.log`, `break-verdicts.log`, `breaks-{baseline,candidate}-g3d.log` and `breaks-{baseline,candidate}-{line,transform}-broad.log`.
- **Software flights.** All 74 verdicts per tree per mode passed in G3D-alone and all-ours, with the original sound-on verdicts retained. The no-sound retries matched, as did the paired no-sound controls for `LSVOBST` in G3D-alone and `EFIS7`, `TOKYOC` and `fs6N` in all-ours. See `flights-*/summary.txt`, `sound-extra-*/summary.txt` and `comparison.log`.
- **Direct3D and registers.** Direct3D passed 8/8 per tree at 640×480×16, with no early-ended retail runs and both retry lists empty. Frame and capture comparisons passed and the scene and draw totals matched. G3D register-contract findings and per-slot call coverage were equal. See `d3d-*.log`, `d3d-*-retry.list`, `regs-{baseline,candidate}.log`, `reg-hits-{baseline,candidate}.txt` and `comparison.log`.
