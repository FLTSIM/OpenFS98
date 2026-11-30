---
title: 'Story 1.9, slice f1: HG2D''s scalar register boundaries become explicit'
type: 'refactor'
created: '2026-11-28'
status: 'done'
baseline_commit: '7b76feff1fbbbfbdff48e3f5b92179f044eef6cc'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9e-dynamic-ecx-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** Several of HG2D's services read the caller's eax through asm shims and hand it back.
- `EAX_ENTRY` is used for `colour_remap`, `texture_destroy`, `texture_update` and `resource_haze_tick`.
- `hg2d_palette_layout`, `draw_flush` and `fan_draw` have their own `pushl %eax` shims.
- Three palette services return carry through ungated `btl` thunks that non-retail builds also bind (`hg2d_palette.inc:345-353`, `hg2d.c:267-272`).

No native build can read eax, and native builds still bind x86 asm.

**Approach:** Replace each eax read with the value its retail callers pass, or with any value where no caller reads it. Gate the carry adapters under `FS98_RETAIL_ABI`.
- **`L`:** the loaded HG2D Linkage address, `ADDRESS(hg2d_image + 0x38)`. It is `0x20792038` on the reference CD.

Codex's plan (`~/openfs98-verify/p19f/plan.out`) traced every retail caller across the CD's modules, the EXE and the 120 gauges:
- **`colour_remap` (`+0x88`):** MAIN `207eb071` and G3D `206e3bb0/206e4164/206eb8dd` enter with `L`. It returns `(L & 0xffff0000) | mapped_word`.
- **`texture_update` (`+0xb8`):** MAIN `207e8bb5/207ead43/207eaf28` pass `L`. An invalid handle returns `L`. A valid non-remap path returns `(L & ~0xffu) | (flags & 0xff)`. The remap result is unchanged.
- **`texture_destroy` (`+0xb0`):** G3D `206f083f` passes `L` and forwards the result. G3D `206f060c` passes `L` and overwrites eax. Every PANELS site discards eax: `1000a735` passes `L`, and `1000adc4/1000cd42/1000d294` pass the handle. So an invalid handle returns `L`, which is exact for every caller that reads it.
- **`hg2d_palette_layout`:** the EXE passes its init pointer (`407cec`), and default loading overwrites eax at `207318b5`. The shim and seed parameter go, and it returns the first palette word.
- **`resource_haze_tick` (CHAIN list 1, and once from init):** CHAIN reloads eax at `2066125f`, and init discards it. It becomes plain stdcall `(a, b)`. It returns the previous word on no movement and the refresh result otherwise.
- **`draw_flush` (`+0x18`):** neither caller reads the echo. MAIN `207f76d4` passes `L`. `207ed0c4` passes WINDOW `+0x1c`'s result: 0, 1 or a list pointer. A clean flush returns 0; a dirty one is unchanged.
- **`fan_draw` (`+0xa4`):** no retail caller was found outside the Linkage cell, so its eax input is unknown.
  - Its echo stays a retail-ABI adapter under `FS98_RETAIL_ABI`: the shim passes eax to the C body as an argument.
  - Native builds bind a C entry that passes `L`.
  - The C body takes the value as a parameter and reads no register.
- **Carry (`+0x60`, `+0x64`, `+0x7c`):** the carry comes from the C global `hg2d_palette_changed`.
  - No traced external consumer reads it: MAIN overwrites it at `207e8135`, and PANELS `100025b2/100025c4` and CONTROLS `20675b69` show no read.
  - Inside HG2D, select and force forward the carry from `+0x60`, and the load paths, including `+0x64` at `20731931`, overwrite it. Our C bodies call each other in C and carry `changed` as a value.
  - **Arity:** `+0x60` and `+0x64` take no arguments and end in a plain `ret`; `+0x7c` takes one and ends in `ret 4`. The `btl` thunks stay as retail-ABI output adapters under `FS98_RETAIL_ABI`, and non-retail builds bind the C bodies.

## Boundaries & Constraints

**Always:**
- **`src/hg2d/`:**
  - **Shims:** delete `EAX_ENTRY` and every `pushl %eax` shim listed above, except `fan_draw`'s, which moves under the gate. Each body becomes a plain stdcall C function with its retail arity (`ret N`), declared before it is registered. A slot keeps its existing `FS98_KEPT` wrapper, if it has one.
  - **Gating:** gate the three `btl` thunks under `#if defined(FS98_RETAIL_ABI)`.
    - `+0x7c` keeps its retail ECX/EDX wrapper, whose `pop`s and `ret` preserve the carry.
    - In the `#else` branch the slots bind `palette_refresh_body`, `palette_force_body` and `palette_select_body`, with matching arity.
    - Include the ABI header ahead of `hg2d_palette.inc`.
    - Keep the `hg2d_palette_layout` export.
  - **Comments:** each explicit value gets a one-line comment naming its callers, for example `/* MAIN and G3D enter with L in eax */`.
  - **Markers:** HG2D-2's `RETAIL BUG (kept)` mark moves to the new return in destroy and update. The entry text in `docs/retail-bugs.md` becomes "return `L`, the eax their retail callers pass, for an out-of-range handle".
  - **Unchanged:** nothing else changes, including the device and drawing asm (1.9f2, 1.9f3), `module_deinit`, `draw_depth_point` and `colour_convert`.
