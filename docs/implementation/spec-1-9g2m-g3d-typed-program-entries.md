---
title: 'Story 1.9, slice g2m: G3D''s program entries +0x18/+0x1c are typed in ABI-off builds and MAIN/WINDOW pass the destination explicitly'
type: 'refactor'
created: '2026-12-16'
status: 'done'
baseline_commit: 'e6225df'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/docs/implementation/spec-1-9g2l-g3d-interpreter-variables-and-predicates-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

Make the destination an explicit argument at both ABI-off G3D program slots and all nine external callers. Return the interpreter's full EAX value. Prove the destination supplied by each caller through the installed slot and into a native callback. Preserve retail production bytes and the existing interpreter. Deliver one checkpoint and one integrated acceptance run.

## Boundaries & Constraints

Implement in `~/source/OpenFS98-19g2m`. Keep evidence under `~/openfs98-verify/p19g2m`. Use the [trace](/home/steve/openfs98-verify/p19g2m/trace.out) and baseline `e6225df`. Addresses are hexadecimal CD virtual addresses unless marked rebuilt. G denotes GLOBAL and P denotes the program address.

Add these platform-default types inside the ABI-off guard in `include/fs98/g3d.h`.

```c
typedef uint32_t (*fs98_g3d_run_program)(fs98_addr program,
                                         fs98_addr destination);
typedef uint32_t (*fs98_g3d_run_in_context)(fs98_addr program,
                                            fs98_addr context,
                                            fs98_addr destination);
```

- Install two thin ABI-off functions at `+0x18` (contextual) and `+0x1c` (plain). Call `run_program_in_context` or `run_program` unchanged and return modeled `eax`. On PE32 the caller removes 12 or 8 argument bytes respectively. Keep the final pointer conversion at `fs98_g3d_native_callback(uint8_t *destination)`. Add no register bundle or ECX output parameter.
- Compile `SERVICE(run_in_context, 8)`, `SERVICE(run, 4)` and their bodies only for retail. Preserve seven register inputs, EDI destination, EAX/ECX/EDX publication, hardware EBX/ESI/EDI/EBP preservation and `ret 8/4`. Preserve retail caller expressions, order and expansions through conditional bindings. A modeled EDI assignment cannot establish hardware EDI. Leave retail caller discrepancies in place.
- Both runners seed ECX=G and EDX=context/P respectively. Clear byte `206f9125`, word G+c90 and word `206fd6c8` in order. Only `+0x18` clears scale word `206f9159` and installs context at `206f91b7`. Publish P to `206f9126` and interpret. Keep stop consumption at `206fd204`, opcode ceiling 93 and live PC reloads.
- Preserve `interpret_program`, `dispatch_program`, model wrappers, MAIN's `+0x24` cloud path, HG2D, native registrations, `native_8d47` and callback adapters. Leave all nine internal calls to `206e2550` alone, including model, queue, runway, lights, library and four building calls. No internal call targets `206e2580`. This slice makes no new claim about the building helper's EDI.
- Preserve MAIN-15/19, G3D-1 through G3D-5 and G3D-17 through G3D-22, especially absolute `8c` targets and the partial-DI read in `native_88e2`. Retain existing bug markers and document any newly touched retained defect in the ledger.

**Checkpoint 1** covers both entries, all callers, preview adapter and migrated probes. Before freezing, require paired N=200 under `setarch -R` with exact archived coverage, 979 repairs and zero differences or directed faults, masked identity, relocated link checks, directed caller and device cases and focused mutation witnesses. Budget 180–350 production lines and 800–1,400 proof/helper lines.

</frozen-after-approval>

## Directed checkpoints

Instruction addresses denote pre-instruction observations. Distinguish CD hardware, rebuilt hardware and modeled values. Use a relocated PE32 caller probe or common disposable overlay. Record inputs before forwarding through real G3D. Keep stock programs intact for identity and side effects. Separately substitute bounded callback programs with distinct destination, context, G and hardware-EDI tags. Never supply the expected destination in the recorder.

