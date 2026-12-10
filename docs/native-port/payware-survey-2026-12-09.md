# Payware add-on survey (2026-12-09)

A static survey of `~/source/fs98stuff/payware/` (47 discs and archives), run the same way as the freeware corpus survey of 2026-11-15 (`decisions.md`, "Third-party corpus"). Nothing was run and wine was not touched. This is input for a correct-course: none of the plan documents has been changed.

How to repeat it: `tools/addon_survey/` (see `docs/tools.md`). The collected binaries and the JSON databases are in `bin/addon-survey/`, which git ignores.

## Method

- **Unpacking.** `unpack.py` opens each disc recursively and keeps every PE32 image that exports `Linkage`: gauges, MDLs and modules.
  - **Archives:** ISO, BIN/CUE and raw sectors, zip, 7z, RAR (needs `unrar`), MS cab, InstallShield 5 cabs (in place, with their `.hdr`), MS-compressed `_` files, InstallShield 3 `.Z`, and Setup Factory installers (PKWARE DCL streams).
  - **Damaged archives:** a spanned or damaged archive is kept partly extracted and listed as `partial`.
- **Classification.** `analyze.py` reads imports, exports and the first `Linkage` dwords. `final.py` then sorts each binary into one of three groups:
  - **FS2000:** it imports FS2000's `FSRES`/`IMGUI`/`UTIL` C++ API, or it sits only under an FS2000 folder.
  - **Microsoft:** an FS98 module id.
  - **FS98:** everything else.
- **Baseline check.** The same tools over `fs98stuff/freeware/` give 239 unique binaries (214 gauges, 22 MDLs, 3 MDLs named `.nmp`/`.md$`). That set is 23 zips, where the 2026-11-15 survey counted 230 binaries in 22.

## Counts

| | Unique binaries |
|---|---|
| Payware, not in freeware | 3,401 |
| FS98-targeted | 2,663 (1,772 gauges, 885 MDLs, 6 modules) |
| FS2000-only (out of scope) | 687 |
| Microsoft modules (patch and converter copies) | 51 |

**Microsoft's code inside the FS98-targeted 2,663:**
- 18 gauges and MDLs are byte-identical to retail CD files.
- 74 are identical to Flight Shop converter or Patch 1 files, and about 70 more carry the converter's names (`737_0xx`, `CES_0xx`, `GEN_`, `LEA_`, `BEN_`).
- **710 of the 885 MDLs** are 71,680 bytes, the converter's `MDL610.MOD` shell. Converted Flight Shop aircraft are the bulk of payware models.

**Third-party code:** about 2,500 binaries.

**Where the binaries come from:** the largest contributors are VIP Classic Airliners (302 gauges, 190 MDLs), HQ Aircraft Collection 99, VIP Classic Wings 98, Airliner 98, LEGENDARY and the RAF Collection. Every disc yielded binaries except two scenery-only packages.

## What payware needs that the freeware corpus did not

Feature counts over the 2,663 FS98-targeted binaries, against the 239 freeware ones:

| Feature | Payware | Freeware | Main sources |
|---|---|---|---|
| Named shared memory (`CreateFileMappingA`/`OpenFileMappingA`/`MapViewOfFile`) | 250 | 0 | HQ 117, Flight One 747 69, lhp 31, L-1011 28 |
| DirectSound | 191 | 2 | Flight One 747 77, lhp 38, HQ 35, L-1011 32 |
| Finds FS98's windows (`FindWindowExA`, `GetActiveWindow` + `GetWindow`, `EnumWindows`) | 73 | 2 | Flight One 747 61, HQ 8 |
| GDI drawing straight onto an FS98 window (`GetDC` on a child window, then `BitBlt`) | 17 | 0 | Flight One 747 16, Lago 1 |
| Registry (`RegOpenKeyExA`, `RegQueryValueExA`, `RegSetValueExA`) | 5 | 0 | L-1011, Concorde, Lago |
| INI files, `FindFirstFileA` | 6, 4 | 0 | Lago, fs-traffic |
| Subclasses FS98's window, edits its menus, own dialogs and timers, exception filters | 3–4 | 0 | the `FS6IPC.DLL` module and the tools built on it |
| `MSVCRT40.DLL` (the VC 4 CRT DLL: `malloc`, `free`, `_initterm`, `_adjust_fdiv`, `_ftol`) | 400 | 0 | Modern Fighters 144, Airliner 98 127, 747 Jumbo Jet 73 |
| `MSVCRT.DLL` | 1,239 | 113 | |

Not found anywhere in the FS98-targeted set:
- threads, events or processes;
- `VirtualProtect`;
- printing, consoles or MFC.

FS2000's MFC and C++ dialog API appears only in the FS2000 binaries.

