---
title: "Story 1.9, slice g2y: G3D's deferred programs and libraries pass typed values"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2x is committed
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** The programs that scenery keeps for later (opcodes 0x74, 0x8b), the libraries it calls by id (0x63), their ageing and two CHAIN callbacks still use the register-model globals. About 95 register lines.

**Approach:** Typed parameters, results and locals, with a written exit contract for the two callbacks. Nothing drawn, loaded or stored changes; one register no one is known to read is corrected.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (addresses drop `206`; cells `[710...]` drop `20`):

| Family | CD | Ours |
|---|---|---|
| Keep | `f43e9`, `f43fe`, `f4412` | `op_defer`, `op_defer_far`, `defer_program` |
| Run | `f445e` | `drain_lists` |
| Empty | `f44be`, `f4505` | `release_lists`, the list 6 callback |
| Library | `f46c3` | `op_library` |
| Ageing | `f462b` | `age_libraries`, the list 3 callback |
| Lifecycle | `f4390`, `f43ba`, `f4570`, `f459a` | the two init and two deinit routines |

**Always:**
- **Keep:** the offset is from the opcode, a signed word or a dword. The list number is a word, zero-extended; 40 and above drop the program. The PC moves before the HOST call. Entry order: program, `[f919c]`, `[f91b7]`.
- **Run:** lists 0 to 3f. The count is exchanged with 0 before the list's first run, the data pointer is read once, and all counts are zeroed at the end. Each entry sets `[f919c]`, the PC and `[f91b7]`, then runs **without any reset**: what one program leaves in the drawing state the next one gets.
- **Library:** the id is compared as four dwords. A new entry gets the id, then +10 = 0, then FE `+0x3c` for the size, then the block, then FE `+0x3c` for the data; that second answer is not tested. The count word is 3 after every use. The run is `+0x1c`'s: it resets the drawing state but not the scale or the context.
- **Ageing:** one less each call, freed when it goes negative, or always with `[710a90]` set. After a removal the same address holds the next entry.
- **Nested runs, whole registers:**

  | Run | EDI | ECX | EDX | EBX |
  |---|---|---|---|---|
  | kept programs | GLOBAL | entries left in this list, this one included | what CHAIN `+0x20` left before the drain | the second queue's address when there is one (`e6248`); else what the scene run had (g2aa's table) |
  | library | the entry's address | GLOBAL | program | the handler's; for a new entry the id's second dword (`f4733`) |

  EBP is retail's stack address there and is not compared.
- **One mismatch to correct:** ours passes the handler's EBX for a new library too. Only opcode 0x8c could pass it on, to a native callback. The CD's value is definite, so it is reproduced.

- **EDX passes through the drain.** The interpreter restores it, so the list 0x10 callback returns CHAIN's EDX. `drain_lists` takes it, and EBX, as parameters for its runs; it changes neither.
- **Exit contract.** EBX, ESI, EDI and EBP are the caller's.

  | Entry | EAX | ECX | EDX |
  |---|---|---|---|
  | list 6 | 0 when list 3f has no data, else its HOST `+0x304`'s | 0 | entry, or the last `+0x304`'s |
  | list 3 | argument b, or the last `+0x300`'s | 0 | entry, or the last `+0x300`'s |

