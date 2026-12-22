---
title: "Story 1.9, slice g2t1: G3D's approach-light emitters and patterns pass typed values"
type: 'refactor'
created: '2026-12-21'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2s is committed
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** opcode 0x72 writes a small drawing program for an airport's approach lights and runs it. The routines that write it pass everything through the register-model globals (`eax`..`edi`, `SET_*`): about 440 lines, too much for one slice.

**Approach:** Two slices. This one gives the emitters, the header, the end bars and the ten patterns typed parameters, results and locals: about 280 lines. The flashers, the VASI, the builder and the view stay as they are, behind one named mirror, until g2t2. Nothing the game draws or stores changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`:**

| Family | CD | Ours |
|---|---|---|
| Emitters | `206f42fb`, `206f3c14`, `206f423f`, `206f4217`, `206f422b`, `206f4295` | `light_colour`, `light_point`, `light_row`, `light_row_across`, `light_row_along`, `light_bar` |
| Header, end bars | `206f4199`, `206f39cc` | `light_header`, `light_end_bars` |
| Patterns | `206f3b8b`, `3c2b`, `3c42`, `3c6b`, `3cca`, `3cf3`, `3d0a`, `3d69`, `3bef`, `3eb1`, `3fca` | `lights_1`..`lights_6`, `lights_8`..`lights_10`, `lights_rows`, `lights_bar_on`, `lights_bar_back` |

**Always:**
- **One small struct** carries what the CD keeps in registers from one stage to the next:
  - the address the next instruction goes to (EDI);
  - z: exactly the DX the CD returns, whatever was drawn. The flashers start there. Patterns 6 and 7 step past their last row; pattern 3 steps on even when its bar is refused; pattern 1 computes the far end even when its row is not drawn;
  - the leftovers BX, SI and EBP. No code reads them, but the raw service `+0x4c` returns all three, `+0x48` returns EBP, and the default walk compares them. Trace §D gives each pattern's value: SI is 0 after 2-7, five spacings after 9 and 10. The struct holds EBX, EDX and ESI whole: the nine patterns change only the low halves, but an unknown address may change all 32 bits, and `+0x4c` returns EBX and ESI.
- **Store order:** the emitters' words go out in ascending order, except 0x45: `+e`, `+0`, `+c`, `+6`, `+2`, `+8`, `+4`, `+a`.
- **Arithmetic:** all coordinates are 16-bit and wrap. Tests against the eye's z are signed, the bar's count test unsigned. The header halves the width signed, the end bars unsigned. The header's count is (width + 2 x step - 1) / step in 16 bits, through the repaired divide.
- **Which rows are dropped:** `light_row`'s two rules differ by the far end's sign and are not mirror images. `light_bar`'s test excludes equality for a non-negative start and includes it for a negative one. Keep both as they are.
- **Pattern 1** reads the word at `at + 1204`, where `at` is the instruction's address, passed down as a parameter. With a count of 0 it emits nothing, not even its colour.
- **Patterns 6 and 7** write the header a second time, with step 5. 7 tests the pattern byte in the image again inside its loop, as retail does. 9 returns its first row's z for 10; 10 returns 9's last z.
- **Pattern dispatch:** the address is still read from the image's table at `2070fe32`. The nine CD addresses there go to typed calls. Any other goes to `routine()` with EBX, EDX, ESI, EDI and EBP published, and the same five are read back, all 32 bits of each. The nine entries in `routine()` stay as adapters until g2ab (the address rule, g2s Ask First 1).
- **The seam, deleted by g2t2:**
  - after the pattern, `approach_lights` publishes EDI, DX, BX, SI and EBP from the struct, in one named mirror;
  - `light_sequence` and `vasi_bar` call emitters through small adapters that read the operands, publish the advanced EDI and touch nothing else. `light_sequence` keeps BX, DX and ECX live across `f3acf`, DX and ECX across `f3b6a`, BX and DX across `f3a8f`.
- **Retail bugs, kept:**
  - (a) pattern 1 loads GLOBAL and then tests the wrong register's `+1204`, so its row depends on unrelated bytes;
  - (b) a width of `ffed..fff6` (`fff7..fffb` for patterns 6 and 7) makes the header's count 0. With flag 1 the header runs, and 0x35 then loops 2^32 times. No such record was found on the CD by a pattern search.
- **Residues:** static reading found no reader of any other register these routines leave (trace §D). That is not proof. `implementer.md` audits each routine and caller, the import bridge (it forwards ECX and EDX), and carry and sign. If a read turns up, add a named mirror, record it and report it. Never leave it unpublished.

**Never:**
- Change the flashers, the VASI, the builder's own steps, the view or the services (g2t2), or any runway code (g2u, g2v).
- Merge the patterns into a data table, or merge `light_row`'s two rules.
- Run a program whose header count is 0.
- Change a pin, witness or existing lane key to pass, or edit helpers while a queue runs.

**Ask First:**
1. **Drop the header's first argument?** Retail passes `a` or `2d` in AX; `206f4199` doubles it and overwrites it (`f41e2`, `f41e5`), so nothing reads it. *Recommendation: yes. It is dead code with no effect.*

**Decided (2026-12-21, user):** approved at Checkpoint 1. Ask First 1: drop the header's first argument.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; later slices move them. Recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2s/trace-g2t.md`.
- `src/g3d/g3d.c`: 9032-9215, 9394-9716. The seam: `approach_lights` 9725-9770, and the emitter calls in 9225-9390.
- **Shapes:** `struct light_program { uint32_t next, edx, ebx, esi, ebp; }`, where z, BX and SI are the low halves of `edx`, `ebx` and `esi`; `void light_row(struct light_program *, uint16_t x1, uint16_t z1, uint16_t x2, uint16_t z2, uint16_t count)`; patterns `void lights_n(struct light_program *)`, and `lights_1` also `uint32_t at`.
- **Reuse:** `sar16`, `fs98_div16`.
- **Harness:** `approach_record` (`g3ddiff.c` 2262), used by 0x72, `+0x48`, `+0x4c` and the runways. `call_service_esi` compares all seven registers. No directed lane covers this code: extend `g3d_position_suite.inc`, or add a suite beside it.
- `tools/g3d_breaks.py`: 18 inherited `al-*` rows need a baseline and a candidate form: colour-flash, row-past, row-neg, bar-one, bar-count, header-red, header-round, end-gate, end-in, p1-esi, p1-one, rows-fifth, bar-back, p6-seven, p6-sixth, p9-first, p10-spacing, pattern-max. The other nine edit g2t2's code; re-anchor any the seam moves.
- **Queue:** derive it from 1.9g2s's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2s; re-derive line numbers, pins, totals and the identity reference.
- [ ] Reach first: count executions and branches by pattern, count class, sign and row rule at N=20000, before any row is written. Look up the 27 `al-*` verdicts in 1.9g2s's queue.
- [ ] `src/g3d/g3d.c` -- the conversions and the seam, then a paired N=200 checkpoint.
- [ ] `docs/retail-bugs.md` and the source -- register (a) and (b) as "kept", one id each, and mark the code `RETAIL BUG (kept)` at `f3bd5` and `f4210`. Take the next free ids; they are G3D-28 and G3D-29 if g2p, g2q1 and g2r1 use up to 27 and g2u has not landed.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 18 rows, and new rows: al-row-count, al-row-order, al-bar-order, al-header-signed, al-p1-width, al-p7-restore, al-p10-z, al-pattern-z, al-pattern-si, al-fallback.
- [ ] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`; in `deferred-work.md` the seam, owner g2t2, and the pattern adapters, owner g2ab.

**Acceptance Criteria:**
- **Checkpoint and walk:** Given both trees, when they run paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), then there are 0 differences and both footers equal 1.9g2s's final counts.
- **Lane:** Given CD, baseline and candidate, when the new lane runs, then there are 0 differences and every inherited key is byte-identical. It covers, with the field compared, the stop and the store before it:
  - store order: the destination, filled with `5a5a`, after *every* word store of `f426c..f428d` (8) and `f42c1..f42f1` (8), at the instruction after it. Finished bytes alone cannot show a changed order;
  - rows: the 16 bytes written and the next address at `f4294`, after the last store, for near and far z each one below, at and above the eye, with both signs of the far z;
  - bars: all 20 bytes (colour, then 0x45), the next address and DX at `f42fa`, for counts 0, 1, 2 and `ff`, the start one either side of the eye and on it, both signs;
  - colours: `f016` and another, at `f4319`;
  - header: the words `2070fe84..fe94` at `f4216`, after the count is stored, with the eye one before, on and one past the header's z; widths 0, `1ff`, `ffec` and `8000`;
  - (b): width `ffed` with step `a` and `fff7` with step 5, `2070fe94` seeded with `5a5a`, compared at `f4216`, after its store. The run stops there;
  - end bars: `G+1204` 0 and not 0, the eye one either side of the threshold and on it, both signs;
  - patterns 0 to `b` and `ff`, thresholds of both signs, bar counts 0, 1 and 2: the whole buffer `2070fe82..20710347`, all of EDI, EBP, EBX and ESI, and DX at `f395e`, after the pattern returns. DX also when the eye hides every row, when the bar is refused, and when pattern 1's row is not drawn;
  - fallback: one entry of `2070fe32` replaced by a recorder outside the image, which notes the five registers and returns others, with their own upper halves in EBX, EDX and ESI; all five compared whole at `f395e`;
  - adapters: each of the nine entries kept in `routine()` is called through its registers, with the pattern vectors above, and compared with the CD's target at that address (buffer and results). Normal dispatch no longer runs them, so a wrong one would go unseen;
  - (a): pattern 1 with the word at `at + 1204` 0 and not 0 while `G+1204` is the opposite, and counts 0, 1, 2 and `ff`;
  - `+0x48` and `+0x4c` for each pattern with tagged entry registers, all seven compared whole at the return.
- **Comparison contract:** Given each new trap, then its live fields are listed. Typed arguments and results are captured directly, zero included, with a flag that says so. Each new field has a wrong-value and an equal-but-invalid control on each side, and all fail closed.
- **Rows:** Given a frozen manifest of exact row ids with a baseline and a candidate form, when it is scored, then every new row is caught (completed comparison, exit 1, nonzero count, its own witness), every inherited row keeps its verdict, except that one now missed may become caught with a named witness at the new traps (`al-bar-one` and `al-p1-one` are the likely ones), and a totals gate counts each id once.
- **Residues:** Given poison of EAX, EBX, ECX, EDX, ESI, EBP, EDI and the modelled flags after every converted routine, inside the seam before it puts the live values above back, when the lane, the walk (N=2000 and 20000) and g2m's stock pass run, then nothing changes; and a wrong value in each of the mirror's five registers is caught. Each script asserts how many sites it changed.
- **Leftovers:** Given the scope table's routines, then no register-model global or `SET_*` remains, except the seam, the fallback branch and the nine adapters. `g3d_unmapped_targets` is 0 after load.
- **Identity:** Given both builds, then only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the same serial steps and counts as 1.9g2s's queue pass. Helpers are frozen before the smoke run; smoke, resume and full runs verify their seals.

## Implementation Notes

## Spec Change Log

- 2026-12-21: revised after the first review (REVISE); the first draft is `spec-draft1-g2t1-g3d-approach-light-patterns.md`.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2s/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2s's
