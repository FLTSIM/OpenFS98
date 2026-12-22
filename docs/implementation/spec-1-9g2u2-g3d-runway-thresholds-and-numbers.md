---
title: "Story 1.9, slice g2u2: G3D's runway thresholds, centreline and numbers pass typed values"
type: 'refactor'
created: '2026-12-21'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2u1 is committed
review_loop_iteration: 1
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** after g2u1, six of the twelve runway callbacks still pass values through the register-model globals (`eax`..`edi`, `SET_*`): both thresholds, both centrelines and both numbers, with their arrows, dashes and glyphs. About 330 lines of register use.

**Approach:** Give them typed parameters, results and locals. Nothing the game draws or stores changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (addresses drop `206`; image cells drop `2070`):

| Family | CD | Ours |
|---|---|---|
| Points | `f28a6`; the far tails `f251e`, `f28de`, `f3091` | `runway_point`, `runway_points_turned` |
| Threshold | `f271d`, `f253a`, `f24f9`, `f2505` | `runway_arrow`, `runway_threshold`, `_near`, `_far` |
| Centreline | `f2a11`, `f29c2`, `f2a36`, `f28fa`, `f28b7`, `f28c4` | `runway_point_mirrored`, `runway_threshold_stripes`, `runway_dash`, `runway_centreline`, `_near`, `_far` |
| Numbers | `f31d7`, `f31ba`, `f30ad`, `f3016`, `f3044` | `runway_glyph`, `_centred`, `runway_number`, `_near`, `_far` |

**Always:**
- **Scratch cells stay.** The corners `ec02..ec18`, sizes `ebc4..ebca` and steps `ebe0..ebe6` are stored in the image in today's order, and read back from it. Two of them are the colours of the next marking (g2u1's bug (a)).
- **Far ends:** the eye `ebe8` is negated in the image for the routine and negated back; then each point's x and z are negated in 16 bits. An empty list is left alone.
- **Arrow:** a triangle when the last bar took `c` bytes or fewer, else two quads. All of the triangle's cells are stored either way.
- **Threshold:**
  - count = (displacement + `32`) / `c8`, unsigned on a sign-extended dividend and repaired; above 7 the step is displacement / 7 and the count 7;
  - the *first four* arrows need a quad bar, q = width / 4 above 5, and a height above `a`: the high word of (((q - 1) << 16) / `18`) x `2d`. Widths 24-27 store `ebc4` and `ebc6`, skip these four arrows, and go on to the row back;
  - the row back starts at -(half length - displacement) - `64` and moves by the step. Its short bar starts `28` before the arrow and is `50` long, cut off at the runway's end, -half length. The arrow follows only if the bar was drawn.
- **Order:** displacement / 7 takes the sign of the displacement; the count takes the sign of the sum.
- **Threshold stripes** follow any bar that was drawn, two-point bars included. Their mirrors lie `18` bytes on and the list steps over them.
- **Dash:** the distance is z + (x `sar` 1) - `ebe8`, wrapped at 16 bits; the near test takes twice that, wrapped again. The dash is clipped where z + x - `ebe6`, wrapped to 16 bits, is negative as a signed word (`f2a6f..f2a76`: `sub`, `jns`), with `ebe6` = -half length - overrun. A plain signed compare of the two coordinates is not the same. A clipped dash moves its inner corners in x, not in z.
- **Centreline:** the step is `c8`, or `64` when `ebe6` - `ebe8` (the *outer end of the overrun* less the eye, 16 bits) is from `f830` to `578`, signed, both included. Count = (overrun + `a`) / step on a sign-extended dividend, repaired, at most `a`.
- **Number:**
  - z = -(half length - displacement) + `104`; without marking bit 1 less `f0`, and then `50` more with a designator. The near test takes z - `ebe8`;
  - outside the near range it returns without the closing `22`; the program then skips the empty list;
  - glyph widths add in 8 bits, with `d` more for 11; the digit's offset is sign extended from 8 bits;
  - a lone 1 is glyph `d`; the designator's glyph is its number plus 9, `50` before the number; if that z is not negative, `50` after it with L and R swapped;
  - a width of `3c` or less halves every x, signed, after the list is closed.
- **Callbacks** keep the form `void f(void)` and their `routine()` entries until g2ab, with the startup check over `code_targets` and the fallback for unexpected addresses. This assumes the address rule proposed in g2s Ask First 1.
- **Residues:** static reading found no reader of any register these routines leave (trace §D). That is not proof: `implementer.md` audits each routine and caller, 0x8c callbacks, and carry and sign. If a read turns up, add a named mirror and report it.

**Never:**
- Change g2u1's routines, runway lights (g2v) or approach lights (g2t).
- Merge the arrow's and the dash's corner code: they store different cells in a different order.
- Change a pin, witness or existing lane key to pass, or edit helpers while a queue runs.

**Ask First:**
1. **The 16-bit step over the stripes' mirrors** (`f29fe`, `add di,18`). In retail it can never wrap: Windows loads a DLL on a 64 KB boundary, and the list lies at offset `2f25c` from the base. In ours the list's address depends on the linker (`2071627c` in the g2o build), so a 16-bit step could wrap after an unrelated change. *Recommendation: add `18` to the whole address.* It gives retail's result at every load address. The inherited row `rw-di16` makes exactly this edit, so it has no candidate form left: retire it in the manifest as "now the code", and add `rw-stripes-step` (a step of `12`) in its place.

**Decided (2026-12-21, user):** approved at Checkpoint 1. Ask First 1: add to the whole address, retire `rw-di16`, add `rw-stripes-step`.

</frozen-after-approval>

## Code Map

