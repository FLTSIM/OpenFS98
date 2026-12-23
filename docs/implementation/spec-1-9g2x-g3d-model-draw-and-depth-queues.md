---
title: "Story 1.9, slice g2x: G3D's model drawing and depth queues pass typed values"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2w4 is committed
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** Drawing a model (Linkage `+0x20`, `+0x24`, `+0x28`), the depth queue (`+0x30`, `+0x34`, `+0x38`), the second queue and four opcodes still use the register-model globals. About 270 register lines.

**Approach:** Typed parameters, results and locals, and a written exit contract for the six services. Nothing drawn or stored changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (addresses drop `206`; `[x]` is an image cell):

| Family | CD | Ours |
|---|---|---|
| Draw | `e1590`, `e15c3`, `e15ee` | `draw_counted`, `draw_uncounted`, `draw_model`, `draw_model_kept` |
| Insert | `e5d60`, `e5e1d`, `e5e56` | `queue_model`, `queue_search`, `queue_prepare`, with `publish_relative`, `publish_sphere_ax`, `publish_sphere_ecx` |
| Draw the queue | `e600f`, `e5ff7`, `e5f91` | `queue_draw`, `queue_draw_all`, `queue_drain` |
| Storage | `e6096`, `e61dd`, `e615e` | `queue_alloc`, `queue_size`, `queue_free` |
| Second queue | `e61ef`, `e6225` | `queue_second`, `draw_second_queue` |
| Opcodes | `e4259`, `e4279`, `f1a5b`, `ea861` | 0x32, 0x2b, 0x75, 0x5a |

**Always:**
- **Limit:** the lower of the table at `fd864`, indexed by `G+b60` as it is, and the queue's capacity; stored at `[fd878]`. Only `queue_alloc` clamps the level to 4.
- **Insert:** when the limit is at or below the count, the count goes down by one and the entry at array[limit - 1] is used again. Otherwise the free pointer gives the entry and moves up 2c. Stores: +0, +8, +24, the offsets, the distance, +28. Search by unsigned distance; the new entry goes before an equal one found.
- **Refusal** always takes 2c off the free pointer: retail bug (a), kept.
- **A model is tested by its first word here, by its first byte in the draw.**
- **0x77** writes the dword at `[f91d9]` into the program before the position is read. 0x89 gives the context; otherwise the key does. `[f91b7]` is put back on every path. G3D-13's fix stays.
- **Drain:** from the last to the first. The array cell is read again each time, the count is not. The one-shot word, `[f919c]`, `[fd884]`, `[f9159]`, `[f91b7]`, then the run. An entry at the near bound is not drawn, one at the far bound is; both signed. A queue at its limit does not draw its farthest entry.
- **Nested runs, whole registers:**

  | Run | EDI | ECX | EDX | EBX | Reset |
  |---|---|---|---|---|---|
  | `+20`, `+24`, `+28` | GLOBAL | GLOBAL | program | the caller's | yes |
  | drain | entries left, this one included | GLOBAL | program | the entry's key | yes |
  | 0x5a | the handler's | the handler's | the handler's | the handler's | no |

  EBP is retail's stack address in the runs of the first two rows and is not compared; 0x5a hands on the EBP it was given.
- **`draw_second_queue` leaves a live EBX:** the kept programs start with it (`f4492`, g2y). It takes EBX and returns it: as it came with no second queue, else the address in `[fd87c]` that `e6096` leaves (`e613e`). This slice edits its one call in `scene_draw`, which publishes the result until g2aa.

- **0x5a** zero-extends its word, and reads it again after the run. 0x75 and 0x5a move the PC before the call, 0x32 and 0x2b after it.
- **A resize** (`+34` with reset, or the second queue) empties the queue.
- **Exit contract of the six services.** EBX, ESI, EDI and EBP are the caller's. Shift counts are in hex.

  | Entry, path | EAX | ECX | EDX |
  |---|---|---|---|
  | draw, not a model | `G+5c4` | entry | entry |
  | draw, first opcode a stop | the stop cell | GLOBAL | program |
  | draw, a later stop | the stop cell | that opcode's PC | program |
  | draw, first word invalid | high half of the program's address, low half the word | GLOBAL | program |
  | draw, a later word invalid | the word | that word's PC | program |
  | `+38`, no queue | entry | entry | entry |
  | `+38`, not a model | the model | entry | entry |
  | `+38`, G3D-13's path (ours only: the CD crashes at `e5f90`) | that instruction + e | entry | the limit, less 1 when evicting |
  | `+38`, distance above ffffff | the distance | GLOBAL + 2fc | R = (word `G+30e` << 10) \| word `G+31a` |
  | `+38`, out of range | the distance | high half of GLOBAL + 2fc, CX = DX | S = (R << 18) \| (distance >> 8) |
  | `+38`, out of view | the distance | the sphere's rotated y | S, or R when the range word is 0 |
  | `+38`, taken | 4 * the count before | 0 | as for out of view |
  | `+30`, `+34` | `[fd884]` | 0 without a reset, else the array's address | entry when nothing was looked at; else the last entry's address, or its program's when it ran; the import's when resized |

