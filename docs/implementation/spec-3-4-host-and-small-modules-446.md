---
title: 'Story 3.4: the host EXE and seven modules behave as 6.10.446'
type: 'feature'
created: '2026-12-23'
status: 'ready-for-dev'
baseline_commit: 'main after Stories 3.2 and 3.3 (traced at 88c8b5e)'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/method.md', '{project-root}/OpenFS98/docs/implementation/spec-3-3-harnesses-against-446.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** After Story 3.2 the 446 build has 446's layout and data, but 418's behaviour. In the host and in MAIN, PANELS, G3D, FE, SOUND, ADVDRV and WINMSG the patch changed 56 functions and added 11. Two of the 56 do the same as before (`kb_window`, `host_1b4`).

**Approach:** Port each change into the one source tree, inside `#if FS98_VERSION == 446`, next to the 418 lines it replaces. Compare with retail 446. Close the obligations that Story 3.3 gave to this story.

Every change is described in a companion file in `/media/steve/Data/openfs98/p34/`: `deltas-host.md`, `deltas-main.md`, `deltas-g3d.md`, `deltas-small.md`. The cases and breaks are in `coverage-and-breaks.md`. All of it was read from the two retail files. **Nothing has been run.** Where retail 446 and a companion file disagree, retail is right, and the file is corrected.

## Boundaries & Constraints

**Always:**
- **418 is frozen.** Its build is byte-identical, under Story 3.2's masks. Its baselines do not change.
- One tree. `#if` per function, or around the few lines that differ. Addresses in the source are 418's.
- **Exactly retail 446,** its mistakes included. A mistake is kept, marked `RETAIL BUG (kept)` in the 446 branch, and logged once a case shows it.
- **Registers:** what retail leaves in ecx and edx, and in eax where a function returns nothing, is compared for every Linkage slot, CHAIN callback and host service (Story 1.9's rule).
- **Functions that run in every scenario first,** in each slice.
- **Each real change has a case that runs it, and a break that is caught.** A new branch no scenario reaches gets a directed case. The only exception is the one asked for in Ask First 3.
- **An open delta leaves `tools/open_deltas_446.tsv`** only when its comparison passed. The scenarios are then classified again, as Story 3.3 says.
- **A module lands only when every harness that loads it has its unported 446 baseline** (table under "Slices"). Writing and testing in a worktree may start before.
- **Counts:** every target runs with at least the count `docs/tools.md` gives it. A module's own harness also runs at N=20000, as the epic asks. `docs/tools.md` has 3,000 for `panelsdiff-run`; here it runs both.
- **A slice is done** when, at those counts:
  - every obligation assigned to its modules is closed, and its deltas are off the open list;
  - no clean scenario differs, in any harness of its table;
  - the scenarios that are still mixed, because of a delta of **another** slice or story, equal their approved baseline;
  - its directed cases pass.

  CONTROLS, HG2D, MULTIP and the four gauges keep open deltas until Stories 3.5 to 3.8, so `controlsdiff`, `demodiff`, `multipdiff` and the gauge runs may still have mixed scenarios. So may `maindiff` until 3.4e, since it loads our G3D. **The epic's "0 differ over the module's whole baseline" is met when the last delta that such a harness runs is ported.** A module whose own harness runs only its own deltas meets it in its slice.

**Ask First:**
1. **Split into five runs?** *Recommendation: yes,* as below. Each needs other harnesses, and only G3D must wait for Epic 1.
2. **May code be written before Story 3.3 is done?** *Recommendation: only in a separate worktree, after the module's part of Story 3.2, and landed only when every harness that loads the module has its unported 446 baseline.* The baseline must show the unported state. Before 3.2b and 3.2c there is no 446 build to write into.
3. **An exception to "a break in each delta is caught" for two functions?** In `kb_window` two reads and in `host_1b4` the factors of a product are exchanged. No result, call or register that a caller sees differs, so no break can be caught. *Recommendation: yes, for these two by name.* They get no `#if`, are compared at 446 like unchanged functions, and are listed as equivalent. `init_instance` is no such case: it is ported.
4. **How to test two-byte text and the two missing strings?** *Recommendation: replace `CharNextA`, `CharPrevA`, the table from `__p__pctype` and the string loader in both images, the same way for both sides.* A Japanese locale under Wine would test Wine too, and cannot run beside other jobs.
5. **Port the changes that the English game never reaches** (strings 0xc000 and 0xc001, two-byte text, the four `& 8` tests)? *Recommendation: yes.* "Equal to 446" would otherwise have exceptions. It is about 60 lines.
6. **Correct the tables before 3.3a?** `table-fixes.patch` corrects ten rows and adds one: the texture ageing callback 446 0x20700324. *Recommendation: yes.* 3.3's recorder and obligations use these rows.
7. **When to log the new retail bugs?** *Recommendation: in the slice that shows them.* Story 3.4's criterion in the epic asks for it. Story 3.9 then reviews the whole register. The twelve candidates are in `retail-bug-candidates.md`.
8. **Run the part of 3.3d that tests PANELS with gauges early** (`gauges-panels`, `all-gauges-panels`, `gauges-panels-run`)? *Recommendation: yes, right after 3.3a.* These runs do not load G3D. If they wait for the open G3D slices with the rest of 3.3d, PANELS and HOST must wait too.

**Never:**
- Fix a retail bug, or carry a 446 change into the 418 build.
- Change a comparison, a pin, or the mixed baseline to make a run pass.
- Count a change as verified because the code looks right.
- Port CONTROLS, HG2D, MULTIP or a gauge (Stories 3.5 to 3.8).
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-23, user):** approved at Checkpoint 1, with every Ask First recommendation above, and with the reading that the epic's "0 differ over the module's whole baseline" is met when the last delta its harness runs is ported.