**Caller matrix.** Execute CD and rebuilt retail MAIN/WINDOW directly against matching register entries. Baseline ABI-off callers clean arguments that G3D also pops. Observe at the call boundary or use a probe-only cleanup bridge. Execute candidate ABI-off directly through typed slots. For unchanged legacy imports use ABI-compatible recording stubs or isolated bridges, especially +24 (`main_clouds.inc:173`, `main_band.inc:139` use `f1`, `g3d.c:932` pops four). Leave production +24 untouched. Bridged results establish no unbridged compatibility.

| Caller and CD call | Program and explicit destination | Required observations |
|---|---|---|
| MAIN `aircraft_preview` `207e1432`, only `+0x18` | P=`[[20807f90]+4]`, context=`[20807f94]`, inherited EDI | FLIGHTS `22311c6d` calls descriptor+10 with (3, descriptor, 0). MAIN `207e1671` calls preview. ABI-off PE32 needs explicit stdcall (FS98_STDCALL expands empty). Capture inherited EDI before compiler use, forward through internal `aircraft_box` to preview, preserve nonvolatiles and execute `ret 12` (`207e1676`). Verify ESP and continuation for open, close, draw and bypasses. Vary two synthetic tags independently of object, record, window, context and G. Check changed/unchanged records, failed load and unavailable-object bypasses, context+24 rotation, argument order and HOST +84 presentation. |
| `spot_measure` `207e7c7a` | `20801946` and `2080192e`, G | Observe e88 held at 7fff then restored, distance d4c and immediate retail ECX. Exercise both blocks and the transition below. |
| `frame_clouds` `207e80f2` | `20802ea4`, G | Submit haze only for G+390 below two. Check e44 clear and subsequent sun call. |
| `band_submit` `207e82b9` | `2080210e`, G | Check G+3a8 across submission and following model choices. CD saves/restores the unchanged field. |
| `tile_draw` `207e9cdd` | `20802a8e`, G | Check all nine submissions at BP=e000, G reload at `207e9c9e` and final EAX forwarding. |
| `tiles_draw` `207e9d40` | `20802a3c`, full modeled EDI=`(G & 0xffff0000) \| word[2080205c]` | Unsigned BP≥e001. Save DI, reload G and restore DI at `207e9935/993c/9d06`. Exercise both producers `20801a96/20801aae`, two G high words, dce bypass and direct EAX return. |
| `face_column` `207ea766` | `20803500`, full modeled EDI | Retain coordinate high word from `[point_table+44]` at `207eac26`. At `207ea263` DI becomes min(unsigned texel − threshold, 3) on admission. Test rejection, heights 0–3 and 4 saturating, coordinate high distinct from G, and saved register restoration. |
| `faces_draw` `207eaa06` | `208034bc`, G | Check setup, bypass, G reload and subsequent +40 point-table call. |
| WINDOW `map_sky` `20907184` | `209093bc`, G | Exercise gates at G+116e, +280 and +cba. Pin 52 program bytes and b34 temporarily 9000 then restored. |

**Spot.** Follow `207e7557 → 207e7c1c → 207e7c7a`. Pin ECX on return through that chain, across mode comparisons and at save `207e759d`. Check counts 3/7/15 for modes 0/1/2. For mode 3 pin residual ECX, saved stack word at `207e763a`, iteration restores at `207e75d5/7685` and both loop inputs at `207e75d6/7686`. Use independent bounded observations or force continuation only after recording actual counts, preserving the original save. Corroborate `entry-drop-ecx` with CD MAIN and mutated rebuilt retail G3D. Rebuilt MAIN takes zero steps. The slew loop `207e7a81` independently loads 15 at `207e7a44` and restores ECX at `207e7a80`.

