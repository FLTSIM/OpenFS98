---
title: "Story 1.9, slice g2u1: G3D's runway surface and bar markings pass typed values"
type: 'refactor'
created: '2026-12-21'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2t2 is committed
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's runways (0x42, 0x44) still pass values through the register-model globals (`eax`..`edi`, `SET_*`). The surface and markings are too much for one slice.

**Approach:** This slice types the record, the template, the bars and the markings made only of bars: about 280 register lines. g2u2 does the arrows, thresholds, centreline and numbers; g2v the lights. Nothing the game draws or stores changes, except the copy order in Ask First 1.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (addresses drop `206`; image cells drop `2070`):

| Family | CD | Ours |
|---|---|---|
| Entry | `f2220`, `f224c` | `op_runway`, `runway_build` |
| Setup | `f23d9`, `f2e37`, `f237d` | `runway_template`, `runway_stripes_setup`, `runway_detail` |
| List | `f3864`, `f3882`, `f32b8`, `f3258` | `runway_points`, `runway_mark`, `runway_colours`, `runway_surfaces`, `runway_end` |
| Bars | `f2f43`, `f2f2e`/`f2f1d`/`f2f0c`/`f2efb` | `runway_bar`, `runway_bar_pair`, `runway_bar_pairs` |
| Markings | `f2c8e`, `f2bfc`, `f2ca5`, `f2d1e`, `f2e1c`, `f2ea1` | `runway_scaled`, `_touchdown`, `_aiming`, `_zone`, `_zone_pairs`, `_stripes` |

**Always:**
- **Image cells stay image cells.** Every store to `ebb0..ec19`, `efb4..f01b`, the template and the list stays, in order. The marks' pointer `efb4`, the eye `ebe8` and the ranges `ebea..ebf0` are re-read at each use.
- **Entry:** the record's address goes to `ebb4`. The length `40`, or `52` with bit 0 of `+1d`, goes to `ebb0`. After the run the context `206f91b7` comes back first (`f2236`). Then the PC becomes the record plus the dword read from `ebb0` *at that moment* (`f223c`): the run may have changed it.
- **Copies:** the position as nine words, last to first; the four threshold words also last to first (`f22db`). Each remaining field is read, capped and stored before the next one is read.
- **Build:** length and width are capped unsigned, before the marking bits are dropped by them; colour and digit use the surface clamped to 3.
- **Divides:** with n = length - `ebd6` - `ebda` in 16 bits, `ebd0` = (sign of n : n - `294`) / `c8`, unsigned; `ebd2` = (sign of n - `294` : n - `294`) / `ebd0`, unsigned. All divides are repaired ones: `fs98_div16`. A width of 600 gives the touchdown ratio `ffff`.
- **Scale routine:** three doublings, but the last one does not double the high word.
- **Detail range:** the high word of `61a8` x `G+2b0`, at most `28`, times the low word of window `+84`; the low word of that, at most `7fff`.
- **Bar:**
  - the distance is z - `ebe8`, wrapped at 16 bits; all four compares are signed and inclusive;
  - a quad inside the near range, else two points: across when the width is not below the runway's, lengthways when it is;
  - it reports the new list address and changes nothing else.
- **Zone:** after a pass moves the two ends by `1f4` each, another follows if far end - near end, in 16 bits, is at least `1c2`, signed, up to four; two pairs while `ebde` is above 2.
- **Stripes:** `ebd0` and `ebd4` carry on to the next call of the same run.
- **Nested run:** through `run_program` with EDI = GLOBAL, as today.
- **Callbacks** keep the form `void f(void)` and their `routine()` entries until g2ab, with the startup check over `code_targets` and the fallback for unexpected addresses. This assumes the address rule proposed in g2s Ask First 1. The raw service `+0x50` keeps its wrapper; only its call changes.
- **Code not converted yet** (g2u2) calls the typed routines with its register values, takes the list address back in `edi`, and relies on AX, BX, CX and DX surviving `runway_points` and `runway_bar`.
- **Retail bugs, kept** (static readings; trace §A3):
  - (a) the marking colours are read from G3D's own state at `ebb4 + n`, not from the record;
  - (b) the surface word is indexed by the unclamped surface and runs on: 4 to 7 read the colour table at `ec22`, 8 and up the glyph pointers and data (`retail_word`);
  - (c) the detail range keeps 16 bits of render width times multiplier, so at the top multiplier, 40, it collapses from a width of 1639 pixels;
  - (d) a net length below 660 with side stripes gives 324 to 327 stripes one unit apart, and a negative one 65535.
