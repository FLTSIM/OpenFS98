# Resolved deferred work

Entries moved from `deferred-work.md` once resolved (2026-11-25), unchanged and in their original order; open items stay in `deferred-work.md`. Line references like `deferred-work.md:NNN` in older specs point at the file before this move (see git history).

- source_spec: none
  summary: Story 1.2 piece 2: re-verify every difftest, break suite, smoke, frames and dialog target through CMake against its baseline in docs/tools.md. (Done 2026-11-19 as spec-1-2b-verify-baselines-through-cmake.md.)
  evidence: Split from Story 1.2 on 2026-11-16: about 340 targets, some run 25-40 minutes under wine; hours of wall time and separable by module family.
- source_spec: none
  summary: Story 1.2 piece 3: update docs/tools.md, docs/building.md and AGENTS.md for CMake, then delete the Makefile and tools/*.mk. (Taken up 2026-11-18 as spec-1-2c-retire-the-makefile.md.)
  evidence: Split from Story 1.2 on 2026-11-16: only safe once the targets are ported and re-verified (pieces 1 and 2).
- source_spec: `docs/implementation/spec-1-4e-booster-weatherm-demo-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24: ~/openfs98-verify/p14-results, reruns p14-rerun, p14-rerun2; docs/tools.md "Load limits"): Run `tools/ofs boosterdiff-run` (~75 min), `tools/ofs weathermdiff-run` and `tools/ofs demodiff-run` (~25 min) after Story 1.3's Baselines run has finished.
  evidence: expected 20000 scenarios, 0 differ each. Slice 5 proved only the .data images byte for byte; a wrong function pointer in a correct slot is seen only by the difftests.

## Deferred from: code review of spec-1-2-cmake-targets-for-every-tools-md-target.md (2026-11-19)

- source_spec: spec-1-2-cmake-targets-for-every-tools-md-target.md
  summary: RESOLVED by Story 1.4 (2026-11-24): no generated file is left in `src/` (`git ls-files -o src` is empty); the generators read committed sources and write only into `bin/`, and every committed `.inc`/`.h` beside a named source is a step input (`cmake/OpenFS98.cmake`). One gap remains, deferred from spec-1-5d: `fe.c` includes `fe_library.c`, which is not globbed. Generated src/**/*.inc files are not CMake step inputs (shortcut in cmake/OpenFS98.cmake); World's and the slice-3 table files (MULTIP, ALERTS, HELP, VIEWS, FLIGHTS, SIM1) are plain sources now. Story 1.4.
  evidence: cmake/OpenFS98.cmake header comment.

## Deferred from: Story 1.4, slice 1 (WINMSG and MPCHAT data decompiled, 2026-11-19)

