# Sprint Change Proposal: FS98 Patch Set 1 (6.10.446), and the payware corpus

**Date:** 2026-12-09 · **Mode:** batch · **Status:** approved by Steve 2026-12-09 (revised first: third-party modules dropped; scenery story added) and applied

## 1. Issue summary

Two findings of 2026-12-08/09, handled in one proposal because they touch the same epics.

1. **FS98 Patch Set 1.**
   - **What it is:** Microsoft's last FS98 build, 6.10.446 (1997-12-18). It replaces `FLTSIM98.EXE`, MAIN, PANELS, G3D, HG2D, FE, CONTROLS, SOUND, ADVDRV, WINMSG and MULTIPLAYER, four gauges, ten adventures and two lessons.
   - **Who depends on it:** payware add-ons assume it. Discs ship `fs98pat1.exe` or the Flight Shop converter's 6.10.440 modules, and the Flight One 747-400 installer refuses to run without the patch.
   - **What the port targets today:** 6.10.418, the August 1997 reference.
   - **Decision:** Steve decided on 2026-12-09 that the port should behave as 446.
   - **Evidence:** `isos/FLTSIM98.ISO` is a complete 446 pressing whose instruction streams match `fs98pat1.exe`'s for the EXE, PANELS, MAIN and HG2D. Against the reference, the patch changes about 19,000 instructions:
     - CONTROLS +5,900;
     - HG2D ~6,650 of 101k;
     - MULTIPLAYER ~1,650;
     - the EXE ~970, MAIN ~740, PANELS ~390, G3D ~320, ADVDRV ~230, FE ~225, SOUND ~70, WINMSG ~45.
2. **The payware survey** (`payware-survey-2026-12-09.md`).
   - **How big it is:** 2,663 FS98-targeted binaries beyond the freeware corpus. About 2,500 are third-party; 710 of the 885 MDLs are Flight Shop converter shells.
   - **What they need that the guest's Win32 shim doesn't list:**
     - named shared memory (250 binaries), DirectSound (191), window walking (73);
     - GDI drawing straight onto FS98's windows (17), using 24 GDI functions retail never calls;
     - `MSVCRT40.DLL` (400);
     - registry and INI files;
     - USER32 menus, subclassing, dialogs and timers.
   - **Third-party `Modules/`** (FS6IPC.DLL id 21007, LagoIntf.DLL id 6484) exist, but are left out by Steve's decision: the port makes sure planes, gauges and terrain work.
   - **Scenery:** the payware also carries third-party scenery (BGL files and textures: PNW, aeroSOFT Canary Islands, African Safari, Australia SE 98, Wilco Grand Canyon, Global Sorties). The plan checks no third-party scenery, though our own code reads it. Patch 1 itself fixes a scenery-buffer overflow seen "with London scenery (and some 3rd party scenery as well)".
   - **The corpus has moved:** it is now `fs98stuff/freeware/`, 23 zips and 239 binaries, where the plan pins 22 and 230.

Category: new requirement (a stakeholder decision) plus a requirement discovered from evidence.

## 2. Impact analysis

### Epic impact

| Epic | Impact |
|---|---|
| 1, 2 | None. Epic 1 is in progress (1.8–1.10); Story 1.6's 418 references stay valid for the 418 build. MFC42 is not patched. |
| **New 3: FS98 Patch Set 1** | New epic between MFC42 and native i386. Every epic from the old 3 on is renumbered +1; all of them are backlog. |
| 4 (was 3) native i386 | CAP-1 compares against the 446 references; the headless smoke run uses the 446 GLOBAL-dump flight. |
| 5 (was 4) retail bugs | Unchanged in substance; the register will already have been re-triaged against 446 (Story 3.9). |
| 6 (was 5) 64-bit | Unchanged; it compares against the fixed i386 build, which is now 446-based. |
| 7 (was 6) setup and Release 1 | Patch 1's adventures and lessons are data: setup takes them from a 446 pressing or from `fs98pat1.exe` if given one. New Story 7.6: third-party scenery matches retail 446 (no guest needed, so it is in Release 1). The release notes name the version. |
| 8 (was 7) third-party guest | The shim covers payware aircraft and gauges; the MDL and per-gauge checks cover the payware corpus; the flight pass adds a curated payware list. |
| 9–11 (were 8–10) | Renumbered. 11.1 (DirectPlay) records each peer's FS98 version; Patch 1 changed MULTIPLAYER. |

