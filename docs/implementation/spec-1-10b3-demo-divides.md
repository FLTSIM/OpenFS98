---
title: "Story 1.10b3: DEMO's divides go through the saturating helpers"
type: 'refactor'
created: '2026-12-21'
status: 'done'
route: 'dispatch'
baseline_commit: '2744ad4'
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** Retail DEMO divides without testing and relies on the host's repair (`0x4119a0`). Ours raises a stand-in fault (`fault_div`, an unsigned `divl` by zero) and discards the repaired quotient, so after a zero frame interval or an overflowing vertical speed the game stores other values than retail (DEMO-10). `demodiff` abandons the operation at the fault, so it never sees this.

**Approach:** DEMO's divides call `include/fs98/divide.h` and go on with the repaired value, as retail does. `demodiff` repairs retail through our verified host filter and continues, so what follows a fault is compared. At the two `idiv [ebp-4]` sites the filter reads the divisor's sign from the wrong dword (DIVIDE-DISP8-UNSIGNED); ours uses the true divisor (user's decision, 2026-11-25: fixed, not kept).

## Boundaries & Constraints

**Always:**
- **Conversions in `src/demo/demo.c`** (all operands as `uint32_t` bit patterns, `sx(a) = 0u - (a >> 31)`):

  | Retail | Call | Then |
  |---|---|---|
  | `div [edi+0x634]` `0x20692f2f` | `fs98_div32(0, 0x640000, speed, NULL)` | times the tag's interval, `>> 16`, added to the key time |
  | `div ebx` `0x206935ab/b5/bf` | `fs98_div32(sum_hi, sum_lo, ebx, NULL)` | 33-bit add, `rcr` |
  | `div [ebp-4]` `0x206935d0` | `fs98_div32(eax >> 17, eax << 15, dt, NULL)` | `0xffffffff` fails the `0x5dc00` test: the average is left alone |
  | `idiv [ebp-4]` `0x20693637` | `fs98_idiv32(sx(dz) << 16 \| dz >> 16, dz << 16, dt, NULL)` | GLOBAL `+0x2c8` |
  | `idiv [ebp-4]` `0x20693651` | `lo` = 16-bit pitch difference `<< 16`; `fs98_idiv32(sx(lo), lo, dt, NULL)` | AX to GLOBAL `+0x37c` |

  `fault_div` goes, and `tools/div_asm_allowed.txt` loses its last row.
- **`demodiff`:** retail's divide faults go through `divrepair.h` and execution resumes. Any divide fault in ours fails the run, with `DIVREPAIR_EXIT` (5), never as a difference. At RVAs `0x3637` and `0x3651` with bytes `f7 7d fc`, and nowhere else, the harness runs the filter on a copied context, commits the quotient for the true divisor instead, and counts how often the two disagree. Those two sites are fully guarded and handled before `divrepair_handle`, whose guard is weaker; all repair runs before the existing abandon path. Every lane, directed ones included, ends through the repair report, and exit 5 wins over a difference. Only the two DEMO images are repaired; a divide fault in the shared retail UTIL or CONTROLS keeps today's handling on both sides. `DIVREPAIR=off` keeps today's handling throughout, as a control; `DIVREPAIR_OURS=repair` is refused.
- **Directed lane `DEMO_DV=demo-divides`:** crafted recordings through `+0x20`, retail and ours, with independent expected values, covering the matrix below. The older key is seeded in DEMO's data, alike on both sides. The fixture asserts the operands at each fault. The caller's frame puts a chosen dword at `[ebp+0xfc]`, asserted at the fault; with it negative, each DISP8 site must show a disagreement in both directions (dividend of each sign), and with it positive, none.
- **Accounting:** `demodiff`'s fault and cut counts will change, because operations now continue. The per-scenario log records divide faults, access violations and cuts apart, and resets the code-pointer pairing for each scenario (only while logging), so one scenario cannot change another's transcript. Between `DIVREPAIR=off` and the repaired run, the scenarios whose retail transcript changes must be exactly those that took a divide fault.
- **Register:** one new id, DEMO-DIVIDE-DISP8 (fixed, not kept). DEMO-10 says the divides are reproduced apart from it, and keeps its misparsed-length and second-skip parts. The DEMO-10 passage leaves `docs/open-differences.md`; the new id's effect goes in.
- No commits or staging. Private Wine prefixes on displays from `:200`; shared-game steps under `wine.lock`; no Wine runs beside the 1.9g2o queue.

**Never:** change `divide.h`, the host filter, `divrepair.h` or another module; change the random scenarios to avoid a difference; claim a fixture for a site that cannot fault.

## I/O & Edge-Case Matrix

| Scenario | Input | Expected |
|---|---|---|
| Replay speed 0 | `+0x634` = 0 | key time moves by `(0xffffffff * interval) >> 16`, frame applied |
| Zero interval, `dz` and pitch difference of all four sign pairs | time unchanged | average unchanged; each result by its own dividend's sign: `+0x2c8` = `0x7fffffff` or `0x80000001`, `+0x37c` = `0xffff` or `0x0001` |
| Airspeed one past the limit | one axis `0x400000`, `dt` = 32 | average unchanged (truncating would store 0) |
| Airspeed is unsigned | one axis `0x40000000`, `dt` = `0x8000013f` | speed `0x3fff` enters the average |
| Square root keeps its carry | three axes `0x80000000`, `dt` = `0x8000013f` | speed `0xddb3` enters the average |
| Vertical speed overflow, both signs | short interval, large `dz` | `0x7fffffff` or `0x80000001` |
| Vertical speed, negative `dt` | `dt` = `0x8000013f`, `dz` of each sign | the signed quotient, no fault |
| Given by the video | `S_SPEED_SET`; `S_VS_SET` | no airspeed divide; neither vertical-speed nor pitch divide |
| In range | ordinary keys | unchanged from today |

**Decided (2026-12-21, user):** approved at Checkpoint 1, kept as one spec; an Opus 5.6 subagent implements it.

**Decided (2026-12-21, user):** the short directed tests may run beside the 1.9g2o queue, in a private Wine prefix. The N=20000 runs and the in-game steps still wait for it. (Superseded below.)

**Decided (2026-12-21, user):** Wine sessions may run concurrently, as decided on 2026-12-12. Everything in private prefixes, N=20000 included, may run beside the 1.9g2o queue and in parallel. This replaces "no Wine runs beside the 1.9g2o queue" above. Only the steps that share the game install or fixed displays wait, for `wine.lock`.

</frozen-after-approval>

## Code Map

- `src/demo/demo.c`: `parse_frame` `:1788-1799`; `derive_speeds` `:2208-2301`; `fault_div` `:315`, `:2305-2314`. The step at `:1624` (retail `0x20692bd2`) stays: its loop leaves EBX with bit 31 set before `shr 15`, so the divisor is at least `0x10000`. `ecx / 5` stays.
- **Which sites can fault** (worked out from the operands, `p110b3/reach.py`):
  - `div ebx`: never. Differences are at most `0x80000000`, so the sum is at most `0xc0000000_00000000` and the first estimate at most `0xe0000000`; that estimate exceeds the sum's high dword, and later ones are at least the root's floor, so every quotient fits. Converted, no fixture.
  - The pitch `idiv`: only on a zero interval. `INT_MIN / -1` needs `dt = 0xffffffff`, and no 32-bit time difference gives that through `* 0x418938 >> 17`. This corrects the deferred-work entry.
  - Vertical speed with a negative `dt`: in range always. Only replay speed 0 gives a negative `dt`, and its magnitude is too large to overflow, so there is no such fixture.
- **Reaching them:** `+0x20` with `first` = 0 keeps the keys. `parse_frame` copies the current key (seeded at image `+0x550`) over the old one, adds the interval, then parses to the next frame tag, which must be present. The new position comes from a short key, `0x82`; a long key (`0x86`) fills other fields that `derive_speeds` does not read. Clear the pending, long and keep-old state and set GLOBAL `+0x74c`. `+0x634` above `0x640000` gives a zero interval; 0 with the 1000 tag gives `dt` = `0x8000013f`.
- **Frame:** `[ebp+0xfc]` is `[esp+0xc8]` at the caller just before it pushes the four `+0x20` arguments (Codex's figure; assert it).
- The directed lanes set no `fault_jb`: give each directed call one before setting `in_demo`.
- `tools/difftest/demodiff.c`: `on_vectored` `:1690-1727`; speed 0 avoided `:49`, `:1992`; main loop `:2202-2230`. Free exit code: 5 (1, 2, 3, 4 and 6 are taken). `demodiff_directed.inc`: `demo_directed` dispatches by name.
- `tools/difftest/divrepair.h`: `divrepair_add`, `divrepair_handle`, `divrepair_guard_full`, `divrepair_count`, `divrepair_scenario` (per-scenario log), `divrepair_report`. Precedent for the two-site override: `panelsdiff.c:494-606`.
- `cmake/steps/difftests.cmake:77-80`: add `src/host/runtime/host_rt_divide.c` and `-Iinclude -Isrc/host/runtime`, as for `dynamicdiff.exe`.
- Today's pins (`run.UUJKho`): N=20000, 0 differ, 1143 faults, 50461 cut, 172 handles left open; directed lanes 148 and 122, 0 differ.
- DEMO has no break suite.

## Working Rules

- Work only in `/home/steve/source/OpenFS98-110b3` (`orig` and `cd` are links to read-only originals: never write through them). Evidence, scratch builds and prefixes go in `/media/steve/Data/openfs98/p110b3`; touch nothing else on that drive, nor `/home/steve/source/OpenFS98`, `OpenFS98-19g2o` or `~/openfs98-verify/p19g2o`.
- **First pass, private Wine only:** the directed lanes, their controls and mutants, and `demodiff` up to N=20000 may run beside the 1.9g2o queue and in parallel, each with its own prefix, display and working directory (the `VIDEOS` and `PILOTS` trees are written). Copy `~/.wine` only under `flock ~/openfs98-verify/wine.lock -c 'cp -a ...'`; if the lock is busy, copy an existing private prefix that is not in use. Leave the in-game steps to the session owner. `demodiff` stops an operation that spins for 30 s, so rerun a watchdog exit alone before believing it. Write the harness, conversions, mutants and docs, build both trees' DEMO and `demodiff.exe`, run the lints, and write one script per Wine step for the session owner to start later. Start no other Wine, and claim no result you did not run. Docs that need measured counts keep today's values, listed as pending.
- Old-DEMO control: build `2744ad4`'s DEMO from a `git archive` copy in the evidence folder.
- Never stage, commit, stash or push; never edit `AGENTS.md`. Never run `wineserver -k`, `pkill -f`, `pgrep -f` or `rm -rf bin`; delete only what you created. Do not start subagents.
- Later Wine steps: private `WINEPREFIX` copies with `ShowCrashDialog=0` on Xvfb displays from `:200`; `~/.wine` is never changed; the shared-game steps take `flock ~/openfs98-verify/wine.lock` once, never nested.
- Never change an expectation to make a check pass; if the spec looks wrong, stop and report. Append decisions and surprises to Implementation Notes.

## Tasks & Acceptance

**Execution:**
- [x] `tools/difftest/demodiff.c`, `demodiff_directed.inc`, `cmake/steps/difftests.cmake` -- repair, two-site override, directed lane, per-scenario log -- done first, and run against the old DEMO.
- [x] `src/demo/demo.c`, `tools/div_asm_allowed.txt` -- the conversions; drop `fault_div` and its row.
- [x] `docs/retail-bugs.md`, `docs/open-differences.md`, `docs/modules/demo.md`, `docs/tools.md`, `docs/implementation/deferred-work.md` -- register, difference, new pins, close 1.10b3.

**Acceptance Criteria:**
- Given the new harness and the old DEMO, when `DIVREPAIR=off` runs N=20000, then today's pins are reproduced; and when the directed lane runs repaired, then it exits 5 on a divide fault in the old DEMO.
- Given the converted DEMO, when N=20000 and all three directed lanes run, then 0 differ, ours takes no divide fault, and the scenario accounting holds.
- Given the converted DEMO and the override switched off in a scratch harness, when the directed lane runs, then it differs at both DISP8 sites.
- Given one-line mutants of the conversions (at each of the four addresses that can fault: signedness swapped and the overflow truncated; also the pitch sign taken from `dz`, and the root's carry dropped), when the directed lane runs, then each exits 1 with a nonzero difference count.
- Given both builds, when every PE is hashed, then only `DEMO.DLL`, its staged copies and `demodiff.exe` differ.
- Given the converted DEMO in the game, when the 74 flights, `main-dialogs`, `flights-play` and 1.9h2b1's video playback run, then all pass.

## Implementation Notes

**First pass, 2026-12-21** (evidence, scripts and logs in `/media/steve/Data/openfs98/p110b3`: `scripts/`, `runs/<name>/{run.log,status,inputs.txt}`).

- **Build identity:** full builds of `2744ad4` and the worktree at one path, 1223 artifacts: only `DEMO.DLL`, `difftest/DEMO_ours.dll` and `difftest/demodiff.exe` differ (`identity.log`; its "missing CONTROLS_ours.dll" line is a leftover of the borrowed script, not a difference). Lints pass, 0 allowlisted divides.
- **Old DEMO:** `DIVREPAIR=off` N=20000 gives today's pins exactly (1143 faults, 50461 cut, 172 left open, 0 differ). `demo-divides` repaired exits 5 (32 divide faults in ours).
- **Converted DEMO:** N=20000 0 differ, 1247 retail divide faults repaired, none in ours, 93 access violations, 50448 cut, 170 left open. `demo-divides` (42 calls), `demo-40-pair` (148) and `demo-event-context` (122): 0 differ.
- **Accounting:** 915 scenarios took a divide fault, in either mode, and exactly those 915 changed (`scripts/accounting.py`).
- **Override off** (scratch harness): exit 1, 11 differ, at both sites and in both directions. **Mutants:** all ten exit 1, 2 to 32 differ; the unchanged rebuild exits 0.
- **Codex's frame figure holds:** `[ebp+0xfc]` is `[esp+0xc8]` before the arguments, asserted at every fault in `derive_speeds`.
- While the scenario log is on, the harness also clears the whole arena for each side, not only the pairing: alignment padding past the first megabyte otherwise carries bytes from an earlier scenario into the state digest.
- The DISP8 agreement counts in the random run vary with the harness's stack (165/171 and 163/169 of 931 in two runs), so they are not pins. The random scenarios never fault the pitch `idiv` or the replay speed's `div`.
- `demo-40-pair` and `demo-event-context` calls now have a landing too, so a fault in them is a reported failure instead of exit 3.
- **Left to the session owner:** `scripts/ingame.sh flights|dialogs|play|video` (the tree and the video DLLs are prepared; each step takes `wine.lock` itself). Not run.

**Fix round 1, 2026-12-21** (the code review's seven findings, all confirmed; `src/demo/demo.c` unchanged; runs `r1-*`, `scripts/round1.sh`, `scripts/full1.sh`, `lints-r1.log`).

- **Harness exits:** a directed row differs only when the two sides do. An abandoned call, a wrong operand or planted dword, a tally that does not hold, or retail not giving a row's expected values prints `NO VERDICT` and exits 2; so does a scenario-log write error. Exit 5 wins over both. An operand address that cannot be read counts as a repair guard (5) and is never read.
- **Rebuilt** (`build-candidate2`): against `2744ad4` the same three artifacts differ. The three directed lanes 0 differ; the old DEMO exits 5; the ten mutants exit 1 with 2 to 32 differ and no fixture failure; the unchanged rebuild 0; N=200 0 differ.
- **The override-off control changed:** the scratch harness now commits the filter's own quotient at the two sites (`c->Eax = raw.Eax`) instead of skipping them, so its tally still holds. Exit 1, 9 differ, retail's wrong values shown at both sites in both directions.
- **Negative controls:** unreadable operand 5; wrong operand, wrong expected value, wrong planted dword and a call both sides abandon 2; old DEMO with a wrong operand 5; full disk under the scenario log 2, with the old DEMO 5.
- **N=20000 with the final harness:** the converted DEMO 0 differ, 1247 divide faults repaired, 93 faults, 50448 cut, 170 left open; the old DEMO with `DIVREPAIR=off` the old pins (1143, 50461, 172), 0 differ. Every count, and both scenario logs byte for byte, equal the first pass's; the accounting passes again (915).
- **In-game scripts** (`scripts/ingame.sh`, `ingame_check.py`, `patch_staging.py`; the repo's tools are unchanged, only the frozen tree's copies are patched): `main_dialogs.sh` and `flights_play.sh` put the candidate DEMO into the `ours-*` game copies and check its hash before each launch; their `retail-*` copies keep the installed DEMO, as with every module these tests do not name. A `.status` is 0 only if the run exited 0 and the whole check passed. The four steps were rehearsed with stand-ins for Wine and the X servers (`runs/r1-ingame-standin`), which proves the staging and the verdicts, not the game: `play`'s pass path is only covered by the checker's shared code, since the stand-in saves no flights. The real in-game steps are not run.

**Fix round 2, 2026-12-21** (the re-review's four findings, all confirmed; `src/demo/demo.c` unchanged; runs `r2-*`, `scripts/round2.sh`, `round2.out`, `lints-r2.log`).

- **Harness verdict:** a value retail misses in a directed row stays counted when the two sides differ, so a wrong row gives exit 2, never 1. The one source change is in `demo_divides()` (`tools/difftest/demodiff_directed.inc`), which only runs under `DEMO_DV=demo-divides`; the random scenarios' code is the same, so N=20000 was not repeated.
- **The override-off control** expects, in its own scratch build, the opposite saturation at each DISP8 fault under the negative planted dword and nowhere else: exit 1, 9 differ. Without those expectations it gives 2, and with a further wrong value also 2.
- **New negative control:** a wrong expected value in `vspeed-large` together with the `climb-truncated` mutant, which differs in that row: exit 2. The same build with round 1's verdict restored gives 1.
- **Rebuilt** (`build-candidate3`): the same three artifacts differ from `2744ad4`. Directed lanes, old DEMO (5), ten mutants (1, same counts), unchanged rebuild (0), all earlier negative controls and N=200 as in round 1.
- **In-game checks:** `dialogs` and `play` require in all four drive logs exactly the sequence that the script's own `commands` and `steps` make `fsdialogs.c` log (83 and 88 entries), then `done` as the last line. The eight drive logs of the 2026-11-07 runs in the main tree satisfy it. `play` also requires every run's job to exit 0, and exactly the ten flights that must remain, both copied and left in `Pilots`.
- **Surprise: `flights-play` never deleted anything.** It saves DriveDelete last and then tries to delete it, but Save makes a flight the current one and `flight_dialog_delete` refuses the current one (alert `0xf400`); the 2026-11-07 runs, retail's too, still list `DriveDelete.STN`. In the frozen tree only, `patch_staging.py` swaps the two last saves (DriveDelete, then DriveDefault), so the question comes up and the deletion can be required. The repo's script is unchanged (deferred work). The swapped order has not run in the real game.
- **`ingame.sh`** holds `ingame/<step>.lock` from the first rename to the status write; a second call of a running step does nothing and exits 2. The run itself does not inherit it, and nothing inside `wine.lock` takes `wine.lock`.
- **Stand-ins** (`runs/r2-ingame-standin`): all four steps, `play` included, pass end to end. Rejected: drives cut after 1, 40 or 48 steps, also in a retail run or in all four; a save missing in one run or in all; a deletion that did not happen; a failed job; a second concurrent call; the earlier flights and video cases. The frozen tree is prepared again from `build-candidate3`. The real in-game steps are not run.

**In-game steps and close-out, 2026-12-21** (`ingame/*.status`, `ingame_all.log`, `dialogs2.log`; candidate DEMO `bf27daa8...`).

- `video`, `play` and `flights` passed: the 1.9h2b1 transcript matches, 11 flights saved the same, 74 of 74 flights match with 0 faults on either side.
- `dialogs` failed once and passed on a rerun of the same files. In the first run retail had one more window open after an OK (`after cancel: 1 dialogs`); ours had already closed it. The driver counts windows after a fixed 2.5 s and the machine was loaded, so timing is the likely cause, not proven.
- Checked by hand, because the scripts do not (code review 3): 48 pictures in each dialogs run and 21 in each play run, as on 2026-11-07; one `no dialog` in every drive log, as then; saved flights have the same sizes as retail's of 2026-11-07; no crash in any game log; the prepared tree's hashes are unchanged.

## Spec Change Log

## Review Triage Log

Code review 1 (`/media/steve/Data/openfs98/p110b3/codereview/review.md`), 2026-12-21:

| # | Severity | Finding | Verdict | Outcome |
|---|---|---|---|---|
| 1 | High | `main-dialogs` and `flights-play` run the installed DEMO | Confirmed: neither script copies DEMO | Fixed in the frozen tree: candidate staged into the `ours-*` copies, hash checked before launch and again in the verdict |
| 2 | High | The flights can pass with NONDETERMINISTIC, FEW FRAMES or too few flights | Confirmed: `frames_many.sh` fails only on DIFFERS and NO-RUN | Fixed: `ingame_check.py flights` wants the game's 74 names once each, `match` or `match, no sound`, 20 frames or more, and a passing `result.txt` |
| 3 | Medium | Directed fixture failures count as differences | Confirmed | Fixed: exit 2, `NO VERDICT`; 5 still wins |
| 4 | Medium | The fault recorder reads operands before a guard | Confirmed | Fixed: both addresses checked first; unreadable is a guarded repair failure, exit 5 |
| 5 | Medium | `video.status` can be 0 before the comparison fails | Confirmed | Fixed: one status, written last, for run and check, in every step |
| 6 | Medium | Scenario-log errors ignored or past the repair report | Confirmed | Fixed: `ferror` and `fclose` checked, exit 2 through `finish()` |
| 7 | Low | The docs close the story early; `demo.md` says all is reproduced | Confirmed | Fixed: `deferred-work.md` says in-game steps pending; `demo.md` names DEMO-DIVIDE-DISP8 |

Code review 2 (`/media/steve/Data/openfs98/p110b3/codereview2/review.md`), 2026-12-21; findings 1, 2 and 4 to 7 above judged fixed:

| # | Severity | Finding | Verdict | Outcome |
|---|---|---|---|---|
| 1 | High | The dialogs check accepts an incomplete command sequence | Confirmed | Fixed: the whole ordered sequence, taken from the script, and the final `done` in all four logs |
| 2 | High | `flights-play` can pass with saves missing; job statuses lost | Confirmed; the deletion never happened in retail either | Fixed: exact inventory in all four runs and every job's status; the frozen script saves DriveDelete before DriveDefault so that it can be deleted |
| 3 | Medium | A transcript difference forgives a failed retail expectation | Confirmed: the new control gave 1 under round 1's verdict | Fixed: exit 2; the override-off control has its own expectations |
| 4 | Medium | Two calls of one step can mix output and verdicts | Confirmed | Fixed: one lock per step, from rotation to status |

Code review 3 (`/media/steve/Data/openfs98/p110b3/codereview3/review.md`), 2026-12-21: review 2's four findings judged fixed; five new ones, all on what the in-game scripts accept, none in DEMO or demodiff. No fix round: checked by hand on the real runs (above) and logged in `deferred-work.md`.

## Verification

**Commands:**
- `python3 -B tools/check_div_asm.py --self-test && python3 -B tools/check_div_asm.py` -- expected: pass, 0 allowlisted sites
- `python3 -B tools/check_retail_bugs.py` -- expected: pass
- `tools/ofs demodiff-run` (N=20000, private prefix) -- expected: 0 differ, no `DIVREPAIR FAIL`
- `DEMO_DV=demo-divides` (also `demo-40-pair`, `demo-event-context`) -- expected: 0 differ, both DISP8 sites disagreeing in both directions
