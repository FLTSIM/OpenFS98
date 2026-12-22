---
title: "Story 1.9, slice g2t2: G3D's approach-light builder passes typed values"
type: 'refactor'
created: '2026-12-21'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2t1 is committed
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** after g2t1, the flashers, the VASI, the builder, the turned view and opcode 0x72 still pass values through the register-model globals (`eax`..`edi`, `SET_*`): about 160 lines.

**Approach:** Give them typed parameters, results and locals, delete g2t1's seam, and give the builder the typed interface that the runway lights (g2v) will call. Nothing the game draws or stores changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`:**

| Family | CD | Ours |
|---|---|---|
| Flashers | `206f3a2e` | `light_sequence` |
| VASI | `206f40ba`, `206f4171`, `206f4021` | `vasi_colour`, `vasi_bar`, `vasi` |
| Builder | `206f38db`, `+0x4c` | `approach_lights`, `approach_lights_svc` |
| View | `206ef03c`, `206ef0e1` | `view_turn_to`, `view_put_back` |
| Turned | `206f38b0`, `+0x48`; `206e4357` 0x72 | `approach_lights_turned`, its service, `op_approach_lights` |

**Always:**
- **Interface for g2v:** `struct approach_exit approach_lights(uint32_t at, uint32_t entry_ebp)`.
  - The record's 18 bytes are at `at + 2`. `at` is the real address: pattern 1 reads the word at `at + 1204`.
  - The builder tests the view block and `G+b5c` itself, does not turn the view, and leaves the PC inside the program it built. The runway's 0x8c opcode puts it back (`e37a2`); the raw `+0x4c` does not; the turned entry sets it to `at`.
  - The result holds the registers of the table below and whether the program ran. Only the two raw services read it. 0x72, the runway and the ABI-off slots pass 0 for `entry_ebp` and ignore it.
- **Builder order:** the eye's z is stored before either early exit. The record is copied one byte at a time from its last byte to its first. The end bars come before the pattern, the flashers after it, the VASI last.
- **Nested run:** through `run_program`. EDI = `20710348` less the program's end, the bytes left in the buffer. `G+127e` is `ffff` during the run and put back through a re-read GLOBAL.
- **Flashers:**
  - they start at the pattern's z. The colour is emitted before the count is tested, and `2070fe6c` moves on even when nothing is drawn;
  - only the high word of `2071034c` is reset; the low word carries over from the last run;
  - the step is the repaired signed divide by the low dword of the product. The loop shares one count between the straight part and the circle;
  - sine and cosine products are doubled as 32 bits and only the high word is used.
- **VASI:** the spacing is negated, and z moved, in the image. The stop test uses the half spacing against the eye's z, not the bar's z. Colour tests are unsigned, with both fractions through the repaired divide. A bar left of a negative x starts `11` away, not `10`.
- **View:** both copies move four dwords and a word (the matrix), then three dwords (the eye), upwards, as the CD does. Ours copies bytes today (Ask First 1). The saved copy stays in the static cells at `206ff860`. The three angles are stored as words, so the word after each still counts in the turn's zero test. The view is turned and put back even when the builder draws nothing.
- **Raw services, retail ABI,** return, as the default walk already compares:

  | | `+0x4c`, program run | `+0x4c`, either early exit | `+0x48`, always |
  |---|---|---|---|
  | EAX | GLOBAL | entry's high half, the eye's z | GLOBAL |
  | EBX | last writer, trace §D | the view block, `G+1198` | entry |
  | ECX | PC of the last opcode fetched; GLOBAL if that was the first | entry | 0 |
  | EDX | the program, `2070fe82` or `fe96` | entry | the dword put back at `G+5d0` |
  | ESI | entry; low half 0 after patterns 2-7, five spacings after 9, 10 | entry | entry |
  | EDI | bytes left in the buffer | GLOBAL | entry |
  | EBP | trace §D | entry | as the builder leaves it |