- source_spec: `docs/implementation/spec-1-4-module-data-decompiled-no-raw-dumps-in-git.md`
  summary: RESOLVED by Story 1.4 slice 2. Check (c) only saw generators whose command line names orig/Modules and src/; gen_world_advanced.py and other *_tables/*_runtime generators read orig/ inside the script and were not listed.
  evidence: check (c) now covers every tools/*.py that CMake runs and that reads orig/, directly or by import (`tools/raw_dumps_allowed.txt`); World's generators are gone.
- source_spec: `docs/implementation/spec-1-4c-retail-table-generators.md`
  summary: RESOLVED by slice 13 (spec-1-4m-global-hg2d-data.md): GLOBAL's 194 default bytes are typed values in `global.c`, and `global_state.inc` and `gen_global_state.py` are gone.
  evidence: `tools/raw_dumps_allowed.txt`, tagged `(a)`.
- source_spec: `docs/implementation/spec-1-4e-booster-weatherm-demo-data.md`
  summary: RESOLVED by slice 8 (spec-1-4h-data-images-guard.md, 2026-11-20): Add `tools/ofs data-images`, run after `all`, that runs every `check_data_image.py` line and fails on any difference. With the generators' value asserts gone, it is the only guard on the typed initialisers outside the Baselines run. List it as `oracle:` in the allowlist.
  evidence: today the five checks are Baselines lines only (`cmake_verify.py`), and nothing runs them on an ordinary build.
- source_spec: `docs/implementation/spec-1-4f-window-acontain-dynamic-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24: ~/openfs98-verify/p14-results, reruns p14-rerun, p14-rerun2; docs/tools.md "Load limits"): Run `tools/ofs windowdiff-run`, `tools/ofs window-breaks` (from a frozen copy of the tree), `tools/ofs acontaindiff-run` and `tools/ofs dynamicdiff-run` after Story 1.3's Baselines run has finished.
  evidence: not run in slice 6. WINDOW.DLL, ACONTAIN.DLL and DYNAMIC.DLL are normalized-identical to the pre-slice build (`~/openfs98-verify/s14/bin`) and `check_data_image.py` prints identical, so these are confirming runs.

## Deferred from: Story 1.4, slice 7 (ANALYSIS, REALITY, LANDME and ATC data decompiled, 2026-11-20)

- source_spec: `docs/implementation/spec-1-4g-analysis-reality-landme-atc-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24: ~/openfs98-verify/p14-results, reruns p14-rerun, p14-rerun2; docs/tools.md "Load limits"): Run `tools/ofs atcdiff-run`, `landmediff-run`, `realitydiff-run`, `reality-breaks`, `analysisdiff-run` and `analysis-breaks` (breaks from a frozen copy of the tree) after Story 1.3's Baselines run has finished.
  evidence: not run in slice 7. The four DLLs are normalized-identical to the pre-slice build (`~/openfs98-verify/s14/bin`) and `check_data_image.py` prints identical for all twelve converted modules, so these are confirming runs.
- source_spec: `docs/implementation/spec-1-4g-analysis-reality-landme-atc-data.md`
  summary: RESOLVED by slice 8 (spec-1-4h-data-images-guard.md, 2026-11-20): The `.rdata` objects (ANALYSIS's nine doubles, REALITY's whole `.rdata`) have no retail oracle other than s14 identity and the difftests, because `check_data_image.py` compares `.data` only.
  evidence: the generators that asserted them against retail are gone.
- source_spec: `docs/implementation/spec-1-4g-analysis-reality-landme-atc-data.md`
  summary: RESOLVED by slice 8 (spec-1-4h-data-images-guard.md, 2026-11-20): Give `check_data_image.py` an `.rdata` mode, part of the planned `tools/ofs data-images`: compare retail's `.rdata` (ANALYSIS's first 0x48 bytes, the 9 doubles; REALITY's whole 0x19c bytes plus its zero pad) with ours, located by a symbol or export. Add a small mutate-and-expect-fail self-test for `--kept` and the edge paths.
  evidence: since slice 7 the generators' `.rdata` asserts are gone, so only s14 identity and the difftests check those objects.
- source_spec: `docs/implementation/spec-1-4h-data-images-guard.md`
  summary: RESOLVED by cleanup 1 (spec-cleanup-1-deps-retail-ids-norm-pe.md, 2026-11-25): Make `tools/data_images.txt` an input of the module steps (now fifteen), so a hand edit of the manifest alone reruns their `--hash` checks.
  evidence: `ofs_step` scans `python3` lines only for `tools/*.py` and `orig/…` tokens; until then `tools/ofs data-images` is the check after a manifest edit.
- source_spec: `docs/implementation/spec-1-4i-facil-multip-fe-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24; p14-results: the Baselines lines among these passed) and its final run (2026-11-24/25; ~/openfs98-verify/p14-final, p14-bisect): `multipdiff-run` 20000 scenarios per suite, 0 differences (~6 min), now MULTIP's Baselines line; `multip-breaks` 456/456 caught. After Story 1.3's Baselines run, run `facildiff-run`, `facildiff-fe-run`, `fediff-run`, `fegriddiff-run`, `fesldiff-run`, `multipdiff-run` and `multip-breaks` (break suites from a frozen copy). Record `multipdiff-run`'s output as MULTIP's first Baselines line, since none exists yet.
  evidence: slice 9 was proved by normalized identity of FACIL/FE/MULTIP.DLL, facildiff.exe, fediff.exe, MULTIP_test.dll and FE_sl_ours.dll with the pre-slice build, and by `tools/ofs data-images`; the difftests were not run.
- source_spec: `docs/implementation/spec-1-4i-facil-multip-fe-data.md`
  summary: RESOLVED by slice 10 (spec-1-4j-pointer-target-guard.md, 2026-11-20; `ptrs=` and `switch=` fields, plus an `rdata=` range for `s_nametag`; the symbol-per-slot handler check stays open above): Fold the pointer targets of `facil_relocs.inc`, `fe_relocs.inc` and `multip_pointers.inc`, and the contents of `s_nametag` and `s_frame_actions`, into a guard. Either hash them with the image in `tools/data_images.txt`, or cover them by the symbol-per-slot pointer check.
  evidence: `--hash` covers image bytes and relocation offsets only; a changed target alters our DLL outside the hashed image.

## Deferred from: Story 1.4, slice 11 (ADVDRV, SOUND, PANELS and CONTROLS data decompiled, 2026-11-20)

- source_spec: `docs/implementation/spec-1-4k-advdrv-sound-panels-controls-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24: ~/openfs98-verify/p14-results, reruns p14-rerun, p14-rerun2; docs/tools.md "Load limits"): After Story 1.3's Baselines run, run `advdrvdiff-run`, `sounddiff-run`, `controlsdiff-run`, `panelsdiff-run N=3000`, `panelsunit-run`, `controls-breaks` and `panels-breaks` (break suites from a frozen copy).
  evidence: slice 11 was proved by normalized identity of ADVDRV/SOUND/PANELS/CONTROLS.DLL, advdrvdiff.exe, the ADVDRV coverage build, an `-DBREAK=2` ADVDRV build and PANELS_unit.dll with the pre-slice build, and by `tools/ofs data-images`; none of the difftests was run.
- source_spec: `docs/implementation/spec-1-4k-advdrv-sound-panels-controls-data.md`
  summary: RESOLVED by cleanup 1 (spec-cleanup-1-deps-retail-ids-norm-pe.md, 2026-11-25): The difftests step depends only on `tools/difftest/*.inc` and `*.h` (`cmake/OpenFS98.cmake:43-47`), so a later edit to `src/advdrv/advdrv_relocs.inc` will not rebuild `bin/difftest/advdrvdiff.exe`, which compiles it. Add the file as a dependency of that step, or rebuild by hand.
  evidence: `tools/difftest/advdrvdiff.c` includes `../../src/advdrv/advdrv_relocs.inc` twice (the code and data slot tables).

## Deferred from: Story 1.4, slice 12 (NUMERIC and UTIL data decompiled, 2026-11-20)

- source_spec: `docs/implementation/spec-1-4l-numeric-util-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24: ~/openfs98-verify/p14-results, reruns p14-rerun, p14-rerun2; docs/tools.md "Load limits"): After Story 1.3's Baselines run, run `utildiff-run`, `utildiff-portable`, `numericdiff-run` and `ofstest-run`.
  evidence: slice 12 was proved by normalized identity of NUMERIC.DLL, UTIL.DLL, numericdiff.exe, utildiff.exe, utildiff_portable.exe, slewdiff.exe, OFSTEST.DLL and UTIL_TRACE.DLL with the pre-slice build, and by `tools/ofs data-images`; none of the difftests was run.
- source_spec: `docs/implementation/spec-1-4l-numeric-util-data.md`
  summary: RESOLVED by slice 12, without changing module code paths (the data initialisers did change): NUMERIC and UTIL were thought to need code changes before their data could be checked, because their `.data` copies are not found through the `ImportTable` export. The `at=SYMBOL` manifest field finds each image by its COFF symbol instead, and both DLLs are normalized-identical to the pre-slice build.
  evidence: `tools/data_images.txt` rows NUMERIC (14 kept slots) and UTIL (83 kept slots).
- source_spec: none
  summary: RESOLVED by slice 14 (spec-1-4n-g3d-data-strict-mixed.md, 2026-11-21): G3D's data image is typed C (`src/g3d/g3d_image.inc`, `g3d_pointers.inc`), `gen_g3d_data.py` and `g3d_data.inc` are gone, row G3D in `tools/data_images.txt`.
  evidence: split from "remaining generators" (2026-11-21): 378 retail slots, 176 zero and installed, 202 holding retail's raw value; 292 kB dump.
- source_spec: none
  summary: RESOLVED by slice 15 (spec-1-4o-main-data.md, 2026-11-21): MAIN's data image is typed C (`src/main/main_image.inc`, `main_pointers.inc`), `gen_main_data.py` and `main_data.inc` are gone, `main_start.inc`'s menu lists are grouped by menu, row MAIN in `tools/data_images.txt`. `main_text_tail.inc` stays allowlisted (retail's code and `.rdata`) behind `tail=` until MAIN-6/MAIN-18's season index is bounded at porting.
  evidence: split from "remaining generators" (2026-11-21): 635 retail slots, 502 zero, 133 raw; about 480 kB of dumps.
- source_spec: none
  summary: RESOLVED by slice 16 (spec-1-4p-host-data.md, 2026-11-21): HOST's `.data` is typed C (`src/host/host_image.inc`), `.rdata` typed C (`host_rt_rdata.inc`), `host_rt_tables.inc` committed source; `gen_host_data.py`, `host_data.inc` and `host_pointers.inc` are gone, `gen_host_rt_tables.py` is the oracle behind `tools/ofs host-rt-tables-check`, and row HOST in `tools/data_images.txt` uses the new `rawptrs=` field.
  evidence: split from "remaining generators" (2026-11-21).
- source_spec: `docs/implementation/spec-1-4p-host-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24: ~/openfs98-verify/p14-results, reruns p14-rerun, p14-rerun2; docs/tools.md "Load limits"): After Story 1.3's Baselines run, run `hostdiff-run`, `host-breaks` (from a frozen copy), `hostrtdiff-run` and `host_rt_breaks.py` (from a frozen copy) (HOST's data is now typed C; slice 16 built it and ran none of them; `HOST.DLL` is identical to a build of the baseline tree, `bin/OPENFS98.EXE`, `hostrtdiff.exe` and `hostdiff.exe` to their pre-slice builds).
  evidence: queued by the frozen intent.
- source_spec: `docs/implementation/spec-1-4m-global-hg2d-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24; p14-results: the Baselines lines among these passed) and its final run (2026-11-24/25; ~/openfs98-verify/p14-final, p14-bisect): `hg2dmodeldiff-run` 20000 scenarios, 0 differ; `tools/hg2d_breaks.py` 1564 mutations, 1564 caught (~75 min). After Story 1.3's Baselines run, run `hg2ddiff-run`, `hg2dmodeldiff-run` and `hg2d-breaks` (HG2D's data is now typed C; slice 13 built it but ran none of them).
  evidence: queued by the frozen intent.
- source_spec: none
  summary: RESOLVED for SIM1 by slice 17 (spec-1-4q-sim1-data.md, 2026-11-21): SIM1's `.data` and `.rdata` are typed C (`src/sim1/sim1_data.inc`, `sim1_rdata.inc`, shared by the harness DLLs and the native build), `gen_sim1_native.py` only extracts the resources, `gen_sim1_data.py` is the setup check `tools/ofs sim1-reference`, and row SIM1 is in `tools/data_images.txt`. SIMSUI (`gen_simsui_native.py`, `gen_simsui_tables.py`) is slice 17b below.
  evidence: split from "remaining generators" (2026-11-21).
- source_spec: `docs/implementation/spec-1-4q-sim1-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24; p14-results: the Baselines lines among these passed) and its final run (2026-11-24/25; ~/openfs98-verify/p14-final, p14-bisect): `sim1diff-run`, `sim1air-run`, `sim1state-run` 0 differences; `sim1-breaks` 16/16, `sim1air-breaks` 20/20, `sim1state-breaks` 41/41 caught. After Story 1.3's Baselines run, run `sim1diff-run`, `sim1rdiff-run`, `sim1-breaks`, `sim1r-breaks`, `sim1air-run`, `sim1air-breaks`, `sim1state-run`, `sim1state-breaks` and `sim1native-flights` (SIM1's data is now typed C; slice 17 built it and ran none of them; `bin/SIM1.sim` and `sim1rdiff.exe` are identical to their pre-slice builds, the three test DLLs to a build of the baseline tree).
  evidence: queued by the frozen intent.
- source_spec: none
  summary: Story 1.4 slice 18: the gauges, MDLs and test gauges (`gen_gauges.py`, `build_mdls.py`, `gen_mdl_crash.py`, `gen_warning_data.py`, `gen_suction_data.py`); then revisit `gen_window_data.py`, which the user chose to keep as a build step in slice 6.
  evidence: split from "remaining generators" (2026-11-21).
- source_spec: `docs/implementation/spec-1-4m-global-hg2d-data.md`
  summary: RESOLVED by slice 14 (spec-1-4n-g3d-data-strict-mixed.md, 2026-11-21: `cset=` and the new self-test cases). Was: tighten `--mixed` before G3D and MAIN use it. Give the row an explicit list of the zero slots set in C (HG2D's 40 at +0x3c..+0xf4), so that a zero slot must be listed in `ptrs=` or in that list. Add self-test cases for a raw slot turned zero and a deleted pointer entry.
  evidence: slice 13 Codex review: `--mixed` accepts zero in any slot not listed, so `UPDATE=1` would bless a deleted raw initialiser or pointer entry. The per-build hash still catches the change.
- source_spec: `docs/implementation/spec-1-4n-g3d-data-strict-mixed.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24; p14-results: the Baselines lines among these passed) and its final run (2026-11-24/25; ~/openfs98-verify/p14-final, p14-bisect): `g3ddiff-meshc-run` 20000 scenarios, 43 differ, the same 43 at 27371fb (before any Story 1.x change), so not caused by this story; logged in docs/open-differences.md (Unsettled questions) and below. After Story 1.3's Baselines run, run `g3ddiff-run`, `g3ddiff-meshc-run`, `g3dmeshdiff-run` and `g3d-breaks` (G3D's data is now typed C; slice 14 built it, matched `G3D.DLL` and `HG2D.DLL` normalized, and ran none of them).
  evidence: queued by the frozen intent.
- source_spec: `docs/implementation/spec-1-4n-g3d-data-strict-mixed.md`
  summary: RESOLVED by cleanup 1 (spec-cleanup-1-deps-retail-ids-norm-pe.md, 2026-11-25): Make each module's build-time `check_data_image.py --hash` step depend on `tools/data_images.txt`, so that editing a row's hash, `cset=` or `ptrs=` alone reruns the check in an incremental build.
  evidence: slice 14 code review; `cmake/OpenFS98.cmake:34` keeps only `tools/*.py` and `orig/` as a python step's inputs. It has been the same for every row since slice 8; `tools/ofs data-images` still catches the edit.
- source_spec: `docs/implementation/spec-1-4o-main-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24: ~/openfs98-verify/p14-results, reruns p14-rerun, p14-rerun2; docs/tools.md "Load limits"): After Story 1.3's Baselines run, run `maindiff-run`, `main-breaks` (from a frozen copy), `main-smoke` and `main-dialogs` (MAIN's data is now typed C; slice 15 built it and matched `MAIN.DLL` and `maindiff.exe` normalized, and ran none of them).
  evidence: queued by the frozen intent.
- source_spec: none
  summary: RESOLVED by slice 17b (spec-1-4r-simsui-data.md, 2026-11-22): SIMSUI's image is typed C (`src/simsui/simsui_image.inc`, `simsui_image.c`), row SIMSUI (`bound=`) is in `tools/data_images.txt`, `gen_simsui_native.py` writes only the `.def`, labels header and resources, and `gen_simsui_tables.py` is the oracle `tools/ofs simsui-tables-check`. Was: turn SIMSUI's native image (`gen_simsui_native.py`'s binary payload of retail's `.rdata` 0xa768 and `.data` 0xc00, with every relocated pointer bound at load) into committed typed C with checked bindings, and make `gen_simsui_tables.py` an oracle check as `gen_host_rt_tables.py` became in slice 16.
  evidence: split from slice 17 (SIM1 and SIMSUI) on 2026-11-21. The two are independent, and SIMSUI needs its own manifest mode for a pointer image bound at load.
- source_spec: `docs/implementation/spec-1-4q-sim1-data.md`
  summary: RESOLVED by cleanup 1 (spec-cleanup-1-deps-retail-ids-norm-pe.md, 2026-11-25): Commit the identity gate's normalizer (the scratchpad `peh2.py`: it zeroes the COFF timestamp, the checksum and the export timestamp, and masks `_CSWTCH.N` digits) as a repository tool with a documented command, so another reviewer can reproduce slices 10-17's "normalized-identical" claims.
  evidence: slice 17 code review; every slice's gate depends on a private scratchpad script.
- source_spec: none
  summary: DONE 2026-11-22 (`docs/implementation/spec-verify-parallel-b.md`: `tools/break_pool.py`, `BREAK_JOBS` on host, g3d, options and sim1r; `main_breaks.py` stays out by decision). Parallel verification B. Give the break runners (`tools/*_breaks.py`, starting with `host_breaks.py` and `main_breaks.py`) a worker pool, each worker mutating its own tree copy with its own build directory and `WINEPREFIX`, so one long suite runs in parallel. Reuse A's tree-copy helper.
  evidence: split from the parallel-verification request (2026-11-21) on the user's choice. A (`cmake_verify.py -j N` with disposable per-job trees) comes first. `host-breaks` takes 4.2 h and `options-breaks` 2.1 h on their own.
- source_spec: `docs/implementation/spec-1-4r-simsui-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24: ~/openfs98-verify/p14-results, reruns p14-rerun, p14-rerun2; docs/tools.md "Load limits"): After Story 1.3's Baselines run, run `simsuidiff-run`, `simsui-breaks` (from a frozen copy), `main-dialogs` and `flights-play` (SIMSUI's image is now typed C; slice 17b built it and ran none of them; `bin/SIMSUI.DLL` and `simsuidiff.exe` are identical to their pre-slice builds after `strip` and `peh2.py`).
  evidence: queued by the frozen intent.
- source_spec: `docs/implementation/spec-1-4r-simsui-data.md`
  summary: RESOLVED by cleanup 1 (spec-cleanup-1-deps-retail-ids-norm-pe.md, 2026-11-25): No `--hash` build step depends on `tools/data_images.txt`, so changing a pinned hash does not rerun a module's step (28 rows, pre-existing; the 120 gauge rows are covered since slice 18b: the gauges step lists `tools/data_images.txt` in `DEPENDS_GLOB`).
  evidence: slice 17b review, Blind Hunter; `UPDATE=1` works around it by zeroing the DLL's mtime.
- source_spec: `docs/implementation/spec-1-4s-test-gauges-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24; p14-results: the Baselines lines among these passed) and its final run (2026-11-24/25; ~/openfs98-verify/p14-final, p14-bisect): `gauges-game-run`, `suction-game-run` identical, PASS; `suction-breaks` 26 all caught; `tools/gauges_breaks.py` (warning) 15 all caught; `gauges-panels-run N=1000` 1000 scenarios, 143 differ, the same 143 at 27371fb, so not caused by this story (logged in docs/open-differences.md and below). Its default N was 20000, which cannot finish inside the harness's 1800 s wine timeout; now 1000, as documented. After Story 1.3's Baselines run, run `gaugesdiff-run`, `suctiondiff-run`, `gauges-panels-run`, `gauges-game-run`, `suction-game-run`, `suction-breaks` and `tools/gauges_breaks.py` (warning) (the test gauges' data is now typed C; slice 18a ran none of them, no wine; both `.GAU` files are identical to their pre-slice builds, stripped and unstripped, after `peh2.py`).
  evidence: queued by the frozen intent. `gauges_breaks.py` now passes `-Isrc/gauges` so its break copies find the committed `.inc` files.
- source_spec: `docs/implementation/spec-1-4t-gauges-data.md`
  summary: RESOLVED by the held-back Story 1.4 run (2026-11-23/24; p14-results: the Baselines lines among these passed) and its final run (2026-11-24/25; ~/openfs98-verify/p14-final, p14-bisect): `all-gauges-check` 120/120; `all-gauges-breaks` 67, 66 caught (`chrn-minutes` missed, the documented baseline); `all-gauges-panels` load counts equal; `all-gauges-hangs` matched retail; `gauges-game` is a Baselines line and passed in p14-results. After Story 1.3's Baselines run, run `gauges-check`, `gauges-breaks`, `gauges-panels`, `all-gauges-check`, `all-gauges-breaks`, `all-gauges-panels`, `all-gauges-hangs` and `gauges-game` (the 120 gauges' images are now committed typed C in `src/gauges/images/`; slice 18b ran none of them, no wine; all 120 `.GAU` files are identical to their pre-slice builds, stripped and unstripped, under `peh2.py`, and `allgaugesdiff.exe`, `allpaneldiff.exe`, `all_gauges.inc` and `all_panels.inc` are unchanged).
  evidence: queued by the frozen intent.
- source_spec: none
  summary: Story 1.4 slice 18c: the 8 normal and 3 crash MDL models' data (`tools/build_mdls.py`, `tools/gen_mdl_crash.py`, about 600 KB, mostly geometry); all of it, geometry included, converted to committed typed C (the user's decision, 2026-11-22: "convert the MDL data to C for now").
  evidence: split from slice 18 on 2026-11-22; the user asked what the content option means before choosing.
- source_spec: `docs/implementation/spec-1-4t-gauges-data.md`
  summary: RESOLVED by cleanup 1 (spec-cleanup-1-deps-retail-ids-norm-pe.md, 2026-11-25): The harness steps that compile with `-Ibin/gauges-all` (`allgaugesdiff.exe`, `allpaneldiff.exe`, difftests.cmake:258-268) do not depend on the generated `all_gauges.inc`/`all_panels.inc`, so a manifest change does not rebuild them (pre-existing).
  evidence: slice 18b spec review (Codex); ofs_step discovers only src/ and tools/ inputs.
- source_spec: `docs/implementation/spec-1-5d-facil-fe-retail-bugs-marked.md`
  summary: RESOLVED by cleanup 1 (spec-cleanup-1-deps-retail-ids-norm-pe.md, 2026-11-25): The FE build step does not depend on `src/fe/fe_library.c`, which `fe.c` includes (`fe.c:4814`), so editing only the Scenery Library leaves `bin/FE.DLL` stale; only FE.DLL needed the edge, since `fesldiff`/`fesldiff-run` rebuild `FE_sl_ours.dll` every run (`cmake/targets.cmake:633`).
  evidence: `cmake/OpenFS98.cmake:46`/`:54` glob only `*.h` and `*.inc` siblings as dependencies; `cmake/steps/all.cmake:110` names only `src/fe/fe.c`. Fix by adding `fe_library.c` to the step's DEPENDS (or globbing included `.c`).

- source_spec: `docs/implementation/spec-1-5f-reality-analysis-demo-retail-bugs-marked.md`
  summary: RESOLVED as not a bug by cleanup 1 (spec-cleanup-1-deps-retail-ids-norm-pe.md, 2026-11-25): host +0x150 zeroes both outputs before GetDiskFreeSpaceA, so retail never reads uninitialised outputs; the comment is corrected and no id is added. Was: DEMO's `disk_check` (`src/demo/demo.c:427`) documents a retail bug with no register id: when the free-space call fails, retail uses its uninitialised outputs, while ours zeroes them and still ignores the return.
  evidence: resolved as not a bug: host `+0x150` (`src/host/host.c:2772-2787`; retail `0x40a921`/`0x40a928`) zeroes both output words before `GetDiskFreeSpaceA`, so retail never reads uninitialised outputs and no DEMO id is needed. Found by slice 6's spec review.

- source_spec: `docs/implementation/spec-1-5h-atc-acontain-booster-weatherm-slew-retail-bugs-marked.md`
  summary: RESOLVED by cleanup 1 (spec-cleanup-1-deps-retail-ids-norm-pe.md, 2026-11-25): `docs/modules/weatherm.md:133` describes three WEATHERM effect-list quirks with no register id (a type-width mismatch, freeing non-members, and losing the predecessor during free-by-type); each needs a WXM entry in `docs/retail-bugs.md` and a marker.
  evidence: Found by slice 8's spec review; adding ids would change the slice's fixed 37-id scope.

- source_spec: spec-1-2-cmake-targets-for-every-tools-md-target.md
  summary: RESOLVED by cleanup 2 (spec-cleanup-2-tooling-guards.md, 2026-11-25): tools/check_modules_ofs.py with tools/modules_golden.txt. No regression test for tools/modules.sh output or tools/ofs argument handling.
  evidence: modules.sh matched `make -s` for every query before the Makefile was deleted; a table test would guard later edits.
- source_spec: `docs/implementation/spec-1-3-one-flag-set-for-every-unit.md`
  summary: RESOLVED by cleanup 2 (spec-cleanup-2-tooling-guards.md, 2026-11-25): tools/check_codegen_overrides.py reads the `#@` rows of the toolchain file and runs with the arena lint on every build. Nothing fails if a codegen override (-fno-ipa-icf, -fno-tree-loop-distribute-patterns, -fno-tree-vectorize, -fno-math-errno) is later dropped from one of its sites; the toolchain table is documentation only.
  evidence: medium, unverified as a harm. Without -fno-ipa-icf, DEMO's code changes but demodiff still gives 0 differ, so a dropped override may go unnoticed. A section comparison against a reference build per site would settle it (Story 1.4's image checks are the natural home).
- source_spec: `docs/implementation/spec-1-5j-multip-english-dialogs-retail-bugs-marked-allowlist-gone.md`
  summary: RESOLVED by cleanup 2 (spec-cleanup-2-tooling-guards.md, 2026-11-25): all six gaps fixed, each with a self-test fixture; the check passes on 335 entries. `tools/check_retail_bugs.py` comment parsing and file listing have gaps that predate slice 10: if `git ls-files` fails for any reason (e.g. a corrupt index) the checker silently falls back to a filesystem walk, which also counts git-ignored files; in `.S` files a spaced directive (`# define X "RETAIL BUG (kept): ID"`) is taken as a comment; `;` after an instruction is accepted as a marker comment (the self-test relies on it); a backslash-newline inside `*/` is not followed; an empty register with no markers passes with `0 entries`; a malformed duplicate marker passes when a valid one exists elsewhere.
  evidence: Slice 10 code review (Codex gpt-6.2-sol, blind and edge-case layers, 2026-11-24). None affects the current tree: the check passes on 331 entries.
- source_spec: `docs/implementation/spec-1-10a-divide-helpers-match-the-host-filter.md`
  summary: SPLIT 2026-11-25 into Story 1.10b1 (FE, DYNAMIC, ADVDRV, BOOSTER; spec-1-10b1-fe-dynamic-advdrv-booster-divides.md), 1.10b2 (PANELS) and 1.10b3 (DEMO), whose entries are in deferred-work.md; the combined entry follows unchanged. Story 1.10b: the six modules whose inline `div`/`idiv` asm relies on the trap move onto `include/fs98/divide.h`: FE (`fe.c:254,262,277`), DYNAMIC (`dynamic.c:183,193,202`), PANELS (`panels.c:75,87,96,105`), BOOSTER (`booster.c:788,797`), ADVDRV (`advdrv.c:571`), plus DEMO's deliberate fault (`demo.c:2256` `fault_div`, DEMO-10, a design decision). The proof is their difftests under wine, after checking each harness's repair model against the filter.
  evidence: Story 1.10 split at its Checkpoint 1 (2026-11-25) into a foundation and two waves; asm becoming C changes code by construction, so these need behavioural proof.
- source_spec: `docs/implementation/spec-cleanup-1-deps-retail-ids-norm-pe.md`
  summary: RESOLVED by `tools/check_build_wiring.py` (Cleanup 3a, 2026-11-25): Nothing re-checks the new rebuild edges automatically: a recurring incremental-build check is wanted (touch `tools/data_images.txt`, `advdrv_relocs.inc`, `fe_library.c`, a gauges input; delete a generated header; a wrong pinned hash; assert the exact recipe sets and a lint-only second build).
  evidence: the touch, delete and bad-hash proofs were one-off runs (the spec's Implementation Notes); removing the `data_images.txt` edge from `ofs_step` would pass every recurring check.
  review (cleanup 2 spec review, Codex gpt-6.2-sol, 2026-11-25): it needs a scratch configure and build (a copied build is tied to its source path), stable recipe identifiers, the absent-`bin/gauges-all` case, and the bad-hash restore.

- source_spec: `docs/implementation/spec-cleanup-2-tooling-guards.md`
  summary: RESOLVED by `tools/check_build_wiring.py` (Cleanup 3a, 2026-11-25): Nothing recurring asserts that the codegen check stays wired into `ofs_arena_lint`: removing its `COMMAND` in `cmake/OpenFS98.cmake` passes every recurring check. Wanted: a scratch-CMake test that drops a flag and requires a command-only target such as `graph` to fail first.
  evidence: cleanup 2 review; the wiring proof was a one-off run (the spec's Implementation Notes).

## Resolved by spec-cleanup-3b (2026-11-25)

- source_spec: none
  summary: RESOLVED by spec-cleanup-3b (cmake_verify tree guards, GUARD.json, session quiesce, resume rule): A break runner killed by `cmake_verify.py`'s timeout leaves its mutation in the tree. The timeout uses `killpg(…, SIGKILL)`, so no cleanup runs. Story 1.3's p13 kept `sim1r-breaks`' `>=` mutant in `src/sim1/sim1_small.c:843`, and every later SIM1 build in p13 used it (`sim1rdiff-run`, `sim1native-flights` and both smoke runs). Fix it with the parallel-verification work: each break runner mutates its own tree copy, never the tree it was started from. Until then, `cmake_verify.py` should send SIGTERM and wait before SIGKILL, the runners should restore on SIGTERM, and the verifier should check the tree is unchanged after each break step.
  evidence: found 2026-11-21 when re-running p13's `sim1rdiff-run`. It differed in `op_crash_count` (GLOBAL +0xb7c) because of the leftover mutant; the current tree gives 0 differ. Restoring the line in p13 was enough. `main`, `g3d`, `hg2d` and `controls` in p13 were clean.
  review (cleanup 2 spec review, Codex gpt-6.2-sol, 2026-11-25): a leak must stop the run and block resuming; protected paths must be told apart from the expected `bin/` outputs; the break-line classification needs fixing; and `cmake_verify.py --self-test` currently raises `IndexError`.
- source_spec: `docs/implementation/spec-1-4-module-data-decompiled-no-raw-dumps-in-git.md`
  summary: RESOLVED by spec-cleanup-4-raw-data-guards.md (2026-11-25) (the allowlist ratchet against HEAD in tools/check_raw_dumps.py; the image-extent half moved to 4b and stays in deferred-work.md): Nothing stops an entry from being added to tools/raw_dumps_allowed.txt.
  evidence: once the allowlist is committed, the check can fail when an entry is not in `git show HEAD:tools/raw_dumps_allowed.txt`; later modules should keep the sizeof assert or the tool should check the export's section bounds.
- source_spec: `docs/implementation/spec-1-4b-generators-reading-orig-and-world-tables.md`
  summary: RESOLVED by spec-cleanup-4-raw-data-guards.md (2026-11-25): Scripts reached only through a `tools/*.sh` wrapper are not seen by check (c).
  evidence: the rule matches `tools/<name>.py` named in `cmake/steps/*.cmake` and `cmake/targets.cmake` only.
- source_spec: `docs/implementation/spec-cleanup-3b-cmake-verify-tree-guards.md`
  summary: RESOLVED by spec-cleanup-4-raw-data-guards.md (2026-11-25): `cmake_verify.py`'s `break_verdict` selects a break suite by `'breaks' in cmd`. Classify parsed target names and direct runner invocations (`tools/*_breaks.py`) instead, with a test that an unrelated command containing `breaks` (a path, an argument) is not one.
  evidence: cleanup 2 and 3b spec reviews (Codex gpt-6.2-sol, 2026-11-25).

## Resolved by spec-cleanup-4b (2026-11-25)

- source_spec: `docs/implementation/spec-1-4-module-data-decompiled-no-raw-dumps-in-git.md`
  summary: RESOLVED by spec-cleanup-4b-image-extents.md (2026-11-25) (`obj=` and `extent=` in the manifest, `FS98_IMAGE_END` end symbols; was 4b, split from the raw-data-guards cleanup): check_data_image.py does not compare our image's own size (the structs' _Static_assert does for WINMSG and MPCHAT).
  evidence: later modules should keep the sizeof assert or the tool should check the export's section bounds. Spec review (Codex gpt-6.2-sol, 2026-11-25): COFF symbols cannot give object extents (alignment, aliases such as `_Linkage` inside `winmsg_image`, intentional sub-windows such as NUMERIC's `0x321` of `0x400` and SIMSUI's would fail 147 of 161 rows); use measured sizes or end labels with per-row declared sub-windows and padding; define scope for `tail=`, `.rdata`, `switch` and `bound`; a layout digest cannot establish extent, so `layout=` needs a manifest bootstrap and verification contract; editing `check_data_image.py` or `tools/data_images.txt` reruns the 30 hash-bearing build recipes and configure, with new PE timestamps; mutant proofs must get past the compile-time asserts and the existing hash.

- source_spec: `docs/implementation/spec-1-4-module-data-decompiled-no-raw-dumps-in-git.md`
  summary: Two harnesses differ from retail, both already before Story 1.x: `g3ddiff-meshc-run` (G3D with the portable mesh compiler, `FS98_PORTABLE_FP`) 43 of 20000 scenarios, some polygons emitted as `line(...)` where retail emits `v(...)` (e.g. scenario 747, op 14); `gauges-panels-run N=1000` (PANELS_STRICT, retail/rebuilt warning and suction gauges) 143 of 1000, heap block hashes and full state (first scenarios 6, 20, 28). Not investigated.
  evidence: ~/openfs98-verify/p14-final/g3ddiff-meshc-run.log, p14-bisect/new-panels-1000.log; the same scenario lists from 27371fb in p14-bisect/old-meshc-b.log and old-panels-1000b.log (tree ~/openfs98-verify/p14-old).

- source_spec: `docs/implementation/spec-1-4z-two-harness-differences-fixed.md`
  summary: Fix the two pre-existing 1.4 harness differences, both probably harness artifacts. `g3ddiff-meshc-run` (43/20000): `g3ddiff.c` never matches `g3d_mesh_precision` (24 since `48756cd`) to retail's 53-bit default. `gauges-panels-run` (143/1000): `gauge_pointer()` does not normalise pointers into a rebuilt gauge's image outside `.data` (different `.rsrc` RVA and image base). The draft spec is ready for Checkpoint 1.
  evidence: read-only analysis 2026-11-25; `48756cd` is an ancestor of `27371fb` (same scenario lists); `all-gauges-panels` (which normalises those words) gave 0 differ in ~/openfs98-verify/p14-final. Each needs one confirming wine run (in the spec) when the wine lock is free.
  resolved: Story 1.4z, 2026-11-26 (both harness differences fixed; `docs/implementation/spec-1-4z-two-harness-differences-fixed.md`).

- source_spec: `docs/implementation/spec-1-4z-two-harness-differences-fixed.md`
  summary: G3D's break runner `tools/g3d_breaks.py` marks a run that hung past 900 s as caught (`TimeoutExpired` sets `caught = True`), so 10 of the documented 278 caught at N=1000 are timeouts: the strict verdict (a break is caught only on exit 1 with a non-zero `N differ`) gives 268 caught, 7 proven equivalent, 42 missed. Apply the strict verdict in the runner, then rerun `tools/ofs g3d-breaks N=1000` from a frozen copy and update `docs/tools.md` and `docs/modules/g3d.md`. Pre-existing; Story 1.4z keeps 278 as the equality check for its unrelated change.
  evidence: Codex review of 1.4z (`~/openfs98-verify/p14z-code-review.out`, finding 7); `~/openfs98-verify/p14z-g3d-breaks/r_breaks.log` has ten `caught  hung past 900 s` lines.
  resolved: Cleanup 5a, 2026-12-10 -- the timeout rejection is source-verified at `tools/g3d_breaks.py:1370-1374,1432 (after the break_verdict import shifted the file by one line; the original citation was 1369-1378,1426-1437)` (`TimeoutExpired` sets `caught = False`, so a hang is a miss in both the full and portable modes); the strict count and the update of `docs/tools.md` and `docs/modules/g3d.md` follow the N=1000 rerun, pending in `deferred-work.md` (Cleanup 5a strict-count remeasurement).

- source_spec: `docs/implementation/spec-cleanup-5-break-verdicts-strict.md`
  summary: Cleanup 5c: `cmake_verify` checks each break row's anchored, command-specific summary (WORLD `M / N mutations detected` and `M/N actual differences`, FLIGHTS `N/N caught`, PANELS' separate categories, CONTROLS' compact form, parseable HOST expectations) together with a runner completion status carried through CMake and `tools/ofs`, distinct from a failed build dependency.
  evidence: split from cleanup 5 on 2026-12-10 (user); review findings 1 and 4 in `~/openfs98-verify/cleanup5/spec-review.out`.
  resolved: Cleanup 5c, 2026-12-10 (`docs/implementation/spec-cleanup-5c-cmake-verify-break-summaries.md`): `tools/cmake_verify.py` judges each break row from the runner's last summary of its command's own form (table of all 91 `*-breaks` targets) and the runner's exit status, carried by `tools/ofs_status.py` records written by the `*-breaks` targets' commands; HOST's and PANELS' expectations parse as documented.
## Resolved by spec-cleanup-6a (2026-12-10)

- source_spec: `docs/implementation/spec-cleanup-4b-image-extents.md`
  summary: RESOLVED by spec-cleanup-6a-data-image-guards.md (2026-12-10): `rdata=` and `switch=` windows in `tools/data_images.txt` name no object: they are content searches (unique, inside one section, relocation-checked), so which C object holds each `.rdata` range or switch table is not proven (4b covered the `.data` image, `tail=` and `bound=`).
  evidence: left out of scope by spec-cleanup-4b; an `rdata_obj=` field with the same `FS98_IMAGE_END` extents would close it.
  resolved: Cleanup 6a, 2026-12-10 (`rdata=` and `switch=` windows are read from their pinned owner objects; HOST's window is the one documented exception, see deferred-work.md; `docs/implementation/spec-cleanup-6a-data-image-guards.md`).

- source_spec: `docs/implementation/spec-1-4k-advdrv-sound-panels-controls-data.md`
  summary: RESOLVED by spec-cleanup-6a-data-image-guards.md (2026-12-10): Guard ADVDRV's 96 typed `.rdata` doubles (`advdrv_rdata` in `src/advdrv/advdrv.c`), SOUND's `sound_consts.inc` and NUMERIC's `fs98_numeric_rdata` (seven bit patterns, indices 0 and 3 read; slice 12) against later edits. gcc folds them into our literal pool, so no `rdata=` window exists. A retail-side check could parse the pool and compare it with retail's `.rdata`, with a per-build hash of the parsed values.
  evidence: slice 11 review; `--rdata 0x9000:0x300` finds 0 matches in ours; today the values are proven only by whole-DLL identity with the pre-slice build.
  resolved: Cleanup 6a, 2026-12-10 (`fold=` rows: 149 source values parsed and compared with retail, hashed per build; `docs/implementation/spec-cleanup-6a-data-image-guards.md`).

- source_spec: `docs/implementation/spec-1-4m-global-hg2d-data.md`
  summary: RESOLVED by spec-cleanup-6a-data-image-guards.md (2026-12-10): Guard `src/hg2d/hg2d_projective_tables.inc`, the tail tables from retail's `.text` whose words are retail code addresses, with a check against retail's `.text` at the addresses its header lists, and a per-build hash.
  evidence: slice 13 Codex review; once `gen_hg2d_data.py` is gone, only DLL identity proves them.
  resolved: Cleanup 6a, 2026-12-10 (`tails=hg2d`: 12 arrays against retail's `.text` spans, hashed per build; `docs/implementation/spec-cleanup-6a-data-image-guards.md`).

## Resolved by spec-cleanup-6c (2026-12-13)

- source_spec: `docs/implementation/spec-1-4o-main-data.md`
  summary: RESOLVED by spec-cleanup-6c-main-g3d-blocks.md (2026-12-13): the first bullet of deferred-work.md's "Type more of `src/main/main_image.inc` by structure" — the G3D command blocks at +0x2386..+0x34fa as `OP()` lines from the entry points in `main_natives.inc`, with a re-parse as G3D has. The span [+0x2384,+0x3500) is now 686 `OP()` lines and nine data lines between the `MAIN G3D span` markers, and `main_bytecode_problems` re-parses it against retail's opcode table, relocations and image bytes (four self-test cases: canonical, one-byte, wrong-length, dropped-line). The radio retuning and dialog descriptor bullets stay open.
  evidence: slice 15 code review.
  resolved: Cleanup 6c, 2026-12-13 (`src/main/main_image.inc`'s G3D span and `tools/check_data_image.py`'s `main_bytecode_problems`; `docs/implementation/spec-cleanup-6c-main-g3d-blocks.md`).

## Resolved by cleanup 6e4 audit (2026-12-13)

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: RESOLVED by cleanup 5a-5c (ca40f7e, 2026-12-10; `docs/implementation/spec-cleanup-5a-runner-audit.md`, `docs/implementation/spec-cleanup-5-break-verdicts-strict.md`): the WORLD weather and wareas runners no longer accept the `UI DIFFER ownership` retail-side guard as a caught break. Both runners bind verdict lanes (`tools/world_weather_breaks.py:110`, `tools/world_wareas_breaks.py:165`), the shared `NativeLane` vetoes ownership and retail-side (`side=0`) records (`tools/break_verdict.py:145-155`), and the verdict manifest tests ownership-only transcripts to catch zero (`tools/break_verdict_manifest.py:313-316`, expect `crashed`). The remaining ask — a distinct harness exit status for retail-side and fixture failures — stays open in deferred-work.md under Cleanup 5d.
  evidence: audit 2026-12-13: `python3 -B tools/check_break_verdicts.py` passes its 34 native label checks and the WEATHER/WAREAS ownership fixtures; its only 2 failures are preservation checks of `tools/check_data_image.py` and `tools/check_modules_ofs.py` against ca40f7e (those tools changed in cleanup 6c and 6e3), unrelated to this entry.
  resolved: Cleanup 5a-5c, ca40f7e, 2026-12-10 (`tools/break_verdict.py`'s `NativeLane` ownership veto; `tools/break_verdict_manifest.py` ownership specials; `docs/implementation/spec-cleanup-5a-runner-audit.md`).

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: RESOLVED by cleanup 5a-5c (ca40f7e, 2026-12-10; `docs/implementation/spec-cleanup-5c-cmake-verify-break-summaries.md`, `docs/implementation/spec-cleanup-5c-summary-forms.md`): `cmake_verify`'s break verdict checks the runner's summary line and its exit status together (`tools/cmake_verify.py:322`, "exit %d with a summary of %d caught, %d missed"), and parses WORLD's `N/N detected` (form F2, `tools/cmake_verify.py:245`) and FLIGHTS' `N/N caught` (form F1, `tools/cmake_verify.py:244`).
  evidence: audit 2026-12-13: `python3 -B tools/cmake_verify.py --self-test` rc=0; the self-test covers `0/0 caught` with exit 0 and `2/2 caught` with exit 2 as FAIL (`tools/cmake_verify.py:426-427`).
  resolved: Cleanup 5a-5c, ca40f7e, 2026-12-10 (`tools/cmake_verify.py` summary-form parsing and combined verdict; `docs/implementation/spec-cleanup-5c-cmake-verify-break-summaries.md`).

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: RESOLVED by cleanup 5a-5c (ca40f7e, 2026-12-10; `docs/implementation/spec-cleanup-5b-break-selectors-strict.md`): `flights_breaks.py` with a mistyped case name rejects the selection before anything runs, via the shared `break_select.Sel` (`tools/flights_breaks.py:625`), instead of selecting no case and reporting 0/0 caught with exit 0.
  evidence: audit 2026-12-13: `python3 -B tools/flights_breaks.py --check-selection 5 nosuchcase` prints `flights_breaks.py: unknown selection 'nosuchcase'` and exits 2 without running anything.
  resolved: Cleanup 5a-5c, ca40f7e, 2026-12-10 (`tools/break_select.py` selection validation; `docs/implementation/spec-cleanup-5b-break-selectors-strict.md`).

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: RESOLVED by cleanup 5a-5c (ca40f7e, 2026-12-10; `docs/implementation/spec-cleanup-5b-break-selectors-strict.md`): the `world-priority-breaks` target forwards SUITE to the runner (`cmake/targets.cmake:2778`, `${SUITE+--suite "$SUITE"}`), and `world_priority_breaks.py` validates the suite (`tools/world_priority_breaks.py:71-73`, unknown suite dies).
  evidence: audit 2026-12-13: the forwarding line and the runner's `--suite` handling at the file:line above; `git log -S '${SUITE+--suite' -- cmake/targets.cmake` names ca40f7e.
  resolved: Cleanup 5a-5c, ca40f7e, 2026-12-10 (`cmake/targets.cmake` SUITE forwarding; `docs/implementation/spec-cleanup-5b-break-selectors-strict.md`).

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: RESOLVED by cleanup 5a-5c (ca40f7e, 2026-12-10; `docs/implementation/spec-cleanup-5b-break-selectors-strict.md`): `mpdialog_ui_breaks.py` selects the requested mutants before evaluating anchors. `want()` (`tools/mpdialog_ui_breaks.py:353-355`) gates every anchor group in `run_suite` (`:367`, `:374`, `:386`, `:392`, `:404`, `:419`, `:424`, `:432`, ...), and `--build-only` validates CASE before anything is evaluated: "only the selected cases' anchors run" (`tools/mpdialog_ui_breaks.py:173-177`).
  evidence: audit 2026-12-13: the `want()` gates at the file:line above; `git log -S 'def want' -- tools/mpdialog_ui_breaks.py` names ca40f7e.
  resolved: Cleanup 5a-5c, ca40f7e, 2026-12-10 (`tools/mpdialog_ui_breaks.py` selection before anchor evaluation; `docs/implementation/spec-cleanup-5b-break-selectors-strict.md`).

- source_spec: `docs/implementation/spec-1-8g-break-runners-share-build-only.md`
  summary: RESOLVED by cleanup 5a-5c (ca40f7e, 2026-12-10; `docs/implementation/spec-cleanup-5b-break-selectors-strict.md`): the weather, time and copy native runners no longer copy a prebuilt baseline DLL into every case. `world_native.sources()` has no baseline parameter (`tools/world_native.py:36-46`) and every case compiles its own `WORLD_area.dll` through `dll_command` (`tools/world_native.py:51-56`, `:83-84`, `:106`); the three runners call `ui_main` without a baseline (`tools/world_weather_native_breaks.py:29`, `tools/world_time_native_breaks.py:37`, `tools/world_copy_native_breaks.py:27`). At ca40f7e^ the shared module still took `baseline_dll` and copied `bin/world-diff/WORLD_area.dll` (`git show ca40f7e^:tools/world_native.py:34,42-43,78`).
  evidence: audit 2026-12-13: the file:line above; `git show ca40f7e^:tools/world_native.py` shows the removed `baseline.dll` copy; `git log -S 'dll_command' -- tools/world_native.py` names 27a9e49 (slice 6b0 introduced the per-case compile) and ca40f7e removed the copy.
  resolved: Cleanup 5a-5c, ca40f7e, 2026-12-10 (`tools/world_native.py` baseline_dll parameter removed; `docs/implementation/spec-cleanup-5b-break-selectors-strict.md`).

## Resolved by cleanup 6e5 (2026-12-14)

- source_spec: `docs/implementation/spec-1-4-module-data-decompiled-no-raw-dumps-in-git.md`
  summary: RESOLVED by cleanup 6e5 (2026-12-14; `docs/implementation/spec-cleanup-6e5-raw-dumps-difftest-scope.md`): tools/check_raw_dumps.py scans tools/difftest/ too (rule (a) and the dump-file entries), and the four harness fixtures the review flagged are allowlisted through the "stricter rule:" exception. None of the four literal runs is retail data: g3ddiff.c holds a hand-made opcode pool, and the other three hold retail-derived address lists copied from disassembly listings (expected EIPs, entry RVAs, function addresses).
  evidence: each run's values packed at u8/u16/u32 (the first 32 bytes and the whole run) were searched in every file under orig/ (390 files): not found in any orig/ file at u8/u16/u32; per-file records in ~/openfs98-verify/cleanup6e5/implementer.md.
  resolved: Cleanup 6e5 (2026-12-14), one hand-made vector and three retail-derived address lists, allowlisted in tools/raw_dumps_allowed.txt: g3ddiff.c simple[] (lines 2341-2349, 97 u8, the mesh-program generator's opcode pool); hg2d_draw_suite.inc affine_divides[] run (lines 206-357, 240 u32, the SEH filter's expected-EIP list of retail HG2D affine divide sites, image base 0x20730000); multip_send.inc s_retail_rvas[] (lines 189-223, 270 u32, retail multip.dll internal entry RVAs from its listing, used as difftest dispatch test input); panels_funcs.inc (lines 2-35, 201 u32, PANELS.DLL function addresses from its listing; 98 of the 201 occur individually in orig/Modules/PANELS.DLL, the sorted run matches no table).

## Resolved by cleanup 6e6 (2026-12-14)

- source_spec: none
  summary: RESOLVED by cleanup 6e6 (`docs/implementation/spec-cleanup-6e6-runner-sigterm-restore.md`): the break runners restore their mutation on SIGTERM. `tools/break_select.py`'s `exit_on_sigterm()` turns SIGTERM into `SystemExit(143)` at import time, so every runner that imports `break_select` runs its `finally:`/`with:` cleanup instead of being killed outright; it installs only over `signal.SIG_DFL`, so a runner's own handler wins (`tools/mpchat_ui_breaks.py:66`, `tools/main_breaks.py`'s `--build-only` path). The six serial write-backs that were straight-line code moved into `finally:` blocks: `tools/window_breaks.py`, `tools/winmsg_breaks.py`, `tools/mpchat_breaks.py`, `tools/host_breaks.py`, `tools/main_breaks.py` and `tools/g3d_breaks.py`'s serial lane (its private and portable lanes were already guarded). The five runners whose restore was already in a `finally:` (`tools/analysis_breaks.py`, `tools/controls_breaks.py`, `tools/gauge_breaks.py`, `tools/reality_breaks.py`, `tools/sim1r_breaks.py`) now have that `finally:` run on SIGTERM. The 19 runners that do not import `break_select` needed no edit: the 6 `mpdialog_*` and 12 `world_*_native` import it transitively (`mpdialog_ui_breaks.py`, `world_native.py`) and write only scratch copies (safe), and `tools/multip_breaks.py` writes entirely under `/tmp`. The tree-copy half ("each runner should mutate its own tree copy, never the tree it was started from") stays open in deferred-work.md, with the audit as fresh evidence.
  evidence: cleanup 6e6 audit (2026-12-14), the 91-row table in the handoff (`/home/steve/openfs98-verify/cleanup6e6/implementer.md`): 80 safe, 5 needs signal, 6 unguarded, all 6 guarded; `python3 -B tools/check_runner_sigterm.py` PASS — the toy with the import exits 143 with the file restored, the control without it exits -15 leaving MUTANT (proving the handler is what restores), and the toy with its own handler installed before the import keeps it (exit 99).
  resolved: cleanup 6e6, 2026-12-14 (`tools/break_select.py`'s `exit_on_sigterm`; the six `finally:` blocks above; `tools/check_runner_sigterm.py`; `docs/implementation/spec-cleanup-6e6-runner-sigterm-restore.md`).

## Resolved by cleanup 6e8 (2026-12-14)

- source_spec: `docs/implementation/spec-1-4n-g3d-data-strict-mixed.md`
  summary: RESOLVED by cleanup 6e8 (`docs/implementation/spec-cleanup-6e8-cset-install-proof.md`): each `cset=` slot of the three `--mixed` rows is installed at attach. `tools/check_cset_install.py` loads each built DLL under Wine in a fresh private prefix with its own Xvfb, lets `DllMain(DLL_PROCESS_ATTACH)` run via `tools/difftest/csetprobe.c` (which exits without FreeLibrary, so the dumped window is the post-attach image), and checks that every `cset=` slot is non-zero and its `word - base` lies inside an executable section of the same DLL, and that every `ptrs=` entry's live word equals image base + target: HG2D 40/40 cset and 55/55 ptrs, G3D 22/22 cset and 154/154 ptrs, MAIN 47/47 cset and 455/455 ptrs. `--mutants` proves the check catches a missing store: six code-only mutants (one deleted Linkage store and one skipped first pointer store per module) in `git archive HEAD` scratch trees, each caught by the module's own check naming the right slot while the other check still passes, 6 of 6. The symbol-per-slot half of slice 6 (the unlisted slots, CONTROLS, SOUND) stays open.
  evidence: `python3 -B tools/check_cset_install.py` -> HG2D: cset 40/40 installed, ptrs 55/55 installed, other writes 0; G3D: cset 22/22 installed, ptrs 154/154 installed, other writes 95; MAIN: cset 47/47 installed, ptrs 455/455 installed, other writes 300; cset install: 3 of 3 modules pass. `--mutants` -> 6 of 6 caught; `--self-test` -> cset install: self-test passed. The informational "other writes" are fully explained in the handoff (`/home/steve/openfs98-verify/cleanup6e8/implementer.md`): HG2D 0 (every DllMain store hits a listed slot); G3D's 95 and MAIN's aligned neighbours are 4-byte-aligned words partly overwritten by unaligned `ptrs=` stores (offsets ≡ 1 or 2 mod 4 straddling two aligned words); MAIN's 300 are 68 `M32(V(0x208xxxxx))` dialog-callback stores, 23 NATIVE_CELL stores and 209 such neighbours, and every differing word is touched by an attach-time store.
  resolved: cleanup 6e8, 2026-12-14 (`tools/check_cset_install.py`, `tools/difftest/csetprobe.c`; `docs/implementation/spec-cleanup-6e8-cset-install-proof.md`).

- source_spec: `docs/implementation/spec-1-4o-main-data.md`
  summary: RESOLVED by cleanup 6e8: MAIN's 47 `cset=` Linkage slots are installed by `main_install()` (47/47, each non-zero and pointing into code), and the compiled pointer arrays match the checked `.inc`. `data_pointers` is `#include`d from `main_pointers.inc` (`src/main/main.c:111`) with `_Static_assert` pinning 455 entries, and check B proves all 455 are stored at attach (455/455, each live word == image base + target). The `retail_linkage` half: `retail_linkage` (`src/main/main.c:122`, `_Static_assert` 51) is retail's own 51 Linkage words — the `MAIN_LINKAGE_RETAIL` metadata of the same `.inc`, which `check_data_image.py` proves against retail — not a store target; `src/main/main_situation.inc:627-628` reads it back when a situation record reads the Linkage region. What the check proves is therefore that the 47 slots it shadows hold our installed pointers (check A, 47/47) and that `retail_linkage` itself stays retail's words (compile-time, from the same `.inc`). Both halves resolved.
  evidence: same run as above: MAIN: cset 47/47 installed, ptrs 455/455 installed, other writes 300; `--mutants` -> MAIN's cset mutant (delete `{ 0xc4, flight_open }`, image slot +0x184 = 0xc0 + 0xc4) and MAIN's ptrs mutant (skip `data_pointers[0]`, +0x1b0) both caught; `src/main/main.c:111-135` (the arrays and their `_Static_assert`s), `src/main/main_situation.inc:627-628` (the read-back).
  resolved: cleanup 6e8, 2026-12-14 (`tools/check_cset_install.py`, `tools/difftest/csetprobe.c`; `docs/implementation/spec-cleanup-6e8-cset-install-proof.md`).

## Resolved by cleanup 6e9 (2026-12-14)

- source_spec: `docs/implementation/spec-1-4u-mdl-data.md`
  summary: RESOLVED by cleanup 6e9 (`docs/implementation/spec-cleanup-6e9-resource-generators-narrowed.md`): Story 1.4's "only resources from orig/ at build time" no longer rests on self-declared `resource:` lines alone: `tools/check_resource_scripts.py` runs each of the 17 resource: generators against real and scrubbed copies of `orig/` (headers, the resource tree, the export-directory and base-relocation-directory ranges kept, every other byte 0xA5) and compares their outputs, and cleanup 6e9 narrowed the four that read more (gen_gauges.py, gen_simsui_native.py, gen_suction_data.py, gen_warning_data.py) so their build mode reads only the kept bytes — the .data/.rdata images, PANELS import words, relocation-target words, clamp bounds and whole-file hashes are `--check`-only — with every pressing gate a pin of the scrubbed view (`tools/resource_view.py`, `tools/resource_pins.txt`).
  evidence: cleanup 6e9 (2026-12-14): `resource scripts: 17 resources only, 0 reads more, 0 not runnable standalone`, exit 0 (was 13/4/0 at cleanup 6e7); the four build modes' outputs byte-identical against a scrubbed orig/ (the task 1 proof, the per-script table and the mutation results are in /home/steve/openfs98-verify/cleanup6e9/implementer.md); `tools/ofs resource-layout-check` runs the three new `--check` modes and the tool.
  resolved: cleanup 6e9, 2026-12-14 (`tools/resource_view.py`, `tools/resource_pins.txt`, the four generators' build/check split, the `resource-layout-check` target; `docs/implementation/spec-cleanup-6e9-resource-generators-narrowed.md`).

## Resolved by cleanup 6e10 (2026-12-15)

- source_spec: `docs/implementation/spec-1-4p-host-data.md`
  summary: RESOLVED by cleanup 6e10 (`docs/implementation/spec-cleanup-6e10-resource-pins-everywhere.md`): Check whether `gen_host_resources.py` (which reads `orig/FLTSIM98.EXE` in the `OPENFS98.EXE` build step) gives the same resources from another pressing. Add a pin or a pressing-independent check if it doesn't. Done: `gen_host_resources.py` calls `resource_view.check_pin('orig/FLTSIM98.EXE')` before reading it, like every other resource: generator now — all 17 check each retail input against `tools/resource_pins.txt` (143 pins), so a pressing whose view differs fails the build with "<path>: resource view differs from tools/resource_pins.txt (another pressing?)".
  evidence: cleanup 6e10 (2026-12-15): `resource scripts: 17 resources only, 0 reads more, 0 not runnable standalone`, exit 0; the FLTSIM98.EXE payload mutation (byte at 0x18d1a, inside a resource data blob) fails `gen_host_resources.py` with the exact mismatch message, the `.text` mutation (0x400, outside every kept range) and the unmodified control exit 0 with outputs identical to the task-2 baseline (offsets, exit codes and messages in /home/steve/openfs98-verify/cleanup6e10/implementer.md).
  resolved: cleanup 6e10, 2026-12-15 (`tools/resource_view.py`, `tools/resource_pins.txt`, the 13 remaining generators' check_pin calls; `docs/implementation/spec-cleanup-6e10-resource-pins-everywhere.md`).

## Resolved by cleanup 6e11 (2026-12-15)

- source_spec: `docs/implementation/spec-1-4o-main-data.md`
  summary: RESOLVED by cleanup 6e11 (`docs/implementation/spec-cleanup-6e11-main-image-records-typed.md`): Type more of `src/main/main_image.inc` by structure: the radio retuning records, using `radio_retune()`'s layout; and the clock and other dialog descriptors, using `main_clockdlg.inc` and `main_dialogs.inc`. Done: the six radio retune records at +0x748a..+0x751a are typed as one RETUNE(lat, lon, alt, box, box_alt, routine) per record, and the dialog exchange data as XDESC(kind, offset, subtype, var, relocate): the tables +0x1e0 x1 and +0x1f8 x5 (dialog 0x1203), +0x430 x15 and +0x560 x11 (the clock), +0x6b8 x5 (dialog 0x1305) and +0x1260 x4 (dialog 0x1304), plus the four dialog descriptors' proven 8-byte prefixes at +0x1a0, +0x308, +0x688 and +0x1238; the clock's five field callbacks at +0x418 are named but left raw. The image's bytes do not change.
  evidence: cleanup 6e11 (2026-12-15): the normalised hash (tools/norm_pe.py) is 0a40c3c8761282e0d3fe51f53f08d52543c6291eb53282731cb04d565a799173 before and after, check_data_image.py --hash MAIN rc 0, the parsed image has 0 overlaps and matches the built DLL exactly, and two one-byte mutants (+0x7496, a radio record; +0x6bc, an exchange descriptor) each give a different hash and fail the hash check with the differs diagnostic at rc 1 (the task-1 inventory, the decoded records and the negative-control output are in /home/steve/openfs98-verify/cleanup6e11/implementer.md).
  resolved: cleanup 6e11, 2026-12-15 (`src/main/main_image.inc`: the RETUNE and XDESC macros and the typed blocks; `docs/implementation/spec-cleanup-6e11-main-image-records-typed.md`).

## Resolved by cleanup 6e14 (2026-12-18)

- source_spec: `docs/implementation/spec-1-4f-window-acontain-dynamic-data.md`
  summary: RESOLVED by cleanup 6e14 (`docs/implementation/spec-cleanup-6e14-window-constants-checked-against-retail.md`): `tools/gen_window_data.py` now parses the `text_constants` initializer in `src/window/window.c` and checks the 22 masks, the zero block and the pitch/zoom words against the retail values read from `orig/Modules/WINDOW.DLL` at every build, not only against the script's own literals, so a typed-constant edit that drifts from retail fails WINDOW's build step instead of resting on s14 identity and `windowdiff` alone. The tail stays a build-time copy from retail; the entry keeping the script a `gen:` step until WIN-2 is fixed is unchanged.
  evidence: cleanup 6e14 (2026-12-18): happy path — the generator exits 0 and `bin/window/window_text_tail.inc` is byte-identical before and after (sha256 71172c7ea6b33820b3adcfbb125de914c0a46717d89942d1626f0dc1c89638ec); the full CMake step `ofs_all_step_25` rebuilt `bin/WINDOW.DLL` with the identical tail and its `check_data_image --hash WINDOW` passing. Mutants (drifted window.c copies passed as the third argument): mask drift (0x3F to 0x3E), pitch drift (0x4000 to 0x4001), zero block ({ 0 } to { 1 }), a removed zero block (shape change) and a renamed initializer each exit 1 with the named message.
  resolved: cleanup 6e14, 2026-12-18 (`tools/gen_window_data.py`; `docs/implementation/spec-cleanup-6e14-window-constants-checked-against-retail.md`).

## Resolved by cleanup 6e15 (2026-12-18)

- source_spec: `docs/implementation/spec-1-8b-controls-panels-gauges-use-arena-h.md`
  summary: RESOLVED by cleanup 6e15 (`docs/implementation/spec-cleanup-6e15-gauges-breaks-n-reaches-the-harness.md`): The panels and gauges break runners' verdicts can now supply the spec's acceptance fallback. `panels_breaks.py` was made strict by Story 1.10b2 (2026-11-30, the 400 unit vectors printed as pinned); the gauges verdict lane (`bv.lane('gauges')`: exit 1 plus a whole-line mismatch record, crashes, timeouts and guard exits never credited) was bound by cleanup 5a; and `tools/gauges_breaks.py` (warning and suction) now takes the scenario count from the environment `N=` (digits-validated via `break_select.digits`, exit 2 otherwise, default pinned 100 until the cleanup 5a strict-count remeasurement reruns the published counts), passes it to `gaugesdiff.exe`/`suctiondiff.exe` instead of the hardcoded `100`, scales the per-case watchdog the way `run_gaugesdiff.sh` budgets 180 s for 20000 scenarios (`max(30, 180 * N // 20000)` s), and prints the count in its summary. A mutant's verdict can now be compared at any N, including 20000.
  evidence: cleanup 6e15 (2026-12-18, logs in ~/openfs98-verify/cleanup6e15/): baseline vs candidate parity at the default N — warning 14 caught + `bitmap` FAILED (the documented uncredited miss pending 5d, identical to baseline) and suction 24 caught + `bitmap` FAILED, verdict lines byte-identical before and after; `N=0` fails the first case with the harness's own guard ("'0' is not a positive count", exit 2), which the hardcoded `100` could never produce — proof the count reaches the harness argv; `N=500` reruns the warning suite with verdict lines identical to the baseline; `--check-selection` still gives 15 warning and 26 suction ids, and `N=abc` / `N=` exit 2 with the usage line.
  resolved: cleanup 6e15, 2026-12-18 (`tools/gauges_breaks.py`; `docs/implementation/spec-cleanup-6e15-gauges-breaks-n-reaches-the-harness.md`).

## Resolved by FRAMELOCK +0x10 flag-word fix (2026-12-18)

- source_spec: `docs/implementation/spec-1-9h1-fe-registers-explicit.md`
  summary: RESOLVED by `docs/implementation/spec-framelock-linkage-flag-word.md`: FRAMELOCK's register tracer now skips the recognized `+0x10` flag word (`0xe0000000` in CHAIN, `0xd0000000` in FE, `0xc0000000` in WINDOW) when finding the end of a Linkage, so FE's service cells from `+0x18` on are wrapped and recorded by `tools/reg_contracts.sh FE`. FACIL-side provenance keeps using stack-neutral tracing because FRAMELOCK's wrapper disturbs the stack.
  evidence: 2026-12-18 logs in `~/openfs98-verify/framelock-fix/`: the pre-fix FRAMELOCK run (`fe-before.log`) gave `0 of 0 slots called have a finding`; `tools/ofs framelock` rebuilt FRAMELOCK cleanly (`build.log`), and the fixed `tools/reg_contracts.sh FE` (`fe.log`, exit 1 due to register BREAKS) recorded 16 of FE's 31 Linkage functions called (`+0x18` 5,235 calls through `+0x7c`) with all four flights `same identical` frames; `tools/reg_contracts.sh CHAIN WINDOW` (`chain-window.log`, exit 1) recorded 3 of 5 and 6 of 32 functions called with all eight flights `same identical`. The newly visible register findings and the uncalled-function coverage are logged as a new deferred-work.md entry.
  resolved: `docs/implementation/spec-framelock-linkage-flag-word.md`, 2026-12-18 (`tools/drive/framelock.c` `wrap_module` flag-word exception).
