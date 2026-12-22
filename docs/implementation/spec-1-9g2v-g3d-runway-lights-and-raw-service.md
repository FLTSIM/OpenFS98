---
title: "Story 1.9, slice g2v: G3D's runway lights pass typed values, and the raw runway service"
type: 'refactor'
created: '2026-12-21'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2u2 is committed
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** the last two runway callbacks, the lights and the ends' approach lights, still use the register-model globals (`eax`..`edi`, `SET_*`): 12 routines, about 210 register lines. Linkage `+0x50`, the runway with a register interface, has no written contract.

**Approach:** Give the routines typed parameters, results and locals. Keep `+0x50` as one named adapter with a written contract. Nothing the game draws or stores changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (addresses drop `206`; image cells drop `2070`):

| Family | CD | Ours |
|---|---|---|
| Lights | `f3370` | `runway_lights` |
| Rows | `f371a`, `f36d0`, `f36c1`, `f3773`, `f3780`, `f378d`, `f37bd` | `runway_light_spacing`, `_split`, `_run`, `_edges_near`, `_edges_far`, `_edges`, `_line` |
| Bars | `f37f5`, `f382e`, `f3857` | `runway_light_bar`, `_row`, `runway_colour` |
| Approach | `f32e7`, `f333f` | `runway_approach_lights`, `runway_end_lights` |
| Service | `f2220` as Linkage `+0x50` | `runway_svc` |

**Always:**
- **The split returns more than the list.** `f36d0` run on both sides of the split point leaves AX = one step before the near row and CX = the far row's count. With touchdown-zone lights a second split starts from those two values. Pass them back as a typed result.
- **The "both edges" flag is a value, not a choice.** It is what retail has in DX at that call: 0 for the centreline, else the step; for the first zone split AX + `ebda` - `76c`; for the second BX - `ebd6` + `76c`, both in 16 bits, even when the eye replaces the split point. Not 0 draws both edge rows; 0 draws one row in the middle.
- **Spacing:** the range is AX - BX in 16 bits, sign extended, and divided *unsigned* with the repair, twice. Each end moves in by the step plus the remainder `sar` 1. BP returns the eye `ebe8`. The colours `fe1c`, `fe1e` and the step `ebe0` go to the image and are read back from it.
- **Extra light at a displaced threshold:** the eye's side is tested before the spacing, on the unmoved end. The count may wrap to 0.
- **Bars:** the colour for beyond the eye is taken when z is above it, signed; equality takes the other. Colour 0 draws nothing.
- **Order** of the program is retail's: centreline, edges, far threshold, near threshold, far overrun, near overrun. The unread store at `fe20` stays.
- **Approach ends:** `+28` first, then `+34`. The 12 bytes are copied from the last to the first. Bit 0 of `ebf6` is cleared when the threshold is displaced. The view block's `+10` = 1 stops both ends.
- **Interface from g2t2:** `(void)approach_lights(V(0x2070ebee), 0)`. The address is the real one, never a copy: pattern 1 reads `+1204` from it, `fdf2`. The builder does not turn the view and leaves the PC in its own program; 0x8c puts the PC back, so the callback must not be called any other way.
- **Raw service `+0x50`, retail-ABI builds:** the `SERVICE_RAW` adapter stays.
  - In: ESI = the record. EBP goes through to the run's opcodes.
  - Out: EBX, ESI, EDI and EBP as they came in, on every path. EDX = the program's address (`2070f01c` in this image). EAX and ECX by how the run ends:

    | The run ends at | EAX | ECX |
    |---|---|---|
    | its first opcode, a stop | the stop cell `206fd204`, whole: 1 after 0x22 | GLOBAL |
    | a later stop | the same: any value but 0 stops the run and is returned | that opcode's PC |
    | its first word, invalid | high half of the program's address, low half the word | GLOBAL |
    | a later word, invalid | the word, high half 0 | that word's PC |

  - No shipped module was found to call it (trace §D); other modules still can.
