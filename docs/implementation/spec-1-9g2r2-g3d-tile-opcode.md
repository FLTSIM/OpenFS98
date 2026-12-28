---
title: "Story 1.9, slice g2r2: G3D's ground tile opcode and its modes pass typed values"
type: 'refactor'
created: '2026-12-21'
status: 'done'
route: 'dispatch'
baseline_commit: 'a856505'
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's ground tile opcode (0x3d), its modes and its texture names still pass values through the register-model globals (`eax`..`edi`, `SET_*`): 13 routines, about 170 lines of register use in 395 lines of source.

**Approach:** Give them typed parameters, results and locals. Nothing the game draws or stores changes, and each nested program starts with the EDI retail gives it.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`:**

| Family | CD | Ours |
|---|---|---|
| Opcode | `ea8b2` 0x3d | `op_tile` |
| Modes | `ead2e`, `eaac3`, `eab2b`, `eab8d`, `eabfa`/`eac94` | `tile_mode_22`, `_11`, `_33`, `_44`, `tile_lit`, `tile_program_at` |
| Names | `eae9a`, `eaeea`, `eaf09` | `tile_texture`, `hex_byte`, `tile_kind_name` |
| Rest | `eae34`, `eae82`, `ea7d0` (0x8c) | `tile_out`, `tile_after`, `tile_texture_origin` |

**Always:**
- **Early exits in 0x3d:** all eleven words and the PC are stored before mode 0 returns. Mode 22 leaves before the corners are made. An unknown mode stops after them.
- **Arithmetic:** the shift by 5 is a signed word shift; the detail test is signed on a one's complement magnitude; the height change is a 48-bit subtract with borrow and add with carry.
- **Modes:** `206fdc37` = 1 after mode 22 and after both lit kinds, even when nothing is drawn. Mode 11 clears and restores the context `206f919c`; 33, 44 and 22 leave it alone. All four restore the PC. Only modes 11, 55 and 44 scatter, and the lit kinds do not. Kinds `80` and up read past the height table through `retail_word`.
- **EDI into the four nested runs, as retail has it:**
  - modes 11 (and 55), 33 and 44 (`eab0f`, `eab81`, `eabe4`): the last corner `eae34` tested, the point table plus `10` x i. Corner i (0-3) is the first that brings the running AND to 0. `tile_out` returns that address, or 0 when the tile is out, and the modes pass it on;
  - mode 22 (`eae0b`): GLOBAL.
- **0x8c callback:** `tile_texture_origin` reads GLOBAL itself and takes nothing.
- **Outside callers and callees:** `tile_after` passes nothing to `tile_scatter`. The `206fdc37` flag that `op_run_and_queue` reads is unchanged.
- **Residues:** static reading found no reader of any other register these routines leave (trace §D). That is not proof. `implementer.md` audits each routine and caller, 0x8c callbacks, the import bridge (it forwards ECX and EDX), the registers `interpret_program` passes to a nested program's first opcode, and carry and sign. If a read turns up, add a named mirror, record it and report it. Never leave it unpublished.

**Never:**
- Change the drawing (g2r1), scatter code, its generator or its eye (g2s), `view_turned_cofactors` or the queues.
- Remove `publish_eye_offsets_cx`; `eb106` still needs it.
- Change a pin, witness or existing lane key to pass, or edit helpers while a queue runs.

**Ask First:**
1. **EDI into the programs of modes 11, 33 and 44.** No opcode handler was found that reads it, though the interpreter would hand it to a native callback. *Recommendation: pass retail's value, the last corner tested.* It is definite and costs one return value.

**Decided (2026-12-21, user):** approved at Checkpoint 1. Ask First 1: pass retail's value, the last corner tested.

**Decided (2026-12-27, user; place corrected with the user's approval 2026-12-28):** in the scatter that `tile_after` starts, AL, ESI and EDI at the scatter's eye calls may differ from the CD, and the lane does not compare registers at the scatter's internal traps, provided the code review also finds that nothing reads them. 1.9g2s rewrites that code.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; later slices move them. Recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2q/trace-g2r.md`.
- `src/g3d/g3d.c`: 12814-12935, 13232-13504. Out of scope between them: 12937-13230. `routine()` 15414, 15432.
- **Reuse:** `table_point` and `table_outcode` as g2q1 leaves them, `dispatch_program`, `sar16`, `retail_word`.
- **Shapes:** `uint32_t tile_out(void)`; `uint32_t tile_texture(uint8_t kind)`; `uint16_t hex_byte(uint8_t)`.
- **Harness:** `g3ddiff.c` 2620; `POS_TILE_OP` in `g3d_position_suite.inc` (keys must not change); `tile-lit-88`, `tile-lit-89`. `observe_position.py` anchors on the mode test in `op_tile`.
- `tools/g3d_breaks.py`: 10 inherited `tile-*` rows need a baseline and a candidate form: hex, name-season, detail, height48, mode-55, 33-kind, season-south, lit, origin, out.
- **Queue:** derive it from 1.9g2r1's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [x] Worktree from main after 1.9g2r1; re-derive line numbers, pins, totals and the identity reference.
- [x] Reach first: count executions and branches of 0x3d by mode, kind class, corner i and season at N=20000, before any row is written.
- [x] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [x] `g3d_position_suite.inc` -- new kinds, traps and vectors; freeze the inventory with its negative controls.
- [x] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 10 rows and about 8 new rows: mode context, mode PC, mode EDI, corner order, flag after an undrawn mode, mode-0 PC, unknown mode, scatter gate.
- [x] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** Given both trees, when they run paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), then there are 0 differences and both footers equal 1.9g2r1's final counts.
- **Lane:** Given CD, baseline and candidate, when the extended lane runs, then there are 0 differences and every inherited key is byte-identical. It covers:
  - each detail limit and its neighbour, both signs; borrow and carry through all three words;
  - mode 0, an unknown mode and every known one, with `206f917c` set and clear;
  - the kind limits `e`/`f`, `7f`/`80`, `8f`/`90`; kinds 6 and 7; kinds d and e in all four seasons, north and south; hex digits 9 and a; heights for kinds `80` and up;
  - the tile in view because of corner 0, 1, 2 and 3 in turn, and out of view; and in view with no corner itself visible (outcodes such as `01` and `02`, whose AND is 0), with the second corner's address passed on;
  - each of the four nested runs before, at entry (EDI compared) and after, with a wrong-EDI control for each, and with programs that record state and EDI, call `ea7d0`, stop, and hit an invalid opcode.
