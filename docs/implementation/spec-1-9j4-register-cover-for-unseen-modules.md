---
title: 'Story 1.9j4: register cover for the modules the check cannot see'
type: 'refactor'
created: '2026-12-22'
status: 'done'
baseline_commit: '7229fc1'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/open-differences.md', '{project-root}/OpenFS98/docs/tools.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** `tools/reg_contracts.sh` compares nothing for ADVDRV, WORLD, ALERTS, HELP, SIM, VIEWS, MP_DIALOG and OPTIONS, and follows no dialog factory, those of FLIGHTS and MPCHAT included. That is 65 factories, ten init and deinit pairs and ADVDRV's seven services: 92 entries. Story 1.9 cannot close over them unchecked.

One loss is known: ADVDRV `+0x18` overwrites edx, which retail keeps.

**Approach:** 26 difftest programs already call almost all of these, 17 of them WORLD's. Put a checked call wrapper around those calls and hold the coverage against a list made from the CD. Fix ADVDRV `+0x18`.

Trace: `/media/steve/Data/openfs98/p19j34/trace-j4.md`. The wrapper's prototype has run its controls and carried 1.9j5's inventory. None of this slice's harnesses has run with it.

## Boundaries & Constraints

**Always:**
- **One wrapper.** 1.9j2's `tools/difftest/regslots.h` is extended; there is no second header. FE's, CHAIN's and WINDOW's harnesses go on using it, with 0 differ and their break rows caught. For each entry:
  - It records the harness's ESP and callee-saved registers, and seeds eax, ecx and edx from the entry and the call's number, so both sides get the same.
  - Each open call has its own return address, so the way back finds its record whatever ESP has become.
  - It compares ebx, esi, edi, ebp, each by name, with their entry values, and the popped bytes with the entry's `ret N` from the CD. It then **puts the harness's own registers and ESP back**, so a bad callee gives a mismatch record and exit 1, not a crash. An entry that returns results in those registers (FE `+0x18`) is named, and the harness gets them. Bounds: any `ret` from none to 24 bytes too many. Beyond that it stops with exit 2, which is no catch.
  - **Unwound calls are declared, not guessed.** Each place where a harness lands after a throw, a fault or a `longjmp` marks the wrapper's depth before the call and gives it back on landing. The calls opened since then count as unwound. A return that skips an open call, or a thread that ends inside one, is an error.
  - **Balance:** tried = returned + unwound, for each entry, on each side, and the same three numbers on both sides.
  - **Threads:** a thread's records are made at its first call and freed when it ends. No random state is shared. All thunks exist before the first worker starts.
- **What is compared:**

| entries | registers | result |
| --- | --- | --- |
| ADVDRV init, deinit, services | callee-saved, popped bytes; eax, ecx and edx by the check's rule | as today |
| factories | callee-saved, popped bytes | the expected window (below) |
| other init, deinit | callee-saved, popped bytes | eax only where the function returns a value |

- **The check's rule, call by call.** Each call on retail's side is matched with the same call on ours: same entry, same number, same seeds. The harness's own comparison shows that the run has not diverged. An entry that two threads call at once is numbered for each thread. A register that retail's call kept, ours must keep. So a loss on one path cannot hide behind a path where retail writes the register. The totals of an entry are only a summary.
  - A register can look kept because the callee wrote the value it already had. So a run that shows a loss is repeated with every seed complemented. A loss at the same call in both runs is a loss.
- **Both sides' targets are pinned.** Before a call, retail's address is the list's RVA, and ours is the C function that the list names for that row.
- **A factory's result** belongs to this call: a window that did not exist before it, whose object has the list's dialog template and retail's class (vtable) on retail's side, and carries the descriptor this call passed. SIM's four settings dialogs share a class; their kind field tells them apart. Two factories answer otherwise: MP_DIALOG `0x110a` the address of its block of five windows, MPCHAT `0xff00` a plain window of class `FS98MPCHAT`. Null and failure answers must match too. This comes after the register comparison.
- **WORLD's `world_factory` goes on returning the module's own address;** its callers check that the module owns it (`worldlistuidiff.c:26`). The wrapper goes in at the call, after that check.
- The factories' only retail caller, host `40979b`, reads neither ecx nor edx, so those are printed and not compared.
- **The expected list** (`expected-j4.txt`, 92 rows from the CD) is committed as data: module, kind, id or slot, address, argument bytes, flags, harness; for a factory also our function, the template and retail's class. It is not derived from any harness.
  - Each table's ids, order, flags and end match it on both sides.
  - Every entry has a non-zero count of returned calls, and balanced counts. Or the list itself names it as excluded, with the reason.
- **ADVDRV `+0x18`** leaves what `20611160` leaves: edx kept; ecx = the program type if a program runs and the pointer is not null, else kept. Three directed calls test the output cell, eax, ecx, edx and the popped bytes one by one, with different seeds and type.
- Only `ADVDRV.DLL` changes. Other shipped files equal the baseline's after masking the PE timestamp, checksum and export timestamp. With the ABI off ADVDRV's slot holds `adv_running` itself.
- Break suites run from a frozen copy. Wine runs use a private prefix. A catch is exit 1 with the harness's own mismatch record, after the unbroken build has passed in the same runner.

