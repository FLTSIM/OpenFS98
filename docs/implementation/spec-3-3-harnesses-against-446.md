---
title: 'Story 3.3: every harness runs against retail 446, and names what it could not prove'
type: 'test'
created: '2026-12-22'
status: 'ready-for-dev'
baseline_commit: 'main after Story 3.2 (traced at 7272b5a8b2563baebfe80bbd424c555af47c43e8)'
route: 'dispatch'
review_loop_iteration: 2
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/method.md', '{project-root}/OpenFS98/docs/tools.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** The harnesses hold about 2,200 retail addresses, all of 418. And a plain run against retail 446 differs in nearly every scenario, because the patch changed functions that run each time. Mistakes in functions the patch did **not** change would be hidden among those differences.

**Approach:**
- In a 446 checkout `orig/` is the 446 tree. Harness addresses go through Story 3.2's map.
- Each scenario records which retail functions it ran. This is a **diagnostic**. It never makes a difference acceptable.
- An unchanged function is proved only by a scenario that ran no changed function and matched, or by a directed comparison. Every other unchanged function becomes a **named, open obligation**. A later story must close it.

Trace and inventories: `/media/steve/Data/openfs98/p32/` (`trace.md` section 5, `inventory/`).

## Boundaries & Constraints

**Always:**
- **418 results do not change:** same scenarios, same totals, 0 differ.
- **Three outcomes for a scenario:**
  - *Clean:* it ran no function with an open delta. It must match, or the run fails.
  - *Mixed:* it ran one. **Every** differing observation is recorded, not only the first: scenario, place in the scenario, and both values after the harness's own normalising (a digest for large ones). So are the open deltas that ran. What could not be compared after an earlier failure is recorded as **untested**. This list is a committed baseline. **Any change to it fails the run,** also a difference that goes away.
  - *Not run:* named, with the reason.
- **The open deltas are a current list,** `tools/open_deltas_446.tsv`. It starts as Story 3.1b's table. A delta leaves it when its port is verified. Then the scenarios are classified again, mixed ones become clean, and the change of the baseline is committed with the run that caused it.
- **Three states for an unchanged function:** *proved* (seen in a clean scenario that matched, or by a directed comparison), *open* (only seen in mixed ones), *not reached*. Open and not reached are listed by name.
- **A proof holds for the case that ran, no more.** It names its run, scenario and N. A function proved in one scenario stays an open case in the mixed ones that also run it, until they are clean. Functions seen at N=200 are not proved at 20000.
- **An obligation closes in one of two ways:** a directed comparison with equal input, compared output, side effects and registers; or a rerun after the changed functions are ported, when the scenario is clean. One full rerun of a module may close many. Nothing else closes one.
- **A story from 3.4 to 3.8 is not done while an obligation assigned to it is open.** A module's last gate is its whole 446 baseline at N=20000 with 0 differ, and the named directed cases that baseline does not reach.
- **3.3 proves no more than 418 did.** A function that the 418 harness does not reach is *not reached*, inherits the 418 limit by name, and is no obligation unless the patch touches what it uses.
- **The list of changed functions is Story 3.1b's reviewed table,** with added functions and changed references. Not the matcher's raw output.
- Loaded addresses, not preferred ones: at 446 UTIL and SOUND are both linked at `0x208e0000`.
- Companions are the same version.
- A harness keeps its 418 result only if **all** its inputs are the same files (`inventory/harness-inputs.md`).

**Ask First:**
1. **Replace the epic's criterion?** It asks that changed functions be "the only differences" before any is ported. *Recommendation: replace it with the rules above, and add "no open obligation" and the module's last gate to Stories 3.4 to 3.8.*
2. **May 3.3 close with obligations open?** *Recommendation: yes, if each has a name, a reason and a story.* WINMSG, SOUND, FE and ADVDRV may start with every function open, since a changed function probably runs in each scenario.
3. **Port the always-run functions first?** *Recommendation: yes, as the first step of 3.4.* It closes the most obligations.
4. **Break suites at 446?** *Recommendation: a break in a proved function can score now, but only in a selection that itself passes with 0 differ and runs the broken place. The others wait for their story.* Every adapted runner gets the verdict tests below now.
5. **The unresolved harness addresses?** *Recommendation: port them all but three.* Only three have no counterpart; the other eight are not addresses to look up (`inventory/unresolved-addresses.md`).
6. **Rerun which unpatched harnesses?** *Recommendation: those with a changed input:* `facildiff`, `facildiff-fe`, `landmediff` (FE), `demodiff` (CONTROLS), `acontaindiff`, `boosterdiff` (the EXE).
7. **Split into four runs?** *Recommendation: yes*, as below.

