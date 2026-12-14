---
title: 'Cleanup 6e4: audit three break-runner deferrals against HEAD'
type: 'cleanup'
status: 'done'
created: '2026-12-13'
baseline_commit: '54a2396'
---

# Cleanup 6e4: audit three break-runner deferrals against HEAD

## Intent

Three entries in `docs/implementation/deferred-work.md` were filed by the Codex review of Story 1.8g
(2026-11-25). Cleanups 5a-5c (commit ca40f7e, 2026-12-10: strict break verdicts, selector validation,
`cmake_verify` summaries and status) appear to have resolved much of them, but the entries were never updated.
Audit every sub-item against HEAD without running Wine. Move what is resolved to
`docs/implementation/deferred-work-resolved.md` with evidence, and keep only what is still open, with fresh evidence.

The three entries (find them with `grep -n`):

- **E1** (about line 179): "WORLD weather and wareas runners (frozen predicates, kept in slice 6b0) accept the
  `UI DIFFER ownership` retail-side guard as a caught break. Retail-side and fixture failures need a distinct exit
  status from a real diff..."
- **E2** (about line 183): "`cmake_verify`'s break verdict should check the runner's summary line and its exit
  status together, and handle WORLD's `N/N detected` form (and FLIGHTS' `N/N caught`)."
- **E3** (about line 191), four sub-items:
  - E3a `flights_breaks.py` with a mistyped case name selects no case and reports 0/0 caught with exit 0;
  - E3b the `world-priority-breaks` target does not forward SUITE;
  - E3c `mpdialog_ui_breaks.py` evaluates every anchor even when one mutant is requested;
  - E3d the weather, time and copy native runners copy a prebuilt baseline DLL into every case that no compile uses.

## Boundaries

- Edit only `docs/implementation/deferred-work.md` and `docs/implementation/deferred-work-resolved.md`.
  No code changes. If a sub-item is still open, record it; do not fix it.
- No Wine, no builds, no break runs, no `tools/ofs` targets. Allowed evidence: reading code (`grep -n`, `sed -n`),
  `git log -S`/`git log -G`/`git show --stat`, `python3 -B tools/cmake_verify.py --self-test`,
  `python3 -B tools/check_break_verdicts.py`, and `--check-selection` mode, e.g.
  `python3 -B tools/flights_breaks.py --check-selection 5 nosuchcase` (exits 2 without running anything;
  `--check-selection` is `break_select.CHECK`).
- A sub-item counts as resolved only with concrete evidence: a file:line in HEAD showing the behaviour, plus a
  command's real output where one exists. "Looks fixed" is not enough. When unsure, keep it open and say why.
- For each resolved sub-item, name the commit that resolved it (`git log -S'<distinctive text>' --oneline`), and the
  spec if the commit added one.
- Preserve every other entry byte for byte. Keep the files' existing formats:
  - deferred-work.md: `- source_spec:` / `summary:` / `evidence:` blocks;
  - deferred-work-resolved.md: add a section `## Resolved by cleanup 6e4 audit (2026-12-13)` at the end, with one
    block per resolved entry or sub-item in the same `source_spec` / `summary: RESOLVED by ...` / `evidence` /
    `resolved:` form as the existing "Resolved by spec-cleanup-6c" section.
- If an entry is partly resolved, split it: the resolved part moves, and the open part stays in deferred-work.md
  as a shorter entry with `evidence:` updated to "audit 2026-12-13" plus file:line.
- No git add/commit/push. Don't edit AGENTS.md. No rm -rf. No pkill.

## Tasks

1. For E1, E2 and E3a-E3d, record in the handoff: the verdict (resolved / still open / partly), the HEAD file:line
   evidence, any command and its real output, and the resolving commit.
2. Edit the two docs.
3. Run the Verification and paste real output into the handoff.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e4
python3 -B tools/cmake_verify.py --self-test; echo "cmake_verify self-test rc=$?"
python3 -B tools/flights_breaks.py --check-selection 5 nosuchcase; echo "flights mistyped rc=$?"
git diff --stat
git diff --check && echo diff-check-ok
git diff -U0 docs/implementation/deferred-work.md | grep '^[-+]' | grep -v '^[-+][-+]' | head -60
git status --short
```

Expected: the self-test rc=0; flights rc=2 with an `unknown selection 'nosuchcase'` message; the diff touches only the
two docs; `git diff --check` clean. The deferred-work.md diff removes or shortens only E1, E2 and E3 lines.
`git status --short` shows the two docs, this spec and `orig` only.

Handoff file: `/home/steve/openfs98-verify/cleanup6e4/implementer.md`.
