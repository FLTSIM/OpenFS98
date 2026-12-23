---
title: 'Story 1.9h2b2: CHAIN callback registers (CHAIN-1)'
type: 'refactor'
created: '2026-12-21'
status: 'done'
route: 'dispatch'
baseline_commit: '2744ad472481b87e1ac08f148b1426b04aedab99'
review_loop_iteration: 2
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** After `JOYSTICK_CALIBRATE`, OpenFS98 CONTROLS hands CHAIN a different leftover EDX from retail's. The test that shows it also reports three differences that come from the harness's own addresses, so four of its 96 cases are pinned instead of compared. CHAIN itself has no native version: it calls every callback through register assembly.

**Approach:** Match retail's EDX in the axis reset. Teach the harness to recognise its own leftover address, and compare every case. Give CHAIN a plain C path when the retail ABI is off.

## Boundaries & Constraints

**Always:**
- **CONTROLS:** `axis_reset` leaves the address its loop ends on (`D + 0x8414`) in EDX, beside the ECX it already sets. Retail bug CTL-9 is extended to say so.
- **Harness:** the import stubs stay as they are. Where a callback's EDX is printed, a value equal to the address of the side's own record prints as `side`, and one that shares only its top half prints as `side.hi|<low half>`. This applies to callback EDX only. The four pins, `CONTROLS_EDX` and `CONTROLS_PINLOG` go, and callback EDX is always compared.
- **Coverage:** the 96 `chain-edx` variants keep their numbers, seeds and commands. A new vector, `chain-all`, enters each of the 383 commands once through list `0xb`, with the command not marked taken and the crash and key-binding gates clear, so every handler runs. It reports commands entered and commands that faulted.
- A new EDX difference is traced. If our register model missed a write, it is corrected to match retail; anything else stops for a decision.
- **CHAIN, retail ABI:** unchanged, and its DLL stays byte-identical. CHAIN-1 stays a kept retail bug there.
- **CHAIN, retail ABI off:** callbacks are called as `cb(a, b)` in C. No register block, no assembly entry, and dispatch returns only retail's EAX. Order, nesting depth, re-reading of the count, deferred removal and compaction are the same code in both.
- **Audit first:** before the native path is written, list every callback registered with CHAIN and every dispatch caller in `src/`, whatever macro it uses, MDL, MULTIP, PANELS and CONTROLS' own dispatches included. For each, say whether a register left by CHAIN or another callback is only passed on, or changes something observable, following calls into G3D's interpreter. If one with a native path today consumes such a register, stop: it needs an explicit argument, which is a decision.
- **Crash models:** `mdl_crash_entry.S` passes CHAIN's EDI (the callback's index) to G3D as a program destination. It is built only for the retail ABI and stays as it is. `deferred-work.md` records that a native crash callback must pass a destination explicitly.
- Private Wine prefixes, in parallel; shared-game steps under `wine.lock`. No commits or staging.

**Never:**
- Change G3D, or any module but CONTROLS and CHAIN, beyond what the audit's decision allows.
- Reproduce the leftover registers of CHAIN's add and remove services.
- Change what an import stub returns, or pin or skip a difference to make a run pass.

**Decided (2026-12-21, user):** match retail's EDX.

**Decided (2026-12-21, user):** approved at Checkpoint 1; an Opus 5.6 subagent implements it now, from main `2744ad4`.

**Decided (2026-12-22, user):** lands with `KENNEDY` as a recorded exception to the 74-flight criterion; see `docs/open-differences.md`.

</frozen-after-approval>

## Code Map

