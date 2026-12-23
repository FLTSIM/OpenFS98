---
title: "Story 1.9, slice g2z: G3D's scene builder and ground search pass typed values"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2y is committed
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** The code that builds the scene from FE's stream, a piece a frame, and the search for the ground under the eye still use the register-model globals: about 280 lines.

**Approach:** Typed parameters, results and locals. One copy gets retail's width back, and one count retail's end. Nothing else drawn or stored changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (addresses drop `206`; `[x]` is an image cell; our names begin with `scene_`):

| Family | CD | Ours |
|---|---|---|
| Decide | `e5ae7`, `e4a36`, `e4b12`, `e49de`, `e5c77` | `step`, `check`, `rebuild`, `once`, `abort` |
| Build | `e59f3`, `e5842`, `e5894`, `e58a9`, `e58e9`, `e5906`, `e594b`, `e5986`, `e576e`, `e56c6`; `e5d2a`, `e5d44` (the 0x8d, inlined in ours) | `build`, `alloc`, `room`, `stream`, `far_end`, `stream_near`, `take_near`, `swap`, `far`, `near` |
| States | `e5b72` to `e5c58`, `e5596`, `e562e` | `state_1` to `state_5`, `resume`, `pause` |
| Boxes, areas | `e4bf2`, `e4e4a`, `e4ed3` | `bands`, `box`, `areas` |
| Ground | `e5008`, `e504f`, and the longitude blocks `e4a80`, `e5077`, `e51a9` | `ground_step`, `ground`, `lon_distance` |

**Always:**
- **Step order:** `G+444` bit 2 rebuilds at once. Bit 3 or bit 5 counts byte `[f91a0]` down, clears bit 3 and checks; only bit 3 drops a build first. Otherwise a build goes on by one state, or is dropped when `G+390` is not 2.
- **State dispatch** follows the rule approved in g2s: the six known addresses of the table at `[fd839]` go to typed calls, any other goes to `routine()`. State 0 does nothing. A state of 6 passes the test (`ja` 6) although the table has six entries; that entry is FE's record pointer. Kept, with a comment.
- **Check:** the latitude's distance is or'd with the longitude's, and compared unsigned with `[fd758]`.
- **Streaming:** the room is tested by its sign, FE's answer for above 0. The near part's room is taken before the six bytes of its 0x8d. The count of pieces goes on only when, as a signed word before its decrement, it is above 1 (`dec cx; jg`, `e5bc6`, `e5c32`). So 0 does one piece, and so does 8000, where ours goes on today. The game stores only 7d00, 32, 19 and f. State 4's end does not pause.
- **Areas:** the length less e; its end, in 32 bits and unsigned, below ff8. **The copy is by words, then one byte for an odd length, ascending** (`e4fe4`). Ours copies bytes today; the two differ only when source and target overlap.
- **Longitude:** a 48-bit difference; a negative one is complemented, not negated. The two orders of subtraction stay (eye less scene; record less eye).
- **Ground:** both distances signed against 10000. Of the squares' sum only the last carry is tested. Bits 16 to 47 of each product, less half the size, sign clear means outside. The first area that holds the eye ends the search. Its height is a word and a sign-extended word.
- **The areas run** starts with EDI and ECX = GLOBAL, EDX = the program, and EBX as the search left it: the last half size it loaded, or, with no area looked at, the address UTIL was given. EBP is retail's stack address in it and is not compared. Opcode 0x71 in it may raise `[fd720]`.
- **EBX is carried**, because the list 10 callback's later runs start with it (g2aa). `scene_once`, `scene_check` and `scene_rebuild` take it and return it:

  | Path | EBX |
  |---|---|
  | `scene_once`, `[f9174]` not 0 after the allocation path (`e4a21`) | as it came |
  | distance measured, no rebuild | the latitude's distance or'd with `[fd819]` (`e4ae0-e4af0`) |
  | rebuild wanted, `G+390` not 2 (`e4b21`) | for a reason before the distance, as it came; for the distance, the or'd distance |
  | rebuilt, for any reason | the end offset last tested in the areas (`e4fd6`), taken or not; with no record of type 65, GLOBAL + 560 (`e4f13`) |

