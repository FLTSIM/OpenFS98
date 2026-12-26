---
title: 'Story 2.2: the MFC difftest, and the retail layouts FS98 depends on'
type: 'feature'
created: '2026-12-22'
status: 'done'
route: 'dispatch'
baseline_commit: '6a1351b'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/method.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** the slices from 2.3 on need ground truth: a harness that runs one ordinal in the CD's DLL and in ours and compares everything, and checked definitions of the MFC layouts FS98's code relies on.

**Approach:** load the CD's DLL twice in one process. One copy is retail. The other is `MFC42CD.DLL`, behind our `MFC42.DLL`. Run the same operation on both sides and compare. Two milestones, each verified and committed on its own:
- **M1, deterministic:** layouts and their checker; the harness with stubs in place of Win32; isolation, reach and breaks.
- **M2, real:** real windows on a private display, and real MFC throws through World's handler. It starts when M1 passes.

## Boundaries & Constraints

**Ours must be what runs:**
- For each replaced ordinal the harness checks two things: the address from `GetProcAddress` lies in our DLL, and our function's call count is above 0. Else the run fails.
- The count comes from a test build of our DLL (one macro at each entry). The same build is run once in `main-dialogs` per slice; ordinals the game never ran are listed in `docs/modules/mfc42.md`.
- Virtual functions, message handlers and callbacks are called at **our** address. Taken from an object's vtable they would be the CD's, and the test would compare retail with retail. What stays the CD's until 2.8 is listed in `inventory-2-8.md`.

**Isolation is tested, not assumed:**
- **Start:** both sides get the same fixture. Import slots are replaced before each copy's `DllMain`, so that every allocation is known by side.
- **After each operation** the harness compares the two sides' result, objects, buffers, call log, `.data`, module and thread state, and **every live allocation of each side**: size, contents, order, and frees.
- **The other side** must be exactly as before the operation: `.data`, state and allocations.
- **Reset:** each operation frees what it made. Live allocations then equal those before it, or the operation declares what stays.
- **Order:** every seed runs retail first and ours first. Both orders must give the same result.
- **Process-wide things** (window classes, atoms, hooks, message queue, thread slots, C runtime state) are stubs with their own state for each side in M1. In M2 each is named per side or restored, and the order is reversed as well.

**Pointers are compared by meaning:** an address in a copy's image by its offset; in an allocation by its number and the offset inside it, so aliases and inner pointers stay visible; a handle by its order of creation. A pointer into the wrong side is a difference. What counts as a pointer is decided in this order, never by its value alone, because the CD's base reads as text ("CTL_" is `5f4c5443`):
1. **Declared:** a field the layout header or the operation table calls a pointer, a handle, text or a number is compared as that.
2. **Relocated:** a dword of an image that has a `HIGHLOW` relocation in the file is a pointer, changed or not. The two copies load at different bases, so an untouched one differs in bytes and must have the same offset.
3. **Untouched:** any other dword of an image that is as it was before `DllMain` is compared as bytes.
4. **Anything else:** if it lies in an image or an allocation on either side, both sides must have the same meaning; else it is compared as bytes. Text that gets caught here is declared in the table, not masked.

**The retail boundary (ABI):**
- FS98 calls our exports as it calls the CD's: `this` in ecx, arguments on the stack, removed by the callee; `cdecl` for #823, #825, #2817, #2818. A hidden result pointer comes first on the stack and returns in eax: #924, #925, #4129, #4277, #4278, #5710, #4297, #4644. The map has all 240.
- Behind each export is a plain C function `fs98mfc_<ordinal>_<name>` with an explicit first `this` (AD-25). The export is a thin adapter, built only under `FS98_RETAIL_ABI` (AD-4).
- The harness checks esp, ebx, esi, edi, ebp and the direction flag after every call. Its `memmove` stub leaves 7 in ecx, as the CD's does.

