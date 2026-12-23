---
title: "Story 1.9, slice g2aa: G3D's scene draw, last callbacks and lifecycle pass typed values"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2z is committed
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** The frame's scene draw, the ground tiles' frame, four CHAIN callbacks and init and deinit still use the register-model globals. About 140 register lines. After this slice only the interpreter, the simple opcodes, the small services and the adapters are left, for g2ab.

**Approach:** Typed parameters, results and locals, with a written exit contract for each callback. Nothing drawn or stored changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (addresses drop `206`; numbers in hex; `[x]` is an image cell):

| Family | CD | Ours |
|---|---|---|
| List 10 | `e48de`, `e5a57` | the callback, `scene_draw` |
| Tiles | `eb681`, `eb838` | `tile_frame`, `tile_texture_program` |
| List 1 | `e4b99` | the callback |
| List 5 | `e5500` | the callback |
| List 3 | `eb55a`, `eb8a4` | the season's callback, `tile_colours` |
| Lifecycle | `e36c0`, `e36d1`, `e3df0`, `e3e27`, `e4710`, `e478c`, `e8c80`, `e8d1f` | `g3d_init`, `g3d_deinit` and their parts |

**Always:**
- **List 10, on:** tiles, then the view's flag, then `scene_once`, then `G+20` (read only now) to the reference, then the draw. Off: the reference, then the areas block freed. Both: `[fd724]` clears byte `G+11ec`.
- **The draw:** the scene, the second queue, CHAIN `+0x20(f, 0, 0)`, the kept programs. Word `G+c90`, byte `[f9125]` and word `[f90f4]` are zeroed twice: before the second queue and after CHAIN.
- **Tiles:** each corner goes to two places, a word and then a dword; the ground's height to four. A texture word whose third byte is 22 keeps the low four bits of its kind. The height difference is 16 bits, signed, against 17d4.
- **List 1:** the builder's step, the threshold, `[fd724]` = 0, the ground's step, then `[f91b5]` halved. When it reaches 0, the palette texture by name, which sets it to 100: every ninth call. Correct our comment, which says every other frame.
- **List 5:** a new height sets the step, by a signed division by 1e, and the count, and adds nothing in that call. A count of 0 writes the height in every call. A negative count does nothing.
- **List 3:** in the south only the low byte of the season changes. The tropics' bounds are included. The season has no upper bound; `retail_byte` stays.
- **CHAIN's order of registration** stays: 10, 1, 5, 1, 9, 14, 3, 6, 3. Deinit's order of calls stays.
- **Nested runs, whole registers.** For the first two, EDI and ECX are GLOBAL and EDX the program.

  | Run | EBX |
  |---|---|
  | tiles | dword `G+420` >> 10; the callback's entry value when `G+dce` is 1 |
  | scene | what `scene_once` returns, given the tiles' value: the same when it did nothing, else by g2z's table |
  | second queue's models | the entry's key, which is 0 (g2x) |
  | kept programs (g2y) | the second queue's address when there is one, from `queue_alloc` at `e6248`; else the scene's value |

  CHAIN `+0x20` keeps EBX.

- **Exit contract.** EBX, ESI, EDI and EBP are the caller's.

  | Callback, path | EAX | ECX | EDX |
  |---|---|---|---|
  | 10, on | the last kept program's result, or CHAIN's when none ran | 0 | CHAIN's |
  | 10, off, no areas block | `G+20` << 8 | entry | bits 20 to 3f of the sign-extended `G+20` << 8 |
  | 10, off, block freed | HOST's | HOST's | HOST's |
  | 1, the ground ran or a check was made | g2z's exit | g2z's | g2z's |
  | 1, no ground | the threshold | what the step left (g2z) | what the step left |
  | 1, ninth call | the name's length + 1 | HOST's | HOST's |
  | 5, new height | the quotient | entry | the remainder |
  | 5, counting | the step | entry | entry |
  | 5, count 0 or negative | `[fd73c]` | entry | entry |
  | 3, first call | the dword at `[f91ff]`, AL = the letter | HG2D's, CX = word `G+566` | HG2D's |
  | 3, later | argument b, AL = the letter | entry, CX = word `G+566` | entry |

