---
title: 'Story 3.2: one switch builds 418 or 446, and nothing mixes them'
type: 'feature'
created: '2026-12-22'
status: 'ready-for-dev'
baseline_commit: 'main after the open Epic 1 slices land (traced at 7272b5a8b2563baebfe80bbd424c555af47c43e8)'
route: 'dispatch'
review_loop_iteration: 2
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/building.md', '{project-root}/OpenFS98/docs/native-port/architecture/ARCHITECTURE-SPINE.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** The build knows only FS98 6.10.418. Image bases, data layout, pointer lists, checksums and data rows are written for it in about 20 places. Patch Set 1 (6.10.446) moved eight modules and shifted data inside seven binaries.

**Approach:** The source keeps its 418 addresses. For each moved module a script compares the two retail files and writes a small header that turns a 418 address into its 446 place. The module's one address macro uses it, in the 446 build only.

One checkout holds one version. Its `orig/` decides which.

The result is a 446 build with 446's layout and data and **418's behaviour**. Stories 3.4 to 3.8 port the changed code.

Trace and inventories: `/media/steve/Data/openfs98/p32/` (`trace.md`, `inventory/`).

## Boundaries & Constraints

**Always:**
- **418 is frozen.** Every shipped file of the 418 build equals the one before the story, under the masks named below.
- **Files the patch leaves alone do not change.** They are equal in both builds, under the same masks.
- **The map fails closed.** Conflicting evidence, or an address outside a proven range, stops the build. A pin may settle it, with its evidence: function and instruction in both files.
- **The macro translates only what the map accepted.** Anything else fails to compile or link, or stops the program.
- **A second check that shares no code with the matcher** must agree with the map, must find a place for every address our tree uses, and must catch planted wrong or incomplete maps. An exception is one exact case, never a whole address.
- **Sizes are not addresses.** Section sizes, offsets and lengths get an `#if` or go through the macro by name (`inventory/layout-446.md`).
- **Mixing is refused before the first file is generated and before the first file is copied.** The message names the file.
- The four patched gauges are retail's own 446 files until Story 3.8, and every report says so.
- 446 work uses its own worktree, private prefix and game tree.

**Ask First:**
1. **One version per checkout?** *Recommendation: yes*, with a linked 446 `orig/`.
2. **Allow `#if` inside a shared initialiser for small data differences?** AD-28 asks for per-version files. MAIN differs in two places, MULTIP in one. *Recommendation: yes for small ones; a separate file where the structure differs (HG2D's removed font, MAIN's tail).* AD-28, AR20 and Story 3.2 get the same sentence, together.
3. **Move the address map from Story 3.3 to here?** *Recommendation: yes.* Our source needs it.
4. **Commit a second copy of MAIN's raw tail** (about 49 KB, for MAIN-6 and MAIN-18)? *Recommendation: yes*, with its exact range and hash checked, and one new line in `raw_dumps_allowed.txt`.
5. **The four gauges: retail's files until 3.8?** *Recommendation: yes.* The other way ports their layout now, twice handled.
6. **Let `orig/` decide the version?** `-DFS98_VERSION=446` would only be a check. Then CMake and the Python runners cannot disagree. *Recommendation: yes.*
7. **Split into four runs?** *Recommendation: yes*, as below.
8. **Start 3.2a1 before Epic 1 closes?** *Recommendation: yes.* It is new files only. Its check of our addresses is run again on the frozen tree after Epic 1. The rest waits: it rebuilds everything under proofs now running.

**Never:**
- Copy a module, or keep a 446 version of a source file.
- Port a changed function.
- Change a comparison, 418 row, pin or baseline.
- Write a manifest entry anywhere but in the step that made the file.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

**Decided (2026-12-23, user):** the 11 generated address headers are committed, so a 446 checkout builds with only its own `orig/`. A lint keeps them up to date.

</frozen-after-approval>

## Slices

| Slice | Content | Size | Needs |
| --- | --- | --- | --- |
| 3.2a1 | the map, its pins, the second check, the header generator | about 500 lines, tools only | the 446 `orig/` from 3.1b |
| 3.2a2 | version from `orig/`, file inventories, build and install checks, bases, version resources, gauges, lints, identity check | about 450 lines | 3.2a1; Epic 1's open slices |
| 3.2b | ADVDRV, CONTROLS, MAIN, PANELS, SOUND, WINMSG, FE | about 400 lines | 3.2a2, 1.9j2 |
| 3.2c | HOST, G3D, HG2D, MULTIP | about 600 lines | 3.2a2, 1.9i1, the open G3D slice |

