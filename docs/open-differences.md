# Open differences

Known places where OpenFS98 differs from retail or has not been shown to match it, so
they are not lost. Delete an entry when it is fixed, and record the fix in the module's
document. Results here are from 2026-11-01.

## What currently matches

All retail against all ours (`tools/frames_many.sh`, one `tools/hg2d_frames.sh` a flight).
Retail runs with `SEHFIX.DLL`, because without it retail is the side that freezes
([wine.md](wine.md)), and ours without.

- **Every flight, nobody flying:** all 74, 900 passes, every frame checksum identical;
  rerun 2026-11-02 with every current build and all five English DLLs swapped.
- **Flown by script, software renderer:** seven scenarios from `tools/fly_scripts.py`
  (`controls`, `systems`, `views`, `avionics`, `slew`, `toggles`, `keys`) on `PARIS`,
  `STGEORGE`, `KAUAI`, `NEWYORK`, `LEARLON`, `HONGKONG`, `BELLWTC` and `CVINSON`, 900 passes:
  all identical. `keys` goes through real key messages, the others post commands.
- **Flown by script, Direct3D:** `controls`, `views` and `systems` on `PARIS` and `LEARLON`,
  900 passes: scene and draw counts equal, eight screenshots each 0 pixels apart. Also the
  earlier eight flights with nobody flying, 500 passes.
- **By hand, on a real display, briefly:** no freeze without `SEHFIX.DLL`, and resizing the
  window works.

**Crashes need care.** A crash pauses the sim until its sound ends, in real time, so with
sound neither retail nor ours repeats: the pass it resumes on varies, and two runs can agree
by chance. `ANTILLES` and `STKITTS` do this with nobody flying. Without DirectSound retail
and ours are byte-identical, six runs out of six on `ANTILLES` and on `STGEORGE` flown with
`avionics`. So `frames_many.sh` retries any failure without sound and says so. A real
difference still differs. The cost is that those runs do not compare the crash's timing with
sound, and no comparison hears sound at all.

**Do the scripts reach anything?** `tools/fly_coverage.sh` removes each step in turn. On
`LEARLON`, 98 of 113 steps change the frames. These 15 do not, so frames say nothing about
them there: `SMOKE_TOGGLE` (twice), `ANTI_ICE_TOGGLE`, `ZOOM_1X`, `PAN_LEFT`, `PAN_UP`,
`PAN_RESET`, `BAROMETRIC`, `AP_NAV1_HOLD`, `AUTO_THROTTLE_ARM`, `SIM_RATE`, `SOUND_TOGGLE`
(twice), `LANDME_TOGGLE` (twice). On `PARIS`, gear and spoilers do nothing either.

