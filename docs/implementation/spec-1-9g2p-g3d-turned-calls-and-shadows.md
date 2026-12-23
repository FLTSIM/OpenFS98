---
title: "Story 1.9, slice g2p: G3D's turned calls and shadows pass typed values"
type: 'refactor'
created: '2026-12-21'
status: 'done'
route: 'dispatch'
baseline_commit: '6034cc3'
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's turned calls (a nested drawing program run with the eye, sun and view turned) and its shadows still pass values through the register-model globals (`eax`..`edi`, `SET_*`): 29 routines, about 350 lines of register use.

**Approach:** Give them typed parameters, results and locals. Nothing the game draws or stores changes, and no register mirror is added.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`:**

| Family | CD | Ours |
|---|---|---|
| Saved state | `206ef162`, `206ef1e0` | `transform_push`, `transform_pop`: a caller-owned typed state |
| Turning | `206ef25e` | `transform_turn`, `turn_term`, `turn_pair`, `turn_word`, `turn_rows` |
| Turned calls | `206eefe0` 0x33, `206efdf4` 0x3b, `206efe9b` 0x46 | `op_turned_call`, `op_turned_call_var`, `op_moved_call`, `transform_run`, `angle_plus` |
| Onto the ground | `206e7047`, `206e70f5`, `206e897f` | `along_sun`, `onto_ground`, `sun_rotate`, `shadow_scale`; `ground_words` goes |
| Object shadows | `206e723f` 0x40, `206e8bda` 0x82, `206e747f` 0x41, `206e87d1` 0x4a, `206e7dce` | `op_shadow`, `op_own_shadow`, `op_object_shadow`, `op_shadow_run`, `shadow_object_46` |
| Shadow vector and matrix | `206e7693`, `206e75d3`, `206e8030` | `times_signed`, `shadow_pair`, `shadow_vector_turn`, `shadow_angles`, `shadow_turn`, `turn_columns`, `shadow_matrix_turn` |

**Always:**
- **Order:** every image and GLOBAL read and store stays in retail order. In particular:
  - 0x3b stores each angle before it reads the next record word, while 0x41 and 0x4a read all three first; the record may overlap GLOBAL `+0x5c8`.
  - 0x46 stores the angle word, then reads the variable.
  - 0x40 stores `206fd8e7` before its second stop test, and a stop leaves the PC where it was.
- **Scratch cells stay:** `turn_pair` and `shadow_pair` store their products, and `turn_rows` and `turn_columns` their three first results, in the image before either destination changes. Locals must not remove those stores or the order they are read back in. The `206f91c1..d3` subtractions in 0x40 keep their store widths and order (the latitude one is a dword, then a word, unlike `store48`).
- **Arithmetic:**
  - `transform_turn` tests each angle for zero as a dword, so the next word counts. 0x46 first tests the OR of its three angle *words* and skips the turn when that is 0. 0x46 in a shadow turns its matrix and vector always.
  - 0x40 uses only the low dword of the 48-bit height difference, in a full signed 64-bit product. Its two divides and `along_sun`'s are the host-repaired ones (`fs98_idiv32`). `along_sun` wraps its subtraction, then clamps.
  - `times_signed` and `shadow_pair` work on unsigned magnitudes, `0x80000000` included. 32-bit products wrap, shifts by `cl` keep their 5-bit mask, and `-0x8000` stays `0x8000`.
  - `turn_word` saturates and `sun_rotate` does not. `turn_pair` and `shadow_pair` round differently and stay separate.
- **What each run restores:**
  - Turned calls restore exactly the pushed list.
  - 0x41 restores `G+0x832` and the angles.
  - 0x4a restores its seven words and three counters even when the sun is too low to run the program.
  - 0x46 in a shadow restores the sun matrix, angles and eye.
  - 0x82 restores the context and PC and moves on by `0x14` even when 0x40 stops.
  - The shadow vector is never restored: its turns add up. Everything else a nested program changes persists.
- **Nested programs:** all six runs start with EDI = GLOBAL, passed explicitly. GLOBAL and the PC are re-read afterwards wherever retail does.
- **Residues:** static reading found no reader of a register these routines leave (trace §A), which is not proof. Before any mirror decision, `implementer.md` audits each routine and caller, including native callbacks reached through 0x8c, the import bridge (it forwards ECX and EDX, for example into `WINDOW_COFACTORS` right after `transform_turn`), EDI, and the modelled carry and sign. If a read turns up, add a named mirror as g2o did, record it and report it. Never leave it unpublished.
- **Outside callers:** `op_ground_points` and `op_shaded_points` change only where they call `ground_words`; `view_turn_to` and `view_turned_cofactors` only at their calls into this slice. `view_turned_cofactors` carries EBX, ECX and EDX across `transform_pop` and must keep doing so.
- **Retail bug, kept:** no code found in any shipped module gives the shadow's sun vector (`206fd8ff/903/907`) a starting value, so it stays zero and `map_facing_core` never hides a face in an object's shadow. A write through a computed address is not ruled out; the register entry says so. Add a new G3D id to `docs/retail-bugs.md`, mark the code RETAIL BUG (kept), and leave the fix for porting. `g3ddiff` seeds those words at random and stays as it is.

**Never:**
- Change retail-ABI behaviour, `op_map_call` (0x3f, already typed), strips, lights or buildings (g2q), tiles (g2s), approach or runway code, or the queues (g2x).
- Remove or alter g2n's and g2o's mirrors.
- Change a pin, witness or existing lane key to pass, or edit helpers while a queue runs.

**Decided (2026-12-21, user):** approved at Checkpoint 1 as one slice; work starts once 1.9g2o is on main.

**Decided (2026-12-21, user):** the code may be written before 1.9g2o is on main, in a worktree on main 2744ad4 plus the uncommitted g2o tree. Long runs still wait.

**Decided (2026-12-22, user):** one baseline exception is accepted. In the made-up vector `call33-scratch-overlap`, GLOBAL lies inside G3D's own data, so the eye lies on a scratch product. The code before this slice kept the products in locals, while the CD reads them back from memory, so the baseline turns the eye differently there. The new code matches the CD. The comparison accepts exactly 26 trap and field pairs (4 in `ifd1c0`, 22 in `gcdc`, occurrence 0, both placements), only against the baseline, and fails if one is missing or another appears.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree. Recheck them on the real base.

- **Source trace:** `~/openfs98-verify/p19g2p/trace.md` (scope, traps, vectors, rows, poison sites).
- `src/g3d/g3d.c`: 6154-6253, 7241-7352, 7431-7489, 7859-8131, 8138-8340. Outside calls: 7370, 7403, 9795, 13518, 13523, 13529. `transform_state` already exists and is caller-owned. Reader of the shadow vector: `map_facing_core` 2900.
- **Reuse:** `load48`/`store48`, `fs98_idiv32` for `along_sun`, the typed variable lookup at 1227, and `op_map_call` 5562 as the model for a nested run.
- `tools/difftest/g3d_position_suite.inc`: 133 of 160 vectors used, trap-name cap 64. Both need raising, with their overflow guards kept. New record fields belong to the new kinds only: trace §D's list plus the context `206f91b7`, the shadow counter `206fd8dd`, the stop word `206fd204` and the scratch cells.
  - It discards `call_ours`'s return value (`:921`), and its vertex check falls back to image values when a returned vertex is all zero (`:970-979`). The new kinds must do neither.
  - Every UTIL `+0x2c` call gets one trap key, `6b19` (`:587-614`). The new sine/cosine sites, UTIL `+0x40` and the WINDOW matrix calls need keys by call site.
- `tools/g3d_breaks.py`: no inherited row edits a line in scope. `al-view-heading`, `tile-cofactor-heading`, `map-sun` and the 0x1a/0x29 rows anchor nearby and must still apply.
- `interpret_program` (752-773), the 0x8c thunk (1098-1107, 15307) and the import bridge (682-684) are where a residue could still be read.
- `observe_surface.py:256` (queue helper) anchors on the `ground_words` call text.
- **Coverage today:** the default walk emits each of the seven opcodes 7,000-11,000 times at N=20000. Executions and branches have never been counted, and no program-suite case uses them.
- **Queue:** derive it from g2o's final helpers. By g2o's plan T1 (mesh), T3 (HG2D), T4 (probe helpers) and T5 (MAIN) should bind against g2o's sealed full run.

## Tasks & Acceptance

**Execution:**
- [x] Worktree `~/source/OpenFS98-19g2p` from main after g2o; run folders on the Data drive; re-derive line numbers, pins, totals and the identity reference.
- [x] Reach first: count executions and branches of the seven opcodes in the default walk at N=20000, before any break row is written.
- [x] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [x] `tools/difftest/g3d_position_suite.inc` -- new kinds, traps and vectors; freeze the inventory with its negative controls.
- [x] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- 25-30 rows, each with a field- and trap-specific witness and a lane chosen from the measured reach.
- [x] Queue and helpers, derived from g2o's.
- [x] `docs/modules/g3d.md`, `docs/retail-bugs.md`, `docs/tools.md`, `docs/implementation/deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** Given both trees, when they run paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), then there are 0 differences and both footers equal g2o's final counts.
- **Lane:** Given CD, baseline and candidate, when the extended lane runs, then there are 0 differences and every g2n and g2o key is byte-identical. It covers:
  - all eight zero/nonzero angle combinations for 0x33, 0x3b (map on and off), 0x46 and 0x46 in a shadow, plus zero angle words with nonzero next words, for all three at once too;
  - overlapping records and variables; shifts 0, 3, 16, 17, 31, 32 and 33; saturation both ways; the `0x80000000` magnitude;
  - `onto_ground` over all eight states of `G+0xdca`, `206f91bd` and `206fd8dd`, a zero sun Y and both clamps, comparing the returned point;
  - 0x40 at each gate, both 48-bit borrows and both stops at their exact limits; 0x82 normal and stopped; 0x41 and 0x4a on both sides of their gates;
  - each of the six nested runs observed before, at entry and after, with programs that record state and EDI, turn again, stop, and hit an invalid opcode;
  - the shadow vector carried over two calls in a row, and starting from zero.
