---
title: 'Story 1.9, slice f2: HG2D''s device dispatch registers become explicit'
type: 'refactor'
created: '2026-11-29'
status: 'done'
baseline_commit: '3f5fbb4d020670c64d304195e2615cced77fc4b0'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/hg2d.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9f1-hg2d-scalar-registers-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** HG2D's Direct3D device writers still depend on registers in two ways.
- **G3D's leftovers:** `device_distance` (`hg2d_device_vertices.inc:23-33`) and `device_projected_distance` (`hg2d_device_projected.inc:34-40`) call G3D `+0x44` through inline asm and read the ecx and edx it leaves.
- **Register-output wrappers:** every device writer is bound through an asm wrapper that saves the caller's eax, ecx and edx, lets the C body overwrite them, and returns them. These are `device_points.inc:44-55`, `device_lines.inc:82-92`, `device_commit.inc:12-16` (with the `ret 12` no-op), `device_vertices.inc:96-100,169-176` and `device_projected.inc:88-92`. Native builds bind them too.

**Approach:** Codex traced the retail callers (`~/openfs98-verify/p19f2/plan.out`).
- **G3D `+0x44`** (`206e36f3-206e3724`) is pure arithmetic on `depth` and two GLOBAL fields:
  - `shift = (uint32_t)GLOBAL_HALF(0xd42) + 8` is left in ecx in full.
  - The numerator is `((uint64_t)(int64_t)(int32_t)depth << 1) << (shift & 31)`, shifted unsigned.
  - `fs98_idiv32(high, low, GLOBAL_WORD(0x320), &remainder)` (`include/fs98/divide.h:66`) gives the quotient in eax and the remainder in edx. It reproduces the host's repair: edx is `0x7fffffff` on a fault, and eax saturates by the sign XOR.
- **Explicit residues:** HG2D keeps a typed call for the quotient, so the loaded G3D still does the drawing arithmetic. It computes ecx and edx from the same operands, in one helper used by every build. The non-i386 `#else` path goes.
- **Live outputs:** two wrapper outputs have retail readers.
  - Projected vertex's ecx upper half is read by G3D `206f1a10` (opcode `0x27`).
  - Depth point's ebx (HG2D-9) is read by G3D `206e3f6e` (opcode `0x36`).

  Every other output is unread at its call site, or forwarded through G3D helpers whose outer use is not closed.

## Boundaries & Constraints

