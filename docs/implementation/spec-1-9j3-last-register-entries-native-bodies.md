---
title: 'Story 1.9j3: the last register entries get native bodies'
type: 'refactor'
created: '2026-12-22'
status: 'ready-for-dev'
baseline_commit: 'main after 1.9i1 and 1.9g2ab2 land (traced at 7272b5a plus the 19j1 and 19i1 worktrees; main is 6034cc3 since)'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/open-differences.md', '{project-root}/OpenFS98/docs/retail-bugs.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** With the retail ABI off, HELP, VIEWS and the three crash MDLs do not link. MAIN, HG2D, the normal MDLs and three gauges still contain hand-written i386 entries there. Nothing in the repo builds every shipped image with the ABI off, so a new failure would go unnoticed.

One entry is also wrong in today's retail build. Retail's crash models give G3D edi = GLOBAL as the program's destination. Ours pass whatever CHAIN had in edi.

**Approach:** Keep the asm for the retail build under `FS98_RETAIL_ABI`. Give each entry a plain C body for every other build. Commit the ABI-off build of all shipped images as a check, and run the new bodies in a small probe.

Trace: `/media/steve/Data/openfs98/p19j34/trace-j3.md`. The source change there builds all 169 images both ways. Of its new native bodies only HELP's populate has run.

## Boundaries & Constraints

**Always:**
- **Native bodies:**

| entry | with the ABI off |
| --- | --- |
| crash MDL callback | CHAIN's native callback type, `void (a, b)` (`chain.c:40`); calls typed G3D `+0x18` with program, state and GLOBAL |
| crash MDL update, init, detach | the C they already have, bound directly; init and detach do real work |
| crash and normal MDL nop and attach; normal MDL state and detach | plain C; attach stores the header's address, the rest do nothing |
| VIEWS map, zoom | the body with a fixed word (Ask First 2) |
| HELP About populate, init | each its own C entry: the body with a 0x318-byte local (Ask First 3). `helpeventsdiff` calls populate directly |
| MAIN `menu_listener` | CHAIN's type, `void (message, b)`: 0x40 runs `menu_state` |
| MAIN COM tune | a plain call; ATC reads GLOBAL itself |
| MAIN aircraft preview | Ask First 5 |
| turn gauges | PANELS' type for them, `double (uint32_t)`, `FS98_STDCALL` (`pn_fd1`, `panels.c:4058`); the body turns the argument into a pointer; the value is Ask First 4 |
| HG2D deinit | an empty function |

- **`mdl_crash.c`'s own `STDCALL` becomes `FS98_STDCALL`.**
- **Every file that tests `FS98_RETAIL_ABI` includes `retail_abi.h`,** itself or through `abi.h`. Without it the native body wins in the retail build too.
- **Retail images:** all equal the baseline's after masking the PE timestamp, checksum and export timestamp, except the three crash MDLs. Those differ by one instruction, `movl _ImportTable+12, %edi`, and alignment padding, if Ask First 1 is approved.
- **The check** builds every shipped PE with an empty `retail_abi.h`, by the build's own CMake recipes, `-Werror` included; no copied commands.
  - The expected images come from a list kept apart from the recipes: `tools/modules.txt`, the gauge and MDL manifests, SIM1, SIMSUI and the host (169 today). A recipe without a row, or a row without an image, fails.
  - FACIL and SOUND may fail, and only with `FS98_RETAIL_PTR` undeclared as every error. Any other error, a preprocessor error, a missing generated file, or one of the two building, fails.
- Retail bugs VIEW-1, HELP-2 and GAUGE-TURN-EMPTY-RETURN stay kept in the retail build. `docs/retail-bugs.md` says what the native build does.
- Break suites run from a frozen copy. Wine runs use a private prefix. A catch is exit 1 with the harness's own mismatch record.