- `/media/steve/Data/openfs98/p19h2b2/trace.md` -- the trace this rests on.
- `src/controls/controls_input.c:223` -- `axis_reset`. Reached with a visible EDX from `controls.c:1756-1758` (`JOYSTICK_CALIBRATE`, `0x10025`; retail `20675b16`, `20679e60`). The slew commands reach it too, but a host call follows and replaces EDX. Its other callers are initialization (`:274`), the watcher (`:735`), the default configuration (`:677`) and the keyboard dialog (`:1975`): these change only the shared model value.
- `src/chain/chain.c:248-319` -- `chain_call`, `chain_dispatch_body`, `chain_dispatch`; `:191` the two output words; `:41,62` the callback and Linkage types.
- `tools/difftest/controlsdiff.c` -- `:2339` `nv`, `:2383-2386` the pins, `:2469` `dv_chain`, `:2613` the vector table, `:2688` the pin report; `:378` marks commands taken, `:1805` sets the crash state.
- Cases 13, 25 and 38 in the last build: retail's record at `0x4b29c0`, ours at `0x4a6960`; the low halves match (0, 0, 0xffff).
- `tools/difftest/chaindiff.c` -- CHAIN's own test; its callbacks log every register and return a scripted EDX.
- `tools/controls_breaks.py:85-126` -- `callback-edx-result`, its `CONTROLS_EDX=1` witness, and `PINNED_VARIANTS`, which must go too; also `break_selection_snapshot.json`.
- Retail's own list `0xb` callbacks in ADVDRV (`20615300`) and MPCHAT (`20841400`), and MAIN after its dispatch (`207ebcd6`), do not read EDX.
- Audit starting points: Codex's table in `specreview/review.md` (G3D's `scene_draw` and `drain_lists` need the closest look); `mdl_crash_entry.S:26`; `multip_init.inc:69` (its EAX pass-through is retail-only).
- No CMake target builds with the retail ABI off yet. Earlier slices used probe builds with an empty `retail_abi.h` (`~/openfs98-verify/p19h2b/phase-b-probe`). With it off, `stdcall` disappears (`include/fs98/abi.h:24`), so `chaindiff`'s stdcall thunks cannot drive native CHAIN: the probe needs its own C callbacks and service types.
- Story 1.10c1 changes `controls.c`'s divide helpers at the same time; this slice stays out of them.

## Working Rules

- Work only in `/home/steve/source/OpenFS98-19h2b2`. `orig` and `cd` there are links to read-only originals: never write through them. Evidence, scratch builds and prefixes go in `/media/steve/Data/openfs98/p19h2b2`; `specreview/review.md` there is the review named above. Touch nothing else on that drive, no other worktree, and nothing in `~/openfs98-verify` except to read and to take the lock below.
- Private-prefix Wine runs may go in parallel beside the other queues, each with its own `WINEPREFIX` (`ShowCrashDialog=0`), Xvfb display and working directory. Use displays `:400` to `:439`; other work uses `:200` to `:339`. Keep to about 4 at once while other queues run, and keep 200 GB of the drive and 20 GB of the root disk free.
- Copy `~/.wine` only under `flock ~/openfs98-verify/wine.lock -c 'cp -a ...'`, or copy an idle private prefix of your own. Never change `~/.wine`.
- Builds use `-j $(nproc)`. Long jobs run as `systemd-run --user --unit=NAME --collect`. Run break suites from a frozen copy of the tree.
- Leave the 74 flights to the session owner, with a script that checks the staged `CONTROLS.DLL` hash and records success only if all 74 named flights ran and match. Reject nondeterministic, short and missing flights.
- Never stage, commit, stash or push; never edit `AGENTS.md`. Never run `wineserver -k` outside a private prefix, `pkill -f`, `pgrep -f` or `rm -rf bin`; delete only what you created. Do not start subagents.
- Never change an expectation to make a check pass. If the audit or a new difference meets a stop condition above, stop and report. Append decisions and surprises to Implementation Notes.

## Tasks & Acceptance

**Execution:**
- [x] The audit table, in Implementation Notes.
- [x] `controlsdiff.c`: the EDX naming, `chain-all`, pins removed. Run it on the unchanged CONTROLS first and record which cases differ.
- [x] `controls_input.c`: the EDX line, and any other model correction the full command list shows.
- [x] `chain.c`: the retail ABI gate and the C path.
- [x] `controls_breaks.py` and the snapshot: `callback-edx-result` without its environment variable, and a new row `axis-reset-edx` that drops the new line, witnessed by command `0x10025` returning something other than `img+0x8414`.
- [x] Docs: `retail-bugs.md` (CHAIN-1, CTL-9), `open-differences.md`, `modules/controls.md`, `modules/chain.md`, `tools.md`, `deferred-work.md` (close 1.9h2b2).