- **Retail bugs, kept** (static readings; a pattern search found neither in the CD's scenery):
  - (e) the zone splits' flag can be exactly 0, for example at length 4160 with both displacements 500; its edge lights then lie on the centreline;
  - (f) a threshold displacement of `8000` or more can make a row's count 0, and 0x35 then loops 2^32 times.
- **Callbacks** keep the form `void f(void)` and their `routine()` entries until g2ab, with the startup check over `code_targets` and the fallback for unexpected addresses. This assumes the address rule proposed in g2s Ask First 1.
- **ABI-off builds:** `+0x50` holds a typed `void (*fs98_g3d_runway)(fs98_addr record)`, the function the opcode calls. `+0x48` and `+0x4c` are g2t2's.
- **Residues:** static reading found no reader of any other register these routines leave (trace §E). That is not proof: `implementer.md` audits each routine and caller, 0x8c callbacks, the registers the approach lights' run is entered with, and carry and sign. If a read turns up, add a named mirror and report it.

**Never:**
- Change the approach builder (g2t2), g2u1's or g2u2's routines, `SERVICE_RAW` itself, or `+0x48`, `+0x4c`.
- Let a program with bug (f)'s count of 0 run.
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:** nothing. Every value here is definite in retail and is reproduced.

**Decided (2026-12-21, user):** approved at Checkpoint 1. No open questions.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2u/trace-g2v.md`. The builder's interface: `/media/steve/Data/openfs98/p19g2s/trace-g2t.md` §1.
- `src/g3d/g3d.c`: 10880-10886, 11662-12041, 12206-12212. `SERVICE_RAW` 275. `routine()` 15427-15428, `g3d_install` 15592-15630. `include/fs98/g3d.h` for the type. ABI-off probe: `abi_probe.c` in the last queue's helpers (now `~/openfs98-verify/p19g2o/helpers`, read-only).
- **Shapes:** `struct light_span { uint16_t far_end, near_end, count, step; }`; `uint32_t runway_light_split(uint32_t list, struct light_span *, uint16_t both_edges, uint16_t at)`; `uint32_t runway_light_bar(uint32_t list, uint16_t z, uint16_t x1, uint16_t x2, uint16_t count, uint16_t beyond, uint16_t before)`; `void runway_end_lights(uint32_t end, uint16_t z, uint16_t displacement)`.
- **Reuse:** `fs98_div16`, `sar16`, `approach_lights`, g2u1's `runway(record)`.
- **Harness:** `op_records` (`g3ddiff.c` 4563) calls `+0x50` four times a case and compares all seven registers. g2u1's lane and its trap at `e37a2`.
- `tools/g3d_breaks.py`: eight inherited rows need a baseline and a candidate form: rw-end-header, -lights-on, -light-spacing, -light-split, -light-one, -light-bar-side, -edge-colour, -zone-lights.
- **Queue:** derive it from 1.9g2u2's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2u2; re-derive line numbers, pins, totals and the identity reference.
- [ ] Before any row: count executions and branches of both callbacks at N=20000, the two-split path above all.
- [ ] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [ ] `docs/retail-bugs.md` and the source -- register (e) and (f) as "kept", with the next free ids at implementation; mark the code `RETAIL BUG (kept)` at `f379f`, and at `f3563` and `f35f7`.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the eight rows, and new rows: rw-split-ax, rw-split-cx, rw-edge-flag, rw-spacing-sign, rw-spacing-remainder, rw-zone-far-colour, rw-zone-min, rw-disp-far-inc, rw-disp-near-inc, rw-disp-compare-late, rw-bar-mirror, rw-end-order, rw-end-copy, rw-end-pointer, rw-lights-block, rw-svc-edx.
- [ ] The ABI-off probe -- the test named under ABI below.
- [ ] Queue and helpers; `docs/modules/g3d.md` (the contract of `+0x50`), `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2u2's final counts.
- **Lane:** CD, baseline and candidate have 0 differences and every inherited key is byte-identical. Fields, stops and vectors:
  - the program: `f262..fe0b`, `fe12..fe21` and `ebe0` at `e37a2`, after the callback, before the PC is popped. Lights byte 0-`f`; `G+1172` = 0, 1, 2, 4, 6; displacements and overruns alone and together, one below 180 among them; the eye one either side of every compare and on it;
  - the colours: `fe18..fe1f` at every arrival at `f36d0`, since later stretches overwrite them;
  - spacing: AX, BX, CX, DX, BP and `ebe0` at `f3772`, after BP is loaded. Ranges 0, 1, 2, 179, 180, 359, 360, 25000 and a negative one;
  - split: AX, BX, CX and the list address at `f3719`, after the far row. The eye one before, on and one past each end and a lattice point; all but one step on either side. The one-row exits are compared at their callers, `f347b` and `f34b5`;
  - zone lights: the eye in every stretch; both `76c` compares equal; the two splits in a row, with wrong-AX and wrong-CX controls between them; (e) with length 4160 and displacements 500 for each split, and 4149 and 4168, where the flag is not 0;
  - (f) length 4000, edge lights on, displacement `8000` and `ffff`: at the far end with the eye at `8000`, at the near end with it at `7fff`; stopped at `e37a2`, before the program runs; the row's 0x35 has count 0;
  - stop value: a recorder in the program writes 2 to `206fd204`; EAX is 2 at `f224b`;
  - end copy: `ebf0..ec01` at `f3369`, after the last byte's store, 12 distinct source bytes, clear of the target, then overlapping it by one byte from below (`ebb4` = `ebc3`) and above (`ebd9`). These two stop there;
  - approach ends: all of ESI and the PC at `f3369`. Each end alone, both, neither; displaced or not, with bit 0 set; view block `+10` = 0, 1, 2; `G+b5c` 0. At `f336e`, after the builder: `fe30..fe95`, its program from `fe96`, the PC and `G+127e`; and all of EDI at `206e25c0` for its run. Pattern 1 with `G+1204` 0 and not 0: the row is there both times and `fdf2` is unchanged. The PC at `e37af`, after the opcode has moved it on;
  - two runways in a row, colours on: the first one's `ebf6..ec01` are read as colours;
  - the service: all seven registers whole at the return, with tagged entry registers, for the template as built, a recorder of state, EDI, EBX and EBP, and each row of the exit table. When the first word is invalid, each side's EAX is checked in full against its own (program address AND `ffff0000`) OR the word, since the images' addresses differ; for a later one the high half must be 0. Also the PC, the context and `ebb4`.
- **Comparison contract:** each new trap lists its live fields; registers are not live at `e37a2` (trace). Typed arguments and results are captured directly, zero included, with a validity flag. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict, except that rw-light-bar-side and rw-zone-lights, if missed today, may become caught, with a witness at `e37a2`.
- **Residues:** poison of EAX, EBX, ECX, EDX, EBP, EDI and the modelled flags after every converted routine, before the approach builder (not its address argument) and at each callback's return changes nothing in the lane, the walk (N=2000 and 20000) and g2m's stock pass. Live in the service, so not poisoned: EDI, EBX and EBP before the nested run; EAX, ECX, EDX, EBP and the kept EBX, ESI and EDI from its return to `f224b`. As a control, poison of each at `f224b` is caught. Each script asserts its site count.
- **Leftovers:** in all runway code, `f2220` to `f38a3`, no register-model global or `SET_*` remains, except the program pointer the interpreter hands 0x42 and 0x44, the service's ESI, what `run_program` publishes, and g2u1's EBX line if it was approved. `g3d_unmapped_targets` is 0 after load.
- **ABI:** in the retail-ABI build `+0x50` is still the `SERVICE_RAW` wrapper. In the ABI-off build the probe calls `+0x50` through the installed Linkage slot with a record; the PC, the context, `ebb4`, the runway cells and the drawing calls equal 0x42's on that record. A wrong function in the slot and an ignored argument are both caught.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2u2's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

- 2026-12-21: revised after the first review (REVISE); the first draft is `spec-draft1-g2v-*.md`.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2u/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2u2's