- **ABI-off builds:** both slots hold typed adapters, `void (*fs98_g3d_approach_lights)(fs98_addr at)` in `include/fs98/g3d.h`, with the same effects on memory. Today they hold the assembler wrappers, which no C caller can use. `+0x50` is g2v's.
- **Outside caller:** `runway_end_lights` (`206f333f`) changes only at its call, with `at` = `2070ebee`.
- **Pattern fallback:** g2t1's branch for an unknown address stays until g2ab. The table's rules for upper halves hold for the nine CD patterns; after an unknown address, `+0x4c` returns the EBX and ESI it left, all 32 bits.
- **Retail bug, kept:** the flashers' radius (`2070fe6e`) and count (`2070fe70`) lie past the record and are 0 in the CD file. While they stay 0, the step divides by 0 and no flasher is drawn. No G3D instruction writes them by constant address; a write through a pointer was not ruled out.
- **Residues:** static reading found no reader of any other register these routines leave (trace §D). That is not proof. `implementer.md` audits each routine and caller, the import bridge (it forwards ECX and EDX to UTIL `+0x2c`), the registers `interpret_program` passes to the program's first opcode, and carry and sign. If a read turns up, add a named mirror, record it and report it. Never leave it unpublished.

**Never:**
- Change the emitters or patterns (g2t1), `transform_turn` (g2p), `runway_approach_lights` or other runway code (g2u, g2v).
- Give the flashers a radius or count, or bound their loop.
- Run a vector whose program outgrows the buffer: `2070fe70` is at most `e` with pattern 7, end bars and a three-bar VASI.
- Change a pin, witness or existing lane key to pass, or edit helpers while a queue runs.

**Ask First:**
1. **Copy the view with retail's widths?** `ef04e..ef064` and `ef0f1..ef107` against our byte loops (`g3d.c` 9777, 9806). It shows only if GLOBAL's view lies 1-3 bytes from the static cells, which the game never does. *Recommendation: yes. The old tree then differs from the CD in the overlap vectors below, in the copied cells only; the lane allows that and nothing else.*

**Decided (2026-12-21, user):** approved at Checkpoint 1. Ask First 1: copy the view with retail's widths.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; later slices move them. Recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2s/trace-g2t.md`.
- `src/g3d/g3d.c`: 9219-9392, 9720-9864. Outside call: 11684.
- **Shapes:** `struct approach_exit { uint32_t ebx, ecx, edx, esi, edi, ebp; int ran; }`; `void light_sequence(struct light_program *)`; `int vasi_colour(uint16_t angle, uint16_t *colour, uint16_t *bx)`; `void view_turn_to(uint16_t pitch, uint16_t bank, uint16_t heading)`. The builder reads ECX and EDX once, straight after `run_program`; the two service bodies publish the table.
- **Reuse:** g2t1's `struct light_program` and emitters, `run_program`, `transform_turn`, `fs98_idiv32`, `fs98_div16`, `sar16`.
- **Harness:** `approach_record` (`g3ddiff.c` 2262), the services 4573-4578, g2t1's lane. Nothing seeds `2070fe6c`, `fe6e` or `fe70` today, so the flasher loops have never run. The ABI-off test extends the queue's `abi_probe.c`.
- `tools/g3d_breaks.py`: nine inherited `al-*` rows need a baseline and a candidate form: seq-step, vasi-near, vasi-slope, vasi-two, vasi-back, header-flag, 127e, view-heading, view-back.
- **Queue:** derive it from 1.9g2t1's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2t1; re-derive line numbers, pins, totals and the identity reference.
- [ ] Reach first: count executions and branches of the VASI, the early exits and the flashers' tests at N=20000, before any row is written.
- [ ] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [ ] `docs/retail-bugs.md` and the source -- register the flashers as "kept" and mark `light_sequence` `RETAIL BUG (kept)`. First search the other modules for a write to those cells, and say in the entry what that did not cover. Next free id after g2t1's.
- [ ] `g3d_install`, `include/fs98/g3d.h` -- the two ABI-off slots and their test.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the nine rows, and new rows: al-copy-order, al-seq-colour-late, al-seq-lit, al-seq-circle, al-seq-angle-low, al-vasi-stop, al-vasi-left, al-run-edi, al-view-word, al-exit-ebx, al-exit-ebp, al-exit-esi, al-exit-ecx, and al-view-width (candidate form only: the baseline already has that fault).
- [ ] Queue and helpers; `docs/modules/g3d.md` (the interface and the services' registers), `docs/tools.md`, `deferred-work.md` (g2t1's seam closed).

