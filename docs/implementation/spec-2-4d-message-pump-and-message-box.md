---
title: 'Story 2.4d: The message pump and the message box'
type: 'feature'
created: '2026-12-26'
status: 'ready-for-dev'
route: ''
baseline_commit: ''   # the commit of the story before this one
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/method.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** the pump of every modal dialog, the message filter and the application's message box still run in the CD's DLL.

**Approach:** write the 7 ordinals of 2.4d and their internals in C. Starts when 2.4c is done, and follows 2.4a's rules. It closes Story 2.4.

## Boundaries & Constraints

**Always:**
- **Ordinals:** #2512 #4079 #4698 #5289 #5300 #5302 #5307.
- **Internals:** the 26 that `inventory-2-4.md` gives 2.4d, all callable.
- **All 2.4a rules.** #2864, #4123 and #6215 are imported. Private function rows: `#2867` and `#2421` to `#2425` (2.5a), `#1109` (2.5b), `#1229` (2.6a).
- **Virtual calls stay virtual,** on the thread, the application, the windows and the exception.
- **New STORAGE rows** (RVAs). Owner 2.8b: `cda24` (the Windows version the filter tests). Owner 2.8a: `98038`, `9d6d8` (the two exception class records `#5302` tests).
- Windows calls are imported and made in retail's order. No state of ours is held across a call that can enter a window procedure.

**Ask First:**
1. **Private rows into 2.5 and 2.6.** The pump needs handle-map lookups and `AfxCallWndProc`, which 2.5 writes. *Recommendation: call the CD copy's through the eight rows above.* Else 2.4d waits for 2.5b.

**Never:**
- Write the modal loop `#5718`, handle maps or window dispatch.
- Change the host runtime's own loop.
- Open a window or a message box on a display in mode M1.

**Decided (2026-12-26, user):** approved at Checkpoint 1, with 2.4a's decisions; the eight private function rows into 2.5 and 2.6 are allowed.

</frozen-after-approval>

## Code Map

