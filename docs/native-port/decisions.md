# Decisions and the evidence behind them

Why the locked choices in SPEC.md hold, so the rejected options are not proposed again.

## Rejected

| Option | Why rejected |
| --- | --- |
| Maintain a 32-bit build of the port | 32-bit x86 is fading (macOS, ARM); add-ons are built twice instead (CAP-9). |
| 32-bit gauge-host process | Fails on Mac and ARM. |
| Recompile gauges ahead of time | That is lifting, which the project has removed. |
| (B) Copy native structs at each crossing | Not needed: retail gauges never touch `GLOBAL`, and the one third-party gauge that does is served by the shared arena. |
| New UI (Nuklear/ImGui) | Loses retail behaviour and the differential checks. |
| Hand-written MFC lookalike | No ground truth for each function. |
| Go straight to 64-bit | Loses in-process comparison with retail during the move. |
| Module images generated from the CD at build time or setup | The November 1997 pressing rebuilt `FLTSIM98.EXE` and ten modules as different programs, so images would need per-pressing tables. Module data is decompiled into C instead (AD-12). |
| Raw `.data`/`.rdata` dumps committed | Microsoft bytes in the repo and releases. |
| Our own multiplayer wire format | Retail FS98 could not join; the DirectPlay wire protocol is published ([MC-DPL4CS]). |
| Cooperative fibers for module threads | Rejected for real OS threads (AD-9). |
| Keeping any retail bug as FS98 behaviour | Every bug is fixed after CAP-1; a player toggle is backlog work. |
| Keep 6.10.418 as the port's behaviour | Payware assumes 6.10.440/446: discs ship `fs98pat1.exe` or the Flight Shop converter's modules, and the Flight One 747-400 installer requires Patch 1. 446 is Microsoft's last FS98 build (CAP-13). |
| Rebase the decompilation on 446 and drop 418 | Every module is verified against 418; 418 stays the frozen oracle behind AD-28's switch. |
| Third-party `Modules/` (FS6IPC.DLL, Lago's) in the port now | Steve, 2026-12-09: make sure planes, gauges and terrain work first; the modules and their outside programs are backlog. |

Option (A), retail `GLOBAL` layout in the guest arena, was rejected at the forge and adopted by the architecture (AD-1): one arena serves native modules and the guest alike.

## Measurements

- **Retail gauge memory reach (2026-11-15).** 120 retail gauges: 4,076 absolute memory operands, 0 outside each gauge's own image. Dereferenced pointers are the element (137), the mouse point (9), or a PANELS-made structure stored in the image (6). PANELS evaluates variables through its 38-function table and writes the value into the element (+0xc) before calling the gauge. `tools/difftest/allgaugesdiff.c` verifies all 1,317 entries with no `GLOBAL`.
- **Retail gauge Win32 imports.** `DisableThreadLibraryCalls`, `_ftol` (41), `wsprintfA` (36), `lstrcpyA` (1). Everything else goes through the PANELS/`GLOBAL` linkage. This sizes the guest's Win32 shim.
- **UI surface** (retail EXE, English DLLs, SIMSUI, modules; distinct imports): USER32 140, GDI32 51, MFC42 240 ordinals (SIMSUI 189, World 105, Options 102), COMCTL32 1, IMM32 5.
- **MFC42.DLL** (`OpenFS98/cd/mfc42.dll`): 941,840 bytes, `.text` 615 KB, 214,046 instructions. Reachable from the 240 ordinals: ~13,300 instructions by direct calls, ~18,300 with vtables; message-map dispatch is undercounted, so 20–40k is the estimate. For scale: SIM1 was 17,836, host runtime 13,081.
- **G3D mesh precision (2026-11-15).** The mesh compiler (`0x206e35b0`) runs only when GLOBAL `+0x12a4` bit 4 is set, which only HG2D's Direct3D device scene does; the software renderer never compiles meshes. A probe at mesh entry in a scratch copy of our G3D, all-ours game, Direct3D `640x480x16`, 500 passes: PARIS, HONGKONG, NEWYORK, KAUAI and STGEORGE read control word `0x007f` (24-bit) at every compile; CVINSON compiled none; all six frame-identical to retail. HG2D's batch init (slice 46) also leaves 24 bits. `g3d_mesh.c`'s default, 53 until then, is now 24.
- **Third-party corpus (2026-11-15).** `~/source/fs98stuff`: 22 aircraft zips, 230 unique binaries (22 MDLs, 208 gauges), all exporting `Linkage`. Static survey:
  - 106 plain absolute operands fall outside their own image. None lands in any retail module or the EXE (`GLOBAL.DLL` included); all are data decoded as code.
  - No gauge calls `+0x9c` (named variables), and none dereferences an element's variable pointer. Retail's 120 gauges give 0 on the same checks.
  - **One exception:** `ultim757/generic.gps_dm.gau` dereferences MODULE_VAR `+4`, the pointer PANELS `+0x98` fills. It writes var `0x6b` (GLOBAL `+0x7cc`, autopilot heading target, 16-bit) and reads var `0x6a` (`+0x7c8`, heading hold). The GPS steers the autopilot through it.
  - **Win32 imports:** 143 `DisableThreadLibraryCalls`, 59 `wsprintfA`, 57 `_ftol`; 47 with a statically linked MSVC CRT (~60 KERNEL32 functions: heap, TLS, critical sections, environment, files, `LoadLibraryA`/`GetProcAddress`); 105 import `MSVCRT.DLL`; resource APIs (20); WINMM `mmio*` (2); `DirectSoundCreate` (2); `FindWindowA` (2); `CreateFileA`/`ReadFile` (1). `abrakedis_v2.gau` imports `autobrakes`/`ab_in_use` from `Autobrake_V2.GAU`.
  - **MDLs:** all PE DLLs (module 31) with ~1 KB code, like retail's normal models; none carries crash-MDL-sized code (~9 KB). 21 share one 968-byte converter stub (`MDL610.MOD`, 71,680 bytes each) that loads the model from `.rsrc` through `FindResourceA`/`LoadResource`/`LockResource`. `beavmp.mdl` has retail `CESSNA182S_N.MDL`'s layout.
  - `PNW.ISO` is data only (13 BGL, ~11,800 R8 textures, 9 flights, installers): a scenery and texture test, not a guest test.
- **Unknown import id in the retail host** (`src/host/runtime/host_rt_modules.c`, 0x407ac0/0x407fe0): `module_with_id` finds nothing, acquire returns 0, the slot stays 0, the module still loads and inits. An add-on can list an OpenFS98 extension module and test for null with no `#ifdef` in the retail build.
- **DirectPlay protocol scope (2026-11-15).** [MC-DPL4CS] documents dialects DX6VERSION (9) to DX9VERSION (14); `IDirectPlay3`/`4` interfaces do not change the wire. Retail FS98 on a DirectX 6+ runtime speaks a documented dialect; DirectX 5-only peers are undocumented. Port 47624 (UDP broadcast, TCP to a named host), sessions TCP/UDP 2300–2400. DirectPlay is still an optional Windows 10/11 feature.
- **Module threads (2026-11-15).** MULTIP (send and receive), BOOSTER and UTIL (trace) call `CreateThread`.
- **FS98 versions (2026-12-09).** `FLTSIM98.EXE` version stamps across `~/source/fs98stuff/isos` and the add-on discs: 6.10.418 (1997-08-07, the reference), 6.10.419 (1997-08-26, the Spanish, German and French CDs; 1997-10-29, the 10 November pressing), 6.10.440 (1997-10-17, the Flight Shop converter's modules), 6.10.446 (1997-12-18, Patch Set 1). `isos/FLTSIM98.ISO` is a full 446 pressing with the same instruction streams as `fs98pat1.exe` (EXE, PANELS, MAIN, HG2D compared); most of its modules load 0x10000 higher than the reference's. Changed instructions against 418, normalised: CONTROLS +5,900 (17,376 → 23,267), HG2D ~6,650, MULTIPLAYER ~1,650, EXE ~970, MAIN ~740, PANELS ~390, G3D ~320, ADVDRV ~230, FE ~225, SOUND ~70, WINMSG ~45. Patch 1 also replaces four gauges (`Bendix_King_Radio.AP`, `.DME`, `Bendix_King.ADF.Slaved`, `Cessna_182_RG.Controls`), ten adventures and two lessons.
- **The 446 oracle (2026-12-21, user).** Retail 446 is the reference CD with `fs98pat1.exe` applied, not `isos/FLTSIM98.ISO`. The ISO is a Japanese pressing: seven modules the patch does not ship (SIMSUI, MPDIALOG, WORLD, ACONTAIN, MPCHAT, HELP, OPTIONS), eleven more gauges and the flight data also differ from the reference, so its flights could not be compared with 418's. Its 11 patched binaries have the patch's code. A static delta map made that day (`/media/steve/Data/openfs98/p31/summary.md`, not yet merged into `docs/modules`) counts far fewer changed instructions than the entry above, whose counts decoded tables as code: for example CONTROLS 9,382 -> 11,023 in all.
- **Payware corpus (2026-12-09).** `payware-survey-2026-12-09.md`, tools in `tools/addon_survey/`, binaries in `bin/addon-survey/`. 2,663 FS98-targeted binaries beyond the freeware corpus (1,772 gauges, 885 MDLs, 6 modules); 687 FS2000-only; 51 Microsoft modules. 710 of the MDLs are the Flight Shop converter's `MDL610` shell. Beyond the freeware shim: named shared memory 250 binaries, DirectSound 191, window walking 73, GDI onto FS98's windows 17 (24 GDI functions retail never calls), `MSVCRT40.DLL` 400, registry and INI files a few. The freeware corpus is now `fs98stuff/freeware/`: 23 zips, 239 binaries.
  - **Curated payware flight list (epics Story 8.7):** the Flight One 747-400 (`GIANTS_OF_THE_SK.iso`), one VIP Classic Airliners aircraft, one HQ Aircraft Collection 99 aircraft, one Airliner 98 aircraft, one converted Flight Shop aircraft, the Concorde SST and the L-1011 TriStar. The story names the exact aircraft when it starts.
  - **Curated scenery list (epics Story 7.6):** PNW, aeroSOFT Canary Islands, African Safari, Australia Scenery Special Edition 98, Wilco Grand Canyon, Global Sorties.
