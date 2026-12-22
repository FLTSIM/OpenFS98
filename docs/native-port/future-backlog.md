# Future work (not the port)

Out of scope for this spec. Recorded so the port does not block it.

## FS9 support

Splits three ways, plus a flight model:

- **MDL8 model loader** (data). 38 of 40 MDLs in the FS9 corpus (`~/source/fs2004stuff/Aircraft`, 39 folders) are RIFF MDL8; 2 are FS98-style DLLs.
- **XML gauge interpreter** (data). 14 of the corpus panels are XML gauges in CABs.
- **FS9 C gauges** through the x86 guest, with a larger but bounded shim: statically linked MSVC CRT (~70 KERNEL32 functions), files, resources, DirectSound (8 call `DirectSoundCreate`), some `FindWindowA`/`LoadLibrary`/`GetProcAddress`. 27 in the corpus. Assumed to read sim state through the panel token API (`lookup_var`/`execute_calculator_code`), mapped to native values; verify against the FS9 SDK `gauges.h`.
- **Reimplemented FS9 stock gauges.** Most panels reference Microsoft stock gauges (Cessna, Bendix_King_Radio…) that ship with FS9, not the aircraft.
- **Optional FS9 flight model** for FS9 aircraft.

## FS2000 add-ons

687 FS2000-only binaries turned up in the payware set (`payware-survey-2026-12-09.md`): gauges and modules built on FS2000's `FSRES`/`IMGUI`/`UTIL` C++ API, and aircraft under FS2000 folders on dual-format discs. Not FS98; same footing as FS9 support.

## Backlog

1. Airports generated from X-Plane free data (taxiways, signage).
2. Better terrain heights, batch-downloaded or streamed.
3. Satellite imagery, downloaded or streamed and converted.
4. Buildings from Microsoft building footprints. Needs 14.
5. Trees from coverage data. Needs 14.
6. Live ADS-B traffic, ~1 minute delayed for smooth interpolation.
7. Live shipping traffic (maybe).
8. Live METAR weather, with weather-model improvements if needed.
9. 3D blocky clouds visible at distance instead of 2D.
10. Player toggles to restore individual fixed retail bugs.
11. Internet multiplayer (NAT traversal, lobbies), and DirectPlay peers on DirectX 5-only runtimes.
12. A user-run 74-flight check for Mac, if Mac users report real issues.
13. Third-party modules in `Modules/` (FS6IPC.DLL, Lago's LagoIntf/PlayIntf) through the guest, and the outside programs that talk to FS98 through FS6IPC (Windows first, through real window messages; Linux and Mac need a bridge).
14. An optional modern renderer with real depth, taking over at G3D (see below). Comes before 4 and 5.

GPS output to the LAN for EFBs is now in the port, as the CAP-9 add-on.

## Modern renderer and dense scenery

From a code reading on 2026-12-21 (6.10.418 source; nothing profiled). Recheck HG2D once Epic 3 has ported 6.10.446, which changes it heavily.

**Why dense scenery can't go through G3D as it is:**
- The main loop is one frame callback on one thread (`fs98_host_rt_run`). G3D interprets the scenery program and transforms its points on the CPU every frame, and Direct3D gets vertices already projected.
- Fixed limits come first: the scene program is one `0x40000`-byte block, and the depth queue holds 250 to 700 models by detail level.

**Retail's Direct3D path has no depth buffer:**
- `hg2d_device_states` turns `ZENABLE` (7) and `ZWRITEENABLE` (14) off, nothing turns them on, and no Z-buffer surface is created.
- Every vertex has the constant `sz` 1.0. What is in front is decided by drawing order alone.
- Polygon vertices do carry `rhw` = 1 / view depth, for perspective texturing. It is in the current object's scale, so it can't be compared between objects.
- A comparable distance does exist: G3D `+0x44` removes the object's scale (GLOBAL `+0xd42`, `+0x320`), and HG2D calls it for most polygon vertices to work out fog. Points and lines have a constant `rhw` too.

**Direction (Steve, 2026-12-21: take over at G3D):**
- **Take over at G3D, before projection,** with its points and each object's position and scale. That gives one depth buffer for old and new geometry, and lets the GPU do the transforms.
- **Not the route, but a possible throwaway prototype** to see which old scenery breaks under depth testing: write `sz` in HG2D from the G3D `+0x44` distance. It needs a prototype for precision, and for the primitives that have no distance.
- **Optional, never the default for checks:** it won't match retail frame for frame. The faithful renderer stays for the 74 flights.
- **Still needs handling:** layers on the ground (roads, runways, markings, shadows), scenery that relies on drawing order, transparent surfaces, and cockpit-to-horizon depth range.
- **Buildings and trees:** worker threads load and build tiles (AD-9 allows module threads), the GPU keeps them as static or instanced meshes, and the sim thread passes only the camera and the visible tiles. FS98's own modules stay on the sim thread.
- **Hook:** add-ons need a way to draw into the 3D view, probably a service of the extension module (Story 9.2). Not in the plan yet.