**Acceptance Criteria:**
- Given unchanged CONTROLS and the new harness, when the directed vectors run, then `chain-edx` differs only at variant 6, by EDX, and every difference in `chain-all` is listed with its command.
- Given the candidate, when every directed vector runs, then 0 differ with nothing pinned, and `chain-all` reports 383 entered with the same faults on both sides.
- Given the candidate, when `0x10025` is sent through Linkage `+0x44`, then its EDX matches retail's too; initialization's returned EDX is recorded on both sides, before and after.
- Given N=20000, when the old harness runs unchanged CONTROLS and the new harness runs the candidate, then both report 0 differences, with equal random-scenario totals and coverage.
- Given both break rows above, when they run, then each is caught as an EDX difference in a completed run; the rest of the CONTROLS suite, `xcall-edx-back` included, keeps its verdicts.
- Given both builds, when every PE is hashed, then only `CONTROLS.DLL`, its staged copies and the test programs that changed differ; `CHAIN.DLL` is identical.
- Given CHAIN built as PE32 with the retail ABI off, when a probe with native C callbacks runs `chaindiff`'s 20,000 scenario scripts beside retail, then call order, arguments, EAX, list contents and host calls are equal, and the object has no reference to `chain_call`, `chain_ecx` or `chain_edx`. A mutant that does not re-read the count is caught. This proves the 32-bit layout only.
- Given the candidate in the game, when the 74 software flights run, then all match retail.

## Implementation Notes

Implemented 2026-12-21 (Opus 5.6). Evidence is in `/media/steve/Data/openfs98/p19h2b2` (E below); nothing is committed.

### Audit: who reads a register CHAIN leaves