- **`tools/keep_entries.txt`:**
  - `colour_remap` becomes class `c`, and its thunk row is deleted.
  - `palette_select` stays `thunk-out`, now inside the gate.
  - The lint must still expand the retail configuration, and must report 0 `thunk-in`.
  - Run it with `--prior` set to the committed post-1.9e table, saved as `p19f1/keep_prior.txt`.
- **Harness:**
  - **Inputs:** in `tools/difftest/hg2ddiff.c` and its suites (`hg2d_palette_suite.inc`, `hg2d_init_suite.inc`, `hg2d_draw_suite.inc`, `hg2d_fan_suite.inc`), each service is entered with the eax its retail callers pass:
    - each side's own `L` for colour remap, update, `L`-seeded destroy and flush;
    - the handle for handle-seeded destroy;
    - a CHAIN-like heap pointer, and init's real add result (0 or -1), for the haze tick;
    - WINDOW's 0, 1 or a pointer for flush's second caller.
  - **What is compared, before any normalisation:**
    - **Exact checks:** invalid destroy and update against each side's own `L`, and the literal byte merge of a valid non-remap update and the word merge of colour remap. The stored remap word and layout's AX and image checks are kept.
    - **Masked:** only the discarded results, for handle-seeded destroy, no-movement haze and clean flush.
    - **Carry:** CF is checked per slot, with directed cache hits and misses.
  - **The model harness:** `tools/difftest/hg2dmodeldiff.c` replaces `0x2222` with retail's `L` or the handle. It compares retail HG2D with PANELS' model, not our HG2D, so it runs once on the revised harness: 20000 scenarios, 0 differ.
  - **Counters:** add paired counters of the branches actually reached, which must be non-zero at N=20000:
    - an invalid destroy entered with `L` and with a handle;
    - an invalid update;
    - a valid update, by the low-byte path and by the remap path;
    - colour remap;
    - layout;
    - carry 0 and carry 1;
    - a haze tick with no movement and with movement;
    - a clean flush and a dirty flush;
    - a rejected fan and an accepted fan. A rejected fan is tested with at least three distinct eax seeds, none equal to `L`, each of which must come back unchanged.
  - **Baseline first:** run the revised harness against the unconverted module first.
- **Breaks:** run `tools/hg2d_breaks.py 64 <family>` from frozen copies, on both trees with verdicts compared by name.
  - **Families:** `textures`, `colours` (which runs its finite sweep), `palette`, `drawing`, `initialization` and `fans`. That is 174 baseline mutations, about 8 minutes per tree.
  - **Expected changes:** a verdict change caused by the revised oracle, for example `haze early eax upper`, or `remap return width` if its high-word check changes, is recorded with its reason.
  - **Counted as a miss:** a counter or fixture failure, which exits 2.
  - Re-anchor the mutations on changed lines, each keeping its meaning. Every anchor must match once (`HG2D_AUDIT_ONLY=1`).
  - A mutation of a deleted echo is recorded as equivalent, with its reason.
  - Only a reported mismatch counts as caught.
