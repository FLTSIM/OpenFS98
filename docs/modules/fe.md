# FE (id 18) — the scenery file engine

**Status: done and verified.** Parts 1 (grid conversions), 2 (the hand-written
assembly engine), 3 (the compiled-C file services) and 4 (`+0x78`, the
Scenery Library) are reimplemented and verified externally. The whole-module
run covers parts 2 and 3 with 20,000 scenarios and zero differences, `tools/ofs
facildiff-fe-run` checks them behind OpenFS98 FACIL over the real CD index,
and `tools/ofs fesldiff-run` drives the Scenery Library through 20,000 scenarios
of a stand-in for `English\World.DLL`'s dialogs, again with zero
differences.

FE is the sim's scenery database. G3D gets the scene it draws from it, MAIN its
navaid and ground lookups, DYNAMIC its traffic programs, HG2D its textures and
FACIL its BGL sections. It also owns the Scenery Library and the performance
boosters (CD scenery cached to disk). The survey is in
[../preflight.md](../preflight.md) (round 4).

## Shape

`.text+0x20`..`+0x5792` is hand-written assembly, with ATC's stack-alignment
macro; `.text+0x57a0`..`+0xbf54` is MSVC C; the four `jmp`s after it are the
critical-section thunks. `.data` is 0x3400 bytes on disk, 0x62e0 in memory,
with dwords at odd addresses (`+0x119`, `+0x2e7`, `+0xa5d`), so the C image is
packed and addressed by retail's offsets. Every asm slot takes a critical
section at `.data+0x1734`, because BOOSTER calls `+0x70`/`+0x74` from its own
thread. Many slots take 16-bit arguments, pushed `sub esp,2; push cx`; a
`uint16_t` parameter reads exactly that half, so they are plain stdcall.

### Portability boundary

The scenery algorithms are C, including all of part 3, but the current DLL is
still an i386 retail-compatibility build. Its remaining assembly is confined
to one x87 bearing calculation (its three divides go through
`include/fs98/divide.h` since Story 1.10b1, returning the host's repaired value
where retail traps), the four retail-ABI entry adapters below, and the
assembler aliases that place `ImportTable` and `Linkage` exactly. The larger
portability constraint is the retail image itself: pointers are stored as
32-bit values at fixed, sometimes unaligned `.data` offsets, and the boundary
uses Win32 `stdcall`, critical sections and DLL startup.

### Native entries (Story 1.9h1)

Four cells have inputs or outputs outside their stack arguments and return
value. Under `FS98_RETAIL_ABI` each binds an assembly adapter, the only code in
FE that reads hardware registers or `%esp`. With it off, each binds a plain C
entry with retail's arity, and the C body takes the input as an explicit value:

| Cell | Retail-ABI adapter | Input it reads, output it forwards | ABI-off C entry (arity) | Native value |
| --- | --- | --- | --- | --- |
| `+0x18` scene | `fe_scene_entry` | ebx/esi/edi kept; after state 4 returns ebx = old esi, esi = old edi, edi = columns / 2 (FE-18-PUSH) | `scene_entry` (4) | status only; the body's rotation record is discarded |
| `+0x40` dynamic | `fe_dynamic_entry` | the caller's edi as the too-big block's destination; on status -1 returns edi = old esi, esi = old ebx, ebx = old ebp (FE-40-CONVENTION) | `dynamic_entry` (4) | the destination is `buf`; no rotation |
| `+0x84` read | `fe_facil_read_entry` | the word at entry `esp - 0x120` (FE-84-LEFTOVER) | `facil_read_entry` (5) | 1 |
| `+0x88` close | `fe_facil_close_entry` | the word at entry `esp - 0x11c` (FE-88-LEFTOVER) | `facil_close_entry` (5) | 1 |

