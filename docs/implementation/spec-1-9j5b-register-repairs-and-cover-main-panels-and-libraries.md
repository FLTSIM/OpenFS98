---
title: 'Story 1.9j5b: registers of MAIN, PANELS, UTIL, NUMERIC and HG2D, and cover for CONTROLS, SIM1, GLOBAL and SIMSUI'
type: 'refactor'
created: '2026-12-23'
status: 'in-progress'
baseline_commit: 'main after 1.9j2 and 1.9j4 land (traced at 88c8b5e; main is 6a1351b, same sources for these modules)'
route: 'dispatch'
review_loop_iteration: 0
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/open-differences.md', '{project-root}/OpenFS98/docs/tools.md', '{project-root}/OpenFS98/docs/modules/hg2d.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** 18 Linkage entries of MAIN, NUMERIC, HG2D, PANELS and UTIL lose a register that retail keeps on some path. The default register check does not show them, because it asks only for registers kept on every call. Ten more do the same and were missed by the inventory: six of PANELS with a null element, UTIL `+0x98`, NUMERIC `+0x20`, HG2D `+0x18` and `+0xb0`. And 87 entries that no flight calls, SIMSUI's init and deinit among them, have no complete register comparison.

**Approach:** Repair the 28 entries, and four of UTIL and HG2D that leave a wrong value (`+0x04`, `+0x94`, `+0xa8`; `+0xb4`), because their files are open anyway. Put every entry of MAIN, PANELS, UTIL, HG2D, CONTROLS, NUMERIC, SIM1, GLOBAL and SIMSUI behind 1.9j4's call wrapper, or list it by name. The other wrong values are Story 1.9j5c's, by name.

Trace: `/media/steve/Data/openfs98/p19j5/trace-j5.md` and `inventory-j5c.md`. No repair has been written or run.

## Boundaries & Constraints

**Always:**
- **The rule, call by call:** ours leaves in ecx and edx, and in eax where the function returns nothing, what retail leaves wherever that value is definite.
- **Definite** means the same as in 1.9j5a: the caller's own value; a constant; an argument; a value in memory, or the result, when the entry returns; what the last import left. Not what an internal loop or sum happened to leave, unless our C has that value anyway.
- The C repeats no work and no store to get a register.
- **Leftovers of an import are captured from the call that made them,** never written as constants. Captured values live on the adapter's stack, one set per call, as in 1.9j2's `fe.c`. UTIL has worker threads.
- **The comparison first asks what the CD defines on the path taken,** from the arguments and memory read before the call. Only then does it compare. Paths without a definite value are counted and printed.
- **1.9j4's wrapper is used as it is** (`for-j4.md`): every returned call compared, scenario by scenario; a lost record fails the run; the popped bytes checked against the CD.
- Results, side effects and call order do not change.
- **ABI off:** no adapter, no `left` parameter; each slot holds the plain C function. MAIN `+0x70` goes on returning the bearing there.
- **MAIN-8, already approved with 1.9j4:** in the retail build MAIN `+0x70` gives eax back as it was.
- **Harnesses that compare the table itself** (`panelsdiff`, `maindiff natives`, `hg2ddiff`) get the thunk at the call, not in the table.
- Only `MAIN.DLL`, `PANELS.DLL`, `UTIL.DLL`, `NUMERIC.DLL` and `HG2D.DLL` change. Other shipped files equal the baseline's after masking the PE timestamp, checksum and export timestamp.
- Break suites run from a frozen copy. Wine runs use a private prefix. A catch is exit 1 with the harness's own mismatch record, after the unbroken build passed in the same runner.

**Ask First:**
1. **The meaning of "definite"** is 1.9j5a's question 1. The two slices must follow the same rule.
2. **Repair the ten newly found losses here?** PANELS `60 64 70 74 78 7c`, UTIL `98`, NUMERIC `20`, HG2D `18` and `b0`. *Recommendation: yes.* It is the same kind of loss, in files this slice opens anyway.
3. **HG2D `+0xb8` and `+0xb0`: give eax back as retail does?** Today ours answers with our Linkage address where retail keeps the caller's eax, or changes only its low byte. `modules/hg2d.md` records that for `+0xb8` as accepted. *Recommendation: yes, repair both.* The closing rule covers eax, the adapter is needed for ecx and edx anyway, and nothing speaks for keeping the difference.
4. **Two runs?** *Recommendation: yes.* 1.9j5b1 takes everything but MAIN; 1.9j5b2 takes MAIN with its 44 suites, after 1.9j5a1. They touch different source files.
5. **A loss that only the wider wrapping shows?** *Recommendation: repair it here if an adapter is enough; otherwise a named slice before Story 1.9 closes.* The rule of 1.9j2 and 1.9j4.

