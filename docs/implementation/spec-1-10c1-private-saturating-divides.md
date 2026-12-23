---
title: 'Story 1.10c1: SIM1, HG2D, WINDOW, CONTROLS and MAIN divide through divide.h'
type: 'refactor'
created: '2026-12-21'
status: 'done'
route: 'dispatch'
baseline_commit: '2744ad472481b87e1ac08f148b1426b04aedab99'
review_loop_iteration: 2
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** Five modules still carry their own copies of the host's divide repair: 18 helpers and six inline versions. Three more plain C divides can fault on a zero divisor.

**Approach:** One implementation, `include/fs98/divide.h`. A helper that only repeats it goes. A helper that also forms the operands stays, and calls it. Results stay the same for every input that reaches them.

## Boundaries & Constraints

**Always:**
- **SIM1:** the four `sim1_*div*` helpers go; the 42 uses are renamed to `fs98_div32`, `fs98_idiv32` and `fs98_div16`, arguments unchanged.
- **HG2D:** the seven helpers (`affine_divide`, `blit_divide`, `draw_divide_word`, `matrix_signed_divide`, `matrix_unsigned_divide`, `polygon_project`, `projective_divide`) keep their names and arguments and call `divide.h`. So do three inline repairs: `gouraud_span`, `draw_distance` and `resource_haze_refresh`.
- **WINDOW `div16`/`idiv16`, CONTROLS `div32`/`idiv16`:** they stay as the register-model entries, with new bodies.
- **MAIN:** `div16u`, `idiv16` and `idiv32` go. Three inline repairs use `divide.h`: `season_hm` (`fs98_div8` by 60, remainder in AH), the shoulder's `div bl` (`fs98_div8`) and the grid's `2^32 / t` (`fs98_div32(1, 0, t)`).
- **Plain divides converted:** `main_clouds.inc:177` (unsigned 32-bit) and `:258` (signed 16-bit), and `hg2d_palette.inc:135` (unsigned 16-bit, whose divisor is 0 at level 42). They take the host's repaired result, as retail does.
- **Operands:**
  - A signed 32-bit dividend is extended from the original value; `affine_divide` extends before its shift and doubles afterwards.
  - 64-bit dividends are split as unsigned bits; `gouraud_span` zero-extends its count.
  - The register entries read both halves first, then write through `SET_AX` and `SET_DX`, so upper words survive. CONTROLS `div32` replaces all of EAX and EDX.
  - Every operand is evaluated once: use a temporary where forming two halves would repeat a memory read or a call.
- MAIN-10's and WIN-1's markers stay.
- **Break rows** whose text was inside a replaced body are re-aimed at the same operation, one for one, in the same function. A row caught before must be caught after, for the same fault; a row documented as equivalent stays so, with its reason. The affected rows are listed and frozen before any code changes.
- Private Wine prefixes, in parallel; shared-game steps under `wine.lock`. No commits or staging.

**Never:**
- Change `divide.h`, the host filter, G3D (its five register-model helpers are 1.10c2, after the g2 slices that edit the same file), or a module 1.10b covered.
- Lower a baseline, drop a break row, or change x87 code.

**Decided (2026-12-21, user):** approved at Checkpoint 1; an Opus 5.6 subagent implements it now, from main `2744ad4`.

</frozen-after-approval>

## Code Map

- **Equivalence, done at planning:** `/media/steve/Data/openfs98/p110c1/helpers_equal.c` and `.out` compare 14 of HEAD's helpers with `divide.h` over edge values and 20 million random triples, remainders included: 0 differ where the input can occur. Outside that, none of which any caller can produce (Codex, from the C):
  - `blit_divide` differs at `0x80000000 / -1`; its numerators are 16-bit differences.
  - `sim1_idiv16`, `projective_divide`, MAIN `idiv16` and `idiv32` trap at the most negative dividend by -1.
  - `affine_divide` differs for counts of 2^31 and more; its counts are pixel spans.
- **Helpers:** `src/sim1/sim1_internal.h:53-96`; `hg2d_affine.inc:2`, `hg2d_blit.inc:2` (uses `:29`, `:31`), `hg2d_draw.inc:26`, `hg2d_gouraud.inc:83`, `hg2d_matrix.inc:3,75`, `hg2d_polygon.inc:3`, `hg2d_projective.inc:6`; `window.c:1614,1630`; `controls.c:1679,2738`; `main_sun.inc:51,62`, `main_clouds.inc:41,515`, `main_frame.inc:208`. MAIN `idiv32` is also used by `main_frame.inc:354,403,417` and `main_natives.inc:423,438`.
- **Inline repairs:** also `hg2d_draw.inc:72`, `hg2d_resource.inc:63`, `main_season.inc:46-57`.
- **Plain divides that cannot fault, left alone** (bounds in `specreview/review.md` finding 4): `hg2d_draw.inc:74,293`, `hg2d_matrix.inc:33`, `hg2d_palette.inc:170`, `hg2d_affine.inc:94-96`, `hg2d_fan.inc:28`, `hg2d_perspective_fill.inc:49`, `hg2d_projective.inc:230`, `hg2d_device_lines.inc:34`, `hg2d_device_vertices.inc:47`, `hg2d_device_surfaces.inc:9`, `main_clouds.inc:530`, `main_frame.inc:333`, `main_radios.inc:118,204`, `window.c:580`, `controls.c:2490`.
- **Retail divides:** none in the five modules is an `idiv` with a negative 8-bit displacement, HG2D included, so DIVIDE-DISP8-UNSIGNED does not arise. Disassemblies are beside the equivalence test.
- **Break rows on replaced text:** about 30, named in `specreview/review.md` finding 6 (`sim1r_breaks.py`, `hg2d_breaks.py`, `main_breaks.py`; none in WINDOW or CONTROLS). `hg2d_breaks.py:1888` matches some anchors by owning function, so check which copy a moved row changes.
- **1.9g2p:** its queue skips the HG2D and MAIN steps when those binaries match g2o's sealed run. Once this lands they no longer match, so the next G3D queue runs those steps fresh, once.

