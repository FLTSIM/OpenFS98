---
title: "Story 1.9, slice g2ab2: G3D's register model, adapters and address map are removed"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2ab1 is committed
review_loop_iteration: 0
context: []
---

**This draft fixes the design and the removal list. It cannot be approved as it stands.** The list is from the approved and draft specs, not from code. Everything marked **[R]** must be checked against main after g2ab1, by `trace-g2ab.md` section 8.

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** After g2ab1 G3D still carries seven register globals, a map from CD addresses to routines that take their values from them, adapters kept for that map, and wrappers that publish through them.

**Approach:** The interpreter hands each handler its values. One typed dispatcher takes over the map, with the CD's 193 stored addresses. Then the globals and everything that needs them go. No fallback or test vector is lost; what a changed table can no longer do is in Ask First 1.

## Boundaries & Constraints

**Always:**
- **Handlers** become `void op(fs98_addr pc, const struct registers *run)`, with `struct registers { uint32_t eax, ebx, ecx, edx, esi, edi, ebp; }`. A handler reads from `run` only what the inventory of live inputs names **[R]**. ECX is the run's for the first opcode, and then the address of the opcode. A nested `e25c0` run gets such a struct from its caller. What a handler does to its own values reaches nobody.
- **Interpreter:** the stop cell, the two reads of the PC and the three exits (stop, first word above 93, later word above 93) stay, with EAX and ECX as in the trace's table, whole.
- **One dispatcher:** `void call_address(fs98_addr address, struct registers *r)`. It looks the address up in constant tables: 141 opcode routines; 14 callbacks of built-in programs; 6 scene states, 4 buildings, 19 scatter stubs, 9 light patterns: 193, all that the CD stores as data. The three cell routines `e9508`, `e9e2f` and `eb17d` are not among them. Only instructions name them, and g2r1 and g2s, as approved, removed their entries. The grid's walk calls them directly. Each family takes its typed arguments from `r`:

  | Family | Takes | Gives back |
  |---|---|---|
  | opcodes | ESI as the PC, the run's values | -- |
  | callbacks | -- | -- |
  | scene states | -- | EAX, ECX, EDX |
  | buildings, scatter | AX, BX, CX, DX, SI, EDI | -- |
  | patterns | EBX, EDX, ESI, EDI, EBP | the same five |

  An address outside `206e0000` to `20717fff` is called as it is, with all seven registers in and out (G3D-3, kept); with the ABI off as `callback(edi)`, as today. Any other address inside stores `g3d_unmapped` and traps, as today.
- **Who calls it.** 0x8c, always. The interpreter reads the cell of the image's table, as today: the CD's own address for that number goes straight to the handler, any other to the dispatcher, so a patched table still works. The four stored tables and the grid's cell `[fd910]` do the same: a known address goes to typed code, any other to the dispatcher. 0x8c and the interpreter fill the whole block. A stored table fills what its own family takes, the grid's walk BX and CX; the rest is 0. These are the branches of g2q2 to g2z with a struct in place of the globals.
- **Scene state 6** needs no code of its own. The bound lets it through, and the cell read is `[fd851]`, FE's record pointer, live. What is there goes to the dispatcher. 0 there is a call of address 0, as on the CD. The tests before the bound stay.
- **The startup count** `g3d_unmapped_targets` stays: a lookup of each of the 193 stored addresses.
- **To remove [R]:**
  - the adapters and register publication of g2q2 to g2z. The table in trace section 7 names them slice by slice and is part of this text;
  - g2w1 to g2aa: every place that publishes a `struct service_exit` or an import's registers, and each mirror an implementer added by name;
  - `routine()`, `g3d_native_target`, `native_dispatch`, `interpret`, `dispatch_program`;
  - the seven globals, `AX` to `DH`, every `SET_*`, `cf`, `sf`, the arithmetic helpers on them, `TRACE` and `G3D_TRACE`;
  - the harness hook `_g3drte`, replaced by one on `call_address` with a register block; and hooks no lane uses.
- **`SERVICE` and `SERVICE_RAW`** become one wrapper. It saves all seven entry registers on the stack, gives the C body their address and the arguments', and loads EAX, ECX and EDX from what the body wrote. EBX, ESI, EDI and EBP are restored to the caller's; for `+48` and `+4c` they are loaded from the block too. No global is written. What the bodies read **[R]**:

  | Entry | Reads |
  |---|---|
  | all | EAX, ECX, EDX, for the exits that hand them back |
  | `+18`, `+1c` | EDI, EBX, EBP, handed to the run |
  | `+20`, `+24`, `+28` | EBX, handed to the runs (g2x) |
  | list 10 | EBX, for the tiles and on (g2aa) |
  | `+48`, `+4c` | ESI; EBX, EDI and EBP where g2t2's table returns the entry's |
  | `+50` | ESI = the record; EBP, handed to the run. The run's EBX is the heading, from `[70ebb8]`, not the entry's (g2u1, g2v) |