**Never:**
- Accept a difference because a changed function ran.
- Weaken a comparison, or leave a scenario out without its name in the output.
- Port a delta to make a run pass.
- Edit a 418 baseline, `AGENTS.md`, stage or commit.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Slices

| Slice | Content | Size |
| --- | --- | --- |
| 3.3a | the recorder, the two lists, their checker, the target list; proved on `panelsdiff` and `panelsunit` (most addresses, coverage breakpoints already) and `advdrvdiff` (divide repair) | about 350 lines |
| 3.3b | `winmsgdiff`, `sounddiff`, `fediff`, `fesldiff`, `fegriddiff`, `facildiff`, `facildiff-fe`, `landmediff`, `controlsdiff`, `demodiff`, `acontaindiff`, `boosterdiff`, `multipdiff` | about 300 lines |
| 3.3c | `maindiff`, `hostdiff`, `hostrtdiff`, `dividediff` | about 200 lines |
| 3.3d | `g3ddiff`, `g3dmeshdiff`, `hg2ddiff`, `hg2dmodeldiff`, `data-images` and the table checks; gauges: `gauges-check`, `gaugesdiff`; gauges with PANELS: `gauges-panels`, `all-gauges-panels`, `gauges-panels-run`; in the game: `gauges-game-run`, `suction-game-run` | about 350 lines |

3.3a first, then `gauges-panels`, `all-gauges-panels` and `gauges-panels-run`: they do not load G3D (user, 2026-12-23, with Story 3.4). Then 3.3b and 3.3c may run together, each from a frozen tree in its own prefix. 3.3d waits for the open G3D slices. Sizes are estimates. `inventory/harness-inputs.md` gives a slice for every target.

## Code Map

- `tools/difftest/panelsdiff.c`, `panels_funcs.inc` -- stops at function addresses today: the model for the recorder.
- `maindiff.c:68` `RETAIL_BASE`, `:8485` G3D's return address `0x37a2`, `:8215` G3D's path.
- `hg2d_draw_suite.inc:51-200`, `:255-331`, `:408-418` -- divide repairs. At `0x2079d2cf` (418 `0x2078d638`) the divisor is ESI, not EDI.
- `hg2ddiff.c` -- insists on `0x20730000`; pointer masks with `0x20792000u`.
- `dividediff.c:34` -- at 446 the repair is `0x411a20`, called from `0x4121d0`. The map gives `0x4121d0`, the new entry, so this harness must name `0x411a20` itself. `:437` has fixed expected values.
- `fediff.c:45` -- critical section, +0x1734, now +0x1847.
- Image sizes: `hostdiff.c:34`, `hostrtdiff.c:33`, `g3ddiff.c:76`, `hg2ddiff.c:17`, `winmsgdiff.c:64`.

## Tasks & Acceptance

**3.3a**
- [ ] `tools/difftest/ran446.h`: one-shot breakpoints on the starts of retail's functions, and on entries reached by jump. One hit per scenario. Hits belong to the module they were loaded for. It compiles to nothing at 418.
- [ ] It works beside the harness's exception handlers, across scenario resets, and with companions loaded.
- [ ] If state survives a mixed scenario, later ones are mixed until the next reset.
- [ ] `tools/obligations_446.tsv`: module, function, state, scenario or reason, open deltas that ran, story; and for a proof its run, scenario and N. The checker fails on an unlisted open function, a listed one that no longer is open, a proof without a run, a proof whose scenario runs an open delta, and a story marked done with rows left.
- [ ] The harness goes on after a difference where it can. Where it cannot, it writes how many observations of the scenario were untested.
- [ ] The target list: every harness target of the frozen tree after Epic 1 has a slice and a run, or a reason why its 418 result holds (all inputs the same files). A target in neither fails the checker.
- [ ] Measure the cost at N=200 before full runs. If breakpoints on all functions are too slow, stop at all of them at N=200, and only at the changed ones at full N. Then the full run decides clean or mixed, but proves a function only for the N=200 scenarios. The file says N=200 for it.

**3.3b to 3.3d**
- [ ] Addresses, sizes and bases from the map's header. Baseline of mixed differences. A 446 line in `docs/tools.md`.
- [ ] One **directed witness** for each stretch of the map that moved differently (about 25 in all): retail 446 writes a value through a known function, and the harness finds it at the mapped address.

**Found while tracing Story 3.4** (`/media/steve/Data/openfs98/p34/for-3-3.md`): what retail 446 calls that the harnesses do not have yet. Read from the sources and the retail files, not run.