**Never:**
- Edit a comparison, baseline, pin or expected value to make a run pass, or weaken a lint.
- Add an exception to `reg_contracts.py`.
- Change MAIN's calls to its own `+0x74` and `+0xa4`; that is 1.9j5a's. The register repair of `+0xa4` is this slice's.
- Edit `AGENTS.md`, stage or commit.

**Decided (2026-12-23, user):** approved with every Ask First recommendation above. The rest as in 1.9j5a's decision.

**Decided (2026-12-28, user):** the HG2D register checks stay strict. An equal value inside retail's image on both sides is accepted at five spots only, each tied to its suite: `+0x78` eax (`gouraud`), `+0xb4` ecx, `+0xb8` ecx and edx, `+0xb0` eax (`textures`). Each use is printed, and a spot unused in the whole run fails it.
**Decided (2026-12-28, user):** PANELS `+0x6c`'s leftovers of the 37 variable callbacks, and the same callbacks behind `+0x64`'s rows, are value rows of 1.9j5c, counted and printed as not compared.

**Decided (2027-01-01, user):** `controlsdiff` accepts an `ecx` inside retail's image that is equal on both sides at one named spot only, CONTROLS Linkage +0x44, done like the five HG2D spots: each use is counted and printed, and a full run that never uses it fails. Every other register and slot stays strict, and an unequal `ecx` at +0x44 still fails.

**Decided (2027-01-01, user):** `panelsdiff` compares `memmove` copies to or from pixel buffers byte for byte, as the installed-gauge build already did. Every other copy keeps the pointer normalisation.
</frozen-after-approval>

## Repairs

**K** = a plain `FS98_KEEP_*` line. **L** = an adapter with captured values. `lost` = calls where retail kept the register and ours did not, in two runs with opposite seeds. *Value* = a wrong value, not a loss (`inventory-j5c.md`).

### Checkpoint 1

| slot | CD | confirmed by | retail leaves | change |
| --- | --- | --- | --- | --- |
| NUMERIC `18` | `20873adc` | probe: edx lost for formats `5 8 9 d 10 11 18 35` | by format, table `20873980`. Those eight keep edx. ecx is kept by most, but `3 a f` and others write it, and our `FS98_KEEP_ECX` then restores it wrongly | L in place of `FS98_KEEP_ECX`, `numeric.c:511`, `:1872` |
| NUMERIC `1c`, `20` | `208711c4` `208711e1` | probe: edx 236 of 243 for `1c`. `20`, new, runs the same routine (`208711ff`): reading | ecx kept. edx kept but for seven formats: `1a 1b`, the value once it is in range (`20871d8b`, `20871dfc`); `3e 3f`, the value or its limit check (`20872cac`, `20872cc0`); `4b 4c 4d`, the degrees (`20872e6a`, `20872efc`, `20872f9f`) or, after the divide, its remainder. Their early errors keep edx | L in place of `FS98_KEEP_ECX`, `:1448`, `:1847`, `:1873-1874` |
| HG2D `b8` | `2078fdf0` | probe: eax, out of range. The rest: reading | the table below | L, `hg2d.c:146`, `:365`; the last pixel from the loop of `texture_remap`, `:41` |
| HG2D `b0`, new | `2078fd60` | probe: eax | out of range: all kept. Else as ours | L, `:119`, `:363` |
| HG2D `18`, new | `20731057` | probe: eax | palette unchanged (`[207956c0]` 0): all kept. Else the device path: eax by its last step; its ecx and edx are 1.9j5c's `5c` | L, `:284` |
| HG2D `b4` | `2078fdd5` | value | in range: ecx = the new flag word. Out of range: kept | L in place of the keep line, `:136`, `:364` |
| PANELS `44` | `10001610` | probe | ecx, edx kept; eax = the argument, null included | K ECX_EDX, `panels.c:466`, `:6425` |
| PANELS `6c` | `10001a50` | old flight logs, 1544 of 1544 edx; null: probe | the table below | L, `:636`, `:6435` |
| PANELS `9c` | `10008920` | eax, ecx, run and probe | empty list: all kept. Found: edx = the node's `+4`, eax = its `+8`, ecx as host `+0x2bc` left it. Not found: all as the last host `+0x2bc` left them | L, `:3464` |
| PANELS `60 64 70 74 78 7c`, new | `10001970` `100019b0` `10001a80` `10001ac0` `10001b10` `10001b60` | probe: eax, null element; edx on `70` (kinds 2, 4) and `74` (0, 3, 4, 7, 9) | the table below | L, `:572-690`, `:6432-6437` |
| UTIL `8c` | `208e1df6` | own test: ecx 648, edx 864 | both kept for every kind tried (all but 4, 8 and above 8); the kinds save what they use | K ECX_EDX if the other kinds do the same, else L; `util_exchange.c:282`, `util.c:155` |
| UTIL `90` | `208e2444` | own test: eax 216, ecx 648, edx 864 | both kept; eax kept for an empty list, else the last kind's | L, `util_exchange.c:412`, `util.c:156` |
| UTIL `98`, new | `208e2ed0` | probe: ecx, edx | two null names and no list: both kept. Else as the last host call left them, or ecx = the word at `208e57e0` (`208e31eb`) | L, `util_files.c:189` |
| UTIL `04` | `208e3ab8` | value | eax as host `+0x38` left it | L, `util_math.c:1163` |
| UTIL `94` | `208e2b69` | value | ecx = the first argument, edx = the stored buffer (`208e2b73`) | L, `util_files.c:81` |
| UTIL `a8` | `208e3390` | value | ecx = the new alert's record; edx as host `+0x110` left it | L, `util_alert.c:155` |