**Entry and exit.** At `206e2550/2580` alternate contextual → plain → contextual with different contexts and drawing/scale sentinels. Use two independent PC placements with distinct high words. Pin P before first AX load (`206e25d1`), dispatch (`25ee`), handler output before popad (`25f0`), restored target EAX/invocation ESI (`25f1`), loaded stop (`25f6`), later fetch PC (`2600`) and uncleared stop (`260d`). At `206e260c/261a` and service returns check first invalid EAX=`(P & 0xffff0000) | opcode`, ECX=G, later invalid zero extension and ECX=fetch PC. First/later stops return the full stop including non-1 and pre-handler ECX. Verify EDX survival, nested returns and consumed stop.

**Native and model.** Pin target EAX, opcode ESI and destination in CD hardware and rebuilt interpreter state at `206e37a0`. Record typed callback arguments independently. Observe callback outputs and replaced PC at `37a2`, restored PC at `37a8`, PC+6 at `37af`, interpreter restore and executed parent marker. Supplement `program_probe.c:590–597` with bounded child `8c` callbacks separately through both typed slots. Distinguish parent/child destinations and contexts (preinstall child context for plain). Index capture and immediate return records by depth (`:59–98,352–368`). Require independent executed child and resumed-parent markers. At `207e9d47` only destination+c94/c9c change in writable fixture memory. Pin both modeled EAX loads separately. Check surrounding bytes and decoy G/context, then independent G behavior at `207e9d5e`. At `207eadc1/af35` tag the +24 return high half with cb6 clear (only AX clears), both layers `208022f8/2080231a` and enabled branch. Keep all 15 MAIN targets, four installed colour cells, two stock models and 60 immediate native returns per tree.

Bound dispatch count, events, depth and permitted addresses. Record wrong slots, stack deltas and unsafe targets before dereference or resume. Use guards, canaries and independent restored fixtures. Require executed markers separately from prefetch evidence.

## Code map

| Baseline anchors | Work |
|---|---|
| `include/fs98/g3d.h:7–14`, `include/fs98/abi.h:25–31` | Add types beside successor. Keep platform ABI definitions. |
| `src/g3d/g3d.c:253–272,737–830,15652–15656` | Split wrappers and select bindings in `g3d_install`. Preserve `1064–1078,15355–15373` native paths. |
| `src/main/main.c:49–59`, `src/main/main_aircraft.inc:57–145`, `src/flights/flights_aircraft.c:97–105`, `src/flights/flights_internal.h:6,173–174` | Conditional MAIN calls and small ABI-off PE32 preview adapter. Keep descriptor signature and FLIGHTS untouched. |
| Under `src/main/`, `main_spot.inc:39–59,168–181,192–211,271–296`, `main_frame.inc:282–294`, `main_band.inc:112–139` | Pass G. Keep `main_clouds.inc:144–175` unchanged. |
| `src/main/main_natives.inc:35–58,118–219,280–375,445–448,550–595,628–677` | Four submissions. Keep native adapters and both tile assignments. |
| `src/window/window.c:132–141,175,3784–3812` | Bind stars following `G3D_NORMAL`. |
| Under `tools/difftest/`, `maindiff.c:1175–1195,6363–6441,8412–8513`, `windowdiff.c:937–944,1214` | Reuse logging and composition patterns. Argument logs alone cannot prove destination provenance. |

## Mutation manifest

Keep the inherited **164/165 caught** per tree, sole miss `plane-facet-skip` (crash). Add two shared production substitutions through `tools/g3d_breaks.py` for **166/167 caught** per tree at N=2000. Replace returned ECX with G in dispatch (`entry-drop-ecx`, later fetch tag lost, corroborate with `spot-unsupported.remaining-ecx`) and remove first-invalid high bits (`entry-first-high`, `first-invalid-b.eax`). Pin `admit-93.ecx` at the later fetch and `invalid-0094.eax` at placement 1 in the scored harness. Keep the spot and first-invalid probe corroboration separate from the score. Preserve focused `native-keep-child-pc` in `program:all`. Keep the separate 38 program rows at N=200, 37/38 caught and equivalent `scale-equal`, inherited 118 completions, broad line 8/8 and normalization 3/4 with equivalent `norm-clamp-edge`.