**New imports (no freeware binary imports them):**
- **GDI32: 24 functions retail FS98 never calls.** Regions, `Arc`, `Ellipse`, `Polygon`, pens and `LineTo`, `SelectClipRgn`, `SetTextAlign`, `SetMapMode`, `EnumFontFamiliesExA`, `GetOutlineTextMetricsA`, and `AddFontResourceA`/`RemoveFontResourceA` (a gauge installing its own TrueType font). The printing calls appear only in FS2000 binaries.
- **USER32 window, menu and dialog work:**
  - window search and walking: `FindWindowExA` 59, `GetWindow`;
  - subclassing: `SetWindowLongA`/`CallWindowProcA` 11;
  - menus: `AppendMenuA`, `InsertMenuItemA`, `DrawMenuBar`;
  - dialogs: `DialogBoxParamA`, `CreateDialogParamA`;
  - message loops: `PeekMessageA`/`DispatchMessageA`;
  - `SetTimer`, mouse capture, `MessageBoxA` (148 binaries).
- **KERNEL32:**
  - `Global*` memory (~130);
  - file mappings;
  - `Find*File`, `GetPrivateProfile*`, `GetVolumeInformationA`, `GetTimeZoneInformation`, `GetLocalTime`;
  - `QueryPerformanceCounter`, `Sleep`, `RtlUnwind`, `SetUnhandledExceptionFilter`, `IsBad*Ptr`.
- **MSVCRT:** C++ exception handling (`__CxxFrameHandler`, `_except_handler3`), `_setjmp3`/`longjmp`, `fopen`/`fread`, and the `_CI*` x87 math helpers.
- **`DSOUND.DLL` ordinal 1** (`DirectSoundCreate` by ordinal), 18 binaries.
- **`VERSION.DLL`**, used by `FS6IPC.DLL`.

## Third-party modules (`Modules/`, loaded by the host, not by PANELS)

| Module | Id | Source | Imports |
|---|---|---|---|
| `FS6IPC.DLL` 6.1.0.53/54 | 21007 | FS Clouds 98 / Flight Director 98, FS FlightBag | KERNEL32 51, USER32 32, VERSION 3 |
| `LagoIntf.DLL` 1.3 | 6484 | Lago General Aviation | KERNEL32 31, USER32 26, ADVAPI32 4, GDI32 2 |
| `PLAYINTF.DLL` 1.0.3–1.0.4.2 | 0 | Lago General Aviation | KERNEL32 17, USER32 6 |

FS6IPC is the FS98 ancestor of FSUIPC: external programs (weather, flight planners, moving maps) talk to FS98 through it. It runs inside FS98 and the external programs run outside, so on native targets it only helps if those programs can reach our process. The spec's guest covers gauges and MDLs; third-party code in `Modules/` (AD-13 covers only retail PEs) is not yet planned.

## Microsoft binaries on payware discs, and Patch 1

- **Patch Set 1, as shipped on add-on discs.** AA and the Airbus 98 discs ship `fs98pat1.exe` (6.10.446). The Flight One 747-400 installer refuses to continue unless `fs98pat1.txt` is present.
- **Flight Shop converter copies.** *747 Jumbo Jet* ships the converter `FSCONV98.EXE`, which installs its own patched modules (6.10.440: MAIN, PANELS, G3D, HG2D, FE, CONTROLS, SOUND, ADVDRV, WINMSG, MULTI) and an FS95 `FSCONV.EXE` with ADVDRV 6.0.0.119.
- **A full 6.10.446 pressing.** `isos/FLTSIM98.ISO` was pressed at 6.10.446, with the same code as the patch (instruction streams identical for the EXE, PANELS, MAIN and HG2D).
- **The versions in this collection:**
  - 418, the reference (August 1997);
  - 419, the August-26 European pressings and the November pressing;
  - 440, the converter (October 1997);
  - 446, Patch 1 (December 1997).

Payware from 1998–99 was built and tested against 440 or 446, not 418.

## Not covered

- **Not checked:** the two guest-level checks of 2026-11-15, whether a gauge calls `+0x9c` (named variables) or dereferences a MODULE_VAR pointer.
- **Still not opened:** Apollo's `_SYS1.CAB` (system files), one Setup Factory stream in FS FlightBag, and Modern Fighters' `INSTALL.EXE`.
- **Partly extracted:** TU-154's `TU_DISK1.ZIP` (a spanned zip, CRC errors on some gauges), whose damaged binaries may be missing or counted wrongly.
- **Possible misclassification:** the FS98/FS2000 split goes by folder names and imports, so a few binaries may be on the wrong side.
- **Not surveyed:** external `.exe` tools such as planners and FS6IPC clients. They run outside FS98.