**HG2D `+0xb8`.** The two bits are the second argument's, not the flag word's.

| path | eax | ecx | edx |
| --- | --- | --- | --- |
| handle out of range | kept | kept | kept |
| bits 0 and 1 clear | high 24 bits kept, al = the argument's low byte | kept | the flags without bit 16 |
| bit 0 only | the same | the new flag word | the flags without bit 16 |
| bit 1 | the pixel buffer | the new flag word | the last pixel after remapping (`2078fc0f`) |

**PANELS' tree walkers.** `+0x28` of an element points to its child array, ended by a 0. Three cases differ: **no array** (`+0x28` is 0), **an empty array** (its first entry is 0), and **children**.

| slot | null element | no array | empty array | children |
| --- | --- | --- | --- | --- |
| `60 64 6c 70` | all kept | as the element's own routine left them | the same, but eax 0 | eax 0; ecx, edx as the last child's walk left them |
| `74` | all kept | state 4: as the drawing left them, whatever the array. State 3: eax 3, ecx, edx as the state routine left them. Else as the drawing | state 3 also: eax 0 (`10001aec`) | eax 0; ecx, edx the last child's |
| `78 7c` | all kept | as the element's own routine, which runs last, left them | the same | the same |

- A child is walked by the same routine, so its row applies to it in turn.
- A kind above 7: `64`: eax = the element, ecx = the argument, edx = the kind. The others: eax = the element, ecx = the kind, edx kept.
- `+0x54` calls `78`'s walker through `10001b50`, which loads eax first. Null leaves eax 0 there, as ours does. It must stay so.

**The state routine `10009090`** (in `6c`, `70`, `74`) never writes edx. No records: eax 0, ecx = the pointer. Else ecx = the record it stopped at, or the end of the list; eax 4, the record's `+4`, or 0.

**The element's own routines, read on the CD:**

| slot, kind | leaves |
| --- | --- |
| `60`, all | al = the element's mode byte `+0x34`; the rest of eax 0, or the list pointer's if the list has no first record. If mode bit 1 is set, eax = GLOBAL. ecx 1. edx = GLOBAL if mode bit 0 is set; else what the last failure record left: GLOBAL + its field for the even types 2 to 18; the odd ones do not touch it |
| `6c`: 0, 7 | nothing changed: ecx = the kind, eax = the element |
| `6c`: 2 to 6 | state 1 or 4: eax, ecx as the state routine, edx kept. Else as the value reader `10008980` or the element's callback left ecx and edx; eax = the callback pointer (0) or the callback's |
| `6c`: 1 | the same early exits; the rest of `1000a470` is not read |
| `70`: 0, 3, 5 | state 4: as `10005fb0` left them. Else eax = the new flags; ecx, edx as `100060d0` left them |
| `70`: 4 | the same for each of its parts, but in state 4 eax = the number of parts; without parts eax = the flags, ecx = the state routine's, edx = kept |
| `70`: 1, 6 | eax = the new flags; ecx, edx as HG2D `+0xac` left them |
| `70`: 2 | eax = the new flags; ecx = the state routine's; edx kept |
| `70`: 7 | eax = the element, ecx 7, edx = the argument |
| `78`: 0 to 6 | drawn: as host `+0x88` left them. Else eax = the new flags, edx kept, and ecx 0 (not hidden before, or no picture) or `80000000` (flag bit 1 clear) |
| `7c`: 0, 3, 5 | as the last host `+0x1b8` left them, eax 0 if the optional picture is missing |
| `7c`: 1, 4, 6 | as the last host `+0x1b8` left them |
| `7c`: 2 | as the last release left them; path by path from `1000b630` |
| `78`, `7c`: 7 | nothing changed: eax = the element, ecx 7 |

For `70`, the argument passes through ecx for kinds 0, 2, 4, 6 and through edx for 1, 3, 5, 7 before the routine starts, so "kept" above means kept from there.

