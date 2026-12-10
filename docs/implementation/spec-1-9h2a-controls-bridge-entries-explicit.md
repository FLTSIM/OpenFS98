---
title: 'Story 1.9, slice h2a: CONTROLS'' bridge and entries carry their values explicitly'
type: 'refactor'
created: '2026-12-09'
status: 'done'
baseline_commit: '9ebb190e8c0e130064848b5c4a671f0a7f1a6a0f'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/controls.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9h1-fe-registers-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** CONTROLS has no `FS98_RETAIL_ABI` gate. Its hand-written half runs on a model of the registers (`controls_regs`, `controls.h:78-88`), tied to the machine by unconditional x86 asm:
- **`CT_ENTRY`** (`controls.c:86`, `ENTRY0..3` `:109-112`): 19 stubs store the caller's six registers into the model and return the model's eax/ecx/edx. They are 15 Linkage cells (`:4102-4116`, installed `:4674-4688`), the CHAIN callbacks `cb_command`/`cb_frame`/`cb_frame3` (`:179-181`) and the host mouse hook `mouse_entry` (`:3006`, retail `2067752f`).
- **`controls_xcall`** (`controls.c:41`, with `controls_xcall_fn` `:37`): 62 `XCALL` lines over 42 distinct import cells load all six model registers into the machine and take all six back.

The named value entering through the stubs is the **zoom fallback AX**: Linkage `+0x24` (retail `20677df2`) runs `zoom_get` (`:3541`, retail `20677d75`), which writes AX only for a view of kind 0..4; with no view or a kind above 4 AX is the caller's (WINDOW `209026df`, `2090278b`, `209028b9`).

**Approach:** the first half of the 1.9h2 split. It follows 1.9h1, 1.9f3 and 1.9g2a: under `FS98_RETAIL_ABI` the asm stays verbatim and retail DLLs rebuild byte-identical; without it CONTROLS binds typed C entries and calls imports through typed C. The internal command register model (`eax`..`edi` macros, `SAVE_REGS`, the `h_*` handlers) stays. ABI-off CONTROLS runs only in the PE32 probe until CHAIN and the host are ABI-off.

**Not in this slice (1.9h2b, `deferred-work.md`):** DEMO's edi at `+0x24` (DEMO-4, `pilot_event` `:3707`, retail `20677f93`), the ecx DEMO reads after its second command (DEMO-3, `+0x44` `20674468`), and CHAIN's callback EDX continuation (CHAIN-1). Trace: `~/openfs98-verify/p19h2/trace.md` (the earlier plan `p19h/plan-final.txt` was not found).

## Boundaries & Constraints

**Always:**
- **Base:** `9ebb190`; worktree `~/source/OpenFS98-19h2a`, evidence `~/openfs98-verify/p19h2a`. Light builds (`nice -n 19`, `-j 2`); wine in `~/.wine` only under `flock ~/openfs98-verify/wine.lock`, never `wineserver -k`; break suites from frozen tree copies.
- **Two phases.** **Phase A** (harness and evidence only, no `src/` change) runs the audits and vectors below on the unchanged tree and reports. **Phase B** implements. **If an audit shows any site reading a callee leftover, implementation stops and the measured values go back to the user before any choice.**
- **`src/controls/controls.c`, `controls.h`:**
  - `controls_xcall`, `controls_xcall_fn`, `CT_ENTRY` and `ENTRY0..3` (`:36-112`) move under `#if defined(FS98_RETAIL_ABI)` verbatim. No body signature changes and no new non-gated code in the retail build.
  - **ABI-off `controls_xcall`:** C only. `fs98_call` wants a function type (`arena.h:46-47`; `f0..f8` are pointer types), so add function typedefs `t0..t8` (ABI-off only) and call `fs98_call(fn, tN)(args)` for n = 0..8. eax = the return value; ecx and edx = 0. It saves the model's ebx/esi/edi before the call and restores them after: a nested entry zeroes the model (below), and WINDOW calls back into CONTROLS (`window.c:811-812,851,935`) during CONTROLS' `+0x40/+0x48/+0x58` calls (`controls.c:3524,3831,3850,3861`).
  - **ABI-off `ENTRYn`:** each of the 19 entries is a typed `uint32_t FS98_STDCALL` function with its retail arity (0..3) that zeroes the six model registers, calls the body and returns the model's eax; `+0x24` therefore runs with AX 0 as the fallback. No export is added. `fs98_call` exists only for `_WIN32 && __i386__`, so the ABI-off build targets the mingw i686 probe.