**Always:**
- **Base:** implementation starts from 1.9f1's commit, which is set as `baseline_commit` then. It keeps 1.9f1's contract (`L` returns, `fan_draw`'s retail-ABI adapter).
- **`src/hg2d/`:**
  - **The `+0x44` calls:** both inline-asm calls become the typed call plus a `static inline` residue helper in a new `src/hg2d/hg2d_scale.h`, commented with `206e3709-206e3724`.
    - The helper returns `shift` and the remainder for given `depth`, `d42` and `divisor`. The harness includes it, so the production code is what gets tested.
    - Projected keeps replacing ecx with `ADDRESS(GLOBAL)` and keeps only the remainder.
  - **Wrappers:** every device wrapper, the no-op included, moves under `#if defined(FS98_RETAIL_ABI)` unchanged.
  - **Native entries:** in the `#else` branch, each export and cell binds a plain stdcall C entry under the same export name. The `.def` or the build maps the name to its decorated symbol when the ABI is off.
    - The retail arities, in slot order:

      | Slot | `+1c` | `+20` | `+24` | `+2c`, `+30` | `+34`, `+38`, `+3c` | `+40`, `+4c`, `+54`, `+78` | `+44` | `+48` | `+50` | `+74` |
      |---|---|---|---|---|---|---|---|---|---|---|
      | Arguments | 3 | 3 | 4 | 4 | 5 | 1 | 4 | 6 | 7 | 5 |

    - The vertex, line and projected entries pass a zeroed local `registers[3]` and discard it.
    - Points discards HG2D-9's ebx global, while depth shading, the palette remap and vertex publication still run.
    - Commit returns its cursor in eax.
    - The no-op is an empty 3-argument entry.
  - **Unchanged:** the C bodies' `registers[]` values, the x87 code and HG2D-9's behaviour under the ABI.
- **Keep table:** the device wrappers have no `tools/keep_entries.txt` rows, and that stays so. `check_keep_entries.py --prior <1.9f1 table>` must still pass with 0 `thunk-in`. The evidence adds an adapter inventory: each gated wrapper, its slot, and its ABI-off C entry.
- **Harness:**
  - **The fake `+0x44`:** in `tools/difftest/hg2ddiff.c` and the vertex and projected suites, the fake leaves the helper's exact triple.
    - Its operands are full-word `(depth, d42, divisor)` tuples chosen to keep today's fog threshold and rescale boundaries.
    - A `d42 >= 0xfff8` case must have its ecx high half survive a wrapper return.
    - The fake logs its depth, and that log is compared.
  - **The directed lane:** in `tools/difftest/g3ddiff.c`, which already loads retail G3D with the repair, retail `+0x44`'s eax, ecx and edx are compared with the helper. The vectors are a zero divisor, a signed remainder, both saturation signs, `(INT32_MIN, 23, -1)`, shift wrap and `d42 >= 0xfff8`. Each repair vector asserts its repair count.
  - **The no-op:** a `+0x20` check seeds distinct status flags and checks the flags, the seven registers and the 12-byte cleanup.
  - **Counters:** per-side counts, equal and non-zero at N=20000, for:
    - fog-disabled;
    - high-threshold;
    - zero scene distance;
    - the fog arithmetic path, counted separately for unshaded UV/palette and for near-untextured projected;
    - projected ecx's paths;
    - HG2D-9's lookup taken and skipped.
  - **Comparison:** every register stays compared exactly, with the baseline run first.
- **Breaks:** `tools/hg2d_breaks.py 64 <family>`, run from frozen copies on both trees.
  - **Families:** `device_points` (15), `device_commit` (5), `device_lines` (34), `device_vertices` (59), `device_projected` (39), `device_scene` (44) and `device_selection` (17), 213 mutations in all.
  - **Anchors:** re-anchor at `hg2d_breaks.py:892,945-946,995,1026,1039-1040,1054-1058`, and at `789-806` if the bindings move. Each must match once (`HG2D_AUDIT_ONLY=1`, with per-family counts recorded).
  - **New mutations:** add mutations of the helper's shift and remainder.
  - **Verdicts:** caught is the runner's test, exit 1 with ` differs:` (`hg2d_breaks.py:1879`). All 213 named verdicts are compared, and oracle DLLs are identical across trees.
- **Docs:**
  - `docs/modules/hg2d.md`: the device registers and their consumers.
  - `docs/retail-bugs.md`: HG2D-9, and the consumer evidence for G3D-8 and G3D-10.
  - `docs/open-differences.md`: the register table. Our G3D's bridge restores ebx at `0x36`, and native builds give opcodes `0x27` and `0x36` no HG2D outputs.
  - `docs/tools.md`: the counts.
  - `deferred-work.md`: 1.9f2 resolved, and 1.9g's entry notes our G3D's signed `INT64_MIN / -1` at `scale_to_screen` (`g3d.c:15141`).
- **Proof** (in `~/openfs98-verify/p19f2`; wine steps in a reviewed `queue.sh` under `flock ~/openfs98-verify/wine.lock`; light jobs; retail HG2D needs SEHFIX):
  - **Difftests:**
    - The focused device suites at N=20000 on both trees.
    - Then f2's own full `hg2ddiff-run` on both trees: 59 suites, 0 differ, equal totals, `HG2D_TIMEOUT` over 20000 and an 8 h outer limit.
    - `g3ddiff-run`, including the directed lane.
  - **Direct3D** on both trees, using the `tools/hg2d_frames.sh:62-69` recipe:
    - `HG2D_FRAMES_DEVICE='DirectDraw HAL (Direct3D)'`, `HG2D_FRAMES_SCREEN=640x480`, `HG2D_FRAMES_HOLD=100`, the `32 111 1501 0` script and `FRAMES_MANY_PASSES=500`.
    - **Retail but HG2D** (`HG2D_FRAMES_ONLY=HG2D`): `PARIS`, `NEWYORK`, `STGEORGE`, `CVINSON`, `HONGKONG` and `KAUAI`.
    - **All ours** (`HG2D_FRAMES_ALL=1`): those six plus `FS98` and `fs6N`.
    - Every run has exactly four captures, all 0 pixels apart, retail against retail too, with scene and draw counts equal to `hg2d.md:1715-1724`.
  - **Flights:** the software controls (HG2D alone, and all ours) as in 1.9f1.
  - **Registers:** fresh `reg_contracts` runs on both trees. A `NO-VERDICT` or a missing log fails.
  - **Build identity:** as in 1.9f1.
  - **ABI-off probe:** MinGW with `retail_abi.h` emptied. No device wrapper label may be present, and each export and cell must resolve to its C entry. A typed call of each entry checks the stack balance.
  - **Lints:** `check_arena.py`, `check_div_asm.py`, `check_retail_bugs.py` and `check_data_image.py --hash HG2D`, plus the keep lint above.

**Never:**
- Change any module but HG2D, except harness code.
- Change the software drawing registers (1.9f3) or what any device writer computes.
- Weaken a register comparison.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-11-29, user):** every device wrapper stays a retail-ABI output adapter, because forwarded outputs are not proven dead and G3D reads two of them. Native builds discard the outputs. Deleting the unused adapters is deferred to `deferred-work.md`.