**Not read, because long** (first task of checkpoint 1, before any code): `64`'s seven install routines (`10009e70 1000a170 1000ae40 1000b770 1000bbf0 1000c130 1000c720`); `74`'s seven drawing routines (`10009f80 1000a790 1000b280 1000b9a0 1000be10 1000c460 1000cda0`); `6c` kind 1 (`1000a470`); the value reader `10008980`; the pixel loops `10005fb0` and `100060d0`, whose leftovers are likely scrap; `7c` kind 2 (`1000b630`).

- **Against the inventory:** all 18 confirmed; the ten new ones are not in it.
- **Still to read, case by case:** MAIN `20` and `a8`, NUMERIC `18`'s formats, UTIL `98`'s host calls.

### NUMERIC `+0x18` by format (read 2026-12-27 for Story 1.9j5b1)

`format` without bit 16 is the id. A null `output` means the module's buffer. In each row the register not named is kept.

| Id | `eax` | `ecx` | `edx` |
|---|---|---|---|
| `51` and above | 0 | kept | kept |
| `05 08 09 0d 10 11 18 35` (empty routine) | output | kept | kept |
| `03 0a 0f 16 17 1d 1e 26 27 39 3a 3c 3d 41`-`4a 4e 4f 50` (signed) | output | low byte the sign put in the first byte (`2087445b`, `20874469`) | digit loop's scrap |
| `14 15` with HOST fractional minutes (`[2087619c]`) on | output | as HOST `+0x2b8` left | as HOST `+0x2b8` left |
| `14 15` with it off | output | 0 (the loops in `2087447c` count down) | digit loop's scrap |
| every other id | output | kept | digit loop's scrap |
| bit 16 set (every id below `51`) | output | the output's first byte past a sign (`208745ee`) | as above (`208745ee` moves it only when it strips) |

