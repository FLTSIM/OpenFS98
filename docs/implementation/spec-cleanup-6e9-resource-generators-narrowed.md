---
title: 'Cleanup 6e9: the four reads-more generators read only resources at build time'
type: 'cleanup'
status: 'in-progress'
created: '2026-12-14'
baseline_commit: '048f3f1'
---

# Cleanup 6e9: the four reads-more generators read only resources at build time

## Intent

Cleanup 6e7 added `tools/check_resource_scripts.py`. It runs each `resource:` generator against the real `orig/` and
against a scrubbed copy, which keeps the PE headers, the resource tree, the export directory range and the base
relocation directory range and fills every other byte with 0xA5. Its baseline is
`resource scripts: 13 resources only, 4 reads more, 0 not runnable standalone`. The four that read more are
`tools/gen_gauges.py`, `tools/gen_simsui_native.py`, `tools/gen_suction_data.py` and `tools/gen_warning_data.py`.
The analysis of each read is in `/home/steve/openfs98-verify/cleanup6e7/implementer.md` (section "reads-more analysis").
Read it first.

Decided (2026-12-14, user): narrow the four, so that their build-time run reads only what the scrub keeps. Move every
other read into a check-only mode. Replace any whole-file pressing pin used at build time with a pin of the scrubbed
view (section 2). Do not relabel the allowlist claims to fit the code.

The extra reads look like asserts, not data copies: the images are committed C. Prove that, script by script (task 1).
If any non-resource byte reaches a build output, stop on that script and record it as a finding. Do not narrow it.

## Design

### 1. Split each script into a build mode and a check mode

