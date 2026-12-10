# Cleanup 5b entry-point inventory

Baseline `8536e5c6cceb1f1ad26dc18d5511a7039171ad38` plus the uncommitted 5a changes. This is the table `tools/check_break_selectors.py` is driven from (one row per public entry; every row is run live and, where `--build-only` exists, in build-only). "Today" is what the code does now with an explicit bad selection.

## Selector forms and today's defects

| Form | Runners | Today |
|---|---|---|
| A. `[N] [NAME...]` | analysis, controls, mpchat, reality, window, winmsg (`ONLY`), host, host_rt, g3d (`ONLY`; `--portable`, `--broad`), panels (`--cases FILE`, `--freeze`, `--divmode`) | non-digit tail is the filter; unknown names reach build/run or `sys.exit(str)` (exit 1) after setup; a token such as `N=3` is a name |
| B. `COUNT [NAME...]` | alerts, alerts_object, help, views (count only, tail ignored), flights, options, simsui, sim (`set(argv[2:])`) | tail ignored (alerts, help, views) or unknown names only caught after Wine starts (FLIGHTS, OPTIONS, SIMSUI), empty filter succeeds |
| C. `[NAME...]` | `*_ui_breaks` (alerts, help, sim, views, mpchat, world), world `*_life`/`*_core`/`*_native`/weather/time/advanced/search/priority/wareas, mdl_crash (`N=` + names), gauges_breaks (`--suction`), gauge_breaks (+ `ONLY=a,b` env), sim1r (suite names + `ONLY` env) | unknown raises `ValueError` (exit 1) after output directories are made; `ONLY=` or `ONLY=,` is silently "all" |
| D. `N SUITE [NAME...]` | main (`records` default), hg2d (`argv[2]` family, `HG2D_MUTATION_NAME`, `HG2D_RESUME_AFTER`) | MAIN: unknown SUITE is a `KeyError` after copies; `SUITE=` (empty) is the default through `${SUITE:-records}`; HG2D copies fixtures at import, unknown family exits 1 |
| E. none | world `*_breaks.py` (core, airport, booster, cache, complexity, copy, dynamic, facilities, files, init, list, position, search_life, ...), sim1, sim1_air, sim1_state, mdl, mdl_module, `mdl_*render_break.py`, mpdialog_{common,construction,create_failure,exception,retained,review} | any argument ignored; wrappers using `${@:2}` forward it to nothing |
| F. `--slice S [--start-index I]` | multip | `argparse` rejects unknown S; `I == len(selected)` leaves an empty list and exits 0 as `0/0 caught` |
| G. `--build-only DIR [CASE...]` | `tools/break_build_only.py` (`build_only`, `run`, `run_compile`) and each runner's own `--build-only` | `factory()` runs (reads sources, evaluates anchors) before CASE validation; bad or duplicate CASE returns 1 |

## Order and extra tokens per form

Forms A, B, C, E and the suite lists of `main_breaks.py --build-only DIR SUITE...`, `sim1r` and `gauge_breaks` differ: table order for A to E live; argv order for main build-only suites, sim1r and `gauge_breaks` (snapshot both). Silently dropped extra digits or flags are known-plus-typo: window/winmsg/mpchat lines 33-34, analysis/controls/reality 29-32, host_rt 727, g3d 32-33, gauges 30. A missing `--build-only` value is exit 2 (analysis/controls/reality `sys.argv[i+1]`, gauge/gauges `Path(argv[i+1])`). `break_build_only.build_only(argv, factory, ids=None)`: an I/O-free `ids()` hook validates CASE before `factory()`; runners without it validate after `factory()`, before any `overlay()` or build.

## Wrappers (selection stanza must precede `mkdir`, `flock`, provenance and Wine variables)

| Wrapper | Flag | Today |
|---|---|---|
| `run_alertsdiff.sh` | `--breaks N`, `--object-breaks N`, `--ui-breaks` | flock before dispatch; `$3...` dropped; ui takes no selector |
| `run_helpdiff.sh` | `--breaks N`, `--ui-breaks` | tail dropped |
| `run_viewsdiff.sh` | `--breaks N`, `--ui-breaks` | tail dropped |
| `run_simdiff.sh` | `--breaks N [NAME...]`, `--ui-breaks [NAME...]` | names forwarded; wrapper takes its lock first, runner validates after output setup |
| `run_flightsdiff.sh`, `run_optionsdiff.sh`, `run_simsuidiff.sh` | `--breaks N [NAME...]` | `mkdir`, `flock`, `wineserver -p60` before the runner validates |
| `run_gaugesdiff.sh` | `--breaks`, `--suction-breaks` (aliases of `gauges_breaks.py`) | tail dropped; the pre-check goes before line 8 `mkdir` and line 9 `flock` |
| `run_mpchatuidiff.sh` | `--breaks [NAME...]` | names forwarded; lock and prefix first |
| `run_mpdialogdiff.sh` | `--ui-breaks`, `--review-`, `--common-`, `--retained-`, `--create-failure-`, `--exception-`, `--construction-breaks` | locks (lines 13-16) and `mpdialog_provenance.py begin` (line 18) before the runner; the pre-check goes before line 13; `--smoke` and the `--ui` fall-through are not break entries |
| `run_worlddiff.sh` | 50 `--*-breaks` flags, 26 `"${@:2}"` forwards (both counts asserted by the self-check) | the other 24 call the runner bare; `--priority-breaks` forwards names only, gains `--suite core|life|ui` |