**Layouts:** `src/platform/mfc/fs98mfc_layout.h` holds every size, field, slot and record of `layouts.md`, with `_Static_assert`s. An assert only repeats our own number, so a checker reads each number again from the retail files. Its input is `layout-witnesses.md`: 174 rows, each with a file, an address and its bytes. A row that does not match, or a number in the header without a row, is a failure.

**Faults and throws are outcomes.** A fault on one side only, or another fault, is a difference. For a throw, compare code, magic, all type records, the object and what was cleaned up. A crash of the harness is not a caught break.

**Never:**
- Decompile an ordinal in this story. The replacements used as breaks and controls live in a test-only DLL.
- Compare by masking a field to pass. Each normalisation has a control that shows a wrong value is still seen.
- Use Microsoft's MFC source or headers.

**Ask First:**
1. **Correct the epic's text for 2.2** (`epic-2-edit.md`): CException is 8, not 0xc; `CObArray` and `CUIntArray`, not `CPtrArray`; eight DLLs edit the module state, not two; CCheckListBox and several fields are missing. *Recommendation: yes. Codex confirmed them.*
2. **Who owns MFC's storage before 2.8?** *Recommendation: the CD copy, for all of it*, the nine data exports and MFC's own vtables included. Two owners would split the state. The price: internal and virtual calls stay the CD's in the game until 2.8.
3. **Private functions and storage of the CD copy.** A slice may need one that no ordinal of the 240 gives. *Recommendation: allow it, in one table:* offset from the loaded base, calling convention, what must exist first, the slice that removes it. The table checks the file's full sha256 at load. Each internal function has one owner slice (`inventory-2-8.md`). 2.8b deletes the table.
4. **Code a slice has not done, or FS98 may not reach.** *Recommendation: hand it to the CD copy until 2.8 and count it; an undeclared one fails the difftest.* In 2.8 it becomes a trap, but only where it is shown to be unreachable. This follows Codex; the first draft put traps in every slice.
5. **Two milestones in one story, or two stories?** *Recommendation: one story, two commits*, as Codex advises.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Code Map

- **Trace:** `/media/steve/Data/openfs98/p21/`: `trace.md` (2, 3), `layouts.md`, `mfc42-map.md`, `layout-witnesses.md`, `inventory-2-8.md`; scripts in `work/`. `work/witness.py` is a working checker with a self-test.
- `trial/try2.c` -- working examples: import slots replaced before `DllMain` (`LdrRegisterDllNotification`), allocations by side, the other side unchanged, both orders, World's record check on a real throw, a replaced ordinal with a count. Logs in `trial/logs/`.
- `tools/difftest/simsuidiff.c` -- the closest harness: logging stubs in import slots, objects compared, throws at each call.
- `src/world/world_exceptions.h`, `world_objects.c:61-83` -- World's record check and its handler. `tools/difftest/worldadvancedlifediff.c` runs retail's and ours, today with throws whose records it makes up itself (`MODE=typed`, `s_throw_info`). Its counts are in `docs/modules/world.md:3669-3685`.
- `tools/dialogmap.py` (`Fs98Pe`), `tools/gen_simsui_tables.py` -- PE reading for the checker.
- `src/platform/mfc/mfc42.def` -- from Story 2.1. The test-only DLL is this file with lines changed.

## Tasks & Acceptance

**Execution, M1:**
- [x] `src/platform/mfc/fs98mfc_layout.h`, `tools/check_mfc_layout.py` with self-test.
- [x] `tools/difftest/mfcdiff.c` -- loader, stubs, allocations, normaliser, comparison, both orders, one operation table.
- [x] Operations, all still forwarded: #540, #537, #860, #941, #800, #924 (strings; hidden result); #567, #818 (window object); #1168, #4083 (state, class test); #2864 (handle map).
- [x] `tools/mfc_breaks.py`, registered with `check_break_verdicts.py`; targets `mfcdiff-run`, `mfc-breaks`; `docs/tools.md`, `docs/modules/mfc42.md`.