## Working Rules

- Work only in `/home/steve/source/OpenFS98-110c1`. `orig` and `cd` there are links to read-only originals: never write through them. Evidence, scratch builds and prefixes go in `/media/steve/Data/openfs98/p110c1`; `specreview/review.md` there is the source for the lists named above. Touch nothing else on that drive, no other worktree, and nothing in `~/openfs98-verify` except to read and to take the lock below.
- Private-prefix Wine runs may go in parallel beside the other queues, each with its own `WINEPREFIX` (`ShowCrashDialog=0`), Xvfb display and working directory. Use displays `:300` to `:339`; the 1.10b3 work uses `:200` up. Keep to about 6 at once while other queues run, and keep 200 GB of the drive and 20 GB of the root disk free.
- Copy `~/.wine` only under `flock ~/openfs98-verify/wine.lock -c 'cp -a ...'`, or copy an idle private prefix of your own. Never change `~/.wine`.
- Builds use `-j $(nproc)`. Long jobs run as `systemd-run --user --unit=NAME --collect`. Run break suites from a frozen copy of the tree.
- Leave the in-game steps (74 flights, Direct3D set, `main-dialogs`, `flights-play`) to the session owner, with one tested-as-far-as-possible script per step. Each script checks the staged hashes and records success only if the whole check passed.
- Never stage, commit, stash or push; never edit `AGENTS.md`. Never run `wineserver -k` outside a private prefix, `pkill -f`, `pgrep -f` or `rm -rf bin`; delete only what you created. Do not start subagents.
- Never change an expectation to make a check pass. If the spec looks wrong, stop and report. Append decisions and surprises to Implementation Notes.

## Tasks & Acceptance

**Execution:**
- [x] Freeze the baseline commit, the affected break rows and the list of PEs expected to change.
- [x] An equivalence program built from the real baseline and candidate sources: helpers, register entries, inline repairs and the three plain divides. It fails on any difference not in an explicit table.
- [x] The five modules, one at a time, each built and its short tests run before the next.
- [x] `tools/*_breaks.py`, `break_selection_snapshot.json` -- re-aimed rows, old and new text listed in the notes.
- [x] `docs/retail-bugs.md` (MAIN-10, WIN-1 wording), module docs, `docs/tools.md`, `deferred-work.md` (close c1, leave c2).

**Acceptance Criteria:**
- Given that program, when it runs over edge values (every zero, -1 and most-negative combination) and random ones, then quotients, remainders and the untouched upper register words match, apart from the table above and the three converted plain divides, which must give the host's result.
- Given both builds, when every PE is hashed, then only the five modules, their staged copies and the test programs that compile their sources differ.
- Given baseline and candidate, when each module's full difftests run at their documented counts (SIM1's, all 59 `hg2ddiff` suites, `windowdiff`, `controlsdiff`, and `maindiff`'s `sun`, `clouds`, `cloudtex`, `frame`, `natives`, `clockdlg`, `season`, `situations`, `start`, `radios` and `create`), then 0 differ and coverage counts are equal.
- Given the break suites of the five modules, when the rows touching changed code run on both trees, then every verdict is the same, with completed comparisons only.
- Given the candidate in the game, when the 74 flights run on software and the Direct3D set on wined3d, and `main-dialogs` and `flights-play` run, then all pass, with the staged hashes checked.
- Given the tree, when the 18 helpers and six inline repairs are checked off by name, then outside `divide.h`, the host filter, G3D and `winecompat` no hand-written copy of the repair remains.

## Implementation Notes

Baseline 2744ad4. Evidence, scripts and both builds are in `/media/steve/Data/openfs98/p110c1` (below: `$e`), implemented 2026-12-21.

**Checked off by name.** The 18 helpers:
- SIM1: `sim1_div32`, `sim1_idiv32`, `sim1_div16` are gone, their 42 uses renamed to the `fs98_` ones with the same values; seven of them now read their dividend once into a local first (review round 1), as retail's `cdq` and `shld` do; `sim1_idiv16` is gone, it had no use.
- HG2D, names and arguments kept, bodies on `divide.h`: `affine_divide` (keeps `* 2`), `blit_divide`, `draw_divide_word`, `matrix_signed_divide`, `matrix_unsigned_divide`, `polygon_project`, `projective_divide`.
- WINDOW `div16`, `idiv16`; CONTROLS `div32`, `idiv16`: register-model entries, new bodies.
- MAIN: `div16u`, `idiv16`, `idiv32` are gone, their uses call `fs98_div16`, `fs98_idiv16`, `fs98_idiv32`.