### Story impact
- **No story in progress or done changes.**
- **Moved:** Epic 1's action items move with the renumbering (ISO script to epic 7, DirectPlay checklist to epic 11, the `-m32` recorder to epic 8).

### Artifact conflicts
- **SPEC:**
  - a new CAP-13 (behave as 446);
  - CAP-7's corpus;
  - the guest-shim constraint;
  - the Release 1 success signal names 446;
  - new assumptions;
  - a new CAP-14 (third-party scenery);
  - a non-goal for third-party modules and their outside programs;
  - assumptions renumbered.
- **Architecture spine:**
  - a new AD-28 (one FS98 version behind a build switch);
  - AD-8 (which references CAP-1 uses);
  - AD-21 (guest GDI onto windows and child-window order).
- **`decisions.md`:**
  - the payware measurement;
  - two rejected options;
  - the curated payware flight list.
- **`future-backlog.md`:** third-party modules (FS6IPC, Lago) and their outside programs, and the FS2000 binaries found in payware.
- **`sprint-status.yaml`:** regenerated, with the action items' epic numbers updated.
- **Other documents:** the DirectPlay checklist's story number, and the "Not every FS98 CD is the reference" pitfall in `AGENTS.md` (446 rebased the modules by +0x10000). The AGENTS.md note is left for Story 3.1 to make, since that story produces the evidence.

### Technical impact
- **Version-specific data:** decompiled data initialisers, relocation and rebind lists, the `data_images` manifest and the image-base guard are per version, because 446 moved most module bases by +0x10000. The switch has to cover them, not just code.
- **Harness inputs:** every difftest harness takes its retail DLL from a version-specific install. The 446 install is a separate wine prefix, never the shared one.
- **Cost:** about 19,000 changed instructions, roughly one SIM1 (17,836), spread over twelve binaries. CONTROLS and HG2D are the bulk.

## 3. Recommended approach

**Direct adjustment:** a new epic, plus edits to existing stories.

- **Where it goes:** the new Epic 3 runs in the wine build, where the differential method and all its harnesses already work.
- **What the switch does:** `FS98_VERSION=418|446` selects version-specific code and data. 418 stays the frozen oracle for existing baselines. 446 deltas are verified against retail 446 under wine at full N, and the all-ours 446 build matches newly recorded 446 references on all 74 flights.
- **Why before native:** the native port is then born as 446. Native work has one reference set, and the 446 frame changes never mix with Epic 5's bug-fix changes.
- **Dependencies:** Epic 3 needs only Epic 1, so it can run beside Epic 2 if agents are free.

**Risk:**
- **CONTROLS +34%:** its growth suggests new subsystems (the NT361 control module support, `FLTSIM98.CFG` parsing) rather than local fixes.
- **HG2D's 3D-board changes:** they need the Direct3D path exercised under wine (HG2D_FRAMES_MODE).
- **Effect on Release 1:** native work starts later by the size of the epic.

## 4. Detailed change proposals

Story and epic numbers in this section are the **new** ones unless marked "was".

### 4.1 New epic: Epic 3, FS98 Patch Set 1 (6.10.446)