**Ask First:**
1. **Fix the crash callback's edi in the retail build?** It changes three shipped MDLs. In 1.9g2m you chose to keep and document MAIN's and WINDOW's wrong edi, but there retail's own value was chance; here retail loads it on purpose. No visible fault is known. *Recommendation: yes.* It is one instruction, and a run of the extended harness shows the difference and the fix.
2. **What word do VIEWS' map and zoom get natively,** where retail reads uninitialised stack? *Recommendation: 0.* Map then takes the non-metric branch for a selector no caller sends; zoom takes 0 after text that is not a number.
3. **HELP's Name pointer natively.** Every use of the About descriptor was followed (trace, section 8): nothing reads `+8` after About writes it. *Recommendation: the pointer is valid while populate runs, and the native build then sets `+8` to 0, on return and when a throw leaves populate* (in the cleanup that already destroys its string). Retail's build keeps the dead pointer (HELP-2). Storage that lives longer would serve no reader.
4. **What do the turn gauges return for a selector other than 0 or 1?** Retail returns nothing in st0, so the caller stores the x87's "indefinite" number, given an empty stack and masked exceptions, as in the game. *Recommendation: return that number,* the double `fff80000 00000000`. Only the x87 status flags then differ.
5. **Give the aircraft preview GLOBAL as its destination natively?** This lifts 1.9g2m's decision to capture the caller's edi, and retires its probe row `preview-drop-inherited`. *Recommendation: yes.* The inherited value is an MFC leftover with no meaning, no C build can capture it, and every other MAIN caller passes GLOBAL.
6. **Who owns ADVDRV's four C-runtime thunks?** `advdrv_fmod` (`_CIfmod`), `_asin` (`_CIasin`), `_modf` (`modf`) and `_atan2` (a bare `fpatan`; `advdrv.c:514-541`) are asm in every i386 build, like SIM1's three (`_CIpow`, `_CIasin`, `_CIacos`), and are on no list. They pass values in x87 registers. *Recommendation: Story 4.4 owns both sets;* record it in `deferred-work.md` and in the check's list of allowed asm.
7. **Who owns the hard-coded `stdcall` left in HG2D, SIM1, the gauges, SLEW and the dialogs?** With the ABI off their callers use cdecl, and the stack is off after each call. It does not matter on x64. It does for the native Linux i386 build. *Recommendation: name Story 4.3 in `epics.md` and `deferred-work.md`,* not this slice: it is a calling convention, not a register, and touches over a hundred files. Definitions, declarations and callers change together there. The entries of this slice agree with their callers now.

**Never:**
- Change FACIL's or SOUND's `FS98_RETAIL_PTR` (Story 4.3), or G3D.
- Edit a comparison, baseline or expected value to make a run pass, or weaken a lint.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## Code Map

- `/media/steve/Data/openfs98/p19j34/sketch-j3.diff` -- the full source change, about 110 lines added, 38 removed. `about/unwind.c` ran HELP's native populate with a throw at each of its 13 service calls: 0 bad, and with the clearing taken out 10 bad. `abioff/build.py` was the experiment's builder: it drops `-Werror` and copies some recipes, so the check must not be made from it. `ident.py` compares under the masks.
- `/media/steve/Data/openfs98/p19j34/edi/mdlcrashdiff_edi.c` -- the harness with edi compared at the draw.
- `src/mdl/mdl_crash_entry.S`, `mdl_crash.c:48`, `:163`, `:1075`; `mdl_image.c:11-32`; `mdl_module.c:20-27`.
- `src/views/views_stack.S`, `views_events.c:313`, `:409`; `src/help/help_stack.S`, `help_events.c:398`, `:443`.
- `src/main/main_start.inc:225`, `main.c:107`, `main_aircraft.inc:57-175`; `src/gauges/gauge.h:189`; `src/hg2d/hg2d.c:255`.
- FLIGHTS calls the preview through its own hard `stdcall` type (`flights_internal.h:6`), so MAIN's callback stays `stdcall` on i386 until Ask First 7's owner changes both.
- Break rows that anchor on these texts: `mdl_crash_breaks.py`, `mdl_module_breaks.py:57`, `main_breaks.py` (`list14`, `stop-remove`, `com-ok`), `hg2d_breaks.py:1830`.
- Probe to start from: `/media/steve/Data/openfs98/p19i1/probe/probe.c`.

## Mutation Manifest