The six inline repairs: HG2D `gouraud_span`, `draw_distance`, `resource_haze_refresh`; MAIN `season_hm`, the cloud shoulder's `div bl`, the frame grid's 2^32/t. The three plain divides (`main_clouds.inc` `0x1000000 / M32(0x20803498)` and `ax / M16(0x20803468)`, `hg2d_palette.inc`) now give the host's result where they trapped. A search for the repair's constants finds no other copy outside `divide.h`, the host filter, G3D and `winecompat`; what remains are retail's own clamps and SIM1's saturating add and subtract.

**Decisions.**
- SIM1 and HG2D include `divide.h` by relative path: their difftest and mutant compiles have no `-Iinclude`, and HG2D already does this for `g3d.h`.
- `check_break_verdicts.py` compares each runner's tables with b0a9114, so a re-aimed row fails it. Its new `REAIMED` pins, for the 38 rows, a hash of the base's and of the approved old and new text (and `follow-repair`'s file) and leaves only those out of the comparison; names, order, reasons, counts and all other rows are still compared. A negative control replaces the old and then the new text of every pinned row with an unrelated mutation: all 76 refused; `idiv-neg` changed in the real runner also failed the gate. Since review round 2 the gate also runs each runner's table construction, on the base's text and on the current one, and compares the rows as built; `REAIMED_GENERATED` pins the two that `hg2d_breaks.py` generates from re-aimed ones. `break_selection_snapshot.json` holds names only, so it did not change.

**Acceptance 1.** `$e/scripts/equiv.py` compiles the real functions of both trees: 39 tests, 20 million random inputs plus edge values each, PASS (`$e/equiv.out`), nothing outside the table. Baseline trapped, candidate gives the host's result: `sim1_idiv16`, `projective_divide`, MAIN `idiv16` and `idiv32` at most-negative / -1; MAIN `div16u` and `idiv16` also at divisor 0, which their old comments rule out and which the planning test left out. `blit_divide` at most-negative / -1 and `affine_divide` at counts of 2^31 and more differ as the Code Map says. The seven tests with such an exception and the three plain divides must also give, on every input, the quotient and remainder of the real `div` or `idiv` instruction, or on its fault the values documented for 0x4119a0, without going through `divide.h`: 0 wrong. Where the caller drops the remainder, it is `divide.h`'s at the same operands that is checked. `--self-test` (`$e/equiv-self.out`): each of the ten with one bit of its exceptional result wrong is refused.
`equiv.py --rows` (`$e/equiv-rows.out`) checks that the 4,635 rows keep names, order and reasons, and that each re-aimed mutant makes the same fault as the old one. The only inputs left out are those of the table above, where the unbroken functions already part.

**Acceptance 2.** Both full builds at one path, 305 PEs each, hashed with `tools/norm_pe.py` (timestamps make the raw hashes differ everywhere): only `CONTROLS.DLL`, `HG2D.DLL`, `MAIN.DLL`, `WINDOW.DLL`, `SIM1.sim`, `sim1-native/SIM1_ours.sim`, `hg2d-diff/HG2D_ours.dll` and `sim1-diff/sim1rdiff.exe` differ (`$e/pe-hashes-baseline-cand2.txt`). The builds are `baseline` and `cand2`, the tree after review round 1.

**Acceptance 3.** Baseline and `cand` at the documented counts, 73 pairs: `hg2ddiff` 59 suites, `controlsdiff`, `windowdiff` and the 11 `maindiff` suites at 20000, `sim1rdiff` 2000 (seed 0x51e1). Every run exit 0, 0 differ, and each pair's logs, coverage counts included, equal (`$e/scripts/full_check.py`, `$e/full-check.out`). `sim1rdiff` again on the final SIM1 (`cand2`): 186 operations, 372000 comparisons, 0 differ, log equal to the baseline's.

**Acceptance 4.** The 45 frozen rows on frozen copies of both trees (`$e/brk-base.log`, `$e/brk-cand.log`): every verdict the same, 41 caught and 4 documented equivalents (`idiv-sat`, `9d57-sat`, `9d57-sat-sign`, `scatter-div`), all on completed comparisons.

**Review round 1.** `cand2` differs from the reviewed `cand` only in `SIM1.sim`, `SIM1_ours.sim` and `sim1rdiff.exe` (`$e/pe-hashes-cand-cand2.txt`), so the other modules' runs above stand. The two partial SIM1 DLLs that the `sim1diff` and `sim1state` targets build for themselves are the same on `baseline` and `cand2`. Rerun on `cand2`: `sim1rdiff` 2000, all SIM1 rows of the frozen list, and the four HG2D rows whose mutant changed, all caught (`$e/brk-cand2.log`, `$e/brk-cand2-gs.log`). The first rerun of `gs-shift` failed with "text not found once": its long text spans a line that finding 5 reworded. The row now has the new line and is caught, its fault unchanged, and `equiv.py --rows` now also checks that each SIM1 text applies.

**Review round 2.** Only the gate, `docs/tools.md` and these notes changed. Of the three re-aimed runners only `hg2d_breaks.py` generates rows: its loop builds the perspective rows from the textured ones, `perspective projection remainder` and `perspective repaired remainder` among them. `main_breaks.py` and `sim1r_breaks.py` hold literal tables; the gate compares theirs as built too. Codex's control, the generated `perspective repaired remainder` made a no-op in the real runner: the round 1 gate passes it, the new one refuses it and names the row. The gate repeats that control in memory for both rows on every run.

**Acceptance 5, for the session owner.** `$e/scripts/ingame.sh prepare` has been run on `cand2`; then `flights`, `sim1`, `d3d`, `dialogs`, `play`, each taking `wine.lock` itself. `sim1` is an extra step: `HG2D_FRAMES_ALL=1` never stages `SIM1.sim`. Each step verifies the frozen tree's hashes before and after, and `ingame/<step>.status` is 0 only if the step and `ingame_check.py`'s whole check passed. Tested without the game: `prepare`, the checker's self-test and its Direct3D check on an earlier queue's output, and the refusal of a changed tree.

**Surprises.**
- Six break rows were already stale at 2744ad4 and cannot be applied: MAIN `t-map`, `t-a04a`, `g3d1c-block`; HG2D `projected G3D argument`, `vertex distance argument`, `device point depth colour`. A full `hg2d_breaks.py` run stops at the first. Left alone, in `deferred-work.md`.
- Rows that broke a shared MAIN helper (every use at once) now break one use: `div-repair` the day of the year in `main_sun.inc`, `idiv-sat` and `idiv-neg` the latitude divide, `9d57-sat` and `9d57-sat-sign` `q1`, and `follow-repair` a call in `main_frame.inc`.
- `sim1rdiff`'s printed `faults=` (retail's repaired faults, not compared) varies by a few between runs of the same binary.

