---
title: 'Cleanup 7: parallel queue'
type: 'enhancement'
created: '2026-12-12'
status: 'done'
route: 'dispatch'
baseline_commit: '22b02c3f6453ba935b226728a2fa4646704f4f0e'
review_loop_iteration: 1
---

<frozen-after-approval reason="Human-owned intent">

Decided (2026-12-12, user): Deliver a reusable verification-directory template derived from `p19g2j/queue.sh`, G3D support for the scored N=2000 and inherited/broad line-fixture matrices, and private G3D/HG2D corpora. Prove on g2j's archived inputs. Measure the 3–4 h end-to-end target on g2k as a follow-up. Defer migration of the HOST, OPTIONS and SIM1R pools.

Decided (2026-12-12, user): Default to `nproc`, with `--jobs` overriding the request. Cap capacity against free RAM (reserve 8 GiB, plan ~4 GiB/job and measure peak) and scratch space (plan ~3–4 GB/job, reserve 13 GiB).

Decided (2026-12-12, user): Finish the private phase first. Run flights, frames, D3D, register and sound-control steps serially under `~/openfs98-verify/wine.lock` with zero private jobs running.

Decided (2026-12-12, user): Every command reached by the private lane must avoid `wineserver -k`, `pkill -f` and `pgrep -f`. Signal only tracked processes identified by PID and start time. Account for detached Wine clients with bounded `WINEPREFIX=<private> wineserver -w`. Set and verify `ShowCrashDialog=0` in every private prefix. Leave `~/.wine` and its value of 1 alone. Preserve and document legacy cleanup (pool `kill_hang`, `slots.cleanup`, stale reaping, HOST serial `pkill -f`, and `hg2d_frames.sh`) and test that the private lane cannot reach it.

Decided (2026-12-12, user): The private seed is a read-only copy of `~/.wine` (not a game-free prefix), with `ShowCrashDialog=0` set and verified in the copy and in every slot copy; `~/.wine` itself is never modified. Reason: the game-free seed shifted Wine's memory layout (heap 0x240000 vs 0x350000), changing G3D's scenario stream (divides repaired 77737 vs archived 77755); a private `~/.wine` copy reproduced the archive exactly.

Decided (2026-12-12, user): Break matrices are judged against the g2j archive by per-break exit, verdict and witnesses only (archived break runs used a randomised layout, so their coverage and differ counts are not reproducible). The private lane runs every mutation harness under `setarch -R`, and widths 1 and N must then match line for line, including summaries and coverage. The direct `--jobs 1`/no-flag path stays byte-identical to 22b02c3. Corpora keep their exact archive pins.

</frozen-after-approval>

## Implementation