- **Residues:** static reading found no reader of any other register these routines leave (trace §D). That is not proof: `implementer.md` audits each routine and caller, 0x8c callbacks, the registers `interpret_program` passes to a nested program's first opcode, and carry and sign. If a read turns up, add a named mirror and report it.

**Never:**
- Change arrows, thresholds, the centreline or numbers (g2u2), runway lights or the service's contract (g2v), approach lights (g2t), beyond a call.
- Fix a retail bug, or let a vector with bug (d)'s negative length run past the stripes' setup.
- Change the comment line `/* ---- runways:`; a helper finds the code by it.
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:**
1. **Order of the position copy.** Retail copies the nine words from the last to the first (`f224c`); ours from the first to the last. It shows only when the source overlaps the template's `f02a..f03b`, from below or from above. *Recommendation: copy as retail does.* The old tree then differs from the CD only in the two overlap vectors, at `f2262`, where both stop.
2. **EBX into the runway's program.** Retail enters it with EBX = the heading, zero extended, and every opcode of the run sees it. No reader was found. *Recommendation: publish it in one named line before the run, and put EBX back after, as today.* The value is definite, costs one line, and a native callback could see it. The alternative is to drop it and exempt EBX.

**Decided (2026-12-21, user):** approved at Checkpoint 1. Ask First 1: copy as retail does. Ask First 2: publish the heading in EBX.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2u/trace-g2u.md`.
- `src/g3d/g3d.c`: 10726-10773, 10799-10949, 11321-11502, 12043-12212. The comments at 15415-15416 are swapped: `e4351` is 0x42, `e434b` 0x44; correct them. Calls from g2u2's code: 11012-11115, 11135-11303, 11506-11660. `routine()` 15415-15428.
- **Shapes:** `uint32_t runway_points(void)`; `void runway_mark(uint8_t mark)`; `uint32_t runway_bar(uint32_t list, uint16_t z, uint16_t length, uint16_t x, uint16_t width)`; `uint32_t runway_bar_pairs(uint32_t list, ..., uint16_t gap, int n)`; `void runway_end(uint32_t list, uint16_t colour_at)`; `void runway(uint32_t record)` under `op_runway` and the service.
- **Reuse:** `run_program`, `retail_word`, `fs98_div16`, `sar16`.
- **Harness:** `runway_record` (`g3ddiff.c` 2332), `op_records` (4563), which compares all seven registers after `+0x50`. No directed runway lane exists: add kinds to `g3d_position_suite.inc` or g2t1's suite.
- `tools/g3d_breaks.py`: 25 inherited rows need a baseline and a candidate form: rw-length-clamp, -width-clamp, -record-len, -short, -narrow, -heading-op, -presence, -surface-clamp, -surface-lights, -outline-shift, -detail-cap, -detail-near, -stripes-count, -stripes-room, -bar-near, -bar-narrow, -bar-mark, -pairs-step, -colours-lea, -surface-index, -surface-bare, -scaled-carry, -aiming-narrow, -zone-left, -zone-pairs.
- **Queue:** derive it from 1.9g2t2's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2t2; re-derive line numbers, pins, totals and the identity reference.
- [ ] Before any row: count executions and branches of the scope table at N=20000, and look up the 46 `rw-*` verdicts in 1.9g2t2's queue.
- [ ] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [ ] `docs/retail-bugs.md` and the source -- register (a) to (d) as "kept", with the next free ids at implementation; mark the code `RETAIL BUG (kept)` at `f32c2`, `f24d3`, `f23a4` and `f2e4b`.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 25 rows, and new rows: rw-copy-order (candidate only), rw-detail-wide, rw-detail-far, rw-stripes-sign, rw-stripes-carry, rw-run-edi, rw-run-ebx, rw-context-late, rw-length-cached, rw-clamp-signed, rw-mark-pointer, rw-surface-word, rw-touchdown-repair, rw-far-mirror, rw-zone-narrow, rw-bar-far, rw-bar-middle.
- [ ] Queue and helpers; `docs/modules/g3d.md` (porting note for (c): the zoom sets the multiplier, 24 at 1x, 40 from about 1.6x, so the range collapses from 2,731 pixels at 1x and 1,639 from 1.6x; correct "from where the last frame left them": stripes are set up at every runway), `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2t2's final counts.
- **Lane:** CD and candidate have 0 differences, the baseline differs only where Ask First 1 says, and every inherited key is byte-identical. Fields, stops and vectors:
  - copy: `f02a..f03b` at `f2262`, after the last word; nine distinct words. The record clear of the template; at `f022` (source 6 bytes below); at `f02a` (2 above). Both overlap vectors stop there;
  - template: `f056..f15f` at `f2335`, after the last store, and the heading cells `f03c`, `f044`, `f064` at `f2377`, after theirs. Headings 0, 1, `8000`. Surfaces 0-5 and `ff`; lights bits against `G+1172` bit 0; each overrun alone;
  - record: `ebb0..ebdd` at `f2330`, after the marking byte's last store. Lengths `61a8`, `61a9`, `8000`, `ffff`, `bb7`, `bb8`; widths `258`, `259`, `8000`, `ffff`, `1b`, `1c`; all four threshold words 0, and each alone;
  - stripes: `ebd0`, `ebd2`, `ebd4` at `f2e8a`, after the last store. Net lengths 659, 660, 859, 860, 3000, 25000 and a negative one, which stops there;
  - detail: `ebea..ebf1` at `f23d8`, after the last store. High product words `27`, `28`, `29` *before* the cap at `f238e` (`G+2b0` = 103, 105, 108); widths 640, 1024, 1638, 1639, 1920, 2048 and one with a nonzero high word;
  - each marking: `ebb0..ec19`, `efb4..f01b` and `f25a..f81b` at `e37a2`, after the callback, before the PC is popped. Bars at each of the four range limits and one beyond; widths `59`, `5a`, `5e`, `5f`, 599, 600; length 4450, where exactly `1c2` is left; the stripes over several calls; colours on, with `ebf6..ec18` seeded;
  - the nested run: all of EDI, EBX, EBP, ECX and EDX at `206e25c0`, before the first fetch, with wrong-value controls for EDI, EBX and EBP; the context at `f223c`, after its restore and before the PC's store; the PC and `ebb4` at `f2248`, after it;
  - the same run with the template's first word replaced by a recorder of state, EDI, EBX and EBP; by a program that changes `ebb0` and the context; by a stop; by an invalid opcode;
  - `+0x50` with tagged entry registers: all seven registers whole at the return, by the exit table in trace-g2v §D.
