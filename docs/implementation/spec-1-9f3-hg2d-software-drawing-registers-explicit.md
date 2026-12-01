---
title: 'Story 1.9, slice f3: HG2D''s software drawing registers become explicit'
type: 'refactor'
created: '2026-11-29'
status: 'done'
baseline_commit: '6ec6e2929d25a429e087f19efa4a27699b5046d6'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9f2-hg2d-device-registers-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** HG2D's software rasterisers are bound through asm wrappers that save the caller's eax, ecx and edx, let the C body overwrite them, and hand them back. Native builds bind these wrappers too. Two paths also read the machine stack pointer into image state:
- **Matrix and projective spans:** `polygon_close` (`hg2d_fill.inc:265`) snapshots entry ESP into the global `hg2d_polygon_entry_sp`. The spans then publish it, minus a depth, into image `+0x4164` (`hg2d_projective.inc:237`, `hg2d_matrix.inc:232-250`).
- **Optimized affine:** it publishes `ADDRESS(registers) + 32 - (flat ? 44 : 40)` into image `+0x5e04` (`hg2d_affine.inc:83`). That rebuilds its entry ESP from the wrapper's save area.

**Approach:** Codex traced 55 external retail calls (`~/openfs98-verify/p19f3/plan-final.txt`). The slice follows 1.9f2's contract.
- **Live outputs:** two outputs have retail readers.
  - Software `+0x44`'s ecx high half, the clipper's Y that the wrapper restores, is read by G3D `206f1a10` (opcode `0x27`).
  - PANELS `1000d150` reads its own ebx (1), which must survive the active `+0x4c` close.

  Every other output is unread, or forwarded through callers whose outer use is not closed. No rasteriser chooses pixels or edges from an incoming register.
- **Entry ESP becomes an explicit parameter:** `S` is ESP at a public entry, with the return address at `[S]`.

  | Path | `entry_sp` passed | Published word |
  |---|---|---|
  | Direct `+0x40` | its `S` | `+0x4164` |
  | Active `+0x4c` | its `S` to the affine body | `+0x5e04` = `S - 40`, or `S - 44` for a flat span |
  | The `+0x4c` and `+0x54` fallbacks | the outer `S - 28` (after five saves, one push and the call) | as for `+0x40` |

  - Active `+0x54` takes no stack argument.
  - In matrix spans, `+0x4164` is `P - 64`, or `P - 68` for a flat span, where `P` is plain close's `entry_sp`. Plane spans publish `P - depth`, using the walker and scanner depths (`hg2d_fill.inc:115,132,149,164,193`).
- **HG2D-5:** `+0x54` reads 32 shade rows from `+0x4e00`. Row 16, bytes 4-7, is `+0x5e04`, so an optimized `+0x4c` followed by `+0x54` can draw with retail's stack address.

## Boundaries & Constraints

**Always:**
- **Base:** implementation starts from 1.9f2's commit, set as `baseline_commit` then. It keeps 1.9f1's and 1.9f2's contracts.
- **`src/hg2d/` — the 17 Linkage cells in scope:**

  | Slot | Name | Args | Wrapper site |
  |---|---|---|---|
  | `+0x1c`, `+0x20` | `draw_point`, `draw_nop` | 3 | `hg2d_draw.inc:385-399` |
  | `+0x2c`, `+0x30` | `draw_horizontal`, `draw_vertical` | 4 | `hg2d_draw.inc:385-399` |
  | `+0x34`, `+0x38`, `+0x3c` | `draw_line`, `draw_fixed_line`, `draw_frame` | 5 | `hg2d_draw.inc:385-399` |
  | `+0x40` | `polygon_close` | 1 | `hg2d_fill.inc:265` |
  | `+0x44` | `polygon_vertex` | 4 | `hg2d_polygon.inc:80` |
  | `+0x48` | `textured_vertex` | 6 | `hg2d_textured.inc:80-84` |
  | `+0x4c` | `affine_close` | 1 | `hg2d_affine.inc:344-353` |
  | `+0x50` | `perspective_vertex` | 7 | `hg2d_perspective.inc:89-93` |
  | `+0x54` | `perspective_close` | 1 | `hg2d_perspective_fill.inc:165-175` |
  | `+0x74`, `+0x78` | `gouraud_vertex` (5), `gouraud_close` (1) | | `hg2d_gouraud.inc:201-207` |
  | `+0x80` | `blit_span` | 9 | `hg2d_blit.inc:97-99` |
  | `+0x84` | `disc` | 4 | `hg2d_disc.inc:101-105` |

  - **Out of scope:**
    - `+0x24` is already gated;
    - `+0x08` is a lifecycle asm entry;
    - `+0x18` and `+0x28` are C;
    - the fan was converted in 1.9f1;
    - `draw:154`'s deliberate fault;
    - the device code (1.9f2).
  - **Wrappers:** every wrapper above moves under `#if defined(FS98_RETAIL_ABI)` with retail behaviour unchanged. That includes:
    - `DRAW_ENTRY`'s DL load;
    - `+0x20`'s flags;
    - the fallback rotation: eax = surface, ecx and edx echoed, ebx = incoming esi, esi = incoming edi, edi = outer `S - 4`, ebp preserved.

    Only these adapters read `%esp`. They pass `entry_sp` as the table in Intent gives it. The closers' nested fallback keeps its draw-colour reset and epilogue.
  - **The ESP global goes:** `hg2d_polygon_entry_sp` is deleted, and `entry_sp` is threaded to the spans as a parameter. No C computes from `ADDRESS(registers)`.
  - **Native entries:** in the `#else` branch, each cell binds a plain stdcall C entry with its arity. It passes a zeroed `registers[3]` where the body takes one, and discards the outputs.
    - The closers' fallbacks call the `+0x40` C entry.
    - Native builds skip the `+0x4164` and `+0x5e04` stores (decided below).
    - Module init's `VirtualProtect` of `affine_close`'s code address (`hg2d_init.inc:57`) names the symbol each build binds.
    - The existing internal C calls stay: frame drawing, and the `+0x48`/`+0x50` plain-vertex fallbacks.
  - **Unchanged:** the x87 code and the bodies' register values.
