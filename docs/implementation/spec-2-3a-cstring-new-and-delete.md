---
title: 'Story 2.3a: CString, new and delete, CRect'
type: 'feature'
created: '2026-12-26'
status: 'done'
route: ''
baseline_commit: '5ca9ae6'
review_loop_iteration: 2
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/method.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** every other MFC slice and FS98's dialogs stand on `CString` and `operator new`, which still run in the CD's DLL.

**Approach:** write the 28 ordinals of 2.3a in C, with the internal functions they call, and point their `.def` rows at ours. All storage stays the CD copy's. 2.3b (12 ordinals) follows.

## Boundaries & Constraints

**Always:**
- **Ordinals:** #535 #537 #540 #800 #823 #825 #858 #860 #924 #925 #939 #940 #941 #1187 #2614 #2763 #2764 #2784 #2817 #2818 #2915 #4129 #4160 #4277 #4278 #4317 #5572 #5710.
- **Internals:** #1158, #1194, #1584, #1585, #1589, #1636, #2027, #2028, #2068, #2827, #5513, #5514.
- **One body each:** `fs98mfc_<ordinal>_<name>`, plain C, `this` an explicit first `fs98_addr` (AD-25). The export adapter is built only under `FS98_RETAIL_ABI` and counts its calls (2.2).
- **The five identities** (trace 3), for every ordinal: the same `MSVCRT.dll` `malloc`/`free`; the CD's empty string by its address; the CD's locks and module state; no throw of our own; no storage of our own.
- **Same calls in the same order** to MSVCRT and KERNEL32 as the CD's body, imported, never inlined or replaced by mingw's (`vsprintf`, `memcpy`, `_mbs*`, `lstrlenA`, `Interlocked*`).
- **New failure:** `#823` asks the CD's thread state (#1169) for its handler and calls it. The CD's handler throws.
- **Owners:** every internal function has the one in `inventory-2-3.md`.
- **Private table** (2.2 Ask First 3), first used here. Each function row names its owner: #1169, #1196, #1569, all 2.4a, which removes them. Storage rows `+0xc86c0`, `+0xc86c4`, `+0xcbe90` stay until 2.8b. #1168 is an ordinal of the 240 and is imported. A function row whose owner slice is done fails the build check.
- **Order of release and allocation** is retail's: a failed allocation leaves the same string as retail.
- **Kept:** `Format`'s 128-byte estimate for `%e %f %g`, and #535's cut at the first NUL of a locked source: ids in `docs/retail-bugs.md`, marked `RETAIL BUG (kept)`.
- A cleanup of the CD's that can only destroy an empty string is left out, and the code says so (trace 4).
- **The one cleanup frame (#2817)** uses `src/world/world_unwind.h` under `FS98_RETAIL_ABI`, in an out-of-line owner, registered before `LoadString`. Epic 4's `fs98_seh_enter` replaces it with the other private headers (AD-19).
- **ABI off** (Story 1.9j3, no third exception): the image links 2.1's all-forward exports, and the new bodies compile into it with `-Werror`. The replaced exports exist only under `FS98_RETAIL_ABI`.
- **Test-only internals** are listed in an address table of the test build, export 7003: not an export per function, and outside the ordinals the reach check scans (7002 is `mfc_breaks.py`'s). The harness requires each row called.
- **Reach in the game:** only a game run sets `FS98MFC_REACH`, a new absolute path each run. The count build then writes a header line at start and one line at each ordinal's first call, keeps the thread's last error, and ends the process with a message if a write fails. Without the variable it only counts in memory, as now.
- **Failed allocations are forced by the harness,** never left to wine's `malloc`.

**Ask First:**
1. **Approve the owners in `inventory-2-3.md`.** Of 2.1's 111 internal functions for 2.3, 2.4a takes the thread state, lists and maps, 2.8a the compiler support, and unwind code goes with its function. #823 calls the CD's #1169 through the private table; the thread and collection calls below it stay the CD's. The epic's internal-function and instruction counts for 2.3, 2.4a and 2.8a then change. *Recommendation: yes.* Else 2.3a writes a second creator of the thread state beside the CD's.

**Never:**
- Decompile `CException`, arrays or thread state here.
- Keep a private heap, pool or empty string.
- Use Microsoft's MFC source or headers.
- Change a comparator, a pin or a recorded count to make a run pass, other than the counts that grow with new operations.

**Decided (2026-12-26, user):** approved at Checkpoint 1, with the owners in `inventory-2-3.md` as recommended: 42 functions to 2.4a, 12 to 2.8a.

</frozen-after-approval>

## Code Map

- **Trace:** `/media/steve/Data/openfs98/p23/trace.md` (ordinal table, shared pieces, mixing, harness gaps).
- **Owners:** `inventory-2-3.md`, committed with this spec.
- `src/platform/mfc/`: new `mfc_cstring.c`, `mfc_memory.c` (with #1187, #4317), the private table; `mfc42.def` (28 rows; e.g. run through the preprocessor with `retail_abi.h`, so that one file gives both export sets); `fs98mfc_layout.h` (module state +0x15, +0x1048, +0x1050; `CDynLinkLibrary` +0x24, +0x38, +0x3c; thread state +0x28), witnesses in `docs/modules/mfc42-layout-witnesses.md`.
- `cmake/steps/all.cmake:403-414` -- MFC42 build: more sources, imports from MSVCRT, KERNEL32, USER32 and MFC42CD; a count build for the harness.
- `tools/check_mfc42.py` -- today "240 forwards, one import"; learns the replaced rows, the allowed imports and the owner-done rule, with self-test cases. `tools/difftest/mfc42fwd.c:48` -- same for addresses. `cmake/install_run.cmake:97` runs the checker.
- `tools/difftest/mfcdiff.c` -- trace 5; loads the count build. `reach()` (`:1835`) requires every replaced ordinal in both modes, and mode `real` runs only windows and #470.
- `tools/difftest/mfctest.c`, `tools/mfc_breaks.py:55` -- the test DLL's rows no longer match `fwdN =` for 537, 540, 800, 860, 924, 941.
- `tools/difftest/worldboosterlifediff.c`, `world_forwarded.h` -- a second source of throws; `forwarded_load` checks only #470 today.
- `tools/main_dialogs.sh`, `tools/flights_play.sh`, `tools/mfc42_sides.py` -- place the count build and set the reach path.

## Tasks & Acceptance

**Execution:**
- [x] `src/platform/mfc/*`, `.def`, layout rows, private table with its sha256 check, the internals' table, the reach file.
- [x] `tools/check_mfc42.py`, `mfc42fwd.c`, `all.cmake`.
- [x] `tools/difftest/mfcdiff.c` -- an operation per ordinal and per internal, mixed operations, failing allocations.
- [x] `tools/mfc_breaks.py` -- breaks edit copies of our sources; at least one per ordinal.
- [x] `world_forwarded.h`, `worldboosterlifediff.c`: a separate mode `new`, throwing from our #823. The game drivers: the reach path.
- [x] `docs/modules/mfc42.md` (also: #1200 is `AfxMessageBox(LPCTSTR, ...)`), `docs/tools.md`, `docs/retail-bugs.md`, `deferred-work.md`.

**Acceptance Criteria:**
- Given our DLL, when `mfcdiff-run` runs at N=20000, then 0 differ in both orders, each of the 28 addresses is ours with a count above 0, each internal table row was called, and every operation has its expected comparisons. Each mode requires only the ordinals it declares; mode M1 declares all 28. (`mfcdiff.c`)
- Given a string made by the CD copy, when ours changes and the CD copy destroys it, and the reverse, for the empty, owned, shared and locked cases, then results, allocations and frees equal retail's. (`mfcdiff.c`; locked = references -1)
- Given a locked source `a\0b` of length 3, then #535 and #858 give retail's different lengths. (`mfcdiff.c`; `5f41b74a`, `5f41a550`)
- Given a chosen allocation forced to fail in #537, #860, #2915, #5572, a caller of #2027, #4160 and #2817, then each vector asserts that this allocation failed, the handler ran (a logging handler that calls the CD's), and retail raised `0xe06d7363` with object `+0xcbd38` and ThrowInfo `+0xafcf0`; ours matches in the throw, the strings left and the live blocks. (`mfcdiff.c`)
- Given a short non-empty format resource and an empty destination, with #2817's second allocation failing, then the failure is in formatting and the temporary is freed once. (`mfcdiff.c`; CD funclet `5f48f799`)
- Given #823 alone with its allocation failed and the thread handler null, returning 0, and returning nonzero once, then result and calls equal retail's, the last showing the second `malloc` (`5f41a48a`). (`mfcdiff.c`; thread state +0x28 written and put back)
- Given `%e %f %g`, `*` width and precision, `%S`, NULL string arguments and a locale-neutral set of the others, then #2818 and #2817 give retail's bytes and block sizes. Values that overrun retail's block are not generated. (`mfcdiff.c`)
- Given resources longer than 0x100, missing, and present at once in the module's handle, in chain libraries with +0x38 both zero and not, and in the +0x1050 library, with module state +0x15 set and clear, then #4160 takes retail's one. Two more cases, in which the module and the first-pass libraries miss: the +0x1050 library and a second-pass library with different hits, then only the second-pass library, whose string must be the result. (`mfcdiff.c`; `5f401754`, passes `5f401834` and `5f401843`)
- Given mode `new` of World's booster harness, then #823 resolves in our DLL, the harness's replacement of our `malloc` import returns NULL once for the chosen request and is seen to, the thrown object is the CD's static exception, and each factory, retail's and ours, cleans up once and calls the exit service with it. `forwarded` and the other modes keep their counts. (`worldboosterlifediff.c`; `0x223f1780`, `0x223f1850` catch `CException*`, shown in 2.2)
- Given one break at a time (wrong result; wrong reference count; our own empty string; wrong allocation size; a missing or extra free; release after allocate; a missing lock; format estimate changed; missing cleanup in #2817; wrong register or pop), then `N differ` above 0 and no crash. (`mfc_breaks.py`)
- Given `FS98_RETAIL_ABI` off, then the image links with 240 forwards and the new bodies compile with `-Werror`.
- Given the count build installed, when `main-dialogs` and `flights-play` run with the normal build and then with it, then they pass, each run's new reach file has its header, and `mfc42.md` lists the ordinals the game never ran.

## Spec Change Log

## Results (2026-12-26)

- `mfcdiff-run` N=20000: 2,840,001 scenarios, 0 differ (610 vectors that overrun retail's block refused). `mfcdiff-real-run`: 280,001, 0 differ. `mfc-breaks`: 78 of 78 caught, 6 refusals. `mfc42fwd-run`: 0 failures (needs a display).
- World's booster harness, `new` and `forwarded`: 386,064 comparisons and 364,064 throws each, 0 differ; `unwind`, `typed` and `normal` 0 differ; breaks 13 of 13 and 3 of 3.
- `main-dialogs` and `flights-play` pass with the normal and with the count build. The game never ran #924, #940, #2614, #2764, #2817 and #2818.
- `flights_play.sh` first ran `winepath` before its display was up, so the game with the count build got no window; the path is now made after.
- Two Codex reviews: nine findings in the tests and the count build, all fixed; none in the 28 bodies.

## Verification

**Commands:**
- `python3 -B tools/check_mfc_layout.py`, `--self-test`, `python3 -B tools/check_mfc42.py`, `--self-test`, `python3 -B tools/check_mfc42_install.py` -- expected: pass
- `tools/ofs mfc42fwd-run` -- expected: 212 addresses the CD copy's, 28 ours, 0 failures
- `N=20000 tools/ofs mfcdiff-run`, `N=20000 tools/ofs mfcdiff-real-run` -- expected: 0 differ; again after the break suite
- `tools/ofs mfc-breaks` -- expected: every row caught, none crashed
- `tools/ofs world-booster-life N=2000 MODE=new`, then `forwarded` and the other modes at their recorded counts, `tools/ofs world-booster-life-breaks` -- expected: 0 differ; all caught
- `tools/ofs main-dialogs`, `tools/ofs flights-play` -- expected: PASS (private prefix)
- `python3 -B tools/check_break_verdicts.py`, `git diff --check` -- expected: pass