**Ask First:**
1. **Cover these in the difftests, not in flights?** *Recommendation: yes.* FRAMELOCK would need new code to follow the dialog tables, and ADVDRV's pickers would need a driver.
2. **Add the missing init and deinit calls to the OPTIONS and FLIGHTS harnesses?** They call the factories by address only. *Recommendation: yes,* through Linkage, with a check that the table's pointers are the routines the harness calls. Without it four entries stay excluded.
3. **If another BREAK appears in these modules?** *Recommendation: fix it here if a register adapter is enough; anything else gets a named slice before Story 1.9 closes.* The same rule as 1.9j2.
4. **Two new stories, 1.9j5a and 1.9j5b, for the other uncalled functions?** 1.9j1 closes Story 1.9 only when each is covered or listed. The 900-pass logs leave 208: 29 are compared already, 7 in part, 10 are G3D's, 162 are open. By the call-by-call rule 41 of the open ones lose a register that retail keeps, and so do 15 entries that the flights do call, three of them BREAKS of 1.9j2's 900-pass check, which passes only after 1.9j5a (`inventory-j5.md`). *Recommendation: yes, after this one, split as the inventory proposes.* The alternative is to list them as not covered, with those known differences.
5. **MAIN-8 in 1.9j5b: give MAIN `+0x70` retail's eax?** Retail restores the caller's eax; ours returns the bearing, a documented difference which the check calls a BREAK. *Recommendation: yes, `FS98_KEEP_ALL`.* Our callers ignore the result, and edx and ecx need the repair anyway. The native build goes on returning the bearing.

**Never:**
- Edit a comparison, baseline or expected value to make a run pass, or weaken a lint.
- Add an exception to `reg_contracts.py`, or make `regslots.h` compare less than 1.9j2 left it comparing.
- Repair MP_DIALOG's break-runner baseline here (`deferred-work.md`, cleanup 6e16). Its register rows run in this slice's runner, with their own unbroken pass.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

**Decided (2026-12-25, user):** the six WINDOW entries `+0x30`, `+0x34`, `+0x38`, `+0x4c`, `+0x50` and `+0x60`, which lose registers retail keeps on early returns, are repaired in this slice. `WINDOW.DLL` changes as well as `ADVDRV.DLL`; every other shipped file still equals the baseline's.

**Decided (2026-12-26, user):** the same repair of WINDOW `+0x54` and `+0x58`, which share those functions, stays in this slice.

</frozen-after-approval>

## Code Map

- `/media/steve/Data/openfs98/p19j34/inv2/regscalls.h` -- the parts to move into `regslots.h`, about 240 lines, with `selftest.c` (passed). `rc_entry(module, side, offset, target, pops)` returns the address to call; `rc_mark(key)` and `rc_recover(key)` go at the recovery places; `rc_report()` pairs the calls. Limit: the x87 state is not saved around its own code.
- **What the merge must keep from `regslots.h`:** wrapping a whole Linkage; `regs_seen` for a documented exclusion or a named path; the required offsets; and FE `+0x84` `+0x88`, which read below their entry's ESP. The prototype leaves the 2048 bytes there alone, but for the first word, which `regslots.h` writes too. **Run:** `fediff` at N=200 with `+0x18`, `+0x84` and `+0x88` of both FEs behind it: 0 differ. With `+0x18`'s results not handed on, 2 of the 200 scenarios differed.
- `/media/steve/Data/openfs98/p19j34/expected-j4.txt`, made by `expected.py` and `ournames.py`. All 65 factories pop 8.
- `/media/steve/Data/openfs98/p19j34/sketch-j4-advdrv.diff` -- the ADVDRV fix, one `FS98_ENTRY`. It needs a `tools/keep_entries.txt` row.
- `src/advdrv/advdrv.c:656`, `:4902`.
- **WORLD:** the other 16 programs include `worlduidiff.c`, and take their factories from its `world_factory` (`:318`). Each program calls the factory, init and deinit itself, so a small `world_call` in `worlduidiff.c` does the wrapped call for all. `world_probe_run` (`:62`) unwinds out of init and then calls deinit twice; its `setjmp` is the recovery place.

| ids | program, `tools/difftest/world*uidiff.c` |
| --- | --- |
| 1301, 1302, 1303 | `time`, `weather`, `wareas` |
| 1304, 1305, 1306 | `complexity`, `dynamic`, `files` |
| 1307, 1308, 1309 | `facilities`, `position`, `airport` |
| 13040001, 13050001 | `advanced`, `copy` |
| 13080001, 13080002, 13080005 | `list`, `search`, `priority` |
| 13080003, 13080004 | `worlduidiff.c` itself |
| 13080006; 13080007, 13080008 | `cache`; `booster` |

