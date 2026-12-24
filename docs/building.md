# Building and running

How to get from a CD image to a runnable tree, build the modules, and test them
in the real game. Moved out of the README. Which tool does what is in
[tools.md](tools.md); how work is done is in [method.md](method.md).

## Setup

```sh
sudo apt install gcc-mingw-w64-i686-win32 p7zip-full   # 32-bit toolchain, 7z
7z x ~/Downloads/MSFlightSimulator98.iso -ocd     # the CD, for staging
./tools/extract.sh ~/Downloads/MSFlightSimulator98.iso   # orig/ reference binaries
cmake -S . -B build/win32-retail -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/win32-retail.cmake   # configure first: tools/ofs runs in it
tools/ofs sim1-reference   # once, before the first build: orig/Sim/SIM1.sim (the native step's resources and the harness runs read it)
tools/ofs stage                                   # game/ — a real install
ln -s "$PWD/game" ~/.wine/drive_c/FS98            # game/ as C:\FS98 (see below)
cmake --build build/win32-retail && tools/ofs ofs_install && tools/ofs smoke   # build, install, then boot the game
```

`cd/`, `orig/`, `game/` and `bin/` are gitignored — no game content goes in the
repository. The only derived artifact that is committed is
`docs/setup_map.tsv`, the CD-to-install file map read out of `Setup.exe`.