</frozen-after-approval>

## The changes

"Always" means that nearly every scenario runs it.

**ADVDRV: 6 functions**

| Function | Change | Always |
| --- | --- | --- |
| `adv_deinit` | no longer stops the program or frees its code and events | yes |
| `on_message` | message 0x37 stops the program | |
| `op_position` | altitude goes through the slew step; parking brake on at altitude 0 | |
| `op_restart` | clears the program's variables | |
| `text` | strips trailing zeros | often |
| `w_visibility` | keeps the fraction; limit 50 | |

**PANELS: 2**

| Function | Change | Always |
| --- | --- | --- |
| `gauge_load` | refuses a gauge newer than 0x262 | yes, the old path |
| `panel_walk_redraw` | refreshes the palette first | yes |

**SOUND: 2**

| Function | Change | Always |
| --- | --- | --- |
| `snd_frame` | once per frame number | yes |
| `snd_crash` | also ends the crash when no voice loads | |

**WINMSG: 1**

| Function | Change | Always |
| --- | --- | --- |
| `winmsg_init` | height measured from the font | yes |

**FE: 6**

| Function | Change | Always |
| --- | --- | --- |
| `fe_init`, `fe_deinit` | world file from `/VIS:` or the CFG; saved there | yes |
| `gate` | larger reception volumes | navaid lookups |
| `slope_gate` | glide slope from farther below; distance limit | |
| `fe_library` | the warning can be skipped; answer exactly 2 | Library |
| `fe_lib_choose_world` | only on a new name; asks for a rebuild | |

**MAIN: 9, and 1 new**

| Function | Change | Always |
| --- | --- | --- |
| `kb_trim`, `kb_field`, new character copy | two-byte characters whole | `kneeboard` |
| `clock_load`, `clock_apply` | season turned in the south | `clockdlg` |
| `en_apply` | keeps the prop setting | `engines` |
| `lb_write` | meant to drop half a character | `logbook` |
| `main_start` | a menu item replaced, if string 0xc000 is "1" | `start` |
| `radio_mask` | larger volumes | `radios` |
| `kb_window` | equivalent | |

**HOST: 16, and 5 new**

| Function | Change | Always |
| --- | --- | --- |
| divide filter, new x87 repair | x87 exceptions masked and continued | |
| new device list, `device_create`, `read_display`, `host_display_devices` | secondary DirectX devices | |
| `host_318` | charset and weight from the string; style bit 2 | |
| `host_1c4` | axes from the capability bits | |
| `host_208` | flags kept if string 0xc001 is "1"; **other eax always** | each call |
| `host_2d0` | volume for every voice | |
| `sound_setup` | mono, 11025 Hz | |
| `draw_cursor`, `begin_frame` | nothing while the mouse is the yoke | |
| `full_screen_on` | one kind of driver is not moved | |
| `startup`, `host_184`, new separator cut | paths by characters, not bytes | each call |
| `init_instance` | asks for two display values in the other order | `hostrtdiff` |
| `host_1b4` | equivalent | |