- **The others:** `advdrvdiff.c` (`:1532`, `:2495`, `:2648`; faults leave by `:2293`), `alertsuidiff.c`, `helpuidiff.c`, `simuidiff.c`, `viewsuidiff.c` (each unwinds out of init as WORLD does), `mpdialoguidiff.c`, `mpchatuidiff.c`, `optionseventsdiff.c` (`:1942`, unwinds `:1892`), `flightseventsdiff.c` (`:1331`, `:1280`).

## Mutation Manifest

| ids | harness |
| --- | --- |
| `running-edx`, `running-ecx`, `running-ecx-stopped`, `running-ecx-null`, `running-eax`, `running-cell` | `advdrvdiff` |
| `advdrv-init-ebx`, `advdrv-stop-esi` | `advdrvdiff` |
| `factory-ebx-*`, one a program: WORLD's 17, alerts, help, sim, views, mpdialog, mpchat, options, flights | that program |
| `factory-ret-more`, `factory-ret-less`: 4 bytes too many, too few | `worlduidiff` |
| `deinit-edi` | `optionseventsdiff` |
| `wrong-window`: the factory makes its window and returns another valid one; `stale-window`: it returns the last call's | `worldlistuidiff` |
| `unwind-undeclared`: one recovery place does not give the depth back | `worlduidiff` |
| `table-binding`: two rows' factories swapped | `helpuidiff` |
| `entry-omitted-both`, `entry-omitted-one` | `alertsuidiff` |

42 rows. `running-ecx-stopped` and `-null` lose ecx only where retail keeps it; where a program runs, retail writes it. A row that must lose a register does it in a small asm shim around the entry, since the compiler would restore it.

The wrapper's own controls stay as a self-test (all passed in the prototype):
- ebx, esi, edi and ebp, each lost alone and named; `ret` with 0, 4, 12 and 32 bytes for 8;
- nested calls; 1804 unwound calls a side, with deeper calls after an unwind and an unwind as the last thing;
- 200 threads a side, one after the other, each with an unwind; a thread that ends inside a call is reported;
- an entry that keeps ecx on one branch and writes it on the other: ours loses it on the first only, and all 25 such calls are found;
- values left below ESP reach the callee; a register that is a result reaches the harness.

## Tasks & Acceptance

**Execution, checkpoint 1:** `regslots.h` extended, with its self-test, and 1.9j2's four harnesses (`fediff`, `fegriddiff`, `chaindiff`, `windowdiff`) and their break rows run again; the expected list with its check; `advdrvdiff` and the ADVDRV fix; ALERTS, HELP, SIM, VIEWS. On the unchanged DLLs `advdrvdiff` must fail on `+0x18` edx, and only there; anything else follows Ask First 3.

**Checkpoint 2:** WORLD's 17 programs, MP_DIALOG, MPCHAT; OPTIONS and FLIGHTS with their lifecycle calls and table check, if approved. The break rows.

- [x] Docs: `open-differences.md` (every entry of the ten modules, by name of harness), `modules/advdrv.md`, `tools.md`, `deferred-work.md`, `epics.md`.

**Acceptance Criteria:**
- **Difftests:** the 26 programs keep the full documented counts of `docs/tools.md`, 0 differ, registers included.
- **Coverage:** all 92 rows of the expected list, each with its counts, or excluded in the list with its reason.
- **Breaks:** all 42 rows caught, and 1.9j2's own.
- **Identity** and **lints:** keep entries, arena, retail bugs, divides, break verdicts, break selectors, build wiring.
- No flight is needed: ADVDRV's `+0x18` returns the same results, and its two callers read neither register.

## Verification

- **Known limits.** ecx and edx after a factory are not compared. Callers in add-ons were not searched.
- **Size:** one slice, two checkpoints. About 750 lines of tests, 12 of source. Slowest reruns: `advdrvdiff` 40 minutes, `optionseventsdiff` 1 hour.

## Results (2026-12-26)

- **Difftests:** `windowdiff` and `advdrvdiff` at N=20000, 0 differ, registers included; the others at their documented counts. Both DLLs in the merge equal the tested ones; no other shipped file changed.
- **Breaks:** WINDOW 137 rows (134 caught, 3 equivalent), registers 47 of 47, FE and CHAIN 70 of 70, ADVDRV 9 caught and 1 equivalent.
- **Flights** (added because WINDOW.DLL changed): 74 with the `views` script. 73 match, `NEWYORK` with `+0x34` and `+0x38` among them. `HELIYORK` differs by one pixel that depends on the test directory and the environment, with and without this story: `docs/open-differences.md`.
- **Not explained:** one WAREAS mismatch in 81 runs, one MPCHAT capture and one MP_DIALOG hang, none repeatable (`deferred-work.md`). The other UI break suites were not run.
- **To 1.9j5c:** the values the CD itself writes on WINDOW's active paths.
