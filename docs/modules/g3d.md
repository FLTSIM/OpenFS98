# G3D.DLL — the 3D pipeline, a bytecode machine

G3D (module id 14) draws the scene. It is a virtual machine for FS5/FS98
scenery bytecode -- opcodes `0x00`..`0x93`, the language of BGL files and of
FE's scene stream -- with the 3D transform, clipping and span set-up the
opcodes share, a depth-sorted queue of objects, and its own built-in
scenery (the world's land classes, coasts, runways, the sky). It draws
through HG2D.

**Status: done, verified and running in-game.** Every opcode, every
Linkage service, init, deinit and the nine CHAIN callbacks are
transliterated (all 193 code addresses in the image map to a routine), and
`tools/ofs g3ddiff-run` compares the whole module with retail: **20,000
scenarios, 0 differences** (about 4.5 minutes). The mesh compiler is
C (`src/g3d/g3d_mesh.c`), on the x87 on x86 and on a software float
elsewhere, both checked against retail's G3D.DLL (`tools/ofs g3dmeshdiff-run`,
100,000 polygons, 0 differences). G3D is in
`MODULES`, and `tools/ofs smoke` passes with it installed. See *Progress* for
the stages, [../preflight.md](../preflight.md#g3d-id-14) for the survey
that chose it.

## Shape

- `.text` at `0x206e1000`, 0x16966 bytes: DllMain at `+0x0`, then
  hand-written assembly from `+0x20` to the end, ATC's stack-alignment
  wrapper around every import call (no observable effect; not reproduced,
  as in the other asm modules). About 23,700 instructions in some 577
  routines, 202 `lods`, 234 x87 instructions.
- **`.text` carries data**: jump tables indexed in place (`0x206e1322`, 32
  entries for `bsr`; 64 `.text`-to-`.text` relocations in all), so a linear
  disassembly shows `(bad)`/`retf` runs there. Read those as words.
- `.rdata` 0x98 bytes, then the export directory.
- `.data` at `0x206f9000`, 0x18450 bytes (0x18600 on disk): `ImportTable` at
  `+0x0` (ten imports), `Linkage` at `+0x58`, then all of the state, and
  the built-in scenery. 378 relocations: 224 code pointers, 154 pointers
  into `.data`. 6,633 relocations in `.text` point into `.data`: the asm
  addresses its state absolutely.
- Imports: HOST, GLOBAL, CHAIN, HG2D, UTIL, FE, WINDOW, WEATHERM (called),
  ATC and NUMERIC (in the table, never called). Win32: `CharLowerA`,
  `_CIacos`, `DisableThreadLibraryCalls`.

## The machine

- The program counter is the dword at `.data+0x126`; the interpreter is
  `0x206e25c0` (`.text+0x15c0`).
- **The opcode table** at `.data+0x4220`: 148 `{handler, length}` pairs,
  141 distinct handlers. The length word is `base` (low 16, signed), and
  when its top byte `mul` is nonzero, `+ ((word[at] * mul + 1) & ~1)`
  with `at` the signed byte at bits 16..23. Opcode `0x15` adds
  `(word[2]+1) * (word[4]+1) * 4` as well. Service `+0x64` is exactly this
  rule.
- Two more dispatch tables, `.data+0x4b9c` (23 code pointers, two
  families) and `.data+0x4839` (6, unaligned); 20 Linkage-adjacent code
  pointers at `+0x70`.
- **The built-in scenery** (`.data+0x4790` on): the palette `fs5     .pal`,
  land-class textures (`crops`, `city`, `swamp`, ... `.r8`), coasts
  (`coast0`..`coastf`, `coasti0`..`3`), `fs5world.r81`/`.r82`,
  `runway00.r8`, and bytecode programs from `+0x16180` whose operands
  **embed absolute code addresses, unaligned** (`0x206f28b7` at
  `+0x16186`), plus an unaligned 10-entry table of code addresses at
  `+0x16e32`. A reimplementation's image must carry its own addresses in
  those places, or the opcode that reads them must map them.

## Linkage

| slot | retail | callers | what |
| --- | --- | --- | --- |
| `+0x04` | `0x206e36c0` | | init (`0x206e3df0`, `0x206f431a`) |
| `+0x08` | `0x206e36d1` | | deinit (`0x206f431b`, `0x206e3e27`, `0x206e615e`) |
| `+0x18` | `0x206e2580` | MAIN | run a program `(program, context)`; context to `.data+0x1b7`. Retail: destination in EDI, `ret 8`. ABI-off: `fs98_g3d_run_in_context(program, context, destination)`, returns EAX |
| `+0x1c` | `0x206e2550` | WINDOW, MAIN ×7 | run a program `(program)` -- the sky and stars. Retail: destination in EDI, `ret 4`. ABI-off: `fs98_g3d_run_program(program, destination)`, returns EAX |
| `+0x20` | `0x206e1590` | WINDOW ×2, WEATHERM | draw a `'v'` model `(model)`, keeping the countdown `.data+0x15b` |
| `+0x24` | `0x206e15c3` | MAIN ×6 | the same with `.data+0x15d`/`+0x15e` cleared |
| `+0x28` | `0x206e15ee` | ANALYSIS | draw a `'v'` model `(model)`: header byte `0x76`, then the program from the next even address |
| `+0x2c` | `0x206f2140` | WINDOW | the earth: the built-in model at `0x20708840`, its latitude band and longitude from the eye's |
| `+0x30` | `0x206e5ff7` | WINDOW | `+0x34(0x7fffffff, 0x80000001, 1)`: the whole queue |
| `+0x34` | `0x206e600f` | WINDOW ×2 | draw the queue between `(far, near, flag)`; returns what it drew |
| `+0x38` | `0x206e5d60` | MAIN ×4, MULTIP ×2, ACONTAIN, DYNAMIC | queue a `'v'` model `(model, key)`, sorted, 0x2c-byte entries |
| `+0x3c` | `0x206e1536` | WINDOW | normalise a vector `(v)` in place (three dwords) |
| `+0x40` | `0x206e36e7` | MAIN ×2 | the point-table pointer at `.data+0x12a` in EAX. ESP, EFLAGS and all other registers are preserved. |
| `+0x44` | `0x206e36f3` | HG2D ×4 | `(x * 2 << ((GLOBAL[0xd42] + 8) & 31)) / GLOBAL[0x320]`, a 64-bit numerator divided with the host repair. ecx retains the full count (32 for `d42 = 24`, which shifts by zero) and edx the repaired or normal remainder. |
| `+0x48` | `0x206f38b0` | none | 0x72's approach lights, the record at `esi + 2`, the view turned to its heading |
| `+0x4c` | `0x206f38db` | none | the same without the turn (the runways' ends call it) |
| `+0x50` | `0x206f2220` | none | 0x42's runway, the record at `esi` |
| `+0x54` | `0x206f078a` | none | |
| `+0x58` | `0x206f07ef` | ACONTAIN | |
| `+0x5c` | `0x206e1577` | WINDOW | once a frame: count `.data+0x15b` down, reloading from `+0x15c` |
| `+0x60` | `0x206f431c` | MAIN | |
| `+0x64` | `0x206e2850` | MULTIP | the address after the instruction at `(instr)`, or 0 |

Callers are from `impscan.py` over every retail module and the host. No
module calls `+0x48`..`+0x54`; `+0x48`..`+0x50` are the opcodes' own
routines, which take their record in esi and save no registers, so
OpenFS98 exports them through a wrapper that returns every register as the
routine leaves it (`SERVICE_RAW`). `dumplinkage.py`'s sizes for this module are gaps between Linkage
entries, not function sizes: most of the code is reached through the
opcode table.

Story 1.9g2a extracts the two scalar bodies from their retail entries.
ABI-off `+0x40` returns only the point-table pointer and ABI-off `+0x44`
returns only the quotient. The retail `+0x44` entry also publishes the full
shift count in ECX and remainder in EDX. It keeps the modeled EDI = GLOBAL
and EBX = divisor scratch writes. The new retail `+0x40` entry restores
EFLAGS after its call. Both MAIN callers immediately replace those flags
(`207ea2ec` and `207eaa3b`).

On ABI-off builds, opcode `0x8c` passes the modeled EDI to the common
`void FS98_STDCALL (uint8_t *destination)` callback. Under the retail ABI,
the register thunk still calls the absolute operand. Both paths keep the
in-image mappings and the G3D-3 out-of-image behavior. The stock model
entry at `+0x24` establishes EDI = GLOBAL before interpreting its program.
The model programs execute opcode `0x18`, whose Win32 `CharLowerA` import
uses `WINAPI` in both builds. ABI-off `+0x18` and `+0x1c` are typed C
entries (Story 1.9g2m): the caller passes the destination and removes the
arguments, and the entry returns the interpreter's full EAX. MAIN and
WINDOW pass GLOBAL, except `tiles_draw` and `face_column`, which pass
their full modeled EDI. The aircraft preview reaches `+0x18` through a
PE32 adapter (`aircraft_box_entry`, `ret 12`) that captures the EDI it
inherits from FLIGHTS. Retail builds keep the register entries and the
original caller expressions; see [open differences](../open-differences.md).

## Variables

A contextual variable operand is a signed word. With a context set (`.data+0x1b7`:
opcode `0x89`, or `+0x18`'s second argument) its address is context +
number. Otherwise the table at `.data+0x6950` gives it: 9,124 entries, to
`.data+0xf7e0`. Init (`0x206f1a90`) adds GLOBAL's address to every entry,
so an entry that was an offset into GLOBAL is that field's address and an
entry that was 0 is GLOBAL itself, which the lookup sends to a scratch word
at `.data+0xf7e0` (`0x206f1c5c`). So BGL variables are GLOBAL offsets, by a
whitelist; several numbers can name one field (nine name `+0x558`). Init
run twice adds GLOBAL twice. `0x4d` resolves its table destination before
its contextual source. `0x4e` resolves its table source before its contextual
destination. `0x4f` reads the source word before decoding the destination,
using unsigned table indices for both.

A context is not cleared by `+0x1c`: it stays from one program to the next
until `+0x18` sets it again, a model (`+0x20`..`+0x28`) clears it, or `0x48`
with a zero operand ends it.

### Interpreter and predicates (Story 1.9g2l)

`interpret_program` takes the entry PC and callback destination and returns
the final PC, exit reason and values for EAX and ECX. First invalid keeps
the entry PC's high word and incoming ECX. Later invalid returns the word
and its fetch address. Stop consumes the full stop cell and restores
pre-handler ECX. Nested calls carry their targets and continuations
explicitly. Stores that can alias PC still precede the live PC advance.
The scalar and predicate handlers now name operand widths, resolved
addresses, range and mask tests, shade, sphere class and size quotient.

The observed DLL's `_g3dprg` hook and CD breakpoints record dispatch,
restoration, variable accesses, imports and branch outcomes in 107 cases.
Nested `0x38` executes the rewritten `0x02` before the child and parent
markers. The disabled path advances two bytes and skips that dispatch.
The mixed probe separately checks actual service and callback frames.
See [open differences](../open-differences.md) for the accepted layouts.

For random register seeds, `g3ddiff` excludes rebuilt module RVAs
`[0x16000, 0x40000)` on both walks (`[0x20000, 0x40000)` until 1.9g2r1, whose
plain module has its data at `0x1f000`). The mesh-C ImportTable moved from
`0x24020` to `0x23020`. Rejecting just the actual image changed which
draw seeded EBP in scenario 1169, even on the CD walk. The fixed range
keeps retries independent of that move. Pinned runs
require the image to fit, and ordinary runs still reject real image
pointers. See `~/openfs98-verify/p19g2l/round6/first.log` and
`run.3T9JWP/private-{baseline,candidate}/compare.tsv`.

### Geographic position and the eye basis (Story 1.9g2n)

Seven routines pass their values as C values instead of register-model
globals. Geographic 48-bit values are `uint64_t` in their low 48 bits
(`load48`/`store48`; `store48` writes the word, then the dword, only where
retail does: GLOBAL `+0x30a/0x30c` and `+0x316/0x318`). The 16.16 eye basis
reuses `flat_vertex` (depth = z).

| CD | Ours | Form |
| --- | --- | --- |
| `206e6821` | `unpack_position` | `fs98_addr unpack_position(fs98_addr p)`: `p`, or the record at `206fd8a6` |
| `206e686c` | `object_relative` | `void object_relative(fs98_addr record)` |
| `206e694a` | `object_distance` | `uint32_t object_distance(void)`; GLOBAL `+0xd4c` kept |
| `206e69cd` | `eye_in_object` | `flat_vertex eye_in_object(void)`: `{9186, 918a, 9192}` |
| `206e6aa8` | `eye_in_object_turned` | `flat_vertex eye_in_object_turned(void)`: `{9182, 918a, 918e}` |
| `206f1fb0` | `op_eye_in_box` (0x73) | uses the returned words |
| `206f200d` | `op_eye_in_turned_box` (0x1b) | locals for the register juggling |

Every load stays at its retail position relative to every store and UTIL
call. `object_relative` reads the record's longitude before UTIL `+0x48`,
its altitude after UTIL writes GLOBAL `+0x2fc..0x303`, and its latitude
after the `+0x30a/0x30c` stores, because a `0x3a`/`0x4c` variable record
can be a GLOBAL address that aliases those outputs. No body assigns a
register global except the kept `UTIL_*` macros' `eax =`.

Registers still published, each in both ABIs and each to be deleted when
its caller is converted:

- `publish_relative` (queue_prepare, after the relative call; required):
  ECX = GLOBAL+0x2fc, EDX = altitude[47:32] << 16 | latitude[47:32]. The
  `+0x38` refusal exits return them through `queue_model_svc`. Owner: g2x.
- `eax = object_distance()` at queue_prepare (required: the range test and
  entry `+4`) and the tile scatter (EAX's high half reaches `SET_AX`, not
  audited; g2s, tile scatter in the g2g plan), and for uniformity at `op_object_scale`, `place_object`
  and `object_check` (g2o).

Every other residue is audited dead (the interpreter and `tile_eye` restore
all seven registers, queue_prepare restores EDI, every routine keeps ESI).
CD `206e6816` (`call 6821; call 686c; ret`) is referenced nowhere in the CD
image; ours has no counterpart.

The companion lane `-DG3D_POSITION_LANE` (`tools/difftest/g3d_position_suite.inc`,
`g3ddiff.exe 1 0 position:<retail|ours>:<0|1>`) calls the routines, both
opcodes, `+0x38`, 0x49 and `tile_eye` directly: int3 traps at the CD's
instruction addresses and `_g3dpos` notes in an observed build, 97 vectors (1834 keys)
at two placements, compared keyed against a frozen inventory by
`~/openfs98-verify/p19g2n/helpers/position_compare.py`. The default
`g3ddiff` never includes it.

### Object placement and visibility (Story 1.9g2o)

The six object routines and seven opcode handlers pass their inputs and
results as C values instead of register-model globals. `eye_row` takes
GLOBAL explicitly, and the three `eax = object_distance()` publications at
`op_object_scale`, `place_object` and `object_check` are deleted (`(void)object_distance()`
keeps the GLOBAL `+0xd4c` store; the value flows through `+0xd4d`, never
through EAX).

| CD | Ours | Form |
| --- | --- | --- |
| `206e6189` | `object_from_queue` | `void object_from_queue(uint32_t offset)` |
| `206e6286` | `place_object` | `int place_object(fs98_addr position, uint32_t scale)`, 1 = not drawn |
| `206e62f4` | `object_tests` | `int object_tests(void)`, reading the program at `esi` |
| `206e6334` | `object_eye` | `int object_eye(void)` |
| `206e63ee` | `eye_from_offsets` | `uint32_t eye_from_offsets(void)`, returns n |
| `206e1774` | `sphere_in_eye`, `eye_row` | `uint32_t sphere_in_eye(uint16_t radius)`, returns 0/1/2 |
| `206e6606` | `op_object_scale` (0x34) | locals; still reads AX from the unconverted `sphere_in_view` |
| `206e6260`/`6bdf`/`6494`/`6c28` | `op_object`, `op_object_ground`, `op_object_var`, `op_object_again` | locals |
| `206e64ed`/`658a` | `object_check` (0x3a/0x3c) | locals; the G3D-4 one-shot exchange (kept) stays exactly |

Three register mirrors survive to unconverted callers, each in both ABIs and
each deleted when its owner converts it:

- `publish_sphere_ax` (in `sphere_in_eye`): AX = 0/1/2, read by `queue_prepare`
  at 6981. Owner: g2x.
- `publish_sphere_ecx` (in `sphere_in_eye`): ECX = y (the second `eye_row`
  word), read by `queue_prepare`'s `+0x38` sphere-reject exit. Owner: g2x.
- `publish_eye_offsets_cx` (in `eye_from_offsets`): CX = n, read by the tile
  scatter at `tile_scatter_grid` (`if (CX == 0)`, eb106); `op_tile` (ea9d0)
  discards it. Owner: g2s.

Every other residue is audited dead, line by line in
`~/openfs98-verify/p19g2o/implementer.md`, and the three mandatory
unconverted caller audits (the two tile callers and `queue_prepare` after the
sphere call) are poisoned. The companion lane grows to 133 vectors (2428 keys)
covering the six routines, the handlers, the three sphere outcomes, the
eye_from_offsets loop interiors, both typed returns, and the mirror witnesses
after the calls at `5f71`, `ea9d5` and `eb10b`; the g2n keys are byte-identical, and the comparison is frozen in
`~/openfs98-verify/p19g2o/helpers/position_inventory.json`.

### Turned calls and shadows (Story 1.9g2p)

The turned calls (`0x33`, `0x3b`, `0x46`), the shadows (`0x40`, `0x82`,
`0x41`, `0x4a`, and `0x46` in a shadow) and the ground projection they share
pass C values instead of register-model globals. No register mirror was added.

| CD | Ours | Form |
| --- | --- | --- |
| `206e7047` | `onto_ground` | `point_words onto_ground(point_words words)` |
| `206e70f5`, `206e897f` | `sun_rotate`, `shadow_scale` | `point_words` in and out |
| `206e723f` | `object_shadow` | `void object_shadow(uint32_t instruction)`, for `0x40` and the fake instruction of `0x82` |
| `206ef162`, `206ef1e0` | `transform_push`, `transform_pop` | a caller-owned `struct transform_state` |
| `206ef25e` | `transform_turn` | no arguments: the angles are GLOBAL `+0x5ca`, `+0x5ce`, `+0x5d2` |
| six call sites | `run_nested` | `void run_nested(uint32_t target, uint32_t g)`, GLOBAL as the program's destination |

Kept on purpose, because a nested program or an overlapping record can see it:

- `0x3b` stores each angle before it reads the next word of its record; `0x41`
  and `0x4a` read all three first.
- The products and first rows of the turns go through their image cells
  (`206fd1c0`.., `206f91ff`.., `206f920d`..).
- GLOBAL is read again after a nested run wherever retail does.
- `0x40` stores `206fd8e7` before its second stop test, and a stop leaves the
  program counter alone.
- The shadow's sun vector is never seeded or put back: G3D-23.

### Strips and sized lights (Story 1.9g2q1)

The strips (`0x69` to `0x6c`, `0x6e`, `0x6f`, `0x78`, `0x79`), the sized light
(`0x28`) and the two table-point helpers they share pass C values instead of
register-model globals. The dash program gets BX and DX as well as ECX (below).

| CD | Ours | Form |
| --- | --- | --- |
| `206e3d04` | `table_point` | `uint32_t table_point(point_words words, uint16_t index)`, the slot's address |
| `206e187f` | `table_outcode` | `uint8_t table_outcode(uint32_t slot)` |
| `206f48f0` | `strip_segment` | with `strip_form` (nothing, a line or a quad), `strip_quad` and `strip_marks` |
| `206f48c4` | `rough_length` | `uint32_t rough_length(flat_vertex difference)` |
| `206f4f06` | `edge_lights` | two word indices and the steps |
| `206f514f` | `light_distance` | `uint16_t light_distance(uint32_t program)` |

Kept on purpose, because the dash program at `20710ab8` or an overlapping
program can see it:

- GLOBAL is read at the start of a segment for the colour, the shade and
  `+0xd4d`, and again after the two transforms for the near box, the distances
  and `+0xce2`: the point table can lie on the pointer.
- The operands of `0x6a`, `0x6c`, `0x78` and `0x79` are all loaded before the
  first store, as on the CD. Before this slice they were stored one by one.
- The dash count is stored at `20710aca` before the dash program runs, and the
  next point becomes the last one after it: the program's `0x35` reads those
  cells.
- The dash program gets 5 in ECX and GLOBAL as its destination. After a line
  the CD's ECX has the line code's leftover in bits 16 to 31; ours has 0 there
  (decided 2026-12-21). The built-in program, `0x51`, `0x35`, `0x22`, reads
  no register, but a program that overwrites it (`0x0e` with index `0x1779`
  can) may call a native `0x8c`, and every opcode of a nested program starts
  with its registers. So BX is the spacing, and EDX the squared length's high
  half over the divide's remainder. The high half of EBX and all of EBP are
  what the last polygon or line left, on the CD and here: they equal the CD
  while `transform_to`, `crossing`, `project` and `polygon_close` keep writing
  `ebx` and `ebp`. No register reaches the opcode after a strip.
- A half width of 0, or a multiple of `0x800`, still gives a count of 0: G3D-24.

### Buildings (Story 1.9g2q2)

Opcode `0x49`, its colours and its four kinds pass a `struct building` (position,
base, height, width, depth) instead of register-model globals.

| CD | Ours | Form |
| --- | --- | --- |
| `206e97d6` | `building_colours` | `void building_colours(struct building b, uint32_t destination)` |
| `206f5200`, `206f5a30`, `206f6290` | `building_box` | the kind and the building; with `building_head`, `building_size`, `building_wall`, `building_run` |
| `206f6b00` | `building_octagon` | the building |
| `206e9888`, `98a2`, `98bc`, `98d6` | `building_kind` | the kind, the building and the colour program's EDI |
| `206e997d` | `op_building` | decodes the operands and picks the kind through `206fdb9c` |

`building_0` to `building_3` (what `routine()` returns for the four addresses) and
the scattered buildings read AX, BX, CX, DX, SI and EDI once, in
`building_registers`. `publish_eye_turned` is gone.

Kept on purpose, or changed towards the CD:

- The template now runs with GLOBAL as its destination, as the CD loads it at
  `206f59e7`, `206f6247`, `206f6ab7` and `206f790b`. Before this slice it was
  GLOBAL's high half over the depth (decided 2026-12-21).
- The colour program's EDI is the CD's leftover: the depth, under the high half
  of GLOBAL, or of the EDI `0x49` was entered with when `206f917e` was already
  set. No program on the CD is known to read it.
- An address in `206fdb9c` other than the CD's four is called with
  the CD's seven registers published, upper halves included.
- GLOBAL is read again after the colour program and after the template, for
  `+0xc90`, `+0xca0` and `+0x1174`: a program can move the pointer.
- G3D-14 stays fixed: kind 1 with the eye inside, off the map, goes on where
  the CD returns to a wild address. The lane runs that vector on our side only.
- A native `0x8c` in an overwritten colour program or template gets the CD's
  registers. Before the colour program EBX, ECX and EDX hold the base, z and
  the height, and EBP the colour; before the template EBX holds the walls' light
  factor and EBP the height. Their high halves are what the CD has there: from
  `0x49`'s entry, the eye's routine or the view's scale, kept in `struct
  building` until the run. The CD's own programs hold no `0x8c`.

## Retail behaviour worth knowing

- **Three opcodes hang**: `0x01`, `0x4b` and `0x59` are a bare `ret` that
  does not move the counter, so the interpreter runs them forever.
- **The case opcode `0x03` reads its default 128 KB past itself.** A value
  at or past the count sets `bx` to `0xffff` -- index -1 in 16-bit code, the
  default just before the table at `+6` -- but doubles it in a zero-extended
  `ebx`, so retail reads the offset at `+0x20006`. Reproduced.
- **`0x8c` calls an absolute code address from the program**, which is why
  the built-in bytecode embeds G3D's own addresses. Ours maps them through
  `routine()`. The sky program also names code in MAIN (`0x207e9d47`, which
  sets two dwords of the context at `edi`): `routine()` sends an address
  outside the image to `native_thunk` under the retail ABI, which calls it
  with the modeled registers. With the retail ABI disabled, G3D calls the
  typed callback with the modeled EDI as its destination. Retail's handler
  returns at `206e37af` and
  the interpreter restores the saved registers with `popa` at `206e25f0`
  before the next opcode. The OpenFS98 interpreter likewise restores them
  after the callback returns. The native dispatch witness in `maindiff` drives
  real retail G3D with both MAINs and alters callback-return ecx and edx
  for its control. Without the thunk, the in-game view was a black sky over
  flat green (`unmapped` trapped).
- **Scale `+0x44`** uses `fs98_idiv32` for the retail divide at `206e371e`.
  With depth `INT32_MIN`, GLOBAL `+0xd42` set to 23 and divisor -1, the
  numerator is `INT64_MIN`. The host repairs retail to eax `0x7fffffff`,
  ecx `0x1f`, edx `0x7fffffff`. The reimplementation uses the shared divide
  helper and retains the full shift count. The nine-vector lane in
  `g3ddiff` checks both DLLs, ESP and the expected repair counts (five for
  retail, zero for OpenFS98).
- **Some opcodes write into the program they run**: `0x3a`/`0x3c` exchange a
  one-shot word at `+8`, `0x18` rewrites a texture name.
- Opcode `0x47`'s scale stores the eye unshifted for operands above 32 (it
  jumps back into the store), and shifts by `32 - operand` below.
- **`0x07` outside a surface can leave the counter one byte on.** In the map
  (GLOBAL `+0xdca`) with a line colour other than `0x6900` it returns before
  reading its point, having moved the counter only past the opcode's first
  byte, and the program goes on from inside the instruction.
- **The two-word point form is unreachable.** A start or continue point is
  three words, or x and z with y from `.data+0x157` when bit 0 of
  `.data+0x156` is set (the byte is shifted down at every point). Nothing
  in G3D writes `.data+0x156`, and it is 0 on disk.
- **`0x36`, a row of points by a mask, goes on to where its last point
  left it.** Its mask walk moves on with `rol al,1; adc esi,1`: a byte a
  point, and one more each time the bit comes round, not a byte each eight.
  And its counter goes to `(ebx + 15) >> 4` past `+0x1e`, ebx as the last
  point left it. With the bit set, the tail is the eye-space X (16.16) on
  cone rejection, the screen X in software or on a device path that bypasses
  the lookup, and HG2D-9's lookup index when the Direct3D path shades the
  point. With the bit clear, the tail is the stepped Y, or the address of
  `.data+0x104` for a one-point row. That address follows the loaded G3D
  image. Story 1.9g2c passes these values explicitly and gives the retail
  `+0x24` call a dedicated EBX capture. Only the masked row uses the result.
  The 19 directed `g3ddiff` vectors record the tail and successor PC. The lane
  stops before the fetch for address-dependent or distant landings and before
  the second iteration of a zero-count row. The mixed PE32 probe also checks
  that device lookup index zero lands at `+0x1e`.
- **So is the clippers' unclipped path.** Every clipper sends its vertices
  straight to HG2D when `.data+0xf6` is 2, but G3D only ever writes 1
  there, and it is 0 on disk. Ours keeps the path.
- **`0x27`'s vertex loop counts in all of ECX but restores only CX (G3D-10).**
  After the first submission it decrements the saved word and zero-extends
  it. The continuation loop runs at least once. Each iteration restores
  the saved low word over the terminal ECX at `206f1a0e` and decrements all
  32 bits at `206f1a10`. A nonzero high half can carry the walk past the
  encoded indices. The record holds the opcode, the count, the plane
  (copied to `.data+0x1ab`..`0x1b3`) and the signed table indices. Facing
  away, it skips `uint16_t(0xe + 2 * count)` bytes without drawing or closing.

  Story 1.9g2b keeps the counter local and mirrors the zero-extended,
  merged and decremented values to `g3d_ecx`. `table_next` returns the
  terminal value through the flat clipper. A rejected vertex returns the Y
  that reached the rejection, which can be the crossing's Y. On re-entry
  the pass for the reloaded vertex supplies the result, including when it
  rejects. An emission returns HG2D `+0x44`'s captured ECX under the retail
  ABI and the typed vertex result in ABI-off builds. G3D-9 still bypasses
  clipping and adjustment on the raw path.

  The random walk uses bounded facet points. The 15 directed
  `g3ddiff` vectors compare submissions, terminal values, restored counts,
  decrements and branch targets. They stop overrun cases at a controlled
  boundary and check the close and successor on safe paths.

## Retail crashes fixed on purpose

The rule is to reproduce retail's bugs. A bug whose only outcome is a crash
is the exception, decided with the project's owner: fix it, document it
here, and keep the harness clear of it.

- **Opcode `0x60`'s fast triangle** (`0x206f0cec`). With `.data+0xf4` set
  (opcode `0x7d`), outside the map and with GLOBAL `+0x12a4` bit 3 clear, a
  three-vertex `0x60` pushes its vertices for the recursive triangle
  (`0x206f0d6e`) with a `push edi` (the table point's address) that is never
  popped: six dwords a vertex where the triangle reads five, so it draws
  from a skewed frame with addresses among its coordinates; its caller then
  frees only `0x3e` bytes, takes the first vertex's z as its count for the
  counter, and returns to the first vertex's y as a code address. Ours does
  what `0x20`'s triangle and both quads do (push and pop around the loop).
  `g3ddiff` never generates a three-vertex `0x60`.
- **Opcode `0x7b`'s fast quad** (`0x206ec75e`). On the same conditions, a
  four-vertex `0x7b` pushes the quad's depth with `push 0` (`6a 00`, a
  dword) where `0x7a` and both triangles push a word (`66 68 00 00`), and
  frees `0x62` bytes after as they do: the quad (`0x206ecf0d`) reads every
  vertex two bytes off, and the two bytes left over make its handler pop
  the count from the wrong place and return into the middle of an address.
  Ours pushes a word. `g3ddiff` never generates a four-vertex `0x7b`.
- **Queueing a model whose first instruction is not an object**
  (`0x206e5eae`). `+0x38` and the queueing opcodes take a `'v'` model
  whose first instruction (after a `0x89` context) is `0x3a`, `0x4c`,
  `0x3c`, `0x2f` or `0x77`; for anything else retail sets the carry with
  the instruction's address still pushed, pops it into `.data+0x1b7`, and
  returns to the old context as a code address. Ours pops both and refuses
  the model. `g3ddiff`'s models always start with one of the five.
- **Opcode `0x49`'s second kind of building** (`0x206f5a30`, the box with
  a ridged roof). With the eye inside the building and off the map, it
  marks GLOBAL `+0x832` as its siblings do but after a `push edi` that is
  never popped (`0x206f5b07`), so its `ret` returns to edi's value. Ours
  marks it and returns. `g3ddiff` keeps that kind's x near `0x7f00` and its
  width at `0x200` or more, so `x + width / 2` wraps negative and no eye can
  be inside; the other three kinds are steered to hold the eye.

## Drawing

Lines and polygons are clipped in eye space against the four planes of the
view's cone, |x| <= z and |y| <= z, and projected through the view block at
GLOBAL `+0x1198` (`+0`/`+4` x's scale and centre, `+8`/`+0xc` y's) onto the
window at GLOBAL `+0x1194`:

- **Lines** (`0x206e168a`): trivially dropped by outcodes, else clipped end
  by end, five or ten tries; projected and sent to HG2D `+0x38`, the second
  end cached (`.data+0x2e6`) for the next to start from.
- **Polygons** (`0x206e1a1f` first vertex, `0x206e1b30` next, `0x206e1fd0`
  close): a four-stage Sutherland-Hodgman pipeline, each stage keeping its
  first and previous vertex and an outside flag in `.data`; the stages jump
  and call into one another's middles (each entry point is a routine in
  `g3d.c`). Survivors go to HG2D `+0x44` in clip space, x and y clamped to w
  (a w of 0 becomes `0x10000` at 0, 0); the close draws through `+0x40`
  unless GLOBAL `+0x2f0`, which HG2D's `+0x44` counts up per vertex, is
  negative after its decrement. The crossing (`0x206e18c0`) divides by the
  edge's extent, and degenerate edges are where the host's repair fires
  (`0x206e18c6`, the 17 faults seen in a flight).
- **Points** (`0x206e2439`): drawn when |x| and |y| (one's complement) are
  within z, through HG2D `+0x24` with a depth of z shifted by GLOBAL
  `+0xd42` over GLOBAL `+0x320`, an unsigned divide.

HG2D's line, polygon and vertex calls preserve eax, ecx and edx; its colour
lookup `+0x88` writes only a word through its pointer.

**Faces** test their side first: `0x206e7ce5` (a point and normal) and
`0x206e7c4c` (a plane) answer in the sign flag, which their callers branch
on straight after the call. Two more clippers follow the flat one's shape:
the **shaded** one (`0x206eb900`.., a shade per vertex, to HG2D `+0x74` and
`+0x78`) and the **textured** one (`0x206ed710`.., u and v, to `+0x48` and
`+0x4c`). Textured triangles and quads may take a **fast path**
(`0x206f0d6e`, `0x206f1277`) that splits them recursively, to depth 5 or
until the nearest z over the farthest passes 0.75 (`.data+0x178`), with
the shape passed on the stack; HG2D's shaded and textured calls do not
preserve eax, ecx and edx. A fourth clipper, **shaded and textured**
(`0x206ee2b0`.., `0x7a` and `0x7b`), carries a shade per vertex as well,
the high half of the table point's `+0xc`; it adds GLOBAL `+0xc94` and
`+0xc9c` to u and v (as dwords) when it emits, where `0x20`'s vertices add
the words at `+0xc96`/`+0xc9e` up front, and draws through HG2D `+0x50`
and `+0x54` (which hand over to `+0x44`/`+0x40` while GLOBAL `+0xcb6` is
clear). Its own fast triangle and quad (`0x206ec959`, `0x206ecf0d`) are
`0x20`'s with six dwords a vertex and their own depth, outcode and
midpoints (`0x206ff858`, `0x206ff85a`, `0x206ff7e0`..). In the map all
four families draw through the flat clipper. Face loops are `dec` then `loop` (or a word
`dec`/`jne` for `0x2a`): a face of one vertex walks four billion (65,536).

Story 1.9g2d passes each shaded vertex explicitly through the four
planes. The image still holds each stage's first and previous vertices
and the crossing scratch. The signed divide uses the host repair and
keeps its quotient in EBP. Intersections retain all 32 shade bits through
subsequent planes. HG2D `+0x74` receives the upper word. On re-entry the
stage sends the intersection downstream, reloads the saved current
vertex and sends it through independently.

The shaded close reloads each stage's first vertex. Under the retail ABI,
`+0x78` receives the last stage's first X/Y in EDX/ECX when there is no
closing crossing, or the EDX/ECX left by `+0x74` when there is one. ABI-off
builds call typed void entries. Opcode `0x2a` uses a local cursor and
16-bit count. Encoded counts 0 and 1 execute 65,535 and 65,536
continuations after the initial vertex. The 32-vector directed lane stops those
vectors at the first continuation branch. Facing away still advances by
the sign-extended, wrapped word `2 * count + 0xe`.

Story 1.9g2e carries one explicit textured vertex through each plane, with X,
Y, depth and both full 16.16 texture coordinates. The first and previous
vertices and crossing scratch stay in the image. A crossing uses the signed
host-repaired quotient and the high dword of each doubled signed product.
The retail mirror in EBP holds the quotient during interpolation, the input V
when the crossing wrapper restores its registers, and the intersection V when
the scratch vertex is loaded. A re-entry submits the intersection downstream
before reloading and submitting the current vertex.

Under the retail ABI, HG2D `+0x48` receives the clamped X/Y, depth and full U/V.
The clipped emitter leaves U in ESI. The G3D-9 raw bypass submits the input
coordinates and leaves minus depth in ESI. HG2D `+0x4c` receives the last
closer's loaded Y/X or its renderer return if that closer crosses. The raw
close goes directly to the counter gate with the incoming ECX/EDX. The count
cutoff and first-bit exits clear GLOBAL `+0x2f4` and leave GLOBAL in EAX.

Opcodes `0x20` and `0x60` keep their operand cursor and full-width count in
locals. Their first and fast indices scale in dwords, their general next
index scales in a word, and indexed UV adds wrapped word offsets. The wrapped
PC increment is `6 * encoded_count + 0xe` or `+ 0x10` respectively. The
directed lane stops counts 0 and 1 on the first `loop` branch. It exercises
the fixed G3D-11 face triangle on both rebuilt trees. The tile packer fills a
local triangle in reverse order and retains the dword UV offsets and four
literal return-address writes per textured triangle. The dead compare at
`206ea396` is omitted. Both tile paths still call `textured_start`.

Story 1.9g2f extends the explicit vertex to shaded-textured opcodes
`0x7a` and `0x7b`. Each vertex carries X, Y, depth, full U/V and full shade.
The crossing interpolates each field with the high dword of a doubled signed
product. Its mirrors expose the repaired quotient in EBP, the restored input
V/shade in EBP/EDI and the loaded intersection V/shade in those same registers.
Re-entry sends the intersection downstream, then reloads the stage slot for
the second pass. The slot can change during the first submission.

The retail bridge submits to HG2D `+0x50` with wrapped dword UV offsets.
Normal `+0x54` close takes ECX/EDX from the last closer's loaded Y/X or its
vertex call's return. Indexed raw close takes ECX zero from the full-width
loop and EDX from its final vertex. Fast raw close takes both returned tags
and retains adjusted V in EBP. The typed ABI-off calls return void. G3D-9's
raw bypass and the existing G3D-12 fast face quad fix still apply.

The indexed and fast paths use local six-byte operand cursors and full-width
counts. The first and each fast index scale in a dword. The indexed next
scales in AX before zero-extension. Both PC tails now match the CD by
truncating the six-byte product before adding the header as a dword. Count
`0x2aaa` advances by `0x1000a`/`0x1000c` and `0x8000` by `0xe`/`0x10`.
The 52-vector directed lane checks both count tails, the first loop edges,
renderer arguments and close inputs. Full proof runs from
`~/openfs98-verify/p19g2f/queue.sh`.

Story 1.9g2g carries X, Y and depth explicitly through the flat clipper.
The four crossings still mirror retail's wrapper and direct-line results,
including repaired divides and wrapped negative depth. Inbound re-entry
reloads the previous slot after its first downstream pass. The final pass
supplies the continuation used by `0x27`, which restores only CX before
decrementing full ECX. The close path keeps the first-bit skips, signed
count cutoff and raw route. A called close passes `record+0x80` to HG2D
`+0x40`. The retail bridge forwards the live register pair and ABI-off
uses the typed void close.

The directed lane adds 44 flat vectors and `count-one-zero-high` to the
15 inherited facet vectors. It checks actual loop edges and their ESP
deltas, seven producer routes, eight early closes and nine divide repairs.
The bounded runs on both trees had zero differences. Full evidence runs
from `~/openfs98-verify/p19g2g/queue.sh`.

Story 1.9g2h passes vertices, cursors, indices, counts, facing results
and light explicitly through the flat surface producers
(`0x05/06/07/08/09/0f/10`), the indexed helpers, facing and shade, and the
`0x1d`, `0x3e` and `0x27` face loops, including the `0x27` cursor handoff.
The register globals, flags, interpreter, thunks and bridge remain.
Retail-ABI behavior is unchanged and HG2D reuses g2g's `+0x40` and `+0x44`
entries. Line arms, transforms and mesh traversal are deferred to g2i–g2k.

The directed surface lane adds 51 cases: producers, facing and light
(including the overflow vector, which matched retail), ordinary loops,
exits and gates, and 23 compatibility wrappers. Its verdicts pin each
case, variant and side row, checkpoint fields and missing or extra events.
A facet loop that runs past its fixture stops and counts as a difference,
so a perturbed count reports instead of faulting. Full evidence runs
from `~/openfs98-verify/p19g2h/queue.sh`.

Story 1.9g2i passes endpoints and outcodes from `op_start` and `op_continue`
through the streamed line path and passes indices from `op_start_index`
and `op_continue_index` to `table_line`. `decode_flat_stream` returns the
vertex and successor cursor. `line` passes endpoints through `clip_line_a`
and `clip_line_b`, retaining the shared five- or ten-attempt budget and
the different retest order at each end. `line_project` and `line_cached`
pass projected A to `line_second` for the `+0x38` submission. The saved
uncut endpoint, alias-sensitive image access and model residues remain
part of the retail path.

`point` and `value_point` take explicit vertices. `project_point` and
`scale_point_depth` carry screen coordinates and the repaired depth
quotient and remainder into the `+0x24` point and `+0x28` text submissions.
`point` returns the rejected eye X or the renderer tail used by
`op_row_mask`, including a zero depth-lookup index. `row_ends`, `row_steps`
and `row_next` carry the decoded cursor, count and coordinates through
the row arms. `op_row_table` retains the wrapped signed endpoint
displacement and `edge_lights` uses the original strip count as divisor.

The 19-case `line` lane covers streamed and indexed producers, clipping
and projection, points and value text, and rows. Its 128 retail and
rebuilt rows pin ordered effects, PC and markers, endpoint and payload
values, and taken and exit edges with stack deltas. The paired run
passed with zero differences or directed faults. See
`~/openfs98-verify/p19g2i/run.jmyO6I/comparison.log`.

Story 1.9g2j passes XYZ as a `flat_vertex` through `normalise`,
`point_relative_into` and `outcode`. `normalise` returns XYZ, the shift
and whether to write it, along with the values used by
`publish_normalisation` to restore the modeled register results.
`rotate_row` and `rotate_row32` reload scratch and coefficients for each
row so earlier output stores can affect later rows. `transform_words`
takes explicit word operands and a destination and returns the committed
XYZ. `point_from_words` retains the AX/BX/DX and EDI entry contract.
`outcode_a` and `outcode_b` take explicit XYZ for the four-plane code,
and `table_outcode` and the fast tests use `fast_outcode` for the
five-bit code. The `0x62` loop retains its wrapped index and AND/OR reduction.

`point_from_stream` returns the committed XYZ and successor. At the
successor publication sites (`0x206e123f` and `0x206e125b`), EBP/EDI/EDX
hold the decoded fixed-point XYZ, EBX holds the successor, and ESI is
preserved. `point_from_esi` advances ESI before the eye-relative transform.
Both decoding paths in `op_light_point` (`0x28`) advance past the
four-byte header and set EDI to A before entering that decoder. The
larger-light path restores ESI, and all sizes restore the saved PC and
advance it by ten.

`op_define_point` (`0x0e`) uses a signed index and writes the saved A
code and shift after XYZ. `op_colour_point` (`0x11`) uses an unsigned
index, calls HG2D's colour remap and advances PC before reloading the table
base. Its interleaved XYZ reads and stores and its late metadata reads
preserve record overlaps. `op_ground_points` (`0x1a`) and
`op_shaded_points` (`0x29`) carry local counts, cursors and destinations.
Both step through 16-byte records with the original 32-bit zero-count
underflow. The ground writer stores the shift at `+0xd`. The shaded writer
reads the normal through `shade_core` after the XYZ stores and writes shade
at `+0xe`.

`g3d_install` binds Linkage `+0x3c` to `normalise_vector`. The retail
build keeps its `SERVICE` entry and the ABI-off build uses the typed
`fs98_g3d_normalise` entry (void, one `fs98_addr`, XYZ updated in place).
WINDOW's `look_vector` uses the same ABI-off type for `G3D_NORMAL`.
The 12-case transform lane, the mixed WINDOW probe and both writer
transfer controls passed their expected outcomes. See
`~/openfs98-verify/p19g2j/run.8KPTVu/comparison.log`,
`window-probe.log` and `writers-probe*.log` in that run.

## Divides into the host's repair

G3D divides by zero and into overflow and relies on the host's filter
(`0x4119a0`, [host.md](host.md)): `0x206e18c6` faulted 17 times in one
flight, and `+0x44` divides by GLOBAL `+0x320`. The reimplementation
computes the saturated quotient without trapping, as WINDOW's does, and the
harness models the filter.

## Plan

1. **The image.** `src/g3d/g3d_image.inc` (first `tools/gen_g3d_data.py`, retired in Story 1.4 slice 14): the whole `.data` image, with
   its pointers as tables -- data-to-data as image offsets, installed in a
   loop; code pointers (aligned and unaligned) as retail addresses, which
   `g3d.c` maps to its own routines and checks for completeness at load.
   The `.text` data the asm reads (the jump tables) extracted the same way.
2. **The harness first, small.** `tools/difftest/g3ddiff.c` after
   `landmediff`: retail G3D and ours in one process, each with its own
   retail FE over the real scenery, retail UTIL, logging stubs for HG2D
   (every argument; `+0x68`/`+0xa8` answer from the script), CHAIN (the
   callbacks recorded), WINDOW, WEATHERM and the host's 11 services, and
   the host's divide repair modelled. Compared: every import call, GLOBAL,
   the heap, and the whole image, with pointers into it as offsets and code
   pointers through a learnt pairing. Start with the self-contained
   services (`+0x3c`, `+0x40`, `+0x44`, `+0x5c`, `+0x64`) to prove the
   plumbing.
3. **The machine, in address order**, region by region as `window.c` is
   laid out: the transform and clipping core, the interpreter, then the
   opcode handlers, each family added to the harness as it lands. Programs
   come from three places: FE's stream over the real scenery, the
   built-in programs, and a generator that emits every opcode with chosen
   operands (count opcodes covered, not programs run).
4. **The queue and frames** (`+0x30`..`+0x38`, `+0x2c`), then `+0x48`..
   `+0x60`, then breaks (`tools/g3d_breaks.py`), then in-game.

## Progress

**Stage 1, verified.** `src/g3d/g3d_image.inc` holds the image and
`src/g3d/g3d_pointers.inc` its pointer tables (both committed typed source since
Story 1.4 slice 14, checked against retail by `tools/ofs data-images`); `src/g3d/g3d.c` has the transform core (`.text+0x20` to
`+0x535`: the stream's points, relative to the eye with the overflow
recovery, the normaliser, the two rotations, the outcodes) and the services
`+0x3c`, `+0x40`, `+0x44`, `+0x5c`, `+0x64`. `tools/ofs g3ddiff-run`: 20,000
scenarios, 0 differences, every register compared after every call. Every
normaliser branch is reached (magnitudes of every bit length, zero, the
clamp below bit 4, the right shifts at 29..31), `+0x44`'s shift count
masked to five bits 37,421 times, 37,738 divides repaired, and all 148
opcodes' length rules through `+0x64`.

Breaks: the saturation's sign, `+0x64`'s rounding, `+0x5c`'s reload test,
a leftover `ecx`, the clamp moved to bit 1 and its shift to 24 are all
caught. Moving the clamp's edge from 3 to 2 is **equivalent**, not a gap:
at bit 3 both branches shift by 25 (`0x1c - 3 = 0x19`), so retail's clamp
changes anything only for bits 0..2.

Two harness lessons, both from false differences in the first runs:

- **Compare pointer-valued registers as a pair, not per side.** Ours is
  relocated (retail holds the base), and a computed number that happens to
  fall in either side's 100 KB image range looked like a pointer on that
  side only. Registers go into the transcript raw and tagged; the
  comparison accepts two different values only when each points at the
  same offset in its own side's image.
- **Normalise the pristine copy the way the live image is normalised**
  before listing what changed: `.data+0x12a` is a pointer into the image.

**Stage 2, verified.** The interpreter (`0x206e25c0`), `+0x18`..`+0x28`,
init and deinit with all their parts (the variable table, the CHAIN
callbacks, the depth queue's allocation, the texture table, `+0x54`,
`+0x58`, `+0x60`, the library list's ageing), and the opcodes that draw
nothing: end, return, the jumps, calls relative, 32-bit, absolute and
through a variable, case, the ifs in range and masked, setting and moving
variables, the context, and the setters of GLOBAL's drawing state. `tools/ofs
g3ddiff-run`: 20,000 scenarios, 0 differences, over 140,000 generated
programs with every one of those opcodes emitted over 100,000 times, and
1.5 million variable values steered onto the bounds and indices they are
compared with.

The generator keeps to programs that end: branches forward, subroutines in
slots of their own, none of the hanging opcodes, and `0x5b`'s addresses in
GLOBAL fields nothing else names, one field per call (two numbers can name
one field, and a subroutine that called itself through a shared one blew
the stack on both sides). Generation order is execution order, so once a
context may be set it may be set for the rest.

Harness lessons from stage 2:

- **Compare memory pairwise too, not only registers.** G3D makes pointers
  into its own image at run time (`draw_model` stores `.data+0x166` at
  `+0x161`), so the image, GLOBAL and the arena are snapshotted after every
  operation and compared side against side, a dword passing only when both
  point at the same offset in their own images.
- **A stub's leftover registers are the harness's, not G3D's.** G3D hands on
  what an import leaves in ecx and edx (`import_call()` keeps them), and a C
  stub leaves pointers into per-side harness state, so every stub returns
  through an asm wrapper that sets them to constants of its slot.
- **Grep a build for `Error` case-blind**: gas reports with a capital, and a
  failed link left a stale harness running for one round.

**Stage 3, verified.** The drawing core above and the opcodes that use it
directly: surface (`0x05`), start and continue points (`0x06`, `0x07`),
closure (`0x08`), `0x09`, points into the table (`0x0e`, `0x11` coloured),
starting and continuing at table points (`0x0f`, `0x10`), points (`0x37`,
`0x80`) and the bounding-sphere reject (`0x2c`). `tools/ofs g3ddiff-run`: 20,000
scenarios, 0 differences, with 271,411 polygons, 118,434 lines, 16,536
points and 1.77 million clipped vertices compared call by call, and
661,309 divides repaired.

The harness gives each program a scene: the window record and view block in
GLOBAL (kept from the generator's variables), an eye near the origin and
usually the identity matrix, sane depth divisors with an occasional zero.
Lessons:

- **Model the callee's registers where it keeps them.** HG2D's drawing
  calls push and pop eax, ecx and edx, and `+0x44` counts the vertices in
  GLOBAL `+0x2f0`; until the stubs did both, no polygon was ever drawn,
  and 20,000 scenarios passed while checking none.
- **A retail tracer finds where the sides part.** `G3D_BREAK` plants `int3`
  at retail addresses and logs the registers there; a build with
  `-DG3D_TRACE` logs the same points from ours. It found the first stage-3
  difference in one run: a harness op that wrote a random value into the
  point table's pointer (`.data+0x12a`) for an earlier test, so both sides
  read memory at a random address at different times.
- **Find a minimal case first** (`G3D_SMALL`: one drawing per program).

**Stage 4 verified**: 20,000 scenarios, 0 differences (about 9.5 minutes),
with 207,263 flat, 103,992 shaded, 257,023 textured and 248,063 shaded
textured polygons drawn. Covered: faces (`0x1d`), facets
(`0x3e`), separation planes (`0x25`), shaded polygons (`0x0a`..`0x0c`,
`0x12`, `0x13`), shaded facets (`0x2a`) and the colour ramps (`0x50`,
`0x53`, `0x66`), and textured facets and faces (`0x20`, `0x60`) on both
paths -- 77,720 textured polygons in one run, with 3,524 fast triangles and
11,975 fast quads drawn. Every backface outcome, map and scale-word variant
is reached (counted with the retail tracer). Facets that keep their plane
(`0x27`) are verified too, all three paths reached (937 drawn, 906 facing
away, 12 shaded in 600 scenarios), and so are shaded textured facets and
faces (`0x7a`, `0x7b`) with the fourth clipper, both fast routines and the
map's flat path: 41,185 shaded textured polygons in 3,000 scenarios, the
fast routines' draws and splits reached for triangles and quads alike.

Two more harness lessons: a break reintroduced deliberately (the shaded
clipper's edx adjustment) is the quickest check that new code is covered;
and fixtures have to be able to draw -- until the point table was seeded,
every fast triangle indexed zero points and was culled, and the counts
showed it. A third: **a callee that keeps a register hands back the
caller's**, so the call has to be made with it. Software HG2D's vertex
adapter preserves the submitted Y in ECX. Before `import_call` forwarded
incoming ECX, the high half arrived as zero and the `0x27` loop ended early.

**Stage 5: every opcode is in**, the last of them (texture by name,
libraries, buildings, approach lights, ground tiles and their scatter,
runways) described in *Drawing* below, and the Linkage's `+0x2c` and
`+0x48`..`+0x50`. **20,000 scenarios, 0 differences** (about 3.5 minutes);
each family was verified 1,000 to 3,000 scenarios at a time as it landed,
with every outcome reached (a full break run is still to come): the colours `0x1e`, `0x2d`,
`0x2e` (which stores ah where it read al: the handler's address byte
`0x8a`, three times), `0x84`, `0x68`; the level of detail `0x56`; the size
jumps `0x5f`/`0x6d` (`0x206f1ee8`, an idiv by GLOBAL `+0xd4c` the host
repairs); `0x55`, whose x bound is half the low word of the view block's
address (ebx is loaded over the operand); and `0x70`, the eye inside an
area, through retail UTIL's atan2 (`+0x3c`), which `g3ddiff` now loads.
Then a weather effect to WEATHERM `+0x28` (`0x57`), the sun's shade
(`0x30`), a subroutine run as in the map (`0x3f`), a reject by table
points (`0x62`), the light record (`0x69`, `0x6b`, `0x6e`), programs kept
for later in the 64 lists at `0x20710360` (`0x74`, `0x8b`; run when the
scene is drawn, stage 6),
a value at a point through HG2D `+0x28` (`0x91`), and the rows of points
(`0x31` into the table, `0x35`, `0x45`, and `0x36` by a mask -- see
below). And the positions: the object relative to the eye
(`0x206e686c`) and the eye relative to the reference and the object
(`0x206e69cd`), turned by a heading (`0x206e6aa8`), all through retail
UTIL (`+0x2c`, `+0x40`, `+0x48`, `+0x4c`); the box tests `0x73` and `0x1b`;
an object's shadow down the sun (`0x40`, which can stop the program) and
`0x82`, which runs `0x40` on a fake instruction at `0x206fd8e7` with the
bytes after its own opcode as the context -- reading its record six bytes
past its own end. The objects: an object's distance on the x87
(`0x206e694a`, the same instructions on x86, `FS98_PORTABLE_FP` for the
long double path), its sphere against the view in eye space (`0x206e1774`),
the eye from its offsets at a scale (`0x206e63ee`, counting overflows), and
the opcodes that place and test one -- `0x34` (which also sets the scale
word), `0x2f`, `0x77` (which writes its altitude into the program first),
`0x4c`, `0x83`, `0x3a`, `0x3c`. A range rejection counts down GLOBAL
`+0xe04`; an out-of-view one returns past the count. Their one-shot word at
`+8`, taken when `.data+0x17c` is set, names an entry in the depth queue,
which `g3ddiff` leaves 0 in the programs it runs and the queue fills in
when it draws.

**The depth queue** is in too: `+0x38` (`0x206e5d60`) queues a model,
prepared from its first instruction and sorted by distance (a binary
search, then a `std; rep movsd` to open the slot); full, it reuses the
farthest entry's place, and a refused model gives back the newest place
even then. `+0x34` (`0x206e600f`) draws the entries whose altitude offsets
fall in its range, farthest first -- all but the farthest when the queue is
at its limit -- each model run with its one-shot word set to its entry's
offset; `+0x30` draws them all and empties the queue. The queue's size
comes from the table at `0x206fd864` (250..700 entries) by GLOBAL
`+0xb60`, which `+0x38` and `+0x34` read unclamped (init clamps it to 4):
at 5 the "limit" is `0x206fd878` itself, 0 before anything set it, so a
queued model takes entry -1, the count goes below zero and the insert
writes before the queue. `g3ddiff` keeps the level in 0..4, as the game's
detail levels are. The opcodes `0x32`, `0x2b` queue at an offset,
`0x75` into the second queue (`0x206fd880`, which the scene draw empties,
stage 6), and `0x5a` runs a subroutine nested and goes on past
itself (it queues only when the subroutine set `0x206fdc37`, which the
ground tiles do). `g3ddiff` keeps sixteen models at
`programs+0x10000` for the whole scenario, as the queue holds pointers to
them, and two more operations: `+0x38` and `+0x34`/`+0x30`.

**Shadows**: points into the table (`0x1a`, and `0x29` with a shade each),
which in the map are carried down the sun onto the ground (`0x206e7047`:
through the sun's matrix with `.data+0x1bd` set, scaled by `0x206fd8e7`
with `0x206fd8dd` set, each axis an idiv the host repairs, clamped to
+-0x7fff); and `0x4a`, which builds the sun's matrix from an object's
angles through WINDOW `+0x2c` -- `g3ddiff` now loads retail WINDOW for it
-- and runs a subroutine as a shadow while the sun is high enough.

**Meshes and lights**: `0x90` (compiled C) draws a mesh of table points by
byte index from a base, a fan of triangles with GLOBAL `+0x12a4` bit 4 and
polygons otherwise, behind its own plane test, and steps past its bytes to
an even *address* -- after an odd-length instruction (`0x19`'s), one byte
short of its last; `0x28` draws a light, a
point at size 1 and a blob through HG2D `+0x84` larger, sized by a rough
16-bit distance (`0x206f514f`) and a 16-bit idiv the host repairs (0x7fff or
0x8001, remainder 0x7fff).

**Transforms**: `0x33` (three angles), `0x3b` (a variable's record of
them; in the map only the heading) and `0x46` (a move of the eye and angles
plus variables' words) run a subroutine turned, the view state pushed and
popped round it (`0x206ef162`/`0x206ef1e0`: matrix, eye, sun, angles,
`.data+0x198`). The turn (`0x206ef25e`) takes UTIL's sine and cosine of
each angle and applies heading, pitch and bank to the eye and the sun (as
64-bit products `<< 17`, their high dwords) and to the view matrix (16-bit
products summed in 32 bits and doubled, the high word saturating on
overflow -- `0x7fff` when the doubling came out negative, `0x8000`
otherwise); each is skipped when its angle tests 0 **as a dword**, so the
word after it counts too. **Object shadows**: `0x41` builds the sun's
matrix from an object's angles (WINDOW `+0x2c`), turns the shadow's sun
vector (`0x206fd8ff`.., which the map's facing tests read) by them in
sign-and-magnitude 32x16 arithmetic, and runs a subroutine as in the map
with `.data+0x1bd` up; `0x46` with `.data+0x1bd` set (`0x206e7dce`) moves
by its offset carried onto the ground and turns the sun's matrix by
columns (`0x206e8030`). `0x206e7dce`'s branch for `.data+0x1bd` clear,
which would pass whatever cx, bx and dx hold to WINDOW as angles, is never
reached and is left out.

**Strips** (taxiways, roads): `0x69`/`0x6b` start one, `0x6a`/`0x6c`
(the same width), `0x78`/`0x79` (a width of their own) and `0x6f` (edge
lights) draw a segment to the next point (`0x206f48f0`): nothing when both
ends are out of view on one side; a quad, with a joint to the last
segment's far corners, when the eye is beside the segment, near an end, or
the width over the nearer end's distance squared (an unsigned 32x32
product, a 64-bit divide the host repairs) is 6 or more; a line at 2 to
6; nothing below. Then the centre-line dashes (the built-in program at
`0x20710ab8`, a `0x51` and a `0x35` over the segment's own fields) or, for
`0x6f`, rows of lights along both edges -- but `0x6f` reaches them only
from a quad, as its line path returns first.

**Textures by name**: `0x18` lower-cases its 8.3 name in the program
(USER32 `CharLowerA`, G3D's other import; OpenFS98 calls the same), reads
"red " and "side" as "side2" with GLOBAL `+0x12a4` bit 0, skips
`"water   .r8"` (`0x206ff8c6`) unless GLOBAL `+0x11bc` is set -- comparing
13 bytes with `repz cmpsb` and taking the count left, so a name that
differs only in its last byte counts as the same -- and finds its slot in
the texture table: the one cached in its operand, one with the name and
context, a free one, or the one aged most (failing when even that one is
younger than this one). A slot taken afresh is named but not loaded; one
taken from another texture is reloaded through HG2D `+0xa8`. With a
texture, GLOBAL `+0xc8c`, the offsets and WINDOW `+0x20` (the cofactors,
once a frame); then it opens a surface. `0x5d` opens one with the texture
there is. `0x19` takes a texture by a nul-terminated name after the opcode,
through the host's string services: a name other than the last one
(`0x206fd8d0`, 13 bytes; host `+0x2c0` `_strcmpi`) is copied there (`+0x2a8`)
and handed to HG2D `+0x68` with the context, which loads it and answers 1
(GLOBAL `+0xcbe` 1 then). It always sets GLOBAL `+0xcbc` to 0x40 and
`0x206f91b5` to 0x100, and steps past the name, its nul **and one byte
more**. The harness's string stubs are the host's own code (and the CD
MSVCRT's C-locale `_strcmpi` loop), as what they leave in ecx and edx is
theirs.

**Libraries** (`0x63`): a 16-byte id after the opcode, looked up in the list
at `0x20710a70` (the host's growable list, 0x18-byte entries: the id, a
block, a count). An id not there is added and fetched through FE `+0x3c`,
once for its size (a byte read into the frame, the size back through a
dword there), then into a block from host `+0x20c` (the size read to
`0x20710a8c`); an id FE does not have leaves the entry without a block, and
it is never asked again. The count goes to 3 (CHAIN list 3 ages it once a
frame and frees the entry when it goes negative), and a block is run, as
`+0x1c` runs a program, inside the program that named it -- nested
`interpret()`, which returns to the instruction after the id. `g3ddiff`
serves four generated libraries from its FE stub, seeds the list with some,
and leaves the case opcode out of them: a case reads its default 0x20006
bytes on, which a library's copy in a block does not hold.

**Buildings** (`0x49`): the eye in the object first (`0x206e6aa8`); then a
kind and colours from the first word (the kind from bits 4..3 and colours
from bits 2..0, or for a negative word the low two bits and colours
0xffff), and a position and sizes. Its colours are one of eight built-in
programs (`0x206fdb7c`), run without a context (`0x206e97d6`). Each kind
fills in its own built-in program, a template of 0x200 bytes from
`0x20710ad0`: three boxes (plain, a raised ridge, and a base wider than the
top) and an octagon. The template gets a reject sphere and a detail jump,
its corners, its apparent width and height at the view's scale
(`0x206f1ee8`), and a texture strip for each wall: a shade from the sun on
the wall's normal, in 0x20 steps, and extents from the wall's length and
height cut to the apparent size. The filled template is run with GLOBAL
`+0x1174` set. With the eye inside, GLOBAL `+0x832` is set to `0xe`.

**Approach lights** (`0x72`, off the map): an 18-byte record (heading,
width, threshold, flags, one of ten patterns, a count, a VASI) is copied to
`0x2070fe5a`, the view is turned to its heading (`0x206ef03c`, put back by
`0x206ef0e1`), and a program is written at `0x2070fe96` and run, from a
header at `0x2070fe82` with flag bit 0. The emitters are hand-written and
pass everything in registers: colours (`0x51`, flashing `0xf016` with a
`0x30`), lights (`0x37`), rows (`0x35`) and bars (`0x45`), each row left out
when both of its ends are past the eye's z (GLOBAL `+0xce6`). The patterns
are rows across at 0xc8 or 0x64 spacings, with wing bars at one of them. A
bar of the record's count follows. Pattern 1 tests the word 0x1204 bytes
past the instruction, not in GLOBAL, as it loads GLOBAL into edi but
reads `[esi+0x1204]`. The VASI's bars are red or white by the eye's slope
against the bar's angle (UTIL `+0x2c`, unsigned divides the host repairs).
The sequenced flashers (bit 4) read three words past the record that
nothing writes: their step divides by zero, which the host repairs, and
their loop count is 0, so they draw one colour and move a word of state.

**Ground tiles** (`0x3d`, `0x7f`): a tile of a kind (its low byte, edge
flags above), a mode, a 32-bit size each way, a height added to GLOBAL
`+0x30a`'s 48 bits before the eye is moved (`0x206e63ee`), two texture
origins and a seed. Mode `0x22` is a textured grid of 0x100 cells, or
four times as many of 0x40 when the tile is one cell or one row whose
flagged edges allow it. Each vertex's height comes from a byte table at
`0x206fdcf1`, indexed by the vertex's position at the detail's step, which
is chosen by the first texture origin's size against five thresholds. The
height and texture-word scales come from the kind, or for kinds 0xd and
0xe from the season (GLOBAL `+0x248`, two on in the south). The cells are
drawn through 0x15's cell walk with their own cell routine (`0x206e9e2f`):
each cell is split by the parity of the cell and of the texture origins at
the detail's shift, and a triangle that faces the eye (a 64-bit sum of
height differences against the eye's offsets) is drawn. With a texture,
the vertex routines pop their return address into `.data` (`0x206fd968`),
push the vertex on the machine stack for the fast triangle, and push the
address back. Ours stores retail's return addresses there, as that word is
compared. Without a texture, the vertices go to the shaded polygon. A grid
whose vertex count does not fit the 0x400-vertex block is drawn flat.
Modes `0x11`/`0x55`, `0x33` and `0x44` run a built-in program per kind or
edge pattern. Kinds 0x88 and 0x89 draw a small lit grid. Kinds 0x81, 0x82
and 0x8e scatter buildings afterwards, as `0x7f` does on its own. The
scatter is an 8 by 8 grid (6 by 6 for kind 1) with the eye moved again at
16 times the scale. Each cell's building comes from the C library's LCG
(times 0x343fd, plus 0x269ec3) seeded by the cell and the tile's seed. A
building is placed when its first number shares a bit with the detail's
mask. Its size comes from the room left to the tile's edges, and its kind
from one of two tables of 0x49's kinds (`0x206fdbac`, `0x206fdbd8`). After
each building, GLOBAL `+0x832` is cleared, and set to 6 with the eye
inside. Two native routines are called from the tiles' built-in programs
through `0x8c`: the texture's origin (`0x206ea7d0`), and the view turned by
0x1536 for WINDOW's cofactors (`0x206eb5dc`).

Mode `0x22` reads its height scale from eight words at `0x206fde51` by the
kind's high nibble, so kinds from 0x80 read on into the pointers at
`0x206fde61`. **Retail gets halves of its own addresses there**, and
OpenFS98 reads those words as retail's (`retail_word()`, which turns a
relocated self-pointer back into retail's value). The scatter's kind 1
building is the one that crashes with the eye inside. `g3ddiff` keeps the
eye-in-object words it seeds off the scatter's positions, which fall at
0x20 or 0x60 within each 0x80.

**Runways** (`0x42`, `0x44`): a record of 0x40 bytes (0x52 with bit 0 of
`+0x1d`). It holds a position, a heading, a length (at most 25000) and a
width (at most 600), markings, a number with an L, R or C designator,
lights, a surface, the thresholds' displacements and overruns, and an
approach-lighting record for each end. The record fills the built-in
program at `0x2070f01c`: its object instruction, outline and surface
texture (`runway0N.r8`). The program tests that the eye is above the
runway and that its corners are in view, then calls back through `0x8c`
into twelve hand-written routines (`0x206f24f9`..`0x206f38a3`):

- the thresholds, with their displaced-threshold arrows;
- the centreline dashes;
- the touchdown, aiming-point and fixed-distance marks;
- the side stripes, which go on from where the last frame left them;
- the numbers, drawn from glyph triangles at `0x2070ec2a`;
- the edge, threshold and touchdown-zone lights;
- 0x72's approach lights for each end.

A marking routine writes points to a list (`0x2070f25c`) and its marks to
a byte list, then turns the marks into surfaces over table points from
0xd3. The far end's markings are the near end's, turned end for end. Each
bar is drawn as a quad near the eye and as two points further off, and
dropped beyond the detail's range. That range is 25000 times the view's
scale, times the window's `+0x84`. Retail details kept:

- The colours (`0x206f32b8`) are read past the *address* of the record
  pointer, 0x2070ebb4 (`lea` where `mov` was meant), so they are words of
  G3D's own state.
- A threshold's stripes step over their mirrors with a 16-bit add to di.
- The touchdown marks divide by 600, which faults at a width of 600 and
  is repaired by the host.
- The surface word is indexed by the unclamped surface, so it reads on
  into the glyph pointers (`retail_word()`).

**Grids of ground** (`0x15`): columns, rows, cell sizes, origin and height
range, then a texture word and a height a vertex. The box's eight corners
go first (as table points 0..7): all out of view on one side and the
vertices are skipped; the eye inside below the top draws the floor. The
vertices then fill the point table from 0 (a grid of more than the table
holds writes past it), and `0x206e8d73` visits the cells within 5000 of the
eye's, far rows and far cells first, the eye's row and column last,
through a routine whose address it keeps in `.data` (`0x206e9508`). Each
cell is split along alternate diagonals; a triangle is drawn (through the
textured fast triangle, its texture word's bytes as u and v) when a 64-bit
sum of the eye's offsets against its normal's terms has the right sign;
the cell under the eye with neither drawn sets GLOBAL `+0x832` to 2.

**The mesh compiler** (`0x38`, `0x206e35b0` and the compiled C below it to
`0x206e361a`): with GLOBAL `+0x12a4` bit 4 it turns itself into a `0x02`
and rewrites the next instruction it can take -- a surface of table points
(`0x05`, `0x0f`, `0x10`.., `0x08`), a facet `0x3e` or a face `0x1d`, of 4
to 150 points, past any `0x1e`, `0x7d` or `0x81` -- as a `0x90` mesh and
nops. It triangulates in single-precision floats: the points scaled by the
float at `0x206f8000`, ears found by an angle-weighted sum of normals
(`0x206e3090`, through MSVCRT's `_CIacos`) and a containment test
(`0x206e3260`), then packs the triangles as fan bytes from the lowest index
(starting the minimum at 0xff); when they do not fit it triangulates again
by fans (`0x206e2db0`) but packs with the first triangulation's count. The
face's plane distance is a dot product of zero-extended words. Because the
decisions turn on which float intermediates MSVC rounded and which it kept
at extended precision, this block was at first carried over as its own
instructions on x86 (`src/g3d/g3d_mesh.S`, generated by
`tools/gen_g3d_mesh.py`, with the CD's `MSVCRT.DLL` `_CIacos` transcribed
beside it). Since 2026-11-14 every build uses the C below, and the
transcription is deleted.

Story 1.9g2k makes the `0x90` reader's operands explicit. `op_mesh`
reads the unsigned word count and passes the plane address to
`mesh_facing`. On admission it passes the byte stream, count and base
index to `mesh_fan` or `mesh_polygons`. The fan carries centre and
last-edge indices across triangles. The polygon path closes and reopens
on a later marker, reloads that byte after the close/open calls, and
submits explicit indices through `mesh_vertex`. Both paths retain the
marked-group read-ahead (G3D-15). The fan seeds centre and last to zero
(G3D-16), which the bounded `mesh-fan-unmarked` case pins. After clearing
the handler's scratch flags, `op_mesh` reloads the current PC and
`mesh_end` aligns `PC + count + 0x10` down to an even address.

`op_compile_mesh` passes the program address, point-table address and
`mesh_successor` to `g3d_mesh_compile` when GLOBAL `+0x12a4` bit 4 is set.
The compiler takes a `g3d_mesh_successor` callback declared in
`g3d_mesh.h`. `instruction_next` supplies the address, length and detail
to both `mesh_successor` and the retail `next_instruction` service.
The retail `+0x64` adapter retains `ret 4`, with the result in EAX, length
in ECX and multiplier or wrapped grid product in EDX. An invalid opcode
clears the result and length and preserves incoming EDX. The ABI-off
slot binds `mesh_successor` with the typed `fs98_g3d_next_instruction`
contract used by MULTIP.

**The mesh compiler** is `src/g3d/g3d_mesh.c`: the same routines
in C, expression by expression, each value kept where retail keeps it (on
the x87, or stored to a float). On x86 its arithmetic is the x87's own,
under the caller's control word. Without an x87 (or with
`FS98_PORTABLE_FP`) it is a software 80-bit float: add, subtract,
multiply, divide and square root correctly rounded to nearest at the
precision control's 24, 53 or 64 bits (`g3d_mesh_precision`, 24 by
default, the precision the game compiles meshes at), with the extended
exponent range, as the x87 rounds. `fpatan` ignores the precision control,
so the arctangent is worked out at 64 bits (three halvings and an odd
series), within five units of the 64th bit of the hardware's and exact in
82% of a million trials. The C library's `atan2`, good to 53 bits, was not
enough: it parted from the x87 in 5 of about 35,000 polygons under 24-bit
precision, each traced to that one instruction.

**The game compiles meshes at 24 bits.** The compiler runs only with GLOBAL
`+0x12a4` bit 4, which only HG2D's Direct3D device scene sets, so the
software renderer never compiles meshes. A probe at the compiler's entry
(a scratch build, 2026-11-15; all-ours game, Direct3D `640x480x16`, 500
passes) read control word `0x007f` at every compile on PARIS, HONGKONG,
NEWYORK, KAUAI and STGEORGE; CVINSON compiled none; all six stayed
frame-identical to retail. HG2D's batch initialisation also leaves 24 bits
(`hg2d.md`, slice 46). On x86 the C uses the caller's control word, so the
default matters only without the x87.

`tools/ofs g3dmeshdiff-run` runs retail's own mesh compiler (the CD's G3D.DLL
loaded as `G3D_mesh_retail.dll`, called at `0x206e35b0`, its `+0x64` sibling
`0x206e2850` jumped to the harness's instruction lengths, its `_CIacos`
import bound to the CD's `MSVCRT.DLL`), the C on the x87 and the C on the
software float over the same polygons -- planar and star-shaped
(some concave), bent, with repeated and collinear points, spreads of
indices round the 0xff limit, as facets, faces and surfaces behind the
opcodes the compiler steps over -- each under a random precision control,
comparing the whole program buffer and the control word after: **100,000
polygons, 0 differences on either path**. Deliberate breaks in the C (the
third's last bit, a float rounding skipped, a product taken from the float
where retail keeps it on the x87, the adder at 64 bits under any
precision, the packing bound) are all caught. `tools/ofs g3ddiff-meshc-run`
builds the module with the software-float compiler in it and runs `g3ddiff`
against retail: 20,000 scenarios, 0 differences (2026-11-26), and the third's break
caught there too. That build runs the software float at 64 bits, as the harness runs retail's compiler
(`__fpreset`'s control word `0x037f`, measured at the service call); at the game's 24 it differed on 43 of 20,000,
the low bits of `winds_round`'s angle sums flipping a decision. `tools/ofs g3d-portable-breaks` breaks the
portable arithmetic (two mutations, both caught). With the x87 C in it, the module's own `g3ddiff-run`
gives 20,000 scenarios, 0 differences (2026-11-14).

The 1.9g2k paired run matched 100,000 polygons in both x87 and software
C on each tree with patched lengths `4/6/8`. The expanded harness also
passed with the live CD decoder and the rebuilt `+0x64` successor on
`4/2/4` programs. It checks the rewritten bytes, the FP control word
against its seed and, in the integrated lane, up to eight successor
offsets. The successor-plus2 control produced 62 differences in each C
path. The observed `g3ddiff` run matched its 10 mesh cases and 12
`next-lengths` vectors with zero directed faults on both trees. See
`~/openfs98-verify/p19g2k/run.XUPYCx/queue.log` and
`g3dmeshdiff-*.log` in that run.

The harness slows the longer one process runs (2,000 polygons take about a
minute, as they did against the transcription), so long runs go in chunks:
`g3dmeshdiff.exe N first` starts at scenario `first`. Do not run it while
`tools/ofs g3ddiff` copies `G3D_retail.dll` into the same directory: a DLL
rewritten under a running process gave false differences once, hence its
own copy.

Harness lessons from the breaks of stages 1 to 4 (15 missed at first):
**a fixture has to reach the boundary a comparison sits on**, and random
values almost never do. `g3ddiff` now steers: counters seeded near their
turns (`0x206fd6d0`, `0x206fd1fe`, GLOBAL `+0xcbe`); table points on the
view's cone and at 3:4 depths (the fast routines' 0.75 exactly); rejects
whose point and radius the generator works out as `point_from_words()`
would, onto each of the sphere's boundaries, with a radius where sqrt 2's
last bit shows; plane distances at the eye's dot product, give or take one;
map faces at right angles to the sun, where the borrow shows. And **an
outcome has to stay visible**: a reject's skipped `0x09` only counts in a
GLOBAL word later instructions reset, so half of them skip a `0x87`
instead; the polygon closes log GLOBAL `+0xc90`, which HG2D reads. The
generator's own state (scene flags) must be set before it makes anything
-- twice the sides' programs parted because the models were made from what
the other side's last scene left. One break is a proven equivalence:
`sphere-part` (a partly-in sphere taken as wholly in), as both callers
test only for out.

Harness lessons from the last opcodes. Each one first showed up as a
false difference:

- **Memory outside the image differs, so the generator must not reach
  it.** A runaway facet loop (0x27 relies on its points leaving ecx's high
  half 0, and the earth, +0x2c, draws over those points) and a season that
  a variable write had set high (a tile reads names by it) both read past
  the image, where retail finds its own code and OpenFS98 finds something
  else. The harness re-seeds the facet's points before a program when
  they no longer qualify, and keeps variables off GLOBAL `+0x248` and
  `+0xb60`.
- **Retail rounds some addresses, not lengths.** 0x90 steps to an even
  address. Once 0x19 made odd lengths possible, the generator's own step
  for 0x90 had to round the address too.
- **Harness state that one side changes must be reset before the other
  side runs.** The window record's `+0x84` (the runways' detail range) is
  the harness's, shared between the sides.
- **Steering reads state at generation time**, so it holds only while
  nothing earlier in the program has changed that state. For example, 0x72
  turns the eye unless the words over the angles are clear.

**Stage 6: the CHAIN callbacks, verified**: 20,000 scenarios, 0
differences, with the frames below in them. They are the nine init
registers on seven lists, which make G3D's frame:

| list | retail | what |
| --- | --- | --- |
| 1 | `0x206e4b99` | the frame's step: the scene builder, the fast routines' threshold by GLOBAL `+0xcb4` (from `0x206fd784`), the ground under the eye, and every other frame (`0x206f91b5` halved to 0) `0x19`'s texture by name at `0x206fd78e` |
| 1 | `0x206f01dc` | the textures aged |
| 3 | `0x206eb55a` | the season's letter in the ground textures' names |
| 5 | `0x206e5500` | the ground's height eased to a new one over 30 frames |
| 6 | `0x206f4505` | the 64 lists of kept programs emptied unrun |
| 9 | `0x206f01b0` | the textures aged |
| `0x10` | `0x206e48de` | the scene drawn (below); with the scene off, the areas block freed |
| `0x14` | `0x206f0322` | message `0x46`: every texture released |

and list 3's library ageing from stage 2. **The scene** is a program built
from FE's stream (`+0x18`) in a block of `0x40000` bytes from the host: the
far part, pieces while they fit, closed by `0x48 0`; the near part, each
piece behind a `0x8d` whose operand FE gives (none, and the `0x8d` goes; an
odd size padded with a three-byte `0x86`); a `0x22`. Beside it, the areas
program: the type `0x65` records FE's search (`+0x54`, `+0x20`) has within
`0x206fd760` of the eye, appended while they fit in `0xff8` bytes of a
`0x1000`-byte block. The scene is checked when the eye leaves the ground's
range (below) or GLOBAL `+0x444` bit 3 or 5 asks: it is rebuilt at once,
under the busy cursor (host `+0x50`), with none yet, a build dropped, the
view changed, no area under the eye, or the eye `0x206fd758` or more from
where it was built; nearer, it is rebuilt a state a frame (five, through
the table at `0x206fd839`, `0x206f9176` pieces a frame). Bit 2 rebuilds at
once unchecked. The far part's level (FE `+0x48`) goes by the latitude's
magnitude against five edges.
**The ground** (`0x206e504f`): within `0x10000` of where the scene was
built, the pieces a frame by the distance (15 within 3000, 25 within 5000,
50 within 7000, `0x7d00` beyond; past 7000, or 9000 while building, the
scene is checked instead), and the first of the far part's `0x44`-byte area records
whose ellipse takes in the eye gives the ground's height, which list 5
eases in; kind `0xf0..` clears GLOBAL `+0x11ec`. The areas program then
runs with the eye at the reference and the identity matrix. **The draw**
(list `0x10`, with GLOBAL `+0x390` 2): the ground tiles' frame
(`0x206eb681`: four texture programs, the box's corners and the ground's
height into the built-in program at `0x206fe108`, which is drawn), GLOBAL
`+0x11ec` set for views 0 and 1, GLOBAL `+0x20` to the reference's height,
the scene program, the second queue (`0x75`'s), CHAIN list `0xf` told, and
the programs `0x74`/`0x8b` kept in the 64 lists run and emptied.

Kept from retail: the ground takes its magnitudes with `cdq; xor; sub`,
which leaves the sign in edx, and loads its distance limit into edx, whose
high half outlives the 16-bit piece counts after it; a callback hands both
back. The first transliteration had neither (295 scenarios of 1,000
differed in edx). `cmp word [esi], 0x5a` before each area record branches
to the next instruction either way.

`g3ddiff` calls the callbacks two ways: one at a time with every register
scripted, and as **frames** -- lists 1, 5 and `0x10` in turn, 2 to 8 times,
as the host runs them, CHAIN calling every callback on a list. The frames
steer the scene's GLOBAL fields (on and drawn mostly, the builder's bits in
`+0x444` now and then, the view's number steady, the level, the tiles'
texture words, the eye's height at `0x206eb838`'s threshold -- through
`+0x574`, which the ground copies over `+0x5c4` before the tiles read
it), keep the pieces a frame small now and then, and move the eye by
chance or to the distances the code turns on: 3000, 5000, 7000, 9000 and
`0x206fd758` from where the scene was built, give or take one, and the far
part's level edges. FE's stream, search, level, reset and bands are stubs
over generated pieces (far ones of area records round the eye, near ones
program blocks, now and then empty) and records (now and then one of nops
that fills the areas block to within a few bytes). Lessons:

- **An operation that does not set up its scene reads what the fill
  left.** As a scenario's first operation, the frames read the view block
  through a random GLOBAL `+0x1198`, and the buildings' apparent size came
  from memory that differs between the sides (their snapshot buffers). It
  showed only after one particular earlier scenario; `G3D_ONLY=a,b` runs a
  list of scenarios, which paired them.
- **A break can exhaust the arena** (one that leaks a `0x40000` block a
  frame). Inside G3D that now ends the scenario as a fault would, rather
  than the run.
- **What is made once a scenario must survive what is made each
  operation.** Each program's generation filled the whole programs buffer
  with random words round the models, so the libraries, the scene's pieces
  and records, and the models' case defaults (read `0x20006` on) were
  garbage after the first program -- the same garbage on both sides, so it
  showed once in 20,000 scenarios, when a case jumped into the middle of
  another model and its index reached memory below the image, mapped on
  ours' side only. The fill now spares `0x10000..0x17000` and
  `0x30000..0x37000`.
- **Steering can undo steering.** A variable steered for a later
  instruction could land on the eye or the view's matrix (GLOBAL
  `+0xcdc..+0xcf9`) or `+0xd42`, which `0x36`'s landing had been worked
  out from; its counter then went off past the program into process
  memory. Those fields are no longer mapped as variables. Nor had stage
  5's scenery opcodes (`0x3d`, `0x7f`, `0x42`/`0x44`, `0x72`, `0x49`, and
  `0x63`'s libraries) been marked as moving the eye or turning the view,
  which they do; they are now.

List 3's season letter is read by GLOBAL `+0x248` without a bound, so a
season past 3 reads on through the image, its pointers included, which
`retail_byte()` gives as retail's.

Left out as dead, with no reference in code or `.data`: `0x206e11c8` (a
string copy), `0x206e11d8` (a per-axis step divided by `cx`), the
`call`/`retf` stubs at `0x206e155f`..`0x206e1576`, and `0x206e1404`, which
only one of those stubs calls; the `call`/`ret` wrappers at
`0x206e1742`..`0x206e1773`; and `0x206e3cc8`/`0x206e3ce6` (reached only
from themselves) and `0x206e3db5`.

## The breaks

The historical `tools/ofs g3d-breaks N=1000` run applied 317 deliberate
breaks from `tools/g3d_breaks.py` one at a time and ran `g3ddiff` on each, with **279
caught, 7 proven equivalent, 31 missed** at 1,000 scenarios (about 4
hours). Re-run on 2026-11-18, with a crash counted as a miss (since
0cc637b): 278 caught, 32 missed, `plane-facet-skip` crashing before the
comparison finishes. Run again at 4,000 scenarios, 12 of the 31 were caught (`bld-inside`,
`al-bar-one`, `tile-diag`, `tile-lit`, `tile-floor-height`, `tile-uv-offset`,
`tile-33-kind`, `rw-presence`, `rw-threshold-wide`, `rw-aiming-narrow`,
`rw-number-narrow`, `sc-take-pad`): those boundaries are reached, rarely.
**19 are still missed at 4,000**, all from steering not yet reaching an
exact value:

- the ground tiles: `tile-whole-one` and `tile-sub4` (a tile split into
  four), `tile-scatter-eye` (the eye inside a scattered building),
  `tile-cofactor-heading`;
- the runways: `rw-short` (a length of exactly 3000), `rw-heading-op`,
  `rw-stripes-room`, `rw-bar-near`, `rw-threshold-max`, `rw-di16`,
  `rw-dash-near`, `rw-dash-max`, `rw-zone-left`, `rw-number-eleven`,
  `rw-number-swap`, `rw-reciprocal`, `rw-light-bar-side`, `rw-zone-lights`
  -- most need a displacement, a number or an eye position exactly on a
  boundary;
- `dr-c90`, the frame's draw of the second queue: reachable, but the
  models the probes put in it were rejected by their view test.

The historical broad run classified seven as equivalent. Story 1.9g2l
catches `move-unsigned` separately with guarded source decoys. The original
seven were
`norm-clamp-edge`, `move-unsigned`, `scale-equal`, `sphere-part`,
`bld-wall-len`, `bld-colour-none`, `bld-1174`. Each missed break is a gap
in the fixture, not a known difference. The code it covers matches retail
wherever 20,000 scenarios reach it.

## What 6.10.446 changed

Patch Set 1 (`docs/building.md`, "Which CD") links it at `0x206f0000` instead of `0x206e0000`. This is static reading of both binaries: no 446 code has been run
against ours (Story 3.1b). Functions not listed have the same instructions. The table comes from
`tools/delta_446.tsv`, which also has the evidence for each row; do not edit it here.

- Four built-in tile programs grow by 6 bytes each. The inserted opcode 0x89 makes `0x2070dc29` the variable context; `op_tile` and
  `tile_kind_name` write the word at `0x2070dc31`.
- The ageing half of `age_textures` keeps its last frame number in what was `texture_reload`'s temporary (`0x206ff8a0`).

<!-- delta-446 begin: tools/check_delta_446.py --docs -->
| Kind | 418 | 446 | Name | What 446 does | Readme |
| --- | --- | --- | --- | --- | --- |
| code | `0x206e6e7d` | `0x206f6e7d` | op_shaded_facet | The drawing is split over three new helpers. The skip over a hidden facet is computed in 32 bits from the unsigned count, not in signed 16 bits | gouraud textured polygons without a texture |
| code | `0x206e87d1` | `0x206f879a` | op_shadow_run | No longer needs GLOBAL +0x390 >= 2 | none |
| code | `0x206ea8b2` | `0x206fa872` | op_tile | Two modes clear the word 0x2070dc31 | Rolling Hills texturing |
| code | `0x206eaf09` | `0x206faedb` | tile_kind_name | Kinds with a low half of 0xb and above clear the word 0x2070dc31 and return without a texture name; at 418 those from 0xc up took name 0, and 0xb its own | Rolling Hills texturing |
| code | `0x206ec310` | `0x206fc2e0` | op_st_facet | Without a texture it still calls 0x206f6cab, then draws through 0x206f6ee8 | gouraud textured polygons without a texture |
| code | `0x206ec959` | `0x206fc930` | st_fast_triangle | With GLOBAL +0x12a4 bit 3 set it takes the general path | none |
| code | `0x206ecf0d` | `0x206fcefa` | st_fast_quad | With GLOBAL +0x12a4 bit 3 set it takes the general path | none |
| code | `0x206efff0` | `0x206ffff0` | init_textures | Adds a second CHAIN callback, 0x20700324, on list 5 | mesh performance (inferred) |
| code | `0x206f00fc` | `0x20700125` | deinit_textures | Removes the CHAIN callback 0x20700324 from list 5 | mesh performance (inferred) |
| code | `0x206f01dc` | `0x2070022e` | age_textures | Lost its ageing part, which is now the function 0x20700324. The rest still runs on lists 1 and 9: it loads, clears 0x206f91a0 and takes GLOBAL +0xcb8. 0x206ff8ac is no longer read | mesh performance (inferred) |
| code | `0x206f0502` | `0x20700578` | texture_slot | Releases the old handle through HG2D +0xb0 and nulls it, instead of reloading | G3D GPF or mesh performance (inferred) |
| code | `0x206f05cb` | `0x2070066f` | texture_reload | A global became a register | none |
| code | `0x206f0d6e` | `0x20700e0e` | fast_triangle | With GLOBAL +0x12a4 bit 3 set it takes the general path | none |
| code | `0x206f1277` | `0x2070132d` | fast_quad | With GLOBAL +0x12a4 bit 3 set it takes the general path | none |
| added | - | `0x206f6ee8` | shaded facet without texture | Called by op_st_facet when there is no texture, where 418 went on through its ordinary path: gives the facet's vertex records, 6 bytes each, to 0x206f6f2c and 0x206f6f8e, then ends the polygon, in software through 0x206fc104 or on the device (GLOBAL +0xdca), with GLOBAL +0x3c0 = 0x6800, through 0x206f1fd0 | gouraud textured polygons without a texture |
| added | - | `0x206f6f2c` | shaded facet, first vertex | Takes the position of the indexed vertex, keeps it as the start and the current point, takes its shade from 0x206f6fd8 and starts the polygon in software (0x206fba2e) or on the device (0x206f1a1f) | gouraud textured polygons without a texture |
| added | - | `0x206f6f8e` | shaded facet, next vertex | Takes the position of the indexed vertex and its shade from 0x206f6fd8 and adds it to the polygon in software (0x206fbb65) or on the device (0x206f1b30) | gouraud textured polygons without a texture |
| added | - | `0x206f6fd8` | shaded facet, shade | Shade of a vertex: twice its word +0xe as a fraction of the way from word 0x2070d8eb to 0x2070d8ed; when the high byte equals the start's, it becomes the next one and the low byte 0, as at 418. Result in 0x207090f0 | gouraud textured polygons without a texture |
| added | - | `0x20700324` | texture ageing, list 5 | New CHAIN callback, once per change of the frame number GLOBAL +0x2ac, kept in 0x2070f8b0 (texture_reload's old temporary): ages every used slot by 200, clears its load-failed flag while 0x206f91a0 is set, and at the overflow unloads it, without 418's test of 0x206ff8ac | mesh performance (inferred) |
| data | `0x206fd81f` | `0x2070d81f` | scenery buffer size (0x206fd81d) (0x1 bytes) | 0x40000 becomes 0x80000 | scenery buffer 256K to 512K |
| data | `0x206fe316` | `0x2070e316` | built-in tile program 1, length word (0x1 bytes) | 0x54 becomes 0x5a | Rolling Hills texturing (inferred) |
| data | `0x206fe33e` | `0x2070e33e` | built-in tile programs 1 to 4 (0x206fe316, 36a, 3be, 412) (0x133 bytes) | Each grows by 6 bytes at +0x28: opcode 0x89 with a pointer to 0x2070dc29 | Rolling Hills texturing (inferred) |
| data | `0x206fe472` | `0x2070e48a` | data after the built-in tile programs | Follows 24 inserted bytes (by +0x18 against the base) | none |
| data | `0x206fea5a` | `0x2070ea72` | relative jump in a built-in program (0x1 bytes) | 0x4b becomes 0x63: its target moved by the 0x18 bytes above | none |
| data | `0x206ff7d0` | `0x2070f7e0` | uninitialised data after the shorter gap | Only its place changed (by +0x10 against the base) | none |
| data | - | `0x2070e472` | end of built-in tile program 4 (0x17 bytes) | The bytes the four insertions pushed past the old end | Rolling Hills texturing (inferred) |

Only in `tools/delta_446.tsv`: 1 rows of the export and import tables, 12 artefacts of the matching tools.
<!-- delta-446 end -->

### Ground grids and the drawing of ground tiles (Story 1.9g2r1)

Opcode `0x15` and the tile drawing pass typed values instead of register-model
globals. `op_grid` keeps only the program counter in `esi`.

| CD | Ours | Form |
| --- | --- | --- |
| `206e8d73` | `grid_cells` | `void grid_cells(uint32_t routine_at)` |
| `206e9706`, `206e9796` | `grid_facing`, `grid_triangle` | the three corners' addresses |
| `206e960a`, `206e9508` | `grid_cell_eye`, `grid_cell` | `void grid_cell(uint16_t col, uint16_t row)` |
| `206e9e2f` | `tile_cell` | `void tile_cell(uint16_t col, uint16_t row)` |
| `206ea4fd` | `tile_corner_height` | returns the height |
| `206e99e2`, `ea3aa`/`ea456`, `ea4d3`, `ea1b4`.. | `tile_grid`, `tile_vertex`, `tile_triangle_close`, `tile_triangle` | locals |
| `206ea5a6`, `ea7a1`, `ea6cb` | `tile_texture_grid`, `tile_whole`, `tile_flat` | locals |
| `206e8af7`, `206e1a02` | `surface_colour`, `polygon_restart` | typed |

The walk calls `grid_cell` and `tile_cell` directly for `206e9508` and
`206e9e2f`. For every other address (the scatter cell `206eb17d`) the one
adapter, `cell_callback`, puts the column in BX and the row in CX and calls
`routine()`. The five helpers that lost their last caller (`table_first`,
`table_next`, `point_from_words`, `div32`, `idiv16`) are gone.

Kept on purpose: G3D-25, G3D-26 and G3D-27.

### The ground tile opcode, its modes and names (Story 1.9g2r2)

`op_tile` and its modes pass typed values. `esi` is only the program
counter the interpreter hands the opcode.

| CD | Ours | Form |
| --- | --- | --- |
| `206ea8b2` | `op_tile` | locals |
| `206ead2e` | `tile_mode_22` | `void tile_mode_22(uint16_t step)` |
| `206eaac3`, `eab2b`, `eab8d` | `tile_mode_11`, `_33`, `_44` | locals |
| `206eae34` | `tile_out` | returns the corner's address, 0 when the tile is out |
| `206eae9a`, `eaeea`, `eaf09` | `tile_texture`, `hex_byte`, `tile_kind_name` | typed |
| `206eae82` | `tile_after` | `void tile_after(uint8_t kind)` |

The modes hand `tile_out`'s address to their program as EDI (mode `0x22`
hands GLOBAL), as the CD does. A native callback in a mode's program also
sees registers the CD's routines left there, which are published by name:
`publish_outcode_registers` (EBX, ECX, EDX, EBP after `206eae34`),
`publish_tile_index_ebx` (modes `0x33`, `0x44`) and
`publish_tile_22_registers` (mode `0x22`). The register-model code had
left other values in ECX, EDX and EBP there (and in EBX at mode `0x11`'s).
No callback was found that reads them. `tile_program_at` is gone
(`run_nested`).