- **Docs:** `docs/modules/hg2d.md` (the registers and the harness), `docs/retail-bugs.md` (HG2D-2), the register table in `docs/open-differences.md`, `docs/tools.md` (the counts) and `deferred-work.md`, where 1.9f1 is resolved.
- **Proof** (evidence in `~/openfs98-verify/p19f1`; wine under `flock ~/openfs98-verify/wine.lock`; light jobs; retail HG2D needs SEHFIX under wine):
  - **Difftests:**
    - **First, the focused suites:** at N=20000, run the suites touching these sites, on both sides.
    - **Then the full run:** `hg2ddiff-run` at N=20000, all 59 suites, 0 differ, against both the unconverted and the converted module.
      - Each run has an eight-hour outer limit and `HG2D_TIMEOUT` over 20000.
      - Per-suite operation totals must be equal, and every new counter equal and non-zero.
    - **Model harness:** `hg2dmodeldiff` once, 0 differ.
  - **Breaks:** as above, with zero unexplained verdict changes.
  - **Registers:** `tools/reg_contracts.sh` for HG2D on both trees must show valid runs and named findings equal to the baseline's, or each delta explained by a deleted unread echo.
    - The raw logs must show calls of each changed Linkage slot.
    - Layout and the CHAIN callback are outside the tracer, which wraps Linkage only. The directed difftest checks cover them.
  - **Flights:** `HG2D_FRAMES_ONLY=<HG2D's name> tools/frames_many.sh -` and `tools/frames_many.sh -`, on both trees with identical settings.
    - Every verdict must equal the baseline's.
    - No run may be invalid, FEW FRAMES or NONDETERMINISTIC.
  - **Build identity:** fresh baseline and candidate snapshots at one root (p19c pattern), with equal inventories.
    - Only HG2D's DLLs and objects, and the edited harnesses' executables and objects, may differ outside the three masks.
    - A staged HG2D copy must equal its own side's DLL.
  - **ABI-off probe:** MinGW with `retail_abi.h` emptied must build HG2D.
    - The DLL must have none of the removed symbols: `_palette_refresh_entry`, `_palette_force` and `_palette_select`, and the shim labels.
    - The `+0x60`, `+0x64` and `+0x7c` slots must point at the C bodies.
  - **Lints:** these must pass: `check_keep_entries.py --prior <1.9e table>`, `check_arena.py`, `check_div_asm.py`, `check_retail_bugs.py`, and `check_data_image.py --hash HG2D` on HG2D's DLL.

**Never:**
- Change any module but HG2D.
- Leave an eax read outside an `FS98_RETAIL_ABI` gate.
- Change the device or software-drawing register code.
- Change what any service does beyond these eax and carry values.
- Edit `AGENTS.md`, stage, or commit.

**Decided (2026-11-28, user):** `fan_draw`'s rejected-path eax echo stays a retail-ABI adapter under `FS98_RETAIL_ABI`, tested with distinct seeds, because its retail caller is unresolved. Native builds pass `L` explicitly.

**Decided (2026-11-29, user):** `+0x60` (palette refresh carry) and `+0xa4` (`fan_draw`) are never called in the register tracer's flights on either tree. Their coverage is the directed `hg2ddiff` checks: carry 0 and 1, and rejected and accepted fans, with equal non-zero counters on both trees. No in-game call is added.

</frozen-after-approval>

## Code Map

- **The eax shims:**
  - `src/hg2d/hg2d.c:156-164`: `EAX_ENTRY`, destroy and update, with the bodies at `:113-153`.
  - `hg2d_palette.inc:48-54`: colour remap.
  - `hg2d_palette.inc:57-116`: layout.
  - `hg2d_init.inc:2-40`: the haze tick; init calls it at `:53-54`.
  - `hg2d_draw.inc:376-381`: flush.
  - `hg2d_fan.inc:82-99`: fan.
- **Carry and slots:**
  - `hg2d_palette.inc:345-353`: the carry thunks.
  - `hg2d.c:214-221`: the `FS98_RETAIL_ABI` block.
  - `hg2d.c:251-284`: the slots, including `:267-272` for `+0x60`, `+0x64` and `+0x7c`.
- **The lint table:** `tools/keep_entries.txt:15-16,28-29`.
- **Harness:**
  - `hg2ddiff.c:42-59,224-239,260-320`.
  - `hg2d_palette_suite.inc:52-60,83-124,154-157`.
  - `hg2d_init_suite.inc:21-27,77-96`.
  - `hg2d_draw_suite.inc:499,690-694`.
  - `hg2d_fan_suite.inc:18-49`.
  - `hg2dmodeldiff.c:101-108,205-212`.
- **Baselines:** `docs/tools.md:186,365-366` (59 suites, about 5.5 h at N=20000). The model baseline is in `deferred-work-resolved.md:87`. Break families are listed in `docs/modules/hg2d.md:2061-2066`, and the anchors Codex flagged are `hg2d_breaks.py:44,62-68,88,142,1464,1545`.
- **Caller evidence:** `~/openfs98-verify/p19f/plan.out` and `audit.out`.

## Tasks & Acceptance

**Execution:**
- [ ] `tools/difftest/hg2ddiff.c`, suites and `hg2dmodeldiff.c` -- faithful eax, counters -- baseline run first.
- [ ] `src/hg2d/*` -- shims deleted, explicit values, carry gated.
- [ ] `tools/keep_entries.txt`, `tools/hg2d_breaks.py` -- rows, anchors.
- [ ] `docs/modules/hg2d.md`, `docs/retail-bugs.md`, `docs/open-differences.md`, `docs/tools.md`, `docs/implementation/deferred-work.md`.
- [ ] `~/openfs98-verify/p19f1/` -- the proof.