- **Retail ABI behaviour does not change.** Any other register, flag or stack effect at a retail boundary needs the user.
- **DEMO-facing cells keep their current behaviour** (ABI-off: `pilot_event` calls DEMO through the typed bridge with no edi; `+0x44` returns eax only). Recorded in `docs/open-differences.md` as handed to 1.9h2b: ABI-off DEMO events 10, 12 and 17 read an unset edi, the second command's ecx is unset, and CHAIN's callback edx is not continued.
- **Phase A audits** (candidate-only retail-ABI variants; each must give `controlsdiff` 0 differ, N=5000 per variant, N=20000 for the final pair):
  - **Callee leftovers:** `controls_xcall` sets ecx, edx and eax (the latter after cells ours declares void or whose result CONTROLS does not take, e.g. WINDOW `window.c:804,844,921`, else show eax is written before read) to distinct poison words after every call; ebx/esi/edi kept. The transcript must show all 42 cells reached.
  - **Entry registers:** `CT_ENTRY` zeroes the model instead of storing it; only the `+0x24` fallback vector may differ. Plus a static read-before-write list per entry from `objdump` of the 19 retail entries.
  - **Entry outputs:** name every retail reader of the 15 cells' returned ecx/edx (only DEMO-3 expected; WINDOW `209028b0` feeds `+0x40`'s returned eax into `+0x24`) and of the callbacks' returned edx (CHAIN's `chain_call`, `chain.c:255-264`, passes it to the next callback and `+0x20`'s result; other list-0xb callbacks such as ADVDRV `advdrv.c:630` and MPCHAT `mpchat.c:488`, and the dispatchers of lists 0xb/2/3). The consumers are handed to 1.9h2b.
