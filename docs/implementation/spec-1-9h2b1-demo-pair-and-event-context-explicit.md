---
title: 'Story 1.9, slice h2b1: DEMO''s +0x40 command pair and pilot-event context carry their values explicitly'
type: 'refactor'
created: '2026-12-10'
status: 'done'
baseline_commit: '083e35563e3d3a5d9ededa0af2f739c2fef167bd'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/docs/implementation/spec-1-9h2a-controls-bridge-entries-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**DEMO-4.** Under ABI-off, bind DEMO Linkage `+0x24` to typed `record_pilot_event(which, value, caller_global)` at CONTROLS' sole CD import site, `pilot_event`, for every event ID. Pass CONTROLS' GLOBAL explicitly. Preserve low-word decoding, the caller's recording gate at `+0x760`, and event-time reads of caller `+0x11a0` for events 10, 12 and 17.

**DEMO-3.** The video `0x40` handler feeds the full ECX left by the first CONTROLS dispatch into the second. Under ABI-off, only that first call uses a typed companion `(id, value) → continuation` sharing the dispatch body. The second and all other table, fixed and word commands use typed scalar `+0x44`, preserving EAX and effects. In `w_both` restore the original value for the second call. Keep live context and results call-local. Carry proven import results through typed paths and retain h2a's generic bridge policy elsewhere.

## Boundaries & Constraints

**Always**

- Implement in `~/source/OpenFS98-19h2b` from the landed h2a commit. Pin its hash before freezing. Save evidence in `~/openfs98-verify/p19h2b`. Read its `trace.out` and h2a's `review.out`. Adapt `~/openfs98-verify/p19h2a/{queue.sh,compare_runs.py,compare_bins.py,probe/}`. Build with `nice -n 19` and `-j 2`. Use `flock ~/openfs98-verify/wine.lock` for Wine, invoking self-locking wrappers directly.
- **Phase A first, harness and evidence only.** Trace all 16 pairs on CD and unchanged sources. Freeze independent ordered IDs, arguments, results, last ECX writers, effects, GLOBAL setup and branch hits. The h2a poison audit's 115 differences in 15,240 dispatches cover a different command set. Specify the companion's cross-DLL binding mechanism, shared function types and loader wiring, including how DEMO resolves it before playback. CONTROLS exports only `Linkage` and `ImportTable`, and `+0x44` is occupied by the scalar entry. Verify the i686 ABI-off link early with an empty `retail_abi.h`. Report before production edits. Import results or wider link work may require decisions before Phase B. If a retail change appears necessary, record unchosen options under **Open Questions** and await the user's choice.
- Keep `demo_call2`, `demo_event_entry`, `controls_xcall` and `CT_ENTRY` asm verbatim under `FS98_RETAIL_ABI`. Retain DEMO-3/4 markers and cite `dispatch_entry_body` and `pilot_event` by symbol in `demo.c`. Update module docs, tools baselines, open differences and deferred handoff. Correct the stale CTL-9 DEMO consumer claim in `controls_input.c` and docs. Preserve the observed zero calibration ECX and ignored pilot-event high halves.

**Never**

- Change retail-ABI behavior or expand to the host ABI-off migration.
- Implement CHAIN-1. Retain its existing regression checks and defer the four retail EDX discrepancies to h2b2 for an explicit repair decision.
- Weaken comparisons, lower baselines, edit `AGENTS.md`, stage or commit.

## Directed Checks

