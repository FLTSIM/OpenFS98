---
title: 'Cleanup 6e2: module-flags lint ignores scripts that only name gcc'
type: 'cleanup'
status: 'done'
created: '2026-12-13'
baseline_commit: '5d505d7'
---

# Cleanup 6e2: module-flags lint ignores scripts that only name gcc

## Intent

`sh tools/check_module_flags.sh` exits 1 on main (5d505d7):

```text
Python gcc site without module_flags:
tools/check_break_selectors.py
tools/check_codegen_overrides.py
tools/private_workers.py
```

Line 10 of the lint flags every `tools/*.py` that contains the text `mingw32-gcc` but not `module_flags`.
These three only *name* the compiler. None of them runs it to build module code:
- `tools/private_workers.py:836` lists it in a prerequisite check (`shutil.which`);
- `tools/check_codegen_overrides.py:25` holds the name in `GCC` to scan build recipes for it;
- `tools/check_break_selectors.py:8,76` names it in a docstring and in a list of logging shims.

Add a small, explicit exemption list to the lint for scripts that name gcc without compiling with it,
so the lint exits 0. A new Python script that does compile with gcc and lacks `module_flags` must
still fail.

## Boundaries

- Edit only `tools/check_module_flags.sh`. No other file changes.
- POSIX `sh`, matching the file's style. Keep lines 5-9 and 12-13 byte-identical.
- The exemption is a list of exact paths, each with a one-line `#` reason, in the lint itself, e.g. a
  variable `named_only="tools/check_break_selectors.py tools/check_codegen_overrides.py tools/private_workers.py"`
  removed from `$nopy` before the check. Filter by exact whole path, never by substring or pattern.
- Before adding each path, confirm in the handoff (file:line) that the script never runs gcc: no
  `subprocess`, `os.system` or similar call whose argv starts with the gcc name or `GCC`. If one does
  run gcc, STOP and report; do not exempt it.
- Update the comment on line 2 only if needed to mention the exemption, in one short clause.
- No git add/commit/push. Don't edit AGENTS.md. No Wine. No rm -rf.

## Tasks

1. For each of the three scripts, record in the handoff every `mingw32-gcc`/`GCC` occurrence (file:line)
   and why it is a name only.
2. Add the exemption to `tools/check_module_flags.sh`.
3. Run the Verification below and paste its real output into the handoff.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e2
sh tools/check_module_flags.sh; echo "rc=$?"
# negative: a new script that compiles with gcc and lacks module_flags must still fail
t=$(mktemp -d) && cp -a tools cmake CMakeLists.txt "$t"/ && \
  printf 'import subprocess\nsubprocess.run(["i686-w64-mingw32-gcc", "-c", "x.c"])\n' > "$t/tools/zz_new_site.py" && \
  (sh "$t/tools/check_module_flags.sh"; echo "negative rc=$?") ; rm -r "$t"
git diff --stat
git diff --check && echo diff-check-ok
git status --short
```

Expected:
- the first run prints `module flags: every site takes OFS_MODULE_FLAGS` and `rc=0`;
- the negative run prints `Python gcc site without module_flags:` then `tools/zz_new_site.py` only,
  and `negative rc=1`;
- the diff is `tools/check_module_flags.sh` only;
- `git status --short` shows that file, this spec and `orig` only.

Handoff file: `/home/steve/openfs98-verify/cleanup6e2/implementer.md`.