**Affected break rows, frozen before the code changed** (`$e/frozen_rows.json`):
  - sim1r `sim1_small.c/scale-divisor`: was `sim1_div16(1, 0xa3f7, S16(0x16f8)` -> `sim1_div16(1, 0xa3f8, S16(0x16f8)`; now `fs98_div16(1, 0xa3f7, S16(0x16f8)` -> `fs98_div16(1, 0xa3f8, S16(0x16f8)`
  - sim1r `sim1_small.c/gs-shift`: was `value = (uint32_t)((int32_t)quotient >> 17); value = (uint32_t)((int64_t)(int32_t)value * (int32_t)sim1_u32(0x9f4)) << 1; sim1_set_u32(0x99c, value); sim1_set_u32(0x99c, sim1_u32(0x99c) + (P32(global, 0x86c) << 8) * 0x348u); { int64_t product = (int64_t)(int32_t)(sim1_u32(0x99c) - sim1_u32(0x9c2)) * (int16_t)S16(0x99a); sim1_set_u32(0x9f0, (uint32_t)((uint64_t)product >> 15)); } { uint32_t height = (uint32_t)(((uint64_t)(S32(0x1d18) - (P32(global, 0x86c) << 16)) * 0x348u) >> 32); uint32_t square = height * height + (uint32_t)sim1_u16(0x9f4) * sim1_u16(0x9f4); uint16_t distance = (uint16_t)sim1_isqrt64((int64_t)(uint64_t)square); if (distance <= 0xa) distance = 0xa; sim1_set_u16(0x9f8, distance); } deviation = (int32_t)sim1_idiv32((uint32_t)((int32_t)sim1_u32(0x9f0) >> 31), sim1_u32(0x9f0), sim1_u32(0x9f4), &remainder); if (sim1_u16(0xa2b)` -> `value = (uint32_t)((int32_t)quotient >> 16); value = (uint32_t)((int64_t)(int32_t)value * (int32_t)sim1_u32(0x9f4)) << 1; sim1_set_u32(0x99c, value); sim1_set_u32(0x99c, sim1_u32(0x99c) + (P32(global, 0x86c) << 8) * 0x348u); { int64_t product = (int64_t)(int32_t)(sim1_u32(0x99c) - sim1_u32(0x9c2)) * (int16_t)S16(0x99a); sim1_set_u32(0x9f0, (uint32_t)((uint64_t)product >> 15)); } { uint32_t height = (uint32_t)(((uint64_t)(S32(0x1d18) - (P32(global, 0x86c) << 16)) * 0x348u) >> 32); uint32_t square = height * height + (uint32_t)sim1_u16(0x9f4) * sim1_u16(0x9f4); uint16_t distance = (uint16_t)sim1_isqrt64((int64_t)(uint64_t)square); if (distance <= 0xa) distance = 0xa; sim1_set_u16(0x9f8, distance); } deviation = (int32_t)sim1_idiv32((uint32_t)((int32_t)sim1_u32(0x9f0) >> 31), sim1_u32(0x9f0), sim1_u32(0x9f4), &remainder); if (sim1_u16(0xa2b)`; now `value = (uint32_t)((int32_t)quotient >> 17); value = (uint32_t)((int64_t)(int32_t)value * (int32_t)sim1_u32(0x9f4)) << 1; sim1_set_u32(0x99c, value); sim1_set_u32(0x99c, sim1_u32(0x99c) + (P32(global, 0x86c) << 8) * 0x348u); { int64_t product = (int64_t)(int32_t)(sim1_u32(0x99c) - sim1_u32(0x9c2)) * (int16_t)S16(0x99a); sim1_set_u32(0x9f0, (uint32_t)((uint64_t)product >> 15)); } { uint32_t height = (uint32_t)(((uint64_t)(S32(0x1d18) - (P32(global, 0x86c) << 16)) * 0x348u) >> 32); uint32_t square = height * height + (uint32_t)sim1_u16(0x9f4) * sim1_u16(0x9f4); uint16_t distance = (uint16_t)sim1_isqrt64((int64_t)(uint64_t)square); if (distance <= 0xa) distance = 0xa; sim1_set_u16(0x9f8, distance); } value = sim1_u32(0x9f0); deviation = (int32_t)fs98_idiv32(-(value >> 31), value, sim1_u32(0x9f4), &remainder); if (sim1_u16(0xa2b)` -> `value = (uint32_t)((int32_t)quotient >> 16); value = (uint32_t)((int64_t)(int32_t)value * (int32_t)sim1_u32(0x9f4)) << 1; sim1_set_u32(0x99c, value); sim1_set_u32(0x99c, sim1_u32(0x99c) + (P32(global, 0x86c) << 8) * 0x348u); { int64_t product = (int64_t)(int32_t)(sim1_u32(0x99c) - sim1_u32(0x9c2)) * (int16_t)S16(0x99a); sim1_set_u32(0x9f0, (uint32_t)((uint64_t)product >> 15)); } { uint32_t height = (uint32_t)(((uint64_t)(S32(0x1d18) - (P32(global, 0x86c) << 16)) * 0x348u) >> 32); uint32_t square = height * height + (uint32_t)sim1_u16(0x9f4) * sim1_u16(0x9f4); uint16_t distance = (uint16_t)sim1_isqrt64((int64_t)(uint64_t)square); if (distance <= 0xa) distance = 0xa; sim1_set_u16(0x9f8, distance); } value = sim1_u32(0x9f0); deviation = (int32_t)fs98_idiv32(-(value >> 31), value, sim1_u32(0x9f4), &remainder); if (sim1_u16(0xa2b)`
  - sim1r `sim1_small.c/course-shift`: text unchanged (`divisor, &remainder) >> 1; x =` -> `divisor, &remainder) >> 2; x =`)
  - sim1r `sim1_small.c/air-fixed`: was `limit = sim1_div32(S32(0x3d04) >> 24, S32(0x3d04) << 8, root, &remainder);` -> `limit = sim1_div32(S32(0x3d04) >> 23, S32(0x3d04) << 8, root, &remainder);`; now `limit = fs98_div32(limit >> 24, limit << 8, root, &remainder);` -> `limit = fs98_div32(limit >> 23, limit << 8, root, &remainder);`
  - sim1r `sim1_small.c/jet-idiv`: was `ax = (uint16_t)sim1_idiv32((uint32_t)(product >> 32), (uint32_t)product, S32(0x48c), &remainder);` -> `ax = (uint16_t)sim1_div32((uint32_t)(product >> 32), (uint32_t)product, S32(0x48c), &remainder);`; now `ax = (uint16_t)fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, S32(0x48c), &remainder);` -> `ax = (uint16_t)fs98_div32((uint32_t)(product >> 32), (uint32_t)product, S32(0x48c), &remainder);`
  - sim1r `sim1_small.c/jets-signed`: was `S32(0x480) = sim1_idiv32((int32_t)eax < 0 ? 0xffffffffu : 0, eax, 0x3f5b, &remainder);` -> `S32(0x480) = sim1_idiv32(0, eax, 0x3f5b, &remainder);`; now `S32(0x480) = fs98_idiv32((int32_t)eax < 0 ? 0xffffffffu : 0, eax, 0x3f5b, &remainder);` -> `S32(0x480) = fs98_idiv32(0, eax, 0x3f5b, &remainder);`
  - sim1r `sim1_small.c/pist-torque`: was `eax = sim1_div32(0, (uint32_t)S16(0x506) * 0x1484, ecx, &remainder);` -> `eax = sim1_div32(0, (uint32_t)S16(0x506) * 0x1485, ecx, &remainder);`; now `eax = fs98_div32(0, (uint32_t)S16(0x506) * 0x1484, ecx, &remainder);` -> `eax = fs98_div32(0, (uint32_t)S16(0x506) * 0x1485, ecx, &remainder);`
  - main `season/hm-mod`: was `(ax % 60u)` -> `(ax % 59u)`; now `(uint16_t)(ah << 8 | al)` -> `(uint16_t)((al == 0xff && ah == 0xff ? ah : ax % 59u) << 8 | al)`
  - main `sun/div-repair`: was `return q > 0xffff ? 0xffff : (uint16_t)q;` -> `return q > 0xffff ? 0xfffe : (uint16_t)q;`; now `ax = fs98_div16(dx, 0, 0x16d, 0);` -> `{ uint16_t r; ax = fs98_div16(dx, 0, 0x16d, &r); if (r == 0xffff) ax = 0xfffe; }`
  - main `sun/idiv-sat`: was `return neg ? (int16_t)0x8001 : (int16_t)0x7fff;` -> `return neg ? (int16_t)0x8001 : (int16_t)0x7ffe;`; now `ax = fs98_idiv16(M16(gp + 0x566), M16(gp + 0x564), 0x131, 0);` -> `{ uint16_t r; ax = fs98_idiv16(M16(gp + 0x566), M16(gp + 0x564), 0x131, &r); if (r == 0x7fff) ax = ax == 0x7fff ? 0x7ffe : ax; }`
  - main `sun/idiv-neg`: was `int neg = (den < 0) != ((int16_t)(num >> 16) < 0);` -> `int neg = (den < 0) == ((int16_t)(num >> 16) < 0);`; now `ax = fs98_idiv16(M16(gp + 0x566), M16(gp + 0x564), 0x131, 0);` -> `{ uint16_t r; ax = fs98_idiv16(M16(gp + 0x566), M16(gp + 0x564), 0x131, &r); if (r == 0x7fff) ax ^= 0xfffe; }`
  - main `clouds/9d57-shift`: was `M32(rec + 4)) * 0x10000,` -> `M32(rec + 4)) * 0x8000,`; now `M32(rec + 4)) * 0x10000);` -> `M32(rec + 4)) * 0x8000);`
  - main `clouds/9d57-sat`: was `return neg ? 0x80000001u : 0x7fffffffu;` -> `return neg ? 0x80000000u : 0x7fffffffu;`; now `q1 = fs98_idiv32((uint32_t)(n >> 32), (uint32_t)n, M32(V(0x20803498)), 0);` -> `{ uint32_t r; q1 = fs98_idiv32((uint32_t)(n >> 32), (uint32_t)n, M32(V(0x20803498)), &r); if (r == 0x7fffffffu) q1 = q1 == 0x80000001u ? 0x80000000u : q1; }`
  - main `clouds/9d57-sat-sign`: was `int neg = (den < 0) != ((int32_t)(uint32_t)((uint64_t)num >> 32) < 0);` -> `int neg = (den < 0) != (num < 0);`; now `q1 = fs98_idiv32((uint32_t)(n >> 32), (uint32_t)n, M32(V(0x20803498)), 0);` -> `{ uint32_t r; q1 = fs98_idiv32((uint32_t)(n >> 32), (uint32_t)n, M32(V(0x20803498)), &r); if (r == 0x7fffffffu) q1 = ((int32_t)M32(V(0x20803498)) < 0) != ((int64_t)n < 0) ? 0x80000001u : 0x7fffffffu; }`
  - main `clouds/9d57-q2-high`: text unchanged (`(int32_t)(int16_t)M16(V(0x20802047))` -> `(int32_t)(uint16_t)M16(V(0x20802047))`)
  - main `clouds/9f39-third`: was `ax = (uint16_t)((int16_t)ax / (int16_t)M16(V(0x20803468)));` -> `ax = (uint16_t)((int16_t)ax >> 1);`; now `ax = fs98_idiv16((uint16_t)-(ax >> 15), ax, M16(V(0x20803468)), 0);` -> `ax = (uint16_t)((int16_t)ax >> 1);`
  - main `cloudtex/curve-skip`: text unchanged (`if (ah >= bh) {` -> `if (ah > bh) {`)
  - main `cloudtex/curve-repair`: was `al = q > 0xff ? 0xff : (uint8_t)q;` -> `al = (uint8_t)q;`; now `al = fs98_div8((uint16_t)(ah << 8), bl, 0);` -> `al = bl != 0 ? (uint8_t)(((uint32_t)ah << 8) / bl) : 0;`
  - main `cloudtex/curve-zero`: was `q = bl != 0 ? ((uint32_t)ah << 8) / bl : 0x100;` -> `q = bl != 0 ? ((uint32_t)ah << 8) / bl : 0;`; now `al = fs98_div8((uint16_t)(ah << 8), bl, 0);` -> `al = bl != 0 ? fs98_div8((uint16_t)(ah << 8), bl, 0) : 0;`
  - main `frame/scatter-div`: was `t <= 1 ? 0xffffffffu` -> `t == 0 ? 0xffffffffu`; now `fs98_div32(1, 0, M32(V(0x20802eb6)), 0)` -> `M32(V(0x20802eb6)) == 1 ? 0 : fs98_div32(1, 0, M32(V(0x20802eb6)), 0)`
  - main `frame/follow-div`: was `q = idiv32(0x1000000, (int32_t)d);` -> `q = idiv32(0x1000000, (int32_t)d + 1);`; now `q = fs98_idiv32(0, 0x1000000, d, 0);` -> `q = fs98_idiv32(0, 0x1000000, d + 1, 0);`
  - main `frame/follow-repair`: was `int64_t q = den != 0 ? num / den : 0x100000000LL;` -> `int64_t q = den != 0 ? num / den : 0;`; now `q = fs98_idiv32(0, 0x1000000, d, 0);` -> `q = d != 0 ? fs98_idiv32(0, 0x1000000, d, 0) : 0;` (now in `main_frame.inc`)
  - hg2d `palette/palette ramp source`: text unchanged (`BYTE(source + 0x5d) << 8` -> `BYTE(source + 0x5c) << 8`)
  - hg2d `drawing/depth divide saturation`: was `quotient > 0xffff ? 0xffff : quotient` -> `quotient > 0xffff ? 0 : quotient`; now `return fs98_div16((uint16_t)(numerator >> 16), (uint16_t)numerator, denominator, 0);` -> `uint16_t r, q = fs98_div16((uint16_t)(numerator >> 16), (uint16_t)numerator, denominator, &r); return denominator && r == 0xffff ? 0 : q;`
  - hg2d `drawing/depth zero divide`: was `if (!denominator) return 0xffff;` -> `if (!denominator) return 0;`; now `return fs98_div16((uint16_t)(numerator >> 16), (uint16_t)numerator, denominator, 0);` -> `return denominator ? fs98_div16((uint16_t)(numerator >> 16), (uint16_t)numerator, denominator, 0) : 0;`
  - hg2d `drawing/distance zero divide`: was `threshold ? distance / threshold : 0xffffffffu` -> `threshold ? distance / threshold : 0`; now `value = fs98_div32(0, distance, threshold, 0);` -> `value = threshold ? fs98_div32(0, distance, threshold, 0) : 0;`
  - hg2d `polygons/projection scale shift`: text unchanged (`(int32_t)(scale << 16)` -> `(int32_t)(scale << 15)`)
  - hg2d `polygons/projection signed depth`: was `product / (int32_t)depth` -> `product / depth`; now `return fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, remainder);` -> `int64_t n = (int64_t)product, q = depth ? n / depth : 0x80000000LL; int fits = q >= -2147483648LL && q <= 2147483647LL; if (remainder) *remainder = fits ? (uint32_t)(n % (int32_t)depth) : 0x7fffffff; return fits ? (uint32_t)q : (n < 0) != ((int32_t)depth < 0) ? 0x80000001u : 0x7fffffffu;`
  - hg2d `polygons/projection zero repair sign`: was `((product < 0) != ((int32_t)depth < 0))` -> `((product < 0) == ((int32_t)depth < 0))`; now `return fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, remainder);` -> `uint32_t r, q = fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, &r); if (remainder) *remainder = r; return r == 0x7fffffffu ? q ^ 0xfffffffeu : q;`
  - hg2d `polygons/projection minimum quotient`: was `quotient >= -2147483648LL` -> `quotient > -2147483648LL`; now `return fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, remainder);` -> `uint32_t q = fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, remainder); if (q != 0x80000000u) return q; if (remainder) *remainder = 0x7fffffff; return 0x80000001u;`
  - hg2d `polygons/projection positive saturation`: was `? 0x80000001u : 0x7fffffffu` -> `? 0x80000001u : 0x7ffffffeu`; now `return fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, remainder);` -> `uint32_t r, q = fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, &r); if (remainder) *remainder = r; return r == 0x7fffffffu && q == 0x7fffffffu ? 0x7ffffffeu : q;`
  - hg2d `textured/textured projection remainder`: was `*remainder = (uint32_t)(product % (int32_t)depth);` -> `*remainder = 0;`; now `return fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, remainder);` -> `uint32_t r, q = fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, &r); if (remainder) *remainder = r == 0x7fffffffu ? r : 0; return q;`
  - hg2d `textured/textured repaired remainder`: was `*remainder = 0x7fffffff;` -> `*remainder = 0xffffffff;`; now `return fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, remainder);` -> `uint32_t r, q = fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, &r); if (remainder) *remainder = r == 0x7fffffffu ? 0xffffffffu : r; return q;`
  - hg2d `perspective/perspective projection remainder`: was `*remainder = (uint32_t)(product % (int32_t)depth);` -> `*remainder = 0;`; now `return fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, remainder);` -> `uint32_t r, q = fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, &r); if (remainder) *remainder = r == 0x7fffffffu ? r : 0; return q;`
  - hg2d `perspective/perspective repaired remainder`: was `*remainder = 0x7fffffff;` -> `*remainder = 0xffffffff;`; now `return fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, remainder);` -> `uint32_t r, q = fs98_idiv32((uint32_t)(product >> 32), (uint32_t)product, depth, &r); if (remainder) *remainder = r == 0x7fffffffu ? 0xffffffffu : r; return q;`
  - hg2d `matrix_vertices/matrix signed quotient`: was `(int64_t)(int32_t)value / (int32_t)denominator` -> `(int64_t)value / denominator`; now `return fs98_idiv32(-(value >> 31), value, denominator, 0);` -> `uint32_t q = fs98_div32(0, value, denominator, 0); return (int32_t)q >= 0 ? q : (value ^ denominator) >> 31 ? 0x80000001u : 0x7fffffffu;`
  - hg2d `matrix_vertices/matrix repaired sign`: was `(((int32_t)value < 0) != ((int32_t)denominator < 0))` -> `(((int32_t)value < 0) == ((int32_t)denominator < 0))`; now `return fs98_idiv32(-(value >> 31), value, denominator, 0);` -> `int64_t q, r; return fs98_divide_signed((int32_t)value, (int32_t)denominator, -2147483647LL - 1, 2147483647LL, &q, &r) ? (uint32_t)q : ((int32_t)value < 0) == ((int32_t)denominator < 0) ? 0x80000001u : 0x7fffffffu;`
  - hg2d `projective/projective signed denominator`: was `quotient = dividend / (int32_t)denominator;` -> `quotient = dividend / denominator;`; now `return fs98_idiv32((uint32_t)((uint64_t)dividend >> 32), (uint32_t)dividend, denominator, 0);` -> `int64_t q = denominator ? dividend / denominator : 0x80000000LL; return q >= -2147483648LL && q <= 2147483647LL ? (uint32_t)q : (dividend < 0) != ((int32_t)denominator < 0) ? 0x80000001u : 0x7fffffffu;`
  - hg2d `projective/projective valid minimum quotient`: was `quotient >= -2147483648LL` -> `quotient > -2147483648LL`; now `return fs98_idiv32((uint32_t)((uint64_t)dividend >> 32), (uint32_t)dividend, denominator, 0);` -> `uint32_t q = fs98_idiv32((uint32_t)((uint64_t)dividend >> 32), (uint32_t)dividend, denominator, 0); return q == 0x80000000u ? 0x80000001u : q;`
  - hg2d `projective/projective repaired sign`: was `((dividend < 0) != ((int32_t)denominator < 0))` -> `((dividend < 0) == ((int32_t)denominator < 0))`; now `return fs98_idiv32((uint32_t)((uint64_t)dividend >> 32), (uint32_t)dividend, denominator, 0);` -> `int64_t q, r; return fs98_divide_signed(dividend, (int32_t)denominator, -2147483647LL - 1, 2147483647LL, &q, &r) ? (uint32_t)q : (dividend < 0) == ((int32_t)denominator < 0) ? 0x80000001u : 0x7fffffffu;`
  - hg2d `resources/resource haze divisor`: was `GLOBAL_HALF(0xe88) / divisor` -> `GLOBAL_HALF(0xe88) / (divisor + 1)`; now `fs98_div16(0, GLOBAL_HALF(0xe88), divisor, 0)` -> `(uint16_t)fs98_div32(0, GLOBAL_HALF(0xe88), divisor ? divisor + 1u : 0, 0)`
  - hg2d `affine/affine low dividend shift`: was `(uint32_t)(delta << 7)` -> `(uint32_t)(delta << 6)`; now `delta << 7, count` -> `delta << 6, count`
  - hg2d `affine/affine signed high dividend`: was `delta & 0x80000000u ? -0x100000000LL : 0` -> `delta & 0x80000000u ? 0 : 0`; now `return fs98_idiv32(-(delta >> 31), delta << 7, count, 0) * 2;` -> `uint32_t r, q = fs98_idiv32(0, delta << 7, count, &r); return (r == 0x7fffffffu && delta >> 31 ? 0x80000001u : q) * 2;`
  - hg2d `affine/affine quotient doubling`: was `return (uint32_t)quotient * 2;` -> `return (uint32_t)quotient;`; now `return fs98_idiv32(-(delta >> 31), delta << 7, count, 0) * 2;` -> `uint32_t r, q = fs98_idiv32(-(delta >> 31), delta << 7, count, &r); return r == 0x7fffffffu ? q * 2 : q;`
  - hg2d `blits/blit zero divisor`: was `if (!denominator) return numerator < 0 ? 0x80000001u : 0x7fffffffu;` -> `if (!denominator) return 0;`; now `return fs98_idiv32(-(value >> 31), value, (uint32_t)denominator, 0);` -> `return denominator ? fs98_idiv32(-(value >> 31), value, (uint32_t)denominator, 0) : 0;`