- **`demodiff demo-40-pair`.** Feed `0x40 | nibble` for all 16 nibbles. Compare ordered arguments, returns and effects with independently reset fixtures. Use scripted distinct input and both results. Use CD CONTROLS on both sides to isolate the retail DEMO caller. Exercise every continuation branch below there and in the ABI-off probe, including dirty-high-half direct dispatch and flap recording across a flush. Parsed first values are zero-extended nibbles. Clear GLOBAL `+0x74c` and require zero dispatches.
- **Crash and key binding.** Assert `S_VALUE` per dispatch, including before rejection. Crash byte `+0x838` rejects every first ID with unchanged ECX and no rejected-handler effects. Raw second IDs `0, 3, 1` at nibbles 13–15 still execute. Assert their effects, including selection and CL for ID 3. Assert that accepted pair IDs clear armed `S_KEYING` and run their handlers without axis-binding early returns. Rejected dispatches leave keying armed.
- **`demodiff demo-event-context`.** Use separate caller and DEMO GLOBALs with both directions of active-view disagreement. Test full dword zero/nonzero at caller `+0x11a0`, including high-word-only, field changes between calls, dirty argument high halves and mode 0–5. Compare exact bytes and fill. With active view, event 10 writes big-endian `(0x80 + low_word(value)) & 0xffff` (test `0xffff → 00 7f`), event 12 writes `20 07` then a little-endian word, and 17 maps modes 0–4 to `60 64 61 62 63` tags and skips mode 5. All three skip absent view. Call DEMO directly with its GLOBAL recording flag clear. Check event `0x13` emits `20 17` and the flap word without active view, and `0x14` writes nothing. Keep flush-boundary coverage.
- **`controlsdiff pilot-demo-context`.** Capture retail EDI and the typed stub's GLOBAL argument. Assert caller provenance and both low words. At caller `+0x760`, require one call for nonzero dwords including high-word-only and zero calls for zero. Compare named registers including pair and dispatch ECX and zoom EAX/ECX/EDX. Preserve whole-module comparisons. In clean mutation modes on both trees, retain all 96 seeded `chain-edx` variants and require all eight h2a pin observations for 6, 13, 25 and 38 with `CONTROLS_EDX=1 CONTROLS_PINLOG=1` and explicit `0 moved`. Assert retail/ours respectively: 6 `img+0x8414`/`side+0`, 13 and 25 `0x4b0000`/`0x4a0000`, 38 `0x4bffff`/`side+0x969f`. Normal callback EDX stays record-only. Exclude `CONTROLS_NOECX` from verdicts.

**Decided (2026-12-10, user):** Checkpoint 1 approved with the spec as written (about 1,920 words). Codex implements in `~/source/OpenFS98-19h2b` from the user's 1.9h2a commit (baseline_commit is filled in then), starting with the harness-only Phase A. CHAIN-1 stays with h2b2.