- **`G+20`** gets the unaligned dword at `[fd731]`. Its old value is returned: it reaches CHAIN in EDX.
- **What leaves:** the ground and the step return EAX, ECX and EDX, whole, as `struct service_exit`, because the list 1 callback returns them (g2aa). **UTIL `+0x48` keeps every register**, so after it ECX and EDX are what retail held before it, and EAX is UTIL's Linkage address. The values of each path to the check are in trace §5 and are part of this text. After HOST or FE they are the import's. After state 2 or 4 paused, CX is the count left.
- **Imports** go through g2w2's typed bridge, with retail's Linkage address, ECX and EDX, whole.
- **Residues:** no other register these routines leave has a reader that I found. The implementer audits it. If a read turns up, add a named mirror and report it.

**Never:**
- Search for the highest or nearest area; bound the state; make the squares 64-bit.
- Change FE, UTIL, `clear_unloaded` (g2w1), `draw_model` (g2x) or the callbacks (g2aa).
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:**
1. **Give the areas copy retail's width?** *Recommendation: yes, as g2t2 did.* The value is definite. FE's record and our block do not overlap in the game, so nothing visible changes.
2. **An area record (type 65) under 14 bytes can make retail copy about 4 GB and crash. Keep that?** It happens only when enough bytes were written before it; otherwise the record is skipped. *Recommendation: keep, with a comment, and no bug entry unless such a record is found in FE's data.* The lane runs the skipped case, not the crash.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Code Map