```
## Epic 3: FS98 Patch Set 1 (6.10.446)

The decompilation behaves as FS98 6.10.446 (Patch Set 1, 1997-12-18), Microsoft's last FS98
build, behind a build switch that keeps 6.10.418 buildable as the frozen oracle. Covers CAP-13,
AD-28. Runs in the wine build; it needs only Epic 1 and may run beside Epic 2.

### Story 3.1: The 446 install, catalogued, and the delta map

As the developer,
I want retail 6.10.446 installed from `isos/FLTSIM98.ISO` in its own wine prefix, catalogued,
and every changed function located,
So that the patch work starts from a measured list.

**Given** Epic 1
**When** I install the 446 pressing into a separate prefix (never the shared one) and catalogue it
with `tools/pressing_catalogue.py`
**Then** `docs/building.md` lists it beside the reference ("Which CD"), with its image bases,
and `AGENTS.md`'s pressing pitfall names it
**And** the 446 pressing's EXE and modules are shown to have the same instruction streams as
`fs98pat1.exe`'s (and the 3 gauges, 10 adventures and 2 lessons are listed)
**And** for each of the 12 binaries, a delta map in `docs/modules/<name>.md` lists every changed
function by our names and 418 address, its 446 address, and whether code, data or both change,
with the patch's readme item it belongs to where one fits

### Story 3.2: The version switch

As the developer,
I want `FS98_VERSION=418|446` in the shared flag set,
So that one tree builds either version and nothing mixes them.

**Given** Story 3.1
**When** I build `win32-retail` both ways
**Then** version-specific code is selected per function with `#if FS98_VERSION` (no duplicated
modules), and per-version data initialisers, relocation and rebind lists, data-image rows and
image bases come from per-version files (AD-28)
**And** the 418 build is byte-identical to before the switch and every 418 baseline in
`docs/tools.md` is unchanged
**And** a build check refuses a module of one version beside a host or module of the other

### Story 3.3: Harnesses against 446

As the developer,
I want every difftest, data-image check and break suite to take its retail binary from the
446 install when the switch is 446,
So that each delta is checked against retail 446, not against our reading of it.

**Given** Story 3.2
**When** I run each harness with `FS98_VERSION=446` before any delta is ported
**Then** functions the delta map marks unchanged match 446 retail at full N, and the changed ones
are the only differences, each listed
**And** `docs/tools.md` records a 446 baseline beside each 418 baseline

### Story 3.4: The host EXE and the small modules

As the developer,
I want the 446 deltas in the host and in MAIN, PANELS, G3D, FE, SOUND, ADVDRV and WINMSG
(dispatchable module by module),
So that these match retail 446.

**Given** Story 3.3
**When** each module's deltas land
**Then** its harness matches retail 446 at full N with 0 differ, and its 418 build and baseline
are unchanged
**And** a break in each delta is caught
**And** new or changed retail bugs in 446 code are logged in `retail-bugs.md` and marked

### Story 3.5: CONTROLS 446

As the developer,
I want CONTROLS' 446 changes (about 5,900 added instructions: `FLTSIM98.CFG` creation and
parsing, the NT361 control-module support, the joystick changes),
So that CONTROLS matches retail 446.

**Given** Story 3.3
**When** the deltas land
**Then** `controlsdiff` matches retail 446 at full N with 0 differ, its fixture CFG files include
ones 446 parses differently from 418, and `controls-breaks` catches breaks in the new code
**And** the 418 build and baseline are unchanged

### Story 3.6: HG2D 446

As the developer,
I want HG2D's 446 changes (about 6,650 instructions: 3D-board fixes, the cloud texture, PCI
bandwidth, secondary DirectX devices),
So that HG2D matches retail 446 on both renderers.

**Given** Story 3.3
**When** the deltas land
**Then** HG2D's harnesses match retail 446 at full N, and the frame comparison matches retail 446
on the software renderer and on Direct3D (`HG2D_FRAMES_MODE=640x480x16`)
**And** the 418 build and baseline are unchanged

### Story 3.7: MULTIPLAYER 446

As the developer,
I want MULTIPLAYER's 446 changes (host removes players, extended-character names, Flight Shop
visuals, a GPF fix),
So that MULTIP matches retail 446 before Epic 11 builds its transport.

**Given** Story 3.3
**When** the deltas land
**Then** MULTIP's harness matches retail 446 at full N, and the 418 build and baseline are unchanged

### Story 3.8: The three patched gauges