- **Build mode (no flag, the existing build recipes)** may read only bytes the scrub keeps: the headers (including the
  section table and the optional header's fields), the resource tree and its data, the export directory range, and the
  base relocation directory's own entries. It may not read the words that relocations point to. It writes exactly the
  same outputs as today, byte for byte.
- **Check mode (`--check`)** keeps every assert that exists today, unchanged in what it proves. It writes nothing under
  `bin/` (it may use a temporary directory). Fail closed exactly as today.
  - `gen_gauges.py` already has `--check` (the full table analysis). Move the build-mode asserts that read more into
    it too: the imports and `.idata` reads, relocation target words, and the whole-file `sha256` comparison against
    `gauges_manifest.json`. Do not change what the existing `--check` analysis proves.
  - `gen_warning_data.py` / `gen_suction_data.py`: `extract()` reads `.data`, its pointer words, and (suction) the two
    clamp doubles at RVA 0x2000. In build mode, keep the export, base, `.data` section header (it is in the headers)
    and bitmap-layout asserts. The `.data` contents, the PANELS import words, the relocation-target walk and the clamp
    bounds go to `--check`. The pointer count (the number of type-3 relocation entries inside `.data`) can stay in
    build mode, but only if it is counted from the relocation directory's entries alone, without reading target words.
    The trailing `retail SHA-256` print reads the whole file: print it only in `--check`.
  - `gen_simsui_native.py`: keep the exports, labels, `.def` and `.res` work in build mode. The raw `.rdata`/`.data`
    image copy, the relocation-target classification and `thunk_import`'s `.text` reads go to `--check`, unless task 1
    shows a build output depends on them. That is a finding: stop and record. Recipe 2 (with objects) is a build step
    too, and the same rule applies.
- **Shared code.** If both modes need the same parsing, keep it in the same file. Add no new module unless two scripts
  share it (section 2's helper is the one exception).

### 2. The build-time pressing pin

Today the build stops on a different pressing because of reads that go away in build mode (for example
`gen_gauges.py`'s whole-file sha256 against the manifest). Replace them with a pin over the scrubbed view:
- Move `scrub_pe()` (and the helpers it needs) from `tools/check_resource_scripts.py` into a new
  `tools/resource_view.py`. Import it back into `check_resource_scripts.py` with no behaviour change; its self-test
  must still pass. Add `view_sha256(path)` = sha256 of `scrub_pe(file bytes)`.
- New committed file `tools/resource_pins.txt`, one line per retail file the four scripts read:
  `<path under orig/> <view sha256>`. Generate it once with a `--write-pins` option on `tools/resource_view.py`
  (sorted, deterministic), from the reference `orig/`.
- In build mode, each of the four scripts checks every retail file it reads against its pin first. On a mismatch it
  fails with `<path>: resource view differs from tools/resource_pins.txt (another pressing?)`. A missing pin line also
  fails.
- The pin reads only kept bytes, so `check_resource_scripts.py`'s scrubbed run hashes the same.

### 3. Where check mode runs

- `gen_gauges.py --check` already runs in `tools/ofs gauges-tables-check` (`cmake/targets.cmake`).
- Add `python3 -B tools/gen_warning_data.py --check`, `python3 -B tools/gen_suction_data.py --check` and
  `python3 -B tools/gen_simsui_native.py --check` to one new target, `resource-layout-check`, with a one-line comment,
  next to `gauges-tables-check`. Then add `python3 -B tools/check_resource_scripts.py` as that target's last command.
- `docs/tools.md`: add the new target's row, and update the `check_resource_scripts.py` row's baseline.

## Tasks

1. **Prove first (no edits yet).** For each of the four, run its build recipe(s) in a scratch tree against a scrubbed
   `orig/` with its non-resource asserts disabled. Use a scratch copy of the script with the assert lines removed;
   never edit the worktree for this. Compare the outputs with a real-`orig/` run. Identical means no non-resource byte
   reaches an output. Record the result per script in the handoff. A differing output stops that script.
   - For `gen_simsui_native.py` recipe 2, the objects already exist in the worktree's `bin/simsui-native/*.o` (the
     orchestrator built it). Copy them into the scratch tree.
2. Do sections 1 to 3.
3. **Identity.** The orchestrator built the worktree at the baseline and saved
   `/home/steve/openfs98-verify/cleanup6e9/bin-before.sha256`, with sha256 of every file under `bin/` except
   `*.stamp`, in the format `sha256sum` prints from inside `bin/`. After your edits, rebuild the worktree once with
   `cmake --build build/win32-retail -j $(nproc)`, write `bin-after.sha256` the same way, and diff the two. Expected: no
   differences. Any difference is a regression to fix, unless it is a file that only records a timestamp; justify it.
4. Run `python3 -B tools/check_resource_scripts.py`. Expected: `resource scripts: 17 resources only, 0 reads more, 0 not
   runnable standalone`, rc 0. Also run the three new `--check` modes and `gen_gauges.py --check`, all rc 0.
5. **Mutation checks**, in scratch copies:
   - Flip one byte inside `.data` of a scratch copy of `orig/Gauges/737WARNG.GAU`. The build mode of
     `gen_warning_data.py` passes and `--check` fails.
   - Flip one byte inside a bitmap resource. The build mode fails on the pin.
   - Do the same pair for SIMSUI (`orig/SIMSUI.DLL` or wherever the script reads it) and for one CD gauge read by
     `gen_gauges.py`.
6. **Docs.**
   - `tools/raw_dumps_allowed.txt`: rewrite the four `resource:` reasons to say what build mode reads (bitmaps or
     resources by type and id, exports, header layout, resource-view pin; checks in `--check`). These four lines and,
     if the lint asks, an `oracle:resource_view.py` line are the only allowlist edits.
   - `docs/implementation/deferred-work.md`: the Story 1.4 entry whose summary starts "Story 1.4's \"only resources from
     orig/ at build time\"" moves to `docs/implementation/deferred-work-resolved.md` under
     `## Resolved by cleanup 6e9 (2026-12-14)`, in the format of the 6e6 section, with the 17/17 summary line as
     evidence. Do this only if task 4 gives 17/17.
7. Run `python3 -B tools/check_raw_dumps.py` and `python3 -B tools/check_break_verdicts.py`. Declare only what they ask
   for, in a `# Cleanup 6e9` block.

## Boundaries

- Edit only: `tools/gen_gauges.py`, `tools/gen_simsui_native.py`, `tools/gen_suction_data.py`,
  `tools/gen_warning_data.py`, `tools/check_resource_scripts.py`, new `tools/resource_view.py`, new
  `tools/resource_pins.txt`, `cmake/targets.cmake` (the new target only), `tools/raw_dumps_allowed.txt` (as in task 6),
  `docs/tools.md`, `docs/implementation/deferred-work.md`, `docs/implementation/deferred-work-resolved.md`, and
  `tools/check_break_verdicts.py` (only if the lint asks).
- Never edit `src/`, `include/`, `orig/`, `src/gauges/gauges_manifest.json`, `tools/data_images.txt`,
  `tools/dialogmap.py`, any other generator, or AGENTS.md. Never write through the `orig` symlink; mutation copies
  live in your temporary directories.
- One worktree rebuild (task 3); it writes only `build/` and `bin/`, which are ignored. Other runs go in scratch trees.
- No Wine, no `tools/ofs` targets, no break runs. No git add/commit/push, no git stash, no `rm -rf` outside your own
  temporary directories, no pkill. Do not touch `~/.wine`, `~/openfs98-verify/wine.lock` or
  `~/openfs98-verify/private-leases/`.

## Verification

```bash
cd /home/steve/source/OpenFS98-cl6e9
python3 -B tools/check_resource_scripts.py --self-test; echo "self-test rc=$?"
python3 -B tools/check_resource_scripts.py; echo "check rc=$?"
for s in gen_warning_data gen_suction_data gen_simsui_native gen_gauges; do python3 -B tools/$s.py --check >/dev/null; echo "$s --check rc=$?"; done
diff /home/steve/openfs98-verify/cleanup6e9/bin-before.sha256 /home/steve/openfs98-verify/cleanup6e9/bin-after.sha256 && echo identity-ok
python3 -B tools/check_raw_dumps.py | tail -1
python3 -B tools/check_break_verdicts.py 2>&1 | tail -1
git diff --stat; git status --short
git diff --check && echo diff-check-ok
```

Expected: self-test rc 0; `17 resources only, 0 reads more, 0 not runnable standalone`, rc 0; four `--check` rc 0;
identity-ok; both lints pass; only Boundary files changed (plus the untracked `orig` symlink).

Handoff file: `/home/steve/openfs98-verify/cleanup6e9/implementer.md`. Include the task 1 per-script proof, what
moved to `--check` per script (file:line), the mutation results, and the real verification output.
