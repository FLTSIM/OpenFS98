---
title: 'Cleanup 6a: data-image guards for folded constants, HG2D tail tables and .rdata objects'
type: 'chore'
status: 'done'
created: '2026-12-10'
baseline_commit: '8536e5c6cceb1f1ad26dc18d5511a7039171ad38'
route: 'dispatch'
review_loop_iteration: 0
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem** — Resolve these three `docs/implementation/deferred-work.md` summaries.

> Guard ADVDRV's 96 typed `.rdata` doubles (`advdrv_rdata` in `src/advdrv/advdrv.c`), SOUND's `sound_consts.inc` and NUMERIC's `fs98_numeric_rdata` (seven bit patterns, indices 0 and 3 read; slice 12) against later edits. gcc folds them into our literal pool, so no `rdata=` window exists. A retail-side check could parse the pool and compare it with retail's `.rdata`, with a per-build hash of the parsed values.

> Guard `src/hg2d/hg2d_projective_tables.inc`, the tail tables from retail's `.text` whose words are retail code addresses, with a check against retail's `.text` at the addresses its header lists, and a per-build hash.

> `rdata=` and `switch=` windows in `tools/data_images.txt` name no object: they are content searches (unique, inside one section, relocation-checked), so which C object holds each `.rdata` range or switch table is not proven (4b covered the `.data` image, `tail=` and `bound=`).

**Approach** — Extend the manifest checker and its existing post-link `--hash` calls. Compare source values for folded constants and linked bytes for resident tables.

## Boundaries & Constraints

**Always** — Keep retail reads in the oracle path and hash our inputs or linked windows at build time. Accept digest refreshes only through a passing retail comparison. Missing ownership, malformed inputs, wrong extents and relocation overlaps are hard errors even with `UPDATE=1`. Report module and table, with the offending offset or extent when known.

**Never** — Expand into `cset=` install proof, MAIN G3D command-block typing or HG2D `U8` typing. Keep retail files read-only. Use no Wine.

## I/O & Edge-Case Matrix

| Input | Expected result | Failure |
|---|---|---|
| Canonical values and valid ownership | Retail bytes and build digests agree | Name the table on mismatch |
| Comment edit or equal value spelling | Same digest | Reject unsupported syntax or missing/extra entries |
| Correct bytes elsewhere, wrong owner or extent | Read only the declared object window | Hard error for the named object |

**Decided (2026-12-10, user):** HOST's 0x200-byte `.rdata` window: accept a linked anchor only if it names the existing copy WinMain uses and the strict byte-identity gate still holds; otherwise keep HOST's current unique linked-byte check as an explicit, documented exception and record its ownership proof as a deferred entry.

**Decided (2026-12-10, user):** Checkpoint 1 approved as written (about 1,730 tokens). A Claude Sonnet agent implements; Codex reviews.

</frozen-after-approval>

## Code Map

- Extend `tools/check_data_image.py` and `tools/data_images.txt`. Reuse the COFF extent helpers, `include/fs98/image_end.h` and the post-link hooks in `cmake/steps/all.cmake`. Put an inline marker in a retained function if the helper adds an unwind entry.

## Tasks & Acceptance