As the developer,
I want the 446 versions of `Bendix_King_Radio.AP`, `Bendix_King_Radio.DME`,
`Bendix_King.ADF.Slaved` and `Cessna_182_RG.Controls` (the patch's `BEN_*`/`CES_*` files),
So that the rebuilt gauges match retail 446.

**Given** Story 3.3
**When** I run `gauges-check` with the switch at 446
**Then** all 120 gauges match their 446 retail binaries at full N, the four changed ones included

### Story 3.9: The retail-bugs register against 446

As the developer,
I want every register entry checked against 446,
So that Epic 5 fixes the bugs 446 still has.

**Given** Stories 3.4 to 3.8
**When** I rerun each entry's triggering case against retail 446
**Then** each entry is marked fixed by 446 (closed, citing the delta), still present, or changed,
and entries for bugs new in 446 code are added
**And** `RETAIL BUG (kept)` markers match the 446 register, and Story 1.5's consistency check passes

### Story 3.10: The 446 references, and 446 becomes the default

As the developer,
I want retail 446 recorded the way Story 1.6 recorded 418, and the all-ours 446 build matched
against it,
So that native work has its baseline (AD-8).

**Given** Story 3.9
**When** I record the 74 flights and the scripted flights from the 446 install twice, plus the
GLOBAL-dump flight for Story 4.6
**Then** the checksums are identical, the manifest names pressing 6.10.446, and nondeterministic
flights are listed
**And** the all-ours 446 build is frame-identical to them on all 74 flights, and `main-dialogs`
and `flights-play` pass
**And** `FS98_VERSION` defaults to 446; native targets build 446 only; 418 stays buildable in
`win32-retail` for its baselines (AD-28)
```

### 4.2 Renumbering

- **Epics:** old 3–10 become 4–11, and every story with them (3.n → 4.n, …, 10.n → 11.n).
- **Cross-references:** every "Epic N", "Story N.M", "Stories …" and "N.M's" reference in `epics.md` follows, as do the FR coverage map, the Epic List and the epic-level "Covers" lines.
- **SPEC's Assumptions:** Story 7.7 → 8.7, 10.1 → 11.1, 6.1 → 7.1.
- **DirectPlay checklist:** its title becomes "for Story 11.1"; Stories 10.2/10.4 → 11.2/11.4.
- **Gate dependencies:** Story 4.1 "Given Epic 1" → "Given Epic 3"; Story 5.1 (was 4.1) "Given Epic 3 (FR1 passes)" → "Given Epic 4 (FR1 passes)"; and so on through the shift.

### 4.3 Epic 4 (was 3): native i386 compares against 446

```
Story 4.6 (was 3.6), last-but-one AC
OLD: a headless smoke run flies Story 1.6's GLOBAL-dump flight ...
NEW: a headless smoke run flies Story 3.10's GLOBAL-dump flight ...

Story 4.12 (was 3.12)
OLD: **Given** Story 3.11 and Story 1.6's references
     ... all 74 flights are frame-identical to retail, kept bugs included (FR1)
NEW: **Given** Story 4.11 and Story 3.10's references (retail 6.10.446)
     ... all 74 flights are frame-identical to retail 6.10.446, kept bugs included (FR1)
```
FR1 in the inventory: "frame-identical to the retail references" → "frame-identical to the retail 6.10.446 references (Story 3.10)".

### 4.4 Epic 7 (was 6): setup and Release 1

```
Story 7.1 (was 6.1), new AC after "setup accepts every catalogued pressing":
**And** whichever pressing is installed, the program behaves as 6.10.446, since the code is ours;
the pressing supplies only data

Story 7.3 (was 6.3), new AC:
**And** Patch Set 1's 10 adventures and 2 lessons are installed from a 6.10.446 pressing, or from
`fs98pat1.exe` (or its extracted files) if the user points setup at one; otherwise the pressing's
own are kept and setup says which the user has

Story 7.7 (was 6.6, Release 1 archives), "Given Story 7.5" becomes "Given Story 7.6", and the
release-notes AC adds:
**And** the release notes say the program behaves as FS98 6.10.446 (Patch Set 1), and list the
third-party scenery checked in Story 7.6
```

New story, before the archives:

```
### Story 7.6: Third-party scenery matches retail

As a player,
I want my 1998 scenery add-ons to draw as they did in FS98,
So that the terrain I bought still works.

**Acceptance Criteria:**

**Given** Story 7.5, and Story 3.10's 446 install
**When** each package on the curated scenery list in `decisions.md` (PNW, aeroSOFT Canary Islands,
African Safari, Australia Scenery SE 98, Wilco Grand Canyon, Global Sorties) is installed into
retail 446 under wine (its own prefix) and into the native build's user root, and a scripted
FRAMELOCK flight over it is recorded from retail
**Then** the native build is frame-identical to retail 446 over each package on `linux-x86_64` and
`windows-x64`
**And** each package's flights from its own disc load and fly, and any scenery file our code
refuses or reads differently is listed and fixed
**And** a package whose installer will not run under wine is installed by copying its files, and
the manifest says so
```

### 4.5 Epic 8 (was 7): the payware corpus and third-party modules

The Epic 8 intro: "the 22 aircraft fly" → "the freeware corpus (23 aircraft) and a curated payware list fly"; "Covers FR7, AR19, AD-7, AD-17, AD-19, AD-27" adds AD-21.

```
Story 8.3 (was 7.3)
OLD: I want the guest's imports served from `fs98win32`: the static MSVC CRT's ~60 KERNEL32
     functions, `MSVCRT.DLL`, the resource APIs, WINMM `mmio*`, `DirectSoundCreate`,
     `FindWindowA`, `CreateFileA`/`ReadFile`,
     So that the 230 corpus binaries find everything they call.
     ... **When** I run a static check over all 230 binaries in `~/source/fs98stuff`
NEW: I want the guest's imports served from `fs98win32`: the static MSVC CRT's KERNEL32 set,
     `MSVCRT.DLL` and `MSVCRT40.DLL`, named file mappings shared between guest images, `Global*`
     memory, file search and INI files, the registry (`fs98win32`'s registry file), the resource
     APIs, WINMM `mmio*`, `DirectSoundCreate` (by name and ordinal 1), USER32 window walking
     (`FindWindowA`/`FindWindowExA`, `GetActiveWindow`, `GetWindow`, `EnumWindows`) and
     `MessageBoxA`, and GDI drawing onto windows (Story
     4.8's subset plus the 24 functions only add-ons call, and fonts an add-on installs with
     `AddFontResourceA`),
     So that every corpus binary finds everything it calls.
     **When** I run a static check over the corpus: the 239 freeware binaries
     (`~/source/fs98stuff/freeware`) and the 2,663 FS98-targeted payware binaries
     (`bin/addon-survey/`, `tools/addon_survey/`), less the six third-party modules (FS6IPC,
     LagoIntf, PlayIntf), which are out of scope
     **Then** every import resolves to a real function
     **And** each added GDI32 and USER32 function passes a recorded vector set against wine
     **And** `GetWindow` and `EnumWindows` return FS98's windows in Win98's order, and drawing a
     guest does onto an FS98 window through `GetDC` appears in that window's presented frame (AD-21)
     **And** any exception is listed in `decisions.md` with its reason

Story 8.5 (was 7.5)
OLD: I want the corpus's 22 MDLs to load and draw, ...
     **Then** the 21 sharing the `MDL610.MOD` converter stub load their models from `.rsrc`, and
     `beavmp.mdl` loads with retail `CESSNA182S_N.MDL`'s layout
     **And** each model appears in a frame capture
NEW: I want the corpus's MDLs (25 freeware, 885 payware) to load and draw, ...
     **Then** every MDL sharing the `MDL610.MOD` converter stub (21 freeware, 710 payware) loads its
     model from `.rsrc`, and those with retail `CESSNA182S_N.MDL`'s layout (`beavmp.mdl`, the
     Flight One 747-400's 12) load with it
     **And** every MDL loads without a missing import, and one model per layout and per product
     appears in a frame capture

Story 8.6 (was 7.6)
OLD: I want each of the 208 corpus gauges run ...
NEW: I want each corpus gauge (214 freeware, 1,772 payware) run ...
     (the ACs unchanged; the input sets also cover gauges that share named memory, run as the
     groups that share it)

Story 8.7 (was 7.7)
OLD: ### Story 7.7: The 22 aircraft fly (the pinned dynamic pass)
     I want the 22 corpus aircraft to load and fly with working panels,
NEW: ### Story 8.7: The corpus aircraft fly (the pinned dynamic pass)
     I want the 23 freeware aircraft and the curated payware list in `decisions.md` (the Flight
     One 747-400, a VIP Classic Airliners and an HQ Collection aircraft, an Airliner 98 aircraft,
     a converted Flight Shop aircraft, the Concorde and the L-1011) to load and fly with working
     panels,
     (new AC) **And** the Flight One 747-400's CRT displays draw onto its panel windows, its gauges
     share `747GlobalConstantsFile`, and its sounds play
```


### 4.6 Epic 11 (was 10): DirectPlay

```
Story 11.1 (was 10.1), capture AC adds:
**And** the capture notes record each machine's FS98 version (6.10.418 or 6.10.446), and if the
wire differs between them (Patch 1 changed MULTIPLAYER), sessions are captured with each
```
The DirectPlay checklist's prerequisites gain "whether Patch Set 1 is applied (`FLTSIM98.EXE` version 6.10.446)".

### 4.7 SPEC (via `.memlog.md`, re-rendered)

```
New capability
- CAP-13
  - intent: The port behaves as FS98 6.10.446 (Patch Set 1), Microsoft's last FS98 build,
    whichever pressing the user installs from.
  - success: Every decompiled module, the host and the 120 gauges match retail 446 on their
    difftests under wine; the all-ours 446 build is frame-identical to the 446 references on all
    74 flights; 418 still builds and passes its baselines while the switch exists.

CAP-1 success
OLD: All 74 flights frame-identical to retail, kept retail bugs included.
NEW: All 74 flights frame-identical to retail 6.10.446, kept retail bugs included.

CAP-7 success
OLD: ... the 22 aircraft in `~/source/fs98stuff` (230 unique gauge and MDL binaries) load and fly
     with working panels, `generic.gps_dm.gau` steering the autopilot included.
NEW: ... every corpus binary (239 freeware in `~/source/fs98stuff/freeware`, 2,663 FS98-targeted
     payware from the 2026-12-09 survey) resolves its imports and its gauges match themselves on a
     real CPU; the 23 freeware aircraft and a curated payware list load and fly with working
     panels, `generic.gps_dm.gau` steering the autopilot included.

New capability
- CAP-14
  - intent: Third-party FS98 scenery (BGL files and textures) draws as in retail on every native
    platform.
  - success: Over each package on the curated scenery list (`decisions.md`), scripted flights on
    Linux x86-64 and Windows x64 are frame-identical to retail 6.10.446 with the same package.

Constraint (guest shim)
OLD: ... a bounded Win32 shim: the statically linked MSVC CRT's KERNEL32 set, `MSVCRT.DLL`,
     resources, WINMM `mmio`, `DirectSoundCreate`, `FindWindowA` (`decisions.md`).
NEW: ... a bounded Win32 shim sized by the corpus surveys (`decisions.md`): the statically linked
     MSVC CRT's KERNEL32 set, `MSVCRT.DLL` and `MSVCRT40.DLL`, named file mappings, resources,
     registry and INI files, WINMM `mmio`, DirectSound, window walking, and GDI drawing onto
     FS98's windows.

New constraint
- One FS98 version per build: 6.10.446 for every native target; 6.10.418 stays buildable in the
  wine build as the frozen oracle while its baselines are needed (AD-28).

New non-goal
- Third-party modules in `Modules/` (FS6IPC.DLL, Lago's modules) and the outside programs that talk
  to FS98 through them, for now.

Success signal, Release 1
OLD: ... flies any of the 74 flights frame-identical to retail ...
NEW: ... flies any of the 74 flights frame-identical to retail 6.10.446 (Patch Set 1), including
     over the checked third-party scenery ...

Assumptions
- Renumbered: Story 7.7 → 8.7, 10.1 → 11.1, 6.1 → 7.1.
- New: the payware survey is static and its FS98/FS2000 split is by folder names and imports;
  Story 8.3's static check is where it is confirmed.
- New: users of pressings before 446 get 418's adventures and lessons unless setup is given
  `fs98pat1.exe`; the program's behaviour is 446 either way.
```

### 4.8 Architecture spine

```
New: AD-28 — One FS98 version per build [ADOPTED]
- Binds: every decompiled module, the host, the gauges, the build, test tooling; CAP-13
- Prevents: a 446 module beside a 418 host; 446 changes checked only against our reading of them
- Rule:
  - Switch: `FS98_VERSION` (418 or 446) in the shared flag set. Version-specific code is chosen
    per function with `#if`; data initialisers, relocation and rebind lists, data-image rows and
    image bases come from per-version files.
  - Oracle: 418 is frozen; 446 deltas are verified against retail 446 (`isos/FLTSIM98.ISO`) under
    wine in their own prefix.
  - Targets: native targets build 446 only. `win32-retail` builds both while 418's baselines are
    needed.

AD-8, "What compares against what"
OLD: CAP-1 against the retail references, ...
NEW: CAP-1 against the retail 6.10.446 references (Story 3.10); Story 1.6's 418 references stay
     for the 418 build. ...

AD-21 adds:
- Guests: `GetWindow`/`EnumWindows` follow Win98's window order, and a guest's GDI drawing onto
  an FS98 window through `GetDC` lands in that window's surface and its presented frame, which
  FRAMELOCK compares.
```
The coverage table: CAP-13 → AD-8, AD-11, AD-28; CAP-14 → AD-8, AD-10; CAP-7 adds AD-21.

### 4.9 `decisions.md` and `future-backlog.md`

```
decisions.md, Rejected, adds:
| Keep 6.10.418 as the port's behaviour | Payware assumes 440/446 (it ships the patch or the
  converter's modules; the Flight One 747-400 requires the patch); 446 is Microsoft's last FS98. |
| Rebase the decompilation on 446 and drop 418 | Every module is verified against 418; 418 stays
  the frozen oracle behind AD-28's switch. |

decisions.md, Measurements, adds:
- Payware corpus (2026-12-09): a summary of `payware-survey-2026-12-09.md` (counts, the feature
  table's top rows), the curated flight list for Story 8.7, and the curated scenery list for
  Story 7.6.
- Patch Set 1 (2026-12-09): versions 418/419/440/446, the 446 pressing, and the per-module
  instruction-change counts.

future-backlog.md, Backlog, adds:
13. Third-party modules in `Modules/` (FS6IPC.DLL, Lago's LagoIntf/PlayIntf) through the guest,
    and the outside programs that talk to FS98 through FS6IPC (Windows first, through real window
    messages; Linux and Mac need a bridge).
FS9 section, adds:
- FS2000 add-ons: 687 FS2000-only binaries found in the payware set (FSRES/IMGUI/UTIL C++ API).
```

### 4.10 Sprint status

- **Regeneration:** re-read `sprint-status.yaml` immediately before writing, since dev agents update it, and regenerate from the new `epics.md`. Epic 1's statuses are kept, and old epics 3–10 become orphan backlog keys, which are dropped.
- **Action items:** the ISO script moves from epic 6 to 7, the DirectPlay checklist from epic 10 to 11, and the `-m32` recorder from epic 7 to 8.
- **New action item, epic 3, owner Steve:** "Optional: a second 446 source (a real FS98 install patched with `fs98pat1.exe` on Windows) to confirm the 446 pressing's module bytes".

## 5. Implementation handoff

- **Scope:** moderate. A new epic, backlog reorganisation, SPEC and spine updates; no work in progress changes.
- **Who does what:**
  - **Developer (this session):** apply 4.2–4.10 to the documents and regenerate the sprint status.
  - **Steve:** reviews, stages and commits.
- **Success criteria:**
  - `sprint-status.yaml` validates, with Epic 1's statuses intact.
  - Every cross-reference in `epics.md` resolves after the renumbering, checked by a script that lists every `Story N.M`/`Epic N` reference against the headings.
  - SPEC re-renders from `.memlog.md` with a self-validate PASS.
  - Nothing touches `src/` or the shared wine prefix.

## Approval and application

Approved by Steve on 2026-12-09. Scope: moderate. Applied the same day:
- **`epics.md`:** new Epic 3; epics 3–10 renumbered to 4–11; new Story 7.6 (scenery), with the Release 1 archives becoming 7.7. That makes 78 stories in 11 epics; a script confirmed every Story and Epic reference resolves.
- **SPEC:** CAP-13 and CAP-14, re-derived from `.memlog.md` (self-validate PASS).
- **Spine:** AD-28 added; AD-8, AD-21 and AD-27 updated.
- **Other planning docs:** `decisions.md` and `future-backlog.md`.
- **`sprint-status.yaml`:** regenerated from a fresh read, with Epic 1's statuses preserved. The 49 dropped keys were all backlog; the action items were renumbered and one added; validate passes.
- **Living docs with old numbers:** the DirectPlay checklist, `docs/tools.md`, `docs/building.md`, `epic-1-context.md`, `deferred-work.md` and `tools/pressing_catalogue.py`. Finished-story specs keep their original numbering as records.