**Decided (2026-11-29, user):** f2 runs its own full `hg2ddiff`, not one shared with 1.9f3.

**Decided (2026-11-30, user):** the Direct3D criterion is met by the rerun at `HG2D_FRAMES_MODE=640x480x16` on the same frozen trees (see the Spec Change Log); the full queue is not rerun.

</frozen-after-approval>

## Code Map

- **The `+0x44` calls:**
  - `src/hg2d/hg2d_device_vertices.inc:23-33`: `device_distance`. Palette calls it at `:91`; UV and intensity share the call at `:149`.
  - `hg2d_device_projected.inc:34-40`.
  - Fog, which consumes the residues: `hg2d_device_vertices.inc:35-61`.
- **Wrappers:** listed in Intent. The HG2D-9 globals are at `hg2d_device_points.inc:40-48`.
- **Bindings:**
  - Cells: `hg2d_device_scene.inc:9-26` (cache `0x28880`).
  - Exports: `hg2d.def:29-` (undecorated names).
  - Text `+0x28` and disc `+0x84` already bind C and are out of scope.
- **The arithmetic to reuse:** `fs98_idiv32` at `include/fs98/divide.h:66`. G3D's own version is `src/g3d/g3d.c:15141` (`scale_to_screen`).
- **Harness:**
  - `tools/difftest/hg2ddiff.c`: `invoke_draw` at `:398`, the export lookup at `:467`.
  - The `hg2d_device_{points,commit,lines,vertices,projected,scene}_suite.inc` suites. The vertex suite's injections are at `:15,61`, and the commit suite's carry switch is at `:14`.
  - The focused N=20000 totals are points 3.86M, commit 1.92M, lines 4.82M, vertices 7.70M, projected 4.82M, scene 6.88M and selection 2.90M.
- **Direct3D:** `tools/hg2d_frames.sh:62-69,286-330`, `tools/frames_many.sh:25-38`, and the baseline at `docs/modules/hg2d.md:1705-1735`.
- **Caller evidence:** the final section of `~/openfs98-verify/p19f2/plan.out`, and the spec review in `spec-review.out`.

## Tasks & Acceptance

**Execution:**
- [ ] `src/hg2d/hg2d_scale.h`, `tools/difftest/hg2ddiff.c`, the device suites and `g3ddiff.c`: the helper, the faithful fake, the directed lane, the no-op check and the counters, with the baseline run first.
- [ ] `src/hg2d/hg2d_device_*.inc`, `hg2d.c` and `hg2d.def` (or the build): the explicit residues, gated wrappers and native entries.
- [ ] `tools/hg2d_breaks.py`: the anchors and new mutations.
- [ ] Docs, as listed above.
- [ ] `~/openfs98-verify/p19f2/`: the proof and the adapter inventory.

**Acceptance Criteria:**
- **No `+0x44` register reads:** given the converted tree, when `rg -n 'call[[:space:]]+\*0x44' src/hg2d` runs, then it exits 1.
- **Native builds:** given the ABI-off probe, when HG2D builds, then every device export and cell resolves to its C entry, and each typed call keeps the stack balanced.
- **Directed lane:** given `g3ddiff`, when the lane runs, then the helper equals retail G3D's ecx and edx on every vector, with the expected repair counts.
- **Difftests:** given both trees, when the focused and full `hg2ddiff` runs finish, then 0 differ, with equal totals and equal non-zero counters.
- **Direct3D and verdicts:** given both trees, when Direct3D, flights, breaks and `reg_contracts` finish, then each verdict equals the baseline's or has a recorded reason. A run with no valid verdict fails.