The scrap is not reproduced and not compared (`numericdiff`'s `numeric_scrap`).

### PANELS, the routines not read (read 2026-12-28 for Story 1.9j5b1)

A static reading of the CD's PANELS.DLL; no run yet. **host** = as that host call left them. **scrap** = not reproduced, not compared.
`[x]` is a field of the element. **ftol** = the high half of the last MSVCRT `_ftol` (the sign of its result): an import's leftover.
The dispatchers enter a routine with `eax` = the element; `+0x40` with `ecx` = the argument and `edx` = the kind, the others with `ecx` = the kind.

**`64`, install, by the element's kind**

| kind, routine | path | `eax` | `ecx` | `edx` |
|---|---|---|---|---|
| 0 `10009e70` | `[24]` not 0 | `[24]` | the argument | 0 |
| 0 | flag bit 1 set | `[30]` | host `+0x1b4` | host `+0x1b4` |
| 0 | bit 1 clear | `[30]` | as the bitmap loader `100091a0` | as `100091a0` |
| 1 `1000a170` | every | `[84]` | `[88]` | as `1000a470` (below) |
| 2 `1000ae40` | host `+0x20c` fails (`[b8]` 0) | host | host | host |
| 2 | bit 1 set | host `+0x1b4` | host | host |
| 2 | bit 1 clear | 0 | `e+0xc8` | the surface's last row pointer (`10007300`: bits + rows * stride) |
| 3 `1000b770` | every | `[30]` | gauge `+0x48` | ftol |
| 4 `1000bbf0` | `[70]` 0 | 0 | the argument | 4 |
| 4 | host `+0x20c` fails | host | host | host |
| 4 | else | `[30]` | as `100088b0` on `e+0x3c` | as `100088b0` |
| 5 `1000c130` | bit 1 set | host `+0x1b4` | host | host |
| 5 | bit 1 clear | `[30]` | 0 | `[98] != [90]`: the images' height difference. Else `[64] != [5c]`: the second image's `+4`. Else as `100088b0` on `e+0x70` |
| 6 `1000c720` | bit 1 set | `[30]` | host `+0x1b4` | host `+0x1b4` |
| 6 | bit 1 clear | `[30]` | `[108]` | `[104]` |
| 7 `1000d330` | every | the element | the argument | 7 |

`100091a0` leaves what its last host `+0x1b4` call left, unless the surface's first word is 1: then the pixel converters' registers (scrap),
or host `+0x1b4`'s where `10005660` gave up on a failure.

**`74`, the drawing routines**

| kind, routine | path | `eax` | `ecx` | `edx` |
|---|---|---|---|---|
| 0 to 6 | flags `40000000` and `80000000` set | as walker `78` (`10001b10`) | as `78` | as `78` |
| 0 to 6 | drawn | host `+0x88` | host | host |
| 0 `10009f80` | `40000000` only | flags | 0 | kept |
| 0 | `[40]` 0, or flag `80000000` set | flags | `[40]` | kept |
| 1 `1000a790` | `[bc]` 0 | 0 | gauge `+0x34` | gauge `+0x38` |
| 1 | `40000000` only | flags | gauge `+0x34` | gauge `+0x38` |
| 1 | not moved | `[98]` | `[94]` | ftol (in `10009460`) |
| 2 `1000b280` | `40000000` only | the element | 2 | kept |
| 2 | not changed (two exits) | scrap (FPU status) | 3 | `e+0xa8` |
| 3 `1000b9a0` | `40000000` only | the element | 3 | kept |
| 3 | `[94]` 0 | 0 | 3 | kept |
| 3 | not moved | `[c]` | `[18]` | `[1c]` |
| 4 `1000be10` | `[7c]` 0 | the element | 4 | kept |
| 4 | hidden or index -1, not drawn before | the index source | 0 or 1 | flags |
| 4 | same frame | `[74]` | 1 (stepping) or 0 | flags |
| 4 | the frame has no image | `[74]` * 16 | 0 | flags |
| 5 `1000c460` | `40000000` only | the element | 5 | kept |
| 5 | not moved | ftol of `[7c]` | `[1c]` | ftol |
| 6 `1000cda0` | `40000000` only | flags | 6 | kept |
| 6 | not moved | the new y (`[c8]`) | the new x | the new y |
| 7 `10009f20` | every | the element | 7 | kept |

**`6c` kind 1, `1000a470`** (also run by install kind 1)

| path | `eax` | `ecx` | `edx` |
|---|---|---|---|
| failure state 4 or 1 | the state | the state routine's | kept |
| needle still slewing (`[78]` > 0, flag `80000000`, difference above it) | scrap (FPU status) | `[80]`, or as callback `[60]` | scrap |
| within `[78]` of the shown value | `[88]` | as above | `[84]` |
| callback `[64]` | callback | callback | callback |
| else | `[84]` | `[88]` | as callback `[60]`; without it, callback `[5c]`'s or `[48]`; with a needle table `[70]` and neither, scrap |

**The value reader `10008980`** (`eax` = the variable at every built-in exit)

A variable with a callback in the table (`1000f614 + 16 * id`, 37 ids, all PANELS routines) leaves the callback's registers. **Those 37 routines are not read.**
With a null pointer `[4]` it leaves `100088b0`'s. Else, by the type `[8]`, with `p` = `[4]`:

| types | `ecx` | `edx` |
|---|---|---|
| 0, 1, 6, 0x11, 0x14, 0x16, 0x1e-0x20, 0x22 and above 0x26 | `p` | 0 |
| 2, 4, 5 | `p` | the byte at `p` |
| 3, 9, 0x0b | the value, sign-extended | 0 |
| 7, 8, 0x0a, 0x0c-0x10, 0x1c, 0x1d | `p` | the word at `p` (`p+2` for 0x1c, 0x1d) |
| 0x12, 0x13, 0x15, 0x18, 0x19, 0x24 | the dword at `p` | 0 |
| 0x17, 0x23, 0x26 | `p` | the dword at `p` |
| 0x1a, 0x1b | the dword at `p+4` | 0 |
| 0x21 | the dword at `p+4` | the dword at `p` |
| 0x25 | `p` | 0 |

**`100088b0`**: type 0: `ecx` 0, `edx` as entered. A callback id: the callback's. A null link: `ecx` = id * 16, `edx` 0. Else `ecx` = `[8]`, `edx` = `[4]`.

**`7c` kind 2, `1000b630`**: every call it makes is conditional. The registers are those of the last call made (`100073e0`, host `+0x1b8`,
the GDI imports, host `+0x214`), overwritten by the later loads of the path: `eax` = `[b8]` (0) when host `+0x214` is not called;
`ecx` = `[dc]` from `1000b69b` until the next call. `edx` = the host pointer before `+0x214`.

**The pixel loops**: `10005fb0` leaves `eax` 0 after its loop and pointers into the bitmaps in `ecx`, `edx` (scrap); without both images
`eax` 0 and `ecx`, `edx` as entered. `100060d0` by surface type: copy and convert loops, scrap.

### Checkpoint 2, MAIN

| slot | CD | lost | retail leaves | change |
| --- | --- | --- | --- | --- |
| `20` | `207eb090` | ecx 37, edx 85 | by command, about 60 cases. Many end in one import: its leftovers. Several load GLOBAL or the host into one register | L, `main_commands.inc:90` |
| `54` | `207f6cc0` | edx 17110 | edx kept. ecx kept on -1, else the argument | L, `main_records.inc:36` |
| `60` | `207f6e50` | ecx 107 | nothing to write: edx = `.data+0x975c`; ecx kept if that is 0, else 0. Else what host `+0x1b0` left; edx = the count if a pointer was given | L, `:121` |
| `70` | `207fa507` | all 427 | all kept (MAIN-8) | K ALL, `main_nav.inc:95` |
| `78` | `207fac94` | ecx, edx 252 | both kept | K ECX_EDX, `:124` |
| `84` | `207f7100` | edx 148 | ecx kept always. edx kept until the slot's address is worked out (`207f7123`) or the host is loaded (`207f71d8`) | L, `:237` |
| `94` | `207e8140` | ecx 71 | both kept unless a texture loads; then both as the loader's last call left them | L in place of `FS98_KEEP_EDX`, `main_clouds.inc:543`, `main.c:184` |
| `98` | `207e7f59` | eax, edx 68 | kind 0 with GLOBAL `+0xdce` set: all kept. Kinds 1, 2, 3 and above: what G3D `+0x24` left | L, `main_clouds.inc:399` |
| `a4` | `207f7ddf` | ecx, edx: probe | both kept; eax: high half kept, ax = the hour's digits | L, `main_season.inc:147` |
| `a8` | `207e7450` | eax 174, ecx 81, edx 131 | the four early ways out keep all. Else what the last UTIL call left; ecx 0 after the last loop | L, `main_spot.inc:252` |

From the 1.9j5b1 review (2026-12-28), for this checkpoint: HG2D `+0xb8` now answers the caller's `eax` on an invalid handle, as retail does.
Retail's MAIN enters it with the Linkage address in `eax`; ours (`src/main/main_natives.inc`, `CALL(HG2D, 0xb8, f2)`, the end of the function
that clears `0x20803490`) enters it with a texture handle and keeps the answer. Make that call pass the Linkage address.