- **EDX of a callback is live** (CHAIN-1) and is not poisoned. So is `f4570`'s: with the queue's capacity unchanged, `+0x04` returns the EDX of its CHAIN `+18` call. The routine returns it, and init publishes it until g2aa.
- **Retail bugs, kept, to register** (static readings; I did not search the CD's scenery for a case of (a)):
  - (a) `f4469`, `f44ad`: programs kept from inside a kept program. For the same list they land from index 0 on. One that lands on an entry already run, or running, is lost; one that lands on a waiting entry runs in that entry's place, and the waiting program is lost. For an earlier list they are dropped, for a later one they run;
  - (b) `f45c3`: `[710a90]` is set at deinit and never cleared, so after a second init every library is freed each frame.
- **Dead code** `f4523`, which nobody calls, stays out.
- **Imports** go through g2w2's typed bridge, with retail's Linkage address, ECX and EDX, whole.

**Never:**
- Clear `[710a90]` at init; copy a list before running it.
- Change the scene draw (g2aa) but for its one call of `drain_lists`, which now passes EDX and EBX; change `run_program`, FE or HOST.
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:** nothing. Every value here is definite in retail and is reproduced, the EBX of a new library included. The ABI-off form of the two callbacks is g2w1's Ask First 2.

**Decided (2026-12-22, user):** approved at Checkpoint 1. No open questions.

</frozen-after-approval>

## Code Map

Line numbers are the g2o tree's; recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2y.md`.
- `src/g3d/g3d.c`: 5872-5905, 14284-14315, 14697-14706, 14983-15113.
- **Shapes:** `void defer_program(fs98_addr program, uint32_t list)`; `void drain_lists(uint32_t edx, uint32_t ebx)`; `struct service_exit release_lists(struct service_exit entry)` and the same for `age_libraries`.
- **Harness:** `op_frames` reaches the drain, `op_callback` the two callbacks. HOST's `+0x304`, `+0x300`, `+0x2f8` stubs leave tagged ECX and EDX, so the table can be read off. The HOST list stub grows its data on `+0x2f8`: set the size so that vector (a) runs once with and once without a move, and stop before the walk reads a freed block.
- **Rows inherited:** library-dword3, library-count, library-fetch, library-step, library-clean, dr-context.
- **Queue:** derive it from 1.9g2x's final helpers.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2x; re-derive line numbers, pins, totals and the identity reference.
- [ ] Count at N=20000 how often a kept program runs, a library is fetched, found, aged out.
- [ ] `src/g3d/g3d.c` -- the conversion, then a paired N=200 checkpoint.
- [ ] `docs/retail-bugs.md` and the source -- register (a) and (b) as "kept", next free ids at implementation.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the six rows, and new rows: defer-list-bound, defer-index-signed, defer-pc-base, defer-context-swap, drain-order, drain-count-late, drain-reset-each, drain-ecx, drain-sweep, drain-data-reload, library-id-first, library-entry-edi, library-size-first, library-block-kept, library-new-ebx, age-step-after-remove, age-at-zero, age-flag, cb6-eax, cb3-eax, cb3-edx.
- [ ] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2x's final counts.
- **Lane:** CD, baseline and candidate have 0 differences and every inherited key is byte-identical. **One exception, required and not just allowed:** EBX at `206e25c0`, in the vectors named `library-new-*`, for the run of a new entry and for the runs that another 0x63 in that program starts. There the baseline must differ from the CD and from the candidate, because it passes the handler's EBX. The handler's EBX is tagged so that it never equals the id's second dword. Any other difference, or none there, fails. CD and candidate have no difference. Fields, stops and vectors:
  - keep: the list header, all 12 bytes of the entry and the PC at `f445d`. Offsets of both signs, a dword offset; lists 0, 3f, 40 and ffff, with the 64 headers unchanged for the last two;
  - run: at each `206e25c0` from `f4492`: list number, `[f919c]`, `[f91b7]`, the PC, `G+c90`, `[f9125]`, `[f9159]`, and EDI, ECX, EDX, EBX whole. Two entries in one list, one in each of two; a program that leaves `G+c90` and `[f9159]` changed before another; programs that stop first, are invalid first, and are invalid later. A recorder keeps state and EDI;
  - (a): a kept program that keeps two more in its own list with one entry waiting, one in list i - 1, one in list i + 1: the programs run, in order, and the 64 counts at `f44bd`;
  - empty: the ordered `+0x304` calls and the headers at `f4504`; no list with data, one with count 0, list 3f;
  - library: the ordered HOST and FE calls with their arguments and the entry's 18 bytes at `f47eb`; ids that differ only in one dword, for each of the four; FE answering 0 and 1; size 0 and 40; an entry found with a block and without. At `206e25c0`: EDI, ECX, EDX, EBX, `[f91b7]`, `[f9159]`. A program that stops, is invalid first and later, and one that holds another 0x63. PC at `f4802`;
  - ageing: the ordered calls, and the list's count and entries at `f46bc`. Count words 3, 1, 0 and 8000; an entry without a block; two dying in a row; `[710a90]` 0 and 1; an empty list;
  - callbacks: all seven registers, whole, at each return, for each cell of the exit table, with tagged entry registers.
- **Comparison contract:** each new trap lists its live fields. Typed values are captured directly, zero included, with a validity flag. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict. library-new-ebx has only a candidate form, which puts the handler's EBX back; its witness is the exception's field.
- **Residues:** poison of all seven registers after every converted routine changes nothing in the lane, the walk (N=2000 and 20000) and g2m's stock pass. Live, not poisoned: the registers in the two tables, EDX through the drain, and `f4570`'s EDX. As a control, poison of each is caught. Each script asserts its site count.
- **Leftovers:** no register-model global or `SET_*` remains in the scoped routines, except the ESI and EDI the interpreter hands an opcode and what `run_program` publishes.
- **ABI:** the ABI-off probe calls both callbacks through native CHAIN and checks ESP and the lists after each.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2x's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Claude Opus, 2026-12-22 (`review-xyz-opus.md`): Y1 to Y4 accepted.

Codex, 2026-12-22 (`review-ab.md` 2): accepted, EBX named for the kept programs.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2x's