- **`+0x04` and `+0x08` end in this slice's storage routines** (`e3e21`, `e36de`), so what these leave is live too. `queue_alloc` and `queue_free` return `struct service_exit`; init and deinit publish it until g2aa, whose table has the values: `queue_alloc` the entries, the array, and EDX as it came or the import's; `queue_free` HOST `+214`'s three.

- **Retail bugs, kept, to register:**
  - (a) `e5e12`: with a full queue, a refused model has already pushed out the farthest one, and the free pointer still goes back 2c, onto the entry handed out last. If that one is live, the next model **offered**, refused or not, is written over it.
    - Refused: the old model is gone, and the refused one stands in its array cell with its own distance, so the order can be wrong. +28 still names the old model's one-shot word, and the drain writes there. Each further refusal overwrites the entry again.
    - Taken: two array cells name the new model. It is drawn twice, unless one of them is the last cell and (b) skips it.
    - No harm when the entry pushed out was itself the last one handed out, as always at capacity 1.

    A player could see this in dense scenery; that a scene fills the queue (250 to 700 models) is not shown;
  - (b) `e606a`: a full queue never draws its farthest model;
  - (c) `e5d92`, `e6048`: a level above 4 reads past the table.
- **Imports** go through g2w2's typed bridge, with retail's Linkage address, ECX and EDX, whole.
- **Residues:** static reading found no reader of any other register these routines leave. The implementer audits it. If a read turns up, add a named mirror and report it.

**Never:**
- Fix (a), (b) or (c); clamp the level anywhere new.
- Change the scene draw, except for its one call of `draw_second_queue`; change `object_relative`, `object_distance`, `sphere_in_eye` or `object_from_queue` (g2n, g2o), or the interpreter.
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:**
1. **ABI-off types for the six slots.** *Recommendation: `uint32_t draw(model)`, `void queue_model(model, key)`, `uint32_t queue_draw(farthest, nearest, reset)`, `uint32_t queue_draw_all(void)`, plain C, in this slice.* `+24` must return EAX: MAIN `207eadc1` keeps its high half. `+34`'s is added up by WINDOW `20906f12`. No outside reader of `+38`'s was found.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Code Map

