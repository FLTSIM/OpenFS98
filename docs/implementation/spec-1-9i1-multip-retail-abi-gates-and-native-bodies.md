---
title: 'Story 1.9i: MULTIP''s stack and register shims are retail-only, and its C bodies are proven'
type: 'refactor'
created: '2026-12-21'
status: 'done'
baseline_commit: '2744ad472481b87e1ac08f148b1426b04aedab99'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/modules/multip.md', '{project-root}/OpenFS98/docs/implementation/spec-1-9h2a-controls-bridge-entries-explicit.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** MULTIP has 32 hand-written register shims plus the dispatch cases, behind 19 gates in 15 of its `.inc` files. They are gated on `__i386__`, so every i386 build takes them. With the retail ABI off MULTIP does not link: the asm names stdcall symbols such as `_multip_lobby_connect@4`. The C twins in the `#else` branches have never been compared with retail.

Most shims carry no typed value. They keep retail's stack depth so that uninitialised stack words match (MULTI-6, MULTI-15), or hand incoming EAX back to CHAIN, which overwrites it (CHAIN `20661220`).

**Two lobby values are defined in retail and missing in our C.** Retail passes the address of its own argument cell as an output cell, so the cell starts with that argument:
- `2085aa3f`, explicit-connection start: the lobby factory's output cell starts as the connection pointer. The C twin starts it as NULL.
- `2085abd4`, Connect: the output cell starts as the lobby pointer. Our C, which the retail build uses too, leaves it uninitialised.

Both matter when the callee does not write its output. The factory's result is ignored, so its failure is such a case.

**Approach:** give both cells retail's value. Keep the asm verbatim for the retail build and gate it on the retail ABI. The existing C twins become the native bodies. Prove them against retail: build them once with stdcall kept, and run the whole harness with the uninitialised words and incoming EAX set to 0 on both sides. Then run the real ABI-off DLL, with native CHAIN, in a probe.

**One slice is enough.** Trace: `/media/steve/Data/openfs98/p19i/trace.md`.

## Boundaries & Constraints

**Always:**
- **Two steps, checked separately.**
  - Step A, gates only: `MULTIP.DLL` and the difftest `MULTIP_ours.dll` equal the baseline's after masking the PE timestamp, the checksum and the export directory's timestamp. No asm text changes.
  - Step B, the Connect cell: the retail build's compiled assembly differs from step A's in `multip_lobby_connect` only, by one added instruction.
- **The added instruction** is `mov [esp+0x1c],eax` (`89 44 24 1c`), before the `lea` result is passed to Connect. EAX holds the lobby pointer and `[esp+0x1c]` is `connected`. It is right against the CD: `2085abd0` loads the lobby from `[esp+4]`, `2085abd4` takes the address of that same cell, `2085abda` pushes it as Connect's output, and `2085abed` reads it back. So on the CD the cell holds the lobby pointer when Connect is entered. If Connect returns 0 without writing, retail goes on with the lobby pointer; ours goes on with stack garbage. When Connect writes its output, nothing changes.
- **Defined pointers (`multip_lobby.inc`):** `multip_lobby_connect` starts `connected` as `lobby`, in both builds. The C twin of `multip_lobby_start_connection` starts `lobby` as `connection`. The C twin of `multip_lobby_start` keeps NULL: retail's cell there, `[esp+4]` of its own frame (`2085a9e2`), is never initialised.
- **`src/multip/multip.c`:** before the first `multip_*.inc`, define `MULTIP_RETAIL_SHIMS` when `FS98_RETAIL_ABI` is defined and `MULTIP_NATIVE_BODIES` is not. `MULTIP_NATIVE_BODIES` is a build flag for the harness only.
- **The 19 `#if defined(__i386__)` gates in `src/multip/*.inc`** become `#if defined(MULTIP_RETAIL_SHIMS)`. The two `FS98_RETAIL_ABI` gates in `multip_textures.inc` (G3D `+0x64`) stay as they are.
- **`multip_dispatch_cases.inc:23`:** the C case for `0x1015` casts away `const`. `multip_handle_1015` consumes the packet's count in place, as retail does (`2085279b`).
- **Native values for what retail leaves undefined.** Each is a fixed 0:
  - sent: the 1018 and 1019 padding words, message 1000's tail, the DPNAME reserved word (MULTI-6), the last four bytes of 1014 and of 1013's reply (MULTI-15);
  - received: message 1019's three position padding words, latitude, longitude and altitude (retail `20852b30`, entry ESP-0x24, -0x1c, -0x14; `multip_updates.inc:133`). They reach the player record and the model;
  - the command callback's two position padding words (`20853ef0`);
  - `multip_lobby_start`'s lobby cell;
  - incoming EAX in the interval, sync, model-send, texture-send and shutdown callbacks.