Module data images become C initialisers module by module (Story 1.4): the modules still to convert are the
ones in `tools/raw_dumps_allowed.txt`, and `tools/check_data_image.py <retail.dll> <ours.dll>` proves one equals retail's `.data` byte for byte.
Two layers guard those images. Every build checks our own output by hash, with no CD: after each of the twenty-five converted modules links, `tools/check_data_image.py --hash <MODULE> bin/<M>.DLL` compares our normalized `.data` image (with our relocation offsets) and our `.rdata` ranges (searched in our `.data` and `.rdata`, since MULTIP keeps its copy of retail's `.rdata` in `.data`) with the sha256s in `tools/data_images.txt`, and fails the build on a difference. The two test gauges are hashed by `tools/ofs test-gauges` (rows WARNING and SUCTION) instead of an `all` step. The 120 CD gauges (one row per `<NAME>`, with `ptrs=src/gauges/images/<NAME>/rebind.inc`) are hashed by one `--hash` run over all 120 `MODULE DLL` pairs at the end of the gauges step, which reruns when a file of `src/gauges/images/`, `src/gauges/*.c`, `*.h`, `gauges_manifest.json` or `tools/data_images.txt` changes. `tools/ofs data-images` re-proves every row against retail (needs `orig/`) and runs the script's self-test. After an intended change, edit the C, then run `tools/ofs data-images UPDATE=1`: the build warns instead of failing, and the hashes of rows that pass the retail check are rewritten. Do not leave `UPDATE=1` exported in a shell: it turns the build guard into warnings (and resets the DLL's mtime so the next build reruns the check). A row may carry `at=SYMBOL` (NUMERIC, UTIL, both `--kept`): our image is then found by that COFF symbol of our DLL (`_fs98_numeric_data`, `_fs98_util_data`) instead of by the `ImportTable` export, because each keeps a verbatim copy of retail's whole `.data` (retail's ImportTable and Linkage bytes included) in a buffer of its own, while the module's live ImportTable and Linkage are separate objects; the DLL must keep its COFF symbol table; with `at=` the image may lie in `.data` or `.rdata`. A row may carry `--mixed` instead of `--kept` (HG2D, G3D, MAIN): each retail relocated slot that is not ours must then be retail's raw value, or zero and listed in `ptrs=` (given the usual value check), or zero and listed in `cset=` (the zero slots the module sets in C: comma-separated offsets, and `A..B` for every 4th offset from A to B; each must be a slot retail relocates, not ours, not in `ptrs=`, and zero in ours; `cset=` is only valid with `--mixed`, and `--hash` hashes the parsed list). A deleted raw value or a deleted pointer entry therefore fails, and `UPDATE=1` cannot bless it. G3D's and MAIN's `ptrs=` files also list `G3D_CODE_TARGET` / `MAIN_CODE_TARGET(address)` lines, which must equal the distinct raw values of the image's kept slots with none repeated, and the self-test re-parses G3D's built-in bytecode from `src/g3d/g3d_image.inc` against retail's opcode table. MAIN's file also lists `MAIN_DATA_POINTER(at, target)` and 51 `MAIN_LINKAGE_RETAIL(at, value)` lines (retail's own Linkage words at +0xc0..+0x188, checked against retail, none counted as installed slots). A row may carry `tail=SYMBOL:VA:LEN[:SHA256]` (MAIN: `_main_text_tail:0x207f4093:0xbf6d`, retail's season table, code and `.rdata` kept as bytes for MAIN-6/MAIN-18's unbounded read): our symbol's bytes must equal retail's mapped image (`.text`, the zero gap, `.rdata`) from VA, no relocation of ours may overlap the window, and `--hash` hashes it; retail's own relocations over it are allowed, since it is retail's code kept raw. GLOBAL has `at=_Linkage` (retail exports only `Linkage`, at `.data`+0). A row may also carry `ptrs=PATH:SHA256` (ADVDRV, FACIL, FE, MULTIP, PANELS: the `.inc` list of pointers installed at attach; CONTROLS and SOUND install some in C, so they have none yet) and `switch=IDX:LEN:JT:T=A,...:SHA256` (MULTIP's `s_frame_actions`, rebuilt from retail's compressed switch). `--hash` hashes the parsed list entries (comments and whitespace don't count) and the switch window; `data-images` checks every slot and target against retail's relocated values, and that retail's relocations in the image are all ours, kept or listed. Editing a listed `.inc` reruns its module's `--hash` step (`ofs_step` globs `src/<m>/*.inc`). Owner-1 (`.rdata`-owned) MULTIP entries are rejected as unsupported, since retail has none. A step reruns when `check_data_image.py` changes (all twenty-five relink, harmlessly), but not when only the manifest changes; `data-images` re-checks everything.
`tools/check_raw_dumps.py` fails on any raw dump in git outside `tools/raw_dumps_allowed.txt`.

**Which CD.** FS98 shipped in more than one pressing, and the project is built
against one in particular. In the reference, `FLTSIM98.EXE` and every module
are dated 6 August 1997, except MAIN (11 August) and PANELS (7 August, and
the only one linked at `0x10000000`). One known-good image is a 581,996,544-byte
`MSFlightSimulator98.iso` with SHA-256
`be523a66bf368f8769f86aedcddad6f58fb0185908b6a398c456c0c5a4d07436`. Other
rips of the same CD may hash differently, so go by the dates.

A later pressing, whose ISO files are dated 10 November 1997, rebuilt
`FLTSIM98.EXE` (28 October 1997) and ten modules (17–20 October 1997, all
linked at `0x10000000`): ADVDRV, CONTROLS, FE, SOUND, WINMSG, MAIN, G3D,
HG2D, PANELS and MULTIP. Its other seventeen modules are byte-identical to
the reference's. The rebuilt ones are different programs (that pressing's
CONTROLS has 493 commands to the reference's 383, and the host's services
have moved), so the generators and harnesses do not fit them:
`tools/gen_main_bitmap.py`, for one, stops with `image base moved`. Check
after extracting:

```sh
objdump -p orig/Modules/CONTROLS.DLL | grep -E 'Time/Date|ImageBase'
# reference: Wed Aug  6 21:46:24 1997, ImageBase 20670000
```

**6.10.446, Patch Set 1.** The other version the project supports is the reference CD plus the
English `fs98pat1.exe` (SHA-256 `cd75e73ea8fd209566230b6fa757eef54d93b89e236fd103528347188a420613`).
The November pressing above is not used: its other files are not the reference's.

```sh
tools/extract_446.sh orig fs98pat1.exe OUT        # the modules, under their CD names
tools/extract_446.sh GAME fs98pat1.exe OUT        # a game tree from tools/stage_game.py: all 28 files
```

The patch replaces 11 binaries, 4 gauges, 10 adventures and 2 lessons, and adds
`fs98pat1.txt`. Every other file stays the reference's. `orig/` has no adventures or
lessons, so the first form replaces 16 files (with the readme) and names the 12 it skips.

| File | Base | 418's base | SHA-256 |
| --- | --- | --- | --- |
| `FLTSIM98.EXE` | `0x400000` | same | `69cc2d4abfb40a2dc36e24238af5456c57720dc28e5232e3f36527ff4f5b70c0` |
| `Modules/ADVDRV.DLL` | `0x20610000` | same | `5ecd7d38ae6d7d4cd884c7fe88c92dd1a33e75fbee035caf54a72dc882dac66a` |
| `Modules/CONTROLS.DLL` | `0x20670000` | same | `378a3aa73cd11ffbfaecfe8a4a52c044876539c79f5d29bb3e029f827bcf0edd` |
| `Modules/FE.DLL` | `0x206d0000` | `0x206c0000` | `79725809b5af96acb62d33c2fe53f8d887b812690527de365485b9940ce50eb9` |
| `Modules/G3D.DLL` | `0x206f0000` | `0x206e0000` | `dc4a5d6b458ea68cef92e699e2e9c5ee27aa8de50a6c012132191d67d2a735c1` |
| `Modules/HG2D.DLL` | `0x20740000` | `0x20730000` | `1953aed86efb88d7ec18e481f90231eb20aa969970f5ae7087541a164e12f220` |
| `Modules/MAIN.DLL` | `0x207f0000` | `0x207e0000` | `0751f15e4078254e0d5de8c33ebbd848b7780a4edc1f458d2cd2db8575900c8c` |
| `Modules/MULTIPLAYER.DLL` | `0x20860000` | `0x20850000` | `2da42c4e6f95802fdc3bd335b3d14cce86f1dcc404964e0f9beb0b9afbe59e53` |
| `Modules/PANELS.DLL` | `0x20890000` | `0x10000000` | `c1ce73caea2ee4ad2b1ead79c1c20e5aa50986e4e82e154cc979c689be0dfa93` |
| `Modules/SOUND.DLL` | `0x208e0000` | `0x208d0000` | `0bfb44832f23a11c00d536e848b849a2f4572f54d8ee7cef1c136321075c8e86` |
| `Modules/WINMSG.DLL` | `0x20920000` | `0x20910000` | `a33954465fec22d536872f0dfe06e59de81dd4052c7649cc9bfdd3b1b86163ff` |
| `Gauges/Bendix_King.ADF.Slaved.gau` | same | same | `0a211be3fe90d44ccd403b865a16656c32609c28e4c51551095043975b1f607f` |
| `Gauges/Bendix_King_Radio.AP.gau` | same | same | `7a037963c921fb6043af0587949abdbd178cae3e78500ef3364a7c0e08e2ad97` |
| `Gauges/Bendix_King_Radio.DME.gau` | same | same | `ebafdbe9e6252fdf31d6d2d71380a36ccbe220ccf7da364232ca02f4381a5122` |
| `Gauges/Cessna_182_RG.Controls.gau` | same | same | `fb80890375e0a5d2045d5686cb196a1612e92cc181a8a9bf8a4840c04c488f5b` |

`pressing_catalogue.py compare` against the reference install shows those 27 files and the
new readme. Of the resources in each patched binary, only the version resource differs.

**The installer under Wine 9.0.** `fs98pat1.exe` returns 0 and installs nothing: Wine's
`advpack` ignores the INF's `RunPreSetupCommands`. Unpack it with `7z` and run
`INST.EXE /INF:fs98pat1 /NT` in that folder instead. That gives the same files as
`extract_446.sh`, byte for byte (compared 2026-12-22, all 5,452 files).

What the patch changed is in `tools/delta_446.tsv`, one row for each change, and by module in
`docs/modules/`. No 446 build and no 446 harness exist yet (Stories 3.2 and 3.3).

**Resources from another pressing.** Since Story 1.4, the build scripts listed as
`resource:` in `tools/raw_dumps_allowed.txt` take resources (dialogs, strings, bitmaps,
by type and id) from whatever CD is in `orig/`, with no check of the image. The tables
our modules were decompiled with (`src/*/*_runtime_tables.inc` and `*_tables.inc`) are
committed from the reference. A pressing whose resources differ would therefore build
cleanly and could fail only at run time. Before such a pressing is supported, compare its
resources with `python3 -B tools/pressing_catalogue.py compare bin/pressings/reference.json
OTHER.json` and check every difference against those tables (Story 7.1). What is known
so far: the November pressing rebuilt MAIN, whose kneeboard bitmap `gen_main_bitmap.py`
reads, and `FLTSIM98.EXE`, whose resources `gen_host_resources.py` reads. The host build
no longer stops on a different EXE (the SHA-256 pin of the reference executable moved to `gen_host_rt_tables.py`, which `tools/ofs host-rt-tables-check` runs, and to the image headers); `tools/ofs data-images` compares the host's image with whichever `orig/FLTSIM98.EXE` is there.
The modules the other `resource:` scripts read (World, Alerts, Help, Views, Flights,
Options, Sim, MP_Dialog, SIMSUI) were not among the ten rebuilt, but no catalogue of
that pressing has been compared yet.

`cmake --build build/win32-retail` also builds all 120 gauges from generated C. `tools/ofs ofs_install` installs their
exact setup filenames and `tools/ofs ofs_revert` restores their retail versions. Use
`tools/ofs gauges`, `tools/ofs gauges-install` or `tools/ofs gauges-revert` for gauges alone.
See [modules/gauges.md](modules/gauges.md) for verification commands.

The `--image-base` of each module's step in `cmake/steps/all.cmake` is the reference's base for it.

`tools/ofs stage` exists because the CD layout is not the installed layout: setup
renames 263 files on the way in, and FS98 opens them by their installed names.
Skipping that is why the sim first dies with "Aircraft initialization failure".
It also installs the CD's regional scenery, as Setup's Custom install does; `tools/ofs
stage-scenery` adds just that to an existing `game/`, keeping its modules and
profile. See [architecture.md](architecture.md#the-cd-layout-is-not-the-installed-layout).

## Layout and naming

```
orig/       retail binaries, extracted from the CD (not committed)
game/       runnable FS98 tree for testing (not committed)
include/    the module ABI
src/        reimplemented modules, one directory each
tools/      analysis scripts
docs/       findings
bin/        build output
```

Identifiers in the code use the `fs98_` / `FS98_` prefix when they describe the
original game -- its ABI, its module ids, its data layouts -- and `openfs98`
only for this project's own identity. Same split OpenRCT2 draws between `rct2_`
and `openrct2`: most of what gets written here is a description of someone
else's 1997 build, and it should read that way.

## Testing against the real game

The game does not need installing — the CD's `fs98` tree runs as-is once
`mfc42.dll` and `MSVCRT.DLL` from the CD root sit next to `FLTSIM98.EXE`. That
tree and the regional scenery are staged in `game/` (gitignored, 288 MB) and symlinked into the wine
prefix as `C:\FS98`, so no bulk data lands in `~/.wine`. `tools/ofs ofs_install`,
`tools/ofs run` and `tools/ofs ofstest-run` default to that path (`FS98_DIR`), and the
game must run from drive C:. Two of `ofstest`'s checks are of UTIL's
drive-root quirk against a fixture at `C:\openfs98-enum`, and they fail when
the game runs from `Z:\` instead (`tools/ofs smoke` itself runs `game/` directly
and does not mind).

```sh
tools/ofs ofs_install     # install rebuilt modules, the English/ DLLs and SIMSUI included (tools/modules.txt)
tools/ofs run         # wine FLTSIM98.EXE
tools/ofs sehfix-install vd-on   # what a flyable sim with retail HG2D needs under wine -- docs/wine.md
tools/ofs ofs_revert      # restore retail modules, including the English/ DLLs
tools/ofs trace       # WINEDEBUG=+loaddll, to see which modules got loaded
```

Set `FS98_DIR` if the tree is elsewhere.

`MFC42` installs as two files: ours as `mfc42.dll`, and the CD's, which ours forwards to, as `MFC42CD.DLL`
([modules/mfc42.md](modules/mfc42.md)). `ofs_install` and `ofs_revert` check, before they
copy any module, `cd/mfc42.dll` (by sha256), our build (`tools/check_mfc42.py`, install only), and that the game's `mfc42.dll`, its `.orig` and
`MFC42CD.DLL` are the CD's or ours. If something is wrong they say what and stop with the folder untouched; a different `mfc42.dll` of your own is never replaced. `ofs_revert`
puts the CD's back and removes `MFC42CD.DLL`.

Two levels of test. `tools/ofs smoke` boots the real game; `tools/ofs difftest-run` drives
a module directly against the retail one, which is the only way to check
anything the game will not exercise on startup — SLEW's tick, for instance, runs
only in slew mode.

`tools/ofs smoke` asserts the game actually comes up: all 27 runtime modules and
the localized `English/` replacements (World, Alerts, Help, Sim, Views) load, followed by at least one
`.GAU`. The gauge check is the point — FS98 reports startup
failures in *modal dialogs*, so a game wedged behind "Aircraft initialization
failure" stays alive and looks identical to one that is flying. Gauges only load
once an aircraft has resolved, its visual model has been found and its panel
built, so a gauge load means startup went all the way through.

**Verified working**: under wine 9.0 the retail game reaches its main menu —
27/27 modules, 95 gauges — and so does the build with OpenFS98's `ACONTAIN`, `ADVDRV`, `ANALYSIS`, `ATC`, `BOOSTER`,
`CHAIN`, `DEMO`, `DYNAMIC`, `FACIL`, `FE`, `GLOBAL`, `LANDME`, `NUMERIC`,
`REALITY`, `SLEW`, `SOUND`, `UTIL`, `WEATHERM`, `WINDOW` and `WINMSG` modules substituted, with
identical counts.

The harnesses' own details are in [method.md](method.md) and the per-module
documents; `tools/ofs main-dialogs`, `tools/ofs flights-play`, `tools/hg2d_frames.sh` and
the like are listed in [tools.md](tools.md), with their baselines.

## Building

CMake, one toolchain file per target (only `win32-retail`, mingw i686, so far). Everything is written into
`bin/` of the source tree (the generators and windres write there); the build directory holds only CMake's
state.

```sh
cmake -S . -B build/win32-retail -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/win32-retail.cmake
cmake --build build/win32-retail                     # the 27 modules, 8 English DLLs, SIMSUI, MFC42, gauges, MDLs, SIM1, OPENFS98.EXE
cmake --build build/win32-retail --target difftests  # the 122 difftest and driver executables
tools/ofs ofs_install                                # install into FS98_DIR (`install` is reserved by CMake)
tools/ofs ofs_revert                                 # restore the retail files
```

Every other target (the old Makefile's and `tools/*.mk`'s, same names; `clean` and `help` (Help.DLL's, from `tools/help.mk`) are `ofs_clean` and
`ofs_help`) is in `cmake/targets.cmake`. `tools/ofs TARGET VAR=value ...` runs one with make-style parameters,
which reach its commands through the environment with the old defaults; it is
`VAR=value cmake --build "$OFS_BUILD" --target TARGET`, and `OFS_BUILD` defaults to `build/win32-retail`:

```sh
tools/ofs maindiff-run SUITE=nav N=20000
tools/ofs gauges-install FS98_DIR=$HOME/.wine/drive_c/FS98
```

A target runs its own helper builds every time (the old `make -B` recipe), not only when out of date.
`tools/modules.sh` answers what `tools/modules.sh modules-of`, `installed-path-of M=X` and the rest did, from
`tools/modules.txt`, the module list `cmake/install.cmake` also reads.

One compile flag set, `OFS_MODULE_FLAGS` (`-fwrapv -fno-strict-aliasing -fno-delete-null-pointer-checks -mfpmath=387
-ffp-contract=off -fexcess-precision=standard`: the semantics retail's MSVC code relies on), is spelled only in
`cmake/toolchains/win32-retail.cmake`. CMake publishes it as the `OpenFS98::module` interface target and substitutes
it for `@MODULE_FLAGS@` in every build command; Python scripts take it from `tools/module_flags.py`, which parses the
toolchain file. A new gcc invocation takes it the same way and never spells those flags itself; touching the
toolchain file rebuilds every step. Optimisation, `-std`, freestanding and link flags stay in each rule, and the
four codegen overrides are listed with their reasons in the toolchain file.

`cmake/steps/*.cmake` hold the build steps, one per output, in the old Makefile's order; the per-module
`--image-base` there is the reference's base for each module. `python3 tools/cmake_compare.py <tree-a> <tree-b>`
compares two builds' `bin/` (the PE timestamp/checksum and the tree's own path are the only allowed
differences). The Makefile and `tools/*.mk` were retired on 2026-11-18 (Story 1.2); `cmake/targets.cmake` was
converted from their `make -n -B` recipes and checked against them (409 targets, defaults and parameters set; the checker went with the Makefile), and every
Baselines line of [tools.md](tools.md) was run through it (`tools/cmake_verify.py`).