- **Keep table:** `check_keep_entries.py --prior <1.9f2 table>` passes with 0 `thunk-in`. The evidence adds an adapter inventory: each cell, its adapter, its ABI-off C entry and its arity.
- **Harness:** in `tools/difftest/hg2ddiff.c` and the software suites, with every register and image word still compared exactly, the scratch words included.
  - **Baseline first:** the revised harness runs on both unmutated DLLs before any comparison. Every `N=20000` summary, operation total and fault total is recorded. The new vectors' counts are reported separately.
  - **Directed checks.** Each must fail as exit 1 with ` differs:`, and candidate-side flag or cleanup errors go through `scalar_expect`.
    - **`+0x20`:** seeded status flags, the seven registers and the 12-byte cleanup. Reuse 1.9f2's flag shim.
    - **`+0x44`:** entered with ecx's high half different from its low half, and that ecx must survive.
    - **The closers' fallback:** for each closer, a fixture with `GLOBAL+0xcb6`'s low word zero takes the projective plane path. It checks `+0x4164 == outer_S - 28 - depth`, with `outer_S` captured in the call shim, and checks the rotation above.
    - **The active paths:** they preserve ebx, esi and edi, each seeded distinctly.
    - **The scratch writes:** a sentinel is seeded first, and the row-15 fog shortcut must leave it. Per side, count writes per path: ordinary and flat matrix, the walker's 60 and 64, the scanner's 64, 68 and 72, and optimized affine's 40 and 44. Each count must be non-zero and equal.
    - **HG2D-5:** an optimized `+0x4c` → `+0x54` sequence reads row 16 bytes 4-7 under the retail ABI.
- **Breaks:** `tools/hg2d_breaks.py 64 <family>`, run from frozen copies on both trees, with no resume or name filter.
  - **The 26 focused families (775 mutations):**

    | Families | Mutations |
    |---|---|
    | `drawing`, `polygons`, `fills`, `textured`, `perspective` | 50, 22, 44, 35, 43 |
    | `gouraud`, `affine`, `optimized`, `perspective_fill`, `blits` | 25, 30, 19, 53, 18 |
    | `discs`, `matrix_vertices`, `matrix_fills`, `projective_plane` | 24, 26, 35, 20 |
    | `projective`, `projective_keyed`, `_fog`, `_key_fog` | 50, 20, 38, 29 |
    | `projective_dither`, `_dither_fog`, `_dither_key`, `_dither_key_fog` | 40, 27, 25, 23 |
    | `projective_mip`, `projective_mip_fog`, `_dither`, `_dither_fog` | 27, 15, 21, 16 |

    `projective_mip_build` is excluded from the focused gate.
  - **Anchors:** re-anchor by named anchor, not line. The per-family `HG2D_AUDIT_ONLY=1` counts and the full named manifest are recorded per tree.
  - **New mutations, reported separately**, each caught by its intended mismatch:
    - `+0x44`'s ecx high bits lost;
    - `+0x20`'s flags wrong, and separately its cleanup wrong;
    - the fallback pop order broken;
    - an off-by-four `entry_sp` on each of direct close, active affine and the fallback.
  - **Verdicts:** every expected verdict is present and equal to the baseline's. Any exception is named in the evidence.