- **Trace:** `/media/steve/Data/openfs98/p24/trace.md` (ordinals, state, mixing, harness, sizes).
- **Owners:** `inventory-2-4.md`, committed with 2.4a's spec.
- `src/platform/mfc/`: new `mfc_pump.c`; `mfc42.def` (7 rows).
- `tools/difftest/mfcdiff_24d.inc`, `mfcdiff.c` (message, window-tree and message-box stubs; `CWnd` fixtures as #2864's), `tools/mfc_breaks.py`.
- Build inputs: `cmake/steps/all.cmake:406,411`, `tools/check_mfc42.py` (`SOURCES`, `ALLOWED`, `DONE`, anchor `.def`), `tools/mfc_breaks.py:195`.

## Tasks & Acceptance

**Execution:**
- [ ] sources, `.def`, private-table rows, witnesses.
- [ ] `all.cmake`: `mfc_pump.c` in `mfc_src`, `@4123` and `@6215` in the anchor `.def`; the same in `check_mfc42.py` and `mfc_breaks.py`.
- [ ] `mfcdiff_24d.inc`: an operation per ordinal and internal over a stubbed message queue and window tree.
- [ ] `mfc_breaks.py` rows, at least one per ordinal; `docs/modules/mfc42.md`, `docs/tools.md`.

**Acceptance Criteria:**
- Given our DLL, when `mfcdiff-run` runs at N=20000, then 0 differ and the 83 ordinals done are ours and called. (`mfcdiff.c`)
- Given #5307 with `GetMessageA` returning 0, message 0x36a, and `PreTranslateMessage` TRUE and FALSE, then calls and result equal retail's. (`mfcdiff_24d.inc`; `5f4011b2`, `5f4011b4`)
- Given #4079 with each message it tests, a repeated and a moved mouse position, then result and the three fields equal retail's. (`mfcdiff_24d.inc`; `5f4011ec`-`5f401225`)
- Given #5289 with a thread message, key and mouse messages, and a window chain with and without the main window, then the slots called and the result equal retail's, and each vector asserts the branch retail took. (`mfcdiff_24d.inc`; `5f41ab8b`, `5f402b30`, `5f402b1f`)
- Given #5300 with each code and message it tests, a null message, the flag at +0xbc set, and a version below and above 0x333, then posts, sends and the result equal retail's. Two vectors assert the branch on retail: version below 0x333, main window, `WM_KEYDOWN` `VK_F1` without repeat bit or modifiers sends `WM_COMMAND` 0xe146; code 0, thread +0x24 set and a key message runs the guarded callback with +0xbc clear and not with it set. (`mfcdiff_24d.inc`; `5f402f00`, `5f402f40`, `5f41aced`-`5f41ad11`, `5f41ad3d`-`5f41ad73`)
- Given #2512 with each icon default, a help id, an owner to disable and none, then `MessageBoxA`'s arguments, the `EnableWindow` calls and the result equal retail's. (`mfcdiff_24d.inc`; `5f416d53`, `5f416d6e`, `5f420977`)
- Given #5302 on `WM_CREATE` and `WM_PAINT`, then retail returns -1, and calls `ValidateRect` and returns 0 (asserted); ours matches. (`mfcdiff_24d.inc`; `5f461a2b`-`5f461a3f`)
- Given #5302 with fixture exceptions whose class chains end in `+0x98038`, in `+0x9d6d8` and in neither, on `WM_COMMAND` with a null and a non-null `lParam` and on another message, then retail's `ReportError` flags (`0x1030` for `98038`, `0x10` for neither, no call for `9d6d8`) and prompt (`0xf109` null `lParam`, `0xf108` else) and result (1 for `WM_COMMAND`, else 0) are asserted and ours match. (`mfcdiff_24d.inc`; `5f461ae7`-`5f461b3a`)
- Given #4698 with counts 0, 1 and 2 over a fixture window tree with visible and hidden windows, then for count 0 retail sends `WM_IDLEUPDATECMDUI` to exactly the expected windows, the other frames as well as the main one (asserted); for count 1, with a seeded temporary map and lock count 0, it deletes the map; for count 2 it does not. Ours matches. (`mfcdiff_24d.inc`; `5f40355f`, `5f4035aa`-`5f4035ed`, `5f40361c`-`5f403625`)
- Given one break at a time (message filtered or passed wrongly; wrong virtual slot; wrong flag; wrong return; a missing idle step), then `N differ` above 0 and no crash. (`mfc_breaks.py`)
- Given `FS98_RETAIL_ABI` off, then the image links with 240 forwards and the new bodies compile with `-Werror`.
- Given `main-dialogs` and `flights-play` with the count build, then they pass, the reach file has 5307, 4079, 5289 and 5300, and `mfc42.md` lists which of the 7 never ran. If one of the four is missing, the trace's reading of the modal loop is wrong: stop and report. (`tools/main_dialogs.sh`, `tools/flights_play.sh`)

## Spec Change Log

## Verification

**Commands:**
- `python3 -B tools/check_mfc_layout.py`, `--self-test`, `python3 -B tools/check_mfc42.py`, `--self-test`, `python3 -B tools/check_mfc42_install.py` -- expected: pass
- `tools/ofs mfc42fwd-run` -- expected: 157 addresses the CD copy's, 83 ours, 0 failures
- `N=20000 tools/ofs mfcdiff-run`, `N=20000 tools/ofs mfcdiff-real-run` -- expected: 0 differ; again after the break suite
- `tools/ofs mfc-breaks` -- expected: every row caught, none crashed
- `tools/ofs world-booster-life N=2000 MODE=new`, then the other modes and `tools/ofs world-booster-life-breaks` -- expected: 2.3a's counts, 0 differ; all caught
- `tools/ofs main-dialogs`, `tools/ofs flights-play`, each with the normal and the count build -- expected: PASS (private prefix)
- `python3 -B tools/check_break_verdicts.py`, `git diff --check` -- expected: pass