Line numbers are the g2o tree's; recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2z.md`.
- `src/g3d/g3d.c`: 13552-13562, 13577-14262; `routine()`'s entries for `e5b72`, `e5b73`, `e5b9b`, `e5bf3`, `e5c0d`, `e5c58`.
- **Shapes:** `struct metres { uint32_t value; struct service_exit exit; }` from `lon_distance`; `int32_t scene_room(void)`; `struct scene_exit { struct service_exit exit; uint32_t ebx; }` from `scene_once`, `scene_check`, `scene_rebuild`; `struct service_exit` from `scene_step`, `scene_ground`, `scene_ground_step`.
- **Reuse:** `load48`, `store48` of g2n for the differences, if the store widths match.
- **Harness:** `op_frames` drives the callbacks with FE stubs. The lane also calls the CD's routines directly at their addresses.
- **Rows inherited:** 39, the families sc- and gr- (`rows.out` in the trace folder).
- **Queue:** derive it from 1.9g2y's final helpers.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2y; re-derive line numbers, pins, totals and the identity reference.
- [ ] Count at N=20000: each state, each reason to rebuild, each step of the ground's compares, an area found.
- [ ] `src/g3d/g3d.c` -- the build, a paired N=200 checkpoint, then the ground, and another.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 39 rows, and new rows: sc-areas-width, sc-areas-end-signed, sc-areas-kind-zero, sc-near-room, sc-check-or, sc-check-unsigned, sc-state-count-zero, sc-state-count-8000, sc-drop-exit, gr-count-eax, sc-pause-word, sc-far-one-more, sc-room-unsigned, sc-exit-cx, gr-carry, gr-exact-wrap, gr-first-area, gr-height-sign, gr-bits-32, gr-lon-direction, gr-20-aligned, gr-edx-old, gr-areas-edi, gr-check-ecx, gr-check-edx, sc-check-eax, sc-check-ebx, sc-rebuild-ebx.
- [ ] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md` (the state adapters, owner g2ab2).

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2y's final counts.
- **Lane:** CD, baseline and candidate have 0 differences and every inherited key is byte-identical, with two exceptions, **required and not just allowed**. In each the baseline must differ from the CD and from the candidate in exactly the fields named, the vector ends there, and any other difference, or none, fails. CD and candidate have no difference.
    - the overlap vectors with the source one byte below the target and a copy of 2 bytes or more: the target's bytes at `e4fef`;
    - the vectors with `[f9176]` = 8000 in states 2 and 4: the stop reached after the first piece, `e5bca` and `e5c36` on the CD, and the number of FE `+0x18` calls.

  Fields, stops and vectors:
  - step: the routine entered next, `[f91a0]`, `G+444`, `[fd77a]`. Bits 2, 3, 5 of `G+444` alone and in pairs, with and without a build; `G+390` 1 and 2; states 0 to 5 and 7; an unknown address in the table;
  - check: the branch taken. Each reason to rebuild alone; distances fde7 and fde8; 8000 with 7de8;
  - streaming: the pointer, `[fd831]`, `[fd82d]`, `[f919a]` at each FE `+0x18`, and the block up to the pointer at the swap. FE gives -1, 0, sizes 0, 1, 2 and two odd ones in a row; the room at 0 and -1; `[f9176]` 0, 1, 2, ffff and 8000;
  - far: `[fd712..fd71f]`, `G+3e0` and `[f919a]` at `e5815`. Each of the five edges, one below and on; south; latitude 0;
  - bands and box: `[fd6e8..fd70f]` at `e4e49` with carry and borrow and without; `[f92fc..f9319]` and `[fd6e0..fd6e7]` at `e4ed2`;
  - areas: the block, `[fd79f..fd7ac]` and `G+3e4..403` at `e5007`. Lengths e, f, 10 and 11; type 64; ends ff7 and ff8; one that does not fit between two that do;
  - the copy's overlap: the block at `e4fef`, with FE's stub giving a source one byte below the target and one above, odd and even lengths; an 11-byte first record, which is skipped;
  - pause and resume: 46 distinct bytes, each way;
  - ground: `[f9176]` and `[fd736]` at `e5153`, one either side of every compare; 10000 exactly for one distance and for both; a sum with a carry; a build in progress or not; bit 3;
  - areas found: `[fd730..fd73f]`, `[f91d9..f91de]`, `[fd74c]`, `[fd724]`, `[fd750]`, `G+11ec` at `e529b`. Each ellipse test at -1, 0 and 1; +14 with bits above 16; two records that both hold the eye; heights 8000 and 7fff; kinds f0 and f1; `[fd74c]` -1, 0 and 5;
  - before the run: `G+5b2..5c7`, `G+ce8..cf9` at `e5364`; EDI, ECX, EDX and EBX, whole, at `206e25c0`. A recorder of state and EDI, a stop, an invalid opcode first and later, a block without 76, and a program with 0x71;
  - after it: `[fd732]`, `G+20`, EAX, ECX and EDX at `e5383`, whole;
  - EBX, whole, at the return of `e49de` (`e4a35`), for each row of its table: called first and again, a null areas block with `[f9174]` ff on entry (the allocation clears it, so the check runs), a season change, a distance below and above, each reason with `G+390` not 2, no record of type 65, one, and a last one that does not fit;
  - exits: EAX, ECX and EDX at the return of the step, the check, the ground and the ground's step, whole, for every row of trace §5, with tagged entry registers and a UTIL that keeps them;
  - `[fd778]` 0, 1 and 2; `[f9174]` 0 and ff; a null areas block.
- **Comparison contract:** each new trap lists its live fields. Typed results are captured with a validity flag. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed. Host addresses are compared by name.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict. sc-areas-width is equivalent in the walk and visible only in the overlap vectors. It and sc-state-count-8000 have only a candidate form.
- **Residues:** poison of all seven registers after every converted routine changes nothing in the lane, the walk (N=2000 and 20000) and g2m's stock pass, except the values named under "What leaves" and the areas run's four registers. As a control, poison of each of those is caught. Each script asserts its site count.
- **Leftovers:** no register-model global or `SET_*` remains in the scoped routines, except the unknown-state branch.
- **Real modules:** the real FE and CHAIN lane that the plan asks for: one scene built at once and one in pieces from CD scenery, the block and the three positions equal between CD and candidate.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2y's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Claude Opus, 2026-12-22 (`review-xyz-opus.md`): Z1 to Z6 accepted; Z3 is an edit in g2aa.

Codex, 2026-12-22 (`review-ab.md` 2): accepted, the EBX table.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2y's
