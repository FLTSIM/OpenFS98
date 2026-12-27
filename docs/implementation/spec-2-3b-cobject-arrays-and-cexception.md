---
title: 'Story 2.3b: CObject, the arrays and CException'
type: 'feature'
created: '2026-12-26'
status: 'done'
route: ''
baseline_commit: 'dc008cd'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/method.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** the class test, `CObArray`, `CUIntArray` and `CException` still run in the CD's DLL.

**Approach:** write the 12 ordinals and their internals in C. Starts when 2.3a is done, and follows its rules.

## Boundaries & Constraints

**Always:**
- **Ordinals:** #350 #414 #559 #713 #812 #3663 #4083 #5651 #5859 #5862 #6141 #6144.
- **Internals:** those `inventory-2-3.md` gives 2.3b, the shared `CObject` targets among them. 2.3b writes the functions; the tables and records that point at them stay the CD's until 2.8. They are tested through 2.3a's internals' table.
- **#1199's cleanup frame** as 2.3a's for #2817, registered before the load.
- **All 2.3a rules.** No private function row: #1200 and #1168 are ordinals of the 240 and are imported. Vtables and class records written or returned are the CD's (`+0x980a4`, `+0x980c4`, `+0x985f4`, `+0x9865c`, `+0x98000`), as private-table storage rows.
- **Virtual calls stay virtual:** #4083 calls the object's slot 0 and each record's base getter; #5651 calls slot +0x14; #1199 calls the app's slot +0x94.
- **No throw of our own.** `SetSize` throws only through #823.
- No index check is added.

**Ask First:** nothing of its own; the owners are 2.3a's Ask First.

**Never:** write `CFileException`, `CPtrList`, `CMapPtrToPtr` or the message box itself (#1200, 2.4a); change SIMSUI.

**Decided (2026-12-26, user):** approved at Checkpoint 1, with 2.3a's decision on the owners.

</frozen-after-approval>

## Code Map

- **Trace:** `/media/steve/Data/openfs98/p23/trace.md`.
- `src/platform/mfc/`: new `mfc_object.c`, `mfc_array.c`, `mfc_exception.c`; `.def` (12 rows); layout header: array +0xc, +0x10, `CWinApp` slot +0x94.
- `tools/difftest/mfcdiff.c` -- derived records and vtables, a fake app object at module state +4, mixed operations.
- `tools/difftest/mfctest.c`, `tools/mfc_breaks.py` -- the #4083 row.
- `src/simsui/simsui_cdib.c:230-245` -- #350 and a CFileException with SIMSUI's vtable.

## Tasks & Acceptance

**Execution:**
- [x] sources, `.def`, private-table rows, witnesses.
- [x] `mfcdiff.c` operations; `mfc_breaks.py` rows; `docs/modules/mfc42.md`, `docs/tools.md`.

**Acceptance Criteria:**
- Given our DLL, when `mfcdiff-run` runs at N=20000, then 0 differ, the 40 addresses of 2.3 are ours and called. (`mfcdiff.c`)
- Given an array grown with sizes 0, shrink, within room, past room, default and given grow-by, then fields, contents, allocations and frees equal retail's; grow steps below 4 and above 0x400 both occur. (`mfcdiff.c`; size/8 at `5f45ca36`)
- Given an array made by the CD copy, grown by ours and destroyed by the CD copy, and the reverse, then 0 differ. (`mfcdiff.c`)
- Given each allocation of `SetSize` forced to fail, with 2.3a's assertions, for grow-by -1 and for a new explicit grow-by, then data pointer, size, capacity and contents are unchanged and +0x10 holds the explicit value, as retail's. (`mfcdiff.c`; `5f45c9b7`, `5f45d19e` write before #823)
- Given a chain of 0 to 3 derived records, a match, a miss and a null record from slot 0, then #4083 and #4045 match. (`mfcdiff.c`)
- Given slot +0x14 returning TRUE and FALSE, its help output including -1, and, independently, #5651's second argument 0 and non-0, then retail's text, type and help reach the app's slot: #1199 takes the string id as help when the output is -1. (`mfcdiff.c`; `5f45efbd`, `5f46aad1`)
- Given a resource that exists and is not empty, so that #1199 owns a block, and the app's slot then throwing, then that block is freed once. (`mfcdiff.c`; CD funclet `5f491387`)
- Given one break at a time (wrong vtable or record; wrong field; no zeroing; wrong grow step; missing free; wrong virtual slot; wrong default string id; missing cleanup), then `N differ` above 0. (`mfc_breaks.py`)
- Given World's booster harness, then its modes keep the counts 2.3a recorded. (`worldboosterlifediff.c`)
- Given `main-dialogs` with the count build, then it passes and `mfc42.md` lists what it never ran.

## Spec Change Log

## Results (2026-12-26)

- `mfcdiff-run` N=20000: 5,520,001 scenarios, 0 differ. `mfcdiff-real-run`: 280,001, 0 differ. `mfc-breaks`: 102 of 102 caught. `mfc42fwd-run`: 40 ours, 200 forwarded, 0 failures; give it a Wine server that was started with a display.
- World's booster harness: `new` and `forwarded` keep 2.3a's counts (386,064 comparisons, 364,064 throws), 0 differ; `normal`, `unwind` and `typed` 0 differ; breaks 13 of 13 and 3 of 3.
- `main-dialogs` and `flights-play` pass with the normal and the count build. The game never ran #350, #3663 and #5651.
- 7 layout witness rows added (182 to 189).
- Codex review: nothing in the 12 exports and 20 internal functions; two tests that could pass without the thing they test (growth within room, #5651's virtual call) fixed, and the comparisons and breaks run again.

## Verification

**Commands:** those of 2.3a, with 40 replaced and 200 forwarded addresses in `mfc42fwd-run`.
