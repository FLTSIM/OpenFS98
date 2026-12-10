# Cleanup 5c companion: break summary forms, status record, test plan

Inventory from the runners' print statements (5a+5b applied). `T` total, `C` caught, `E` equivalent, `M` missed, `U` unbuilt. A form is a whole line, the label optional and free (MAIN: label equals the row's `SUITE`), last match wins. A target table maps all 91 `*-breaks` targets to a form; an unknown target is FAIL. Per-case lines, build-only lines and headers never count. Identity `C+E+M+U==T` applies to the output tuple; E is compared with the expectation only when the output carries it (OPTIONS' expectation has historical equivalence commentary).

| Form | Runners | Exit rule |
|---|---|---|
| F1 `C/T caught`, `C of T caught` | alerts events/objects/ui, flights, help, help ui, mpchat ui, multip, options, sim, sim ui, simsui, views, views ui, sim1r, gauge_breaks | 0 iff C==T, else 1 |
| F2 `C\s*/\s*T( mutations)? detected` | all `world_*_breaks.py` core/init/life/native (unspaced in world_facilities, complexity_init, dynamic_init; plain `N/N detected` in world_copy), booster native, wareas, priority, ui | 0 iff C==T, else 1 |
| F3 `C/T actual differences` | advanced core/life/native, weather, time | 0 iff C==T, else 1 |
| F4 `PASS: T/T <what> detected` | sim1, sim1 air, sim1 state | success-only, 0 |
| F5 `T breaks, C caught, E [proven ]equivalent (names); missed: names or none` | analysis, mpchat, reality, winmsg, window, g3d, main, host | 0 iff M==0, else 1; the `missed:` name count must equal M |
| F5b `T portable breaks, C caught; missed: names or none` | g3d-portable (`g3d_breaks.py:1479`) | 0 iff none, else 1 |
| F6 `T breaks, C caught, E proven equivalent, M missed` | mdl crash | 0 iff M==0 |
| F7 `T breaks, C caught, E equivalent, X unexpected: names` | host runtime | 0 iff X==0 |
| F8 `C caught, M missed` (no total) | controls | T from the row; M counts only undocumented misses and crashes (a clean declared equivalent counts as neither); 0 iff M==0 |
| F9 `T mutants, C caught, M missed, U did not build` + `BUILD ERRORS:` line | panels | 1 iff M>0 else 0; a `BUILD ERRORS` line is 2, FAIL |
| F10 `T mutations, C caught, U unresolved` | hg2d (`anchors verified` is audit-only) | 0 iff U==0 |
| F11 `T deliberate gauge breaks, all caught` | gauges | 0 |
| none | mdl normal/module, mpdialog runners | exit 0 and >=1 `caught` line; PASS iff a documented total equals the line count, else UNCHECKED |

`world_native.py` exits 1 on `BUILD FAILED`/`TIMEOUT` with no summary: a FAIL (no summary), as intended.

Expectation side: drop nested parentheses, collapse whitespace before commas, parse the first summary clause only (text after it, as PANELS' `; the 34 rerun ...`, is ignored); `sampled` reads as `mutants`, `do not build` as `did not build`, U is parsed. `need()` and `missing` use the stripped text, so HOST (498) and PANELS (3509) stop being CHECK.

## Status record

`ofs_status.py TARGET I N -- sh -c CMD` runs CMD and returns its status (signal: 128+sig). With `OFS_STATUS_DIR` and `OFS_STATUS_NONCE` set it creates the absolute directory and writes `<dir>/<TARGET>.<I>.json` atomically: `{"nonce","target","i","n","rc"}`. If the write fails it still passes the status through; the verifier then reports `status-missing`. Records with another nonce, index gaps or an `n` mismatch are ignored.

| cmake | Records | Class |
|---|---|---|
| nonzero | none | `prerequisite` (ofs_install, ofs_arena_lint, a broken wrapper, a dependency; Make 2, Ninja 1) |
| nonzero | `i=0` rc 2, nothing later | `selector` |
| nonzero | an earlier command rc!=0 | `prep:<rc>` |
| nonzero | last command rc!=0 | `runner:<rc>`; cmake's number ignored |
| nonzero | all rc 0 | FAIL `build` |
| 0 | all n, all 0 | `runner:0` |
| 0 | last rc!=0 | FAIL inconsistency |
| 0 | otherwise | FAIL `status-missing` |

## Test plan

Self-test: one synthetic case per form and per row of the spec matrix, plus rc 124; the target table against the `*-breaks` names read from `cmake/targets.cmake`; a static check that the last COMMAND of every `*-breaks` target is the runner; asserts at ~180-215 updated (`break_counts` forms, CONTROLS `78 caught, 0 missed` PASS and `78 caught, 3 missed` rc 1 FAIL, G3D F5 `317 breaks, 278 caught, 7 proven equivalent (...); missed: <32 names>` rc 1 PASS as the documented partial); every Baselines break row's stripped text balanced and `missing == []`.

Scratch tree (`/home/steve/openfs98-verify/cleanup5c/scratch`): stubs for everything `ofs_arena_lint` runs (check_arena, check_codegen_overrides, check_div_asm, check_keep_entries), `src/world/sources.txt` and `src/simsui/sources.txt` (`OpenFS98.cmake:15`), `break_select.py` and a canned runner; commands with double quotes, `@SEMI@` and `${N:-2000}` prove quoting; no `DEPENDS` on openfs98/difftests. Cases: cmake 0 with all records; `i=0` rc 2; prep failure; runner rc 1; rc 124; a signal; failing DEPENDS; failing ofs_arena_lint; env unset (no record); foreign nonce; `n` mismatch. A configure-only grep of `CMakeFiles/<t>.dir/build.make` shows the wrapped lines of the real `cmake/targets.cmake`. Make always; Ninja only when `ninja` exists, else print SKIP.