- **Harness launch.** Every private mutation case launches with `setarch -R wine` in the scored, inherited and broad matrices. The case argv records the full command, including the wrapper, and the comparator verifies it. Direct no-flag and `--jobs 1` runs retain the `22b02c3` command and evidence bytes.
- **Files.** Repo changes in `tools/g3d_breaks.py`, `tools/break_pool.py`, new `tools/private_workers.py` (shared lifecycle and self-test), `tools/check_break_selectors.py`, `tools/check_break_verdicts.py`, `docs/tools.md`, and `docs/implementation/deferred-work.md` (legacy cleanup and HOST/OPTIONS/SIM1R migration). In `~/openfs98-verify/cleanup7`, add `queue-template.sh`, its scheduler/proof driver `queue_template.py`, and the adapted `compare_runs.py` copy. Keep the 5b selection snapshot.
- **Entry points.** Use `Sel.flag` and accept `--jobs N` once, with ASCII digits and value >0. Reject missing, invalid or duplicate values and any use with `--portable` before setup. Precedence is flag, then existing `BREAK_JOBS`, then serial. Direct `--jobs 1` and an unset width keep the in-tree serial path. G3D widths above one use the private pool. The template explicitly selects that same private pool even at width one. Keep catalogue order and optional story locking for both runner lanes. Reject a shared lock in private mode.
- **Slots and inputs.** The template owns one budget across corpus jobs, preparation/builds and matrix workers. Take the minimum of the requested width and the RAM/disk capacities, using MemAvailable and scratch free bytes after reserves (budget 4 GB disk/job). Recompute capacity after staging and copying the seed. Reserve slots against concurrent coordinators in the shared lease registry. Check capacity even when a seed is supplied externally. Fail before dispatch at zero capacity. A build takes a slot. Worker builds use one compiler job inside their existing slot. Standalone builds may use `-j "$(nproc)"` at normal priority in an exclusive phase. Lease child-pool slots from that same budget and return them only after cleanup. Copy frozen trees for concurrent writers and configure fresh caches. Share only read-only inputs such as `orig` and CD media. Keep prepare, compare and restore barriers. Clear inherited lock/status/evidence settings and pass fresh per-lane destinations. In the private lane, restore the staged DLL in `finally`, including failures, after writers stop. Restore from saved bytes while preserving quarantined evidence. The direct serial lane retains the base runner's late restore or rebuild and its original evidence filenames.
- **Verdicts and evidence.** Share each classifier across widths. Scored catches require exit 1, exactly one matching whole-line positive summary, all applicable witnesses and the existing fatal/guard veto. Preserve equivalent rules. Fixture completion requires the full fixture inventory, exactly one focus summary and matching directed footer with zero faults, and exit 0 for zero differences or 1 for positive differences. Apply `bv.fatal` and the G3D fatal/guard veto to both streams in fixture mode. A cleanly drained timeout is a miss (fixture incomplete). Retries never score. The private lane publishes ordered records with name, build/harness exits, verdict, matched summary and directed footers. Save argv/stdout/stderr/status by name. The template's `compare_runs.py` checks each complete argv, replays the case classifier and witnesses from the raw streams, and requires argv, stdout, stderr and status for each corpus.
- **Prefix and display.** Copy the account's `~/.wine` to scratch while its wineserver is stopped. Use procfs to refuse a live shared wineserver and hold the legacy Wine lock in shared mode while copying. Keep the copied Wine architecture and run the Win32 harnesses on the private Xvfb. Set and query `HKCU\Software\Wine\WineDbg\ShowCrashDialog` as DWORD 0. Require a successful drain and no remaining clients before freezing the seed read-only. Copy it to each slot as a writable prefix with repaired self-contained links and no game mapping. Set/query the value again and drain initialization before use. Bind Xvfb to explicit candidates :200 and above using X's atomic display lock and `-displayfd` readiness notification. Require the returned display to match and an X client connection to succeed within 15 s overall. Reap failed launches and retry collisions within that deadline. Never launch on the reserved ranges or fall back to the caller's display. Legacy locked wrappers retain their existing prefixes and displays.
- **Lifecycle.** Use one cleanup routine for setup interruption or failure, case timeout, cancellation, normal exit and stale recovery. Persist an exclusive worker lease, boot ID, owned paths, display and PID/start-time records from launch. Use `~/openfs98-verify/private-leases/` for direct pools and template runs, including abandoned and quarantined leases in any scratch root. Require an empty registry and exclusive gate for the locked phase. Reject symlinked private paths and paths inside `~/.wine`, including during recovery. Track token-bearing processes and descendants of verified PID/start-time identities, checking both sides of each ancestry sample. Run builds and Wine commands under Linux child subreapers that stay alive until their descendants exit. An abandoned lease permits recovery from the saved inventory after checking identities. Use bounded TERM/KILL and reap for tracked clients, then allow at most 30 s for the private wineserver drain, with Xvfb live for detached Wine clients. Stop/reap the owned Xvfb within 10 s after a successful final drain. A case timeout with clean drain can reuse the slot. A failed drain or unverified cleanup quarantines the worker, preserves its prefix/display and evidence, stops dispatch, and exits 3 naming the worker even if further evidence writes fail. Recover by retrying the same bounded cleanup once its lease is abandoned. Never reuse a quarantined slot until cleanup succeeds.

## Archived proof

Run from `~/openfs98-verify/cleanup7` against an implementation checkout supplied as `REPO`:

```bash
./queue-template.sh proof --repo "$REPO" --archive ../p19g2j/run.8KPTVu --jobs 1 --out proof-1 &&
./queue-template.sh proof --repo "$REPO" --archive ../p19g2j/run.8KPTVu --jobs "$(nproc)" --out proof-wide &&
diff -u proof-1/compare.tsv proof-wide/compare.tsv
```

Require Linux procfs, Win32 Wine and matching wineserver, Xvfb with `-displayfd`, an X client probe, working `setarch -R`, Python 3, CMake and the Win32 MinGW toolchain, reference media and scratch. Preflight before dispatch. Each width uses the same frozen candidate tree and staged bytes from the archive, overlaying only the implementation tooling. Use fresh lane evidence roots and caches. Stage archived `candidate-observed.c` as `G3D_PROBE_SOURCE`, the observed DLL as the restore input, and the archived harnesses, retail DLLs and G3D build prerequisites from `candidate/bin`.

| Matrix | Selection | Pinned outcome |
|---|---|---|
| Scored N=2000 | Non-PENDING names from `anchors-candidate.tsv` | Exit 1. `141 breaks, 140 caught, 0 proven equivalent (); missed: plane-facet-skip`. Sole miss is `CRASHED (exit 1)`. |
| Inherited N=200 `--line-matrix` | `common` from `../p19g2j/audit_anchors.py` | Exit 0. `118/118 mutation runs completed every new fixture`. Match archived per-name exits (110 zero, eight one). |
| Broad N=200 `--line-matrix --broad` | `line-tries line-cached continue-gate continue-restore index-swap index-trivial start-slot point-map` | Exit 0. `8/8 mutation runs completed every new fixture`. All harness exits 1. |