**G3D: 14, and 5 new**

| Function | Change | Always |
| --- | --- | --- |
| `init_textures`, `deinit_textures`, `age_textures`, new callback 0x20700324 | ageing on list 5, once per frame number | yes |
| `texture_slot`, `texture_reload` | release now, load later; the old temporary is left alone | |
| `op_st_facet`, `op_shaded_facet`, four new helpers | shaded drawing when the texture is missing | |
| `op_tile`, `tile_kind_name` | rolling hills have no texture | |
| `op_shadow_run` | no longer tests the scene mode | |
| four fast triangle and quad routines | one more test of bit 3 | |

`eval_int` (ADVDRV) only lost a caller. Constants, strings, buffers and tile programs come with Story 3.2; this story proves them by behaviour.

## Slices

| Slice | Content | New C, about | Needs to start |
| --- | --- | --- | --- |
| 3.4a | ADVDRV, PANELS | 60 lines, and 350 of cases and breaks | 3.2b |
| 3.4b | SOUND, WINMSG, FE | 60, and 400 | 3.2b |
| 3.4c | MAIN | 60, and 300 | 3.2b |
| 3.4d | HOST | 130, and 350 | 3.2c |
| 3.4e | G3D | 140, and 350 | 3.2c, and Epic 1's g2r2, g2w1, g2w3, g2w4 |

**Before a module lands,** these harnesses must have their 446 baseline, and after it they run again. "Ours" loads or links our code, so the port can change its result. "Retail" reads only retail's file, so the port cannot change it; it must still pass at 446.

| Module | Ours | Retail |
| --- | --- | --- |
| ADVDRV | `advdrvdiff` (3.3a) | |
| PANELS | `panelsdiff` (3.3a); `gauges-panels`, `all-gauges-panels`, `gauges-panels-run` (3.3d, see Ask First 8); `panelsunit` (3.3a) | |
| SOUND | `sounddiff` (3.3b) | |
| WINMSG | `winmsgdiff` (3.3b) | |
| FE | `fediff`, `fesldiff`, `fegriddiff`, `facildiff-fe` (3.3b) | `facildiff`, `landmediff` (3.3b) |
| MAIN | `maindiff`, all suites (3.3c) | |
| HOST | `hostdiff`, `hostrtdiff`, `dividediff` (3.3c). Those that link our divide filter: `advdrvdiff`, `panelsdiff`, `panelsunit` (3.3a), `boosterdiff`, `demodiff` (3.3b), `dynamicdiff` (in no slice of 3.3 yet, see `for-3-3.md`), the three gauge runs of PANELS (3.3d) | `acontaindiff`, `sounddiff`, `controlsdiff` (3.3b) read the EXE |
| G3D | `g3ddiff`, `g3ddiff-meshc` (3.3d), `maindiff` (3.3c) | `g3dmeshdiff` (3.3d), `multipdiff` and `multipdiff-native` (3.3b, see `for-3-3.md`) |

- Sizes are estimates.
- **a, b, c and d may run side by side,** each in its own worktree and prefix. They share no source file. They share the two lists of Story 3.3, so they land one at a time.
- No slice needs another one's code. WINMSG calls host +0x318, ADVDRV uses MAIN's slew step, PANELS uses HG2D +0x64: all three exist with the same arguments in 418.
- **e is last.** The Epic 1 slices rewrite the same functions; porting first means doing it twice. `op_shadow_run` alone is ready (g2p is done), but is too small for its own run.
- **What can start now:** the table corrections (Ask First 6), and the design of the directed cases. Nothing else.

## Code Map

