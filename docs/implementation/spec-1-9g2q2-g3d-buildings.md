---
title: "Story 1.9, slice g2q2: G3D's buildings pass typed values"
type: 'refactor'
created: '2026-12-21'
status: 'done'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2q1 is committed
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's generic buildings (0x49) still pass values through the register-model globals (`eax`..`edi`, `SET_*`): about 200 lines of register use in 415 lines of source.

**Approach:** Give them typed parameters, results and locals. Nothing the game draws or stores changes. One register that no code is known to read is corrected to retail's value (Ask First 1). g2n's mirror `publish_eye_turned` and the register wrapper `apparent_size` go.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`:**

| Family | CD | Ours |
|---|---|---|
| Opcode and kinds | `e997d` 0x49, `e9888`/`98a2`/`98bc`/`98d6` | `op_building`, `building_kind`, `building_0..3` |
| Colours | `e97d6` | `building_colours` |
| Bodies | `f5200`, `f5a30`, `f6290`, `f6b00` | `building_head`, `_size`, `_wall`, `_run`, `_box`, `_octagon` |
| Deleted | -- | `publish_eye_turned`, `apparent_size` |

**Always:**
- **Order:** image and GLOBAL reads and stores keep today's order.
- **Arithmetic:**
  - the six eye tests are signed words with wrapped bounds;
  - the radius, the detail choice and all size cuts are unsigned words;
  - kind 2 narrows from the original half sizes and keeps the narrowed ones for the walls; kind 1's additions follow the walls; only boxes set `206f90f6`;
  - the size divide is the repaired one inside `size_quotient`.
- **Template run:** EDI = GLOBAL (Ask First 1), PC restored. `G+1174` is set only off the map and cleared always, through a re-read GLOBAL.
- **Colour run:** context `206f919c` = 0; it and the PC are restored, and only then are `206f9125`, `G+c90` and `G+ca0` cleared. Colour `ffff` clears them even on the map; other colours do nothing there.
- **Colour run's EDI:** retail's value is definite, and it is passed as a parameter. The low half is the depth word before halving. The high half is GLOBAL's, or, when `206f917e` was already set, that of the EDI 0x49 was entered with. From the scatter it is GLOBAL's.
- **Dispatch:** `op_building` still reads the pointer from `206fdb9c`. The four CD addresses there go straight to the typed `building_kind`. For any other address, `op_building` publishes AX, BX, CX, DX, SI and EDI and calls `routine()`. `building_0..3` stay in `routine()` as adapters that read AX, BX, CX, DX, SI and EDI once and pass them on. The `SCATTERED` stubs (g2s) do the same.
- **G3D-14 stays fixed:** with the eye inside kind 1 off the map, ours marks `G+832` and goes on; the CD crashes.
- **Residues:** static reading found no reader of any other register these routines leave (trace §D). That is not proof. `implementer.md` audits each routine and caller, 0x8c callbacks, the import bridge (it forwards ECX and EDX), the registers `interpret_program` passes to a nested program's first opcode, and carry and sign. If a read turns up, add a named mirror, record it and report it. Never leave it unpublished.

**Never:**
- Change strips and lights (g2q1), `size_quotient`, scatter (g2s) beyond its stubs, or `eye_in_object_turned`.
- Run kind 1 on the CD with the eye inside *off* the map. On the map it is safe and must be compared.
- Change a pin, witness or existing lane key to pass, or edit helpers while a queue runs.

**Ask First:**
1. **Correct EDI into the template run?** Retail loads GLOBAL first (`f59e7`, `f6247`, `f6ab7`, `f790b`). Ours passes GLOBAL's high half with the depth in the low half. No reader is known. *Recommendation: yes, pass `G`, as retail does.* The old tree then differs from the CD at exactly that field at four call sites.
2. **EDI into the colour run.** *Recommendation: pass retail's value, as above, through one parameter.* It costs a parameter that nothing is known to read. The alternative, passing `G`, is simpler but differs from retail.

**Decided (2026-12-21, user):** approved at Checkpoint 1. Ask First 1: pass GLOBAL, as retail does. Ask First 2: pass retail's value through one parameter. Later the same day the user approved one addition, for the address rule all G3D slices share (g2s Ask First 1): the Dispatch sentence on any other address, and its lane vector.

**Decided (2026-12-25, user):** EBX, ECX, EDX and EBP as a 0x8c callback in an overwritten colour program or template sees them are restored to the CD's values, by named mirrors just before the two nested runs. The Leftovers criterion allows these mirrors.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; later slices move them. Recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2q/trace-g2q.md`.
- `src/g3d/g3d.c`: 5377-5402, 9865-10280. Outside: 12976-13000, `routine()` 15468-15471.
- **Reuse:** `size_quotient`, `run_program`, `dispatch_program`, `eye_in_object_turned`.
- **Shapes:** `struct building { x, base, z, height, width, depth }` in, and a small struct for the halved sizes and the top out of `building_head`.
- **Inherited observations:** `POS_BUILD` records all seven registers at `e99db` and stops there (`g3d_position_suite.inc` 545-546, 632, 664). Those records must stay byte-identical, and the old vectors must still stop there. The observed build rebuilds the registers from the typed arguments, the entry registers and the formula in today's `publish_eye_turned`, which moves into the observer. The game's code publishes none of them. New kinds run on past the call.
- `tools/g3d_breaks.py`: 17 inherited `bld-*` rows (348-364) edit lines in scope and need a baseline and a candidate form. `bld-kind-neg` edits `op_building`.
- `observe_position.py:170` anchors on the `routine(...)` call text in `op_building`.
- **Queue:** derive it from 1.9g2q1's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [x] Worktree from main after 1.9g2q1; re-derive line numbers, pins, totals and the identity reference.
- [x] Reach first: count executions and branches of 0x49 by kind, colour and map state at N=20000, before any row is written.
- [x] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [x] `g3d_position_suite.inc` -- traps and vectors; freeze the inventory with its negative controls.
- [x] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 17 rows, and new rows for the two EDI values, the colour context and the scatter arguments. The template-EDI row has a candidate form only: the baseline already has that fault.
- [x] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** Given both trees, when they run paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), then there are 0 differences and both footers equal 1.9g2q1's final counts.
- **Lane:** Given CD, baseline and candidate, when the extended lane runs, then CD and candidate have 0 differences, the baseline differs only in EDI at the four template calls (at the entry trap, and where a template program records it), and every inherited key is byte-identical. It covers:
  - every kind with colours 0-7 and `ffff`, map on and off; entry through the scatter stubs;
  - one entry of `206fdb9c` replaced by a recorder outside the image, which notes the six registers;
  - each eye face, one either side; kind 1 with the eye inside on the map against the CD, and off the map between our two trees only, where `G+832` is `e` and the building completes;
  - the 0x5f/0x6d tie; sizes `f`, `10`, `1c`-`21`, `ffff`; texture limits 3, 4, 5; lit and unlit walls; ambient 0 and `7fff`;
  - the template and colour runs before, at entry and after, with a wrong-EDI control for each. The colour run is entered with `206f917e` set and clear, and with an entry EDI whose high half is not GLOBAL's. The template and the colour table can each also hold a program that records state and EDI, stops, or hits an invalid opcode.