- **Comparison contract:** Given each new trap, then its live fields are listed. Typed arguments and results are captured directly, zero included, with a flag that says so. Each new field has a wrong-value and an equal-but-invalid control on each side, and all fail closed.
- **Rows:** Given a frozen manifest of exact row ids with a baseline and a candidate form, when it is scored, then every new row is caught (completed comparison, exit 1, nonzero count, its own witness), every inherited row keeps its verdict, and a totals gate counts each id once.
- **Residues:** Given poison of EAX, EBX, ECX, EDX, EBP, EDI and the modelled flags after every converted routine and before each nested run (EDI excepted there, since it is compared), when the lane, the walk (N=2000 and 20000) and g2m's stock pass run, then nothing changes. Each script asserts how many sites it changed.
- **Leftovers:** Given the scope table's routines, then no register-model global or `SET_*` remains, except the program pointer the interpreter hands each opcode.
- **Identity:** Given both builds, then only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the same serial steps and counts as 1.9g2r1's queue pass. Helpers are frozen before the smoke run; smoke, resume and full runs verify their seals.

## Implementation Notes

**Results (2026-12-28).** Quick queue passed (prep to verdict 2:01; 1.9g2r1's full queue took 17:32); the smoke run before it passed on its second start, after a row total left over from 1.9g2r1 was corrected in the helpers. The quick queue leaves out the flights, the inherited rows and the inherited poison modes; the next full queue runs them.

- Walk, N=200 and N=20000, both x87 forms and mesh-C, both trees: 0 differ, 1.9g2r1's final counts. Lane: 50,380 keys, 0 differ. Rows: 8 of 8 caught on both trees; the 10 inherited rows keep their verdicts. Only `G3D.DLL` changes.
- EBX, ECX, EDX and EBP at the four nested runs are now the CD's, through named mirrors, since a native 0x8c callback sees them. The baseline left other values there; they are listed differences of the baseline only.
- Review (Sonnet 5.6): no fault in the C. 30 mode 0x22 vectors did nothing and no vector carried out of the low height word; both fixed, and the lane now fails when a tile vector does not reach what it is named for.
- The review found nothing that reads AL, ESI or EDI in the scatter. The difference was measured at the scatter's eye calls (`b553`, `6a34`); no tile vector reaches the sin and cos call at `206e6b19`.

## Spec Change Log

- 2026-12-21: rewritten after the first review (REVISE); the first draft is `spec-draft1-r.md`. Split into two slices.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2q/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2r1's
