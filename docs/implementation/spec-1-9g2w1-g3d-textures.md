---
title: "Story 1.9, slice g2w1: G3D's textures pass typed values"
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
route: 'dispatch'
baseline_commit: ''   # main, once 1.9g2v is committed
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** G3D's texture code still uses the register-model globals (`eax`..`edi`, `SET_*`, `cf`): the three texture opcodes, the slot table, its ageing, three CHAIN callbacks and Linkage `+0x54` and `+0x58`. About 270 register lines.

**Approach:** Typed parameters, results and locals, and a written exit contract for the entries. Nothing loaded, drawn or stored changes.

## Boundaries & Constraints

**Scope, all in `src/g3d/g3d.c`** (addresses drop `206`; `[x]` is an image cell):

| Family | CD | Ours |
|---|---|---|
| Opcodes | `f0343`, `f0672`, `e6d23` | `op_texture`, `op_texture_again`, `op_texture_name` |
| Slots | `f0502`, `f05cb`, `f0712`, `f0820` | `texture_slot`, `texture_reload`, `texture_offsets`, `compare13`, `HG2D_UNLOAD` |
| Ageing | `f01dc`, `f01b0`, `f0322` | `age_textures` and the callbacks of lists 1, 9, 0x14 |
| Release | `f078a` (`+54`), `f079c`, `f07ef` (`+58`) | `release_textures`, `release_oldest`, `clear_unloaded` |
| Lifecycle | `efff0`, `f00fc` | `init_textures`, `deinit_textures` |

**Always:**
- **0x18 works in the program.** Lower-case the name at +a first, then save dwords +a and +e, then the "red "/"side" change, and restore +e, then +a, after `G+c90` and `G+cb6` are written.
- **The water test** counts: 13 bytes against `[ff8c6]`, and a remaining count of 0 is a match, so a difference in the last byte alone matches. The cached-slot test compares all 13.
- **Cached offset:** used when 6 <= offset < the size word, aligned or not. Word +2 becomes its top two bits or the offset.
- **Age:** the operand's top two bits; when they are 0, the low word of (`G+d4c` >> 8).
- **Slot choice:** a match; else the first free slot; else the highest age, last of equals; it fails when that age is below this texture's. A fresh slot is named, aged ffff and not loaded. A reused one is loaded at once.
- **Order at a reload:** `[ff8ba]`, `[ff8be]`, `[ff8c2]`, unload of the old handle if any, `[ff8a0]`, load, +14. On failure: flag bit 1, +14 = 0, and an unload of 0.
- **Ageing:** the lowest age below ffff, first of equals. `[ff8aa]` not 0 keeps loading. The step of c8 is a word; its carry sets ffff, and frees the slot when `[ff8ac]` is 0, with an unload even of 0. `G+cb8` is taken last.
- **GLOBAL is read again** after WINDOW `+20` in 0x18 and after the load in 0x19.
- **0x19** writes the PC cell on the direct call from the list 1 callback too, and **its three volatile registers are that callback's return** (`e4be0`, then only pops). The typed routine returns them; the direct call publishes them until g2aa converts the callback.
- **The address rule** (g2s, Ask First 1) holds here. Every handler that `code_targets` names keeps a `void f(void)` entry in `routine()` until g2ab2, thin where the typed routine takes parameters. Known direct callers call the typed routine. `g3d_unmapped_targets` is 0 after load.
- **Imports** use today's bridge: where the table needs a call's ECX or EDX, the globals are set before it and read after it, there only.
- **Exit contract.** EBX, ESI, EDI and EBP are the caller's on every path.

  | Entry, path | EAX | ECX | EDX |
  |---|---|---|---|
  | `+54`, count 0 | entry high half, AX 0 | entry | entry |
  | `+54`, nothing loaded | entry high half, AX 0 | 0 | entry high half, DX = count |
  | `+54`, ran out later | high half of the last unload's EAX, AX 0 | 0 | high half of its EDX, DX = passes left |
  | `+54`, count used up | the last unload's | the last unload's | high half of its EDX, DX 0 |
  | `+58`, no table | entry | entry | entry |
  | `+58` | entry | 0 | entry |
  | lists 1 and 9 | old `G+cb8`, zero-extended | 0 | 0, or the EDX of the last load that ended the search, or of the last unload in the ageing |
  | list 0x14, message 46 | as `+54` | as `+54` | as `+54` |
  | list 0x14, any other | entry | entry | entry |
  | 0x19 called by the list 1 callback | HOST `+2b8`'s + 1 | HOST's | HOST's |

