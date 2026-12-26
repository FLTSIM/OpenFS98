# World.DLL — native scenery, position, facilities, weather and time dialogs

> Story 1.4: the 17 `gen_world_*.py` table generators are retired. Their 36 output files in `src/world/*.inc` (values read from retail World.DLL) are committed C and plain sources. Only `gen_world_runtime.py` remains, building `world.res` and `simsui-anchor.def` at build time. Where the text below says a retired generator extracts something, read it as history.

**Complete native replacement, integrated and exercised in the game.**
`bin/WORLD.DLL`
registers the scenery-area list (`0x13080001`), add/edit scenery area
(`0x13080003` / `0x13080004`), scenery
priority (`0x13080005`), booster/cache list (`0x13080006`), add/edit booster
(`0x13080008` / `0x13080007`), drive search (`0x13080002`) and the world-files
container (`0x1306`), exact position (`0x1308`), facilities directory (`0x1307`)
and go-to-airport (`0x1309`), plus scenery complexity (`0x1304`), dynamic
scenery (`0x1305`), copy weather (`0x13050001`), basic weather (`0x1302`)
and time/season (`0x1301`), weather areas (`0x1303`) and advanced weather
(`0x13040001`).
Their classes, initialization, controls, event/message maps, factories,
exception lifetimes and module binding are rebuilt in C, using
retail MFC42/SIMSUI as shared dependencies. All nineteen registrations now
have native UI acceptance, including the Advanced Weather parent and five pages.
The shared build builds World, installs it at `English/World.DLL`, restores
the retail file with `tools/ofs world-revert`, and includes it in `tools/ofs ofs_install`,
`tools/ofs ofs_revert`, `tools/ofs compare`, `tools/ofs run` and `tools/ofs smoke` reporting.
Real MAIN/FE/FACIL owner flows and both Basic/Advanced Weather modes pass the
installed-game UI runner. Older family sections retain historical hashes and
statuses; the latest integrated artifact and test record are below.