- **Comparison contract:** Given each new trap, then its live fields are listed. Typed arguments and results are captured directly, zero included, with a flag that says they were captured. Each new field has a wrong-value and an equal-but-invalid control on each side, and all fail closed.
- **Rows:** Given a frozen manifest of exact row ids, with a baseline and a candidate form for every row that has both, when it is scored, then every new row is caught (completed comparison, exit 1, nonzero count, its own witness), every inherited row keeps its verdict, and a totals gate counts each id once.
- **Residues:** Given poison of EAX, EBX, ECX, EDX, EBP, EDI and the modelled flags after every converted routine (except the three values `view_turned_cofactors` carries over the pop) and before every nested run (except EDI), when the lane, the default walk (N=2000 and 20000) and g2m's stock pass run, then nothing changes; and when a nested program is given a wrong EDI, then it is caught. MAIN's own EBP, which the CD passes out of `+0x48` untouched, is put back only at that exit, so a reader on the way still shows. Each poison script asserts how many sites it changed.
- **Leftovers:** Given the scope table's routines, when they are searched, then no register-model global or `SET_*` remains except the interpreter's program pointer.
- **Identity:** Given both builds, then only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial:** WINDOW paired N=20000, 74 software flights per tree and mode, 8 Direct3D flights per tree, and `reg_contracts.sh G3D` all pass.
- **Process:** helpers are frozen before the smoke run; smoke, resume and full runs verify their seals; each reused step logs its binding, with both refusal controls run.