Sizes are estimates. 3.2b and 3.2c close module by module.

**Decided (2026-12-23, user):** 3.2a1 may close although 12 addresses of HG2D's text drawing (`0x207949b0` to `0x207949d3`, and
`0x207949dd`) have no place in 446. They are exact, listed exceptions in `tools/address_map_446.tsv`, tied to their uses. They must be
resolved before 3.2c closes.

## Code Map

- `p32/tools/addrmap.py` (map), `scan.py` (which addresses our tree uses), `pins.json` (31 pins, 7 refusals), `check_layout.py` (second check) with its lists `exceptions.json` (40 exact cases), `unresolved.json` (11) and `unmapped.json` (585), `gen_map_header.py` (macros and their test) -- working prototypes.
- `cmake/OpenFS98.cmake`: `ofs_arena_lint` runs before every recipe: the place for the input check. `ofs_step` lists what rebuilds a step.
- `tools/module_flags.py`, `cmake/toolchains/win32-retail.cmake`, `CMakeLists.txt` -- the flag. Note: `module_flags.py` reads the file, not CMake's cache.
- Address macros: `g3d.c:55`, `main.c:42`, `host.c:60`, `host_rt.h:43`, `:62`, `fe_library.c:25`, `sound.c:415`, `advdrv.c:161`, `:483`, `arena.h:72`, `hg2d.c:20`.
- `tools/cmake_compare.py:45-60` -- masks today: PE timestamp and checksum, the timestamps of the export, resource and debug directories, and the tree's path.
- `tools/gen_gauges.py:494`, `build_gauges.py`, `stage_gauges.py:32`, `check_gauges.py`, `cmake/steps/all.cmake:413` -- the gauges.
- `inventory/install-routes.md` -- 31 targets and 13 scripts. `inventory/layout-446.md` -- sizes, backward translation, offsets.

## Tasks & Acceptance

**3.2a1**
- [x] `tools/address_map.py`, from the prototype. Only functions whose instructions are the same in both files give evidence. It scans the source, also `0x...u` and the bare hex tables in `check_data_image.py`.
- [x] `tools/check_layout.py`: aligns the two `.text` sections as bytes, compares every operand, call target, jump-table entry and relocation with the map, and checks section limits, order and overlap. **It also fails when something is missing:** an address our tree uses has no place; a byte of `.data` or `.rdata` is in neither a range nor a named gap; an operand's target has no place and is not on the list; a listed exception no longer occurs; a planted wrong map is not caught.
- [x] One table of accepted addresses, `map/<M>.json`. The header, the second check and the harnesses read it. No other list is exported.
- [x] The addresses that only one method supports are listed. Read each changed-function entry among them by hand.
- [x] The header generator: `FS98_AT` for data, `FS98_CODE` for the code addresses our tree writes down. Its test compares with the resolver (`Map.at()`), not with the table: all of `.data` and `.rdata`, section starts and holes included, and every such code address. Three separate cases: a constant without a place fails to compile in code and in an initialiser; a run-time one stops the program.

**3.2a2**
- [ ] `tools/orig_418.sha256` and `orig_446.sha256`: every `orig/` file the build reads. `tools/check_version.py inputs` compares them on **every** build, in `ofs_arena_lint`. It names the version; `module_flags.py` and CMake take it from there.
- [ ] A stamp in `bin/`, listed as an input of every step. A `bin/` with another version's stamp is refused. So is a full `bin/` with none: the user starts a clean one.
- [ ] `bin/build.sha256`: version and hash of each file that can be installed. **The step that makes a file writes its entry,** in the one place all steps go through (`ofs_step`, `cmake/OpenFS98.cmake:90`): the entry is removed before the recipe and written after it succeeds. A step that does not run keeps its old entry, which still names the old hash and version. Nothing writes the list from the contents of `bin/`.
- [ ] `check_version.py install GAME`: runs before the first copy, and does all of it before the first copy:
  - finds the real game folder as the copy step does: `FS98_DIR` in the environment wins over the configured one, links resolved. It prints the path, and the copy step takes that path;
  - all sources match the manifest (or, for a revert, the inventory);
  - every file and folder the copies need exists in the game: `Modules`, all eight English DLLs, the gauge, model and SIM1 folders, for every step of the route and not only the first;
  - no file in the game is the other version's retail file or carries its version number.

  All routes in `install-routes.md` call it.
