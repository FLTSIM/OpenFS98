---
title: 'Cleanup 6e5: raw-dumps lint scans tools/difftest/'
type: 'cleanup'
status: 'done'
created: '2026-12-14'
baseline_commit: '65bb008'
---

# Cleanup 6e5: raw-dumps lint scans tools/difftest/

## Intent

`docs/implementation/deferred-work.md` (about line 18) says: "tools/check_raw_dumps.py only scans src/ and include/;
several harness fixtures in tools/difftest/ (panels_funcs.inc, hg2d_draw_suite.inc, multip_send.inc, g3ddiff.c) hold
long literal runs that may be retail data."

Extend rule (a) of `tools/check_raw_dumps.py` to `tools/difftest/`. Applying today's `is_dump()` to the 231 tracked files there
flags exactly four: `tools/difftest/g3ddiff.c`, `tools/difftest/hg2d_draw_suite.inc`, `tools/difftest/multip_send.inc`
and `tools/difftest/panels_funcs.inc`. Find out, with evidence, whether each one's literal run is retail data or a
hand-made vector, and allowlist all four with that finding in the reason. Then close the deferral.

## The design problem (read before coding)

The allowlist only ever shrinks: a new dump-file entry is accepted only through the "stricter rule:" exception
(`real_stricter`, about line 339; `stricter_ok`, about line 243). One condition of that exception is that HEAD's own
detector does not flag the file: `head_flags(text)` (about line 314) runs HEAD's copy of the rules, which is everything
above the line `# ---- the detector rules end here` (via `rules_flags`, about line 296), on the file's content. These
four files' content *is* flagged by HEAD's `is_dump`. What changes is the set of paths scanned, and that set
lives below the marker (the `(a)` loop: `if f.startswith(("src/", "include/"))`, about line 76), so HEAD's rules
cannot see it.

Make the scanned paths part of the versioned rules:
1. Above the marker, next to `RUN, PER_LINE`, add `SCANNED = ("src/", "include/", "tools/difftest/")` with a
   one-line comment.
2. Use `SCANNED` everywhere the code now spells `("src/", "include/")` for rule (a) and for dump-file entries: the
   `(a)` scan loop, the malformed-entry check (about line 474; update its message), and the stale-entry loop (about
   line 484). Grep for every `"src/", "include/"` and decide each one. List them in the handoff.
3. Change `head_flags` so that it takes the path too, `head_flags(path, text)`. When HEAD's rules define no `SCANNED`,
   use `("src/", "include/")`. If `path` is outside HEAD's scanned set, HEAD did not flag it, so return False.
   Otherwise keep today's content check. Read HEAD's `SCANNED` the same fail-closed way `rules_flags` runs HEAD's rules,
   in a subprocess; for example, extend the driver to print HEAD's `SCANNED` as well. Return None on any failure.
   Update the call in `real_stricter`.
4. Self-test, in the existing `--self-test` block: a file under `tools/difftest/` with a dump is flagged by rule (a);
   the same dump under `tools/other/` is not; and the scope check of `head_flags` returns False for a `tools/difftest/`
   path when HEAD's rules lack `SCANNED`, and runs the content check for a `src/` path. Keep every existing assert.

## Evidence for the four files

For each file, find its longest literal run (the lines `is_dump` matched). Decide whether those values occur in a retail
binary under `orig/` (`orig/FLTSIM98.EXE`, `orig/Modules/*.DLL` and the other files there). Pack the run's values at their
declared width (u8, u16 or u32 little-endian; try the others if unsure) and search for the packed bytes with a short
Python script. Search at least the first 32 bytes, and the whole run when practical. Record in the handoff:
- the file, the line range of the run, its value count and width;
- the search result: the retail file and offset where found, or "not found in any orig/ file at u8/u16/u32";
- the surrounding code's comment or use that says what the values are;
- your classification: `retail data` (found in retail) or `hand-made vector` (not found, and the code shows it is test
  input or expected output).

Do not edit the four files. Do not convert or remove any data. This slice only records and allowlists.

## Allowlist entries

Add four dump-file lines to `tools/raw_dumps_allowed.txt` next to the existing dump-file entries, in the same format:
`tools/difftest/<file>  # stricter rule: tools/difftest scope (cleanup 6e5); <classification>: <one-line evidence>`.
The lint must accept them through the exception. Do not weaken `stricter_ok` or the ratchet.

## Other files

- `tools/check_break_verdicts.py`: its preservation check compares every changed `tools/*.py` with base `ca40f7e`.
  Declare this slice's changes the way the existing "Cleanup 6c" and "Cleanup 6e3" blocks do (about lines 748-754):
  `ADDED['tools/check_raw_dumps.py']` for new module-level names such as `SCANNED`, and
  `CHANGED_FUNCTIONS['tools/check_raw_dumps.py']` for the changed functions (`head_flags` and any others the check
  names). Add nothing else there.
- `docs/tools.md`: the `check_raw_dumps.py` rows (about lines 49 and 441) describe the scope as `src/`/`include/`.
  Add `tools/difftest/` where the scope is described. Change nothing else on those lines.
- `docs/implementation/deferred-work.md`: remove the deferral above (its `source_spec`/`summary`/`evidence` block
  only). Add it to `docs/implementation/deferred-work-resolved.md` in a new section
  `## Resolved by cleanup 6e5 (2026-12-14)`, in the format of the "cleanup 6e4 audit" section, with the four
  classifications in `resolved:`.

## Boundaries

- Edit only: `tools/check_raw_dumps.py`, `tools/raw_dumps_allowed.txt`, `tools/check_break_verdicts.py`, `docs/tools.md`,
  `docs/implementation/deferred-work.md`, `docs/implementation/deferred-work-resolved.md`.
- Never edit files under `tools/difftest/`, `src/`, `orig/` or AGENTS.md.
- No Wine, no builds, no break runs. No git add/commit/push. No rm -rf. No pkill.
- If the exception still rejects the entries after the design above, stop and report the exact message. Do not
  work around it.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e5
python3 -B tools/check_raw_dumps.py; echo "raw dumps rc=$?"
python3 -B tools/check_raw_dumps.py --self-test; echo "raw dumps self-test rc=$?"
python3 -B tools/check_break_verdicts.py 2>&1 | tail -3; echo "verdicts rc=$?"
# control: the scope is real -- drop one new entry and the lint must name it as NEW
cp tools/raw_dumps_allowed.txt /tmp/6e5-allow.bak && grep -v '^tools/difftest/multip_send.inc' /tmp/6e5-allow.bak > tools/raw_dumps_allowed.txt
python3 -B tools/check_raw_dumps.py | grep -E 'NEW raw dump|raw dumps:'; cp /tmp/6e5-allow.bak tools/raw_dumps_allowed.txt && rm /tmp/6e5-allow.bak
git diff --stat
git diff --check && echo diff-check-ok
git status --short
```

Expected:
- raw dumps `rc=0`, with the summary line now counting 6 allowed dump files;
- the self-test `rc=0`;
- `check_break_verdicts: PASS`;
- the control prints `NEW raw dump: tools/difftest/multip_send.inc`, and the allowlist is restored afterwards;
- the diff covers only the six files listed under Boundaries.

Handoff file: `/home/steve/openfs98-verify/cleanup6e5/implementer.md`. It must include the four evidence records,
the list of `("src/", "include/")` sites with what you did at each, and the real verification output.