- **EDX of a callback is live** (CHAIN-1): not poisoned.
- **Lifecycle exits, whole:** EBX, ESI, EDI, EBP are kept.

  | Entry | EAX | ECX | EDX |
  |---|---|---|---|
  | `+0x04` | the queue's entries | its array | after a resize or a new queue the import's; with the capacity unchanged (a second init) CHAIN `+0x18`'s from `f4570` |
  | `+0x08` | HOST `+0x214`'s | its | its |

- **Retail bugs, kept, to register:**
  - (a) `e36de` frees the first queue only; the second, `[fd880]`, leaks;
  - (b) `eb5b6`: the season's letter is read at `[fdc43 + G+248]` with no bound. A season above 3 puts a wrong byte into five texture names, as in MAIN-6 and MAIN-18.

  G3D-17's variables at a second init stay as they are.
- **Imports** go through g2w2's typed bridge, with retail's Linkage address, ECX and EDX, whole.
- **Residues:** static reading found no reader of any other register these routines leave. The implementer audits it; a read that turns up gets a named mirror.

**Never:**
- Free `[fd880]`; bound the season; change the order of the calls.
- Remove the interpreter's register model, the `SERVICE` macros or any adapter (g2ab).
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:**
1. **Run one short flight with the ABI-off modules at the end of this slice?** *Recommendation: no; the ABI-off probe is enough.* It drives all nine callbacks through native CHAIN for 100 frames. A flight belongs to the story's last step.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Code Map