## Code Map

- **Model:** `src/fe/fe.c` of 1.9j2: `LEFT`, `LEFT_IN`, `LEFT_OUT`, `call0`, `call1`. Copy the few lines a module needs; `keep.h` stays as it is.
- **Linkage rows:** `main.c:200 213 216 220 222 228 232 233 236 237`; `numeric.c:1895-1896`; `hg2d.c:365`; `panels.c:6425-6437`; `util.c:155-156`.
- **UTIL rows** in `keep_entries.txt` also name the binding file and the slot.
- **Probes to start from:** `/media/steve/Data/openfs98/p19j5/probe.c`, `probe2.c`, `probe3.c`; `/media/steve/Data/openfs98/p19j34/inv2/utilx.c`.
- **Harnesses:** `tools/difftest/{main,panels,util,hg2d,controls,numeric,sim1r,simsui}diff.c`.

| entries no harness calls through Linkage | needs |
| --- | --- |
| PANELS `1c 20 24 3c 40 48 4c 50 58 78 7c a4 a8 44` | a directed call each; the harness reaches the code by address |
| MAIN `74 a4` | the same, in the season and clock suites |
| UTIL `08 94 98 9c a0 a4 a8 ac` | calls into the installed DLL |
| HG2D `58 60 6c`, SIM1 `1c`, NUMERIC `08 20` | the wrapper at the calls that exist; NUMERIC also needs the DLL |
| GLOBAL `08`, SIMSUI init and deinit | one call each |
| HG2D `28 a4`, CONTROLS `08 1c 20 3c 44` | compared in part today; ecx, edx (HG2D) and ebp, eax, ecx, edx (CONTROLS) are missing |

## Shared files

| file | how the two slices meet |
| --- | --- |
| `tools/keep_entries.txt` | rows are grouped by source file, so the hunks are apart. The second to land runs the lint again |
| `tools/difftest/regslots.h` | 1.9j4 leaves it complete (`for-j4.md`). If a run at full counts still needs a change, it lands first, by itself |
| `include/fs98/keep.h` | neither edits it |
| `tools/difftest/maindiff.c` | 1.9j5a's checkpoint 1 removes the two stubs. This slice's checkpoint 2 starts after that has landed |
| `src/main/main.c` | 1.9j5a changes two comments at `:342` and `:349`; this slice the table and the entries at `:181-190` |
| `tools/main_breaks.py` | 1.9j5a1 retargets `season-call` and adds three rows; this slice's checkpoint 2 adds 21 after that |
| `cmake/steps/difftests.cmake` and the break targets | each slice adds its own recipes and runner; merge by hand |
| `docs/open-differences.md`, `docs/tools.md`, `docs/retail-bugs.md`, `epics.md`, `deferred-work.md` | one block or row for each module; the second to land merges by hand |

## Mutation Manifest