- **A callback's EDX is live** (CHAIN-1): not poisoned.
- **Retail bug, kept, to register:** (a) a reused slot is loaded with the kind of the texture it held before (`f05b2`, read at `f0615`); the new kind is stored only at `f045e`. With Direct3D a texture can then blur with distance when it should not, or stay sharp, once all 128 slots are in use, if the load succeeds and no other flag of the texture fixes its distance.
- **Residues:** the interpreter restores all seven registers after an opcode, so only the entries in the table are seen from outside (static reading). The implementer audits it. A read that turns up gets a named mirror.

**Never:**
- Fix (a); reach the code at `f0252-f0297` by changing the failure flag.
- Change `op_surface` (g2w2), `scene_rebuild` (g2z), HG2D or WINDOW.
- Change a pin, witness or existing lane key to pass; edit helpers while a queue runs.

**Ask First:**
1. **Keep the unreachable branch `f0252-f0297` in our C?** *Recommendation: no. Delete it, with one comment naming the address.* A failed load sets the flag it tests (`f065d`), and HG2D's unload of handle 0 returns at once (`2078fd60`): nothing reaches it with retail's HG2D and a valid table.
2. **ABI-off adapters for all nine CHAIN callbacks in this slice, not only for its three?** *Recommendation: yes.* In ABI-off builds CHAIN calls `cb(a, b)` as C (1.9h2b2), and G3D's wrapper still executes `ret 8`. One macro of about six lines covers all nine. Lists 1 and 3 mix callbacks of three slices, so three alone would not make them safe. CHAIN's dispatch into G3D is then stack-safe from this slice, a whole native frame from g2x, which converts the last wrappers that pop arguments.
3. **ABI-off entries for `+54` and `+58` as `void (*)(void)`?** *Recommendation: yes.* ACONTAIN `20601f21`, the only outside caller found, reads no result.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Code Map

Line numbers are the g2o tree's; recheck them on the real base.

- **Source trace:** `/media/steve/Data/openfs98/p19g2w/trace-g2w.md`, sections A to E.
- `src/g3d/g3d.c`: 8735-9040, 14533-14645, 14851-14975; `scene_rebuild` calls `clear_unloaded_body`; `cb_206e4b99` calls `op_texture_name`. `include/fs98/g3d.h` for the slot types.
- **Shapes:** `struct texture_choice { uint32_t offset; int failed; }`; `struct service_exit { uint32_t eax, ecx, edx; }`, filled by each entry and published by its `SERVICE` body until g2ab2; `struct service_exit op_texture_name_at(fs98_addr name)`; the macro `CALLBACK(name)`: `SERVICE(name, 8)` with the retail ABI, the C adapter without.
- **Harness:** `op_textures`, `op_callback`, `op_frames` in `tools/difftest/g3ddiff.c`.
- **Rows:** seven inherited ones need a baseline and a candidate form: table-size-word, oldest-ties, unloaded-flag, texname-same, -cbe, -step, -cbc.
- **Queue:** derive it from 1.9g2v's final helpers.

## Tasks & Acceptance

**Execution:**
- [ ] Worktree from main after 1.9g2v; re-derive line numbers, pins, totals and the identity reference.
- [ ] Before any row: count executions of every branch of the ageing (but not `f0252-f0297`) and of `texture_slot` at N=20000.
- [ ] `src/g3d/g3d.c`, `include/fs98/g3d.h` -- the conversion; correct the "every other frame" comment on `[f91b5]` (it is the ninth call); then a paired N=200 checkpoint.
- [ ] `docs/retail-bugs.md` and `f05b2` -- register (a) as "kept" with the next free id at implementation.
- [ ] The lane -- traps and vectors; freeze the inventory with its negative controls.
- [ ] `tools/g3d_breaks.py`, `check_break_verdicts.py`, `break_selection_snapshot.json` -- two-tree forms for the seven rows, and new rows: tex-water-zf, tex-cached-context, tex-cached-align, tex-age-operand, tex-tie-first, tex-fail-signed, tex-fresh-loads, tex-kind-first, tex-reload-order, tex-restore-order, tex-window-g-kept, tex-name-g-kept, tex-name-exit, cb-abi-swap, tex-age-tie, tex-age-ffff, tex-free-zero-skip, tex-flash-count, tex-54-edx, tex-58-ecx, tex-cb-eax, tex-cb-edx.
- [ ] Queue and helpers; `docs/modules/g3d.md` (the exit table), `docs/tools.md`, `deferred-work.md`.