**Execution, M2:**
- [x] `mfcdiff.c`, mode `real`: #2124, #6199, #3874, #2446, and one message through a window procedure, on a private display.
- [x] #470 failing, in `mfcdiff.c`, and as the source of the throw in a new `MODE=forwarded` of `worldadvancedlifediff.c`. The modes `normal`, `unwind` and `typed` stay as they are.

**Acceptance Criteria, M1:**
- Given only forwards, when `mfcdiff-run` runs at N=20000, then 0 differ, in both orders; every operation has its expected count of comparisons, none 0.
- Given a correct replacement of #860 in the test-only DLL, then its address is ours, its count is above 0, and 0 differ. Given a replacement that is never called, then the run fails.
- Given an operation on one side, then the other side's `.data`, state and allocations are unchanged. A control that writes into the other side is reported.
- Given the CD's two copies at different bases, then the relocated, untouched pointers at offsets `c86c0` and `c86c4` compare equal, and one of them moved by 4 is reported. Given the text "CTL_" at `cb758`, which has no relocation, then it compares equal as bytes, and one changed letter is reported.
- Given each row below, one at a time, then the harness exits 1 with a non-zero count of differences.

| Area | Broken on purpose |
|---|---|
| Result | wrong return; wrong hidden result |
| Object | wrong field |
| Heap | wrong reference count; a changed byte in an allocation; a missing free |
| State | changed `.data`; changed module state; changed thread state |
| Calls | extra Win32 call; wrong argument |
| Isolation | a write into the other side; a pointer to the other side |
| Pointers | same offset in the wrong copy; another allocation; an inner pointer off by 4; another handle |
| ABI | esi not kept; 4 bytes too many removed |
| Fault | a missing fault; another fault |

- Given the layout header, when one size, field, slot index, slot count or record is wrong, then the build or the checker fails. Each kind is tried once, as a self-test without wine.

**Acceptance Criteria, M2:**
- Given the real-window operations, then 0 differ in both orders. A break that skips one `SetWindowText`, and one that drops a message, are each caught by what can be seen of the window.
- Given #470 failing through our `MFC42.DLL`, then `world_exception_pointer` accepts it and returns the thrown object, and World's factory handler, retail's and ours, cleans up once and calls the exit service with the same object.
- Given the same throw with the class name right and the flag, the size or the displacement of its type record wrong, then the difference is reported. The same for another magic, and for a missing throw.
- Given World's harness with the new mode in it, then the old modes give their recorded counts, all with 0 differences: `normal` at N=20000 980,000; `unwind` and `typed` at N=2000 1,158,522 each, with 1,060,522 unwinds each. Its break suite still catches 24 of 24. `forwarded` has its own count, above 0, recorded beside them.
- Given both break suites have run, then the unbroken baselines are run again in full: `mfcdiff-run`, `mfcdiff-real-run` and the four World modes.
- Given the build, then no installed binary changes.

## Implementation Notes