## Implementation Notes

- **Base (2026-11-29, user):** the user asked for f2 to start before 1.9f1 was committed, so the worktree began as `2167fa4` with 1.9f1's integrated patch applied (`~/openfs98-verify/p19f2/base-f1.patch`). The user then committed that patch as `3f5fbb4`, and the worktree's tracked files equal it (checked), so `baseline_commit` is `3f5fbb4`. Diff and review against it. The keep lint's `--prior` is `3f5fbb4`'s table (`~/openfs98-verify/p19f2/keep_prior.txt`).
- **Implementer:** Codex in `workspace-write`, which cannot run wine. Every wine step goes in `~/openfs98-verify/p19f2/queue.sh`, for review before it runs.

## Spec Change Log

- **Proof recipe (2026-11-30):** the Direct3D recipe above omits `HG2D_FRAMES_MODE=640x480x16`. `game/FLTSIM98.CFG` has been `Mode=640x480x8` since 2026-11-01, and at 8 bits HG2D makes no Direct3D device, so every first-run Direct3D case drew 0 scenes on both trees and had no verdict. The four Direct3D steps were rerun on the same frozen trees with the mode added (`p19f2/d3d-rerun.sh`; the 8-bit results are kept in `run.XKQDsL/d3d-8bit`).

## Review Triage Log

- **Spec review (Codex, 2026-11-29, `p19f2/spec-review.out`):** 14 findings.
  - **Folded in:** 1 (unsigned shift, and `INT64_MIN / -1` recorded for our G3D under 1.9g), 2 (the lane moves to `g3ddiff`, the helper is shared, and repair counts are asserted), 3, and 5 to 14.
  - **Not adopted: 4.** It asked for retail-G3D witnesses of opcodes `0x27` and `0x36`. Under the ABI the wrappers are byte-identical, and the exact register comparison of retail HG2D against ours already pins both outputs. The Direct3D flights exercise both opcodes in the game.
- **Code review (Codex, 2026-11-30, `p19f2/code-review.out`):** 5 findings, no high.
  - **Fixed in the fix round (`p19f2/fix-round.out`):** 1 (medium: the vertex fixture now has a divisor above `0xffff` with a non-zero shift, coverage counter `vertex-wide-divisor-remainder`, and the `vertex scale divisor width` mutation), 2 (ABI-off commit computes its delta locally; `hg2d_device_commit_count` is retail-ABI only), 3 (the 16-bit mode is in `tools/hg2d_frames.sh`, `docs/modules/hg2d.md` and `docs/tools.md`; the spec line is in the change log).
  - **Fixed outside the repo:** 4 (`d3d-rerun.sh` now exits non-zero on failure).
  - **Close-out:** 5 (pending notices replaced below and in the docs).

## Final

- **Main run (`~/openfs98-verify/p19f2/run.XKQDsL`):** build identity 535 objects, 0 unexpected; anchors 213 baseline and 215 candidate; seven focused device suites and all 59 full suites match on both trees at N=20000 with equal totals and 17 equal, non-zero device counters; `g3ddiff` with the directed lane (seven vectors, four repairs) passes; all 213 historical mutations and both new G3D scale mutations caught; flights 74/74 in all four batches; STKITTS matches; `reg_contracts` findings identical on both trees (exit 1 is the known `+0xb0 BREAKS eax`); ABI-off: all 16 typed calls balance; `compare_runs.py` passes (after a fix to skip summary `shot` lines).
- **Direct3D (16-bit rerun):** all 28 cases match, four captures each, 0 pixels apart retail against retail and retail against ours, with the documented scene and draw counts.
- **Fix round (`~/openfs98-verify/p19f2/run2.p4Dcfc`):** build identity 0 unexpected; `device_vertices` (7,700,000 operations) and `device_commit` (1,920,000) 0 differ on both trees; wide-divisor coverage 15000/15000 on both; all mutations caught, the new one included; ABI-off probe passes.

## Verification

**Commands:**
- `N=20000 SUITE=<device suite> tools/ofs hg2ddiff-run` -- expected: 0 differ, with the totals above.
- `N=20000 tools/ofs g3ddiff-run` -- expected: 0 differ, with the lane passing.
- Direct3D: the recipe above, through `tools/frames_many.sh` -- expected: four captures a run, 0 pixels apart, with the documented counts.
- `python3 tools/hg2d_breaks.py 64 <family>` -- expected: verdicts equal by name.
