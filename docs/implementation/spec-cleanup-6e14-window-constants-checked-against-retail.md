---
title: 'Cleanup 6e14: gen_window_data.py checks the typed C constants against retail'
type: 'chore'
created: '2026-12-18'
status: 'done'
route: 'oneshot'
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** `tools/gen_window_data.py` asserts retail WINDOW's masks, zero block and pitch/zoom words against its own Python literals. The same constants are typed C in `src/window/window.c` (`text_constants`, included in the built DLL), and nothing checks that C against retail, so a later edit of the typed constants could drift from retail unnoticed — the only remaining oracles are the s14 whole-DLL identity and `windowdiff`.

**Approach:** Extend the generator to parse the `text_constants` initializer in `src/window/window.c` and assert the 22 masks, the zero block and the pitch/zoom words equal the retail values read from `orig/Modules/WINDOW.DLL`. The generator runs in WINDOW's build step (`cmake/steps/all.cmake`), so a drifted edit fails the build. Move the deferred-work.md entry to deferred-work-resolved.md with evidence.

</frozen-after-approval>

## Implementation Notes

- `tools/gen_window_data.py` gains an optional third argument (the window.c path,
  default `src/window/window.c` resolved from the script's own location, so it works
  from any cwd). It parses the `text_constants` initializer between `} text_constants = {`
  and the `window_text_tail.inc` include, strips `/* */` comments, matches the fixed shape
  `{ 22 masks }, { zero }, pitch, zoom,` and compares the parsed values (hex or decimal)
  against the retail values read from the DLL — not against the script's own literals.
  The retail-vs-literal asserts stay; the new asserts are C-vs-retail.
- Fails loudly (exit 1, named message) on: missing initializer, missing include,
  changed shape, mask drift, zero block not a single 0, pitch/zoom drift. The check runs
  before the output file is written, so a failure leaves no partial tail.
- CMake wiring: the WINDOW step's DEPENDS already include `src/window/window.c` (a token
  of the gcc command), so editing the typed constants re-runs the step and the new check.
- Verification: happy path exits 0 with `bin/window/window_text_tail.inc` byte-identical
  to the pre-change output (sha256 71172c7ea6b33820b3adcfbb125de914c0a46717d89942d1626f0dc1c89638ec);
  five mutants (mask drift, pitch drift, zero-block drift, removed zero block, renamed
  initializer) each exit 1 with the named message; `cmake --build build/win32-retail
  --target ofs_all_step_25` rebuilt `bin/WINDOW.DLL` end to end with the identical tail
  and its `check_data_image --hash WINDOW` passing.
- Docs: the deferred-work.md entry moved to deferred-work-resolved.md under
  "Resolved by cleanup 6e14"; `docs/modules/window.md` updated to say the generator also
  checks the typed constants against retail.

## Review Triage Log

- Blind Hunter layer skipped: this runtime cannot launch reviewer subagents; replaced by
  a structured adversarial self-review of the diff (no findings below were accepted).
- "Shape regex requires a trailing comma after the zoom word": false — C requires that
  comma because the tail group follows; without it the assert fires loudly.
- "Comment stripping handles only /* */ comments": false — a `//` comment in the
  initializer region fails the shape assert loudly; strictness is the design.
- "`int(v, 0)` on a C octal literal (e.g. `007`) raises an uncaught ValueError":
  low/false — still a loud non-zero exit, and octal constants are implausible in this
  file; rejected.
- "Zero-block check rejects `{ 0, 0 }`": false — strict by design, the message names the
  problem.
- "Check could leave a partial output file": false — the checks run before the write.
