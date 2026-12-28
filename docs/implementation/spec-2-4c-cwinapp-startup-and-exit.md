---
title: 'Story 2.4c: CWinApp, start-up and exit'
type: 'feature'
created: '2026-12-26'
status: 'done'
route: ''
baseline_commit: '320cb69'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/method.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** the application object, AfxWinMain and AfxWinInit, which start and end the game, still run in the CD's DLL.

**Approach:** write the 14 ordinals of 2.4c and their internals in C. Starts when 2.4b is done, and follows 2.4a's rules.

## Boundaries & Constraints

**Always:**
- **Ordinals:** #561 #815 #1089 #1576 #2396 #2554 #2725 #3346 #3738 #3922 #4486 #5199 #5731 #6375.
- **Internals:** the 42 that `inventory-2-4.md` gives 2.4c, `AfxWinInit` (#1575), `AfxWinTerm` (#1577), the hook installer (#1184) and the hook procedure `5f402eb2` among them.
- **Callable: 28 of 42.** The other 14 (7 unwind funclets, 7 handler thunks) are parts of their parents' bodies: no standalone operation, not in the table's reach requirement; their parents' vectors run the cleanup.
- **All 2.4a rules.** `#1184` hands Windows the CD copy's hook procedure; ours is compared as a function through the internals' table. #2864 is imported. No private function row.
- The vtables written are the CD copy's (`+0x9fac4`, `+0x9f964`); the application keeps the layout FS98's vtable and `#1194` rely on.
- The same Win32 and MSVCRT calls in retail's order, imported; strings duplicated with `_strdup` and freed with `free` of the same MSVCRT.
- The registry and profile calls of #6402 go through the CD copy's loader cells (`+0xc9070` to `+0xc9090`), as retail's.
- **The hook procedure** finds its thread with `#1175`: module-thread state +4, else the application.
- **New STORAGE rows** (RVAs). Owner 2.8b: `c9070`, `c9080`, `c9084`, `c9090`, `c9438`, `cda0c`, `cdc70`, `cdc74`, `cdc78` and `cdc7c` (hook state). Owner 2.8a: `98e7c`, `9f964`, `9f9ec`, `9fa98`, `9fac4`, `2eb2` (the hook procedure).

**Ask First:** nothing of its own; the hook's address is 2.4a's Ask First 2.

**Never:**
- Write the message pump (2.4d), the DLL loader stubs or handle maps (2.5).
- Change the host runtime.
- Add a test for the missing '.' in `#5923` or any other check retail does not make.

**Decided (2026-12-26, user):** approved at Checkpoint 1, with 2.4a's decisions.

</frozen-after-approval>

## Code Map

- **Trace:** `/media/steve/Data/openfs98/p24/trace.md` (ordinals, state, mixing, harness, sizes).
- **Owners:** `inventory-2-4.md`, committed with 2.4a's spec.
- `src/platform/mfc/`: new `mfc_app.c`; `mfc42.def` (14 rows); layout header: `CWinApp` and `CWinThread` fields.
- `src/host/runtime/host_rt_startup.c:49-119`, `host_rt_main.c:25-37` -- how FS98 builds, starts and ends its application.
- `tools/difftest/mfcdiff_24c.inc`, `mfcdiff.c`, `tools/mfc_breaks.py`. Today `stub_set_hook` takes one `WH_CBT` hook and `hook_thunk` reads every code as CBT's (`:619-679`): the message filter needs its own thunk, handle and state.
- Build inputs: `cmake/steps/all.cmake:406,411`, `tools/check_mfc42.py` (`SOURCES`, `ALLOWED`, `DONE`, anchor `.def`), `tools/mfc_breaks.py:195`.

## Tasks & Acceptance

**Execution:**
- [x] **First: the delivery check alone.** With the CD's hook only, in mode `real`: `#1184` installs, `CallMsgFilterA` runs, slot +0x78 logs. If wine delivers nothing, stop and report before writing bodies.
- [x] sources, `.def`, private-table rows, witnesses.
- [x] `all.cmake`: `mfc_app.c` in `mfc_src`, `@2864` in the anchor `.def`; the same in `check_mfc42.py` and `mfc_breaks.py`.
- [x] `mfcdiff_24c.inc`: an operation per ordinal and internal, on an EXE-like module state (is-DLL 0) and a derived application whose slots log; mode `real`: the hook.
- [x] `mfc_breaks.py` rows, at least one per ordinal; `docs/modules/mfc42.md`, `docs/tools.md`.

**Acceptance Criteria:**
- Given our DLL, when `mfcdiff-run` runs at N=20000, then 0 differ and the 76 ordinals done are ours and called. (`mfcdiff.c`)
- Given #561 with a null name and a name, then the object, the two state fields and the allocations equal retail's. (`mfcdiff_24c.inc`; `5f40b32e`)
- Given #815 with each optional member present and absent, is-DLL 0 and 1, and the two statics set, then the virtual deletes, `GlobalFree`, atom deletes and `free`s equal retail's in order, and each vector asserts retail made the call it is for. (`mfcdiff_24c.inc`; `5f413cda`, `5f413cf3`, `5f413d40`, `5f41f53a`)
- Given #1576 with `InitApplication` and `InitInstance` failing and succeeding, with and without a main window, then the slots called, the clean-up and the result equal retail's. (`mfcdiff_24c.inc`; `5f40b87d`, `5f41c686`)
- Given `AfxWinInit` with is-DLL 0, then retail installs the hook (asserted) and `AfxWinTerm` removes it; with 1 neither happens. (`mfcdiff_24c.inc`; `5f40b8b3`, `5f413c8a`)
- Given module paths, preset and empty names, and a title resource present and missing, then the five strings equal retail's. (`mfcdiff_24c.inc`; `5f40b507`)
- Given registered class names separated by newlines, then `AfxWinTerm` unregisters each. (`mfcdiff_24c.inc`; `5f413c40`)
- Given #2554 sequences with +1, 0 and -1, one starting at count 0, then `SetCursor` calls and fields equal retail's. (`mfcdiff_24c.inc`; `5f40613a`)
- Given #2725 with is-DLL 0, shell command (`+0xb0`, +0x10) not 5, module state +4 the application and preview pages at +0xb8 set, and the harness's logging functions in each side's cells `+0xc9070` to `+0xc9090` (import stubs do not reach them): with `+0x80` set and the callbacks returning usable keys, retail calls `c9090` with the DWORD and then closes through `c9084`; with `+0x80` clear and `+0x94` set it calls `WritePrivateProfileStringA`; with command 5 it writes no profile. All asserted on retail. (`mfcdiff_24c.inc`; `5f413bdb`, `5f41f4c6`, `5f413c18`, `5f418c35`-`5f418c57`, `5f4211b2`)
- Given the hook procedure called directly, ours and the CD's, with module-thread state +4 and module state +4 both the logging fixture, then code, message and result are equal, with is-DLL 0 and a code of 0 or more. The two pointers hold **different** logging objects, so the thread's must win; with the thread's cleared, the application's (both asserted). This comparison is the only one that runs our procedure. (`mfcdiff_24c.inc`; `5f402ece`, `5f401114`-`5f401129`)
- Given mode `real`, with both pointers set as above and a CBT hook installed at the same time, when `#1184` installs and `CallMsgFilterA` is called, then both sides hand Windows `+0x2eb2` of the CD copy, and slot +0x78 logs exactly the code and message sent (asserted on retail). (`mfcdiff.c`)
- Given one break at a time (wrong field or default; missing free or delete; wrong slot; hook installed for a DLL; wrong string; wrong exit code), then `N differ` above 0 and no crash. (`mfc_breaks.py`)
- Given `FS98_RETAIL_ABI` off, then the image links with 240 forwards and the new bodies compile with `-Werror`.
- Given `main-dialogs` and `flights-play` with the count build, then the game starts and passes, the reach file has 561, 1576 and 3922, and `mfc42.md` lists which of the 14 never ran. (`tools/main_dialogs.sh`, `tools/flights_play.sh`)

## Spec Change Log

## Results (2026-12-28)

- `mfcdiff-run` N=20000: 16,200,001 scenarios, 0 differ. `mfcdiff-real-run`: 320,001, 0 differ. `mfc-breaks`: 230 of 230 caught. `mfc42fwd-run`: 76 ours, 164 forwarded, 0 failures. Repeated on a856505; there the first break run stopped when `mfcdiff.exe` hung past its 900 s limit, and a full rerun caught all 230.
- `main-dialogs` and `flights-play` pass with the normal and the count build. Of the 14 ordinals the game runs #561, #815, #1576, #2725, #3346 and #3922; `mfcdiff` alone covers the other 8 (`docs/modules/mfc42.md`).
- World's booster harness: 0 differ, its breaks caught. 255 layout witnesses.
- First review (Codex): a second C++ throw during the clean-up of #561, #565, #815 and #817 now ends the program through `terminate`, as on the CD. The test shows it on the CD's side with the CD's own MSVCRT frame handler, because wine's lets the second throw pass. Six witnesses strengthened and seven breaks added; one half of a finding on #1174 was wrong (`5f40c843` is a second read, as ours). Second review (Sonnet 5.6): no findings.

## Verification

**Commands:**
- `python3 -B tools/check_mfc_layout.py`, `--self-test`, `python3 -B tools/check_mfc42.py`, `--self-test`, `python3 -B tools/check_mfc42_install.py` -- expected: pass
- `tools/ofs mfc42fwd-run` -- expected: 164 addresses the CD copy's, 76 ours, 0 failures
- `N=20000 tools/ofs mfcdiff-run`, `N=20000 tools/ofs mfcdiff-real-run` -- expected: 0 differ; again after the break suite
- `tools/ofs mfc-breaks` -- expected: every row caught, none crashed
- `tools/ofs world-booster-life N=2000 MODE=new`, then the other modes and `tools/ofs world-booster-life-breaks` -- expected: 2.3a's counts, 0 differ; all caught
- `tools/ofs main-dialogs`, `tools/ofs flights-play`, each with the normal and the count build -- expected: PASS (private prefix)
- `python3 -B tools/check_break_verdicts.py`, `git diff --check` -- expected: pass
