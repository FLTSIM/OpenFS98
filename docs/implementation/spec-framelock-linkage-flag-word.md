---
title: 'FRAMELOCK skips the +0x10 Linkage flag word'
type: 'bugfix'
created: '2026-12-18'
status: 'done'
route: 'oneshot'
review_loop_iteration: 0
context: []
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** FRAMELOCK's register tracer stops walking a module's Linkage at the first nonzero out-of-image dword. CHAIN, FE and WINDOW keep a flag word (`0xe0000000`, `0xd0000000`, `0xc0000000`) at `+0x10` before their services, so every slot after it is skipped; FE in particular records no service slots, leaving its register contracts resting only on fediff's directed vectors.

**Approach:** Give FRAMELOCK the same `+0x10` exception as `tools/dumplinkage.py`: ignore a non-pointer dword at offset 4 when deciding where the Linkage ends, while still wrapping only in-image code pointers. Record the change and verification evidence in `docs/implementation/deferred-work-resolved.md` and remove the deferred entry.

</frozen-after-approval>

## Implementation Notes

- `tools/drive/framelock.c` `wrap_module`: when checking for the end-of-table sentinel, skip the recognized `+0x10` flag word (`offset == 4` and value `0xe0000000`, `0xd0000000` or `0xc0000000`, the only three retail modules with a non-image dword there; scan in `~/openfs98-verify/framelock-fix/linkage-flags.txt`). Do not change how code pointers are selected or wrapped, or touch FACIL's stack-neutral tracing.
- `docs/implementation/deferred-work.md`: remove the FRAMELOCK FE entry; add the resolved entry with test evidence under a `Resolved by ...` section in `docs/implementation/deferred-work-resolved.md`; log the newly visible FE/CHAIN/WINDOW register findings and uncalled-function coverage as a new deferred entry at the end of the file.
- Docs: `docs/tools.md` notes FRAMELOCK's frame logging is what stays unchanged; `docs/modules/fe.md` describes the `+0x10` dword as the `0xd0000000` flag rather than a service.
- Files touched: `tools/drive/framelock.c`, `docs/implementation/deferred-work.md`, `docs/implementation/deferred-work-resolved.md`, `docs/tools.md`, `docs/modules/fe.md`, this spec.
- Result (2026-12-18, evidence in `~/openfs98-verify/framelock-fix/`): pre-fix FRAMELOCK (`fe-before.log`, compiled from HEAD's `framelock.c`) gave `0 of 0 slots called have a finding` on FE. `tools/ofs framelock` rebuilt `bin/hg2d-diff/FRAMELOCK.DLL` cleanly (`build.log`; arena, codegen, div and keep lints passed). Fixed `tools/reg_contracts.sh FE` (`fe.log`, 42 s, exit 1 because the register comparison has BREAKS) recorded 16 of FE's 31 Linkage functions (`+0x18` 5,235 calls through `+0x7c`), 16 findings, with all four flights `same identical` frames. Fixed `tools/reg_contracts.sh CHAIN WINDOW` (`chain-window.log`, exit 1) recorded 3 of 5 and 6 of 32 functions called, 3 and 6 findings, with all eight flights `same identical`. Raw per-slot values are in `{fe,chain-window}/<module>/<flight>/{retail-a,ours}/regs.txt`.

## Verification

**Commands:**
- `tools/ofs framelock` -- expected: exits 0 and rebuilds `bin/hg2d-diff/FRAMELOCK.DLL`.
- `REG_CONTRACTS_OUT=~/openfs98-verify/framelock-fix/fe tools/reg_contracts.sh FE` -- expected: exit 1 (register BREAKS), `16 of 16 slots called have a finding`, all four `runs` lines `same identical`; before the fix it reported `0 of 0 slots called have a finding`.
- `REG_CONTRACTS_OUT=~/openfs98-verify/framelock-fix/chain-window tools/reg_contracts.sh CHAIN WINDOW` -- expected: exit 1, `3 of 3` and `6 of 8` slots called with findings, all eight `runs` lines `same identical`.

## Review Triage Log

- Evidence paths no longer exist for FE (`bin/reg-contracts` is wiped per run): medium — real; reran with distinct `REG_CONTRACTS_OUT` dirs under `~/openfs98-verify/framelock-fix/` (`fe/`, `chain-window/`) and updated all evidence references.
- Frame verdicts conflated with register-contract results: medium — real; evidence and Verification now distinguish `same identical` frame runs from exit 1 caused by register BREAKS.
- Verification omitted CHAIN/WINDOW checks and expected counts: medium — real; added the CHAIN/WINDOW command and exact expected counts to Verification.
- `offset != 4` exception broader than flag-word fix: medium — real; restricted the exception to `0xe0000000`/`0xd0000000`/`0xc0000000` at offset 4, so any other out-of-image dword at `+0x10` still terminates the walk; a scan of every retail module's Linkage `+0x10` shows only CHAIN, FE and WINDOW have an out-of-image value there (`linkage-flags.txt`).
- No regression test for non-flag modules or negative sentinel: low rejected — the flag-restricted condition preserves the old sentinel break for any non-flag value, and the retail module scan covers all existing Linkages; a standalone Windows-DLL unit harness would add more machinery than the guard.
- Coverage reported without uncalled-slot caveat: low — real; spec, resolved and deferred entries now state 16/31 FE, 3/5 CHAIN and 6/32 WINDOW functions called.
- Deferred entry omitted per-slot finding details: low — real; deferred entry names all finding types and points to preserved logs with the full per-slot output.
- New heading reparented unrelated entries: high — real; moved the new heading and entry to the end of `deferred-work.md`, restoring the Story 1.7 section flow.
- Related documentation stale or untouched: low — real in part; updated `docs/tools.md` and `docs/modules/fe.md`. `docs/preflight.md`'s statements are a historical survey dated before the fix and were not rewritten.
- FACIL stack-neutral tracing caveat dropped: medium — real; restored in the resolved and deferred entries.
- No before-fix baseline evidence: medium — real; compiled HEAD's `framelock.c` to a temporary FRAMELOCK DLL, ran FE, and preserved `fe-before.log` showing `0 of 0 slots called`.
- Spec lacks acceptance criteria and review record: false for missing template sections (oneshot route deletes them by design); status and Review Triage Log are now finalized and Verification lists the pass/fail expectations.