Require **18/18 additional caller/ABI-off probe catches** on candidate, separate from retail scores. Mutate disposable copies only. Each comma-separated control below owns the corresponding witness in order.

| Controls | Required differences |
|---|---|
| `entry18-context-as-destination`, `entry18-swap-context` | `preview-callback.destination`, `preview-context.context` |
| `entry1c-force-global`, `entry1c-clear-context` | `native-distinct.destination`, `context-follow.context` |
| `tile-drop-di`, `tile-reuse-di` | `single-e001.destination`, `nine-e000.destination` |
| `face-global-high`, `face-height-unclamped` | `column-coordinate.destination`, `column-height-4.destination` |
| `window-saved-di`, `haze-wrong-destination`, `band-wrong-destination` | `sky.destination`, `haze.destination`, `band.destination` at callbacks, decoys untouched |
| `spot-wrong-destination`, `faces-wrong-destination` | `spot-1946.destination` and `spot-192e.destination` (one callback per block), `faces-34bc.destination` (setup callback once), G → distinct decoy |
| `preview-drop-inherited`, `cloud-drop-high` | `preview-tag-b.destination`, `cloud-clear.return-high` |
| `old-entry-binding`, `wrong-cleanup`, `wrong-reentry-destination` | reject `slot.rva` before call, record `return.esp` immediately and recover saved ESP before continuation, change actual child callback `child.destination` to parent destination for both slots |

Audit unique anchors in frozen plain and observed sources. Both trees have g2l internals. Use g2l candidate expectations where applicable and update selectors, cross-fixture rules, counts and per-tree pins. For every negative freeze exact affected fields, occurrence sets and clean/bad values by tree, slot, case, variant and side. Reject any extra delta. Require clean oracle, complete inventory, exit 1 and one positive `N differ` summary containing the named delta. Give crashes, guards, watchdogs and unrelated failures no credit. Reject deleted, duplicated, substituted and wrong-occurrence witnesses. Replay archived verdicts by actual invocation and selector, including normalization and focused exceptions.

## Mixed PE32 probe

Adapt `~/openfs98-verify/p19g2l/helpers` in the new evidence directory. Build both trees independently with common observers. Link complete relocated ABI-off MAIN and check assembly references, installed slot RVAs, image mappings and target symbols.