## CMake targets and `tools/ofs`

| Target | Selector variables today |
|---|---|
| `main-breaks` | `N`, `SUITE` (`${SUITE:-records}`: explicit empty becomes `records`) |
| `world-priority-breaks` | none; gains `SUITE` (`core`, `life`, `ui`) |
| `gauges-breaks`, `all-gauges-breaks` | none (same `gauge_breaks.py`; `ONLY` env is read by it) |
| `g3d-breaks`, `g3d-portable-breaks` | `N` only |
| `multip-breaks`, `multip-acceptance` | none |
| `multip-{directplay,receive,send,worker}-breaks` | fixed `--slice` |
| `alerts-*`, `help-*`, `views-*`, `sim-*`, `flights`, `options`, `simsui`, `mpchat-ui`, `mpdialog-*`, `world-*`, `window`, `winmsg`, `reality`, `analysis`, `controls`, `panels`, `host`, `sim1*`, `mdl-*`, `suction-breaks` | `N`, `COUNT`, `SEED` only; no selector variable |
| the 10 `*-break-build` targets | mutant compile recipes, not `--build-only`; no selector, out of scope |

`tools/ofs TARGET... VAR=value` exports every `VAR=value` to all listed targets: validate every target first, then call `cmake`. Each of the 91 `ofs_target(*breaks)` has the check as its first COMMAND (before any `cp`; `main-breaks` has six). Direct `cmake --build` may compile `DEPENDS` first (decided); the self-check asserts the first command's text, never cmake's exit code (Make 2, Ninja 1). Quote `"${SUITE-records}"`; empty or non-numeric COUNT/N is exit 2 in the wrappers (`"${2:-400}"`) and in `main-breaks`.

## Out of scope entries

HG2D (`hg2d_breaks.py`): the family at `argv[2]`, `HG2D_MUTATION_NAME` and `HG2D_RESUME_AFTER` are checked before the import-time fixture copies; a name outside the family is an incompatible pair, exit 2.

`tools/hg2d_frames.sh`: its arguments (flight, passes, script) and `HG2D_FRAMES_*` variables pick inputs for one frame comparison, not a lane, case or suite. It is called by `mdl_render_break.py`, `mdl_crash_render_break.py` and `mdl_frames.py` with fixed arguments; the runners reject extra argv (form E), the wrapper is unchanged. The self-check lists it as a negative row: extra runner argv is exit 2 before it is reached.

## MPDIALOG build ids and live witnesses (`mpdialog_ui_breaks.py`)

Cases are keyed by build id; `check_mutant` names the live witnesses. A selected id must run every witness and cleanup gate it has today.

| Build id | Live witnesses (`check_mutant` name, flow case) |
|---|---|
| `flow-host-error-return` | `flow-host-error-return` (2) and `flow-host-error-return-real-modal` (7) |
| `flow-browser-refresh-reentry-guard` | itself (3); its overlay inherits three edits (`show_browser`, `timer_browser`, `mouse_activate_browser`), which are also the base of `flow-browser-message-handlers` |
| every other id | itself |

Live selection is new: only build IDs are accepted, and `baseline_gate()` still runs for a subset. The other six MPDIALOG runners hold one independent mutation per id and keep recording-based discovery.

## Weather, time and copy native runners

`world_native.sources(..., baseline_dll=True)` stores `bin/world-diff/WORLD_area.dll` as `baseline.dll`; no runner, harness or build reads it. Drop the parameter (`world_native.py` lines 35 and 79), the copy and the three call sites' argument. `inputs.json` loses one entry and case directories change; cases, order and bytes do not.

## world-priority-breaks

22 rows, names unique across `core`, `life`, `ui` (checked). `--suite S` filters rows; a name from another suite is exit 2; wrapper and target forward `${SUITE+--suite "$SUITE"}`.