| ids | harness |
| --- | --- |
| `format-edx`, `format-ecx`, `parse-edx`, `internal-edx`, `parse-value-edx` | `numericdiff`, with the DLL |
| `texture-ecx`, `texture-ecx-set`, `texture-edx`, `texture-eax`, `texture-eax-byte`, `texture-pixel`, `destroy-eax`, `palette-eax`, `pixels-ecx` | `hg2ddiff` |
| `unmark-edx`, `walk-null-eax`, `walk-edx`, `find-empty-eax`, `find-empty-ecx`, `find-edx`, `failures-null-eax`, `operate-edx`, `redraw-edx`, `walk-array-eax`, `walk-emptyarray-eax`, `failures-mode-eax`, `show-hidden-ecx`, `install-unknown-ecx`, `state-stop-edx`, `root-ecx` | `panelsdiff` |
| `put-ecx`, `put-edx`, `get-empty-eax`, `get-ecx`, `get-edx`, `catalogue-null-edx`, `init-eax`, `tree-ecx`, `alert-ecx` | `utildiff`, with the DLL |
| `command-ecx`, `command-edx`, `command-capture`, `current-edx`, `current-ecx`, `write-ecx`, `write-edx-count` | `maindiff` `commands`, `records` |
| `bearing-eax`, `bearing-ecx`, `bearing-edx`, `readout-ecx`, `alloc-edx`, `alloc-ecx` | `maindiff`, the suites that reach them |
| `textures-ecx`, `clouds-eax`, `clouds-edx`, `clock-ecx`, `clock-eax-high`, `spot-early-eax`, `spot-early-edx`, `spot-ecx` | `maindiff`, the same |

60 rows: 39 for checkpoint 1, 21 for MAIN. Each alters the one register it names. A row that must lose a register does it in a small asm shim, since the compiler might restore it.

## Tasks & Acceptance

**Checkpoint 1 (1.9j5b1):**
- [x] Wrap PANELS, UTIL, HG2D, NUMERIC, CONTROLS, SIM1, GLOBAL and SIMSUI. 
- [x] **First, before code: read to every exit** the PANELS routines named as not read, and NUMERIC `18`'s formats. Their rows go into the tables above. A leftover that is a loop's scrap is listed as such.
- [x] **Before any repair, this checkpoint pins its modules' part of two lists,** made on the unchanged DLLs at the full counts. The files are shared by all slices of 1.9j5: `tools/regs_lost.txt` (retail keeps the register, ours does not) and `tools/regs_values.txt` (retail leaves a definite value, ours another). Each row has module, slot, register and **the slice that owns it.**
  - A checkpoint may add rows for its own modules only, and removes rows it owns only. When it ends, it owns no row any more; every other row is as before, and still fails as listed.
  - A run fails if a slot differs without a row, or has a row and does not differ.
  - One more difference that the full counts show gets a row: a loss by Ask First 5, a value for 1.9j5c, and is reported by name.
  - 1.9j5c's slices retire their own rows. At the final gate both files hold no row.
- [x] **The import stubs** leave seeded ecx and edx, the same on both sides, as 1.9j5a's checkpoint 1 describes; whichever slice comes first makes the helper.
- [x] **Verify the slots that depend on the stubs** (`inventory-j5c.md`): CONTROLS `04 08 1c 20 24 40 44 48 50 54` and PANELS `04 18 84 90`. One that still differs gets a value row for 1.9j5c.
- [x] The 22 repairs: 18 losses and four values. The directed calls of the table above.
- [x] Break rows: PANELS and HG2D in their own runners; NUMERIC and UTIL in one small new one, `tools/library_regs_breaks.py`.

**Checkpoint 2 (1.9j5b2):**
- [ ] `maindiff`: every suite behind the wrapper; `natives` with the thunk at the call; `+0x74` and `+0xa4` called through Linkage directly, with seeds. Since 1.9j5a1 nothing in MAIN calls them that way, so the season and clock suites alone do not test their adapters.
- [ ] MAIN's part of the two lists, and its slots that depend on the stubs: `08 18 50 5c 68 6c c4`. First read `20`'s and `a8`'s exits.
- [ ] MAIN's 10 repairs, and their rows in `main_breaks.py`.