- `src/advdrv/advdrv.c` 642, 888, 1432, 1522, 1655, 3395, 3964.
- `src/panels/panels.c` 1431, 3881. `src/sound/sound.c` 1324, 1767. `src/winmsg/winmsg.c` 627.
- `src/fe/fe.c` 3620, 3688, 4732, 4744. `src/fe/fe_library.c` 1122, 1132.
- `src/main/` `main_kneeboard.inc` 23, 46, 73; `main_clockdlg.inc` 513, 539; `main_engines.inc` 458; `main_logbook.inc` 641; `main_start.inc` 553; `main_radios.inc` 214.
- `src/host/host.c` 1035, 1091, 2443, 2636, 3825, 4181, 4642. `src/host/runtime/` `host_rt_main.c` 85, 387; `host_rt_display.c` 62; `host_rt_misc.c` 183; `host_rt_divide.c` 38; `host_rt_cursor.c` 69; `host_rt_fullscreen.c` 49; `host_rt_ddraw.c` 94; `host_rt_config.c` 49.
- `src/g3d/g3d.c` 3637, 3673, 4305, 4330, 5050, 5075, 5183, 7398, 8673, 8710, 12795, 13123, 14423, 14741, 14774. The numbers move with Epic 1.
- **Reuse:** `host_184` and `host_188` in `startup`; `crt_sprintf`; `palette_force_body` behind HG2D +0x64; `shaded_first`, `_next` and `_close` for the four G3D helpers.
- `tools/panels_breaks.py`, `winmsg_breaks.py`, `main_breaks.py`, `host_breaks.py`, `host_rt_breaks.py`, `g3d_breaks.py` exist. **SOUND and FE have no runner in the tree.** ADVDRV has `#if BREAK==N` and `advdrv-break`, which counts a crash as caught. All three get a runner after `winmsg_breaks.py`: one table of text replacements, strict verdicts.
- Listings, both versions side by side: `/media/steve/Data/openfs98/p34/dis/<MODULE>/`.

## Tasks & Acceptance

**Each slice**
- [ ] Before any code: count at N=200, then at the full count, which new branches retail 446 runs. A branch with no hit gets the directed case named in `coverage-and-breaks.md`.
- [ ] Port the functions marked "always". Rerun, classify again. Then the others, one at a time.
- [ ] Read the registers at each exit of the slots, callbacks and services, and compare them.
- [ ] Mark and log the retail bugs that a case shows. Leave the marks of ADV-8, SND-7, MAIN-26 and HOST-23 in the 418 branch only. 3.4d adds to HOST-23's register entry that 446 fixes it; the other three say so already.
- [ ] Take the ported deltas off the list, close the obligations with their run, commit list and baseline changes together (the user commits).
- [ ] The 446 line of each harness in `docs/tools.md`; the state in `docs/modules/<name>.md`.

**3.4a**
- [ ] The six ADVDRV changes, the two PANELS changes, `tools/advdrv_breaks.py`.

**3.4b**
- [ ] SOUND: eax on the early exit is GLOBAL's address. The harness must also repeat a frame word; today it always advances it.
- [ ] WINMSG: the host stub gives several heights and a top that is not 0.
- [ ] FE: the six changes. `tools/sound_breaks.py`, `tools/fe_breaks.py`.

**3.4c**
- [ ] MAIN's nine changes and the helper, with the new import `__p__pctype`.

**3.4d**
- [ ] The filter: x87 codes 0xc000008d to 0xc0000093, integer codes 0xc0000094 and 0xc0000095, nothing else.
- [ ] `init_instance`: the order of the two calls.
- [ ] `host_1c4`: ecx is the narrowed mask on success, edx the last axis or the block + 0xcc; each error exit keeps its own registers.
- [ ] `host_208`: each state of string 0xc001 in a fresh process.
- [ ] The device list, with `DirectDrawEnumerateExA` present and absent.
- [ ] The other changes of `deltas-host.md`.

**3.4e**
- [ ] First compare `deltas-g3d.md` with the source as Epic 1 left it, and correct lines and names.
- [ ] The texture functions together, since they share the slot table and the word 0x206ff8a0. Then the shaded facets, the tiles, the shadow, the four tests.
- [ ] The one-vertex facet, in its two forms, software rendering, bounded by a page without access whose address is compared (`coverage-and-breaks.md`).

**Acceptance Criteria**, each with the break that must be caught. The full list is in `coverage-and-breaks.md`:

