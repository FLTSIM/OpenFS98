- source_spec: spec-1-2b-verify-baselines-through-cmake.md
  summary: Open break coverage found by the CMake re-verification (PANELS' 12 mutants missed at N=3000; SIMSUI init-far and char-digit-end; MAIN open-id/open-answer and G3D plane-facet-skip crashing). Not caused by the port.
  evidence: docs/remaining-work.md "Open from the CMake re-verification"; logs in ~/openfs98-verify/p3-results (panels-breaks-3000.log, simsui-3-2000.log, simsui-probe2.log).

## Deferred from: code review of spec-1-2-cmake-targets-for-every-tools-md-target.md (2026-11-19)

- source_spec: spec-1-2-cmake-targets-for-every-tools-md-target.md
  summary: Break runners other than the nine already fixed (WINDOW, WINMSG, REALITY, ANALYSIS, MPCHAT, HOST, G3D, PANELS, CONTROLS) may still count a harness crash as a caught break.
  evidence: Unverified; read each remaining tools/*_breaks.py verdict test.
  resolved in code: Cleanup 5a (2026-12-10) -- every Python verdict judges one invocation by exit 1 and a whole-line harness record (`tools/break_verdict.py`, checked by `tools/check_break_verdicts.py`); the published counts stay until the strict-count reruns below.

## Deferred from: Story 1.4, slice 1 (WINMSG and MPCHAT data decompiled, 2026-11-19)

- source_spec: `docs/implementation/spec-1-4-module-data-decompiled-no-raw-dumps-in-git.md`
  summary: Every other module's data image is still a raw dump or is generated from `orig/` by a `tools/gen_*.py`. Later slices convert them and shrink the allowlist to empty.
  evidence: `tools/raw_dumps_allowed.txt` is the list (`python3 tools/check_raw_dumps.py` fails when an entry stops being an offender).
- source_spec: `docs/implementation/spec-1-4b-generators-reading-orig-and-world-tables.md`
  summary: The 14 remaining `gen:` entries after slice 13 (45 before slice 4, 34 before slice 5) in `tools/raw_dumps_allowed.txt` still need converting. Slice 4 moved the seven `*_runtime` scripts, `gen_host_resources` and `gen_main_bitmap` to `resource:`; `gen_options_tables` and `gen_sim_tables` are retired.
  evidence: `gen:` by module -- ACONTAIN, ADVDRV, ANALYSIS, ATC, BOOSTER, CONTROLS, DEMO, DYNAMIC, FACIL, FE, G3D, LANDME, PANELS, REALITY, SOUND, WEATHERM, WINDOW: `gen_<m>_data.py`; HOST: `gen_host_data` (also pins the reference `FLTSIM98.EXE` by SHA-256 for the host build), `gen_host_rt_tables`; MAIN: `gen_main_data`; MULTIP: `gen_multip_data`; SIM1: `gen_sim1_data/native`; SIMSUI: `gen_simsui_native` (embeds retail `.data` into `bin/`), `gen_simsui_tables`; MDLs and gauges: `build_mdls`, `gen_mdl_crash`, `gen_gauges`; test DLLs: `gen_warning_data`, `gen_suction_data`.
- source_spec: `docs/implementation/spec-1-4c-retail-table-generators.md`
  summary: One tables generator stays because another script reads it: `gen_simsui_tables` (`gen_host_rt_tables.py:40` imports helpers). `gen_options_tables` and `gen_sim_tables` were retired in slice 4, with the table halves of their readers.
  evidence: `gen_simsui_tables` goes later, together with `gen_host_rt_tables` and its `host_rt_rdata.inc` dump. `gen_sim1_native`, `gen_gauges`, `build_mdls` and `gen_mdl_crash` put retail data into `bin/` and stay `gen:` for the dump slices.
- source_spec: `docs/implementation/spec-1-4d-runtime-and-resource-generators.md`
  summary: With the image checks removed from the resource: scripts, a pressing whose dialogs or other resources differ from the reference builds without error against the vtable and message-map tables committed for the reference image, and would fail only at run time.
  evidence: maybe-false, medium if true. Owned by Story 7.1 (its resources AC now names the committed tables); method and known facts in docs/building.md, "Resources from another pressing". The November pressing rebuilt MAIN (gen_main_bitmap) and FLTSIM98.EXE (gen_host_resources, still guarded by gen_host_data's pin). Settle it with tools/pressing_catalogue.py compare. If resources differ, add a per-module resource-hash check that names the pressing.
- source_spec: `docs/implementation/spec-1-4f-window-acontain-dynamic-data.md`
  summary: WINDOW's masks and code tail (retail keeps them in `.text`; ours is a `.rdata` copy) have no retail oracle other than s14 identity and `windowdiff`. `gen_window_data.py` checks retail against its own literals, not against the typed C in `window.c`.
  evidence: `gen_window_data.py` still asserts retail's masks, zero block and pitch words against its own literals, but not against the typed C in `window.c`; the tail is copied from retail at build time.
- source_spec: `docs/implementation/spec-1-4f-window-acontain-dynamic-data.md`
  summary: Guard part RESOLVED by slice 8 (`tools/ofs data-images` and the per-build `--hash` check; a changed table now fails the build). STILL OPEN: the symbol-per-slot pointer check, because our DLLs carry no symbols. HG2D (`--mixed`) adds 40 unlisted zero code slots (+0x3c, +0x40, +0x50..+0xf4 apart from the listed +0xc4..+0xd0) that DllMain sets in C, and 112 raw retail code addresses kept as values; both pass the check unchecked. check_data_image.py zeroes relocated slots on both sides, so a swapped handler in DYNAMIC's 68-slot dispatch table, or a wrong Linkage, reader or handler pointer in any converted module, passes it. CONTROLS (44 of its 70 slots are listed in `controls_pointers.inc`, the rest are set in C) and SOUND (its pointers are static, all ours) have no `ptrs=` list and stay under this check too. Extend the planned `tools/ofs data-images`: resolve each of ours' relocated pointers to its symbol, and compare the symbol for each slot against a committed map of retail address to handler name. Alternatively, run the module difftests in the normal verification path.
  evidence: today's tables are proven by whole-DLL identity with the pre-slice build, whose generators asserted them; nothing guards a later edit except the difftests.

## Deferred from: Story 1.4, slice 7 (ANALYSIS, REALITY, LANDME and ATC data decompiled, 2026-11-20)

- source_spec: `docs/implementation/spec-1-4i-facil-multip-fe-data.md`
  summary: `src/fe/fe_bands.inc` (256 latitude-band edges and 257 cosine-like steps, typed u32) is allowlisted as data because no exact formula is known. Either derive a formula that reproduces both tables bit for bit, or confirm they stay data, then settle the allowlist entry.
  evidence: slice 9 decision (the user chose committed and allowlisted); `docs/implementation/spec-1-4i-facil-multip-fe-data.md`.

## Deferred from: Story 1.4, slice 11 (ADVDRV, SOUND, PANELS and CONTROLS data decompiled, 2026-11-20)

## Deferred from: Story 1.4, slice 12 (NUMERIC and UTIL data decompiled, 2026-11-20)

- source_spec: `docs/implementation/spec-1-4l-numeric-util-data.md`
  summary: The cos/asin/atan tables are still numbers (`src/util/util_trig.inc`) because C99 cannot evaluate them in a static initialiser. The latitude-circle table (78 entries) has no exact formula. Regions still undescribed, typed as words: UTIL +0x5ae (2 bytes), +0x6ec..+0x700 and +0x780..+0x7e8; NUMERIC +0x158..+0x198 (eight 64-bit words, unread by our code).
  evidence: slice 12; each is marked "meaning not yet known" in `src/util/util_math.c` and `src/numeric/numeric.c`.
- source_spec: `docs/implementation/spec-1-4n-g3d-data-strict-mixed.md`
  summary: Revisit HG2D's `U8` regions (`src/hg2d/hg2d_image.inc`: glyph bitmaps, byte ramps, tables marked "meaning not yet known") the way G3D's image was typed in slice 14: by structure (names, counts, dwords, words, instruction lines) rather than by width alone. G3D's remaining untyped regions (the scenery models +0x4f22..+0x64d2 and the tails after the two programs, written as words) wait for their meaning.
  evidence: slice 13 review finding 8; slice 14 left HG2D untouched by its frozen intent.
- source_spec: `docs/implementation/spec-1-4n-g3d-data-strict-mixed.md`
  summary: Prove that each `cset=` slot is installed at attach (the symbol-per-slot check deferred from slice 6 now covers G3D's 22 and HG2D's 40 `cset=` slots).
  evidence: slice 14 code review; `cset=` proves only that the slot is zero in the image, so deleting its assignment in C passes.
- source_spec: none
  summary: Parallel verification, what is left after verifier slots and `-j N` (the break runners' worker pool, `BREAK_JOBS`, exists too): each runner should mutate its own tree copy, never the tree it was started from. Runner work waits for slice 6b0, which edits the runners.
  cleanup 7: G3D's private path now uses isolated trees and restores the caller's staged DLL after workers stop. See the migration item below.
  evidence: Story 1.3's Baselines run (p13) took about 44 h serially; the p13 leftover `sim1r-breaks` mutant (found 2026-11-21) is now stopped by `cmake_verify.py`'s tree guards (spec-cleanup-3b), but a runner killed at a timeout still leaves its mutant in a tree it was started from.
  evidence: cleanup 6e6 audit (2026-12-14): the SIGTERM half is resolved (`tools/break_select.py`'s `exit_on_sigterm`, `tools/check_runner_sigterm.py`; the six straight-line write-backs in `tools/window_breaks.py`, `tools/winmsg_breaks.py`, `tools/mpchat_breaks.py`, `tools/host_breaks.py`, `tools/main_breaks.py` and `tools/g3d_breaks.py`'s serial lane now run in `finally` blocks; see `docs/implementation/deferred-work-resolved.md`). 90 of the 91 runners still write inside the tree they were started from (only `tools/multip_breaks.py` writes entirely under `/tmp`): 2 in place under `src/` (`tools/gauge_breaks.py`, `tools/sim1r_breaks.py`, both restored in a `finally`; gauge also stages `bin/gauges-all/Gauges/`), 9 staging a shared binary (`tools/analysis_breaks.py`, `tools/controls_breaks.py`, `tools/g3d_breaks.py`, `tools/host_breaks.py`, `tools/main_breaks.py`, `tools/mpchat_breaks.py`, `tools/reality_breaks.py`, `tools/window_breaks.py`, `tools/winmsg_breaks.py`), and 79 copying a mutant into `bin/...` or a per-run work dir inside it (`tools/alerts_breaks.py`, `tools/alerts_object_breaks.py`, `tools/alerts_ui_breaks.py`, `tools/flights_breaks.py`, `tools/gauges_breaks.py`, `tools/help_breaks.py`, `tools/help_ui_breaks.py`, `tools/hg2d_breaks.py`, `tools/host_rt_breaks.py`, `tools/mdl_breaks.py`, `tools/mdl_crash_breaks.py`, `tools/mdl_module_breaks.py`, `tools/mpchat_ui_breaks.py`, `tools/mpdialog_common_breaks.py`, `tools/mpdialog_construction_breaks.py`, `tools/mpdialog_create_failure_breaks.py`, `tools/mpdialog_exception_breaks.py`, `tools/mpdialog_retained_breaks.py`, `tools/mpdialog_review_breaks.py`, `tools/mpdialog_ui_breaks.py`, `tools/options_breaks.py`, `tools/panels_breaks.py`, `tools/sim1_air_breaks.py`, `tools/sim1_breaks.py`, `tools/sim1_state_breaks.py`, `tools/sim_breaks.py`, `tools/sim_ui_breaks.py`, `tools/simsui_breaks.py`, `tools/views_breaks.py`, `tools/views_ui_breaks.py`, `tools/world_advanced_core_breaks.py`, `tools/world_advanced_life_breaks.py`, `tools/world_advanced_native_breaks.py`, `tools/world_airport_breaks.py`, `tools/world_airport_life_breaks.py`, `tools/world_airport_native_breaks.py`, `tools/world_booster_breaks.py`, `tools/world_booster_life_breaks.py`, `tools/world_booster_native_breaks.py`, `tools/world_breaks.py`, `tools/world_cache_breaks.py`, `tools/world_cache_life_breaks.py`, `tools/world_cache_native_breaks.py`, `tools/world_complexity_breaks.py`, `tools/world_complexity_init_breaks.py`, `tools/world_complexity_life_breaks.py`, `tools/world_complexity_native_breaks.py`, `tools/world_copy_breaks.py`, `tools/world_copy_life_breaks.py`, `tools/world_copy_native_breaks.py`, `tools/world_dynamic_breaks.py`, `tools/world_dynamic_init_breaks.py`, `tools/world_dynamic_life_breaks.py`, `tools/world_dynamic_native_breaks.py`, `tools/world_facilities_breaks.py`, `tools/world_facilities_life_breaks.py`, `tools/world_facilities_native_breaks.py`, `tools/world_files_breaks.py`, `tools/world_files_life_breaks.py`, `tools/world_files_native_breaks.py`, `tools/world_init_breaks.py`, `tools/world_life_breaks.py`, `tools/world_list_breaks.py`, `tools/world_list_life_breaks.py`, `tools/world_list_native_breaks.py`, `tools/world_position_breaks.py`, `tools/world_position_life_breaks.py`, `tools/world_position_native_breaks.py`, `tools/world_priority_breaks.py`, `tools/world_search_breaks.py`, `tools/world_search_init_breaks.py`, `tools/world_search_life_breaks.py`, `tools/world_search_native_breaks.py`, `tools/world_time_breaks.py`, `tools/world_time_native_breaks.py`, `tools/world_ui_breaks.py`, `tools/world_wareas_breaks.py`, `tools/world_weather_breaks.py`, `tools/world_weather_native_breaks.py`; the full 91-row audit table is in the cleanup 6e6 handoff, `/home/steve/openfs98-verify/cleanup6e6/implementer.md`).
- source_spec: `docs/implementation/spec-1-4o-main-data.md`
  summary: MAIN's `main_image.inc` types only the ImportTable, Linkage, month and season tables and the situation records by structure; the rest (menus, dialogs, strings and state, about 30 kB) is typed words marked "meaning not yet known". Describe them as the slices that read them settle their layout. The `tail=` window's retail-relocation allowance (the spec asked for none overlapping; retail's code there has 2,309) can tighten once the tail goes.
  evidence: slice 15 implementation.
- source_spec: `docs/implementation/spec-1-4o-main-data.md`
  summary: Prove that MAIN's 47 `cset=` Linkage slots are installed by `main_install()`, and that each module's compiled pointer arrays (`data_pointers`, `retail_linkage`) match the checked `.inc`. This extends slice 14's install-proof entry to MAIN.
  evidence: slice 15 code review; `cset=` checks only that the slots are zero in the image.
- source_spec: `docs/implementation/spec-1-4o-main-data.md`
  summary: Type more of `src/main/main_image.inc` by structure:
    - the radio retuning records, using `radio_retune()`'s layout;
    - the clock and other dialog descriptors, using `main_clockdlg.inc` and `main_dialogs.inc`.

    Until then, relabel those regions "layout known, not yet typed".
  evidence: slice 15 code review.
- source_spec: `docs/implementation/spec-1-4p-host-data.md`
  summary: Check whether `gen_host_resources.py` (which reads `orig/FLTSIM98.EXE` in the `OPENFS98.EXE` build step) gives the same resources from another pressing. Add a pin or a pressing-independent check if it doesn't.
  evidence: slice 16 code review. `gen_host_data.py` used to stop the build on any EXE but the reference; now only `host-rt-tables-check` and the image headers name the reference sha256.
- source_spec: none
  summary: Story 1.4 slice 18d: `tools/gen_window_data.py` (WINDOW's .text tail for WIN-2) stays a `gen:` build step, as the user chose in slice 6, until WIN-2 is fixed at porting.
  evidence: split from slice 18 on 2026-11-22; revisit only with the user.
- source_spec: `docs/implementation/spec-1-4u-mdl-data.md`
  summary: Story 1.4's "only resources from orig/ at build time" rests on self-declared `resource:` lines in `tools/raw_dumps_allowed.txt`; add an automated check that builds the converted modules against a copy of `orig/` with their `.data`/`.rdata` overwritten and asserts identical outputs (done by hand for the MDLs in slice 18c).
  evidence: cleanup 6e7 (2026-12-14): `tools/check_resource_scripts.py` ran all 17 `resource:` scripts against real and scrubbed copies of `orig/` (headers, the resource tree, the export and relocation directory ranges kept, every other byte 0xA5) and compared their outputs: 13 resources only, 4 reads more (gen_gauges.py, gen_simsui_native.py, gen_suction_data.py, gen_warning_data.py), 0 not runnable standalone; the per-script table and the reads-more analysis are in ~/openfs98-verify/cleanup6e7/implementer.md.

- source_spec: `docs/implementation/spec-1-4-module-data-decompiled-no-raw-dumps-in-git.md`
  summary: `tools/ofs main-dialogs` is flaky: its control dump lists a dialog's child pages in z-order, so Display options' (0x1409) pages can come out in another order, and the Time of day combo (0x1301) differs when retail and ours start on either side of sunrise.
  evidence: 4 runs of the unchanged 1.4 tree on 2026-11-23/24 (~/openfs98-verify/p14-results, p14, md-bisect/): two failed on the page order in the cancel pass (same controls and text, one page block moved), one on Time of day (retail 06:25 Night, ours 06:35 Day), one passed. A swapped-in 1.3 SIMSUI.DLL differed only in its export timestamp. `tools/drive/fsdialogs.c:588` lists children with EnumChildWindows (z-order). Fix: list a dialog's top-level child pages in a fixed order (e.g. by their first control's id), and mask the Time of day combo as the hour and minute edits are masked (`tools/main_dialogs.sh`).

## Deferred from: Story 1.7 (the module ABI headers are 32-bit, 2026-11-24)

- source_spec: `docs/implementation/spec-1-7-the-module-abi-headers-are-32-bit.md`
  summary: `FS98_W` (the wide-literal macro) is not in `abi.h`: `u""` literals need C11 and the project builds `-std=c99`. Only `FS98_WCHAR` is added; the literal API belongs to the Win32 headers' story.
  evidence: spec Boundaries, `abi.h`.

- source_spec: `docs/implementation/spec-1-7-the-module-abi-headers-are-32-bit.md`
  summary: Not converted, and listed here for the stories that migrate them: `host_runtime.h`, `keep.h` (its wrappers are gated by `FS98_RETAIL_ABI` since Story 1.9a; conversion is 1.9b-e), the rest of `numeric.h`, and modules' private struct copies (FE's harness `struct fs98_import` in `tools/difftest/fediff.c`, SLEW's private UTIL typedefs and export layouts, GLOBAL's private export layout, SIM1's `uintptr_t linkage[15]`). SIM1's embedded `fs98_import` array does change through the header. MinGW i686 accepts `(fs98_code)(uintptr_t)func` in a static initialiser and x86-64 GCC rejects it, so those tables need another form at migration.
  evidence: spec Boundaries, "The other users" and "Never".

- source_spec: `docs/implementation/spec-1-7-the-module-abi-headers-are-32-bit.md`
  summary: The retail-only bridge (`fs98_host_<name>_call`, `FS98_HOST_SLOT`) and the direct `(uint8_t *)(uintptr_t)x.link` / `(fs98_addr)(uintptr_t)p` casts at converted fields hold only for retail address words; native handle registration (AD-17) and `fs98_call` are Story 1.8's, and the bridge is removed module by module there.
  evidence: spec Boundaries, "The retail bridge".

- source_spec: `docs/implementation/spec-1-8-every-module-uses-the-shared-arena-h.md`
  summary: Remove Story 1.7's retail-only bridge in a story of its own, not in Story 1.8 (user's decision, 2026-11-24; this supersedes the 1.7 entry above that says 1.8 removes it). That means the `fs98_host_<name>_call` types, `FS98_HOST_SLOT`, the `fs98_import` union's pointer view with `FS98_LINK()`, `FS98_RETAIL_PTR`, and the modules' local `CALL` slot loads. The 365 `FS98_HOST_*` call lines in 14 files must pass `fs98_handle()` addresses and call through `fs98_call`, or through a native dispatch once AD-17's handles exist. It is needed before Epic 3's native i386 build.
  evidence: Story 1.8 spec review; the user chose to defer it because the rewrite is story-sized and would make more 1.8 slices change bytes.

- source_spec: `docs/implementation/spec-1-8-every-module-uses-the-shared-arena-h.md`
  summary: The arena lint (`tools/check_arena.py`) covers `src/` only, by the user's decision. The difftest harnesses in `tools/` keep their 1,293 `(uint32_t)(uintptr_t)` casts, since they run under wine on real host pointers. If Epic 3 runs harnesses natively against the arena, they need their own conversion.
  evidence: Story 1.8 scope question, 2026-11-24.

- source_spec: `docs/implementation/spec-1-8b-controls-panels-gauges-use-arena-h.md`
  summary: CONTROLS, PANELS and the gauges keep address-to-pointer and callback conversions (`(uint8_t *)(uintptr_t)`, `(const char *)(uintptr_t)(D + ...)`, `(fn *)(uintptr_t)` slot and callback loads, the gauges' `(panel_one)(uintptr_t)panel_service(...)` and `GAUGE_PANELS`), Win32 handle conversions and the `CALL`/`SVC`/`COM` slot loads. They hold only on i386 and are for the story that needs them off i386 (with the bridge removal above). The reverse-cast inventory is 43 after this slice (52 before).
  evidence: Story 1.8 slice 2 spec, "Reverse conversions".

- source_spec: `docs/implementation/spec-1-8b-controls-panels-gauges-use-arena-h.md`
  summary: The panels and gauges break runners' verdicts cannot supply the spec's acceptance fallback ("caught means the harness's mismatch exit with N differ non-zero, never a crash, timeout or guard exit") as written. `panels_breaks.py` counts a watchdog hang (exit 4) and a timeout as caught, and its unit mode runs 400 vectors whatever N is (PANELS RESOLVED 2026-11-30 by Story 1.10b2: strict, with the 400 printed as pinned); `gauges_breaks.py` (warning and suction) runs a fixed 100. A later slice that needs a mutant's verdict compared at N=20000 must first give these runners the strict test and an N that reaches the harness. Slice 2 did not need the fallback: every output and mutant was byte-identical.
  evidence: Story 1.8 slice 2 review.

- source_spec: `docs/implementation/spec-1-8c-window-winmsg-mpchat-use-arena-h.md`
  summary: WINDOW, WINMSG and MPCHAT keep the same kind of retained reverse conversions as slice 2's entry: address-to-pointer and callback conversions (WINDOW's `(fn *)(uintptr_t)` slot loads in `CALL`, the `paint_fn` call and the call through `eax` in the eye code; MPCHAT's `WND(a)` Win32 handle conversion and its `HINSTANCE` casts; WINMSG's `CALL` and `CharNextA` operands), plus the `CALL` slot loads. Only the private access macros (8) and MPCHAT's `PTR`/`STR` bodies (2, now `fs98_ptr`) left the inventory: 43 to 33.
  evidence: Story 1.8 slice 3 spec, "Reverse conversions".

- source_spec: `docs/implementation/spec-1-8c-window-winmsg-mpchat-use-arena-h.md`
  summary: Pre-existing runner defects found and fixed in this slice: `winmsg_breaks.py` never ran `word-empty`, `split-fits` and `close-title` (their anchors sat across retail-bug comments, 61 of 64 ran), and `mpchat_ui_breaks.py` did not build since Story 1.7 (it copied `linkage.h` and `host.h` but not the `abi.h` they include). The WINMSG and MPCHAT UI break counts in `docs/tools.md` and the module docs predate this and were not re-run.
  evidence: Story 1.8 slice 3, runner `--build-only` work.

- source_spec: `docs/implementation/spec-1-8d-host-uses-arena-h.md`
  summary: HOST keeps its address-to-pointer conversions (`(T *)(uintptr_t)` in `host.c`, including `host.c:1242`, the Win32 handle and callback casts) and the cursor's outer `(uint8_t *)(uintptr_t)(...)` in `host_rt_cursor.c`. Only `host.c`'s private `M8`/`M16`/`M32` left the inventory: 33 to 30.
  evidence: Story 1.8 slice 4 spec, "Reverse conversions".

- source_spec: `docs/implementation/spec-1-8d-host-uses-arena-h.md`
  summary: Pre-existing runner defect fixed on both sides: `host_breaks.py` never ran `ab-ret`, `sd-stop`, `vw-rows-skip`, `vw-block-grow`, `tx-font0`, `tt-right` and `tt-dup` (retail-bug comments sit inside their anchors; 498 of 505 ran). The 505 count in `docs/tools.md` predates the repair.
  evidence: Story 1.8 slice 4, runner anchor work.

- source_spec: `docs/implementation/spec-1-8f-main-uses-arena-h.md`
  summary: Story 1.8 slice 6b: FLIGHTS, MPDIALOG and WORLD convert to arena.h (12 casts; their DLL recipes, difftests and break runners need `-Iinclude`, the runners `--build-only`, and FLIGHTS' anchors that hold the literal cast are repaired).
  evidence: slice 6 (MAIN + English dialogs) split into four at its Checkpoint 1 (2026-11-25): about 15 recipes and 12 runners need work, too much for one spec.

- source_spec: `docs/implementation/spec-1-8f-main-uses-arena-h.md`
  summary: Story 1.8 slice 6c: OPTIONS converts to arena.h (27 casts across six files; `options_breaks.py` needs `-Iinclude`, `--build-only` and its 11 anchor lines that hold the literal cast).
  evidence: as above, split from slice 6 on 2026-11-25.

- source_spec: `docs/implementation/spec-1-8f-main-uses-arena-h.md`
  summary: Story 1.8 slice 6d: SIMSUI converts to arena.h (13 casts across five files; its per-unit, native and image compiles, `simsuidiff` and `simsui_breaks.py` need `-Iinclude`, the runner `--build-only`, and anchor `dib-valid-low`).
  evidence: as above, split from slice 6 on 2026-11-25.

- source_spec: `docs/implementation/spec-1-8f-main-uses-arena-h.md`
  summary: Pre-existing defect, repaired in slice 6a: MAIN break anchors `session/create-fail` (`main_kneeboard.inc`) and `spot/main-cmp1` (`main_spot.inc`) matched nothing at HEAD, because Story 1.5 put a RETAIL BUG and a `Not reproduced` comment inside them; their `main_breaks.py` counts since then never ran them. The anchors now take in the comment; the mutations are unchanged.
  evidence: `--build-only` on the HEAD tree without the repair reports both as not unique; slice 4 repaired its anchors the same way.

- source_spec: `docs/implementation/spec-1-10a-divide-helpers-match-the-host-filter.md`
  summary: Story 1.10c: the six modules with private C saturating divides move onto `include/fs98/divide.h`: SIM1 (`sim1_internal.h:53-100`, about 25 uses), HG2D (7 `.inc` sites, keep `hg2d_affine`'s `*2`), G3D, WINDOW (WIN-1), CONTROLS and MAIN (MAIN-10 sites). The proof is byte identity where the code is unchanged and difftests elsewhere; break anchors inside replaced helpers are repaired.
  evidence: as above, split on 2026-11-25.

- source_spec: `docs/implementation/spec-1-10a-divide-helpers-match-the-host-filter.md`
  summary: The divide filter (`0x4119a0`, ours in `src/host/runtime/host_rt_divide.c`) reads a narrow (byte or word) memory divisor as a whole dword, so a divisor at the end of a readable page makes the filter itself fault; this is not in `docs/retail-bugs.md` and dividediff pads it away.
  evidence: Codex review of 1.10a (blind layer); the filter's read at about `host_rt_divide.c:111`; settle by a guard-page case against retail's filter, then log it as a retail bug if both fault.

- source_spec: `docs/implementation/spec-1-10b1-fe-dynamic-advdrv-booster-divides.md`
  summary: RESOLVED 2026-11-30 (`docs/implementation/spec-1-10b2-panels-divides.md`; the wrappers and `edges_24` call `divide.h`, the three reciprocals are PANEL-DIVIDE-DISP8 (fixed, not kept), retail has 42 divides (the spec's 39 undercounts the wrappers' 36), all reached by `panelsdiff directed`, and `tools/div_asm_allowed.txt` keeps only DEMO's row; the first proof queue, 2026-12-01, failed one check: break `e_cda0:5610:const7`, caught before, crashed after, because a jump into the harness's arena ran on as code until the stack ran out, so the harness now turns DEP on, and the fix round's rerun and its result are in the spec's notes). Story 1.10b2: PANELS' divides onto `divide.h`. That covers its asm wrappers `pn_idiv64`/`pn_div`/`pn_idiv`/`pn_imod` (`src/panels/panels.c:72-107`, `pn_imod` returns a signed remainder via a temporary), its faulting C divides (at least `edges_24`'s six, `panels.c:2591,2632,2683`, retail signed divides `0x10006c1e`-`0x10006c90`; audit the rest), and three DIVIDE-DISP8-UNSIGNED sites, retail `idiv [ebp-0x3c/-0x14/-0x6c]` at `0x1000419d`, `0x100044bc` and `0x100048cd` (the reciprocal `1:0 / d`, d from `MUL16(xs, ys)`). User's decision (2026-11-25): those three are fixed, not kept, with ours using the true divisor's sign and one new register id. The harness repair is our filter, with an independent fixed-rule override keyed by RVA and opcode bytes at those VAs (guarded raw read; an observed raw-vs-fixed delta required at each). Also: the `allpaneldiff.exe`/`gaugespanelsdiff.exe` modes load rebuilt PANELS under both names and need their own fault policy, rerun against their baselines (gauges-panels-run's 0/1000 since Story 1.4z; the 143/1000 once noted here predates it); and `panels-breaks` `--cases` keys on line numbers, so remap and freeze cases under the strict verdict before converting. Then shrink `tools/div_asm_allowed.txt`.
  evidence: 1.10b split by module on 2026-11-25 after two Codex spec rounds (blockers each time); the full draft's findings are in this entry and the next.

- source_spec: `docs/implementation/spec-1-10b1-fe-dynamic-advdrv-booster-divides.md`
  summary: Story 1.10b3: DEMO's divides onto `divide.h`, matching retail (user's decision, 2026-11-25). The six `fault_div` call sites map to five retail instructions, all checked against the disassembly by Codex:
    - `demo.c:2192`, three `div ebx` at `0x206935ab/b5/bf`: `fs98_div32(sum_hi, sum_lo, estimate, NULL)`, the repair feeding add/rcr;
    - `2201`/`2205`, `div` at `0x206935d0`: `fs98_div32(estimate>>17, estimate<<15, dt, NULL)`, where `0xffffffff` is rejected at the `0x5dc00` cutoff;
    - `2232`/`2234`, `idiv [ebp-4]` at `0x20693637`: `fs98_idiv32((uint32_t)((int32_t)dz>>16), (uint32_t)dz<<16, dt, NULL)`, stored to GLOBAL `+0x2c8`;
    - `2240`, `idiv [ebp-4]` at `0x20693651`: `lo` is the wrapped 16-bit pitch delta `<<16`, `fs98_idiv32(sx(lo), lo, dt, NULL)`, AX stored to `+0x37c`; pitch overflows only at `INT_MIN/-1`, so test both signs with vertical speed;
    - `demo.c:~1736` (retail `div dword [edi+0x634]` at `0x20692f2f`, EDX 0): `fs98_div32(0, 0x640000, speed, 0)`, unconditionally.
    - The two `[ebp-4]` sites are DIVIDE-DISP8-UNSIGNED, fixed, not kept (user's decision), and get one new register id. `fault_div` goes; DEMO-10 becomes reproduced apart from them, and `docs/open-differences.md:119-125` goes. `demodiff`'s repair becomes our filter plus the override. Then empty `tools/div_asm_allowed.txt`, completing Story 1.10's AC with 1.10c.
  evidence: as above.

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: Pre-existing defect, repaired in slice 6b0: `world_ui_breaks.py`, `world_priority_breaks.py` (its `ui` suite) and 12 `world_*_native_breaks.py` (airport, booster, cache, complexity, copy, dynamic, facilities, files, list, position, search, weather) hard-coded 38 World units while `src/world/sources.txt` lists 45, so their DLL never linked (58 undefined references) and their counts in `docs/modules/world.md` could not be reproduced. They read `sources.txt` now. A repaired runner that misses a break would stop the slice and be logged, not changed.
  evidence: baseline link of the HEAD runner, 58 undefined references; `time`, `advanced` and `wareas` already read `sources.txt`.

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: Kept, not fixed: `mpdialog_ui_breaks.py` rebinds `flow` cumulatively in `run_suite` (the Browser timer, mouse and refresh-guard mutations are applied to the text the later `flow-browser-message-handlers` and `flow-browser-refresh-reentry-guard` cases build from), so those later cases carry the earlier mutations. Pre-existing, confirmed against HEAD's `run_suite` (the `browser_handlers` loop and the `flow = flow.replace(old, new, 1)` rebinding are in HEAD); slice 6b0 moved the code verbatim and the cases build the same bytes, so `flow-browser-refresh-reentry-guard` still inherits the timer and mouse-handler mutations. Fix: build it from pristine flow text, which changes that mutant and needs a wine rerun.
  evidence: `run_suite`, the `browser_handlers` loop, `flow = flow.replace(old, new, 1)`.

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: The WORLD weather and wareas harnesses still print the `UI DIFFER ownership` retail-side guard with exit 1, the same exit status as a real difference, so retail-side and fixture failures need a distinct exit status from the harness itself. The runner/verdict half of the original item is resolved (2026-12-13 audit): ownership is vetoed by `tools/break_verdict.py`'s `NativeLane` (`tools/break_verdict.py:145-155`) and both runners bind verdict lanes (`tools/world_weather_breaks.py:110`, `tools/world_wareas_breaks.py:165`); the ownership-only transcripts are tested to catch zero (`tools/break_verdict_manifest.py:313-316`). What stays open is the harness-diagnostics half, per-call-site ownership and retail/fixture exit statuses, tracked under Cleanup 5d below.
  evidence: audit 2026-12-13; `tools/difftest/worldweatheruidiff.c:43`, `tools/difftest/worldwareasuidiff.c:11` (ownership guard, exit 1); `docs/implementation/spec-cleanup-5a-runner-audit.md:93-95` (ownership call sites remain 5d).

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: Break lines that share a display must not run in parallel slots. The UI harnesses hang without a window manager under Xvfb, and `mpdialog_ui_breaks.py` hangs near flow case 203 under Xvfb even with one (its baseline never finished in 900 s; on a real display `:0` it passes in 21 s), so it needs a real display.
  evidence: ~/openfs98-verify/p18g0 (`w_ui` baseline idle 416 s on Xvfb, 11 s with metacity; `mp_ui` baseline 900 s timeout on Xvfb, 21 s on :0).

- source_spec: `docs/implementation/spec-1-8j-flights-mpdialog-world-use-arena-h.md`
  summary: Epic 6: the plain `(T *)(uintptr_t)x` casts left in FLIGHTS, MPDIALOG and WORLD. Fourteen are arena pointers: `mpdialog_flow.c` 517, 613-615, 629, 630, 632, 633, 742 (`char **`), 844, 846 and 875 (twelve), `mpdialog_session.c` 400 (`HELPINFO *`) and `world_search.c` 74. Two are `GetProcAddress` ordinals, not arena pointers, and must not become `fs98_ptr`: `flights_runtime.c` 283 and `mpdialog_runtime.c` 103 (the spec's line numbers 279 and 98 are for a different base).
  evidence: slice 6b converted only the banned `(uint32_t)(uintptr_t)` casts; the plain casts are not lint-banned.

- source_spec: `docs/implementation/spec-1-8j-flights-mpdialog-world-use-arena-h.md`
  summary: Spec defect found in slice 6b: the spec lists five FLIGHTS anchors to repair, but a sixth, `select-choose-itemdata`, anchors on `0);` at the end of the reverse-cast statement and cannot match once the call is wrapped in `fs98_ptr(...)` (its closing paren makes the text `0));`). It is repaired like the five, and its commutation check passes.
  evidence: `tools/flights_breaks.py:355`; `~/openfs98-verify/p18g/commute.py` covers all 502 cases.

- source_spec: `docs/implementation/spec-1-9a-retail-abi-gates-register-wrappers.md`
  summary: Story 1.9b, resolved as an audit only (2026-11-28, `docs/implementation/spec-1-9b-keep-entries-audit.md`): the 14 `include/fs98/keep.h` entries and HG2D's raw `FS98_ENTRY` have no C body to convert (12 only preserve registers or leave an argument in ecx; `palette_select` is a thunk-out; `colour_remap` and `dyn_frame` read a register), so `tools/keep_entries.txt` and `tools/check_keep_entries.py` pin them, in the build's lint. Its `src/util/` exclusion ended in Story 1.9c (UTIL's 31 rows joined the table). Story 1.9's own acceptance stays open (1.9d-e).
  evidence: Story 1.9 split at planning (2026-11-25, user's choice): slice survey in the 1.9a spec's Code Map.
- source_spec: `docs/implementation/spec-1-9a-retail-abi-gates-register-wrappers.md`
  summary: RESOLVED 2026-11-28 (`docs/implementation/spec-1-9c-util-keep-onto-keep-h.md`): UTIL's wrappers moved onto `keep.h` (new `FS98_ENTRY_NOPOP` for `rand`/`rand32`), all 31 slots bind through `FS98_KEPT`, and the lint covers `src/util/`; no register inputs exist and the C bodies were already explicit, so nothing needed converting; proof is whole-build byte identity. Original item: Story 1.9c: UTIL's private copy of the keep macros (`src/util/util_math.c:1646-1690`, `KEEP_ALL`/`KEEP_ECX_EDX` and raw `ENTRY_NAME` stubs such as `hypot`, plus `rand`/`rand32` at `:493-504`: 30 entries, selected in `util.c:59`; gated by 1.9a) moves onto `keep.h` and its entries take explicit values; it must also revisit the `src/util/` exclusion in `tools/check_keep_entries.py` (UTIL's entries join `tools/keep_entries.txt`, or the lint's scan stays out by design); proof by `utildiff-run` (6,452,880 comparisons), `utildiff-portable`, `reg_contracts.sh` and the flights.
  evidence: as above.
- source_spec: `docs/implementation/spec-1-9a-retail-abi-gates-register-wrappers.md`
  summary: RESOLVED 2026-11-28 (`docs/implementation/spec-1-9d-analysis-ecx-explicit.md`): ANALYSIS's ecx reads are explicit: `an_frame(a, b)` takes ecx from `a` (a CHAIN callback's entry ecx is its first argument) and returns `b`, the memset result is the constant 0, and a CHAIN add is followed by an explicit `ecx = 0` (exact below 65536 list entries; the bound is in ANA-3 and `open-differences.md`). `call2_ecx`/`call3_ecx` and the `_an_frame` stub are gone. The "follows DYNAMIC" note is closed: DYNAMIC's `_dyn_frame` is a Linkage slot, not a CHAIN callback, so its entry-ecx and CHAIN-add dependencies stay in 1.9e. Original item: Story 1.9d: ANALYSIS's ecx plumbing becomes explicit (`analysis.c:189-210`, `:399`).
  evidence: as above; `docs/modules/analysis.md:147-153`.
- source_spec: `docs/implementation/spec-1-9a-retail-abi-gates-register-wrappers.md`
  summary: Story 1.9e: gate under `FS98_RETAIL_ABI` and convert the other register-carrying families 1.9a left out (SIM1's inline wrappers in `sim1_native.c:73`, HG2D's texture EAX shims `hg2d.c:156` and draw/device entries `hg2d_draw.inc:383`, DYNAMIC's `_dyn_frame` thunk `dynamic.c:393`, FE's register-shifting wrappers `fe.c:3373`, CONTROLS' entry macros `controls.c:81`, MULTIP's tick shims `multip_tick.inc:113`), then audit and convert the other code that reads registers across calls: MAIN's `ecx`/`edx` globals (`main.c:83-84`, SAVE_ALL/RESTORE_ALL), G3D's (`g3d.c:81-82`), DYNAMIC's asm reads (`dynamic.c:337-352,500`), FE, HG2D's two `.inc` asm sites, MULTIP, SIM1, VIEWS' ftol; then the harness stubs and difftest assertions that expect register values. The two input thunks that 1.9b's table pins as `thunk-in` are explicit rows here: HG2D `colour_remap` (reads eax, `EAX_ENTRY`, HG2D-2) and DYNAMIC `dyn_frame` (reads ecx, DYN-5); `palette_select` is `thunk-out` but its carry result (the `btl` of `hg2d_palette_changed`) is still to be made explicit. Size unknown until the audit classifies which uses are contracts. **DYNAMIC's part is done (2026-11-28, see the next entry): its `_dyn_frame` thunk, its two ecx reads and the `dyn_frame` thunk-in row are gone; the rest of this list is split into Stories 1.9f-1.9j (the entries at the end).**
  evidence: Initial grep survey. The scalar HG2D items in this survey were taken up in 1.9f1 below.
- source_spec: `docs/implementation/spec-1-9a-retail-abi-gates-register-wrappers.md`
  summary: RESOLVED 2026-11-28 (`docs/implementation/spec-1-9e-dynamic-ecx-explicit.md`): DYNAMIC's two ecx reads are explicit. `dyn_frame` is a plain C function whose ecx starts at 0 (retail's entry ecx is MAIN's list-1 dispatch result, 0 or a heap pointer, which never ends a frame: at most 171 slices), and the CHAIN list-3 add is followed by an explicit `ecx = 0` (exact while the registering frame needs at most K slices; K is 15 in every flight that registers, `~/openfs98-verify/p19e/k.txt`; the bound is in DYN-5 and `open-differences.md`). `chain_add_ecx` and the `_dyn_frame` thunk are gone, the `dyn_frame` keep row is class c, and `thunk-in` rows are down to HG2D's `colour_remap`. `dynamicdiff.c` models MAIN's ecx, fills list 3 to K, cuts a registering frame's time to fit, and witnesses K and K+1 slices. Original item: the 1.9e list's DYNAMIC entries (`dynamic.c:337-352,393,500`; `fe_probe`'s asm at `:500` is FE's convention, 1.9h).
  evidence: as above; `docs/modules/dynamic.md`, `docs/modules/chain.md`.

- source_spec: `docs/implementation/spec-1-8h-options-uses-arena-h.md`
  summary: Epic 6: the plain `(T *)(uintptr_t)x` casts left in OPTIONS: `options_graphs.c:56`, `options_demo.c:89,118` (118 is the `(void *)(uintptr_t)0xcdcdcdcd` fill test, not an arena pointer), `options_keys.c:337`, `options_runtime.c:363` and `options_controls.c:349-351`.
  evidence: slice 6c converted only the banned `(uint32_t)(uintptr_t)` casts and the four `(uint8_t *)(uintptr_t)(uint32_t)` reverse casts; the plain casts are not lint-banned.

- source_spec: `docs/implementation/spec-1-10b1-fe-dynamic-advdrv-booster-divides.md`
  summary: Directed fixtures for the feasible retail divides of DYNAMIC and FE that the random vectors never reach (decided 2026-11-27: deferred; 1.10a's helper tests and the arithmetic review stand in). Each needs the raw-old, repaired-old and converted outcomes pinned. DYNAMIC (`0x206a....`, caller, what a fixture needs): `2bf1`, `2c17`, `2c3d`, `2c63` (`op_refuel`, `div [GLOBAL tank capacity]` for tanks 1 to 4: a refuel scenario in proportional mode (+0xc44 nonzero) that reaches the tank loop with that tank's capacity 0 and its room nonzero; `DYN_FORCE=capK` forces the capacity but its scenarios did not reach the loop, so the truck/meet steering of block `ncd+2` must be driven by hand); `185a` (`op_origin`, `0x10000:0 / S_M_TO_LON`: an origin latitude whose metres-to-longitude scale from UTIL is 0 or at most 0x10000); `1981` (`approach`) and `1c2e` (`op_turn`), both `idiv [S_LEFT]`: a program whose timer leaves `S_LEFT` 0 (or a quotient past 31 bits) while the timer still says time is left; `1ae0` (`ramped`, `idivw [esi+1]`): a ramped move whose program word is 0 on its first step, plus a variant with the word at the end of a readable page for the deferred 1.10a filter-read entry; `2469` (`op_to_aircraft`, `0x10000:0 / ecx`, `ecx = [ebx+0x44] * 0x6487e / 3`) and `2d5b` (`op_turn_to`, the same from the word at `[edi+0x2c]`): the player record field or object word 0; `35b3` (`op_circuit`, `div [S_SPEED_TO]`): a circuit whose eased target speed is 0. FE `0x206c2f7f` (`strength`, `sdiv32(0, range, ebx)`, `ebx` the 16-bit hypot): an aircraft exactly on a navaid (feed a VOR/ILS record's coordinates back as the position) with the repaired quotient `0x7fffffff` observed before the clamp to `0x7fff`.
  evidence: Codex reviews 2026-11-25/26, spec 1.10b1 "Manifest"; ~/openfs98-verify/p110b1/ctl-results/dyn-force-cap*.log.

- source_spec: `docs/implementation/spec-1-10b1-fe-dynamic-advdrv-booster-divides.md`
  summary: Unexplained: dynamicdiff scenario 14102 takes 11 retail faults with the pre-1.10b1 harness and 8 with the 1.10b1 harness (no hang, 0 differ retail against ours in both); the other 19,999 scenarios have identical fault and hang counts. Run alone (`DYNONLY=14102`) it hangs in both, so it could not be isolated; a harness address-space layout effect is suspected, not shown.
  evidence: ~/openfs98-verify/p110b1/ctl-results/dyn-oldharness.scen, dyn-raw.scen.
- source_spec: `docs/implementation/spec-1-8i-simsui-uses-arena-h.md`
  summary: Epic 6: the plain pointer casts through `uintptr_t` left in SIMSUI: 24 explicit `(T *)(uintptr_t)x` casts (`combo.c:156-159`, `listbox.c:154-157`, `check.c:113`, `textart.c:67,122`, `button.c:239,283`, `radio.c:111`, `tabs.c:52,397`, `dialog.c:441-443,475,481,483`, `text.c:95`, `groupbox.c:92`, `util.c:15`) and 14 `I32((uintptr_t)x, -8)` arguments (`check.c:113`, `textart.c:67,122`, `groupbox.c:89,92,107`, `button.c:283`, `edit.c:147,151`, `dialog.c:465`, `text.c:101`, `radio.c:111`, `font.c:184`, `tabs.c:462`), plus the image bias at `native.c:76`.
  evidence: slice 6d converted only the 11 banned `(uint32_t)(uintptr_t)` casts; the plain casts are not lint-banned, and SIMSUI's data is retail's window reached through `fs98_simsui_image`, not an arena image.
- source_spec: `docs/implementation/spec-1-9f1-hg2d-scalar-registers-explicit.md`
  summary: Story 1.9f1 implements the scalar register boundaries. Both full N=20000 hg2ddiff runs reported 59 suites, 0 differ, equal per-suite totals and 19 equal, non-zero paired counters. Breaks caught 173/174 on baseline and 173/173 on candidate. Baseline's `haze early eax upper` is equivalent because CHAIN reloads eax and init discards it. All four flight runs matched 74/74. The reg_contracts rerun findings agree except for `+0xb0 BREAKS eax`, the deleted echo that PANELS discards. The PANELS model harness gave 20000 scenarios, 0 differ, and so did the original harness at `2167fa4`. `+0x60` and `+0xa4`, which the flights never call, are covered by the directed hg2ddiff checks (user decision, 2026-11-29). STKITTS rerun with sound disabled matched on both trees in both modes. The post-1.9e keep lint reports 0 `thunk-in`.
  evidence: ~/openfs98-verify/p19f1/full-*.log, breaks-*.log, flights-*.log, regs2-*.log and the HG2D module notes.
- source_spec: `docs/implementation/spec-1-9g-main-registers-and-g3d-scale-repair.md`
  summary: Story 1.9g implements explicit MAIN ecx/edx values and the host divide repair at G3D `+0x44`. The two MAIN Linkage adapters remain at the retail boundary. G3D's register globals and ABI-off polygon caller are tracked below.
  evidence: Cross-build and anchor checks are local. The differential checkpoints are complete.
- source_spec: `docs/implementation/spec-1-9g2a-g3d-scale-and-native-dispatch.md`
  summary: Story 1.9g2a implemented the scalar `+0x40`/`+0x44` entries and the typed ABI-off `0x8c` destination. Full proof passed 2026-12-04 (`~/openfs98-verify/p19g2a/run.kHVs3y`): g3ddiff and MAIN natives at N=20000 0 differ on both trees, the ABI-off probe 0 differ, G3D breaks 55/64 caught on the candidate (the same 6 misses and 3 equivalents as the baseline, all 6 new cases caught), flights, Direct3D and G3D register contracts equal; retail MAIN and HG2D identical.
  Remaining slices after 1.9g2c: the remaining drawing, transform and mesh families, then queue, scene, CHAIN and removal of the register globals.
  ABI-off colour callback: The typed `+0x18`/`+0x1c` program entries and their explicit destination inputs remain deferred. Their current PE32 register adapters still take the starting EDI from the caller.
  Call-site trace: MAIN's stock draw at `207e83d0` uses G3D `+0x24`. G3D loads EDI from GLOBAL at `206e166b` before its internal program call at `206e167d`. The separate `+0x18` aircraft preview site is `207e1432`. The `+0x1c` sites at `207e7c7a`, `207e80f2`, `207e82b9`, `207e9cdd` and `207eaa06` carry GLOBAL. The sites at `207e9d40` and `207ea766` can carry an EDI with a replaced low word.
  Bytecode trace: Stock models `208023f8` and `20802712` reach colour operands `2080243c` and `2080278e` through texture opcodes at `20802422` and `20802774`. The other two operands at `20802674` and `208026e4` are covered by fixtures. There is no verified stock entry for them from the direct program call sites.
  evidence: `~/openfs98-verify/p19g2/plan.out`, `~/openfs98-verify/p19g2a/spec-review.out` and the smoke logs alongside the 1.9g2a queue.
- source_spec: docs/implementation/spec-1-9h1-fe-registers-explicit.md
  summary: RESOLVED (Story 1.9h1): FE's four register/stack cells (`+0x18`, `+0x40`, `+0x84`, `+0x88`) are retail-ABI adapters over C bodies that take their inputs explicitly; ABI-off builds bind plain C entries (no rotation, `+0x40`'s too-big read into `buf`, leftover word 1), and native DYNAMIC's `fe_probe` passes GLOBAL and the old block explicitly. The "natural carry-over unverified" note on FE-84/88-LEFTOVER is closed by Phase A's trace (`~/openfs98-verify/p19h1/phaseA-report.md`): the words are stack residue, not `+0x84`'s cursor. Original item: Story 1.9h, CONTROLS' entry macros and FE's register-shifting wrappers.
  evidence: split from 1.9e on 2026-11-28 (user chose "Split, DYNAMIC first"); 1.9h split on 2026-12-01 (FE first).
- source_spec: docs/implementation/spec-1-9h2a-controls-bridge-entries-explicit.md
  summary: RESOLVED (Story 1.9h2a): CONTROLS' `controls_xcall` bridge and its 19 entry stubs are retail-ABI asm under `FS98_RETAIL_ABI` (verbatim); ABI-off builds a typed C bridge (`t0..t8`, eax the return, ecx/edx 0, ebx/esi/edi kept) and 19 typed entries with retail's arity that zero the model; the zoom fallback AX is a fixed 0 ABI-off (CTL-10). The internal command register model stays. Original item: Story 1.9h2.
  evidence: split from 1.9h on 2026-12-01 (user chose FE first); 1.9h2 split into h2a and h2b on 2026-12-09.
- source_spec: docs/implementation/spec-1-9h2b1-demo-pair-and-event-context-explicit.md
  summary: RESOLVED (Story 1.9h2b1). DEMO-3 uses a typed first-command continuation for video `0x40` pairs, and DEMO-4 receives the pilot-event caller GLOBAL explicitly in ABI-off. DEMO init fails if the versioned companion cannot bind.
  evidence: The 2026-12-11 acceptance queue passed in `~/openfs98-verify/p19h2b/run.UUJKho` (`queue.done`). Retail ABI identity held for all 1,111 artifacts after masking the three approved PE fields. Directed checks on both trees passed `demo-40-pair` (148 variants, 0 differ), `demo-event-context` (122 calls, 0 differ) and all eight CONTROLS vectors, including 24 pilot contexts and 96 CHAIN variants with eight EDX pin observations and `0 moved` in clean EDX mode. Both N=20000 CONTROLS and DEMO difftests had 0 differ with equal coverage. The ABI-off probe passed (62 sites, 42 cells, 131 CD rows) and caught all nine mutations. The separate `fix-round.1jEFqb` caught seven additional runtime mutations, rejected five linked-edge mutations and rejected a synthetic register run with a missing verdict. On each tree the CONTROLS breaks caught 84 of 87 rows with three equivalents, and DEMO caught all three. All 74 stock flights matched on both trees under the 2026-12-11 sound-retry allowance (baseline GINZA at 1,654 frames and candidate EFIS7 at 1,275 retried without sound, with equal frame counts and zero faults across trees). PARIS controls, NEWYORK views and LEARLON avionics matched. Video record/playback passed on both trees after the private fixture fix in `video-diag.md`, with equal event and pair transcripts. CONTROLS and DEMO register findings, flight verdicts and slot coverage matched. The keep, arena, retail-bug and data-image lints passed on both trees.
- source_spec: docs/implementation/spec-1-9h2b1-demo-pair-and-event-context-explicit.md
  summary: The PE32 probe supplies typed HOST write/refill and UTIL alert results. Binding these in a running ABI-off game is deferred until the host ABI migration.
  mixed_retail_writer: The user chose to retain frozen retail identity. With CD CONTROLS and OpenFS98 DEMO's retail event writer, 7 of 148 pair variants differ from the CD DEMO writer at flush nibbles 9–15. OpenFS98's retail event entry can leave machine ECX as 0x20 or zero instead of preserving the flap continuation. Nibbles 9–11 change the second return. Nibbles 12–15 also change the second input and S_VALUE. For example, nibble 14 changes the first result from 0x1800 to 0x20 and the second return from 0x18ff to 0xff.
  chain_handoff: CHAIN-1 and an explicit repair decision belong to 1.9h2b2. Normal callback EDX is record-only. The clean EDX-mode harness asserts all 96 variants and pins retail/ours values for 6 (img+0x8414/side+0), 13 and 25 (0x4b0000/0x4a0000), and 38 (0x4bffff/side+0x969f). The callback-edx-result mutation must change a previously matching variant.
  evidence: `~/openfs98-verify/p19h2b/implementer.md` and `~/openfs98-verify/p19h2b/demo-40-pair-own-writer.log`.
- source_spec: docs/implementation/spec-1-9h1-fe-registers-explicit.md
  summary: FRAMELOCK's register tracer (`tools/drive/framelock.c:373`) is blind to FE's service cells: it stops the Linkage walk at the first nonzero out-of-image dword, and FE's Linkage holds `0xd0000000` at `+0x10`, before the first service at `+0x18`, so `tools/reg_contracts.sh FE` records no FE slot. Teach it the same `+0x10` exception as `tools/dumplinkage.py`; until then FE's register contracts rest on fediff's directed vectors (Story 1.9h1 accepted that fallback), and FACIL-side provenance keeps using stack-neutral tracing (FRAMELOCK's wrapper disturbs the stack).
  evidence: Story 1.9h1 code review, finding 7 (`~/openfs98-verify/p19h1/code-review-final.md`); not changed in 1.9h1 by the user's instruction.
- source_spec: `docs/implementation/spec-1-9h1-fe-registers-explicit.md`
  summary: FACIL does not compile with the retail ABI off: `facil.c` uses Story 1.7's retail-only `FS98_RETAIL_PTR` bridge. 1.9h1's evidence build (`~/openfs98-verify/p19h1/abi/build_abi.sh`) supplies that macro to FACIL alone with its own Win32 definition to prove native FACIL against native FE; give FACIL a real ABI-off `FS98_RETAIL_PTR` path before native ports.
  evidence: user accepted the evidence-only bridge on 2026-12-02 (1.9h1 fix round).
- source_spec: none
  summary: Story 1.9i: MULTIP's tick shims (`multip_tick.inc:113`) and the register asm across its `.inc` files (about 250 lines, `multip_dispatch_cases.inc` the largest) become explicit; may need its own split.
  evidence: split from 1.9e on 2026-11-28 (user chose "Split, DYNAMIC first").
- source_spec: none
  summary: Story 1.9j: SIM1's inline wrappers (`sim1_native.c:73`), VIEWS' ftol (`views_runtime.c`), and the harness stubs and difftest assertions that still expect register values, become explicit.
  evidence: split from 1.9e on 2026-11-28 (user chose "Split, DYNAMIC first").
- source_spec: `docs/implementation/spec-1-9f2-hg2d-device-registers-explicit.md`
  summary: Story 1.9f2 implementation resolved. HG2D calls G3D for the quotient and derives the shift and remainder explicitly. Device output adapters are retail-only and the ABI-off exports use stdcall C entries.
  evidence: done 2026-11-30; ~/openfs98-verify/p19f2/run.XKQDsL (all suites, flights, breaks, registers; Direct3D rerun at 640x480x16) and run2.p4Dcfc (fix round). 0 differ throughout, every mutation caught.
- source_spec: `docs/implementation/spec-1-9f3-hg2d-software-drawing-registers-explicit.md`
  summary: Story 1.9f3 implementation resolved. The 17 software drawing cells bind retail-only adapters and native stdcall entries. The close stack address is explicit, and only the retail ABI publishes it.
  evidence: ~/openfs98-verify/p19f3/run.nWi2T3 (2026-12-01): hg2ddiff 26 focused and 59 full suites 0 differ on both trees, breaks 775/775 and 782/782, flights 74/74 per matrix, Direct3D 28/28, register findings identical, ABI-off probe passes; Codex code review fixed in one round.
- source_spec: `docs/implementation/spec-1-9f2-hg2d-device-registers-explicit.md`
  summary: Delete HG2D's unused device and software register-output adapters after proving each forwarded output dead at its outer consumer. G3D opcode `0x27` reads ecx from projected device vertices and from software `+0x44`. Opcode `0x36` reads HG2D-9's ebx on the device path. The software close adapters also publish retail stack scratch and reproduce the fallback rotation.
  evidence: in 1.9f2 the user chose to gate every device wrapper as a retail-ABI adapter (2026-11-29), and asked for the deletion to be deferred. Codex's trace (`~/openfs98-verify/p19f2/plan.out`) did not close the forwarded outputs' outer use.
- source_spec: `docs/implementation/spec-1-9g2b-g3d-flat-facet-continuation.md`
  summary: Story 1.9g2b implements the explicit `0x27` continuation, its local loop counter and typed ABI-off HG2D vertex results for software and Direct3D.
  evidence: Full proof passed 2026-12-04 (`~/openfs98-verify/p19g2b/run.LMLhcV`): identity, g3ddiff N=20000 with 15 facet vectors, HG2D polygons and device_projected, the mixed PE32 probe, G3D breaks 19/20 on the candidate (the one miss is plane-facet-skip's historical crash, as on the baseline; all four new cases caught), flights, Direct3D and G3D register contracts.
- source_spec: `docs/implementation/spec-1-9g2c-g3d-masked-row-point-tail.md`
  summary: RESOLVED. Story 1.9g2c: G3D opcode `0x36`'s masked-row point tail becomes explicit (row_ends/row_next/point results, typed ABI-off HG2D `+0x24` software and device point entries), and the retail-ABI row adopts HG2D's Direct3D depth-lookup index in EBX through a dedicated `+0x24` import adapter, closing the open difference (user decision 2026-12-04: fix to match retail).
  evidence: Full proof passed 2026-12-05 (`~/openfs98-verify/p19g2c/run.uUIJuu`): identity, g3ddiff N=20000 with 19 row vectors (baseline only its 3 pinned lookup rows), HG2D drawing and device_points, the mixed PE32 probe, G3D breaks 22/23 on the candidate (the one miss is plane-facet-skip's historical crash, as on the baseline; all three row cases caught), flights, Direct3D and G3D register contracts. Split from 1.9g2b on 2026-12-04 (user chose "g2b = 0x27, g2c = 0x36"); trace `~/openfs98-verify/p19g2b/trace.out` sections A (`0x36` table), C and E.

- source_spec: `docs/implementation/spec-1-9g2d-g3d-shaded-clipper-explicit.md`
  summary: RESOLVED. Story 1.9g2d: the shaded clipper carries its vertices and full shade explicitly, and ABI-off HG2D binds typed vertex and close entries.
  evidence: Full proof passed 2026-12-06 (`~/openfs98-verify/p19g2d/run.GqP1up`): identity, g3ddiff N=20000 with 32 shaded vectors, HG2D gouraud/device_vertices/device_commit/device_scene, the mixed PE32 probe, G3D breaks 29/30 on the candidate (the one miss is plane-facet-skip's historical crash, as on the baseline; all five shaded cases caught), flights, Direct3D and G3D register contracts.
- source_spec: `docs/implementation/spec-1-9g2e-g3d-textured-clipper-explicit.md`
  summary: RESOLVED. Story 1.9g2e: the textured clipper carries its vertices explicitly, and ABI-off HG2D binds typed vertex and close entries.
  evidence: Full proof passed 2026-12-06 (`~/openfs98-verify/p19g2e/run.IrbG8h`): identity, g3ddiff N=20000 with 53 textured vectors, HG2D textured/affine/optimized and the device suites, the mixed PE32 probe, G3D breaks 55/56 on the candidate and 41/42 on the baseline (the one miss is plane-facet-skip's historical crash on both; all 14 new cases caught on their named witnesses), flights, Direct3D and G3D register contracts.
- source_spec: `docs/implementation/spec-1-9g2f-g3d-shaded-textured-clipper-explicit.md`
  summary: RESOLVED. Story 1.9g2f: the shaded-textured clipper and indexed operands are explicit, and ABI-off HG2D binds typed vertex and close entries. Both opcode PC advances match the CD (user decision 2026-12-07: fix to match retail).
  evidence: Full proof passed 2026-12-07 (`~/openfs98-verify/p19g2f/run.8MxobA`): identity, g3ddiff N=20000 with 52 shaded-textured vectors, all eleven HG2D suites, the mixed PE32 probe, G3D breaks 82/83 on the candidate and 80/81 on the baseline (the one miss is plane-facet-skip's historical crash on both; all new cases caught on their named witnesses), flights, Direct3D and G3D register contracts.
- source_spec: `docs/implementation/spec-1-9g2g-g3d-flat-clipper-explicit.md`
  summary: RESOLVED. Story 1.9g2g carries flat vertices and intersections explicitly through G3D and binds HG2D's typed ABI-off `+0x40` software and device closes.
  evidence: Full proof passed 2026-12-08 (`~/openfs98-verify/p19g2g/run.yMGB6e`): identity, g3ddiff N=20000 with 44 flat and 16 facet vectors, all sixteen HG2D suites, the mixed PE32 probe, G3D breaks 89/90 on both trees (the one miss is plane-facet-skip's historical crash; all new cases caught on their named witnesses), flights, Direct3D and G3D register contracts.
- source_spec: `docs/implementation/spec-1-9g2h-g3d-flat-surfaces-explicit.md`
  summary: RESOLVED. Story 1.9g2h carries G3D's flat surface producers, indexed helpers, facing, shade and face loops (`0x1d/3e/27`) explicitly, reusing HG2D's `+0x40`/`+0x44` entries.
  evidence: Full proof passed 2026-12-09 (`~/openfs98-verify/p19g2h/run.DOnqqN`): identity, g3ddiff N=20000 with 51 surface cases and all inherited lanes, all sixteen HG2D suites, the mixed PE32 probe, G3D breaks 117/118 on both trees (the one miss is plane-facet-skip's historical crash; all new cases caught on their named witnesses), flights, Direct3D and G3D register contracts.
- source_spec: `docs/implementation/spec-1-9g2i-g3d-lines-points-rows-explicit.md`
  summary: RESOLVED. Story 1.9g2i carries G3D's line endpoints, point and text arguments, row cursors, counts and tails explicitly, and binds typed ABI-off HG2D `+0x38` and `+0x28` entries.
  evidence: Full proof passed 2026-12-11 (`~/openfs98-verify/p19g2i/run.jmyO6I/queue.done` and `comparison.log`). Masked identity passed, both N=200 footers matched the archive, and paired N=20000 footers under `setarch -R` matched with zero differences or directed faults. All 18 HG2D suites and the mixed PE32 probe passed. Breaks caught 128/129 per tree with the historical `plane-facet-skip` crash as the sole miss. Both 74-flight software modes passed per tree with the approved ANTILLES sound timing allowance. Direct3D passed 8/8 per tree, including the candidate NEWYORK rerun, and the G3D register reports were equal.
- source_spec: `docs/implementation/spec-1-9g2i-g3d-lines-points-rows-explicit.md`
  summary: The rebuilt `0x206e3f9f` check covers the row-table arguments through the first model samples inside `row_ends` after both decodes. At the CD call-site instant, EBX/EDI/ESI/ECX correspond to C arguments in `op_row_table`. Exact register residency at that instant is deferred.
  evidence: `~/openfs98-verify/p19g2i/implementer.md` (Fix round, item 2) and `fix-round.IH9Sc7/p2/rowidx-{baseline,candidate}/verdict.log`. The observers sample model-produced values, including the wrapped endpoint, and recover the input cursor from the 12-byte advance.
- source_spec: `docs/implementation/spec-1-9g2i-g3d-lines-points-rows-explicit.md`
  summary: g2j owns normalization, rotations, outcode arithmetic, point writers `0x0e/11/1a/29` and G3D `+0x3c`. g2k owns mesh traversal, G3D `+0x38` mesh compilation and the `+0x64` successor.
  evidence: Boundaries & Constraints in the source spec and trace sections A and C in `~/openfs98-verify/p19g2i/trace.out`.

- source_spec: `docs/implementation/spec-1-9g2j-g3d-transform-and-point-writers-explicit.md`
  summary: RESOLVED. Story 1.9g2j passes explicit values through G3D's transforms, outcodes and point writers, and binds typed ABI-off G3D `+0x3c` through WINDOW's `look_vector`.
  evidence: Full proof passed 2026-12-12 (`~/openfs98-verify/p19g2j/run.8KPTVu/queue.done` and `comparison.log`, with queue exit 0 in `~/openfs98-verify/p19g2j/queue-run.log`). Identity compared 1,231 artifacts with zero unexpected differences. Paired N=200 smoke and N=20000 G3D under `setarch -R` passed with 12 transform cases. All 18 HG2D suites, separate colours and WINDOW differential runs, and mixed PE32, WINDOW and writer probes passed. Scored breaks caught 140/141 per tree with the historical `plane-facet-skip` crash as the sole miss. Broad transforms caught 3/4 with `norm-clamp-edge` proven equivalent. Both 74-flight software modes passed per tree with matching paired no-sound controls, Direct3D passed 8/8 per tree with empty retry lists, and the G3D register reports were equal.
- source_spec: `docs/implementation/spec-1-9g2j-g3d-transform-and-point-writers-explicit.md`
  summary: Transform checkpoints use the observed-only `_g3dtoc` wrapper for `table_outcode`. Plain DLLs skip the transform lane and retain the rest of the G3D comparison.
  evidence: `~/openfs98-verify/p19g2j/implementer.md` (Risks and Fix round item 1) and `plain-{baseline,candidate}.log` in the same directory.
- source_spec: `docs/implementation/spec-1-9g2j-g3d-transform-and-point-writers-explicit.md`
  summary: PF is the likeliest source of a transient `+0x3c` flag-gate failure because the rebuilt check derives parity from the recorded stack operand. One transient parity mismatch during the fix round stopped reproducing after a rebuild. The exact allowance stays in force.
  evidence: `~/openfs98-verify/p19g2j/implementer.md` (Fix round item 5) and the passing `run.8KPTVu/window-probe.log`.

- source_spec: `docs/implementation/spec-cleanup-5-break-verdicts-strict.md`
  summary: Cleanup 5d: harness C diagnostics separate retail/fixture failures and guards from candidate mismatches with a distinct exit (WORLD ownership guard per call site and facilities font, ALERTS/HELP/SIM/VIEWS/WORLD UI init, warning/suction and collection gauges, ADVDRV `BREAK=10` clean comparison and DLL restore), and the FLIGHTS alternate-DLL route distinguishes worker, driver, tool and retail errors from candidate differences; needs frozen-tree Wine runs before any count changes.
  evidence: split from cleanup 5 on 2026-12-10 (user); review findings 6 and 7 in `~/openfs98-verify/cleanup5/spec-review.out`.

- source_spec: `docs/implementation/spec-cleanup-5-break-verdicts-strict.md`
  summary: Cleanup 5a strict-count remeasurement is pending frozen-tree Wine runs, from a frozen copy of the tree, with the existing baseline vectors and a clean baseline verified before any mutant is measured: HOST, HOST runtime, MAIN, HG2D, SIM1R, PANELS, gauge collection, warning and suction (each separately; cover both suction bitmap cases, `bitmap` and `bitmap-second`, even when the first miss stops the suite), MDL (normal, module, crash, both render breaks), ALERTS (events, objects, UI), FLIGHTS Python, HELP (events, UI), MPCHAT (and its UI), MPDIALOG, MULTIP, OPTIONS, SIM (events, UI), SIM1 (and AIR and state), SIMSUI, VIEWS (events, UI), WORLD (guarded, life and native lanes, WAREAS, WEATHER, TIME, ADVANCED), WINDOW, WINMSG, REALITY, ANALYSIS and CONTROLS, wherever a tightened verdict can change a published result. Published counts in `docs/tools.md` and `docs/modules/*.md` stay as they are until each rerun. Per-case changes to expect: HOST `fs-same` (was exit 124 alone; now a miss, or equivalent after a clean exit 0 with `hostdiff: 0 differ`); warning `bitmap`, suction `bitmap` and `bitmap-second` (bare `initial data/bitmap comparison failed` is uncredited until 5d, so each becomes a miss unless the same run prints a `scenario 0 op 0 .data+...` witness); WORLD WAREAS native `parent-deletion` (`scalar deletion`) and `font-cleanup` (`font cleanup`) become possible catch-to-miss, because retail and candidate failures both exit 1; every WORLD native close, deletion, lifetime and font-cleanup record that neither names `side=1` nor belongs to a check whose exit status tells the side (`s_side?1:2`) is uncredited (ownership, `side=0` and ambiguous `module lifetime`, `dialog deletion`, `LIST INIT DIFFER lifetime`); ADVANCED identifies the side by exit status, so its close, tab-close, answer and deletes labels stay credited; MDL crash `attach writes`, `leading canary` and `trailing canary` (checked on either side by one exit-1 emitter) are uncredited, and a gauge-collection `fn ... mismatch` line is credited only when a printed eax, fp, status or call-count pair differs or a paired `data+` line accompanies it (a retail stack failure prints no pair); gauge collection's bare initial line is credited only with a paired `fn ... data+` difference; ALERTS/HELP/SIM/VIEWS/WORLD UI `INIT DIFFER` is credited only when retail equals the expected value and ours differs. A declared equivalent now needs exit 0 and the harness's clean zero-difference record (HOST, MAIN, MDL crash, CONTROLS, HOST runtime, SIM1R), so a missing or dirty record is reported as a miss.
  evidence: audit `docs/implementation/spec-cleanup-5a-runner-audit.md`; case-level gaps: no per-case replay exists for HOST `fs-same`, the warning/suction bitmap cases or the two WAREAS cases (only G3D has per-invocation logs, `~/openfs98-verify/p19g2g/fixA/breaks-candidate/fields/` and the other `fields/` directories, replayed by `tools/check_break_verdicts.py`); the diagnostics that would recover the uncredited cases (retail/guard/ownership/fixture exit codes, an untruncated watchdog line independent of the bounded HOST-runtime 3,000-character and SIM1R 4,000-character excerpts) belong to 5d.
## Deferred from: cleanup 6a (data-image guards, 2026-12-10)

- source_spec: `docs/implementation/spec-cleanup-6a-data-image-guards.md`
  summary: HOST's 0x200-byte `.rdata` window (`rdata=0x16000:0x200`, `src/host/runtime/host_rt_rdata.inc`) has no proven owner object: `tools/check_data_image.py` keeps the unique linked-byte check for it (`WINDOW_OWNERS`, `EXCEPTION`), while every other `rdata=` and `switch=` window is read from its pinned owner. The copy WinMain maps (`s_rdata` in `src/host/host_rt_exe.c`, linked at 0x4302a744) is a compiler-made literal; an `FS98_IMAGE_END_IN(s_rdata)` marker in WinMain makes gcc emit a second, named 0x200-byte object and changes `.text` and `.rdata`, so the strict byte-identity gate fails.
  evidence: scratch compile 2026-12-10 of `host_rt_exe.c` with and without the marker (`.rdata` 0x2d20 to 0x2f20, disassembly differs). Anchoring needs the copy to be one named object that `map_image` reads (for example a non-static array in its own TU) and the identity gate rerun.

## Cleanup 7 parallel queue

- source_spec: `docs/implementation/spec-cleanup-7-parallel-queue.md`
  summary: RESOLVED. The reusable queue template runs G3D/HG2D corpora and G3D mutation matrices in leased private workers. Flights, frames, Direct3D, register checks and sound controls use the serial phase under `wine.lock`.
  evidence: `~/openfs98-verify/cleanup7/run-proof.log` records exit 0 at both widths and for the diff. The width-one archive pins and width-12 parity passed in 12153.36 s and 3740.77 s (3.25×). Both widths caught 140/141 scored breaks with `plane-facet-skip` as the archived sole miss and completed 118/118 inherited and 8/8 broad fixture runs. See `proof-1.log`, `proof-wide.log`, both proof directories and the empty `compare.diff` in the same directory. The reusable entry point is `queue-template.sh` there.

### Deferred from Cleanup 7

- Migrate the HOST, OPTIONS and SIM1R pools to the leased private lifecycle. Until then, their
  legacy `Worker.kill_hang`, `slots.cleanup` and stale reaping paths retain prefix-targeted
  `wineserver -k`. HOST's serial `pkill -f hostdiff.exe` and the locked `hg2d_frames.sh`
  cleanup retain their existing behavior.
- Time the g2k queue end to end against the 3–4 h target. Record the capped and observed width,
  host contention, and the private and locked timings. The archived g2j baseline took 11:03:23
  overall, with about 8:56 eligible for the private lane and about 95 min locked.
- Exercise the 12-minute mutation and 35-minute corpus watchdogs at their configured durations,
  and run the template's locked plan with real game commands. The lifecycle checks used shortened
  timeouts and active and quarantined worker sentinels for the locked gate. The archived proof
  completed the private phases. See `~/openfs98-verify/cleanup7/implementer.md` (Remaining and Fix
  round), `fix-active-gate.log` and `fix-private-workers-self-test.log`.
- The concurrent N=4 smoke repeat differed in the `point-depth` scored footer's retail-fault count
  (3 at width one and 5 at width two). Eight focused reruns reported 5, and the full proof matched
  byte for byte. The exact coverage gate remains in force. See
  `~/openfs98-verify/cleanup7/{fix-smoke-coverage.diff,fix-fault-probe.log,compare.diff}`.
- After the wide proof, `~/openfs98-verify/private-leases/` held one unlocked stale budget file,
  `70883b6a969e40de843aefe3516bbbd3.budget`, containing `[66308, 12]`. The run releases the lock at
  exit and leaves its own budget file on disk. The next acquirer reclaims it when it checks capacity.

## Story 1.9g2k close-out (2026-12-14)

- source_spec: `docs/implementation/spec-1-9g2k-g3d-mesh-reader-and-compiler-interface-explicit.md`
  summary: RESOLVED. Story 1.9g2k passes explicit operands through the mesh reader and compiler and shares a typed successor with ABI-off G3D `+0x64` and MULTIP.
  evidence: Full proof passed 2026-12-14 (`~/openfs98-verify/p19g2k/run.XUPYCx/queue.done`, `queue.log` and `comparison.log`). Identity compared 1,234 artifacts with zero unexpected differences. Paired N=20000 G3D, all 19 HG2D suites, MULTIP and WINDOW passed. MULTIP matched 34,958 pointer faults per tree. The 100,000-polygon compiler comparison had zero differences, the live and integrated successor lanes passed, and the successor-plus2 control produced 62 differences in each C path. Private phases matched across 307 rows and reduced width-one/width-12 parity matched across 15. Each tree caught 150/151 scored breaks with the historical `plane-facet-skip` crash as the sole miss, completed 118/118 inherited and 8/8 broad runs, caught 3/4 normalization breaks with `norm-clamp-edge` equivalent, and caught both portable breaks. Mixed PE32 and surface probes, software flights and sound controls, Direct3D with empty retry lists, and the register comparison passed. See the spec's Verification section for per-gate evidence and timing.

## Story 1.9g2k (deferred by user decision, 2026-12-13)

- MULTIP ABI-off `+42` catalogue walk: no dynamic run. A directed multipdiff walk (grid words (1,2) to a name at
  +42, decoy at +18, wrong-slot control) overflowed the stack under Wine and was reverted. Coverage is the
  compiled call site (`call *100(%eax)`, caller cleanup), the `+0x64` probe and the CD-backed texture fixture.
- Unmarked first fan (G3D-16): only the bounded zero-seed pin `mesh-fan-unmarked` gates it. The fixed-stack CD
  characterization (seeded centre slot and incoming last-edge ECX) is not built.
- Mesh register checkpoints not observed directly: late-PC alias update, loop-edge/ESP residues at the CD
  addresses, packer `ret 0x24` (seen only through rewritten bytes and PC), field-by-field HG2D bridge payloads
  (pinned as ordered counts plus full stream equality), and the `0x18` surface compile in g3ddiff (it faults in the
  harness; g3dmeshdiff covers it).
- g3dmeshdiff's live lane checks dispatch order through the rebuilt successor, not real interpreter dispatch after
  the compile.