- **Docs:**
  - `docs/modules/hg2d.md`: the software registers, the `entry_sp` table and the consumers.
  - `docs/retail-bugs.md`: HG2D-5 notes the native difference.
  - `docs/open-differences.md`:
    - the register table;
    - the native scratch words, and the HG2D-5 pixels they affect;
    - native builds give G3D opcode `0x27` no software ecx;
    - our G3D bridge cannot propagate the fallback rotation.
  - `docs/tools.md`: the counts.
  - `deferred-work.md`: 1.9f3 resolved. 1.9f2's adapter-deletion entry gains the software adapters, and 1.9g's entry gains the ABI-off G3D caller conversion.
- **Proof** (in `~/openfs98-verify/p19f3`; wine steps in a reviewed `queue.sh` under `flock ~/openfs98-verify/wine.lock`; light jobs; retail HG2D needs SEHFIX):
  - **Difftests:** the 26 focused suites at N=20000, then f3's own full `hg2ddiff-run` on both trees: 59 suites, 0 differ, equal totals including faults, `HG2D_TIMEOUT` over 20000 and an 8 h outer limit.
  - **Breaks:** as above.
  - **Flights:** with `HG2D_FRAMES_DEVICE=''` set explicitly, on both trees.
    - Run `HG2D_FRAMES_ONLY=HG2D tools/frames_many.sh -` and `tools/frames_many.sh -`.
    - All 74 named verdicts must be `match`. `FEW FRAMES`, `NONDETERMINISTIC`, a run that did not happen, and a missing result all fail.
    - STKITTS is also run with `HG2D_FRAMES_NOSOUND=1` in both modes.
  - **Registers:** fresh `reg_contracts`, also with `HG2D_FRAMES_DEVICE=''`.
    - Each expected flight needs its status and non-empty paired logs.
    - Per-slot hit counts come from the raw logs on both sides.
    - Every scoped cell the flights miss is mapped to a named passing directed vector.
  - **Build identity:** as in 1.9f2.
  - **ABI-off probe:**
    - The PE export inventory is frozen and equal.
    - All 17 cells resolve to their C entries.
    - The image holds no scoped adapter label and no scratch store.
    - Typed calls with valid fixtures check cleanup, pixels and that the sentinels are left alone.
  - **Lints:** `check_arena.py`, `check_div_asm.py`, `check_retail_bugs.py`, `check_data_image.py --hash HG2D`, and the keep lint.

**Never:**
- Change any module but HG2D, except harness code.
- Change what any rasteriser draws under the retail ABI.
- Weaken a register or image comparison.
- Edit `AGENTS.md`, stage or commit.

**Carried over from 1.9f2 (user, 2026-11-29):**
- Forwarded outputs stay retail-ABI adapters, and native builds discard them.
- Deleting unused adapters is deferred.
- Each slice runs its own full `hg2ddiff`.

**Decided (2026-11-29, user):** native builds skip the `+0x5e04` and `+0x4164` stores, so the words keep their initial image bytes on every platform. In HG2D-5's optimized-affine → shaded sequence, native pixels therefore differ from retail's. That is documented, and pinned under the retail ABI by its fixture.

</frozen-after-approval>

## Code Map

- **Wrappers and bodies:** the cell table above. The `DRAW_ENTRY` macro is at `hg2d_draw.inc:382`.
- **ESP:**
  - `hg2d_fill.inc:265`: the snapshot, with depth calls at `:115,132,149,164,193`.
  - `hg2d_projective.inc:5`: the global. `:237`: the `+0x4164` store.
  - `hg2d_matrix.inc:232-250`.
  - `hg2d_affine.inc:83`: `+0x5e04`.
  - `hg2d_perspective_fill.inc:18`: the HG2D-5 lookup.
- **Init:** `hg2d_init.inc:57`, the `VirtualProtect` that sets `+0x5e00` and `+0x4678`.
- **Bindings:**
  - The software Linkage is in `hg2d.c`'s `DllMain`. Line numbers shift in the 1.9f2 tree, so refresh them at the frozen base.
  - The harness reaches the cells through the `Linkage` export (`hg2ddiff.c:523`).
- **Callers:** sections B and C of the plan. PANELS' `| 1` is at `src/panels/panels.c:5597`.
- **Harness:**
  - `invoke_draw` is at `tools/difftest/hg2d_draw_suite.inc:16`, and the drawing comparison at `:492`.
  - The fallback fixtures are at `hg2d_affine_suite.inc:43` and `hg2d_perspective_fill_suite.inc:55`.
  - 1.9f2's flag shim is in `~/source/OpenFS98-19f2/tools/difftest/`.
- **Flights and registers:** `tools/hg2d_frames.sh:212` (`Device=`), `tools/frames_many.sh:55,75`, `tools/reg_contracts.sh:30,43`, `tools/reg_contracts.py:54`.

## Tasks & Acceptance