- **Harness, retail mode:** `multipdiff.exe` keeps its painted words, comparisons and pins. New vectors, in both modes:
  - retry boundary (`multip_control_updates.inc`, callback mode, `number % 12 == 1`): `+0x194` = `number % 7 + 2 * (1 + number % 5)`. Elapsed then equals the retry period, which no scenario reaches today;
  - lobby output cells (`multip_lobby.inc`): the Connect stub logs what its output cell holds on entry, and the factory stub does so for the explicit-connection start. `lobby_start`'s cell is not logged, because it is undefined;
  - lobby outputs not written: for the explicit-connection start, `number % 11 == 3`, the factory returns -1 and writes nothing, and the connection block's first word points at the lobby vtable, so retail goes on with the connection as its lobby. For `number % 11 == 7`, Connect returns 0 and writes nothing, and the lobby vtable has a QueryInterface. The settings, Release and QueryInterface stubs log which object they get;
  - dispatch: `test_texture_send` and `test_weather` also run with routing on. Today `test_dispatch` never sends 1013, 1014 or 1015 through the dispatcher. A build that skips any one of the three passes today's dispatch and lifecycle suites, in the retail asm too.
- **Harness, zero mode:** a second program, `multipdiff_zero.exe`, from the same source with `-DMULTIPDIFF_ZERO_RESIDUE`. Only inputs change: every painted stack word, the seeded EAX, the planted `0x89abcdef` reserved word and `s_control_padding` are 0. The comparisons are the same code. Every coverage guard stays. The guards that count completions by their reserved word (`multip_lobby.inc:237-238,265`, `multip_init.inc:259,277`) compare with the lane's planted value, `0x89abcdef` or 0, so nested player creation and toggle completion must still be reached.
- **Native lane:** `tools/ofs multipdiff-native-run` builds MULTIP with `-DMULTIP_NATIVE_BODIES` and runs `multipdiff_zero.exe`. 0 differ in every suite.
- **Retail bodies in zero mode** also give 0 differ. This shows that zero mode is a fair input.
- **`N` of at least 1200** for any judged run. Below scenario 625 the `updates` suite never runs message 1019's copy.
- **Gate inventory:** a check preprocesses MULTIP in the three configurations (retail ABI, retail ABI with `MULTIP_NATIVE_BODIES`, ABI off) and lists the naked functions. The retail list is the 32 names in the Code Map; the other two are empty. Prototype: `/media/steve/Data/openfs98/p19i/pilot/gates.sh`.
- **ABI-off probe, executed.** MULTIP and 1.9h2b2's CHAIN are built with an empty `retail_abi.h` (mingw i686) and called by a small program. Its stand-ins for the host, the other modules and DirectPlay use the same `FS98_STDCALL` as the code under test, which is cdecl there. It needs:
  - every call into MULTIP made with sentinels in ebx, esi, edi and ebp, and ESP equal before and after;
  - all 11 Linkage entries, all 15 CHAIN callbacks (list in the Code Map) through native CHAIN's add, dispatch and remove, all 31 dispatch cases and one unknown tag;
  - every DirectPlay and lobby method MULTIP calls and every callback it hands out (provider, session, group, player and player-name enumeration, and the options dialog's), with arguments checked and a hit count per slot;
  - one control: the same program with stdcall DirectPlay stand-ins must fail.
  Linking alone proves nothing: the pilot's stdcall control links and then crashes. Prototype: `/media/steve/Data/openfs98/p19i/pilot/probe/probe.c`.
- **ABI-off object:** no new compiler warning; its asm is x87 (memory operands and `fnstsw %ax`) and `.set`/`.globl` only.
- **Breaks:** a catch is exit 1 with a non-zero `N differ`. The 456 existing rows keep their verdicts.
- Break suites run from a frozen copy. Wine runs use a private prefix.

**Ask First:**
1. **Commit the native lane** (the flag, `multipdiff_zero.exe`, the target and its break rows), or keep it as evidence only? *Recommendation: commit it.* It is the only test of the bodies that native builds will use.
2. **Fixed 0 / NULL for the values retail leaves undefined, as listed above.** MULTI-6 and MULTI-15 already say 0 for the sent words. New here: message 1019's three received padding words, the command padding, incoming EAX and `multip_lobby_start`'s cell. *Recommendation: yes.* Retail has no definite value for any of them.
3. **The Connect cell changes the shipped `MULTIP.DLL`** by one instruction, to match retail. *Recommendation: yes.* It follows the rule to match retail wherever its value is definite. Without it, 846 of 1,200 lobby scenarios differ from the CD once the cell is logged.
4. **Register entries.** Extend MULTI-6 with message 1019's three received padding words (marker at `multip_updates.inc:123`) and the command callback's two (GLOBAL `+0x560`/`+0x568`, marker at `multip_commands.inc:145`)? *Recommendation: yes,* no new id.
5. **Message 1000's tail when 1019 was sent just before it** already differs from retail in our build. Its bytes are undefined, and receivers ignore them. *Recommendation: record it in `docs/open-differences.md` and change nothing.*
6. **The new vectors change inputs of some `control_callback` and `lobby` scenarios, and the dispatch suite runs two more families.** *Recommendation: accept.* Each one catches a mutation that nothing sees today.

**Settled, not asked:** real Windows DirectPlay with the retail ABI off. AD-24 has `fs98win32` serve DPLAY, and AD-4 fixes the platform's default convention for native code; Story 11.2 builds it. The only Windows i386 product is `win32-retail`, which keeps stdcall (`abi.h:24`), and native Windows is x64, where there is one convention. HOST calls DirectSound's COM methods through the same macro (`host.c:3266`). So the ABI-off i686 build is a test build and never loads the real `dplayx.dll`.

**Never:**
- Change retail-build behaviour beyond the Connect cell, or any asm text.
- Weaken a comparison, lower a baseline, or count a crash as a catch.
- Touch CHAIN (1.9h2b2 owns it), G3D, or MULTIP's x87 helpers.
- Fix a retail bug. Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above. 1.9i2 is dropped. The code starts after 1.9h2b2 lands.

</frozen-after-approval>

## Code Map

- `src/multip/multip.c:541` -- first `multip_*.inc`; the new macro goes above it. `:1194-1251` test table. `:821,844` thread procedures, already `WINAPI`.
- Gates (19): `multip_commands.inc:145`; `multip_control_updates.inc:23,121,138`; `multip_dispatch.inc:54,121`; `multip_init.inc:32`; `multip_lifecycle.inc:86`; `multip_lobby.inc:42`; `multip_model_send.inc:108`; `multip_options.inc:34`; `multip_players.inc:220`; `multip_state_messages.inc:90`; `multip_texture_send.inc:138`; `multip_tick.inc:113`; `multip_toggle.inc:2`; `multip_updates.inc:123`; `multip_weather.inc:29,87`.
- The 32 naked functions, without `multip_`: `app_dispatch`, `command_callback`, `control_callback`, `control_changes`, `control_publish`, `handle_1013`, `handle_1019`, `init_callback`, `interval_callback`, `lobby_apply`, `lobby_host`, `lobby_join`, `lobby_start`, `lobby_start_connection`, `maintenance_callback`, `message_1000`, `message_1014`, `message_1018`, `message_1019`, `model_send_callback`, `options_sync`, `player_create_local`, `player_start`, `receive_callback`, `receive_dispatch`, `selection_follow`, `session_complete`, `session_toggle`, `shutdown_callback`, `state_publish`, `sync_callback`, `texture_send_callback`. CD addresses are in the trace.
- The 15 CHAIN callbacks: `init`, `shutdown`, `session_frame` (list 0x14); `control` (1); `receive` (1 and 9); `sync`, `interval`, `maintenance`, `guidance`, `model_send`, `texture_send` (2); `command` (0xc); `players_draw` (0x10); `selection_frame` (0x13); `track` (0x19).
- `src/multip/multip_lobby.inc:14` Connect's cell; `:138` the explicit-connection twin; `:128` `multip_lobby_start`'s twin.
- `src/multip/multip_dispatch_cases.inc` -- C cases `:1-31`, asm `:33-157`.
- `include/fs98/retail_abi.h`, `abi.h:24` -- `FS98_RETAIL_ABI`; `FS98_STDCALL` is empty without it.
- `tools/difftest/multip_dispatch.inc:104-131` -- the routed suites. `multip_lobby.inc:10-37` the lobby stubs.
- `tools/difftest/multip_{tick,weather,control_updates,state_messages,dispatch,lifecycle,lobby,init,whole,dialogs,local,commands,updates}.inc` -- the painters. `/media/steve/Data/openfs98/p19i/pilot/zero_paint.py` lists the edits that gave 0 differ; `s_control_padding` came later. `pilot/vec2.py` has the lobby and dispatch vectors.
- `tools/multip_breaks.py` -- `build_variant` needs the flag for native rows; the native rows run `multipdiff_zero.exe`. Each row's text must occur once in the joined source.
- `cmake/steps/difftests.cmake:172`, `cmake/targets.cmake:587-632` -- harness build, run and break targets.
- Docs: `docs/modules/multip.md:370,1019,1305` (twins "not validated"), `docs/open-differences.md`, `docs/retail-bugs.md:528,537` ("non-i386 targets" becomes "with the retail ABI off"), `docs/tools.md:82,516`, `docs/implementation/deferred-work.md` (the 1.9i entry).

## Mutation Manifest

Pilot result at N=1200, zero mode, given as differing scenarios. All exit 1. The ids carry a `twin-` prefix there. Text and edits: `/media/steve/Data/openfs98/p19i/pilot/twin_rows.py`.

| ids | suite | pilot |
| --- | --- | --- |
| `native-interval-eax`, `native-sync-eax`, `native-maintenance-word` | tick | 1200, 240, 268 |
| `native-command-pad-lat`, `native-command-pad-lon` | commands | 474, 474 |
| `native-publish-1018-pad`, `native-publish-1019-pad`, `native-publish-1000-tail` | control_updates | 316, 62, 17 |
| `native-publish-normalise`, `native-control-elapsed`, `native-control-velocity-raw` | control_callback | 18, 83 (with the new vector; 0 without), 106 |
| `native-dispatch-1008`, `native-dispatch-1017-time` | dispatch | 320, 1200 |
| `native-dispatch-unknown`, `native-receive-normalise`, `native-receive-null-payload`, `native-complete-flag` | lifecycle | 727, 589, 386, 328 |
| `native-host-order`, `native-join-flag`, `native-apply-flags`, `native-lobby-release`, `native-start-connection`, `native-toggle-observer` | lobby | 358, 308, 188, 96, 171, 29 |
| `native-init-ignored`, `native-init-reloc`, `native-shutdown-ignored` | init | 150, 358, 150 |
| `native-model-send-eax` | model_send | 485 |
| `native-texture-send-eax` | texture_send | 1169 |
| `native-options-sync` | dialogs | 5 |
| `native-create-local-word`, `native-start-word` | local | 1164, 1200 |
| `native-1000-tail`, `native-1018-pad`, `native-1019-pad` | state_messages | 361, 1150, 1150 |
| `native-1019-lat`, `native-1019-lon`, `native-1019-alt` | updates | 56, 56, 56 |
| `native-changes-skipped` (the `multip_control_changes` twin returns 0) | control_updates, control_callback | 1200, 754 |
| `native-start-lobby-cell` (NULL again), `native-connect-cell` (NULL) | lobby | 93, 846 |
| `native-dispatch-skip-<tag>`, the case returns 0 (27 tags) | dispatch | 1000: 1085, 1001: 800, 1002: 800, 1003: 1200, 1004: 660, 1007: 504, 1008: 320, 1009: 320, 100a: 800, 100c: 1200, 100d: 1200, 100e: 1200, 100f: 1200, 1010: 600, 1011: 1200, 1013: 600, 1014: 1200, 1015: 600, 1017: 1200, 1018: 640, 1019: 1200, 101a: 1200, 101b: 1200, 101c: 1193, 101d: 1200, 101e: 1200, 101f: 1200 |
| `native-dispatch-skip-<tag>` (3 tags) | lifecycle | 1005: 480, 1006: 1162, 1016: 1164 |
| `native-1014-word`, `native-1013-word` | weather | 1200, 600 |
| `control callback retry boundary` (`jbe 8f` to `jb 8f`) | control_callback, normal lane | 83 with the new vector |
| `control publish normalise` (drop `sbbl`) | control_callback, normal lane | 18 |
| `dispatch 1013 bypass`, `1014`, `1015` (the asm case calls handler 1012) | dispatch, normal lane | 600, 1200, 600 with the new families; 0 without |

Every row is on the native lane except the last three, which edit the retail asm in the normal lane. There is no skip row for 1012: retail's handler is `xor eax,eax` / `ret 0xc` (`20852230`), so skipping it changes nothing.

## Tasks & Acceptance

**Execution:**
- [x] Harness first, on the unchanged tree: the vectors and zero mode. 0 differ in both modes with today's MULTIP, except the suites that log Connect's cell. In the pilot these are `lobby` (846), `init` (229) and `whole` (415). All three must go to 0 in step B.
- [x] Step A, `src/multip`: the macro, 19 gates, the 1015 cast, the marker comments if approved. Check identity.
- [x] Step B: the two lobby initialisers. `lobby`, `init` and `whole` 0 differ.
- [x] The gate inventory, the ABI-off probe, the native lane target and the break rows; refresh the break snapshots and verdict lists if their lints ask for it.
- [x] Evidence run and docs.

**Acceptance Criteria:**
- **Identity:** step A's MULTIP DLLs equal the baseline's with the three stamps masked. Step B's compiled assembly differs from step A's by the one instruction in `multip_lobby_connect` (code after it moves in the DLL). Every other module is identical.
- **Gates:** the inventory gives 32, 0 and 0. With one gate changed to `FS98_RETAIL_ABI` it must fail.
- **Difftests:** N=20000, every suite of the default run 0 differ, in three runs: retail bodies painted, retail bodies zero, native bodies zero. The texture suite's 34,958 matching pointer faults stay.
- **Breaks:** 456 existing rows caught, all new rows caught.
- **ABI-off:** the probe passes with every slot hit, and its stdcall control fails. The same build of `2744ad4` does not link.
- **Lints:** `check_keep_entries.py`, `check_arena.py`, `check_retail_bugs.py`, `check_div_asm.py`, `check_break_verdicts.py`, `check_data_image.py --hash MULTIP bin/MULTIP.DLL`.
- No flight is needed. The one changed function runs only when the host returns a lobby connection block (`2085a9da`) or an init event hands one over (`2085116d`).

## Verification

- `tools/ofs multipdiff-run`, `tools/ofs multipdiff-native-run`, `tools/ofs multip-breaks`, the ABI-off build, the lints above.
- **Known limits.** The native lane checks results, not ECX or EDX at the exits; no reader is known. `multip_init_callback`'s allocation cell starts as its code argument in retail (`208510c5`) and is uninitialised in the C twin. The host's allocator always writes it (`host.c:272`), so nothing can see the difference.

**Results (2026-12-22, `/media/steve/Data/openfs98/p19i1`):**
- `multipdiff` at N=20000: retail bodies painted, retail bodies zero and native bodies zero, 0 differ in all three; 34,958 texture-path faults, as before.
- Breaks at N=1200: all 535 caught. 534 ran before the code review; the lobby slice, with the added row, ran again after it.
- The retail-ABI `MULTIP.DLL` differs from the baseline by one instruction, in `multip_lobby_connect`; the other 179 PE files are equal with the stamps masked.
- `check_multip_gates.py`: 32, 0 and 0, shipped and test builds; its self-test passes.
- ABI-off probe: 6,406 checked calls direct and 15,963 wrapped, 0 bad; all 14 broken builds are rejected in both modes; the stdcall control crashes in both.
- Lints: break verdicts, break selectors, build wiring, keep entries, arena, retail bugs, divides, ABI headers, raw dumps, modules/ofs and codegen overrides pass.
- Game start with the whole build in a private copy of the game: PASS, 27 of 27 modules, 95 gauges.
- Not run: a flight, the real `dplayx.dll`.

## Implementation Notes

- Evidence: `/media/steve/Data/openfs98/p19i1` (`implementer.md` has the results, `probe/` the ABI-off probe).
- The five new rows that edit the retail asm are in `SHIM_MUTATIONS` and the native ones in `NATIVE_MUTATIONS`, so that the tables of
  the 456 inherited rows stay byte-equal for `check_break_verdicts.py`. The manifest says "the last three" for the normal-lane rows; they
  are five, in its last three lines.
- `native-changes-skipped` is two rows, one per suite: the second is `native-changes-skipped-callback`.
- The manifest's `native-host-order` changes a value, not an order. It is kept as the manifest has it, and `native-host-store-order` was added
  after the code review: it moves the host's three stores past the group creation.
- `multip_dispatch_cases.inc` is included twice, so each of its texts occurred twice in the runner's joined source. The runner now puts the asm
  half in the first place and the C half in the second. The joined sources build the same DLLs as the tree, in both lanes.
- `multipdiff-native-run` builds in its own folder, `bin/difftest/multip-native`, and copies retail UTIL there. `multipdiff-run`,
  `multip-breaks` and `multip-acceptance` relied on another target to put `UTIL_retail.dll` in `bin/difftest`; they now copy it themselves.

## Later slice (optional)

**1.9i2, the retail dispatcher on the shared C switch.** Replace the asm cases (`multip_dispatch_cases.inc:33-157`) with the C switch in the retail build too. A small entry adapter would capture the words 1013 and 1019 read, at `app_dispatch` entry (1019: E-0x40, -0x38, -0x30; 1013: E-0xcc) and pass them as parameters. It removes about 125 lines of asm and changes the shipped DLL, so it needs the full queue and flights. *Recommendation: drop it.* After this slice the C switch is already tested, and the asm is retail-only.
