---
title: 'Story 2.4b: Extension DLLs, CCmdTarget and AfxMessageBox'
type: 'feature'
created: '2026-12-26'
status: 'done'
route: ''
baseline_commit: '69c4096'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/method.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** FS98's nine DLLs register with MFC, and its command targets dispatch, through the CD's code.

**Approach:** write the 21 ordinals of 2.4b and their internals in C. Starts when 2.4a is done, and follows its rules.

## Boundaries & Constraints

**Always:**
- **Ordinals:** #266 #342 #1182 #1200 #1253 #2976 #2982 #2985 #3079 #3081 #3136 #3147 #3259 #3262 #3825 #3830 #3831 #4080 #4424 #4465 #4622.
- **Internals:** the 41 that `inventory-2-4.md` gives 2.4b.
- **Callable: 31 of 41.** The other 10 (5 unwind funclets, 5 handler thunks) are parts of their parents' bodies: no standalone operation, not in the table's reach requirement; their parents' vectors run the cleanup.
- **All 2.4a rules.** #567 is imported from `MFC42CD.DLL`. No private function row.
- **29 slot bodies** (14 ordinals, 15 internals; trace 1a): 13 return an address of the CD copy's (maps, class records, a vtable slot's record), 13 return 0, two return 1, `#3830` returns `0x80029c4a`.
- **New STORAGE rows** (RVAs). Owner 2.8b: `cbee8`. Owner 2.8a: `9db30`, `9db50`, `9db80`, `9dbb8`, `9dbe0`, `9dbf0`, `9dc10`, `9dc3c`, `a82f8`, `a833c`; `98000` and `980c4` are there.
- **`#2427` and `#2428`** (delete thread values) are this slice's, with the comparisons 2.4a left to the CD's.
- **Virtual and member calls stay calls:** #1200 the application's slot +0x94; #4424 the object's slot +0x30, the base-map getters and the handler by its signature (`5f4037f3`), `this` in ecx; #4622 slots +0x28 and +0x4.
- #5651 calls our #1200.

**Ask First:** nothing of its own; the owners and the state are 2.4a's Ask First.

**Never:**
- Write `CDialog::OnCmdMsg`, message-map search for windows, or the CD copy's maps and vtables.
- Change SIMSUI or an English DLL.
- Add a check retail does not make.

**Decided (2026-12-26, user):** approved at Checkpoint 1, with 2.4a's decisions.

</frozen-after-approval>

## Code Map

- **Trace:** `/media/steve/Data/openfs98/p24/trace.md` (ordinals, state, mixing, harness, sizes).
- **Owners:** `inventory-2-4.md`, committed with 2.4a's spec.
- `src/platform/mfc/`: new `mfc_extension.c`, `mfc_cmdtarget.c`; `mfc42.def` (21 rows); layout header: `AFX_EXTENSION_MODULE` 0x14, `CDynLinkLibrary` 0x40, `CCmdTarget` 0x20, message-map entry 0x18.
- `src/simsui/simsui_fonts.c:183-228` -- what a DLL does at load and unload. `src/alerts/alerts_runtime.c:255-291` -- the same in an English DLL.
- `tools/difftest/mfcdiff_24b.inc`, `mfcdiff.c`, `tools/mfc_breaks.py`.
- Build inputs: `cmake/steps/all.cmake:406,411`, `tools/check_mfc42.py` (`SOURCES`, `ALLOWED`, `DONE`, anchor `.def` at `:248`), `tools/mfc_breaks.py:195` (its `cd.def`).

## Tasks & Acceptance

**Execution:**
- [x] sources, `.def`, private-table rows, witnesses.
- [x] `all.cmake`: `mfc_extension.c`, `mfc_cmdtarget.c` in `mfc_src`, `@567` in the anchor `.def`; the same in `check_mfc42.py` (`SOURCES`, `ALLOWED`, `.def`) and `mfc_breaks.py`'s `.def`. `#5651` calls our `#1200`.
- [x] `mfcdiff_24b.inc`: an operation per ordinal and internal, derived command targets whose slots log, message maps with every signature.
- [x] `mfc_breaks.py` rows, at least one per ordinal; `docs/modules/mfc42.md`, `docs/tools.md`.