**3.3a**
- [ ] The recorder knows 446 `0x20700324` (G3D, texture ageing, CHAIN list 5) as a function of its own. The matcher does not start one there. Apply `p34/table-fixes.patch` first, which adds its row.
- [ ] The target list gets `dynamicdiff-run`. It reads no patched retail file, but links our `src/host/runtime/host_rt_divide.c`, as do `advdrvdiff`, `boosterdiff`, `demodiff`, `panelsdiff`, `panelsunit` and the PANELS runs with gauges. So its result can change with Story 3.4's host slice. The list was made from file names in the recipes; linked sources belong in it too.
- [ ] `gauges-panels`, `all-gauges-panels` and `gauges-panels-run` run directly after 3.3a, not in 3.3d (user, 2026-12-23).

**3.3b**
- [ ] `fediff.c:965` clears the host table. FE's init at 446 calls `+0xa4`, then `+0x98` or `+0xc8`; its deinit calls `+0xcc`; the Scenery Library calls `+0xa8`. `fediff` has none of the five.
- [ ] `facildiff.c:457-460` adds `+0xa8`, `+0xc8` and `+0xcc` on top of `fediff`'s table, and `fesldiff` builds on `facildiff`'s. All of them still lack `+0x98` and `+0xa4`. `landmediff` builds on `fediff`'s alone and lacks all five. Best place: `fe_build_stubs` in `fediff.c`, which all four use.
- [ ] The five return what the host does. `+0xa4`: 0 without the option, 2 for `/VIS:x`, 1 for `/VIS x`. `+0x98` fills the buffer. `+0xc8` keeps the buffer when the key is missing. `+0xa8` keeps the value when the key is missing. `+0xcc` is logged. Default: no option, no key; then the world file's name stays as 418 has it.
- [ ] `winmsgdiff.c:744-758` has no host `+0x318`. `winmsg_init` calls it at 446 (`0x20921355`), with seven arguments: record, rectangle, -1, -1, "W", 1, 0. The stub logs them and sets the rectangle's bottom.
- [ ] `multipdiff-native-run` joins the target list. It loads retail G3D and MULTIP like `multipdiff-run`, 20,000 per suite; `harness-inputs.md` was made before it existed.

**3.3c**
- [ ] `hostrtdiff`: `GetProcAddress` (`hostrt_semantics.inc:175`) does not know `DirectDrawEnumerateExA`, which 446 looks up in the module DDRAW. First it calls `GetModuleHandleA("DDRAW")` (446 `0x4122ad`), which no model answers either: give it a fixed handle, or 0 for "not loaded" (then `GetProcAddress` gets 0 and must answer 0). `GetProcAddress` needs an absent answer (then `DirectDrawEnumerateA` follows, which exists), and a present one: a function that calls back with five arguments, the last one the monitor.
- [ ] `hostdiff`: the same for `host_display_devices` (`0x4149a0`). It hooks `DirectDrawEnumerateA` (`hostdiff.c:678`, `:3836`); its `GetProcAddress` (`:352`) has no answer for the new name, and `GetModuleHandleA` is not hooked: the same fixed handle or 0.
- [ ] `dividediff` and `hostrtdiff` test the exception codes 0xc0000094, 0xc0000095 and 0xc0000005. The x87 codes come with Story 3.4; nothing to add here.

**Not a gap for 3.3, only for 3.4** (the harness runs, but does not show the change): `sounddiff` always advances the frame word; `g3ddiff` never writes GLOBAL `+0x2ac`; `advdrvdiff` never sends message 0x37.

**Acceptance Criteria:**
- **418:** every edited harness gives its documented result at N=20000.
- **446:** every harness runs to its end at N=20000. No clean scenario differs. Mixed ones equal their baseline.
- **Every unchanged function is proved, or is in the obligations file** with its story.
- **A planted break in an unchanged function is reported,** four times per harness where the case exists: in a clean scenario; in a mixed one; in a mixed one **after** its first difference, in a function that is proved elsewhere; and in an open function that shows no difference (it stays named as open, never as proved).
- **Self-comparison:** retail 446 against a second copy gives 0 differ. This shows that the harness runs to its end. It does not show that an address is right, since both copies read the same place. The directed witnesses do that.
- **A delta leaves the list:** tried on a copy with one delta taken off. Its scenarios become clean, and one that still differs fails.
- **Counts:** a missing scenario, a missing target, a cut run or a skipped comparison fails.
- **Break verdicts:** a crash, a hang, a refused version, a baseline that already differs, and a selection that does not run the broken place never count as caught.

## Verification

- Order: self-comparison at N=200, ours at N=200, then full N. About 14 hours of full runs, from `docs/tools.md` times.
- `hg2ddiff` needs `HG2D_TIMEOUT` over 20000; `controlsdiff` needs `CONTROLS_TIMEOUT=9000`.
- **Known limits.** The baseline of a mixed scenario can hold a real mistake of ours that was there from the start. The open obligation is what keeps it visible. Untested observations are a second hole of the same kind. The recorder sees function starts, not jumps into the middle.