- **Comparison contract:** each new trap lists its live fields; registers are not live at `e37a2` (trace). Typed arguments and results are captured directly, zero included, with a validity flag. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict, except that rw-short, rw-heading-op, rw-bar-near and rw-zone-left, if missed today, may become caught, with witnesses at `f2330`, `f2377` and `e37a2` (twice). `rw-stripes-room` is equivalent (the count only takes even steps) and stays uncaught.
- **Residues:** poison of EAX, EBX, ECX, EDX, EBP, EDI and the modelled flags after every converted routine and at each callback's return changes nothing in the lane, the walk (N=2000 and 20000) and g2m's stock pass. Live, so not poisoned: EDI, EBX and EBP before the nested run; EAX, ECX, EDX, EBP and the kept EBX, ESI and EDI from that run's return to `f224b`; and what g2u2's code still takes from `runway_points` and `runway_bar`. When 0x42 or 0x44 returns to the interpreter all are dead and are poisoned. Each script asserts its site count.
- **Leftovers:** in the scope table's routines no register-model global or `SET_*` remains, except the program pointer the interpreter hands each opcode, the service's ESI, the EBX line of Ask First 2 with its restore, and what `run_program` publishes. EBP is never written. `g3d_unmapped_targets` is 0 after load.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2t2's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

- 2026-12-21: revised after the first review (REVISE); the first draft is `spec-draft1-g2u1-*.md`.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2u/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2t2's