**Acceptance Criteria:**
- **Checkpoint and walk:** Given both trees, when they run paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), then there are 0 differences and both footers equal 1.9g2t1's final counts.
- **Lane:** Given CD, baseline and candidate, when the extended lane runs, then CD and candidate have 0 differences, the baseline differs only where Ask First 1 says, and every inherited key is byte-identical. It covers, with the field compared, the stop and the store before it:
  - copy: `2070fe5a..fe6b` at `f391d`, after the last byte, with the record clear of it and overlapping it by one byte either way;
  - flashers: `20710348` at `f3a4f`, after its store; `2070fe6c` at `f3a8b`, after the add; `2071034c` (all 32 bits) at `f3b80`, after each add; AX and BX at `f3b6a`, before each circle light; the buffer, all of EDI, EBX and EBP at `f3b8a`. Counts 0, 1, 2 and `e`; radius 0, 1, `7fff` and `8000`; no straight part, part of it and all of it; both signs; the eye one either side and on the start; two runs in a row without a reset;
  - VASI: `2070fe6a` and `fe68` at `f4047`, after both stores; at `f416e` and `f4170`, AX, BX and which of the two was reached; the buffer at `f40b9`. Bar bytes 0-3; each stop; half the distance one below, at and above the height; distance 0 with height 0; the two fractions equal and one either side; cosine 0; a negative angle; x of -1 and 0;
  - run: all of EDI, the PC, `G+127e` and the buffer at the entry `206e25c0`; `G+127e` and the PC at `f39cb`, after it is put back; flag 1 set and clear. The program records state and EDI (a recorder in one entry of the opcode table), stops (`2070fe82` or `fe86` = `22`, flag 1) and hits an invalid opcode first (`fe82` = `94`) or later (`fe86` = `94`). `206f9125`, `G+c90` and `206fd6c8` are preset and compared at the entry;
  - view: the saved 54 bytes and the three angle words at `ef0cb`, after their stores and before the turn; all restored cells, `206f9180` and `206f9196` at `ef161`, after the last store. The words after the angles preset to 0 and not 0. Overlap: each side's GLOBAL placed in its own image so that the matrix, then the eye, lies 1, 2, 3 and 4 bytes below its destination, for the save (compared at `ef066`) and the restore (at `ef109`), after the last copy, where the run stops;
  - 0x72 on and off the map: the PC at `e4372`, after the add. The view block's stop with the view turned and put back;
  - fallback: g2t1's recorder in `2070fe32` returns its own upper halves in EBX and ESI; both compared whole at `+0x4c`'s return;
  - the runway's call: `at` and the record at `f38db`, entered from `f3369`, for one end and for both; all of EDI at `206e25c0` for this caller too; the buffer and the PC at `f336e`, after the builder returns. Pattern 1 draws its row with `G+1204` 0 and not 0, since `2070fdf2` holds `ffce`;
  - `+0x48` and `+0x4c`, all seven registers whole at the return, for every line of trace §D's tables and both early exits, with tagged entry registers. For `+0x4c` also each stop and invalid case above, and the PC it leaves.
- **Comparison contract:** Given each new trap, then its live fields are listed. Typed arguments and results are captured directly, zero included, with a flag that says so. Each new field has a wrong-value and an equal-but-invalid control on each side, and all fail closed.
- **Rows:** Given a frozen manifest of exact row ids with a baseline and a candidate form, when it is scored, then every new row is caught (completed comparison, exit 1, nonzero count, its own witness), every inherited row keeps its verdict, except that one now missed may become caught with a named witness, and a totals gate counts each id once.
- **Residues:** Given poison of EAX, EBX, ECX, EDX, ESI, EBP, EDI and the modelled flags after every converted routine (for the builder once its result is captured, for the services before they publish), before each UTIL call and before the nested run (EDI excepted there, since it is compared), when the lane, the walk (N=2000 and 20000) and g2m's stock pass run, then nothing changes; and a wrong EDI at the run, a wrong z into the flashers, and a wrong value in each result the services publish, are caught. Each script asserts how many sites it changed.
- **Leftovers:** Given the scope table's routines, then no register-model global or `SET_*` remains, except the program pointer the interpreter hands 0x72 and the two raw services, which read their entry registers and publish their results, and the pattern adapters and fallback. g2t1's seam is gone.
- **ABI-off:** Given an ABI-off build, when a test calls each function through its installed slot with that type, on a record that draws, then the buffer matches the retail-ABI build's for the same state; `+0x48` leaves the PC at `at` and the view as it was; `+0x4c` leaves the PC on the program's final `22`; and a swapped pair of slots fails it.
- **Identity:** Given both builds, then only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the same serial steps and counts as 1.9g2t1's queue pass. Helpers are frozen before the smoke run; smoke, resume and full runs verify their seals.

## Implementation Notes

## Spec Change Log

- 2026-12-21: revised after the first review (REVISE); the first draft is `spec-draft1-g2t2-g3d-approach-light-builder.md`.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2s/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2t1's