Method: static, over the retail binaries (E`/audit/*.py`, a register-liveness walk on `objdump` output), checked against the registrations and dispatches in `src/`. The sites come from the relocation tables (`recount.py`), not from a disassembly listing: 256 relocated references to CHAIN's import slot in the 34 PEs that import it, each with exactly one call through it: 93 adds, 92 removes, 71 dispatches. The eight normal aircraft models import CHAIN and never reference it; no gauge imports it. Each module's counts were matched to the sites in `src/` (`ident` stands for CONTROLS' 15 list-12 sites, one MAIN line for its six `0x20000` commands, `mdl_crash.c` for the three crash models). Review round 1 corrected this: the first scan read a linear listing and missed one registration. "Passes on" means retail returns the register and nobody reads it. List numbers are in brackets; `eax`/`ebx` is a list chosen at run time.

| Module | Callbacks | Dispatches | A leftover register |
| --- | --- | --- | --- |
| ACONTAIN | none | `20601ba1` [14] | not read |
| ADVDRV | `20611890` [14], `206118f0` [eax], `20611ae0` `20617910` [3], `20615300` [b] | none | not read |
| **ANALYSIS** | `20631277` [c], **`206312ae` [5]**, `2063160a` [e] | none | **list 5 reads ecx** (`20631553`), the dispatch's first argument; already explicit as `a` (Story 1.9d) |
| ATC, LANDME, REALITY, WEATHERM | `206417ff` [3]; `207d10af` [3]; `208b10d2` [1], `208b10ea` [3]; `208f28c9` [3] | none | not read |
| BOOSTER | `20651670` [3], `206517d0` [14] | none | not read |
| CONTROLS | `20671197` [2], `206711cd` [3], `206711e5` [b], `2067a0c0` [1], `2067a3b0` [1, 6], `2067bc70` [eax], `2067bda0` [14] | `2067443f` [c], 15 from `206784a3` to `206786e1` [12] | passes on; ABI-off `controls_xcall` gives ecx = edx = 0 (Story 1.9h2a) |
| Crash models (3) | `221011fe`, `2210120c` in the 182S [f] | none | passes on to G3D `+0x18`, below |
| DEMO | `20691233` [3], `2069124b` [2], `20691b60` [1], `20691c33` [d, 9], `20692014` `206943e0` [c], `20694090` [14] | `206925f8` [14] | not read |
| DYNAMIC | `206a1309` [3], `206a14ca` [4], `206a14f6` [10] | none | not read by a callback; `+0x18` reads ecx, see MAIN |
| FACIL | none | `206b2286` `206b30ae` [14] | not read |
| FE | `206c5ce0` [3] | none | not read (esi is set by `next_booster` on the path that uses it) |
| G3D | `206e48de` [10], `206e4b99` `206f01dc` [1], `206e5500` [5], `206eb55a` `206f462b` [3], `206f01b0` [9], `206f0322` [14], `206f4505` [6] | `206e5abc` [f], in `scene_draw` | passes on. `drain_lists` carries CHAIN's edx into the interpreter (ecx is set to 0x40), but none of the 141 opcode handlers reads an incoming edx, ebx, edi or ecx, nor do MAIN's 15 op-`0x8c` natives read ecx or edx |
| HG2D | `20788238` [1] | `207324df` [14] | not read |
| **MAIN** | `207e1fc0` `207e3e10` `207ebe40` [14], `207e8095` `207f7a20` [1], `207e95ea` `207f9261` [3], `207f7c83` [2], `207f9344` [5] | 28 sites: [2]-[6], [9], [b], [d], [14] and `207ed021` [ebx] | **after `207ed021`, DYNAMIC `+0x18` reads the dispatch's ecx** (DYN-5); already an explicit 0 (Story 1.9e) |
| MPCHAT | `208411a0` [1d], `20841200` [c], `208413c0` [14], `20841400` [b] | none | not read |
| MULTIP | `20851090` `20851220` `20853c10` [14], `20853d20` [10], `20853550` `20853590` `208535f0` `20853630` `20857d00` `20858190` [2], `20853870` [1], `208557f0` [1, 9], `20853e80` [13], `20853ef0` [c], `2085a740` [19] | 7 sites [1d] | `20853d20` below; some return the incoming eax or its top half, which CHAIN overwrites; the native path returns typed C values |
| PANELS | `10009860` [2], `100099d0` [1], `10009a90` [14], `10009b60` [3], `10009be0` [c] | `1000127b` `100023e5` [14] | not read |
| SIM1 | `22001020` [1], `22001040` [5], `22010da0` [14] | none | not read |
| SOUND | `208d1b40` [14], `208d1c30` [12], `208d1ee0` [3] | `208d1ba8` [12] | not read |
| WINDOW | `209012c0` [14] | nine sites: [e], [10], [13], [17]-[1c] | not read. MAIN `+0xa8` is called after [10] and [e] with ecx live, but WINDOW computes it |
| WINMSG | `20911680` [14], `20911770` [2] | `20911874` `2091198f` [14] | not read |

**MULTIP `20853d20`, list 10** (registered at `20853ce6`, removed at `20853d05`; `multip_players_draw_callback`). It reads no incoming eax, ecx or edx: it loads eax first, and ecx before its first import call. Its services do not either: HOST `+0x38` is a jump to `timeGetTime` (entered with CHAIN's edx, ignored), and G3D `+0x38`, ACONTAIN `+0x18` and UTIL `+0x74` are entered with none of the three still CHAIN's and read no register at entry. It returns eax 0, which CHAIN overwrites, and one of three edx values: CHAIN's own when MULTIP's flag `+0x984` is set, `timeGetTime`'s leftover with no players, otherwise the last player's (the player count times 256 if none was drawn, else what its last service call left). CHAIN hands that edx to the next list-10 callback, G3D `206e48de` or DYNAMIC `206a14f6`, neither of which reads it, and then to WINDOW after `20906a94`, which does not read it either.

After every dispatch the leftover ecx and edx were followed through all callers, with call sites also taken from raw bytes (24 lie outside the listing): same result, 71 of 71 not read in the module.

No stop condition: the only two readers are already explicit natively.

### Results

| Check | Result |
| --- | --- |
| New harness, unchanged CONTROLS, directed | `chain-edx` differs only at variant 6 (retail `img+0x8414`, ours `side`); `chain-all` only at command `0x10025`, the same way; `calibrate-44` at both variants. 383 entered on each side |
| New harness, candidate, directed | 0 differ in all ten vectors, nothing pinned; 383 entered; the same three commands fault on both sides (`0x100b0`, `0x100da`, `0x100db`) |
| Initialization's returned edx | retail `img+0x8414`; ours `side+0` before, `img+0x8414` after |
| N=20000 | old harness with unchanged CONTROLS and new harness with the candidate: 0 differ each, every scenario counter equal (`full-base.out`, `full-cand.out`) |
| `controls-breaks` | 87 rows, 84 caught, 3 equivalent (`list-first`, `throttle-floor`, `current-mask`), run in four groups from copies of the frozen tree. Both edx rows caught by their witness, again with the final runner. The 1.9h2b1 queue's private `pilot-drop-edi` is still caught (18 of 24) |
| PE hashes | 301 PEs a side. Beyond the two timestamps and the checksum, `CONTROLS.DLL` and `controlsdiff.exe` differ, and `mdlcrashdiff.exe` and `mdldlldiff.exe` only by the build tree's path compiled into them. `CHAIN.DLL` is equal |
| `chaindiff` | 20,000 scenarios, 0 differ |
| CHAIN, ABI off | probe over the same 20,000 scripts: 0 differ; no reference to `chain_call`, `chain_ecx`, `chain_edx`; the mutant that reads the count once differs in 3 of the first 6 scenarios. PE32 only |
| Lints | retail bugs, break verdicts, break selectors, keep entries, `git diff --check`: pass |
| 74 flights | 73 match, `KENNEDY` differs (2026-12-22, `/media/steve/Data/openfs98/p19h2b2/flights`). It is not from this story: the code before and after gives identical logs in every setup compared. Accepted by the user |
| With 1.10c1 merged | 2026-12-22, `/media/steve/Data/openfs98/land`: directed vectors and N=20000 0 differ; both edx rows caught. Beside 1.10c1's tested build only `CONTROLS.DLL`, `DEMO.DLL` (1.10b3) and `G3D.DLL` (g2o) differ |

**Layout check (review round 1).** `side.hi|<low>` hides a handler that writes the harness's own top half as a constant. The harness was relinked, source unchanged, with `-Wl,--image-base=0x1000000`: the side records move from `0x4b3a00`/`0x4a79a0` to `0x10b3a00`/`0x10a79a0`. The candidate has 0 differ there too, and unchanged CONTROLS the same differences as above. The negative control, `edx = 0x004a0000u | (uint16_t)~DX` in place of `SET_DX(~DX)` in `engine_store`, which the propeller and mixture commands share, passes at the default base (0 differ) and is caught at the other (`chain-edx` 38 and 11 `chain-all` commands).

### Decisions and surprises

- `check_break_verdicts.py` compares each runner's tables with an older commit, so the three changes this spec orders are declared there: `PINNED_VARIANTS` retired, two `WITNESS` entries, `witness_change`. The inherited break tables are still compared whole; the new row is appended.
- **The crash callback's destination is GLOBAL in retail, not CHAIN's edi.** Retail loads edi from its GLOBAL slot before calling G3D `+0x18` (`22101212`); `mdl_crash_entry.S` does not, so ours passes CHAIN's index, as the frozen text says. No reader was found (no opcode handler reads edi; only MAIN's op-`0x8c` natives use the destination, and no aircraft program was found to name one), and the file is left alone as decided. `deferred-work.md` says a native callback should pass GLOBAL.
- **ABI-off calling convention.** With the retail ABI off `stdcall` disappears, so CHAIN calls cdecl. MAIN's `menu_listener`, G3D's `SERVICE` callbacks and MULTIP's naked i386 callbacks still end in `ret $8`. No target links them with this CHAIN; recorded in `deferred-work.md`.
- `calibrate-44` is a tenth vector, small, for the `+0x44` and initialization criteria; `cells` does not compare edx at `+0x44` and its variants had to stay as they were.
- The new vectors are at the end of the table, because a vector's seeds come from its position.
- The 383 entries of `chain-all` are the command table's records. Records without a command (id 0) are entered as `0x10000 + index`, which retail's callback accepts.
- `pilot_capture` was kept in initialized data only to hold the pinned addresses still; with no pins it is an ordinary static.

## Spec Change Log

## Review Triage Log

### Round 1 (2026-12-21, Codex: FIX, 2 findings)

| # | Finding | Verdict | Action |
| --- | --- | --- | --- |
| 1 | The audit misses MULTIP's list-10 callback `20853d20` | medium, valid | A jump table before `20853cd0` put the linear listing out of step and hid the registration: this was the "one unresolved reference". Callback audited through its services: no CHAIN register read. All sites recounted from the relocation tables and matched to `src/`; nothing else was missing |
| 2 | `side.hi` can hide a constant top half | medium, valid, shown | Normalisation kept. Directed vectors repeated with the records in other 64 KiB regions: 0 differ. The negative control passes at the default base and is caught at the other |

No source, test or harness file changed in this round, only this file, `docs/modules/controls.md` and `docs/tools.md`. The N=20000 runs therefore stand: their harness and `CONTROLS.DLL` equal a fresh build but for timestamps and checksum.

Review round 2 (`codereview2/review.md`, 2026-12-21): both findings judged fixed. Two low ones, fixed by the session: the preservation gate now exempts only the `controls_breaks.py` entry of `RETIRED`, not the whole table, and the negative control above is described as it was run.

## Verification

**Commands:**
- `tools/ofs chaindiff-run`; `tools/ofs controlsdiff-run N=20000`; `tools/ofs controls-breaks` -- expected: 0 differ; documented verdicts
- `python3 -B tools/check_retail_bugs.py`, `check_break_verdicts.py`, `check_break_selectors.py`, `check_keep_entries.py`, `git diff --check` -- expected: pass
