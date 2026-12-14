---
title: 'Cleanup 6e1: raw-dumps allowlist entries for five scripts'
type: 'cleanup'
status: 'done'
created: '2026-12-13'
baseline_commit: '5d505d7'
---

# Cleanup 6e1: raw-dumps allowlist entries for five scripts

## Intent

`python3 -B tools/check_raw_dumps.py` exits 1 on main (5d505d7) with five lines of the form
`script reads orig/ and needs exactly one of gen:/resource:/oracle: in the allowlist: NAME []`
for `build_gauges.py`, `g3d_breaks.py`, `host_breaks.py`, `main_breaks.py` and `options_breaks.py`.
Give each of the five scripts exactly one correct allowlist entry so the lint exits 0. Change nothing else.

## Boundaries

- Edit only `tools/raw_dumps_allowed.txt`. No other file changes. Never edit `tools/check_raw_dumps.py`.
- Entry format: one line `<kind>:<script>  # <reason>`, like the existing lines. Kinds, from
  `docs/implementation/spec-1-4b-generators-reading-orig-and-world-tables.md` (lines 23-26):
  - `gen:` feeds module data into a build. New `gen:` entries are forbidden by the lint's ratchet.
  - `resource:` reads only resources by type and id, or export tables by name.
  - `oracle:` reads retail only to build test oracles, fixtures, staging copies or orientation output,
    never data compiled into one of our modules.
- The lint decides "reads orig/" from the CMake command line or from any `tools/` module the script
  imports transitively (`reads_orig` and `tools_imports` in `tools/check_raw_dumps.py`, lines 91-105).
  For each script, find the exact place that makes it count: the command or the imported module and line.
- If a script would honestly need `gen:` (its orig/ read feeds data compiled into one of our modules),
  STOP and report it. Do not add it and do not pick another kind to make the lint pass.
- Put each new line next to similar entries (break runners near other break-runner `oracle:` lines).
- No git add/commit/push. Don't edit AGENTS.md. No Wine. No rm -rf.

## Tasks

1. For each of the five scripts, write down in the handoff: what makes the lint see an orig/ read
   (file:line), what that read is used for, and the kind you chose with a one-line reason.
2. Add the five lines to `tools/raw_dumps_allowed.txt`.
3. Run the Verification below and paste its real output into the handoff.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e1
python3 -B tools/check_raw_dumps.py; echo "rc=$?"
git diff --stat
git diff --check && echo diff-check-ok
git status --short
```

Expected: the lint prints no `needs exactly one` line and `rc=0`. The diff is
`tools/raw_dumps_allowed.txt` only, with 5 added lines and no removed lines.
`git status --short` shows that file, this spec and `orig` only.

Handoff file: `/home/steve/openfs98-verify/cleanup6e1/implementer.md`.