**Decided (2026-12-10, user):** Phase A open question 1 (mixed retail writer): keep the frozen retail binary identity. The 7/148 mixed-DLL difference at flush nibbles 9–15 (OpenFS98 DEMO's retail event entry does not preserve machine ECX the way CD DEMO does) is documented as a known pre-existing difference in deferred work and is not repaired in h2b1.

**Decided (2026-12-10, user):** Phase A open question 2 (ABI-off binding): ABI-off DEMO resolves CONTROLS' typed continuation through the measured versioned ABI-off-only export `OpenFS98ControlsContinuationV1`, validated against the bound CONTROLS Linkage table (ImportTable id 16) before any pair can parse, with a defined missing-companion path. HOST write/refill and UTIL alert results are verified only at typed probe boundaries until HOST is ABI-off.

**Decided (2026-12-10, user):** Missing-companion path: in an ABI-off build, if DEMO cannot resolve `OpenFS98ControlsContinuationV1` (or the Linkage validation fails) at bind time, DEMO init fails, so playback and recording never start. No `0x40` pair record is ever skipped or run as scalar.

**Decided (2026-12-11, user):** Sound-timing retries count as the same flight outcome. In run.UUJKho the flight runner re-flew GINZA (baseline) and EFIS7 (candidate) without sound after their sound-on runs did not match. Both then matched retail identically, with frame counts equal across trees (1654 and 1275). The paired-outcome check ignores the ", no sound" tag when both trees' final verdict is an identical match with equal distinct-frame counts and faults. This is the same allowance as g2i's ANTILLES.

</frozen-after-approval>

## Code Map

DEMO `record_tag` (CD `0x20693061`) seeds ECX at `0x2069309e`. The pair at `0x20693684` calls twice via `0x20693902` (`+0x44` at `0x20693920`). The word pair saves ECX at `0x20693806`. CD tables `0x20697770` and `0x2069777c` yield:

| Nibble | First ID | Second ID | First continuation family |
| --- | --- | --- | --- |
| 0 | `0x10095` | `0x10098` | Aileron curve |
| 1 | `0x10096` | `0x10099` | Enabled axes centre |
| 2 | `0x10097` | `0x1009a` | Aileron curve |
| 3 | `0x10098` | `0x10044` | Rudder curve |
| 4 | `0x10099` | `0x10042` | Rudder centre |
| 5 | `0x1009a` | `0x10040` | Rudder curve |
| 6 | `0x10044` | `0x1003e` | Engine |
| 7 | `0x10042` | `0x1003c` | Engine with shift branch |
| 8 | `0x10040` | `0x1003b` | Engine with shift branch |
| 9 | `0x1003e` | `0x1003d` | Engine |
| 10 | `0x1003c` | `0x1003f` | Engine |
| 11 | `0x1003b` | `0x10041` | Flaps |
| 12 | `0x1003d` | `0x10043` | Flaps |
| 13 | `0x1003f` | `0` | Flaps |
| 14 | `0x10041` | `3` | Flaps |
| 15 | `0x10043` | `1` | Flaps |

- CONTROLS loads ECX at `0x20674471`. Curves set CX to `0x3000` in the middle branch at `0x20677f34`, preserving its high half. Other curve branches and centring preserve input. Engine loops finish with CX zero, preserving input's high half or that of GLOBAL `+0x32c` for 7/8 with bit 0 of `+0x328` set.
- With flaps absent (`+0x778` clear), ECX stays input. Otherwise SOUND runs on movement before the final position load at `0x20676ae2`. Recording sends event 19 after that load. Retail preserves ECX through the writer and flush. Reusing h2a's post-import ECX clearing here can lose the flap result.
- `pilot_event` loads EDI at `0x20677f99` and calls DEMO at `0x20677fd2`. DEMO `+0x24` enters at `0x20693927`. Events 10/12/17 read at `0x206939ff`, `0x20693a67`, `0x20693a15` respectively.
- Source anchors are `demo.c` (`record_tag`, `h_770_77c`, `demo_event`), `controls.c` (`dispatch_entry_body`, `pilot_event`), and the CONTROLS and EDI stubs in `demodiff.c:1134` and `:1630`.

## Mutation Manifest

Run retail rows on both frozen trees.

| ID | Edit | Named witness and required mismatch |
| --- | --- | --- |
| `pilot-drop-edi` | Send valid noncaller EDI | `pilot-demo-context` sees wrong GLOBAL and correct words |
| `event-use-demo-global` | Read DEMO GLOBAL | `demo-event-context` shows changed bytes or write/no-write |
| `pair-use-first-input` | Reuse original input | `demo-40-pair` sees input in the second call |
| `pair-use-zero` | Substitute zero | `demo-40-pair` sees zero in the second call |

Use pair witnesses whose continuation is nonzero and differs from input. For every inherited and new directed row, require explicit fault-free completion of the named variant and its specified field mismatch. An earlier assertion or difference followed by a fault or guard fails the witness. Reject crashes, timeouts and missing witnesses. Retail catches require exit 1 and positive `N differ`. Equivalent rows require exit 0 and explicit `0 differ`. Require runner exit 0, exact IDs and one verdict per ID:

- CONTROLS, h2a's 86 IDs plus `pilot-drop-edi`, **87 rows, 84 caught, 3 equivalent** per tree. Equivalents are `list-first`, `current-mask`, `throttle-floor`. Witness `callback-edx-result` on returned EDX in a previously matching nonpinned `chain-edx` variant. That mutant may move pins. Keep `xcall-edx-back` on `zoom-24` with changed EDX and matching EAX/ECX. Require the named zoom event or text field for both zoom-entry rows and the HOST post for `mouse-flags`.
- DEMO, the three DEMO IDs above, **3 caught** per tree.

## ABI-off Probe

Compile and link the production decoder, writer, dispatch bodies and binding code. Exercise both actual candidate bindings in one run. Emptying the ABI header drops stdcall decoration expected by `_demo_call4_edx@20` and `_demo_call8_edx@36`. Account for HOST write and UTIL short-write alert (DEMO-1, EDX), and HOST playback refill (DEMO-7, ECX from the thunk that also captures EDX). Inventory every substituted boundary and the coverage it excludes. To claim ABI-off flush coverage, complete event 12 with the tag filling the buffer at `0x200`. Return a distinct HOST write EDX with full byte count and assert the flushed tag, resumed little-endian EDX word and fill.

Retain h2a's 62-site/42-cell checks, independent signature checks, pointer validation before dereference, re-entry vectors and distinct register sentinels. Check every argument independently, accounting for the replaced DEMO XCALL. Compare scalar EAX and effects alongside the full continuation. Trigger re-entry from an import while the outer handler is live, with distinct caller blocks, arguments and results. Assert both transcripts and the resumed outer context, bytes and second-command value. Inspect the linked edges for machine EDI/ECX dependencies.

Require clean exit 0 and **9 caught** on the candidate with probe exit 1 per mutant and fault-free field witnesses. Keep the h2a IDs `abi-off-argswap`, `abi-off-arity`, `abi-off-ebx`, `abi-off-nested`, `abi-off-zoom-ax` and add:

| Probe ID | Named witness |
| --- | --- |
| `abi-off-event-argswap` | `pilot-demo-context` records swapped low words |
| `abi-off-event-context` | `demo-event-context` records bytes for the wrong GLOBAL |
| `abi-off-pair-drop-result` | `demo-40-pair` records the original input in the second call |
| `abi-off-pair-zero-result` | `demo-40-pair` records zero against a nonzero continuation |

## Tasks & Acceptance

- [ ] Finish Phase A and resolve outstanding decisions. Implement the typed edges and documentation. Freeze both trees with identical verification tooling.
- [ ] Fresh uninstrumented retail-ABI builds at the same path with the same toolchain. Fail if either side lacks `DEMO.DLL`, `CONTROLS.DLL`, `difftest/DEMO_ours.dll` or `difftest/CONTROLS_ours.dll`. Require byte identity masking exactly COFF `TimeDateStamp`, PE `CheckSum` and export-directory `TimeDateStamp`.
- [ ] Run both trees at `N=20000` for `controlsdiff` and `demodiff` with `CONTROLS_TIMEOUT=9000`, exit 0, explicit zero differences and matching counts and coverage. Run clean directed checks before breaks. Run both break suites and the probe. Replay the frozen CD fixture with the paired production ABI-off DEMO and CONTROLS and assert independent arguments, results and effects for every nibble.
- [ ] Run 74 stock flights, PARIS `controls`, NEWYORK `views`, LEARLON `avionics` and video record/playback on both trees. Require matching outcomes. Drive events 10/12/17 and `0x13`, and play a known video or injected fixture hitting `0x40` nibble 0. Log each required hit and the ordered playback transcript separately from identity builds. Stock axis recording uses `0x2001`–`0x2004` words. Compare `reg_contracts.sh CONTROLS DEMO` findings and slot coverage. Pass keep, arena, retail-bug and data-image lints.

Queue estimate **8–10 hours** serialized before lock waits and Phase A tracing. Allow about 3.1 hours for both CONTROLS difftests, 3 hours for their breaks and 50 minutes for both DEMO difftests.

## Review Triage Log

- **Code review and fix round (2026-12-10).** The six findings in
  `~/openfs98-verify/p19h2b/review.out` are addressed in the Fix round
  section of `implementer.md` and verified in `fix-round.1jEFqb`.
  1. The probe independently checks import arguments and pointer roles, including the seeded UTIL angle and both outputs.
  2. The frozen CD fixture and paired replay compare keying, the selection timer, write count, buffered bytes and the flushed block at each dispatch.
  3. The linked checks verify typed argument and result transfers. The register comparator requires a completed verdict for each module and flight before comparing slots and findings.
  4. The CONTROLS smoke gate caught `pilot-drop-edi` and `callback-edx-result` on completed field witnesses. It verified `list-first` as equivalent with exit 0 and explicit zero differences.
  5. The three-ID re-entry witness has its own clean digest and verifies zero faults and zero EBX, ESI and EDI residue in the model. The paired SOUND re-entry checks the inner event and resumed outer context and continuation.
  6. The final companion binding follows the approved init-failure path. The probe checks null and interior Linkage addresses, the wrong Linkage id, a missing export and successful callback registration on a valid bind.

## Verification

The full acceptance queue passed on 2026-12-11 in `~/openfs98-verify/p19h2b/run.UUJKho`.
`queue.done` records “Acceptance gates passed.” Evidence filenames below are relative to that run unless specified.

- **Identity and lints.** Fresh uninstrumented builds at the same path matched across all 1,111 artifacts, including `DEMO.DLL`, `CONTROLS.DLL` and both `difftest/*_ours.dll` files for these modules. The comparator masked only COFF `TimeDateStamp`, PE `CheckSum` and export-directory `TimeDateStamp`. Both trees passed the keep, arena, retail-bug and CONTROLS/DEMO data-image lints. See `identity.log` and `queue.log`.
- **Directed checks.** Both trees passed `demo-40-pair` (148 variants, 0 differ), `demo-event-context` (122 calls, 0 differ, including the split word at flush) and all eight CONTROLS directed vectors. The latter include 24 `pilot-demo-context` variants and 96 `chain-edx` variants. Clean EDX mode reported all eight pinned values and `0 moved`. See `check-directed.log` and the individual directed logs.
- **Full difftests.** CONTROLS and DEMO completed 20,000 scenarios with zero differences on each tree and equal coverage. CONTROLS ran with `CONTROLS_TIMEOUT=9000`. See `check-difftests.log`, `controlsdiff-{baseline,candidate}.log` and `demodiff-{baseline,candidate}.log`.
- **ABI-off.** The two production modules linked for i686 with an empty `retail_abi.h` and passed the linked transfer checks. The clean probe hit 62 of 62 sites and 42 of 42 cells and replayed 131 frozen CD rows. It checked four failed init bindings, re-entry and the split event-12 word at fill `0x200`. HOST write, HOST refill and UTIL alert results were exercised through typed probe stubs. All nine required mutations exited 1 on fault-free witnesses. The review fix round caught seven further runtime mutations, rejected five linked-edge mutations, and rejected a synthetic `NO-VERDICT` register run with otherwise identical register files. See `abi-off.log`, `probe-results.log` and the fix-round logs under `~/openfs98-verify/p19h2b/fix-round.1jEFqb`.
- **Retail breaks.** At N=2000 plus their directed witnesses, the CONTROLS suites each caught 84 of 87 rows, with three equivalents and zero misses. Each DEMO suite caught all three directed mutations. The frozen queue adds completion logging to the CONTROLS harness for its mutation witnesses. See `check-breaks.log`, `breaks-controls-{baseline,candidate}.log` and `breaks-demo-{baseline,candidate}.log`.
- **Flights.** All 74 stock flights matched retail identically on both trees. Baseline GINZA and candidate EFIS7 matched on no-sound retries at 1,654 and 1,275 distinct frames respectively, with equal frame counts and zero faults across trees. The runtime check accepts the matching final outcomes under the 2026-12-11 sound-retry decision. PARIS `controls`, NEWYORK `views` and LEARLON `avionics` also matched identically on both trees. See `flights-*.log` and the final `check-runtime.log`.
- **Video.** The first two baseline attempts timed out at the Crash Analysis modal during recording setup. The generated driver set Detect Only in its private PARIS fixture. With that fix both frozen trees recorded events 10, 12, 17 and `0x13` with matching bytes and completed playback. The injected `0x40` nibble-0 record issued `0x10095` then `0x10098`, with the first continuation passed to the second command. The event and playback transcripts match. See `video-{baseline,candidate}/video.log` and `~/openfs98-verify/p19h2b/video-diag.md`.
- **Registers.** `reg_contracts.sh CONTROLS DEMO` completed on PARIS, LEARLON, NEWYORK and KAUAI, with equal verdicts, slot call coverage and findings across the two trees. See `regs-{baseline,candidate}.log` and `check-runtime.log`. The run history is in `queue.log`, with the two resume attempts in `~/openfs98-verify/p19h2b/resume-run.log` and `resume2-run.log`. The latter predates the final runtime check applying the sound-retry decision.

CHAIN-1 remains with 1.9h2b2. The known mixed retail writer difference (7 of 148 variants at flush nibbles 9–15) and the deferred ABI-off HOST and UTIL integration are recorded in [deferred work](deferred-work.md).