Line numbers are the g2o tree's; recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2x.md`.
- `src/g3d/g3d.c`: 908-968, 6480-6492, 6840-7235, 13569, 14266-14282, 14743-14808. Callers outside the slice (only the calls change): `scene_ground`, `scene_draw`, `tile_frame`, `frame_earth`, init, deinit. `include/fs98/g3d.h` for the types.
- **Shapes:** `struct queue_offer { int refused; struct service_exit exit; }` from `queue_prepare`; `uint32_t *queue_search(uint32_t distance)` as an address; `draw_model` returns `struct service_exit`. `service_exit` is g2w1's.
- **Harness:** `op_queue_model`, `op_queue_draw`, `op_run` in `tools/difftest/g3ddiff.c`. The walk never fills the queue. The lane sets the capacity cell to 1, 2 or 3 instead of queueing 250.
- **Rows inherited:** model-v, model-even, model-eye, counted-swap, queue-clamp, queue-header, queue-from-entry, dr-second, mirror-relative-edx, mirror-sphere-ax, mirror-sphere-ecx.
- **Queue:** derive it from 1.9g2w4's final helpers.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2w4; re-derive line numbers, pins, totals and the identity reference.
- [ ] `src/g3d/g3d.c`, `include/fs98/g3d.h` -- the conversion; delete the three publishers; correct the comment on 0x5a's offset; then a paired N=200 checkpoint.
- [ ] `docs/retail-bugs.md` and the source -- register (a), (b), (c) as "kept", next free ids at implementation.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the inherited rows, and new rows: queue-word-v, queue-limit-min, queue-evict-last (array[count - 1]), queue-drain-limit (starts from the limit), queue-refuse-kept, queue-refuse-early (tests before it writes), second-ebx-lost, alloc-exit-edx, free-exit-eax, queue-equal-after, queue-search-signed, queue-insert-forward, queue-one-shot-late, queue-drain-order, queue-drain-low-equal, queue-drain-edi, queue-drain-cell-cached, queue-draw-farthest, queue-second-key, op5a-signed, op5a-reset, op5a-word-cached, op75-pc-late, draw-not-model-eax, draw-3a8-late, queue-exit-ecx, queue-exit-edx.
- [ ] ABI-off probe for the six slots, if approved.
- [ ] Queue and helpers; `docs/modules/g3d.md` (the exit table, bug a's effect), `docs/tools.md`, `deferred-work.md` (close g2n's and g2o's entries owned by g2x).

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2w4's final counts.
- **Lane:** CD, baseline and candidate have 0 differences and every inherited key is byte-identical. One exception: a first instruction that is not an object (G3D-13), with a full queue and without. There the CD must reach `e5f90` with the old `[f91b7]` as its return address and stops; only baseline and candidate are compared after it. Fields, stops and vectors:
  - draw: `[f915f..f9165]`, `[f91b7]`, `[f9159]`, `G+e06..e0b` at `e1656`; `G+3a8` at `e167d`; all seven registers at the return, for each exit row. Odd and even model addresses; `G+5b4` = 01000000; `G+5bc` = 80000000; a model whose word is 0176, drawn by `+28` and refused by `+38`;
  - nested runs: EDI, ECX, EDX, EBX and the PC at `206e25c0`, whole, and a recorder's copy of the state cells, for `+28`, the drain and 0x5a. Each with a program that stops first, stops later, is invalid first and invalid later;
  - insert: the header, the array and every entry byte at `e5e16`, after the count's store. 0 to 3 entries before; distances below, between, above, equal to one and to two;
  - limit: capacity 1, 2 and 3, count one below and at it. Evicting and taken; evicting and refused by the range, by the sphere and by the first instruction; then one more model, then a draw;
  - bug (a), capacity 3, the entry pushed out *not* the last handed out: refused, refused, draw, once by the range and once by the sphere; and refused, taken, draw. After every offer, refused or not: the header with the free pointer, the array, and all 2c bytes of every entry, +28 included. In the draw, each model and the word at each +28;
  - count above the limit: three entries at capacity 3, then the table's cell set to 2. One offer taken, one refused, one draw, each from that state: the entry used is array[1], and the drain starts at array[1], the last of three being skipped;
  - prepare: `[f91b7]` and the entry at `e5f3e`, for 3a, 4c, 3c, 2f, 77 and one other opcode, with and without 0x89; 0x77's three words in the program;
  - range: distance 00ffffff and 01000000; range word one below, equal, above, 0; radius 0 and one out of view;
  - drain: at each `206e2550` the model, `[f919c]`, `[fd884]`, `[f9159]`, `[f91b7]` and the one-shot word. Altitudes on both bounds and one beside them, 80000000 and 7fffffff; count at the limit; a model that queues a nearer and a farther one while it runs; reset 0 and 1;
  - resize: the level raised and lowered with entries queued; the HOST call and its arguments, the header after it;
  - 0x32 and 0x2b with offsets of both signs; 0x5a with w = 0008 and 8000, with `[fdc37]` set and clear, and a program that changes w; 0x75 twice, first with no second queue: `[fd87c]`, `[fd880]` and the PC at `e5d60` and at the return;
  - `draw_second_queue`: EBX, whole, at `e5a9a`, with a second queue and without, with a tagged entry value;
  - `+0x04` and `+0x08`: all seven registers at the return, for a new queue, a resize and an unchanged capacity;
  - services: all seven registers, whole, at each return, for every row of the exit table, with tagged entry registers.
- **Comparison contract:** each new trap lists its live fields. Typed results are captured with a validity flag. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed. Entry addresses are compared as offsets.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict.
- **Residues:** poison of all seven registers after every converted routine changes nothing in the lane, the walk (N=2000 and 20000) and g2m's stock pass. Live, not poisoned: the nested runs' EDI, ECX, EDX, EBX, EAX, ECX, EDX at the exits of the six services, of `queue_alloc` and of `queue_free`, and EBX after `draw_second_queue`. As a control, poison of each of those is caught. Each script asserts its site count.
- **Leftovers:** no register-model global or `SET_*` remains in the scoped routines, except the ESI and EDI the interpreter hands an opcode what `run_program` publishes, and the publications of `draw_second_queue`'s EBX, `queue_alloc`'s and `queue_free`'s exits, which g2aa removes.
- **ABI:** retail-ABI slots keep their `SERVICE` wrappers. In the ABI-off build the probe calls the six through the installed Linkage and compares state and calls with the retail-ABI build's; swapped slots and an ignored argument are caught.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2w4's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Claude Opus, 2026-12-22 (`review-xyz-opus.md`): X1 to X6 accepted.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2w4's