| ids | harness |
| --- | --- |
| `callback-edi`: drop the new instruction (only if Ask First 1 is approved) | `mdlcrashdiff` |
| `crash-destination` (the context for GLOBAL), `crash-program` (always the first), `crash-swap`, `crash-attach`, `crash-update` (a no-op), `crash-init` (no registration), `crash-detach` (no removal), `mdl-attach` | ABI-off probe |
| `listener-message` (0x41), `listener-skip` (runs for any message), `com-argument` | ABI-off probe |
| `preview-destination`: the context for GLOBAL. Replaces g2m's `preview-drop-inherited` | ABI-off probe |
| `map-word`, `zoom-word` (0 to 1) | ABI-off probe |
| `about-offset` (publishes the copyright buffer), `about-publish` (publishes nothing), `about-clear` (leaves the pointer), `about-unwind` (clears it on return only) | ABI-off probe |
| `turn-empty` (0 for the NaN), `turn-swap`, `turn-convention` (hard `stdcall`) | ABI-off probe |
| `hg2d-deinit` (writes one image byte) | ABI-off probe |
| `known-failure-builds`, `known-failure-reason`, `new-failure`, `image-missing`, `asm-left` | the build check's self-test |

28 rows, each altering the one thing it names. The unbroken baseline passes in the same runner first.

## Tasks & Acceptance

**Execution:**
- [ ] Harness first: `mdlcrashdiff` compares edi at the draw, and checks retail's and ours against GLOBAL's own address, not only against each other.
  - *Ask First 1 approved:* on the unchanged MDLs it must fail, and with the fix edi is part of "0 differ".
  - *Declined:* the harness checks retail's edi against GLOBAL's address, and that ours is the edi its caller had. That is a known difference: a row in `open-differences.md`, no instruction changes, and all 169 images equal the baseline's.
- [ ] Source as in the sketch.
- [ ] The build check, with its known failures, its allowed asm (Ask First 6) and its self-test. It also fails on any other asm in the preprocessed ABI-off units that names a general register, `ret`, `push` or `pop` outside a compiler operand. Put it among the slow checks.
- [ ] The probe: ABI-off images of the crash and normal MDLs, VIEWS, HELP, MAIN, HG2D and the three gauges, with recording stand-ins that use `FS98_STDCALL`. It calls each entry through its real caller's type (CHAIN's, PANELS', the MDL header's) and checks ESP and the callee-saved registers. One control with `stdcall` stand-ins must fail. Its cases:
  - crash callback: both programs, GLOBAL and the context at different addresses; update with the crash byte 6 and not 6; init twice; detach with the byte above and below 6;
  - `menu_listener`: 0x40 and another message; the preview: GLOBAL and the context distinct;
  - map: each valid selector and one invalid; zoom: a number, and text that is not one;
  - About: at the `set_sims_text` call `+8` holds the Name buffer; after the return 0; through populate and through init; and a throw from each service call: before the publication `+8` is untouched, after it 0, and the string is destroyed once;
  - gauges: selectors 0, 1 and an invalid one, comparing the eight stored bytes;
  - HG2D deinit: image and GLOBAL unchanged.
- [ ] Break rows; refresh the break snapshots if their lints ask.
- [ ] Docs: `retail-bugs.md` (three rows), `open-differences.md`, `tools.md`, `modules/{main,hg2d,gauges}.md`, `deferred-work.md`, `epics.md`.

**Acceptance Criteria:**
- **ABI off:** every shipped image builds except FACIL and SOUND. The probe runs every case above, with 0 bad, and its control fails.
- **Identity** as above.
- **Difftests:** `mdl-crash-diff-run` in both modes with edi checked as in the first task, `mdl-normal-diff-run`, `viewseventsdiff`, `helpeventsdiff`, `allgaugesdiff`: the full documented counts, each MDL's own count and both relocation modes included, 0 differ.
- **Breaks:** all 28 rows caught (27 without `callback-edi`); the 82 crash rows keep their documented result (78 caught, 4 equivalent).
- **Game:** `mdl-crash-game`, the three crash flights, match retail (if Ask First 1 is approved). No other flight is needed: the other images do not change.
- **Lints:** keep entries, arena, retail bugs, divides, ABI headers, break verdicts, break selectors, build wiring.

## Verification

- **Known limits.** The probe runs mingw i386 code, not a native build. The dialogs' native bodies run against stand-ins, not real MFC.
- **Size:** one implementer run. About 110 lines of source, 250 of check, 500 of probe.
- **Order:** after MULTIP (1.9i1) and 1.9g2ab2, so that the asm check needs no G3D exceptions.