Reference: `orig/English/World.DLL`, preferred base `0x223f0000`, module id
`0x80000006`, 19 registrations. See [dialogs.md](dialogs.md#worlddll) and
[dialog_registry.tsv](../dialog_registry.tsv) for the complete inventory.
Read [the continuation rules](dialogs.md#starting-a-remaining-dialog-in-a-fresh-context)
before choosing a slice.

## Implemented slice: add/edit scenery area

Two factories share template `0x6b3`:

| Registry id | Factory VA | FE descriptor |
| --- | --- | --- |
| `0x13080003`, add area | `0x223f19f0` | FE `.data+0x3170` |
| `0x13080004`, edit area | `0x223f1920` | FE `.data+0x3138` |

Direct factory disassembly confirms that both allocate `0x1b20` bytes, call
shared constructor `0x223fbb30` with a null parent, and store the descriptor at
object `+0x10e4`. A failed template Create call displays a message before Show;
do not assume the completed Help/Sim factories' unchecked Create behavior
applies here. The constructor/destructor and factory exception paths now have the
independent lifetime acceptance below; native binding is exercised by the UI suite below.

The verified owner is `src/fe/fe_library.c`, not MAIN. Start with
[FE's Scenery Library contract](fe.md#part-4--the-scenery-library-0x78-verified)
and `tools/difftest/fesldiff.c`, especially `world_area`, `fesl_dialog` and
`fesl_call`. The latter is a stand-in for World; its passing results verify
FE's callbacks, not World's controls or event ordering.

The existing fixture identifies descriptor `+4` as the check callback, `+8`
as title, `+0xc` as the row, `+0x10` as position status, `+0x14` as position
and `+0x2c` as count. FE's 0x40-byte area row exposes path at `+4`, title at
`+0x18`, layer at `+0x2c`, active at `+0x34` and protected at `+0x3c`.
The first core comparison below establishes World's accesses and event ordering
at a synthetic UI boundary. FE's real filesystem validation remains separately
verified by its own harness.

This slice covers these two registrations and their shared class,
control exchange, validation, accept/cancel and lifetimes. Use independent
callback/file fixtures. Priority, drive search and the scenery-area list now have their own acceptance
below, as do the booster/cache list and world-files container. The native
test DLL remains a partial World replacement.

## Booster/cache list scope and owner

Start with registry **`0x13080006`**, factory **`0x223f16b0`**, template
**`0x6ae`**. This is now the eighth accepted registration, through the native
acceptance recorded below. It uses new World fixtures and the standalone World
build, independently of MAIN/HOST. Its accepted add/edit children
(`0x13080008` / `0x13080007`) execute as actual nested windows.

Read [FE's Scenery Library contract](fe.md#part-4--the-scenery-library-0x78-verified),
`src/fe/fe_library.c` (the `dialog 0x13080006` section), and
`tools/difftest/fesldiff.c` (`world_caches`, `world_cache`, `fesl_call`).
The established owner block is FE `.data+0x3000`: answer `+0`, callbacks
`+4` nothing, `+8` Add, `+0xc` Edit, `+0x10` Delete and `+0x14` Flush;
title `+0x18`, count `+0x1c`, selection `+0x20`, rows `+0x24`.
Rows are `0x80` bytes. These are caller-side contracts, not proof of World's
callback ordering, control behavior or validation. Recover those from retail.

The class/control graph, lifetimes, initializer, message/help maps, selection,
formatting, accept/cancel and owner refresh behavior have been recovered from
retail and compared independently. Core, lifetime and native harnesses use the
area-list harness structure with separate cache-row and callback fixtures;
booster behavior is not inferred from scenery-area behavior. That milestone
left eleven other registrations pending; world-files and exact-position
acceptance below reduce the remaining boundary to nine.

Keep edits within `src/world/` (its source list is `src/world/sources.txt`), World generators/harnesses, the `world*` targets,
`tools/run_worlddiff.sh` and World handoff documentation. Preserve FE/FACIL,
MAIN/HOST and their harnesses/docs, and the shared build. The World runner
uses `bin/world-diff/wineprefix` and `bin/world-diff/wine.lock`; keep its output
and prefix separate from MAIN/HOST runs. Never install the partial DLL into
the active game. Check the worktree first and preserve any uncommitted slices
and handoff work.

The FE-owned world-files container `0x1306` (factory `0x223f1440`, template
`0x6b6`, owner fixture `world_files`) now has native acceptance below, including
its area/cache list children. FACIL's exact-position dialog `0x1308` now has
its own acceptance below. FACIL's facilities directory `0x1307` now also has native acceptance below;
go-to-airport `0x1309` now also has native acceptance below over independent
owner callbacks; keep real placement callbacks out of tests
because they reach MAIN and the aircraft simulator.

## Other bounded slices

FACIL's exact-position dialog `0x1308` uses template `0x70c`, factory
`0x223f1c60`. Its owner contract is in [FACIL's dialogs](facil.md#the-dialogs),
`src/facil/facil.c` and `tools/difftest/facildiff.c` (`world_position`). FACIL's
validator/apply/revert/reload callbacks are established; its World class now
has the native control/error/lifetime acceptance below. Facilities directory now has native acceptance below; the separate
flight-selection owner flow remains pending.
Do not execute real placement callbacks against the active game while building
UI fixtures: FACIL's apply path reaches MAIN, CHAIN and the aircraft simulator.

Facilities directory `0x1307` and go-to-airport `0x1309` have richer list and
nested-dialog contracts in the same owner/harness, with native World acceptance
recorded below. The remaining weather and time descriptors need separate
caller recovery; their inventory entries are not behavior specifications.

## First milestone: seven area-class core routines

The implementation covers collect (`0x223fc360`), populate (`0x223fc440`),
Cancel (`0x223fc2c0`), OK (`0x223fc2e0`), validation (`0x223fc610`), error display
(`0x223fc660`) and path-change notification (`0x223fc720`). These are ordinary
C implementations; the reference side executes the retail routines through
`thiscall`, with only imported UI/CRT services and virtual callbacks replaced.
The caller-owned descriptor check is `stdcall`, one pointer argument, with its
return ignored. No FE code or verified owner harness was changed.

Observed behavior, now exercised against retail:

- Collect caches the original row, reads position with capacity `0x1f`, parses
  through `atoi`, then reloads the descriptor for its position store. Path and
  title use capacity `0x80`. Active state comes from object `+0x1b0c`.
  Combo selection 0..4 becomes layer 10..50; other values preserve the layer.
- Populate formats the position as `%04d`, changes combo selection only for
  valid layers, sets the check state and text, then applies protected state.
  Protected rows make path/title read-only and disable the active check,
  layer combo and associated label. Protection is reloaded between calls.
- OK collects, invokes the check callback and reloads the descriptor. A path
  status invokes DoErrorDialog with the scalar status and focuses the title
  control. Otherwise it invokes virtual validation at `+0xd8`, conditionally
  invokes virtual error at `+0xdc`, writes answer 1 and closes through `+0xec`.
  That virtual table is deliberately retained across validation/error calls.
  Cancel writes answer 0 before the virtual close.
- General validation collects/checks again and prioritizes title status at row
  `+0x14` over position status at descriptor `+0x10`; path status is handled by
  OK. The returned control ids are `0x1b07`, `0x1aef` or zero.
- Error display ignores its supplied argument. Title errors pass a scalar
  status; position errors construct a three-word record at descriptor `+0x18`
  containing status, temporary text pointer and count. Retail leaves that
  stack pointer at `+0x1c` after return. The routine returns the result of the
  virtual focus call at `+0xe0`, including when no error exists.
- Path changes collect only the path, invoke check, and enable/disable seven
  controls from path status. Title, position, active state and layer are not
  collected by that notification.

The class vtable is `0x2240fc38`, constructor `0x223fbb30`, destructor
`0x223fbc90`, deleting destructor `0x223fbc70`, DDX `0x223fbdc0` and initializer
`0x223fbef0`. The constructor makes 15 embedded controls, sets its own vtable
and initializes object `+0x10e0` to 1. DDX binds 14 controls; the extra embedded
text control at `+0x13a8` has no DDX binding. The message-map getter at
`0x223fbed0` returns `0x2240fbd0`: its local entries are path notification
`0x400` for control `0x1b05`, help and context menu. Accept/cancel and virtual
validation/error are inherited dispatch slots. No nested dialog registration
appears in the seven implemented routines. Initialization and inherited behavior now have the native comparisons below.

### Reproduce the core acceptance

```sh
tools/ofs worlddiff-run N=20000
tools/ofs worlddiff-run N=2000 MODE=interrupt
tools/ofs world-breaks
```

Reference SHA-256:
`35d67023ba2ff0113c519f6e2c4ab5f19c842c923401a255e7761eae423118f5`.
Seed `0x4a971b63`: the normal run made 140,000 comparisons and 140,000 fixture
self-checks with zero differences. The interrupted run made 97,256 comparisons,
including 83,256 interrupted reference calls, with zero differences. Its
14,000 normal fixture self-checks also passed. The seven operations run for
every scenario; scenario bits cover independent error statuses, both virtual
accept/reject outcomes, protected rows, mid-call descriptor swaps and virtual
table replacement. Edge cases cover every layer selection, invalid selections,
valid/invalid stored layers, negative and extreme position strings.

The harness checks ordered calls, integer returns and the complete fixture,
including object bytes, both descriptors/rows, string buffers and guard bytes.
Only descriptor `+0x1c`'s expired stack address is normalized; the text and
record fields are checked inside the error callback. Explicit fixture checks
assert validation priority, error return, Cancel, path-change call count and
valid/invalid layer behavior independently of the C implementation.

All eleven deliberate mutations produced actual `DIFFER` results: position
format, position/path capacities, layer conversion, Cancel/OK answers, title error priority, error
return, protected-title handling, missing enable and reloading the close
vtable after validation. Each mutant is freshly compiled to its own executable;
source, executable and difference log are under ignored
`bin/world-diff/breaks/`. Runtime files use `bin/world-diff/wineprefix` and
`wine.lock`. The runner never installs anything into the active game.

`interrupt` injects a private exception at each external-call boundary and
compares partial state/calls. These seven routines have no local EH cleanup;
the test escapes through a vectored handler. This is **not** acceptance of
constructor, destructor, factory or MSVC exception-unwind behavior. UI services
are synthetic fixtures, not real windows, SIMSUI's exchange engine or rendering.

World source, generators and test fixtures use snake_case identifiers and
standard `<stdint.h>` types such as `uint32_t`, matching the project style.
There is no World-local `types.h`. The project exception is recorded in
`CLAUDE.md` and the saved general agent instructions.

The style audit covered all World C headers/source, generated includes, Python
generators, mutation tools and fixtures. The three generated includes at that milestone reproduced
exactly in an isolated directory. The rebuilt DLL's `.text`, `.data`, `.rdata`
and `.rsrc` sections are byte-identical to the pre-cleanup startup-tested DLL.
Core/unwind comparisons, all 51 area mutation checks and the full 288-pair
native UI run (384 validation/error checks over two unload cycles) passed again.
These byte-identity results describe the style cleanup before adding Priority.

## Second milestone: factories, controls and exception lifetimes

`src/world/world_objects.c` implements the shared constructor, destructor,
scalar deleting destructor, DDX, help/context handlers and both factories.
The retired `gen_world_tables.py` extracts the 15-control lifetime graph, 14 DDX
bindings, terminated numeric help map and import-hook metadata directly from
retail. It validates reverse destruction, the MSVC EH state/action graph,
vtable/deleting-destructor association, base/module identity and DDX coverage.
The committed `.inc` files contain ABI metadata, not code or resource payloads;
regeneration (before the generators were retired) produced identical output.

The constructor sets the class vtable and `+0x10e0` only after every embedded
constructor succeeds. Destruction does **not** reset the class vtable. When a
child destructor throws, the remaining earlier controls and base still receive
their destructors, without retrying the failed child. The deleting destructor
calls `ui_delete` only for flag bit 0 and only after successful destruction.
Both normal destruction and exception cleanup are checked against retail.

The two factories ignore their parent argument, allocate `0x1b20` bytes,
construct with a null parent, retain the supplied descriptor at `+0x10e4` and
load the current module into `+0x80`. An allocation returning null faults on
the descriptor store at address `0x10e4`; the harness explicitly requires that
write fault. Create failure calls MFC's message-box function with the same text,
flags and help id, then continues to Show(1). The returned handle is read after
Show. Exceptions before constructor completion release the allocation through
`CSimsDialog::operator delete`, a different import/convention from `ui_delete`.
Exceptions after ownership transfers to the created object do not release it
through the construction cleanup.

Retail has a typed `CException*` catch around the factory body. It unwinds first,
then calls `SIMSUI_ExitCleanlyE`, whose actual implementation displays an error
and calls MSVCRT `abort`. `world_exceptions.h` matches the MSVC x86 thrown-pointer
metadata and performs the catchable type's pointer conversion. Real
`_CxxThrowException` comparisons cover direct `CException*`, nonvirtual and
virtual derived-to-base conversions, null pointers, unrelated pointer types
and incompatible const-pointer types. Matching exceptions reach the fatal
service boundary; others propagate after cleanup. The fatal fixture records
its argument and ends that comparison side, without aborting the test process.
The real message-box/abort implementation is not executed by this core suite.

### Reproduce the lifetime acceptance

```sh
tools/ofs worldlifediff-run N=20000
tools/ofs worldlifediff-run N=2000 MODE=unwind
tools/ofs worldlifediff-run N=2000 MODE=typed
tools/ofs world-life-breaks
```

`tools/difftest/worldlifediff.c` executes nine operations per scenario: the eight
new entry points plus construction followed by deleting destruction. It loads
retail separately with `DONT_RESOLVE_DLL_REFERENCES`, verifies its Linkage export,
patches only external import boundaries, and compares it with the compiled C
implementation. The retail routines retain their own MSVC frame metadata and
use MSVCRT's actual `__CxxFrameHandler`; our routines register cleanup SEH frames
and a typed factory handler. In `unwind` and `typed`, a surrounding SEH catcher
calls real `RtlUnwind`. The earlier seven-operation harness remains separate.

Fixtures compare ordered calls, parameters, returns, the full object,
descriptor/exchange/help buffers, allocation-release counters, mutable module
state and guards. They vary object bytes, delete flags, creation results,
allocation failures and module changes during callbacks. Explicit self-checks
assert call counts, successful constructor state, factory handle returns and
context-help return 1. Only expected null-allocation faults are intercepted;
other faults end the run with side/scenario/operation information.

With seed `0x4a971b63`, 20,000 normal scenarios made 180,000 comparisons, with
3,638 expected allocation faults and 176,362 successful-path self-checks.
The 2,000-scenario unwind run made 283,292 comparisons, including 265,292 caught
exceptions, 364 allocation faults and 17,636 normal self-checks. All matched.
The 2,000-scenario typed run also made 283,292 comparisons: 217,742 exceptions
propagated to the outer catcher, 47,550 reached the factory fatal-service
boundary, and 364 produced the expected allocation fault. Its 17,636 normal
self-checks passed. Across these three runs, all 746,584 comparisons matched.
All runs use the reference hash given above.

All 20 lifetime mutations were detected. The suite builds distinct executables
and requires exit 1 with an actual `DIFFER` transcript. It covers construction state/order, base
cleanup, delete flags, partial-construction cleanup/ownership, wrong delete
operator, late ownership release, parent/Create/Show behavior, DDX omission,
help command/return, typed catch selection/cleanup/dispatch and both pointer
adjustments. Mutation sources, executables and logs live under ignored
`bin/world-diff/life-breaks/`; the runner shares only the World-specific Wine
prefix and lock with the earlier suite.

This is core acceptance, including real Windows/MSVC unwinding. Controls,
Create/Show, DDX, help and fatal-error presentation are still synthetic service
fixtures. It does not establish native UI, module lifetime or startup acceptance.

## Third milestone: initializer, native DLL and pixel comparisons

`world_init.c` implements `0x223fbef0`, including the virtual skin call, the
empty-path CString/resource branch, 15 embedded-control setup, text limits,
population and final enablement. `world_runtime.c` binds the retail imports,
rebuilds the 60-slot area vtable and MFC message map, and implements module
attachment, registration, dynamic-link-library cleanup and resource lifetime.
`gen_world_runtime.py` now only builds the resources, by type and id, with no check of the image. The bindings and registry
records it once extracted are committed in `src/world/world_runtime_tables.inc`. Build-only
resource payloads stay in ignored `bin/world-diff/world.res`; no retail machine
code or resource payload is committed. The DLL exports only Linkage/ImportTable.

Initializer details established against retail:

- CString::GetBuffer takes one stack argument (`ret 4`). The other pushed
  `0x100` is retained for the later LoadString call; counting adjacent pushes
  as GetBuffer arguments corrupts the stack on the empty-path branch.
- Empty paths replace the heading with resource `0xf8d5` and clear object
  `+0x10e0`. That flag controls seven final enables, after population has
  applied protected-row read-only/enable settings. Preserve that ordering,
  including its override of some protected-state enables on initial display.
- The position limit is 4; path/title limits are their row capacities minus 1.
  The seven-control enable decision is read once, before the first enable call.
- A failed virtual skin step returns zero without proceeding. CString cleanup
  occurs only after successful construction, including on an exception during
  buffer acquisition, loading, release or text assignment.

```sh
tools/ofs world
tools/ofs worldinitdiff-run N=2000 MODE=unwind
tools/ofs world-init-breaks
tools/ofs worlduidiff-run
tools/ofs world-ui-breaks
tools/ofs world-smoke
```

The initializer's guarded fixture reuses the existing World event boundary,
executes retail's initializer directly, resolves the real MSVC frame handler
and compares call order, returns, complete fixture bytes and CString liveness.
It covers failed skinning, empty/nonempty paths, protection, descriptor changes
and a callback that changes the enable flag mid-sequence. At 2,000 scenarios,
**74,200 comparisons, including 72,200 real unwinds, matched**. All ten
initializer mutations produced actual `WORLD INIT DIFFER` results, including
missing CString cleanup, ownership/release mistakes, resource/control ids,
colors, limits, reloading the enable decision and incorrect skin/return behavior.

### Real controls, pixels and nested errors

`tools/difftest/worlduidiff.c` loads retail and our DLL normally with real
MFC42/SIMSUI, establishes a native MFC application/main window and supplies a
small independent HOST/GLOBAL fixture. It verifies that the dialog's own
constructor-driven vtable, DDX, initialization, validation and answer handlers
belong to the expected DLL. The callback is a controlled area-validator fixture;
FE's actual filesystem validator remains covered by FE's own harness.

Each of 24 cases runs six scripts over two complete load/unload cycles: initial
display, edits/accept/cancel, title-validation priority, invalid path, invalid
position and invalid title with repair. Cases cover both factory ids, empty and
existing paths, all five area types, active/protected flags, and Return/Escape
routing. Both ordinary WM_COMMAND routing and the native accept virtual are
exercised. The path validator can also change to rejection at OK time, after
controls were enabled; this explicitly witnesses the title-focus side effect
that is hidden when an ordinary path-change notification already disabled it. Tests compare descriptor/row/string state, ordered callbacks, child
classes/text/geometry/visibility/enabled state/edit limits and focus outcomes.

Pixels are copied from the actual window DC into 32-bit DIBs after activation,
redraw and message pumping. A paint sentinel rejects untouched buffers. The
error scripts call real SIMSUI error handling, which invokes the retail Alerts
factory through the host fixture. Its real controls/text and pixels are compared
before automatic dismissal. World must remain open, accept corrections and
subsequently close with the same answer/state. The host fixture restores the
area window's enablement/activation after its nested modal alert; focus must be
sampled immediately after error handling, before corrective edits can change it.
Only the expired position-error stack address at descriptor `+0x1c` is normalized;
its rendered error text is compared while live.

Baseline and failure BMPs are saved in `bin/world-diff/ui-images/`. The edit-color
mutation must produce a pixel difference while state, control metadata and
callbacks still agree. Native mutation inputs are snapshotted and hashed under
`bin/world-diff/ui-breaks/`; every mutation is freshly built and only exit 1 with
an actual UI/module comparison mismatch counts. Faults, timeouts and build
failures fail the suite. The final 24-case run passed **288 paired pixel/state/
callback comparisons**, with **384 validation/error self-checks**, eight paired
module-init comparisons and two complete unload cycles. **All ten native
mutations were detected**: edit color, position limit, empty-path enablement,
layer selection, path-notification dispatch, Cancel/OK answers, path-error
focus, module-constructor unwind deletion and repeated-deinit handle clearing.
The color mutant changed only pixels; state, controls and callbacks still agreed.
All ten initializer core mutations also passed their detection requirement.

Module initialization is also compared with real unwinding: successful/null/
throwing allocation and throwing CDynLinkLibrary construction, each followed by
two deinitializations. The four expected transcripts are `RACNL`, `RANL`, `RAXL`
and `RACDXL`. Registration/release counts and actual unloading are asserted.
This extends the earlier core-only lifetime tests to native module bindings.

### Isolated startup

`world_smoke.py` copies `game/` under `bin/world-diff/`, replaces only that copy's
`English/World.DLL`, boots it in the dedicated World Wine prefix for 75 seconds
and stops only that prefix. The run at `smoke-game-438tipvu` loaded **27/27
modules and 95 gauges**, loaded English World, verified installed replacement
bytes and reported no runtime errors: **PASS**. The replacement SHA-256 was
`db66067cbc5ea24b081630d5fa303c3b77cc83c073335c7bc75b8e6691d84190`.
The copy and `world-smoke.log` are retained for inspection. This proves startup
with the two-dialog slice, not that the other World menu commands work.

## Fourth milestone: scenery priority

Registry `0x13080005` uses template `0x6b4`, factory `0x223f1b90`, constructor
`0x223fc820`, destructor `0x223fc960` and vtable `0x2240fe50`. The object is
`0x1bb4` bytes with its descriptor at `+0x10dc`. Fourteen embedded controls are
constructed, destroyed and DDX-bound. The retired `gen_world_priority.py` extracts their
lifetime/EH graph, DDX/help maps and layer-string recipe; the runtime generator
now binds both classes and all three registrations. The committed includes contain
numeric ABI metadata; build-only retail resources remain ignored.

FE owns this descriptor and the reorder callbacks; see `fe_library.c`'s
`fe_lib_priority` and the independent `fesldiff.c` owner fixture. No FE code was
changed. The descriptor fields established against World are:

| Offset | Meaning |
| --- | --- |
| `+0` | Answer |
| `+4`, `+8`, `+0xc`, `+0x10`, `+0x14` | Check, raise, lower, sort, move callbacks |
| `+0x18` | World title |
| `+0x1c`, `+0x20`, `+0x24` | Row count, zero-based selection, 0x40-byte row array |
| `+0x28`, `+0x2c` | Validation status, typed one-based position |
| `+0x30`, `+0x34`, `+0x38` | Error status, temporary text pointer, list count |

The callback ABI is stdcall with one descriptor pointer. Row title, layer and
active fields are at `+0x18`, `+0x2c` and `+0x34`. Populate formats tab-separated
name/type/three-digit layer rows, with `+`/`-` active markers, restores selection,
and updates edit text, arrow enablement and focus. Layers 10/20/30/40/50 select
the five retail resource strings. Invalid later layers reuse the previous
formatted position as type text. An invalid first layer reads uninitialized
scratch text in retail; the core fixture seeds that local at CString construction
to witness the same read rather than comparing arbitrary stack garbage.

Validation collects, checks and, when valid, invokes the move callback and
repopulates: it has visible side effects. OK retains its original virtual table
across validation/error handling, collects again, sets answer 1 and closes.
Errors use real SIMSUI's three-word position record and return the virtual focus
result. The expired stack pointer at descriptor `+0x34` is normalized after
return; its text and rendered alert are checked while live. Unlike the area
editor, Priority's PostNcDestroy calls the scalar deleting destructor with flag
1. The native harness witnesses that automatic deletion and does not delete the
object twice.

```sh
tools/ofs world-priority-core N=2000 MODE=unwind
tools/ofs world-priority-life N=2000 MODE=typed
tools/ofs world-priority-ui
tools/ofs world-priority-breaks
tools/ofs worlduidiff-run
tools/ofs world-smoke
```

`worldprioritydiff.c` executes twelve operations against direct retail entry
points: init, populate, selection, collect, raise/lower/sort, validation, error,
OK, Cancel and post-destruction. It compares full guarded objects, descriptors,
rows, returns and ordered calls. Fixtures cover negative/empty counts, invalid
selections/layers, active/protected rows, descriptor/vtable changes and all
reached exception boundaries, including CString cleanup. At 2,000 scenarios,
**452,520 comparisons, including 428,520 real unwinds, matched**.

`worldprioritylifediff.c` independently compares constructor/destructor,
deleting destruction, factory, DDX and help/context behavior. The 2,000-scenario
typed run passed **233,895 comparisons**, with 195,333 outer caught exceptions,
22,562 fatal-service exits, 182 expected null-allocation faults and 15,818 normal
self-checks. It uses the same actual MSVC exception and RtlUnwind boundaries as
the area lifetime harness, including derived/null/incompatible pointer cases.

`worldpriorityuidiff.c` reuses the native application, HOST and nested Alerts
helpers from `worlduidiff.c`, with separate Priority descriptors, callbacks,
row fixtures and scripts. Twenty-one cases cover zero through six rows, all
five valid layers and active/protected state. Five scripts exercise initial
rendering, selection/raise/lower, sort/OK, typed move/OK and invalid position,
real nested alert, repair/Cancel. Full list text, descriptor/row state, ordered
callbacks, controls, focus, automatic deletion and actual GDI pixels are compared.
The native suite passed **210 paired pixel/state/callback comparisons**, with
**648 witnesses**, eight module-init comparisons and two complete unload cycles.
Baseline images are under `bin/world-diff/ui-images/priority-baseline-*.bmp`.

All **22 deliberate Priority mutations were detected**: ten core, seven lifetime
and five native. Each requires exit 1 and an actual comparison mismatch; faults,
timeouts and build failures do not count. The color mutation changed pixels
while descriptor state, control metadata and callbacks still matched. Other
mutations cover position formatting/capacity, invalid-layer scratch text, active
markers, validation's move callback, error count/return, retained virtual table,
CString unwind, selection enablement, constructor/base/delete/ownership cleanup,
factory parent/message behavior, typed catch cleanup, list tabs, Up dispatch,
automatic deletion and edit limits. Inputs and logs are retained under ignored
`bin/world-diff/priority-breaks/`. The lifetime fixture covers the complete
`0x1bb4`-byte object and `0x40`-byte descriptor; all seven lifetime mutations
were rerun successfully after correcting its original smaller area-class sizes.

The existing area native suite also passed again: **288 paired comparisons**,
384 validation/error checks and two unload cycles. A fresh 75-second startup
with the three-registration DLL passed in private copy
`bin/world-diff/smoke-game-0av7gxsn`: **27/27 modules and 95 gauges**, matching
replacement bytes and no runtime errors. DLL SHA-256:
`67a86d22a07215bcce85c443840638e8289c602b847ddcd4d21d6106cf9a1493`.
The active game was not changed. Acceptance logs are
`bin/world-diff/priority-life-final.log`, `priority-breaks-acceptance.log`,
`priority-life-breaks-final.log`, `area-ui-regression.log` and
`priority-smoke-acceptance.log`.

All five World generated includes were reproduced byte-for-byte in an isolated
directory. The World sources and fixtures retain snake_case identifiers and
standard `<stdint.h>` types, without `types.h`.

## Implemented family: add/edit performance booster

The shared booster editor now has core-event, class/factory, initializer and
native UI acceptance. `WORLD_area.dll` registers these two factories in addition
to the three scenery-area/priority registrations above.

| Registry id | Factory VA | FE descriptor |
| --- | --- | --- |
| `0x13080007`, edit booster | `0x223f1780` | FE `.data+0x30e8` |
| `0x13080008`, add booster | `0x223f1850` | FE `.data+0x3118` |

Both factories allocate `0x1f78` bytes, construct with template `0x6ab` and a
null parent, and store the descriptor at object `+0x10dc`. FE owns the
descriptor: `+4` checks, `+8` supplies the title, `+0xc` points to a `0x80`-byte
row and `+0x10` points to the parent list descriptor. See
[FE's Scenery Library contract](fe.md#part-4--the-scenery-library-0x78-verified),
`src/fe/fe_library.c` and `world_cache` in `tools/difftest/fesldiff.c`.
Those owner files and their harnesses were not changed. The new tests supply
independent descriptor, row, text and callback fixtures.

The native template clarifies the field labels: row `+4` is
**Cache path** (control `0x1ae8`), and row `+0x18` is **Source path** (control
`0x1aea`). Row `+0x5c` is **Cache size**, and the unsigned WORD at `+0x74` is
**Recommended size**, both in kilobytes. Earlier World/FE notes called
these values layers and used the opposite path names. World documentation now
follows the visible labels; callback offsets and measured owner behavior are
unchanged. FE and its verified harness remain unchanged.
The combo is **Cache cleanup strategy**, and `+0x54` is **Cache active**.

`world_booster.c` implements six routines: collect (`0x223f6dd0`), populate
(`0x223f6ea0`), OK (`0x223f6740`), path change (`0x223f6fd0`), virtual
validation (`0x223f7160`) and virtual error (`0x223f71a0`). Observed behavior:

- Collect reads the source path before the cache path, both with capacity
  `0x104`, reloading the descriptor/row between calls. Cache-size text uses
  capacity
  `0x1f` and `atoi`, stored at row `+0x5c`. Combo selection exactly 1 sets row
  `+0x7c` to 1; every other selection sets zero. Any nonzero check state at
  object `+0x1d64` becomes active 1 at row `+0x54`.
- Populate formats both sizes with `%5d`. The BSTINFO recommended size at row
  `+0x74` is an unsigned 16-bit value, even when the surrounding word contains
  nonzero upper bits. Name/description use SIMSUI text assignment, while the
  source path, size edit and cache path use MFC text assignment. Stored active
  and combo values are selected only when exactly 1, unlike collect's active test.
- OK collects/checks and chooses the first error at row `+0`, `+0x14`,
  `+0x78`, `+0x50`, then `+0x58`: cache path, source path, cleanup strategy,
  active, cache size.
  A nonzero error-service return focuses the corresponding control and keeps
  the dialog open. A zero return accepts immediately, without examining later
  errors. Acceptance writes answer 1 before virtual close. It does not call
  virtual validation/error as the scenery-area editor does.
- Cache-size errors build a three-word record at row `+0x60`: status, temporary
  edit text and the parsed maximum from the string at row `+0x70`. Both OK and
  virtual error leave the expired stack pointer at row `+0x64`. The latter
  returns virtual focus's result, including when no error exists. Virtual
  validation collects/checks again but examines only row `+0x58`, returning
  control id `0x1ae9` or zero.
- Path change reads only the cache path, with capacity `0x80`, then checks. It
  decides all seven enables once from the cache-path status, refreshes
  description, name and both size displays, and preserves other editable fields.
  Descriptor loads after those calls remain fresh.

The class vtable is `0x2240ee68`, constructor `0x223f6280`, destructor
`0x223f6420`, deleting destructor `0x223f6400` and DDX `0x223f65a0`.
The retired `gen_world_booster.py` extracts and validates all 21 embedded controls, their
reverse destruction and MSVC cleanup graph, all 21 DDX bindings, the terminated
help map and the constructor/deleting-destructor vtable association. Its two
generated includes were reproduced byte-for-byte in an isolated directory; they
contain ABI metadata, without retail machine code or resource payloads.

`world_booster_objects.c` implements those routines, both factories, help
(`0x223f6d90`), context menu (`0x223f6db0`), inherited Cancel (`0x223fe4e0`)
and PostNcDestroy (`0x223f3d30`). Construction sets its class vtable only after
all embedded constructors succeed; destruction does not reset it. Exceptions
destroy remaining controls/base once. The deleting destructor releases memory
only for flag bit 0 and after successful destruction. PostNcDestroy dispatches
deleting destruction with flag 1; Cancel writes answer 0 before virtual close.

Both factories ignore their parent argument. A null allocation faults on the
descriptor write at address `0x10dc`. A failed Create displays
`CEditBooster::Create() failed\n`, then continues to Show(1); the returned HWND
is read afterwards. Partial construction frees through the dialog delete
operator; exceptions after ownership transfers do not. The typed `CException*`
catch unwinds before fatal-service dispatch, including derived and virtual-base
pointer adjustments. These rules match the earlier World lifetime boundary.

### Reproduce booster core and lifetime acceptance

```sh
tools/ofs world-booster-core N=20000
tools/ofs world-booster-core N=2000 MODE=interrupt
tools/ofs world-booster-breaks
tools/ofs world-booster-life N=20000
tools/ofs world-booster-life N=2000 MODE=unwind
tools/ofs world-booster-life N=2000 MODE=typed
tools/ofs world-booster-life N=2000 MODE=forwarded
tools/ofs world-booster-life-breaks
```

All runs use seed `0x4a971b63` and the reference hash above. The six-operation
core harness made **120,000 normal comparisons** and 120,000 fixture self-checks;
the interrupt run made **105,520 comparisons**, including 93,520 interrupted
reference calls, and 12,000 normal self-checks. All matched. Fixtures compare
ordered calls, returns and every byte of the guarded object, both descriptors,
rows and string buffers. They cover all status combinations, error-service
outcomes, negative/extreme cache-size inputs, noncanonical active/combo values,
upper-half BSTINFO values and descriptor/vtable/status changes at external
boundaries. Only expired row `+0x64` addresses are normalized; text is checked
inside the error service. Core interruptions escape through a vectored handler;
they do not claim local exception-cleanup acceptance.

The eleven-operation lifetime harness made **220,000 normal comparisons**,
**386,064 unwind comparisons** and **386,064 typed-exception comparisons**, all
matching. The normal run includes 3,638 expected allocation write faults and
216,362 successful-path self-checks. Unwind covers 364,064 caught exceptions;
typed covers 301,958 propagated exceptions and 62,106 fatal-service dispatches.
Each exceptional run also includes 364 expected allocation faults and 21,636
normal self-checks. It compares the complete `0x1f78`-byte object, descriptor,
DDX/help buffers, module state, delete counters, ordered calls and returns.
Retail retains its own MSVC EH metadata and real CRT frame handler; the outer
catcher invokes real `RtlUnwind`. Null/non-null PostNcDestroy and both factories
are exercised independently. Create/Show and control services remain fixtures.

`MODE=forwarded` (Story 2.2) takes every throw from MFC: `CPaintDC()` (#470) failing, through our `MFC42.DLL`, with the
CD's behind it. **386,064 comparisons**, **364,064 throws**, zero differences. The two factories are where the throws meet
a handler: `0x223f1780` and `0x223f1850` each have one try block (`FuncInfo` `0x22411c08`, `0x22411c68`, states 0..1) that
holds every call they make, so no throw point lies outside it. Each side, retail and ours, calls the exit service
**93,082** times, once per throw and with the object #470 threw, and cleans up **79,992** times: once when the throw is in
state 1, not at all in state 0. Both numbers are expected from the code, not from retail's run: a factory makes 25 calls
(26 when Create fails), and with no memory only the allocation; calls 2 to 23, the base and the 21 member constructors
of `0x223f6280`, are in state 1.

All **31 deliberate mutations** were detected: 18 core and 13 lifetime; and 3 more lifetime mutations in
`MODE=forwarded` (a second cleanup, a wrong exit object, a missing exit call), each by the check it breaks. Each
mutant is independently compiled and requires exit 1 with an actual `DIFFER`
transcript; faults, timeouts and build failures do not count. Mutation sources,
executables and logs are retained in `bin/world-diff/booster-breaks/` and
`booster-life-breaks/`. Acceptance logs in `bin/world-diff/` are
`booster-core-normal.log`, `booster-interrupt-acceptance.log`,
`booster-breaks-acceptance.log`, `booster-life-normal.log`,
`booster-life-unwind.log`, `booster-life-typed.log` and `booster-life-breaks.log`.

### Booster initialization and native acceptance

`world_booster_init.c` implements initializer `0x223f68b0`. It calls base init,
then virtual skinning; failed skinning returns zero immediately. Successful
skinning sets object `+0x84` to 12. An empty cache path loads heading resource
`0xf8d4` through a temporary CString and sets object `+0x10e8` to 1; existing
paths set that flag to zero. CString cleanup follows the same real-unwind
boundary as the earlier initializer.

A shared `CSimsFont` is constructed from base font 8 once per DLL load. Retail
sets bit 0 of its flag byte **before** asking for the base font/constructing,
then registers its destructor. Exceptions preserve that early flag, and a failed
constructor never registers cleanup. Each successful initialization copies the
current dialog's fields at `+0x228` / `+0x22c` / `+0x270` / `+0x274` into shared
font fields `+8` / `+0xc` / `+0x50` / `+0x54`, setting byte flag `+0x58` bit
`0x10` without disturbing adjacent bytes.
The initializer uses that font for the description, base font 2 for the three
edits, and the recovered groupbox, combo, checkbox, button and text setup.

Text limits are loaded afresh from the row's source/cache capacities minus one;
the cache-size edit limit is 7. For an empty cache path, population precedes
seven disables. For an existing path, the first five controls are enabled and
the last two disabled **before** population. Both branches decide their enable
sequence once, even if a callback changes the flag. Finally object `+0x10e0`
and `+0x10e4` receive the Cancel and OK embedded-control pointers.

The message-map getter `0x223f6730` returns `0x2240ede8`, based on getter
`0x223f5d40`. Local handlers are nonclient click `0x223f7240`, help, context menu
and cache-path change `0x400` for control `0x1ae8`. The nonclient handler consumes
12 stack bytes, but calls MFC ordinal 2379 (`Default`) with **no arguments**;
its callee ends in plain `ret`. Passing the handler's three arguments onward
corrupts the stack. The native suite explicitly sends `WM_NCLBUTTONDOWN` through
this map as well as exercising command dispatch.

`world_runtime.c` now rebuilds all three 60-slot vtables and all three message
maps, binds the new imports, propagates module handles to the booster factories,
and registers five dialogs. Shared native Cancel/PostNcDestroy wrappers serve
both priority and booster classes. The shared-font destructor runs after MFC
extension teardown on DLL detach, matching retail's DllMain/CRT exit order.
This `-nostdlib` DLL owns its callback locally; it does not put an unloadable
function pointer in the process-wide CRT exit table. Module deinit leaves the
font alive until actual DLL unload.

```sh
tools/ofs world-booster-init N=20000
tools/ofs world-booster-init N=2000 MODE=unwind
tools/ofs world-booster-ui
tools/ofs world-booster-native-breaks
tools/ofs worlduidiff-run
tools/ofs world-priority-ui
tools/ofs world-smoke
```

With seed `0x4a971b63`, the initializer made **20,000 normal comparisons** and
20,000 reference-side fixture checks. Its unwind run made **86,818 comparisons**,
including **84,818 real unwinds**, and 2,000 normal fixture checks. All matched.
The fixture compares complete object/descriptor/row/string state, ordered calls,
returns, shared-font bytes, constructor/destructor liveness and registered
cleanup. It covers empty/existing cache paths, failed skinning, initialized and
uninitialized font flags, descriptor changes, changing enable flags and seeded
neighbouring flag bytes. The font registration uses an independent `_onexit`
service fixture; registered destructors run separately after initializer unwind.

`worldboosteruidiff.c` uses the existing native application/HOST/GLOBAL, nested
Alerts, GDI capture and module-init fixtures, with an independent booster
validator and scripts. Sixteen cases cover both factory ids, empty/existing
paths, both active states and both cleanup strategies. Ten scripts cover initial
Cancel, edits with Return/OK and Escape/Cancel, all five error priorities with
repair, virtual validation/error, and invalid cache-path disable/repair.
The combo's focused child may have id `0x3e9`; the fixture checks that it belongs
to the intended combo. Error snapshots include real alert controls and pixels.
Full descriptor/row/text state, ordered callbacks, child metadata, focus, pixels
and automatic deleting-destruction are compared, with module ownership checked
for all class dispatch entries. Unload additionally probes the real SIMSUI font
destructor, requiring one module-owned shared-font destruction per DLL load.

The suite passed **320 paired pixel/state/callback comparisons**, **452
witnesses**, eight module-init comparisons and two full unload cycles. Baseline
images are `bin/world-diff/ui-images/booster-baseline-*.bmp`. All **18 new
mutations** were detected: 12 initializer and six native, bringing the booster
family to **49/49** across core, lifetimes, initialization and native UI. The
native colour mutant changed pixels while descriptor state, controls and
callbacks still matched. Other native mutations cover size limits, cache-path
dispatch, error focus, automatic deletion and shared-font cleanup. Faults,
timeouts and build errors do not count. Snapshotted inputs, mutant sources,
executables and difference logs are in `bin/world-diff/booster-native-breaks/`.

The existing area and priority suites also passed on the five-registration DLL:
**288** and **210** paired comparisons, respectively, with their full witnesses
and two unload cycles each. Runtime metadata regenerated identically in an
isolated directory, as do all seven generated World includes. All World code
retains snake_case and standard `<stdint.h>`
types, without `types.h`. Acceptance logs in `bin/world-diff/` are
`booster-init-normal.log`, `booster-init-unwind.log`, `booster-ui-acceptance.log`,
`booster-native-breaks-acceptance.log`, `booster-area-regression.log` and
`booster-priority-regression.log`.

A 75-second startup of the five-registration DLL passed in private copy
`bin/world-diff/smoke-game-koqll7ov`: **27/27 modules, 95 gauges**, matching
replacement bytes and no runtime errors. DLL SHA-256:
`67ac58c6b5d5f578ca2dc175e5d629df05a50e6da3a9b57df497f5bd19afa0f1`.
The final DLL's `.text`, `.data`, `.rdata` and `.rsrc` sections match the
native-tested DLL after the final comment-only rebuild. The startup log is
`bin/world-diff/booster-smoke-acceptance.log`; the active game was unchanged.
Selected area and priority colour mutations also passed again with the updated
mutation build inputs (`booster-area-mutation-regression.log` and
`booster-priority-mutation-regression.log`).

## Drive-search accepted slice

This slice implements FE's drive-search dialog `0x13080002`, factory
`0x223f1ac0`, template `0x6b0`. `world_search.c` implements its core handlers
behind an independent UI boundary. Its class, initialization and native UI now
have the acceptance below; it is the sixth registration in the partial DLL.

The owner is [FE's Scenery Library](fe.md#part-4--the-scenery-library-0x78-verified),
`src/fe/fe_library.c` and `tools/difftest/fesldiff.c`'s `world_browse` stand-in.
The descriptor embeds an area row at `+0x20`, with shown path `+0x24`, title
`+0x38`, layer `+0x4c` and active `+0x54`. Drive count, selection and packed
four-byte drive strings are at `+0x68`, `+0x6c` and `+0x70`; four button states
are at `+0x74..+0x80`. Owner callbacks take one descriptor pointer, `stdcall`;
their returns are ignored. No real FE filesystem or game callback executes in
this new harness, and the verified owner code/harness remains unchanged.

Recovered behavior:

- Add (`0x223fe270`), Add All (`0x223fe210`), active change (`0x223fe2d0`),
  Next (`0x223fe320`), Next Folder (`0x223fe370`) and Search (`0x223fe3c0`)
  first collect title and shown path, each with capacity `0x80`, reloading the
  descriptor between reads. Active change then stores the raw checkbox state
  from object `+0x1c70`, without boolean normalization. The other actions do
  not implicitly collect active, layer or drive selection.
- Add/Add All dispatch `+8`/`+0xc`, invoke the local validation helper and
  repopulate even after validation fails. Next/Next Folder dispatch `+0x14`/
  `+0x18` and repopulate. Search dispatches `+0x10`, repopulates, then posts
  message `0x5fa` to the current dialog HWND with the current title-edit HWND
  as wParam. This uses PostMessage, not SendMessage.
- The local helper `0x223fe760` invokes check (`+4`), reloads the descriptor,
  and reports the first nonzero status at `+0x20`, `+0x34`, `+0x48`, targeting
  object controls `+0x16c0`, `+0x1304`, `+0x1830`. It returns zero for any
  error, ignoring the error service's result; otherwise it returns one.
  This helper is not the class's inherited virtual validation slot.
- Populate (`0x223fe560`) uses SIMSUI title assignment for the shown path,
  MFC text assignment for title, maps layers 10..50 to combo indices 0..4
  and preserves selection for invalid layers. It passes active and the four
  button enables as raw 32-bit values. The drive list is reset and rebuilt
  from signed count `+0x68`, using four-byte entries and fresh descriptor
  loads at each iteration, before restoring drive selection. The final
  label/edit enables use one cached conjunction of `+0x74` and `+0x78`.
- Drive selection (`0x223fe430`) reloads the descriptor after CB_GETCURSEL;
  layer selection (`0x223fe470`, alias `0x223fe460`) caches its destination
  before that call and ignores indices outside 0..4.
- Cancel (`0x223fe4e0`) and the local OK command (`0x223fe500`) both write
  answer **zero**, then dispatch virtual close. The latter and validation
  call `0x223f99f0`, a bare `ret`; those no-effect calls are omitted in C.

The retired `gen_world_search.py` extracts the complete class graph for continuation:
18 embedded controls and DDX bindings, reverse destruction and matching MSVC
cleanup actions, terminated help map, 60-slot vtable and 13 message entries.
Constructor/destructor/deleting destructor/DDX/initializer are
`0x223fda90` / `0x223fdc10` / `0x223fdbf0` / `0x223fdd60` / `0x223fdec0`;
object size is `0x1e78`, vtable `0x22410320`, map `0x224101c8`, base-map getter
`0x223f5d40`. Local messages include six buttons `0x1aae..0x1ab3`, drive/layer
selection and close-up notifications, OK, help and context menu. The metadata
contains no machine code or resource payloads. Both committed includes were reproduced
byte-for-byte in an isolated directory. Extraction alone establishes a graph;
behavioral lifetime and native-dispatch acceptance follow below.

```sh
tools/ofs world-search-metadata
tools/ofs world-search-core N=20000
tools/ofs world-search-core N=2000 MODE=interrupt
tools/ofs world-search-breaks
```

With seed `0x4a971b63` and the reference hash above, `worldsearchdiff` made
**260,000 normal comparisons** and 260,000 independent reference-side fixture
checks. The interrupt run made **239,054 comparisons**, including **213,054
interrupted reference calls**, plus 26,000 normal fixture checks. All matched.
Thirteen operations include both layer entry points and both close handlers.
The fixture compares ordered calls, defined returns and every byte of the
`0x1e78`-byte object, two descriptors, strings, packed drives and guards.
It covers every error-status combination, ignored callback/error returns,
valid/invalid layers, negative/zero/positive drive counts, valid/invalid combo
indices, noncanonical checkbox/enables, descriptor swaps, changing enable
flags, changed HWNDs and vtable replacement. Its independent checks require
raw active collection, selection destinations, error priority/result, answer
zero before close and the search post. Core interruption escapes through a
vectored handler; these routines own no local exception cleanup.

All **22 deliberate mutations** produced actual `DIFFER` results with exit 1;
faults, build failures and timeouts do not count. They cover text capacities,
raw checkbox/enables, path-control assignment, layer mapping/range, drive
stride/count/selection, cached enable decisions, error priority/return,
action callbacks, missing validation, the posted message, descriptor caching
and answer zero. The existing area-core regression also passed **14,000
comparisons** and 14,000 fixture checks with zero differences.
Acceptance logs are `bin/world-diff/search-core-normal.log`,
`search-core-interrupt.log`, `search-core-breaks.log` and
`search-area-regression.log`. Mutant source, executables and actual difference
transcripts are in `bin/world-diff/search-breaks/`. The shared runner still
uses World's private Wine prefix and lock.

### Drive-search class and factory lifetime acceptance

`world_search_objects.c` implements constructor `0x223fda90`, destructor
`0x223fdc10`, scalar deleting destructor `0x223fdbf0`, factory `0x223f1ac0`,
DDX `0x223fdd60`, help/context `0x223fe520` / `0x223fe540` and shared
PostNcDestroy `0x223f3d30` as C routines. The 18 controls and bindings use the
extracted metadata above. The class vtable is installed only after all control
constructors succeed. Destruction leaves the incoming vtable in place; if a
control destructor throws, earlier controls and the base are still destroyed,
without retrying the failed control. The scalar deleting destructor frees
through UI delete only for flag bit 0 and after successful destruction.
PostNcDestroy invokes virtual deleting destruction with flag 1 for non-null
objects, and does nothing for null objects.

The single factory ignores its parent, allocates `0x1e78` bytes, constructs
with a null parent and stores the descriptor at `+0x10dc`. A null allocation
faults on that store at address `0x10dc`, matching retail. It reads the current
module after construction, stores it at `+0x80`, then transfers ownership before
Create. Failed Create displays `CSceneryAreaSearch::Create() failed\n` and
continues to Show(1). The returned HWND is read after Show. Failed partial
construction releases the allocation through `CSimsDialog::operator delete`,
whose calling convention and import differ from UI delete; Create/Show
exceptions do not release it through that construction cleanup.

The factory's typed `CException*` handler unwinds before calling the fatal
`SIMSUI_ExitCleanlyE` service boundary. The new fixture independently executes
retail's own catch metadata and real CRT frame handler, using
`_CxxThrowException` for direct, derived and virtual-base pointers, null
pointers, unrelated pointer types and incompatible const pointers. Matching
exceptions reach fatal dispatch with the adjusted pointer; other exceptions
propagate after cleanup. The fatal fixture terminates the comparison side;
it does not run SIMSUI's message box or CRT abort. Normal services, Create/Show,
DDX and WinHelp remain synthetic boundaries.

```sh
tools/ofs world-search-life N=20000
tools/ofs world-search-life N=2000 MODE=unwind
tools/ofs world-search-life N=2000 MODE=typed
tools/ofs world-search-life-breaks
tools/ofs world-search-core N=2000
```

With seed `0x4a971b63` and the reference hash above, nine lifetime operations
made **180,000 normal comparisons**, including 1,819 expected allocation
write faults and 178,181 successful-path fixture checks. Each exception suite
made **292,103 comparisons**: unwind includes **274,103 real unwinds**; typed
includes **246,689 propagated exceptions** and **27,414 fatal dispatches**.
Each also includes 182 expected allocation faults and 17,818 normal fixture
checks. All matched. The fixture compares the complete guarded `0x1e78`-byte
object, `0x84`-byte descriptor, exchange/help buffers, module state, deletion
counters, ordered calls and defined returns. Independent witnesses assert
control markers, call counts, final constructor vtable, base destruction,
flag-controlled deletion, factory result, context result and PostNcDestroy's
flag. Injection occurs at every reached external boundary with real RtlUnwind;
this is separate from the earlier core suite's vectored-handler interruption.

All **17 lifetime mutations** produced exit 1 with an actual `DIFFER`
transcript, bringing drive search to **39/39** across core and lifetimes.
They cover constructor vtable timing, destructor vtable preservation, missing
controls/base destruction, delete flags, allocator size, factory template and
parent, the post-Show handle, allocation cleanup service, failed-Create message,
typed catch cleanup, ownership transfer, DDX omission, help/context behavior
and PostNcDestroy's flag. Faults, timeouts and build failures do not count.
The final core regression also passed **26,000 comparisons** and 26,000
reference-side fixture checks with zero differences.

Acceptance logs are `bin/world-diff/search-life-normal.log`,
`search-life-unwind.log`, `search-life-typed.log`, `search-life-breaks.log` and
`search-life-core-regression.log`; mutant source, executables and actual
`DIFFER` transcripts are under `bin/world-diff/search-life-breaks/`.

### Drive-search initializer acceptance

`world_search_init.c` implements initializer `0x223fdec0` using the shared
control-setup boundary and a search-specific groupbox service. It ignores
base initialization's return, reloads the current vtable, then calls virtual
skinning at `+0xe4` with bitmap `0x14f`, the current resource module and flags
15. Failed skinning returns zero immediately. Successful initialization:

- Sets up the heading artwork and six buttons. OK uses font pair `+0x5a0` /
  `+0x610`, bitmap `0x132` and coordinates 0/0; Add All, Add, Next, Next
  Folder and Search use `+0x680` / `+0x6f0`, bitmap `0x137` and coordinates
  1/1, in that order. Resource-module loads remain fresh between calls.
- Initializes drive and layer labels/combos and selects index zero in each
  before population. The drive label uses font `+0x220`, the layer label
  `+0x370`; both combos use `+0x3e0`.
- Sets up static text, the checkbox, path display, groupbox and title edit.
  Checkbox setup dispatches its current vtable slot `+0xc4`, passing font
  `+0x4c0`, bitmap `0x139`, DIB `+0xff4`, palette `+0x7e8` and the current
  resource module. This is `CSimsCheckButton::Init` at SIMSUI `0x20473c20`;
  its exported signature and `ret 0x14` at `0x2047419a` confirm five arguments
  after `this`. The fixture supplies two distinguishable checkbox dispatches.
- Uses base font 2 and colors `0xffffff` / 0 / `0xff0000` for the title
  edit. EM_LIMITTEXT receives descriptor `+0x3c` minus one, preserving unsigned
  wraparound for zero capacity. The descriptor is loaded after edit setup.
- Disables the title label/edit, assigns heading text from the current
  descriptor `+0x1c`, then calls population, which may enable those controls
  again from the owner states. Success returns one. The class makes no
  explicit stores at `+0x84`, `+0x10e0` or `+0x10e4`.

There are no owned CString/font temporaries, shared font initialization or
local EH cleanup in this initializer. This milestone uses external-boundary
interruptions, separately from the preceding class/factory real-unwind suite.

```sh
tools/ofs world-search-init N=20000
tools/ofs world-search-init N=2000 MODE=interrupt
tools/ofs world-search-init-breaks
```

With seed `0x4a971b63` and the reference hash above, the normal suite made
**20,000 comparisons** and 20,000 independent reference-side fixture checks.
The interrupt suite made **67,523 comparisons**, including **65,523 interrupted
reference calls**, plus 2,000 normal fixture checks. All matched. The fixture
compares ordered calls, returns, every guarded object/descriptor/string/drive
byte, and resource-module state. It seeds failed/successful skinning, both
checkbox dispatches, extreme capacities, descriptor/vtable swaps, changing
resource modules and changing enable flags. Independent witnesses require six
buttons, two combos, six text setups, one checkbox/groupbox/edit setup, the
failed-skinning boundary, defined returns and preservation of the fields above.

All **24 initialization mutations** produced exit 1 with an actual `DIFFER`
transcript, bringing drive search to **63/63** across core, lifetimes and
initialization. Mutations cover failed skinning, cached skin vtables, artwork,
button count/order/coordinates/module reloads, fonts, combo labels/selections,
checkbox bitmap, groupbox binding, edit colors, title-limit arithmetic and
window, initial disabling, cached title descriptors, missing population,
extra object stores and return value. Faults, timeouts and build failures do
not count. The core and typed-lifetime regressions also passed **26,000** and
**292,103 comparisons**, respectively, with their full normal fixture checks;
the latter includes 246,689 propagated exceptions and 27,414 fatal dispatches.

Acceptance logs are `bin/world-diff/search-init-normal.log`,
`search-init-interrupt.log`, `search-init-breaks.log`,
`search-init-core-regression.log` and `search-init-life-regression.log`.
Mutant sources, independently compiled executables and actual difference
transcripts are under `bin/world-diff/search-init-breaks/`.

### Drive-search native acceptance

`world_runtime.c` binds the search class as the fourth 60-slot vtable and fourth
message map, registers factory `0x13080002` and propagates module handles to
its factory across attach/init/deinit. Shared inherited Cancel/PostNcDestroy
wrappers retain the earlier priority/booster dispatch. Build-only resources
continue to come from the reference image; no resource payload is tracked.

Native binding splits the path display's text getter from the title edit's
getter. Retail uses SIMSUI `CSimsText::GetWindowTextA` (IAT `0x22415700`) for
path and MFC ordinal 3873 (`0x22415598`) for title. Both had shared one
synthetic fixture previously. The search service now exposes `get_path`
separately so the native adapter binds each callee correctly. The SIMSUI getter
at `0x204819a0` can copy its cached full text after display fitting; its cached
branch ignores the requested capacity. The native fixture includes long paths
with a larger backing buffer to distinguish this from MFC's bounded getter.

`worldsearchuidiff.c` uses the existing real MFC/SIMSUI application setup,
HOST/GLOBAL services, nested Alerts and GDI capture. Independent FE-shaped
callbacks use a descriptor with its embedded area row and packed drive strings;
they log ordered callback inputs and change row text, position and enable flags
without using real FE files or game callbacks. Twenty cases cover all stored
layers, active states, independent button states, differing title limits,
drive selections and long paths. Seventeen scripts cover baseline, Return/OK,
Escape/Cancel, a real checkbox mouse click, both selection/close-up notification
types on both combos, Add/Add All/Next/Next Folder/Search and path/title/layer
errors with a combined-priority case. Add/Add All must repopulate after failed
validation. Both close commands must leave answer zero.

Retail exposes **three** layer choices in this template. Selecting index 4
therefore leaves the actual combo at its prior selection; the native scripts
use indices 0..2 and independently require count three. This does not change
the recovered core's 0..4 conversion, whose broader domain remains covered by
synthetic fixtures. The three-choice finding corrected an initial native
fixture assumption rather than changing World's behavior.

Search's posted `0x5fa` message is inspected before pumping: it must be queued
for the dialog, with the title HWND as wParam and zero lParam. Pumping must
focus the title edit. The fixture compares this queued-message witness as
well as normalized focus, full descriptors/text, callback order, child metadata,
real alert controls/pixels, window pixels and automatic deleting destruction.
It verifies ownership of the factory, local class slots and all 13 local
message handlers. The inherited import slots are shared MFC/SIMSUI code;
search's inherited validation/error slots must not be mistaken for local ones.

```sh
tools/ofs world-search-ui
tools/ofs world-search-native-breaks
tools/ofs worlduidiff-run
tools/ofs world-priority-ui
tools/ofs world-booster-ui
tools/ofs world-smoke
```

The search suite passed **680 paired pixel/state/callback comparisons**,
**1,160 witnesses**, eight module-init comparisons and two full unload cycles.
Reference images are `bin/world-diff/ui-images/search-baseline-*.bmp`.
All **13 native mutations** produced actual `SEARCH UI DIFFER` results with
exit 1, bringing drive search to **76/76** across core, lifetimes,
initialization and native UI. They cover edit color, title limit, active/next/
drive/layer-close-up dispatch, missing and synchronous posts, error priority,
automatic deletion, the path getter, answer zero and title enables. The color
mutation changed pixels while descriptor state, controls and callbacks still
matched. The getter mutation requires the long-path case: the tool runs twenty
cases for it and ten for the others. Its difference occurs at case 16, step 3,
with descriptor state differing while controls and callbacks still match.
Faults, timeouts and build failures do not count. Snapshotted input hashes,
sources, DLLs, harnesses and difference logs are in
`bin/world-diff/search-native-breaks/`. `search-native-breaks.log` aggregates
the initial run and the expanded long-path rerun; the original ten-case result
and rerun remain in `search-native-breaks-initial.log` and
`search-native-path-getter.log`.

The six-registration DLL also passed the existing **288 area**, **210
priority** and **320 booster** paired native comparisons, with their full
witnesses, module-init checks and two unload cycles each. Booster's shared-font
cleanup remains accepted. Selected area, priority and booster color mutations
were detected again with the expanded native build inputs.

After splitting the path getter service, search core again passed **260,000
normal comparisons**, **239,054 interrupt-suite comparisons** and all **22
core mutations**. Initializer and typed-lifetime regressions passed **67,523**
and **292,103 comparisons**, respectively, including their normal fixture
checks. The initializer includes 65,523 interrupted calls; the typed lifetime
run includes 246,689 propagated exceptions and 27,414 fatal dispatches.

Runtime/search metadata and build-only resource/anchor files were reproduced
byte-for-byte in an isolated directory. Logs are
`bin/world-diff/search-ui-acceptance.log`, `search-native-breaks.log`,
`search-area-regression.log`, `search-priority-regression.log`,
`search-booster-regression.log`, `search-native-core-normal.log`,
`search-native-core-interrupt.log`, `search-native-core-breaks.log`,
`search-native-init-regression.log` and `search-native-life-regression.log`.
Selected existing native mutation build inputs also include search source;
logs are `search-area-mutation-regression.log`,
`search-priority-mutation-regression.log` and
`search-booster-mutation-regression.log`.

A 75-second startup passed in private game copy
`bin/world-diff/smoke-game-8oraaxgf`: **27/27 modules, 95 gauges**, matching
replacement bytes and no runtime errors. The log is
`bin/world-diff/search-smoke-acceptance.log`; the active game was unchanged.
Final DLL SHA-256:
`b9ed65eff63cedc4c03ebe37f2b42b0cf8b258f0786e074907fde1a60b22eca2`.
The final comment-only rebuild's `.text`, `.data`, `.rdata` and `.rsrc`
sections are byte-identical to the native-tested DLL retained at
`bin/world-diff/search-native-tested.dll`.

The drive-search family is complete through this native milestone. The DLL is
still a partial replacement. Continue with a separately bounded remaining
family and its own owner contract and acceptance.

## Scenery-area list accepted slice

This slice implements the scenery-area list `0x13080001`, template `0x6b5`,
factory `0x223f12e0`. `world_list.c` implements its core routines and initializer
behind independent services. Its class, factory and native UI have the
acceptance below; it is the seventh registration in the partial DLL.

Its owner is [FE's Scenery Library](fe.md#part-4--the-scenery-library-0x78-verified),
`src/fe/fe_library.c` and `tools/difftest/fesldiff.c`'s `world_areas` stand-in.
The descriptor at object `+0x10dc` contains heading `+0x1c`, signed row count
`+0x20`, the 0x40-byte row array `+0x24` and selection `+0x28`. The callbacks
are `stdcall(descriptor)`: `+8` Add, `+0xc` Edit, `+0x10` Delete, `+0x14` Browse
and `+0x18` Priority. Their returns are ignored. The `+4` check/no-op callback
is not used by these World routines. The row's title, layer, active and
protected fields are `+0x18`, `+0x2c`, `+0x34` and `+0x3c`. FE and its verified
harness are unchanged; no real files or nested owner dialogs execute here.

Recovered core behavior:

- Collect (`0x223fa870`) gets LB_GETCURSEL from the control HWND at object
  `+0x1778` and reloads the descriptor before storing selection.
- Selection change (`0x223fac70`) collects, reads protection through that
  selection and caches one boolean for the Delete (`+0x1998`) and Edit
  (`+0x189c`) enables. A callback changing protection between enables does
  not change the second decision.
- Add (`0x223fabb0`), Priority (`0x223fabd0`), Edit (`0x223fac30`) and Browse
  (`0x223fac50`) invoke the owner then repopulate, without collecting first.
  Delete (`0x223fabf0`) collects before invoking the owner, then repopulates.
- Double-click (`0x223fad10`) calls LB_GETCURSEL but discards its return. It
  tests protection using the descriptor's old selection and invokes Edit
  only if that row is unprotected. It does not implicitly collect the new
  selection before that check or owner dispatch.
- OK (`0x223fab80`) collects, writes answer **one**, reloads the current
  vtable and closes. Cancel (`0x223faba0`) closes without changing the answer.
  There is no validation/check callback on either path.

Population `0x223fa8a0` constructs its CString first, assigns the heading,
saves the current UI selection, then resets the list. Each row becomes
`title<TAB>layer<TAB>001+` (or `-`), with one-based `%03d` position and raw
nonzero active state. The layer strings are extracted from retail's switch;
all five valid values 10..50 and every default entry are validated by the
generator. Descriptor/row accesses stay fresh across assignment and append
calls. Row stride is `0x40`; the row-count test is signed.

The scratch buffer survives iterations: an invalid later layer reuses the
preceding formatted index, and an invalid first layer reads indeterminate
stack text. The C local layout retains CString at `+0`, saved selection at
`+4` and 100-byte scratch at `+8`; this differs from the priority class's
adjacent locals. The fixture paints only the owned scratch through the CString
constructor and independently requires the first-invalid-layer witness.
No retail stack bytes are copied into source.

After population, a positive LB_GETCOUNT enables Add/Edit/Delete, stores the
saved selection (mapping exactly `-1` to zero), calls LB_SETCURSEL, then runs
selection change to refresh Edit/Delete protection. An empty list disables
those three buttons without writing descriptor selection. The CString is
destroyed on success and during real exception unwinding after construction;
it is marked dead before ordinary destruction and is not retried if that
service throws.

Selection and double-click do not range-check their row read. The differential
fixture supplies committed rows before/after the logical array so negative
and out-of-range selections can be observed safely, including 32-bit shift
wraparound for `-1`. This establishes those accesses within the fixture;
it does not claim acceptance of arbitrary invalid-address faults against real
owner allocations. Native empty-list/selection behavior remains to be tested.

Initializer `0x223fa5d0` calls base init, reloads the vtable and skins with
`0x14f`, the current resource module and flags 15. Failed skinning returns zero.
Success sets up the artwork; OK/Cancel buttons with `0x132` and coordinates
0/0; five action buttons with `0x137` and coordinates 1/1; list/heading/static
text; and tab stops `0x118` / `0x154`. The list uses font `+0x450` and its
label `+0x16a0` uses `+0x370`; other text uses `+0x220`. Resource modules are
loaded afresh for each button. It populates and returns one, without extra
base color-field or close-pointer stores.

The retired `gen_world_list.py` recovers the complete class graph as metadata: 14 embedded
controls and DDX bindings, their reverse destruction and MSVC cleanup actions,
terminated help map, 60-slot vtable and nine local message entries. Preferred
VAs are constructor `0x223fa260`, destructor `0x223fa3a0`, scalar deleting
destructor `0x223fa380`, DDX `0x223fa4b0`, help/context `0x223facd0` /
`0x223facf0`, vtable `0x2240f750`, message map `0x2240f658` and base-map getter
`0x223f5d40`. Object size is `0x1c8c`. Message entries cover the five action
buttons `0x1aa3..0x1aa7`, list `0x1b16` selection/double-click, help and context
menu. PostNcDestroy is shared `0x223f3d30`; virtual OK/Cancel are the routines
above, while validation/error remain inherited imports. Metadata extraction alone establishes the graph; behavioral lifetime and
native acceptance follow below. Both includes were reproduced
byte-for-byte in an isolated directory and contain no code/resource payloads.

```sh
tools/ofs world-list-metadata
tools/ofs world-list-core N=20000
tools/ofs world-list-core N=2000 MODE=unwind
tools/ofs world-list-breaks
```

With seed `0x4a971b63` and the reference hash above, the normal run made
**240,000 comparisons** and 240,000 independent reference-side fixture checks.
The unwind run made **521,948 comparisons**, including **497,948 real
unwinds**, plus 24,000 normal fixture checks. All matched. Twelve operations
cover initialization, population, collection, protection, all five owner
actions, double-click, OK and Cancel. The suite compares ordered calls,
defined returns, the complete guarded `0x1c8c`-byte object, two descriptors,
padded rows, title buffers, simulated list state, callback counters,
resource-module state and CString liveness. Scenarios include negative/empty/
positive counts, divergent UI/descriptor selections, protected rows, all valid
and invalid layer paths, raw noncanonical active state, descriptor/vtable
swaps and changing protection/resource modules at external boundaries. Retail
retains its MSVC frame handler; the harness unwinds with real RtlUnwind rather
than escaping through a vectored handler. This accepts CString cleanup in the
core call chains; the separate embedded-control/factory lifetime suite follows
below.

All **31 deliberate core/initializer mutations** produced exit 1 with an
actual `LIST DIFFER` transcript. They cover CString unwind cleanup, heading
assignment, reset/selection handling, row count/stride, formatting/capacity,
descriptor reloads, invalid-layer scratch reuse, raw active flags, button
enables, cached protection, OK/Cancel answers, close-vtable reload, owner
callback choice, Delete collection, double-click's stale selection/protection,
skin vtable/result, module reloads, artwork, button setup, list font and tabs.
Each mutant is independently compiled and run with 1,024 scenarios in unwind
mode; build failures, faults and timeouts do not count. The existing search
core regression also passed **26,000 comparisons** and 26,000 fixture checks
with zero differences.

Acceptance logs are `bin/world-diff/list-core-normal.log`,
`list-core-unwind.log`, `list-core-breaks.log` and `list-search-regression.log`.
Mutant source, executables and actual difference transcripts are under
`bin/world-diff/list-breaks/`. The World runner retains its private Wine prefix
and lock; existing native registration/build inputs are unchanged.

### Scenery-area list class/factory lifetime acceptance

`world_list_objects.c` implements the constructor, destructor, scalar deleting
destructor, factory, DDX, help/context and PostNcDestroy using the extracted
14-control graph. Scalar deleting destruction is named
`fs98_world_list_scalar_delete`, keeping it separate from the existing core
Delete action. Construction installs the class vtable only after every
embedded constructor succeeds. Destruction retains the incoming vtable;
remaining controls and the base still receive cleanup if a destructor throws,
without retrying the failed control. UI delete runs only for flag bit 0 and
after successful destruction. PostNcDestroy ignores null objects and otherwise
dispatches virtual deleting destruction with flag 1.

The factory ignores its parent, allocates `0x1c8c`, constructs with null parent,
stores descriptor `+0x10dc`, then reads/stores the current module at `+0x80`.
A null allocation faults on the descriptor store at address `0x10dc`.
Ownership transfers before Create. Failed Create displays
`CSceneryAreas::Create() failed\n` and continues to Show(1); the returned HWND
is read afterwards. Partial construction releases through the dialog delete
operator, whose import/convention differs from UI delete. Exceptions after
ownership transfer do not invoke that construction cleanup.

Retail's typed `CException*` handler unwinds first, frees a partial construction
if needed, then calls the fatal `SIMSUI_ExitCleanlyE` boundary. The test uses
real `_CxxThrowException` with direct, derived and virtual-base pointers, null
pointers, unrelated pointer types and incompatible const pointers. Matching
pointers reach fatal dispatch after conversion/cleanup; other exceptions
propagate. The fixture ends that comparison side instead of invoking SIMSUI's
message box or CRT abort. Embedded controls, Create/Show, DDX and WinHelp remain
independent service fixtures in this suite; native control acceptance is below.

```sh
tools/ofs world-list-life N=20000
tools/ofs world-list-life N=2000 MODE=unwind
tools/ofs world-list-life N=2000 MODE=typed
tools/ofs world-list-life-breaks
```

With seed `0x4a971b63` and the reference hash above, nine operations made
**180,000 normal comparisons**, including 1,819 expected allocation write
faults and 178,181 normal fixture checks. Each exceptional suite made
**236,859 comparisons**: unwind includes **218,859 real unwinds**, while typed
includes **196,297 propagated exceptions** and **22,562 fatal dispatches**.
Each also includes 182 expected allocation faults and 17,818 normal fixture
checks. All matched. The fixture compares the complete guarded `0x1c8c`-byte
object, 0x30-byte descriptor, exchange/help buffers, module state, deletion
counters, ordered calls and defined returns. Independent witnesses check
control markers, call counts, constructor vtable, base destruction, deletion
flags, factory result, context result and null/non-null PostNcDestroy.

All **20 lifetime mutations** produced actual differences with exit 1, bringing
core/initialization/lifetimes to **51/51**. Besides the earlier lifetime
boundaries, these specifically test destruction order, retrying a failed child
and freeing before typed-catch unwind. Faults, timeouts and build failures do
not count. Logs are `bin/world-diff/list-life-normal.log`,
`list-life-unwind.log`, `list-life-typed.log`, `list-life-breaks.log` and
`list-life-core-regression.log`; mutant sources, executables and differences
are in `bin/world-diff/list-life-breaks/`. The core/init regression again passed
**521,948 comparisons**, including 497,948 real unwinds, with 24,000 normal
fixture checks.

### Scenery-area list native acceptance

`world_runtime.c` now rebuilds five 60-slot vtables and five message maps,
binds the list services and registers factory `0x13080001`, bringing the partial
DLL to seven registrations. Module handles are propagated to the new factory
on attach/init/deinit. `world_list.c` uses real CString assignment/append,
CSimsListBox initialization and tab-stop services; existing shared bindings
continue to serve the previously accepted classes.

`worldlistuidiff.c` uses actual MFC/SIMSUI controls and an independent FE-shaped
owner. Twenty-one cases cover empty through six-row lists, all five valid
layers, active states, protected-first, mixed-protection and all-protected
rows, and initial descriptor selections that differ from the initial UI.
Twelve scripts cover baseline, Return/OK, Escape/Cancel, protected selection,
Add/Edit/Delete/Browse/Priority, double-click, stale double-click selection and
stale Delete selection. Native fixtures use committed rows before/after the
logical array to observe retail's unchecked protection read when removing the
last selected item leaves LB_GETCURSEL at `-1`. This preserves the access;
it is not a claim about faults from arbitrary owner addresses.

Owner callbacks open actual nested World dialogs: Add/Edit use the accepted
area factories, Priority uses its dialog and move/check callbacks, and Browse
uses drive search with an independent Add callback. No real FE files or game
placement callbacks execute. Each child is inspected for import/local-dispatch
ownership and compared through child metadata, pixels and callback logs, then
closed. Area objects receive caller-owned scalar deletion; priority/search
use their automatic deletion. Parent list population, disabled controls,
ordered rows/active markers, callback selections, full descriptor/row/text
state, nested descriptor state and automatic parent destruction are compared.
The suite verifies ownership of the factory, local class slots and all nine
message handlers, plus module init, double deinit and repeated unloads.

Independent witnesses require initial UI selection zero for nonempty lists,
Edit/Delete protection, disabled Add on empty lists, callback choices, list
counts, double-click's stale descriptor protection, Delete's fresh selection,
OK answer one and Cancel preserving a nonzero seeded answer. Pixel comparisons
include parent and child windows. Invalid first-layer scratch remains a
separately painted core fixture; native inputs use defined layer text.

```sh
tools/ofs world-list-ui
tools/ofs world-list-native-breaks
tools/ofs worlduidiff-run
tools/ofs world-priority-ui
tools/ofs world-booster-ui
tools/ofs world-search-ui
tools/ofs world-smoke
```

The suite passed **504 paired parent/child pixel/state/callback comparisons**,
**2,180 witnesses**, eight module-init comparisons and two full unload cycles.
Baselines are `bin/world-diff/ui-images/list-baseline-*.bmp`. The embedded
control is `CSimsListBox` (constructor/import `0x22415720`, initializer
`0x22415718`); its final text column uses `+`/`-` status markers rather than
an interactive checkbox. The native cases compare both row text and pixels.

All **13 native mutations** produced exit 1 with actual `LIST UI DIFFER`
transcripts, bringing this family to **64/64** across core/init, lifetimes
and native UI. They cover column tabs, row numbering, active markers,
protection, OK/Cancel answers, Delete collection, Add/Edit dispatch,
double-click dispatch/stale selection, automatic deletion and empty-list Add
enabling. The tab mutation changed pixels while descriptor state, controls
and callbacks still matched. Faults, timeouts and build failures do not count.
Inputs, hashes, independently compiled DLLs/harnesses and actual difference
logs are retained under `bin/world-diff/list-native-breaks/`.

The seven-registration DLL passed the existing **288 area**, **210 priority**,
**320 booster** and **680 drive-search** paired comparisons, totaling **1,498**,
with their full witnesses/module-init checks and two unload cycles each.
Booster's shared-font cleanup on unload still passes. Selected existing area,
priority, booster and search color mutations were detected with the expanded
native build inputs.

Generated runtime/list metadata and build-only resource/anchor files were reproduced
byte-for-byte in an isolated directory. Acceptance logs are
`bin/world-diff/list-ui-acceptance.log`, `list-native-breaks.log`,
`list-area-regression.log`, `list-priority-regression.log`,
`list-booster-regression.log` and `list-search-ui-regression.log`.
Selected existing color-mutation logs are `list-area-mutation-regression.log`,
`list-priority-mutation-regression.log`, `list-booster-mutation-regression.log`
and `list-search-mutation-regression.log`. Mutation build inputs include both
new list source files.

A 75-second startup passed in private copy
`bin/world-diff/smoke-game-vxa1d47d`: **27/27 modules, 95 gauges**, matching
replacement bytes and no runtime errors. The log is
`bin/world-diff/list-smoke-acceptance.log`; the active game was unchanged.
Final DLL SHA-256:
`101a33d8d925385001be48f45a3d6af711ccd0c67d60133389bcdb310674bec0`.
Its `.text`, `.data`, `.rdata` and `.rsrc` sections match the native-tested DLL
retained as `bin/world-diff/list-native-tested.dll` after the final comment-only
rebuild.

The scenery-area list is complete through native acceptance. The DLL remains
a partial replacement; continue with a separately bounded remaining family.

## Booster/cache list accepted slice

`world_cache.c` and `world_cache_objects.c` implement registry `0x13080006`,
factory `0x223f16b0`, template `0x6ae` and class `CPerformanceBoosters`.
The retired `gen_world_cache.py` extracts 15 embedded controls and DDX bindings, reverse
destruction, the MSVC cleanup graph, terminated help map, 60-slot vtable and
seven message entries. The constructor is `0x223f91c0`, destructor
`0x223f9310`, scalar deleting destructor `0x223f92f0`, DDX `0x223f9430`,
initializer `0x223f9560`, vtable `0x2240f338` and message map `0x2240f270`.
The base-map getter is `0x223f5d40`. The object is `0x1d00` bytes; descriptor
is `+0x10dc`, local accept/cancel result `+0x1cfc`, list control `+0x18c4`
and its HWND `+0x18e4`. The title field at descriptor `+0x18` is not read by
these routines. Owner callbacks are `stdcall(descriptor)`.

Recovered behavior:

- Collect (`0x223f99f0`) is empty. Check (`0x223f9c20`) directly calls owner
  `+4` and returns its result. Validate (`0x223f9c00`) gets the UI selection,
  discards it and returns zero. These helpers are direct calls, separate from
  inherited virtual validation/error slots.
- OK (`0x223f97d0`) writes local result 1, calls Collect and Check, and calls
  Validate only when Check returns nonzero. It then writes descriptor answer
  1 and closes through the freshly loaded vtable. Even nonzero Check cannot
  prevent closing because Validate always returns zero. OK does not collect
  selection or active flags. Cancel (`0x223f9810`) loads the close vtable,
  writes local result 2 and closes, preserving the descriptor answer.
- Selection (`0x223f9930`) saves LB_GETCURSEL, then updates source (`+0x18`),
  cache path (`+4`) and description (`+0x40`) detail text. Each title call
  reloads descriptor/rows while retaining the saved index. Only afterwards
  does it store selection at descriptor `+0x20`. There is no range check.
- Add (`0x223f9830`) calls owner `+8` then populates. Flush (`0x223f9910`)
  calls owner `+0x14` then populates; World performs no filesystem work.
- Edit (`0x223f98c0`) and Delete (`0x223f9850`) save UI selection, call owner
  `+0xc` / `+0x10` with the **old descriptor selection**, and populate. Delete
  decrements the saved index exactly when new LB_GETCOUNT equals that index.
  Both set UI selection and then descriptor selection to the saved/adjusted
  index. They do not refresh details again. Delete can therefore leave the
  deleted row's detail text visible after selection moves to its predecessor.

Populate (`0x223f9a00`) constructs CString, resets the list and adds each
`name<TAB>marker` row. The name is row `+0x2c`; **only active `+0x54 == 1`**
produces `+`, with all other values producing `-`. Descriptor/row reads stay
fresh across external calls and the row-count loop is signed. After the loop,
exactly zero count selects the descriptor index, clears three detail texts
with null pointers, focuses the list and enables Add/Flush while disabling
Edit/Delete. Any nonzero count, including negative, selects the descriptor
index, reads its details, focuses the list and enables all four buttons.
It does not normalize selection or store a new one. CString is destroyed on
success and real exception unwind; destruction is marked dead before the
ordinary call so a throwing destructor is not retried.

The embedded list is `CSimsListBox`, not a checkbox control: status is text,
with no checkbox/toggle handler. Double-click also has no local handler and
does not open Edit. The seven entries cover four buttons `0x1a9d..0x1aa0`,
list `0x1b10` selection, help and context menu. Initializer uses skin `0x14f`,
art `0xf831`, two `0x132` OK/Cancel buttons and four `0x137` action buttons.
It initializes the list with font `+0x450` and heading `+0x15b4`, its heading
with font `+0x370`, the group/text with `+0x220`, and a single tab stop 250.
It reloads the resource module for every button, then populates and returns 1;
skin failure returns zero.

The constructor installs the class vtable only after all embedded constructors
succeed. Destruction retains the incoming vtable and unwinds remaining earlier
controls/base if a destructor throws, without retrying the failed control.
Deleting destruction uses UI delete only for flag bit 0 after success.
PostNcDestroy dispatches virtual deleting destruction with flag 1 for non-null
objects. Factory ignores parent, allocates `0x1d00`, constructs with null
parent, stores descriptor/module and transfers ownership before Create.
Failed Create displays `CPerformanceBoosters::Create() failed\n` then still
shows the window and returns its post-Show HWND. Null allocation faults on a
write at `0x10dc`. Partial construction cleanup uses dialog delete, distinct
from UI delete. Typed `CException*` catches perform real unwind before fatal
`SIMSUI_ExitCleanlyE` dispatch; unrelated/incompatible exceptions propagate.
The fatal fixture records that boundary instead of executing its abort.

```sh
tools/ofs world-cache-metadata
tools/ofs world-cache-core N=20000
tools/ofs world-cache-core N=2000 MODE=unwind
tools/ofs world-cache-breaks
tools/ofs world-cache-life N=20000
tools/ofs world-cache-life N=2000 MODE=unwind
tools/ofs world-cache-life N=2000 MODE=typed
tools/ofs world-cache-life-breaks
tools/ofs world-cache-ui
tools/ofs world-cache-native-breaks
```

Using seed `0x4a971b63` and the reference SHA-256 recorded above, the 12-operation
core/init suite passed **240,000 normal comparisons** and independent fixture
checks. Its unwind run passed **337,392 comparisons**, including **313,392 real
unwinds**, plus 24,000 normal fixture checks. It compares ordered calls, defined
returns, full guarded object, two descriptors, padded independent cache rows,
four string fields, simulated list state, callback counters, resource modules
and CString liveness. Cases cover negative/empty/positive counts, divergent UI
and descriptor selections, active 0/1/2/high-bit values, descriptor/vtable/module
swaps at service boundaries, both check outcomes and interrupted call chains.
Padded committed rows cover the observed unchecked reads, including `-1`;
this is not acceptance of arbitrary invalid owner-address faults.

The nine-operation lifetime suite passed **180,000 normal comparisons**, with
1,819 expected allocation write faults and 178,181 independent fixture checks.
Both exceptional suites passed **250,537 comparisons** and 182 expected
allocation faults, with 17,818 normal fixture checks each. Unwind mode includes
**232,537 real unwinds**. Typed mode includes **208,762 propagated exceptions**
and **23,775 fatal dispatches**, covering direct, derived, virtual-base and null
exception pointers, unrelated types and incompatible const pointers. Full
objects, descriptor/exchange/help buffers, module state, deletion counters,
ordered calls and returns match. Construction markers, deletion flags, call
counts, vtable timing, factory results and PostNcDestroy have independent
witnesses. All **29 core/init** and **20 lifetime mutations** produced exit 1
with actual difference transcripts; faults, timeouts and build failures do not
count. Sources, executables and logs are retained in `bin/world-diff/cache-breaks/`
and `cache-life-breaks/`.

Native runtime builds six class vtables/maps and registers eight factories.
`worldcacheuidiff.c` uses real MFC/SIMSUI controls and its own FE-shaped owner.
Twenty-eight cases cover zero through six rows, four active-state patterns,
initial descriptor selection at the last row and padded detail rows. Twelve
scripts cover baseline, keyboard Return/Escape, selection, nested Add/Edit,
Delete, Flush, double-click with no Edit, stale descriptor selection for
Edit/Delete, and OK after changing UI selection without a notification.
Add/Edit open actual accepted booster editors, edit controls, invoke an
independent validator and close with automatic child deletion. Parent/child
control metadata, pixels, callbacks and complete descriptor/row/text state
are compared. Factory, local vtable and all seven message-handler ownership
are checked so native calls cannot fall back to retail implementation code.
Parent local result and automatic deletion are also compared.

The native suite passed **672 paired pixel/state/callback comparisons**,
**2,840 witnesses**, eight module-init comparisons and two full unload cycles.
Baseline images are `bin/world-diff/ui-images/cache-baseline-*.bmp`.
All **14 native mutations** produced exit 1 with actual `CACHE UI DIFFER`
transcripts, bringing this slice to **63/63 deliberate breaks** across the
three suites. Native mutations cover tabs, markers, exact active equality,
accept selection/result/answer, Cancel answer, Delete adjustment, Add/Edit/Flush
and selection dispatch, automatic deletion and empty-list Edit enabling.
Inputs/hashes, independently compiled DLLs/harnesses and difference logs are
under `bin/world-diff/cache-native-breaks/`.

Acceptance logs are `bin/world-diff/cache-core-normal.log`,
`cache-core-unwind.log`, `cache-core-breaks.log`, `cache-life-normal.log`,
`cache-life-unwind.log`, `cache-life-typed.log`, `cache-life-breaks.log`,
`cache-ui-acceptance.log` and `cache-native-breaks.log`. The runner retains
WORLD's private Wine prefix and lock. No real FE file callbacks execute.

The eight-registration DLL also passed **288 area**, **210 priority**,
**320 booster**, **680 drive-search** and **504 scenery-area-list** native
comparisons, totaling **2,002**, with their witnesses/module-init checks and
two unload cycles per suite. Generated cache/runtime
metadata and build-only resource/anchor files were reproduced byte-for-byte in an
isolated directory; the retail dialog registry inventory is unchanged.
All existing World native mutation build lists include the cache sources.
Selected existing area, priority, booster and search color mutations and the
area-list tab mutation also produced actual differences with the expanded
build. Regression logs are `bin/world-diff/cache-area-regression.log`,
`cache-priority-regression.log`, `cache-booster-regression.log`,
`cache-search-regression.log` and `cache-list-regression.log`; corresponding
mutation logs use `cache-<family>-mutation-regression.log`.

A 75-second startup passed in private copy
`bin/world-diff/smoke-game-lwba0okj`: **27/27 modules, 95 gauges**, matching
replacement bytes and no runtime errors. The log is
`bin/world-diff/cache-smoke-acceptance.log`; the active game was unchanged.
Final DLL SHA-256:
`0066518f21c00770af813ac09af24f382528881095ed15e1dc165572b5f1759d`.
The native-tested DLL is retained as `bin/world-diff/cache-native-tested.dll`;
it is byte-identical to the final and startup-tested artifact.

The booster/cache list is complete through native acceptance. That milestone
produced a partial World replacement with eight accepted registrations.

## World-files container accepted slice

The ninth accepted registration is **`0x1306`**, factory **`0x223f1440`**,
template **`0x6b6`**. `world_files.c` implements core/initialization and
`world_files_objects.c` implements class/factory lifetimes. Its independent
owner fixtures follow FE's established `.data+0x2e28` block: answer `+0`,
`stdcall(descriptor)` callbacks `+4` Check/no-op, `+8` Edit Areas and `+0xc`
Edit Caches, signed count `+0x10`, rows `+0x14` and selection `+0x18`.
Rows are `0x40` bytes: raw enable flag `+0`, path `+8`, title `+0x1c` and
second title/description `+0x30`. No real FE file/placement callbacks execute.

The retired `gen_world_files.py` extracts the nine-control constructor/destructor graph,
MSVC cleanup actions, nine DDX bindings, terminated help map, 60-slot vtable
and six message entries. Constructor `0x223fd420`, destructor `0x223fd520`,
scalar deleting destructor `0x223fd500`, DDX `0x223fd600`, initializer
`0x223fd6c0`, vtable `0x22410040` and message map `0x2240ff90` are now rebuilt.
The object is `0x1828` bytes, descriptor `+0x10dc`, local result `+0x1824`,
list control `+0x152c` and its HWND `+0x154c`. The base-map getter remains
`0x223f5d40`; PostNcDestroy uses the shared virtual deleting-destruction path.

Recovered behavior:

- Populate (`0x223fd930`) captures count and descriptor selection before any
  external call, appends that many titles without resetting the list, sets
  UI selection to the saved index, reads its description and updates the
  two buttons. Count is signed and stays fixed across descriptor changes;
  descriptor/row pointers stay fresh between appends and the detail call.
  Calling Populate twice therefore appends duplicates. Negative/zero counts
  append nothing but still select and read the detail row.
- Selection (`0x223fda10`) reads UI selection, updates the description,
  reloads the descriptor and stores the saved index, then updates enables.
  Enable (`0x223fd9c0`) independently reloads descriptor, selection and rows
  before each button call. It passes the row flag unchanged, including 2 and
  high-bit values. This differs from the scenery-area list's cached boolean.
- Edit Areas (`0x223fd870`) and Edit Caches (`0x223fd880`) invoke owner `+8`
  and `+0xc`, respectively, with no implicit selection collection or refresh.
  The callbacks see the descriptor's old selection even when UI selection
  differs. Owner changes to row strings do not update displayed text.
- OK (`0x223fd8b0`) writes local result 1, executes the empty shared Collect,
  invokes owner Check and conditionally calls the empty zero-return validator
  `0x223f3720`. It writes answer 1 and closes through a freshly loaded vtable,
  with no validation error or selection collection. Cancel (`0x223fd890`)
  retains the close vtable, writes local result 2 and preserves the answer.
- Background erase (`0x223fda60`, WM_ERASEBKGND) posts WM_SETFOCUS to the
  list before calling imported `CSimsDialog::OnEraseBkgnd`, returning that
  handler's result. Its native fixture supplies a real device context.
  Double-click has no local action handler.

The initializer calls base init, reloads the skin vtable and uses `0x14f`, the
current resource module and flags 15. Failed skin returns zero. Success sets
up art `0xf831`, two `0x132` OK/Cancel buttons, two `0x137` action buttons,
heading font `+0x370`, list font `+0x450` and group/detail font `+0x220`, then
populates and returns 1. Button resource modules are reloaded individually.
There are no CString lifetimes, numeric controls, tab stops or active toggles
in this class. Its six messages cover the two action buttons `0x1aab/0x1aac`,
list `0x1b11` selection, erase, help and context menu.

Constructor installs its vtable only after all nine controls succeed.
Destruction preserves the incoming vtable and cleans earlier controls/base
when a child destructor throws, without retrying the failed child. Scalar
delete releases only for flag bit 0 after successful destruction.
Factory ignores parent, allocates `0x1828`, constructs with null parent,
stores descriptor/module and transfers ownership before Create. It ignores
Create's result: **no failure message**, then Show(1) and post-Show HWND return.
Null allocation faults on a write at `0x10dc`. Partial construction uses
dialog delete, distinct from UI delete; typed `CException*` conversion/catch
runs real unwind before the fatal service boundary. Unrelated/incompatible
exceptions propagate. The fixture terminates that comparison side at fatal
dispatch instead of displaying the real SIMSUI error and aborting the process.

```sh
tools/ofs world-files-metadata
tools/ofs world-files-core N=20000
tools/ofs world-files-core N=2000 MODE=unwind
tools/ofs world-files-breaks
tools/ofs world-files-life N=20000
tools/ofs world-files-life N=2000 MODE=unwind
tools/ofs world-files-life N=2000 MODE=typed
tools/ofs world-files-life-breaks
tools/ofs world-files-ui
tools/ofs world-files-native-breaks
```

The reference SHA-256 is recorded above; seed is `0x4a971b63`.
The twelve-operation core/init suite passed **240,000 normal comparisons**
and independent fixture checks. Unwind mode passed **94,826 comparisons**,
including **70,826 real unwinds**, and 24,000 normal fixture checks. It compares
ordered calls, defined returns, the guarded whole object, two descriptors,
padded independent rows/text buffers, list state, callback counters and
resource-module state. Cases include negative/empty/positive counts,
UI/descriptor selection divergence, raw enable flags, descriptor/vtable/module
swaps and changing flags between enables. Explicit witnesses check appending
without reset, unchanged population selection, direct callback counts,
collection/validation no-ops, erase result, selection and accept/cancel.

Lifetime acceptance passed **180,000 normal comparisons**, with 1,819 expected
allocation write faults and 178,181 independent fixture checks. Both exceptional
modes passed **166,818 comparisons**, 182 expected allocation faults and 17,818
normal fixture checks each. Unwind mode includes **148,818 real unwinds**;
typed mode includes **132,928 propagated exceptions** and **15,890 fatal
dispatches**. It covers direct/derived/virtual-base/null exception pointers,
unrelated types and incompatible const pointers, all controls/DDX/help data,
module mutation, ownership transfer, failure paths and automatic deletion.

`worldfilesuidiff.c` uses actual MFC/SIMSUI controls and independent FE-shaped
owners. Twenty-eight cases cover zero through six logical rows, four enable
flag patterns and last-row initial selection. Twelve scripts cover baseline,
Return/Escape, first/last selection, both nested editors, erase, double-click
with no action, stale descriptor selection for both owner callbacks, and OK
with UI selection changed without notification. Edit Areas opens the accepted
scenery-area list and exercises selection/Add; Edit Caches opens the accepted
cache list and exercises Flush. Child callbacks remain independent fixtures.
Parent/child pixels, metadata, ordered callbacks and complete descriptor/row/
text state match. Both child and parent automatic deletion are counted.
Factory, local class slots and all six message handlers must belong to the
module under test, preventing fallback into retail implementation code.

The native suite passed **672 pixel/state/callback pairs**, **2,868 witnesses**,
eight module-init comparisons and two complete unload cycles. Baselines are
`bin/world-diff/ui-images/files-baseline-*.bmp`. Padded committed rows permit
the unchecked `-1`/out-of-range reads to be observed safely, including empty
lists; this does not accept arbitrary invalid owner allocations or establish
that retail tolerates a null row array on an empty list.

All **26 core/init**, **19 lifetime** and **11 native mutations** produced
exit 1 with actual difference transcripts: **56/56 detected**. Core breaks
include missing append/reset behavior, cached count, row/index/detail fields,
raw enable flags and reloading, selection ordering, callback refresh/choice,
accept/cancel/check state, erase message/return and initializer bindings.
Lifetime breaks cover control/vtable timing, cleanup order, typed catches,
allocation/template/parent/handle/ownership, deletion flags, DDX, help and
PostNcDestroy. Native breaks cover list font, accept collection/result/answer,
Cancel answer, area/cache/selection dispatch, automatic deletion, callback
refresh and button polarity. Build failures, faults and timeouts do not count.
Sources, executables, input hashes and actual difference transcripts are in
`bin/world-diff/files-breaks/`, `files-life-breaks/` and `files-native-breaks/`.

Acceptance logs are `bin/world-diff/files-core-normal.log`,
`files-core-unwind.log`, `files-core-breaks.log`, `files-life-normal.log`,
`files-life-unwind.log`, `files-life-typed.log`, `files-life-breaks.log`,
`files-ui-acceptance.log` and `files-native-breaks.log`. Generated includes
contain ABI metadata only. Metadata for the files class and runtime, plus
build-only resource/anchor outputs, were reproduced byte-for-byte in an isolated directory;
the retail registry inventory is unchanged. All existing World native
mutation build inputs include the new files source units.

The nine-registration DLL passed **288 area**, **210 priority**, **320 booster**,
**680 drive-search**, **504 scenery-area-list** and **672 booster/cache-list**
paired comparisons, totaling **2,674**, with their witnesses/module-init checks
and two unload cycles per suite. Selected area/priority/booster/search color
mutations and area/cache list tab mutations produced actual differences with
the expanded native builds. Logs are `bin/world-diff/files-<family>-regression.log`
and `files-<family>-mutation-regression.log`, with family `area`, `priority`,
`booster`, `search`, `list` or `cache`.

A 75-second startup passed in private copy
`bin/world-diff/smoke-game-iapym8g4`: **27/27 modules, 95 gauges**, matching
replacement bytes and no runtime errors. Its log is
`bin/world-diff/files-smoke-acceptance.log`; the active game was unchanged.
Final DLL SHA-256:
`aab7b831d973dbe40ae8c93925378eee85b4ff079cee2b7604795a82e2768cae`.
The final DLL, `bin/world-diff/files-native-tested.dll` and the startup-tested
copy are byte-identical.

The world-files container is complete through native acceptance. That milestone
produced a partial World replacement with nine accepted registrations.

## Exact-position accepted slice

The tenth registration is **`0x1308`**, template **`0x70c`**, factory
**`0x223f1c60`**, retail class `CGoToCoordinates` ("Go To Exact Location").
`world_position.c` implements text exchanges, initialization, validation/error
ordering, notifications and owner dispatch. `world_position_objects.c` rebuilds
its class and factory lifetimes. The owner is FACIL, block `.data+0x158`;
`src/facil/facil.c` and `facildiff.c`'s `world_position` remain unchanged.
Callbacks are `stdcall(descriptor)`: `+4` validate, `+8` apply, `+0xc` copy
Aircraft to Tower (revert), `+0x10` Select Flight/reload and `+0x14` Facilities.
The fixture never runs real aircraft-placement, MAIN or filesystem callbacks.

The eight text records have status at the offset below, buffer pointer `+4`,
capacity `+8`, minimum/maximum pointers `+0xc/+0x10`, and (where used) change
flag `+0x14`. Answer is `+0`; descriptor `+0x18` gates Select Flight.

| Field | Status offset | Control id | Snapshot offset |
| --- | --- | --- | --- |
| Aircraft latitude | `0x64` | `0x119c` | `0x1145` |
| Aircraft longitude | `0x7c` | `0x11a3` | `0x11aa` |
| Aircraft altitude | `0x94` | `0x11a4` | `0x10e0` |
| Heading | `0xac` | `0x119f` | `0x120f` |
| Airspeed | `0xc0` | `0x119e` | `0x1274` |
| Tower latitude | `0x20` | `0x11a1` | `0x133e` |
| Tower longitude | `0x38` | `0x11a2` | `0x13a3` |
| Tower altitude | `0x50` | `0x119d` | `0x12d9` |

WORLD performs no numeric parsing in this class. FACIL owns NUMERIC/UTIL
conversion and simulator placement; its already verified behavior remains
separate from World's UI acceptance. New core/native callbacks supply statuses
and effects independently rather than invoking FACIL or copying its code.

Recovered behavior:

- Populate (`0x224043f0`) sets the eight texts in table order, reloading the
  descriptor each time, then enables Select Flight exactly when descriptor
  `+0x18` is zero. Collect (`0x22404950`) reads aircraft altitude, aircraft
  latitude/longitude, heading, airspeed, tower altitude, tower latitude/longitude,
  reloading each pointer and caller-supplied capacity. It does not parse text.
- Snapshot (`0x224047c0`) does nothing for a zero argument. Any nonzero value
  copies all eight strings, including NUL, into the packed 101-byte buffers
  above. Retail copies without a length check; the implementation preserves
  that behavior. Fixtures cover empty and 100-character strings in committed
  allocations, without claiming acceptance of arbitrary invalid/overflowing
  owner buffers.
- Validate (`0x224044e0`) calls virtual Collect at `+0xf4`, invokes owner
  validate and ignores its return. It reloads the descriptor and prioritizes
  tower altitude, aircraft altitude, heading, tower latitude/longitude,
  aircraft latitude/longitude, then airspeed, returning the first control id.
- Error (`0x224045a0`) ignores its supplied argument and uses a **different**
  priority: aircraft altitude, tower altitude, heading, tower latitude/longitude,
  airspeed, then aircraft latitude/longitude. It passes the complete status
  record to DoErrorDialog. A true result selects that field; false selects
  zero. It always reloads the vtable and calls inherited Validate (`+0xe0`),
  returning its result even when no error exists. The real SIMSUI method
  returns the chosen id and posts message `0x5f5` to arrange focus; native
  checks pump that asynchronous message before asserting focus.
- OK (`0x22404a40`) retains one vtable across virtual Validate, Error and
  Close. It always calls Error, including when Validate returns zero. Only
  Error's return decides whether to call owner Apply, write answer 1 and close.
  Shared Cancel (`0x223fe4e0`) writes answer 0 and closes without applying.
- Select Flight (`0x22404770`) calls owner `+0x10`, reloads the vtable and
  calls virtual Populate at `+0xf0`. Set Tower from Aircraft (`0x22404790`)
  calls owner `+0xc`, then suppresses notifications by setting object `+0x26e8`
  to zero during virtual Populate and setting it to one afterwards. Facilities
  (`0x22404a80`) directly invokes owner `+0x14` without collecting/refreshing.
- The five EN_CHANGE handlers (`0x22404a90..0x22404b10`) write flags `+0x78`,
  `+0x90`, `+0xa8`, `+0x34`, `+0x4c` only when object `+0x26e8` equals
  **exactly 1**. Other nonzero values do not count as enabled.

Initializer `0x22403e10` captures the current vtable after base init and retains
it for virtual Populate, including across skin/control callbacks. Skin uses
`0x14f`, current resource module and flags 15. It sets up artwork, five buttons,
eight edits/labels, groups and two spin controls. All edits obtain base font 2,
with white text, black background and red errors; aircraft/tower altitude use
flags 3, others zero. RemapCtrlRect feeds MoveWindow for the spin controls;
ranges are `[1,360]` for heading (`0x11b7`) and `[0,500]` for airspeed (`0x11b8`).
It sends eight EM_LIMITTEXT values of capacity minus one, suppresses changes
while calling the retained virtual Populate, enables changes, snapshots all
strings and focuses the first edit. **Successful initialization returns zero.**
Skin failure also returns zero. Null/`0xcdcdcdcd` descriptors are checked after
control setup and cause the recovered bad-descriptor message before returning
zero; the core fixture exercises both diagnostic branches.

The retired `gen_world_position.py` extracts 29 embedded controls/DDX bindings, terminated
help map, ten messages, 62-slot vtable and MSVC cleanup graph. Constructor is
`0x224037a0`, destructor `0x224039e0`, scalar deleting destructor `0x224039c0`,
DDX `0x22403be0`, vtable `0x22410f30`, message map `0x22410e20` and base-map
getter `0x223f5d40`. Object size is `0x26ec`; descriptor is `+0x10dc` and
notification gate `+0x26e8`. The two additional virtuals are Populate and Collect.
DDX calls imported base exchange before binding all 29 controls.

Two spins at `+0x1d44/+0x1ea4` have distinct normal/exceptional destruction.
Construction calls the MFC spin base constructor and installs the imported
SIMSUI spin vtable. Retail's intermediate local vtable store has no intervening
call before being overwritten, so the final store is sufficient at accepted
service boundaries. Normal destruction installs that imported vtable and calls
MFC's base destructor; exceptional cleanup directly calls SIMSUI's spin
destructor. The generated normal and unwind tables preserve that distinction.
Other controls unwind in reverse order; failed children are not retried.
Class vtable installs only after complete construction; normal destruction does
not reset it. Scalar delete releases only for flag bit 0 after success.
PostNcDestroy dispatches virtual deleting destruction with flag 1.

Factory ignores parent, allocates `0x26ec`, constructs with null parent, stores
descriptor/module and transfers ownership before Create. It ignores Create's
return, shows the window and returns the post-Show HWND, without a failure
message. Null allocation faults on a write at `0x10dc`; partial construction
uses dialog delete, distinct from UI delete. **This factory has no typed
`CException*` catch**: matching and unrelated C++ exceptions all propagate after
cleanup. It never dispatches the fatal SIMSUI service tested by earlier classes.

```sh
tools/ofs world-position-metadata
tools/ofs world-position-core N=20000
tools/ofs world-position-core N=2000 MODE=unwind
tools/ofs world-position-breaks
tools/ofs world-position-life N=20000
tools/ofs world-position-life N=2000 MODE=unwind
tools/ofs world-position-life N=2000 MODE=typed
tools/ofs world-position-life-breaks
tools/ofs world-position-ui
tools/ofs world-position-native-breaks
```

With seed `0x4a971b63` and the reference SHA-256 above, the 16-operation core/
initializer suite passed **320,000 normal comparisons** and independent fixture
checks. Unwind mode passed **177,140 comparisons**, including **145,140 real
unwinds**, with 32,000 normal fixture checks. Ordered calls, defined returns,
the complete guarded object, two descriptors, all buffers, flags, callbacks
and resource-module state match. Cases cover capacities 1/32/101, empty and
100-character snapshots, competing error statuses, both error-service results,
notification gates 0/1/2/3, descriptor swaps, vtable changes during initialization
and other external calls, module changes and invalid descriptor diagnostics.
Snapshot/notification operations have no external calls; their full byte effects
are still compared. Independent witnesses check counts, validation priority,
error return, cancellation and change-free operations.

The nine-operation lifetime suite passed **180,000 normal comparisons**,
including 1,819 expected allocation write faults and 178,181 fixture checks.
Both exceptional modes passed **445,130 comparisons**, including **427,130 real
unwinds/propagated exceptions**, 182 expected allocation faults and 17,818 normal
fixture checks each. Typed mode exercises direct/derived/virtual-base/null
`CException*` metadata, unrelated and incompatible const-pointer types, with
**zero fatal dispatches**. Full guarded objects, control markers, descriptor/
exchange/help data, module state, release counts, ordered calls and returns
match; spin vtables, base DDX, cleanup order and ownership are independently
observable at service boundaries.

`worldpositionuidiff.c` runs real MFC/SIMSUI edits, groups, buttons, spins and
Alerts dialogs over an independent FACIL-shaped owner. Sixteen cases vary
values, capacities and Select Flight enable state; sixteen scripts cover
baseline, Return/Escape, edits/apply, Select Flight, Set Tower from Aircraft,
Facilities callback, virtual validation, and each of eight error statuses.
Parent/error pixels, control metadata, edit limits, queried spin ranges,
callbacks, full descriptor/text state, defined snapshot strings, gate state,
error focus and automatic deletion match. Factory, local virtuals (including
Populate/Collect), and all ten message handlers must belong to the module under
test. Numeric parsing, actual flight selection/placement, and the separate
facilities window remain **owner boundaries**; no native acceptance of those
unimplemented dialogs is inferred from these callback fixtures.

The native suite passed **512 paired pixel/state/callback comparisons**,
**512 script witnesses**, including **256 paired error-dialog checks**, eight
module-init comparisons and two full unload cycles. Baselines are
`bin/world-diff/ui-images/position-baseline-*.bmp`. The first range mutation
revealed that pixels alone did not establish spin bounds; the final fixture
also reads both ranges, independently checks the retail constants and compares
them between modules. Build failures, faults and timeouts never count as
mutation detections.

All **27 core/init**, **21 lifetime** and **12 native mutations** produced
actual difference transcripts with exit 1: **60/60 detected**. They cover
collection order/capacity, snapshots, validation/error priorities and dispatch,
notification gating, owner callbacks, retained vtables, accept/cancel answers,
initializer diagnostics/limits/colors/flags/geometry/ranges, spin constructor/
normal/unwind vtables and destructors, base DDX, factory ownership and automatic
deletion. Core/unwind mutants are independently compiled; native mutants retain
input hashes and full DLL/harness snapshots. Artifacts are under
`bin/world-diff/position-breaks/`, `position-life-breaks/` and
`position-native-breaks/`. Compiler failures, faults and timeouts are excluded.

Acceptance logs are `bin/world-diff/position-core-normal.log`,
`position-core-unwind.log`, `position-core-breaks.log`,
`position-life-normal.log`, `position-life-unwind.log`, `position-life-typed.log`,
`position-life-breaks.log`, `position-ui-acceptance.log` and
`position-native-breaks.log`.

Generated position/runtime metadata and build-only resource/anchor outputs
were reproduced byte-for-byte in an isolated directory. The retail registry inventory
is unchanged. All existing World native mutation builds include position source.
Logs/artifacts use `bin/world-diff/position-` and the existing World prefix/lock.

The ten-registration DLL passed **288 area**, **210 priority**, **320 booster**,
**680 drive-search**, **504 scenery-area-list**, **672 booster/cache-list** and
**672 world-files** paired comparisons: **3,346 total**, with their witnesses,
module-init checks and two unload cycles each. Existing area/priority/booster/
search color, area/cache tab and world-files font mutations also produced
actual differences with the expanded native build inputs. Regression logs use
`bin/world-diff/position-<family>-regression.log` and
`position-<family>-mutation-regression.log`, for `area`, `priority`, `booster`,
`search`, `list`, `cache` or `files`.

A 75-second startup passed in private copy
`bin/world-diff/smoke-game-gg_6y46j`: **27/27 modules, 95 gauges**, matching
replacement bytes and no runtime errors. The log is
`bin/world-diff/position-smoke-acceptance.log`; the active game was unchanged.
Final DLL SHA-256:
`0098da6ef14364bd34d3064f84c33eda5ff1b00724b9b7a3c53183e4d080c761`.
The final DLL, `bin/world-diff/position-native-tested.dll` and the startup-tested
copy are byte-identical.

Exact position is complete through this native UI milestone over independent
owner callbacks. WORLD remains a partial replacement with ten accepted
registrations; actual flight selection, simulator placement and the facilities
window remain separate owner flows.

## Facilities directory: class and factory milestone

The facilities slice starts **`0x1307`**, factory **`0x223f1d80`**, template
**`0x6bf`**, owned by FACIL `.data+0x80`. Its first milestone established independent class/factory acceptance without
registering it in the native DLL. The subsequent browser/native milestone below
adds that registration and raises the accepted count to eleven.

`world_facilities_objects.c` implements the constructor `0x22406f00`,
destructor `0x22407010`, scalar deleting destructor `0x22406ff0`, factory,
DDX `0x224070f0`, help `0x224095e0`, context help `0x22409600` and shared
PostNcDestroy `0x223f3d30`. The independent harness runs these eight entry
points plus construction followed by deleting destruction. It calls retail
code directly, patching imported services only, and leaves retail's local
vtable, DDX/help maps and MSVC exception metadata intact. FACIL's implementation
and verified harness are unchanged; no real placement or apply callbacks run.

Recovered class details:

- The object is `0x1db8` bytes with owner descriptor at `+0x10dc`, class vtable
  `0x224116b8` and nine embedded controls. Their offsets in construction order
  are `0x1628`, `0x1724`, `0x1764`, `0x1860`, `0x195c`, `0x1a50`, `0x1b44`,
  `0x1c14`, `0x1cfc`. All nine have DDX bindings, preceded by base DDX.
- Unlike exact position, the spin at `+0x1724` retains a **local** vtable,
  `0x224117a8`. Normal destruction calls imported destructor `+0x25564`
  directly without resetting that vtable. EH cleanup reaches the same import
  through local jump thunk `0x22409aa2`.
- The constructor installs its class vtable and clears `+0x1428` only after
  every embedded constructor succeeds. Destruction retains the incoming class
  vtable and destroys controls in reverse order, then the base. Exceptions
  continue cleanup without retrying the failed destructor.
- The factory ignores its parent, constructs with null parent, writes the
  descriptor and current module, then calls Create and Show(1). Create failure
  still proceeds to Show without a message. The handle is read after Show.
  A null allocation faults on the descriptor write at address `0x10dc`.
  Construction failures release through the dialog delete import; ownership
  transfers before Create. There is no typed `CException*` catch here.
- Help forwards WinHelp's result with command 12. Context help obtains the
  **current cursor position**, queries the artwork window at `+0x1c34` and
  calls PtInRect. Any nonzero result suppresses help and returns zero;
  otherwise command 10 is issued for the supplied window and the return is 1.
  The geometry-query return values and supplied message coordinates are ignored.
- PostNcDestroy calls virtual deleting destruction with flag 1 for nonnull
  objects, and does nothing for null objects.

The retired `gen_world_facilities.py` validates both EH state chains, reverse control
lifetimes, all DDX bindings, class/deleting-destructor identity, local spin
vtable and the terminated help/message maps. Its outputs are ABI metadata,
without retail code or resource payloads. Both committed includes were reproduced
byte-for-byte in an isolated directory. The inventory also regenerated
unchanged; all 12 dialogmap tests pass.

```sh
tools/ofs world-facilities-metadata
tools/ofs world-facilities-life N=20000
tools/ofs world-facilities-life N=2000 MODE=unwind
tools/ofs world-facilities-life N=2000 MODE=typed
tools/ofs world-facilities-life-breaks
```

Reference SHA-256 is the same `35d67023...3118f5` recorded above. Seed
`0x4a971b63`: the normal run passed **180,000 comparisons**, with **1,819
expected allocation write faults** and **178,181 successful-path witnesses**.
Each exceptional mode passed **173,834 comparisons**, including **155,834 real
unwinds**, **182 expected allocation faults** and **17,818 normal witnesses**.
The total is **527,668 comparisons, zero differences**. Typed mode covers
direct/derived/virtual-base/null `CException*` metadata, unrelated and const
pointer types; every thrown exception propagates, with zero fatal dispatches.

Comparisons include ordered calls and parameters, returns, complete guarded
object and descriptor/exchange/help buffers, mutable module state, control
markers and both deletion counters. Explicit witnesses check successful
constructor state, control markers, call counts, factory handle, help and
context returns, delete flags and PostNcDestroy. Every external service boundary
is separately interrupted in the exceptional modes. Geometry fixtures exercise
both suppression outcomes with a noncanonical nonzero PtInRect result and
zero-returning cursor/rectangle queries that still fill their outputs.

All **24/24 deliberate mutations** produced exit 1 and an actual `DIFFER`
transcript. They cover constructor state/vtable timing and control omission,
reverse destruction and base cleanup, delete flags and operators, exception
ownership transfer, allocation size, Create template/parent, post-Show handle,
base/local DDX, help command/return, context artwork window, coordinate order,
help suppression and PostNcDestroy deletion. Build errors, faults and timeouts
do not count as detections.

Acceptance logs are `bin/world-diff/facilities-life-normal.log`,
`facilities-life-unwind.log`, `facilities-life-typed.log` and
`facilities-life-breaks.log`. Mutation sources, independent executables and
actual difference logs live in ignored `bin/world-diff/facilities-life-breaks/`.
All runs use the existing World-specific Wine prefix and lock. The existing
exact-position typed lifetime regression also passed **7,124 comparisons**
(`N=32`), logged in `facilities-position-life-regression.log`.

## Facilities directory: browser core and native acceptance

Facilities directory **`0x1307`** is accepted through native UI over independent
FACIL-shaped owner callbacks. `WORLD_area.dll` now registers eleven dialogs;
eight World registrations remain. This milestone adds the map/browser,
rich-text results and their lifetimes to the earlier class/factory milestone.

`world_facilities.c` implements row release (`0x22407210`), airport/navaid and
runway output (`0x224073b0`), map/output transitions (`0x224086e0`), bitmap
hit testing (`0x22408a40`), map highlighting (`0x22408aa0`), initialization
(`0x22408c80`), command dispatch (`0x22409230`), mouse handlers, accept,
close and home/back/refresh. Local CWnd-derived spin and rich-edit vtables
are rebuilt alongside the dialog vtable and all ten message-map entries.
Only imported MFC42/SIMSUI and Win32/CRT services remain shared. Native fixtures
check module ownership of every local virtual/message handler and both local
control deleting destructors; they cannot call retail World as the replacement.

The native adapter resolves imported services with their actual calling
conventions. The rich-edit control is separately allocated as `0x40` bytes,
constructed through MFC, assigned its local vtable and created with style
`0x403108c4`, id `0xede`, in the remapped placeholder rectangle. Failure during
construction releases through MFC operator delete; ownership transfers before
Create. Close deletes the current map mask, deletes the rich-edit control
through its virtual scalar destructor, writes result 2 / answer 0 and invokes
the imported dialog Close. Automatic dialog deletion follows on destruction.
The facilities shared font is constructed once per module; the adapter owns
its destructor on unload instead of registering unloadable code with the
process-wide CRT exit table. Its lifecycle is independent of the booster font; both callbacks run in
reverse registration order when the module unloads.

Observed behavior preserved and tested:

- The first screen has nine region entries; USA opens the 50-state screen.
  Other selections build results using the previous screen's filter context
  before changing mode to 40. Map, back and refresh use the stored history.
  The apparent history limit at index 100 aliases object `+0x1420`, the history
  index itself: storing that entry's mode changes the index used for the next
  resource store. The C port retains this reload and alias. Transitions load
  replacement mask bitmaps without deleting the earlier handles; Close deletes
  the current mask, preserving retail's earlier-handle leak.
- The actual radio state, stored in window user data, selects airports or
  navaids. Output clears the rich edit, applies paragraph/character formats,
  selects a wait cursor, fills borrowed stack-based region/country/state arrays,
  calls the independent owner at descriptor `+0xc`, formats its returned rows,
  and restores the arrow cursor. Expired filter-array addresses remain in the
  descriptor after return. They are normalized only after callback contents
  have been compared. Zero-count output retains the owner's returned storage;
  nonzero and negative counts follow retail's distinct release paths.
- Airport output uses city, country or state, and long name, followed by
  frequency, altitude, latitude, longitude, ID and runway-end details. Navaid
  output varies its place heading by mode and preserves frequency-bit priority,
  including the unusual test `(flags & 8) && (flags & 0xf982)`. Runway output
  preserves the `H` prefix, L/R/C suffixes, special runway names and surface
  resources. Retail writes `_itoa` text through a newly constructed CString's
  data pointer; the port retains that operation and its ordering.
- Release retains each list's signed count but reloads the descriptor and row
  base before every pointer-to-pointer free. It releases six fields per airport
  row, five per navaid row, both row arrays, then zeros both counts. Descriptor
  swaps, zero/negative/extreme counts and the complete guarded fixture are
  compared at the external service boundaries.
- Native hover/click tests use actual palette-index mask pixels and screen
  coordinates. Hover, bitmap highlighting, keyboard cycling, Return, mouse
  activation and the USA exception use the recovered command/mouse paths.
  Help uses current cursor geometry to suppress context help over the artwork.
- Initialization preserves the early base-init/skin return branches, CString
  and bitmap temporaries, virtual radio setup, shared-font flag order, device
  DPI conversions, character formats, paragraph tabs, initial transition and
  focus. Failed temporary construction and rich-edit allocation cleanup are
  independently compared with real Windows/MSVC unwinding.

```sh
tools/ofs world-facilities-core N=20000
tools/ofs world-facilities-core N=256 MODE=unwind
tools/ofs world-facilities-breaks
tools/ofs world-facilities-life N=20000
tools/ofs world-facilities-life N=2000 MODE=unwind
tools/ofs world-facilities-life N=2000 MODE=typed
tools/ofs world-facilities-life-breaks
tools/ofs world-facilities-ui
tools/ofs world-facilities-native-breaks
tools/ofs world-smoke
```

The core fixture runs eighteen operations per scenario. It compares ordered
calls, parameters and returns, all object bytes, both descriptors, row/runway
buffers, CString storage and live-state counters, frees, bitmap bytes and guard
regions. Imported service fixtures supply independent text and geometry;
retail retains its internal calls and MSVC EH/vector-construction helpers.
Both `__CxxFrameHandler` and `_except_handler3` are real MSVCRT handlers, and
interruption calls real `RtlUnwind`. Callback contents are checked before
normalizing expired stack addresses; generated node tables are compared by
contents before normalizing their module-specific addresses. Initialization
includes null output allocations, failed base/skin calls, 96/120 DPI and
exceptions at each external call boundary. Native painting and mouse paths
supply the real GDI/window acceptance beyond these synthetic services.

The native fixture runs eighteen scripts per case across two unload cycles,
plus shared-font construction/unload checks in both dialog-opening orders.
It compares pixels, full rich-edit text, control metadata/geometry, defined
character/paragraph formats, callbacks and filter contents, owner row releases,
mode/history/selection and close results. The fixture physically clicks the
radio button and asserts navaid flags; sending WM_COMMAND alone did not
exercise that state change and was rejected after a missed mutation exposed
it. Map scripts use actual mask pixels and reapply hover highlighting after the
full-window redraw, so clearing/repainting focus cannot hide a highlight
regression. WM_SETCURSOR is dispatched explicitly with its three stack
arguments; its native result is compared. Independent hooks check one dialog
and one output deletion with flag 1, plus exactly one construction and destruction of each shared font per module,
in both facilities/booster construction orders. The shared-font cleanup mutation must fail during
unload, not through a rendering difference.

All mutation suites require exit 1 with actual difference transcripts; build
failures, faults, fixture failures and timeouts never count as detections.
Native mutants retain hashes and complete source/DLL/harness snapshots.

With seed `0x4a971b63`, **20,000 normal scenarios passed 360,000 core
comparisons and 360,000 witnesses**. The **256-scenario unwind run passed
434,734 comparisons**, including **430,126 real unwinds** and **4,608 normal
witnesses**. Together with the class/factory milestone's **527,668 lifetime
comparisons**, that is **1,322,402 guarded core/lifetime comparisons, zero
differences**. Core logs are `facilities-core-normal.log` and
`facilities-core-unwind.log`; the final fixture also retains those runs as
`facilities-core-final-normal.log` / `facilities-core-final-unwind.log`.

The native suite passed **576 paired pixel/state/callback comparisons**, **576
script witnesses**, eight module-initialization comparisons and two full unload
cycles. It also verified both shared fonts' construction/destruction counts and
reverse registration order in **four module unload checks covering both construction orders**.
Baselines are `bin/world-diff/ui-images/facilities-baseline-*.bmp`.

All **37 core/init**, **24 lifetime** and **16 native mutations** produced actual
differences: **77/77 detected**. They include list release and descriptor reloads,
filter/heading/placeholder construction, navaid frequency priority, runway
prefix/suffix/surfaces, the history-index alias, back/keyboard wrap, bitmap
stride/orientation/highlight dimensions and raster operation, mouse selection,
close results/deletion flags, initialization formats/styles/cleanup, dispatch
ownership and shared-font cleanup on unload. The initially missed radio/type
mutation and highlight dimension error led to stronger fixtures, followed by
passing baseline and mutation runs. Artifacts are under `facilities-breaks/`,
`facilities-life-breaks/` and `facilities-native-breaks/`. Logs are
`facilities-core-breaks.log`, `facilities-life-breaks.log`,
`facilities-native-breaks.log` and `facilities-ui-acceptance.log`; the final
keyboard/highlight run is also retained in `facilities-ui-keyboard.log`.

The eleven-registration DLL also passed all earlier native suites: **288
area**, **210 priority**, **320 booster**, **680 drive-search**, **504 area-list**,
**672 cache-list**, **672 world-files** and **512 exact-position** pairs:
**3,858 regression pairs**, zero differences, with their witnesses,
module-init checks and two unload cycles each. Including facilities, the final
build has **4,434 paired native UI comparisons**. One deliberate native mutation
from each earlier family also produced an actual difference with the expanded
build inputs. Their scripts now include the facilities sources. Regression logs
are `facilities-<family>-regression.log` and
`facilities-<family>-mutation-regression.log`, for `area`, `priority`, `booster`,
`search`, `list`, `cache`, `files` or `position`.

Facilities/runtime metadata and build-only resources/anchor outputs were reproduced
byte-for-byte in an isolated directory. The retail registry is unchanged and
all twelve dialogmap tests pass. `git diff --check` passes.

A **75-second startup** passed in private copy
`bin/world-diff/smoke-game-doc_qdnw`: **27/27 modules, 95 gauges**, matching
replacement bytes and no runtime errors. The active game's World.DLL hash is
unchanged; the smoke runner only replaces the DLL in its private copy. Startup
log: `bin/world-diff/facilities-smoke-acceptance.log`. Final DLL SHA-256:
`82d24d4d5b5572e0a67ce07f7bc4f9cc7fdabab322953071cf53102845cdccb5`.
`WORLD_area.dll`, `facilities-native-tested.dll` and the startup-tested copy are
byte-identical. `facilities-final.log` records the successful acceptance and
regression stages.

Logs/artifacts use `bin/world-diff/facilities-`, the dedicated
World Wine prefix and its lock. No FE/FACIL/MAIN/HOST implementation or verified
owner harness, shared Makefile or active-game DLL is changed.

## Go-to-airport: class and factory milestone

Go-to-airport **`0x1309`**, factory **`0x223f1cf0`**, template **`0x70d`**,
is now implemented through independent class/factory lifetime acceptance.
Its FACIL owner is `.data+0x3e8`; the established owner fixture is
`world_airport` in `tools/difftest/facildiff.c`. This first milestone did not register
the airport dialog in `WORLD_area.dll`. The core/native milestone below adds
that registration, raising the accepted count to twelve.

`src/world/world_airport_objects.c` implements constructor `0x22404b50`,
destructor `0x22404d70`, scalar deleting destructor `0x22404d50`, factory,
DDX `0x22404f60`, help `0x224055a0`, context help `0x224055c0` and shared
PostNcDestroy `0x223f3d30`. The new harness calls these eight retail entry
points plus construction followed by deleting destruction. It patches imported
services only; retail retains its local code, maps, vtable and MSVC exception
metadata. No FACIL callback or real aircraft placement runs.

Recovered and independently compared behavior:

- The object is `0x23e0` bytes, with descriptor at `+0x10dc` and class vtable
  `0x22411468`. Its 29 embedded controls are 11 text controls, one text-art
  control, three radio buttons, five combo boxes, two edit controls, three list
  boxes and four three-piece buttons. All 29 have DDX bindings, preceded by
  base DDX. Exact offsets, construction order and ids are in the generated
  `world_airport_tables.inc`; DDX order differs from construction order.
- The constructor installs the class vtable only after all controls succeed.
  It leaves the tail state untouched. The destructor retains its incoming
  vtable, destroys controls in reverse order, then destroys the base. A failed
  destructor is not retried during exception cleanup; earlier controls and
  the base still receive destruction.
- The factory ignores its parent, allocates `0x23e0` bytes, constructs with a
  null parent and stores the descriptor and current module. A null allocation
  faults writing address `0x10dc`. Create failure still proceeds to Show(1),
  without a message; the handle is read after Show. Exceptions during
  construction release the allocation through dialog operator delete, while
  successful ownership transfer occurs before Create. This factory has no
  typed `CException*` catch: all tested exception types propagate.
- Scalar deletion calls UI operator delete only for flag bit 0 after successful
  destruction. PostNcDestroy dispatches virtual scalar deletion with flag 1
  for nonnull objects and does nothing for null objects.
- Help returns WinHelp's result with command 12 and the full numeric map.
  Context help uses command 10 and returns 1, ignoring its message coordinates.
  Unlike the facilities directory, it has no artwork geometry suppression.

The retired `gen_world_airport.py` validates the reference image base/module id,
both 29-state EH cleanup graphs, reverse control lifetimes, complete DDX
coverage, class/deleting-destructor identity and the terminated help/message
maps. It extracts a 60-slot vtable and 26 local message entries plus terminator.
The committed outputs contain ABI metadata, with no copied code or resources;
both were reproduced byte-for-byte in an isolated directory. The registry regenerated
unchanged and all twelve dialogmap tests pass.

```sh
tools/ofs world-airport-metadata
tools/ofs world-airport-life N=20000
tools/ofs world-airport-life N=2000 MODE=unwind
tools/ofs world-airport-life N=2000 MODE=typed
tools/ofs world-airport-life-breaks
```

Against reference SHA-256 `35d67023...3118f5`, seed `0x4a971b63`, the normal
run passed **180,000 comparisons**, **178,181 successful-path witnesses** and
**1,819 expected allocation write faults**. Each exceptional mode passed
**445,206 comparisons**, including **427,206 real unwinds**, **17,818 normal
witnesses** and **182 expected allocation faults**. Total: **1,070,412 guarded
comparisons, zero differences**, including **854,412 real unwinds**. Typed mode
uses direct/derived/virtual-base/null `CException*` metadata, unrelated and const
pointer types; no fatal dispatch occurred.

The harness compares ordered service calls, parameters, returns, every object
and descriptor byte, exchange/help buffers, mutable module state, control
markers, deletion counts and guards. Successful-path witnesses independently
check call counts, every control's marker, constructor vtable, post-Show handle,
help/context returns, deletion flags and PostNcDestroy behavior. Every external
service boundary is separately interrupted through real `RtlUnwind` and the
retail MSVCRT exception handler. The fixture supplies synthetic controls;
these results do not establish native window behavior or owner callback order.

All **24/24 lifetime mutations** produce exit 1 with actual `DIFFER`
transcripts. They cover constructor template/parent, vtable timing and control
omission, destructor vtable reset, reverse destruction and retry behavior,
base cleanup, delete flags/operators, allocation size, factory template/parent,
module, Show flag and post-Show handle, ownership transfer, base/local DDX,
help command/return, context command/return and PostNcDestroy deletion.
Build errors, faults and timeouts do not count as detections.

Logs are `bin/world-diff/airport-life-normal.log`, `airport-life-unwind.log`,
`airport-life-typed.log` and `airport-life-breaks.log`. Mutated sources,
independent executables and actual difference logs live in ignored
`bin/world-diff/airport-life-breaks/`. Runs use World's existing Wine prefix
and lock. The facilities typed lifetime regression (`N=32`) also passes
**2,778 comparisons**, including **2,490 real unwinds**; its log is `airport-facilities-life-regression.log`.

At this first milestone the native DLL was unchanged, with SHA-256
`82d24d4d5b5572e0a67ce07f7bc4f9cc7fdabab322953071cf53102845cdccb5`.
No native UI or startup acceptance is claimed for the airport dialog.

The subsequent milestone below completes those core and native boundaries.

## Go-to-airport: core and native UI acceptance

Go-to-airport **`0x1309`** now has core, initialization and native acceptance
over independent FACIL-shaped callbacks. `WORLD_area.dll` registers twelve
World dialogs; seven registrations remain pending. `world_airport.c` implements
the complete place/name/airport/runway flow, mode and edit/dropdown handlers,
refresh, owner facilities dispatch, accept/cancel, HOST resource lifetimes and
initialization. Runtime bindings rebuild the 60-slot vtable and all 26 local
message entries; the existing shared facilities callback and inert name-list
double-click handler are also module-owned C implementations. The replacement
never calls retail World code.

Observed behavior preserved and independently compared:

- Descriptor modes `0x1000`, `0x1001` and `0x1002` select place, name and
  FE-area searches. Transitions clear lists using the **old** mode before
  storing the new mode and changing control visibility/enabling. Area mode
  invokes the owner area callback before population. Its visible controls use
  Show(5), while the other mode controls use Show(1). The radio-handler cache
  at `+0x23dc` is separate from descriptor mode; initialization leaves it at 3.
- Population calls owner `+0x20` first. It inserts a formatted placeholder
  before each place list, appends borrowed 12-byte records, restores saved
  selections and calls the runway owner except in area mode. Counts are
  signed; row bases and descriptors reload at service boundaries. Refresh
  calls owner `+0x10`, restores the seven saved selections, checks the mode's
  radio and runs its transition. Place/area selection handlers have distinct
  owner callbacks, then clear the selected-airport text and repopulate.
- Place dropdown opening replaces the first row with the generic all-items
  string, deletes the old placeholder and restores selection. Close-up
  reformats the placeholder and reverses the replacement. The first place
  combo only formats on close-up when selection is zero; the other three
  format regardless of selection. Both the intermediate and final rows are
  checked by the native fixture.
- Airport and name edits use case-insensitive recursive insertion search,
  with empty, before-first, exact, between-row and after-last branches. Airport
  edit skips under the `+0x23d8` notification gate and permits a null row base.
  Name edit returns immediately for a zero count, performs an extra exact
  comparison and either queries/rebuilds airports or clears airport/runway
  controls. It writes its edit selection to **`+0x23a0`**, rather than the
  name-selection snapshot `+0x239c`; that retail quirk is preserved. Selecting
  an airport sets the gate while changing its edit text and updating runways.
- Accept retains the validation/error vtable for final Close, samples runway
  selection only when that combo is enabled, calls owner `+8`, stores answer 1
  and releases temporary HOST storage. Cancel stores answer 0, releases storage
  and reloads the close vtable. Airport double-click invokes virtual accept;
  name double-click is inert. Native fixtures exercise Return and Escape too.
- Initialization retains retail's base-init/skin behavior, artwork, fonts,
  radio setup, all list/edit/button bindings, both edit limits of 100 and the
  unusual shared edit label at `+0x1a88`. It invokes owner places then names,
  loads nine HOST strings, allocates a work buffer at twice their maximum
  returned length, restores the initial mode and focuses the airport edit.
  Null and `0xcdcdcdcd` descriptors follow the diagnostic-message branch.
  There is no local cleanup for failures during these HOST allocations;
  accept/cancel free all nine strings and the work buffer in ascending order.

```sh
tools/ofs world-airport-core N=20000
tools/ofs world-airport-core N=256 MODE=unwind
tools/ofs world-airport-breaks
tools/ofs world-airport-life N=20000
tools/ofs world-airport-life N=2000 MODE=unwind
tools/ofs world-airport-life N=2000 MODE=typed
tools/ofs world-airport-life-breaks
tools/ofs world-airport-ui
tools/ofs world-airport-native-breaks
tools/ofs world-smoke
```

The core fixture exercises 39 operations per scenario. It compares ordered
calls, arguments and returns, complete guarded object state, both descriptors,
all row and text buffers, saved selections, control visibility/enabling,
resource allocations/releases and callback counters. Independent witnesses
check construction of HOST storage, release counts, mode writes, notification
suppression and cancel results. Descriptor swaps and validation-time vtable
replacement exercise reload/caching behavior. Fixtures keep payload fields
valid under deliberate row-stride mutations, so a fault cannot masquerade as
a detected difference. Each list has independent selections, making swapped
selection mappings observable. Interruption injects a Windows exception at
every external boundary and uses real `RtlUnwind`; retail internal calls remain
intact. No FACIL implementation or simulator placement callback runs.

The native fixture uses 24 scripts per case across two module unload cycles.
It compares GDI pixels, control text/geometry/visibility/enabling and edit
limits, all eight lists' counts, full contents and selections, radio state,
owner callback order/parameters, descriptor/text/saved state, allocation/free
counts and automatic deletion. It physically clicks the radio buttons and
opens an actual nested facilities directory from the independent owner
callback. Factory, local virtual and all message-handler addresses must belong
to the tested module. A scalar-delete probe verifies flag 1 and exactly one
deletion after window destruction. Module-init allocation/exception and repeated
deinit checks run on both sides before each UI cycle.

With seed `0x4a971b63`, the final normal core run passed **780,000 comparisons
and 780,000 witnesses** over 20,000 scenarios. The final 256-scenario unwind run
passed **218,420 comparisons**, including **208,436 real unwinds** and **9,984
normal witnesses**. Including the class/factory milestone's **1,070,412 lifetime
comparisons**, this is **2,068,832 guarded core/lifetime comparisons, zero
differences**. The final core fixture includes direct one-row search boundaries;
its logs are `airport-core-final-normal.log` and `airport-core-final-unwind.log`.
The typed lifetime regression (`N=32`) also passed **7,126 comparisons**,
including **6,838 real unwinds** (`airport-life-regression.log`).

The final native suite passed **576 paired pixel/state/callback comparisons**,
**576 script witnesses**, eight module-init comparisons and two full unload
cycles. It opens a nested facilities directory in each case in each cycle.
Baselines are `bin/world-diff/ui-images/airport-baseline-*.bmp`; the final
baseline log is `airport-ui-final.log`.

All **38 core/init**, **24 lifetime** and **14 native mutations** produced
actual differences: **76/76 detected**. Every accepted detection requires
exit 1 and an actual difference transcript. Compile errors, faults, fixture
failures and timeouts do not count. One native dropdown-placeholder mutation
initially passed because close-up restored the row before capture; the fixture
now captures and witnesses the open row too. A core search mutation exposed
missing one-row search coverage; direct single-row cases were added. Strengthened
normal/unwind/native baselines and all affected mutation suites then passed.
Final mutation logs are `airport-core-final-breaks.log`,
`airport-life-breaks.log` and `airport-native-final-breaks.log`; artifacts are
under `airport-breaks/`, `airport-life-breaks/` and `airport-native-breaks/`.
Native mutation builds retain input hashes and complete source/DLL/harness
snapshots. Earlier World mutation builders now include the airport sources.

Airport/runtime metadata and build-only resource/anchor outputs were reproduced
byte-for-byte in an isolated directory. The retail registry is unchanged;
all twelve dialogmap tests pass. Runs use World's dedicated Wine prefix/lock
and ignored `bin/world-diff/airport-` artifacts. No FE/FACIL/MAIN/HOST source,
verified owner harness, shared Makefile or active-game DLL is changed.

The twelve-registration DLL passed all earlier native suites: **288 area**,
**210 priority**, **320 booster**, **680 drive-search**, **504 area-list**,
**672 cache-list**, **672 world-files**, **512 exact-position** and **576
facilities** paired comparisons: **4,434 regression pairs**, zero differences,
with their witnesses, module-init checks and two unload cycles each. Including
airport, the final build has **5,010 paired native UI comparisons**. One
selected native mutation from each earlier family also produced an actual
difference with the expanded build inputs: **9/9 regression mutations detected**.
Regression logs are `airport-<family>-regression.log` and
`airport-<family>-mutation-regression.log`, for `area`, `priority`, `booster`,
`search`, `list`, `cache`, `files`, `position` or `facilities`.

A **75-second startup** passed in private copy
`bin/world-diff/smoke-game-gu0utkui`: **27/27 modules, 95 gauges**, matching
replacement bytes and no runtime errors. The active game's World.DLL remains
retail SHA-256 `35d67023...3118f5`. Startup log:
`bin/world-diff/airport-smoke-acceptance.log`. Final DLL SHA-256:
`e9baad37f5e5b3db78f5a5ca4b9f5b1d42d76cbc640e90e2c8a624e133f16e05`.
`WORLD_area.dll`, `airport-native-tested.dll` and the startup-tested copy are
byte-identical. `airport-regressions.log` records every completed regression,
mutation and smoke stage; `airport-final.log` records the final artifact hashes
and acceptance logs.

## Scenery complexity: owner recovery and core milestone

Scenery complexity **`0x1304`**, factory **`0x223f1250`**, template **`0x6b1`**,
now has seven independently compared core routines in
`src/world/world_complexity.c`. This milestone does not add a native
registration: the accepted native count remains twelve, with seven pending.

Retail MAIN caller `0x207e5f50` initializes descriptor `0x20801238` through
`0x207e5f90`, passes it to HOST `+0x10c` with id `0x1304`, and applies it through
`0x207e5fc0` only when HOST returns zero and the descriptor answer is 1.
Initialization clears the answer and calls GLOBAL `+0x90` with configuration
`0x20801260`, selector 4 and the descriptor. The descriptor's initial callback
at `+4` is `0x207e5ff0`: a one-argument `stdcall` routine (`ret 4`) that forwards
the supplied descriptor to GLOBAL `+0x8c` with the same configuration/selector
and final flag 1. Apply uses final flag 0. These are disassembly findings;
MAIN/GLOBAL behavior is not newly accepted or executed by the World fixture.

The World descriptor is `0x28` bytes: answer `+0`, callback `+4`, three
status/value pairs at `+8/+0xc`, `+0x10/+0x14`, `+0x18/+0x1c`, and combo status/value
at `+0x20/+0x24`. World stores its pointer at object `+0x10e0`.
The recovered core behavior, independently exercised against retail, is:

- Collect (`0x223fb290`) copies object `+0x1648`, `+0x1580`, `+0x1710` to
  descriptor `+0xc`, `+0x14`, `+0x1c`, then sends `CB_GETCURSEL` (`0x147`)
  to handle `+0x149c`. It reloads the descriptor after SendMessage and stores
  the complete returned integer at `+0x24`, including negative selections.
- Populate (`0x223fb2f0`) passes the three raw values to check controls at
  `+0x158c`, `+0x14c4`, `+0x1654`, respectively, without boolean normalization.
  Each later value reloads the descriptor after the preceding control call.
  It sends `CB_SETCURSEL` (`0x14e`) with descriptor `+0x24` last.
- Cancel (`0x223fb1f0`) samples descriptor and vtable, writes object `+0x171c`
  to 2 and descriptor answer to 0, then calls virtual Close at `+0xec`.
- Accept (`0x223fb210`) sets `+0x171c` to 1, collects, and calls descriptor
  `+4`. A nonzero callback result calls shared error routine `0x223f3720`,
  which always returns zero. Consequently every normally returning callback
  permits acceptance. Accept reloads descriptor and vtable after the callback,
  writes answer 1 and closes; the validation return must not become a veto.
- Descriptor presence (`0x223fb360`) tests only pointer nonnullness. The
  callback dispatcher (`0x223fb370`) passes one descriptor argument and returns
  the callback result unchanged. The shared error routine is separately compared.

The retired `gen_world_complexity.py` extracts metadata for the next class/lifetime
milestone. It checks the image base/id, constructor `0x223fad50`, destructor
`0x223fae50`, both eight-state EH cleanup graphs, reverse control destruction,
all eight DDX bindings (`0x223faf20`), vtable `0x2240f8d8` and its deleting
destructor (`0x223fae30`), the terminated numeric help map and two local message
entries. The class has eight embedded controls: artwork, two buttons, text art,
a combo and three checkboxes. The factory allocates `0x1720` bytes; the
constructor initializes `+0x10dc` to null. The vtable's Close slot uses shared
`0x223fb8b0`, which deletes a nonnull `+0x10dc` object before base Close.
These metadata findings are not lifetime acceptance. Outputs are
`world_complexity_tables.inc` and `world_complexity_hooks.inc`; they contain ABI
metadata, no copied code or resources, and were reproduced byte-for-byte in an
isolated directory.

```sh
tools/ofs world-complexity-metadata
tools/ofs world-complexity-core N=20000
tools/ofs world-complexity-core N=2000 MODE=interrupt
tools/ofs world-complexity-breaks
```

Reference SHA-256 remains `35d67023...3118f5`. With seed `0x4a971b63`, the
normal run passed **140,000 comparisons and 140,000 independent witnesses**;
the interrupted run passed **35,000 comparisons**, including **21,000 interrupted
retail calls** and **14,000 normal witnesses**. All comparisons matched.
The fixture compares ordered calls/arguments/returns, every byte of the object
and both descriptors, control state and guard bytes. Cases cover null/non-null
descriptor presence, distinct raw checkbox values (0, 1, 2, negative/extreme
integers), invalid combo selections, zero/nonzero callback results and
service-boundary descriptor/vtable replacement. Independent witnesses check
field mapping, presence/callback/error returns, close results and mode writes.
Only imported check/SendMessage services and owner/virtual callbacks are
replaced; retail's local calls remain intact. Interrupt mode escapes through a
vectored exception handler; these routines own no EH frames or temporaries.
This does not establish MSVC lifetime unwind behavior.

All **22/22 deliberate core mutations** produced exit 1 with an actual `DIFFER`
transcript. They cover field/control mapping, raw value preservation, combo
messages/results, descriptor reloads, accept/cancel state and answers, omitted
collection/validation, validation veto, close-vtable reload, descriptor presence,
callback result and inert error result. Build failures, faults and timeouts do
not count. Logs are `bin/world-diff/complexity-core-normal.log`,
`complexity-core-interrupt.log` and `complexity-breaks.log`; separate mutant
sources/executables/transcripts live in `complexity-breaks/`. Runs retain the
World Wine prefix and lock. The registry regenerated unchanged, all twelve
dialogmap tests pass and `git diff --check` passes.

At this first milestone constructor/destructor, factory, DDX/help, initializer
and native acceptance remained pending. The continuation below completes
those boundaries. No native DLL was rebuilt in this first milestone. `WORLD_area.dll` remains SHA-256
`e9baad37f5e5b3db78f5a5ca4b9f5b1d42d76cbc640e90e2c8a624e133f16e05`.
Existing airport handoff edits are preserved. MAIN/HOST/FE/FACIL, their verified
harnesses/docs, the shared Makefile and the active game are unchanged.

## Scenery complexity: class, initialization and native UI acceptance

Scenery complexity **`0x1304`** now has independent class/factory, initializer
and native UI acceptance. `WORLD_area.dll` registers **thirteen** dialogs;
six registrations remain pending. The implementation is split across
`world_complexity.c`, `world_complexity_objects.c` and `world_complexity_init.c`.
The runtime rebuilds the class's 60-slot vtable, two local help/message entries
and the auxiliary CNotify's 48-slot vtable. Every local method is module-owned
C; no retail World code is called by the replacement.

Recovered behavior preserved and independently compared:

- Construction makes the base dialog and eight controls in retail order,
  installs the class vtable and only then zeros auxiliary pointer `+0x10dc`.
  The owner descriptor is a separate pointer at `+0x10e0`. Destruction retains
  its incoming vtable and destroys controls in reverse order, then the base.
  A throwing child is not retried; earlier controls and the base are unwound.
  Scalar deletion honors only flag bit 0 after successful destruction.
- The factory ignores its parent, allocates `0x1720` bytes, constructs with a
  null parent, stores descriptor and current module, then calls Create and
  Show(1). Create failure still proceeds to Show without a message. A null
  allocation faults writing `0x10e0`. Construction failure uses dialog operator
  delete; ownership transfers before Create. There is no typed factory catch.
  All eight DDX bindings run without a base DDX call. Help returns WinHelp's
  result with command 12; context help uses command 10 and returns 1.
- Initialization ignores the base initializer's return, then calls virtual
  skin initialization with bitmap `0x14f`, the resource module and flags 15.
  Skin failure returns zero immediately. It initializes artwork `0xf831`,
  both buttons, three checkbox virtual initializers (bitmap `0x139`), text
  and combo fonts/label, and initially selects combo row zero. A null descriptor
  returns zero after this control setup. It does not use the airport/position
  sentinel-descriptor diagnostic branch.
- With a descriptor, initialization allocates a `0x29c`-byte CNotify, constructs
  it with arguments `0x30, 1`, installs its World-local vtable and stores it at
  `+0x10dc`, then populates the controls and returns 1. Null allocation still
  permits population/success. If its constructor throws, cleanup uses
  **CNotify operator delete** (`0x257f4`), distinct from both UI delete and
  dialog delete. Once construction succeeds, later failures do not use that
  construction cleanup. The initializer owns no temporary string or font.
- Close (`0x223fb8b0`, virtual slot `+0xec`) deletes a nonnull CNotify through
  scalar deletion with flag 1, then invokes imported CSimsDialog::Close.
  It leaves the auxiliary pointer unchanged. CNotify scalar deletion
  (`0x223f2700`) calls its imported destructor and uses UI delete for flag bit 0.
  Window destruction separately reaches shared PostNcDestroy (`0x223f3d30`)
  and deletes the dialog with flag 1. These are distinct lifetime boundaries.

```sh
tools/ofs world-complexity-life N=20000
tools/ofs world-complexity-life N=2000 MODE=unwind
tools/ofs world-complexity-life N=2000 MODE=typed
tools/ofs world-complexity-life-breaks
tools/ofs world-complexity-init N=20000
tools/ofs world-complexity-init N=2000 MODE=unwind
tools/ofs world-complexity-init-breaks
tools/ofs world-complexity-ui
tools/ofs world-complexity-native-breaks
tools/ofs world-smoke
```

Seed `0x4a971b63`: the ten-operation lifetime fixture passed **200,000 normal**
comparisons and **158,010 comparisons in each exceptional mode**, including
**138,010 real unwinds per mode**. Its independent witnesses check ordered
control markers, allocation/deletion counts, factory post-Show handles,
help/context returns, PostNcDestroy and Close. It observes **2,183 expected
allocation write faults** across the three runs. Typed mode uses actual
`_CxxThrowException` with direct/derived/virtual-base/null CException pointers,
unrelated and const pointer types; all propagate without fatal dispatch.

The two-operation initializer/CNotify-delete fixture passed **40,000 normal
comparisons** and **33,207 unwind comparisons**, including **29,207 real
unwinds**. It compares every guarded object, descriptor and auxiliary byte,
complete ordered import/virtual call parameters, returns and partial exception
state. Cases include successful/failed skin initialization, null descriptors,
null allocations, every construction/population boundary, descriptor/vtable
replacement and all scalar deletion flag combinations. Successful paths also
have independent witnesses. Including the earlier core runs, this is
**764,227 guarded comparisons, zero differences**, with **305,227 real unwinds**
plus **21,000 core interruptions**.

The native fixture uses independent MAIN-shaped descriptors and callbacks,
actual checkbox mouse clicks, combo selections and a displayed dropdown,
Return/Escape, command dispatch and direct virtual accept/cancel. It compares
GDI pixels, full control text/geometry/visibility/enabling, all combo contents
and selection, checkbox state, retained combo font/label bindings, both owner
descriptors, callback order/arguments, result/mode writes and deletion counts.
Nonzero validation results still accept; callbacks may switch the descriptor.
Factory, class/vtable, message-handler and auxiliary scalar-delete ownership
must belong to the tested module. Separate probes require flag 1 and exactly
one CNotify deletion on Close and one dialog deletion on window destruction.
Module-init allocation/exception and repeated-deinit checks run on both sides
before each native cycle.

The initial native suite passed 320 paired comparisons. A native font mutation
revealed that the changed combo binding rendered alike in the tested closed
and open dropdown states; the fixture now compares SIMSUI's retained label/font
bindings at combo `+0x40/+0x44`, normalized to object offsets. The native
PostNcDestroy mutation also now targets the shared function actually bound in
the runtime, rather than the equivalent unbound class wrapper. An invalid
alternate checkbox-artwork mutation stalled in a resource-error dialog; it is
explicitly excluded from detections and replaced with a valid-font mutation.
Artifacts preserve that excluded case under `complexity-native-breaks/check-artwork/`.

The strengthened native suite passed **352 paired pixel/state/callback
comparisons**, **704 independent script witnesses**, eight module-init
comparisons and two unload cycles. Its final log is
`bin/world-diff/complexity-ui-final.log`; baseline images are
`ui-images/complexity-baseline-*.bmp`.

Core, lifetime, initializer and native mutation counts are **22/22**, **26/26**,
**24/24** and **13/13**: **85/85 actual differences detected**. Each detection
requires exit 1 and an actual difference transcript;
compile errors, faults, witness failures and timeouts do not count. Artifacts
and logs use ignored `bin/world-diff/complexity-` paths and the dedicated
World Wine prefix/lock. Final mutation logs are `complexity-core-breaks.log`,
`complexity-life-breaks.log`, `complexity-init-breaks.log` and
`complexity-native-final-breaks.log`. Native mutation inputs include complete
source/DLL/harness snapshots and SHA-256 hashes. Earlier World native mutation
builders now also include the complexity sources.

The thirteen-registration DLL passed every earlier native suite: **288 area**,
**210 priority**, **320 booster**, **680 drive-search**, **504 area-list**,
**672 cache-list**, **672 world-files**, **512 exact-position**, **576 facilities**
and **576 airport** comparisons: **5,010 regression pairs**, zero differences,
with their witnesses, module-init checks and two unload cycles each. Including
scenery complexity, this build has **5,362 paired native UI comparisons**.
Regression logs are `complexity-<family>-regression.log`; the stage summary is
`complexity-acceptance.log`.

All ten selected native mutations from the earlier dialog families also
produce actual differences with the expanded build inputs: **10/10 detected**.
Their logs are `complexity-<family>-mutation-regression.log` for `area`,
`priority`, `booster`, `search`, `list`, `cache`, `files`, `position`, `facilities`
or `airport`; `complexity-regression-mutations.log` records every completed
stage.

Complexity/runtime metadata and build-only resources/anchor outputs were reproduced
byte-for-byte in an isolated directory. The retail registry is unchanged;
all twelve dialogmap tests pass. Existing airport handoff edits remain intact.
No MAIN/HOST/FE/FACIL code, verified owner harness, shared Makefile or active-game
DLL is changed.

A **75-second startup** passed in private copy
`bin/world-diff/smoke-game-hlxn69lw`: **27/27 modules, 95 gauges**, matching
replacement bytes and no runtime errors. Startup log:
`bin/world-diff/complexity-smoke-acceptance.log`. Final DLL SHA-256:
`f20a79972ff7a64e288f57dd80acb91f06cd892c7baf8401b3d1db176318a7eb`.
`WORLD_area.dll`, `complexity-native-tested.dll` and the startup-tested copy are
byte-identical. The active game's World.DLL remains retail SHA-256
`35d67023...3118f5`. `complexity-final.log` records the artifact hashes and final
acceptance summaries; `git diff --check` passes. WORLD remains a partial DLL.

## Dynamic scenery: owner recovery and implementation

Dynamic scenery **`0x1305`**, factory **`0x223f13b0`**, template **`0x6b2`**,
adds the fourteenth registration to the partial native DLL. The implementation
is `world_dynamic.c`, `world_dynamic_objects.c` and `world_dynamic_init.c`.
The runtime builds its 60-slot vtable and two local help/message entries;
shared Close, PostNcDestroy and CNotify deletion remain module-owned C.

The independently recovered caller is retail `orig/Modules/MAIN.DLL`:
`0x207e3e30` opens dialog `0x1305` through HOST `+0x10c` with descriptor
`0x20800688`. Preparation at `0x207e3e70` clears its answer and invokes
GLOBAL `+0x90` with parameter table `0x208006b8`, count 5 and the descriptor.
On a zero modal return and answer 1, `0x207e3ea0` applies it through GLOBAL
`+0x8c` with final argument 0. The descriptor's stdcall validation callback
`0x207e3ec0` calls the same GLOBAL service with final argument 1 and returns
its result unchanged (`ret 4`). No MAIN implementation or owner harness was
changed, and the World fixtures execute no live simulator callbacks.

| Descriptor offset | World use |
| --- | --- |
| `+0` | Answer, 0 cancel / 1 accepted |
| `+4` | One-argument stdcall validation callback |
| `+8`, `+0xc` | Fourth checkbox error / raw value |
| `+0x10`, `+0x14` | Third checkbox error / raw value |
| `+0x18`, `+0x1c` | Second checkbox error / raw value |
| `+0x20`, `+0x24` | First checkbox error / raw value |
| `+0x28`, `+0x2c` | Combo error (not read by this class) / selection |

Recovered differences from scenery complexity are retained:

- The `0x17e8`-byte class constructs nine embedded controls in retail order:
  two buttons, artwork, text, combo and four checkboxes. The constructor
  installs vtable `0x2240fa68` after construction and **does not initialize
  `+0x10dc`**. The descriptor is at `+0x10e0`; mode is at `+0x17e4`.
  Destruction retains the incoming vtable, reverses control order and unwinds
  earlier children and the base after a throwing destructor. Scalar deletion
  honors flag bit 0. All nine DDX bindings run without base DDX.
- The factory ignores its parent, constructs with a null parent, stores the
  descriptor and current module, calls Create and then Show(1), even if Create
  fails, and returns the handle after Show. Null allocation faults writing
  `+0x10e0`; construction failure uses dialog delete. Ownership transfers
  before Create and there is no typed factory catch. Help returns WinHelp's
  command-12 result; context help uses command 10 and returns 1.
- Initialization ignores the base result, invokes skin initialization with
  bitmap `0x14f`, module and flags 15, and returns zero immediately on failure.
  Artwork is at `+0x12dc`; buttons are at `+0x10e4/+0x11e0`. Checkbox skin
  initialization proceeds from `+0x171c` backwards to `+0x14c4`, followed by
  text/combo font setup and selection zero. It allocates and constructs the
  `0x29c`-byte CNotify **before testing descriptor presence**, stores it at
  `+0x10dc`, then returns zero for a null descriptor. Null allocation still
  permits successful population. A throwing CNotify constructor uses its
  distinct stdcall delete import `0x257f4`; later failures retain ownership.
- Collection preserves raw 32-bit checkbox values from object
  `+0x1580/+0x1648/+0x1710/+0x17d8` and stores the signed combo result unchanged.
  Population reloads the descriptor after every imported service. Accept
  writes mode 1, collects, calls validation, and invokes the error routine
  only for a nonzero callback result. It reloads descriptor/vtable before
  writing answer 1 and closing. Cancel samples both first, writes mode 2 and
  answer 0, and calls the sampled Close slot.
- The error routine checks descriptor `+0x20/+0x18/+0x10/+8` in that order.
  Zero fields skip DoErrorDialog. Each actual error call writes its raw result
  at object `+0x8c`; the first nonzero result focuses that checkbox and posts
  `EM_SETSEL` (`0xb1`, 0, -1) to its reloaded HWND. It returns `+0x8c` reloaded
  after focus/post. Falling through returns zero, even if a previously stored
  `+0x8c` was nonzero. A nonzero error result keeps the dialog open with mode 1
  and without overwriting the answer; a nonzero validation result with no
  rejected errors still accepts.
- Close deletes a nonnull CNotify with flag 1 before imported base Close and
  leaves its pointer unchanged. PostNcDestroy separately deletes the dialog
  with flag 1. CNotify destruction uses the imported destructor and UI delete,
  distinct from its construction-failure delete.

```sh
tools/ofs world-dynamic-metadata
tools/ofs world-dynamic-core N=20000
tools/ofs world-dynamic-core N=2000 MODE=interrupt
tools/ofs world-dynamic-life N=20000
tools/ofs world-dynamic-life N=2000 MODE=unwind
tools/ofs world-dynamic-life N=2000 MODE=typed
tools/ofs world-dynamic-init N=20000
tools/ofs world-dynamic-init N=2000 MODE=unwind
tools/ofs world-dynamic-breaks world-dynamic-life-breaks
tools/ofs world-dynamic-init-breaks world-dynamic-native-breaks
tools/ofs world-dynamic-ui
```

The fixtures use independent guarded objects and two owner descriptors. They
compare every byte, ordered service/callback arguments and returns, control
state, replacement of descriptors/vtables at service boundaries, raw checkbox
values, invalid combo selections, scalar flags and exception cleanup. Core
interruption uses a vectored handler; class and initializer fixtures perform
real x86 unwinds. Typed class tests use actual `_CxxThrowException` with direct,
derived, virtual-base, null, unrelated and const CException pointer types.

Seed `0x4a971b63`: core acceptance passed **140,000 normal comparisons**
and **45,855 interrupted-mode comparisons**, including **31,855 interrupted
retail calls** and **14,000 normal witnesses**. The ten-operation class fixture
passed **200,000 normal comparisons** and **171,768 comparisons in each of
unwind and typed mode**, each including **151,768 real unwinds**.
Initializer/CNotify acceptance passed **40,000 normal comparisons** and
**36,641 unwind comparisons**, including **32,641 real unwinds**. All matched.
This is **806,032 guarded comparisons with zero differences**, including
**336,177 real unwinds** and **31,855 core interruptions**.
Core and class mutation runs detected **26/26 each**, and initializer
mutations detected **24/24**, requiring exit 1 and an
actual `DIFFER` transcript. Build failures, faults and timeouts never count.

The expanded native suite passed **544 paired pixel/state/callback comparisons**
and **1,088 independent script witnesses**, plus eight module-init comparisons
and two unload cycles. It checks real checkbox mouse clicks, combo rows,
selection and dropdown, retained label/font bindings, Return/Escape, command
and virtual accept/cancel, both descriptors, mode/answer and allocation
ownership. Five rejection scripts exercise each error target and simultaneous
errors through actual Alerts windows, compare their pixels/state and focus,
require that rejection retains the window/CNotify, then retry successfully.
Dispatch, vtable, handler and scalar-delete ownership belongs to the tested
module. `dynamic-ui-final.log` records the final-artifact run; baseline images use
`ui-images/dynamic-baseline-*.bmp`.

All **92/92 deliberate mutations** now produce actual differences: **26 core**,
**26 class**, **24 initializer** and **16 native**. The initial three-case native
population mutation did not distinguish the upper checkbox bits and returned
success, so it was not counted. The population probe now runs nine cases and
detects the mismatch at case 4; the other fifteen native mutations were already
detected. Logs are `dynamic-mutations.log`, `dynamic-native-breaks.log` and
`dynamic-native-populate-final.log`. The native snapshot directory
`dynamic-native-breaks/` retains source, DLL/harness and input hashes.
Earlier World native mutation builders include the new dynamic sources.

Dynamic class and runtime metadata, build-only resources and the SIMSUI anchor
were reproduced byte-for-byte in an isolated directory. The retail registry remains
unchanged and all twelve dialogmap tests pass. `git diff --check` passes.

All eleven earlier native suites passed against the fourteen-registration
DLL: **288 area**, **210 priority**, **320 booster**, **680 drive-search**,
**504 area-list**, **672 cache-list**, **672 world-files**, **512 exact-position**,
**576 facilities**, **576 airport** and **352 scenery-complexity** comparisons.
That is **5,362 regression pairs**, or **5,906 paired native comparisons** with
dynamic scenery, with module-init probes and two unload cycles per suite.
Logs are `dynamic-native-regressions.log` and
`dynamic-airport-complexity-recheck.log`.

The first airport run stopped at cycle 1, case 1, step 20 with identical state,
control and callback transcripts but 708 different pixels in the selected
“Initial airport” text rectangle `(36,120)-(95,132)` after closing nested
facilities. Saved `airport-difference-cycle1-case1-step20-side*.bmp` images
retain that observation. The complete unchanged airport suite then passed
576 pairs; scenery complexity also passed. No pixels were masked, and neither
the airport implementation nor its fixture was changed for the rerun.

The **75-second startup** passed in private copy
`bin/world-diff/smoke-game-k3zh4t3a`: **27/27 modules, 95 gauges**, World loaded,
matching replacement bytes and no runtime errors. Log: `dynamic-smoke.log`.
`WORLD_area.dll`, `dynamic-native-tested.dll` and the startup copy are identical,
SHA-256 `d10ca83937d4d6a2d8f3faa492bfe545326345e36b001590a929cbce9456f01e`.
The active game's World.DLL remains retail SHA-256 `35d67023...3118f5`.
MAIN/HOST/FE/FACIL, their verified owner harnesses and the shared Makefile are
unchanged. WORLD remains a partial replacement.

## Copy weather: owner recovery and native implementation

Copy weather **`0x13050001`**, factory **`0x223f11c0`**, template **`0x6a8`**,
is the fifteenth registration in the partial native DLL. Its implementation is
`world_copy.c`, `world_copy_objects.c` and `world_copy_init.c`. The runtime
owns its 60-slot vtable and two help/message handlers. PostNcDestroy shares
the existing module-owned scalar-delete dispatch; Close is imported from
SIMSUI. This class has no CNotify.

Independent caller recovery uses retail `orig/Modules/MAIN.DLL`, not the
inventory labels. `0x207e7190` prepares the descriptor at `0x20801538`, opens
`0x13050001` through HOST `+0x10c`, and calls `0x207e7200` only on zero modal
return and answer 1. Preparation (`0x207e71d0`) clears the answer and copies
the current area count into descriptor `+0xc`; the static row pointer at
`+0x10` is `0x208012b0`. MAIN applies the source/destination indices to its
weather arrays with a `0xc8`-byte area stride and checks each copy option for
**exactly 1**. World preserves the raw values. No MAIN implementation or
verified owner fixture was changed, and no real weather-copy operation runs
in these tests.

| Descriptor offset | World use |
| --- | --- |
| `+0` | Answer, 0 cancel / 1 accepted |
| `+4`, `+8` | Owner fields, unused by this class |
| `+0xc`, `+0x10` | Signed area count / row array; row `+8` is a text pointer |
| `+0x14`, `+0x18` | Disable-option groups, tested for nonzero |
| `+0x1c`, `+0x20` | Source / destination selection, including raw -1 |
| `+0x28`, `+0x38`, `+0x50`, `+0x40`, `+0x30`, `+0x48` | Six checkbox values in control order |

Recovered behavior retained in C:

- The `0x1a74`-byte class constructs thirteen controls: two buttons, two labels,
  two combos, artwork and six checkboxes. Construction installs vtable
  `0x2240e540` after all children; it leaves descriptor `+0x10dc` and mode
  `+0x1a70` untouched. Destruction retains the incoming vtable, reverses the
  child order and unwinds remaining children/base after a throwing destructor.
  Scalar deletion tests flag bit 0. Thirteen DDX bindings run without base DDX.
- The factory ignores its supplied parent, allocates/constructs with null
  parent, stores the descriptor and module, then calls Create and Show(1)
  even if Create returns zero. The returned HWND is read after Show. A null
  allocation faults writing `+0x10dc`; construction failure uses dialog
  delete. Ownership transfers before Create, with no typed catch.
- Initialization ignores base Init's result, calls skin Init with bitmap
  `0x14f`, resource module and flags 15, and returns zero on skin failure.
  It initializes artwork, both buttons, source label/combo, destination
  label/combo, then all six checks. Only then does it test the descriptor:
  null and `0xcdcdcdcd` are invalid. Valid descriptors populate and return 1.
  Both combos retain font `+0x3e0` and their distinct label bindings.
- Population resets both lists, adds each row's text and stores the original
  row pointer as item data in each list. The initial row pointer is cached;
  the signed loop bound is reloaded from the current descriptor after each
  row. Descriptor reads reload after imported calls. It sets both selections
  and six raw checkbox states, then conditionally disables two groups. Each
  group makes five EnableWindow calls, including a repeated fourth-checkbox
  call; these repetitions and their order are retained. Population does not
  re-enable controls when a flag is clear.
- Collection reads both signed combo selections, reloading the descriptor
  after each send, then copies the six full 32-bit check values. Accept writes
  mode 1 and collects before reading both selections again. Equal selections,
  including two -1 values, reject with error `0x1012` against the destination
  combo. The imported error return is ignored; a posted `0x5fa` message focuses
  the reloaded destination HWND. Rejection leaves the answer unchanged and the
  dialog visible. A successful retry writes answer 1 and closes. Cancel
  samples descriptor/vtable, writes mode 2 and answer 0, then closes.
- Help preserves the WinHelp command-12 result; context help uses command 10
  and returns 1. The native class, maps and handlers are owned by the tested
  module; the reference side executes retail code.

```sh
tools/ofs world-copy-metadata world
tools/ofs world-copy-core N=20000
tools/ofs world-copy-core N=2000 MODE=interrupt
tools/ofs world-copy-life N=20000
tools/ofs world-copy-life N=2000 MODE=unwind
tools/ofs world-copy-life N=2000 MODE=typed
tools/ofs world-copy-breaks world-copy-life-breaks
tools/ofs world-copy-ui world-copy-native-breaks
```

Seed `0x4a971b63`: the independent guarded event/initializer fixture passed
**160,000 normal comparisons** and **123,831 interrupted-mode comparisons**,
including **107,831 actual interruptions** and 16,000 normal witnesses. It
compares every fixture byte, ordered imports/virtual closes and returns, two
replaceable descriptors/vtables with distinct row arrays, negative/zero row counts, original item-data
pointers, raw checkbox/selection values, both disable groups, descriptor
sentinels and skin failure. The eight core/initializer routines have no local
EH cleanup; their exception mode verifies interruption at each imported call.

The class fixture passed **180,000 normal comparisons** and **222,092 in each
of unwind and typed mode**, each including **204,092 real unwinds**. The typed
mode uses actual `_CxxThrowException` with direct, derived, virtual-base, null,
unrelated and const CException pointer types. Null allocation faults are
compared explicitly. Across these five runs: **908,015 guarded comparisons**,
**408,184 real unwinds**, **107,831 core/initializer interruptions**, zero
differences. Logs are `bin/world-diff/copy-core.log`, `copy-interrupt.log`,
`copy-life-full.log`, `copy-unwind.log` and `copy-typed.log`.

The full native suite passed **576 paired pixel/state/callback comparisons**,
**1,152 independent script witnesses**, eight module-init comparisons and two
unload cycles. It covers initial raw states, each enabled checkbox via real
mouse clicks, both list rows/item-data/selections, retained font/label pointers,
dropdown rendering, Return/Escape, command and virtual accept/cancel, both owner
descriptors and module-owned scalar deletion. Three rejection scripts compare
actual Alerts pixels/state and destination focus, preserve the answer/window,
then retry successfully. No pixel rectangles are masked. Native log:
`bin/world-diff/copy-ui-final.log`; baseline images:
`ui-images/copy-baseline-*.bmp`.

An initial fixture script tried to create a duplicate -1 selection using an
out-of-range positive index. Retail retained its old selection, and the
rejection witness correctly failed. The corrected scripts explicitly select
the first/last equal rows or two -1s. This changed only the new fixture.

Copy/runtime metadata and build-only resources/SIMSUI anchor were reproduced
byte-for-byte in an isolated directory. The retail registry is unchanged and
all twelve dialogmap tests pass.

Core/initializer mutations detected **42/42** actual differences; class/lifetime
mutations detected **24/24**. The strengthened row fixtures use separate arrays
for both descriptors and detect caching the row pointer before list resets,
reloading it during iteration, and caching the live row count. Together with
native mutations, acceptance is **80/80 actual differences detected**. Each
requires exit 1 and a `DIFFER` transcript. Logs are `copy-core-breaks.log`,
`copy-life-breaks.log` and `copy-native-breaks.log` under `bin/world-diff/`.

Native mutations detected **14/14 actual differences**, including font/artwork,
raw population and collection, list item-data pointers, disable groups,
accept/veto/answer, cancel mode, posted error focus and destruction dispatch.
The native builder retains complete source/DLL/harness snapshots, baseline DLL,
input SHA-256 hashes and built DLL/executable hashes under
`bin/world-diff/copy-native-breaks/`. Build errors, faults and timeouts do not
count as detections. Earlier native mutation builders include the copy-weather
sources in their expanded DLL builds.

All twelve earlier native suites passed against the fifteen-registration DLL:
**288 area**, **210 priority**, **320 booster**, **680 drive-search**,
**504 area-list**, **672 cache-list**, **672 world-files**, **512 exact-position**,
**576 facilities**, **576 airport**, **352 scenery-complexity** and **544 dynamic
scenery** comparisons. That is **5,906 regression pairs**, or **6,482 paired
native comparisons** including copy weather, with module-init comparisons and
two unload cycles per suite. Per-family logs are `copy-<family>-regression.log`;
`copy-native-regressions.log` collects their completion records.

```sh
for family in area priority booster search list cache files position facilities airport complexity dynamic; do
    option="--$family-ui"
    if [ "$family" = area ]; then option=--ui; fi
    bash tools/run_worlddiff.sh "$option" > "bin/world-diff/copy-$family-regression.log" 2>&1
done
```

A server restart interrupted control of the regression runner after facilities.
The surviving runner and resumed remaining suites used the same Wine lock;
all individual suite logs are clean and passed. The aggregate summary was
rebuilt from those individual completion records; its original overlapping
output is retained as `copy-native-regressions-restart-raw.log`. A final
one-case copy-weather recheck passed **36 additional pairs**, **72 witnesses**,
module-init comparisons and two unload cycles, restoring the baseline images
after mutation runs. Its log is `copy-ui-artifact-recheck.log`.

A **75-second startup** passed in private copy
`bin/world-diff/smoke-game-zhcugas1`: **27/27 modules, 95 gauges**, World loaded,
matching replacement bytes and no runtime errors. Log: `copy-smoke.log`.
`WORLD_area.dll`, `copy-native-tested.dll`, `copy-source-reproduced.dll` and the
startup copy are byte-identical, SHA-256
`0b15076beaa823c58335c0b0d6ffb19cad985e82df8ee7aa3358847fb290d70b`.
The final sources reproduce that DLL with `SOURCE_DATE_EPOCH=1793132385`;
`copy-final-build.log` records the final rebuild. `copy-final.log` records
acceptance totals and the matching artifact hashes. `git diff --check` passes.
The active game's World.DLL remains retail SHA-256 `35d67023...3118f5`.
MAIN/HOST/FE/FACIL, their verified owner harnesses and the shared Makefile are
unchanged. WORLD remains a partial replacement.

## Basic weather: owner recovery and native implementation

Basic weather **`0x1302`**, factory **`0x223f1590`**, template **`0x6a6`**,
is the sixteenth registration in the partial native DLL. Its implementation is
`world_weather.c` and `world_weather_objects.c`. The runtime owns the 60-slot
vtable and four message handlers, including measure-item forwarding. This
class has no CNotify and uses the existing module-owned scalar-delete dispatch
for PostNcDestroy. Close remains a SIMSUI import.

Independent caller recovery uses retail `orig/Modules/MAIN.DLL`, SHA-256
`c55a0ae7c94ade0b549d78b5730cf5ff25ed2a00aa2b72b510932dd7408a7b3b`.
MAIN `0x207fafb0` selects the advanced-weather owner path when GLOBAL
`+0x1234` is nonzero. Otherwise it prepares the basic descriptor through
`0x207fb010`, opens `0x1302` through HOST `+0x10c` with descriptor
`0x208079b0`, and applies through `0x207fb220` only on zero modal return and
answer exactly 1. The descriptor's static `+4` callback is `0x207e1680`,
which returns zero and consumes its one stack argument (`ret 4`).
The new fixtures also exercise nonzero callback results and replacement
descriptors. No MAIN source, owner fixture or real weather-application call
is used by these comparisons.

| Descriptor offset | World use |
| --- | --- |
| `+0` | Answer, 0 cancel / 1 accepted |
| `+4` | Stdcall validation callback, passed the current descriptor |
| `+8` | Text pointer displayed beneath the combo controls |
| `+0xc` | Disable clouds and their label; show “Auto Cloud Set” when nonzero |
| `+0x10` | Disable winds and their label; show “Auto Wind Set” when nonzero |
| `+0x14` | Clouds selection, five rows |
| `+0x18` | Visibility selection, five rows |
| `+0x1c` | Winds selection, four rows |

Recovered behavior retained in C:

- The `0x1960`-byte class constructs an embedded font and twelve controls:
  six text controls, three combos, two buttons and artwork. It installs
  vtable `0x2240e390` after construction and preserves descriptor `+0x10e0`,
  initializer state `+0x10dc` and mode `+0x195c`. Destruction preserves the
  incoming vtable and reverses construction, including the embedded font;
  throwing destructors unwind the remaining children and base. Scalar deletion
  tests flag bit 0. DDX calls the imported base before twelve bindings.
- The factory ignores its parent, constructs with null parent, sets descriptor
  and module, transfers ownership before Create, then calls Show(1) regardless
  of Create's return. It reads the HWND after Show. A null allocation faults
  at the descriptor store; failed construction uses dialog deletion.
- Initialization ignores base Init's return, then calls skin Init with bitmap
  `0x14f`, resources and flags 15. Skin failure returns zero. Success sets
  `+0x84` to 11 and `+0x10dc` to 1, initializes artwork and copies its title
  through a temporary CString. The CString is cleaned up on normal return
  and exception unwind, with ownership released before a throwing destructor.
  Two buttons, labels and combos retain the recovered initialization order.
- A lazy shared font uses base font 1, white foreground, zero background,
  fields `+0x50=1`, `+0x54=0` and the full 16-bit style store `+0x58=4`.
  Its construction flag is set before construction; successful construction
  registers destruction for module unload. The runtime exit list now has room
  for this third shared font, preserving reverse registration order.
- Initialization sets all combos to row zero, applies both disable/show
  groups, then populates. Descriptor validation only checks null; the earlier
  title and flag reads already require a valid descriptor. The core helper
  considers `0xcdcdcdcd` non-null. Population reloads the descriptor after
  imported calls. It sets clouds and winds, then sets visibility only for
  clouds other than 0 or 4; otherwise it disables visibility and its label.
  Population does not re-enable previously disabled controls. A cloud
  selection notification explicitly enables or disables that pair.
- Collection reads clouds, winds, visibility in that order. Unsigned invalid
  indices map to 0 for clouds/winds and 4 for visibility. Accept sets mode 1,
  collects, then invokes the current owner validator. The local error helper
  always returns zero, so either validator outcome accepts, writes answer 1
  to the reloaded descriptor and closes. Cancel samples descriptor/vtable,
  writes mode 2 and answer 0, then closes.
- Help preserves the command-12 WinHelp result. Context help suppresses help
  when the cursor lies inside the artwork rectangle; elsewhere it uses
  command 10 and returns 1. The measure-item handler forwards `this` and both
  stack arguments to SIMSUI. Dropping `this` left native combo lists empty;
  the native count/row witness caught this during implementation.

```sh
tools/ofs world-weather-metadata world
tools/ofs world-weather-core N=20000
tools/ofs world-weather-core N=2000 MODE=interrupt
tools/ofs world-weather-init N=20000
tools/ofs world-weather-init N=2000 MODE=unwind
tools/ofs world-weather-life N=20000
tools/ofs world-weather-life N=2000 MODE=unwind
tools/ofs world-weather-life N=2000 MODE=typed
tools/ofs world-weather-breaks
tools/ofs world-weather-ui world-weather-native-breaks
```

Seed `0x4a971b63`: the guarded event fixture passed **160,000 normal** and
**55,000 interrupted-mode comparisons**, including **39,000 real
interruptions**, across eight routines. It compares every fixture byte,
ordered calls and returns, raw and invalid indices, two independently
replaceable descriptors and vtables, nonzero owner validation and collection
before validation. The core has no local exception cleanup.

The initializer passed **20,000 normal** and **48,526 unwind comparisons**,
including **46,526 real unwinds**. It compares skin failure, both flag groups,
retained initialization parameters, descriptor/vtable replacement, all font
bytes and flag states, title-string cleanup, descriptor clearing after the
last control setup call, and shared-font exit registration. Logs are
`bin/world-diff/weather-core.log`, `weather-interrupt.log`,
`weather-init-normal-final.log` and `weather-init-unwind-final.log`.

The class fixture passed **180,000 normal comparisons** and **227,096 in
each of unwind and typed mode**, each including **209,096 real unwinds**.
The nine operations cover constructor/destructor/scalar deletion, factory,
DDX, help, context suppression and PostNcDestroy. The typed run uses real
`_CxxThrowException`, including direct, derived, virtual-base, null, unrelated
and const CException pointer types. Null allocation faults are compared
explicitly. Logs are `weather-life-normal.log`, `weather-life-unwind.log` and
`weather-life-typed.log` under `bin/world-diff/`.

Across these seven guarded runs: **917,718 comparisons**, **464,718 real
unwinds**, **39,000 core interruptions**, zero differences.

The expanded native suite passed **800 paired pixel/state/callback
comparisons** and **1,600 independent script witnesses**, eight module-init
comparisons and two unload cycles. It checks all three combo row lists,
selections and dropdowns, both disable/show groups, retained label/font
bindings, cloud-selection enablement, invalid indices, Return/Escape,
command/virtual accept/cancel, owner callback order and descriptor replacement,
mode/answer, dialog scalar deletion and shared-font destruction on unload.
Explicit measure-item notifications also compare both returned dimensions
for each actual combo control. No pixel rectangles are masked. Native log:
`bin/world-diff/weather-ui-acceptance.log`; baseline images:
`ui-images/weather-baseline-*.bmp`.

The measurement-expanded full suite initially stopped at cycle 0, case 4,
step 15: retail changed the Clouds dropdown from Thunderstorm to Clear while
the replacement retained Thunderstorm. State and callback transcripts preserve
that observation in `weather-ui-measure-dropdown.log`; corresponding images
use `weather-difference-cycle0-case4-step15-side*.bmp`. The fixture now places
the desktop pointer outside the windows before each side and pumps pending
input so pointer state does not depend on earlier runs. A five-case rerun
passed **200 pairs**, followed by the complete **800-pair suite**, with the
implementation unchanged. No pixels were masked.

The first native mutation run detected **13/14** differences. Omitting
measure-item forwarding was not exposed by ordinary interactions and was not
counted. The explicit measurement probes now detect that omission against
retail. The fixture also checks a validator that replaces the descriptor,
with a deliberate descriptor-cache mutation. The final native mutation suite
detects **15/15 actual differences**; together with guarded mutations,
acceptance is **76/76**. Its log is
`bin/world-diff/weather-native-breaks-final.log`. Native source/DLL/harness
snapshots and input/artifact hashes are retained under
`bin/world-diff/weather-native-breaks/`.

The final guarded mutation suite detected **61/61 actual differences**, covering
collection/defaults, descriptor reloads, population/enablement, owner validation,
mode/answer, initialization/font/string cleanup, class/factory ownership, DDX,
help/context and scalar deletion. Log: `bin/world-diff/weather-breaks-final.log`.
Build failures, faults and timeouts never count as mutation detections.

Weather/runtime metadata and build-only resources/SIMSUI anchor were reproduced
byte-for-byte in an isolated directory. The final sources reproduce the DLL
with `SOURCE_DATE_EPOCH=1793148813`. Logs are `weather-final-build.log` and
`weather-reproduce-final.log`. The retail registry is unchanged and all twelve
dialogmap tests pass.

All thirteen earlier native suites passed against the sixteen-registration DLL:
**288 area**, **210 priority**, **320 booster**, **680 drive-search**,
**504 area-list**, **672 cache-list**, **672 world-files**, **512 exact-position**,
**576 facilities**, **576 airport**, **352 scenery-complexity**, **544 dynamic
scenery** and **576 copy-weather** comparisons. That is **6,482 regression
pairs**, or **7,282 main native comparisons** including basic weather, with
module-init comparisons and two unload cycles per suite. Per-family logs are
`weather-<family>-regression.log`; `weather-native-regressions.log` collects
the completion records.

A final one-case basic-weather artifact recheck passed **40 additional pairs**,
**80 witnesses**, module-init comparisons and two unload cycles, restoring the
baseline images after mutations. Log: `weather-ui-artifact-recheck.log`.
`weather-final.log` and `weather-acceptance.json` audit final totals, artifact
hashes and the unchanged retail active game. `git diff --check` passes.

A **75-second startup** passed in private copy
`bin/world-diff/smoke-game-ynpvl_w_`: **27/27 modules, 95 gauges**, World loaded,
matching replacement bytes and no runtime errors. Log: `weather-smoke.log`.
`WORLD_area.dll`, `weather-native-tested.dll`, `weather-source-reproduced.dll`
and the startup copy are byte-identical, SHA-256
`6da3a6ff463e6e694aeea30cecd4c01f4dbc00b76b090167e255349a95ce9c3d`.
The active game's World.DLL remains retail SHA-256 `35d67023...3118f5`.
MAIN/HOST/FE/FACIL, their verified owner harnesses and the shared Makefile are
unchanged. WORLD remains a partial replacement.

## Time/season: parent, season page and clock page

Time/season **`0x1301`**, factory **`0x223f1500`**, parent template **`0x6aa`**,
is the seventeenth registration in the partial native DLL. The complete owned
page graph is implemented in `world_time.c`, `world_time_init.c` and
`world_time_objects.c`. The parent owns a season/date page (`0x6a9`), a clock
page (`0x6b8`) and a CNotify. No MAIN implementation or verified owner fixture
is used as the UI implementation.

Independent caller recovery uses retail MAIN `0x207e2b20`: preparation
`0x207e2b60` clears descriptor `0x20800308`, obtains date/time fields through
its existing owner services, then opens `0x1301` through HOST `+0x10c`.
Only zero modal return and answer exactly 1 trigger `0x207e2c80` and
`0x207e3e20`. The five conversion callbacks remain MAIN responsibilities;
the new fixtures supply separate callbacks and never apply real simulator
date/time changes. MAIN's descriptor check callback is `0x207e2df0`.
The conversion entries are `0x207e2f70`, `0x207e31a0`, `0x207e33c0`,
`0x207e3460` and `0x207e3600`; each consumes one stack argument (`ret 4`).

| Owner descriptor | World use |
| --- | --- |
| `+0`, `+4`, `+0xc` | Answer, stdcall check callback, conversion action |
| `+0x10` | Season/date block; its first dword is passed to AddPage |
| `+0x74` | Clock block; its first dword is passed to AddPage |
| `+0x110`, `+0x114` | Season-to-date / date-to-season callbacks |
| `+0x118` | Time-of-day conversion callback |
| `+0x11c`, `+0x120` | Local-to-GMT / GMT-to-local callbacks |

The season/date block has mode `+8`, month/day/year status records at
`+0xc`, `+0x20`, `+0x34`, and selection at `+0x60`. A status record contains
code, text pointer, capacity and min/max text pointers. The clock block has a
current-local display pointer at `+4`, inline GMT/DST displays at `+8`/`+0x11`,
mode `+0x28`, time-of-day selection `+0x30`, local-hour/minute records at
`+0x3c`/`+0x50`, GMT-hour/minute records at `+0x64`/`+0x78`, and the full
32-bit reset-seconds checkbox state at `+0x90`.

| Class | Constructor / destructor | Size | Own controls / vtable slots |
| --- | --- | --- | --- |
| Parent | `0x223f5b20` / `0x223f5bf0` | `0x212c` | 6 / 60 |
| Season/date | `0x223f4110` / `0x223f4290` | `0x1c08` | 17 / 61 |
| Clock | `0x223f4d20` / `0x223f4ed0` | `0x1df0` | 20 / 61 |

The parent and both pages run their own DDX bindings without base DDX.
Construction installs each final vtable after all children. The clock page
also clears its `+0x1118` conversion-direction flag. The parent destructor
resets its vtable; page destructors preserve the incoming vtable and reset the
separator's imported CSimsStatic vtable before its MFC destructor. All reverse
child/base cleanup and scalar-delete flag-bit-0 behavior are retained.
The separator constructor's temporary local vtable store is immediately
replaced by the imported vtable with no intervening external call; that dead
store is omitted. The final imported vtable is retained.

Recovered behavior retained in C:

- The factory ignores its parent, constructs with null parent, writes owner
  descriptor `+0x10dc` and module `+0x80`, transfers ownership before Create,
  calls Show(1) even after a zero Create result, and reads the HWND after Show.
  A null allocation faults at the descriptor store. Failed construction uses
  dialog deletion.
- Parent initialization ignores base Init's result and calls skin Init with
  bitmap `0x14f`, resources and flags 15. Success initializes artwork, OK,
  Cancel, the tab control and frame, then allocates season/date, clock and
  CNotify objects in that order. Each page gets Init(9). Allocation cleanup
  remains live only through construction, before page Init. Invalid owner
  descriptors (null or `0xcdcdcdcd`) send the recovered CNotify diagnostic
  after those allocations and return zero.
- Binding writes each page's data, owner, button and tab pointers. Clock is
  added before season/date, using their live owner flags and localized titles.
  Both shortcut helpers are initialized, season/date is recorded as last page,
  tab zero is activated, the frame is shown, tab zero is activated again, then
  the tab pointer is retained at parent `+0x7c`.
- Page setup retains font/label bindings, radio/check sprites, shared displays,
  edit flags, remapped separator geometry and edit limits of capacity minus
  one, including 32-bit wrap. Owner validity is checked after control setup.
  Null/poison page descriptors display the recovered message and stop setup.
- Population copies raw selections, strings and checkbox values. Valid mode
  zero selects the season/time-of-day radio and disables exact edits; mode one
  selects exact entry and enables those edits. Other mode values do neither.
  Season radio handlers infer mode using GetWindowLong(`-21`) against each
  reloaded HWND. Clock handlers write mode directly and change ten controls.
- Validation returns zero immediately while page `+0x1100` is clear. Otherwise
  it collects edits, selection, radio mode and the raw clock checkbox, sets the
  owner's action and calls its checker. Date actions are month 5, day 6, year 7;
  clock actions are local hour/minute 1/2 and GMT hour/minute 3/4. GMT actions
  set the clock page's direction flag; local actions clear it. Unknown IDs
  clear the action without resetting that flag.
- A nonzero checker result maps the first matching date error in year, month,
  day order, or clock error in GMT hour, GMT minute, local hour, local minute
  order. With no matching status, the raw checker result survives. Successful
  validation with an action calls the appropriate conversion and repopulates
  the affected controls before clearing the reloaded action. Selection handlers
  and `0x5f9` reload messages retain their distinct callback/return behavior.
- Error handlers prioritize the same records, pass the status record address
  to DoErrorDialog, store its full result at page `+0x8c`, then invoke virtual
  Validate (`+0xe0`). They return that dispatcher's result, which is the
  parent's close/veto decision. Returning the control ID instead was caught
  by the guarded comparison and corrected.
- Accept obtains the active page, uses permanent edit focus when available
  (FromHandlePermanent consumes one stack argument), otherwise page `+0x7d0`.
  It retains the sampled page vtable across validation/error dispatch. Success
  writes answer 1 through the reloaded owner and closes. Accept deliberately
  leaves parent mode `+0x2124` unchanged; Cancel writes mode 2 and answer 0.
- Virtual Close destroys the tab's pages first, deletes the sampled CNotify
  with flag 1 if present, then calls imported base Close. Parent nonclient
  destruction uses the existing module-owned scalar-delete dispatch. All three
  classes, message maps, handlers and CNotify deletion are owned by the tested
  module. Pages retain the shared imported CSimsTabPage PostNcDestroy.

```sh
tools/ofs world-time-metadata world
tools/ofs world-time-core N=20000
tools/ofs world-time-core N=2000 MODE=unwind
tools/ofs world-time-life N=20000
tools/ofs world-time-life N=2000 MODE=unwind
tools/ofs world-time-life N=2000 MODE=typed
tools/ofs world-time-breaks
tools/ofs world-time-ui world-time-native-breaks
```

Seed `0x4a971b63`: the independent guarded core/initializer fixture passed
**460,000 normal comparisons** and **584,438 unwind comparisons**, including
**538,438 real unwinds**, over 23 routines. It compares every fixture byte,
ordered imports/callbacks/returns, both replaceable owner blocks and vtables,
all seven edit records, unknown IDs, invalid mode/index values, raw checkbox
states, capacities including zero and upper bits, page-ready suppression,
parent/child validity checks, all three allocation cleanup paths and the
cached page-vtable rule. The parent frame's diagnostic validator is included.
An earlier 22-operation normal run was superseded after adding that routine.

The three-class fixture passed **500,000 normal comparisons** and **635,368
in each of unwind and typed mode**, each including **585,368 real unwinds**.
Its 25 operations include construction/destruction/deletion for all three
classes, the registered parent factory, DDX and help/context. Real
`_CxxThrowException` covers direct, derived, virtual-base, null, unrelated and
const CException pointer types. Factory null-allocation faults are compared
explicitly. Across the five main guarded runs: **2,815,174 comparisons**,
**1,709,174 real unwinds**, zero differences. Logs use
`bin/world-diff/time-core-{normal,unwind}-final.log` and
`time-life-{normal,unwind,typed}-final.log`.

All **74/74 guarded mutations** produced actual differences, including event
routing and returns, error priority, both pages' setup, edit limits, allocation
cleanup, vtable timing, lifetime order, scalar flags, factory ownership and DDX.
Log: `bin/world-diff/time-breaks.log`. Faults, timeouts and build failures do
not count as detections.

Native coverage uses independently prepared MAIN-shaped descriptors, real
SIMSUI tabs, both four-row combos, radio/edit groups, raw checkbox values,
conversion callbacks, Enter/Escape, command and virtual accept/cancel/close,
reload messages, seven individual and two simultaneous error scripts, actual
Alerts focus/retry, owner replacement during acceptance and scalar deletion
of the parent, both pages and CNotify. It checks module ownership for all three
classes, maps and handlers. Pixels are compared without masking; the pointer
is moved outside the dialog before each side to stabilize hover state.

All **23 native mutations** produced actual differences. The first suite
detected 22; removing explicit tab Close initially survived because later
destruction cleaned up the pages. A forwarding observer now records that
dispatch before destruction, and the targeted rerun detects its removal.
The observer forwards the original call and compares its position in the
callback/deletion log. Logs: `time-native-breaks.log` and
`time-native-tab-break.log`; snapshots include source inputs, harnesses,
resources and artifact hashes. Together with the guarded suite, this is
**97 detected mutations**. Build failures, faults and timeouts are excluded.

The final native suite, including the explicit tab-Close witness, passed
**896 paired pixel/state/callback comparisons**, **1,792 witnesses** and two
unload cycles with zero differences: 16 cases across 28 interaction scripts.
Log: `bin/world-diff/time-ui-final.log`. A subsequent artifact recheck passed
another **56 pairs and 112 witnesses**, including both unload cycles, in
`time-ui-artifact-recheck.log`.

Metadata, resources and the DLL were independently reproduced from an isolated
source snapshot with `SOURCE_DATE_EPOCH=1793236222`. The tested and reproduced
DLL SHA-256 is
`2aa9a4adff86f76e398dfeedfa456c570f0401e9246535568d704ea64bac9b66`.
Log: `time-reproduce.log`. The 75-second private-copy startup smoke passed with
**27/27 modules and 95 gauges**, with the expected English World bytes loaded.
Copy: `bin/world-diff/smoke-game-x0o5f65r`; log: `time-smoke.log`.

All fourteen earlier native families passed against the same DLL: area 288,
priority 210, booster 320, search 680, list 504, cache 672, files 672,
position 512, facilities 576, airport 576, complexity 352, dynamic 544,
copy weather 576 and basic weather 800. This totals **7,282 regression pairs**,
or **8,178 native pairs** including time/season, with zero differences.
Logs: `time-<family>-regression.log` and `time-native-regressions.log`.

Final evidence is recorded in `bin/world-diff/time-final.log` and
`time-acceptance.json`, checked by `time-audit.py`. The registry inventory is
unchanged and all 12 dialog-map tests pass. The active game's retail World
SHA-256 remains
`35d67023ba2ff0113c519f6e2c4ab5f19c842c923401a255e7761eae423118f5`.

## Weather areas

Weather areas **`0x1303`**, factory **`0x223f1130`**, template **`0x6ba`**,
is the eighteenth registration in the partial native DLL. The single class,
33 embedded controls and owned CNotify are implemented in `world_wareas.c`
and `world_wareas_objects.c`. Constructor `0x22400130`, destructor
`0x22400380` and scalar destructor `0x22400360` use an object of **`0x2720`**
bytes. The class retains 60 virtual slots, its own DDX without base DDX,
eight message entries and a help map. Metadata generators extract ABI data;
resource payloads remain build-only.

Independent caller recovery starts at retail MAIN `0x207e6010`. Preparation
`0x207e6660` clears answer at descriptor `0x20801508`, prepares up to three
area rows and opens `0x1303` through HOST `+0x10c`. Only zero modal return and
answer exactly 1 call `0x207e6ac0` to apply weather. The checker is
`0x207e6e20`; Add, Delete and Copy Weather are `0x207e7050`, `0x207e70a0` and
`0x207e7190`. All consume one pointer argument (`ret 4`). Fixtures supply
independent callbacks and never apply simulator weather or execute MAIN.
The Copy Weather owner callback prepares descriptor `0x20801538` at
`0x207e71d0`, opens the separately accepted `0x13050001` and applies through
`0x207e7200` only on success. This fixture intercepts that owner callback;
the nested dialog has its own native suite. Advanced weather `0x13040001`
is a different registration; its complete native acceptance is recorded below.

| Owner descriptor | World use |
| --- | --- |
| `+0`, `+4`, `+8` | Answer, stdcall checker, units flag |
| `+0xc`, `+0x10`, `+0x14` | Selection, signed row count, contiguous row array |
| `+0x18`, `+0x1c` | Add / Copy Weather enable flags |
| `+0x20`, `+0x24`, `+0x28` | Add / Delete / Copy Weather callbacks |

Each **`0xc8`**-byte row has an editable flag at `+0`, a name status record at
`+4` and eight records at `+0x18`, `+0x2c`, `+0x40`, `+0x54`, `+0x68`,
`+0x7c`, `+0x90` and `+0xa4`. Each record contains status, text pointer,
capacity and min/max text pointers. Two checkbox values are full dwords at
`+0xbc` and `+0xc4`. Object `+0x10f8` points to the owner, `+0x10fc` to the
current row and `+0x10f4` retains selection.

Recovered behavior retained in C:

- The factory ignores its parent, constructs with null parent, stores owner
  and module, transfers ownership before Create, calls Show(1) even after zero
  Create, then reads the HWND. Null allocation faults at the owner store.
  Construction failure uses dialog deletion. Construction installs the final
  vtable after every child; destruction preserves the incoming vtable and
  destroys children in reverse order. Scalar deletion uses flag bit zero.
- Initialization retains the skin, artwork, five button bindings, units titles,
  label/list/edit fonts, edit flags and both checkbox sprites. The lazily owned
  font copies font 8, inherits skin colors and stores style `0x110`.
  The notification allocation has cleanup only until its construction finishes.
  Owner validity is checked after control setup and that allocation; setup
  already reads the owner's units flag, so invalid pointers can fault first.
- Initial name/four coordinate limits use capacity minus one with 32-bit wrap.
  The four remaining limits use **stdcall `lstrlenA`** on the live row strings,
  in retail's order. They are lengths, not parsed numbers or capacities.
- Population resets and rebuilds the list with row pointers as item data,
  selects the owner's index and reloads the live row through the list. Every
  text, enable and checkbox operation retains descriptor reloads. Row zero
  disables name/Delete during selection handling; population subsequently
  enables Delete whenever the list has more than one entry. This difference
  between population and selection is retained.
- Add/Delete invoke their owner callback and repopulate before optionally
  posting `0x5fa` to move focus. Copy Weather disables the parent around its owner
  callback, reenables it, focuses Copy Weather and repopulates. The checkbox
  handlers write the full raw value to their distinct row fields.
- Validation returns zero for a noneditable row. Name validation collects only
  name, calls the checker and returns `0x1b0b` on failure; success rebuilds the
  list. Other IDs collect eight edits in priority order, call the checker and
  map the first status in `+0x90`, `+0xa4`, `+0x7c`, `+0x68`, `+0x18`,
  `+0x2c`, `+0x40`, `+0x54` order. With no status, the raw checker result
  survives. Unknown IDs take this same eight-edit path.
- Error display prioritizes name, then the same eight records, stores the full
  DoErrorDialog result at object `+0x8c` and returns virtual Validate (`+0xe0`)
  with the recovered control ID or zero. Accept retains its sampled vtable
  across validation/error dispatch, reloads the owner for answer 1 and closes;
  Cancel writes answer zero and closes. Neither writes a separate mode field.
- Close uses the existing module-owned CNotify/base-close implementation.
  PostNcDestroy uses module-owned scalar deletion. Native tests check ownership
  of the factory, class, map, entries, handlers and notification deletion.

```sh
tools/ofs world-wareas-metadata world
tools/ofs world-wareas-core N=20000
tools/ofs world-wareas-core N=2000 MODE=interrupt
tools/ofs world-wareas-init N=20000
tools/ofs world-wareas-init N=2000 MODE=unwind
tools/ofs world-wareas-life N=20000
tools/ofs world-wareas-life N=2000 MODE=unwind
tools/ofs world-wareas-life N=2000 MODE=typed
tools/ofs world-wareas-breaks
tools/ofs world-wareas-ui world-wareas-native-breaks
```

Seed **`0x4a971b63`**: 12 core operations passed **240,000 normal** and
**509,038 interruption comparisons**, including **485,038 interruptions**.
The initializer passed **20,000 normal** and **173,914 unwind comparisons**,
including **171,914 real unwinds**. Nine lifetime operations passed
**180,000 normal**, **498,424 unwind** and **498,424 typed comparisons**;
each exceptional lifetime run includes **480,424 real unwinds**. Typed tests
use real `_CxxThrowException` and direct, derived, virtual-base, null, unrelated
and const CException pointer types. Factory null-allocation faults are compared
explicitly. Total: **2,119,800 guarded comparisons**, **1,132,762 real unwinds**,
plus the event interruptions, with zero differences. Logs are
`bin/world-diff/wareas-{core,init,life}-{normal,interrupt,unwind,typed}-final.log`
for the seven combinations above.

Native acceptance passes **744 paired pixel/state/callback comparisons** and
**1,488 witnesses**, over twelve owner cases, 31 scripts and two unload cycles.
It covers list selection and callback rebuilding, Add/Delete/Copy Weather,
all nine edit validations, raw checkbox fields, disabled rows, units flags,
Enter/Escape, virtual and command accept/cancel, owner replacement during
acceptance, individual and simultaneous Alerts with focus/retry, member limits,
parent/CNotify scalar deletion and lazy-font destruction. Every pixel is
compared without masking. Imported Alerts may leave an expired temporary
status-message pointer; only that pointer is normalized in state comparisons.
Log: `bin/world-diff/wareas-ui-final.log`. Both module-initialization allocation/
throw/double-deinit probes pass on each load cycle.

The guarded mutation suite detects **53/53 actual differences**, including
owner/vtable reloads, row stride/item data, error priority/results, initializer
bindings, limits, notification cleanup, class lifetimes, factory ownership,
DDX and help. Logs: `wareas-breaks-final.log` (52) and
`wareas-guarded-owner-break.log` (1).

Native mutation acceptance detects **20 actual differences**. The initial run
detected 15/17: one stored font-style bit did not affect the sampled pixels;
the native fixture now checks that retained label style. A missing DDX binding
faulted and was excluded; a valid swap of the checkbox bindings produces an
actual difference. Supplemental probes detect omitted notification/parent
deletion and owner caching across acceptance. Owner replacement is armed only
immediately before acceptance, so an earlier focus callback cannot satisfy that
witness. Logs: `wareas-native-breaks.log`,
`wareas-native-witness-breaks.log`, `wareas-native-lifetime-breaks.log` and
`wareas-native-owner-break-final.log`. Source/DLL/harness snapshots and input/
artifact hashes are retained under `wareas-{native-breaks,breaks}/`.
Together, acceptance detects **73 mutations**. Build failures, faults and
timeouts never count as detections. Older fixture/mutation log tags call the
Copy Weather owner callback “advanced”; MAIN's recovered target is `0x13050001`.

Metadata, resources, SIMSUI anchor and the DLL reproduce from an isolated source
snapshot with **`SOURCE_DATE_EPOCH=1793240481`**. Tested/reproduced DLL SHA-256:
`6347a17ce9b317c0313e626fa498bf91cb67d052fa094b064a13e47ac199e6ed`.
Log: `bin/world-diff/wareas-reproduce.log`. The retail registry is unchanged
and all twelve dialogmap tests pass.

A **75-second startup** in private copy
`bin/world-diff/smoke-game-n67ke8x2` passed with **27/27 modules, 95 gauges**,
English World loaded, matching DLL bytes and no runtime errors.
Log: `bin/world-diff/wareas-smoke.log`. The active game's retail World remains
SHA-256 `35d67023ba2ff0113c519f6e2c4ab5f19c842c923401a255e7761eae423118f5`.
A final artifact recheck passed another **62 native pairs and 124 witnesses**,
including both unload cycles, with the final owner-replacement fixture.
Log: `bin/world-diff/wareas-ui-artifact-recheck.log`.

All fifteen earlier native families pass against this same DLL: area 288,
priority 210, booster 320, drive search 680, area list 504, cache list 672,
world files 672, exact position 512, facilities 576, airport 576, complexity
352, dynamic scenery 544, copy weather 576, basic weather 800 and time/season
896. This is **8,178 regression pairs**, or **8,922 main native pairs** including
weather areas, with zero differences. Every suite includes module-initialization
probes and two unload cycles. Logs: `wareas-<family>-regression.log` and
`wareas-native-regressions.log`.

Final evidence is recorded in `bin/world-diff/wareas-final.log` and
`wareas-acceptance.json`, checked by `wareas-audit.py`. The tested DLL,
source-reproduced DLL and private startup copy are byte-identical. All twelve
dialogmap tests and `git diff --check` pass. MAIN/HOST/FE/FACIL, their verified
owner harnesses/docs, the shared Makefile and the active game are unchanged.

## Advanced weather: native UI acceptance

Registration **`0x13040001`**, factory **`0x223f1620`**, parent template
**`0x6a5`**, now has complete C behavior, class/control lifetimes, initialization,
module-owned runtime binding and native acceptance. The parent and all five
pages are implemented in `world_advanced*.c`; the standalone DLL registers all
nineteen World dialogs. Tests use independent owner blocks and retail shared
MFC42/SIMSUI/Alerts dependencies.

Independent caller recovery uses retail MAIN (SHA-256
`c55a0ae7c94ade0b549d78b5730cf5ff25ed2a00aa2b72b510932dd7408a7b3b`).
Entry `0x207fb470` clears `0x2080d12c`, calls preparation `0x207fb630`,
and opens `0x13040001` through HOST `+0x10c`, passing **`0x20807b40`**.
Only a zero modal return and answer exactly 1 invoke apply `0x207fc260`.
It returns the answer afterward. The static descriptor's checker at `+4`
is **`0x207fcd50`**. These addresses are caller recovery, not acceptance of
MAIN's live-weather behavior; the lifetime fixture executes no MAIN code.

The complete class graph, in parent allocation order:

| Class | Constructor | Destructor | Scalar delete | Size | Template | Embedded controls | Vtable |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Parent | `0x223f1e20` | `0x223f1f70` | `0x223f1f50` | `0x2658` | `0x6a5` | 14 | `0x2240e0f8` |
| Clouds | `0x223f7250` | `0x223f73e0` | `0x223f73c0` | `0x21a0` | `0x6a7` | 20 | `0x2240f0f8` |
| Temperature | `0x223fe7d0` | `0x223fe920` | `0x223fe900` | `0x199c` | `0x6b7` | 13 | `0x22410538` |
| Visibility | `0x223ffbc0` | `0x223ffc70` | `0x223ffc50` | `0x12e4` | `0x6b9` | 3 | `0x224106e8` |
| Wind | `0x224019b0` | `0x22401b50` | `0x22401b30` | `0x2210` | `0x6bb` | 20 | `0x22410c38` |
| Pressure | `0x223f9c30` | `0x223f9d10` | `0x223f9cf0` | `0x15a4` | `0x6af` | 7 | `0x2240f4e8` |

There are **77 embedded controls**. Parent slots number 60; pages have 61,
including their control initializer. The retired `gen_world_advanced.py` extracts and
cross-checks construction/destruction offsets, imported cleanup slots, MSVC
unwind metadata, DDX, message/help maps and vtables. It extracts ABI metadata
only. Normal destruction and unwinding use their respective recovered slots.

Recovered lifetime behavior now compared against retail:

- Parent construction uses the dialog base; page construction uses the page
  base. The final class vtable is installed after all children. Only the parent
  destructor reinstalls its class vtable; page destructors retain the incoming
  class vtable. Children are destroyed in reverse order, including on real
  exceptions thrown during construction or destruction. Scalar deletion
  releases memory only for flag bit zero.
- Parent constructor clears notification pointer `+0x2638`; Temperature clears
  `+0x1208`; Wind clears `+0x1204`. Other owner/notification fields retain their
  incoming bytes until initialization. Temperature replaces the embedded
  separator's vtable at `+0x195c` with imported SIMSUI `+0x25758` after
  construction and before destruction. Its immediately overwritten local
  constructor-vtable store has no intervening observable call and is omitted.
- Factory allocation is `0x2658`; it ignores the supplied parent and constructs
  with null parent. It stores the owner at `+0x1104`, samples the live module
  for `+0x80`, transfers ownership before Create, calls Show(1) even when
  Create returns zero, then returns HWND `+0x20`. A null allocation faults
  writing `+0x1104`; the fixture explicitly compares that fault. Exceptions
  before ownership transfer use dialog deletion.
- Parent DDX invokes imported base DDX before its fourteen bindings. Pages
  perform their own bindings without base DDX. Help/context use each class's
  recovered map, and context returns 1. PostNcDestroy follows the already
  recovered shared scalar-delete dispatch.

```sh
tools/ofs world-advanced-metadata
tools/ofs world-advanced-life N=20000
tools/ofs world-advanced-life N=2000 MODE=unwind
tools/ofs world-advanced-life N=2000 MODE=typed
tools/ofs world-advanced-life N=2000 MODE=forwarded
tools/ofs world-advanced-life-breaks
```

Seed **`0x4a971b63`**, six classes and **49 operations**: **980,000 normal
comparisons**, **1,158,522 unwind comparisons** and **1,158,522 typed
comparisons**, all with zero differences. Each exceptional run includes
**1,060,522 real unwinds**. Typed mode uses real `_CxxThrowException` with
direct, derived, virtual-base, null, unrelated and const CException pointers.
The fixture compares ordered imported-service calls, return values, complete
object bytes and guards, allocation ownership and explicit successful-path
witnesses. Logs: `bin/world-diff/advanced-life-{normal,unwind,typed}.log`.

`MODE=forwarded` (Story 2.2) takes every throw from MFC: `CPaintDC()` (#470) failing, through our `MFC42.DLL`, with the
CD's behind it. **1,158,522 comparisons**, **1,060,522 throws**, zero differences, and `world_exception_pointer` gives the
thrown object each time. No factory in this harness catches (retail's `0x223f1620` has no try block), so these throws run
the cleanup frames and pass on; the factories that catch are in the booster harness's `MODE=forwarded`, above.

All **24/24 lifetime mutations** produced actual differences. The suite
requires exit 1 with an actual `DIFFER` report; build failures, faults and
timeouts do not count. Inputs, per-mutation sources,
harnesses, executables and hashes are retained under
`bin/world-diff/advanced-life-breaks/`; its log is
`advanced-life-breaks.log`. Native mutations are recorded below.

The parent initializer **`0x223f21d0`** and the Visibility, Pressure and
Temperature pages now have guarded implementations in `world_advanced.c` and
`world_advanced_temperature.c`, with shared imported-service helpers in
`world_advanced_internal.h`. Useful
recovered parent boundaries: accept `0x223f2760`, cancel `0x223f2720`, close
`0x223f27e0`, Add `0x223f2870`, Delete `0x223f2990`, command routing
`0x223f28c0`, owner/page binding `0x223f2a20`, button enabling `0x223f2bf0`.
The parent allocates page pointers at `+0x263c`, `+0x2640`, `+0x2644`,
`+0x2648`, `+0x264c` in the table's order. Tab order differs: Clouds, Wind,
Temperature, Visibility, Pressure. Bindings start each page's live data at
owner `+0x1c`, `+0x2f0`, `+0x1c`, `+0x160`, `+0x2f0`, respectively.
These bindings are checked by guarded fixtures and the complete native page graph.

### Parent and three-page guarded behavior

```sh
tools/ofs world-advanced-parent N=20000
tools/ofs world-advanced-parent N=2000 MODE=unwind
tools/ofs world-advanced-temperature N=20000
tools/ofs world-advanced-temperature N=2000 MODE=unwind
tools/ofs world-advanced-core-breaks
```

Seed **`0x4a971b63`**. The parent/Visibility/Pressure fixture has 20 operations:
**400,000 normal comparisons** and **333,034 interruption comparisons**,
including **293,034 real unwinds**. Temperature has twelve operations:
**240,000 normal comparisons** and **508,893 interruption comparisons**,
including **484,893 real unwinds**. All four runs have zero differences.
Logs: `bin/world-diff/advanced-{parent,temperature}-{normal,unwind}.log`.
The printed baseline count counts uninterrupted retail executions; it is not
an independent branch-coverage or witness claim.

Both fixtures patch imported services only and compare the complete guarded
fixture, ordered calls and defined returns. Adversarial imported callbacks
replace owner pointers and class vtables during calls. The parent fixture
covers binding all five page descriptors; skin/art/button/tab initialization
and page allocations; null/poison descriptor diagnostics; accept/cancel/close;
notification cleanup; all button modes; base-command forwarding; and both
small pages' initializers and handlers. Clouds/Wind add/delete paths in the
parent command router are **not exercised**: fixture-only implementations of
these page dispatchers exit with an error if reached. Separate Clouds/Wind
fixtures and the complete native harness exercise their actual implementations.

Visibility retains `20 - selection`, the three cloud-row enable gate and
focus posting. Pressure retains raw checkbox values, both edit styles and
member limits, ordered collection, checker and unit-conversion callbacks,
status priority, raw Alerts results and virtual validation dispatch.

Temperature covers list construction with real CString-shaped service
boundaries, reverse layer ordering and item data, selection fallback, unit
titles, raw checkbox values and enable rules, Add popup construction/direct
selection, Delete and focus recovery, capacity four, checker/status/error
priority, `0x100e` Alerts handling, notification allocation cleanup, edit flags
and limits, and reload messages. Retail's redundant list-count queries are
retained. List strings use `LB_ADDSTRING`'s **lParam**, and every retained tab
separator is `\t`. Invalid layer indices map to 3. The fixture deliberately
returns unusual list counts and raw checkbox/error results; it does not run
MAIN or change simulator weather.

All **24/24 core/initializer mutations** produce actual `DIFFER` outcomes;
build failures, faults and timeouts are excluded. Cases include parent setup
and ownership, live vtable sampling, button/tab bindings, Visibility indices,
Pressure flags/status mapping, Temperature item data, clamping, callbacks,
checker results, units and notification cleanup. Log:
`bin/world-diff/advanced-core-breaks.log`. Immutable source/harness snapshots,
build and run logs and executable hashes are retained under
`advanced-core-breaks/`. Together with the lifetime suite this is 48 detected
mutations. These guarded counts are separate from native acceptance below.

### Clouds and Wind behavior and owner contract

```sh
tools/ofs world-advanced-cloud N=20000
tools/ofs world-advanced-cloud N=2000 MODE=unwind
tools/ofs world-advanced-wind N=20000
tools/ofs world-advanced-wind N=2000 MODE=unwind
```

Clouds has twenty guarded operations: **400,000 normal comparisons** and
**1,276,804 interruption comparisons**, including **1,236,804 real unwinds**.
Wind has twelve: **240,000 normal comparisons** and **1,097,129 interruption
comparisons**, including **1,073,129 real unwinds**. Seed `0x4a971b63`, zero
differences. Logs: `bin/world-diff/advanced-{cloud,wind}-{normal,unwind}.log`.
Both compare complete guarded state, ordered imported-service calls and defined
returns, including CString cleanup on exceptions and callback replacement of
live owner pointers. Neither substitutes retail class code for local behavior.

The owner is a **0x408-byte block**: answer `+0`, stdcall checker `+4`, title
`+8`, area `+0xc`, units `+0x10`, cloud-auto `+0x14`, wind-auto `+0x18`.
Cloud data starts at `+0x1c`, Wind at `+0x160`, Temperature/Pressure at
`+0x2f0`. A status/text record has status `+0`, buffer `+4`, capacity `+8`,
minimum `+0xc` and maximum `+0x10`. MAIN callbacks recovered independently:
cloud changed `+0x158` = `0x207fe180`, pressure conversion `+0x3f4` =
`0x207fe100` and `+0x3f8` = `0x207fe140`, Add `+0x3fc` = `0x207fdab0`,
Delete `+0x400` = `0x207fdd80`. Both pressure conversions use stdcall `ret 4`.
Parent routing writes active tab `+0x404` before Add/Delete. The native fixture
provides independent callbacks and does not execute MAIN's weather application.

Clouds retains three `0x58`-byte rows, reverse list order, item data, amount
**word** writes and raw checkbox **dword** writes. Type changes preserve retail's
surface/upper promotion, demotion and packing, selected-layer changes, text-copy
order, callback timing, type-specific amount limits and visibility-tab gating.
The per-type minimum/maximum words at data `+0x110/+0x112` and static lookup
values are metadata, not extracted executable code. Disabled auto groups, empty
lists, capacity, Add/Delete, reload, direction, units and validation/Alerts paths
are covered. Retail's redundant list-count queries and live-owner reloads remain.

Wind retains three `0x64`-byte upper rows and its separate surface record at
`+0x140`. The surface list entry starts with literal `"000000\t"` and has item
data 3; upper presence is written at `+0x138`. Ground/upper labels, hidden
altitude controls, units, turbulence, direction, selection fallback, capacity,
popup construction/command routing, Add/Delete, auto groups, empty rows,
notification allocation, checker ordering and error recovery are preserved.
Temperature retains four `0x2c`-byte rows, dew-point controls and its special
`0x100e` error path. All five page handlers and the parent use local C dispatch.

### Complete native graph and acceptance

The retired runtime table generator bound six additional module-owned vtables, message/help
maps, DDX handlers, initializers and event/validation handlers. The shared local
CNotify class serves the parent, Temperature and Wind. The runtime has 27 class
vtables, registers all nineteen factories, initializes/deinitializes the new
services and keeps every retail shared import at its recovered ABI boundary.
Resource extraction remains build-only; no retail World class handler is called.

```sh
tools/ofs world-advanced-ui
tools/ofs world-advanced-native-breaks
```

`worldadvanceduidiff.c` uses two independent owners and 35 independent text
records. **Sixty scripts × eight cases × two unload cycles = 960 native
pixel/state/callback pairs and 1,920 explicit witnesses**, with zero differences.
Parent pixels are retained separately from Alerts pixels; both are compared
without masks. Snapshots include controls, ordered callbacks, all owner data,
list/combo text and item data, raw checks, retained edit limits, flags and label
bindings. The fixture verifies module ownership of every class's local virtual,
message, DDX and help handler, all six scalar deletions, all three CNotify
releases and one tab Close before destruction. Each unload cycle includes
module-init allocation/failure/double-deinit probes.

Native scripts exercise every tab, Enter/Escape, command and virtual
accept/cancel/close, Add popup routing and Delete, cloud promotion/demotion,
list selection, amount/turbulence/visibility combos, direction, physical clicks
and raw member notifications, edits and pressure conversions, reload, units,
auto groups, empty layers, owner replacement, individual and simultaneous
validation failures, actual Alerts, focus/retry and Temperature's special error.
Only test-owned popup menus are ended by the harness timer before posting the
chosen real command. The fixture never changes simulator weather.

All **23/23 native mutations** produce actual `ADVANCED UI DIFFER` outcomes.
They change artwork, tab order/Close, notification ownership, accept/cancel,
Visibility, Pressure raw values/styles/error priority, Cloud titles/raw
checks/promotion/limits/DDX labels, Temperature units/limits/raw checks/Add
callbacks, and Wind surface text/limits/turbulence/notification allocation.
The native suite requires exit 1 and an actual difference; faults, build errors
and timeouts do not count. Immutable sources, harnesses, binaries, hashes and
per-mutation logs are retained under `advanced-native-breaks/`. Together with
guarded suites this is **71 detected Advanced Weather mutations**.
Logs: `advanced-ui-final.log`, `advanced-native-breaks.log`.

All sixteen previous native families pass against this DLL: area 288, priority
210, booster 320, search 680, area list 504, cache list 672, world files 672,
position 512, facilities 576, airport 576, complexity 352, dynamic 544, copy
weather 576, basic weather 800, time/season 896 and weather areas 744.
This is **8,922 regression pairs**, or **9,882 native pairs** including Advanced
Weather, all with zero differences. Logs: `advanced-<family>-regression.log`.

One initial Airport capture differed only in the 59×12-pixel selection highlight
over “Initial” after its nested directory closed; state, controls and callbacks
matched. The unchanged full 576-pair rerun and a 192-pair control against the
previously accepted DLL passed. The initial log and both BMPs remain as
`advanced-airport-regression-initial.log` and `advanced-airport-initial-*.bmp`;
the prior-artifact control is `advanced-airport-prior-artifact.log`. No harness
or pixel mask was changed to obtain the passing rerun.

An isolated source snapshot explicitly regenerates all 38 metadata/resource
outputs and rebuilds with **`SOURCE_DATE_EPOCH=1793284704`**. The generated
outputs and DLL are byte-identical to the tested artifact. DLL SHA-256:
`9186c742a679470c623a70a22fce91a4402085e42df160ac8db73c468bd89242`.
Evidence: `advanced-reproduce/reproduce.log` and `reproduce-checks.json`.
A **75-second private-copy startup smoke** passed during Advanced acceptance
with **27/27 modules and 95 gauges**, English World loaded, matching DLL bytes
and no runtime errors. The current artifact has the SHA-256 recorded above.
All twelve dialogmap tests pass and the registry is unchanged. Historical
Advanced evidence remains in `advanced-acceptance.json` and
`advanced-final.log`, checked by `advanced-audit.py` under `bin/world-diff/`.

## Shared build/install and game-owner acceptance

```sh
tools/ofs world
tools/ofs world-install FS98_DIR="$PWD/game"
tools/ofs world-game-ui FS98_DIR="$PWD/game"
tools/ofs smoke FS98_DIR="$PWD/game"
tools/ofs world-revert FS98_DIR="$PWD/game"
```

`tools/ofs world` is also part of the default `cmake --build build/win32-retail`. The installed
replacement is `game/English/World.DLL`, SHA-256
`9186c742a679470c623a70a22fce91a4402085e42df160ac8db73c468bd89242`.
`tools/ofs world-install` retains the first retail copy at
`English/World.DLL.orig` (retail SHA-256
`35d67023ba2ff0113c519f6e2c4ab5f19c842c923401a255e7761eae423118f5`);
`tools/ofs world-revert` copies the authoritative `orig/English/World.DLL` back.

`tools/world_game.py` starts the retail simulator twice from a disposable copy of
the installed game and uses normal Win32 window messages. It verifies the
loaded module path `C:\FS98\ENGLISH\World.DLL` and exercises:

- Basic Weather apply/reopen/restore through MAIN, exact time and aircraft
  heading changes through MAIN, Airport ID search (`KORD`) through FACIL, and
  the nested Airport/Facility Directory.
- Scenery Complexity and Dynamic Scenery apply/reopen/restore, Weather Areas
  add/copy/reopen/delete with MAIN's real confirmation, and the real FE
  Scenery Library edit/write/reopen/restore flow.
- The Performance Boosters list under the Scenery Library and the Advanced
  Weather parent with all five pages in a second game session configured for
  Advanced Weather.

The Linux fixture stores filenames case-sensitively while the game expects
Windows case-insensitive paths. The runner copies the install and uses a single
`Scenery/world.VIS` spelling for the FE write/reopen check; it restores the
copy's original config and `.VIS` inventory afterward. It does not modify the
installed game's config or scenery. Results and full window snapshots are in
`bin/world-diff/game-integration/acceptance.json` and the adjacent JSON files.

The shared smoke against the installed game passed: **27/27 runtime modules,
95 gauges, and the installed World.DLL loaded**. `tools/smoketest.sh` explicitly
compares `bin/WORLD.DLL` with `English/World.DLL` and requires the World load
trace. Flight selection from Exact Location, actual aircraft repositioning,
and saved-flight persistence remain MAIN/host workflows outside this World
DLL acceptance.

## Break runners without wine (Story 1.8 slice 6b0)

`world_search`, `world_search_init`, `world_ui`, `world_priority`, `world_wareas` and the 14 `world_*_native_breaks.py` take `--build-only DIR [CASE...]` and build every mutant PE without wine (`docs/tools.md`). The 12 native runners plus `world_ui` and `world_priority`'s `ui` suite had compiled a stale hard-coded 38-unit list while `src/world/sources.txt` names 45; their baseline did not link (58 undefined references) and none of them could run. They now read `sources.txt`, as `time`, `advanced` and `wareas` already did; `world_ui_breaks.py` and the twelve near-copies share `tools/world_native.py`.
