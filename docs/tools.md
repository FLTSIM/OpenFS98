# Tools and CMake targets

Every harness and analysis script, moved out of the README. The full list of
verification commands with their expected results and run times is in
[Baselines](#baselines) below; this is what each one is. Setup is in
[building.md](building.md).

`tools/ofs TARGET VAR=value ...` runs a CMake target (`cmake/targets.cmake`) with make-style parameters:
`VAR=value cmake --build "$OFS_BUILD" --target TARGET`, `OFS_BUILD` defaulting to `build/win32-retail`. The
targets are the retired Makefile's and `tools/*.mk`'s, same names and defaults (`clean`, `help`, `install` and
`revert` are `ofs_clean`, `ofs_help`, `ofs_install` and `ofs_revert`); `tools/modules.sh` answers the module-list
queries (`modules-of`, `installed-path-of NAME`, ...).

Every gcc invocation takes the one semantic flag set, `OFS_MODULE_FLAGS` in `cmake/toolchains/win32-retail.cmake`:
`@MODULE_FLAGS@` in `cmake/steps/*.cmake` and `cmake/targets.cmake`, `module_flags.FLAGS` (`tools/module_flags.py`)
in Python. A new harness or break build adds it and does not spell those flags.

| | |
| --- | --- |
| `tools/ofs difftest-run` | drive a rebuilt module and retail over identical synthetic state and diff the result; `N=...` sets the vector count |
| `tools/ofs utildiff-run` | compare individual rebuilt UTIL services against retail's, service by service |
| `tools/ofs utildiff-portable` | the same with the x87 assembly compiled out, as an ARM build would use |
| `tools/ofs optionseventsdiff-run` | Options.DLL's dialogs and tab pages: retail's routines and ours over the same logged stubs of MFC, SIMSUI, Win32 and HOST, with randomised fixtures, mid-call mutations and (`MODE=unwind`) a throw at every call; `tools/ofs options-breaks` breaks it on purpose; `tools/ofs options` builds the native DLL |
| `tools/ofs numericdiff-run` | compare all NUMERIC formatter/parser ids and ranged parses against retail |
| `tools/ofs test-gauges` | build-only: the two hand-written test gauges (`737-400.WARNING_ENUNCIATORS.GAU`, `CESSNA_182.SUCTION.GAU`) into `bin/gauges-diff/` from the committed `src/gauges/{warning,suction}_{data,pointers}.inc` and the `.res` from `orig/`, then `--hash` on both; every target that runs them (`gaugesdiff-run`, `suctiondiff-run`, `gauges-panels-run`, `gauges-game-run`, `suction-game-run`, `suction-breaks`) and `data-images` depend on it |
| `tools/ofs data-images` | re-prove the 161 converted data images (`.data`, the `.rdata` ranges of ANALYSIS, REALITY, MULTIP, PANELS, CONTROLS, HG2D, HOST and SIM1, MULTIP's switch table, MAIN's text tail via `tail=`, the ADVDRV, FACIL, FE, HG2D, G3D, MAIN, MULTIP and PANELS pointer lists via `ptrs=` (the two test gauges' `GAUGE_DATA`/`GAUGE_CODE` lists, and the 120 gauges' `GAUGE_REBIND` lists of `src/gauges/images/<NAME>/rebind.inc`, count slots from `.data`'s start although the image starts at the ImportTable export; a `GAUGE_REBIND` target is an RVA in retail's `.text`, `.data` or `.rdata`, and the lines are retail's relocations in retail's order; 95 of the gauge rows also pin `.rdata=`, the other 25 drop it as unused and `gauges-tables-check` covers their `rdata.inc`; `--hash` takes several `MODULE DLL` pairs, which the gauges step runs once for all 120 and the MDL step for the 11 MDLs; the 11 MDL rows are `--linked at=_mdl_data`: ours and retail's relocations in the window are the same offsets, data targets the same place relative to the image, code targets in our `.text`, `--hash` also hashing the relative targets; Sopwith's literal is an extra `rdata=` window), and HOST's `HOST_RT_CODE_POINTER`/`HOST_RT_DATA_POINTER` rows via `rawptrs=`, for an image without relocations, and SIMSUI's 0xc400-byte image bound at load via `bound=`: retail's unrelocated window plus the 2,129 `SIMSUI_RELOC_*` rows of `src/simsui/simsui_native_tables.inc` classified as the generator does) against the reference CD, row by row from `tools/data_images.txt`, then run its self-test; every row's window must also be exactly one C object of ours (cleanup 4b): `obj=SYMBOL` names it (the linked DLL's `_SYMBOL` and its local `_SYMBOL_end`, emitted by `FS98_IMAGE_END(SYMBOL)` in `include/fs98/image_end.h`, once per image object in its defining TU, adding no section bytes and no export), no `extent=` means the whole object, `extent=prefix:SIZE` (ATC, NUMERIC, and DEMO, MULTIP, WEATHERM, whose objects are rounded up) a prefix of an object whose size is pinned to SIZE (`:zero` also requires the slack past the window to be zero bytes with no relocation in it), `extent=suffix:OFF` (the MDLs) the part from `+OFF` to its end; `tail=` must be the whole `_main_text_tail` object and `bound=` the whole SIMSUI block (no `extent=` allowed, `len` must be 0xc400); only a hash mismatch (one match with another digest, or a stale pointer-list or bound= digest) is downgraded to a warning under `UPDATE=1`: every symbol, anchor-section, bounds, extent, header, relocation-in-window, missing-field or ambiguous-match failure stays a hard error, and `UPDATE=1` never writes `obj=` or `extent=` (the legacy two-file command line has none and keeps its content search); every `rdata=` window and MULTIP's `switch=` is read from its pinned owner object (cleanup 6a): the map `WINDOW_OWNERS` in `tools/check_data_image.py` keys module, retail RVA and length to the C object, its linked section, size and the window's offset in it (`docs/implementation/spec-cleanup-6a-windows.md`; the 95 gauge windows are `gauge_rdata` of `src/gauges/gauge.h`, checked against the gauge's `layout.h`), the owner's start and `_end` symbols (`FS98_IMAGE_END`, for the gauges only when `tools/build_gauges.py` sees an `rdata=` row and defines `GAUGE_RDATA_END`; the `rdata_marker` stamp makes only the affected gauges recompile) must resolve, and the window and any pinned slack (REALITY `[0x19c,0x1000)`, CONTROLS `[0x264,0x268)`: zero, no relocation) are read there; HOST's 0x200 bytes are the one documented exception and keep the unique linked-byte check (deferred-work.md); `fold=advdrv|sound|numeric` guards the 149 constants gcc folds into our literal pool (ADVDRV's 96 doubles at RVA 0x9000, NUMERIC's seven words at 0x5010, SOUND's 45 doubles from 0x5000 and `K_D6FE0` at 0x6fe0): the source is parsed with a narrow grammar (no conditionals, duplicates or unsupported syntax), canonicalised to binary64 or integer bits, compared with retail in `--orig` and hashed in `--hash`; `tails=hg2d` pins the 12 `projective_*_tails` arrays of `src/hg2d/hg2d_projective_tables.inc` (shape, 72 row VAs, each its own linked `.rdata` object) and compares each row with the 2,352 relocated words of retail's `.text` at those VAs; a missing or stale `fold=`/`tails=` digest fails `--orig` unless `UPDATE=1`, which rewrites it only after the row passes; `UPDATE=1` rewrites the manifest's hashes for rows that pass (docs/building.md) |
| `tools/ofs atcdiff-run` | drive retail and OpenFS98 ATC side by side over random scripts of ATIS, clearances and frames, comparing every import call and the whole `.data` image; `N=...` sets the count |
| `tools/ofs acontaindiff-run` | the same for ACONTAIN, against generated aircraft trees: loads, lists, queries and models, with file I/O passed through and fake `.SIM`/`.MDL` modules, comparing every import call, GLOBAL, the heap and the `.data` image |
| `tools/ofs sim1` / `sim1-install` / `sim1-revert` | build SIM1 into `bin/SIM1.sim`, install at `Sim/SIM1.sim`, or restore the verified original; included in shared build/install/revert |
| `tools/ofs sim1-regression-run N=20000` | `src/sim1/sim1.c`'s six services and fifteen state operations (its isolated test builds), including forced relocation |
| `tools/ofs sim1rdiff-run` | the decompiled SIM1 routines (`src/sim1/sim1_small.c`) against retail one at a time, over in-flight snapshots; `sim1r-breaks` breaks them on purpose, the routine contracts are committed in `src/sim1/sim1_tables.inc`, `sim1-snapshots` the snapshots |
| `tools/ofs sim1`, `tools/ofs sim1native-flights` | the native SIM1.sim (`src/sim1/sim1_small.c` over retail's data, `src/sim1/sim1_native.c`, data in `src/sim1/sim1_data.inc` and `sim1_rdata.inc`, resources from `tools/gen_sim1_native.py`) and its game acceptance, the 74 scripted flights against retail; all 74 stock flights, 1,200 passes with controls, comparing per-pass SIM1 numeric state and rendered frames in disposable game copies; `tools/ofs sim1-install` installs it |
| `tools/ofs mdls` / `tools/ofs mdls-install` / `tools/ofs mdls-revert` | build, install or restore all eleven normal/crash MDLs; included in shared build/install/revert targets and used by `tools/ofs run` |
| `tools/ofs mdl-normal-diff-run` | all eight normal MDL update callbacks against retail, at preferred and forced-relocation addresses: state, entire `.data`, GLOBAL, copy calls and preserved registers; `N=...` sets inputs per model (70,000 by default); callback slice only, no MDL installation |
| `tools/ofs mdl-normal-breaks` | six isolated callback mutations, each required to produce its expected behavioral mismatch |
| `tools/ofs mdl-normal-modules` / `mdl-normal-modules-run` | build all eight drop-in normal MDLs and compare their loaded lifecycle, update callbacks, relocated data and resources against retail (70,000 scenarios per model in three address modes by default) |
| `tools/ofs mdl-normal-module-breaks` | six isolated broken DLL builds; require the expected pointer/data/lifecycle/resource mismatch |
| `tools/ofs mdl-normal-game` / `mdl-normal-render-break` | compare scripted view/control frames on eight flights in private otherwise-retail games (`JOBS=1..4`), or prove that turning the rendered RG aircraft changes the frames; primary game remains untouched |
| `tools/ofs mdl-crash-modules` / `mdl-crash-diff-run` | build the three crash MDLs from the decompiled `src/mdl/mdl_crash.c`; compare lifecycle, CHAIN callbacks, state, data, live registers and import events against retail (2,000 scenarios per model in two address modes) |
| `tools/ofs mdl-crash-breaks` | the decompiled crash models broken on purpose (`tools/mdl_crash_breaks.py`, run from a frozen copy) |
| `tools/ofs hostrtdiff-run N=...` | the decompiled host runtime (`src/host/runtime/`) routine by routine against retail FLTSIM98.EXE (`tools/difftest/hostrtdiff.c`, its models in `hostrt_semantics.inc` and `hostrt_windows.inc`; `HOSTRT_COVER=op,text` counts coverage); tables, `.rdata` and the image's pointers from `src/host/runtime/host_rt_tables.inc` (committed; `tools/ofs host-rt-tables-check` re-derives it with `tools/gen_host_rt_tables.py` over `tools/host_rt_survey.py`'s routine list) |
| `tools/ofs dividediff-run N=...` | `include/fs98/divide.h`'s six helpers against retail's divide filter `0x4119a0` and ours (`tools/difftest/dividediff.c`): real `div`/`idiv` executed, each filter repairing the fault from a vectored handler, registers, EIP step, flags and hit count compared three ways; N random vectors per helper plus fixed ones |
| `tools/difftest/divrepair.h` | Story 1.10b1: the host's integer-divide repair for a whole-module harness (advdrvdiff, boosterdiff, dynamicdiff). The vectored handler calls `divrepair_handle`: a divide fault in a registered module's executable section is repaired by `fs98_host_rt_divide_filter` (`src/host/runtime/host_rt_divide.c`, built into the harness with `-Iinclude -Isrc/host/runtime`) and counted per retail VA outside the transcript; CHAIN/UTIL (dynamicdiff) stay exempt. `divrepair_report` ends the run with `divrepair: <module> retail|ours: <n> repairs <va>:<count>@<first scenario>...` and `outside, unrepaired, ours faults, filter-read guard` counters, and **fails the run** (reported apart from `N differ`) on a fault outside the sections, one the filter does not repair, a 16-bit memory divisor whose four-byte filter read would leave readable memory (the deferred 1.10a filter-read quirk, not reproduced), and any divide fault on our side. Environment: `DIVREPAIR=off` is the raw control (today's handling), `DIVREPAIR_OURS=repair` repairs ours too (the "repaired old" control with the pre-1.10b1 asm modules). advdrvdiff and boosterdiff also run their directed vectors after the random scenarios (`ADV_NO_DIRECTED=1` / `BOOSTER_NO_DIRECTED=1` skip them, `BOOSTER_ONLY=k` runs one) |
| `python3 -B tools/check_keep_entries.py` | Story 1.9b (also runs on every cmake --build, with the arena lint): every `FS98_KEEP_*`/`FS98_ENTRY` invocation and `FS98_KEPT` binding (and `FS98_ENTRY_NOPOP`) in `src/`, UTIL's included (Story 1.9c), equals a row of `tools/keep_entries.txt` as a multiset (46 entries: 39 `c`, 4 `c-asm`, 1 `thunk-out`, 2 `thunk-in:<reg>`; 3 thunk rows). UTIL's 31 rows also name the Linkage byte offset (`bindfile|slot`) that the expanded `util.c` must hold at exactly that offset, and a `c-asm` body (`sqrt16`, `sqrt32`, `double_to_int`, `double_to_int64_low`) may hold only the asm statements its `asm|target|n|kind|statement` rows pin (kind `x87`: memory operands, the `"st"` clobber, x87 loads/stores; kind `image-end`: `FS98_IMAGE_END_IN`'s expansion). Each owning unit is preprocessed with `i686-w64-mingw32-gcc -E` and its recipe's flags: each `c` target and thunk body is defined once with no `asm`, each thunk label once with exactly its row's instructions. The `thunk-in` rows may only shrink (vs HEAD's table, or `--prior FILE`). `--self-test` runs the failing and passing fixtures |
| `python3 -B tools/check_div_asm.py` | Story 1.10 (also runs on every cmake --build, with the arena lint): no hand-written `div`/`idiv` (any suffix, AT&T or Intel) in a `src/` string literal, asm statement or `.S` file beyond the per-site rows of `tools/div_asm_allowed.txt` (`file\|function\|mnemonic\|statement`; PANELS' four and DEMO's one: b2 and b3 delete them), which may only shrink (also vs HEAD, or `--prior FILE`). Runs no compiler but expands the macros itself (object and function-like, `#` and `##`) at each asm statement, joins the template from its literals, expands `{a\|b}` dialect alternatives before splitting it into statements and strips any number of leading labels (`1:`); a template that does not resolve to literals is a site `?`; the allowlist is compared with multiplicity; `--self-test` runs the cases (comments, labels, escaped tabs, adjacent literals, macro halves and stringification, dialect alternatives with a newline, five labels, `cltd; idivl`, unresolved and macro-fed templates, x87 `fdiv`/`fidiv` excluded) |
| `tools/ofs host-exe` (`tools/ofs host-rt-exe`) | `bin/OPENFS98.EXE`, the executable from the decompiled runtime and the services (`src/host/host_rt_exe.c`); fly it with `tools/frames_many.sh` and `HG2D_FRAMES_HOST`, drive its dialogs with `tools/host_runtime_ui.sh` and `HOST_UI_EXE`; its resources from `tools/gen_host_resources.py` (the `.rsrc` tree only) |
| `python3 -B tools/norm_pe.py [--peh2] FILE...` | the identity gate's PE normaliser: prints `<sha256>  <path>` for each PE32 with the timestamps, checksum and `CSWTCH.<n>` numbering zeroed. Default mode is what Story 1.7 and the Story 1.8 gate used (`pehash_norm.py`); `--peh2` is Story 1.4 slices 10-17's (`peh2-legacy.py`: whole-file `_CSWTCH.N`, first 16 hex digits). Exit 2 if any file is not a readable PE32; `--self-test` checks both modes on synthetic PEs |
| `python3 -B tools/check_build_wiring.py [--self-test]` | the build's wiring in a scratch copy (`mkdtemp`, or under `$OFS_WIRING_SCRATCH`; removed on exit, each build in its own process group): one full configure and build (`openfs98`, then `difftests`), then cleanup 1's rebuild cases (touch `tools/data_images.txt`, `advdrv_relocs.inc`, `fe_library.c`, a gauges source; delete `all_panels.inc`; remove `bin/gauges-all`; a wrong WINMSG hash) and the lint wiring (ADVDRV's recipe without `-fno-ipa-icf` must stop `graph` and `openfs98` before any step runs). Each case asserts the exact set of step ids that ran, and that a second build runs none. Needs `orig/` (copied) and a toolchain; prints `build wiring: <k> cases, <N> steps, ok`. **`OFS_STEP_LOG=FILE`**: with it set, every `ofs_step` recipe that runs first appends its step id (its first output) to FILE; unset, nothing changes. |
| `python3 tools/check_raw_dumps.py [--self-test]` | no raw retail dump in git beyond `tools/raw_dumps_allowed.txt`, and every script CMake runs that reads `orig/` listed there as `gen:`, `resource:` or `oracle:`. Check (c) follows the `tools/*.sh` wrappers CMake runs, parsed as shell (quotes, `$D`, `$(dirname "$0")`, `exec`, `source`, python options, here-docs, simple assignments): a script reads `orig/` when its own arguments, source or imports say so, not when another command in its wrapper does. A ratchet compares the allowlist with `git show HEAD:` (pending edits, not history): dump-file and `gen:` entries may only be removed, a `gen:` script may not be relabelled or renamed (git-detected renames, untracked files included, carry its category), and a new dump-file entry needs a `stricter rule:` reason, an unchanged file, a pending edit to the tool, the current rule flagging it and HEAD's rules (run in a subprocess) not flagging it. The repository's top level must be the tool's root; an unborn HEAD or one without the allowlist skips the ratchet with a note; git runs from the tool's root with `GIT_DIR`, `GIT_WORK_TREE` and `GIT_INDEX_FILE` removed from its environment, so a pre-commit hook works; a dangling HEAD in a repository with commits fails. Not checked: that a new `oracle:` or `resource:` entry really is one, and scripts run via `xargs`, a variable interpreter or `eval`. |
| `python3 tools/host_rt_breaks.py [N]` | the decompiled host runtime broken on purpose (run from a frozen copy) |
| `tools/ofs mdl-crash-game` / `mdl-crash-render-break` | three private 1,200-pass crash flights (`JOBS=1..3`) requiring the intended crash MDL, or a valid pose mutation required to change rendered frames; source flights and primary game untouched |
| `tools/ofs sounddiff-run` | the same for SOUND, against generated `SOUND.CFG` trees and the CD's seven: frames, events, wind, faders and CHAIN messages, with a model of the host's voice engine, comparing every import call, GLOBAL, `FLTSIM98.CFG`, the heap and the `.data` image |
| `tools/ofs dynamicdiff-run` | the same for DYNAMIC, against the dynamic-scenery programs of the CD's twelve airport BGLs, often mutated, and three synthetic blocks: frames, the three CHAIN lists, the user's aircraft and MULTIP's players steered onto what the programs test; faults and hangs compared as outcomes |
| `tools/ofs fegriddiff-run` | FE's grid conversions (`+0x60`..`+0x6c`), retail and OpenFS98 loaded side by side and called directly over every table edge at every level and random values; a fault in either side counts as a difference |
| `tools/ofs fediff-run` | FE's assembly engine and compiled-C file services, retail and OpenFS98 loaded side by side over the extracted CD scenery/texture tree plus self-checking synthetic compressed-texture and BGL-section fixtures, comparing every import call and output, GLOBAL, the heap and the whole `.data` image |
| `tools/ofs landmediff-run` | LANDME's seven-state landing assistant against retail, each side backed by its own retail FE over the real scenery tree; compares every import call, GLOBAL, the heap and both modules' whole `.data` images |
| `tools/ofs facildiff-run` | whole-module FACIL against retail, each side backed by a separate retail FE: a synthetic five-level rebuild, 20,000 seeded synthetic caches through the `+0x18`/`+0x1c`/`+0x20` queries, then the real CD index (with all sixteen boosters) and 10,000 dialog scenarios driven by a stand-in for World.DLL; compares the caches, call transcript (with string comparisons), returned records, GLOBAL, heap and both modules' state |
| `tools/ofs boosterdiff-run` | whole-module BOOSTER, worker thread included: retail and OpenFS98 run in turn over identical cache trees (four CD boosters, synthetic ones with every record type), the thread drained after every operation by counting posted 0x401s against SetEvents; MessageBoxA and the file calls hooked and logged; compares the transcript, the whole `.data` image, both heaps, GLOBAL, FE's records and the cache trees |
| `tools/ofs windowdiff-run` | whole-module WINDOW: retail and OpenFS98 in turn over scripts of windows created, closed, maximised, painted frame after frame through every eye mode and transition, and laid out in situations; a model of the host's window services and z-order, and of its filter that repairs integer divide faults; compares the transcript (with each frame's eye), the whole `.data` image, the arena and GLOBAL. `tools/ofs window-breaks` breaks the module on purpose, one place at a time, and checks the harness notices |
| `tools/ofs mpchatdiff-run` | whole-module MPCHAT, the chat window: retail and OpenFS98 in turn over scripts of sessions begun and ended, player lists, chat lines sent and received, the menu command and keys, window messages and the user's typing and selection, against a model of USER32 (windows, ListBox, Edit, RichEdit, scroll state) hooked into both import tables; compares every call, the whole `.data` image, the heap and the model. `tools/ofs mpchat-breaks` breaks it on purpose |
| `tools/ofs winmsgdiff-run` | whole-module WINMSG, the message bar: retail and OpenFS98 in turn over scripts of messages shown, appended, cleared and run frame after frame (plain and scrolling, split to fit), with a model of the host's window record and heap, a CHAIN that answers the done message and re-enters, and situation records; compares the transcript with every string drawn, the whole `.data` image, the arena and GLOBAL. `tools/ofs winmsg-breaks` breaks it on purpose |
| `tools/ofs realitydiff-run` | whole-module REALITY, crashes and damage: retail and OpenFS98 in turn through every crash gate, the countdown, the reload and the crash analysis (a stand-in for its dialog, retail UTIL and NUMERIC), the stress rolls and the cracked windscreen; HG2D's lines logged with their colour and view; compares the transcript, the whole `.data` image, the arena, GLOBAL and UTIL's and NUMERIC's state. `tools/ofs reality-breaks` breaks it on purpose |
| `tools/ofs analysisdiff-run` | whole-module ANALYSIS, landing and manoeuvre analysis and course tracking: retail and OpenFS98 in turn over the frames, the landing thresholds, the compaction, the trail and all three dialogs (a stand-in for the dialog engine, retail UTIL and NUMERIC), with the register leftovers retail reads (CHAIN's, memset's, the CD MSVCRT memmove's) modelled; HG2D's lines and G3D's display list logged; compares the transcript, the whole `.data` image, the arena, GLOBAL and UTIL's and NUMERIC's state. `tools/ofs analysis-breaks` breaks it on purpose |
| `tools/ofs controlsdiff-run` | whole-module CONTROLS: retail and OpenFS98 side by side over commands (through the dispatcher and CHAIN list 0xb), the axis, engine and pilot-event entries, the CHAIN frames, the joystick poll and watcher over scripted sticks, the key bindings, force feedback and the key-assignment dialog; the host's profile services passed through to fixture CFG files, models of its accelerator tables and joysticks, a DirectInput 5 stand-in and a stand-in for Options.DLL's dialog; compares GLOBAL, the whole `.data` image, the import-call transcript and the profile files. The eight directed vectors (`zoom-24`, `cells`, `chain-edx`, `mouse-hook`, `reentrant`, `smoke-off`, `exit-confirm`, `pilot-demo-context`) run first on both sides and print `directed <name>: N variants, K differ`; env `CONTROLS_DIRECTED_ONLY`, `CONTROLS_DV`, `CONTROLS_EDX`, `CONTROLS_PINLOG`, `CONTROLS_LEFTOVERS`, `CONTROLS_ECXLOG` (`CONTROLS_NOECX` is audit-only) (docs/modules/controls.md). `tools/ofs controls-breaks` breaks it on purpose |
| `tools/ofs panelsdiff-run` | whole-module PANELS: retail and OpenFS98 in turn through the gauges installed in `game/` (OpenFS98's rebuilt ones since 2026-11-14) and the CD's panel files over scripts of aircraft loaded, frames, resets, situations, commands, windows and paints, against stubs of the host, GLOBAL, CHAIN, MAIN, WINDOW and the HG2D model, with GDI virtualised; compares the transcript, the `.data` image, every block and each gauge's data. `tools/ofs panelsunit-run` calls its 28 image routines alone; `tools/ofs panels-breaks` breaks it on purpose. Divide faults in either PANELS image (Story 1.10b2): `PANELS_DIVMODE=converted` (the default) repairs retail's through `host_rt_divide.c`'s filter with every read guarded and the fixed rule at the three DISP8 reciprocals (`0x1000419d`, `0x100044bc`, `0x100048cd`; the raw-against-fixed live and controlled deltas are printed as `divide: probe` lines), and any divide fault in ours fails the run; `legacy` (the old `div_fixup` on both sides), `raw` (recorded and unwound) and `repaired-old` are controls; the gauge modes take `legacy` or `converted` only. A repair failure (an unrepaired or unguardable retail divide, a probe result other than the exact one, a divide in a converted ours, or `div_fixup` failing ours in `repaired-old`) makes the run exit 6 in place of the 0 or 1 its transcripts would give; setup still exits 2 before anything is compared (an unknown `PANELS_UNIT`, `PANELS_DIVMODE` or `PANELS_FIXTURE`, a unit lane whose setup fails on either side, a replay.bin that is there but short), and the watchdog (4) and the unhandled-fault handler (5) can end the process first. DEP is turned on for good at start and checked (a call into a data page must fault) before the arena is mapped and after the modules load, since wine otherwise maps every page executable once retail's DLL (no NX_COMPAT) loads: a jump into data faults where it lands and is an ordinary `FAULT`. `divide:` lines at the end give the repairs per side and VA; `lane` lines the selected, executed, compared and skipped counts (the only allowed skips: replay with no replay.bin, and in `directed` the two fixtures an old build's unit table lacks); `PANELS_RECORDS=file` writes one record per lane, seed and side (status, phase, every guarded fault with the first's code and RVA, unwinds, repairs, the comparator's mode, extent and verdict, the digests of the compared extent and of the whole transcript). `panelsdiff.exe directed` (in `bin/difftest`, after `tools/ofs panelsunit`; `PANELS_FIXTURE=name` for one) runs 44 fixtures that reach each of retail's 42 divides and assert its VA, count and repaired EAX:EDX, and the continuation |
| `tools/ofs gauges` / `tools/ofs gauges-install` / `tools/ofs gauges-revert` | build, install or restore all 120 gauges, also included in the shared targets |
| `tools/ofs mdl-images-check` | the committed MDL images against retail (`tools/gen_mdl_images.py --check`, needs `orig/`, `objdump` and `cc`; writes nothing): each model's `layout.h`, the host-compiled bytes of `data.inc` and `src/mdl/mdl_manifest.json`; exit 1 naming the file and the first differing line; `--self-test` checks that a moved, extra, missing or duplicated slot in `.data` is rejected |
| `tools/ofs gauges-tables-check` | the committed gauge tables against retail's full analysis (`tools/gen_gauges.py --check`, needs `orig/`, `objdump` and `cc`; writes nothing): each gauge's `layout.h`, `rebind.inc`, line of `src/gauges/gauges_manifest.json`, and the host-compiled bytes of `data.inc` and `rdata.inc` (the 25 gauges whose `.rdata` the compiler drops included); exit 1 naming the gauge |
| `tools/ofs gauges-check N=20000` | all 1,317 exposed entries: complete data/resources, PANELS transcript, raw x87 results/flags; add `GAUGES_RELOCATE=1` to force relocation |
| `tools/ofs gauges-breaks` | 348 independent collection mutations; requires explicit mismatches |
| `tools/ofs gauges-panels N=1000` | same rebuilt PANELS on both sides with retail/rebuilt gauge collection; strict state/heap/surface/transcript comparisons |
| `tools/ofs all-gauges-hangs` | 16 watchdog comparisons for the two compass callbacks' retail nontermination |
| `tools/ofs gaugesdiff-run` | first gauge, `737WARNG`: retail/rebuilt callbacks, complete data image and bitmap; 20,000 scenarios both at its preferred base and forcibly relocated. `gauges-breaks` requires explicit failures from 15 isolated mutations |
| `tools/ofs suctiondiff-run` | Cessna suction: full callback/data/two-bitmap comparison; 20,000 scenarios plus 240,288 numeric vectors across x87 precision/rounding modes, repeated under forced relocation. `suction-breaks` checks 26 isolated mutations |
| `tools/ofs gauges-panels-run N=1000` | same PANELS on both sides, retail/rebuilt warning and suction gauges, other gauges retail; whole-panel scripts and strict fault-outcome comparison in a private Wine prefix; N defaults to 1000 (the harness stops at 1800 s). 0 of 1000 differ, warning 336/336 and suction 348/348 loads (2026-11-26; it differed on 143 before Story 1.4z: retained heap pointers into gauges Wine had moved, `docs/open-differences.md`). `gauge_stale_selftest()` runs at each start: it drives the production heap comparison (retained pointers, DIB rows, changed live owner, changed resource, numeric words) and stops with exit 2 on a failure |
| `tools/ofs gauges-game-run` | 737 Hong Kong flight, retail twice then rebuilt warning gauge, 900 FRAMELOCK passes; requires actual selected-gauge loads and identical frames in private game copies |
| `tools/ofs suction-game-run` | Cessna St George flight, retail twice then rebuilt suction gauge, 900 FRAMELOCK passes; requires actual gauge loads and identical frames in private game copies |
| `tools/ofs g3ddiff-run` | whole-module G3D, the 3D pipeline: retail and OpenFS98 in turn over generated scenery programs (every opcode, with operands steered onto the boundaries they are compared with), the depth queue, the Linkage services and the CHAIN callbacks run frame after frame over FE's scene stream (stubs of FE, HG2D, CHAIN, WINDOW and the host; retail UTIL and WINDOW), the host's divide repair modelled; compares every import call, every register, the whole `.data` image, GLOBAL and the arena after every operation. 20,000 scenarios, 0 differ (~5 min). `tools/ofs g3d-breaks` breaks it on purpose |
| `tools/ofs g3dmeshdiff-run` | the mesh compiler (`0x38`) three ways -- retail's own G3D.DLL, the C on the x87, the C on its software 80-bit float -- over generated polygons under 24-, 53- and 64-bit precision: 100,000 polygons, 0 differ. `tools/ofs g3ddiff-meshc-run` runs `g3ddiff` with the portable compiler in the module, built at 64-bit precision (`-DG3D_MESH_PRECISION_DEFAULT=64` on that object only: `g3ddiff` runs retail's compiler under the `0x037f` control word `__fpreset` leaves, while the game's default for the portable path is 24): 20000 scenarios, 0 differ (2026-11-26; it differed on 43 at the 24-bit default). `tools/ofs g3d-portable-breaks` breaks that portable path (2 mutations of the software float, both caught at N=2000) |
| `tools/ofs multipdiff-run` | whole MULTIP harness: all eleven public entries, transport/workers, profiles, protocols, dialogs and CHAIN callbacks; 43 suites of 20,000 scenarios plus dispatch-family reruns, guarded packet boundaries and mixed lifecycle scheduling |
| `tools/ofs multip-breaks` | verify MULTIP differential coverage with deliberate mutations in isolated DLLs in `/tmp`; send, receive, worker and DirectPlay slice targets are also available; crashes and fixture errors do not count |
| `tools/ofs multip-smoke` | temporarily boot FS98 with the rebuilt MULTIP as `MULTIPLAYER.DLL`, require module/gauge loading and the exact replacement, then restore the previous DLL |
| `tools/ofs multip-acceptance` | run the 20,000-case harness, all 456 mutations, whitespace check and temporary game smoke test serially |
| `tools/ofs demodiff-run` | whole-module DEMO: retail and OpenFS98 in turn over the CD's six videos and synthetic ones with every record class, recording, playback, instant replay and the four dialogs' callbacks (retail UTIL's catalogue, a stand-in for the host's dialog engine); faults compared as outcomes, runaway ops cut at a fixed count; compares the transcript, the whole `.data` image (code pointers through a learnt pairing), the arena, GLOBAL and the trees. With `DEMO_DV=demo-40-pair` or `DEMO_DV=demo-event-context`, run the directed fixtures only |
| `tools/ofs fesldiff-run` | FE's `+0x78`, the Scenery Library, retail against OpenFS98 over a writable fixture with sandboxed drive letters, driven by a stand-in for World.DLL's nine dialogs; compares the call transcript (with string comparisons and the world files left on disk), FE's `.data`, GLOBAL and the heap; faults are compared as outcomes |
| `tools/difftest/facilwitness.c` | Story 1.9h1: an unpainted FACIL witness, built by a script (no CMake target). One FE and one FACIL (retail's by default, or named), with the facilities and airport dialogs driven by plain calls into FACIL's callbacks: no painting, no FE wrapper. `facilwitness.exe fixture case [airports [FE FACIL]]`: case 1 is the Airport dialog's runway list, case 2 the facilities rows (prints each row and a digest of its runway ends), case 3 a direct FE `+0x88`. Phase A traced it with gdb (`~/openfs98-verify/p19h1/phaseA.sh`) |
| `tools/ofs facildiff-fe-run` | the same harness with OpenFS98 FE behind OpenFS98 FACIL, against retail FE behind retail FACIL: both reimplementations together over the real CD index and the dialogs (`Q=`/`D=` set the phase sizes, 2,000 each by default) |
| `tools/ofs weathermdiff-run` | the same for WEATHERM: updates, frames, resets, scenery effects and list operations, comparing every import call, GLOBAL, the heap and the `.data` image |
| `tools/ofs chaindiff-run` | drive retail and OpenFS98 CHAIN side by side over random re-entrant callback scripts; `N=...` sets the count |
| `tools/ofs ofstest-run` | run assertions *inside* the sim, where the host is reachable; `ofstest-remove` takes the module back out |
| `tools/ofs world` | build World.DLL into `bin/WORLD.DLL` as part of the shared module build |
| `tools/ofs world-install` / `tools/ofs world-revert` | install World at `English/World.DLL` (saving the retail file as `English/World.DLL.orig`) or restore the retail DLL; `alerts-`, `help-`, `sim-` and `views-install`/`-revert` do the same for the other English DLLs |
| `tools/ofs world-game-ui` | drive the installed World module through the retail game's menus and owner callbacks on a disposable copy; see [modules/world.md](modules/world.md#shared-buildinstall-and-game-owner-acceptance) |
| `tools/ofs sehfix-install` | put `SEHFIX.DLL` in `Modules\`, which hands the divide faults wine swallows back to the host's repair, so the 3D view does not freeze; `sehfix-remove` takes it out, `sehfix-log` shows what it repaired (see [wine.md](wine.md)) |
| `tools/ofs util-trace` | boot the sim with a UTIL that counts every service call, and list what ran; `UTIL_TRACE_SECS=` for a longer session to play in |
| `tools/hg2d_frames.sh` | the running game on a virtual clock, every frame checksummed: retail HG2D twice, then ours, in private copies, compared frame for frame, on a private Xvfb; `HG2D_FRAMES_ALL=1` compares the whole game, all retail against all ours; the Direct3D screenshot recipe uses `HG2D_FRAMES_MODE=640x480x16` (see the script) |
| `tools/ofs references` (`tools/record_references.sh`) | record retail's reference logs once: 131 cases (74 flights, 56 scripted, 1 GLOBAL dump), each flown twice on a game staged fresh from the CD, no sound, software renderer, 900 passes, into `bin/references/` with a committed manifest `tools/references.txt`; `CASES="flight/PARIS ..."` and `REFERENCES_OUT=` for a subset; see [Retail reference logs](#retail-reference-logs) |
| `tools/ofs graph` | module id and dependency table, read live from `orig/` |
| `tools/impscan.py FILE` | which imported services a module calls, by import and slot |
| `tools/ofs hostmap` | the host's service table: location, classification, and which libraries each service calls |
| `tools/ofs compare` | section sizes of each built module vs. the retail one |
| `tools/pesurvey.py FILE...` | sections, linker version, exports, debug dir |
| `tools/dumplinkage.py FILE [n]` | dump a module's `Linkage` / `ImportTable` |
| `tools/pressing_catalogue.py catalogue SOURCE OUT.json` / `compare REF.json OTHER.json` | catalogue a CD pressing (ISO, raw 2352-byte images under any name, MODE1 or MODE2 BIN/CUE including a CUE naming its BIN by an absolute path, or a folder; images through `7z`): each file's size and SHA-256, and each PE's link date, image base and per-resource SHA-256; `compare` prints a Markdown summary (exit 1 on any difference) of changed files, split into rebuilt code with identical resources and changed resources. The reference's catalogue is `bin/pressings/reference.json`; the ISO, the BIN/CUE made from it and `cd/` catalogue identically (Story 7.1) |
| `python3 -I tools/addon_survey/unpack.py SOURCE PRODUCT OUTDIR`, then `analyze.py DB.json OUTDIR...` and `final.py DIR` | static survey of add-on media (`docs/native-port/payware-survey-2026-12-09.md`): `unpack.py` opens a disc or archive recursively (ISO, raw and BIN/CUE images, zip, 7z, RAR through `unrar`, MS and InstallShield 5 cabs in place, MS-compressed `_` files, InstallShield 3 `.Z` and Setup Factory through the PKWARE DCL decoder `blast.py`) and keeps every PE exporting `Linkage` as `OUTDIR/bins/<sha256>.bin`, with provenance in `found.jsonl` and anything it could not open, or only partly opened, in `unopened.jsonl`; `analyze.py` reads imports, exports and the `Linkage` header; `final.py` splits FS98, FS2000 and Microsoft binaries and prints the feature table against the freeware baseline. Results are in `bin/addon-survey/` (freeware: 239 binaries; payware: 2,663 FS98-targeted) |
| `tools/guest/x86_record.c` | ground truth for the guest interpreter (Story 8.1): a freestanding `-m32` program (build line in the file, no multilib, no wine) that records integer, flag, `setcc` and x87 results on this CPU into `bin/guest/x86_results.txt` (182,359 lines, the same bytes every run); only SDM-defined flags and x87 condition bits are kept |
| `tools/guest/check_x86_results.py FILE` | checks the recorder's output against an independent model of the integer ops and the exact x87 loads: 102,825 lines agree, 0 disagree; a wrong `adc` or an unmasked shift flag is caught |

## Baselines

Every verification command with its expected result and run time. These exact numbers are the
current baseline: a run reporting fewer comparisons or any mismatch has regressed.

A break that crashes the harness (a harness guard, an unstubbed call) is a miss, not a catch; the break suites'
counts were re-run on 2026-11-17 under that rule, and the misses are named. The same misses come out through
the old Makefile (MAIN's `menu` and `aircraft` suites checked at the commits their counts were recorded at), so
the older, higher counts were crashes counted as catches. "Missed" means the harness reported 0 differ: a gap in
what it compares.

`python3 -B tools/cmake_verify.py build/win32-retail RESULTS [-j N] [--in-place] [--baselines FILE] [--clean-slots] [--only S] [--lines N,N] [--factor F] [--list] [--clear-stop]`
runs this block (179 lines) and records each as `RESULTS/NNN.json`/`.log`, with `report.md`. By default every line runs in a
**slot**: a disposable copy of the tree it was started in (`RESULTS/slots/K`, outside the start tree), with its own `bin`,
a copy of `game`, a self-contained copy of `~/.wine` (`WINEPREFIX`, `FS98_DIR` and `OFS_BUILD` point into it) and a
template (`K.template`) it is rsync-reset from after every line, so a break runner's mutant source, a rebuilt module, an
installed module or a game write never reaches a later line. `-j N` (default 1) runs up to N lines at once, one per slot;
`--in-place` keeps the old behaviour (the start tree, serial). **Solo lines** (those needing an X display, writing the
game directory or running `FLTSIM98.EXE`) run with no other line running; lines of one **conflict group** (`host-breaks`
with `hostdiff-run`, `g3d-breaks` with `g3ddiff-run`/`g3ddiff-meshc-run`, whose runners `pkill -f` their harness
machine-wide) never overlap. `main-smoke`, `smoke`, `ofstest-run` and `util-trace` are preceded by `ofs_install` into the
slot's game. After a line the processes the slot owns are stopped; a changed file under the slot's `cmake`, `docs`,
`include`, `src` or `tools` fails the line (`tree_changed`). A timeout sends SIGTERM, then SIGKILL 60 s later.
`--clean-slots` deletes `RESULTS/slots` at the end. `--bin-skip-mb N` (default 256; 0 copies everything) is the size above which
a `bin/` subdirectory of the start tree (run output) is not copied into a slot: a live `bin` is about 106 GB, and the
required fixtures inside a skipped directory are still copied. `RESULTS/meta.json` ties the records to the Baselines list; another
list is refused unless `--lines` names what to re-run. The tables and the disk use are in the script's docstring.
**Tree guards.** One protected inventory serves both modes: `cmake`, `docs`, `include`, `src` and `tools` (content, symlink
targets, untracked files) plus every top-level file and symlink such as `CMakeLists.txt`. Not protected, as run outputs, fixtures or
too large: `bin/`, `build*/`, `game/`, `orig/`, `cd/`, `wineprefix/`, `.git/`. `--in-place` writes `RESULTS/GUARD.json` (atomically)
before each line, empties the line's session after it (SIGKILL to survivors; a process that called `setsid` itself is not tracked),
and checks the inventory: a change records the row as FAIL with `tree_changed`, stops the run (`stopped: line N changed the tree`) and
leaves the marker `stopped`; a crash or interrupt mid-line leaves it `running`. Every later start of that results directory, in either
mode, refuses unless the Baselines list is unchanged and the tree equals the marker's inventory (the refusal names the paths: restore
them), then re-queues line N; `--clear-stop` goes on after a deliberate edit; `--lines` and `--only` neither bypass nor clear it. A new
results directory starts clean. Slots also check the slot against its template after each reset and the start tree after each line
(a write through a symlink); either stops the queue. Records and `meta.json` are written atomically; a truncated record or a `.json`
without its `.log` is moved to `earlier/*.partial` and re-run. Each line runs with an inherited `UPDATE` dropped (`UPDATE=1` rewrites
`tools/data_images.txt`; verification runs with it unset). `python3 -B tools/cmake_verify.py --self-test` runs the module's asserts, including that `is_break` (a `-breaks` target, or an executed `tools/<name>_breaks.py|.sh` after python's options; `-c`/`-m` and short command lines are not breaks) selects the same Baselines lines as the old `'breaks' in cmd` test. **Break rows (Cleanup 5c).** A break row is PASS only when the runner's last summary line of *its command's own form* (a table of all 91 `*-breaks` targets in `cmake_verify.py`: `C/T caught`, WORLD's `C / T mutations detected` and `C/T actual differences`, `T breaks, C caught, E proven equivalent (...); missed: ...`, PANELS' `T mutants, C caught, M missed, U did not build`, CONTROLS' `C caught, M missed`, and so on), the documented counts (parentheticals dropped first, so HOST reads `505 breaks, 467 caught, 15 proven equivalent`; no documented figure changed) and the runner's exit status agree: no summary, `T==0`, `C>T`, counts that do not add up, a foreign form, a partial summary with exit 0, all caught with exit 1 and any exit other than 0 or 1 (PANELS' `BUILD ERRORS` is 2) are FAIL, even when the expected numbers appear elsewhere in the log. Runners with no summary (MDL normal and module, the MPDIALOG runners) need exit 0 and a `caught` line per case, and are PASS only when a documented total equals the line count, else UNCHECKED. Every command of a `*-breaks` CMake target runs through `tools/ofs_status.py TARGET I N -- sh -c CMD`, which, only when `cmake_verify.py` sets `OFS_STATUS_DIR` and `OFS_STATUS_NONCE` (a fresh directory and nonce per attempt), writes `<dir>/<TARGET>.<I>.json` (`nonce`, `target`, `i`, `n`, `rc`) after the command and passes its status through; otherwise it only runs the command. `cmake --build` reports Make's 2 (Ninja's 1) for any failure, so the records tell a runner's own exit from a failed prerequisite (`prerequisite`), a refused selection (`selector`, command 0 with exit 2), an earlier command (`prep:N`), a missing or stale record (`status-missing`) and `inconsistency`; the row's `reason` and `report.md` name it. The transport is proven under Unix Makefiles only: the scratch Ninja driver prints SKIP when `ninja` is not on `PATH` (it was not on this machine), so Ninja's status handling is untested. Rows carry a break-verdict version, and a resumed results directory runs older break rows again. A plain line (`python3 tools/x_breaks.py`) uses the process exit. `GUARD.json` also holds the session of each running
line (pid, boot id and the leader's starttime; every line starts behind a pipe gate released only after the guard holds it, so a verifier
killed in between leaves a child that exits without running) and the lines it covers: a start first empties those sessions (SIGKILL; an
unreadable `/proc` entry is never killed and refuses the start), so an orphan of a killed verifier cannot write after the check, and then moves
every covered line's record aside. Once a start-tree change is recorded every line in flight stays in the guard. Slots keep a guard for the whole run (deleted only
after the final start-tree check; every worker failure checks the start tree first); with `-j N` the check and the guard update run under
the queue lock. A second verifier on one results directory is refused (`flock` on `RESULTS/.lock`), and RESULTS may not be the start
tree or hold `cmake`, `docs`, `include`, `src` or `tools`. The inventory records a FIFO, socket or device as `special:<mode>` without opening it,
and an unreadable subtree stops the run. Limits: a process that called `setsid` itself, a reused pid inside the scan's window, a zombie
group leader with live threads and a crash with power loss (no directory fsync) are not covered.
**Private G3D verification.** Run `python3 -B tools/g3d_breaks.py --jobs N [N_SCENARIOS] [NAME...]`
from a frozen tree with the staged G3D harness and DLLs. The flag takes precedence over `BREAK_JOBS`,
and the direct runner defaults to one. It accepts a single positive ASCII integer and rejects
`--jobs` with `--portable`. Direct width one runs in the tree. Widths above one use
`tools/break_pool.py`'s private pool and its RAM and disk caps. The queue explicitly uses that pool
at every width. The private scored and line-fixture harnesses run under `setarch -R wine`.
`--line-matrix` checks the complete line fixture inventory for every selected mutation.
A build failure, guard, incomplete comparison or timeout cannot score.
The runner keeps catalogue order. The in-tree serial runner retains its late DLL restore or rebuild
and its original evidence paths. With `P19G_BREAK_EVIDENCE` set, scored logs, errors and status files
are under `fields/` and line-matrix evidence is at the evidence directory root. Set
`P19G_WINE_LOCK` for serial story locking. Private runs use their own lease gate.

Each private worker copies the frozen tree, configures a fresh Win32 cache and uses one compiler job
inside its slot. The private runner saves the staged DLL or the supplied `G3D_BREAK_RESTORE_DLL`
and restores those bytes on exit if the caller's staged DLL is missing or differs from the saved copy.
The seed starts as a copy of `~/.wine` in scratch. The runner checks procfs for the shared wineserver
before and during the copy and refuses a live server. The copy retains the original Wine architecture.
The seed and slot prefixes use private Xvfb displays starting at :200. The runner sets and verifies
`ShowCrashDialog` as DWORD zero in the seed and each slot, drains the seed, and freezes it read-only.
The shared prefix and its value of 1 are left alone. Scratch and prefix paths must be outside
`~/.wine` and free of symlinks.

The private lifecycle in `tools/private_workers.py` tracks the worker token and verified PID/start-time
ancestry. Linux child subreapers
keep detached Wine and build descendants attributable to their worker until they exit. Cleanup allows
up to 30 s for the private server to drain, then stops Xvfb. A cleanly drained timeout is a miss.
Exit 3 names a quarantined worker. Its registry entry remains even if further evidence writes fail.
Once the lease is abandoned, use `python3 -B tools/private_workers.py --recover WORKER_DIR` to retry
verified cleanup. The direct pool keeps its inventories under `bin/g3d-private`. The lifecycle
self-test (`python3 -B tools/private_workers.py --self-test`) uses Xvfb, xdpyinfo and Wine stubs.

The queue template in `~/openfs98-verify/cleanup7` defaults to `nproc`, reserves 8 GiB of available RAM
and 13 GiB of scratch, and budgets 4 GiB RAM and 4 GB disk per slot. It recomputes capacity after
staging and seeding. Direct and template runs share reservations and worker leases through
`~/openfs98-verify/private-leases/`. In template `run` mode, `--locked-plan` runs flights, frames,
Direct3D, register checks and sound controls serially under `~/openfs98-verify/wine.lock`. The locked
phase starts after the private phase has drained and requires the exclusive gate and an empty worker
registry. The template records phase timings, sampled peak RSS and scratch by worker, and timestamped
harness overlap. In the private lane, `BREAK_POOL_RECORD` is an ordered JSON array with build and
harness exits, verdicts, matched summaries, directed footers and coverage. It defaults to `records.json`
in the evidence directory. Set `P19G_BREAK_EVIDENCE` to select the directory. By default the direct
private runner creates a fresh directory in `bin/`. Named raw streams, argv, status and timestamps
are under `cases/`. The comparator verifies the complete argv and checks each named break's exit,
verdict and required witnesses against the g2j archive. The archived breaks used a randomised layout.
Widths 1 and N require byte-identical `compare.tsv` files, including summaries, directed footers and
coverage. Corpus results retain their exact archive pins.

The archived private proof passed at widths 1 and 12 in **12153 s and 3741 s**, respectively, a
**3.25×** speedup. Both widths caught 140/141 scored breaks with the archived `plane-facet-skip`
miss and completed all 118 inherited and all 8 broad fixture runs. The locked steps are outside
these timings. [Cleanup 7 proof and launch command](implementation/spec-cleanup-7-parallel-queue.md#verification)

**Legacy break pools.** HOST, OPTIONS and SIM1R still use `BREAK_JOBS=N` for a pool and width one for the
in-tree runner. The pool copies the prefix into
`bin/break-pool/<runner>-<pid>/<slot>` along with the source tree and needed bin inputs.
`BREAK_POOL_KEEP=1` keeps cleaned workspaces. `BREAK_POOL_RECORD=FILE` writes ordered results.
`Worker.kill_hang` and `slots.cleanup` use prefix-targeted `wineserver -k`. Legacy stale reaping invokes
`slots.cleanup` on abandoned pools. HOST's serial timeout still uses `pkill -f hostdiff.exe`.
The locked HG2D frame wrapper retains its existing prefix, display and `wineserver -k` cleanup.
These cleanup calls belong to the legacy paths. Private G3D and corpus workers use the leased lifecycle above.
Legacy self-tests are `python3 tools/slots.py --self-test` and `python3 tools/break_pool.py --self-test`.
`--factor` scales only the verifier's own limit; two harnesses also stop themselves, and in parallel slots they run slower,
so raise their limits for a `-j` run: `CONTROLS_TIMEOUT=SECONDS` (`controlsdiff-run`, default 3600) and `HG2D_TIMEOUT=SECONDS`
(`hg2ddiff-run`, default 7200) in the environment.
**Load limits** (12-core host). The 1.4 run (`-j 3`, `BREAK_JOBS=2`, load average about 11) failed these lines by load alone:
nothing differed before the limit. The first four are SOLO in `cmake_verify.py`, since their verdict depends on timing; the
others are only slow, and their line timeout comes from the documented time, so keep that time measured alone.

| Line | Under load ~11 | Alone (load ~1) |
|---|---|---|
| `acontaindiff-run` | its own `timeout 1800` | PASS, 1587 s |
| `hostdiff-run N=20000` | its own `timeout 600` at 606 s | 0 differ, 602 s with niced builds beside it (549 s in 1.3's run): close to its own 600 s limit, keep the machine quiet |
| `host-breaks` | `fs-same`, proven equivalent, "caught" by a 120 s hang | PASS alone, 8431 s (`BREAK_JOBS=2`, `-j 1`) |
| `panels-breaks` | `e_be10:5111:lt29`, a known miss, "caught" by a hang | the runner is strict since Story 1.10b2 (a hang or timeout is a miss); its rerun is in that spec's notes |
| `main-breaks SUITE=situations` | 2 h line limit (documented ~40 min) | PASS, 9973 s; its documented time needs ~2.8 h |
| `controlsdiff-run` | 2 h line limit at 19,000 of 20,000 | PASS alone, 5869 s (~98 min; give it 2.5 h); Story 1.9h2a (seven directed vectors first, scenario totals unchanged): 5,569 and 5,579 s on the two frozen trees (about 93 min) |
| `controlsdiff-run` (1.9h2b1) | N=20000, `CONTROLS_TIMEOUT=9000` | PASS on both trees in `~/openfs98-verify/p19h2b/run.UUJKho`, about 92 and 91 min. Zero differences with equal scenario totals and coverage. All eight directed vectors pass, including 24 `pilot-demo-context` variants and all 96 `chain-edx` variants. Clean EDX mode reports eight pin observations and `0 moved` |
| `demodiff-run` (1.9h2b1) | N=20000 | PASS on both trees in `run.UUJKho`, about 23 min each. Zero differences with equal scenario totals and coverage. Both directed baselines pass with zero differences (148 pair variants and 122 event calls) |
| 1.9h2b1 mutation queue | CONTROLS at N=2000 plus directed witnesses | PASS in `run.UUJKho`. On each retail tree, CONTROLS caught 84 of 87 rows with three equivalents, and DEMO caught all three directed mutations. The candidate ABI-off probe caught all nine. The separate fix round caught seven more runtime mutations and rejected five linked-edge mutations |
| `controls-breaks` | 1 h line limit | PASS alone, 2874 s (~48 min, just under 1 h: give it 1.5 h); Story 1.9h2a (86 rows): about 90 min per tree; 82 caught, 4 equivalent in run.e4qjSZ, 83 and 3 since `xcall-edx-back` became a caught row |
| `hg2ddiff-run` | 2 h line limit at 38 of 59 suites (also in 1.3's run) | all 59 suites, 0 differ, 19854 s alone (~5.5 h): its limit needs `HG2D_TIMEOUT` over 20000 and a line timeout of 8 h |
| HG2D 1.9f1 | six focused suites and 59 full suites per side at N=20000 | Both full runs reported 0 differ with equal per-suite totals and 19 equal, non-zero paired counters. Breaks caught 173/174 on baseline and 173/173 on candidate. Baseline's `haze early eax upper` is equivalent because CHAIN reloads eax and init discards it. All four flight runs matched 74/74. The `reg_contracts` rerun (`~/openfs98-verify/p19f1/regs2-*.log`) findings agree except for `+0xb0 BREAKS eax`, the deleted echo that PANELS discards. The PANELS model harness gave 20000 scenarios, 0 differ, and so did the original harness at `2167fa4`. `+0x60` and `+0xa4`, which the flights never call, are covered by the directed hg2ddiff checks (user decision, 2026-11-29). STKITTS rerun with sound disabled matched on both trees in both modes. The post-1.9e keep lint reports 0 `thunk-in`. |
| HG2D 1.9f2 | seven focused suites and 59 full suites per tree at N=20000 | Focused targets total 32,900,000 operations across points (3,860,000), commit (1,920,000), lines (4,820,000), vertices (7,700,000), projected (4,820,000), scene (6,880,000) and selection (2,900,000). Audit covers 213 historical mutations per tree and three candidate mutations for the scale helper and the vertex divisor read. G3D's directed lane has seven vectors with four expected repairs. Both trees: 0 differ, equal totals and 17 equal, non-zero device counters; all mutations caught; flights 74/74; Direct3D (with `HG2D_FRAMES_MODE=640x480x16`) 28/28 identical. Evidence `~/openfs98-verify/p19f2/run.XKQDsL`, `run2.p4Dcfc`. |
| HG2D 1.9f3 | 26 focused suites and 59 full suites per tree at N=20000 | The anchor audit verifies 775 historical names per tree plus seven candidate mutations. The harness reports 19 directed software vectors separately. The focused reference summaries total 231,411,250 operations per tree and include 4,200,000 drawing operations with 140,000 matching faults. The Wine queue checks equal per-suite operation and fault totals, every named mutation, 74 software flights per matrix, and 28 Direct3D runs at `640x480x16`. Both trees: 0 differ with equal totals and faults; breaks caught 775/775 (baseline) and 782/782 (candidate); flights 74/74 per matrix (GINZA, EFIS2 and JERUSA needed one-sided no-sound retries, frames identical); Direct3D 28/28 identical; register findings identical; ABI-off probe passes all 17 typed entries. Evidence `~/openfs98-verify/p19f3/run.nWi2T3`. |

```sh
tools/ofs utildiff-run        # UTIL service by service   -> 6452880 comparisons, 0 mismatches
tools/reg_contracts.sh   # every module alone: what each slot leaves in the registers
tools/ofs utildiff-portable   # the same with x87 compiled out (the ARM path)
tools/ofs numericdiff-run     # all NUMERIC formats/ranges -> formatter 505440 comparisons and parser 40338, 0 mismatches
tools/ofs chaindiff-run       # whole-module CHAIN        -> 20000 scenarios, 0 differ
tools/ofs atcdiff-run         # whole-module ATC          -> 20000 scenarios, 0 differ
tools/ofs weathermdiff-run    # whole-module WEATHERM     -> 20000 scenarios, 0 differ
tools/ofs acontaindiff-run    # whole-module ACONTAIN     -> 20000 scenarios, 0 differ (~25 min)
tools/ofs sounddiff-run       # whole-module SOUND        -> 20000 scenarios, 0 differ (~40 min)
tools/ofs dynamicdiff-run     # whole-module DYNAMIC      -> 20000 scenarios, 0 differ (~15 min); ends with `divrepair: DYNAMIC retail: 26879 repairs` at 12 VAs, ours 0, outside/unrepaired/guard 0 (Story 1.10b1). `DYN_DIRECTED=1 tools/ofs dynamicdiff-run`-style run of the ten pinned scenarios: `19374 scenarios, 0 differ`, every `directed scenario` line equal to its pinned crc (re-pinned in Story 1.9e: the retail repair VAs and counts are the 1.10b1 ones, the crcs and arena use moved with list 3's fill). Story 1.9e adds, after the random scenarios, two witnesses of DYN-5 (`witness K: 15 slices ... ours matches retail`; `witness K+1: 16 slices ... differs as documented, nothing else`, which is required by default; `DYN_EXPECT_SAME=1 tools/ofs dynamicdiff-run` is the baseline mode for the unconverted module, where it must match) and the frame counters, compared retail against ours and non-zero at N=20000: `frames ending by time, no object array: entered with 0 934, with a pointer 199785; registering 21502; clamps 2736 (ours 934/199785/21502/2736)`, `list-3 adds asserted at K=15: 43010, off 0`
tools/ofs fegriddiff-run      # FE grid conversions        -> 7742499 comparisons, 0 mismatches
tools/ofs fediff-run          # FE engine + C file services -> 20000 scenarios, 0 differ; operations 1819 1819 then 1818 x9, files opened 479919, records returned 666706, dynamic oversized probes 1818, texture loads 9090, FACIL section reads 3636; since Story 1.9h1 it ends with the directed-vector table for `+0x18`/`+0x40`/`+0x84`/`+0x88` (17 rows: hits retail/ours, failures retail/ours, calls differing): every row hit on both sides, 0 failures, 0 differing
tools/ofs landmediff-run      # whole-module LANDME       -> 20000 scenarios, 0 differ
tools/ofs facildiff-run       # whole-module FACIL        -> 0 differences; 20000 query, 10000 dialog scenarios, 0 differ (~27 min)
tools/ofs facildiff-fe-run    # OpenFS98 FE+FACIL together -> 2000 query, 2000 dialog scenarios, 0 differ (~5 min)
tools/ofs fesldiff-run N=20000 # FE +0x78, the Scenery Library -> 20000 scenarios, 0 differ (~6 min)
tools/ofs boosterdiff-run     # whole-module BOOSTER, its thread drained -> 20000 scenarios, 0 differ (~75 min); then `directed: 9 vectors run of 9, 0 differ` and `divrepair: BOOSTER retail: 37 repairs 2065258d:21 20652549:16`, ours 0 (Story 1.10b1)
tools/ofs demodiff-run        # whole-module DEMO, videos and instant replay -> 20000 scenarios, 0 differ (~25 min)
tools/ofs advdrvdiff-run      # whole-module ADVDRV, adventures and lessons -> 20000 scenarios, 0 differ (~40 min); then `directed: ... 38 vectors, 0 differ, 0 faults unwound` and `divrepair: ADVDRV retail: 122759 repairs 20613029:39284 20613069:83475`, ours 0 (Story 1.10b1)
tools/ofs windowdiff-run      # whole-module WINDOW, windows and the eye -> 20000 scenarios, 0 differ (~2 min)
tools/ofs window-breaks       # WINDOW broken on purpose -> 109 breaks, 106 caught, 3 proven equivalent (~25 min)
tools/ofs maindiff-run SUITE=records  # MAIN slice 1, situation records -> 20000 scenarios, 0 differ (~15 min)
tools/ofs main-breaks SUITE=records   # its breaks -> 40, 38 caught, 2 proven equivalent (~35 min)
tools/ofs maindiff-run SUITE=situations  # MAIN slice 2, the reader and writer -> 20000 scenarios, 0 differ (~20 min)
tools/ofs main-breaks SUITE=situations   # its breaks -> 69, 63 caught, 6 proven equivalent (~40 min)
tools/ofs maindiff-run SUITE=nav          # MAIN slice 3, range and bearing (+0x70) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=nav           # its breaks -> 14, 13 caught, 1 proven equivalent (~6 min)
tools/ofs maindiff-run SUITE=navio        # MAIN slice 4, the nav read-outs (+0x78,+0x80) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=navio         # its breaks -> 12, all caught (~5 min)
tools/ofs maindiff-run SUITE=navdesc      # MAIN slice 5, the station descriptor (+0x7c) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=navdesc       # its breaks -> 12, all caught (~5 min)
tools/ofs maindiff-run SUITE=season       # MAIN slice 6, the season/zone/clock (+0x74) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=season        # its breaks -> 24, 23 caught, 1 proven equivalent (~10 min)
tools/ofs maindiff-run SUITE=clock        # MAIN slice 7, the clock as digits (+0xa4) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=clock         # its breaks -> 6, all caught (~3 min)
tools/ofs maindiff-run SUITE=view         # MAIN slice 8, the view cycler (+0xc8) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=view          # its breaks -> 10, all caught (~5 min)
tools/ofs maindiff-run SUITE=menu         # MAIN slice 9, analysis menu greying/enabling (+0x30,+0x34) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=menu          # its breaks -> 6, 5 caught; slot crashes (~2 min)
tools/ofs maindiff-run SUITE=obj          # MAIN slice 10, an object slot release (+0x8c) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=obj           # its breaks -> 6, all caught (~3 min)
tools/ofs maindiff-run SUITE=clamp        # MAIN slice 11, the latitude clamp (+0x1c) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=clamp         # its breaks -> 6, 5 caught, 1 proven equivalent (~3 min)
tools/ofs maindiff-run SUITE=sun          # MAIN slice 12, the sun direction (+0xa0) -> 20000 scenarios, 0 differ (~5 min)
tools/ofs main-breaks SUITE=sun           # its breaks -> 14, 12 caught, 2 proven equivalent (~6 min)
tools/ofs maindiff-run SUITE=objalloc     # MAIN slice 13, allocate an object slot (+0x84) -> 20000 scenarios, 0 differ (~5 min)
tools/ofs main-breaks SUITE=objalloc      # its breaks -> 15, 14 caught, 1 proven equivalent (~6 min)
tools/ofs maindiff-run SUITE=eye          # MAIN slice 14, the eye's reticle (+0xc0) -> 20000 scenarios, 0 differ (~4 min)
tools/ofs main-breaks SUITE=eye           # its breaks -> 13, 12 caught, 1 proven equivalent (~5 min)
tools/ofs maindiff-run SUITE=band         # MAIN slice 15, the altitude band (+0x9c) -> 20000 scenarios, 0 differ (~4 min)
tools/ofs main-breaks SUITE=band          # its breaks -> 33, all caught (~12 min)
tools/ofs maindiff-run SUITE=objstep      # MAIN slice 16, the smoke trails (+0x88) -> 20000 scenarios, 0 differ (~4 min)
tools/ofs main-breaks SUITE=objstep       # its breaks -> 34, 32 caught, 2 proven equivalent (~12 min)
tools/ofs maindiff-run SUITE=quicksave    # MAIN slice 17, the quick save (+0xb0) -> 20000 scenarios, 0 differ (~20 min)
tools/ofs main-breaks SUITE=quicksave     # its breaks -> 7, 6 caught, 1 proven equivalent (~15 min)
tools/ofs maindiff-run SUITE=prefs        # MAIN slice 18, the preferences (+0xb4,+0xb8,+0xbc) -> 20000 scenarios, 0 differ (~5 min)
tools/ofs main-breaks SUITE=prefs         # its breaks -> 28, 26 caught, 2 proven equivalent (~25 min)
tools/ofs maindiff-run SUITE=clouds       # MAIN slice 19, the cloud layers' draw (+0x98) -> 20000 scenarios, 0 differ (~4 min)
tools/ofs main-breaks SUITE=clouds        # its breaks -> 53, 51 caught, 2 proven equivalent (~50 min)
tools/ofs maindiff-run SUITE=cloudtex     # MAIN slice 20, the cloud layers' textures (+0x94) -> 20000 scenarios, 0 differ (~5 min)
tools/ofs main-breaks SUITE=cloudtex      # its breaks -> 34, 33 caught, 1 proven equivalent (~30 min)
tools/ofs maindiff-run SUITE=spot         # MAIN slice 21, the spot plane's eye (+0xa8), over retail UTIL -> 20000 scenarios, 0 differ (~4 min)
tools/ofs main-breaks SUITE=spot          # its breaks -> 50, 47 caught, 3 proven equivalent (~45 min)
tools/ofs maindiff-run SUITE=frame        # MAIN slice 22, init/deinit and the frame callbacks (+0x04,+0x08), over retail UTIL -> 20000 scenarios, 0 differ (~5 min)
tools/ofs main-breaks SUITE=frame         # its breaks -> 60, 58 caught, 2 proven equivalent (~90 min)
tools/ofs maindiff-run SUITE=tick         # MAIN slice 23, the timer tick (+0x24) -> 20000 scenarios, 0 differ (~1 min)
tools/ofs main-breaks SUITE=tick          # its breaks -> 11, all caught (~10 min)
tools/ofs maindiff-run SUITE=step         # MAIN slice 24, the frame (+0x18) -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=step          # its breaks -> 40, 39 caught, 1 proven equivalent (~40 min)
tools/ofs maindiff-run SUITE=commands     # MAIN slice 25, the menu command dispatcher (+0x20) -> 20000 scenarios, 0 differ (~4 min)
tools/ofs main-breaks SUITE=commands      # its breaks -> 73, 64 caught; 9 crash: case-1105 -1181 -1303 -1304 -1305 -130a -1405 -140a -2000d (~50 min)
tools/ofs maindiff-run SUITE=dialogs      # MAIN slice 26, the first dialogs, over retail UTIL and NUMERIC -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=dialogs       # its breaks -> 40, 37 caught, 2 proven equivalent; 1607-child crashes (~25 min)
tools/ofs maindiff-run SUITE=flights      # MAIN slice 27, +0x50, +0xac, +0xc4 and command 0x1106 -> 20000 scenarios, 0 differ (~5 min)
tools/ofs main-breaks SUITE=flights       # its breaks -> 99, 95 caught, 2 proven equivalent; open-id, open-answer crash (~80 min)
tools/ofs maindiff-run SUITE=natives      # MAIN slice 28, the routines its G3D programs call -> 20000 scenarios, 0 differ (~4 min)
tools/ofs main-breaks SUITE=natives       # its breaks -> 98, 94 caught, 4 proven equivalent (~65 min)
tools/ofs maindiff-run SUITE=start        # MAIN slice 29, the menu state and the clock -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=start         # its breaks -> 93, all caught (~65 min)
tools/ofs maindiff-run SUITE=radios       # MAIN slice 30, CHAIN lists 3 and 5 -> 20000 scenarios, 0 differ (~4 min)
tools/ofs main-breaks SUITE=radios        # its breaks -> 120, 114 caught, 6 proven equivalent (~75 min)
tools/ofs maindiff-run SUITE=weather      # MAIN slice 31, the weather's layers at start -> 20000 scenarios, 0 differ (~4 min)
tools/ofs main-breaks SUITE=weather       # its breaks -> 50, all caught (~30 min)
tools/ofs maindiff-run SUITE=kneeboard    # MAIN slice 32, the kneeboard -> 20000 scenarios, 0 differ (~3 min)
tools/ofs main-breaks SUITE=kneeboard     # its breaks -> 61, all caught (~45 min)
tools/ofs maindiff-run SUITE=session      # MAIN slice 33, +0x28 and +0x2c -> 20000 scenarios, 0 differ (~15 min)
tools/ofs main-breaks SUITE=session       # its breaks -> 53, all caught (~65 min)
tools/ofs maindiff-run SUITE=aircraft # MAIN slice 34, Select Aircraft and the kneeboard pages -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=aircraft # its breaks -> 39, 37 caught, 2 proven equivalent
tools/ofs maindiff-run SUITE=clockdlg # MAIN slice 35, Time and Season -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=clockdlg # its breaks -> 85, 84 caught, 1 proven equivalent
tools/ofs maindiff-run SUITE=engines  # MAIN slice 36, the aircraft's engines -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=engines  # its breaks -> 78, 66 caught, 12 proven equivalent
tools/ofs maindiff-run SUITE=limits   # MAIN slice 37, the aircraft's limits -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=limits   # its breaks -> 63, 55 caught, 8 proven equivalent
tools/ofs maindiff-run SUITE=areas    # MAIN slice 38, the weather areas -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=areas    # its breaks -> 67, 62 caught, 5 proven equivalent
tools/ofs maindiff-run SUITE=prefdlg  # MAIN slice 39, General Preferences -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=prefdlg  # its breaks -> 69, 68 caught, 1 proven equivalent
tools/ofs maindiff-run SUITE=viewdlg  # MAIN slice 40, View Options -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=viewdlg  # its breaks -> 69, 65 caught, 3 proven equivalent; p-fn crashes
tools/ofs maindiff-run SUITE=logbook  # MAIN slice 41, the logbook and +0x90 -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=logbook  # its breaks -> 111, 105 caught, 6 proven equivalent
tools/ofs maindiff-run SUITE=wxdlg    # MAIN slice 42, the weather dialogs -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=wxdlg    # its breaks -> 99, 94 caught, 5 proven equivalent
tools/ofs maindiff-run SUITE=radiodlg # MAIN slice 43, the radios dialog -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=radiodlg # its breaks -> 118, all caught
tools/ofs maindiff-run SUITE=create   # MAIN slice 44, Create a Flight -> 20000 scenarios, 0 differ
tools/ofs main-breaks SUITE=create   # its breaks -> 98, 97 caught, 1 proven equivalent
tools/ofs main-smoke                      # boots the game on our MAIN.DLL, then restores the previous DLL byte for byte
tools/ofs flights-play                    # Flights' dialogs used in the game (loads, settings, default, delete, quit), retail twice and ours twice, saves and files compared -> PASS (~10 min)
tools/ofs optionseventsdiff-run   # Options.DLL, all 15 dialogs and 13 tab pages -> 20000 scenarios, 9860000 comparisons, 0 differ (~1 h)
tools/ofs options-breaks N=400    # its breaks -> 859, all caught, 17 proven equivalent (~8 h)
tools/ofs options                 # the native Options.DLL (bin/options-diff/OPTIONS_ours.dll); main-dialogs compares it in the game
tools/ofs simsuidiff-run N=2000    # SIMSUI.DLL, every routine -> 444 operations, 0 differ (~10 min)
tools/ofs simsui-breaks N=400      # its breaks, per class (tools/simsui_breaks.py; run from a frozen copy) -> 708, 698 caught; of the 10 missed, 8 are caught at N=2000, init-far and char-digit-end are reached but not caught (re-run 2026-11-19; docs/modules/simsui.md)
tools/ofs sim1rdiff-run             # SIM1 decompiled routines against retail over in-flight snapshots -> 186 operations, 372000 comparisons, 0 differ (~10 min)
tools/ofs sim1r-breaks               # their breaks -> 881 of 882 caught (gpass-steer missed: a coverage gap, see its docstring); proven equivalents listed in its docstring (tools/sim1r_breaks.py; run from a frozen copy)
tools/ofs sim1native-flights        # the native SIM1.sim (tools/ofs sim1, installed) against retail on the 74 scripted flights -> 74 match (~15 min)
tools/ofs simsui                   # the native SIMSUI.DLL (bin/simsui-native/SIMSUI_ours.dll), installed beside FLTSIM98.EXE
tools/ofs main-dialogs                    # 47 menu commands and dialog steps in the real game (with Options' dialogs and tab pages), retail against ours -> same controls, 39-41 of 47 pictures identical (timing-driven pictures move; 1.9g, 2026-12-03), PASS (~30 min); flaky: in 4 runs on 2026-11-23/24 two cancel passes listed Display options' (0x1409) pages in another z-order, and a run crossing sunrise differs on Time of day's combo (deferred-work.md), so rerun a FAIL before investigating
# Story 1.9g's differential checkpoints are complete, including all 44 MAIN suites on each tree at N=20000.
# The natives suite adds 15 dispatch + 15 control calls, two EDI destinations and nine Linkage probes per side.
# The revised G3D +0x44 lane has nine calls per side, with five expected retail repairs and zero OpenFS98 repairs.
# At N=2000 the MAIN manifests cover 98 natives, 120 radios, 53 clouds and 50 spot mutations.
# The G3D breaks run scale-shift on both trees and scale-min-repair on the candidate.
# Story 1.9g2a adds two +0x40 flag/register/stack vectors per DLL. The baseline's old flags are logged as an observation.
# +0x44 retains nine vectors per DLL (retail 5 repairs, ours 0) and checks the seeded preserved registers.
# The natives dispatch lane compares both G3Ds with each MAIN (15 targets, 4 separate-destination colour cases, 2 stock models per MAIN).
# The ABI-off PE32 probe covers 1 getter, 9 scale vectors, 15 targets, 4 colour cells, 2 stock models and 53 installer bindings.
# The focused break manifests have 58 baseline cases and 63 candidate cases. Five new cases cover the getter, scale outputs and retail dispatch.
# The queue also tests the ABI-off destination mutation. Both break runners require exit 1 and a positive completed difference count for a catch.
# Evidence and the 1.9g2a queue are under ~/openfs98-verify/p19g2a. Full run 2026-12-04 (run.kHVs3y): g3ddiff and MAIN natives N=20000 0 differ; G3D breaks baseline 49/58 caught, candidate 55/64 (same 6 misses, same 3 equivalents).
# Story 1.9g2b adds 15 directed facet vectors. The queue compares terminal ECX, merged counts, decrements and branches on both trees.
# At N=20000, the g3ddiff gate is 20000 scenarios, 0 differ plus "G3D facet directed: 15 vectors, 0 differ".
# At N=20000, the HG2D polygons gate is 1576250 operations, 0 faults, 0 differ, with a separate software matrix-edge ECX witness.
# The HG2D device_projected gate is 4820000 operations, 0 differ and 12 nonzero paired projected counters.
# The new counters cover far fog maximum, negative shifted distance and threshold equality.
# At N=2000, the focused G3D break gate compares 16 common cases by name and requires all four new facet cases to be caught.
# Full run 2026-12-04 (run.LMLhcV): all gates pass; G3D breaks baseline 15/16, candidate 19/20 (the miss is plane-facet-skip's historical crash on both).
# Story 1.9g2c adds 19 directed masked-row vectors. The candidate must have 0 differ.
# The baseline reports device-lookup, device-lookup-zero and carry-ninth-lookup at screen X 0x140 (offset 0x32).
# At N=20000, HG2D drawing must match 4200000 operations and 140000 faults, and device_points must match 3860000 operations, both with 0 differ.
# At N=2000 the break gate compares the 20 inherited cases and requires all three new row witnesses to finish with a mismatch.
# The mixed PE32 probe covers typed point slots and composes real G3D/HG2D pairs. Device lookups land at 0x41 (baseline 0x32) and at 0x1e for index zero.
# Full run 2026-12-05 (run.uUIJuu): all gates pass; G3D breaks baseline 19/20, candidate 22/23 (the miss is plane-facet-skip's historical crash on both).
# Queue and evidence: ~/openfs98-verify/p19g2c. P19G2C_PREPARE_ONLY=1 runs the non-Wine acceptance checks and builds the probe.
# Story 1.9g2d adds 32 directed shaded programs, including the bounded 0x2a count cases.
# Its landed 1.9g2c baseline and candidate both run the 19 row vectors strictly.
# At N=2000 the focused break gate compares 25 common cases and checks five new shaded witnesses.
# Full run 2026-12-06 (run.GqP1up): all gates pass; G3D breaks baseline 24/25, candidate 29/30 (the miss is plane-facet-skip's historical crash on both).
# Its queue is ~/openfs98-verify/p19g2d/queue.sh. P19G2D_PREPARE_ONLY=1 runs the non-Wine gates.
# At N=20000 the added HG2D gates are gouraud 1,821,250 operations (0 faults),
# device_vertices 7,700,000, device_commit 1,920,000 and device_scene 6,880,000, all 0 differ.
# The queue records shaded vertex and close totals separately for each tree under 1.9g's layout decision.
# Story 1.9g2e adds 53 directed textured programs and preserves the 15 facet, 19 row and 32 shaded vectors.
# The bounded programs stop after the first loop branch reaches its destination. Two 0x8000 count programs check the wrapped PC.
# The fixed 0x60 fast triangle runs on both rebuilt trees.
# The full queue records the two textured submission totals and runs 42 baseline and 56 candidate mutations at N=2000, with 14 new named witnesses.
# The inherited textured-cross-v break removes the V product's doubling and must be caught on both trees.
# The new textured-cross-v2 break drops the V fraction and is checked independently.
# Added N=20000 HG2D gates: textured 1,336,250, affine 3,120,000 and optimized 4,120,000 operations, each with 0 faults or differences.
# The mixed PE32 probe checks software, device and restored software state, typed entry cleanup, fallback register rotation and the fallback and optimized stack-relative writes.
# Full run 2026-12-06 (run.IrbG8h): all gates pass; G3D breaks baseline 41/42, candidate 55/56 (the miss is plane-facet-skip's historical crash on both).
# The queue is ~/openfs98-verify/p19g2e/queue.sh. P19G2E_PREPARE_ONLY=1 runs identity, lints and build checks without Wine.
# Story 1.9g2f adds 52 directed shaded-textured vectors and preserves the 15 facet, 19 row, 32 shaded and 53 textured vectors.
# It checks ESP from the first next-vertex entry to the observed loop edge, four typed software/device bindings, and the exact baseline-only header-carry PC difference.
# The queue records shaded-textured totals per tree (g2e reference: 29,255 closes and 101,733 vertices).
# Added N=20000 HG2D gates: perspective 1,321,250 and perspective_fill 3,900,000 operations, each with 0 faults or differences.
# perspective_fill also pins shaded-fallback-rotation-and-scratch (+0x44 × 3, +0x54 × 1) and affine-to-shaded-row-16 (+0x48 × 2, +0x4c × 1, +0x50 × 8, +0x54 × 4).
# The frozen break manifest has 81 baseline and 83 candidate G3D cases. The two candidate-only mutations restore the old PC truncation independently for each opcode.
# The inherited st-face-skip mutation uses a five-byte stride at every count. The st-face-count-two witness executes a BGL end opcode at the wrong PC.
# The st-intersection-ebp and st-intersection-edi verdicts require their named register to differ at ST_INTERSECTION on st-fractional-crossings.
# Full run 2026-12-07 (run.8MxobA): all gates pass; G3D breaks baseline 80/81, candidate 82/83 (the miss is plane-facet-skip's historical crash on both).
# The queue is ~/openfs98-verify/p19g2f/queue.sh. P19G2F_PREPARE_ONLY=1 builds and checks identity, hashes and lints without Wine.
# Story 1.9g2g adds 44 flat vectors and one new count case to the 15 inherited facet vectors, with 19 row, 32 shaded, 53 textured and 52 shaded-textured vectors.
# The frozen manifest requires 89 of 90 catches per tree at N=2000, with plane-facet-skip as the sole historical crash. The landed g2f PC and marker are strict on both trees.
# The N=20000 HG2D gates add polygons 1,576,250, fills 7,720,000, matrix_vertices 1,256,250, matrix_fills 4,600,000 and device_projected 4,820,000 operations to the inherited suites.
# Full run 2026-12-08 (run.yMGB6e): all gates pass; G3D breaks 89/90 on both trees (the miss is plane-facet-skip's historical crash).
# The queue is ~/openfs98-verify/p19g2g/queue.sh. P19G2G_PREPARE_ONLY=1 builds the observed trees and PE32 probe variants and checks identity, hashes, lints and mutation anchors without Wine.
# Story 1.9g2h adds the 51-case surface lane (`G3D surface directed: 51 cases, D differ, F faults`) to the inherited lanes. Its verdicts pin case/variant/side rows, checkpoint fields and missing or extra events.
# The frozen manifest has 118 entries (28 added) and requires 117 catches per tree at N=2000, with plane-facet-skip as the sole historical crash.
# Full run 2026-12-09 (run.DOnqqN): all gates pass; G3D breaks 117/118 on both trees (the miss is plane-facet-skip's historical crash).
# The queue is ~/openfs98-verify/p19g2h/queue.sh. P19G2H_PREPARE_ONLY=1 builds the observed trees and PE32 probe variants and checks identity, hashes, lints and mutation anchors without Wine.
# Story 1.9g2i adds the 19-case line lane (128 case/variant/side rows for lines, points, value text and rows) to 44 flat, 16 facet, 19 row, 32 shaded, 53 textured, 52 shaded-textured and 51 surface vectors.
# Both N=200 smoke footers match prior-g3d-coverage-200.txt exactly. At N=20000 under setarch -R the paired footers match exactly, with 0 differ and 0 directed faults. The candidate footer is the reference for later slices (p19g2i/g3d-coverage-20000-norandom.txt).
# All 18 HG2D suites pass per tree at N=20000, including device_lines (4,820,000 operations and 189,998 CD divide repairs) and device_text (2,580,000 operations).
# The frozen N=2000 manifest has 129 entries (118 inherited and 11 added). Both trees caught 128, with plane-facet-skip's historical crash the sole miss. The eight separate broad controls were caught on both trees.
# Full run 2026-12-11 (~/openfs98-verify/p19g2i/run.jmyO6I/comparison.log): all gates pass. The queue is ~/openfs98-verify/p19g2i/queue.sh and its preflight flag is P19G2I_PREPARE_ONLY=1.
# Story 1.9g2j adds 12 directed transform cases for decoding, normalization, rotation, outcodes, point writers and lights. g3ddiff runs the lane only when the observed DLL exposes _g3dtoc. The transform: focus mode requires that symbol.
# Both N=200 smoke runs under setarch -R match prior-g3d-coverage-200.txt exactly. Both N=20000 runs under setarch -R have equal footers, 0 differ and 0 directed faults. The later-slice footer is p19g2j/g3d-coverage-20000-norandom.txt.
# All 18 HG2D suites and WINDOW pass per tree at N=20000. The separate HG2D colours suite passes 263,680 exhaustive/boundary operations per tree.
# The frozen N=2000 manifest has 141 cases per tree, 140 caught. The sole miss on both trees is the historical plane-facet-skip crash. The separate broad transform run has 4 breaks, 3 caught, 1 proven equivalent (norm-clamp-edge). All 8 inherited broad line controls are caught.
# g3d_breaks.py registers --line-matrix with the selection check, fixing the rejection of the inherited line matrix introduced by g2i together with cleanup 5b. tools/break_selection_snapshot.json gains 11 G3D ids. ground-count-word requires writer-edge observations and is only in the observed selection.
# Full run 2026-12-12 (~/openfs98-verify/p19g2j/run.8KPTVu/comparison.log): all gates pass. The queue is ~/openfs98-verify/p19g2j/queue.sh and its preflight flag is P19G2J_PREPARE_ONLY=1.
tools/ofs hostdiff-run N=20000            # HOST (id 1, FLTSIM98.EXE) slices 1-28, all 194 services, real files in bin/difftest/hostfs -> 0 differ (~11 min)
tools/ofs host-breaks                     # HOST broken on purpose -> 505 breaks (498 ran until the 2026-11-24 anchor repair), 467 caught, 15 proven equivalent, 21 crash, 2 rare display paths missed at N=2000 (caught at N=3000) (~5 h)
python3 tools/check_raw_dumps.py  # no raw retail dump in git beyond tools/raw_dumps_allowed.txt (may only shrink, bar an entry newly detected by a stricter rule, with its reason on its line; Story 1.4; the shrink rule is enforced against `git show HEAD:` of the allowlist, pending edits only, skipped with a note when HEAD has none; (c) also follows the `tools/*.sh` wrappers' own `python3 tools/x.py` lines; `--self-test` covers the ratchet and the wrappers) -> raw dumps: 2 allowed dump files, 48 scripts reading orig/ (1 gen, 17 resource, 30 oracle), none new, exit 0
python3 -B tools/check_retail_bugs.py  # docs/retail-bugs.md against the RETAIL BUG markers in src/, both ways; every entry that still applies is marked and the allowlist file is an error (Story 1.5 slices 1-10 marked MAIN, Flights, Options, Gauges, SIM1, the runtime, HOST, UTIL, CHAIN, NUMERIC, FACIL, FE, WINDOW, WINMSG, MPCHAT, REALITY, ANALYSIS, DEMO, ADVDRV, DYNAMIC, CONTROLS, SOUND, ATC, ACONTAIN, BOOSTER, WEATHERM, SLEW, PANELS, G3D, HG2D, MULTIP, Views, Help, Alerts, World and MP_DIALOG); `--self-test` covers its failure cases (git listing failure exits 2, spaced `# define` and `;` in `.S`, line splices, an empty register, malformed duplicates) -> retail bugs: 335 entries, 327 marked, 8 no longer apply
python3 -B tools/check_modules_ofs.py  # tools/modules.sh's eight query forms against tools/modules_golden.txt (`--update` rewrites it), the candidate queries on a fixture modules.txt, install.cmake's own parse of modules.txt, and tools/ofs run against a fake build dir with a `cmake` shim (argv, VAR=value exports, target order, error pass-through, missing build dir); `--self-test` breaks copies of each; no wine -> modules/ofs: 114 golden answers, ok
python3 -B tools/check_codegen_overrides.py  # the `#@` rows in cmake/toolchains/win32-retail.cmake: every listed gcc recipe (cmake/steps/*.cmake, targets.cmake, SIMSUI's loop, tools/simsui_breaks.py) carries its -fno-ipa-icf, -fno-tree-loop-distribute-patterns, -fno-tree-vectorize or -fno-math-errno, and every listed flag is used somewhere; also runs on every cmake --build with the arena lint (ofs_revert bypasses both); `--inventory` lists every recipe, `--self-test` -> codegen overrides: 22 rows, 279 compile commands, ok
python3 -B tools/check_retail_bugs.py --self-test  # the checker's own failure cases (spaced directives, `;`, splices, empty register, malformed and prose markers, git listing failure) -> check_retail_bugs: self-test passed
python3 -B tools/check_codegen_overrides.py --self-test  # one of three duplicate sites changed, a disconnected loop, a commented-out override, a later opposing -fX -> check_codegen_overrides: self-test passed
python3 -B tools/check_modules_ofs.py --self-test && python3 -B tools/check_modules_ofs.py  # broken copies of modules.sh, modules.txt, install.cmake and ofs (combined arguments included), then the check -> modules/ofs: 114 golden answers, ok
python3 -B tools/norm_pe.py --self-test  # synthetic PEs, pinned digests for both modes, the multi-file CLI path -> self-test PASS
tools/ofs data-images  # every converted data image against retail, and the .rdata ranges, then the self-test of its own failure paths (needs orig/; UPDATE=1 rewrites tools/data_images.txt) -> data-images: 161 .data images identical (1587303 bytes, 9105 relocated), 106 .rdata ranges identical (18159 bytes), 1 switch tables, 1 tail windows (49005 bytes), 130 pointer lists (5931 entries), 1 raw pointer lists (295 rows), 1 bound images (2129 rows: 130 DATA, 486 CODE, 1234 IMPORT, 279 NONE), 149 folded constants, 12 HG2D tail arrays, self-test passed (296 cases)
tools/ofs gauges-tables-check  # tools/gen_gauges.py --check: the committed gauge tables (layout.h, rebind.inc, gauges_manifest.json, host-compiled data.inc and rdata.inc) against retail's full analysis, writes nothing (needs orig/, objdump, cc) -> gauges-tables-check: 120 gauges: layout.h, rebind.inc, manifest line and the host-compiled data.inc and rdata.inc match retail, exit 0
tools/ofs mdl-images-check  # tools/gen_mdl_images.py --check: the committed MDL images (layout.h, host-compiled data.inc, mdl_manifest.json) against retail, writes nothing (needs orig/, objdump, cc) -> mdl-images-check: 11 models: layout.h, data.inc (host-compiled) and src/mdl/mdl_manifest.json match retail, exit 0
tools/ofs simsui-tables-check  # tools/gen_simsui_tables.py as an oracle: regenerates simsui_tables.inc in memory, writes nothing, exits 1 if the committed file differs (needs orig/SIMSUI.DLL, the CD's cd/mfc42.dll, i686-w64-mingw32-nm with the mingw import libraries; ~3 min) -> simsui-tables-check: src/simsui/simsui_tables.inc matches: 295 imports, 830 routines, 31 vtables
tools/ofs sim1-reference        # setup check (tools/gen_sim1_data.py): verifies the CD's SIM1.sim sha256, copies it to orig/Sim/SIM1.sim, writes bin/sim1-diff/survey.json
tools/ofs sim1state-build  # build only: SIM1_STATE_TEST.DLL (the run and break targets build it through this)
tools/ofs sim1air-build  # build only: SIM1_AIR_TEST.DLL (the run and break targets build it through this)
tools/ofs host-rt-tables-check  # tools/gen_host_rt_tables.py as an oracle: regenerates host_rt_tables.inc (outside its header comment) and retail's raw .rdata in memory, writes nothing, and fails on any difference from the committed file or from the image host_rt_rdata.inc compiles to (`python3 -B tools/gen_host_rt_tables.py --self-test` runs just its negative checks, which the check runs first); stops on any EXE but the reference (sha256). Needs orig/FLTSIM98.EXE, the CD's cd/mfc42.dll, objdump, i686-w64-mingw32-nm with the mingw import libraries (gen_simsui_tables.py:33) and a host cc; it does not run in a clean checkout alone -> host-rt-tables-check: 316 imports, 165 routines, 191 services match; .rdata 0x200 bytes match; self-test 5 cases
tools/ofs mpchatdiff-run      # whole-module MPCHAT, the chat window -> 20000 scenarios, 0 differ (~20 s)
tools/ofs mpchat-breaks       # MPCHAT broken on purpose -> 117 breaks, 107 caught, 4 proven equivalent, 6 crash (~8 min)
tools/ofs winmsgdiff-run      # whole-module WINMSG, the message bar -> 20000 scenarios, 0 differ (~2 min)
tools/ofs winmsg-breaks       # WINMSG broken on purpose -> 64 breaks, 58 caught, 4 proven equivalent; limit-margin, word-empty crash (~13 min); before Story 1.8 slice 3 only 61 of the 64 anchors matched (`word-empty`, `split-fits` and `close-title` sat across retail-bug comments, repaired in the runner, so those three never ran; the counts here are from before and not re-run)
tools/ofs realitydiff-run     # whole-module REALITY, crashes and the analysis -> 20000 scenarios, 0 differ (~1 min)
tools/ofs reality-breaks      # REALITY broken on purpose -> 67 breaks, 61 caught, 6 proven equivalent (~7 min)
tools/ofs analysisdiff-run    # whole-module ANALYSIS, landing/manoeuvre/course -> 20000 scenarios, 0 differ (~2 min)
tools/ofs analysis-breaks     # ANALYSIS broken on purpose -> 103 breaks, 93 caught, 10 proven equivalent (~20 min)
tools/ofs controlsdiff-run    # whole-module CONTROLS: commands, joysticks, key bindings, force feedback, the dialog -> 20000 scenarios, 0 differ (~40 min)
tools/ofs controls-breaks     # CONTROLS broken on purpose -> 86 rows (81, and Story 1.9h2a's five, each caught on its directed vector: `zoom-ax-entry`, `zoom-fallthrough-zero`, `callback-edx-result` (under `CONTROLS_EDX=1`), `mouse-flags`, and `xcall-edx-back` (`zoom-24`, the returned edx)): 83 caught, 3 proven equivalent (about 90 min per tree on 2026-12-10, from 1.9h2a's queue `run.e4qjSZ`: 82 caught, 4 equivalent on both trees, before `xcall-edx-back` became a caught row; the fix round compares `+0x24`'s returned eax/ecx/edx, so `xcall-edx-back` is caught on `zoom-24` by its returned edx (equivalent only under `CONTROLS_NOECX=1`): the expected totals are 83 caught and 3 equivalent)
tools/ofs g3ddiff-run         # whole-module G3D, the 3D pipeline -> 20000 scenarios, 0 differ (~5 min)
tools/ofs g3d-breaks N=1000   # G3D broken on purpose -> 317 breaks, 278 caught, 7 proven equivalent, 32 missed: plane-facet-skip crashes (19 missed at N=4000; ~4 h)
tools/ofs mdl-crash-diff-run  # the three decompiled crash MDLs against retail -> 2000 scenarios per MDL and mode, three MDLs in two modes, 0 differences (~3 min)
python3 tools/mdl_crash_breaks.py # (from a frozen copy) the crash MDLs broken on purpose -> 82, 78 caught, 4 proven equivalent (~4 min)
tools/ofs hostrtdiff-run N=20000 # the decompiled host runtime (src/host/runtime/) -> 161 operations, 3220000 comparisons, 0 differ (~30 min)
tools/ofs dividediff-run N=20000 # divide.h helpers vs retail's filter vs ours -> 6 helpers, 168374 comparisons, 0 differ (~2 s)
python3 tools/host_rt_breaks.py # (from a frozen copy) its breaks -> 569, 557 caught (2 more at N=20000), 10 proven equivalent
tools/ofs mdl-crash-game  # the three crash flights, retail against the decompiled MDLs -> identical frames
tools/ofs gauges-check N=20000 # all 120 hand-written gauges against retail, every exposed callback/data/resource/FP result -> 120 checked, 0 differ
python3 tools/gauge_breaks.py # (from a frozen copy) the hand-written gauges broken on purpose -> 67, 66 caught; `chrn-minutes` missed, also at N=20000 and through the Makefile (re-run 2026-11-19; docs/remaining-work.md)
tools/ofs gauges-breaks       # tools/gauge_breaks.py again (it rewrites src/gauges/: from a frozen copy) -> 67, 66 caught; `chrn-minutes` missed
# Story 1.8 slice 2: `--build-only DIR` on controls_breaks.py, panels_breaks.py (with `--freeze FILE` / `--cases FILE`, the sampled cases kept or replayed at the same operation and site), gauges_breaks.py (`[--suction]`) and gauge_breaks.py builds every case one at a time into DIR/<case>/mutant.dll with meta.json, runs nothing, restores the baseline source and build, and exits non-zero when nothing matches; `tools/build_gauges.py --jobs N` sets its parallelism
# Story 1.8 slice 3: `--build-only DIR` on window_breaks.py, winmsg_breaks.py, mpchat_breaks.py (pinned 109, 64 and 117 cases) and mpchat_ui_breaks.py (12 cases, no baseline) builds every case one at a time into DIR/<case>/mutant.dll (the UI runner also keeps harness.exe) with meta.json, runs nothing, restores the temporary source and DLL (bytes, mtimes, existence) exits 2 on an empty, unknown or duplicate CASE (checked before anything is made) and 1 on a non-unique anchor or a build failure; run it directly after the main build, not through the break targets. It needs `bin/window.res` with `bin/window/window_text_tail.inc`, `bin/winmsg.res`, `bin/mpchat.res`, and for the UI runner `bin/mpchat-ui/mpchat.res` (windres of `src/mpchat/mpchat.rc`); the shared helper is `tools/break_build_only.py`. `mpchat_ui_breaks.py` now copies and hashes `abi.h`, `arena.h` and `tools/difftest/argcount.h` beside `linkage.h` and `host.h` and uses a fresh directory per case. Hardening: a missing or empty `--build-only` value exits 2; every named filter must match a case (a typo, an empty name or a duplicate exits 2 before anything is made); SIGTERM and SIGHUP still run the restore, and one failed restore does not stop the others; the UI runner builds in a temporary directory beside DIR (removed afterwards, `bin/mpchat-ui/breaks` untouched) and rejects a DIR in `bin/mpchat-ui/breaks`; the gate rejects an unknown `--require-set`, a before/after or `--mut` pair that is one directory, a `meta.json` name that is not its directory, and a `mut-mpchat-ui` case without `harness.exe`
# Story 1.8 slice 4: `python3 tools/host_breaks.py --build-only DIR [NAME...]` (505 cases) and `python3 tools/host_rt_breaks.py --build-only DIR [NAME...]` (569) compile every case's mutated unit (`host.c`; the one runtime file) with `-c`, from a same-basename copy in a temporary directory, into DIR/<case>/mutant.o with meta.json (`name` is the case), and DIR/baseline/ holds the unmutated units the runner links (host.o plus the five `-DHOST_RT_STANDALONE` companions; hostrtdiff.o plus the 19 runtime objects). Nothing under the tree is written and nothing runs. Run it directly after `build_side.sh`, from the snapshot root. Exit 0 when all built, 1 when a name matches no case, an anchor does not match exactly once, or a compile fails or leaves no object (the first two before anything is made), 2 for a missing or empty DIR; SIGTERM and SIGHUP clean up and exit.
# Story 1.8 slice 6a: `python3 tools/main_breaks.py --build-only DIR [SUITE...]` builds every case's mutant MAIN_ours.dll (all 44 suites, 2180 cases, by default) from a mutated copy of `src/main` in a temporary directory outside the tree, with the `main-break-build` recipe's arguments called directly (flags from `tools/module_flags.py`), into DIR/<suite>.<name>/mutant.dll with meta.json (`name` is `<suite>.<name>`; fifteen bare names recur across suites). Prerequisite: `bin/main.res` (from the MAIN build; missing is exit 1 before anything is made). DIR is resolved with realpath and must lie outside the repository, as must the temp directory (exit 2); a repeated or unknown suite is exit 2. Nothing under the tree is written and no wine runs; about 3.3 s a case, about 2 h in all. Exit 0 when all built, 1 when a suite does not exist, an anchor does not match exactly once, or a build fails (the first two before anything is made), 2 when DIR is empty or an existing non-empty directory; SIGTERM and SIGHUP kill the compiler's whole process group and clean up. The wine mode is unchanged.
tools/ofs gauges-panels-run N=1000 # same PANELS, retail/rebuilt gauge collection, strict full-state comparison -> 1000 scenarios, 0 differ (2026-11-26)
tools/ofs all-gauges-panels   # unchanged: 1000 scenarios, 0 differ (2026-11-26)
tools/ofs g3ddiff-meshc-run   # the portable mesh compiler at 64 bits in the module -> 20000 scenarios, 0 differ; `g3d-portable-breaks` 2 of 2 caught (2026-11-26)
tools/ofs gaugesdiff-run      # the warning gauge, retail against rebuilt, callbacks, data image and bitmap -> 20000 scenarios at its preferred base, then 20000 under forced relocation (GAUGES_RELOCATE=1), 0 differ (first run since slice 18a, 2026-11-26: 0 differ at both bases)
tools/ofs suctiondiff-run     # Cessna suction, callbacks, data image and two bitmaps -> 20000 scenarios plus 240288 numeric vectors, repeated under forced relocation, 0 differ (first run since slice 18a, 2026-11-26: 0 differ)
tools/ofs panelsdiff-run N=3000 # whole-module PANELS through the installed gauges -> 3000 scenarios, 0 differ (~15 min)
tools/ofs panelsunit-run N=20000 # PANELS's image routines alone -> 20000 cases each, 0 differ (~3 min)
tools/ofs panels-breaks       # PANELS broken on purpose -> 200 sampled, 164 caught, 34 missed, 2 do not build; the 34 rerun with N=800 leave 30, those with N=3000 leave 12 (re-run 2026-11-18; the Makefile gives the same, docs/modules/panels.md). Strict since Story 1.10b2 (only exit 1 with the lane's own anchored summary showing a positive count is caught; a hang, timeout, crash or exit 6 is a miss; PANELS_*/DIVREPAIR*/GAUGES_* cleared, then `--divmode MODE` pins PANELS_DIVMODE, legacy for a tree before 1.10b2; unit N=400 per mutant; a build error other than the two expected `var_lookup:3509` cases exits 2): the strict counts of the frozen sample are in spec-1-10b2's Implementation Notes
tools/ofs g3dmeshdiff-run     # the mesh compiler: instructions vs portable C, x87 and soft float -> 100000 polygons, 0 differ
tools/ofs multipdiff-run      # whole-module MULTIP: mixed and worker lifecycles, the whole module -> 20000 scenarios per suite, 0 differences (~6 min; first recorded 2026-11-24)
tools/ofs difftest-run        # whole-module SLEW         -> 0/2000 vectors differ
tools/ofs ofstest-run         # in-process, via the host  -> passed 68, failed 0
tools/ofs hg2ddiff-run  # whole-module HG2D, a suite per slice -> 59 suite summaries, 0 differ (N=20000 takes ~5.5 h alone, 19854 s on 2026-11-24; docs/modules/hg2d.md)
tools/hg2d_frames.sh 'Situatio\PARIS.STN' 900  # the running game, retail HG2D twice then ours -> identical frames, PASS, on a private Xvfb; HG2D_FRAMES_ALL=1 for the whole game (needs tools/ofs framelock sehfix)
o=$(mktemp -d -u) && REFERENCES_OUT=$o tools/ofs references CASES="global/STGEORGE flight/PARIS script/controls/PARIS" && test "$(grep -cP '^case\t(global/STGEORGE|flight/PARIS|script/controls/PARIS)\tmatch\t' "$o/manifest.txt")" = 3  # the reference recorder on a subset, into a fresh directory -> three cases of 900 passes, all match (checked here from the manifest), tools/references.txt untouched (~2 min)
tools/ofs smoke               # every module of tools/modules.txt installed (tools/ofs ofs_install) -> 27/27 modules (the 27 of Modules\; a leftover OFSTEST.DLL makes it 28/28), 95 gauges, PASS
tools/ofs util-trace          # which UTIL services the game calls, counted in-game
tools/check_module_flags.sh   # every gcc invocation takes OFS_MODULE_FLAGS (Story 1.3) -> PASS, prints "every site takes OFS_MODULE_FLAGS"
python3 -B tools/check_keep_entries.py   # Story 1.9b (also on every cmake --build): `--self-test` -> keep lint self-test: pass; the tree -> keep lint: 46 entries (40 c, 4 c-asm, 1 thunk-out, 1 thunk-in), 2 thunks, all as tabled
python3 -B tools/check_div_asm.py   # Story 1.10 (also on every cmake --build): `--self-test` -> div lint self-test: pass; the tree -> div lint: 5 allowlisted sites, no other divide
python3 -B tools/check_arena.py   # Story 1.8 (AD-15; also runs on every cmake --build): no (uint32_t)(uintptr_t) cast or #define of arena.h's names in src/ beyond tools/arena_lint_allowed.txt, whose rows may only shrink (also vs HEAD, or `--prior FILE`); `--inventory` prints the rows and the reverse-cast count, `--self-test` runs the matrix -> arena lint: 65 files allowlisted, 472 casts, 71 defines left (reverse casts: 52); self-test 30 cases
python3 -B tools/check_break_verdicts.py   # Cleanup 5a (no Wine): the break runners' verdicts (`tools/break_verdict.py`: exit 1 plus a whole-line harness record, vetoed by fatal, guard or fixture output in either stream; a declared equivalent needs exit 0 and the clean record) over the checked-in fixture manifest `tools/break_verdict_manifest.py`, a fresh-process import gate per audited site, the table checks against the harness sources, a replay of the per-invocation logs under `~/openfs98-verify` and a table/function preservation report against `--preservation-base` -> check_break_verdicts: PASS. It exercises verdicts only: no published break count is re-measured (`deferred-work.md`, Cleanup 5a strict-count remeasurement)
python3 -B tools/check_break_selectors.py   # Cleanup 5b (no Wine, ~2 min): every break runner, wrapper, `*breaks` CMake target and `tools/ofs` entry rejects an explicit empty, unknown, known-plus-typo, duplicate or stray selection (and a bad N, COUNT or SUITE) with exit 2 before any copy, lock, provenance, build or Wine, in a temporary tree under PATH shims (empty shim log, identical tree digest); `--check-selection` on a runner (or `tools/break_select.py --wrapper run_X.sh ARGS`, `--target TARGET`) prints the selected ids and touches nothing; MPDIALOG's static build-id table equals a RECORDING run and a selected id's overlay bytes equal the all-case run's. `tools/ofs` checks every listed target's selection before it calls cmake; a direct `cmake --build --target T` checks it first among T's commands but may already have compiled T's DEPENDS -> check_break_selectors: PASS
python3 -B tools/check_abi_headers.py   # Story 1.7: one FS98_STDCALL (abi.h), no pointer/long/size_t/wchar_t/bitfield/long double in the four ABI headers, and the headers with their _Static_asserts compile on mingw i686, gcc -m32 and gcc; `--self-test` runs failing fixtures for each -> both PASS
python3 -B tools/check_build_wiring.py  # the build's rebuild edges and lint wiring in a scratch copy (a full configure and two builds, then 8 cases, each asserting the exact step ids that ran; Cleanup 3a). A failure shows as a FAIL row (exit 1, the case and its unexpected and missing ids in the log); `cmake_verify` itself still exits 0 -> build wiring: 8 cases, 161 steps, ok (~12 min at `nice -n 19`, `-j 2`)
```

Manual, not a Baselines line (it takes hours, and `tools/cmake_verify.py` would run it): the full recording, `tools/ofs references`,
is run from a frozen `cp -a` copy of the committed tree (with `cd/`, `game/`, `orig/` and `bin/`), so the manifest has no
`+dirty`. Configure a fresh build directory in the copy, point `OFS_BUILD` at it, and check that its `CMakeCache.txt` names the copy as
`CMAKE_HOME_DIRECTORY`. Then copy `bin/references/` and `tools/references.txt` back with the same marker-and-rename sequence under the live
tree's `bin/references.lock`, run `tools/record_references.sh --verify bin/references` (it reads only that set's `manifest.txt`) and
`cmp bin/references/manifest.txt tools/references.txt`. Story 1.6 closes when that verified mirror is committed.

## Retail reference logs

`tools/record_references.sh` (Story 1.6, AD-8) flies each case twice through `tools/hg2d_frames.sh` with `HG2D_FRAMES_RETAIL_ONLY=1`:
retail only, from a game staged by `tools/stage_game.py` into a fresh work directory under `bin/references-work/`, with SEHFIX and
FRAMELOCK added, `[HARDWARE] Device=` empty (the software renderer), no sound, 900 passes. Every `MZ` file of the stage must be
byte-identical to a file under `cd/`, and `FLTSIM98.EXE` must be the pressing of `REFERENCE_SHA256`, or the recorder stops before wine starts.

- **Cases** (131): `flight/<NAME>` for each of the 74 `.STN` in `Situatio/`, nobody flying; `script/<scenario>/<NAME>` for `controls`,
  `systems`, `views`, `avionics`, `slew`, `toggles` and `keys` (`tools/fly_scripts.py`) on `PARIS`, `STGEORGE`, `KAUAI`, `NEWYORK`, `LEARLON`,
  `HONGKONG`, `BELLWTC` and `CVINSON`; `global/STGEORGE`, nobody flying, with GLOBAL dumped each pass.
- **Outcomes:** `match` (both runs complete and identical), `NONDETERMINISTIC` (both complete, different: both runs' files kept under `a/` and `b/`),
  `FAILED` (a run did not end with `end 00000384`, had under 20 distinct frames, loaded no builtin `msvcrt.dll`, FRAMELOCK or SEHFIX, or a GLOBAL dump
  is not 4,298,400 bytes; or a script is missing, has an event outside passes 1 to 899, or changed nothing against the unscripted flight). Any `FAILED`
  case, or a `global/STGEORGE` that is not a `match`, fails the recording and nothing is published. `delivery unchecked` marks a script case whose
  script check could not be made because one of its two pairs is NONDETERMINISTIC.
- **Published set:** `bin/references/` holds `<case>/frames.log` (and `global.bin`), `config/FLTSIM98.CFG`, `config/devices.cfg` and `manifest.txt`,
  which is authoritative; `tools/references.txt` mirrors it and is the only committed part. The manifest starts with `references v1`, then the
  commit (`+dirty` if a tracked file differs), the pressing (EXE, PE and data digests), the config (wine version, `WINEDLLOVERRIDES`, hashes of the
  CFGs, FRAMELOCK, SEHFIX and the scripts), then one tab-separated line per case: `case`, name, outcome, flight, script sha256 or `-`, passes, delivery,
  and `path=sha256` for each kept file. `tools/record_references.sh --verify DIR` checks a set against its manifest.
- **Config consequence (ANA-1):** retail runs on wine's builtin `msvcrt`, as every comparison does, not the CD's 1997 `MSVCRT.DLL` (under it wine's own
  `advapi32`, `user32` and `gdi32` fail to load). Host `+0x21c`'s `memmove` therefore leaves 0 in ecx, not 7: ANALYSIS's trail compaction
  (`docs/retail-bugs.md`, ANA-1) behaves as with the builtin, and Epic 4 must allow for that when it compares.
- **Publishing:** under `flock bin/references.lock`, the candidate is built and verified in `bin/references.new/`, then `bin/references.publishing` is
  written, `bin/references` becomes `.old`, `.new` becomes `bin/references`, the mirror is written through a temporary file and checked equal, and
  only then are `.old` and the marker removed. If the marker, `.old` or `.new` exists at the start, the recorder refuses and names them. A non-empty
  `bin/references/` needs `REFERENCES_FORCE=1`. A subset publishes to `REFERENCES_OUT` (which must not exist, and lie outside `bin/references*`,
  `game/`, `cd/`, `orig/`, `src/`) and never touches `tools/references.txt`.

### `frames.log` grammar (v1)

One text file, one line per event, `\n` terminated, every number 8 lowercase hex digits (zero padded). A run that reaches its pass limit ends with
`end`. Version 1 compares **all of `frames.log`, byte for byte** (as `hg2d_frames.sh` does), and the GLOBAL dump; `regs.txt` is not compared.

| Line | Fields | Meaning |
|------|--------|---------|
| blit | `pass blit kind x y w h size hash palette` | A `BitBlt`, `StretchBlt` or `StretchDIBits` call, logged before the call is forwarded; the destination window is not checked or named. `pass`: passes counted so far. `blit`: blit counter, from 0, in call order. `kind`: `bitblt`, `stretchblt` or `stretchdibits`. `x y w h`: the call's destination rectangle arguments (signed dwords). `size`: the source DIB's byte count, `(width*bitcount+31)/32*4*abs(height)`, and 0 when there is no DIB or no bits. `hash`: FNV-1a (32 bit, basis `811c9dc5`) over those bytes; `palette`: the same over the colour table. With no DIB bits both stay `811c9dc5`. A recording counts distinct frames from the `hash` of lines with a nonzero `size`. |
| `end` | `end passes` | Written once, last, as the process exits at the pass limit: `end 00000384` for 900 passes. |
| `fault` | `fault pass <pass> eip <eip> stack <dword>...` | An access violation, logged before wine may swallow it: the pass, the faulting address and up to 40 stack dwords. The addresses are retail-specific (retail's image, wine's stack). |
| `sim1` | `sim1 pass <dword pairs>... ` | Only with `FRAMELOCK_SIM1`, which the recorder never sets: not part of v1 recordings. |

`global.bin` (`global/` case only) is 900 records of `0x12a8` bytes, 4,298,400 bytes, the raw bytes of GLOBAL's data, unmasked (masking relocated dwords and
handles is Story 4.6's). `regs.txt` (`FRAMELOCK_REGS`, one line per module slot: name, offset, calls, input hash, then output and kept hashes per register) is a separate
file that the recorder does not produce and v1 does not compare.

Limits of v1, kept as FRAMELOCK writes them today (`framelock.c` is unchanged):

- there is no window identity: a blit line does not say which window it drew to;
- blits are logged in call order, as they are made, not as the last frame presented each pass;
- `fault` lines hold retail-specific addresses;
- GLOBAL record `n` is the state before pass `n` runs, so a native run's state after pass `n` lines up with record `n+1`, through pass 898; the last hook
  writes record 899 and exits without running pass 899's loop;
- script events are dispatched after the pass is counted: an event at pass `p` runs as pass `p` begins, `p >= 1` (an event at 0 first runs at pass 1).

Epic 4's FRAMELOCK in `fs98win32` defines how it maps onto v1 (AD-8).
# Story 1.8 slice 6b0: `--build-only DIR [CASE...]` on `tools/flights_breaks.py` (502 cases), the seven `tools/mpdialog_*_breaks.py` (`ui` 45 builds; `common` 6, `construction` 5, `create_failure` 7, `exception` 10, `retained` 8, `review` 5) and the WORLD runners `world_search`, `world_search_init`, `world_ui`, `world_priority`, `world_wareas` (`--native` as in wine mode) and the 14 `world_*_native_breaks.py` builds every case's mutant PEs (the DLL and the harness where the runner builds both) in a temporary directory outside the tree, into DIR/<id>/ under their built names, with meta.json (`name` is `<id>`: `<suite>.<name>` where a runner has suites, so `core.`/`life.`/`ui.` for priority and `init.`/`ui.` for booster; WORLD's `ui` has a `baseline` case). No wine runs and nothing is written under the tree; MPDIALOG records its builds by running the runner with its wine comparisons skipped, so its code-driven cases need no second list. Exit 0 when all built, 1 for an anchor with the wrong count (before anything is made) or a build that fails or leaves no PE, 2 for an empty, unknown or duplicate CASE (Cleanup 5b; a live or `--build-only` MPDIALOG selection takes the build ids and runs their live witnesses) or when DIR is empty, a file, a non-empty directory or inside the tree (or TMPDIR is); SIGTERM and SIGHUP kill the compiler's whole process group. The shared code is `tools/break_build_only.py` (`Case`, `build_only`) and, for the WORLD natives, `tools/world_native.py`, which also gives the 14 runners that hard-coded a stale 38-unit DLL list (they could not link: 58 undefined references) the order of `src/world/sources.txt`.
# Story 1.8 slice 6b: FLIGHTS, MPDIALOG and WORLD include `fs98/arena.h`, so every compile of `src/flights/*`, `src/mpdialog/*` and `world_search.c` takes a trailing `-Iinclude`: the six CMake recipes (`WORLD_area.dll`, `FLIGHTS_ours.dll`, `MP_DIALOG_ours.dll`, `flightseventsdiff.exe`, `worldsearchdiff.exe`, `worldsearchinitdiff.exe`) and the DLL or exe commands of the FLIGHTS, MPDIALOG, WORLD search, search-init, wareas, advanced and `world_native.dll_command` runners. Six FLIGHTS anchors that hold the converted casts changed with them (`fill-reload`, `comms-error-pointer`, `ap-error-pointer`, `radios-error-address`, `radios-error-answer`, `select-choose-itemdata`); their mutations are unchanged.
# Story 1.8 slice 6c: `python3 -B tools/options_breaks.py --build-only DIR [CASE...]` builds every case's mutant `<name>.exe` (the harness, the mutated unit and the 13 others; 859 cases: 831 normal, 28 unwind) in a temporary directory outside the tree into DIR/`<unit>.<name>`/ (`unwind.<name>` for the unwind list) with meta.json (`name` is the id). It shares its mutation text and compiler argv with the wine mode (`mutated`, `compile_argv`), builds on `tools/break_build_only.py`, runs no wine and writes nothing under the tree. Exit codes as slice 6b0's (a bad, empty or duplicate CASE is exit 2). `-Iinclude` is now on the OPTIONS recipes and the runner's argv.
# Story 1.8 slice 6d: `python3 -B tools/simsui_breaks.py --build-only DIR [CASE...]` builds every case's mutant `<name>.exe` (the harness, the mutated unit and the 23 others; 708 cases in 23 lists, ids `<unit>.<name>`) in a temporary directory outside the tree into DIR/`<unit>.<name>`/ with meta.json (`name` is the id). It shares its mutation text and compiler argv with the wine mode (`mutated`, `compile_argv`), builds on `tools/break_build_only.py`, runs no wine and writes nothing under the tree. Exit codes as slice 6b0's (a bad, empty or duplicate CASE is exit 2). `-Iinclude` is now on the SIMSUI recipes (the 24 units and `simsui_native.c` of `all.cmake`, `simsuidiff.exe`) and the runner's argv.