- [ ] The 11 headers of `gen_map_header.py` are committed (about 400 KB). A lint generates them again and compares, wherever both versions' `orig/` are available; where one is missing it says that it did not compare.
- [ ] Image bases in one table. Ten version resources by `#if`.
- [ ] Gauges at 446: `gauges_446.txt` names four with their hashes. The generator, builder and data check skip those four and copy retail's file. `gauges-check` prints "4 not ported: retail files".
- [ ] `cmake_compare.py` takes a list of files, so it can compare the unpatched ones across versions. `docs/building.md` lists what ships.
- [ ] Lints accept the new forms. Those that read `src/` run at both versions.

**3.2b and 3.2c**, for each module
- [ ] Macro, sizes, offsets, backward translation, initialisers, code table, 446 data rows and pins, each ticked against `layout-446.md`.
- [ ] 3.2c, HG2D: resolve the 12 addresses of the text drawing. None of their 12 *no place* rows (reason `3.2c: ...`) may remain in `tools/address_map_446.tsv`.

**Acceptance Criteria**, each with the case that must fail:

| Criterion | Must fail when |
| --- | --- |
| 418 identity, all shipped files and harnesses | one shipped file is altered, or removed |
| Unpatched identity between builds | a shared English DLL, gauge or SIM1 is altered |
| Map and second check agree in all 11 binaries, every source address resolves | two equal objects are exchanged, a zero-filled variable moves by 8, a run starts one object late, a code target is replaced; **a range, a code address or the whole map is missing; an exception's 446 site or value differs; a planted map is missed** |
| Macros equal the resolver everywhere | a constant without a place compiles; a run-time one returns; a section start is left out |
| Manifest | a file in `bin/` is replaced by another one and a build that skips its step follows; a step fails after writing its file; an entry is missing: installing is refused each time |
| Install check | one English DLL is missing in the game, with `FS98_DIR` set to another folder than the configured one: refused, and no file in either folder changed |
| `data-images` at 446, except the four gauges by name and check | a generated table is stale; a fifth row fails; a row is missing |
| Sizes equal the PE headers | a 418 size is left in |
| Mixing: one foreign file among good ones, both directions, in `orig/`, in `bin/`, in the game | the destination is unchanged after the refusal |
| The 446 build, with four retail gauges, reaches a flight under wine in the private prefix | no frame claim is made |

## Implementation notes, 3.2a1

No build of the 446 version and no 446 code was run. Nothing under `src/` changed.

- **Files.** `tools/address_scan.py` (which addresses our tree uses), `fsdelta.py` (the matcher of Story 3.1, without its command line),
  `address_map.py`, `computed_addresses.py`, `check_layout.py`, `gen_map_header.py`, and one table, `address_map_446.tsv`, instead of the four JSON lists:
  31 pins and every place where the two methods differ, each with its reason. The maps are made, not committed.
- **The second check works out its own map**, from the bytes only, and compares every byte of `.data` and `.rdata` and every code
  address. It does not read the table for this, so **no row can change what counts as evidence**, and a place that contradicts it is
  always an error. An aligned byte counts only with 12 aligned bytes before and after it, and only if the callers and pointers lead to
  the same function. Where operands disagree, the bytes of the address itself decide, inside its function, with the same calls and
  jumps on the way, each to a destination that is proven by itself; then more than half of the operands. So a listed *operand* or *entry* is only a remark.
- **An import stub is paired by DLL and name**, in the map and in the check, before any operand counts. HOST `0x414c42`
  (`DirectDrawEnumerateA`) is at `0x414dac`; its three callers call 446's new `0x4122a0` instead.
- **A variable is as wide as the instructions of the same functions read or write it**, in the map and, decoded separately, in the check
  (`HALF(0x29ae)`: 2 bytes, `WORD(0x5f48)`: 4).