- **M1, 2026-12-23.** The epic's text (Ask First 1) was already corrected in `docs/native-port/epics.md` and needed no change.
- The two copies need `setarch -R`, and ours must load first: only at `5f400000` does "CTL_" read as an address.
- The two sides' handles have different values, a multiple of 16 * 510510 apart, so that MFC's handle map puts both into the same place.
- The witness file moved to `docs/modules/mfc42-layout-witnesses.md`. Its 174 rows prove 122 asserts. The sizes of the throw record (0x10) and of a catchable type (0x1c) have no row and are not asserted.
- In the test-only DLL all eleven ordinals are ours, not #860 alone; each hands on to the CD's copy.
- Results: N=20000 gives 600,001 scenarios, 0 differ, before and after the breaks; 31 of 31 breaks caught.
- **After the Codex review of M1** (six findings, all fixed): the witness rows name the member or constant they prove; our DLL's own writable data must stay unchanged; `_adjust_fdiv` belongs to a side, and `memcpy`, `memmove`, `memset`, `memcmp`, `strlen`, `_mbsinc` and `_mbsrchr` are logged stubs; each call of a replaced ordinal must count itself; the expected comparisons stand apart from the loop; the order check covers faults, thread state, allocations and call names. For each hole there is a break or control that the first harness passed.
- A static of ours in a later slice must be declared as part of our side (`docs/modules/mfc42.md`).
- **M2.** MFC gets virtual window and hook handles; the stubs and the two callbacks translate them, so MFC's handle maps match on both
  sides. A side's hook is installed only while it runs. The run makes a desktop of its own: a wineserver left by a run without a display
  shows no windows. `#470` is in mode `real` (M1's table and count are unchanged). The message goes to our #6374 through a copy of the
  CD's `CWnd` vtable.
- **M2, after two Codex reviews** (five findings and one gap left by the fixes, all fixed): mode `real` compares each side's whole window title and #3874's output with
  the title given, each transition's title differing from the one before; our #6374 must get the window and the message during
  `SendMessageA`; a posted message is compared by destination and both parameters, and one to the other side's window, or to a window of neither side, is a difference;
  a hook that cannot be removed ends the run; the three booster rows are pinned in `check_break_verdicts.py` (`PINNED_TABLES`; `ADDED_ROWS`
  works only for runners whose rows that gate builds by running them, and this runner builds executables when run). Six new rows:
  `mfc-breaks` 46 of 46 caught.
- **M2, World's factory handler.** `worldadvancedlifediff.c`'s factory catches nothing: retail's `0x223f1620` has a `FuncInfo`
  (`22411b80`) with no try block, so that harness's `MODE=forwarded` shows only that `world_exception_pointer` takes each throw
  and that both sides' cleanup frames agree. The second M2 criterion is met in a second `MODE=forwarded`, of
  `worldboosterlifediff.c`: the booster factories `0x223f1780` and `0x223f1850` catch `CException*` and call the exit service,
  and the harness already runs them. The shared lines are in `tools/difftest/world_forwarded.h`.
  `tools/ofs world-booster-life N=2000 MODE=forwarded`: 386,064 comparisons, 364,064 throws, 0 differ; each side 93,082 exit
  calls with the thrown object and 79,992 cleanups, both as expected from the code. `world-booster-life-breaks`: the 13 old
  and 3 new (second cleanup, wrong exit object, missing exit call) caught.

## Spec Change Log

- 2026-12-22, before approval: rewritten after the Codex review. Reach, isolation, ABI and allocations are now requirements; two milestones; layouts moved to `layouts.md`; unfinished code goes to the CD copy instead of a trap. First version: `draft1/`.
- 2026-12-22, before approval, second Codex review: pointers decided by declaration and relocation before bytes; a witness file for the checker; World's recorded counts kept; full baselines after M2's breaks. Second version: `draft2/`.

## Review Triage Log

- 2026-12-22, Codex on the draft: findings 1, 2, 5, 8, 9, 10, 11 accepted; see `triage.md`.
- 2026-12-22, second review: 2, 8 and one new finding accepted; see `triage.md`.

## Verification

**Commands:**
- `python3 -B tools/check_mfc_layout.py`, `python3 -B tools/check_mfc_layout.py --self-test` -- expected: every number equal; every wrong one caught
- `N=20000 tools/ofs mfcdiff-run` -- expected: 0 differ; run again after the break suite
- `tools/ofs mfc-breaks` -- expected: every row caught, none crashed
- M2: `N=20000 tools/ofs mfcdiff-real-run` -- expected: 0 differ; run again after the break suites
- M2: `tools/ofs world-advanced-life N=20000`, then `N=2000` with `MODE=unwind`, `MODE=typed` and `MODE=forwarded`; `tools/ofs world-advanced-life-breaks`; the four runs again -- expected: 0 differ, the recorded counts, 24 of 24 caught
- `python3 -B tools/check_break_verdicts.py`, `git diff --check` -- expected: pass