**Both:**
- [ ] Docs: `open-differences.md` (every entry of the nine modules: called by the flights or compared by which harness; each path without a definite value), `modules/*.md` (`hg2d.md`: `+0xb8` eax is repaired), `retail-bugs.md` MAIN-8 (now reproduced in the retail build), `tools.md`, `epics.md` (the host's 194 services are outside the condition).

**1.9j5c's slots in these modules, with their rows in `regs_values.txt`:** MAIN `04 1c 24 28 40 58 80 88 8c 90 a0 ac b0 c0`; CONTROLS `4c 58 5c`; PANELS `5c 80 94`; HG2D `5c 6c 70 9c a0 a4 a8 ac bc`. 29 slots. And the ecx and edx of HG2D `18` on its device path, which is `5c`'s code. HG2D's are a reading; 16 more, mostly drawing, are open until c4 has read them: `24 28 40 48 4c 50 54 58 60 64 68 74 78 7c 80 84`. They get rows only when a run shows a difference.

**Acceptance Criteria:**
- **Difftests** keep the full counts of `docs/tools.md`, 0 differ, registers included but for the 29 slots above.
- **Coverage:** for each of the 209 slots of MAIN, PANELS, UTIL, HG2D, CONTROLS, NUMERIC, SIM1 and GLOBAL, and SIMSUI's two, calls tried, returned and unwound balance and are equal on both sides. Each path of the tables has a non-zero count, or its row in `open-differences.md` says why not.
- **Breaks:** all 60 rows caught; the runners' older rows keep their documented result.
- **Register check:** the default `tools/reg_contracts.sh` still exits 0, once 1.9j5a's checkpoint 1 is in the tree. Before that it exits 1 on 1.9j5a's five rows and on nothing else.
- **Flights:** all 74 match. One run may serve 1.9j5a and 1.9j5b together, after the second lands.
- **ABI off:** with an empty `retail_abi.h` the five modules compile and each slot holds the plain function.
- **Identity** under the masks, and **lints**: keep entries, arena, retail bugs, divides, break verdicts, break selectors, build wiring.

## Results of checkpoint 1, 1.9j5b1 (2027-01-02)

- **Difftests:** `controlsdiff` 20000, `panelsdiff` 3000, `hg2ddiff` 59 suites, `numericdiff`, `utildiff` (also portable), `simsuidiff` 444 operations and SIM1's entries: 0 differ, registers included. The CONTROLS `+0x44` spot was used 4 times.
- **Breaks:** the new `panels_breaks.py --registers` 21 of 21, `library_regs_breaks.py` 16 of 16, HG2D's new rows 10 of 10. CONTROLS 84 caught, 3 equivalent. PANELS' older rows and default sample have no new miss; `e_b1a0:4658:ne10` timed out in the full run and was caught when run again.
- **Register check:** exit 1 in the full run, only because one game of FLIGHTS' `NEWYORK` was killed from outside after its last pass (cause not found), so that flight had no verdict. Every other module passed; FLIGHTS run again alone on all four flights exits 0.
- **Flights:** 73 of 74 match. `KENNEDY` differs by the known effect of the test directory's name: in five directories the DLLs before and after this checkpoint gave the same frames (`docs/open-differences.md`). `main-dialogs` and `flights-play` pass.
- **Identity:** only CONTROLS, PANELS, HG2D, NUMERIC and UTIL differ from main, and they equal the tested ones. Lints pass.
- **Review (Sonnet):** two rounds; the second passed. Two notes are in `deferred-work.md`.

## Closing Story 1.9

This slice does not close it. **The final gate belongs to the last slice, 1.9j3, on the final tree:** all difftests, all 74 flights, the register check at 900 passes, and all lints, after the last change of Story 1.9 has landed, with no row left in the two register lists. 1.9j5c lands before that. The runs here do not replace it.

The written values of FE, CHAIN and WINDOW have not been sorted yet: 1.9j5c's first slice, c1, owns them. G3D's belong to 1.9g2ab2.

## Verification

Wine runs with a private `WINEPREFIX`; flights and the register check under the game lock.

| command | expected |
| --- | --- |
| `python3 -B tools/check_keep_entries.py` | exit 0 |
| `tools/ofs utildiff-run`; `tools/ofs utildiff-portable`; `tools/ofs numericdiff-run` | 6452880 comparisons, 0 mismatches; the same; 505440 and 40338, 0 mismatches; and the new calls into the DLLs |
| `tools/ofs panelsdiff-run N=3000` | 3000 scenarios, 0 differ |
| `tools/ofs hg2ddiff-run` | 59 suite summaries, 0 differ |
| `tools/ofs controlsdiff-run`; `tools/ofs sim1rdiff-run`; `tools/ofs simsuidiff-run N=2000` | 20000 scenarios; 186 operations; 444 operations; 0 differ each |
| `tools/ofs maindiff-run SUITE=...`, every suite | 20000 scenarios each, 0 differ |
| `python3 -B tools/library_regs_breaks.py`; `tools/ofs main-breaks`; the new rows of `panels_breaks.py` and `hg2d_breaks.py` | 39 and 21 new rows caught |
| `tools/reg_contracts.sh` | exit 0 (see above) |
| the 74 flights (`tools/frames_many.sh`) | 74 match |

- **Size, estimated:** checkpoint 1 about 270 lines of source and 600 of tests; checkpoint 2 about 150 and 200. Checkpoint 1 is the uncertain one: eight element kinds in seven walkers, and library DLLs that no harness calls today. `hg2ddiff-run` alone takes 5.5 hours. The time for all of MAIN's suites was not measured.
- **Known limits.** The caller survey is a hint, not a proof: it looks at ecx and edx only, stops at the next call or return, and leaves out add-ons. With our own host, captured leftovers are our host's.