Line numbers are from the uncommitted g2o tree; recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2u/trace-g2u.md`.
- `src/g3d/g3d.c`: 10775-10797, 10951-11319, 11504-11660. `routine()` 15417-15420, 15425-15426.
- **Shapes:** `uint32_t runway_arrow(uint32_t list, uint16_t x, uint16_t z, int triangle)`; `uint32_t runway_dash(uint32_t list, uint16_t x, uint16_t z)`; `uint32_t runway_glyph(uint32_t list, uint32_t glyph, uint16_t x, uint16_t z)`; `void runway_number(uint32_t list, uint8_t number, uint8_t designator, uint16_t z)`.
- **Reuse:** g2u1's `runway_points`, `runway_mark`, `runway_bar`, `runway_end`; `fs98_div16`, `sar16`.
- `docs/modules/g3d.md` and the comment above `runway_threshold_stripes`: the comment says the bar was drawn near; `f297b` tests only that it was drawn. Correct it.
- **Harness:** g2u1's lane and its trap at `e37a2`.
- `tools/g3d_breaks.py`: 13 inherited rows: rw-arrow-small, -threshold-max, -threshold-wide, -di16, -dash-near, -dash-max, -number-in, -number-eleven, -number-one, -number-swap, -number-narrow, -reciprocal, -designator-swap. Twelve need a baseline and a candidate form; rw-di16 is Ask First 1.
- **Queue:** derive it from 1.9g2u1's final helpers. Carry `df "${P19G2O_RESUME:-$runs}"`.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2u1; re-derive line numbers, pins, totals and the identity reference.
- [ ] Reach first: count executions and branches of the six callbacks at N=20000, before any row is written.
- [ ] `src/g3d/g3d.c` -- the conversions, then a paired N=200 checkpoint.
- [ ] The lane -- vectors and interior traps; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 12 rows, and new rows: rw-stripes-step, rw-stripes-line, rw-threshold-seven, rw-arrow-height, rw-arrow-first, rw-back-clip, rw-size-cells, rw-dash-eye, rw-centre-overrun, rw-far-eye, rw-far-turn, rw-dash-clip, rw-dash-twice, rw-dash-behind, rw-glyph-sign, rw-number-tens, rw-number-empty.
- [ ] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2u1's final counts.
- **Lane:** Given CD, baseline and candidate, when the extended lane runs, then there are 0 differences and every inherited key is byte-identical. After every callback it compares `ebb0..ec19`, `efb4..f01b` and `f25a..f81b` at `e37a2`, when the callback has returned and before the PC is popped. The eye's cell `ebe8` is among them, so a missing second negation shows. Cells that later code overwrites are also compared before that: the threshold's step and sizes, below. It covers, for the near and the far end:
  - threshold: displacements 1349, 1350, 1549, 1550, `7fce`, `7fff`, `8000`, `ffcd`, `ffce`, `ffff`; the count and step (`ebe0`) also at `f25ab`, after either store. Widths 20, 23, 24, 27, 28, 99, 100. `ebc4..ebcb` at `f2685`, before the row back overwrites them, for widths 24, 27, 28 and 100 with the cells seeded and a count above 0. The bar as a quad, as two points and out of range. A short bar clipped by 0, 1 and more; one in range and the next out of it;
  - centreline: overruns that give counts 0, 9, `a` and `b`; `ebe6` - `ebe8` = `578`, `579`, `f830`, `f82f`, and `ebe2` - `ebe8` (the runway's end, not the overrun's) on the other side of each limit, so the eye and the overrun are not 0; the step `ebe0` compared; a dash clipped by 0, 1 and its whole length; the clip's difference wrapping (`rw-dash-clip`: half length 2000, width 100, overrun `8000`, eye -2100, where the dash with x -45, z -2080 is not clipped), `ec02..ec05` compared at `f2a8b`, before the next dash overwrites them; each range limit and one beyond, with an eye that is not 0; twice the distance wrapping. Stripes after a quad and after a two-point bar;
  - numbers: 0, 1, 9, 10, 11, 18, 19, 36 and `3f`; all four designators; with and without marking bit 1; either side of the middle, and exactly on it; each near limit and one beyond. Out of range: `f25a` is 0, `f25c` is still `37`, and the program goes on past the list. Widths `3c` and `3d`;
  - colours on, a threshold and then a centreline, so that `ec02` and `ec04` are read as the arrow and the dash left them; and two runways in a row.
- **Nested runs:** this code starts none. Given a runway whose template is g2u1's recorder, stop or invalid-opcode program, then the results equal g2u1's.
- **Comparison contract:** each new trap lists its live fields; registers are not live at `e37a2` (trace). Typed arguments and results are captured directly, zero included, with a validity flag. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict, except that rw-threshold-max, rw-dash-near, rw-dash-max, rw-number-eleven, rw-number-swap and rw-reciprocal, if missed today, may become caught in the lane, each with a named witness at `e37a2`; and rw-di16 is handled as Ask First 1 decides.
- **Residues:** Given poison of EAX, EBX, ECX, EDX, EBP, EDI and the modelled flags after every converted routine and at each callback's return, when the lane, the walk (N=2000 and 20000) and g2m's stock pass run, then nothing changes. Each script asserts how many sites it changed.
- **Leftovers:** Given the scope table's routines, then no register-model global or `SET_*` remains, and the `PT` macro is gone. `g3d_unmapped_targets` is 0 after load.
- **Identity:** Given both builds, then only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2u1's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

- 2026-12-21: revised after the first review (REVISE); the first draft is `spec-draft1-g2u2-*.md`.

## Review Triage Log

- 2026-12-21, first review: see `/media/steve/Data/openfs98/p19g2u/triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2u1's
