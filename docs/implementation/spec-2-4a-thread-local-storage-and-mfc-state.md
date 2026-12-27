---
title: 'Story 2.4a: Thread-local storage and MFC''s state'
type: 'feature'
created: '2026-12-26'
status: 'done'
route: ''
baseline_commit: 'd1e301e'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/method.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** every MFC ordinal finds its module, thread and lock through code that is still the CD's, and ours calls it through the private table.

**Approach:** write #1168 and the 87 internal functions of 2.4a in C, working on the CD copy's storage. 2.4b, 2.4c and 2.4d follow.

## Boundaries & Constraints

**Always:**
- **Ordinal:** #1168.
- **Internals:** the 87 that `inventory-2-4.md` gives 2.4a: the thread slot data, the 17 locks, process-local and thread-local objects, the module, thread and module-thread states with their constructors, factories and destructors, the collections they hold, `AfxThrowMemoryException` (#1265), the state switch (#1243, #599).
- **Callable: 54 of 87.** The other 33 (19 unwind funclets, 12 handler thunks, `5f41a43f`, `5f41a455`) are parts of their parents' bodies: no standalone operation, not in the table's reach requirement; their parents' vectors run the cleanup.
- **All 2.3a rules**, except "no throw of our own": #1265 throws the CD copy's object `+0xcbd38` with ThrowInfo `+0xafcf0`, through MSVCRT's `_CxxThrowException`.
- **One state, the CD copy's** (trace 3): every cell is read and written at its place in `MFC42CD.DLL`, as STORAGE rows of the private table (owner 2.8b). The same critical sections in the same order; lazy setup checked twice as retail does.
- **Addresses:** every code or table address our code stores or hands out is the CD copy's: vtables, class records, `#1201` at module-thread state +0x28, `#1579` in the module state (a STORAGE row, owner 2.8a). Factories passed to `#3030` and `#3028` are ours.
- **Allocators:** the same `LocalAlloc`, `GlobalAlloc`, `TlsAlloc` of KERNEL32; `#823` and `#825` as 2.3a has them.
- **`#3028`'s catch** releases lock 0x10 only for a C++ exception of a `CException` type, as `5f41a43f`. Other faults leave it held, as retail.
- **The catch in `#3028`** (`world_unwind.h` only cleans up; it cannot do this): under `FS98_RETAIL_ABI`, our own MSVC frame written in asm, as retail's: the handler jumps to MSVCRT's `__CxxFrameHandler` with our FuncInfo (magic `0x19930520`, one try, one handler, our type descriptor `.PAVCException@@`); the catch block unlocks and calls `_CxxThrowException(0, 0)` (trace 3a).
- **Private table:** first `#823` (`mfc_memory.c:25`) calls our #1169, and `#1194` (`mfc_cstring.c:66-96`) our #1196, #1569 and #1168; then the rows #1169, #1196 and #1569 go. No new function row.
- **New STORAGE rows** (RVAs in `MFC42CD.DLL`). Owner 2.8b: `cbd38`, `cbe98`, `cbe9c`, `cbea0`, `cbea8`, `cda40`, `cda48`, `cdbe0`, `cdbe8`, `cdc00`. Owner 2.8a: `986b8`, `986e4`, `98720`, `9874c`, `988ac`, `988b4`, `988bc`, `988c4`, `988cc`, `988d4`, `afcf0`, `5efea` (#1201), `21cf` (#1579); `980c4` is there.
- Our DLL gains no writable data and nothing in TLS. `#1194` and `#1199` call our #1168; one other import from `MFC42CD.DLL` stays for the load order (`mfc42.c`'s anchor).
- **Kept:** `#6184`'s write past the block when the thread already has data, the value is null and the slot is at or past its count, `MFC-3` in `retail-bugs.md`, marked `RETAIL BUG (kept)`.

**Ask First:**
1. **Approve the four slices and the owners in `inventory-2-4.md`.** The epic's 2.4a becomes 2.4a and 2.4b, its 2.4b becomes 2.4c and 2.4d. 72 handle-map and temporary-object functions move to 2.5a, 21 window-procedure functions to 2.5b, 4 import thunks to 2.8a; `epics.md`'s table and the Story column of `mfc42.md` follow. 2.5b grows to about 3,750 instructions and will need a split. *Recommendation: yes.* Else 2.4d holds about 2,500 instructions and tests handle maps before 2.5a has fixtures for them.
2. **The state stays the CD copy's until 2.8b, and every address handed out is the CD copy's.** The CD's code reaches the state by address (27 of its 48 direct callers of #1168 are still the CD's after 2.4). So our destructors and our hook procedure run only in the difftest until 2.8a. *Recommendation: yes.* There is no other way short of patching the CD's code.

**Never:**
- Keep a second state, slot table, lock or new-handler of our own.
- Write handle maps, `CWnd` code or the CD's `DllMain`, initialisers or thread detach.
- Use Microsoft's MFC source or headers.
- Change a comparator, a pin or a recorded count to make a run pass, other than the counts that grow with new operations.

**Decided (2026-12-26, user):** approved at Checkpoint 1: the four slices and the owners in `inventory-2-4.md`; the state and every address handed out stay the CD copy's until 2.8.

**Decided (2026-12-26, user):** the acceptance line on `#3028`'s rethrow is changed: the raw record is seen by a vectored handler in the harness, because the runtime gives an outer handler the caught record again (on retail too); the outer record is compared as well.

</frozen-after-approval>

## Code Map

- **Trace:** `/media/steve/Data/openfs98/p24/trace.md` (ordinals, state, mixing, harness, sizes).
- **Owners:** `inventory-2-4.md`, committed with 2.4a's spec.
- `src/platform/mfc/`: new `mfc_tls.c` (slot data, locks, `#3030`, `#3028`), `mfc_state.c` (the three states); `mfc_private.h`, `mfc42.def` (1 row), `fs98mfc_layout.h` (thread state 0x118, module state 0x1090, module-thread state 0x84, slot data, thread data) with witnesses.
- `src/platform/mfc/mfc_memory.c`, `mfc_cstring.c`, `mfc_exception.c` (#1199 calls #1168 at `:90`) -- call ours.
- Build inputs: `cmake/steps/all.cmake:406` (`mfc_src`), `tools/check_mfc42.py` (`SOURCES`, `ALLOWED`, `DONE`); `tools/mfc_breaks.py` compiles every `*.c`.
- `mfc42fwd.c`; `tools/difftest/mfcdiff.c` (trace 5) and new `mfcdiff_24a.inc`; `tools/mfc_breaks.py`.

## Tasks & Acceptance

**Execution:**
- [ ] **First: `#3028`'s frame alone** (trace 3a), with its harness changes: the three catch vectors below pass before any other body is written. If it does not work, stop and report.
- [ ] sources, `.def`, private table, layout rows, the internals' table.
- [ ] `all.cmake`: `mfc_tls.c`, `mfc_state.c` in `mfc_src`. `check_mfc42.py`: both in `SOURCES`, the new KERNEL32, USER32 and MSVCRT names in `ALLOWED`. `#1199` calls ours.
- [ ] `mfcdiff.c`: the new stubs, empty cells, a second thread, failing `LocalAlloc`, `GlobalAlloc`, `LocalReAlloc`; `mfcdiff_24a.inc`: #1168 and every internal.
- [ ] `tools/mfc_breaks.py` rows; `docs/modules/mfc42.md`, `docs/tools.md`, `docs/retail-bugs.md`, `deferred-work.md` (2.3a's entry on the private rows).

**Acceptance Criteria:**
- Given our DLL, when `mfcdiff-run` runs at N=20000, then 0 differ in both orders, #1168 is ours and called, each callable internal's table row was called, and each operation has its expected comparisons. (`mfcdiff.c`)
- Given `+0xcbea0` **and** the dependent slot `+0xcbe98` cleared (the slot alone left set faults at `5f401010`), then retail constructs the slot data in place at `+0xcbea8` (`TlsAlloc` called and its index stored, the section initialised; all asserted) and ours matches. (`mfcdiff_24a.inc`; `5f401045`-`5f40105b`)
- Given `+0xcbea0` set and `+0xcbe98` cleared, or `+0xcbe9c` cleared with thread state +4 null, or the module state's +0x108c cleared, then retail allocates a slot or object (asserted) and ours matches it, its vtable and its addresses. (`mfcdiff_24a.inc`; `5f40103c`, `5f4010db`, `5f401067`)
- Given `#3030` on a second thread of the harness, then both sides make that thread's data and value, and `#2854` frees the same blocks on both threads. The CD copy's `#2428` cleans up afterwards; ours is 2.4b's. (`mfcdiff_24a.inc`; `5f414170`)
- Given slots allocated, freed and allocated again, and more than 32 of them, then retail reuses the freed slot; a table with no records takes `GlobalAlloc` and one with records `GlobalReAlloc` (each asserted), and ours matches. (`mfcdiff_24a.inc`; `5f40a76e`, `5f40a7b5`, `5f41c5ba`)
- Given a thread value set past the thread's count, then retail calls `LocalAlloc` with no values array and `LocalReAlloc` with one (each asserted) and zeroes the new part; ours matches. (`mfcdiff_24a.inc`; `5f409630`, `5f409690`)
- Given `LocalAlloc` failing in `#824`, `LocalReAlloc` failing in `#6184` on an existing values array, and `GlobalAlloc` failing in `#1599` on a fresh slot table, then retail calls the failing import and throws `+0xcbd38`, leaving the section held or not as its code does (all asserted), and ours matches in the throw, the locks and the live blocks. (`mfcdiff_24a.inc`; `5f41c388`, `5f41c399`, `5f41c5db`)
- Given `+0xcbe9c` cleared and a factory under `#3028` that throws the pointer `+0xcbd38` with ThrowInfo `+0xafcf0`, then retail leaves lock 0x10 free, and a vectored handler in the harness sees exactly one raw rethrow record `{0x19930520, 0, 0}` on retail (both asserted), and ours is the same; the three raw parameters are recorded before any decoding and compared directly. The record that reaches the outer handler is also compared directly. (`mfcdiff_24a.inc`, `mfcdiff.c` `call_fault`; `5f41a43f`-`5f41a44a`)
- Given the same with a C++ throw whose types do not name `CException*`, and with an access violation, then the exception arrives unchanged and lock 0x10 is held; for the C++ throw retail's record fails World's check (asserted) and record and payload are compared directly. Other MFC throws keep the strict `compare_throw`. (`mfcdiff_24a.inc`, `mfcdiff.c:1596`)
- Given an object made by ours and destroyed by the CD copy, and the reverse, for the thread state with hooks set and the module-thread state with handle maps and list entries, then 0 differ. (`mfcdiff_24a.inc`; `5f413957`, `5f413a00`, `5f41f4a7`)
- Given `+0xcda40` and the lock flags cleared (else `5f40a6cf` skips the version call), and the version stub as NT 4 and as below 4 with the top bit set, then `#1118` and `#1196`, each entered with the flags cleared again (else the first call hides the second's), take both branches, asserted by the version call, the flag at `+0xcdbe0` and the section entered or not. (`mfcdiff_24a.inc`; `5f40a6e2`)
- Given `#3030` on a thread that already has data with a count below the slot, and a factory returning 0, then retail writes 0 at `values[slot]`: a nonzero canary there, beyond the live array, is cleared (asserted), and ours matches. (`mfcdiff_24a.inc`; `5f401067`-`5f401076`, `5f409689`)
- Given one break at a time (wrong offset in a state; our own slot or lock; a missing lock or release; wrong allocation size or flag; our address stored instead of the CD copy's; a lost cleanup in `#3028`; wrong grow step), then `N differ` above 0 and no crash. (`mfc_breaks.py`)
- Given `FS98_RETAIL_ABI` off, then the image links with 240 forwards and the new bodies compile with `-Werror`.
- Given `main-dialogs` and `flights-play` with the count build, then they pass and the reach file has 1168. (`tools/main_dialogs.sh`, `tools/flights_play.sh`)

## Spec Change Log

- 2026-12-26: the acceptance line on `#3028`'s rethrow, approved by the user (see the Decided lines).

## Results (2026-12-27)

- `mfcdiff-run` N=20000: 9,360,001 scenarios, 0 differ. `mfcdiff-real-run`: 280,001, 0 differ. `mfc-breaks`: 124 of 124 caught. `mfc42fwd-run`: 41 ours, 199 forwarded, 0 failures.
- World's booster harness: all modes 0 differ with 2.3b's counts; breaks 3 of 3.
- `main-dialogs` and `flights-play` pass with the normal and the count build, and the game runs #1168. Two earlier normal `flights-play` runs failed for reasons of the test: another job stopped the X server of a retail game, and on a busy machine the exit dialog's button was still there after the driver's fixed 3 s wait (`tools/drive/fsdialogs.c`, `click`).
- 28 layout witness rows added (189 to 217). New retail bug MFC-3 (`#6184`), kept.
- Codex review: nothing in the module code; three tests that could pass without the thing they test (`#3028`'s raw record, `#1244`, the lock vectors) and one doc line fixed, others like them strengthened, and the comparisons and breaks run again. Second review: no findings.

## Verification

**Commands:**
- `python3 -B tools/check_mfc_layout.py`, `--self-test`, `python3 -B tools/check_mfc42.py`, `--self-test`, `python3 -B tools/check_mfc42_install.py` -- expected: pass
- `tools/ofs mfc42fwd-run` -- expected: 199 addresses the CD copy's, 41 ours, 0 failures
- `N=20000 tools/ofs mfcdiff-run`, `N=20000 tools/ofs mfcdiff-real-run` -- expected: 0 differ; again after the break suite
- `tools/ofs mfc-breaks` -- expected: every row caught, none crashed
- `tools/ofs world-booster-life N=2000 MODE=new`, then the other modes and `tools/ofs world-booster-life-breaks` -- expected: 2.3a's counts, 0 differ; all caught
- `tools/ofs main-dialogs`, `tools/ofs flights-play`, each with the normal and the count build -- expected: PASS (private prefix)
- `python3 -B tools/check_break_verdicts.py`, `git diff --check` -- expected: pass