- [ ] **Folded constants.** Parse the actual declarations and macros with a narrow grammar. Pin names, counts and offsets. Reject conditional or duplicate definitions and unsupported syntax. Canonicalize to little-endian binary64 or integer bits, preserving signed zero and exact bit patterns. Compare 96 ADVDRV doubles at RVA `0x9000`, seven NUMERIC words at `0x5010`, and 45 SOUND doubles from `0x5000` plus `K_D6FE0` in `.data` at `0x6fe0`. The digest covers all 149 source values, including unused ones. Emitted operands would need separate instruction-site checks. The identity gate covers linked bytes for this change.
- [ ] **HG2D.** Pin all 12 array names, shapes and ordered row VAs per the [window map](spec-cleanup-6a-windows.md). Read 72 file-backed `.text` spans at the preferred base and compare their raw words to the linked arrays. Accept the CD's 2,352 `HIGHLOW` relocations and reject any linked overlap. Hash each array with its ordered span map.
- [ ] **Linked owners.** Bind each `rdata=` window and MULTIP's `switch=` by module, retail RVA and length. Enforce the pinned [window map](spec-cleanup-6a-windows.md) even when bytes match elsewhere. Check COFF start/end, section, size, slice and relocations before reading at the anchor. Preserve switch reconstruction and check padding. Select the 95 gauge markers from manifest coverage. Keep the other 25 folded away.
- [ ] **HOST.** Verify any anchor against the existing `WinMain` copy and the strict gate. The inspected copy reads 0x200 bytes at `0x4302a744`. The ordinary inline marker emits a separate object and changes instructions. If an anchor fails either check, retain the unique linked-byte check and record the ownership exception in `deferred-work.md`.
- [ ] **Checker modes.** Validate structure before content and reject missing or stale new digests with `UPDATE` unset. `--orig` compares ordered source records and linked bytes against retail and may refresh a digest under update only after that row passes. `--hash` checks the same records and windows without retail. Preserve gauge/MDL batches and retry behavior. Under `UPDATE=1`, digest-only warnings age the output and return 0 for a single pair or 3 for a batch. Structural errors still return 1. Prove a manifest change in marker selection makes the inner gauge builder recompile affected gauges.
- [ ] Extend `--self-test` for the matrix and update rules. After verification, update `docs/tools.md` and move resolved entries to `deferred-work-resolved.md`.

## Implementation Notes

## Spec Change Log

## Review Triage Log

Codex review 2026-12-10 (`~/openfs98-verify/cleanup6/review.out`); all routed **patch** to the implementer's fix round.

| # | Finding | Verdict | Evidence |
|---|---|---|---|
| 1 | fold= parser accepts a changed effective macro (`K(va) * 2.0`, conditional include via comment, `#undef`/redefine) | medium | `check_data_image.py:497,521`; reviewer reproduced. |
| 2 | Deleting a manifest field drops its guard | medium | CONTROLS slice, MULTIP `switch=`, 737ADI `rdata=` removal passes (`:1143,1397`). |
| 3 | HG2D tails pass with retail `.text` pointer past EOF | medium | Header-trusting bounds, empty slice accepted (`:616`). |
| 4 | Scratch identity comparator weaker than 4b's gate | medium | Omitted range not checked disjoint; alias rules too loose (`work/compare_builds.py:62,73,105`); 4b helper has no implementation anywhere. |
| 5 | Malformed digest treated as stale | low | `fold=advdrv:garbage` under UPDATE=1 (`:1274`). |
| 6 | Self-test lost HOST ambiguous-match negative | low | `:1928,2459`. |

## Verification

- Build baseline then candidate at the same scratch source path, with separate build dirs and saved outputs. Run `env -u UPDATE CMAKE_BUILD_PARALLEL_LEVEL=2 nice -n 19 cmake --build … --target data-images -j 2`. This builds `openfs98` and both test gauges.
- Apply 4b's `pehash_norm.digest_strict` and `decode_symbols` to the complete build, including HOST, SIM1, gauges and MDLs. A scratch equivalent must follow the [same rules](spec-cleanup-6a-windows.md). Require identical section/export bytes and overlays, with only enumerated local end aliases in the symbol diff.
- Require exit 0 from both checker modes on fresh builds with current digests and `UPDATE` unset. The retail summary must retain 161 images, 106 windows and one switch and report 149 folded values and 12 HG2D arrays.
- Require exit 1 and a named diagnostic in both modes for a same-width edit in each protected table or window. Use scratch binary mutations for exhaustive linked coverage and representative source rebuilds for wiring. Cover an unread NUMERIC index, unequal swaps, padding-only edits and a wrong owner or shifted slice with identical bytes elsewhere. Equal spellings and equal-entry swaps must pass.

**Results (2026-12-10).** After the fix round, in the scratch tree (fresh sequential builds at one path, `nice -n 19 -j 2`): `check_data_image.py --orig` and the self-test pass (161 images, 106 windows, 1 switch, 149 folded constants, 12 HG2D tail arrays; 296 self-test cases). The scratch identity comparator, strengthened per review, finds 182 PEs identical apart from 117 local `_end` aliases and 189 objects byte-identical. HOST's window keeps its unique linked-byte check as the documented exception (deferred entry). No Wine.