- In `program_probe.c:35–98,166–196,501–524` migrate `svc_call`, `reenter_call`, argument capture and cleanup. CD, rebuilt retail and baseline ABI-off retain register entries and callee cleanup. Candidate ABI-off alone uses typed program calls. Expand argument and snapshot arrays to three words. Poison hardware EDI independently for typed entries. Snapshot ESP before call, immediately after return and after cleanup, arguments, canaries, nonvolatiles, semantic EAX and continuation. Check modeled ECX/EDX separately. Typed C promises no hardware volatile or flag result beyond EAX. Keep immediate retail register and defined flag checks and unchanged model contracts.
- Migrate `program_probe_private.py:74–75,134–136,180–225`, `build_program_probe.sh`, `check_abi_symbols.py` and rejection tests. Derive P/Q/G from fixture setup independently of returned registers. Freeze contracts and negative fields per tree/mode/slot. Verify actual entry RVAs and disassembled returns against those contracts. Check modeled ECX/EDX including restore failures separately from hardware. Compare shared guarantees across builds and pin cleanup and defined flags locally. Reject forged roles, missing fields, wrong bindings, cleanup, flags and restore verdicts.
- Replace the one-argument WINAPI assumption in `abi_probe.c:52,287,449`. Centralize mode-aware invocation including saved frames across `flat_probe.inc:175,492,637`, `depth_probe.inc:62–63,115`, `line_probe.inc:240`, `row_probe.inc:170`, `shaded_probe.inc:227`, `textured_probe.inc:154`, `st_probe.inc:235,315`, `text_probe.inc:353` and `remap_probe.inc:44`.
- Retain the 11 × 33 software inventory, seven clean pairings, three rebuilt comparisons and four restore/destination negatives with exact affected vectors and fields. Freeze extensions separately. Compose real HG2D, CD UTIL +3c and recording WEATHERM +28. Keep immediate import arguments, return registers, scratch and stack pins.
- For every clean pairing replay imports through software → device → restored software. Wire HOST +21c to the ECX=7 move stub (`abi_probe.c:69–73,511–519,553,587–609`). From empty caches require exactly two initial 0xc0-byte moves (software then device), none on reuse/restore. Pin +40 switch decisions and active copies (once per change, zero on reuse), all 0xc0 active bytes and distinguishing +3c (`src/hg2d/hg2d_device_scene.inc:2–10,58–62`, `flat_probe.inc:56–70`). Each phase record selection, fresh active Linkage +70/+88 capture generation, targets and actual forwarded calls. Outside 18/18 require 3/3 device negatives even with equal palette addresses. Skipped switch leaves phase 2 active +40 software, stale capture forwards phase 2 +70/+88 with generation 1 instead of 2, omitted restore leaves phase 3 active +40 device.
- Pin CD `20732320/2073263b` and rebuilt equivalents, ret 12/8. Ramp at `206e89f9` passes colour, ffff and `206fd8fb`, consuming the output high word. At `206e4164` pass low byte shifted left eight and `206fd6c4`. Check zero-word bypass, nonzero word with zero low byte, scratch reload and shifted AX store at `206e4176`.

Carry forward CD CMP/TEST versus rebuilt ADD flags, native frames, model argument write-back, stale HG2D upper words, MAIN callback ECX/EDX differences and independent +3c/+64 decisions. Preserve historical `program_probe_pins.json`. Start from g2l candidate pins. Retain 24 accepted layout observations, eight per on/CD, on/on and off/off pairing (four native frames including depth, saved slots and re-entry parity, WEATHERM ESI and three extra UTIL words). Measure and pin each build. Keep applicable results, flags, cleanup, markers, callback tags, nonvolatiles, ESP deltas and argument words strict. Explain typed contract changes individually. Reject unexplained drift.

## Acceptance