- **What needs a person's decision** is an exact list that `--planted` cannot make again: *unverified* (address, place, length) and the
  three kinds without a place. Seven are unverified, printed every time: ADVDRV `0x20612b46`, HG2D `0x2078d638`, `0x2078f7d0`, `0x20797f48` (4 bytes), MAIN
  `0x207e1a80`, HOST `0x40cab1`, `0x4180b9` (8 bytes). HG2D `0x20797f45` is proven now: `0x2078f600` and `0x2079f310` count in that dword.
- **What still depends on review.** The seven unverified places, the reasons in the table, and that a listed address really has no place in
  446. The check cannot tell when somebody writes a wrong decision into the map and into the table by hand, where the bytes say nothing.
- **A wrong entry of the prototype is gone:** CONTROLS `0x20678169` (`throttle_set`) to `0x2067ac98`. A pin had corrected the
  functions that call it, but the wrong pairs still gave evidence. 446 has no such function. `--planted` builds the map with this
  mistake again, lists what the check finds, and expects it to fail; the same for two equal span tails of HG2D.
- **An address without a place names each use** (file and text of the line). One more use fails.
- **The prototype's scan missed 8 addresses:** 7 of HOST that a macro pastes as bare hex (`hostrt_operations.inc`), 1 number in
  `g3d_program_witnesses.json`. The scan now reads all of `src/`, `include/`, `tools/` and `cmake/`.
- **Computed addresses** (an image plus an offset). `tools/computed_addresses.py` compiles the 11 modules' sources with the build's own
  flags and reads the relocations against each data image; the second check demands a place for each address, as for a written one.
  All have one but 13 of HG2D, which are *no place* rows. 12 belong to the text drawing `0x20731480` that 446 changed (`0x207949b0` to
  `0x207949d3`, and the end of the font's first glyph, `0x207949dd`): **3.2c settles them** (decided above). The last, `0x2079509f`, is where the compiler
  starts a loop, 3 bytes in front of what the source reads.
- **What that check does not see:** an offset known only at run time (the start of its table is seen); an access the optimiser removed;
  the host's runtime, which reaches the image through a pointer; an image of something else than `.data`; and **the harnesses**, whose
  offsets start at a loaded module (about 2,400 expressions, 673 names). 3.2b and 3.2c take those module by module. A reference
  through the section counts for the object that the symbols put there; the check prints the other objects (`controls_commands`,
  `s_multip_rdata`, constants without a symbol) and the addresses outside `.data`, which are run-time bases and moved loop starts.

## Verification

**Prototype results, 2026-12-22** (all 11 binaries, `log/`):
- 6,073 of 6,073 source addresses and 2,220 of 2,231 harness addresses resolve. The 11 others are listed with a reason; none is needed by our source.
- The second check: 0 errors in all 11, with 40 exact exceptions. G3D's map with all ranges taken out now gives 1,881 errors, where it gave 0.
- Planted wrong maps: 9,986 tried, 0 missed. (At most 300 of each kind per module, only on objects that some instruction names. Four numbers that are not addresses are left out by name.)
- The macros equal the resolver at every address of `.data` and `.rdata`, 64 bytes around them, and all 4,590 code addresses. All refusals work.
- `g3d.c` and `sound.c` at 418 give the same object file as today; at 446 they compile. They were not run.

**What the mixing check does not protect against:**
- A generated file in `bin/` that someone edits by hand. A clean build replaces it. `data-images` finds it only in part: it checks chosen tables and properties of the linked files, not every generated file.
- A file copied into the game by hand, or changed after the check.
- One of **our own** older builds in the game, if it carries no version (gauges, SIM1). It is reported as unknown, not refused. Installing replaces it.
- A step that did not run because its list of inputs is incomplete. Its file is an older one of the same version. A clean build finds it; the proofs use one.
- An error in our source. The inventory proves where a file came from, not that it is right.

**Known limits of the map.**
- The second check shares the two retail files and the idea of equal code with the first, but no code. It uses `scan.py` for the list of what our tree needs.
- It sees 2,589 of our 2,763 data addresses directly. The other 174 rest on equal bytes between two neighbours that moved alike.
- It does not see 246 of 4,599 code addresses, most of them in HG2D's repeated span tails.
- 585 code or jump-table places that some instruction names have no place in the map (354 in CONTROLS). Our tree uses none of them. They are listed, not read one by one. Using one later fails the check.
- The harness runs of 3.3 remain necessary.