In each width, run two G3D corpus copies from separate private dirs, each with archived `g3ddiff.exe` and `G3D_retail.dll`, `UTIL_retail.dll`, `WINDOW_retail.dll` from `candidate/bin/difftest`. Stage `G3D-candidate-observed.dll` as `G3D_ours.dll` in each. Run `env WINEDEBUG=-all setarch -R wine g3ddiff.exe 20000`. Require exit 0, `g3ddiff: 20000 scenarios, 0 differ` and the exact coverage footer from `g3d-candidate.log` including `divides repaired 77755`. Also stage `candidate/bin/hg2d-diff` in a private directory and run `env WINEDEBUG=-all wine hg2ddiff.exe 20000 fills`. Require exit 0 and the exact lifecycle and fills footers from `hg2d-candidate-fills.log`. The template supports all archived HG2D suites.

Preserve the story's 12 min Wine deadline plus 15 s termination grace for mutations, with the runner's 900 s backstop. Use 35 min plus 30 s grace for corpus runs. Apply the same lifecycle for watchdog exit 124 and runner timeout. Keep raw streams and timestamps. For each named mutation, compare the harness exit and verdict against the archive and replay the witness checks on both sets of raw streams. The archive used a randomised layout, so break summaries, directed footers and coverage are used for current width parity. Corpus lines keep their exact archive pins.

Require a nonempty `compare.tsv` covering all 267 matrix records, three matrix summaries and three corpus results per width. Require byte-identical files at widths 1 and N, including exact matched summaries, directed footers, coverage lines and exit/verdict fields after CRLF normalization. Require successful builds and record absent summaries explicitly for the known miss. Omit address-bearing layout lines. Require archive pins and parity before returning 0, treating the expected scored exit 1 as evidence.

Print a short proof summary with requested/capped/observed width, overlap, parity and wall time. Save per-phase timings and measured peak RAM and scratch per slot, counting detached Wine processes. At width one require observed concurrency 1. At wide width require capacity ≥2 and timestamped overlap of both G3D corpora and of harnesses within each matrix. Compare elapsed times. g2j measured 11:03:23 overall, ~8:56 eligible and ~95 min locked. Time g2k end to end and record its actual width and host contention alongside the 3–4 h target.

## Acceptance and wine-free checks

- Given invalid or duplicate jobs flags, portable plus jobs, or invalid selectors, when invoked, then exit 2 before setup. Given valid widths, `--check-selection` emits identical ordered IDs and matches the existing snapshot.
- Given mocked builds and harnesses through both live paths, when summaries duplicate, fatal output accompanies a positive summary, a witness or inventory is wrong, or the harness times out, then assert the scored miss and fixture incomplete outcomes. With clean exit 0 and zero differences, assert scored equivalent only for a declared equivalent and fixture complete only with the full inventory.
- Given unrelated process and display sentinels, when normal exit, failed/interrupted setup, timeout, cancellation or abandoned-worker recovery is exercised, then both sentinels survive, reused PIDs are untouched, and owned resources drain and reap or remain quarantined with exit 3. Stub Wine commands and trap banned commands and legacy cleanup calls. Cover reserved displays, readiness failure, busy-prefix refusal, a prefix-only process, a detached build descendant with an empty environment, unsafe recovery paths, ENOSPC and competing reservations.
- Given archive replay, a coverage-only break drift passes and a changed exit, verdict or required witness fails. A change to any summary, directed footer or coverage line between widths fails parity. Corpus line drift against the archive fails.
- Given the archived proof, when both widths finish, then the per-case archive outcomes and exact corpus pins pass, both comparison files match byte for byte, and measured overlap respects the shared cap. Given insufficient RAM/disk, verify reduced capacity or pre-dispatch failure with no slot available. Given a private worker still active or quarantined, the locked phase cannot start.

From the implementation repo root, use Python 3, Git history and the verification archive for verdict replay, plus Linux procfs and Xvfb/X client utilities for lifecycle sentinels. `data-images` builds without Wine and needs a configured Win32 cache, MinGW and reference `orig/`.

```bash
set -euo pipefail
for t in break_verdicts break_selectors arena keep_entries div_asm codegen_overrides retail_bugs; do
  python3 -B "tools/check_$t.py"
done
python3 -B tools/private_workers.py --self-test
python3 -B tools/break_pool.py --self-test
python3 -B tools/cmake_verify.py --self-test
env -u UPDATE tools/ofs data-images
```

Require exit 0 throughout, both break checks PASS, all three self-tests OK, 161 identical data images and 296 data-image self-test cases.

## Review Triage Log

