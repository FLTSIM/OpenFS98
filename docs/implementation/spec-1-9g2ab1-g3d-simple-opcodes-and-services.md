---
title: "Story 1.9, slice g2ab1: G3D's simple opcodes, small services and import bridge pass typed values"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2aa is committed
review_loop_iteration: 0
context: []
---

**To recheck when g2p to g2aa have landed** (this draft is from the g2o tree): the list of routines in Scope, the calls whose exits are live, the harness hooks, every line number. See `trace-g2ab.md` section 8. The marks **[R]** below show where.

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** After g2aa, some fifty simple opcodes, the object opcodes, six small services and the import bridge still use the register-model globals. About 230 register lines. **[R]**

**Approach:** Give them typed values. The interpreter, the map of addresses and the globals themselves stay for g2ab2. Nothing drawn or stored changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (g2o lines; addresses drop `206`; numbers in hex) **[R]**:

| Family | Lines | Ours |
|---|---|---|
| Simple opcodes | 873-905, 1041-1635 | `op_end` to `op_03`, with `lods16`, `lods32`, `init_variables` |
| Variables | 1187-1240 | `variable`, `variable_at`, `variable_unmapped` |
| Objects | 6620-6830 | `object_tests`, `place_object`, `object_target`, `op_object*`, `object_check` |
| Mesh compiler's opcode | 7827 | `op_compile_mesh` |
| Services | 15116-15290 | `+3c`, `+40`, `+44`, `+5c`, `+60`, `+64` |
| Imports | 675-726 and each use | `import_call`, `import_depth_point`, `IMP*` and the named macros |

**Always:**
- **PC:** a handler reads its operand from the ESI it was given; the cell `[f9126]` moves at the same points as today. 0x8c keeps the PC in a local across the call, so a callback's change of the cell is lost.
- **Nested runs of 0x23, 0x8a, 0x5c, 0x5b:** no reset. EDI, ECX and EDX are the handler's. EBX is the handler's; in 0x5b it is the variable's address. EBP is the run's, unchanged, and is compared only below a run started by `+18`, `+1c` or `+50`, as for 0x8c. Whole registers.
- **0x23 and 0x8a read the cell twice before the run:** for the target (`e41a5`, `e41cd`) and for the way back (`e41ab`, `e41d3`).
- **0x8c:** the callback gets EAX = the target, and the handler's EBX, ECX, EDX, ESI and EDI. EBP is the run's: the caller's for a run started by `+18`, `+1c` or `+50`. In every other run the CD holds a stack address there; it is not compared.
- **Objects, one-shot word (G3D-4):** 0x3a and 0x3c exchange it with 0 before any test and sign-extend it (`e64f3`, `e6591`). The placements read it only with `[f917c]` set, zero-extended, and clear it later, after the relative position and the distance (`e62b2`, `e62ee`). **Range:** only the placements' tests count `G+e04` down (`e6318`). 0x3a and 0x3c go to their target without it (`e6547`, `e6554`), and a rejected sphere never counts.
- **Exit contract of the services.** EBX, ESI, EDI and EBP are the caller's.

  | Slot | EAX | ECX | EDX |
  |---|---|---|---|
  | `+3c` (g2w2 publishes it; here only the wrapper is looked at) | x magnitude | count | depth |
  | `+40` | `[f912a]` | entry | entry; **the flags too** |
  | `+44` | the quotient, repaired | word `G+d42` + 8 | the remainder, repaired |
  | `+5c` | entry, with AL = `[f915c]` on a reload | entry | entry |
  | `+60` | entry | entry | entry |
  | `+64`, word at most 93 | the next address, or 0 | the length | the multiplier; for 0x15 rows * columns |
  | `+64`, word above 93 | 0 | 0 | entry |