**Acceptance Criteria:**
- Given our DLL, when `mfcdiff-run` runs at N=20000, then 0 differ and the 62 ordinals done are ours and called. (`mfcdiff.c`)
- Given a new extension block, then the block and the module state's four cells equal retail's; given one already set up, with a thread-value slot seeded as used and unowned and another already owned, then retail (through `#1183`, an internal call no import log sees) enters and leaves the slot data's section, gives the first the new module and leaves the second (all asserted); ours matches. (`mfcdiff_24b.inc`; `5f41c63a`, `5f4741d2`-`5f4741f6`)
- Given thread values of two modules on two harness threads, then `#2428` for one thread and for all frees what retail frees; when another thread's empty block goes, `#2427` still calls `TlsSetValue(index, 0)`, which clears the **calling** thread's value (asserted on retail; TLS is per thread in the harness). (`mfcdiff_24b.inc`; `5f4138d5`-`5f4138d9`)
- Given libraries of two modules in the chain, then `#1253` with the flag 0 deletes only its module's and with 1 deletes all (the deleted count asserted on retail), frees that module's thread values and clears the cache; a block not set up does nothing. (`mfcdiff_24b.inc`; `5f41f5a9`, `5f413eda`)
- Given a library built by ours and removed by the CD copy, and the reverse, and a string that only that library holds, then `LoadString` (#4160) gives retail's result before and after. (`mfcdiff_24b.inc`; `5f401834`)
- Given command maps with every signature `#4037f3` handles, an unknown one, a base-map chain, a miss, a notification code split from `WM_COMMAND`, a handler-info block, and codes -2 and -3, then the logged calls, their arguments and the result equal retail's. Each vector asserts on retail: the handler it ran; or, for a miss and an unknown signature, no handler and 0; for a handler-info block, no handler, the target and member written and 1; for -3, no handler and the interface offset at `extra+4`; for -2, the slot +4 call on an object seeded at module state +0x1054. (`mfcdiff_24b.inc`; `5f4037ea`, `5f403822`-`5f40382d`, `5f41af75`, `5f41af56`-`5f41af60`, `5f41aed0`-`5f41aee9`)
- Given `#4622` with type info and references 1 and 2, then releases and the delete equal retail's. (`mfcdiff_24b.inc`; `5f46189c`, `5f47419c`)
- Given each of the 29 slot bodies, then result, `eax` and popped bytes are retail's: an address as an image offset (class record, map), a constant as its value. (`mfcdiff_24b.inc`)
- Given one break at a time (wrong field or list offset; missing lock; wrong match in the map; wrong signature case; wrong virtual slot; wrong returned map or constant; a library not unlinked), then `N differ` above 0 and no crash. (`mfc_breaks.py`)
- Given `FS98_RETAIL_ABI` off, then the image links with 240 forwards and the new bodies compile with `-Werror`.
- Given `main-dialogs` and `flights-play` with the count build, then they pass, the Options and Flights dialogs open, the reach file has 266, 342 and 1182, and `mfc42.md` lists which of the 21 the game never ran. (`tools/main_dialogs.sh`, `tools/flights_play.sh`)

## Spec Change Log

## Results (2026-12-27)

- `mfcdiff-run` N=20000: 13,600,001 scenarios, 0 differ. `mfcdiff-real-run`: 280,001, 0 differ. `mfc-breaks`: 176 of 176 caught. `mfc42fwd-run`: 62 ours, 178 forwarded, 0 failures.
- World's booster harness: all modes 0 differ with 2.4a's counts; breaks 13 of 13 and 3 of 3.
- `main-dialogs` and `flights-play` pass with the normal and the count build. Of the 21 ordinals the game runs #266, #342, #1182 and #1253; `mfcdiff` alone covers the other 17 (`docs/modules/mfc42.md`).
- 224 layout witnesses. New retail bug MFC-4 (`#2427`), kept.
- Codex review: a second C++ throw while an array is cleaned up now ends the program through MSVCRT's `terminate`, as on the CD (tested with a stub in its place), and signatures 0x26 to 0x29 read their two words in the CD's order. A finding on `#1253` was wrong: `5f41f5b1` skips the module comparison when `all` is set. Second review: one double-listed function in `inventory-2-4.md`, removed.

## Verification

**Commands:**
- `python3 -B tools/check_mfc_layout.py`, `--self-test`, `python3 -B tools/check_mfc42.py`, `--self-test`, `python3 -B tools/check_mfc42_install.py` -- expected: pass
- `tools/ofs mfc42fwd-run` -- expected: 178 addresses the CD copy's, 62 ours, 0 failures
- `N=20000 tools/ofs mfcdiff-run`, `N=20000 tools/ofs mfcdiff-real-run` -- expected: 0 differ; again after the break suite
- `tools/ofs mfc-breaks` -- expected: every row caught, none crashed
- `tools/ofs world-booster-life N=2000 MODE=new`, then the other modes and `tools/ofs world-booster-life-breaks` -- expected: 2.3a's counts, 0 differ; all caught
- `tools/ofs main-dialogs`, `tools/ofs flights-play`, each with the normal and the count build -- expected: PASS (private prefix)
- `python3 -B tools/check_break_verdicts.py`, `git diff --check` -- expected: pass