**Execution:**
- [ ] `tools/difftest/hg2ddiff.c` and the software suites: the directed checks, counters and sentinels, with the baseline run first.
- [ ] `src/hg2d/hg2d_{draw,polygon,fill,textured,perspective,gouraud,affine,perspective_fill,blit,disc,matrix,projective,init}.inc` and `hg2d.c`: the gated adapters, native entries and threaded `entry_sp`.
- [ ] `tools/hg2d_breaks.py`: the named anchors and new mutations.
- [ ] Docs, as listed above.
- [ ] `~/openfs98-verify/p19f3/`: the proof, the adapter inventory and the manifests.

**Acceptance Criteria:**
- **No stack reads in C:** given the converted tree, when `grep -rn 'hg2d_polygon_entry_sp\|ADDRESS(registers)' src/hg2d` runs, then it exits 1. Every `%esp` read is inside an `FS98_RETAIL_ABI` block, as the evidence lists.
- **Native builds:** given the ABI-off probe, when HG2D builds and runs its typed calls, then all 17 cells resolve to C entries, the image has no scoped adapter or scratch store, and every call keeps the stack balanced and the sentinels intact.
- **Directed checks:** given both trees, when they run, then `+0x20`, `+0x44`, both closers' active and fallback paths, the scratch writes and the HG2D-5 sequence match retail, with equal non-zero counters.
- **Difftests:** given both trees, when the focused and full `hg2ddiff` runs finish, then 0 differ, with equal totals, faults and counters.
- **Verdicts:** given both trees, when breaks, flights and `reg_contracts` finish, then every expected verdict is present and equal to the baseline's. Any exception is named.

## Implementation Notes

- Implemented by Codex in `~/source/OpenFS98-19f3`; evidence `~/openfs98-verify/p19f3/run.nWi2T3` (2026-11-30 to 2026-12-01).
- **Two queue-tool fixes after the run (2026-12-01):** the runtime ABI-off probe had never run and failed its first pixel check because it never filled the colour remap table at image `+0x34c0` that `colour_translate` reads; it now fills an identity table and passes all 17 typed entries (`abi_probe.c.bak-34c0`, first log `abi-off.log.first`). `compare_runs.py` allowed only STKITTS to differ by a no-sound retry; GINZA (HG2D-only) and EFIS2 and JERUSA (all-ours) also did, once each, with identical frames, so they are named exceptions whose summary rows must match apart from `, no sound` (`compare_runs.py.bak-ginza`). The code review judged neither weakens the proof.

## Spec Change Log

## Review Triage Log

- **Code review (Codex gpt-6.2-sol, three layers, 2026-12-01, `p19f3/code-review-final.md`):** 3 findings, no production defect.
  - **Fixed, 1 (medium):** directed coverage counted a fixture as passing whenever it returned, and checked faults only after its last primitive. The fix round (`p19f3/fix-round/`) checks for a fault after each primitive and requires exact per-slot call counts on both sides; 11 suites at N=2 gave 0 differ, and a fixture made to skip `+0x44` fails with `call count 00000000 expected 00000001`.
  - **Fixed, 2 (medium):** the generalised no-sound allowance became the three named exceptions above.
  - **Fixed, 3 (low):** these records now state the final results.

- **Spec review (Codex, 2026-11-29, `p19f3/spec-review.out`):** 14 findings.
  - **Folded in:** 1 (HG2D-5, put to the user), 2 to 5, and 7 to 14.
  - **Not adopted: 6.** It asked for retail-G3D `0x27` and retail-PANELS `1000d150` witnesses. `+0x44`'s adapter is unchanged under the ABI. The active `+0x4c` close is pinned by its seeded ebx, esi and edi checks against retail HG2D, and by the exact register comparison. This matches 1.9f2's triage.

## Verification

**Commands:**
- `N=20000 SUITE=<software suite> tools/ofs hg2ddiff-run` -- expected: 0 differ, with the recorded baseline totals.
- `python3 tools/hg2d_breaks.py 64 <family>` -- expected: the full manifest, with verdicts equal by name.
- `HG2D_FRAMES_DEVICE='' HG2D_FRAMES_ONLY=HG2D tools/frames_many.sh -` and `HG2D_FRAMES_DEVICE='' tools/frames_many.sh -` -- expected: 74 named matches each.

**Results (2026-12-01):** focused (26) and full (59) `hg2ddiff` suites 0 differ on both trees with equal totals and faults; breaks caught 775/775 (baseline) and 782/782 (candidate, the seven new mutations at their intended mismatches); 74 software flights matched per matrix; 28/28 Direct3D runs identical; `reg_contracts` findings identical on both trees (exit 1 for the existing `+0xb0 BREAKS eax`); ABI-off probe passes all 17 typed entries; keep lint 0 `thunk-in`.