**Acceptance Criteria:**
- **No eax reads:** given the converted tree, when `grep -rn 'EAX_ENTRY\|entry_eax' src/hg2d/` runs, then the only match is `fan_draw`'s gated parameter. When `grep -rn 'pushl %eax' src/hg2d/` runs, then the only matches are in 1.9f2 and 1.9f3's device and drawing asm, each listed in the evidence.
- **ABI-off:** given the ABI-off probe, when HG2D builds, then it contains no `btl` thunk.
- **Difftests:** given both trees, when `hg2ddiff-run` at N=20000 and `hg2dmodeldiff` finish, then both report 0 differ with equal, non-zero counters.
- **Breaks, flights and registers:** given both trees, when the break families, flights and `reg_contracts` finish, then every verdict equals the baseline's or carries a recorded reason.
- **Build identity:** given both snapshots, when the comparison runs, then only allowlisted artifacts differ.

## Implementation Notes

- Started in parallel with 1.9e (user, 2026-11-28), from `7b76fef`, which lacks 1.9e. In this worktree the keep lint therefore reports 1 `thunk-in` (DYNAMIC's `dyn_frame`, which 1.9e removes), and `--prior` is `7b76fef`'s table. The 0 `thunk-in` check and the post-1.9e prior are rerun at integration, once 1.9e is in. Docs shared with 1.9e (`deferred-work.md`, `open-differences.md`, `retail-bugs.md`, `tools.md`, `keep_entries.txt`) are merged then too.

- **Proof notes (2026-11-29):**
  - The first `reg_contracts` runs ended as `NO-VERDICT` on both trees, because the queue's flight copies lacked `src/` and `fly_scripts.py` needs `src/controls/controls_table.inc`. After `src/` was copied in, the rerun (`p19f1/regs2-*.log`) has four valid flights per tree. Its findings equal the baseline's except `+0xb0` `BREAKS eax`, the deleted echo that PANELS' handle-passing sites discard.
  - STKITTS showed `match` and `match, no sound` in opposite directions across the four flight runs. That is `frames_many.sh`'s documented retry without sound, so it is rerun with `HG2D_FRAMES_NOSOUND=1` in both modes on both trees.
  - The revised model harness failed (12,452 of 20,000) only because the `k == 7` below-pool echo printed each side's own handle address. The original harness, in the main tree at `2167fa4`, whose HG2D and PANELS equal `7b76fef`'s, gave 20,000 scenarios, 0 differ.
  - The acceptance grep finds no `EAX_ENTRY` or `entry_eax`, because `fan_draw`'s gated parameter is named `rejected_result`. Its `pushl %eax` is the approved adapter, inside `#if defined(FS98_RETAIL_ABI)` (`hg2d_fan.inc:95`).
  - The Codex implementer's first queue rewrote `tools/hg2d_frames.sh` to drop its disposable-prefix `wineserver -k`. That line was removed from the queue before it ran, and the pristine script was restored in both flight copies.

  - **Final (2026-11-29):** `queue2.sh` passed every step. The model harness gave 20000 scenarios, 0 differ. N=1 textures and N=64 textures with colours gave 0 differ with positive counters. STKITTS without sound matched in all four runs. Integrated onto `2167fa4` with the shared docs and `keep_entries.txt` merged by hand. The keep lint with the post-1.9e prior reports 46 entries, 0 `thunk-in`, and the arena, divide and retail-bug lints pass (`p19f1/integration-lints.log`). Committed by the user as `3f5fbb4`.

## Spec Change Log

## Review Triage Log

- **Code review (Codex, three layers, 2026-11-29, `p19f1/code-review.out`):** 7 findings, all handled in one fresh Codex fix round (`p19f1/fix-round.out`) and these notes.
  - **1, high:** the model harness's raw echo. Fixed: a verified `=below`.
  - **2, low:** 0/0 coverage was possible in short runs. Fixed: the probes run at N=1, positive counters are required, and `colours scripts` is rejected.
  - **3, low:** HG2D-2's wording. Fixed in `retail-bugs.md` and `hg2d.md`.
  - **4, medium:** `+0x60` and `+0xa4` are unsampled in flights. Decided by the user: directed difftest coverage.
  - **5, medium:** STKITTS's sound setting. Rerun without sound.
  - **6, low:** the grep criterion and the fan adapter. Recorded above.
  - **7, low:** stale proof status in the docs. Updated.

## Verification

**Commands:**
- `N=20000 tools/ofs hg2ddiff-run` (with `HG2D_TIMEOUT` over 20000) -- expected: 59 suites, 0 differ.
- `python3 tools/hg2d_breaks.py <N> <family>` per family, from frozen copies -- expected: verdicts equal by name.
- `python3 -B tools/check_keep_entries.py --prior <1.9e table>` -- expected: 0 `thunk-in`.