- **`+40` stays in assembly** with the retail ABI on, two instructions: MAIN `207e9230` goes on using ECX and EDX, and C does not promise the flags.
- **Imports:** every call still on the old bridge moves to g2w2's typed one, and the old bridge goes, with its depth-point form and `IMP*`. Each call gets retail's Linkage address, ECX and EDX, whole, as typed values. The lanes keep every field they log today. Where the exit is live (the tables of `+2c`, `+48`, `+4c`, `+50` and of g2w1 to g2aa) the result is used: UTIL keeps every register, EAX = its Linkage address included, so there they come straight back out (g2z's check). EDX going into CHAIN `+0x20` is not live: CHAIN loads EDX from its argument (`2066120e`). **[R]**
- **ABI-off builds** use the plain calls everywhere; there ECX and EDX of an import mean nothing.
- **Residues:** static reading found no reader of any other register these routines leave. The implementer audits it. If a read turns up, add a named mirror and report it.

**Never:**
- Change `interpret_program`, the handlers' form `void f(void)`, `routine()` or an adapter (g2ab2).
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:**
1. **ABI-off C entries for `+5c` and `+60`?** *Recommendation: yes, `void (*)(void)`.* They take no argument, so today's wrappers do no harm there, but they need the globals.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Code Map

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2ab.md`, sections 2 to 5. `cover.py` beside it lists routines with register use that no spec names.
- `src/g3d/g3d.c`: lines above **[R]**; `include/fs98/g3d.h`.
- **Shapes:** `fs98_addr variable_address(int16_t number)` with `table_variable_address` and `contextual_address`, which exist; `int place_object(fs98_addr pc, fs98_addr position, uint32_t scale)`; `import_registers` from g2w2.
- **Reuse:** `op_8f` already reads the PC cell; `instruction_next` is typed.
- **Rows inherited:** the 47 ids of trace section 9, g2ab1.
- **Queue:** derive it from 1.9g2aa's final helpers.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2aa. Redo trace section 8, points 1 to 5, and put the result before the user if the scope or the size changes by more than 50 lines.
- [ ] List the calls whose exits are live, and which of those imports keep registers.
- [ ] `src/g3d/g3d.c` -- opcodes and objects, a paired N=200 checkpoint; services and imports, another.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the 47 rows, and new rows: call-pc-once, call-ebx, via-ebx, native-pc-kept, native-eax, object-count-sphere, object-count-check, object-place-sign, object-check-sign, object-clear-late, svc40-ecx, svc40-flags, svc44-ecx, svc5c-eax, svc60-eax, svc64-ecx, svc64-edx-entry, svc64-product, import-exit-edx, import-util-ecx, import-util-eax.
- [ ] ABI-off probe for the six slots.
- [ ] Queue and helpers; `docs/modules/g3d.md`, `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2aa's final counts.
- **Lane:** CD, baseline and candidate have 0 differences and every inherited key is byte-identical. Fields, stops and vectors:
  - each opcode in Scope: the PC cell and the bytes it writes, at `206e25f0`, with an operand at each sign and each branch, with a context and without, with a mapped and an unmapped variable;
  - 0x23, 0x8a, 0x5c, 0x5b: the PC, EDI, ECX, EDX, EBX, and under `+18` and `+1c` EBP with a tagged entry value, at the inner `206e25c0` and the PC at the outer `206e25f0`. Inner programs that record state and EDI, stop first, stop later, are invalid first and invalid later, and that change the cell the variable lives in;
  - 0x23, 0x8a: a write watch cannot tell the two reads apart, so the lane stops at `e41ab` and `e41d3` (ours: a hook between the two reads), adds 100 to the cell, and compares the PC at the inner `206e25c0` and at the outer `206e25f0`;
  - 0x8c: a callback that logs all of EAX, EBX, ECX, EDX, ESI, EDI, and EBP under `+18` and `+1c`, changes them all and moves the PC cell; as the first opcode and as a later one; from inside each of the four calls;
  - objects: the program's one-shot word, `G+e04`, `G+320`, `G+31c`, the PC, at `206e25f0`. Range one below, equal, above, 0; radius 0 and out of view; from the queue and not; all six opcodes; `G+e04` 0 and 5 before each, the check opcodes included. A one-shot of 1, 7fff, 8000 and ffff: the entry's address is compared as a value at the store of the register, before anything is read through it, and the word itself at that stop and at the end;
  - 0x38: with bit 4 of `G+12a4` set and clear, the program's bytes and `[fd6c8]`;
  - services: all seven registers, whole, and the flags for `+40`, at each return, for every row of the exit table, with tagged entry registers. `+44`: divisor 0, overflow, shift counts 0, 1f, 20; and just before the divide, the divisor `G+320` and GLOBAL as typed values. `+5c`: counts 1, 0, 80. `+60`: 10, 11 and 12 with a change, and none. `+64`: every opcode 0 to 94, lengths of 0 and below;
  - imports: for each call whose exit is live, stubs that leave tagged ECX and EDX, and stubs that keep them, and the value at the service's or callback's return. For all calls: EAX, ECX and EDX at the entry, as today. The scene draw also runs once with the real CHAIN and two callbacks in list f (`e5aaf-e5abc`): the second one's EDX, and EDX after `+20`.
- **Comparison contract:** each new trap lists its live fields. Typed results are captured with a validity flag. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict. `import-ecx`, `point-table-flags`, `scale-mask-output` and `scale-drop-model-ebx` edit text that goes: each gets a form that breaks the same behaviour. For `scale-drop-model-ebx` that is a wrong typed divisor, seen just before the divide; EBX at the exit is the caller's and is another behaviour.
- **Residues:** poison of all seven registers after every converted routine changes nothing in the lane, the walk (N=2000 and 20000) and g2m's stock pass, except the nested runs' five (EDI, ECX, EDX, EBX, EBP), 0x8c's seven and the exit table's cells. As a control, poison of each of those is caught. Each script asserts its site count.
- **Leftovers:** after this slice the register globals appear only in: the interpreter, the entry values a handler reads (ESI; EDI, ECX, EDX, EBX and EBP for the nested runs and 0x8c; EDI for 0x49), the entry values a service or callback body reads, the publication of their exits and of a nested run's inputs, the adapters and fallbacks of trace section 7, and the `SERVICE` macros. A script lists every use by routine; the list is frozen and is g2ab2's work list.
- **ABI:** retail-ABI slots keep their addresses and stack effect. The ABI-off probe calls all six through the installed Linkage; swapped slots and an ignored argument are caught.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2aa's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Second review (`review2-ab.md`): 4 and 5 accepted. EBP at 0x8c corrected with g2ab2's finding 1. Third (`review3.md`): 3 accepted.

Codex, 2026-12-22 (`review-ab.md`): 3, 6, 7, 8, 9 and 10 accepted. The first draft's Ask First 1 is dropped: no inherited observation goes. The ground points went to g2w3, `+3c`'s results to g2w2.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2aa's