`fe_scene` takes a pointer to a two-word rotation record (state 4 ran, the edi
it leaves). `fe_dynamic` takes the oversize destination; only its too-big path
returns -1, so the adapter rotates on that status and needs no flag. It
leaves the outgoing flags as the old flag test did: CF and SF clear on every
return (as retail's epilogue leaves them), ZF clear after the rotation and set
otherwise (retail leaves ZF clear there too; no caller reads it, and fediff
compares CF and SF on every return and ZF on the rotating one).
`fe_facil_read` and `fe_facil_close` take the leftover word. The register
and leftover globals are gone: the retail adapters keep such values on their stack.

**Where native differs from retail, by decision:**
- **`+0x40` on the too-big path:** reads the caller's byte count into `buf`
  instead of the caller's edi. It does everything else retail does: FE
  `+0xa3b`, `S_GOT`, the GLOBAL `+0x3e0` skip test, the close, -1, and the
  size. DYNAMIC's native probe passes GLOBAL as `buf`, which is where retail's
  edi points, so the byte lands in the same place (see dynamic.md).
- **`+0x84` and `+0x88`'s leftover word is 1.** Story 1.9h1's Phase A traced
  the retail word (`~/openfs98-verify/p19h1/phaseA-report.md`):
  - It is stack residue that no native build can reproduce. On FACIL's runway
    path, 12 of 14 traced rows held residue of the HOST free call FACIL makes
    first, and 2 held FE's own return address `0x206cc9b1`.
  - The lookup helper's file cursor never survives there.
  - On the Airport dialog's runway list, every one of 3,791 `+0x84` calls was
    type 1, so the word was never returned.
- **What still matches and what does not:** FACIL only tests the result for
  nonzero (FACIL-8), so it behaves as retail on every traced row. The raw eax,
  and `+0x88`'s size on a header mismatch (1 here, the word in retail), differ.

The Win32 ABI-off boundary build is proven by the story's probe
(`~/openfs98-verify/p19h1/abi/`):
- Exports are retail's.
- The four cells resolve to the C entries, with no adapter, register global or
  stack read.
- Typed calls keep the stack pointer and caller sentinels.
- The transcript equals retail's apart from the three leftover results above.

A portable FE is therefore possible, but should be split rather than making
the retail image pretend to be native: keep this i386 façade as the
differential oracle/compatibility DLL, expose normal C entry points for a
native core, replace image pointers with typed state or offset handles, and
put files, locking and module linkage behind platform services. The deliberate
ABI bugs belong only in the façade. The divide/x87 islands can then gain
tested C fallbacks in the same style as `tools/ofs utildiff-portable`.

The Linkage, hand-counted (`+0x10` holds the flag `0xd0000000`, not a
service), runs `+0x18`..`+0x88`:

| slot | what | part |
| --- | --- | --- |
| `+0x18` | the scene stream for G3D | 2 |
| `+0x1c` | load a texture (HG2D) | **3, verified** |
| `+0x20` | the next record of the last `+0x20` search | 2 |
| `+0x24` | strongest VOR by frequency (MAIN) | 2 |
| `+0x28` | strongest ILS by frequency and channel (MAIN) | 2 |
| `+0x2c` | strongest localiser/marker by frequency (MAIN) | 2 |
| `+0x30` | ground height at a position (MAIN, FACIL) | 2 |
| `+0x34`/`+0x38` | iterate/read a listing (FACIL) | 2 |
| `+0x3c` | an object by its 16-byte id (G3D) | 2 |
| `+0x40` | the dynamic-scenery block (DYNAMIC) | 2 |
| `+0x44` | reset the scene (0) or a lookup | 2 |
| `+0x48` | the level G3D wants the scene at | 2 |
| `+0x4c`/`+0x50` | start a listing / at a point (FACIL) | 2 |
| `+0x54` | the search box round a position | 2 |
| `+0x58`/`+0x5c` | box overlap / point in box | 2 |
| `+0x60`..`+0x6c` | the grid conversions | **1, verified** |
| `+0x70`/`+0x74` | register / unregister a BGL (BOOSTER) | 2 |
| `+0x78` | the Scenery Library (World.DLL dialog callbacks) | **4, verified** |
| `+0x7c`..`+0x88` | list/open/read/close BGL sections (FACIL) | **3, verified** |

## Part 1 — the grid conversions, `+0x60`..`+0x6c` (verified)

Four pure functions over the band table at `.data+0xf20` (256 rising edges):
a latitude or longitude to the band it falls in at a level (`+0x60`, `+0x68`),
and a band back to its south or west edge (`+0x64`, `+0x6c`). Tested by vectors
in `tools/difftest/fegriddiff.c`: retail and ours loaded side by side and
called directly, over every table edge at every level 0..24 and random values.

`tools/ofs fegriddiff-run` → **7,742,499 comparisons, 0 mismatches.**

Only latitudes inside the table and bands whose index lands in it are vectored:
past those retail's search reads on through `.data` and beyond, where two
loaded DLLs differ. The harness takes a fault in either side as a difference
(it would otherwise hang on wine's debugger).

**Deliberate breaks:** 20 built, **18 caught, 2 equivalent.** The two the
harness does not catch change nothing a real caller sees:

- *`lat_band` searches with `<=` not `<`* — only matters for a latitude exactly
  on a table edge scaled by 2^7; the vectors hit edges ±2 and halfway, and
  retail's own `jns` is `< 0`, so an exact hit is handled identically either
  way within the reachable domain. (Listed MISSED but is behaviour-preserving;
  kept as `<` to match the instruction.)
- *`lat_band` refine `<=`* — same boundary, in the bisection step.

Break list: `febreaks_grid.py` in the scratchpad (see the run runner
`febreaks.py`). Equivalents' exact conditions are above.

## Part 2 — the assembly engine (verified)

All of `.text+0x20`..`+0x5792` is in `src/fe/fe.c`. The structure:

- **State and registers.** Retail keeps values across its internal routines in
  esi/edi/ebx (and eax/ecx/edx for returns); the file keeps six `static`
  register variables and a routine reads and writes them as retail does. Memory
  goes through volatile `M8`/`M16`/`M32` on 32-bit addresses, one access an
  instruction, because scenery files are unchecked data — a bad one faults
  where retail's does. Divides and the shifts are the processor's.
- **The world file and areas** (`read_areas`, `rebuild_areas`, `begin`): the
  binary `Scenery\world.vis` gives the accepted BGL versions (into GLOBAL
  `+0x424`) and the area list; each area's BGLs are registered, then FACIL
  rebuilds its index. GLOBAL `+0x444` bit 0x10 forces a booster reload, bits
  0x21 an area rebuild.
- **Registering** (`fe_register` `+0x70`, `fe_unregister` `+0x74`): a BGL's
  0xa8-byte header is read, its version checked, and a 0x1ae-byte record
  appended to the area; a type-3 extra section is copied into the record and
  type-4 ones listed.
- **The boosters** (`read_boosters`, `build_boosters`, `fe_frame` on CHAIN list
  3): CD scenery cached to disk; the per-frame callback hands each booster the
  aircraft has reached to BOOSTER once its cache exists, and takes back the
  ones it has left.
- **The scene stream** (`fe_scene` `+0x18`, with `fe_level` `+0x48`): the big
  one. A grid of cells is laid over the search box; each file's scene section
  is walked, records in reach copied out to G3D or, for texture references,
  offered to the grid; then each undrawn cell is emitted as a 0x44-byte block,
  its scale and bounds computed (`emit_block`, with one x87 step at
  `.text+0x3f39`). A state machine across calls.
- **The lookups** (`fe_vor` `+0x24`, `fe_ils` `+0x28`, `fe_beacon` `+0x2c`,
  `fe_ground` `+0x30`, `fe_next` `+0x20`): share one file iteration; each opens
  with `begin` and a box 312,368 m round the position. The ILS/beacon ones use
  the piecewise coverage gates (`gate`, `slope_gate`) and the bearing x87
  (`bearing`).
- **The listing** (`fe_list_begin` `+0x4c`, `fe_list_at` `+0x50`,
  `fe_list_next` `+0x34`, `fe_list_read` `+0x38`), the object lookup
  (`fe_object` `+0x3c`) and the dynamic-block lookup (`fe_dynamic` `+0x40`).

### Reproduced retail bugs

- **A type-4 extra section in a registered BGL crashes retail**, and so ours.
  In `fe_register`, the type-4 list at `+0x9fb` is allocated only while its
  pointer is negative (`int32 < 0`), and each entry is written at `13 * count`
  with the list base never added — so the first type-4 section writes through a
  wild pointer. The transliteration keeps both: the sign test and the missing
  base. The CD's BGLs evidently carry no type-4 section, or the game would
  crash on load; a mutated one in the harness would fault on both sides, which
  is an outcome, not a divergence.
- **`+0x18` rotates the preserved registers after scene state 4.** Retail
  pushes edi after reading the south grid edge at `.text+0x2ef5` and never
  pops it. Its epilogue therefore returns ebx = old esi, esi = old edi and edi
  = the grid's column count / 2. The first long scene run exposed this because
  the harness's optimized caller trusted ebx; a guarded assembly call boundary
  then measured the rotation directly. `fe_scene_entry` reproduces it.
- **`+0x40` does break the calling convention on the block-too-big path.**
  This is now confirmed, not inferred. Retail calls the read helper
  (`.text+0x4a81`) without pushing its buffer, so it reads the caller's
  requested byte count (the size argument, not the block's length) through
  the caller's edi, returns `-1` with the block's size, and leaves edi = old
  esi, esi = old ebx and ebx = old ebp. The harness sets edi to a safe output
  buffer, asks with one byte as DYNAMIC does, and compares the bytes, size and
  registers. All 2,222 oversized probes of the 20,000-scenario run of that
  time matched (historical; the current run makes 1,818, below).
  A deliberate wrong esi rotation was caught at the first such probe.

### Registers the services leave (Story 1.9j2)

Under `FS98_RETAIL_ABI` these also leave retail's ecx, edx and, where definite,
carry. With it off the C functions are bound directly.

| Cell | ecx, edx |
| --- | --- |
| `+0x18` | by exit, in the table below |
| `+0x28`, `+0x2c` | 0 and 0 with areas loaded; with none, ecx 0 and edx the third argument (`+0x28`) or the second (`+0x2c`) |
| `+0x54` | ecx kept, edx the position; carry is the borrow of longitude minus the half-width |
| `+0x60` | ecx the latitude's magnitude shifted left 7; edx kept; carry clear |
| `+0x68`, `+0x6c` | cx = 16 - level, ecx's high half and edx kept; carry is the last bit shifted out (`+0x68`), clear (`+0x6c`). `+0x6c` returns the band in eax's high half |
| `+0x40` | the caller's, then what its own close (host `+0x140`) left, then ecx from the area test and edx 0 once a record's area is computed. With no areas, kind 0 leaves what the rebuild's FACIL `+0x2c` did (`206c1ba7`), successful or not; with areas that hold no file, ecx still does. The boosters' reload never shows: the area walk or the rebuild comes after it |
| `+0x30` | ecx the caller's, or what the last file close or a reload before the walk left; edx 0, the area walk's `mul` (`206c32c9`), or with no areas as ecx; carry clear |
| `+0x44` | the caller's, or what freeing the grid (host `+0x214`) or closing the open file left; carry clear |
| `+0x50` | the caller's, or what closing the open file (host `+0x140`), the boosters' reload (the same service, closing the world file at `206c1873`) or the areas' rebuild (FACIL `+0x2c` at `206c1ba7`, successful or not) left; carry clear |
| `+0x5c` | ecx kept when the latitude is outside, else the longitude minus the box's west; edx kept; carry set when outside |

`+0x18`'s exits, on the CD. After each, only `pushal`/`popal` round
`LeaveCriticalSection` follows, so ecx and edx are what that point holds.

| Exit (returns) | Reached | ecx | edx |
| --- | --- | --- | --- |
| `206c3bf0` (0) | state 0x63 or any other unknown one | kept | kept |
| `206c3bf0` (0) | `3c39`: no more files and GLOBAL `+0x3e0` bit 3 | defined: what the last file's box test loaded (`2cf1`), else what ran before: with no areas, FACIL `+0x2c`'s at the end of the rebuild | defined: 0, the high half of the area walk's `mul` (`32c9`); at the area count or with no areas, what ran before |
| `206c3bf0` (0) | `3fce`: the grid freed | left by the host's free (`11ec`) | the same |
| `206c3f62` (-1) | `3f60`, entered in state 5 with bit 0 set and under 0x44 bytes | kept | kept |
| `206c3f62` (-1) | `3f60`, after other work in the call | what the last box test or close left; state 4 does not load it | defined: 0, state 4's last `mul` (`2e37`) |
| `206c3f62` (-1) | `3fb7`: a block taken, then under 0x44 bytes | defined: 0, the row count run down (`26ce`) | defined: 0, the last row's `mul` (`2e37`) |
| `206c3e08` (-1) | the record is too big, type 13 | defined: cx the header's size (`2c87`), the high half the longitude distance's (`307b`) | defined: the distance's square's high dword shifted left 16, with the last `div`'s remainder in dx (`30be..30da`). UTIL `+0x18` keeps both |
| `206c3e08` (-1) | the same, any other type | defined: cx as above, the high half from the exclusion list (`53ca`) | defined: the record's longitude (`5311`), or 0 once an earlier area's files were looked at (`5357`) |
| `206c3e94` (1) | `3e10`: a record copied | defined: its length | left by the host's read (`3e84`) |
| `206c3e94` (1) | `3d11`: 15 records without one | defined: 0 | the last record's: the host's read (`209f`), or as in the two rows above |
| `206c3fc1` (1) | a grid block written | defined: 0x44 | defined: the sign of the block's altitude word in dx, 0 above (`2bc7`, `2bfa`) |
| `206c4094` (1) | `408f`: a row offered to the grid | defined: the entry's level step (`23e5`), or -1 after a row of several (`2475`) | defined: the last cell's `mul`, 0, with dl the offsets' difference when that cell was compared by offset (`25c7`) |
| `206c4094` (1) | `40a2`: 15 rows without one | defined: the grid's east column (`2352`, `227b`), or 7 after a row index | 0 (`21c5`), or left by the host's read |

Every one is reproduced: the C body carries ecx and edx along with retail's
code and takes a leftover from the call itself (`call0`, `call1`, `read_file`).
With the retail ABI on, `ecx` and `edx` in `fe.c` name the two words `left` points to: a pair for each call, on its entry
adapter's stack or, in a slot whose pair is not captured, its own. Every step gets the pointer (`STEPPED`, `STEP`), so a call from
another thread, or one made from inside (the areas' rebuild calls `+0x70` for each file), has another pair. With the ABI off they
are the two file variables they were. No path on the CD needs a pair shared between calls.
The adapter hands over what the body ends with, so the caller's come back only
from the two exits that keep them. `fediff` names the exit of each call from its result and the
state round it, compares eax, ecx, edx and carry on all thirteen, and fails if one is not reached.

On one path of `+0x40` `fediff` leaves out ecx and edx alone and counts them: a kind other than 0 with no file open, which the
real host does not survive and `fe.c` does not model. It also runs a scene whose every read
calls `+0x5c` and `+0x58`. `+0x40`'s rotation takes ebx, esi and ebp from the registers
themselves, which the C body has kept, so nothing is shared between threads. `tools/ofs fe-chain-breaks` breaks each value.

In the game (`regcalls.txt`, four flights, 900 passes) every call of these cells leaves by retail's exit, and each register keeps
to what the CD defines of it: the same number, the caller's own, the caller's high half, or what the last import that call made left
(host `+0x140` or `+0x214`, FACIL `+0x2c`). For `+0x18` and `+0x40` the exits are not told apart further: ecx and edx there are the
caller's if retail kept them, else the same number. ecx of `+0x18` differs once a flight, in `KAUAI` (`002804e8`, ours `00280570`), `NEWYORK`
(`002804c8`, ours `00280428`) and `PARIS` (`00247c58`, ours `00247da0`): it is what the host's free (`+0x214`) left for the grid. In a `KAUAI` run it
was `040c0008` less the grid's address on both sides, and the grids' addresses differ. ecx of `+0x30`, and of `+0x40` in `NEWYORK`, is the
heap address the last file close left. In `LEARLON` they are equal. ebx and esi of `+0x18` are the caller's own, or state 4's rotation of them.

### Dead code omitted

`.text+0x60a6` (take every booster back, reached from nothing and pointed to by
nothing). Said here per the working rule.

### The `.data` image

The image from the end of the Linkage (`+0xd4`) to `+0x62e0` is typed C in
`fe.c` (Story 1.4; the two band tables are in `fe_bands.inc`), with every relocated dword zero and listed in `fe_relocs.inc`: the
Linkage's own pointers (fe.c supplies them as its functions), a few pointers
within `.data`, and the C half's dialog/handler tables, which point into
`.text`. `fe.c`'s `fe_relocate` reapplies the within-`.data` ones at
`DLL_PROCESS_ATTACH`, and the `.text` ones -- the Scenery Library's dialog
callbacks and exchange-table handlers -- through `fe_lib_text_target`.

### Whole-module harness and fixtures

`tools/difftest/fediff.c` loads retail FE and ours side by side, binds both to
retail UTIL, and supplies logging models of the host, CHAIN, BOOSTER, FACIL,
G3D and NUMERIC. Host file and find operations pass through to the real fixture
tree; allocations come from a deterministic arena. Each side starts from its
pristine image and identical GLOBAL, then runs one of eleven operation classes:
scene, next-record search, navaids, ground, listing, dynamic blocks, objects,
box tests, register/unregister, textures, or FACIL sections. Mode 2 loads all
three areas in `world.vis`.

After each scenario the harness compares the complete import/output
transcript, GLOBAL, the used arena, and FE's image from Linkage - 0x48 through
the end of `.data`. Relocated image pointers compare by offset. Live critical
section bytes and the dialog blocks' handler pointers are ignored
explicitly. Calls at `+0x18` and `+0x40` cross a guarded assembly
boundary which records ESP, EBP and ebx/esi/edi and repairs the harness's own
stack before the next call.

The engine needs `Scenery\world.vis`, the area and navaid/facility BGLs, the
per-airport subtrees, and `Texture\`. `tools/extract.sh` now extracts the full
CD `fs98/Scenery` and `fs98/Texture` trees into `orig/`. `tools/ofs fediff-run`
prefers that reproducible fixture and falls back to an existing staged
`game/` tree. The dynamic scenario is pinned over Chicago with a 750 km box so
every run reaches `CHICAGO5.BGL` and its one-byte oversized-block probe. Part
3 adds temporary, self-checking fixtures: a six-byte compressed texture and a
synthetic BGL with exact, fallback, repeated, absent and legacy section cases.
The raw, palette and haze paths use the installed `Texture` tree.

Since Story 1.9h1 the run ends with directed vectors for the four
register/stack cells. Each is compared like a scenario and also asserted on
each side, with every callee-saved register seeded (ebp included) and the
registers, flags and stack delta taken before the boundary restores esp and
ebp from absolute storage (the five-argument wrapper too).
- **`+0x18`:** a call that runs state 4, known from its writes of the grid's
  four edge cells to GLOBAL `+0x414..+0x420` (seeded with sentinels) rather
  than from the rotation, must rotate with edi = the
  grid's columns (`.data+0xa55`) / 2 exactly and leave the area output
  unwritten; every other rotating call keeps the stack and ebp, and every
  other call all registers.
- **`+0x40`, per GLOBAL `+0x3e0` bit-0 value:** a reference pass first reads
  every block in full. Then, each on a stream started over, block 0 is probed
  at sizes 0, 1 and 3 into a canaried destination distinct from `buf`: -1,
  the same size each time, exactly the block's first 0/1/3 bytes in the
  destination, `buf` untouched, the rotation, and CF/ZF/SF clear. Block 0 is
  then read in full as DYNAMIC does (kind 0, its size) and the stream read on:
  each fit's whole buffer must equal the reference pass's, with every
  register and CF/SF kept. Over the open Pacific the stream is exhausted at
  once (0, nothing written).
- **`+0x84`/`+0x88`:** `+0x84` type 1 and not type 1, `+0x88` match and header
  mismatch, with ebx/esi/edi/ebp and the stack checked. The stack words either
  side of the two leftover slots carry distinct values, so a read four bytes
  off shows.
- **Pass rule:** every row (17) hit on both sides, no failure, and no call
  whose transcript differs between the sides; the table counts failures per
  side and differing calls per row, so a break is attributed to its slot and
  branch.

`tools/ofs fediff-run` → **20,000 scenarios, 0 differences**: 1,819 scene and
next-record scenarios, 1,818 of each of the other nine operations, 479,919
files opened, 666,706 records returned, 1,818 confirmed `+0x40` oversized
probes, 9,090 successful texture loads, and 3,636 successful FACIL section
reads (Story 1.9h1's run, 2026-12-01; the 7,272 texture loads of earlier
notes are historical). A deliberate wrong register rotation was
caught at the first dynamic probe. The part-3 fixture also asserts its expected
decompressed bytes, selected ids, sizes and null results independently of the
differential comparison.

The shipped `world.vis` has no booster entries: its booster offset points at
the end marker. The harness therefore verifies CHAIN callback registration and
the empty per-frame path, but not construction or transfer of a nonempty
booster cache. That path needs a synthetic world/booster fixture before a
future change to it can claim direct differential coverage.

Early harness passes exposed six transcription errors: the texture
string and type-4 count are at `.data+0x5cc0` and `+0x5ca0` (not `+0x3cc0` and
`+0x3ca0`); `rebuild_areas` keeps FACIL's eax result; `fe_list_at` returns its
index in eax; and `close_file`/`free_grid` retain the host return in eax. The
long scene run then found the separate `+0x18` preserved-register bug above.

## Part 3 — the compiled-C file services (verified)

`+0x1c` removes spaces from HG2D's texture name and tries
`<dir>\TEXTURE\<name>`, `TEXTURE\<name>`, then `<dir>\<name>`. Kind 10 has a
final `TEXTURE\FS5.HAZ` fallback. Kind 9 seeks to `0x240` and reads the
`0xc0`-byte palette tail; kind 10 reads `0x1000` bytes and sets GLOBAL
`+0xcd2` to 1 for a file found by name, 0 for the fallback (HG2D's haze and G3D's
ground texture program read it); ordinary files below 64 KiB go through the 9-bit-code decompressor,
while files at least 64 KiB read exactly 64 KiB raw. The harness reaches every
route, including a generated compressed stream whose output must be
`ABCZZZ`.

The four FACIL services operate on registered BGL records whose directory
offset at `+0x190` is nonzero:

- `+0x7c` copies their 16-byte ids at record `+0x174` into one flat allocation.
- `+0x80` reads `0x30001` blocks, selects GLOBAL `+0x1288` by exact 16-bit id,
  and falls back to id `0x0409`; all unselected blocks are freed.
- `+0x84` follows `{kind, byte-count}` records and concatenates every matching
  section. With a type-1 container but no match it allocates then frees a
  zero-byte block and reports null/size 0. With a non-type-1 container it
  leaves the data null but exposes the internal file-record pointer through
  the size output, a retail quirk the synthetic fixture preserves.
- `+0x88` copies a 16-byte type-1 header plus its fixed payload when the third
  dword matches the requested kind. **Its return is stack garbage**, found by
  FACIL's dialog harness (this document first called it the `memmove`
  status). On a found record it returns the local at `[entry esp - 0x11c]`,
  which it never writes except to zero it when the `memmove` fails -- which
  cannot happen, since host `+0x21c` always returns 0. On a header that does
  not match, it also stores that word as the output size. FACIL's runway
  lists test the word; in the game it is nonzero, so they are built. It is
  stack residue: Story 1.9h1's trace found the HOST free call FACIL makes
  before it (12 of 14 rows) or FE `+0x84`'s own close-call return address
  (2 rows) there. The lookup helper's cursor, once thought to be the
  producer, never survives.
- `+0x84` has the same kind of leftover: for a record that is not type 1 it
  returns its never-written local at `[entry esp - 0x120]` (type-1 records
  return 1).

  Both are reproduced exactly under the retail ABI. The retail-ABI entry
  adapters read the word at that offset from the entry `esp` -- before any C
  frame exists -- and pass it to the bodies, which return it on those paths.
  Native entries pass 1 (above). `fediff` calls both through an
  invoker that paints the two slots with different words (0, 1, -1 or random,
  a quarter each) before the call, and the fixture self-checks expect the
  painted word: retail passes them, and reading the wrong slot, storing 0 as
  the mismatch size, or returning 1 for a non-type-1 record each fail. The
  first `fediff` passed only because its own stack happened to leave 0 there,
  which matched the old reimplementation's constant.

These use host `memcmp` `+0x228` and the growable-array services
`+0x2f8`/`+0x300`/`+0x2fc`.

## Part 4 — the Scenery Library, `+0x78` (verified)

`src/fe/fe_library.c` transliterates `.text+0x57a0`..`+0xb470`. Like FACIL's
dialogs it is not window code: FE imports only KERNEL32, fills parameter
blocks in `.data` and runs dialogs that `English\World.DLL` registers,
through host `+0x10c`; World calls back through function pointers in the
blocks (word 0 is the answer, 1 for OK).

| dialog | block | callbacks |
| --- | --- | --- |
| `0x1306` the world files | `.data+0x2e28` | `+4` nothing, `+8` edit areas, `+0xc` edit caches |
| `0x13080001` the area list | `+0x2ec8` | `+4` nothing, `+8` add, `+0xc` edit, `+0x10` delete, `+0x14` browse, `+0x18` priority |
| `0x13080002` areas from a drive | `+0x2f70` | `+4` check, `+8` add, `+0xc` add all, `+0x10` search, `+0x14` next, `+0x18` next folder |
| `0x13080003` / `4` add / edit an area | `+0x3170` / `+0x3138` | `+4` check |
| `0x13080005` area priority | `+0x2e78` | `+4` check, `+8` up, `+0xc` down, `+0x10` sort, `+0x14` move |
| `0x13080006` the cache list | `+0x3000` | `+4` nothing, `+8` add, `+0xc` edit, `+0x10` delete, `+0x14` flush |
| `0x13080007` / `8` edit / add a cache | `+0x30e8` / `+0x3118` | `+4` check |

Rows go to World through UTIL's exchange engine (`+0x8c`/`+0x90`) and two
tables in `.data`: `+0x2ef8` maps an area record (layer byte, flag byte,
path, title) to a 0x40-byte row (`+4` path, `+0x18` title, `+0x2c` layer,
`+0x34` active, `+0x3c` protected); `+0x3048` maps a cache record to a
0x80-byte row (`+4` source, `+0x18` cache directory, `+0x2c` name, `+0x40`
description, `+0x5c` layer, `+0x74` the BSTINFO layer). The world file is
read whole into `.data` and written back through a temporary file
(`+0x174`, `+0x148` with extension 14, `.VIS`), which then replaces the
original with its attributes kept (`+0x134`/`+0x138`, the host's own bit
vocabulary). Booster paths are checked through their `BSTINFO` file
(string `0x9013`): its title and description offsets at `0x10`/`0x12`, its
layer at `0x16`.

Retail behaviour reproduced, confirmed by the harness except where noted:

- An area path with an empty directory makes `.text+0xb2f0` (and the writer's
  `.text+0xb170`) compare from the byte below its directory buffer: the top
  byte of the esi it saved, which in the area checks is the block's address
  and in the writer the world file's handle. The suffix is `\`, so it would
  match -- and the zero be stored into that saved register -- whenever its
  top byte is `0x5c` (any block address starting `0x5c`). Ours passes the
  caller's esi down for the byte compared, but zeroes only a local padding
  buffer, not the saved register; the harness exercises the comparison only.
- The priority dialog's move does not check the selection: from one past the
  list it swaps a row in from beyond the working copy and writes over the
  heap after it.
- Next after a cancelled drive search walks the listing the search freed:
  host `+0x188` is handed a path at `0x108`, and the game faults.
- Deleting a cache row leaks its four strings; storing the area list takes
  the fields the exchange table does not cover from whatever `.data+0x4080`
  last held; `.text+0xa9f0` always returns -1; the temporary file's joined
  name at `.data+0x3b60` is built and never used.

### The harness, `tools/ofs fesldiff-run`

`tools/difftest/fesldiff.c` reuses `facildiff.c`'s host (and through it
`fediff.c`'s) and binds retail UTIL and NUMERIC. Host `+0x10c` is a stand-in
for World: per dialog a seeded script types paths, titles, layers and
positions from pools built to reach every check's branches, toggles row
flags, moves the selection (sometimes one past the list), presses the
buttons, and finishes with OK or Cancel, logging the block and its rows after
every callback. Dialog 2, UTIL's modal alert, answers from the same script.
Callbacks run over a painted stack.

Each side runs over a fresh copy of a writable fixture: the real `world.vis`
and synthetic world files with booster caches, protected areas, layer and
title ties, an empty one and (sometimes) one the scan cannot read, some
read-only. Drive letters are sandboxed: `W:` is the game directory (host
`+0x130` returns `W:\FS98\`, with the trailing backslash FLTSIM98's
`_makepath` gives it and FE's `=:\=\` resolution depends on), `M:` a
synthetic tree of add-on folders, cache directories and BSTINFO files
(including one whose title lies past its end), and `K:` the real CD's
`Boosters` directory; every other letter is a directory that does not exist.
Listings are sorted, so both sides see one order. The comparison copy of
OpenFS98's FE is linked at `0x20c00000`, so that a `.data` address's top byte
-- the leftover above -- matches retail's.

Compared: the transcript (host and UTIL calls, string comparisons, the
stand-in's view of every block, the world files left on disk by name,
attributes and digest), FE's `.data` (two block words that point into a
caller's stack frame compare as stack addresses), GLOBAL, and the heap,
pointer-aware. A fault while the Library runs -- in FE or in a host stub
handed a bad pointer -- is an outcome, logged and compared.

Baseline: 20,000 scenarios, 0 differ (~6 min): 17,910 returned 0, 2,008 -1
and 82 faulted; 127,382 callbacks, every button both failing and succeeding;
3,168 drive searches listing 1,623,941 entries; 8,437 world files rewritten.

Deliberate breaks (36, at 2,000 scenarios each): 33 caught on the first
pass. Of the three misses two are equivalent by construction -- the header's
tail words are all zero, and the edit's move base is the same address as the
block field it replaced -- and one was a harness gap: FE's init sets GLOBAL
`+0x444`'s 0x10 and 0x20, hiding which flag the Library sets. The harness now
randomises those flags after init, and the break is caught. The first runs
also found the leftover byte above, which the transliteration had replaced
with a zero.

## Corrections to the preflight

- The world file is opened as `<host dir>` joined with GLOBAL `+0x446` — the
  `SCENERY` string is loaded into a buffer but **not** used in that join, so
  `+0x446` carries the whole relative path (e.g. `Scenery\world.vis`). The
  preflight's "`<host dir>\SCENERY\` plus the name" was wrong.
- `+0x20`'s kinds 2 and 3 are not searches: they set `+0xf1a`, which lets
  `+0x70` accept version 1000..1999 BGLs.

## Two model-behaviour flags during this work

Twice while writing this slice, a response was stopped by a safety classifier
(not a tool error) — both times on long **x86 disassembly dumps** pasted into
the reply (FE is hand-written asm, so reading it means looking at a lot of
disassembly, plus talk of faults and exception codes for the fault handlers).
No work was lost either time; the needed bytes were already in tool output. The
user asked to note it and carry on rather than stop. Recorded here so the
pattern is visible: transliterating an all-assembly module trips the classifier
on the raw disassembly, independent of intent. `[[fe-engine-verified]]`

## What 6.10.446 changed

Patch Set 1 (`docs/building.md`, "Which CD") links it at `0x206d0000` instead of `0x206c0000`. This is static reading of both binaries: no 446 code has been run
against ours (Story 3.1b). Functions not listed have the same instructions. The table comes from
`tools/delta_446.tsv`, which also has the evidence for each row; do not edit it here.

- A new 0x100-byte buffer at `0x206e0734` holds the .VIS file's name. The strings after it are odd-sized, so FE's data moves by
  five different distances.
- One of `gate`'s new slopes differs from the one in MAIN's `radio_mask`; at 418 the two were equal (`docs/modules/main.md`).

<!-- delta-446 begin: tools/check_delta_446.py --docs -->
| Kind | 418 | 446 | Name | What 446 does | Readme |
| --- | --- | --- | --- | --- | --- |
| code | `0x206c1020` | `0x206d1020` | module init | Copies GLOBAL +0x446's default to 0x206e0734, takes the name from the option /VIS or from [PREFS] VIS_FILE instead when there is one, and stores the result in +0x446 | saved .VIS file and /VIS switch |
| code | `0x206c10ed` | `0x206d11f3` | module deinit | Writes [PREFS] VIS_FILE when it changed | saved .VIS file and /VIS switch |
| code | `0x206c4b0b` | `0x206d4c83` | gate | New reception volumes. MAIN's radio_mask has another slope in one place, where the two agreed at 418 | VOR and ILS volumes |
| code | `0x206c4dc7` | `0x206d4f3f` | slope_gate | Refuses a distance above 0x12aff; compares the upper edge unsigned; a height below the lower edge now passes from distance 0x5ae0 and height 0x131 up, where 418 refused it | glideslope from farther below |
| code | `0x206c67a0` | `0x206d6940` | fe_library | [PREFS] SKIP_SCENERY_LIB_WARNING_DIALOG not 0 skips the warning. After the warning it goes on only when the answer is exactly 2; 418 tested the answer & 2 | none |
| code | `0x206c6910` | `0x206d6ad0` | fe_lib_choose_world | Acts only when the name differs (_strcmpi), then sets +0x444 bit 0x20 and +0x365 = 0xf | Scenery Library .VIS file |
| data | `0x206cf734` | `0x206e0847` | critical section | New buffer 0x206e0734 and strings in front (by +0x1113 against the base) | none |
| data | `0x206cf750` | `0x206e0860` | booster list | Only its place changed (by +0x1110 against the base) | none |
| data | `0x206d0e44` | `0x206e1f54` | string "F1" (0x2 bytes) | Became empty | none |
| data | `0x206d0e50` | `0x206e1f60` | strings ".SC1", "\", "     (" and ")"; now "PREFS" and "SKIP_SCENERY_LIB_WARNING_DIALOG" (0x20 bytes) | Nothing at 418 points to the old strings. The new ones, for fe_library's warning, are 8 bytes longer; their end is the added row 0x206e1f80 | none |
| data | `0x206d0e70` | `0x206e1f88` | limit of a library priority | Only its place changed (by +0x1118 against the base) | none |
| data | `0x206d12e8` | - | zero padding | No 446 counterpart: the objects around it closed the gap | none |
| data | `0x206d133c` | `0x206e234c` | once flag of the library warning | fe_library now also fills it from [PREFS] SKIP_SCENERY_LIB_WARNING_DIALOG (by +0x1010 against the base) | none |
| data | `0x206d3cc0` | `0x206e4cc0` | directory from string 0x9006 | Only its place changed (by +0x1000 against the base) | none |
| data | - | `0x206e0834` | strings "PREFS", "VIS_FILE", "VIS" (0x12 bytes) | New | saved .VIS file and /VIS switch |
| data | - | `0x206e1f80` | end of string "SKIP_SCENERY_LIB_WARNING_DIALOG" (0x206e1f68) (0x7 bytes) | New | none |

Only in `tools/delta_446.tsv`: 2 rows of the export and import tables, 3 artefacts of the matching tools.
<!-- delta-446 end -->