**Acceptance Criteria:**
- **Checkpoint and walk:** both trees, paired at N=200 and then N=20000 (observed x87, plain x87, mesh-C), give 0 differences, and both footers equal 1.9g2v's final counts.
- **Lane:** CD, baseline and candidate have 0 differences and every inherited key is byte-identical. Fields, stops and vectors:
  - the program: bytes +0..+15 of the opcode at `f039c`, after the change of name; at `f04f0`, after +e is restored and before +a; and at `f04f3`, after both. The substitution changes both dwords. Names "red ", "side", neither, upper case; `G+12a4` bit 0 on and off;
  - the way taken: BX, the carry, and which of `f03d7`, `f0420`, `f042b`, `f04d6` is reached. Water name equal, different at byte 1, different only at byte c; `G+11bc` 0 and 1; `G+dca` 0 and 1; offsets 0, 5, 6, size - 1, size and 3fff, and 7 (unaligned, with a matching name placed there); right name with a wrong context;
  - slot choice: EBX and the carry at `f05ca`, and `[ff8b8]`. A free slot first, in the middle and none; equal highest ages; highest age one below, on and above; operand bits 0 to 3; `G+d4c` = 01ffff00, whose >> 8 is wider than a word;
  - the slot: all 1c bytes at `f05a9`, after the name copy, and at `f046e`, after the kind and the age. The old slot's kind differs from the new one, and `[ff8a0]` at the load is the old one (bug a);
  - reload: the ordered calls to `+b0` and `+a8` with their arguments, with `[ff8ba]`, `[ff8be]`, `[ff8c2]` and `[ff8a0]` read at each call. Old handle 0 and not 0; answer 0 and not 0;
  - `G+c8c..cb6` and `G+3a8` at `f04fc`, before the surface. The WINDOW stub points `[f900c]` at a second GLOBAL block whose `+3a8` is 5: 6 is expected there, and both blocks are compared;
  - 0x5d: `G+c90..cb0` and the PC at `f06ae`;
  - ageing: the ordered calls, and the whole table, `[ff8aa]`, `[ff8c4]`, `[f91a0]` and `G+cb8` at `f0315`. Ages ff37, ff38 and ffff; four waiting slots with `[ff8aa]` 0 and 7; one load that fails among them; two equal lowest ages; `[ff8ac]` 0 and 1; `[f91a0]` 0 and 1; `G+cb8` 0 and 1; a freed slot with handle 0;
  - release: the ordered handles; count 0, 1 and 80; nothing loaded; fewer loaded than the count; equal ages;
  - 0x19: the ordered HOST and HG2D calls, `[fd8d0]`, `G+cbc`, `G+cbe` and the PC at `e6e0a`; same name, new name, HG2D's answer 0 and 1, with HG2D's stub changing `[f900c]` to a second block; as an opcode and from the callback;
  - entries: all seven registers, whole, at each return, for every row of the exit table, with tagged entry registers and tagged stubs.
- **CHAIN:** two callbacks on list 1 with the real CHAIN: the second one's EDX at its entry is what `f01dc` left, for each of the three sources in the table. The same after `e4b99` at its ninth call, with tagged EAX, ECX and EDX from HOST `+2b8`.
- **Comparison contract:** each new trap lists its live fields. Typed values are captured with a validity flag. Each new field has a wrong-value and an equal-but-invalid control on each side; all fail closed.
- **Rows:** with a frozen manifest of exact ids and both forms, every new row is caught (completed comparison, exit 1, nonzero count, its own witness); a totals gate counts each id once. Every inherited row keeps its verdict.
- **Residues:** poison of all seven registers and the modelled carry after every converted routine changes nothing in the lane, the walk (N=2000 and 20000) and g2m's stock pass, except at the entries of the exit table. As a control, poison of each of EAX, ECX and EDX there is caught. Each script asserts its site count.
- **Leftovers:** no register-model global, `cf` or `SET_*` remains in the scoped routines, except the publication of each entry's exit and the ESI an opcode or the callback hands in.
- **ABI:** retail-ABI entries keep their wrappers. The ABI-off probe calls both slots through the installed Linkage and all nine callbacks through native CHAIN, each list as `init` fills it, checks ESP after each dispatch, and compares state and import calls with the retail-ABI build's. Swapped slots and swapped arguments are caught.
- **Identity:** only G3D differs; retail MAIN, WINDOW and HG2D are masked-identical.
- **Serial and process:** the serial steps and counts of 1.9g2v's queue pass. Helpers are frozen before the smoke run; every run verifies the seals.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Codex, 2026-12-22 (`review-w.md`): 1 accepted (0x19's exit); 7 accepted (address rule); 9 accepted (stop `f04f0`); 10 accepted (second GLOBAL block, 0x18 and 0x19); bug (a) and the dead branch confirmed and qualified. Coordinator 5: all nine callback adapters here.

## Verification

**Commands:**
- `python3 -B tools/check_break_verdicts.py`, `check_break_selectors.py`, `check_raw_dumps.py`, `check_retail_bugs.py`, `git diff --check` -- expected: pass
- the full queue -- expected: PASS with a verified seal, timing reported against 1.9g2v's