- **Comparison contract:** Given each new trap, then its live fields are listed. Typed arguments and results are captured directly, zero included, with a flag that says so. Each new field has a wrong-value and an equal-but-invalid control on each side, and all fail closed.
- **Rows:** Given a frozen manifest of exact row ids with a baseline and a candidate form, when it is scored, then every new row is caught (completed comparison, exit 1, nonzero count, its own witness), every inherited row keeps its verdict (`bld-wall-len` stays equivalent) except that `bld-colour-none` and `bld-1174` may become caught, with witnesses at `e9801` and at the template's entry, where the new traps see what the template's end used to hide, and a totals gate counts each id once.
- **Residues:** Given poison of EAX, EBX, ECX, EDX, EBP, EDI and the modelled flags after every converted routine and before the colour run (except EDI there, and any other input the audit finds live), when the lane, the walk (N=2000 and 20000) and g2m's stock pass run, then nothing changes. Each script asserts how many sites it changed.
- **Leftovers:** Given the scope table's routines, then no register-model global or `SET_*` remains, except the program pointer the interpreter hands each opcode, the EDI 0x49 is entered with, and the named adapters `building_0..3` and the `SCATTERED` stubs.
- **Identity:** Given both builds, then only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the same serial steps and counts as 1.9g2q1's queue pass. Helpers are frozen before the smoke run; smoke, resume and full runs verify their seals.

## Implementation Notes

## Spec Change Log

- 2026-12-21: rewritten after the first review (REVISE); the first draft is `spec-draft1-q.md`. Split into two slices.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2q/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2q1's

The quick queue passed on 2026-12-26: `/media/steve/Data/openfs98/p19g2q2/run.NY0SpZ`, `queue.done` -> `acceptance.sha256` = `60674a3c5289697099f707da5b91355957310cdef47c5fbd67ac83b3dfafc30f` (231 files). A quick run is not a full acceptance.

- **Totals:** this slice's rows 35/35 on the baseline and 36/36 on the candidate. Walks on both trees at N=20000 with 0 differences and equal counts.
- **Companion lane:** 41,322 keys, 0 differences; 1.9g2q1's keys are unchanged.
- **Direct3D and registers:** the candidate's contracts pass.
- **Left out:** flights, matrices, the inherited rows and poison modes, sound extras, width parity, the mutated probes, the WINDOW step, and the baseline's Direct3D and register steps. 1.9g2r1's full queue tests both slices together.
- **Landing:** tested on 7272b5a plus g2o, g2p and g2q1, merged onto dc008cd. `src/g3d`, the lane and the rows equal the tested files.