## Spec Change Log

## Review Triage Log

Round 1, Codex, 2026-12-21 (`$e/codereview/review.md`): FIX, five findings, no wrong production result. All five were checked against the source, and finding 5 against `$e/SIM1.dis`; all accepted.

| # | Finding | Severity | Action |
|---|---|---|---|
| 1 | `projection signed depth` breaks more than the old mutant at 0x80000000, scale 0x8000, depth 0x80000000 | medium | The mutant keeps the old overflow and remainder logic; exclusion removed |
| 2 | `matrix repaired sign` corrupts a valid divide by 0x80000000 | medium | Repair detected from the operands, not the remainder; exclusion removed; `projective repaired sign` and `projective signed denominator` were also inexact outside the exclusions and are now exact |
| 3 | `equiv.py` accepted any result on the exceptional inputs | medium | Quotient and remainder checked against the real instruction or the filter's documented values; one-bit negative controls |
| 4 | The preservation gate exempted the re-aimed rows' text for good | low | Old and new text pinned by hash, base and approved; 76 negative controls |
| 5 | Seven SIM1 dividends read twice | low | Read once into a local; retail reads each once too |

Round 2, Codex, 2026-12-22 (`$e/codereview2/review.md`): FIX, no production defect; findings 1, 2, 3 and 5 fixed, one gap left in 4; accepted.

| # | Finding | Severity | Action |
|---|---|---|---|
| 4 | The pins cover literal rows, so a generated perspective row turned into a no-op passes | medium | Tables compared as built, both generated remainder rows pinned, a no-op control for each |

## Verification

**Commands:**
- `python3 -B tools/check_div_asm.py`, `check_break_verdicts.py`, `check_break_selectors.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass

**In-game tests (2026-12-22, `/media/steve/Data/openfs98/p110c1/ingame`):** each step checked the staged hashes and passed.
- 74 software flights and 74 flights with our SIM1: all match, 0 faults.
- 8 Direct3D flights: all match.
- `flights-play` and `main-dialogs`: PASS.

After these runs only `tools/check_break_verdicts.py`, `docs/tools.md` and this file changed; `src/` equals the tested tree.
