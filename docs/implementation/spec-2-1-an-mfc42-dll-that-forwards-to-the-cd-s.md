---
title: "Story 2.1: an MFC42.DLL of ours that forwards every used ordinal to the CD's"
type: 'feature'
created: '2026-12-22'
status: 'done'
route: 'dispatch'
baseline_commit: 'de1b3b6'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/tools.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** FS98 imports 240 ordinals from the CD's `MFC42.DLL`. To decompile them in slices, a DLL of ours must sit in its place and hand over what is not done yet.

**Approach:** build `bin/MFC42.DLL`, whose exports are PE forwards to the CD's DLL, installed under the name `MFC42CD.DLL`. The loader writes the CD copy's own addresses into FS98's import slots, so nothing FS98 calls or compares changes. A later slice replaces a forward with a function of ours by changing one line.

## Boundaries & Constraints

**The DLL:**
- Exactly the 240 ordinals, by number only, the nine data exports included. Each is `fwd<n> = "MFC42CD.#<n>" @<n> NONAME`.
- One static import from `MFC42CD.DLL` (#1168), so the CD copy starts before ours and stops after it.
- No MFC state, resources or C runtime of our own. The entry point returns 1. Base `5f300000`, no dynamic base; the CD copy keeps `5f400000`.
- Nothing of Microsoft's in git: the `.def` holds ordinals only.

**Install and revert:**
- **Names:** ours replaces the game's `mfc42.dll`, in that spelling. The CD copy is `MFC42CD.DLL` beside it.
- **Checked by both, before the first copy of any module:**
  - `cd/mfc42.dll` has sha256 `59557efa9a9864d0a46fa41db45bd1ab9e4277a9e4d036f4184325a9a44cbff3`.
  - Exactly one name in the game folder reads `mfc42.dll` when case is ignored, and it is spelled so.
  - At most one name reads `mfc42cd.dll` when case is ignored. If there is one, it is spelled `MFC42CD.DLL` and is the CD's by sha256.
- **Install also checks** that `bin/MFC42.DLL` exists. **Revert does not:** it works without any build of ours, and without an `MFC42CD.DLL`.
- If a check fails, the run stops with a message and the folder is untouched.
- **Order:** install writes `MFC42CD.DLL` first, then `mfc42.dll`. Revert restores `mfc42.dll` first, then removes `MFC42CD.DLL`. So a stop in between leaves a game that starts.

**The gates compare the right DLLs:**
- `hg2d_frames.sh` copies the source game for all three sides, and does not touch `shared` modules. Once ours is installed, the retail sides would hold it too. So in every comparison, whatever the source game holds: **both retail sides get `cd/mfc42.dll` as `mfc42.dll`, and `MFC42CD.DLL` is removed; our side gets our DLL and the CD copy.** With `HG2D_FRAMES_ONLY`, our side gets ours only if MFC42 is named; if not, it gets the CD's, like the retail sides. `HG2D_FRAMES_RETAIL_ONLY` stays as it is.
- Each side's loader log is checked right after its run, before anything is deleted. **What is expected follows from what that side was given:**
  - the CD's (retail sides, and our side when MFC42 is not selected): `mfc42.dll` from the copied game at `5F400000`, and no `MFC42CD.DLL`;
  - ours (our side when MFC42 is selected): `mfc42.dll` at `5F300000` and `MFC42CD.DLL` at `5F400000`, both from the copied game.
- The files' sha256 are checked too. A wrong or missing line fails the flight, and never counts as a match.
- The result of the check is printed, so it stays in the flight's `result.txt` when `frames_many.sh` deletes the logs.
- `main_dialogs.sh` and `flights_play.sh` do the same for their retail and our sides.

**Never:**
- Export an ordinal FS98 does not import, or change one's number.
- Touch the 24 harnesses that load `cd/mfc42.dll` by path.
- Change a pin, a baseline or an expected picture count to pass.

**Ask First:**
1. **Forwards or call thunks?** *Recommendation: forwards.* Thunks cannot serve the nine data exports. The cost: a call cannot be logged at this DLL.
2. **The CD copy's name.** *Recommendation: `MFC42CD.DLL`.*
3. **The epic's line "data and resources are generated at build time".** *Recommendation: drop it here; the forwarder needs neither.* For 2.8: `win32-retail` takes the resources at build time from the user's CD file, as SIMSUI does and Story 1.4 allows; native builds read them at run time (AD-26). *Codex agrees since its second review.*
4. **`shared` modules in the 74 flights.** *Recommendation: add only MFC42 here, and log SIMSUI in `deferred-work.md`*, so that a difference has one possible cause.
5. **Install by default at once?** *Recommendation: `shared-candidate` until the in-game gates pass, then `shared` in the same story.*
6. **The epic edit** in `epic-2-edit.md`: corrections, 2.3 to 2.8 in two slices each. *Recommendation: yes, before 2.2 starts.*

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Code Map

- **Trace:** `/media/steve/Data/openfs98/p21/trace.md` (section 3), ordinal table `mfc42-map.md`, trial in `trial/` (`fwd.def`, `fwd.c`, `try.c`, `logs/`).
- `src/platform/mfc/` -- new: `mfc42.def`, `mfc42.c`. The folder is the architecture's.
- `cmake/steps/all.cmake:385-401` -- SIMSUI's step: the pattern for the import library (`dlltool`) and the link.
- `tools/modules.txt` -- row `MFC42 shared mfc42.dll ../cd/mfc42.dll`; the last field is relative to `orig/`. Check it in a worktree, where `orig` is a link.
- `tools/modules_golden.txt` -- regenerate with `check_modules_ofs.py --update` and read the diff.
- `cmake/install_run.cmake` -- `do_english` checks and copies one file at a time today. The MFC42 checks go before both `each_entry` calls.
- `cmake/install.cmake:29` -- `ofs_revert` has no dependency on a build today; keep it so.
- `tools/hg2d_frames.sh:153-168` (copy), `:115-125` (`debug`: add `+loaddll`, also to a caller's `HG2D_FRAMES_WINEDEBUG`), `:237-300` (checks after a run). Exit 2 or more reads as NONDETERMINISTIC in `frames_many.sh`.
- `tools/frames_many.sh:68,77` -- deletes matching logs; its own exit code is 0 with NONDETERMINISTIC or FEW FRAMES flights, so the gate reads the counts.
- `tools/main_dialogs.sh:run`, `tools/flights_play.sh:43,64-68` -- the second does not take `shared-candidates-of`; add it, as the first has it.

## Tasks & Acceptance

**Execution:**
- [x] `src/platform/mfc/mfc42.def`, `mfc42.c`, `cmake/steps/all.cmake` -- build `bin/MFC42.DLL`.
- [x] `tools/check_mfc42.py` -- reads **the built DLL**: 240 exports without names, each a forward with the exact text `MFC42CD.#<n>` for its own number; one import, #1168; base, no dynamic base, no resources. Compares the numbers with the ten binaries' imports, `cd/mfc42.dll`'s exports and the table in `docs/modules/mfc42.md`; no double rows. Without `orig/` or `cd/` it exits non-zero and says what is missing. It has a self-test.
- [x] `tools/modules.txt`, `install_run.cmake`, `tools/check_mfc42_install.py` -- install, revert, and a test on a made-up game folder.
- [x] `hg2d_frames.sh`, `main_dialogs.sh`, `flights_play.sh` -- the sides and the loader check.
- [x] `tools/difftest/mfc42fwd.c` -- the trial's program, as test target `mfc42fwd-run`.
- [x] `docs/modules/mfc42.md` from `mfc42-map.md`; `docs/tools.md`, `docs/building.md`, `docs/architecture.md`, `deferred-work.md`.

**Acceptance Criteria:**
- Given the built DLL, when `check_mfc42.py` runs, then it passes. Its self-test builds DLLs with a forward to a wrong number, a missing row, a doubled row and a named export, and each fails.
- Given a private prefix, when `mfc42fwd-run` runs, then all checks pass: 240 addresses equal the CD copy's, SIMSUI and the eight English DLLs bind through the forwards, a string resource loads, a window is created and destroyed, and a throw arrives with `.PAVCException@@`.
- Given a game folder, when install runs twice and revert twice, then the first and second give the same files, and revert gives the starting files back, apart from `.orig` copies.
- Given each of these, when install runs, then it fails and no file has changed: `cd/mfc42.dll` missing; one byte of it wrong; `bin/MFC42.DLL` missing; a foreign `MFC42CD.DLL`; the CD's DLL under the name `mfc42cd.dll`; both `MFC42CD.DLL` and `mfc42cd.dll`; both `mfc42.dll` and `MFC42.DLL`. Given a stop between the two copies, then the folder holds a working pair or the CD's DLL alone, and the next install completes.
- Given an installed game and no `bin/MFC42.DLL`, when revert runs, then it succeeds. Given `cd/mfc42.dll` missing or wrong, or one of the bad names above, when revert runs, then it fails and no file has changed.
- Given the 74 flights with ours **already installed** in the source game, then `summary.txt` has 74 lines, all `match`, none FEW FRAMES, and each `result.txt` shows the loader check of its three sides passed.
- Given a retail side with our DLL, or our side with the CD's alone, when one flight runs, then it fails by the loader check. Both are tried once. Given ours installed in the source game and `HG2D_FRAMES_ONLY=UTIL`, when one flight runs, then all three sides pass the check with the CD's DLL alone.
- Given `main-dialogs` and `flights-play`, then both pass against their baselines, with the same loader check. The retail EXE and our HOST are each started once with ours.
- Given the build, then the sha256 of every other file in `bin/` is the same before and after.

## Implementation Notes

- 2026-12-23. The row in `tools/modules.txt` was `shared-candidate` (Ask First 5) until the in-game runs below had passed; it is `shared` now.
- **Decided (2026-12-23, user):** `setarch -R` for the game launch in `hg2d_frames.sh`, `main_dialogs.sh` and `flights_play.sh`, on both sides alike and on by default. `FS98_RANDOM_ADDRESSES=1` leaves the addresses random. The loader check is unchanged, and a failed one is not flown again. What the fixed mode can hide is in `docs/tools.md`.
- The sides and the loader check are one helper, `tools/mfc42_sides.py` (`place`, `check`, `--self-test`), which all three game drivers call.
- The linker refuses a `.def` that gives one number to two names, so that broken DLL never exists; `check_mfc42.py --self-test` checks the refusal. It merges a row that is repeated exactly, and the DLL is then right. The doubled row that does build is a second number for the same forward.
- A flight that fails the loader check is WRONG-MFC42: `hg2d_frames.sh` exits 3, `frames_many.sh` does not fly it again and exits 1.
- Install and revert refuse a `mfc42.dll`, `.orig` or `MFC42CD.DLL` that is not the CD's or ours. Install keeps the sha256 of our builds in `mfc42.dll.openfs98-sha256`, because a build's hash changes each time.
- Ours without its `MFC42CD.DLL`: install refuses, revert repairs, since the frozen block says revert works without an `MFC42CD.DLL`.
- `bin/` before and after: the base tree was built, the change applied and built again in the same folder. Only the MFC42 step ran, and all 1,086 other files kept their raw sha256. (A clean rebuild also gives new PE timestamps, so there the raw hashes of 180 files differ.) The criterion holds for every file but the test driver `fsdialogs.exe`, whose source this story changed later (the wait for settled windows).
- **Final runs, 2026-12-23**, all with `bin/MFC42.DLL` 03086f0e:
  - 74 flights in one run: 74 lines, 74 matches, none FEW FRAMES, 222 of 222 loader checks. ANTILLES, STKITTS and THAMES matched on the driver's own second try without sound.
  - One flight (STGEORGE) with random addresses: match.
  - `main-dialogs`: PASS, 41 of 47 (cancel) and 40 of 47 (OK) pictures identical, baseline 39-41.
  - `flights-play`: PASS twice, the adventure's radios the same in both retail runs. A Direct3D flight (PARIS, 900 passes): PASS.
  - After the third review's fixes: `main-dialogs` PASS (39 and 39 of 47), `flights-play` PASS, `tools/host_runtime_ui.sh` PASS (0 differing pixels).
  - The 74 flights, the random one and Direct3D were not flown again after that. What they use has the same sha256 as then: `hg2d_frames.sh`, `mfc42_sides.py`, `modules.sh`, all of `bin/` but `fsdialogs.exe`, and the installed game except the heading line in `mfc42.dll.openfs98-sha256`.
- **Failures on the way**, none caused by our DLL:
  - The CD's MFC42 at 005E0000 instead of 5F400000 (LSVHIGH retail-a, one `flights-play` ours-2): Linux had put the `wine` loader or its heap there. A probe caught that in 4 of 500 starts, and in 0 of 200 with `setarch -R`.
  - STKITTS retail-b was killed at exit (137) in the first 74-flight run.
  - `flights-play`, COM 1 in `DriveAdventure.STN` (record 0x6c): the adventure retunes from 121.05 to 118.70 just when the driver paused, on retail too. The pause is now 60 s, and `stn_compare.py --agree` makes a run INCONCLUSIVE if the two retail runs differ there.
  - `main-dialogs`, one dialog more after an OK and Display options' pages in another order: `fsdialogs.c` listed the windows while the game was still busy, on retail and ours, with fixed and random addresses. It now waits until the game answers and its windows settle. It was known since 2026-11-23 (`deferred-work.md`).

## Spec Change Log

- 2026-12-22, before approval: rewritten after the Codex review. Baseline sides restored explicitly, loader check kept, checker on the built DLL, install checks first and its failures tested, resource rule split by build. First version: `draft1/`.
- 2026-12-22, before approval, second Codex review: one name for the CD copy whatever the case; revert has its own checks; the loader check follows the module selection. Second version: `draft2/`.

## Review Triage Log

- 2026-12-22, Codex on the draft: findings 4, 6, 7, 12, 13 accepted; see `triage.md`.
- 2026-12-22, second review: 7 and one new finding accepted; see `triage.md`.
- 2026-12-23, Codex on the code: six findings, all accepted and fixed (install and revert of unknown files, damaged builds, file identity in the loader check, its exit status, the DLL's headers, raw hashes of `bin/`).
- 2026-12-23, Codex on the code, second review: four findings, all accepted and fixed (guessable temporary names in install, image size, sections and data directories in `check_mfc42.py`, the adventure's radios in `stn_compare.py`, the 74 flights in one run).
- 2026-12-23, Codex on the code, third review: five findings. Fixed: a user's file under the hash record's name, import tables in `check_mfc42.py`, `fsdialogs.c` going on after its wait timed out and hiding dialogs that passed meanwhile, `--agree` on a live record. Deferred: the other modules' install and revert, which are older than this story (`deferred-work.md`).

## Verification

**Commands:**
- `cmake --build build/win32-retail` -- expected: `bin/MFC42.DLL`; hashes of all else unchanged
- `python3 -B tools/check_mfc42.py`, `python3 -B tools/check_mfc42.py --self-test` -- expected: 240 ordinals; every broken DLL caught
- `python3 -B tools/check_mfc42_install.py`, `python3 -B tools/check_modules_ofs.py` -- expected: pass
- `tools/ofs mfc42fwd-run` -- expected: 0 failures
- `tools/ofs main-dialogs`, `tools/ofs flights-play` -- expected: PASS
- `FRAMES_MANY_OUT=<run folder> tools/frames_many.sh -` (all ours against all retail, 900 passes, no input) -- expected: `74 match, 0 differ, 0 nondeterministic, 0 did not run, of 74`, no FEW FRAMES, 74 passed loader checks
- `HG2D_FRAMES_ONLY=UTIL FRAMES_MANY_OUT=<run folder> tools/frames_many.sh - STGEORGE` -- expected: match; the loader check shows the CD's DLL on all three sides
- `git diff --check` -- expected: clean