| Delta | Must fail when |
| --- | --- |
| `adv_deinit`; message 0x37 | `stop()` stays in; `A_DONE` is not set |
| `op_position`; `op_restart` | altitude at +0x570; brake test on all 48 bits; variables not cleared |
| `text`; `w_visibility` | one zero too many; the point stays; converted before multiplied; no limit |
| `gauge_load`; `panel_walk_redraw` | `>=` for `>`; no palette refresh |
| `snd_frame`; `snd_crash` | no frame test; eax 0 on the early exit; the old skip |
| `winmsg_init` | constant height; top not subtracted |
| `fe_init`, `fe_deinit` | `/VIS x` taken as `/VIS:x`; always written |
| `gate`, `slope_gate`, `radio_mask` | any one constant is 418's |
| `fe_library`, `fe_lib_choose_world` | `& 2`; no rebuild bit |
| character copy | one byte of two copied |
| season; `en_apply` | latitude 0 counts as south; prop setting not restored |
| `lb_write`; `main_start` | the test is left out; the submenu pointer stays |
| the filter | one code at either end of a range goes the wrong way; the mask misses one exception |
| device list | flags 0; no fallback |
| `host_318`, `host_1c4`, `host_208`, `host_2d0` | weight 700; one capability bit missing; ecx not narrowed; edx not the block + 0xcc without an axis; old eax; volume only for playing voices |
| `init_instance` | the old order of the two calls |
| cursor; `full_screen_on`; `sound_setup`; `startup`; `host_184` | the test is left out; old defaults; no "\"; cut inside a character |
| texture ageing | no frame test; ageing in list 1 |
| `texture_slot`; `texture_reload` | reloads at once; the old write of 0x206ff8a0 is left in |
| shaded facets | goes on into the textured path; `op_shaded_facet`'s skip sign-extended; `op_st_facet`'s product in 16 bits (count 0x2aab); a 16-bit counter with one vertex |
| tiles | limit 0xc; word not cleared; 0x206f917c tested as 32 bits |
| shadow; four `& 8` tests | the old test; any one left out |

- **418:** every file equal under the masks; every 418 baseline equal.
- **446:** as "A slice is done" says: no clean scenario differs, the remaining mixed ones equal their approved baseline, no obligation of the slice is open, every directed case passes. None may be mixed because of this slice's own deltas.
- **Break verdicts** as in Story 3.3: a crash, a hang or a selection that already differs is not "caught".

## Verification

| Slice | Target and count |
| --- | --- |
| 3.4a | `advdrvdiff-run` 20000, `panelsdiff-run` 3000 and 20000 (about 100 minutes; its limit is 7200 s), `panelsunit-run` 20000, `gauges-panels` 1000, `all-gauges-panels` 1000, `gauges-panels-run` 1000 |
| 3.4b | `sounddiff-run`, `winmsgdiff-run`, `fediff-run`, `fesldiff-run`, `landmediff-run` 20000; `fegriddiff-run` as it is, 7,742,499 comparisons; `facildiff-run` 20000 queries and 10000 dialogs; `facildiff-fe-run` 2000 and 2000 |
| 3.4c | `maindiff-run` 20000 for each suite, or its own count in `docs/tools.md` |
| 3.4d | `hostdiff-run`, `hostrtdiff-run`, `dividediff-run`, `acontaindiff-run`, `boosterdiff-run`, `demodiff-run`, `dynamicdiff-run`, `advdrvdiff-run`, `sounddiff-run`, `controlsdiff-run` 20000 (`CONTROLS_TIMEOUT=9000`); `panelsunit-run` 20000; `panelsdiff-run` 3000 and the three gauge runs 1000 |
| 3.4e | `g3ddiff-run`, `g3ddiff-meshc-run` 20000; `g3dmeshdiff-run` 100,000 polygons; `maindiff-run` as in 3.4c; `multipdiff-run` and `multipdiff-native-run` 20000 per suite |

- `hostrtdiff-run`, `dividediff-run`, `hostdiff-run`, `panelsdiff-run` and `panelsunit-run` have small defaults: give N.
- The break runners of each slice at their documented counts.
- N=200 first, then the count above. The 418 identity check after each slice.
- **In the game,** after all five and in a private prefix: one flight under 446. No frame claim; that is Story 3.10.

**Known limits.**
- This is a static reading. Which scenarios reach which new branch was read from the harness sources, not counted.
- The harness gaps of Story 3.3 are in `for-3-3.md`.
- The x87 repair and the device list are compared with models, not with a real fault in the game or a second card.