Line numbers are the g2o tree's; recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2aa.md`.
- `src/g3d/g3d.c`: 1000-1035, 14321-14532, 14647-14692, 14708-14850.
- **Shapes:** `fs98_addr tile_program(uint32_t word)`; `struct service_exit scene_draw(uint32_t ebx)`; `uint32_t draw_second_queue(uint32_t ebx)` is g2x's; every callback body returns `struct service_exit` and its wrapper publishes it until g2ab2. The ABI-off adapter exists since g2w1.
- **1.9h2b2's rule** covers `scene_draw`'s call of CHAIN `+0x20`: with the retail ABI on, EDX comes back from it. EDX going in is not read: CHAIN loads it from its argument (`2066120e`).
- **Harness:** `op_frames`, `op_callback`. CHAIN's `+0x20` stub leaves tagged ECX and EDX, so the exit table can be read off.
- **Rows inherited:** haze-neg, queue-freed, cb-scene-on, cb-11ec-view, cb-off-free, cb-724, cb-reference, cb-threshold, cb-texture-halve, dr-chain, dr-c90, tf-dce, tf-switch, tf-7000, tf-ground, tf-height, tf-cd2, tf-kind22, tf-seven.
- **Queue:** derive it from 1.9g2z's final helpers.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2z; re-derive line numbers, pins, totals and the identity reference.
- [ ] Count at N=20000: each path of each callback, each tile kind, both sides of the height test.
- [ ] `src/g3d/g3d.c` -- the conversion, then a paired N=200 checkpoint.
- [ ] `docs/retail-bugs.md` and the source -- register (a) and (b) as "kept", next free ids at implementation; mark `retail_byte`'s use in the season's callback.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 19 rows, and new rows: cb10-edx, cb10-ecx, cb10-g20-early, cb10-off-edx, dr-90f4, dr-order, dr-3cells-once, tiles-pair, tiles-ebx, scene-ebx, kept-ebx-queue, kept-ebx-none, init-exit-edx, deinit-exit-eax, tiles-height-signed, cb5-edx, cb5-zero-once, cb5-truncate, season-bh, season-bound-equal, season-eax, season-cx, season-once, init-order, deinit-order.
- [ ] ABI-off probe for all nine callbacks, `+0x04` and `+0x08`.
- [ ] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`; the list of what is left for g2ab, checked against `trace-g2ab.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2z's final counts.
- **Lane:** CD, baseline and candidate have 0 differences and every inherited key is byte-identical. Fields, stops and vectors:
  - list 10: `G+394` and `G+11ec` at `e4941` and at the return; `[f916a..f916f]` at `e5a57` and at `e497b`. `G+390` 1, 2; `G+dce` 0, 1, 2; the view's word 0, 1, 2; `[fd724]` 0, 1; `G+20` 7fffffff, 80000000 and 100; HOST's `+20c` stub, reached from `scene_once` with a null areas block, that changes `G+20`: the reference gets the new value;
  - the draw: the order of the model run, the second queue, CHAIN and the drain; at each, `G+c90`, `[f9125]`, `[f90f4]`, `[f919c]`, `[f91b7]`. A scene and a CHAIN stub that each set the three cells; a second queue or none; kept programs or none;
  - nested runs: EDI, ECX, EDX, EBX and the PC at `206e25c0`, whole, for the tiles, the scene, a second-queue model and a kept program, with a second queue and without, and for each row of g2z's EBX table; with `G+dce` 1 and a tagged entry EBX. A recorder of state and EDI, a stop, an invalid opcode first and later;
  - tiles: `[fdc1f..fdce8]` at `eb82d`. Distinct bytes in all five positions; kinds 0, 7, 9 and 1, and 22 with low nibble 0, 7, 9, 5; `G+cd2` 0 and 1; differences 17d4, 17d5 and 8000;
  - list 1: `[f9178]`, `[fd724]` at `e4bcd`, `[f91b5]` and the texture calls at the return. `G+cb4` 0 to 3; `[f91b5]` 0, 1, 2, 100, and ten calls in a row;
  - list 5: `[fd744]`, `[fd748]`, `[fd74c]`, `[f91d9..f91de]` at the return. Each branch; changes of 1d, 1e, -1d, and 7fffffff against 80000000; 32 calls in a row;
  - list 3: the 2e words, `[fddf1]` and the five letters at the return. First and second call; seasons 0 to 4 and 102, in both hemispheres; latitudes on both bounds and one outside;
  - callbacks: all seven registers, whole, at each return, for every row of the exit table, with tagged entry registers;
  - lifecycle: `[f90f6]`, `[fdc3d]`, `[fdc3f]`, `[fdc1a]` and the ordered HOST and CHAIN calls with their arguments, at both returns. Bytes `G+3aa` and `G+3ab` 0, 1, ff; deinit with each block null and set; init, deinit, init. **All seven registers, whole, at both returns**, for a first init, a resize, and an unchanged capacity;
- **Comparison contract:** each new trap lists its live fields. Typed results are captured with a validity flag. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed. Host addresses are compared by name.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict. Rows on EBX and on the exits are equivalent in the walk and visible only under the new traps.
- **Residues:** poison of all seven registers after every converted routine changes nothing in the lane, the walk (N=2000 and 20000) and g2m's stock pass, except the nested runs' four and the exit table's cells. As a control, poison of each of those is caught. Each script asserts its site count.
- **Leftovers:** no register-model global or `SET_*` remains in the scoped routines.
- **ABI:** the ABI-off probe calls init, 100 frames of lists 1, 3, 5, 6, 9, 10 and 14 through native CHAIN, and deinit, checks ESP after each call, and compares the state with the retail-ABI build's.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2z's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Second review (`review2-ab.md`): 6 accepted.

Codex, 2026-12-22 (`review-ab.md`): 2 accepted (EBX to the end of the frame); 6 accepted here (EDX into CHAIN is dead); 11 accepted (exits at both lifecycle returns; the season registered).

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2z's