## Implementation Notes

Running notes, the reach counts, the residue audit and the smoke runs are in `/media/steve/Data/openfs98/p19g2p/implementer.md`. Codex gpt-6.2-sol reviewed the code in three rounds and the whole once more after the queue.

The first smoke run stopped on a race in `tools/private_workers.py`: `pidfd_open` answers EINVAL for a process that is being reaped, and the worker was quarantined. It now counts as gone only if the process is gone or a zombie.

## Spec Change Log

## Review Triage Log

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against g2o's

The full queue passed on 2026-12-23: `/media/steve/Data/openfs98/p19g2p/run.zxStou`, `queue.done` -> `acceptance.sha256` = `00cdeedd85b6b3372f93b933f4a45f2ca95b723aa5aa696ff9bb03bac1a3f900` (5,428 files, re-verified).

- **Totals:** on both trees matrix 166/167 + position rows 68/68 = 234/235. The sole miss is the known `plane-facet-skip`.
- **Companion lane:** 12,542 keys, 0 differences apart from the accepted baseline exception (`call33-scratch-overlap`).
- **Flights:** 74 of 74 per tree and mode. With sound, ANTILLES (both modes) and STKITTS (all ours) were nondeterministic or differed, on both trees alike; without it they matched.
- **Reuse:** T1, T3, T4 and T5 were imported from 1.9g2o's run; T2 ran fresh (DEMO.DLL changed in 1.10b3), T6 too (no `window-opcode-evidence.txt`).
- **Timing:** 09:26:15, on a machine shared with other tests, against 09:15:24 for g2o.
- **Landing:** tested on 7272b5a plus g2o, merged onto 344df64. `src/g3d`, the lane, the rows and `private_workers.py` equal the tested files; only `docs/`, the selection snapshot and `tools/check_break_verdicts.py` needed merging.