1. Adapt g2l `queue.sh` and current helpers through fix round 7, including changes after `run.3T9JWP`. Archive verified baseline and complete candidate separately. Freeze common overlays, helpers, pins, mode, toolchain, CD/CRT inputs, restore bytes, harnesses and job inventories. Seal both complete game trees by relative path and hash, rejecting symlinks and missing inputs. Include actual module, English and WINDOW copies. Use disposable phase-owned copies and read-only lints.
2. Remove both G3D exceptions in `compare_builds.py:9,50–58`. Freeze the full required inventory independently, including `G3D.DLL` and `difftest/G3D_ours.dll`. Require cross-tree identity per artifact masking only COFF TimeDateStamp, PE CheckSum and export TimeDateStamp. Within each tree verify exact G3D/MAIN/WINDOW harness copies, both HG2D recipes and outputs (separate `hg2d-diff/HG2D_ours.dll`, `cmake/targets.cmake:1361–1365`) and exact MULTIP copies. Test symmetric deletion, substitution and unmasked-byte changes against authenticated references for all four modules. Retail production changes void identity trims and require renewed approval and integration proof.
3. **Preflight before the real queue.** Replay archived full gates and 48 inherited tests plus new controls. Reject stale seals, mode mismatch, missing inputs, symmetric omissions/substitutions, duplicates, bad pins, incomplete summaries, false catches and incorrect retry membership. Test all four mesh/MULTIP combinations. In `compare_sides.py` replace positional width and partial comparisons. Freeze exact full, reduced, trimmed and rehearsal inventories from 361 historical keys with explicit changes including every applicable probe and trim decision. Join unique phase/name keys across trees and widths. In each mode accept reorder and reject symmetric omission, substitution, extra keys and duplicates. Require identical reduced width-one/wide results including new rows.
4. Rehearse a real controlled corpus split in a disposable sealed run. Seal one rehearsal manifest binding each comparison row to its source log, argv, staged artifact hashes and replay selection (`compare_sides.py:56–71,110–117`). Feed separately generated divergent inputs to private-verdict. Require exit 1 and isolated replay of both trees under `<run>/divergence-replay` reproducing the same first divergent scenario, side and draw. Retain mappings, registers, rejections and replay evidence. Verify unchanged preparation and private-jobs manifests. Resume private-verdict, archive failed evidence, abandoned replay and all downstream outputs, rerun clean inputs and prove serial handoff. Preserve both attempts. Never repair a sealed table in place.
5. Run private jobs at `nproc` capped by RAM/disk with isolated prefixes, leased workers and private Xvfb collision recovery. Preserve cumulative preparation, private-jobs and private-verdict manifests. Verify prerequisites on every resume and archive all superseded outputs including probes, retry lists and completion stamps. Require current verdict before serial and verify the final seal. Save argv, streams, statuses and a resumable journal.
6. After any g3ddiff or overlay edit run paired unbroken N=20000 observed x87, plain x87 and genuine 64-bit mesh-C under `setarch -R`, `G3D_LAYOUT_PINNED=1`. Preserve rebuilt seed exclusion RVAs [0x20000,0x40000) and mapping checks (`tools/difftest/g3ddiff.c:1424–1446,10280–10309`). Require identical paired harness/reference inputs, 40,000 matching scenario-side digests per lane including accepted seeds and rejected draws, baseline==candidate full footers, zero differences, 32,196 programs, 23,464 retail faults and 77,677 observed / 77,668 other repairs. Preserve 107 program cases and flat/facet/row/shaded/textured/shaded-textured/surface/line/transform/mesh/next-lengths counts 44/16/19/32/53/52/51/19/12/10/12, bounded fan and nested compile markers. Plain and mesh-C retain seven lanes including 47 surface cases.
7. Each lane needs a sealed dependency manifest naming its evidence producer, verifier and record paths, authenticated prior execution/result and fresh equality record linking prior and current artifacts, recipes, compiler inputs, fixtures, observers, selectors and normalized witnesses. Bind executed mutant binaries and invocations for scored reuse. Distinguish `run.3T9JWP` from later helper fixes (`p19g2l/implementer.md:661–679`). Require a fresh verdict under current gates even for reuse. Missing or failed proof mandates full lane execution. Independently gate standalone mesh 100k (both compiler objects, successor binding/convention, FP, harness and CD/CRT) and MULTIP 20k (both walks' CD +64 binding and modules, 34,958 matching faults). Keep mesh N=200 live/integrated and portable smoke with both arithmetic controls. Full mesh also requires portable N=2000 and successor-plus2. Retain 624 successor vectors with old-ret4 and flag controls. Allow verified reuse of unchanged HG2D 19 suites plus 263,680 colours, inherited/broad/normalization matrices, successor, writer and flight/register matrices. Reuse inherited 165 only with equivalent mutations, observed binaries, harness and witnesses. Run 38 program rows and focused entry/native controls fresh.
8. After harness changes rerun affected MAIN aircraft/band/spot/frame/natives/clouds and WINDOW paired N=20000 against documented baselines. Keep MAIN-native N=200. Check exact counts and zero differences against `docs/tools.md:269,299–337,453–458`. Drain leases, take exclusive registry gate, verify empty registry and hold `~/openfs98-verify/wine.lock` throughout serial. Keep WINDOW, redirect and old G3D `b1da18c` controls and migrated mixed probes. For untrimmed integration require 74 software verdicts per tree per mode, frames, sound-on and paired no-sound controls, eight Direct3D flights with four matching screenshots each and register hit parity. Archive retries separately and derive eligible retail early endings from actual verdicts.
9. Report phase wall-clock against g2l **6:10:43** (preparation 37:12, jobs 3:37:46, verdict 8:08, handoff 0:26, serial 1:47:11), stopped attempts, overlap, requested/capped/observed width and peak RAM/scratch. Target 3–4 hours. Report a miss separately from functional acceptance. Update module docs, baselines, open differences and deferred work at landing.

Carry g2k's dynamic MULTIP +42 walk, fixed-stack CD fan, late-PC alias, loop/ESP residues, packer ret 0x24, field-level bridge payloads and g3ddiff 0x18 surface compile forward.

## Open Questions

**Decided (2026-12-16, user)** g2m includes device selection and divergent private-verdict resume. Harness-only 1.9g2m2 owns two distinct guarded placements for each of two map and three range rejections, nested return stores, typed continuations, forbidden second map-gate read, scalar intermediates, RGB `206e8a92–8aa7` interleaving, ramp stores, separation `206e4215/421d`, sphere `206e4245/4252`, guarded threshold `206f1e92/1ecc`, repeat-init, bounded zero-count `70/62`, rebuilt hardware flags/ESP, complete normalized post-fixture memory comparison and all corresponding mutation witnesses, inventories and classifier updates.

**Decided (2026-12-16, user)** capture inherited preview EDI at the outer PE32 callback and forward explicitly. Synthetic tags prove forwarding only. Assign no semantic meaning or stock origin.

**Decided (2026-12-16, user)** preserve retail caller EDI discrepancies and document them in `docs/open-differences.md` at landing, including compiler-selected MAIN values and WINDOW's saved DI residue. No visible stock failure is established. Keep MAIN-15's approximation and G3D's ECX contract at the transition loops above.

For g2m2 incorporate `docs/implementation/spec-1-9g2l-g3d-interpreter-variables-and-predicates-explicit.md:43–51,171–183` and `docs/implementation/deferred-work.md:368`, excluding only device selection and divergent resume delivered here. Preserve all ordered/forbidden accesses, intermediate effects and bounds. Require distinct guarded PC high words, operand-relative guards, per-build machine-edge observations and complete normalized comparisons of every independently restored writable region.

## Review Triage Log

1. Applied — Directed checkpoints, preview stdcall.
2. Applied — Directed checkpoints, caller matrix.
3. Applied — Native and model, child callbacks.
4. Applied — Mixed PE32 probe, classifier contracts.
5. Applied — Acceptance 2, required artifacts.
6. Applied — Spot, bounded ECX recovery.
7. Applied — Mutation manifest, 18/18 witnesses.
8. Applied — Mixed PE32 probe, device generations.
9. Applied — Acceptance 4, sealed replay.
10. Applied — Acceptance 3, keyed inventories.
11. Applied — Acceptance 7, reuse evidence.
12. Applied — Directed checkpoints, instruction boundaries.
13. Applied — Open Questions, g2m2 obligations.

## Verification

The full queue passed on 2026-12-17. Paths below are relative to
`~/openfs98-verify/p19g2m/run.LBVdsr/` unless stated otherwise.
`queue.done` names the verified 5,465-file `acceptance.sha256` list
(`2c0ce8afc66d381dcc7f3b3a44b0626205ac2fddce80006fda28c9fb8648d98b`).
Codex implemented the slice and fix round 1. Fix round 2 was started by
Codex and finished by a Claude Opus implementer after Codex's usage
limit. Reviews: `../review1.out` and `../review2.out` (Codex, fix),
`../review3.out` (Claude Sonnet, ship).

| Gate | Evidence |
|---|---|
| Checkpoint and identity | `../checkpoint.log`: paired N=200 under `setarch -R`, 979 repairs, 107 program cases, zero differences or directed faults. `identity.log`: 1,234 artifacts, zero unexpected differences; retail G3D, MAIN, WINDOW and HG2D unchanged. Manifests bind 35,676 preparation, 21,375 private-jobs and 194 private-verdict files. Lints: 345 retail bugs, 337 marked, 8 retired. |
| Callers | 18/18 caller and ABI controls caught exactly. The stock pass forwards intact submissions through the installed entries in bounded, restored fixtures; baseline and candidate effects agree except the recorded hardware destination, and controls 21–23 (haze, cloud layer 2, first colour EAX) are caught. Directed cloud and colour cases record both layers, cb6 clear/set and all four EAX loads. |
| Spot, device, native PC | Seven exact spot transcripts against CD MAIN plus the rebuilt zero-step and 15-step slew cases (`../fix2/`). Device mode: seven clean pairings and three controls, with the selector and copies observed directly. `native_pc.py` requires 37a0/37a2/37a8/37af for every case, placement and side; a late-restore build is caught only by 37a8. |
| G3D and HG2D N=20000 | G3D and all 19 HG2D suites pass on both trees. Shaded, textured and shaded-textured close and vertex counts are equal per tree (`queue.log`). |
| Mutations | Scored 166/167 per tree (only `plane-facet-skip`, as in g2l), including the new `entry-drop-ecx` and `entry-first-high`. Program 37/38 with `scale-equal` equivalent; inherited 118, broad 8/8, normalization 3/4 with `norm-clamp-edge` equivalent. The witness self-test accepted 110 transcripts and rejected 2,952 alterations. Mixed probe 11 × 33 with complete negative records. |
| MAIN and WINDOW | Six paired MAIN suites (aircraft, band, spot, frame, natives, clouds) at N=20000 on both trees, 12 runs pass. MAIN natives N=200 with 60 pinned immediate returns per tree. WINDOW N=20000 passes on both trees; redirect, old G3D and writer controls exit 1. |
| Mesh and MULTIP | Fresh execution, no reuse (`lane_plan`). Mesh live, integrated and portable smoke at N=200, then the full mesh and MULTIP gates pass; portable N=2000 catches both arithmetic breaks per tree. Successor probe 624 vectors with 624 old-ret4 failures. |
| Private comparison and resume | 428 keyed rows identical across trees (two per-tree pins). Width parity: probes executed separately per width, 84 identical rows. Smoke and resume seals verified (`../run-archive-2026-12-17` holds the smoke manifests). The divergent resume rehearsal is `../rehearsal.log`. |
| Serial | Flights: 74 sound-on verdicts per tree per mode; retries were ANTILLES, STKITTS, KYUSHU and KILAUEA (sound timing), all retry summaries match and paired no-sound controls matched for KILAUEA, KYUSHU and STKITTS. Direct3D and register-contract gates pass on both trees. |

### Timing

Requested/capped/observed width 12/12/12 on each full tree. Phases:
preparation 41:02, private jobs 7:42:20, verdict 8:44, serial 1:53:58;
**10:26:23** in all against g2l's 6:10:43 and the 3–4 hour target, a
miss. The jobs phase grew with the six MAIN N=20000 suites and the
per-width probe executions. Peak slot RSS about 592 MB, scratch about
3.04 GB per tree. No stopped attempts.

### Limits

CD-side stock program execution is covered only by the spot and
retail-edge suites. The 37a8 observation is a companion gate, not a
witness key. Mixed-probe negatives are checked by classifier and complete
transcript hashes, not by a real build that drifts only a clean field.
The remaining g2l evidence gaps move to g2m2 (`deferred-work.md`).