- **Harness** (`tools/difftest/controlsdiff.c`; the transcript, images and `+0x44`'s `->ecx` stay compared; unmutated baseline first on both trees). Its `call0/1/2` thunks (`:1830-1852`) read no edx, ebx/esi/edi or stack, `+0x24` is never called, `h_capture` (`:273`) only logs the mouse pointer, and WINDOW `+0x40` is bound to `win_48` (`:1686`). New:
  - thunks that seed eax..edi and record eax/ecx/edx/ebx/esi/edi and esp after each directed call;
  - `+0x24` direct: no view; kinds 0..4, 5, 7; AX seeded 0, 0x1234, 0xffff, eax's top half nonzero; GLOBAL `+0xc1c..+0xc1e`, the DEMO event and the registers compared;
  - CHAIN lists 0xb/2/3 entered with distinct edx, the returned edx recorded (retail-ABI only);
  - `h_capture` keeps the pointer, and the mouse hook is called directly (flags 1, 2, 3, extreme dx/dy);
  - WINDOW `+0x40` gets its own stub, and re-entrant vectors: stubs for WINDOW `+0x40/+0x48/+0x58` call CONTROLS `+0x24` (and `+0x40` for `+0x58`) with seeded ebx/esi/edi that must survive.
  - Per-vector, branch and side totals are pinned; the 20,000 scenarios keep their coverage numbers.
- **ABI-off probe** (evidence, after `~/openfs98-verify/p19g2g/build_abi_probe.sh`: empty `retail_abi.h`, mingw i686): first a compile-only check of `controls.c` and `controls_input.c` (FACIL failed this in 1.9h1). The probe stubs every import and calls the 15 cells, 3 callbacks and the mouse hook typed, with seeded ebx/esi/edi sentinels. It drives `+0x44` with command ids reaching each of the 62 `XCALL` sites (taken from the Phase A transcript) and reports hit counts per site; all 62 sites and all 42 cells must be hit, with their arguments checked. Everything is cdecl ABI-off, so stack balance proves little; the argument check is the arity witness. Zoom's fallback is checked as value 0 and the NUMERIC call arguments (value 0, format 0x13); GLOBAL `+0xc1c..+0xc1e` hold `.00` and DEMO event 0xc carries 0. The re-entrant vectors run here too.
- **Mutations:** `tools/controls_breaks.py` for the retail-ABI rows, evidence-only for ABI-off. A catch is exit 1 with a positive `N differ` tied to the named witness; a crash, guard or timeout is a miss. The two `CT_ENTRY` rows edit all 19 entries, so a crash in an unrelated entry is a miss; the run counts the named witness only and records the others.
- **Docs:** `docs/modules/controls.md`; `docs/open-differences.md` (register table, the 1.9h2b handoff); `docs/retail-bugs.md` (a new id for the zoom fallback if Phase A confirms it, marked `RETAIL BUG (kept)` at `zoom_get`'s fall-through; refresh the stale `controls.c:344`/`:3702` and `demo.c:2299`/`:2512` citations); `docs/tools.md`; `deferred-work.md`.
- **Keep table:** CONTROLS has no rows; `check_keep_entries.py` passes with 0 `thunk-in`.

**Never:**
- Change CONTROLS' behaviour under the retail ABI, or touch DEMO, WINDOW, CHAIN, G3D or HG2D.
- Weaken a comparison; lower a baseline; count a crash as a catch.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-09, user):** 1.9h2 is split. 1.9h2a (this slice) is the `controls_xcall` bridge, the 19 entries and the zoom fallback, CONTROLS-only; the DEMO-facing values (DEMO-4 edi, DEMO-3 ecx) go to 1.9h2b, which will change DEMO.

**Decided (2026-12-09, user):** the ABI-off zoom fallback AX is a fixed 0 (value 0, DEMO event 0xc with 0); the retail-ABI body is unchanged, so identity holds.

**Decided (2026-12-09, user):** zoom fallback text corrected to ".00", the text value 0 produces; the probe checks the NUMERIC call arguments (value 0, format 0x13).

**Decided (2026-12-09, user):** under h2a the DEMO-facing cells keep their current behaviour; the open difference is recorded and handed to 1.9h2b.

**Decided (2026-12-09, user):** ABI-off ecx/edx after imports and at entry are a fixed 0. Phase A's poison audit decides whether any site reads a leftover; if one does, implementation stops and the measured values return to the user before any choice.

**Decided (2026-12-09, user):** CHAIN's callback EDX continuation goes to 1.9h2b; h2a's ABI-off CONTROLS runs only in the PE32 probe until CHAIN and the host are ABI-off.

**Decided (2026-12-09, user):** Checkpoint 1 approved with the full spec (about 2,135 words). A Claude Sonnet agent implements in `~/source/OpenFS98-19h2a` from `9ebb190`, Phase A first, then one full queue.

**Decided (2026-12-09, user):** After Phase A's stop: the leftover-register audit leaves out `+0x44`'s returned ecx (DEMO-3, deferred to 1.9h2b; at fixed 0, 115 of 15,240 dispatches differ over 16 commands). Retail-ABI runs still compare it. Callback edx (CHAIN-1) is recorded but not compared; the 2 known differences out of 96 `chain-edx` variants go to 1.9h2b, and the `callback-edx-result` witness changes to match. Phase B adds directed vectors for MAIN `+0x8c` (smoke toggle else branch) and UTIL `+0xa4` (exit confirm, stubbed alert), for 62/62 sites and 42/42 cells.

**Decided (2026-12-10, user):** After the review fix round compared `+0x24`'s returned eax/ecx/edx in `zoom-24`, `xcall-edx-back` became observable (retail's `+0x24` returns the last import's leftover edx; all 32 variants differ under the mutation). It is a caught row with named witness `zoom-24`; the break totals become 83 caught and 3 equivalent per tree. The ABI-off `+0x24` returns edx 0 there, with no known reader.

</frozen-after-approval>

## Code Map

- **Asm to gate:** `controls.c:36-112`; entries `:179-181`, `:3006`, `:4102-4116`; install `:4674-4688`. Bodies unchanged: `zoom_get :3541`, `zoom_report :3568`, `mouse_body :3085`.
- **Retail:** Linkage `+04 20671020`, `+08 206710db`, `+18 20671211`, `+1c 206774a5`, `+20 206774b9`, `+24 20677df2`, `+28 20677267`, `+2c 206770bf`, `+30 206772f6`, `+34 20676ff2`, `+38 20676d64`, `+3c 20676dd3`, `+40 20677f93`, `+44 20674468`, `+48 206743e5`; callbacks list 2 `20671197`, list 3 `206711cd`, list 0xb `206711e5`; mouse hook `2067752f`.
- **Harness:** `controlsdiff.c` `call2 :1808`, `chain_run :1812`, dispatcher op `:1862`; `tools/controls_breaks.py:39-75`; baselines `docs/tools.md:185-186`.

## Mutation Manifest

| id | tree | edit | witness |
| --- | --- | --- | --- |
| zoom-ax-entry | both | `CT_ENTRY` stops storing eax | `+0x24` fallback vector |
| zoom-fallthrough-zero | both | `zoom_get` fall-through sets AX = 0 | the same vector |
| callback-edx-result | both | `CT_ENTRY` returns edx 0 | callback edx vector |
| mouse-flags | both | hook's flag test inverted (a body mutation, coverage of the new lane) | mouse hook vector |
| xcall-edx-back | both | `controls_xcall` stops storing edx | expected equivalent; the poison audit is the proof |
| abi-off-argswap | candidate | ABI-off `engines_by_entry` swaps its arguments | probe vector |
| abi-off-arity | candidate | ABI-off bridge passes n-1 arguments | probe vector |
| abi-off-ebx | candidate | ABI-off bridge returns ebx clobbered | probe sentinel |
| abi-off-nested | candidate | ABI-off bridge drops the ebx/esi/edi restore | probe edi sentinel, re-entrant vector |
| abi-off-zoom-ax | candidate | ABI-off zoom fallback becomes nonzero | probe vector |

The baseline gives the same verdict wherever the code exists.

## Tasks & Acceptance

**Execution:**
- [ ] Phase A: audits and vectors on the unchanged tree; report; stop on a leftover read.
- [ ] Harness, new mutation rows, probe and its compile check.
- [ ] `controls.c`, `controls.h`: gates, ABI-off bridge and typed entries.
- [ ] Evidence queue (`queue.sh`) and docs.

**Acceptance Criteria:**
- **Identity:** `CONTROLS.DLL` and `difftest/CONTROLS_ours.dll` equal `9ebb190`'s after masking the PE timestamp and checksum; `controlsdiff.exe` (it gains vectors) equals between the two frozen trees; all other artifacts identical.
- **No hidden inputs:** outside `FS98_RETAIL_ABI` blocks the ABI-off object has no asm that reads or writes a general-purpose register or `%esp` and no `controls_xcall_fn` (x87 helpers at `controls_input.c:982-1000` and the `.set` symbol at `controls.c:4667` excepted); checked by grep and `objdump`.
- **Difftests:** `controlsdiff` N=20000 0 differ on both trees, equal totals and coverage; new vectors hit on both sides.
- **Breaks:** existing cases keep their verdicts (78 caught, 3 equivalent); each new row is caught on its named witness except the declared equivalent.
- **Probe, flights, registers:** the probe passes; 74 all-ours flights and the `controls`, `views`, `avionics` scripted flights match on both trees; `reg_contracts.sh CONTROLS` findings equal.

## Review Triage Log

- **Spec review (Claude Opus, 2026-12-09, p19h2a/spec-review-opus.md):**
  1. Nested entries: the ABI-off bridge saves and restores the model's ebx/esi/edi; re-entrant vectors, a WINDOW `+0x40` stub and mutation `abi-off-nested`.
  2. Zoom text corrected to `.00`; probe checks the NUMERIC arguments; the user's correction is in the frozen block.
  3. Function typedefs `t0..t8` replace `f0..f8` for `fs98_call`; ABI-off targets the i686 probe only.
  4. 42 cells (also in the trace); mouse hook `2067752f`; gate range starts at `:36`.
  5. CHAIN-1 goes to 1.9h2b (user); the false "discarded" claims are gone; Phase A names the consumers.
  6. The poison audit also poisons eax after void or result-ignored cells.
  7. A new entry-outputs audit and an entry-registers variant that zeroes the model.
  8. Identity split: CONTROLS DLLs against `9ebb190`, `controlsdiff.exe` between the trees.
  9. Harness gaps stated; seeding and recording thunks, a pointer-keeping `h_capture`, a separate `+0x40` stub.
  10. The probe drives all 62 sites and 42 cells with hit counts; the argument check is the arity witness.
  11. "No hardware-register read" narrowed to general-purpose registers and `%esp`, checked by grep and `objdump`.
  12. Phase A variants run at N=5000, the final pair at N=20000; queue estimate 10 to 11 h.
  13. The shared `CT_ENTRY` rows state how unrelated crashes are counted; `mouse-flags` labelled a coverage body mutation.
  14. Tightened: Code Map keeps addresses once, Verification is commands only, zoom folded into the entry rule.

- **Fix round (2026-12-10, after the acceptance queue and the Codex review; recorded for the user, outside the frozen block):** the measured number
  of known `chain-edx` baseline differences is **4** (variants 6, 13, 25 and 38), not 2 as the frozen decision and the Phase A report say (the 2 came
  from an interactive run with a different compare mask). Under `CONTROLS_EDX=1` the four are now asserted at their measured edx on each side instead
  of skipped; normal runs keep callback edx record-only. The break witnesses require the expected semantic change, never a fault alone.

- **Code review (Codex gpt-6.2-sol, 2026-12-10, p19h2a/review.out):** no production defect; seven findings on the evidence, all fixed in one round
  (Claude Sonnet implementer; `src/` unchanged since the acceptance queue):
  1. Break witnesses require the expected semantic change on the named vector (DEMO event/text, returned edx, the HOST `+0x3c` call); a fault
     never counts; the probe runner needs its witness vector present with a check failure or digest difference.
  2. Probe stubs check every site's arguments independently, with sentinels past the declared arity; the zoom fallback asserts NUMERIC's value 0.
  3. The four `chain-edx` baseline exceptions are asserted at their measured values under `CONTROLS_EDX=1`, with clean runs on both trees.
  4. Equivalent rows need exit 0 and an explicit 0 differ; `compare_runs.py` checks exact row ids and counts.
  5. `dv_zoom` compares the returned eax/ecx/edx, and `smoke-off`/`exit-confirm` keep `+0x44`'s ecx. This made `xcall-edx-back` observable;
     the user made it a caught row on `zoom-24` (Decided line, 2026-12-10): 86 rows, 83 caught, 3 equivalent.
  6. The identity normalization is named: COFF TimeDateStamp, PE CheckSum, export-directory TimeDateStamp.
  7. DEMO-3/CTL-10 wording corrected, flight claims narrowed, `demo.c`'s stale citations deferred to 1.9h2b, timings from the queue log.

## Verification

- `N=20000 CONTROLS_TIMEOUT=9000 tools/ofs controlsdiff-run`, `tools/ofs controls-breaks`, `tools/frames_many.sh -` with the scripted flights, `tools/reg_contracts.sh CONTROLS`, lints (`check_keep_entries.py`, `check_arena.py`, `check_retail_bugs.py`, `check_data_image.py --hash CONTROLS bin/CONTROLS.DLL`).
- **Results (2026-12-10):** acceptance queue `~/openfs98-verify/p19h2a/run.e4qjSZ` (resumed from the probe step after a queue-script lock
  deadlock, `queue-resume.sh`), every gate ok: controlsdiff N=20000 0 differ on both trees with equal summaries; all directed vectors 0 differ;
  62/62 XCALL sites and 42/42 cells; poison audit N=20000 0 differ (`+0x44` ecx out), entry-zero differs only in `zoom-24`/`+0x24`; ABI-off
  probe clean with 5/5 mutations caught; 74 all-ours flights and the controls/views/avionics scripts match on both trees; `reg_contracts`
  CONTROLS findings equal; lints pass. Breaks in that run: 86 rows, 82 caught and 4 equivalent, 0 missed, identical on both trees.
  Fix round (`implementer.md`, "Fix round"): directed vectors (normal and `CONTROLS_EDX=1`) and paired N=2000 0 differ on fresh frozen trees;
  the 5 new rows and 3 equivalent rows under the stricter witnesses give the same verdicts on both trees, with `xcall-edx-back` caught on `zoom-24`
  (so 83 caught, 3 equivalent); the probe clean plus 5/5 caught.