One code review and fix round is recorded in `~/openfs98-verify/cleanup7/review.out` and
the Fix round in `implementer.md` in the same directory.

1. Cleanup requires the worker token or verified PID/start-time ancestry. The lifecycle checks kept an unrelated prefix-only process and a process with a mismatched saved start time alive.
2. Direct pools and the template share the lease registry and phase gate. Active workers and quarantined workers in another output tree blocked the locked phase.
3. Linux child subreapers tracked and reaped a detached build helper that cleared its environment.
4. Setup and recovery reject symlinked paths and paths into the shared prefix. The recovery check covered a private prefix replaced by a symlink into that prefix.
5. Quarantine kept exit 3 through injected disk-full errors in inventory, ordered evidence and coordinator status writes. The template could recover the worker name from the registry when stderr was truncated.
6. Capacity checks account for concurrent reservations and recheck free resources after staging and seeding. The direct pool with an external seed also rejected zero capacity.
7. The comparator validates complete case argv, replays verdicts and witnesses from raw streams, and requires corpus sidecars. The regression checks rejected swapped case logs, a wrong focus argument and missing corpus evidence.
8. Direct no-flag and `--jobs 1` runs retain the late DLL restore or rebuild, timeout wording and original evidence paths. Ten mocked comparisons against `22b02c3` matched command dispatch, exit status, stdout, stderr and generated evidence byte for byte.

The fix round also checked the seed copied from `~/.wine`, verified DWORD zero in the seed and worker
prefixes, and measured the archived G3D heap layout. The concurrent short smoke's `point-depth`
retail-fault discrepancy and the remaining lifecycle and timing checks are recorded in
[deferred work](deferred-work.md#deferred-from-cleanup-7).

## Spec Change Log

| Date | Change |
|---|---|
| 2026-12-12 | Recorded the private mutation launch under `setarch -R`. Break archive replay pins exits, verdicts and witnesses. Width parity retains exact summaries, directed footers and coverage, and the corpora retain their exact archive pins. See “Decision: setarch -R for break harnesses” in `implementer.md`. |
| 2026-12-12 | Closed Cleanup 7 after the archived private proof passed at both widths. |

## Verification

The archived proof passed on 2026-12-12 in `~/openfs98-verify/cleanup7`. The driver was
`run-proof.sh`, and `run-proof.log` records exit 0 for both runs and for their diff. The reusable
template is `queue-template.sh`, with scheduler `queue_template.py` and comparator `compare_runs.py`
in the same directory. See [Archived proof](#archived-proof) for the launch command.

| Proof | Requested / capped / observed | Result | Wall (s) | Corpora (s) | Scored (s) | Inherited (s) | Broad (s) |
|---|---|---|---:|---:|---:|---:|---:|
| `proof-1` | 1 / 1 / 1 | Archive pins passed | 12153.36 | 1141.59 | 7288.44 | 3474.33 | 241.94 |
| `proof-wide` | 12 / 12 / 12 | Parity passed | 3740.77 | 611.80 | 1827.05 | 1136.15 | 159.11 |

- **Breaks.** Each width caught 140 of 141 scored mutations at N=2000 with the archived `plane-facet-skip` crash (`CRASHED (exit 1)`) as the sole miss. At N=200 each width completed all 118 inherited runs (110 harness exits 0, eight exits 1) and all eight broad runs (eight harness exits 1). See `scored/`, `inherited/` and `broad/` under each proof directory.
- **Corpora and parity.** Both N=20000 G3D corpus copies and the N=20000 HG2D fills corpus passed at each width with their exact archive pins, including 77755 G3D divide repairs. Each `compare.tsv` has 273 rows (267 mutations, three matrix summaries and three corpora). The files match byte for byte, and `compare.diff` is empty. See `corpora/` and `compare.tsv` under each proof directory.
- **Concurrency and resources.** The private proof sped up by 3.25×. At width 12, observed overlap was three corpora overall, two G3D corpora, 12 scored harnesses, 12 inherited harnesses and eight broad harnesses. The wide run's sampled peak per slot was 588,349,440 bytes RSS (about 590 MB) and 3,036,946,432 bytes scratch (about 3.0 GB). See `proof-1.log`, `proof-wide.log`, and each run's `timings.json` and worker inventories.
- **Wine-free checks.** The implementer recorded passing selector and verdict checks, five lints, three self-tests and 161 identical data images with 296 passing self-test cases. The final verdict check replayed 1,116 archived invocation triples. The comparator self-test replayed 273 archived rows and exercised archive and width drift independently. See `implementer.md` and the `fix-*.log` and `setarch-*.log` evidence.
- **Locked phase.** The proof timings cover the private queue. Flights, frames, Direct3D, register checks and sound controls run serially under `~/openfs98-verify/wine.lock` after private workers drain. The locked plan's game commands and g2k's 3–4 h end-to-end target remain to be measured on the next story queue.