- **`native_thunk`** takes the target and the seven registers from the struct and writes them back.
- **A nested G3D call** (a callback that calls `+0x1c`, as MAIN's do) no longer changes the outer run's values. Today the globals are put back by hand after each handler; the results are the same.

**Never:**
- Add a second map of CD addresses.
- Change the image's bytes, a table's contents or an exit contract; drop a row, vector or observation without asking.
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:**
1. **Keep the fallback branches and the startup count, in typed form?** The approved address rule (g2s, Ask First 1, point 5) says g2ab removes both. *Recommendation: keep them.* Retail calls whatever address it finds, and this keeps all 193 addresses the CD stores, changed tables that name a routine of the right kind or one outside G3D, and every test. It costs about 110 lines more than removing them, for a total of about 310 (200 of them table rows), about as many as the map and adapters it replaces. Two things are lost. Nothing found on the CD does either.
   - **A changed table that names a routine it was not made for.** The scene-state, building, scatter and light-pattern tables, and the grid's cell, pass only the registers their own routines use, and take back only those. A routine of another kind put there, or one outside G3D that expects more, would miss the rest, and what it leaves in other registers is dropped. Example: a changed scene-state table that names opcode 0x2e's or 0x50's routine. The CD would make the colour from whatever EAX held; ours always uses the routine's own address, as in normal play, so the stored colour could differ. 0x8c and a changed opcode table are not affected.
   - **Three internal routines can no longer be called by address,** `e9508`, `e9e2f` and `eb17d`, the cells of the grid, the tiles and the scatter. A 0x8c or a changed table that names one now stops with a trap. This was decided with g2r1 and g2s: the CD holds these addresses only inside its own code, never as data.
2. **What proves this slice, now that poison has no globals to write to?** *Recommendation: three things.* The lanes of g2p to g2ab1, unchanged, with their typed fields. The compiler: no global is left, so a missed value cannot link. And a build in which the interpreter fills `run` with junk for every handler that is not in the landed inventory of live inputs **[R]**, which must change nothing. Known today: the nested runs, 0x8c, 0x49 (its entry EDI, g2q2), and each handler whose imports' ECX or EDX the lanes log.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above. The fallback branches and the startup count stay, in typed form; this replaces point 5 of the address rule approved with g2s, and the two stated losses are accepted.

</frozen-after-approval>

## Code Map

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2ab.md`, sections 2, 6, 7, 8.
- `src/g3d/g3d.c`, g2o lines: 80-250, 253-290, 747-860, 9750, 10278, 10339, 13123, 14099, 15290-15541, 15589-15661.
- **Counts from the CD** (`codeptrs.py`): 148 opcode cells with 141 routines, 15 operands of 0x8c with 14 routines; 193 distinct in all outside the Linkage. g2o's `routine()` maps 196; g2r1 and g2s take out the three cell routines, which only instructions name.
- **Harness:** `g3ddiff.c` 3585, 3792, 5262, 6006, 6588, 7328; `g3d_position_suite.inc` 883, 990, 1006-1008 (`_g3drte`, `_g3dpos`, `_g3dpcl`, `_g3dpst`, `_g3dpvx`); `g3d_program_suite.inc` 973 (writes `_g3d_esi`, then `_g3drte`); `g3d_transform_suite.inc` 230; `tools/g3d_breaks.py` 98, 199. **[R]**
- **Observers** that read `_g3d_*` move to the typed fields each lane has already. One without such a field gets it.
- **Rows inherited:** entry-drop-ecx, entry-first-high, fetch-byte, native-drop-destination, native-keep-child-pc, native-omit-restore, al-fallback and the other fallback rows of g2q2 to g2z. All get a form that breaks the same behaviour. **[R]**

## Tasks & Acceptance

**Execution:**
- [ ] Redo trace section 8 on main after g2ab1. Correct this spec, remove the marks, and ask for approval.
- [ ] A script that checks the new tables, 148 cells and 52 other addresses, against the CD's bytes and the answers of the `routine()` it finds, **before** that goes. An address found there and not in the tables is reported, not dropped. Keep its output as evidence.
- [ ] `src/g3d/g3d.c` -- the handlers' signature and the interpreter; a paired N=200 checkpoint.
- [ ] `call_address` and its callers; the adapters and `routine()` go; another checkpoint.
- [ ] `SERVICE`, `native_thunk`, then the globals and macros; another.
- [ ] The harness and `tools/g3d_breaks.py` -- the observers and the rows; `check_break_verdicts.py`, `break_selection_snapshot.json`. New rows: disp-swap, disp-shared, disp-patched, run-ecx-first, run-ecx-later, run-edx, native-map-swap, native-opcode, native-outside, native-family, svc18-edi, svc18-ebp, svc20-ebx, svc50-ebp, state-six-cell, state-six-null, native-ebx, raw-esi, table-index.
- [ ] Queue and helpers; `docs/modules/g3d.md` (the register model's section goes), `docs/tools.md`, `deferred-work.md` (every entry owned by g2ab closed).

**Acceptance Criteria:**
- **Nothing left:** a search of `src/g3d/g3d.c` and the built DLL's symbols finds no `g3d_eax` to `g3d_ebp`, no `SET_`, no `routine(`, no function whose only caller was one of them. The compiler reports no unused function. `grep` for g2ab in the docs' deferred work finds only closed entries.
- **Table:** all 148 numbers reach the routine the CD's table names. Each number is run once in the lane. A cell changed to another opcode's address, and to a recorder outside, gives the CD's state and registers.
- **Addresses:** the hook resolves all 193, each to the routine the old `routine()` gave; `g3d_unmapped_targets` is 0 after load.
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2ab1's final counts.
- **Lanes:** every lane of g2m to g2ab1 passes with its keys byte-identical, the fallback recorders and g2t1's calls by address included.
- **Interpreter:** at `206e25c0` and at its return, the PC, EDI, ECX, EDX, EBX, EBP and EAX, whole; EBP only in runs of `+18`, `+1c` and `+50`. Programs that stop first, stop later, are invalid first (with a high half other than 0) and invalid later; two and three levels deep; a handler that starts a run and then ends; recorders at each level.
- **0x8c:** each of the 14 addresses from a built-in program; and by address three opcode routines (`e2620`, one that moves the PC, one that starts a run) and one of each other family: state and PC equal the CD's; an outside address that logs its seven registers, changes all of them and calls `+0x1c` with another EDI before it returns; the outer run's next opcode then logs its own. `e2621`, never mapped, traps in a child process and leaves its address in `g3d_unmapped`.
- **Scene state:** 0 to 5 and 7 as in g2z's lane; 6 with `[fd851]` = `e5b73`, and = a recorder outside, which logs no entry register: the CD's effects and exit; 6 with `[fd851]` = 0, `G+390` = 2 and no bit of `G+444` set: CD, baseline and candidate each fault in their own child process, with the same exception code and at address 0; one that returns fails; 6 with `G+390` not 2: the build is dropped and nothing is called.
- **Services:** the exit tables of `+0x04`, `+0x08`, `+0x18` to `+0x64` and of all nine callbacks: seven registers, whole, with seven tagged entry values, on every path their specs list, and the flags at `+0x40`. `+0x18`, `+0x1c`, `+0x20`, `+0x24`, `+0x28` and list 10 with a recorder that shows the entry's EBX, and EDI and EBP for the first two. `+0x50` as g2v's lane: ESI, EBP, and the heading in the run's EBX.
- **Junk run:** the build of Ask First 2 gives 0 differences in the lanes and the walk (N=2000 and 20000). As a control, junk in each of EDI, ECX, EDX, EBX and EBP at a nested run, and at 0x8c, is caught.
- **Rows:** with a frozen manifest of exact ids and both forms, every new and rewritten row is caught (completed comparison, exit 1, nonzero count, its own witness). A totals gate counts each id once.
- **ABI:** the ABI-off build has no `SERVICE` wrapper left; its probe calls all 22 Linkage entries and all nine callbacks.
- **Speed:** the paired walk's time is reported against 1.9g2ab1's; no gate.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2ab1's queue pass. In-game steps run with retail MAIN and with ours: both have 0x8c programs. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Codex, 2026-12-22 (`review-ab.md`): 1, 4, 5, 12 and the inventory gaps accepted; decisions 5, 6 and 7 were new.

Second review (`review2-ab.md`): 1, 2 and 3 accepted. One dispatcher keeps the addresses, the fallbacks and state 6, so the first and third to seventh questions are gone.

Third review (`review3.md`): 4 and 5 accepted. 1: the approved removals of g2r1 and g2s stay, and the map has 193. 2: the constants stay, and the loss is stated in Ask First 1.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2ab1's
