---
title: 'Cleanup 6c: MAIN G3D command blocks'
type: 'refactor'
status: 'done'
created: '2026-12-11'
baseline_commit: 'abe6653cfa68e34af85786ec122831029c95e5fc'
route: 'dispatch'
review_loop_iteration: 0
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

Type the first bullet of the deferred MAIN image entry as G3D instructions. Use the Story 1.4 slice 14 representation and re-parse in `tools/check_data_image.py`. Preserve the linked MAIN image and require the baseline and candidate `bin/` trees to match under the step 2 comparator, which checks `.log` and `.stamp` files by path only. [Deferred work](../../source/OpenFS98-cl6c/docs/implementation/deferred-work.md#L64) · [Story 1.4 slice 14](../../source/OpenFS98-cl6c/docs/implementation/spec-1-4n-g3d-data-strict-mixed.md)

## Boundaries & Constraints

- The byte span is MAIN image **`[+0x2384,+0x3500)`**, 0x117c bytes (4,476). On the reference CD this is VA `[0x20802384,0x20803500)`, RVA `[0x22384,0x23500)`, file offset `[0x1fd84,0x20f00)`. The deferred endpoints `+0x2386` and `+0x34fa` are the first and last four-byte native operands. The span starts with the opcode at `+0x2384` and ends after the return at `+0x34fe`. The independently submitted stream at `+0x3500` stays outside the edit.
- Edit the MAIN initializer, extend the existing checker and self-test, and update the relevant documentation. Keep the radio retuning records, dialog descriptors, runtime code, pointer tables, manifest, hashes and build recipes as they are. Use the reference CD read-only. All acceptance runs are Wine-free. Leave changes unstaged and uncommitted.
- Use the existing integer macros and G3D's `OP(x)` and `W(x)` definitions, both aliases of `U16(x)`, with matching `#undef`s. Keep the byte-array initializer and existing little-endian layout.

## I/O & Edge-Case Matrix

| Input | Required result |
|---|---|
| Canonical source | 686 instruction lines reconstruct 4,156 command bytes. Nine data lines and implicit zero fill complete the 4,476-byte initializer span. |
| Same-size one-byte edit at `+0x239a` | Exit 1, `MAIN G3D +0x239a: byte mismatch (expected 0x00, got 0x01)` |
| Remove the last operand word of `0x3a` at `+0x2394` | Exit 1, `MAIN G3D +0x2394: OP(0x3a) is 10 bytes, the opcode table's rule gives 12` |
| Drop the final return line at `+0x34fe` | Exit 1, `MAIN G3D +0x34fe: OP() lines stop here, expected end +0x3500` |

**Decided (2026-12-11, user):** Checkpoint 1 approved. Qwen4-35B on the Strata server implements through a headless Claude Code run (`~/openfs98-verify/strata-claude.sh`) in `~/source/OpenFS98-cl6c` from baseline abe6653. The three legacy lints that already fail at abe6653 (`check_raw_dumps.py`, `check_module_flags.sh`, `check_modules_ofs.py`) pass this slice only with exactly their existing diagnostics. Their repairs are tracked as a separate deferred-work entry, not fixed here.

</frozen-after-approval>

## Code Map

- `src/main/main_image.inc` initializes the whole `main_image` object in `src/main/main.c`. `native_pointers[]` in `src/main/main_natives.inc:778–832` lists 53 operand cells. `main_install` replaces those cells at attach. `src/main/main_situation.inc` retains the retail callback addresses. `src/main/main_pointers.inc` lists the data pointers zeroed in the initializer.
- `src/g3d/g3d_image.inc` supplies the initializer notation. `src/g3d/g3d.c` supplies the opcode handlers and `next_instruction_body` (Linkage `+0x64`). The table is at G3D image `+0x4220`, with the length dword at `+0x4224 + 8*opcode`.
- `tools/check_data_image.py` already has `load`, `read_rva`, `targets`, `parse_ptrs`, `inc_lines`, `INC_SIZES`, `opcode_length`, `bytecode_problems` and `bytecode_cases`. G3D's current re-parse checks three regions with those helpers. MAIN has its own pinned ranges and relocation handling in the same checker and self-test path.

## Verified block map

All numbers below are hex image offsets. Ranges are half-open. Read the table as static reachability through G3D instructions, taking both arms of data-dependent branches. Follow `0x0d` only to its signed 16-bit target, `0x23` and `0x3b` to their target and continuation, and `0x24`, `0x39`, `0x3a`, `0x4c` to fall-through and the alternate target. Each relative target is the opcode address plus the signed word at instruction `+2`. `0x22` ends the current invocation. `0x8c` resumes six bytes later after the native call. Its nested G3D calls are listed separately below. These rules come from the G3D handlers. The checker uses the resulting fixed intervals and the existing length decoder.

### Native operand cells

The following table gives the complete in-span coverage for each seed before following the native callbacks into separate G3D submissions. Shared instructions occur once in the initializer.

| Operand cell | Opcode start | Reachable in-span ranges |
|---|---|---|
| `2386` | `2384` | `2384-238c` |
| `23aa` | `23a8` | `23a8-23b0` |
| `23ce` | `23cc` | `23cc-23d4` |
| `23f2` | `23f0` | `23f0-23f8` |
| `243c` | `243a` | `243a-248a`, `24a6-257c`, `2626-2632`, `298e-29f0` |
| `2466` | `2464` | `2464-246c` |
| `24a8` | `24a6` | `24a6-257c` |
| `24ce` | `24cc` | `24cc-257c` |
| `262c` | `262a` | `262a-2632` |
| `2674` | `2672` | `248a-24a6`, `257c-2626`, `262a-2632`, `2672-26a2` |
| `2692` | `2690` | `248a-24a6`, `257c-2626`, `2690-26a2` |
| `269c` | `269a` | `269a-26a2` |
| `26e4` | `26e2` | `246c-248a`, `24a6-257c`, `262a-2632`, `26e2-2712` |
| `2702` | `2700` | `246c-248a`, `24a6-257c`, `2700-2712` |
| `270c` | `270a` | `270a-2712` |
| `2716` | `2714` | `246c-248a`, `24a6-257c`, `262a-2632`, `2714-27b0` |
| `278e` | `278c` | `246c-248a`, `24a6-257c`, `262a-2632`, `278c-27b0` |
| `27f4` | `27f2` | `246c-248a`, `24a6-257c`, `27f2-2834`, `298e-29f0` |
| `2812` | `2810` | `246c-248a`, `24a6-257c`, `2810-2828` |
| `281c` | `281a` | `281a-2828` |
| `2822` | `2820` | `2820-2828` |
| `282e` | `282c` | `282c-2834` |
| `2876` | `2874` | `246c-248a`, `24a6-257c`, `282c-2834`, `2874-28a4` |
| `2894` | `2892` | `246c-248a`, `24a6-257c`, `2892-28a4` |
| `289e` | `289c` | `289c-28a4` |
| `28e8` | `28e6` | `246c-248a`, `24a6-257c`, `28e6-291c`, `298e-29f0` |
| `290a` | `2908` | `2908-2910` |
| `2916` | `2914` | `2914-291c` |
| `295e` | `295c` | `248a-24a6`, `257c-2626`, `282c-2834`, `295c-298c` |
| `297c` | `297a` | `248a-24a6`, `257c-2626`, `297a-298c` |
| `2986` | `2984` | `2984-298c` |
| `2990` | `298e` | `298e-29f0` |
| `29ca` | `29c8` | `29c8-29d0` |
| `29ea` | `29e8` | `29e8-29f0` |
| `307c` | `307a` | `307a-3120` |
| `3088` | `3086` | `3086-308e` |
| `313a` | `3138` | `3138-3146` |
| `3160` | `315e` | `315e-316c` |
| `3186` | `3184` | `3184-3192` |
| `31ac` | `31aa` | `31aa-31b8` |
| `31d2` | `31d0` | `31d0-31de` |
| `31f8` | `31f6` | `31f6-3204` |
| `321e` | `321c` | `321c-322a` |
| `3244` | `3242` | `3242-3250` |
| `326a` | `3268` | `3268-3276` |
| `3290` | `328e` | `328e-329c` |
| `32b6` | `32b4` | `32b4-32c2` |
| `32dc` | `32da` | `32da-32e8` |
| `3302` | `3300` | `3300-330e` |
| `3328` | `3326` | `3326-3334` |
| `334e` | `334c` | `334c-335a` |
| `3374` | `3372` | `3372-3380` |
| `34fa` | `34f8` | `34f8-3500` |

These seeds alone cover 318 instructions and 1,500 bytes. The 16 `native_7bc2` cells at `313a + 0x26*i` (`i = 0..15`) sit inside the puff models. They reach their local returns. The preceding object tests can reach the shared return at `311e` via `311a`.

### Model entries, nested calls, and shared code

| Entry or source | Reachable in-span ranges or rule |
|---|---|
| `2368` (outside span, first cloud model of `main_clouds.inc`) | `2384–238c`, `248a–24a6`, `257c–2626`, `262a–26a2` |
| `238c` | `238c–23b0`, `246c–248a`, `24a6–257c`, `262a–2632`, `26a2–2712` |
| `23b0` | `23b0–23d4`, `248a–24a6`, `257c–2626`, `282c–2834`, `291c–298c` |
| `23d4` | `23d4–23f8`, `246c–248a`, `24a6–257c`, `282c–28a4` |
| `23f8` | `23f8–248a`, `24a6–257c`, `2626–2632`, `298e–29f0` |
| `2712` | `246c–248a`, `24a6–257c`, `262a–2632`, `2712–27b0` |
| `27b0` | `246c–248a`, `24a6–257c`, `27b0–2834`, `298e–29f0` |
| `28a4` | `246c–248a`, `24a6–257c`, `28a4–291c`, `298e–29f0` |
| `298c` | `298c–29f0` |
| `29f0` | `29f0–2a3c` |
| `2a3c`, `2a8e` | `2a3c–2a8e` plus the shared return `2de0–2de2`, and `2a8e–2de2`, respectively. `native_889c` at cell `262c` and `native_88e2` at cells `282e`, `2916` can submit either from `tiles_draw` and `tile_draw`. |
| `2de2` | `2de2–2ea4`. Conditional arms use the shared return at `2e5a` and the drawing tail at `2e8e`. |
| `2ea4` | `2ea4–2eb6`. Palette instruction and return. |
| `P = 2eba + 0x1c*i`, `i = 0..15` | The first pointer of each pair in `main_pointers.inc` slots `208e + 8*i`. For every pair, `[P,P+0x1c)` plus `307a–3120`. The final `0x0d`, at `3076`, jumps four bytes to the same tail. |
| `P = 3120 + 0x26*i`, `i = 0..15` | The second pointer of each pair at `2092 + 8*i`. `[P,P+0x26)` plus `311a–3120`. |
| `34bc` | `34bc–3500`. `native_73d7` and `native_73fb` can reach it through `faces_draw` and `clouds_9d57`. The `0x4c` at `34c2` branches to the `0x8c` at `34f8`; the other arm draws points and returns at `34f6`. |
| `3500` (outside span) | `3500–35d0` (49 instructions). The same two cloud callbacks can submit it from the face draw routine. It is a separate entry after the final return and stays in its existing representation. |

The external relative targets from within the span are `233c` (calls at `23a0`, `23c4`, `23e8`, then an external jump to `210e`), `210e` (calls at `2748`, `2a32`), `22ca` (call at `2a36`), and `22f6` (return reached by alternate branches at `2394`, `23b8`, `23dc`, `29f8`). The external ranges are `210e–22ca`, `22ca–22f8`, and `233c–2368`. The cloud layer's setup can also submit the external models `22f8–231a` and `231a–233c` from `main_clouds.inc` (four instructions each). The initializer fence applies to all of these edges. Keep their offsets and the branch operands intact.

### Source layout and gaps

| Interval | Layout |
|---|---|
| `2384–2eb6` | 508 `OP()` lines, 2,866 bytes |
| `2eb6–2eba` | One `AT(0x2eb6) U32(0x00004000),` line. Puff grid span read by `puffs_scatter`. |
| `2eba–3380` | 172 `OP()` lines, 1,222 bytes. `337e` is the final return. |
| `3380–3402` | 130 implicit zero bytes. This begins with the 16 puff flags at `3380` and includes cloud face state. The zero at `3380` is data. |
| `3402–3412` | Four existing `U32(0x00000000)` lines at `3402`, `3406`, `340a`, `340e`, with the existing pointer comments. Retail targets `33c6`, `33de`, `33ea`, `33f6`. |
| `3412–3468` | 86 implicit zero bytes of cloud face state. |
| `3468–3474` | Two data lines for the divisor at `3468` and the existing eight bytes at `346c`. |
| `3474–349c` | 40 implicit zero bytes of cloud face state. |
| `349c–34bc` | Two existing rows of four `U32` values each, the cloud face colour lookup. |
| `34bc–3500` | Six `OP()` lines, 68 bytes. |

In `3468–3474`, `AT(0x3468) U32(0x00000003),` emits four bytes and the next line emits `U32(0x55555555), U32(0x00000000),` over `346c–3474`, replacing the former `STR8("UUUU")` with the same bytes. The nine explicit data lines plus the 686 `OP()` lines give **695 initializer payload lines** in the span. Comments and blank lines are separate.

Retain the `U32(0x02b20023),` ending at `2384` before the first new line. Resume the original suffix with `AT(0x3500) U32(0x69000052),` and the rest of that line's existing values. The seven required in-span designators, in order, are `AT(0x2384)`, `AT(0x2eb6)`, `AT(0x2eba)`, `AT(0x3402)`, `AT(0x3468)`, `AT(0x349c)` and `AT(0x34bc)`. Place each at the start of the first payload line of its command interval or data run. Reject any additional in-span designator. Put each opcode, even a long variable instruction, on a single line. Write each ordinary operand as `W(0xhhhh)` in little-endian word order, including the bytes of texture and palette names inside their instructions. Keep each `0x8c` raw address as `U32(0xhhhhhhhh)` at instruction `+2` and each `0x89` data pointer as a zero `U32` there with the existing target comment. The last `0x89`, at `34bc`, targets `33b0`. The other 55 target `22ca`. The four pointer dwords in the gap are separate from the 56 `0x89` operands.

The mutation fixtures use the source lines below. At `+0x2394`, write the instruction with the spacing shown. Leading spaces or tabs are allowed. Keep the line free of comments.

```c
OP(0x3a), W(0xff62), W(0x0000), W(0x0000), W(0x0000), W(0xf7fe),
```

At `+0x34fe`, allow spaces or tabs around `OP(0x22),` and put the end marker on the very next line, at column 1 with no trailing whitespace.

```c
OP(0x22),
/* MAIN G3D span end */
```

### Opcode lengths

The table lists the raw G3D length dword, the decoded byte length and the number of instructions in scope. For variable lengths use `opcode_length` as-is. Its signed low word is the base, its next byte is signed `at`, and its top byte is signed `mul`. A nonzero `mul` adds `((le16(instruction + at) * mul + 1) & ~1)` in 32-bit arithmetic. The table's special `0x15` rule is already implemented and there is no such instruction in this span.

| Opcode | G3D length dword | Length in bytes | Lines |
|---|---|---|---:|
| `0x05` | `0x00000002` | 2 | 31 |
| `0x08` | `0x00000002` | 2 | 32 |
| `0x09` | `0x00000002` | 2 | 2 |
| `0x0c` | `0x00000002` | 2 | 2 |
| `0x0d` | `0x00000004` | 4 | 26 |
| `0x0f` | `0x00000004` | 4 | 32 |
| `0x10` | `0x00000004` | 4 | 114 |
| `0x12` | `0x00000004` | 4 | 2 |
| `0x13` | `0x00000004` | 4 | 6 |
| `0x14` | `0x00000004` | 4 | 3 |
| `0x17` | `0x00000004` | 4 | 16 |
| `0x18` | `0x00000018` | 24 | 10 |
| `0x19` | `0x00000010` | 16 | 1 |
| `0x1a` | `0x06040006` | `6 + round_even(6 * le16(+4))` → 30, 36, 42 | 12 |
| `0x1e` | `0x00000004` | 4 | 11 |
| `0x20` | `0x0602000e` | `14 + round_even(6 * le16(+2))` → 38 | 2 |
| `0x22` | `0x00000002` | 2 | 48 |
| `0x23` | `0x00000004` | 4 | 20 |
| `0x24` | `0x0000000a` | 10 | 9 |
| `0x26` | `0x00000006` | 6 | 28 |
| `0x30` | `0x00000004` | 4 | 10 |
| `0x39` | `0x00000008` | 8 | 22 |
| `0x3a` | `0x0000000c` | 12 | 4 |
| `0x3b` | `0x00000006` | 6 | 1 |
| `0x48` | `0x00000004` | 4 | 11 |
| `0x4c` | `0x00000010` | 16 | 44 |
| `0x4d` | `0x00000006` | 6 | 9 |
| `0x4f` | `0x00000006` | 6 | 2 |
| `0x52` | `0x00000004` | 4 | 11 |
| `0x76` | `0x00000002` | 2 | 42 |
| `0x81` | `0x00000004` | 4 | 4 |
| `0x89` | `0x00000006` | 6 | 56 |
| `0x8c` | `0x00000006` | 6 | 53 |
| `0x8d` | `0x00000006` | 6 | 10 |

For these two rows, `round_even(x) = (x + 1) & ~1`. There are 34 distinct opcodes.

## Tasks & Acceptance

- [ ] Rewrite the three instruction intervals using the byte layout above. Add exact delimiter comments `/* MAIN G3D span begin */` and `/* MAIN G3D span end */` immediately inside the two span boundaries, before the first new `AT()` and after the last return. Give each range a short descriptive comment. Update the initializer's header to mention the new macros and typed command ranges.
- [ ] Extract a shared G3D length-table reader from `bytecode_problems`. Reuse `load`, `read_rva`, `targets`, `inc_lines`, `INC_SIZES` and `opcode_length`. Add `main_bytecode_problems(orig, text)` returning a list of named diagnostics, with an empty list on success. Load the MAIN and G3D DLLs below `orig/Modules`. Keep the existing G3D checks and fixtures. Pin the three MAIN ranges and their counts in the checker. No new generator, manifest field, executable, build target, or runtime decoder.
- [ ] Require one ordered begin/end marker pair. Before validating the grammar, strip `/* ... */` and `//` comments from the text between the markers. Replace each comment with a space plus one newline for each newline in the comment, so tokens stay separated and physical lines never join. Check each nonblank stripped line in full for an optional leading `AT()` followed by comma-terminated literal value macros. Enforce exactly the seven `AT()` positions above. Pass that same stripped text to `inc_lines`. Use the existing token sizing and little-endian encoding. Reject operands outside their declared widths. For command groups require one leading `OP()` per physical line and no continuation lines. Require `W()` operands except for the single `U32()` after `0x89` or `0x8c`. Compare each source line's byte count against `opcode_length` before checking the next line. Enforce ordered, contiguous coverage of each pinned command interval and the exact typed data runs above. Reject out-of-span writes, overlaps, and `OP()` in the gaps. The zero gaps fill the reconstruction explicitly via a zero-initialized buffer. Check the final cursors of the command intervals before checking the pinned instruction counts or comparing bytes. For a premature end, report `MAIN G3D +0x{cursor:04x}: OP() lines stop here, expected end +0x{end:04x}` first.
- [ ] Use `parse_ptrs("src/main/main_pointers.inc")` to select the in-span `MAIN_DATA_POINTER` rows. Check that each is a retail HIGHLOW slot and its raw retail dword equals MAIN's image VA plus the declared target. Require precisely the 56 `0x89` dwords and the four listed gap slots, each written as `U32(0)`. Require the other 53 relocations to be the raw `0x8c` dwords at exactly the operand cells in the table, with each retail target inside MAIN's `.text`. Compare reconstructed bytes to CD bytes after replacing only those 60 verified data-pointer dwords with zero in the expected buffer. This covers every byte, including implicit zero fill, and keeps all 53 code operands exact. The SHA-256 of the raw CD span is `ef159b940cb6305efd2c42dcae36048413f59286d5ddb6fffeb57dae248aff8a`. The expected source span is `b0049e0b728ac25ca3c345c95d605f923709f2964974f7f3df74e22652d71982`. Use the byte comparison and its first differing offset as the test, with these digests as recorded evidence.
- [ ] Add four cases to the existing self-test path and leave the existing 296 in place. Use the canonical source plus the exact three in-memory edits below. Assert that the first diagnostic matches the matrix for each mutation. The source re-parse runs with `--orig … --self-test` through `tools/ofs data-images`. The existing MAIN manifest row still verifies the whole `main_image` object at `off=0x0 len=0x2ee00`, its mixed relocation policy and pointer list, and the separate text tail. MAIN's existing post-link `--hash` checks the linked image and digests independently of the source re-parse. Per cleanup 4b/6a, verify artifact identity separately, including decoded PE symbols with zero new aliases. A digest refresh would invalidate the slice's acceptance.
- [ ] In `docs/tools.md`, describe the MAIN re-parse and update the data-images example to 300 cases and the observed summary below. In `deferred-work.md`, remove just the G3D bullet and its stale evidence about the linear parse. Preserve the two other bullets and their labeling note. Record the first bullet as resolved in `deferred-work-resolved.md`. Leave implementation results in the handoff.

## Verification

Paste each command block's output and exit status into the handoff, including the three expected mutant failures and the baseline lint failures. Run all acceptance blocks and lint commands in order in one Bash session with `set -euo pipefail` in effect throughout. Steps 2–4 reuse the variables set in step 1. The scratch source path is held constant for the two builds.

### 1. Clean baseline and candidate builds

Run this after the candidate edits are complete. The build runs `data-images` and the build-only `difftests` target, so the comparison includes both application and harness outputs.

```bash
set -euo pipefail
src=/home/steve/source/OpenFS98-cl6c
base=abe6653cfa68e34af85786ec122831029c95e5fc
test "$(git -C "$src" rev-parse HEAD)" = "$base"
git -C "$src" diff --exit-code "$base" -- tools/data_images.txt src/main/main_natives.inc src/main/main_pointers.inc src/main/main_situation.inc cmake
printf 'baseline %s, manifest, bindings and recipes match\n' "$base"
proof=$(mktemp -d "$HOME/openfs98-verify/cleanup6c/verify.XXXXXX")
mkdir "$proof/source"
git -C "$src" archive "$base" | tar -x -C "$proof/source"
cp -as "$(realpath "$src/orig")" "$proof/source/orig"
cd "$proof/source"
light_build() { env -u UPDATE CMAKE_BUILD_PARALLEL_LEVEL=2 nice -n 19 "$@"; }
for side in baseline candidate; do
  if [ "$side" = candidate ]; then
    for f in src/main/main_image.inc tools/check_data_image.py docs/tools.md docs/implementation/deferred-work.md docs/implementation/deferred-work-resolved.md; do
      cp "$src/$f" "$f"
    done
  fi
  light_build cmake -S . -B "build-$side" -G 'Unix Makefiles' -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/win32-retail.cmake |& tee "$proof/configure-$side.log"
  light_build cmake --build "build-$side" --target data-images difftests -j 2 |& tee "$proof/build-$side.log"
  mv bin "$proof/bin-$side"
  printf '%s build exit=0\n' "$side"
done
mv "$proof/bin-candidate" bin
printf 'proof directory %s\n' "$proof"
```

Expected exit 0. Both configurations print `-- Configuring done` and `-- Generating done`, both builds print `Built target data-images` and `Built target difftests`, and the wrapper prints `baseline build exit=0` and `candidate build exit=0`. The baseline ends its data-images summary with `self-test passed (296 cases)`. The candidate uses exactly the summary in step 3 with `300 cases`.

### 2. Strict identity

Use the already reviewed 6a comparator. The 4b helper directory cited in the spec is unavailable here. The 6a comparator has the required strict PE body and decoded-symbol comparisons, plus raw comparison of objects. Its original path and one-sided marker/alias exceptions are specific to 6a. The invocation below points it at this scratch checkout, sets an empty expected-alias map, and compares the existing `rdata_marker` files on both sides as ordinary products. It retains the 6a exclusions for log and timestamp stamp payloads, whose paths must still match. It does not change the PE or COFF comparison algorithms.

```bash
cd "$proof/source"
python3 -B - "$HOME/openfs98-verify/cleanup6/work/compare_builds.py" "$proof/bin-baseline" "$PWD/bin" <<'PY' | tee "$proof/identity.log"
import hashlib
from pathlib import Path
import sys

script, baseline, candidate = sys.argv[1:]
old_gate = Path(script).read_bytes()
assert hashlib.sha256(old_gate).hexdigest() == "48ee128b88bb34d032d917cf2ae8af1095d3561539db065162a6ad919ed262ad"
text = old_gate.decode()
root = str(Path.cwd())
text = text.replace("'/home/steve/source/OpenFS98-cl6/tools'", repr(root + "/tools"), 1)
text = text.replace("'/home/steve/openfs98-verify/cleanup6/src'", repr(root), 1)
a, b = text.index("windowed ="), text.index("def symbols(")
text = text[:a] + "EXPECT = {}\n\n" + text[b:]
text = text.replace("files_b = [f for f in files_b if not f.endswith('rdata_marker')]\n", "", 1)
text = text.replace("('.log', '.stamp', 'rdata_marker')", "('.log', '.stamp')", 1)
for tree in (baseline, candidate):
    assert (Path(tree) / "MAIN.DLL").is_file()
sys.argv = [script, baseline, candidate]
try:
    exec(compile(text, script, "exec"), {"__name__": "__main__"})
except SystemExit as result:
    if result.code != 0:
        raise
print("strict identity: MAIN.DLL and bin/ trees match under the comparator")
PY
```

Expected exit 0 and these two lines:

```text
compared 303 PEs (0 new end aliases), 191 objects, 598 other files; 0 problems
strict identity: MAIN.DLL and bin/ trees match under the comparator
```

The comparator requires the same relative file paths in both `bin/` trees. It checks the 131 `.log` and 2 `.stamp` files by path only. For PEs, it compares bytes with the PE and export timestamps, checksum, and COFF symbol pointer and count masked and the trailing COFF symbol and string tables omitted. It compares decoded symbols separately as a multiset, with `.file` values normalized to zero and zero new end aliases allowed. It compares objects and all remaining files, including `rdata_marker` files, byte for byte. Any path difference or mismatch under these rules fails.

### 3. Manifest and data-images integration

```bash
cd "$proof/source"
env -u UPDATE CMAKE_BUILD_PARALLEL_LEVEL=2 OFS_BUILD="$PWD/build-candidate" nice -n 19 tools/ofs data-images |& tee "$proof/data-images.log"
env -u UPDATE python3 -B tools/check_data_image.py --hash MAIN bin/MAIN.DLL
cmp tools/data_images.txt <(git -C "$src" show "$base:tools/data_images.txt")
printf 'MAIN hash and manifest exit=0\n'
```

Expected exit 0. The full data-images line is:

```text
data-images: 161 .data images identical (1587303 bytes, 9105 relocated), 106 .rdata ranges identical (18159 bytes), 1 switch tables, 1 tail windows (49005 bytes), 130 pointer lists (5931 entries), 1 raw pointer lists (295 rows), 1 bound images (2129 rows), 149 folded constants, 12 HG2D tail arrays, self-test passed (300 cases)
```

The standalone MAIN hash and `cmp` are silent on success. The wrapper prints `MAIN hash and manifest exit=0`.

### 4. Re-parse and negative cases

The verification driver below calls the same function as the integrated self-test. The edits affect only a Python string. Print the diagnostics and each result's exit status even when the negative behaves as expected.

```bash
cd "$proof/source"
run_reparse() {
  env -u UPDATE python3 -B - "$1" <<'PY'
from pathlib import Path
import re
import sys

sys.path.insert(0, "tools")
import check_data_image as checker

case = sys.argv[1]
source = Path("src/main/main_image.inc").read_text()
if case in {"one-byte", "wrong-length"}:
    literal = "OP(0x3a), W(0xff62), W(0x0000), W(0x0000), W(0x0000), W(0xf7fe),"
    assert source.count(literal) == 1
    if case == "one-byte":
        replacement = literal.replace("W(0x0000), W(0x0000)", "W(0x0000), W(0x0001)", 1)
    else:
        replacement = literal.removesuffix(" W(0xf7fe),")
    source = source.replace(literal, replacement, 1)
elif case == "dropped-line":
    source, n = re.subn(
        r"(?m)^[ \t]*OP\(0x22\),[ \t]*\n(?=/\* MAIN G3D span end \*/$)",
        "", source,
    )
    assert n == 1
else:
    assert case == "canonical"

problems = checker.main_bytecode_problems("orig", source)
if problems:
    print(problems[0])
    sys.exit(1)
print("MAIN G3D re-parse: 686 OP() lines, 4156 command bytes, 4476 span bytes match")
PY
}
run_reparse canonical
printf 'canonical exit=0\n'
for case in one-byte wrong-length dropped-line; do
  case "$case" in
    one-byte) expected="MAIN G3D +0x239a: byte mismatch (expected 0x00, got 0x01)" ;;
    wrong-length) expected="MAIN G3D +0x2394: OP(0x3a) is 10 bytes, the opcode table's rule gives 12" ;;
    dropped-line) expected="MAIN G3D +0x34fe: OP() lines stop here, expected end +0x3500" ;;
  esac
  rc=0
  message=$(run_reparse "$case" 2>&1) || rc=$?
  printf '%s\n%s exit=%s\n' "$message" "$case" "$rc"
  test "$rc" = 1
  test "$message" = "$expected"
done
```

Expected block exit 0 with the following output:

```text
MAIN G3D re-parse: 686 OP() lines, 4156 command bytes, 4476 span bytes match
canonical exit=0
MAIN G3D +0x239a: byte mismatch (expected 0x00, got 0x01)
one-byte exit=1
MAIN G3D +0x2394: OP(0x3a) is 10 bytes, the opcode table's rule gives 12
wrong-length exit=1
MAIN G3D +0x34fe: OP() lines stop here, expected end +0x3500
dropped-line exit=1
```

### 5. Lints and patch hygiene

Run the following from the actual Git checkout to keep the linters' prior-table comparisons active.

| Command | Expected exit and output |
|---|---|
| `cd /home/steve/source/OpenFS98-cl6c && python3 -B tools/check_arena.py` | 0, `arena lint: 21 files allowlisted, 50 casts, 27 defines left (reverse casts: 18)` |
| `cd /home/steve/source/OpenFS98-cl6c && python3 -B tools/check_codegen_overrides.py` | 0, `codegen overrides: 22 rows, 279 compile commands, ok` |
| `cd /home/steve/source/OpenFS98-cl6c && python3 -B tools/check_div_asm.py` | 0, `div lint: 1 allowlisted sites, no other divide` |
| `cd /home/steve/source/OpenFS98-cl6c && python3 -B tools/check_keep_entries.py` | 0, `keep lint: 46 entries (41 c, 4 c-asm, 1 thunk-out, 0 thunk-in), 1 thunks, all as tabled` |
| `cd /home/steve/source/OpenFS98-cl6c && python3 -B tools/check_retail_bugs.py` | 0, `retail bugs: 337 entries, 329 marked, 8 no longer apply` |
| `cd /home/steve/source/OpenFS98-cl6c && python3 -B tools/check_abi_headers.py` | 0, `abi headers: one FS98_STDCALL, contract types clean, probes pass on mingw i686, gcc -m32 and gcc` |
| `cd /home/steve/source/OpenFS98-cl6c && python3 -B tools/check_raw_dumps.py` | 1 on baseline. Exactly three `script reads orig/ and needs exactly one of gen:/resource:/oracle: in the allowlist: NAME []` lines, for `build_gauges.py`, `g3d_breaks.py` and `main_breaks.py`, in that order. |
| `cd /home/steve/source/OpenFS98-cl6c && python3 -B tools/check_modules_ofs.py` | 1 on baseline. Exactly two fixture errors, `error: ofs: two targets and VARs: exit 2, shim saw []` (then expected argv with a temporary path) and `error: ofs: unknown target: exit 2 (want 7)` with `break_select: unknown target 'alpha' (not named in cmake/)`. Summary `modules/ofs: 114 golden answers, FAIL`. |
| `cd /home/steve/source/OpenFS98-cl6c && sh tools/check_module_flags.sh` | 1 on baseline. `Python gcc site without module_flags:` followed by `tools/check_break_selectors.py` and `tools/check_codegen_overrides.py` on separate lines. |
| `git -C /home/steve/source/OpenFS98-cl6c diff --check` | 0, no output. |
| `git -C /home/steve/source/OpenFS98-cl6c diff --name-only abe6653` | 0, only `docs/implementation/deferred-work-resolved.md`, `docs/implementation/deferred-work.md`, `docs/tools.md`, `src/main/main_image.inc`, `tools/check_data_image.py`, one path per line in that order. |
| `git -C /home/steve/source/OpenFS98-cl6c diff --cached --exit-code` | 0, no output. |

Run each of the three baseline-failing commands in a conditional in the same Bash session, for example `rc=0; ( command ) || rc=$?`, then record its output and require `test "$rc" -eq 1`. Their messages above are the allowed baseline output. Any new diagnostic fails acceptance.

## Open Questions

- The three legacy lint commands in step 5 already fail at `abe6653`. This draft accepts exactly their existing diagnostics. If a green run of those three is required, should their repairs be tracked separately before approving this slice?

## Implementation Notes

Draft evidence: the CD-derived instruction and data lines were serialized with the existing G3D token widths in a scratch copy and compared to the verified CD span. Host-compiling the scratch initializer and the unchanged initializer produced identical 0x2ee00-byte arrays with SHA-256 `2e37e4a9421f0194b554f95da4618500975ed0aa645b387d3c44fb44d8c690f6`. This evidence is for the draft's byte map. The clean `abe6653` scratch build passed `data-images` and `difftests` under the prescribed limits. Running the adapted comparator against that saved inventory verified the output format and counts in step 2. Candidate acceptance still requires the two-sided comparison and the re-parse and mutant checks above.

## Spec Change Log

## Review Triage Log

**2026-12-11 — `spec-review.out`.** Resolved all three findings. Pinned the two mutation lines and made the final-cursor diagnostic precede the count check. Specified newline-preserving comment stripping, reuse of the stripped text, and exactly seven in-span designators. Required one strict Bash session with Unix Makefiles and aligned the identity gate with the comparator, including the path-only `.log` and `.stamp` files.

Read-only verification used the checkout's parsing helpers, the reference CD, and the scratch initializer. An in-memory check reproduced the canonical and three mutant results and confirmed that stripping a multiline comment preserves the operand line break. The combined Bash blocks passed syntax checking. The saved baseline confirmed the generator, target messages, and comparator counts.

**2026-12-13 — code review (`~/openfs98-verify/cleanup6c/review.out`, verdict FIX).** All five findings patched by Claude:
1. One-pass comment scan with C precedence; line splices rejected.
2. Markers must stand on their own lines; an `AT()` outside them that writes into the span is rejected.
3. An oversized operand is reported, not encoded.
4. Nine data-row starts pinned; the three command ranges got their descriptive comments.
5. The self-test count was fixed to 300 with the rerun logged.
Six review mutants now fail (`review-mutants.log`). Re-verification `verify-1-4-r2.log` passes every pinned output.