**Do they catch bugs?** Deliberate breaks in CONTROLS, each caught: throttle cut to the wrong
value, `VIEW_RIGHT` looking the wrong way, gear toggle removed, heading hold removed, slew
step doubled. Two were not: see [Unsettled questions](#unsettled-questions).

## Our modules alone in a retail game

Each of our modules alone, everything else retail (`HG2D_FRAMES_ONLY`), matches all-retail frame
for frame on `PARIS` flown with `controls`, `LEARLON` with `avionics`, `NEWYORK` with `views`
and `KAUAI` with nobody flying, 300 passes without sound. This is how a problem is bisected to
one module, and it is where one module's expectations of another's registers show.

`tools/reg_contracts.sh` runs that and compares, slot by slot, what every Linkage function
received and left in all seven registers (FRAMELOCK wraps them; `tools/reg_contracts.py` says
how to read it). With retail callers, a slot that retail leaves a register alone in and ours
does not is a broken contract. The sweep of 2026-11-01 never saw a slot of
CHAIN, FE or WINDOW, and a module without one passed; since Story 1.9j1 that fails, and those three
modules' findings of 2026-12-18 are fixed since Story 1.9j2 (below). The check now flies 900 passes. The sweep found 18 broken contracts, now fixed with entries from
`include/fs98/keep.h`:

| module | slots | what retail keeps | class | seen in the game |
| --- | --- | --- | --- | --- |
| NUMERIC | `+0x18`, `+0x1c`, `+0x20` | ecx | c | retail ATC printed the ATIS ceiling as `Scattered -` |
| ATC | `+0x20`, `+0x24` | eax, ecx, edx | c | |
| WEATHERM | `+0x24` | edx | an adapter since 1.9j5a2 (ecx and edx as the last UTIL call left them) | |
| DYNAMIC | `+0x18` | edx | c | |
| MAIN | `+0x94`; guarded `+0xc0` | edx; ecx, edx | c | WEATHERM forwards edx from `+0x94` |
| HG2D | `+0x70`, `+0xac`, `+0xb4` | edx | c | |
| HG2D | `+0x24` | ecx holds the third argument | c | |
| HG2D | `+0x7c` | ecx, edx | thunk-out (retail-only carry result) | |
| HG2D | `+0x88` | edx | c (colour remap takes the upper word from Linkage) | |
| HG2D software | `+0x1c`, `+0x2c`, `+0x30`, `+0x3c` | eax and ecx, plus edx with the colour byte in dl when selected | retail ABI output adapter | MAIN and WINDOW can forward results |
| HG2D software | `+0x34`, `+0x38`, `+0x40`, `+0x44` | eax, ecx and edx | retail ABI output adapter | G3D opcode `0x27` uses `+0x44`'s ecx high half |
| HG2D software | `+0x20` | all seven registers and status flags | retail ABI no-op | |
| HG2D software | `+0x48`, `+0x50`, `+0x74`, `+0x78`, `+0x80`, `+0x84` | path-dependent eax, ecx and edx | retail ABI output adapter | G3D can forward results |
| HG2D software | active `+0x4c`, `+0x54` | path-dependent eax, ecx and edx, with ebx, esi and edi preserved | retail ABI output adapter | PANELS reads its own ebx after active `+0x4c` |
| HG2D software | fallback `+0x4c`, `+0x54` | surface in eax, ecx and edx preserved, ebx/esi/edi rotated | retail ABI output adapter | Our G3D bridge restores ebx, esi and edi and cannot propagate the rotation |
| HG2D device | `+0x1c`, `+0x2c`–`+0x3c`, `+0x48`, `+0x50`, `+0x74` | path-dependent eax, ecx and edx | retail ABI output adapter | G3D and WINDOW can forward the outputs |
| HG2D device | `+0x20` | all seven registers and status flags | retail ABI no-op | |
| HG2D device | `+0x24` | path-dependent eax, ecx and edx, and HG2D-9's ebx | retail ABI output adapter, typed point result in ABI-off | opcode `0x36` consumes the point tail |
| HG2D device | `+0x40`, `+0x4c`, `+0x54`, `+0x78` | cursor, vertex delta and remaining capacity in eax, ecx and edx | retail ABI output adapter | G3D forwards ecx and edx |
| HG2D device | `+0x44` | path-dependent eax, ecx and edx | retail ABI output adapter | opcode `0x27` reads ecx's upper half at `206f1a10` |
| FE | `+0x18` | ebx, esi, edi rotated after scene state 4 (FE-18-PUSH) | retail ABI output adapter | G3D forwards the rotation |
| FE | `+0x40` | the caller's edi as the too-big block's destination (input); ebx, esi, edi rotated on status -1 (FE-40-CONVENTION) | retail ABI adapter; native reads into `buf` | DYNAMIC's probe |
| FE | `+0x84`, `+0x88` | the stack words at entry `esp - 0x120`, `- 0x11c` (input: FE-84/88-LEFTOVER) | retail ABI adapter; native word 1 | FACIL's runway rows (FACIL-8) |
| FE | `+0x28`, `+0x2c`, `+0x54`, `+0x60`, `+0x68`, `+0x6c` | path-dependent ecx and edx, `+0x6c`'s whole eax, and the carry of `+0x54`, `+0x68` | retail ABI output adapter | no reader found |
| FE | `+0x40` | ecx and edx of the caller, of its own file close, of the areas' rebuild or of the area test | retail ABI adapter, the pair on its stack | no reader found |
| FE | `+0x18` | ecx and edx by exit ([fe.md](modules/fe.md)), carried through the C body | retail ABI adapter | no reader found |
| FE | `+0x30`, `+0x44`, `+0x50`; `+0x5c` | ecx, edx; edx | c | |
| CHAIN | `+0x1c`; `+0x04` | ecx, edx and carry by path; edx | retail ABI output adapter; c | no reader found |
| WINDOW | `+0x20`; `+0x5c` | eax, ecx, edx and carry; edx | retail ABI output adapters | G3D carries ecx and edx, no use found |
| CONTROLS | all 15 Linkage cells, the three CHAIN callbacks, the mouse hook | the caller's eax, ecx, edx, ebx, esi, edi into the model (input: only AX at `+0x24` is read, CTL-10); the model's eax, ecx, edx back | retail ABI `CT_ENTRY` stubs. ABI-off typed entries zero the model and return eax. DEMO's ABI-off companion returns the `0x40` continuation | retail DEMO reads `+0x44`'s ecx (DEMO-3). Retail-ABI CHAIN passes a callback's edx on (CHAIN-1); nothing reads it |
| CHAIN | `+0x20` and every callback it calls | the list block, first argument, depth, slot, offset, index and second argument in eax, ecx, edx, ebx, esi, edi, ebp (output to the callback); a callback's edx to the next; ecx and edx back (CHAIN-1) | retail ABI asm entry and `chain_call`. ABI-off, `cb(a, b)` in C and only eax's value back (Story 1.9h2b2) | ANALYSIS's change test reads ecx, which is argument `a` (explicit since 1.9d). DYNAMIC `+0x18` takes the dispatch's ecx through MAIN (DYN-5) |
| CONTROLS | `controls_xcall`, 42 retail import cells at 62 sites | all six model registers into the callee, all six back | retail ABI asm bridge. ABI-off, `pilot_event` passes GLOBAL explicitly to DEMO and preserves the live model. The other 61 sites use typed C calls with eax as the return value, ecx and edx zeroed, and ebx/esi/edi preserved | `+0x44`'s returned ecx after a handler that ends in an import |

**FE, CHAIN and WINDOW, all 68 Linkage entries (Story 1.9j2).** The difftests call each through its Linkage with
seeded eax, ecx and edx, and fail if ours loses a register that retail kept on every call, if the two sides call an
entry a different number of times, or if an entry the harness answers for is never called. The first two rows' sixteen
slots compare the values too, path by path. The register check also fails on unequal call counts: under the frame lock
retail's own are the same on every run.

| entries | compared by | in the register check |
| --- | --- | --- |
| FE `+0x28 2c 40 54`; `+0x60 68 6c`; CHAIN `+0x1c`; WINDOW `+0x20` | `fediff`; `fegriddiff`; `chaindiff`; `windowdiff`: eax, ecx, edx, carry | required |
| FE `+0x18 30 44 50 5c`; CHAIN `+0x04`; WINDOW `+0x5c` | `fediff` (`+0x18`: all thirteen kinds of exit, [fe.md](modules/fe.md)); `chaindiff`; `windowdiff`: eax, ecx, edx, carry | not required |
| FE `+0x04 08 1c 20 24 34 38 3c 48 4c 58 70 74 7c 80 84 88` | `fediff`: kept registers | `+0x1c 20 24 3c 48 7c` seen called |
| FE `+0x64` | `fegriddiff`: kept registers | seen called |
| FE `+0x78` | `fesldiff`: kept registers | not called |
| CHAIN `+0x08 18 20` | `chaindiff`: kept registers | `+0x18 20` seen called |
| WINDOW `+0x34 38 3c 40 48 84` | `windowdiff`: kept registers | required from 900 passes |
| WINDOW `+0x04 08 18 1c 24 28 2c 30 44 4c 50 54 58 60 64 68 6c 70 74 78 7c 80 88 8c` | `windowdiff`: kept registers | `+0x1c 24 2c 58 6c 78 80` seen called |

**The ten modules that the register check cannot reach, all 92 entries (Story 1.9j4).** It follows no dialog factory and sees no slot of
these called, so their difftests compare them: each call goes through `tools/difftest/regslots.h` with seeded eax, ecx and edx.
`tools/difftest/regs_entries.inc` lists the entries from the CD, and each must have returned on both sides. Compared for all: ebx,
esi, edi, ebp and the popped bytes. A factory's window must be this call's own, of the right template and class, and hold its descriptor. ecx
and edx after a factory are printed and not compared: its one retail caller, host `40979b`, reads neither, and add-ons were not searched.

| entries | compared by |
| --- | --- |
| ADVDRV `+0x04 08`, `+0x18 1c 20 24 28 2c 30` | `advdrvdiff`: eax, ecx and edx too, call by call |
| WORLD `+0x04 08` | each of WORLD's 17 `world*uidiff` programs |
| WORLD 1301, 1302, 1303 | `worldtimeuidiff`, `worldweatheruidiff`, `worldwareasuidiff` |
| WORLD 1304, 1305, 1306 | `worldcomplexityuidiff`, `worlddynamicuidiff`, `worldfilesuidiff` |
| WORLD 1307, 1308, 1309 | `worldfacilitiesuidiff`, `worldpositionuidiff`, `worldairportuidiff` |
| WORLD 13040001, 13050001 | `worldadvanceduidiff`, `worldcopyuidiff` |
| WORLD 13080001, 13080002, 13080005, 13080006 | `worldlistuidiff`, `worldsearchuidiff`, `worldpriorityuidiff`, `worldcacheuidiff` |
| WORLD 13080003, 13080004; 13080007, 13080008 | `worlduidiff`; `worldboosteruidiff` |
| ALERTS `+0x04 08`; 2, 3, 4 | `alertsuidiff` |
| HELP `+0x04 08`; 1106, 1607, 11060001, 14050004, 16070001 | `helpuidiff` (16070001 puts a block of its own where the descriptor was, so that is not checked) |
| SIM `+0x04 08`; 1206, 1207, 1208, 1209, 14050001 | `simuidiff` |
| VIEWS `+0x04 08`; 1508 | `viewsuidiff` |
| MP_DIALOG `+0x04 08`; 110a, 110b, 110c | `mpdialoguidiff` |
| MPCHAT `+0x04 08`; ff00 | `mpchatuidiff`: init's and deinit's eax too |
| OPTIONS `+0x04 08`; its 15 factories | `optionseventsdiff`, which loads both real DLLs for init and deinit |
| FLIGHTS `+0x04 08`; its 13 factories | `flightseventsdiff`, the same |

ADVDRV lost two registers, both repaired: `+0x18` edx, and `+0x1c` ecx ([advdrv.md](modules/advdrv.md)).

**WINDOW lost registers on early returns of six entries; repaired (Story 1.9j4).** The rule of 1.9j2, a register kept on every call, did
not see them. Compared call by call, retail returned early with registers of the caller's and ours wrote them:

| entry | was lost | retail's early return |
| --- | --- | --- |
| WINDOW `+0x30` | ecx, and its high half on the other two paths | `20904af6`, when the scaled width equals the height |
| WINDOW `+0x34`, `+0x38` | ecx, edx | `209065ce`, `209065d4`; edx also at `20902898`, `2090289f` |
| WINDOW `+0x4c` | eax | `209027c7`, `209027d0` |
| WINDOW `+0x50` | edx | `20902816`, `2090281f` |
| WINDOW `+0x60` | eax, edx | `20906621`, `20906627`, `20902898`; edx also at `2090289f` |

`+0x54` and `+0x58` share those functions and kept their registers only by the compiler's choice; they have the same adapter. The adapters
act on these returns only. After any other, no register of the caller's is left in retail either, so none is lost: eax, ecx and edx are what
retail wrote or its last call returned, and ours are not modelled there. No caller on the CD reads them. The evidence for both, and the callers,
are in [window.md](modules/window.md).

**The simulation modules and MAIN's direct calls (Story 1.9j5a1).** ACONTAIN, ANALYSIS, ATC, DYNAMIC, LANDME, REALITY,
SLEW, WINMSG and CHAIN `+0x18` are now repaired and compared, lost registers and values left, by `acontaindiff`,
`analysisdiff`, `atcdiff`, `dynamicdiff`, `landmediff`, `realitydiff`, `slewdiff`, `winmsgdiff` and `chaindiff`. MAIN calls its
own `+0x74` and `+0xa4` directly, as retail does, so no flight reaches those slots through its Linkage. The three losses
of the 900-pass check (ACONTAIN `+0x3c` edx, DYNAMIC `+0x18` ecx, REALITY `+0x1c` eax) are part of these repairs;
`tools/reg_contracts.sh` and the flights have not been rerun on the result.

| repaired (compared with retail) | without a definite value on the CD |
| --- | --- |
| ACONTAIN `+0x18 20 3c`; ANALYSIS `+0x1c 20 24 28 30`; ATC `+0x18 1c 28`; DYNAMIC `+0x08 18`; LANDME `+0x18`; REALITY `+0x18 1c`; SLEW `+0x18`; WINMSG `+0x24`; CHAIN `+0x18` | DYNAMIC `+0x18` eax and edx on a frame that steps at least one live object; ATC `+0x04` edx once it has loaded the translation tables, its table counter (`dynamicdiff.c` and `atcdiff.c`, `reg_scrap`) |

**The rest of the simulation modules (Story 1.9j5a2).** Every Linkage entry of BOOSTER, DEMO, FACIL, MULTIP, SOUND and
WEATHERM is compared call by call, by `boosterdiff`, `demodiff`, `facildiff`, `multipdiff`, `sounddiff` and `weathermdiff`
(`tools/difftest/regs_entries.inc`). The register contracts and flights have not been rerun on the result.

| repaired (compared with retail) | without a definite value on the CD |
| --- | --- |
| DEMO `+0x1c 20 24 3c`; MULTIP `+0x28 30 34 38`; SOUND `+0x24 2c 30`; FACIL `+0x20`; WEATHERM `+0x18 20 24 34 38 3c 40 44 48 4c 50 54 58 5c` | SOUND `+0x24` eax when a crash event neither plays nor is refused: the address of the dispatcher's stack copy of the event (`208d31f0`); WEATHERM `+0x18` eax with no wind, its high half a stack address (`208f1c33`; the low half is compared); WEATHERM `+0x54` ecx when the two records do not lie in one block (the distance between them) |

BOOSTER's registers that differ are all values (rows owned by 1.9j5c); it needed no repair.

Every repaired path ran on retail in its harness (a breakpoint on each basic block), but these, which either leave the
registers of a path that did run or cannot happen: FACIL `+0x20` with a failing memmove (`206b55aa`: the host's `+0x21c`
always returns 0); WEATHERM's copy of a type 6 record (`208f30ed`, a size in the same copy loop) and the blend helper's
zero-takes-the-other cases (`208f1373-13da`: no caller passes those flags).

Every other difference in a value left in eax, ecx or edx is a row of `tools/regs_values.txt` owned by 1.9j5c. The
harnesses fail on a difference with no row and on a row with no difference.

**NUMERIC, UTIL and HG2D (Story 1.9j5b1).** `numericdiff`, `utildiff` and `hg2ddiff` send their calls through
`tools/difftest/regslots.h`: NUMERIC's and UTIL's through both DLLs' Linkages, HG2D's at each call (a handle or HG2D's own
Linkage address given in eax goes straight, since it differs by side). The flights and `tools/reg_contracts.sh` have not
been rerun on the result.

| repaired (compared with retail) | differs, owned by 1.9j5c (`tools/regs_values.txt`, `tools/regs_lost.txt`) |
| --- | --- |
| NUMERIC `+0x18 1c 20`; UTIL `+0x04 8c 90 94 98 a8`; HG2D `+0x18` eax, `+0x9c b0 b4 b8`; HG2D `+0x60 64 ac` no longer lose a register | UTIL `+0xb8` (MSVCRT `modf`'s leftovers); HG2D ecx, edx and eax of the slots listed there (`+0x88` eax: retail keeps the caller's upper half, ours takes our Linkage's); MAIN's destroy call (`src/main/main_natives.inc`, `HG2D, 0xb8`) does not pass the Linkage address in eax as retail does, so on an invalid handle it reads back another value (MAIN, 1.9j5b2) |

**PANELS, CONTROLS, SIM1, GLOBAL and SIMSUI (Story 1.9j5b1).** No PANELS entry loses a register. CONTROLS, SIM1, GLOBAL
and SIMSUI were not changed.

| entries | compared by | differs, owned by 1.9j5c |
| --- | --- | --- |
| PANELS, all 39 | `panelsdiff`, every slot through `regslots.h` | `+0x40 4c 5c 64 6c 70 80 94 98 a0 a4 a8` ([panels.md](modules/panels.md)); `+0x6c` and part of `+0x64`, the 37 variable callbacks, are counted and not compared (user, 2026-12-28) |
| GLOBAL `+0x04 08` | `controlsdiff`, through `regslots.h` | none |
| SIMSUI `+0x04 08` | `simsuidiff`, through `regslots.h` | none |
| CONTROLS, all 20 | `controlsdiff`, through `regslots.h` | `+0x04 4c 58` edx, `+0x08 5c` ecx and edx, `+0x44` edx in value (no lost register: `+0x5c` is behind an adapter that keeps the caller's ecx and edx); an `+0x44` ecx inside retail's image that is equal on both sides is equal (user, 2027-01-01) |
| SIM1 `+0x04 08 18 28 2c 30 34 38`, not behind `regslots.h` | `sim1diff` (`+0x18 28 2c 30 34 38`), `sim1airdiff` and `sim1statediff` (`+0x04 08`): their own trampoline compares every register exactly, on the test DLLs built from the same sources; `sim1rdiff` compares eax, ecx and edx of init and deinit | none found |
| SIM1 `+0x1c`, not behind `regslots.h` | `sim1rdiff`: eax, ebx, ebp, esi, edi and the stack | ecx and edx are not compared; retail writes edx and leaves ecx to its last host call, so it keeps neither |

Not reproduced, with no reader found:
- FE `+0x40` with a kind other than 0 and no file open: ecx and edx. The host's services are fatal there, so only the harness gets this far.
- The leftovers of entries where retail does not always keep the register.

Class is pinned by `tools/keep_entries.txt` and `tools/check_keep_entries.py` (Story 1.9b): **c** means
the entry only preserves registers (or, `+0x24`, leaves an argument in ecx) around a C body with no
asm. No thunk-in slot remains: Story 1.9e made DYNAMIC's `dyn_frame` entry ecx an explicit 0, and Story 1.9f1
made `colour_remap` take its upper word from Linkage.
HG2D's fan keeps its rejected-call eax echo in a retail-only adapter.
Retail Linkage slots `+0x60`, `+0x64` and `+0x7c` expose the palette cache
carry. Native slots call the C bodies directly. The device rows are outside
the keep table and apply while the device dispatch is active. The
masked row (`0x36`) takes HG2D-9's device lookup index in both ABIs. A
one-clear-point row still derives its PC from the address of
`.data+0x104` in the loaded G3D image, so different image bases give
different successors. The typed ABI-off device `+0x44` returns the
projected writer's ECX value to the `0x27` continuation.

CONTROLS' retail adapters and DEMO's retail event and command adapters keep
their existing register contracts. ABI-off, DEMO-3 uses the versioned
continuation export for the first command of a `0x40` record, and DEMO-4
passes CONTROLS' GLOBAL explicitly to every pilot event. The paired ABI-off
modules run in PE32 probes. HOST write/refill and UTIL alert are verified
at typed probe boundaries. The mixed retail CD CONTROLS/OpenFS98 DEMO
writer case still changes the returned ECX at seven flush variants. See
[deferred work](implementation/deferred-work.md).

Story 1.9h2b2 closed CHAIN-1 for ABI-off builds, whose callbacks take and
return no registers, and matched the one retail-ABI callback EDX that
differed (`JOYSTICK_CALIBRATE`, CTL-9). ABI-off CONTROLS `+0x24` has no EDX
result. Retail returns NUMERIC's leftover EDX there,
with no known reader. The ABI-off zoom fallback AX is zero (CTL-10), yielding
`.00` and DEMO event `0xc` with value zero while recording.

SIM1's callbacks leave other volatile registers than retail on these exits (Story 1.9j1; the callee-saved ones and
the state are equal). CHAIN's dispatch reloads eax and ecx after each callback, so it discards both. It passes edx
on, but no reader of it was found in retail's modules (34 callback registrations, 29 dispatch sites); third-party
modules were not searched.

| callback | exit | retail leaves | why it stays |
| --- | --- | --- | --- |
| tick `0x2200a84b` | ends at SOUND `+0x28` | eax = `+0x838` or'd with `+0x268` and `+0x270`; ecx, edx as SOUND left them | needs asm in the middle of a C function |
| engines `0x2200d790` | every exit: early, pistons, jets, other type | leftovers of the pitch schedule and the last 16-bit multiplies; al = the type for another type | needs retail's register use in the piston and jet code |
| situation `0x22010da0` | restore and set (`0x22` with tag `0x5a` or `0x38e`; `0x23`) | restore: halves of what UTIL `+0x3c` left; set: what MAIN's service left, equal today only by how GCC compiles it | the same |

FE's four rows (Story 1.9h1) are retail-ABI adapters outside the keep table. ABI-off builds bind plain C entries
with retail's arity: no rotation from `+0x18` or `+0x40`. `+0x40`'s too-big path reads the caller's byte count into
`buf` rather than the caller's edi; native DYNAMIC passes GLOBAL, where retail's edi points, and gives the
declarations the old block explicitly. `+0x84` (not type 1) and `+0x88` return 1 where retail returns stack residue,
and `+0x88` stores 1 as the size on a header mismatch. FACIL, which only tests for nonzero, behaves as retail on
every row Story 1.9h1 traced; the raw eax and that size differ.

The typed ABI-off software `+0x44` returns the submitted Y to the
`0x27` continuation. ABI-off software and device `+0x40` use typed
void entries. The retail flat close retains its volatile results and
entry-relative matrix scratch. ABI-off software and device `+0x74` and `+0x78`
use typed void entries. The retail adapters still return their
path-dependent volatile values. ABI-off software and device `+0x48` and
`+0x4c` also use typed void entries. The retail G3D bridge captures
ECX/EDX from those calls and still cannot propagate the software fallback's
EBX/ESI/EDI rotation. The reimplemented shaded facet `0x2a` counts
in a local `uint16_t` and mirrors the low word to CX. Retail counts in CX.
ABI-off software closes skip the retail
stack-derived writes at image
`+0x4164` and `+0x5e04`. In the HG2D-5 optimized-affine → shaded
sequence, the unchecked shade lookup may read row 16, bytes 4–7, from
`+0x5e04`. A native shaded span samples the retained image bytes there
and can produce different pixels.

**Shaded-textured G3D PC advance (closed in 1.9g2f).** Landed g2e
truncated after adding the `0x7a`/`0x7b` header and advanced count
`0x2aaa` by `0xa`/`0xc`. Both ABIs now add the header as a dword after the
word multiply and advance by the CD's `0x1000a`/`0x1000c`. The directed
g2f proof allowed the exact old PC and short marker on the g2e baseline.
The g2g queue requires CD PC and marker parity on both trees.
HG2D `+0x50` and `+0x54` use typed void entries with ABI off. The retail
G3D bridge still captures ECX/EDX and the software fallback's hardware
EBX/ESI/EDI rotation remains a standalone HG2D contract.

**G3D normalisation flags (Story 1.9g2j).** Retail-ABI G3D `+0x3c`
retains g2i's arithmetic flags from the service adapter's
`addl $4,%esp`. The CD returns flags from the normalisation path.
The 2026-12-11 decision allows that exact measured discrepancy.
The only shipped caller, WINDOW at `0x209061bd`, immediately executes
`add (%esp),%esp`, overwriting those flags. The mixed probe pins the
eight masked CD results and checks the rebuilt arithmetic flags against
its recorded stack operand. See
`~/openfs98-verify/p19g2j/part1.kGTNkb/flags-mapped/samples.log` and
`~/openfs98-verify/p19g2j/run.8KPTVu/window-probe.log`.

**G3D program entries and native frames (Story 1.9g2l).** On 2026-12-14
the user retained the per-build flag and frame differences. CD program
exits expose CMP or TEST flags and the rebuilt adapters expose flags from
`ADD ESP,4`. CD model admission writes the aligned program into the
argument slot. Rebuilt code keeps the original argument. The CD native
uses the interpreter save frame and inherits the model frame pointer.
The retail-ABI rebuild uses a thunk and modeled EBP. ABI-off passes the
destination as a C argument. CD HG2D word arguments can have stale upper
halves and the rebuilt bridge zeroes those halves.

On 2026-12-15 the user accepted **24 compiler stack-layout differences**
between rebuilt baseline 487feb1 and candidate, eight vectors per pair.
Caller-visible observations stay strict across the rebuilds, including
service results and flags, return cleanup, continuation markers, callback
return tags, nonvolatile preservation, callback ESP advance (four bytes)
and argument words. The remaining observations are pinned per build in
`~/openfs98-verify/p19g2l/helpers/program_probe_pins.json`, reproduced by
`run.3T9JWP/program-probe-runs/layouts.json`.

Here on means retail ABI and off means ABI-off. Native rows give depth
below service ESP at entry/after RET in bytes, ESI, EBP and immediate
callback return flags in hex. On uses saved thunk slots, off uses
inherited register values at return. Handler denotes the native handler.
The 16-byte shallower stack changes only parity on re-entry through the
nested adapter's ADD. P is the program start, offsets are decimal and
UTIL word 3 lies beyond its two arguments.

| Pair (G3D / HG2D) | Vector | Archived rebuild | Candidate |
|---|---|---|---|
| on / CD | `native-restore` | 128/124, destination, EBX tag, flags 044 | 112/108, handler, EBP tag, flags 044 |
| on / CD | `native-stop` | 128/124, destination, EBX tag, flags 044 | 112/108, handler, EBP tag, flags 044 |
| on / CD | `native-reentry` | 128/124, destination, EBX tag, flags 000 | 112/108, handler, EBP tag, flags 004 |
| on / CD | `model-28-native` | 128/124, GLOBAL, EBX tag, flags 044 | 112/108, handler, EBP tag, flags 044 |
| on / CD | `weather-57` | ESI = service ESP − 108 | ESI = service ESP − 92 |
| on / CD | `inside-70` | UTIL word 3 = 1 | P + 10 |
| on / CD | `inside-70-repeat` | UTIL word 3 = 2, 2 | P + 10, P + 14 |
| on / CD | `inside-70-reject` | UTIL word 3 = 2, 2 | P + 10, P + 14 |
| on / on | `native-restore` | 128/124, destination, EBX tag, flags 044 | 112/108, handler, EBP tag, flags 044 |
| on / on | `native-stop` | 128/124, destination, EBX tag, flags 044 | 112/108, handler, EBP tag, flags 044 |
| on / on | `native-reentry` | 128/124, destination, EBX tag, flags 000 | 112/108, handler, EBP tag, flags 004 |
| on / on | `model-28-native` | 128/124, GLOBAL, EBX tag, flags 044 | 112/108, handler, EBP tag, flags 044 |
| on / on | `weather-57` | ESI = service ESP − 108 | ESI = service ESP − 92 |
| on / on | `inside-70` | UTIL word 3 = 1 | P + 10 |
| on / on | `inside-70-repeat` | UTIL word 3 = 2, 2 | P + 10, P + 14 |
| on / on | `inside-70-reject` | UTIL word 3 = 2, 2 | P + 10, P + 14 |
| off / off | `native-restore` | 140/136, destination, EBX tag, flags 044 | 124/120, handler, EBP tag, flags 044 |
| off / off | `native-stop` | 140/136, destination, EBX tag, flags 044 | 124/120, handler, EBP tag, flags 044 |
| off / off | `native-reentry` | 140/136, destination, EBX tag, flags 010 | 124/120, handler, EBP tag, flags 014 |
| off / off | `model-28-native` | 140/136, GLOBAL, EBX tag, flags 044 | 124/120, handler, EBP tag, flags 044 |
| off / off | `weather-57` | ESI = service ESP − 108 | ESI = service ESP − 92 |
| off / off | `inside-70` | UTIL word 3 = 1 | P + 10 |
| off / off | `inside-70-repeat` | UTIL word 3 = 2, 2 | P + 10, P + 14 |
| off / off | `inside-70-reject` | UTIL word 3 = 2, 2 | P + 10, P + 14 |

**Retail caller EDI at G3D's program entries (Story 1.9g2m).** On
2026-12-16 the user kept these retail-build differences. CD's register
entries `+0x18` (`206e2580`) and `+0x1c` (`206e2550`) take the destination
in hardware EDI. The CD callers supply GLOBAL, or for `tiles_draw`
(`207e9d40`) and `face_column` (`207ea766`) an EDI with a replaced low
word. Our retail-ABI MAIN and WINDOW keep their original C call
expressions, so the hardware EDI at each call is whatever the compiler
left there, not the modeled value:

- the aircraft preview (`207f132c`) inherits EDI as CD does locally;
- spot (`207e4c5d`), band (`207e232c`) and frame (`207f9832`) carry a
  compiler-selected EDI;
- tiles (`207e4a1b`/`4bf7`) use a compiler temporary and loop index, face
  column (`207f445c`) a stack-copy residue and faces (`207f4945`) a
  zero-extended temporary;
- WINDOW's sky (`209069ce`) carries DI from the saved GLOBAL+0x832.

No visible stock failure is established. ABI-off builds pass the
destination explicitly through the typed entries, matching CD's GLOBAL
and modeled-EDI values; the caller matrix in
`~/openfs98-verify/p19g2m/run.LBVdsr` records each site per build.

**G3D's object distance off x86 (Story 1.9g2n).** `object_distance`
(CD `206e694a`) keeps two branches. x86 runs the CD's own x87 sequence
under the caller's control word. Every other build uses a `long double`
sum and `nearbyintl`; no harness compiles that branch (`FS98_PORTABLE_FP`
is set only for `g3d_mesh.c`), and it ignores the 24-bit x87 precision the
game runs under Direct3D. Kept unchanged by the user's decision (2026-12-17).

**ABI-off ECX/EDX after G3D's UTIL calls (Story 1.9g2n).** The geographic
routines call UTIL `+0x2c/+0x48/+0x4c` through `import_call`, which
captures ECX and EDX after the call. In ABI-off builds the UTIL slots hold
plain C functions, so those values are compiler residue and differ from
the ABI-off baseline. Nothing reads them: the values that a caller reads
(`+0x38`'s ECX/EDX) are now published explicitly and
follow retail in both ABIs, which also differs from the ABI-off baseline.

**MAIN register boundaries (Story 1.9g).** `+0xc0` restores incoming ecx
and edx on every OpenFS98 path. Retail does so on guarded paths and can
return HG2D's ecx and edx after drawing at `207e17ce` or `207e18b8`.
WINDOW reloads ecx at `209029fe` and forwards edx to HG2D `+0xa0`.
The consumer of that incoming edx is unconfirmed. WINDOW also forwards
`+0x98` residues at `20906d3f` and `20906e14`. MAIN keeps its typed
`+0x98` binding. MAIN's 15 opcode `0x8c` bodies no longer publish ecx and
edx on direct return. Both G3D interpreters restore those registers before
the next opcode.

**MULTIP message 1000's tail after 1019 (Story 1.9i1, MULTI-6).** When one publication sends 1019 and then
1000 (`2085a8dc`, `2085a92c`), retail's packet lies on stack that 1019 has just used; ours copies that stack
before 1019 runs. So the packet's undefined last bytes can differ for aircraft state above about `0x170` bytes,
and do above about `0x370`. Receivers ignore them. The harness sends at most 236 bytes and cannot see it. Kept by the user's
decision (2026-12-22).

**ANALYSIS's CHAIN add (Story 1.9d, ANA-3).** After a CHAIN add, ANALYSIS's change test reads ecx's top half,
which retail's add leaves as the list's new count. Ours sets ecx to 0 after the add. This is exact for a
successful add whose new count is below 65536; it differs at or above that count, and when a substitute host's
allocator returns an error (which bypasses retail's count load). The stock host terminates or faults first.

**DYNAMIC's frame ecx (Story 1.9e, DYN-5; ABI off only since Story 1.9j5a1).** With the retail ABI ours takes retail's two
values and is compared. With no object array `+0x18`'s slice loop counts down ecx. Retail's entry
ecx is what MAIN's list-1 dispatch returns (MAIN calls `+0x18` straight after it, at top level): 0, or a compaction's
heap pointer, at least `0x10000`. With the ABI off ours starts at 0, which is exact: a frame is at most 171 slices (sim rate at most
`0x8000`, frame time at most `0x7fff`, time `T = floor(rate * frame time / 256)` at most `0x3fff80`, slices of
`s = floor(T/(floor(T/0x6000)+1))+1`), never the 2^32 that bring it to zero. On the frame that registers, retail's
ecx is CHAIN's new list-3 count K (`0x20661128-0x20661133`); ABI off, ours is 0. This is exact when that frame needs at most
K slices (`T <= K*s`); K was 15 in every one of the 18 flights that register (the other 56 never do: all four
switches are off). Otherwise retail runs K slices of `s` and stops, and ours finishes the remaining time, so `S_CLOCK`
(`+0x20c`) ends larger than retail's, by the unrun time, and the final `S_DT` (`+0x208`) is at most `s` (the K+1 witness:
clock `0x5460f` retail, `0x5a000` ours; step `0x5a01` retail, `0x59f1` ours). Nothing else differs: with no object array the
slices step nothing. `dynamicdiff.c` runs the retail ABI build, where the two sides match: list 3 is filled to K=15, and
directed frames run at K, at K+1, with a small K and with the caller's ecx at 1, 2, 15 and 0.

and one the other way: retail ATC `+0x20` reads GLOBAL through the caller's edi, which our MAIN's
COM tuning now loads (`main_call_edi1`); without it MAIN alone faulted in retail ATC on `KAUAI`.
The `radios` suite's stand-in now logs edi, and catches the old call.

**What it does not settle:**
- **Slots not called** on those four flights are not checked, and a register is only seen to be
  kept on the calls that happened.
- **77 slots leave different values** in a register retail changes too (`LEAVES`): results that
  are pointers into each module's own data, and compiled-C leftovers. None is known to be read,
  and no frame differs, but nothing proves no caller reads one.
- **The carry flag** comes back differently from 18 slots. Retail's import calls go through a
  stack-alignment wrapper whose `add` clobbers it, so it is probably never read across modules.
- **DYNAMIC from `+0x20` on** is its interpreter's dispatch table, not services, and is left out.

- **FE Scenery Library, empty area directory** (FE-LIB-EMPTY-DIR): a match of the suffix against the byte below the buffer zeroes only a local padding buffer in ours, where retail writes the saved esi.

## Not yet tested

- **G3D 1.9g2a.** The ABI-off PE32 probe covers the `+0x40` and `+0x44`
  scalar entries and the `0x8c` destination through the stock `+0x24` model
  entry and seeded program fixtures. The legacy ABI-off `+0x18` and `+0x1c`
  entries still require EDI from the caller. The implementation smoke checks
  use 200 differential scenarios per harness. The paired full differential,
  focused break, software and Direct3D flight and register-contract runs
  are queued for verification.

- **Gauge replacements.** All 120 are rebuilt and included in `tools/ofs ofs_install`.
  Standalone comparisons cover all entries. Stock panel files exercise 118;
  `737XFEED` and `CESSVAC` have no stock panel references. See
  [gauges.md](modules/gauges.md) for verification and preserved retail quirks.
- **Flying for long.** The scripts run 900 passes, about 30 seconds of sim time, and fly no
  route or landing. By hand it has been flown only briefly. Long flights, scenery loading far
  from the start and a real approach are untested.
- **The mouse and menus.** No script clicks anything or opens a dialog. Dialogs need a way to
  close them in the script, since a modal one hangs a run until its timeout.
- **Night, weather and time set by hand.** Only as the flights set them.
- **Flights in play.** `tools/ofs flights-play` loads flights through Select Flight and both
  pickers, sets the aircraft, radios, autopilot and COM 1, ticks the default flight,
  deletes a flight and quits, comparing every save and file with retail's. Not reached:
  EFIS's lock radios (no VOR or ILS at St George), Select Aircraft's Delete, Create a
  Flight's buttons, Communications' radio messages.
- **The English dialogs in play.** `tools/ofs main-dialogs` reaches Help's About, Credits and
  Lessons, View Options, Sim's Aircraft Settings and crash analysis, and Alerts' modal alert
  (the Exit confirmation), mostly on their first page. Not yet opened in play: Alerts'
  dialogs 3 and 4, Help's lesson graph and lesson completion. Their register contracts are
  not checked in the game: FRAMELOCK wraps Linkage tables, and theirs hold only init and
  deinit, which run outside its window; the rest is entered through the host's dialog
  registry and MFC.
- **Options in play.** Installed 2026-11-07. `tools/ofs main-dialogs` opens on it the Logbook with
  Add Logbook and Add Entry, Preferences and each of its six pages, Select demo, Display options
  and each of its four pages, Flight video, Flight analysis, Customise controls and its three
  pages, and Instant replay: same controls and pictures as retail. Not reached: the analysis
  graphs (after a landing or a manoeuvre with analysis on), Save video and the video messages
  (around a recording), and using the controls beyond opening and OK or Cancel: assigning a key,
  moving a slider, choosing a display driver.
- **Sound.** Nothing compares what is heard: `sounddiff` only compares calls.
- **Direct3D's limits.** wined3d on llvmpipe, not a 1997 card, and four screenshots a
  flight between the panel logs. Hardware-specific paths in HG2D (real capability bits,
  texture memory running out) have run only in `hg2ddiff`. Direct3D has also not been
  run on a real display without `SEHFIX.DLL`; see [wine.md](wine.md).
- **Non-x86.** HG2D's floating precision and status; see
  [modules/hg2d.md](modules/hg2d.md).
- **DEMO's vertical speed and pitch rate after a divide fault** (DEMO-DIVIDE-DISP8, fixed, not
  kept; the user's decision of 2026-11-25). At `0x20693637` and `0x20693651` retail's
  `idiv [ebp-4]` faults on a zero frame interval, the first also when the vertical speed
  overflows. The host's filter, adding the 8-bit displacement unsigned, takes the interval's sign
  from the dword at `[ebp+0xfc]`, in a caller's frame. Ours uses the interval's own sign, so where
  that dword is negative GLOBAL `+0x2c8` (`0x7fffffff` or `0x80000001`) and `+0x37c` (`0xffff` or
  `1`) have the other sign in retail. `demodiff` commits the true divisor's quotient on retail's
  side and counts how often the filter disagrees (`docs/tools.md`).
- **PANELS's shrink reciprocals** (PANEL-DIVIDE-DISP8, fixed, not kept; the user's decision of
  2026-11-25). At `0x1000419d` (`shrink_24`, `idiv [ebp-0x3c]`), `0x100044bc` (`shrink_8`,
  `[ebp-0x14]`) and `0x100048cd` (`shrink_8_to_8`, `[ebp-0x6c]`) retail's `2^32 / d` faults for
  exactly the signed divisors `d` = -1, 0, 1 and 2 (`d` = -2 gives `0x80000000`, in range), where `d` is the
  product of the source-to-destination steps: a 1x1 source to a 256x256 destination gives 1, to 512x512 gives 0,
  a 2x1 source to 256x256 gives 2, and a source width of -1 gives -1,
  and the host's filter, adding the 8-bit displacement unsigned, takes the divisor's sign from
  the dword at `ebp+0xc4`, `+0xec` or `+0x94`, 256 bytes above it, in a caller's frame: the
  quotient is `0x80000001` where that dword is negative and `0x7fffffff` where not. Ours saturates
  by the true divisor's sign, so where the caller's dword and the divisor differ in sign the
  shrunk bitmap's weights (`* inv >> 16`) differ in sign from retail's. `panelsdiff` counts the
  live and controlled deltas at each VA (`docs/tools.md`); `shrink_8_to_8_plain`'s
  `0x100050a7` (disp32) is read right and matches.
- **WEATHERM's divide faults and the host's repair** (WXM-1, WXM-2). Ours raises the same faults as
  retail's `idiv` (an even band at its top, a zero band) and unsigned `div` (a fade width of 1 at an edge distance of 0), but through `wx_fault`, a
  non-continuable software exception, while the host's filter resumes only a faulting `div`/`idiv`
  (`host_rt_divide.c`), so retail's repaired result is not reproduced. `weathermdiff` avoids these
  inputs (`tools/difftest/weathermdiff.c`), so the repair is never compared.

- **The host runtime's failed GetDC under 0x413910.** When the back buffer's GetDC fails,
  retail frames the rectangle with a DC that is never set, its caller's ecx left on the stack;
  ours passes an uninitialised local. FrameRect fails harmlessly either way. `hostrtdiff`'s
  GetDC writes 0 on failure when called from that routine (retail's or ours, told by the return
  address); elsewhere a failure leaves the out as it was, which `0x4138b0` depends on.

- **A 3D dialog's bitmap before it has data** (`DIALOG-UNSET-BITMAP`, `0x4058a0`). Retail
  reads an unset local there, whatever its caller left on the stack; ours reads null, so those
  messages fault where retail's might read garbage. The harness agrees because its fresh stack
  gives retail zero there too. Whether the game ever sends a dialog focus, a paint or a click
  before its 0x467 has not been checked.

- **The divide repair's frame.** Retail runs the sim inside an SEH frame whose filter
  (`0x4119a0`) repairs divide faults; the decompiled runtime's `0x412140` instead counts the
  calls under way and a vectored handler applies the same filter. A vectored handler sees a
  fault before any `__except` inside the call, so a module that caught its own divide faults
  would no longer see them first. None is known to.

## Unsettled questions

- **SIM1 passes 0 where retail passes a leftover stack word** to HOST `+0x3c`, when the read of AIR record `0x315`
  is refused. Retail's value is undefined. Seen once with `sim1rdiff 6000 0x51e1 179 179`, before and after Story
  1.9j1; the default N=2000 does not show it.
- **`sim1rdiff` at N=20000 differs in 22 of 3,720,000 comparisons**, in the same scenarios before and after Story 1.9j1.
  14 are the AIR `0x315` word above (init and the AIR load). 7 are the carburettor (`0x22011a90`): its power `+0x1488`
  takes the value of a signalling NaN, which retail keeps and ours quiets; the game's doubles never hold one. 1 is the
  autopilot's pass (`0x2200daf1`, scenario 18742): retail and ours both fault on a low address, retail after one more
  service call (`39+24`). The run stops at the first difference (scenario 2789).
- **`KENNEDY`'s frames depend on the test directory's name (found 2026-12-22, unsolved).** From pass 514
  to 522 of 901, depending on the setup, one red pixel (probably a light) in the 3D view is drawn or not,
  and later frames differ too: 56 to 159 log lines. Retail repeats itself in one directory but gives four
  different logs in directories with different names; ours does the same. Path length alone does not explain
  it: with equally long paths retail and ours still differ in some directories and match in others. It is
  not from Story 1.9h2b2: the code before and after it gives identical logs in every setup compared.
  Evidence: `/media/steve/Data/openfs98/p19h2b2/flights/kennedy` (`rerun.log`, `equal.log`).
  Story 1.9j5a1 (2026-12-27): it differed in the 74-flight run; in five directories the DLLs before and after the story gave
  identical logs, and two of the logs came from both retail and ours. Evidence: `/media/steve/Data/openfs98/p19j5a1/keq`.
  **`HELIYORK` with the `views` script does the same (found 2026-12-26, unsolved).** One red pixel at frame 360 or 361, a light
  above an aircraft's tail (probably its flashing anti-collision light; picture compared), is lit in one and not in the other. Retail changes with the directory; ours changes too, and
  in one directory gave different logs when only an environment variable was added. Story 1.9j4's DLLs and those before it gave
  identical logs in all 13 setups compared. Evidence: `/media/steve/Data/openfs98/land` (`heli*.out`, `eq-logs`, `heli4-logs`, `onepixel`).
- **Two deliberate HG2D breaks are nearly or wholly unreached.** The depth-shade clamp
  (`value >= 14` in `hg2d_draw.inc`) is caught on one of 74 flights, `KENNEDY`, at pass 522.
  The haze tick's rate (`301u *` in `hg2d_init.inc`) is caught on none, with nobody flying, nor
  on `PARIS`, `STGEORGE`, `fs6N` or `NEWYORK` flown with `controls`. Neither was tried with
  every scenario. Haze set by hand may reach them, which needs the weather dialog in a script.
- **A weak gear break went uncaught.** The gear toggle's `0x3fff` changed to `0x3000` on
  `LEARLON` with `systems`, though removing the toggle is caught. The target may only be tested
  for nonzero; that has not been checked.

- **A window order once differed in Display options.** In two `main-dialogs` runs, on the Cancel
  pass, clicking the Hardware Acceleration tab right after a cancelled visit to the Scenery tab
  left ours with the Hardware page lower in its window order than retail's (same controls, same
  picture: only the order child windows enumerate). With one more plain reopen of Display options
  in between, which the script now has, the two agree. Not explained; it may be SIMSUI's tab
  control and when it raises a page, met through slightly different timing.


## A class of bug to look for

Three bugs fixed on 2026-11-01 share a shape: a retail routine's register behaviour is
part of its contract, one side was reimplemented in C, and the harness's stub of the
other side hid it, so each module passed 20,000 scenarios alone.

| caller | callee | contract | the stub |
| --- | --- | --- | --- |
| DYNAMIC | FE `+0x40` | reads to the caller's edi, returns registers shifted | took the buffer argument |
| MAIN | UTIL `+0x60`, `+0x6c` | keeps ecx across the call | stamped a constant over ecx |
| retail modules | UTIL `+0x2c` and others | keep their registers | `utildiff` looked only at results |
| retail ATC | NUMERIC `+0x18` | keeps ecx | `numericdiff` looked only at results |
| ATC `+0x20` | (MAIN's COM tuning) | GLOBAL in edi | the stand-in ignored edi |
| FE `+0x1c` | (GLOBAL `+0xcd2`) | a different shape: `fediff` reached only one of two values | |

Worth auditing: the other `CLEAN` thunks in `tools/difftest/maindiff.c`, which fix ecx and
edx to constants; any harness stub of UTIL or FE; and `fe.md`'s other register-shifting
entries (`+0x18`). A stub that does something the real callee does not is the thing to
look for. `tools/reg_contracts.sh` checks every module at once with the game's own inputs;
run it after changing any module's entry points, and with more flights and scenarios to reach
slots it has not seen called.
