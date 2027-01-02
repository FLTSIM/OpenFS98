# HG2D.DLL — module id 13

All forty Linkage services and all eighteen GPU dispatch cells have native
implementations. Software rendering includes all 24 ordinary projective
targets, polygon plane spans, triangle fans, affine/perspective textures,
Gouraud shading, primitives, text, blits and discs. Device creation, palettes,
texture conversion, surfaces, mip upload, policy, batch submission, drawing,
selection and scene lifecycle have standalone differential suites.
HG2D uses snake_case and `<stdint.h>`; there is no `types.h` dependency.
The standalone Win32 implementation is complete; verification results and
remaining integration limits are recorded below.

**HG2D is in `MODULES`**, the last of the 27 runtime modules to join, and boots
and flies in private copies of the game, on the software renderer and on Direct3D:
see [In the game](#in-the-game). It has not been flown by hand, and non-x86 floating
precision/status verification remains separate.

The shared build builds the game's `bin/HG2D.DLL` at retail's base. The
differential harness has its own targets (`tools/ofs hg2d`, from the old `tools/hg2d.mk`); build and verify it from the
repository root with:

```sh
tools/ofs hg2ddiff-run N=20000              # all suites
tools/ofs hg2ddiff-run N=20000 SUITE=device_palettes
tools/ofs hg2ddiff-run N=20000 SUITE=device_pixels
tools/ofs hg2ddiff-run N=20000 SUITE=device_states
tools/ofs hg2ddiff-run N=20000 SUITE=device_shutdown
tools/ofs hg2ddiff-run N=20000 SUITE=device_config
tools/ofs hg2ddiff-run N=20000 SUITE=device_formats
tools/ofs hg2ddiff-run N=20000 SUITE=device_select_format
tools/ofs hg2ddiff-run N=20000 SUITE=device_flush
tools/ofs hg2ddiff-run N=20000 SUITE=device_colour
tools/ofs hg2ddiff-run N=20000 SUITE=device_texture
tools/ofs hg2ddiff-run N=20000 SUITE=device_commit
tools/ofs hg2ddiff-run N=20000 SUITE=device_scene
tools/ofs hg2ddiff-run N=20000 SUITE=device_selection
tools/ofs hg2ddiff-run N=20000 SUITE=device_disc
tools/ofs hg2ddiff-run N=20000 SUITE=device_text
tools/ofs hg2ddiff-run N=20000 SUITE=device_projected
tools/ofs hg2ddiff-run N=20000 SUITE=device_vertices
tools/ofs hg2ddiff-run N=20000 SUITE=device_lines
tools/ofs hg2ddiff-run N=20000 SUITE=device_points
tools/ofs hg2ddiff-run N=20000 SUITE=device_batch
tools/ofs hg2ddiff-run N=20000 SUITE=device_prepare
tools/ofs hg2ddiff-run N=20000 SUITE=device_upload
tools/ofs hg2ddiff-run N=20000 SUITE=device_reduce
tools/ofs hg2ddiff-run N=20000 SUITE=device_surfaces
tools/ofs hg2ddiff-run N=20000 SUITE=device_create
tools/ofs hg2ddiff-run N=20000 SUITE=palette
tools/ofs hg2ddiff-run N=20000 SUITE=textures
tools/ofs hg2ddiff-run SUITE=colours       # finite sweeps
tools/ofs hg2ddiff-run N=20000 SUITE=drawing
tools/ofs hg2ddiff-run N=20000 SUITE=polygons
tools/ofs hg2ddiff-run N=20000 SUITE=fills
tools/ofs hg2ddiff-run N=20000 SUITE=matrix_vertices
tools/ofs hg2ddiff-run N=20000 SUITE=matrix_fills
tools/ofs hg2ddiff-run N=20000 SUITE=projective
tools/ofs hg2ddiff-run N=20000 SUITE=projective_keyed
tools/ofs hg2ddiff-run N=20000 SUITE=projective_fog
tools/ofs hg2ddiff-run N=20000 SUITE=projective_key_fog
tools/ofs hg2ddiff-run N=20000 SUITE=projective_dither
tools/ofs hg2ddiff-run N=20000 SUITE=projective_dither_fog
tools/ofs hg2ddiff-run N=20000 SUITE=projective_dither_key
tools/ofs hg2ddiff-run N=20000 SUITE=projective_dither_key_fog
tools/ofs hg2ddiff-run N=20000 SUITE=projective_plane
tools/ofs hg2ddiff-run N=20000 SUITE=projective_mip
tools/ofs hg2ddiff-run N=20000 SUITE=projective_mip_fog
tools/ofs hg2ddiff-run N=20000 SUITE=projective_mip_dither
tools/ofs hg2ddiff-run N=20000 SUITE=projective_mip_dither_fog
tools/ofs hg2ddiff-run N=20000 SUITE=projective_mip_build
tools/ofs hg2ddiff-run N=20000 SUITE=resources
tools/ofs hg2ddiff-run N=20000 SUITE=initialization
tools/ofs hg2ddiff-run N=20000 SUITE=fans
tools/ofs hg2ddiff-run N=20000 SUITE=textured
tools/ofs hg2ddiff-run N=20000 SUITE=affine
tools/ofs hg2ddiff-run N=20000 SUITE=optimized
tools/ofs hg2ddiff-run N=20000 SUITE=gouraud
tools/ofs hg2ddiff-run N=20000 SUITE=blits
tools/ofs hg2ddiff-run N=20000 SUITE=perspective
tools/ofs hg2ddiff-run N=20000 SUITE=perspective_fill
tools/ofs hg2ddiff-run N=20000 SUITE=discs
python3 tools/hg2d_breaks.py
```

The standalone makefile builds into `bin/hg2d-diff/`. `HG2D_DIR` selects an
isolated output directory, and `HG2D_TIMEOUT` sets the run timeout in seconds
(default 7200 for the expanded combined suite). The replacement is based
at `0x30000000` for testing beside retail; this is a test build, not the final
replacement DLL. The mutation runner uses its own `bin/hg2d-breaks/` directory
and leaves both the source and the baseline DLL alone. Nothing is installed
or committed by either command.

## Binary and table boundaries

Retail image base `0x20730000`, `.text` at `0x20731000`, 0x5f266 bytes.
`.data` at `0x20792000`: 0x28cd0 mapped bytes, 0x6000 initialized.
ImportTable is at data +0, with host (1), GLOBAL (2), CHAIN (4), FE (18),
UTIL (20), G3D (14), then the zero terminator. Linkage is at data +0x38,
0xc0 bytes, ending with device-format selection at +0xbc (`0x2078b760`). It has forty
function entries and four data pointers:

| Linkage | retail address | data |
| --- | --- | --- |
| +0x8c | `0x207950a0` | 256 RGB palette triplets |
| +0x90 | `0x2079294e` | colour remap and inverse remap |
| +0x94 | `0x207954c0` | colour words; texture remapping uses their low bytes |
| +0x98 | `0x20795cc2` | realized palette triplets |

`dumplinkage.py` currently walks past the Linkage's trailing zero padding to
+0x84c and reports 532 entries. That is not the service-table boundary.
This slice checks the last service explicitly instead of trusting that extent.
The shared mapper has not been changed during concurrent MAIN work.

The complete data image is committed as typed values (`src/hg2d/hg2d_image.inc`, once written by a generator from
retail) and its 55 relocated pointers as `src/hg2d/hg2d_pointers.inc`; `tools/check_data_image.py` (row HG2D,
`--mixed`) proves both against retail. Linkage code pointers become zero; the loader installs
all forty native service addresses. Other retail code addresses remain numeric
identifiers for the translated dispatch/state comparisons. No executable code
is copied.

The slice sections are a chronological work log. Counts and deferred paths
under older slices describe that slice at the time; the current completion
status and limits are in slices 49–55 and the completion section.

## Slice 1: textures

| Linkage | retail `.text` offset | behavior |
| --- | --- | --- |
| +0x6c | +0x5ebf0 | remap 65,536 pixels in place through the palette words |
| +0xa8 | +0x5ecb0 | allocate a texture, load through FE +0x1c, remap, set flags |
| +0xac | +0x5ec50 | create from a descriptor or allocate pixels |
| +0xb0 | +0x5ed60 | free texture pixels and release hardware texture |
| +0xb4 | +0x5edc0 | mark accessed and return pixel storage |
| +0xb8 | +0x5edf0 | clear accessed, optionally remap, set update flags |

The pool is 200 records, 0x34 bytes apiece, at `0x20797f60..0x2079a800`.
The first dword alone marks a slot occupied. Allocation reuses the first free
slot without resetting its other fields. `+0xac` accepts only descriptor
kind 1, width 0x100, flags zero; descriptor +0x18 supplies pixels, otherwise
host +0x20c allocates 0x10000 bytes. The allocator's return is ignored: the
stored pointer determines success.

`+0xa8(name, selector, flags)` calls FE +0x1c with `(pixels, name, selector,
0)`. A zero FE result frees storage and returns zero. Success remaps pixels,
sets or clears record flag 0x100000 according to the first four name bytes
(`"side"`), and writes the second byte of its flags to 0xff or zero according
to the third argument. Other bits survive.

Retail details preserved:

- The handle tests check the range, not record alignment. An in-range
  unaligned handle accesses the words at that address.
- Free clears only the first four dwords. Hardware release additionally
  clears record +0x1c, zeroes eight scratch dwords at `0x2079a820`, decrements
  the count indexed by record +0x1c at `0x2079a800`, and subtracts
  `1 << (((8 - index) * 2) & 31)` from `0x207ba9ec`. The COM Release result
  is discarded. A host free, if performed, supplies the eventual return.
- For an invalid handle, retail destroy echoes incoming eax. PANELS passes
  the handle in eax at `1000adc4`, `1000cd42` and `1000d294` and discards
  the result. G3D at `206f083f` passes the loaded Linkage address (`L`) in
  eax and forwards the result. Every destroy site also passes the handle on
  the stack. MAIN passes `L` in eax to update, which keeps it for an invalid
  handle. Since Story 1.9j5b1 both entries give back the caller's eax there,
  as retail does (before, they answered with our Linkage address).
- Update first clears flag 0x10000. For an in-range handle it replaces only
  al with the flags' low byte; flag bit 1 then replaces eax with the pixels
  pointer while remapping. Either low flag bit sets 0x20000 and clears
  0x40000. The upper three bytes are the caller's eax when no remap occurs
  (repaired by Story 1.9j5b1; ours took them from our Linkage address).
- Since Story 1.9j5b1 `+0x18`, `+0xb0`, `+0xb4` and `+0xb8` enter through
  `include/fs98/left.h` and leave retail's eax, ecx and edx. The dirty path
  of `+0x18` leaves `+0x5c`'s ecx and edx, which are Story 1.9j5c's
  (`tools/regs_values.txt`). The harness sends every Linkage call through
  `tools/difftest/regslots.h`.
- Pixel access sets 0x10000 even for an empty record, then returns zero.

## Slice 2: software palettes and colour conversion

`src/hg2d/hg2d_palette.inc` adds six services and the internal palette-layout
routine, `0x20731c42`. The layout routine is exported to the harness as
`hg2d_palette_layout`. It returns the first palette word in AX. The EXE
passes its init pointer in eax and default palette loading overwrites the result.

| Linkage | retail `.text` offset | behavior |
| --- | --- | --- |
| +0x5c | +0x947 | pack and realize the software palettes through host +0x290 |
| +0x60 | +0xfd3 | refresh brightness, ramps, colour remaps and shade tables |
| +0x64 | +0x161f | force refresh, marking the palette dirty even on a cache hit |
| +0x70 | +0x1320 | convert an encoded colour and pair to two palette words |
| +0x7c | +0x156d | select a colour table and return the shade-map pointer |
| +0x88 | +0x163b | remap only the high byte of a colour word |

Refresh takes its inputs from GLOBAL: brightness in the high byte of +0xcba,
mode and night overrides at +0xc46, +0x374, +0x280 and +0xb6a, view/count
selection at +0x390 and +0xcbc, and the red adjustment at +0x12a0. A cached
brightness can return early. `+0x60`, `+0x64` and `+0x7c` return that cache's
changed bit in carry through the retail ABI adapters. Native slots call the
C bodies directly. Their eax returns
are compared independently, including the upper bits on an early return.

The palette's duplicate-colour layout uses signed 16-bit comparisons and
wrapping word arithmetic. Realization packs adjacent colours by averaging
with the addition's carry preserved, constructs a grey ramp, and preserves
the output bytes it does not write. If GLOBAL +0xcbe is 2 it first restores
colours from `192 + GLOBAL[+0xcbc]` through 255. That count must be at most
64: retail's loop stops on equality and runs beyond the palette otherwise.
After packing the current and full palettes, host +0x290 receives pointers
to both. A zero device pointer at `0x207ba940` ends realization with eax zero.
The nonzero-device branch is deliberately unfinished and traps in this build.

Retail details preserved:

- Colour modes 0x69 and 0xe0 take their low byte directly; 0x67 selects the
  alternate 16-colour bank; other modes use the default bank. The no-op
  `cmp`/`test`/zero-distance branch in the default path is omitted.
- Mode 0xf0 selects a three-byte gradient record. If its third byte is zero
  and the pair is at most 0x1800, record zero replaces it. Subtraction wraps
  at a byte, multiplication uses the pair's high byte, and the low-byte
  doubling adds just its carry to the high byte. It is not a full doubling
  of the product. Conversion updates the current colour at `0x2079290c`.
- `+0x70` writes two words, in order, after completing all palette reads.
  `+0x88` writes one word and returns it with the upper half of Linkage,
  which MAIN and G3D pass in eax. Retail keeps the caller's upper half; with
  another caller ours differs (Story 1.9j5c, `tools/regs_values.txt`).
- A normal remap writes only the forward table. Brightness mode also writes
  the inverse table, indexed by the full palette word. Colours 0x74..0x7f
  retain their own mapping. Changing ramp mode sends CHAIN list 0x14 message
  0x70 with argument zero, after publishing the new mode.
- Shade rebuilding uses a divisor of 16 instead of 14 and toggles the
  generation byte at `0x20796034` with 0xa5. The inverse shade table likewise
  uses full-word indexing. The sky ramp's final byte wraps then becomes 255.
- Refresh's saved EBX includes bits left by the remap loop: `0x200` in
  brightness mode. Replacing that saved word with only the mode byte loses
  observable state.

The palette suite uses host/CHAIN logging stubs and retail UTIL's stateless
integer square root, without changing the PANELS model or harness. It
compares GLOBAL, the complete HG2D image except Linkage, modified output
words and guards, eax, carry for the three refresh entries, and call digests.
Scenarios cover all safe packing layouts 0..41, brightnesses 0, 1, 127, 128,
254 and 255, repeated and forced refreshes, night overrides, changed and
unchanged selectors, palette counts on both sides of 64, restoration counts
0..64, saturation, arbitrary colour words, and full-word inverse indexing.

The finite sweeps check every 16-bit input of both colour APIs, every gradient
at every interpolation fraction, both third-byte states at 0x17ff, 0x1800 and
0x1801, and all 65,536 signed/wrapping layout inputs. These are 263,680
operations, plus seven independently checked conversion and aliasing fixtures.
Realization is tested only on the safe packing layouts, not on the layout
values that fault or run out of bounds. The real host and DirectDraw device
path are outside this slice.

## Slice 3: drawing primitives and text

`src/hg2d/hg2d_draw.inc` adds all ten entries from +0x18 through +0x3c.

| Linkage | retail `.text` offset | behavior |
| --- | --- | --- |
| +0x18 | +0x57 | realize a dirty palette, or return zero when clean (MAIN discards the clean result) |
| +0x1c | +0xde | integer point, no clipping |
| +0x20 | +0x3a9 | retail no-op, three arguments |
| +0x24 | +0x3c3 | depth-shaded point, with optional right/upper neighbours |
| +0x28 | +0x480 | packed bitmap text, optional centering |
| +0x2c | +0x10d | horizontal inclusive span, or pixel remapping |
| +0x30 | +0x240 | vertical inclusive span |
| +0x34 | +0x28b | integer line, excludes the final endpoint |
| +0x38 | +0x1f28 | 16.16 line, distance shading and fractional stepping |
| +0x3c | +0x6e | rectangular frame as four inclusive edges |

The host-owned surface is a 32-bit record: width at +4, height at +8,
signed pitch at +0xc, and a pointer to row pointers at +0x10. A primitive
looks up its initial row; vertical and general lines then advance by pitch,
not by looking up each subsequent row. The harness tests negative pitch and
nonlinear row tables to make that distinction observable. Points do not
check surface bounds; a vertical span orders its y endpoints and includes
both. A zero frame dimension skips drawing and colour selection entirely.

Horizontal spans reject y with an unsigned comparison against height. They
clamp negative **low words** of x to zero; only that clamping path can swap
the low words. There is no right-edge clipping. Reversed nonnegative x
endpoints can produce a zero or wrapped count; the short loops execute once
before decrementing it, so these inputs write past the row. Guarded canvas
fixtures compare the resulting bytes and the access violation at the guard.
These are retail behaviors, not bounds checks added by the port.

Integer lines reorder by x, select the major axis and use the original
half-length error accumulator. Nondegenerate lines omit the final endpoint;
a coincident pair draws one point. The 16.16 entry instead draws nothing for
an exactly coincident pair, but a nonzero subpixel length draws once. Its
loop decrements a signed **word** count. Negative slopes divide the bitwise
complement of their numerator before restoring the sign, not its absolute
value. The y-major path advances its initial x by the complement of the
starting y fraction. Directed fixtures land on the one-bit differences in
both computations.

Depth and distance shading use the 16-by-256 byte table at `0x20792d70`.
Depth comparisons and rescaling tests are signed words; distance rescaling
uses zero-extended words. Dithering examines only the low byte of GLOBAL
+0x127e, then conditionally writes the right pixel and the pixel above it.
The host's `0x4119a0` repairs unsigned division faults with an all-ones
quotient and remainder. The implementation gets that saturation from
`include/fs98/divide.h`, as every HG2D divide that can fault does (Story 1.10c1),
without trapping, and the harness repairs the four retail division sites before
resuming them. Zero thresholds, overflowing word quotients, negative scales,
and the distance cutoff 0x7d00 are checked through the resulting pixels.

Text uses an 11-byte glyph record: a width/flags byte and ten bitmap rows.
Header bit 7 shifts the bitmap down two rows; bits are drawn high bit first.
Centering measures the original byte codes and subtracts half the total
advance and six rows. Rendering then substitutes 0xe1 with 0xa6 and 0xfd with
0xbd, so the measured widths can differ from the widths actually advanced.
Codes below 0x20 wrap the glyph index as a byte, reaching beyond the usual
font records. Glyphs draw only if x and y are nonnegative, x+8 is strictly
less than width, and y+12 is strictly less than height. The depth argument
is saved but not applied to bitmap pixels. Glyph metadata and the advancing
text pointer are compared along with the pixels.

When GLOBAL +0x1298 is nonzero, a horizontal span remaps existing pixels
through the pointer at `0x20793d88`. Retail's helper at `0x207311b9` replaces
EBP with its count and leaves it zero. After a positive span completes, the
outer routine's `leave` faults reading address zero. This is verified against
retail, including an aliased map and destination: the eight-pixel path reads
both words before writing the mapped bytes. The replacement deliberately
raises the same read fault after remapping. Fault-time register contexts
are not reproduced; the harness compares fault code, read/write access,
address, modified pixels, and module/GLOBAL state. For zero counts the map
loop reaches the canvas guard before that frame fault.

`tools/difftest/hg2d_draw_suite.inc` adds a drawing suite to the owning harness.
A 64 KB shared canvas has inaccessible pages before and after it. Every
operation compares the complete canvas, including padding outside the logical
surface, plus HG2D's image and GLOBAL. A vectored handler repairs the known
retail divides and returns access faults to an assembly recovery point.
Normal returns compare eax and the callee-preserved registers, including ebp.
The point/span/frame wrappers also match ecx and the low-byte edx change from
colour selection; the two line entries match the preserved ecx/edx pair.
Caller-saved ecx/edx of +0x18, +0x24 and +0x28 are outside the comparison.

Scenarios include point writes outside logical bounds, the no-op entry,
negative word coordinates, span lengths around 4, 8, 16 and 32 at every byte
alignment, reversed vertical endpoints, all line octants and both endpoint
orders, coincident and subpixel lines, zero-sized frames, signed depth and
dither boundaries, saturated divides, all text clipping gates, wrapped glyph
codes, centering and substitutions, dirty/clean palette flushes, aliased
remapping, and both guard faults and the retail null read. Other arbitrary
32-bit coordinate overflows and malformed surface pointers are not a claim
of this suite. DirectDraw paths remain unfinished; polygon support is described below.

## Slice 4: plain polygon vertices

`src/hg2d/hg2d_polygon.inc` implements the plain path of +0x44
(`0x20732aa5`) and its 16-byte edge builder (`0x207329dc`). The four arguments
are a host record, signed x and y, and signed depth. The record's +0x1c points
to four dwords: x scale, x offset, y scale, y offset. Projection shifts each
scale by 16 with dword wrapping, multiplies signed dwords into a signed
64-bit product, divides by signed depth, and adds the shifted offset.
The entry preserves eax, ebx, ecx, edx, esi, edi and ebp.

The host repairs signed division by zero and quotient overflow to positive
or negative `INT32_MAX`, determining the sign from the dividend's high dword
and the divisor. A valid `INT32_MIN` quotient remains valid. The harness
repairs only the known projection IDIV sites and checks their instruction
bytes. The implementation calculates the same results without raising.

GLOBAL +0x2f0 starts at -1: its first increment initializes the first and
previous positions, y bounds and signed depth bounds. Subsequent vertices
increment the count and update depth bounds even when the edge buffer is
full. Retail rejects an edge when its pointer plus **0x60** reaches the limit
at data +0x884, despite a plain edge occupying only 16 bytes. Starting at
+0x104, this allows 114 edges; rejected vertices leave previous coordinates
and y bounds unchanged. The minimum-y comparison is unsigned, maximum-y is
signed, and endpoint ordering is signed.

Edges contain start row, end row, fixed-point x and slope. Equal integer
rows take the flat path, adding 0x8000 to x and retaining the full horizontal
delta. Other edges use the existing signed-complement division, clamp the
integer slope to 0x7fff, and advance x by the complement of the starting y
fraction. The original read/write order of projection scratch is retained,
including when the supplied view aliases that scratch. The dead `lea` of
record +0x80 is omitted; its destination is overwritten before use.

The conjunction of nonzero low words at GLOBAL +0xc90 and +0x2f4 selects the
matrix-derived texture edge builder, now verified in slice 13. Either
flag alone, including nonzero upper words, still selects plain edges. Polygon
close/fill +0x40 and affine textured submission +0x48 are implemented in the
following slices.

The `polygons` suite compares the complete image, GLOBAL, canvas and the seven
registers after every submission. It normalizes the known edge pointer
at GLOBAL +0xc14 in addition to the original data pointer list. The fill
suite also normalizes the dynamic intersection-sort and selected-map pointers. Directed
fixtures independently check first-vertex projection, flat and vertical
edges, valid minimum quotient, scratch aliasing and buffer capacity. Mixed
scripts cover fractional coordinates, negative slopes, wraparound, signed
depths, saturation, steep slopes and both flag widths. Deliberate mutation
checks cover projection, bounds, capacity, edge records and pointer advance.

## Slice 5: untextured polygon close and fill

`src/hg2d/hg2d_fill.inc` adds +0x40 (`0x20732697`), taking one surface
argument and preserving the same seven registers as vertex submission. It
closes the last edge to the first vertex with **unsigned** y ordering, shifts
the y bounds to scanline rows in place, selects the polygon colour from
GLOBAL +0x3c0 using the pair at +0xcc8, and applies distance shading.

There are two rasterizers. A nonzero low word at GLOBAL +0x2f4, or a vertex
count below three (the count is submitted vertices minus one), chooses the
edge-pair walker at `0x20732834`. It searches for edges beginning exactly on
the current row, replaces them at their end rows, and draws flat edges only
when encountered on the final row. Other polygons use the scanner at
`0x20732be8`: it reads count+2 records, including one beyond the closing edge,
compares row endpoints as unsigned words, updates fixed-point x with a
negative-result clamp, and collects intersections as words at data +0x888.
An odd final intersection is ignored. One or two pairs are sorted in
registers; larger sets are sorted as signed words in place. The exact final
scratch contents and the extra record's x advance are compared.

The span selector at data +0x402c retains the retail code address as state;
C dispatches on it. Supported spans are:

- Solid: inclusive horizontal drawing with the primitive's height check.
- Stippled (colour mode 0x68): checkerboard parity comes from x XOR y, without
  a height check. A one-pixel span with the opposite parity still writes the
  right neighbour.
- Shadow (mode 0x68 and a negative word at GLOBAL +0xb34): either the inverse
  remap or a cached shadow map transforms existing pixels. The cached map
  uses the negated word's high byte as a **signed** multiplier and doubles
  the word product before indexing the ramp. Its cache ignores changes to
  the source table when the generation byte is unchanged. The span's tail
  leaves pixels unmapped; an odd-address singleton instead maps the same
  pixel twice. Both behaviours are retained.
- Palette remap: GLOBAL +0x1298 chooses a primary or alternate 256-byte map,
  with signed comparisons and the original fallback bank. This forces the
  polygon colour to 0x6900. The pixel mapper is shared with primitives, but
  polygon callers save and restore EBP, so their remapping completes without
  the primitive entry's null-read fault.

The `fills` suite submits vertices and closes through the public entries,
then compares the full image, GLOBAL, canvas and all seven registers. It
covers both winding orders, triangles, convex and concave shapes, crossings,
six simultaneous intersection pairs, repeated points, flat polygons,
singletons, subpixel projections, negative x and y, height rejection, both
shadow maps, cache hits with changed source bytes, signed factor 0x80, and
remap selectors -1, 1, 15, 16, 17, 19, 20 and 31. A rectangle fixture checks
every canvas byte independently, including untouched padding and rows. Row
tables retain negative pitch and nonlinear addressing from the drawing suite.

The joint nonzero +0xc90/+0x2f4 path now supports matrix edges and far-depth
fills (slice 13) and basic projective spans (slice 14). Other projective spans
and the separate +0xc90-only path were implemented in later slices. The
private shadow mapper's negative-length return was subsequently proved
unreachable from all five public-pipeline call sites (slice 55). Closing an exhausted vertex buffer, arbitrary invalid row
pointers, and polygons that produce unbounded scanline loops are outside
this verification. This slice does not install HG2D in-game.

## Slice 6: affine textured vertex submission

`src/hg2d/hg2d_textured.inc` adds +0x48 (`0x20787a2c`): six arguments,
record, x, y, signed depth and two texture attributes. A zero **low word** at
GLOBAL +0xcb6 delegates to the existing plain +0x44 path and preserves the
incoming registers. Otherwise it projects with the same signed division and
scratch read/write ordering, increments the vertex count, and keeps unsigned
minimum and maximum y bounds. It does not update the depth bounds. The first
vertex stores both first/previous positions and attributes; later vertices
order endpoints with an unsigned y comparison and exchange the attributes
alongside their coordinates. The fifth argument becomes the edge's second
attribute at +0x14; the sixth becomes its first at +0x10.

The edge builder at `0x20785780` appends 32-byte records: integer start/end
rows, fixed x, x slope, two attributes and their slopes. Flat edges retain
the exact x and raw attribute deltas, omitting the plain edge's half-pixel
rounding. Nonflat edges independently divide the three deltas with the same
signed-complement arithmetic and 0x7fff integer clamp, then advance all three
values by the complement of the starting y fraction. No additional clamp is
applied to the attributes. Retail's apparent capacity check branches to the
next instruction; that dead cmp/jb pair is omitted. The textured path keeps
appending after the plain path's reservation threshold.

This entry exposes EAX, ECX and EDX as outputs while preserving EBX, ESI, EDI
and EBP. The entry shim passes incoming volatile registers through local
storage to the C body, then restores the calculated outputs:

| path | EAX | ECX | EDX |
| --- | --- | --- | --- |
| plain fallback | incoming | incoming | incoming |
| first affine vertex | projected y | y offset shifted by 16 | signed y-division remainder |
| flat edge | GLOBAL pointer | low x shifted arithmetically by 16 | low y shifted arithmetically by 16 |
| nonflat edge | GLOBAL pointer | second attribute slope | second attribute's fractional advance |

The shared projection helper now optionally returns the remainder: a valid
signed divide keeps the dividend's remainder sign; the host's overflow/zero
repair sets EDX to 0x7fffffff independently of the saturated quotient's sign.
The harness repairs the two extra retail IDIV sites and checks instruction
bytes. Returns remain literal scalars, including projected coordinates whose
numeric values could fall in a module's address range.

The `textured` suite compares the entire image, GLOBAL, unchanged guarded
canvas, and all seven registers after each public call. Directed fixtures
check fallback word masking, attribute order, exact flat and vertical edge
records, quotient/remainder boundaries, aliased projection scratch and the
unchanged depth bounds. Random scripts mix wrapped coordinates and attributes,
negative depths, signed quotient saturation and steep slopes. One in sixteen
scenarios submits 61 vertices, writing 60 edges up to data +0x884, to prove
the capacity branch has no effect without overwriting the adjacent scratch.
Thirty-five new mutations cover these paths and the returned registers.

Textured close/fill +0x4c is implemented in the next slice. The matrix attribute
builder selected by +0x44 when GLOBAL +0xc90 and +0x2f4 are both nonzero is
implemented in slice 13; +0x48's plain fallback reaches that same builder. Writes beyond the actual
60-edge storage, invalid view pointers and exception register contexts remain
outside this slice. No in-game installation is made.

## Slice 7: affine textured close and spans

`src/hg2d/hg2d_affine.inc` installs +0x4c (`0x20787bbe`). It closes a
32-byte edge with unsigned y ordering, logically shifts the y bounds, and
walks pairs of active edges. Flat edges draw only on the final row, using
synthetic records at data +0x4638/+0x4658. Edges become inactive by replacing
their start row with -1. The texture record comes from GLOBAL +0xc8c.

The software selector combines distance shading, a raw-texel key threshold,
GLOBAL +0xcce dithering, and the quality word at +0xc92. Keyed spans and
low-quality spans sample once per two pixels; other spans sample every pixel.
The key comparison precedes shade mapping. The two coordinates occupy the
high bytes of separate accumulators, and wrapping arithmetic is retained.
Dither phases depend on row parity and alignment. Widths above 1,500 return
without drawing in this backend. Its divide is unusual: CDQ runs **before**
SHL EAX,7, so the original sign remains in the high dividend dword. The
signed quotient is doubled after dividing. Host saturation, partial EAX
writes on skipped keys, batched texture reads, tail counters, and scratch
words +0x4618..+0x4634 are reproduced.

Backend bit 16 at data +0x4678 selects the optimized spans. All sixteen upper
selectors are implemented as C, including both dithered versions. Retail's
setup routines patch texture and shade addresses into instructions; C reads
the same bases directly. Code-pointer selector words retain their retail
numeric values for image comparison. The harness makes retail `.text`
writable for this suite, modeling the initialization step required by its
self-modifying code. The replacement does not copy executable retail code.

The optimized backend divides true signed deltas by inclusive pixel count,
keeps the second coordinate unshifted, and has no software width cap. Plain
spans add packed coordinate fields; keyed spans OR them. Four samples are
read before their four destination bytes are written, including when texture
storage aliases the canvas. The shaded-key path increments the destination
**before** writing and therefore writes one pixel to the right. That bug is
preserved. The original saved-stack value at data +0x5e04 is reproduced from
the entry shim's register storage and the regular/flat call depth; it is not
masked out of comparison. The block-loop residue at +0x5e08 is also compared.

Distance bucket 15 bypasses texturing and fills with data +0x1c7a. Its remap
path uses the shared raw mapper and restores EBP, avoiding the primitive
entry's null read. A zero low word at GLOBAL +0xcb6 delegates to plain fill,
but retail's fallback epilogue rotates the saved registers: EBX gets incoming
ESI, ESI gets incoming EDI, and EDI gets the entry frame pointer. The assembly
shim reproduces that rotation. All seven returned registers are compared.

Story 1.9g2e binds typed ABI-off software and device entries for
`+0x48` and `+0x4c`. The software entries convert the 32-bit record or
surface address and call the existing vertex or close body. The device
dispatcher installs private UV and void commit entries in its lazy table
and copies them into the active table. The public device UV vertex and
cursor-returning commit exports retain their PE32 stdcall cleanup. The
software fallback still reaches plain polygon close when the low texture
word is zero. Its hardware register rotation stays in the retail adapter.

The `affine` suite checks all sixteen software selectors, winding orders,
alignment and width boundaries, triangles, crossings, flat/singleton shapes,
large attributes and repaired divides, distance fallback and its remap path.
`optimized` adds all sixteen upper selectors, random fractional coordinates,
negative deltas, packed-coordinate overlap, destination aliasing, setup-only
returns and the saved-stack state. Both include independently checked constant
texture rectangles over the entire canvas. Edge-stride fixtures deliberately
put plausible records halfway through real records so an incorrect stride
cannot pass merely because it finds no edge.

Story 1.9g2f binds typed ABI-off `fs98_hg2d_shaded_textured_vertex` and
`fs98_hg2d_shaded_textured_close` entries for `+0x50`/`+0x54` in software
and device Linkage. Software reuses the perspective bodies and stores V, U,
then shade in the edge. Both low-word-zero fallbacks still use the plain
renderer, and close writes its surface address before choosing the path.
The device vertex uses mode 7 and a signed `shade >> 23`. Its void close
and the public cursor-returning commit share the same commit body. The
public device intensity and commit exports retain their PE32 cleanup.

The mixed PE32 probe checks active and cached Linkage through
software → device → software, the draw with real G3D scale, and the
standalone fallback's preserved EBP, register rotation and
`+0x4164 = entry ESP - 88`. The affine-to-shaded row-16 witness compares
each retail pair's pixels with its own optimized stack write at `+0x5e04`.
ABI-off samples the retained sentinel and preserves both scratch cells.

Story 1.9g2g binds `+0x40` as `fs98_hg2d_flat_close` with ABI off.
The software entry takes a surface address and calls the same polygon
close used by affine and perspective fallback. Device dispatch binds a
typed entry that shares the public commit body. The retail adapters
retain callee cleanup and their volatile results. The PE32 public commit
export retains its four-byte callee cleanup with ABI off.

The mixed probe checks the saved software table at `+0x28c00`, the
device cache at `+0x28880`, and full-table switching keyed by the
`+0x40` cell. It checks capacity after positive and negative signed
cursor deltas and verifies direct ordinary and flat matrix scratch
against entry ESP minus 64 and 68 bytes respectively. ABI-off retains
the scratch sentinel.

Story 1.9g2h adds no HG2D entries. Its mixed probe separates the `+0x40`
copy gate from the `+0x3c` and `+0x44` cells: reuse changes `+0x3c` or
`+0x44` alone, refresh changes only `+0x40` with an independent table
sentinel, and gates keyed on either wrong cell are caught.

Story 1.9g2i binds ABI-off `+0x38` through `draw_fixed_line_native` and
`device_fixed_line_native`, and `+0x28` through `draw_text_native` and
`device_text_native`. `DllMain` binds the software entries and
`hg2d_device_dispatch` binds the device entries. The `fs98_hg2d_fixed_line`
and `fs98_hg2d_text` types carry explicit renderer arguments, with word-valued
text flags in a full argument slot. The wrappers reuse the renderer bodies
and retain the retail exports and the typed `+0x24` depth-point adapters.

The mixed PE32 probe covers CD, rebuilt retail ABI and relocated ABI-off
across software → device → software. It checks line chains, depth lookup
followed by a clear row bit, value text, renderer effects, stack cleanup
and the lazy Linkage snapshot and cache. All four line and text redirects
fail their named binding checks before invocation. The paired `device_lines`
and `device_text` suites match at N=20000 (`run.jmyO6I` under
`~/openfs98-verify/p19g2i`).

## Slice 8: Gouraud vertices and fill

`src/hg2d/hg2d_gouraud.inc` implements +0x74 (`0x20785375`, five arguments)
and +0x78 (`0x20785472`, one surface argument). Vertex shades use only the low
word, stored at unaligned data words +0x90d/+0x90f. Edges occupy 24 bytes:
row endpoints, x and slope, then shade shifted by eight and its slope. Flat
edges add half a pixel to x. Like textured edges, the apparent capacity
comparison has no effect; bounded fixtures reach the actual end of storage.

The closer walks edge pairs, including synthetic flat endpoints and signed
x ordering on the final row. It exposes the bucket-shaded colour in EAX
without replacing the current-colour byte. Span interpolation subtracts word
shades, shifts the word delta by sixteen, divides signed, then doubles the
quotient. Two row-dependent phases use the original tables at +0x45e4/+0x45f4.
An odd-address prefix uses the second phase; four-pixel blocks store the
sample pairs in their original reversed order. Word-count wrap, divide repair,
partial EAX writes and the final ECX/EDX state are compared.

`gouraud` covers independent edge records, shade-word masking, projection,
capacity, winding and flat shapes, random shade words, stride traps and an
independently checked constant-shade rectangle. It compares all seven
registers, the canvas, GLOBAL and the complete image.

Story 1.9g2d binds separate typed ABI-off Linkage entries at `+0x74` and
`+0x78`. The software entries call the Gouraud vertex and close bodies.
The Direct3D entries call the palette vertex and writer commit bodies.
The lazy snapshot keeps the software entries and the device table binds
the Direct3D entries. Both slots use caller cleanup on ABI-off PE32.
The public palette vertex and commit exports retain their stdcall
`@20` and `@4` symbols, and the shared device close cells `+0x40`,
`+0x4c` and `+0x54` retain their existing binding. The mixed PE32 probe
compares the CD pair with both rebuilt pairs through software, Direct3D
and restored software.

## Slice 9: scanline blits and teardown

`src/hg2d/hg2d_blit.inc` installs +0x80 (`0x2078aff0`), nine arguments:
record, packed row/mode, x endpoints, two starting texture coordinates,
two ending coordinates, and texture pixels. The host record differs from
primitive surfaces: height is at +0x88 and its row table at +0x90. Only the
row/mode low word survives; bits 0..11 select the row and bits 12..15 the mode.
Height rejection uses a signed dword comparison. Coordinates use their low
words; both signed texture steps are calculated before dispatch, including
no-op modes and zero/reversed spans. Zero denominators resume with the host's
signed saturation.

Modes 0, 1, 2, 4 and 8 are implemented: mapped texture, constant fill, two
coordinate-threshold bands, and raw-zero transparency followed by remapping.
Other modes return without drawing after computing the steps. Mode 1 indexes
the byte remap with the **full word** at data +0x34ca. Mode 0 preserves the
four-sample read-before-write ordering. The packed coordinate update uses
addition, retaining carries between its two halves. ECX returns the original
row/mode low word because retail overwrites its saved stack slot. Partial EAX
and mode-specific EDX leftovers are compared on every branch.

The `blits` suite exercises all sixteen modes, four destination alignments,
block/tail widths, row-mask boundaries, signed heights, reversed/zero spans,
negative steps, threshold equality, full-word mapping and canvas/texture
aliasing. A constant-fill fixture independently checks every canvas byte.

Linkage +0x08 (`0x2073104a`) is a register-preserving no-op. Its assembly shim
and lifecycle fixture preserve and compare all seven registers and all state.
The fixture runs before every selected suite, including `SUITE=lifecycle`.

## Slice 10: perspective textured vertices

`src/hg2d/hg2d_perspective.inc` adds +0x50 (`0x20788680`), seven arguments.
Projection, fallback, unsigned bounds/order, and the first two attributes
follow +0x48. The seventh argument supplies a third interpolated attribute,
kept at data +0x934/+0x938 for first/previous vertices. Edges are 40 bytes;
the third base and slope occupy +0x20/+0x24. All four slopes use the same
signed-complement arithmetic and fractional advance. The capacity branch is
again a zero-distance branch and is omitted.

First submission returns the third attribute in ECX and projected y in EAX;
nonflat edges return their third slope in ECX and third fractional advance
in EDX. Flat edges retain the +0x48 register behavior. The `perspective` suite
checks independent records, all attributes, projection/saturation/remainders,
scratch aliasing, signed/unsigned boundaries and 48 edges up to data +0x884.
The corresponding +0x54 closer and the third attribute's shading behavior are
verified in slice 12. The existing perspective entry names were provisional;
this path interpolates UVs affinely and applies the third attribute as shading.

## Slice 11: table-shaped discs

`src/hg2d/hg2d_disc.inc` installs +0x84 (`0x20787ce0`), four arguments:
record, profile selector, center x, center y. Its surface is embedded at
record +0x80 and its view pointer at +0x1c. The 48 profile pointers and profile
bytes are extracted from retail with the existing data generator, not retyped.
Selectors use only the low word. Values at least 48 halve the selector, clamp
it to 47, and double profile widths and rows. The repeated-row pointer steps
retain retail's mixture of word SI and full ESI arithmetic.

Clipping bounds wrap as words. The two vertical bounds are twice offset plus
or minus y scale, so a conventional on-screen interval uses a negative y
scale. Rows are compared signed before the span helper zero-extends and
halves the row word. The forward half adds one to each width; the reverse
half does not. Solid spans check surface height; checkerboard spans do not,
and retain the singleton right-neighbour write. The colour helper converts
mode 0x68 to direct colour plus a separate stipple flag. Pixel remapping saves
and restores the frame pointer and exposes the mapper's EAX/ECX/EDX leftovers.
The shared mapper now optionally records those values while preserving its
original load/store order; primitive callers still reproduce their null read.

`discs` covers all profiles, doubled and clamped selectors, upper argument
words, signed clipping, reversed vertical intervals, zero-width clips,
solid/stipple/gradient colours, height equality and remapping, plus a wide
viewport that distinguishes selectors 46/47 and a fully negative x interval. An independent
profile-zero fixture checks each affected and unaffected canvas byte. Inputs
that allow negative rows through a stippled clip interval can read an invalid
row pointer; those malformed intervals are outside these bounded fixtures.

## Slice 12: three-attribute textured close and fill

`src/hg2d/hg2d_perspective_fill.inc` implements +0x54 (`0x20788851`), one
surface argument. It closes a 40-byte edge through the existing +0x50 edge
builder, exchanges all three attributes on unsigned y reversal, logically
shifts the y bounds, and computes distance shading. Its pair walker and two
edge searches follow `0x20788b5b`/`0x20788c09`/`0x20788c99`. They advance x,
both UVs and the third attribute. Flat edges draw on the final row through
synthetic records at data +0x4d74/+0x4d9c. The span selector at +0x4d70 keeps
its retail numeric address (`0x20788d29`); C calls the implementation directly.

The third attribute is a **shade coordinate**, not a perspective denominator.
UV steps use the software affine path's CDQ-before-SHL signed dividend and
host saturation. The shade step divides a true signed dword delta, doubles
it, then clears its low word. Clearing after division/doubling retains the
original negative rounding behavior. Two shade accumulators subtract
0x06000000 and use the extracted row tables at +0x4de0/+0x4df0. Each phase
advances before its lookup. AL/AH are replaced by the sampled and shaded
bytes inside EAX, preserving the other phase bits exactly.

The raw texel and phase bits select a byte at +0x4e00; the resulting byte
then selects the distance row at +0xd70. Normal initialization builds sixteen
256-byte rows, but the unchecked five-bit phase can address thirty-two rows.
The implementation retains those reads into adjacent module state. Dithering
uses the **low word** of GLOBAL +0xcce, unlike +0x4c's byte selector. Even rows
use UV biases 0x400000/0xc00000 and odd rows 0/0x800000. An odd-address prefix
uses the second shade phase and a single-pixel tail uses the first. Each pair
reads both texels and both shade lookups before writing the two bytes. The
8-pixel blocks retain their pointer update order and signed count residue.
There is no 1,500-pixel width rejection, raw-texel key, low-quality doubling,
or existing-pixel remap in this path.

The closer's zero-low-word +0xcb6 fallback has the same saved-register
rotation as +0x4c. Active returns expose EAX's partial phase/pixel value,
ECX's first UV accumulator and EDX's first UV step; the regular walker then
replaces EAX with the right edge's third slope. If no edge starts on the
chosen row, setup returns the texture pointer in EAX and the edge-buffer end
pointer in ECX. The fixture explicitly marks that latter ECX as a pointer
for module-relative comparison and checks it against GLOBAL +0xc14. Numeric
UV results remain literal scalars.

The `perspective_fill` suite exercises public submission and closing, both
windings, all row phases and destination alignments, widths around block/tail
boundaries, crossings, concave polygons, flat/vertical/single-point shapes,
fractional projection, random wrapped attributes, distance rows including 15,
zero threshold repair, and UV quotient overflow. It includes an independently
checked constant lookup rectangle, 1,501-pixel spans, and texture/canvas aliasing
one pixel apart to expose read-before-write order. A deliberately plausible
half-record catches an incorrect 20-byte edge stride. An independent sweep
over 1,024 scenarios checks every combination of 32 phase rows and 256 texels.

For the wrapped-attribute fixtures the entire 8 KB lookup window is filled
with deterministic bytes. This intentionally replaces two normally relocated
words at +0x5ee0/+0x5ee4. The harness compares those words literally as lookup
bytes during this suite, rather than subtracting a module base from them.
They remain part of the full image comparison. The ordinary pointer
normalization resumes for the other suites. These vectors verify the
unchecked lookup arithmetic without depending on different DLL pointer bytes.
They do not establish behavior for arbitrary invalid surface or view pointers,
negative rows, or unbounded/malformed scanline walks.

## Slice 13: matrix-derived texture edges, setup and far fill

`src/hg2d/hg2d_matrix.inc` implements the alternate +0x44 edge builder at
`0x20733386`, setup at `0x20733130`, and the far-depth +0x40 fill. This adds
branches to the existing services; the Linkage implementation count stays 33.
Both GLOBAL +0xc90 and +0x2f4 must have nonzero low words for matrix edges.
Projection, first-vertex state, depth bounds and the existing 0x60-byte
reservation check remain in the owning +0x44 body. Forty-byte edges allow
46 submissions before that reservation check rejects further edges. Rejected
vertices still update count/depth bounds, as for plain vertices.

Edges contain row endpoints, x and x slope, three matrix attributes, then
three attribute slopes. Both endpoints are normalized from screen coordinates
by subtracting the shifted view offset and dividing by twice the unshifted
view scale, with dword wrapping, signed division repair and a signed-word
clamp. Signed-word x/y and signed-word coefficients at GLOBAL +0xcfa/+0xd00
form three dot products. Their sum wraps to a dword **before** arithmetic
shifting by +0xd42 masked to five bits; dword offsets at +0xd0c are added last.
The low/high normalized positions and high attributes remain in their retail
scratch fields at +0x4168..+0x418c.

Nonflat x slopes keep the existing signed-complement division. Attribute
slopes omit the final sign subtraction after XOR, which changes negative
rounding by one bit. An independent case yields a slope of -1 where adding
that subtraction would produce zero. Fractional advance uses the complement
of the initial y fraction. Flat x omits half-pixel rounding; flat attributes
retain raw deltas. Retail also calculates three clamped slopes for a flat
edge with denominator 1 before overwriting them; those stores and final raw
deltas are reproduced. No observable scratch survives from the overwritten
slope calculations.

Setup computes three fixed-point scale ratios and copies three GLOBAL matrix
rows into data +0x41c8..+0x41ec. Products are reduced by shifting both dividend
and divisor, retaining the original truncation and unsigned divide repair.
Fog scaling uses the absolute signed word at +0x30c and unsigned +0xcd4, with
paired reduction of two 64-bit quantities. The helper at `0x20787fb9` returns
only zero/INT32_MAX or carry plus INT32_MAX on this entry path; its multiply
block has no incoming control-flow path from this call. Consequently the
far shortcut is selected when the signed minimum depth is INT32_MAX and the
normal fog gates admit the depth range. The implementation omits that dead
multiply block and reproduces the actual gates.

The 64 setup indices combine signed mode, matrix-row ordering, fog scaling,
raw-texel keying, hardware eligibility, and word-sized dithering. Their table
at +0x4204 contains 24 distinct span targets. C retains the selected retail
numeric code address at +0x4200. All 64 selections are checked through +0x40
with an empty starting row, so setup returns before invoking the unfinished
span bodies. Hardware eligibility is checked using already-uploaded textures
or the keyed bypass; actual upload/failure fallback remains deferred and
traps explicitly. The normal texture pointer is published at +0x948. The far
shortcut returns earlier, retaining the previous texture/key scratch; its
fixtures supply a null texture handle to verify that it is never dereferenced.

The far target (`0x20784d41`) fills with data +0x1d06. Its walker advances
40-byte edges and all three attributes, using synthetic final-row records at
+0x4304/+0x432c. It sorts fixed x as unsigned, shifts x arithmetically, and
uses the primitive's word clipping and height rejection. Existing-pixel
remapping uses the map selected by +0x40's original preprocessor and restores
the frame pointer. The public +0x44/+0x40 shims still preserve all seven
registers; no new return normalization is required.

`matrix_vertices` checks independent flat records, the negative-slope bit,
wrapping dot-product addition, integer slope saturation, random full-width
projection/transform inputs, shift counts 0/1/13/31/32/33/63/255, normalization
repairs, and capacity/rejected submissions. `matrix_fills` checks all selector
indices, signed/word flag boundaries, zero/overflow divides, the maximum-depth
boundary, retained far scratch, an independent whole-canvas rectangle, both
windings, flat/interior records, remapping, negative-x clipping and height
rejection. A plausible half-record makes an incorrect 20-byte search visible.
A midrange scale exercises reduction with a nonzero quotient; extreme scales
alone hid that mutation by making both calculations round to zero.

The ordinary 24 projective span bodies are **not** implemented in this slice.
They trap if actual drawing reaches them. GLOBAL +0xc90 with a zero +0x2f4
still uses the deferred plane-span path. This slice verifies matrix-edge
production, setup selection and far fill; it does not claim near-texture or
device rendering equivalence. Arbitrary malformed views/surfaces and negative
scanline intervals remain outside these bounded raster fixtures.

## Slice 14: basic software projective spans

`src/hg2d/hg2d_projective.inc` implements targets `0x20733bbb` and
`0x2073751e` through the existing public +0x44/+0x40 matrix path. Selectors
0/3 draw right to left; 1/2 draw left to right. These are raw texture spans
with two destination pixels per texture sample. The service count remains 33.
The remaining 22 ordinary span targets still trap explicitly.

Endpoints clear bit 16 while retaining the fractional x bits, sort as unsigned
fixed-point values, and select attributes according to drawing direction.
Projection divides the signed matrix-row difference by the middle attribute
shifted arithmetically by eight and ORed with one. Signed 64-bit products
produce U/V, then add/subtract the copied matrix bases and clamp with ordered
signed lower/upper comparisons. A reversed pair of bounds therefore retains
retail's lower-bound-first behavior. Valid INT32_MIN quotients and the host's
overflow saturation are distinct cases.

The ratio of the absolute endpoint factors selects 16-sample correction blocks
strictly below 1/16 and 32-sample blocks otherwise. Each full block advances all
three homogeneous attributes, projects again, and uses arithmetic shifts for
its U/V increments. A partial tail instead uses signed division. Integer U/V
bytes advance independently using their fractional carries; they do not carry
between texture-index bytes. Scratch fields, including shifted step words,
block counters, and the last tail jump address, retain their retail values.
The four 32-entry tail tables are extracted from data embedded in retail's
`.text` section; they are committed in `src/hg2d/hg2d_projective_tables.inc`, which lists their retail addresses, and
no executable bytes are copied.

Full blocks align their four-byte stores with a direction-dependent prefix.
Each pair of samples is read before either doubled pixel is stored. Tails
store one doubled sample at a time. This ordering matters when the texture
aliases the canvas. These spans ignore logical surface height and the
existing-pixel remap flag, and may cover one extra pixel at an even right
endpoint. The +0x40 shim captures its entry stack pointer to reproduce the
visible saved ESP at +0x4164, including the extra call frame for flat edges;
the harness compares that value literally and still checks all seven registers.

The `projective` suite exercises all four selectors, both windings, all tail
lengths, both correction sizes and the exact threshold, fractional endpoints,
flat/point/crossing geometry, signed factors, random matrix coefficients,
clamp order, division repairs, aliasing and independent whole-canvas fills.
Fog, raw keying, dithering and hardware rendering remain outside this slice.

## Slice 15: raw keyed projective spans

The same projective implementation now also dispatches `0x2073ae7b` and
`0x2073e1ec`. Selectors 8/11 draw right to left and 9/10 draw left to right;
24..27 select the same software targets even when hardware eligibility is set.
The existing keyed setup bypasses upload, including for a texture without the
hardware-resident flag. Four of the 24 ordinary projective targets are now
implemented. The Linkage service count remains 33.

A raw unsigned texel below BYTE +0x435c leaves both destination pixels alone.
Equality draws. Coordinates and destination position advance for skipped
texels too. Keyed full blocks and tails read one texel, conditionally store its
doubled pair, then read the next texel. They have no alignment prefix or paired
sample prefetch. Canvas/texture aliasing therefore exposes a different order
from the basic full blocks. Both paths retain the same projection, clamp,
16/32-sample correction, saved stack and scratch semantics. Four additional
tail-address tables are extracted from retail data embedded in `.text`.

`projective_keyed` reuses the projection, geometry, signed division, clamp,
threshold and alias fixtures from `projective`, then independently checks
whole-canvas fills for raw texels immediately below, equal to and above keys
1/128/255 and a scenario-dependent key in 1..255. Key 255 also checks wrapped
zero texels. Both directions cover full blocks and every tail length. Seeded
nonzero bytes above the key verify byte-sized reads/stores, and alternate
scenarios exercise the hardware-eligible selector aliases without uploading.
Per-scenario snapshots grow from 256 to 512 operations for the expanded
337-operation script; all image, GLOBAL, canvas and register comparisons remain.
Fog, dithering and actual device rendering are still deferred.

## Slice 16: unkeyed fogged projective spans

Targets `0x207352a4` and `0x20738c03` now render through the existing matrix
+0x44/+0x40 path. Selectors 4/7 draw right to left and 5/6 draw left to right.
Six of the 24 ordinary projective targets are implemented; 18 remain deferred.
The Linkage service count stays 33.

Fog level uses the signed factor's complement magnitude, omitting the +1 of
true absolute value for a negative factor. An unsigned product with +0x41f8
is shifted right 16 and truncated to a dword before clamping to 0xfff. Start,
old-block and final levels remain at +0x41bc/+0x41c0/+0x41c4. Matching endpoint
shade rows shortcut before homogeneous stepping: row zero uses the basic
texture span, retaining the fog endpoint scratch; row 15 uses the existing
solid far fill with original endpoint coverage, surface-height rejection and
optional existing-pixel remapping. The selected numeric fog target stays in
+0x4200. The far shortcut retains the previous saved ESP and UV steps.

Intermediate spans project again per correction block and interpolate shade
alongside U/V. Full blocks use arithmetic shifts, then replace steps -1 and
-2 with zero using an unsigned comparison. Tails use signed division and keep
those small negative steps. Each sample indexes the 16-row map at +0xd70,
advances shade, masks only the upper nibble of its row byte, and stores a
doubled pair before fetching the next sample. This differs from the basic
renderer's pair prefetch and is visible when canvas and texture alias. The
four fog tail-address tables are extracted from retail `.text` data.

The `projective_fog` suite reuses geometry, projection, clipping, signed repair
and alias cases with an identity map, then varies shade maps, fog strengths,
factor signs and middle attributes. Independent whole-canvas checks cover
levels just below/at row 1 and row 15, both factor signs, zero level, clamp,
height rejection and remapping. Two exact gradient cases independently check
the -1/-2 suppression. A destination row aliases the visible shade step at
+0x4358 so pixel stores change subsequent increments and expose the row-byte
mask. Both directions, both correction sizes and all tail residues are
compared, including literal scratch and tail addresses.
Keyed fog, dithering and actual device rendering remain deferred.

## Slice 17: keyed fogged projective spans

Targets `0x2073c402` and `0x2073f771` now render through +0x44/+0x40.
Selectors 12/15 draw right to left and 13/14 draw left to right; 28..31 use
the same keyed software paths while bypassing hardware upload. Eight of the
24 ordinary projective targets are implemented, with 16 deferred. The
Linkage service count remains 33.

The raw unsigned texel is tested against BYTE +0x435c before shade lookup.
Equality draws, including when the mapped result is zero. A rejected raw
texel cannot become opaque because the map would produce a bright value.
U/V, shade and destination position advance even for rejected texels. Accepted
samples store their doubled pair before reading the fractional steps and fog
increment for the next sample. This ordering is visible when a destination
aliases the U step, key or shade increment. The unkeyed fog loop advances
before its store, so the two paths retain distinct order.

The fog projection, levels, correction sizes and -1/-2 block suppression are
shared with the preceding slice. Matching zero shade rows jump into the raw
keyed renderer; matching maximum rows jump into the solid far fill and bypass
the key entirely, retaining ordinary far coverage, height rejection and
existing-pixel remapping. Four additional numeric tail tables are extracted
from data embedded in retail `.text`.

A new alias into the high half of the shifted U step exposed a bug in the
previous raw keyed implementation: its helper advanced before storing. The
raw keyed loop now stores first, matching retail. The old canvas/texture alias
had verified inter-sample fetch/store order but could not expose the timing
of reads from the separate step scratch. This slice adds a directed raw-keyed
regression fixture and a mutation that reverses that corrected order.

`projective_key_fog` compares two phases per scenario within the existing
512-operation snapshot capacity. Phase one reuses the complete 506-operation
fog suite with keying enabled. Phase two independently checks keys 1/128/255
and a scenario-dependent key, values below/equal/above each key, zero/middle/
maximum fog, mapped zero versus bright rejected texels, height/remap behavior,
mixed skipped/accepted gradients, and destination aliases into the U step and
key for both the fogged and zero-row fallback paths. It totals 679 operations
per scenario. The expanded raw `projective_keyed` script now has 340 operations.
Dithering, actual device rendering and the remaining plane/resource/init paths
are still deferred.

## Slice 18: unkeyed dithered projective spans

`src/hg2d/hg2d_dither.inc` implements pixel sampling for `0x20749d95` and
`0x207541ee`, selected through the shared matrix +0x44/+0x40 path. Selectors
32/35 draw right to left and 33/34 draw left to right. Ten of the 24 ordinary
projective targets are implemented; 14 remain deferred. The Linkage service
count stays 33.

Dithered spans retain unmasked fixed-point endpoints and sample once per
pixel. Both U and V receive a fractional bias based on row parity and the
physical destination address: odd rows use 0/0.5 texel at even/odd addresses;
even rows use 0.25/0.75. Each coordinate retains its own wrapped integer byte
and fractional carry. Full blocks align paired stores with a direction-specific
single-pixel prefix, then fetch and advance two samples before storing the
pair. Prefixes, final single pixels and tails store before advancing. These
orders are compared with texture/canvas and destination/step aliases.

The initial endpoint complement magnitudes are exposed at +0x4365/+0x4361.
Unlike the correction ratio's true absolute values, negative factors omit the
final +1. If **both** magnitudes are at least +0x436d, retail enters the old
doubled-pixel span after clearing endpoint bit 16, retaining the already
projected attributes and UVs. It does not sort again after masking. Fractional
endpoints can therefore yield a zero sample count, repaired homogeneous divides
and no drawing. Exact threshold and negative-factor cases check that behavior.

Dither tails expose the starting address parity at +0x45d1, a final-pixel skip
flag at +0x45d5 and the padded jump count at +0x45d9. The jump count can be 32,
so all eight direction/block-size/row tables contain 33 numeric entries,
extracted from retail `.text` data. Tails update +0x4160 even without a full
block. The final skip flag is read after earlier stores; an alias into that
flag makes caching it incorrect. The odd-row parity comparison branches to
the next instruction and has no effect; that dead branch is omitted. Even-row
tails apply their initial quarter bias, preserving the same four phases.

The two-phase `projective_dither` script has 664 operations per scenario. It
reuses the projection/geometry cases, then checks whole canvases independently
for four selectors, both row parities, four alignments and four U/V fractional
positions. Counts cover both correction sizes, full blocks and all tails.
Additional cases check exact fallback bounds, fractional mask reversal,
destination aliases into a fractional step and the live tail flag, and a
canvas texture alias that distinguishes pair prefetch from immediate stores.
Dithered fog/keyed variants, hardware, plane, resource and init paths remain
deferred.

## Slice 19: unkeyed dithered fog spans

Targets `0x2074e49d` and `0x207588f0` now render through +0x44/+0x40.
Selectors 36/39 draw right to left and 37/38 draw left to right. Twelve of the
24 ordinary projective targets are implemented. The Linkage service count
remains 33 of 40, with unfinished branches still listed below.

The new path combines the dither renderer's one-pixel coverage and four U/V
biases with the fog renderer's complement magnitude, 12-bit level, correction
blocks and -1/-2 step suppression. It uses individual byte stores throughout:
each texel is shaded and stored before reading the fractional U/V steps and
fog increment for the next sample. Plain dither instead prefetches paired
samples before its word store. Destination/step and canvas/texture aliases
make that distinction observable. Mapped zero remains opaque.

Shortcut order matters. If both endpoint complement magnitudes meet the
distance threshold, retail first masks the endpoints and enters the existing
doubled-pixel fog path. Otherwise matching zero shade rows use plain dither,
and matching maximum rows use the solid far primitive. Fog level and endpoint
magnitude scratch remain literal across these jumps. The far shortcut keeps
its height rejection, original integer endpoint coverage and optional remap.
It can therefore draw where the masked doubled-pixel count would be zero.

Dither tails retain the padded count, starting parity, live final-skip flag
and saved count from the preceding slice, with an additional signed shade
step. Eight new 33-entry numeric tail tables are extracted from retail `.text`
data. Shade advances and masks its row byte after the store, including when
the destination aliases its increment. There is no separate dither bias on
the shade index: the four phases apply to U/V sampling.

The 761-operation `projective_dither_fog` script has two phases within the
existing 512-operation snapshot capacity. It reuses the fog geometry, repair,
clamp, gradient and alias fixtures, then independently checks shaded whole
canvases for four selectors, both row parities, two physical alignments and
four U/V fractions. Additional cases cover exact signed distance thresholds,
all three shortcuts, fractional endpoint masking, and aliases into the U step,
shade increment, tail flag and canvas texture. Expected coverage distinguishes
single-pixel sampling, doubled fog and solid far fill.
Keyed dither variants, hardware, plane, resource and initialization paths remain
deferred. These service/target counts are not a whole-module completion
percentage, and HG2D remains outside `MODULES`.

## Slice 20: keyed dithered projective spans

Targets `0x2075e63f` and `0x20766058` now render through +0x44/+0x40.
Selectors 40/43 draw right to left and 41/42 draw left to right; 56..59 use
the same keyed software targets even with hardware eligibility. Fixtures clear
the texture's resident flag to check that the keyed upload bypass still holds.
Fourteen of the 24 ordinary projective targets are implemented; the service
count remains 33 of 40. The last software projective pair is keyed dithered fog.

The raw unsigned texel is compared with BYTE +0x435c. Equality draws one byte;
rejected texels retain the destination but still advance U/V and destination
position. Every accepted store precedes the fractional-step reads for the next
sample. There is no pair prefetch or alignment prefix. Tests cover accepted/
rejected mixtures and live key changes caused by destination stores.

Retail's full 16/32-sample blocks use **no dither bias**, for either row parity.
Only the tails apply the usual 0/0.5 and 0.25/0.75 U/V phases. Independent
whole-canvas fixtures distinguish full blocks from their tails and preserve
that discontinuity. The existing complement-magnitude distance gate still
selects the doubled-pixel raw keyed renderer when both endpoints meet the
threshold. Keying remains enabled across that jump; masked fractional endpoints
retain the preceding slice's zero-count behavior.

Tails retain starting parity, padded count and the live final-skip flag, with
eight new 33-entry numeric tables extracted from retail `.text` data. A pixel
store can change the key or final-skip flag before a later sample. Caching
either changes the output. Captured integer U/V step bytes stay separate from
the fractional words that stores may overwrite.

The two-phase `projective_dither_key` script has 830 operations per scenario.
It reuses the raw-keyed geometry and key-boundary cases, then checks four
selectors, both row parities, four alignments, four fractional U/V positions,
full blocks, every tail residue, exact signed distance thresholds and masked
endpoint reversal. Additional mixed-key gradients exercise both correction
sizes. Destination aliases target the U step, tail flag and key byte; an
inverse texture pattern makes stale key reads visible. A canvas texture alias
distinguishes immediate stores from pair prefetch.
Keyed dithered fog, hardware, plane, resource and initialization paths remain
deferred; HG2D is still outside `MODULES`.

## Slice 21: keyed dithered fog

Targets `0x20761af9` / `0x20769510` complete the sixteen software-only
projective targets. Selectors 44/47 reverse and 45/46 forward have the same
60..63 keying aliases that bypass mip creation. Raw key comparison precedes
shade lookup; mapped zero remains opaque. Skipped texels still advance UV and
shade. Full blocks omit the dither bias, while tails use the four phases.
All eight 33-entry tail tables are extracted from retail.

The 64-scenario baseline passes 62,528 operations, zero differences/faults
and 512 repaired divides. All 23 new mutations are caught. All preceding 229
projective mutations were re-executed and caught. The large run passes **20,000 scenarios / 19,540,000 operations**, zero
differences/faults and 160,000 repaired divides. Its combined 2,000-scenario
regression passes all included suites with zero differences.

## Slice 22: ordinary polygon plane spans

GLOBAL +0xc90 with a zero +0x2f4 now uses `0x20784d69`. Ordinary 16-byte
polygon edges produce matrix endpoints per span, using the same coordinate
and transform arithmetic as matrix edges. Three high-word stores retain the
fractional scratch words left by edge construction. Plane spans preserve
retail's saved-stack values for the walker, its flat edges, scanned flat
edges, sorted intersections and the four-intersection register path.

The baseline passes 64 scenarios / 92,928 operations, zero differences and
faults, with 9,216 repaired divides. All 20 new mutations are caught. One
initially survived because the fixtures had two and six intersections but
no four-intersection polygon; the new five-vertex fixture catches it. The expanded sweep passes **20,000 scenarios / 29,040,000 operations**,
zero differences/faults and 2,880,000 repaired divides.

## Slices 23–26: mipmapped projective targets

The other eight projective targets are software mip renderers. A hardware
eligibility bit selects them, but the span loops sample an indexed packed
pyramid directly. They are independent of actual Direct3D draw submission.
All 24 ordinary targets selected through data +0x4200 now have native paths:

| Family | Reverse | Forward | New mutations caught |
| --- | --- | --- | --- |
| Mip | `0x20741559` | `0x2074597a` | 27 |
| Mip fog | `0x207431a7` | `0x207475c4` | 15 |
| Mip dither | `0x2076da6d` | `0x207793d8` | 21 |
| Mip dither fog | `0x20772c04` | `0x2077e569` | 16 |

Distance uses a 64-bit multiply followed by SHRD 21, truncation, a clamp to
127, and the retail level table. Coordinate shifts, signed increments,
packed level offsets and live coordinate masks retain the assembly order.
Near endpoints fall back to the ordinary software kernels; distant dither
spans become doubled mip spans. Fog retains its row-zero and row-fifteen
shortcuts. Tail tables are extracted as data, not copied executable code.

Mip dither masks the biased coordinate register before each fetch, then
removes the bias. A destination aliasing +0x4375 changes that mask during
sampling; the fixture catches discarding this history. Plain full blocks
prefetch pairs, while fog variants store individual pixels. Direct fixtures
cover all nine levels, exact near thresholds, signed coordinates, high product
bits, palette-zero opacity and aliased texture reads.

All four 64-scenario baselines pass with zero differences or faults. The
final directed raw-mip baseline has 29,312 operations; mip fog has 47,808,
mip dither 58,112, and mip dither fog 64,320. Raw mip mutations initially
missed the high-product and V-mask cases; corrected directed fixtures catch
both. An initial complement mutation was equivalent because its overwritten
scratch word was replaced before use; its replacement changes the saved
initial magnitude, and is caught. The raw-mip large run passes **20,000 scenarios / 8,360,000 operations**,
zero differences/faults and 500,000 repaired divides. Its directed fixtures
were strengthened after that run began and pass separately at 64 scenarios.
Mip fog passes **20,000 scenarios / 14,940,000 operations**, zero differences/faults
and 160,000 repaired divides; its all-level fog fixtures were strengthened
after launch and pass separately at 64 scenarios. Mip dither passes
**20,000 scenarios / 18,160,000 operations**, zero differences/faults and
800,000 repaired divides. Mip dither fog passes **20,000 scenarios /
20,100,000 operations**, zero differences/faults and 160,000 repaired divides.
The combined regression through slice 26 passes 2,000 scenarios in every suite.

## Slice 27: palette and haze resources

Linkage +0x58 and +0x68 load the default palette/haze resources and custom
palettes. The FE boundary uses the verified FE loader's actual sizes: 192
bytes for kind 9 and 4 KB for kind 10. The default path ignores file-service
return values, while the custom path exits on the initial FE failure. It
copies through the first period and appends `haz`, then refreshes the palette.

The native haze builder remaps sixteen rows through full palette-word output
indices, copies the eight special fog colours in rows ten through fourteen,
and builds twelve neutral-colour maps. RGB tolerance, darkness and ramp
search equality retain the original signed comparisons and first match.

The resource baseline passes **20,000 scenarios / 340,000 operations**, zero
differences, with full image/GLOBAL comparison and host/FE event digests.
It covers partial reads, FE failures, repeated cache hits, palette words over
255 and independently checked neutral-map boundaries. All **27 mutations**
are caught at 64 scenarios.

## Slice 28: initialization and haze transition

Linkage +0x04 now builds the palette layout, loads defaults, installs edge
pointers, remaps the glyph/shadow/colour tables, registers the CHAIN haze
callback and performs the processor/protection capability probe. The C
renderer has no patched instructions; the probe retains its result and
optimized-selector state. The harness replaces GetSystemInfo and
VirtualProtect for both DLLs, covering architecture/type boundaries,
protection failure and repeated initialization with a cached result.

The haze callback retains its 16-bit target history, fractional movement,
change cap, immediate-update flag and seven breakpoint records, including
the extra record preceding the nominal table. The early return yields the
previous target word. CHAIN reloads eax after the callback, and initialization
discards the result. A differential failure at
current value 0x8000 exposed a signed-overflow error in the breakpoint test:
retail's JLE compares signed operands even when subtraction overflows. The
corrected signed comparison passes the full callback script.

The baseline passes 64 scenarios / 3,008 operations with zero differences.
All **30 mutations** are caught. The large run passes **20,000 scenarios /
940,000 operations**, zero differences.

## Slice 29: software mip creation

The missing preparation path is a host allocation and software filter at
`0x207900e0`, not a device upload. It grows a pooled texture to 96 KB, clears
the new 32 KB, and creates all eight packed levels using fixed 256-byte
row strides. Each 2×2 block averages the realized RGB triplets and selects
the nearest of its four original indices, retaining the earlier candidate
on ties. Resident textures skip growth; failed growth or out-of-pool handles
clear the mip selector bit and use the ordinary renderer.

The new harness compares the entire 96 KB heap after every operation, with
reallocation failures, cached levels, out-of-pool and unaligned handles,
and all fog/dither combinations. The baseline passes 64 scenarios / 10,304
operations, zero differences/faults. All 20 mutations are caught. One cache
mutation initially survived because fixtures omitted the unrelated 0x80000
metadata bit; a new uncached texture with that bit catches it. The final
baseline also explicitly reaches the last pool slot, aligned and unaligned.
The large sweep passes **20,000 scenarios / 3,220,000 operations**, zero
differences/faults. The final directed cache and last-slot fixtures were added
after launch and pass separately at 64 scenarios.

## Slice 30: optional software triangle fans

Linkage +0xa4 is a software fallback gated by kind 6, format 100, a nonzero
GLOBAL +0xcb6 word and a zero +0xca0 word. It sorts each fan triangle by
signed fixed-point Y, walks both halves with the original floating slopes,
and draws inclusive horizontal spans. The initial row comes from the row
table; later rows use the saved pitch. It does not clip to logical width or
height. Signed pixel pointers below 255 mean constant colours; 255 itself
is a texture pointer and faults on the directed null-page fixture.

U/V edge deltas are zero-extended before floating conversion, while X and
horizontal span deltas are signed. The slope conversion retains x87 caller
precision and reproduces __ftol truncation/indefinite results. Two apparently
unused horizontal-gradient calculations are retained because degenerate
triangles set floating exception status. The harness checks all three x87
precision modes and four rounding modes, control words and exception status,
plus the full canvas/image/GLOBAL and callee-saved registers. ECX/EDX are
unspecified caller-saved leftovers for this compiled-C service and are not
compared. Non-x86 floating status/precision still needs native validation.

The baseline passes 64 scenarios / 44,544 operations with zero differences.
There are 256 matching read faults at texture pointer 255. Independent
constant-fill pixels, all vertex permutations, flat/vertical/fractional
triangles, negative coordinates, fans of 3..8 vertices, unsigned UV wraps,
texture/destination aliases and early returns are covered. All 30 mutations
are caught. One Y-sort mutation required all six negative-coordinate vertex
permutations to expose a branch later sorts had hidden. The large run passes
**20,000 scenarios / 13,520,000 operations**, 80,000 matching pointer-255
faults, zero differences. The expanded negative permutations pass separately
in the final 64-scenario baseline.

## Slice 31: bound-device palette realization

Linkage +0x5c now realizes the palette with a bound device. Eight-bit devices
release texture handles and accounting, create a 256-entry palette and replace
the old palette even when creation fails. Other formats mark existing device
textures dirty. The fog colour keeps the signed angle, depth and intensity
boundaries, stores the render-state cache before the COM call, and retains its
HRESULT. Twenty-eight ARGB colour sources at +0x5e10 (read WORD(0x5e10 + index * 4), unpacked as ARGB) scale RGB by brightness while preserving alpha.

The COM fixture records palette bytes, release order, cache values during calls
and render-state arguments, alongside full image/GLOBAL comparisons. The baseline
passes **20,000 scenarios / 1,140,000 operations**, zero differences. All **30
mutations** are caught at 64 scenarios. Fixtures initialize the palette layout,
as normal module initialization does; arbitrary zero-layout internals are outside
this result.

## Slice 32: device pixel formats and conversion

Internal helpers at `0x2078e7d0` and `0x2078e890` recognize indexed 8-bit,
555, 565, 444 and 32-bit formats, and convert indexed texture rows. The indexed
key comparison uses the full unsigned argument; the other alpha paths use its
low byte. Sixteen-bit pitches divide signed values by two toward zero. The
32-bit path writes blue before reading green and red, observable when output
aliases the live palette. Named test exports expose these internal helpers
without installing a device service or copying executable code.

The baseline passes **64 scenarios / 11,840 operations**, zero differences,
with independent packed-colour constants, negative/odd pitches, no-op dimensions,
in-place expansion and palette aliases. All **25 mutations** are caught. The
large sweep passes **20,000 scenarios / 3,700,000 operations**, zero differences.

## Slice 33: device render-state initialization and caches

The device initializer at `0x2078c400` queries states 1 through 63, ignores
query failures, then sets the default states in retail order. Initialization
and drawing setters share the cache but retain separate HRESULT words at
+0x5f20 and +0x5f34. Cache hits leave those words untouched; changes publish
the cached value before invoking COM.

The final baseline passes **64 scenarios / 25,344 operations**, zero
differences, covering successful, partial and failed queries, states already
at defaults, both setters across all 64 cache cells, high-bit values and
repeated writes. All **29 mutations** are caught. An earlier callback asserted
cache equality inside the COM fixture; three mutations then caused fixture
errors. The callback now records the observed cache in the transcript, and
all three produce differential mismatches. The large sweep passes **20,000 scenarios / 7,920,000 operations**, zero differences.

The combined regression through slice 33 passes 64 scenarios in every suite,
including the expanded fan and software mip fixtures. This supplements the
2,000-scenario regression through slice 26; it does not establish device
selection or live rendering equivalence.

## Slice 34: device teardown

The selection teardown helper at `0x2078c370` clears cached textures, releases
each device texture with its accounting, resets the totals, then releases six
device interfaces in order. Each interface field is cleared after its Release
call, including aliased interface pointers. Repeated teardown is inert.

The baseline passes **20,000 scenarios / 640,000 operations**, zero differences.
Callbacks record interface fields and accounting during each release. Dense
and sparse pools, the last texture slot, absent interfaces, aliases and repeated
calls are covered. All **14 mutations** are caught at 64 scenarios.

## Slice 35: device options

Helpers at `0x2078bdf0`..`0x2078c01e` now apply blend capabilities and the
configuration override, mipmap eligibility and texture-size overrides, the
four filter fields, and fog flags plus cached render states. Configuration
failures preserve the initialized default; unknown values retain the derived
option. The fog capability failure path clears eligibility without changing
the cached render states.

The baseline passes **64 scenarios / 16,384 operations**, zero differences.
All **22 mutations** are caught (13 in the initial run, nine after narrowing
an ambiguous mutation anchor). Tests cover all combinations of the four option
flags, capability bits, ignored high bits, eight configuration values and
configuration calls that leave output untouched. The large sweep passes
**20,000 scenarios / 5,120,000 operations**, zero differences.

## Slice 36: texture-format enumeration

The internal `0x2078fb00` helper normalizes legacy format numbers and enumerates
every candidate through the native translation of callback `0x2078f9f0`.
The callback checks indexed/true-colour flags, alpha mask population, signed
RGB-bit comparisons, palette alpha capability and exact indexed depth. It
keeps the smallest acceptable bit depth and retains the first equal candidate.
The enumeration HRESULT is ignored. Failed selection copies eight zero words.

The baseline passes **64 scenarios / 17,472 operations**, zero differences.
Fixtures enumerate forwards/backwards, expose the normalized request and each
intermediate best descriptor, distinguish duplicate candidates with serials,
and check known selections, malformed descriptors and empty enumeration.
All **25 mutations** are caught. The large sweep passes **20,000 scenarios /
5,460,000 operations**, zero differences.

## Slice 37: configured texture-format selection

The chooser at `0x2078bd30` tries the configured format, optional indexed
alpha, 555 alpha, 444 alpha, then opaque 565. Each attempt enumerates afresh.
Failures clear the descriptor before the next attempt. Indexed alpha needs
the capability bit even when explicitly configured.

The baseline passes **20,000 scenarios / 2,560,000 operations**, zero
differences. Fixtures include only one available format, all formats, no
formats and invalid flags, configuration failures and legacy values. All
**11 mutations** are caught at 64 scenarios.

## Slice 38: buffered Direct3D submission

The flush helper at `0x2078c800` now submits the queued transformed vertices,
with cached fog/key states and all nine dispatch modes. It preserves distinct
point, line, flat, textured, alpha and filter state order, including the
point-filter texture flag. The mode is captured before callbacks that can
change scratch state. Primitive HRESULTs are ignored while render-state
HRESULTs update +0x5f34. Successful or unsupported nonempty modes reset the
queue and binding fields. Empty flushes retain them.

Every call selects x87 53-bit precision, even when empty, and leaves it set.
The final baseline passes **64 scenarios / 15,360 operations**, zero differences.
Callbacks compare primitive parameters, vertex bytes, cache state and control
word. Fixtures cover negative counts without dereferencing them in the COM
stand-in, unaligned cursor offsets, cache hits, all precision/rounding modes
and callbacks changing the live mode. All **27 mutations** are caught: the
precision mutation needed the post-call control word added to the transcript
so it reports a differential mismatch instead of a fixture assertion. The
large sweep passes **20,000 scenarios / 4,800,000 operations**, zero
differences. Its final post-call control-word transcript was added after
launch and passes separately at 64 scenarios. This validates submission against COM stand-ins;
live device rendering remains unverified.

## Slice 39: vertex colour and alpha

The device colour helper at `0x2078cd50` retains the original precedence for
special visibility, shadow key, texture metadata, translucent fill, colour
override and water colouring. Word gates remain word gates; overrides use the
full unsigned index and the original fallback entry. Palette reads remain
live, and ordinary RGB leaves alpha zero. The helper updates +0x5f38 without
claiming a scalar return contract.

The baseline passes **64 scenarios / 24,576 operations**, zero differences.
Fixtures cover the early precedence constants, high-byte-only flags, exact
0x8000 boundary, override entries 27/28 and high unsigned indices, both water
branches and independently checked RGB packing. All **21 mutations** are caught (five before narrowing an ambiguous anchor,
sixteen in the resumed run). The large sweep passes **20,000 scenarios /
7,680,000 operations**, zero differences.

## Slice 40: device creation and capability setup

Internal `0x2078c030` now binds the surface, queries DirectDraw/Direct3D,
creates the named device and viewport, selects hardware or software caps,
then composes the verified format, option, render-state and palette helpers.
The same-surface path only clears textures, even for a null surface equal to
the cached null pointer. Unknown device labels retain an existing device;
failed methods run the original teardown. GUIDs are extracted as data by
committed in `src/hg2d/hg2d_device_guids.inc` (from retail's `.rdata`), without copying executable code.

The final baseline passes **20,000 scenarios / 2,900,000 operations**, zero
differences. It covers each failure stage, failed methods publishing objects,
null successful device output, exact/case-mismatched labels, prior devices,
software caps, dense/sparse texture pools and palette creation failures.
All **28 mutations** are caught. A shortened software-capability copy initially
survived because both descriptor tails matched; independently generated
hardware/software descriptors expose it. The strengthened large baseline
passes separately. The harness host table now spans its actual 0x320 bytes;
the new +0x31c stub must not write beyond the former 0x300-byte array.

## Slice 41: texture surfaces, accounting and reuse

`0x2078e550` builds DirectDraw texture surface descriptors with signed dimensions,
masked shifts, memory caps and mip counts. Palette binding uses the descriptor
after the factory returns. `0x2078e640` caches per-level failures, publishes the
surface and level, and retains signed peak accounting. `0x2078e400` transfers
a surface from the most distant eligible texture in three passes, preserving
frame comparisons, first-on-tie priority and self-transfer clearing.

The baseline passes **20,000 scenarios / 6,780,000 operations**, zero differences.
All **29 mutations** are caught. Directed fixtures distinguish age equality,
exact-level priority, ties and a destination that aliases its selected source.
Other cases cover level 31/32 shifts, signed dimensions and overflowed accounting.

## Slice 42: device mip reduction

`0x2078ebd0` implements only indexed-to-16-bit and same-format 16-bit reduction.
Unsupported output formats are no-ops, including 8 and 32 bits. Odd dimensions
still read a padded 2×2 block. Both 16-bit pitches truncate signed halves toward
zero. Indexed alpha uses a two-of-four threshold; packed 555 alpha survives only
four-of-four opaque inputs. Packed 444 averages the alpha nibble.

The baseline passes **20,000 scenarios / 5,520,000 operations**, zero differences.
All **21 mutations** are caught. It covers every format pair, signed/odd pitches,
negative/zero dimensions, odd padded dimensions, source/output and palette aliases,
and independently checked packing plus every 555 alpha input count.

## Slice 43: locked mip-chain upload

`0x2078f460` converts or reduces each level, unlocks it, then follows attached
surfaces. Retail releases an attached surface before traversing it; its lifetime
is held by the chain. Previous-level lock, description, unlock and attachment
HRESULTs are ignored; current-level lock failure stops and stores its HRESULT.
Only the base descriptor selects the format. Existing software mip generation
is used for indexed levels or an initial level beyond one.

The baseline passes **64 scenarios / 1,536 operations**, zero differences.
All **16 mutations** are caught. Four guarded surface buffers are compared exactly
after every operation, alongside the complete image and COM transcript. Fixtures
include all formats, levels 0..3, current-lock failures, failing previous locks
that fill their descriptors, null/self/next attachments and release-before-lock
order. Source textures have resident software mips; uncached generation remains
covered by its separate suite. The large baseline passes **20,000 scenarios /
480,000 operations**, zero differences.

## Slice 44: device texture preparation

`0x2078f600` composes allocation/reuse, loss checks, staging upload, texture
interfaces, colour keys and handle lookup. It preserves partial state: a failed
staging allocation leaks the already queried texture interface; a failed upload
can still proceed to handle lookup. Colour-key zero, 1..25, 152 and full unsigned
values retain their original meanings. The stored HRESULT is the final handle
lookup result, when that path is reached.

The baseline passes **64 scenarios / 1,536 operations**, zero differences. All
**19 mutations** are caught. Its large baseline passes **20,000 scenarios /
480,000 operations**, zero differences. It checks exact pixel buffers plus COM/state order,
existing and replaced surfaces, cached failures, staging failure, lost surfaces,
palette binding and handle failures that still publish output. The fixture seeds
accounting before the failure cache because index-eight accounting overlaps cache
cell zero.

## Slice 45: resolution, pressure and key policy

`0x2078f7d0` now maintains frame demand, pressure expiry, distance history and
resolution choice, normalizes equivalent keys 1..25, refreshes dirty textures,
and returns their device handle. The frame/age comparisons, signed pressure
counter and wrapped three-quarter threshold follow retail, including pressure
clears and resolution retention within the same frame.

The baseline passes **64 scenarios / 1,536 operations**, zero differences. It
composes the real translated preparation/upload helpers with COM stand-ins,
covering distance boundaries, frame wrap, signed peak arithmetic, pressure ages
30/31 and equivalent/zero keys. All **24 mutations** are caught. Its large
sweep passes **20,000 scenarios / 480,000 operations**, zero differences.

## Slice 46: device batch initialization

`0x2078cce0` flushes the previous batch, resets the vertex queue, publishes its
mode/texture, requests the translated device texture handle, and leaves x87
precision at 24 bits. The texture key is a full GLOBAL word. The final baseline
passes **64 scenarios / 1,536 operations**, zero differences. All **nine mutations**
are caught. It covers null and actual textures, nonempty previous batches,
precision/rounding controls and the complete texture preparation/upload chain.
The large baseline passes **20,000 scenarios / 480,000 operations**, zero
differences.

## Slice 47: device ordinary and depth-shaded points

Native entries `0x2078ced0` / `0x2078cf90` now append transformed vertices to
the point batch. They retain capability gates, signed remaining-capacity tests,
integer-to-single conversion under caller rounding, palette colour, constant
Z/RHW/specular, untouched U/V fields and cursor/count updates. Entry shims
reproduce EAX/ECX/EDX results and preserve inactive-path registers.

A retail ABI bug was confirmed at the owner: depth helper `0x207880ac` leaves
its lookup index in EBX, and the compiled device point does not save EBX. The
native depth-point shim reproduces that result only when depth shading takes
the lookup path. The software callers' existing register handling is unchanged.

The baseline passes **64 scenarios / 12,352 operations**, zero differences,
with all seven register results and x87 control/status compared. Integer float
rounding boundaries, negative/extreme positions, batch changes, capacity
boundaries, depth-map edges and disabled paths are covered. All **15 mutations**
are caught. The large baseline passes **20,000 scenarios / 3,860,000 operations**,
zero differences. The entries are independently
exported for tests; no incomplete device table is activated.

## Slice 48: device writer close and no-op

The shared target `0x2078da30` is a writer commit, not a no-op: it publishes
+0x8848 as the batch cursor, computes a signed 32-byte vertex delta, updates
capacity and returns EAX/ECX/EDX. `0x2078d060` is the three-argument no-op and
preserves all seven registers. Both have native entries and ABI checks.

The baseline passes **64 scenarios / 6,144 operations**, zero differences.
All **five mutations** are caught. Cases include unaligned deltas, negative
counts, both 32-bit wrap boundaries and arbitrary remaining capacity. Known
cursor fields are normalized relative to the image even outside its range;
scalar returns elsewhere retain their existing normalization rules. The
large baseline passes **20,000 scenarios / 1,920,000 operations**, zero differences.

## Slice 49: device fixed lines, integer wrappers and frames

Five device cells now have native targets: horizontal +0x2c (`0x2078d070`),
vertical +0x30 (`0x2078d090`), integer line +0x34 (`0x2078d0b0`), fixed line
+0x38 (`0x2078d0e0`) and frame +0x3c (`0x2078d2b0`). The shared fixed-line
kernel builds two 32-byte vertices, preserves unused UV fields, packs palette
RGB and fog alpha, and commits their capacity/cursor changes. Its x87 fixed
conversion follows caller precision and rounding. Integer wrappers publish
register values even when the capability gate fails. Frames submit four
ordered edges with quarter-pixel offsets. The full-window rectangle case
uses the original difference for X and sum for Y.

The GPU fog scale is a signed **DWORD** at GLOBAL +0x30c, unlike the software
depth helper's word. Zero thresholds use the host's signed divide repair;
the fixture models the same repair at the two retail line IDIV instructions.
All seven registers, x87 control/status, full image and GLOBAL are compared.

The baseline passes **64 scenarios / 15,424 operations**, zero differences.
All **34 deliberate mutations** are caught. The large baseline passes
**20,000 scenarios / 4,820,000 operations**, zero differences, including
**189,998** retail divide repairs. These entries remain independently exported
for testing until the complete device dispatch can be activated.

## Slice 50: explicit projected vertex writers

Device +0x48 (`0x2078d7a0`), +0x50 (`0x2078da60`) and +0x74
(`0x2078dcd0`) now implement explicit UV, intensity/UV and palette-colour
vertices. They increment the polygon count, choose a batch on the first vertex,
expand each vertex after the third into a triangle fan, project X/Y/RHW in
retail x87 order, and build colour/fog fields. The G3D +0x44 distance call is
represented by a deterministic logging boundary which supplies distinct
volatile register results. The entry shims reproduce all seven registers;
full state and x87 control/status are compared.

The two native device call sites use `fs98_g3d_scale` from
`include/fs98/g3d.h`. The type is stdcall in a retail build and uses the
platform convention with the ABI off. Both sites take the quotient from
G3D and derive the secondary values locally.

Tests cover signed/wrapped counts, capacity equality at 100, mode and texture
changes, full-word flags, side-texture brightness, negative intensity and the
254/255 special blend. A mutation exposed identical first/previous fixture
vertices; their buffers now have distinct origins and contents. All **59
mutations** are caught. The baseline passes **64 scenarios / 24,640 operations**
and **20,000 scenarios / 7,700,000 operations**, zero differences. The large
run includes **270,835** retail signed-divide repairs.

## Slice 51: ordinary projected device vertices

Device +0x44 (`0x2078d370`) now selects opaque, alpha or textured batches,
projects vertices and expands fans. Its `0x20784fb4` texture-plane helper
reuses the verified matrix attributes and projection operations, preserving
clamps, 24-bit UV masking, scratch words and unsigned distance division.
The far-distance path uses the literal numerator `0x07ffffff`; the near
path calls G3D for distance. Texture vertices fog by the plane helper's
computed distance. All register results and x87 control/status are compared.

Random clamps initially hid two UV-mask mutations. A directed zero-factor
plane now produces U=`0x123456`, V=`0x654321` with 24-bit clip bounds. All
**39 mutations** are caught. The final baseline passes **64 scenarios /
15,424 operations**, and **20,000 scenarios / 4,820,000 operations**, zero
differences, including **1,849,742** retail divide repairs in the large run.

## Slice 52: device text through GDI

Device +0x28 (`0x2078e2e0`) now flushes, ends the scene, obtains the target DC,
optionally centres text, sets COLORREF/transparent background, draws, releases
the DC and resumes the scene. Null/empty text exits and failed GetDC calls
retain retail behaviour. Extent centring preserves signed DWORD wrap and
rounding. The fixture hooks the five imported string/GDI APIs in both DLLs
and uses logged COM objects. It compares EAX, callee-saved registers and
complete state; volatile stack-address leftovers are outside this ABI check.

All **19 mutations** are caught. Baselines pass **64 scenarios / 8,256
operations** and **20,000 scenarios / 2,580,000 operations**, zero differences.
No live window or graphics device is needed by this suite.

## Slice 53: device disc fans

Device +0x84 (`0x2078ded0`) takes `(surface, radius, x, y)`, truncates the three
coordinates to words, rejects circles crossing the viewport, and submits a
26-vertex triangle fan. Three UTIL sincos calls produce a quadrant; eight
octants choose order, swaps and signs. The x87 sequence uses the original
double constants and truncating angle conversion. Retail subtracts **-0.5**
from screen positions, giving **+0.5** pixel placement. Flush and cached
shade/texture/blend state changes precede DrawPrimitive.

The fixture calls real retail UTIL sincos and compares every initialized
vertex field, states, x87 control/status and callee-saved registers. Retail
leaves specular/UV stack bytes uninitialized; their arbitrary bytes are not
compared. All **34 mutations** are caught. Baselines pass **64 scenarios /
10,304 operations** and **20,000 scenarios / 3,220,000 operations**, zero
differences. All **18 device dispatch cells** now have tested native targets.

## Slice 54: public device selection, scene lifecycle and dispatch

Public +0xbc (`0x2078b760`), +0x9c (`0x2078b8c0`) and +0xa0 (`0x2078ba10`)
now compose the verified device helpers. Selection preserves low flag clears,
GetSurfaceDesc handling, indexed fallback, hardware/window flags and change
notifications. BeginScene success selects device drawing and updates signed
viewport halves/window offsets; failure leaves the prior mode. EndScene
flushes and restores software drawing even when the COM call reports failure.
The existing fog-colour helper handles pending begin-scene updates.

`0x2078c6b0` snapshots both 0xc0-byte Linkage caches lazily, replaces precisely
18 GPU cells, and copies a table only when its +0x40 identity differs. Host
memmove calls are logged. Both cached tables and live Linkage are compared
through an explicit software/GPU pointer pairing. A directed cache edit
checks that the copy includes its last shared slot, +0xbc. The dispatcher is
now active through the public entries; all **40 Linkage services** have native
implementations.

The final baselines pass **64 scenarios / 22,016 scene operations** and
**64 scenarios / 9,280 selection operations**, zero differences. All **44
scene mutations** and **17 selection mutations** are caught. A scene mutation
found that two fixture flag bits always agreed; vectors now separate those
bits. Selection's large run passes **20,000 scenarios / 2,900,000 operations**,
zero differences. The corrected-vector scene run passes **20,000 scenarios /
6,880,000 operations**, zero differences.

## Slice 55: shadow-span return reachability

The private shadow mapper at `0x20732e1a` has a negative-CX `ret` which would
pop saved ESI as its return address. It is unreachable through the public
polygon pipeline. All five indirect span call sites (`0x20732895`,
`0x2073294c`, `0x207329c9`, `0x20732d64`, `0x20732d9e`) first clamp signed
negative low-word X coordinates to zero. They sort after a clamp; inputs
which need no clamp are already ordered by the walker, flat-edge sorter or
intersection sorter. Values are zero-extended or nonnegative sign-extended.
Consequently **0 <= first <= last <= 0x7fff**, so **0 <= last-first <= 0x7fff**
and CX's sign bit cannot be set at the shadow helper. This proof covers both
rasterizers and flat/packed spans, independent of viewport dimensions.

The replacement's previous trap on that dead condition has been removed,
not replaced with a guessed corrupt-stack return. Fifty directed public
fixtures cover the word-sign boundary, maximum 0x7fff difference, both shadow
maps and both rasterizers. Rows alias within a 64KB canvas, and an independent
guard check confirms no write beyond its first 32KB. The baseline passes
**64 scenarios / 24,704 operations**, zero differences, and all **43 existing
fill mutations** were rerun and caught. A new signed 16-bit count-narrowing
mutation is caught specifically by the wide fixtures. The large boundary run
passes **20,000 scenarios / 7,720,000 operations**, zero differences and zero
faults.

## In the game

`bin/HG2D.DLL` (built by `cmake --build`) uses the compiler options `hg2ddiff` verifies (`-O2`, not the
shared `-Os`), at retail's base `0x20730000`. `tools/smoketest.sh` over a private
copy of the game with it installed: 27/27 modules, 95 gauges, PASS.

`tools/hg2d_frames.sh` compares the running game frame by frame. FRAMELOCK
(`tools/drive/framelock.c`, built by `tools/ofs hg2d`) is a test module that takes
over the host's clock imports from DllMain: every main-loop pass advances a counter
33 ms and runs one frame, and the 20 ms multimedia timer is called on the main
thread when due. Nothing else in the game reads a clock: no module imports a time
function. It logs a checksum of each blit's whole source DIB and palette. The script
runs retail HG2D twice, which shows the run is deterministic, then ours, each in its
own copy of the game, with every other module as installed in `game/`.

Results, software renderer (`Device=` empty, the setting `docs/wine.md` uses):

Each flight ran 900 passes. Blits are the log's lines, distinct the different
checksums among them.

| flight | blits | distinct | retail against retail | retail against ours |
| --- | ---: | ---: | --- | --- |
| `PARIS` | 3,761 | 1,650 | identical | identical |
| `STGEORGE` | 3,381 | 1,589 | identical | identical |
| `NEWYORK` | 2,684 | 1,523 | identical | identical |
| `CVINSON` | 2,559 | 1,361 | identical | identical |
| `HONGKONG` (spot view of an airliner) | 903 | 901 | identical | identical |
| `KAUAI` | 1,998 | 475 | identical | identical |
| `FS98` | 1,161 | 132 | identical | identical |
| `fs6N` | 1,127 | 116 | identical | identical |

Deliberate breaks, each a one-line change to a copy of `src/hg2d`, on `PARIS`:
`polygon_close_body` returning at once and `colour_translate`'s rounding bit cleared
are both caught at the first frame. Two others passed unnoticed over 300 passes of
`STGEORGE`, a depth-shade clamp and the haze tick's rate (`value >= 14`, `301u *`);
whether those paths ran in that flight has not been established, so they are not
counted either way. **A pass means the frames these flights drew match.** The
aircraft is not flown in these runs and no input is scripted, though FRAMELOCK can
post messages for it. `KAUAI`, `FS98` and `fs6N` show few distinct frames, so they
cover little.

### Direct3D

Set `HG2D_FRAMES_DEVICE='DirectDraw HAL (Direct3D)'` and
`HG2D_FRAMES_MODE=640x480x16`. The game's default `Mode=640x480x8` produces
zero Direct3D scenes. HG2D needs a full-screen DirectDraw surface, so post command
`0x1501` (Alt+Enter) from a FRAMELOCK script and set `HG2D_FRAMES_SCREEN=640x480`
for Wine's mode change on Xvfb. WineD3D draws through llvmpipe.
These frames miss the logged blits, so FRAMELOCK holds
every 100 passes for a screenshot, and the run fails if a side drew no scenes.

Everything retail but HG2D, 500 passes, four screenshots a flight (all 0 pixels apart,
retail against retail as well; the frame logs identical too):

| flight | scenes | draws, retail and ours alike |
| --- | ---: | ---: |
| `HONGKONG` | 451 | 38,900 |
| `NEWYORK` | 451 | 21,940 |
| `CVINSON` | 451 | 21,073 |
| `KAUAI` | 453 | 16,689 |
| `PARIS` | 451 | 10,709 |
| `STGEORGE` | 451 | 9,726 |

A break of the device path alone (`hg2d_device_colour`'s colour with its red inverted)
differs by about 131,000 pixels in each screenshot of `PARIS`. This is wine's Direct3D
over llvmpipe, not a 1997 card, and four screenshots a flight are a sample.

### The whole game

`HG2D_FRAMES_ALL=1` compares every module and World.DLL retail against every one ours.
On `PARIS`, `NEWYORK`, `STGEORGE`, `CVINSON`, `HONGKONG`, `KAUAI`, `FS98` and `fs6N`
all match: every frame on the software renderer over 900 passes, and on Direct3D over
500 passes equal scene and draw counts, four screenshots each 0 pixels apart and
identical panel logs. Retail against retail is identical throughout.

Getting there took three fixes, each found by swapping modules into a retail game:

- **DYNAMIC and FE +0x40**: [dynamic.md](dynamic.md#fe-and-the-registers).
- **FE's haze flag.** Loading a haze file (kind 10), FE set GLOBAL `+0xcd2` to 0 always;
  retail sets 1 for a file found by name and 0 only for the `FS5.HAZ` fallback, and
  `fediff` reached only the fallback. With 0 G3D chose another ground texture program,
  and on Direct3D that program's call through variable 0xbc read null: wine swallowed
  the fault and the 3D view stopped after one scene. `fediff` now has the named case,
  and the old FE differs in 9 of 100 scenarios against it.
- **The NAV1 needle.** MAIN keeps its course in cx across UTIL `+0x60` and `+0x6c`, which
  keep it. MAIN's `xcall` thunks did not pass ecx in, and our UTIL did not keep it, and
  the `radios` stubs stamped a constant over ecx, so 20,000 scenarios agreed with a wrong
  needle: [main.md](main.md). The old MAIN differs in 1,356 of 4,000 against the
  corrected stubs, and `utildiff` now checks those three slots' registers.

What still differs with retail and ours mixed, and what is untested, is in
[open-differences.md](../open-differences.md).

Flying by script is done: see [open-differences.md](../open-differences.md). Left to do for
HG2D: night and weather set by hand, for coverage, and flying it longer by hand. HG2D was not installed into `game/` by this work: `tools/ofs ofs_install`
does that.

**`SEHFIX.DLL` is not needed with ours.** The wine freeze came from divide faults at
retail's HG2D `.text+0x66e2`, which ours computes without trapping: the fix's log shows
no HG2D faults with ours on three flights, where retail's has them on two. Without the
fix, all retail freezes and all ours does not, by hand on a real display and in the frame
comparison, which is why that comparison gives retail the fix. See [wine.md](../wine.md).

## Completion and integration limits

Every public service and GPU dispatch cell is implemented. Standalone COM/GDI
fixtures establish call/state behaviour, not a live Direct3D smoke test. Non-x86
floating precision/status is also outside the current verification. Arbitrary invalid pointers, corrupted
code/selector tables and unbounded malformed scanline programs remain outside
the supported fixture domain. The unreachable private shadow return is
resolved by the caller proof above, rather than a remaining implementation gap.

## Verification and limits

The final combined regression through **slice 55** passes **64 scenarios in
every scripted suite**, plus the exhaustive colour/layout sweep and lifecycle
check: **59 suite summaries, zero differences**. Slices 49–54 add **246 caught
mutations**, slice 55 adds **one caught boundary mutation**, and all **43 existing
fill mutations** were rerun. The complete audit verifies **1,564 mutation anchors**; it is an anchor audit,
not a claim that all historical mutants were rerun in this pass. The four
generated data/relocation/table/GUID files reproduce byte-for-byte.
All seven new device suites pass **20,000 scenarios each / 32,920,000 operations
combined**, zero differences. The enlarged fill suite also passes **20,000
scenarios / 7,720,000 operations**, zero differences: **40,640,000 operations**
across these eight large runs. Individual results are recorded above.


The combined regression through **slice 48** passes **64 scenarios in every
suite**, zero differences. The new slices catch **166 additional mutations**;
the complete audit checks **1,317 anchors**. All fourteen teardown mutations
were also rerun after extracting its shared texture-clear helper, and are caught.
All nine large suites for slices 40–48 pass **20,000 scenarios each /
22,900,000 operations combined**, zero differences.

Upload fixture initialization now grows exact 256-byte periodic patterns by
copies. A startup self-check compares every generated byte with the original
formula, and 64-scenario upload/preparation/policy/batch reruns all pass. This
changes setup cost, not vectors or native code. Earlier long runs retain the
same byte patterns and remain valid.


The latest combined regression through slice 39 passes **64 scenarios in
every suite**, including all device helpers, with zero differences. This pass
adds **174 caught mutations** across device conversion and the seven following
helper slices. The complete **1,151 mutation-anchor audit** passes. All eight device-helper suites added here pass **20,000 scenarios each /
37,880,000 operations combined**, zero differences. These results extend the
older software regressions below without claiming whole-module completion.


The keyed-dither suite passes **20,000 scenarios / 16,600,000 operations**,
with zero differences and zero faults. All 800,000 retail host divide repairs
resume and complete. The full combined regression passes 2,000 scenarios per
suite. The preceding **204** projective mutations were rerun and all caught:
**229 caught** including the 25 new keyed-dither mutations. The other 489
mutants were not all rerun.

The keyed-dither family catches **25 new mutations** at 64 scenarios with zero
unresolved mutations. All **718** mutation anchors pass the separate audit.


The dithered-fog suite passes **20,000 scenarios / 15,220,000 operations**,
with zero differences and zero faults. All 160,000 retail host divide repairs
resume and complete. Both phases compare the full image, GLOBAL, guarded
canvas, literal saved ESP/tail addresses and all seven drawing registers.

The complete combined regression passes 2,000 scenarios per suite, including
**1,522,000 dithered-fog operations** with zero differences and zero faults
and 16,000 resumed retail host divide repairs. All earlier projective,
affine, three-attribute, palette and primitive suites pass in the same run.

The dithered-fog family catches **27 new mutations** at 64 scenarios with zero
unresolved mutations. The preceding **177** projective mutations were rerun
and all caught: **204 caught** in this slice. All **693** mutation anchors
pass the separate audit; the other 489 mutants were not all rerun.


The dither suite passes **20,000 scenarios / 13,280,000 operations**, with
zero differences and zero faults. All 800,000 retail host divide repairs
resume and complete. Both phases compare the full image, GLOBAL, guarded
canvas, literal saved ESP/tail addresses and all seven drawing registers.

The complete combined regression passes 2,000 scenarios per suite, including
**1,328,000 dither operations** with zero differences and zero faults and
80,000 resumed retail divide repairs. All preceding projective, affine,
three-attribute, palette and primitive suites pass in the same run.

The dither family catches **40 new mutations** at 64 scenarios, with zero
unresolved mutations. The preceding **137** projective mutations were rerun
and all caught, giving **177 caught** in this slice. All **666** mutation
anchors pass the separate audit; the other 489 mutants were not all rerun.
The mutation runner now captures output in files: Wine helpers can retain
inherited pipe handles after a test exits. The first pipe-based attempt timed
out; the full 40-mutant file-based rerun passes. Detection still requires exit
status 1 and a differential mismatch on stdout; fixture errors and crashes do
not count.


The keyed-fog suite passes **20,000 scenarios / 13,580,000 operations**, with
zero differences and zero faults. All 160,000 retail host divide repairs
resume and complete. Both phases compare the full image, GLOBAL, guarded
canvas, literal saved ESP/tail addresses and all seven drawing registers.

The corrected raw-keyed suite passes **20,000 scenarios / 6,800,000
operations**, with zero differences and zero faults; its 320,000 retail host
divide repairs resume and complete. The complete combined regression passes
2,000 scenarios per suite, including 1,358,000 keyed-fog operations, 680,000
raw-keyed operations, the existing unkeyed fog path, and every previous suite.

This slice catches **29 new keyed-fog mutations** plus **one new raw-keyed
ordering regression mutation**, with zero unresolved mutations. All **107**
preceding basic/keyed/fog projective mutations were rerun too: **137 caught**
in this slice. They include raw-versus-mapped key comparison, opaque mapped
zero, skipped U/V and shade advances, live versus cached key bytes, stores
before U/V/shade advancement, both shortcuts, and tail metadata. All **626**
mutation anchors pass the separate audit; the other 489 mutants were not all
rerun for this slice.

The expanded fog suite passes **20,000 scenarios / 10,120,000 operations**,
with zero differences and zero faults. All 160,000 retail host divide repairs
resume and complete. The final 506-operation script includes the independent
suppression and destination-to-step alias checks, with full image, GLOBAL,
guarded canvas, literal saved ESP/tail addresses and seven-register comparisons.

The fog slice catches **38 new mutations** at 64 scenarios, with zero
unresolved mutations. The initial family missed six mutations: identity
shade maps and shortcut-only random attributes hid changes to shade evolution;
exact -1/-2 gradients and a destination-to-step alias were needed to expose
suppression and row masking. Nonidentity gradient cases and those directed
fixtures close those gaps, and the full 38-mutant rerun passes. All **596**
anchors pass the separate audit. The preceding **69** basic/keyed projective
mutations were also rerun and all caught; the other 489 were not all rerun.

The complete combined regression passes 2,000 scenarios per suite with fog
dispatch enabled, including the existing basic/keyed projective paths and all
matrix, affine, palette, primitive and three-attribute suites. The standalone
fog fixtures were then strengthened for shade gradients, suppression and
scratch aliasing; those additions pass the 64-scenario baseline too.

The keyed suite passes **20,000 scenarios / 6,740,000 operations**, with zero
differences and zero faults. All 320,000 retail host divide repairs resume and
complete. Comparisons include literal saved ESP and tail addresses, the full
scratch image, GLOBAL, guarded canvas and all seven drawing registers.

The complete combined regression passes 2,000 scenarios per suite with the
keyed renderer enabled: 674,000 keyed operations and 434,000 basic projective
operations have zero differences and zero faults, alongside all existing
matrix, affine, three-attribute, palette and primitive suites.

The keyed slice catches **19 new mutations** at 64 scenarios, with zero
unresolved mutations. They cover target/direction selection, unsigned byte key
comparison and equality, both destination bytes, skipped coordinate advance,
immediate sample/store order, block/tail gates, and the keyed tail-table
family/direction/size/count. All **558** mutation anchors pass the separate
audit. The preceding 50 basic-projective mutations were also rerun and all
caught; the other 489 mutants were not all rerun for this slice.

The projective suite passes **20,000 scenarios / 4,340,000 operations**, with
zero differences and zero faults. Its 320,000 resumed retail divide repairs
complete successfully. These comparisons include the literal saved stack
pointer, full scratch image, GLOBAL, guarded canvas and all seven registers.

The projective slice catches **50 new mutations** at 64 scenarios with zero
unresolved mutations. Three initial misses exposed fixture gaps: equal matrix
base rows hid an incorrect axis stride, while repeated flat-edge drawing and
already-doubled source pixels hid changes to alignment and sample/store order.
Distinct nonzero base rows and a seeded canvas alias rendered once per row
close those gaps. The complete 50-mutation family then passes. All **539**
anchors pass the separate audit; the preceding 489 mutants were not all rerun
for this slice. The complete combined regression passes 2,000 scenarios per
suite, including the new projective path and all existing suites.

Both matrix suites pass 20,000 scenarios: 1,256,250 vertex operations with
1,560,888 resumed retail divide repairs, and 4,600,000 setup/fill operations
with 280,000 repairs. Both have zero differences and zero faults. The complete
combined regression passes 2,000 scenarios per suite, including the existing
software/optimized affine, three-attribute and primitive suites, plus all
263,680 finite colour/layout comparisons.

The matrix slice catches **61 new mutations** at 64 scenarios: 26 matrix-edge
and 35 setup/fill mutations. The setup family initially missed numerator
reduction because its large input scales all produced zero quotients. A
midrange scale closed that fixture gap and the focused recheck catches it.
The combined evidence has zero unresolved mutations. All 489 mutation
anchors then defined pass the separate audit; the preceding 428 mutations were not all
rerun for this slice.


The +0x54 suite passes 20,000 scenarios and 3,900,000 operations, with zero
differences and zero faults. Its 100,000 retail divide repairs resume and
finish their operations. The complete combined regression also passes 2,000
scenarios per suite, including +0x54 and the existing optimized affine backend.

The +0x54 slice adds **53 mutations**, all caught at 64 scenarios by
`python3 tools/hg2d_breaks.py 64 perspective_fill`. They cover shading rows,
UV/phase stepping, partial EAX writes, word-only dithering, both lookup stages,
pair ordering and aliasing, block/tail counters, the uncapped width, edge
stride/advancement, flat synthetic records, setup returns and all three
closing attributes. The flags used only by other affine paths are deliberately
mutated into this path to prove the fixtures observe their absence. Together
with the preceding 375, that slice brought the count to 428 defined and
detected mutations; the old 375 were not all rerun for that slice. Their
anchors were audited again.


The expanded combined regression passes 2,000 scenarios for every selected
suite, plus 263,680 exhaustive colour/layout comparisons, with zero differences.
The drawing suite intentionally matches 14,000 retail access faults in this
run; the new rendering suites have zero faults. The two final disc fixtures
are also checked in the final standalone 20,000-scenario run below.

Final large runs for the added rendering services:

| Suite | Scenarios | Operations | Differences / faults |
| --- | ---: | ---: | --- |
| affine | 20,000 | 3,120,000 | 0 / 0 |
| optimized | 20,000 | 4,120,000 | 0 / 0 |
| gouraud | 20,000 | 1,821,250 | 0 / 0 |
| blits | 20,000 | 2,460,000 | 0 / 0 |
| perspective | 20,000 | 1,321,250 | 0 / 0 |
| perspective_fill | 20,000 | 3,900,000 | 0 / 0 |
| matrix_vertices | 20,000 | 1,256,250 | 0 / 0 |
| matrix_fills | 20,000 | 4,600,000 | 0 / 0 |
| discs | 20,000 | 3,100,000 | 0 / 0 |

The affine run includes 80,000 resumed retail divide repairs, Gouraud 359,645,
blits 360,000, perspective vertices 808,843, and the +0x54 suite 100,000. Those repairs finish their
operations and are distinct from unrepaired faults. Teardown's independent
register/state fixture passes before every suite.

The preceding slice's sweep and focused fixture rechecks caught **375 distinct
mutations**: 19 texture, 18 colour/layout, 27 palette, 50 drawing, 22 plain
vertex, 43 fill, 35 affine vertex, 30 affine rasterizer, 19 optimized spans,
25 Gouraud, 18 blit, 43 perspective vertex, 24 disc and 2 teardown mutations.
An interrupted full sweep completed 285 checks; its resumed 90 checks exposed
two disc coverage gaps. Focused reruns catch both after adding a wide clip
that distinguishes the final profiles and a negative right endpoint. The
full union has zero unresolved mutations. All 489 anchors then defined also pass the
separate audit; that audit does not count as executing the mutants.

Other gaps found and closed during these slices: horizontal UVs needed an
x component to expose an incorrect second-coordinate advance; stride checks
needed plausible records between real records; packed keyed coordinates
needed distinct sampled texels rather than a constant texture. These are
fixture corrections, not accepted equivalences.


`tools/ofs hg2ddiff-run N=20000 SUITE=textured` passes 20,000
scenarios and 1,336,250 operations: zero differences and zero faults, including
808,843 repaired retail divides. All 35 textured-vertex mutations are caught
(`python3 tools/hg2d_breaks.py 64 textured`), and all 22 plain-vertex mutations
pass their recheck after the projection helper gained its optional remainder.
A combined regression passes 2,000 scenarios for every suite, including
133,625 affine vertex operations, plus the 263,680 finite colour/layout
comparisons. The three plain-vertex mutation anchors affected by the helper
signature and duplicated edge expressions now target their original code.


`tools/ofs hg2ddiff-run N=20000 SUITE=fills` passes 20,000
scenarios and 2,720,000 operations: zero differences and zero faults. All
43 new fill mutations are caught (`python3 tools/hg2d_breaks.py 64 fills`),
and all 50 existing drawing mutations pass their recheck after the mapper
refactor.
The combined regression run passes 2,000 scenarios each for textures,
palettes, drawing, vertices (157,625 operations) and fills (272,000), plus
the 263,680 finite colour/layout comparisons. Three existing drawing mutation
anchors now include their primitive's surrounding code to distinguish the
similar expressions in the new fill code. The earlier 214 mutation anchors remain checked in their owning source sections.

The final `polygons` run passes 20,000 scenarios and 1,576,250 operations,
with zero differences and zero unrepaired faults. Retail resumes after 673,201
signed divide repairs.

The vertex slice's full mutation run caught all 136 deliberate breaks: the
original 114 plus 22 for polygon projection and edges, with zero unresolved.

`tools/ofs hg2ddiff-run N=20000 SUITE=drawing`: 20,000 scenarios,
4,200,000 operations, zero differences. This includes 140,000 matching access
faults (five completed-remap null reads and two guarded zero-count spans per
scenario), plus 206,670 repaired retail divides that resume and finish drawing.
The final drawing mutation family catches all 50 breaks:
`python3 tools/hg2d_breaks.py 64 drawing`.

The texture, palette and colour baselines below still pass with the drawing
entries installed. Drawing validation is recorded separately so matching
retail faults are not mistaken for scenarios skipped before drawing.

`tools/ofs hg2ddiff-run N=20000 SUITE=textures`: 20,000 scenarios,
1,155,000 operations, zero differences. Per side: 113,970 allocations,
37,181 allocation failures, 94,046 FE loads, 124,850 COM releases,
1,250 full pools and 18,750 unaligned-handle cases.
`tools/ofs hg2ddiff-run N=20000` also passes 20,000 palette
scenarios, 1,120,000 operations, 40,000 realizations and 53,297 CHAIN
notifications per side, with zero differences. The colour and layout sweeps
pass all 263,680 operations plus the seven directed fixtures.

The first three slices' mutation checks caught all 114 distinct breaks, zero unresolved:
19 texture, 18 colour/layout, 27 palette, and 50 drawing. The earlier families
were rechecked in the full mutation run; the final drawing family includes
the two extra zero-count loop breaks. `python3 tools/hg2d_breaks.py` runs all
families, or its second argument selects `textures`, `colours`, `palette` or
`drawing`, `polygons`, `fills`, `textured`, `affine`, `optimized`, `gouraud`,
`blits`, `perspective`, `perspective_fill`, `matrix_vertices`, `matrix_fills`,
`discs` or `lifecycle`. Only a reported differential mismatch
counts as detection; a build
failure, fixture error or harness crash does not.
The generated files reproduce exactly when re-extracted from retail.
The mutation runner can audit anchors with `HG2D_AUDIT_ONLY=1`; it reports
anchor checks separately from executed mutations. `HG2D_BREAKS_DIR` and
`HG2D_BASELINE_DIR` select isolated test directories. An interrupted sweep
can continue after an already verified mutation using `HG2D_RESUME_AFTER`
with its exact name; its report counts only the resumed portion.
`HG2D_MUTATION_NAME` selects one exact mutation for a focused recheck.

`tools/difftest/hg2ddiff.c` loads two distinct DLLs and checks retail's base,
both exported tables, and module ids. It restores each side's complete
initial image before each scenario. A shared deterministic pixel arena and
host/FE/COM stubs give both sides identical pointer values and inputs.

After each operation it compares eax (texture-handle returns normalized), a digest of
all host/FE/COM arguments, and the entire 0x28cd0-byte data image except
Linkage. The 55 self-pointers are normalized. Each modified 64 KB pixel block
is compared byte for byte; all allocated blocks and supplied pixels are also
compared at the end of each mixed script.

One in sixteen scenarios fills all 200 slots, checks refusal at capacity,
then frees and reuses the last slot. Other scenarios explicitly exercise the
lower and upper handle boundaries, in-range unaligned handles, and an
independently checked complete palette remap, followed by forty scripted
operations. Reused records have nonzero metadata. Allocation failures, FE
success and failure, name flags, access and update flags, ownership flags,
and hardware releases with accounting indices 0..8 are exercised. Mutation
checks reject fixture errors and crashes: only a reported differential
mismatch counts as a caught break.

Among return values, only texture handles (+0xa8 and +0xac) and the shade-map pointer
(+0x7c) receive address normalization.
A larger run caught a harness bug here: scenario 16,552 returned numeric
hardware accounting that happened to fall inside the replacement DLL's address
range. Treating every such value as a pointer invented a mismatch. Scalar
returns now remain literal, and that scenario passes in the full baseline.

The harness compares eax, palette cache carry, and the drawing registers
described above. It does not compare every caller-saved register. The real host,
FE loader, DirectDraw objects, arbitrary malformed COM pointers, accounting
indices outside 0..8, and initialization are outside this slice. The existing
PANELS model and its verified harness remain unchanged.

All forty Linkage services and all eighteen GPU dispatch cells now have native
implementations. See slices 49–55 for final verification and integration limits.

## Registers

`+0x70`, `+0x88`, `+0xac` and `+0xb4` leave edx alone, `+0x7c` ecx and edx, and `+0x24` has its third argument in ecx, as retail's do, through `include/fs98/keep.h`. See [open-differences.md](../open-differences.md#our-modules-alone-in-a-retail-game).


### Scalar register boundaries (1.9f1)

The loaded Linkage address is `L` (`0x20792038` on the reference CD).
Texture destroy and update, colour remap, palette layout, the haze callback
and palette flush are ordinary stdcall functions. The fan at `+0xa4` retains
its rejected-call eax echo in a retail-only adapter because its caller is
unresolved. Its native entry supplies `L`. The palette carry adapters also
build only with the retail ABI. The `+0x7c` wrapper preserves ecx and edx
without altering the outgoing carry.

The revised harness seeds each side with its own `L` or the traced alternate
caller value. It checks the complete invalid-handle results for update and
Linkage-seeded destroy, the update byte merge, and the remap word merge
before accounting for load addresses. It also checks the stored remap word,
layout AX, and both carry outcomes at each palette slot. It masks the
discarded handle-seeded destroy and clean flush results, and compares AX on
the haze callback's early exit. A single rejected fan path checks three
distinct eax values. Paired counters report branch coverage on both DLLs.

At N=20000, `hg2ddiff` reported 0 differ across all 59 suites on both trees,
with equal per-suite totals and 19 equal, non-zero paired counters. Across
the six break families, the baseline caught 173/174 and the candidate
caught 173/173. The baseline's `haze early eax upper` mutation is equivalent
because CHAIN reloads eax and init discards it.

All four flight runs matched 74/74. STKITTS, rerun with sound explicitly
disabled, matched on both trees in both modes. The `reg_contracts` rerun
(`~/openfs98-verify/p19f1/regs2-*.log`) found the same register contracts
except for `+0xb0 BREAKS eax`, the deleted handle echo that PANELS
discards. The flights never call `+0x60` and `+0xa4`; the directed hg2ddiff
checks cover them. The PANELS model harness gave 20000 scenarios, 0 differ,
and the keep lint after 1.9e reports 0 `thunk-in`.

### Device register boundaries (1.9f2)

The palette, UV, intensity and near untextured projected writers call G3D
`+0x44` through its one-argument `FS98_STDCALL` type for the quotient. It
uses stdcall under the retail ABI and the platform default otherwise. The shared
`hg2d_scale.h` models the same signed divide, including host repair, to
calculate the full shift count and the remainder. The projected writer
loads the GLOBAL pointer into ecx after the call and can return the G3D
remainder in edx when fog is disabled or the threshold is high. The UV and
palette writers can return both G3D residues. Loading the fog threshold into
cx preserves the upper half of the shift count. Intensity overwrites both
residues before returning.

G3D opcode `0x27` restores only cx and uses all of ecx at `206f1a10`. The
projected writer can return the accumulated UVs, diffuse colour, GLOBAL
pointer, shifted distance or fog maximum in ecx. Opcode `0x36` uses ebx
at `206e3f6e` after the depth-point path. When shading takes the lookup,
HG2D-9 leaves the lookup index in EBX. G3D's depth-point bridge captures it
before restoring the C caller's EBX.

The retail ABI keeps all the device output adapters, including the
three-argument no-op that preserves registers and flags. Other device
results are either unread at traced call sites or forwarded without a
resolved outer consumer. ABI-off builds bind the stdcall C entries to the
same exports and dispatch cells. The commit still returns the cursor.
Story 1.9g2b gives ABI-off device `+0x44` the shared
`fs98_hg2d_flat_vertex` signature, a four-argument `FS98_STDCALL` entry
returning `uint32_t`. It calls the projected vertex body once and returns
`registers[1]`. That value can be the UV accumulator, far diffuse colour
or zero-extended fog maximum, or, on the near path, GLOBAL, the signed
quotient shifted right by eight, or the fog maximum at or above the
threshold. The lazy software snapshot at `+0x28c00` preserves the typed
software binding, and the dispatcher patches the typed device entry at
`+0x28880+0x44` before copying the active table. The public projected
vertex export and its `@16` alias retain their existing signature.

Story 1.9g2c binds ABI-off `+0x24` through the shared
`fs98_hg2d_depth_point` signature. Software runs the same depth-point body
and returns the full X argument, including on the dither path. The
device entry runs the point body once. The depth helper uses the same
index for the colour-table read and the returned tail, including index
zero. Disabled drawing and no-lookup paths return X. The ABI-off Linkage
entries use caller cleanup on PE32. The device export retains its
separate stdcall wrapper and `@16` symbol. The lazy snapshot saves the
typed software entry and the device cache binds the typed device entry.

The device harness uses the shared scale helper in its G3D stand-in and
compares the logged depth and all seven returned registers. It checks
complementary status-flag seeds and stack cleanup at the no-op. Paired
counters cover fog gates and arithmetic, the surviving upper shift word,
projected ECX paths, and both active depth-point lookup outcomes. G3D's
directed lane checks all three helper results against retail and counts
repairs per vector. The 1.9f2 Wine verification (2026-11-30) matched on both
trees: 0 differ in every suite, every mutation caught, flights 74/74, and the
Direct3D flights identical at `Mode=640x480x16`.

### Software drawing register boundaries (1.9f3)

The software drawing adapters bind 17 Linkage cells under `FS98_RETAIL_ABI`.
ABI-off builds bind stdcall C entries with the same argument counts.
Story 1.9g2b binds a typed software vertex entry at `+0x44` in
`DllMain`. It calls `polygon_vertex_body` and returns all 32 bits of
the submitted Y on the first-vertex, capacity-rejection, matrix-edge and
plain-edge paths. The capacity path still counts the vertex and updates
the depth bounds. The remaining closer, blit and disc entries seed their
local register arrays with zero and discard the outputs. Frame drawing
and the two textured-vertex fallbacks still call their C bodies directly.

| Software slots | Retail adapter result |
| --- | --- |
| `+0x1c`, `+0x2c`, `+0x30`, `+0x3c` | Preserve eax and ecx. If colour selection ran, load dl from GLOBAL `+0xcc6`. |
| `+0x34`, `+0x38`, `+0x40`, `+0x44` | Preserve eax, ecx and edx. |
| `+0x20` | Preserve all seven registers and status flags with 12-byte cleanup. |
| `+0x48`, `+0x50`, `+0x74`, `+0x78`, `+0x80`, `+0x84` | Return the path-dependent eax, ecx and edx. |
| Active `+0x4c`, `+0x54` | Return the path-dependent eax, ecx and edx. Preserve ebx, esi and edi. |
| Fallback `+0x4c`, `+0x54` | Return the surface in eax and preserve ecx, edx and ebp. Return incoming esi in ebx, incoming edi in esi and outer entry ESP minus four in edi. |

G3D opcode `0x27` restores only cx before the `loop` at `206f1a10`.
It consumes the preserved high half of the clipper's Y from software
`+0x44`. PANELS `1000d150` consumes its own ebx value of 1 after active
`+0x4c`. Other caller-saved results are unread at the traced caller or
forwarded to an unresolved outer consumer.

Let `S` be ESP at the public entry, with the return address at `[S]`.
The retail adapter passes the close's stack address explicitly.

| Path | `entry_sp` | Published scratch |
| --- | --- | --- |
| Direct `+0x40` | `S` | `+0x4164` = `S - 64` for an ordinary matrix span, `S - 68` for a flat one, or `S - depth` for a plane span |
| Active `+0x4c` | `S` | `+0x5e04` = `S - 40` for an ordinary optimized span or `S - 44` for a flat one |
| Fallback `+0x4c` or `+0x54` | `S - 28` at the nested `+0x40` | `+0x4164` as for direct `+0x40` |
| Active `+0x54` | No stack argument | Reads the shade table, including `+0x5e04` if HG2D-5 selects it |

The plane walker depths are 60 and 64. The scanner depths are 64, 68 and
72. The row-15 fog shortcut leaves the old scratch word. Native closes
skip both stack-derived stores. With HG2D-5, a shaded close can sample
the saved stack address written by the preceding optimized affine close
through row 16, bytes 4–7. The equivalent native sequence samples the
retained image bytes.

The differential harness checks both scratch words as literal image state.
Directed vectors check both no-op flag seeds, the mixed-half vertex ecx,
the active and fallback close registers, each scratch depth, the row-15
shortcut and all four HG2D-5 bytes. Paired counters record scratch writes
observed at close. Wine verification is queued in
`~/openfs98-verify/p19f3/queue.sh`.

## What 6.10.446 changed

Patch Set 1 (`docs/building.md`, "Which CD") links it at `0x20740000` instead of `0x20730000`. This is static reading of both binaries: no 446 code has been run
against ours (Story 3.1b). Functions not listed have the same instructions. The table comes from
`tools/delta_446.tsv`, which also has the evidence for each row; do not edit it here.

- `device_projected`'s third `idiv` divides by ESI (`0x2079d2cf`), not EDI (`0x2078d638`); a harness that repairs the divide must read ESI.
- The flush and the batch now mask every x87 exception, not only set the precision.
- The commit that restores GLOBAL +0xe88 and +0xcd4 does so only when the saved +0xe88 is not zero, so a saved 0 stays 0x1c52.
  Possibly a new retail bug, by reading only.
- Eight functions the matcher reports as "reference only" did not change: each belongs to a jump table that moved with it.

<!-- delta-446 begin: tools/check_delta_446.py --docs -->
| Kind | 418 | 446 | Name | What 446 does | Readme |
| --- | --- | --- | --- | --- | --- |
| code | `0x20731480` | `0x2079ff80` | packed bitmap text (Linkage +0x28) | No longer draws its own font: calls host +0x318, kind 3, with view GLOBAL +0x1194 and colour 0x207a290c; returns at once for a null or empty string; flag 1 (centred) passes style 2 | none |
| code | `0x20733b2b` | `0x2074371b` | scan-loop tail | Adds a shared exit at 0x207437ab: add esp,8; ret | none |
| code | `0x20749d95` | `0x20759989` | projective span target (dither) | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x2074e49d` | `0x2075e097` | projective span target (dither, fog) | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x207541ee` | `0x20763dee` | projective span target (dither) | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x207588f0` | `0x207684f6` | projective span target (dither, fog) | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x2075e63f` | `0x2076e24b` | projective span target | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x20761af9` | `0x2077170b` | projective span target | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x20766058` | `0x20775c70` | projective span target | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x20769510` | `0x2077912e` | projective span target | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x2076da6d` | `0x2077d691` | projective span target (mip, dither) | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x20772c04` | `0x2078282e` | projective span target (mip) | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x207793d8` | `0x20789008` | projective span target (mip, dither) | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x2077e569` | `0x2078e19f` | projective span target (mip) | A negative span width jumps to the new exit 0x207437ab | none |
| code | `0x2078c7f0` | `0x2079c8f0` | set control word | Now takes (mask, value) and changes only the masked bits | none |
| code | `0x2078c800` | `0x2079c410` | hg2d_device_flush | Control word by mask 0x33f, value 0x23f: 53-bit precision and every x87 exception masked. One path sets render states 9 and 0x1b through 0x2079c890 and draws the batch itself | PCI bandwidth or PowerVR (inferred) |
| code | `0x2078cce0` | `0x2079c920` | hg2d_device_batch | Control word by mask 0x33f, value 0x3f: 24-bit precision and every x87 exception masked | none |
| code | `0x2078d370` | `0x2079cfb0` | device_projected | At the first vertex of a polygon, unless the colour byte is 0x96 or (GLOBAL +0xe88 &lt; 0x7d00 and +0xcd4 is not 0), saves +0xe88 and +0xcd4 in 0x207a7850 and 0x207a784c and forces 0x1c52 and 0x7fff. The commit 0x2079d440 puts them back only when the saved +0xe88 is not 0 | none |
| code | `0x2078da30` | `0x2079d730` | hg2d_device_commit | Does nothing when the polygon has fewer than three vertices (0x207aa174, the index of the last one, below 2) | none |
| code | `0x2078f7d0` | `0x2079f4e0` | hg2d_device_texture | Upload counter 0x207a7864, set to 0 each frame and to -128 when the textures are thrown out: one upload a frame, then up to 129. A texture needed at a finer level is marked for reload, no longer released; one already used in this frame and not marked keeps its level, as before. At a coarser level it stays, also under pressure, except that a level 0 whose wanted level the pressure raised (distance +0x14 not 0, level below 2) is reloaded. When the key changes to 0, 0x207ca410 = 0xf00 reloads too, not only 0x207ca40c = 8 | PCI bandwidth; mesh performance; PowerVR clouds (inferred) |
| reference | `0x2078c6b0` | `0x2079c2f0` | device function table fill | One entry takes the added 0x2079d440 | none |
| reference | `0x2078c74a` | `0x2079c38a` | operand in device function table fill 0x2078c6b0 | 0x2078da30 here becomes 0x2079d440, not its counterpart 0x2079d730, which the function uses once less: one of 0x2078da30's table entries is the added 0x2079d440 | none |
| added | - | `0x2079d440` | device commit with restore | With three vertices or more counts the polygon as the device commit 0x2079d730 does. In any case, when the saved +0xe88 (0x207a7850) is not 0, puts GLOBAL +0xe88 and +0xcd4 back from 0x207a7850 and 0x207a784c and clears 0x207a7850 | none |
| removed | `0x207315a2` | - | glyph writer | Not needed without the font | none |
| removed | `0x2078c7d0` | - | read control word | Folded into set control word, which now takes a mask | none |
| data | `0x207949b0` | - | packed bitmap font (0x6f0 bytes) | Removed with the text routine that drew it | none |
| data | `0x207950a0` | `0x207a49b0` | palette and all that follows the font | The font in front is gone (by -0x6f0 against the base) | none |
| data | `0x20797f3c` | `0x207a7854` | last result of a surface call | New words 0x207a784c and 0x207a7850 in front (saved GLOBAL +0xcd4, +0xe88) (by -0x6e8 against the base) | none |
| data | `0x20797f60` | `0x207a7880` | texture slot list | New word 0x207a7864 (upload counter) and alignment in front (by -0x6e0 against the base) | none |

Only in `tools/delta_446.tsv`: 1 rows of the export and import tables, 21 artefacts of the matching tools.
<!-- delta-446 end -->
