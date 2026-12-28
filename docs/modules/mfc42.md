# MFC42.DLL

The CD's `mfc42.dll` (sha256 `59557efa9a9864d0a46fa41db45bd1ab9e4277a9e4d036f4184325a9a44cbff3`, 941,840 bytes, version 4.21,
base `5f400000`) is Microsoft's class library. FS98 imports 240 of its ordinals. Epic 2 replaces it slice by slice. **Story 2.1
(2026-12-22)** put a DLL of ours in its place that forwards every one of the 240 to the CD's copy. **Story 2.3a (2026-12-26)**
made 28 of them ours: CString, `new` and `delete`, and `CRect::NormalizeRect()`.
**Story 2.3b (2026-12-26)** added 12: `CObject`'s class test, `CObArray`, `CUIntArray` and `CException`.
**Story 2.4a (2026-12-26)** added #1168 and the internal functions behind it: thread-local storage, the locks and MFC's three states.
**Story 2.4b (2026-12-27)** added 21: extension DLLs, `CCmdTarget` and its command dispatch, and `AfxMessageBox`.
**Story 2.4c (2026-12-27)** added 14: `CWinApp`, `AfxWinMain` with start-up and exit, and the message-filter hook.

## The DLL

`src/platform/mfc/`, built as `bin/MFC42.DLL`; `bin/mfc42/count/MFC42.DLL` is the same with call counts (`-DFS98MFC_COUNT`).

- **Exports:** the 240 ordinals, by number only. Those of an unfinished slice are each a PE forward: `fwd540 = "MFC42CD.#540" @540 NONAME`. The loader writes the CD
  copy's own address into FS98's import slot. No code of ours runs on a call, and an address FS98 stores or compares does not change.
  Call thunks could not do this for the nine data exports.
- **Imports:** #1168 from `MFC42CD.DLL`, so that the CD's copy starts before ours and stops after it, #567 (`CWnd`'s constructor, until 2.5a) and #2864 (`CWnd::FromHandle`, until 2.5a), MSVCRT's `terminate` (by a `.def` of the build, mingw's library lacks it), and what the CD's own bodies
  call in MSVCRT, KERNEL32 and USER32. `tools/check_mfc42.py` holds the list.
- **No state of its own:** no MFC state, no resources, no heap, no empty string. Base `5f300000`, no dynamic base; the CD's copy keeps
  `5f400000`. The sources hold nothing of Microsoft's.
- **Names in the game:** ours is `mfc42.dll`, in that spelling, and the CD's is `MFC42CD.DLL` beside it. On Linux `MFC42.DLL` would be a
  second file.
- **Install and revert replace only what they know:** `mfc42.dll` and its backup `mfc42.dll.orig` must be plain files, and either the CD's DLL
  or a build of ours that install put there. Anything else, such as a newer MFC42 of the user's, is named and left alone, and nothing is
  changed. Each build of ours has its own sha256, so install notes it in `mfc42.dll.openfs98-sha256` beside the DLL, under a heading line; revert removes the note. A file of that name that is not exactly such a note is refused.
  Install also runs `tools/check_mfc42.py` on `bin/MFC42.DLL` first. It refuses ours without `MFC42CD.DLL` beside it; revert repairs that.
- **A slice** replaces the `.def` row of an ordinal with its own function. The number stays. Without `FS98_RETAIL_ABI` the rows are
  forwards again and the new bodies only compile.
- **A limit:** calls inside the CD's copy, virtual calls and callbacks do not pass through our DLL. In the game a replaced ordinal runs only
  when FS98 itself calls it.

**Checks:** `tools/check_mfc42.py` (the built DLL against the ten binaries, the CD's exports and the table below), `tools/ofs mfc42fwd-run`
(the addresses, imports, a string, a window and a throw at work under wine), `tools/check_mfc42_install.py` (install and revert). `tools/mfc42_sides.py` gives each side of an in-game
comparison its MFC42 and reads from wine's loader log which one ran: [tools.md](../tools.md).

## The finished slices

**2.3a.** One body for each ordinal, `fs98mfc_<ordinal>_<name>` (`mfc_cstring.c`, `mfc_memory.c`), with an export adapter in
`mfc_exports.c` under `FS98_RETAIL_ABI`. A string made by the CD's copy is ours to change and destroy, and the reverse, so five things
are the CD's: MSVCRT's `malloc` and `free`; the empty string, by its address; the CD's locks and module state; no exception of ours
(#823 asks the module-thread state for the new handler and calls it); and no storage of ours. The calls to MSVCRT and KERNEL32 are made
through imports, in the CD's order.

- **The private table** (`mfc_private.h`): the addresses in `MFC42CD.DLL` that our bodies use, each with the slice that replaces it. It
  is used only when the loaded file has the CD's sha256 (else `DllMain` fails). A function row whose slice is done fails
  `tools/check_mfc42.py`.
- **Cleanup:** only #2817's temporary needs one (`world_unwind.h`); the others could only destroy an empty string, and their code says so.
- **Kept retail bugs:** MFC-1 and MFC-2 in [retail-bugs.md](../retail-bugs.md).
- **Reach in the game:** `FS98MFC_REACH` names a new file, and the count build writes a header line there at start and then a line at
  each ordinal's first call. `tools/main_dialogs.sh` and `tools/flights_play.sh` place it with `FS98MFC_DLL=bin/mfc42/count/MFC42.DLL`
  and set the path for each of our runs. Without the variable the calls are only counted in memory.

**Ordinals the game drivers never ran:** 2.3a's #924, #940, #2614, #2764, #2817 and #2818, and 2.3b's #350, #3663 and
#5651 (main-dialogs and flights-play with the count build, 2026-12-26). `mfcdiff` alone covers them; the other 32, 2.4a's #1168 among them, ran in the game. Of 2.4b's 21
only #266, #342, #1182 and #1253 ran there (2026-12-27); #1200, #2976, #2982, #2985, #3079, #3081, #3136, #3147, #3259, #3262, #3825,
#3830, #3831, #4080, #4424, #4465 and #4622 did not, so `mfcdiff` alone covers them. Of 2.4c's 14, #561, #815, #1576, #2725, #3346 and
#3922 ran there (2026-12-27); #1089, #2396, #2554, #3738, #4486, #5199, #5731 and #6375 did not, so `mfcdiff` alone covers them.

**2.3b.** `mfc_object.c`, `mfc_array.c` and `mfc_exception.c`: the 12 ordinals and the 20 internal functions of
[inventory-2-3.md](../implementation/inventory-2-3.md), which the CD's vtables and class records reach (the other 8 rows there are
unwind code, part of their functions' bodies). One without a CD ordinal is named by its offset (`fs98mfc_219d7_delete_object`).
The vtables and class records that the code writes and returns are the CD's, as storage rows of the private table (2.8a removes them).
#1168 and #1200 are ordinals of the 240 and are imported.

- **Virtual calls stay virtual:** #4083 calls the object's slot 0 and each record's base getter, #5651 the slot `+0x14`, #1199 the
  application's slot `+0x94` (module state `+4`). SIMSUI's vtables hold import thunks to #3663 and #5651, so virtual calls on those
  objects land in ours.
- **SetSize** grows by the given step, or by an eighth of the size held to 4..0x400. No index is checked. A failed allocation throws
  from #823 with the array unchanged, but for a given grow-by, which is stored first (`5f45c9b7`, `5f45d19e`).
- **Cleanup:** #1199's, for the loaded text across the message box (`world_unwind.h`). The destructors' cover a `free` alone and
  #2225's a constructor that cannot throw; the code says so.

**2.4a.** `mfc_tls.c` (thread-local storage, the 17 locks, #3030 and #3028) and `mfc_state.c` (the module, thread and module-thread
states, their constructors, factories and destructors, and the collections they hold): #1168 and the 87 internal functions of
[inventory-2-4.md](../implementation/inventory-2-4.md), of which 54 are callable alone.

- **One state, the CD copy's.** Every cell is read and written at its place in `MFC42CD.DLL`, the CD's critical sections are taken in
  the CD's order, and every vtable, class record and code address stored is the CD copy's. Only the factories given to #3030 and #3028
  are ours. `#823`, `#1194` and `#1199` now call our #1169, #1196, #1569 and #1168, and those three private rows are gone.
- **The CD's code still reaches that state by address,** so our destructors run only in the difftest until 2.8a.
- **#1265** throws the CD copy's memory exception object with its own ThrowInfo.
- **#3028's catch** is our own MSVC frame in asm, with `__CxxFrameHandler` and a `.PAVCException@@` handler: a `CException` releases
  lock 0x10 and is thrown on; any other exception leaves the lock held, as retail. The runtime gives a handler outside the catch block
  the caught record again, not the bare `{magic, 0, 0}` that the catch block raises.
- **Cleanup:** the destructors of the handle map, of the thread state and of the two other states keep theirs (`world_unwind.h`); the
  factories' would free the block when a constructor throws, which none can.
- **Kept retail bug:** MFC-3 in [retail-bugs.md](../retail-bugs.md).

**2.4b.** `mfc_extension.c` (#1182 and #1253, `CDynLinkLibrary`, the deletion of a module's thread values, #1200) and `mfc_cmdtarget.c`
(`CCmdTarget`, #4424 with its dispatch by signature, #4622 and the slot bodies): 21 ordinals and the 41 internal functions of
[inventory-2-4.md](../implementation/inventory-2-4.md), of which 31 are callable alone (the other 10 are funclets, run by their parents).

- **One state, the CD copy's,** as 2.4a. The maps, class records and vtables that are written or returned are the CD's (storage rows,
  owner 2.8a), and so is the message cache that #1253 clears (2.8b). There is no new function row in the private table.
- **Imports:** #567 joins #1168; #1200 is no longer imported, #5651 calls ours.
- **Virtual and member calls stay calls:** #1200 the application's slot `+0x94`; #4424 the object's slot `+0x30` (`+0x34` for code -3),
  each map's base getter and the handler, by its signature, with `this` in ecx; #4622 the slots `+0x28` and `+0x4`, from the vtable read
  once. In the game `CDialog::OnCmdMsg` and the window's message-map search are still the CD's, so its own command routing does not
  pass through ours.
- **Cleanup:** #290, #614, #342, #655 and `new CWnd` (#2237) keep theirs, as does the array destructor, which destroys the elements left; a second C++ throw among
  those calls `terminate`, as `5f45a447` does.
- **Kept retail bug:** MFC-4 in [retail-bugs.md](../retail-bugs.md).

**2.4c.** `mfc_app.c`: `CWinApp` and `CWinThread`, `AfxWinInit`, `AfxWinMain`, `AfxWinTerm`, the message-filter hook, the profile and
registry writers and the two objects the hook installer makes: 14 ordinals and the 42 internal functions of
[inventory-2-4.md](../implementation/inventory-2-4.md), of which 28 are callable alone.

- **One state, the CD copy's.** The vtables written (`CWinApp` `+0x9fac4`, `CWinThread` `+0x9f964`), the class record, the cells of the
  application and the hook's state and the loader's ADVAPI32 cells are storage rows (2.8a and 2.8b). The application's five strings are
  `_strdup`'s and freed with `free`, so either copy may destroy the other's. No new function row.
- **The hook.** `#1184` hands Windows the CD copy's procedure (`+0x2eb2`), so ours runs only in the difftest until 2.8a. It finds its
  thread with `#1175`: the module-thread state's, else the application.
- **Imports:** #2864 joins #567 and #1168.
- **Virtual calls stay virtual,** from the vtable each is read from in retail; `#2442` and `#1576` read it once.
- **Cleanup:** #561, #565, #815, #817, #585, #586 and `AfxFullPath`'s string keep theirs (`world_unwind.h`). A second C++ throw while
  a thread or command target is destroyed by a clean-up calls `terminate`, as the CD's runtime does over a funclet (`terminate_enter`,
  `mfc_cleanups.h`, shared with 2.4b's array destructor).
- **As retail:** `AfxWinInit` cuts the module's name at its last `.` without looking whether there is one.

## The layouts

`src/platform/mfc/fs98mfc_layout.h` defines the sizes, fields, vtable slots and records of MFC that FS98's code relies on, each with a
`_Static_assert`. An assert only repeats our own number, so [mfc42-layout-witnesses.md](mfc42-layout-witnesses.md) names for each a place
in a retail file, and `tools/check_mfc_layout.py` reads it again there. Each row names the size, member or constant it proves. A row that
does not match, a number without a row, or two members that changed places, fails. The
sizes of the throw record and of a catchable type have no row, so they are not asserted.

## The difftest

`tools/difftest/mfcdiff.c`, `mfcdiff_23a.inc`, `mfcdiff_23b.inc`, `mfcdiff_24a.inc`, `mfcdiff_24b.inc` and `mfcdiff_24c.inc` (`tools/ofs mfcdiff-run`) call one ordinal in the CD's DLL and in ours with the same input and compare everything.
Story 2.3a added an operation for every ordinal of ours and for every internal function (retail's at its image offset, ours through
export 7003 of the count build), strings made by one DLL and changed by the other, both ways, and allocations forced to fail: the
harness's `malloc` returns 0 for the chosen request and the thread's handler calls the CD's, which throws its static memory exception.
Each of these rows states what retail must have done. The string resources are four DLLs made by `tools/difftest/mfcdiff_res.py`.
Story 2.3b added the same for its ordinals and internals: arrays made by one DLL, grown and destroyed by the other; SetSize's
allocation failing on an empty array and on a grown one; and objects, class records and an application object of the harness's, whose
slots log each call and whose message box can throw (the CD copy's `AfxThrowMemoryException`). Every other slot of those vtables logs
a wrong call. The `#1199` temporary must be freed exactly once after such a throw.

Story 2.4a added #1168 and one operation at least for each callable internal, from the starting state that makes retail take the path:
cleared slot cells, a second thread, failing `LocalAlloc`, `LocalReAlloc`, `GlobalAlloc` and `TlsAlloc`, Windows NT and Win32s as
`GetVersion` answers, fixtures whose virtual calls log and can throw, and objects made by one DLL and destroyed by the other.

Story 2.4b added the same for its ordinals and internals: command and interface maps of the harness's, with a handler for each
signature that logs its arguments; a chain of logging libraries and thread values of two modules on two threads; and libraries built
by one DLL and removed by the other, with a string that only the library holds read before and after.

Story 2.4c added the same for its ordinals and internals: an EXE's module state and an application whose slots log, the registry's
four cells pointed at logging functions, and the path, volume, global-handle and window imports answered by stubs. In mode `real` a row
installs the message filter with `#1184` beside a CBT hook and sends one message with `CallMsgFilterA`; wine hands the hook a copy of
the `MSG`, so the message's contents are compared.
The second throw of #815 runs in a child process whose retail copy gets the CD's `MSVCRT.DLL` frame handler (copied beside the harness as
`MSVCRTCD.DLL`): wine's builtin one lets the exception pass.

- **What Format's vectors leave out.** Retail writes into a block it sizes by its own estimate (MFC-2), so a vector whose whole output
  is longer than that block is refused before either DLL is called, and the run prints how many were. The generator also never makes:
  `%E` anywhere but last (its argument is not stepped over), a huge number for it, a precision on `%c` or `%C`, a width together with a
  precision on a string, a lone `%` at the end, and `%n` (retail steps over its pointer without counting, and `vsprintf` writes
  through it, so it needs a writable argument of its own). Two fixed rows run safe cases of these: `%5.8s` of `"abc"`, and `%E%d` into
  an owned buffer of 600 bytes.
- **Two copies of the CD's DLL in one process.** `MFC42RT.DLL` is retail; the other is the `MFC42CD.DLL` behind our `MFC42.DLL`. They load at
  different bases. The one behind ours gets `5f400000`, where the text "CTL_" (`5f4c5443`) reads as an address, so the run needs
  `setarch -R`.
- **Win32 is stubbed** before each copy's `DllMain`, with state for each side. An import without a stub stops the run by name. Every
  allocation has a number and is never reused within a scenario. The C runtime's memory and text functions are stubs too, and
  `_adjust_fdiv` is a variable of each side. Only compiler support (`_EH_prolog`, `__CxxFrameHandler` and the like) is the real one.
- **Compared after each call:** result, objects, every allocation (size, contents, order, frees), the call log, `.data`, thread slots, the
  registers and a fault. The side that did not run must be exactly as before. Each seed runs retail first and ours first, and
  retail must do the same in both.
- **Our DLL has no state of its own.** Its writable data, but for the reach counters, must stay as it was after start-up. MFC's state is the
  CD copy's until 2.8. A slice that needs a static of its own takes the range out of `s_own` and declares it as part of our side: in the
  snapshots, put back after each scenario, and each field compared with the retail field it stands for, at its image offset.
- **Pointers by meaning:** offset in the image, number and offset of the allocation, or number of the handle. A field declared as text, number
  or handle is compared as that, a relocated dword as an address, an untouched one as bytes.
- **Reach:** the count build of ours (`-DFS98MFC_COUNT`, `src/platform/mfc/fs98mfc_count.h`) lists the ordinals it replaces and counts their
  calls. The run fails if one is not in our DLL, was never called, or did not count a call the harness made. The number of
  comparisons for a seed and order is written down in `s_expected`, apart from the table that drives the loop.
- **To add an operation:** a row in `s_ops` (or `ROWS_23A`, `ROWS_23B`, `ROWS_24A`, `ROWS_24B`), its count in `s_expected` and, for a new import, a stub that logs every argument (`place()` for
  an address that may be on the stack).

### Mode `real`

`tools/ofs mfcdiff-real-run` (`mfcdiff.exe real`, under its own `xvfb-run`) runs two things with the real windows of USER32: one window's life
(#2124 Create, #6199 and #3874 its text, `WM_SETTEXT` and a `WM_USER` message sent to it, #2446 DestroyWindow), and #470 `CPaintDC()` on a
`CWnd` without a window, which throws.

- **Window calls are real, behind logging stubs.** MFC sees virtual window and hook handles, numbered like the stubbed ones, so its handle
  maps are alike on both sides. The stubs translate them, and so do the thunks through which user32 calls MFC's hook and window procedure.
- **Per side or restored:** each side has its own window class and parent window; a side's CBT hook is installed only while it runs; the
  message queue is drained after each call and what was posted is logged. The harness uses a desktop of its own, so that a wineserver left
  by a run without a display does not matter.
- **Messages reach our #6374:** the `CWnd` has a copy of the CD's `CWnd` vtable with the side's #6374 (`WindowProc`) in slot `+0xa0`.
- **What can be seen of a window** (text, styles, id, class, procedure, rectangle, parent) is read with calls that send no message, and
  compared as area `window`. Retail's window must also show that the call did its job, so that two sides that both did nothing do not pass.
  A window name that begins with `0xff` is an ordinal to USER32, which keeps at most three bytes of it.
- **Throws** (area `throw`): magic, `ThrowInfo`, every catchable type with its name, the thrown object, what was unwound, and what World's
  `world_exception_pointer` makes of the record.

`tools/ofs mfc-breaks` runs, besides the edits to copies of our own sources (`SOURCE_BREAKS`, at least one for each replaced ordinal, all
operations; each must give differences and no crash, in the operation and comparison its row names; and two builds, one without #535
in both its export and its list, one with an internal's table row leading into the CD's DLL, are refused before anything runs), a DLL (mode `base`: Story 2.2's operations alone) whose eleven ordinals are functions of ours that hand on to the CD's (`tools/difftest/mfctest.c`). It first
gives 0 differences, and four builds that do not reach or run what they claim are refused. Then each of 31 edits must give a count of
differences in the area it breaks; the four `order-` ones edit the harness, so that both sides change alike but only in one order.
The same DLL built with `-DFS98MFC_REAL` has the six ordinals of mode `real` as its own, and fifteen more edits break the window (text not set,
a message dropped, wrong id, not destroyed) and the throw (flag, size, displacement, magic, no throw). Six of them edit the harness, both sides
alike: the title not set, not read back, our #6374 reached with another message, a posted message with another payload, one posted to the
other side's window, and one posted to a window of neither side. Mode `real` compares each window's whole title, on each side, with the one it was given (never empty, never the one before),
requires our #6374 to get the window and the message while `SendMessageA` runs, and logs each posted message's destination and both parameters.

## Who imports it

Distinct ordinals: SIMSUI 189, World 105, Options 102, Flights 80, Views 78, Sim 76, mpdialog 72, Alerts 70, Help 68, the EXE 43. All are
plain imports by ordinal. Our own code also looks ordinals up by number with `GetProcAddress` (`src/host/host_rt_exe.c`, the English
runtimes); forwards answer that too.

Nine ordinals are data: the class records #1795 CButton, #1816 CDialog, #1829 CEdit, #1871 CObject; the message maps #4225, #4234, #4274,
#4275; and #6379, a `CWnd` in `.data`.

## The ordinals

Every number is a static reading of the binaries (2026-12-22); no Microsoft source or symbol file was used.

**Columns**
- **Used by:** S SIMSUI, W World, O Options, F Flights, V Views, M Sim, P mpdialog, A Alerts, H Help, E the EXE. The figure after a letter is code references plus pointers to the import thunk in data (vtables and message maps). It counts places, not runs.
- **Call:** proven from the code. `this`: some path reads ecx before writing it, callees included. `this (slot)`: the body ignores ecx, but it is a virtual or a message handler. `std`: ecx is not read and the callee removes the arguments. `cdecl`: it reads stack arguments and removes none. `+ CString` and the like: a hidden result. The caller passes the address of the result as the first stack argument, before the declared ones; it is counted in Pops and comes back in eax. All others return in eax or return nothing; which of the two is not recorded.
- **Pops:** argument bytes the callee removes. `c` means the caller cleans up. Empty for a data export.
- **Own:** instructions in the body. **Direct:** functions/instructions reached by direct calls and jumps. **All:** the same with vtables, message maps, callbacks, unwind code and class records. These overlap, so do not add them.
- **Sure:** P, the binary or the trial gives the class and the role. S, the body or slot matches one well-known member and the callers agree. R, the name is recalled MFC knowledge; the slot and body fit but do not prove it. No Microsoft source or symbol file was used. These are **working names**: P and S vouch for the class and what the body does, not for the exact C++ overload. #2362 is a numeric DDX; `int` or `UINT` is not settled.
- **Check on the arguments:** the bytes of the declared arguments equal Pops for every function with a fixed list, except the eight with a hidden result, which pop 4 more.
- **Story:** the slice that writes the ordinal, one for each. 231 are functions, in 2.3a to 2.7b. The nine data exports are 2.8a's: they stay forwards until then, whatever class they belong to. Owners of the internal functions are in Story 2.1's trace, `inventory-2-3.md` and [inventory-2-4.md](../implementation/inventory-2-4.md).
- **Scope:** the callers are the static imports of the ten retail binaries.

| Ordinal | Address | Name | Sure | Evidence | Call | Pops | Used by | Own | Direct | All | Story |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 266 | `5f40ab6f` | `AFX_CLASSINIT::AFX_CLASSINIT(CRuntimeClass *)` | S | links a CRuntimeClass into the module state's class list under lock 0; SIMSUI's static initialiser 0x20476ac0 | this | 4 | S1 | 16 | 16/404 | 449/8474 | 2.4b |
| 283 | `5f4630ed` | `CBrush::CBrush(COLORREF)` | P | CBrush vtable, CreateSolidBrush | this | 4 | S3 | 23 | 30/701 | 459/8563 | 2.7a |
| 289 | `5f40d765` | `CClientDC::CClientDC(CWnd *)` | P | CClientDC vtable, GetDC | this | 4 | S3 W1 A1 | 30 | 31/719 | 459/8566 | 2.7a |
| 323 | `5f409b1e` | `CDC::CDC()` | P | CDC vtable | this | 0 | S30 W1 | 7 | 1/7 | 448/8458 | 2.7a |
| 324 | `5f405f32` | `CDialog::CDialog(UINT, CWnd *)` | P | CDialog vtable | this | 8 | S2 | 21 | 18/451 | 521/10321 | 2.6a |
| 342 | `5f40b6f6` | `CDynLinkLibrary::CDynLinkLibrary(AFX_EXTENSION_MODULE &, BOOL)` | P | CDynLinkLibrary vtable | this | 8 | S1 W1 O1 F1 V1 M1 P1 A1 H1 | 43 | 17/458 | 458/8584 | 2.4b |
| 350 | `5f4154f0` | `CException::CException()` | P | CException vtable, +4 = 1 | this | 0 | S1 | 4 | 1/4 | 455/8519 | 2.3b |
| 354 | `5f40bde7` | `CFile::CFile()` | P | CFile vtable | this | 0 | S1 | 19 | 4/30 | 530/10094 | 2.7b |
| 414 | `5f45c959` | `CObArray::CObArray()` | P | CObArray vtable | this | 0 | S1 | 8 | 1/8 | 521/10317 | 2.3b |
| 470 | `5f40e66f` | `CPaintDC::CPaintDC(CWnd *)` | P | CPaintDC vtable, BeginPaint | this | 4 | S7 O1 M1 | 29 | 31/718 | 459/8567 | 2.7a |
| 472 | `5f463047` | `CPen::CPen(int, int, COLORREF)` | P | CPen vtable, CreatePen | this | 12 | S8 | 25 | 30/703 | 459/8565 | 2.7a |
| 535 | `5f40561a` | `CString::CString(const CString &)` | S | shares the source's data with InterlockedIncrement | this | 4 | S21 | 22 | 26/552 | 449/8480 | 2.3a |
| 537 | `5f40bac1` | `CString::CString(LPCSTR)` | S | loads a string when the high word is 0 | this | 4 | S4 M4 | 41 | 32/852 | 449/8499 | 2.3a |
| 540 | `5f40140d` | `CString::CString()` | P | trial: gives the shared empty string | this | 0 | S53 W18 O23 F7 V7 P1 A4 H1 | 8 | 2/10 | 2/10 | 2.3a |
| 559 | `5f4159fb` | `CUIntArray::CUIntArray()` | P | CUIntArray vtable | this | 0 | S2 | 8 | 1/8 | 27/195 | 2.3b |
| 561 | `5f40b308` | `CWinApp::CWinApp(LPCSTR)` | P | CWinApp vtable | this | 4 | E1 | 57 | 19/511 | 544/10529 | 2.4c |
| 567 | `5f40148b` | `CWnd::CWnd()` | P | CWnd vtable | this | 0 | S20 W7 O4 F1 V1 M16 P4 A1 H1 E1 | 15 | 17/430 | 448/8458 | 2.5a |
| 609 | `5f418434` | `CButton::~CButton()` | P | CButton vtable, DestroyWindow | this | 0 | S14 | 17 | 33/778 | 456/8525 | 2.6b |
| 613 | `5f40d7bc` | `CClientDC::~CClientDC()` | P | CClientDC vtable, ReleaseDC | this | 0 | S6 W3 A2 | 20 | 30/681 | 454/8497 | 2.7a |
| 616 | `5f418be3` | `CComboBox::~CComboBox()` | P | vtable | this | 0 | S1 | 17 | 33/778 | 459/8550 | 2.6b |
| 640 | `5f402c7d` | `CDC::~CDC()` | P | CDC vtable, DeleteDC | this | 0 | S67 W3 | 20 | 29/661 | 448/8458 | 2.7a |
| 641 | `5f412135` | `CDialog::~CDialog()` | P | vtable | this | 0 | S5 | 20 | 33/781 | 520/10300 | 2.6a |
| 656 | `5f41552d` | `CEdit::~CEdit()` | P | vtable | this | 0 | S2 W4 H4 | 17 | 33/778 | 454/8507 | 2.6b |
| 665 | `5f40c0d3` | `CFile::~CFile()` | P | vtable | this | 0 | S3 | 23 | 34/807 | 527/10072 | 2.7b |
| 692 | `5f459fbe` | `CListBox::~CListBox()` | P | vtable | this | 0 | S2 | 17 | 33/778 | 461/8574 | 2.6b |
| 713 | `5f45c970` | `CObArray::~CObArray()` | P | vtable | this | 0 | S1 | 17 | 3/22 | 521/10317 | 2.3b |
| 755 | `5f40e755` | `CPaintDC::~CPaintDC()` | P | vtable, EndPaint | this | 0 | S14 O2 M2 | 22 | 30/683 | 454/8499 | 2.7a |
| 781 | `5f4239df` | `CRichEditCtrl::~CRichEditCtrl()` | P | vtable | this | 0 | W1 | 17 | 33/778 | 454/8507 | 2.6b |
| 783 | `5f46dd52` | `CScrollBar::~CScrollBar()` | P | vtable | this | 0 | S1 O3 | 17 | 33/778 | 454/8507 | 2.6b |
| 793 | `5f42352e` | `CSpinButtonCtrl::~CSpinButtonCtrl()` | P | vtable | this | 0 | S1 W3 O3 V2 P5 | 17 | 33/778 | 454/8507 | 2.6b |
| 795 | `5f415565` | `CStatic::~CStatic()` | P | vtable | this | 0 | S14 W4 F2 M47 A4 | 17 | 33/778 | 454/8507 | 2.6b |
| 800 | `5f401a9d` | `CString::~CString()` | S | InterlockedDecrement, then #825 | this | 0 | S156 W46 O55 F14 V24 P2 A11 H2 | 17 | 2/21 | 2/21 | 2.3a |
| 812 | `5f416e64` | `CUIntArray::~CUIntArray()` | P | vtable | this | 0 | S4 | 17 | 3/22 | 26/187 | 2.3b |
| 815 | `5f413cb4` | `CWinApp::~CWinApp()` | P | vtable | this | 0 | E1 | 110 | 20/573 | 537/10425 | 2.4c |
| 818 | `5f401351` | `CWnd::~CWnd()` | P | vtable | this | 0 | S6 E1 | 43 | 32/761 | 448/8458 | 2.5a |
| 823 | `5f401303` | `operator new(UINT)` | S | malloc, then the thread's new handler (cdecl) | cdecl | c | S20 W2 O1 F1 V1 M1 P1 A1 H1 | 33 | 17/427 | 448/8458 | 2.3a |
| 825 | `5f40132c` | `operator delete(void *)` | P | free (cdecl) | cdecl | c | S64 W6 O3 F2 V2 M2 P2 A2 H2 | 4 | 1/4 | 1/4 | 2.3a |
| 858 | `5f401649` | `CString::operator=(const CString &)` | S | shares or copies | this | 4 | S17 W7 V6 | 31 | 25/543 | 449/8489 | 2.3a |
| 860 | `5f403636` | `CString::operator=(LPCSTR)` | S | lstrlenA and assign | this | 4 | S5 W21 O11 F1 V1 P1 | 18 | 25/530 | 448/8458 | 2.3a |
| 924 | `5f416463` | `operator+(const CString &, LPCSTR)` | S | concatenates arg 1's text, then arg 2 by lstrlenA | std + CString | 12 | W3 | 39 | 30/642 | 454/8556 | 2.3a |
| 925 | `5f45a69a` | `operator+(char, const CString &)` | S | SIMSUI passes ' ' first | std + CString | 12 | S3 | 34 | 30/637 | 454/8551 | 2.3a |
| 939 | `5f40f319` | `CString::operator+=(const CString &)` | S | appends by the source's length | this | 4 | S5 W28 O2 V4 | 10 | 25/545 | 451/8533 | 2.3a |
| 940 | `5f4601d9` | `CString::operator+=(char)` | S | appends one byte | this | 4 | W13 O1 P2 | 9 | 25/544 | 451/8532 | 2.3a |
| 941 | `5f40e82b` | `CString::operator+=(LPCSTR)` | S | lstrlenA, append | this | 4 | S4 W82 O21 V3 P6 | 18 | 25/553 | 451/8541 | 2.3a |
| 1089 | `5f40d08b` | `CWinApp::AddToRecentFileList(LPCSTR)` | R | CWinApp vtable +0x88; full path, then the list object at +0xac | this | 4 | E1 | 19 | 31/773 | 453/8649 | 2.4c |
| 1168 | `5f401083` | `AfxGetModuleState()` | S | thread state's current module state, else the process's | no arguments | 0 | S14 W1 O1 F1 V1 P1 A1 H2 E2 | 11 | 15/388 | 448/8458 | 2.4a |
| 1182 | `5f40b462` | `AfxInitExtensionModule(AFX_EXTENSION_MODULE &, HMODULE)` | S | fills the module block, takes the class list from +0x1c/+0x20 | std | 8 | S1 W1 O1 F1 V1 M1 P1 A1 H1 | 24 | 18/444 | 451/8514 | 2.4b |
| 1187 | `5f45a571` | `AfxIsValidAddress(const void *, UINT, BOOL)` | S | IsBadReadPtr, IsBadWritePtr | std | 12 | S3 | 22 | 1/22 | 1/22 | 2.3a |
| 1200 | `5f416cdf` | `AfxMessageBox(LPCTSTR, UINT, UINT)` | S | passes its text to `CWinApp` slot +0x94 | std | 12 | S1 W15 O7 F1 M1 H3 | 9 | 16/397 | 448/8458 | 2.4b |
| 1253 | `5f413ed5` | `AfxTermExtensionModule(AFX_EXTENSION_MODULE &, BOOL)` | S | deletes the module's CDynLinkLibrary objects | std | 8 | S1 W1 O1 F1 V1 M1 P1 A1 H1 | 36 | 21/566 | 454/8636 | 2.4b |
| 1576 | `5f40b84a` | `AfxWinMain(HINSTANCE, HINSTANCE, LPSTR, int)` | S | the EXE's WinMain tail | std | 16 | E1 | 40 | 24/861 | 461/8854 | 2.4c |
| 1640 | `5f403025` | `CDC::Attach(HDC)` | S | sets +4 and +8 | this | 4 | S30 W1 | 25 | 28/672 | 449/8483 | 2.7a |
| 1641 | `5f40ecf8` | `CGdiObject::Attach(HGDIOBJ)` | S | sets +4, handle map | this | 4 | S5 | 21 | 28/668 | 449/8479 | 2.7a |
| 1651 | `5f405ec4` | `CWnd::Attach(HWND)` | S | sets +0x20, handle map | this | 4 | E1 | 27 | 31/744 | 448/8458 | 2.5a |
| 1727 | `5f40d59b` | `CWnd::CalcWindowRect(LPRECT, UINT)` | S | CWnd vtable +0x68, AdjustWindowRectEx | this | 8 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 15 | 3/35 | 3/35 | 2.5a |
| 1771 | `5f46dbe5` | `CListBox::VKeyToItem(UINT, UINT)` | R | CListBox vtable +0xd4, returns Default() | this | 8 | S2 O1 | 2 | 11/292 | 27/426 | 2.6b |
| 1775 | `5f408136` | `CDialog::CheckAutoCenter()` | R | vtable +0xb4, reads the template's style | this | 0 | S3 W24 O28 F16 V1 M8 P7 A3 H5 | 55 | 17/538 | 449/8513 | 2.6a |
| 1776 | `5f416db3` | `CWnd::CheckAutoCenter()` | R | vtable +0xb4, returns 1 | this (slot) | 0 | S27 W5 O4 F1 V1 M2 P1 A1 H1 | 3 | 1/3 | 1/3 | 2.5a |
| 1795 | `5f49adb8` | `CButton::classCButton (data)` | P | CRuntimeClass, size 0x40 | data | | S1 | | | 449/8460 | 2.8a |
| 1816 | `5f49c470` | `CDialog::classCDialog (data)` | P | CRuntimeClass, size 0x60 | data | | S1 | | | 449/8460 | 2.8a |
| 1829 | `5f49ae00` | `CEdit::classCEdit (data)` | P | CRuntimeClass, size 0x40 | data | | S2 W2 F2 M3 | | | 449/8460 | 2.8a |
| 1871 | `5f498000` | `CObject::classCObject (data)` | P | CRuntimeClass, size 4 | data | | S1 | | | 1/2 | 2.8a |
| 2055 | `5f4154e9` | `CWnd::ContinueModal()` | R | vtable +0x78, tests bit 0x10 of +0x28 | this | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 3 | 1/3 | 1/3 | 2.5b |
| 2078 | `5f46db61` | `CButton::Create(LPCTSTR, DWORD, const RECT &, CWnd *, UINT)` | S | "BUTTON", vtable +0x5c | this | 20 | S2 | 13 | 1/13 | 4/29 | 2.6b |
| 2086 | `5f406539` | `CDialog::Create(LPCTSTR, CWnd *)` | S | finds the RT_DIALOG template (docs/modules/dialogs.md) | this | 8 | S2 W19 O15 F13 V1 M5 P7 A3 H5 | 34 | 50/1562 | 472/9172 | 2.6a |
| 2111 | `5f423c67` | `CRichEditCtrl::Create(DWORD, const RECT &, CWnd *, UINT)` | S | "RICHEDIT", loads the rich edit DLL | this | 16 | W1 | 17 | 21/705 | 466/8629 | 2.6b |
| 2124 | `5f4073cd` | `CWnd::Create(...)` | S | vtable +0x5c; trial created a window | this | 28 | S31 W29 O32 F17 V2 M10 P8 A4 H6 | 35 | 19/534 | 448/8458 | 2.5b |
| 2289 | `5f41519b` | `DDV_MaxChars(CDataExchange *, const CString &, int)` | S | EM_LIMITTEXT, message 0xf114 | std | 12 | O7 F1 | 58 | 40/1031 | 457/8700 | 2.6a |
| 2294 | `5f41512d` | `DDV_MinMaxInt(CDataExchange *, int, int, int)` | S | message 0xf112 | std | 16 | O1 | 16 | 41/1047 | 458/8716 | 2.6a |
| 2302 | `5f411604` | `DDX_Control(CDataExchange *, int, CWnd &)` | S | every DoDataExchange | std | 12 | W367 O264 F179 V34 M145 P99 A11 H30 | 29 | 37/846 | 453/8557 | 2.6a |
| 2362 | `5f415085` | `DDX_Text(CDataExchange *, int, int &)` | S | "%d", message 0xf110; int or UINT not settled | std | 12 | O1 | 17 | 44/1119 | 457/8679 | 2.6a |
| 2370 | `5f415149` | `DDX_Text(CDataExchange *, int, CString &)` | S | GetWindowTextA into a CString | std | 12 | O7 F1 | 33 | 33/689 | 454/8556 | 2.6a |
| 2379 | `5f4014b5` | `CWnd::Default()` | S | message of the thread state to vtable +0xa8 | this | 0 | S36 W3 F1 P2 | 13 | 10/290 | 26/424 | 2.5b |
| 2385 | `5f4027d8` | `CWnd::DefWindowProcA(UINT, WPARAM, LPARAM)` | S | vtable +0xa8 | this | 12 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 27 | 1/27 | 1/27 | 2.5b |
| 2396 | `5f4184dc` | `CWinThread::Delete()` | R | vtable +0x80, deletes itself when +0x28 is set | this | 0 | E1 | 8 | 1/8 | 1/8 | 2.4c |
| 2411 | `5f4188ee` | `CComboBox::DeleteItem(LPDELETEITEMSTRUCT)` | R | vtable +0xcc, empty | this (slot) | 4 | S1 | 1 | 1/1 | 1/1 | 2.6b |
| 2413 | `5f46dbda` | `CListBox::DeleteItem(LPDELETEITEMSTRUCT)` | R | vtable +0xcc, empty | this (slot) | 4 | S2 O1 | 1 | 1/1 | 1/1 | 2.6b |
| 2414 | `5f409b52` | `CGdiObject::DeleteObject()` | S | Detach, DeleteObject | this | 0 | S31 | 8 | 29/646 | 448/8458 | 2.7a |
| 2446 | `5f410bc8` | `CWnd::DestroyWindow()` | P | vtable +0x60; trial | this | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 35 | 30/697 | 448/8458 | 2.5a |
| 2450 | `5f4052ab` | `CDC::Detach()` | S | clears +4 and +8 | this | 0 | S5 | 22 | 28/641 | 448/8458 | 2.7a |
| 2452 | `5f40c287` | `CGdiObject::Detach()` | S | clears +4 | this | 0 | S2 | 19 | 28/638 | 448/8458 | 2.7a |
| 2463 | `5f410b9a` | `CWnd::Detach()` | S | clears +0x20 | this | 0 | E3 | 20 | 28/639 | 448/8458 | 2.5a |
| 2512 | `5f416d00` | `CWinApp::DoMessageBox(LPCSTR, UINT, UINT)` | S | CWinApp vtable +0x94, MessageBoxA | this | 12 | E1 | 71 | 43/1073 | 451/8618 | 2.4d |
| 2514 | `5f401bbe` | `CDialog::DoModal()` | S | CDialog vtable +0xc0 | this | 0 | S4 W24 O28 F16 V1 M8 P7 A3 H5 | 124 | 77/2433 | 479/9519 | 2.6a |
| 2554 | `5f40611d` | `CWinApp::DoWaitCursor(int)` | S | vtable +0x98, SetCursor | this | 4 | E1 | 26 | 4/93 | 4/93 | 2.4c |
| 2575 | `5f46dbab` | `CButton::DrawItem(LPDRAWITEMSTRUCT)` | S | vtable +0xc0, empty | this (slot) | 4 | S1 | 1 | 1/1 | 1/1 | 2.6b |
| 2614 | `5f4036ff` | `CString::Empty()` | S | releases or assigns "" | this | 0 | P1 | 10 | 26/540 | 449/8468 | 2.3a |
| 2615 | `5f46df59` | `CCheckListBox::Enable(int, BOOL)` | R | LB_GETITEMDATA, sets the item's +4 | this | 8 | O6 | 36 | 19/482 | 450/8513 | 2.6b |
| 2642 | `5f419dc8` | `CWnd::EnableWindow(BOOL)` | S | EnableWindow | this | 4 | W330 O155 F335 V117 M59 P66 H1 | 12 | 1/12 | 1/12 | 2.5a |
| 2645 | `5f40d186` | `CDialog::EndDialog(int)` | S | EndDialog | this | 4 | S1 | 12 | 1/12 | 1/12 | 2.6a |
| 2648 | `5f40d1a9` | `CWnd::EndModalLoop(int)` | R | vtable +0x7c, posts a null message | this | 4 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 14 | 1/14 | 1/14 | 2.5b |
| 2725 | `5f413bd0` | `CWinApp::ExitInstance()` | S | vtable +0x70, returns the message's wParam | this | 0 | E1 | 21 | 20/566 | 455/8679 | 2.4c |
| 2763 | `5f4086b8` | `CString::Find(char) const` | S | _mbschr | this | 4 | S21 V3 | 15 | 1/15 | 1/15 | 2.3a |
| 2764 | `5f45a7f1` | `CString::Find(LPCSTR) const` | S | _mbsstr | this | 4 | V2 | 14 | 1/14 | 1/14 | 2.3a |
| 2784 | `5f460247` | `CString::FindOneOf(LPCSTR) const` | S | _mbspbrk | this | 4 | S4 | 14 | 1/14 | 1/14 | 2.3a |
| 2817 | `5f45a811` | `CString::Format(UINT, ...)` | S | LoadString, FormatV (cdecl) | cdecl | c | O1 | 21 | 35/1129 | 451/8483 | 2.3a |
| 2818 | `5f401deb` | `CString::Format(LPCSTR, ...)` | S | FormatV (cdecl) | cdecl | c | V1 A1 | 6 | 28/839 | 448/8458 | 2.3a |
| 2859 | `5f406095` | `CDC::FromHandle(HDC)` | S | the DC handle map | std | 4 | S3 | 7 | 31/769 | 448/8458 | 2.7a |
| 2860 | `5f40a68f` | `CGdiObject::FromHandle(HGDIOBJ)` | S | the GDI handle map | std | 4 | A1 | 7 | 31/769 | 448/8458 | 2.7a |
| 2864 | `5f40206b` | `CWnd::FromHandle(HWND)` | P | trial | std | 4 | S34 W5 O2 F10 M1 | 17 | 33/826 | 448/8458 | 2.5a |
| 2915 | `5f402845` | `CString::GetBuffer(int)` | S | own copy at least that long | this | 4 | S28 W2 O5 V6 | 35 | 23/505 | 448/8458 | 2.3a |
| 2937 | `5f46df34` | `CCheckListBox::GetCheck(int)` | R | LB_GETITEMDATA, reads the item's +0 | this | 4 | O1 | 13 | 1/13 | 1/13 | 2.6b |
| 2976 | `5f4618d2` | `CCmdTarget::GetConnectionMap()` | R | vtable +0x34, returns a static map | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 2/4 | 2.4b |
| 2982 | `5f4618c5` | `CCmdTarget::GetConnectionHook(const IID &)` | R | vtable +0x54, returns 0 | this (slot) | 4 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 1/2 | 2.4b |
| 2985 | `5f4618bf` | `CCmdTarget::GetCommandMap()` | R | vtable +0x3c, returns a static map | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 2/4 | 2.4b |
| 3079 | `5f461850` | `CCmdTarget::GetDispatchIID(IID *)` | R | vtable +0x20, returns 0 | this (slot) | 4 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 1/2 | 2.4b |
| 3081 | `5f46187b` | `CCmdTarget::GetDispatchMap()` | R | vtable +0x38, returns a static map | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 2/4 | 2.4b |
| 3089 | `5f404f93` | `CWnd::GetDlgCtrlID() const` | S | GetDlgCtrlID | this | 0 | S14 W3 M1 | 9 | 1/9 | 1/9 | 2.5a |
| 3092 | `5f40454b` | `CWnd::GetDlgItem(int) const` | S | GetDlgItem, FromHandle | this | 4 | S4 W1 O3 F2 V8 M2 H1 | 14 | 34/840 | 449/8472 | 2.5a |
| 3127 | `5f45fa25` | `CFileException::GetErrorMessage(LPSTR, UINT, UINT *)` | S | CFileException vtable +0x14 | this | 12 | S1 | 52 | 38/1051 | 456/8679 | 2.7b |
| 3136 | `5f461884` | `CCmdTarget::GetEventSinkMap()` | R | vtable +0x44, returns a static map | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 2/4 | 2.4b |
| 3147 | `5f4618ca` | `CCmdTarget::GetExtraConnectionPoints(CPtrArray *)` | R | vtable +0x50, returns 0 | this (slot) | 4 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 1/2 | 2.4b |
| 3259 | `5f4019ef` | `CCmdTarget::GetInterfaceHook(const void *)` | R | vtable +0x4c, returns 0 | this (slot) | 4 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 1/2 | 2.4b |
| 3262 | `5f40d11f` | `CCmdTarget::GetInterfaceMap()` | R | vtable +0x40, returns a static map | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 2/4 | 2.4b |
| 3317 | `5f41a1e7` | `CComboBox::GetLBText(int, CString &) const` | S | CB_GETLBTEXT | this | 8 | S3 | 23 | 28/598 | 450/8495 | 2.6b |
| 3346 | `5f402a15` | `CWinThread::GetMainWnd()` | S | vtable +0x7c, reads +0x24 and +0x20 | this | 0 | E1 | 11 | 34/837 | 449/8469 | 2.4c |
| 3402 | `5f414a78` | `CWnd::GetMessageMap()` | P | returns #4275's map | this (slot) | 0 | S3 W5 O3 F1 V1 M2 P1 A1 H1 | 2 | 1/2 | 448/8458 | 2.5b |
| 3571 | `5f4753d2` | `CBitmap::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 | 2 | 1/2 | 450/8462 | 2.7a |
| 3573 | `5f4753ba` | `CBrush::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 | 2 | 1/2 | 450/8462 | 2.7a |
| 3574 | `5f4745d4` | `CButton::GetRuntimeClass()` | P | class name | this (slot) | 0 | S10 | 2 | 1/2 | 450/8462 | 2.6b |
| 3577 | `5f4746ea` | `CCheckListBox::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 | 2 | 1/2 | 451/8464 | 2.6b |
| 3582 | `5f4745ec` | `CComboBox::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 | 2 | 1/2 | 450/8462 | 2.6b |
| 3597 | `5f4065d9` | `CDialog::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 | 2 | 1/2 | 450/8462 | 2.6a |
| 3610 | `5f4745f8` | `CEdit::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 W1 H1 | 2 | 1/2 | 450/8462 | 2.6b |
| 3616 | `5f473d87` | `CFileException::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 | 2 | 1/2 | 7/24 | 2.7b |
| 3619 | `5f4753c6` | `CFont::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 | 2 | 1/2 | 450/8462 | 2.7a |
| 3626 | `5f4753a2` | `CGdiObject::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 | 2 | 1/2 | 448/8458 | 2.7a |
| 3639 | `5f4745e0` | `CListBox::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 O1 | 2 | 1/2 | 450/8462 | 2.6b |
| 3663 | `5f45ef39` | `CObject::GetRuntimeClass()` | P | class name | this (slot) | 0 | S4 | 2 | 1/2 | 2/4 | 2.3b |
| 3692 | `5f4753de` | `CPalette::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 | 2 | 1/2 | 450/8462 | 2.7a |
| 3708 | `5f4746de` | `CRichEditCtrl::GetRuntimeClass()` | P | class name | this (slot) | 0 | W1 | 2 | 1/2 | 450/8462 | 2.6b |
| 3711 | `5f474604` | `CScrollBar::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 O1 | 2 | 1/2 | 450/8462 | 2.6b |
| 3719 | `5f47461c` | `CSpinButtonCtrl::GetRuntimeClass()` | P | class name | this (slot) | 0 | S1 W1 O1 V1 P1 | 2 | 1/2 | 450/8462 | 2.6b |
| 3721 | `5f4745c8` | `CStatic::GetRuntimeClass()` | P | class name | this (slot) | 0 | S6 W1 F1 M1 A1 | 2 | 1/2 | 450/8462 | 2.6b |
| 3738 | `5f475803` | `CWinApp::GetRuntimeClass()` | P | class name | this (slot) | 0 | E1 | 2 | 1/2 | 8/26 | 2.4c |
| 3742 | `5f47425d` | `CWnd::GetRuntimeClass()` | P | class name | this (slot) | 0 | S4 W1 O1 M1 | 2 | 1/2 | 448/8458 | 2.5a |
| 3749 | `5f4607d9` | `CWnd::GetScrollBarCtrl(int) const` | R | vtable +0x70, returns 0 | this (slot) | 4 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 2 | 1/2 | 1/2 | 2.5a |
| 3797 | `5f402c2f` | `CWnd::GetStyle() const` | S | GetWindowLongA(-16), or the control site | this | 0 | S5 | 10 | 1/10 | 1/10 | 2.5a |
| 3798 | `5f401693` | `CWnd::GetSuperWndProcAddr()` | S | vtable +0x88, returns this+0x2c | this | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 2 | 1/2 | 1/2 | 2.5b |
| 3803 | `5f46dc8a` | `CListBox::GetText(int, CString &) const` | S | LB_GETTEXT | this | 8 | S6 O2 F2 | 23 | 28/598 | 450/8495 | 2.6b |
| 3825 | `5f461855` | `CCmdTarget::GetTypeInfoCount()` | R | vtable +0x24, returns 0 | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 1/2 | 2.4b |
| 3830 | `5f46185b` | `CCmdTarget::GetTypeLib(LCID, ITypeLib **)` | R | vtable +0x2c, returns TYPE_E_CANTLOADLIBRARY | this (slot) | 8 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 1/2 | 2.4b |
| 3831 | `5f461858` | `CCmdTarget::GetTypeLibCache()` | R | vtable +0x28, returns 0 | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 2 | 1/2 | 1/2 | 2.4b |
| 3873 | `5f407f8c` | `CWnd::GetWindowText(LPSTR, int) const` | S | GetWindowTextA | this | 8 | S1 W61 O15 F20 V7 M5 P6 | 14 | 1/14 | 1/14 | 2.5a |
| 3874 | `5f41559d` | `CWnd::GetWindowText(CString &) const` | P | trial | this | 4 | S15 W2 O4 V2 | 24 | 28/599 | 450/8496 | 2.5a |
| 3922 | `5f40b932` | `CWinApp::InitApplication()` | R | vtable +0x8c, document manager | this | 0 | E1 | 19 | 1/19 | 1/19 | 2.4c |
| 4047 | `5f414a25` | `CWnd::IsDialogMessage(LPMSG)` | S | IsDialogMessageA | this | 4 | S1 | 17 | 16/405 | 449/8475 | 2.5b |
| 4078 | `5f402c7a` | `CWnd::IsFrameWnd() const` | R | vtable +0xb8, returns 0 | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 2 | 1/2 | 1/2 | 2.5a |
| 4079 | `5f4011dd` | `CWinThread::IsIdleMessage(MSG *)` | S | vtable +0x6c, filters mouse moves and WM_PAINT | this | 4 | E1 | 44 | 2/50 | 2/50 | 2.4d |
| 4080 | `5f411bcf` | `CCmdTarget::IsInvokeAllowed(DISPID)` | R | vtable +0x1c, returns 1 | this (slot) | 4 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 3 | 1/3 | 1/3 | 2.4b |
| 4083 | `5f402968` | `CObject::IsKindOf(const CRuntimeClass *) const` | S | walks base classes by address | this | 4 | S7 W2 F2 M3 | 6 | 2/18 | 2/18 | 2.3b |
| 4123 | `5f404738` | `CWnd::IsWindowEnabled() const` | S | IsWindowEnabled | this | 0 | S5 W7 O2 F2 M1 | 9 | 1/9 | 1/9 | 2.5a |
| 4129 | `5f40f83e` | `CString::Left(int) const` | S | SIMSUI's caption split | this + CString | 8 | S1 | 47 | 30/656 | 454/8570 | 2.3a |
| 4133 | `5f418177` | `CDC::LineTo(int, int)` | S | MoveToEx on the attribute DC, LineTo | this | 8 | S9 | 19 | 1/19 | 1/19 | 2.7a |
| 4160 | `5f409d3b` | `CString::LoadString(UINT)` | P | trial loaded string 0xf108 | this | 4 | W38 O7 F3 | 52 | 31/811 | 448/8458 | 2.3a |
| 4217 | `5f46e16c` | `CCheckListBox::MeasureItem(LPMEASUREITEMSTRUCT)` | R | vtable +0xc4, empty | this (slot) | 4 | S1 | 1 | 1/1 | 1/1 | 2.6b |
| 4219 | `5f46dbd2` | `CListBox::MeasureItem(LPMEASUREITEMSTRUCT)` | R | vtable +0xc4, empty | this (slot) | 4 | S1 O1 | 1 | 1/1 | 1/1 | 2.6b |
| 4225 | `5f49c178` | `CCheckListBox::messageMap (data)` | P | 14 entries, base getter | data | | S1 | | | 505/9639 | 2.8a |
| 4234 | `5f49c390` | `CDialog::messageMap (data)` | P | 8 entries, base getter | data | | S1 | | | 459/8623 | 2.8a |
| 4274 | `5f49fa30` | `CWinApp::messageMap (data)` | P | 3 command entries | data | | E1 | | | 5/44 | 2.8a |
| 4275 | `5f498a98` | `CWnd::messageMap (data)` | P | 27 entries | data | | S1 | | | 448/8458 | 2.8a |
| 4277 | `5f40f74f` | `CString::Mid(int) const` | S | calls #4278 | this + CString | 8 | S1 V2 | 14 | 31/682 | 455/8596 | 2.3a |
| 4278 | `5f40f772` | `CString::Mid(int, int) const` | S | bounded copy | this + CString | 12 | S1 V3 | 59 | 30/668 | 454/8582 | 2.3a |
| 4284 | `5f40e1c5` | `CWnd::ModifyStyleEx(DWORD, DWORD, UINT)` | S | GWL_EXSTYLE | this | 12 | S3 | 19 | 3/62 | 3/62 | 2.5a |
| 4287 | `5f407322` | `CWnd::ModifyStyle(DWORD, DWORD, UINT)` | S | GWL_STYLE | this | 12 | S1 M1 | 19 | 3/62 | 3/62 | 2.5a |
| 4297 | `5f418131` | `CDC::MoveTo(int, int)` | S | MoveToEx on both DCs, returns the point | this + CPoint | 12 | S7 | 36 | 2/42 | 2/42 | 2.7a |
| 4299 | `5f46174f` | `CWnd::MoveWindow(int, int, int, int, BOOL)` | S | MoveWindow | this | 20 | S27 W5 O8 F2 V2 M2 P4 H1 | 23 | 1/23 | 1/23 | 2.5a |
| 4317 | `5f470715` | `CRect::NormalizeRect()` | S | swaps left/right and top/bottom | this | 0 | S1 | 13 | 1/13 | 1/13 | 2.3a |
| 4353 | `5f461558` | `CWnd::OnAmbientProperty(COleControlSite *, DISPID, VARIANT *)` | R | vtable +0x9c, forwards to +0x38's container | this | 12 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 7 | 1/7 | 1/7 | 2.5b |
| 4376 | `5f460e96` | `CDialog::OnCancel()` | S | vtable +0xd0, EndDialog(2) | this | 0 | S3 W7 O13 F3 M6 H1 | 3 | 2/15 | 2/15 | 2.6a |
| 4396 | `5f41768a` | `CButton::OnChildNotify(UINT, WPARAM, LPARAM, LRESULT *)` | S | vtable +0xb0 | this | 16 | S11 | 17 | 66/2165 | 449/8475 | 2.6b |
| 4397 | `5f46e55f` | `CCheckListBox::OnChildNotify(...)` | S | vtable +0xb0 | this | 16 | S1 | 34 | 87/2904 | 505/9359 | 2.6b |
| 4398 | `5f417241` | `CComboBox::OnChildNotify(...)` | S | vtable +0xb0 | this | 16 | S1 | 38 | 66/2186 | 449/8496 | 2.6b |
| 4401 | `5f46dbed` | `CListBox::OnChildNotify(...)` | S | vtable +0xb0 | this | 16 | S1 O1 | 58 | 66/2206 | 449/8516 | 2.6b |
| 4407 | `5f403283` | `CWnd::OnChildNotify(...)` | S | vtable +0xb0 | this | 16 | S16 W29 O31 F17 V2 M10 P8 A4 H6 | 34 | 65/2148 | 448/8458 | 2.5b |
| 4424 | `5f40376f` | `CCmdTarget::OnCmdMsg(UINT, int, void *, AFX_CMDHANDLERINFO *)` | S | vtable +0x14, walks the message maps | this | 16 | S27 W5 O4 F1 V1 M2 P1 A1 H1 E1 | 112 | 19/624 | 448/8458 | 2.4b |
| 4425 | `5f414d32` | `CDialog::OnCmdMsg(...)` | S | vtable +0x14 | this | 16 | S3 W24 O28 F16 V1 M8 P7 A3 H5 | 61 | 39/1131 | 449/8519 | 2.6a |
| 4441 | `5f4110c0` | `CWnd::OnCommand(WPARAM, LPARAM)` | S | vtable +0x80 | this | 8 | S35 W5 O4 F1 V1 M2 P1 A1 H1 | 61 | 39/962 | 448/8458 | 2.5b |
| 4465 | `5f408c02` | `CCmdTarget::OnCreateAggregates()` | R | vtable +0x48, returns 1 | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 E1 | 3 | 1/3 | 1/3 | 2.4b |
| 4486 | `5f46ab4d` | `CWinApp::OnDDECommand(LPSTR)` | R | vtable +0x9c, document manager | this | 4 | E1 | 9 | 1/9 | 1/9 | 2.4c |
| 4622 | `5f46188a` | `CCmdTarget::OnFinalRelease()` | S | vtable +0x18, deletes itself | this | 0 | E1 | 22 | 5/112 | 5/112 | 2.4b |
| 4627 | `5f415501` | `CWnd::OnFinalRelease()` | S | vtable +0x18, DestroyWindow or PostNcDestroy | this | tail jump | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 5 | 1/5 | 1/5 | 2.5b |
| 4644 | `5f46dfe5` | `CCheckListBox::OnGetCheckPosition(CRect, CRect)` | R | vtable +0xd8, returns the second rectangle | this (slot) + CRect | 36 | S1 | 12 | 1/12 | 1/12 | 2.6b |
| 4698 | `5f4034cb` | `CWinApp::OnIdle(LONG)` | S | vtable +0x68 | this | 4 | E1 | 41 | 61/1803 | 474/8900 | 2.4d |
| 4710 | `5f405fd0` | `CDialog::OnInitDialog()` | S | vtable +0xc4 | this | 0 | S2 H1 | 42 | 55/1611 | 461/8740 | 2.6a |
| 4774 | `5f412bbc` | `CWnd::OnMeasureItem(int, LPMEASUREITEMSTRUCT)` | P | CWnd map, WM_MEASUREITEM (0x2c) | this | 8 | S1 | 47 | 42/1057 | 448/8458 | 2.5b |
| 4837 | `5f40e0a2` | `CWnd::OnNotify(WPARAM, LPARAM, LRESULT *)` | S | vtable +0x84 | this | 12 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 47 | 37/927 | 448/8458 | 2.5b |
| 4853 | `5f40d16d` | `CDialog::OnOK()` | S | vtable +0xcc, UpdateData, EndDialog(1) | this | 0 | S3 W8 O13 F3 M6 P2 | 11 | 15/351 | 35/508 | 2.6a |
| 4881 | `5f40456c` | `CWnd::OnParentNotify(UINT, LPARAM)` | P | CWnd map, WM_PARENTNOTIFY (0x210) | this | 8 | S1 | 16 | 38/909 | 448/8458 | 2.5b |
| 4998 | `5f405f8f` | `CDialog::OnSetFont(CFont *)` | R | vtable +0xc8, empty | this (slot) | 4 | S3 W24 O28 F16 V1 M8 P7 A3 H5 | 1 | 1/1 | 1/1 | 2.6a |
| 5065 | `5f46040f` | `CWnd::OnToolHitTest(CPoint, TOOLINFO *) const` | R | vtable +0x6c | this | 12 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 43 | 2/89 | 2/89 | 2.5b |
| 5163 | `5f40235d` | `CWnd::OnWndMsg(UINT, WPARAM, LPARAM, LRESULT *)` | S | vtable +0xa4, message-map search | this | 16 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 427 | 60/1816 | 448/8458 | 2.5b |
| 5186 | `5f40c657` | `CFile::Open(LPCTSTR, UINT, CFileException *)` | S | CFile vtable +0x28, CreateFileA | this | 12 | S1 | 109 | 36/1062 | 455/8885 | 2.7b |
| 5199 | `5f40c9cf` | `CWinApp::OpenDocumentFile(LPCTSTR)` | R | vtable +0x84, document manager | this | 4 | E1 | 5 | 1/5 | 1/5 | 2.4c |
| 5241 | `5f415500` | `CWnd::PostNcDestroy()` | R | vtable +0xac, empty | this (slot) | 0 | S29 W6 O4 F1 V1 M2 P1 A1 H1 | 1 | 1/1 | 1/1 | 2.5b |
| 5261 | `5f40d3d9` | `CWnd::PreCreateWindow(CREATESTRUCT &)` | S | vtable +0x64, AfxWnd42 | this (slot) | 4 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 19 | 20/678 | 448/8458 | 2.5b |
| 5265 | `5f405fcf` | `CDialog::PreInitDialog()` | R | vtable +0xd4, empty | this (slot) | 0 | S3 W24 O28 F16 V1 M8 P7 A3 H5 | 1 | 1/1 | 1/1 | 2.6a |
| 5277 | `5f405efd` | `CWnd::PreSubclassWindow()` | R | vtable +0x58, empty | this (slot) | 0 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 1 | 1/1 | 1/1 | 2.5b |
| 5280 | `5f4149d4` | `CDialog::PreTranslateMessage(MSG *)` | S | vtable +0x98, Edit and Escape | this | 4 | S3 W17 O15 F13 V1 M2 P7 A3 H5 | 57 | 40/1004 | 454/8627 | 2.6a |
| 5289 | `5f402a56` | `CWinThread::PreTranslateMessage(MSG *)` | S | vtable +0x60 | this | 4 | E1 | 82 | 45/1142 | 451/8627 | 2.4d |
| 5290 | `5f402c16` | `CWnd::PreTranslateMessage(MSG *)` | S | vtable +0x98 | this | 4 | S27 W5 O4 F1 V1 M2 P1 A1 H1 | 9 | 1/9 | 1/9 | 2.5b |
| 5300 | `5f402eeb` | `CWinThread::ProcessMessageFilter(int, LPMSG)` | S | vtable +0x78 | this | 8 | E1 | 112 | 41/1068 | 453/8673 | 2.4d |
| 5302 | `5f461ad1` | `CWinApp::ProcessWndProcException(CException *, const MSG *)` | S | vtable +0x74, CMemoryException and CUserException | this (slot) | 8 | E1 | 48 | 4/79 | 11/103 | 2.4d |
| 5307 | `5f40119d` | `CWinThread::PumpMessage()` | S | vtable +0x64, GetMessageA | this | 0 | E1 | 29 | 1/29 | 1/29 | 2.4d |
| 5572 | `5f4028bb` | `CString::ReleaseBuffer(int)` | S | sets the length | this | 4 | S9 W2 O2 V6 | 14 | 24/512 | 448/8458 | 2.3a |
| 5651 | `5f45ef85` | `CException::ReportError(UINT, UINT)` | S | CException vtable +0x18 | this | 8 | S1 | 27 | 36/904 | 449/8485 | 2.3b |
| 5678 | `5f41308a` | `CDC::RestoreDC(int)` | S | CDC vtable +0x28 | this | 4 | S11 | 30 | 1/30 | 1/30 | 2.7a |
| 5710 | `5f45a6fc` | `CString::Right(int) const` | S | SIMSUI's caption split | this + CString | 8 | S1 | 49 | 30/658 | 454/8572 | 2.3a |
| 5731 | `5f4134f0` | `CWinApp::SaveAllModified()` | R | vtable +0x90, document manager | this | 0 | E1 | 8 | 1/8 | 1/8 | 2.4c |
| 5736 | `5f41305b` | `CDC::SaveDC()` | S | CDC vtable +0x24 | this | 0 | S9 | 29 | 1/29 | 1/29 | 2.7a |
| 5785 | `5f4176b8` | `CDC::SelectObject(HDC, HGDIOBJ) (static)` | S | SelectObject, FromHandle | std | 8 | S44 W1 | 6 | 32/775 | 449/8464 | 2.7a |
| 5787 | `5f462585` | `CDC::SelectObject(CBrush *)` | R | SIMSUI passes brushes | this | 4 | S5 | 39 | 32/808 | 449/8497 | 2.7a |
| 5788 | `5f40ed25` | `CDC::SelectObject(CPen *)` | R | SIMSUI passes pens | this | 4 | S12 | 40 | 32/809 | 449/8498 | 2.7a |
| 5789 | `5f40ef87` | `CDC::SelectObject(CFont *)` | S | CDC vtable +0x30; SIMSUI passes fonts | this | 4 | S13 A1 | 40 | 32/809 | 448/8458 | 2.7a |
| 5791 | `5f462626` | `CDC::SelectPalette(CPalette *, BOOL)` | S | SelectPalette | this | 8 | S34 W1 | 11 | 32/780 | 449/8469 | 2.7a |
| 5794 | `5f462540` | `CDC::SelectStockObject(int)` | S | vtable +0x2c, GetStockObject | this | 4 | S2 | 31 | 32/800 | 448/8458 | 2.7a |
| 5859 | `5f45cb73` | `CObArray::SetAtGrow(int, CObject *)` | S | SIMSUI's CObArray | this | 8 | S1 | 16 | 21/566 | 450/8592 | 2.3b |
| 5862 | `5f45d35a` | `CUIntArray::SetAtGrow(int, UINT)` | S | SIMSUI's CUIntArray | this | 8 | S1 | 16 | 21/566 | 450/8592 | 2.3b |
| 5873 | `5f462648` | `CDC::SetBkColor(COLORREF)` | S | vtable +0x34 | this | 4 | A2 | 26 | 1/26 | 1/26 | 2.7a |
| 5875 | `5f41819f` | `CDC::SetBkMode(int)` | S | SetBkMode | this | 4 | S8 O1 | 27 | 1/27 | 1/27 | 2.7a |
| 5890 | `5f46debb` | `CCheckListBox::SetCheck(int, int)` | R | LB_GETITEMDATA, sets the item's +0 | this | 8 | O6 | 47 | 19/503 | 471/8728 | 2.6b |
| 5981 | `5f40459b` | `CWnd::SetFocus()` | S | SetFocus | this | 0 | S10 W22 O31 F9 P11 A1 | 11 | 34/837 | 448/8458 | 2.5a |
| 6052 | `5f460db8` | `CDialog::SetOccDialogInfo(_AFX_OCC_DIALOG_INFO *)` | R | vtable +0xbc, stores at +0x5c | this | 4 | S3 W24 O28 F16 V1 M8 P7 A3 H5 | 5 | 1/5 | 1/5 | 2.6a |
| 6055 | `5f460db3` | `CWnd::SetOccDialogInfo(...)` | R | vtable +0xbc, returns 0 | this (slot) | 4 | S27 W5 O4 F1 V1 M2 P1 A1 H1 | 2 | 1/2 | 1/2 | 2.5b |
| 6070 | `5f417c11` | `CRichEditCtrl::SetParaFormat(PARAFORMAT &)` | S | EM_SETPARAFORMAT, size 0x9c | this | 4 | W2 | 8 | 1/8 | 1/8 | 2.6b |
| 6134 | `5f417bca` | `CRichEditCtrl::SetSel(long, long)` | S | EM_EXSETSEL | this | 8 | W4 | 16 | 1/16 | 1/16 | 2.6b |
| 6136 | `5f412e27` | `CRichEditCtrl::SetSelectionCharFormat(CHARFORMAT &)` | S | EM_SETCHARFORMAT, SCF_SELECTION | this | 4 | W11 | 8 | 1/8 | 1/8 | 2.6b |
| 6141 | `5f45c9a7` | `CObArray::SetSize(int, int)` | S | SIMSUI's CObArray | this | 8 | S1 | 118 | 20/550 | 449/8576 | 2.3b |
| 6144 | `5f45d18e` | `CUIntArray::SetSize(int, int)` | S | SIMSUI's CUIntArray | this | 8 | S2 | 118 | 20/550 | 449/8576 | 2.3b |
| 6170 | `5f4629e9` | `CDC::SetTextAlign(UINT)` | S | SetTextAlign | this | 4 | O1 | 24 | 1/24 | 1/24 | 2.7a |
| 6172 | `5f40f008` | `CDC::SetTextColor(COLORREF)` | S | vtable +0x38 | this | 4 | S6 A2 | 27 | 1/27 | 1/27 | 2.7a |
| 6197 | `5f403ab8` | `CWnd::SetWindowPos(const CWnd *, int, int, int, int, UINT)` | S | SetWindowPos | this | 24 | S5 | 30 | 1/30 | 1/30 | 2.5a |
| 6199 | `5f403aef` | `CWnd::SetWindowText(LPCTSTR)` | P | trial | this | 4 | S2 W86 O21 F36 V13 M10 P8 A3 H1 | 12 | 1/12 | 1/12 | 2.5a |
| 6215 | `5f4036b3` | `CWnd::ShowWindow(int)` | S | ShowWindow | this | 4 | S8 W87 O27 F19 V104 M5 P28 A5 H5 | 12 | 1/12 | 1/12 | 2.5a |
| 6366 | `5f46dbdd` | `CListBox::CharToItem(UINT, UINT)` | R | CListBox vtable +0xd0, returns Default() | this | 8 | S2 O1 | 2 | 11/292 | 27/426 | 2.6b |
| 6374 | `5f40231b` | `CWnd::WindowProc(UINT, WPARAM, LPARAM)` | S | vtable +0xa0 | this | 12 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 27 | 1/27 | 1/27 | 2.5b |
| 6375 | `5f461a9a` | `CWinApp::WinHelp(DWORD, UINT)` | S | CWinApp vtable +0xa0 | this | 8 | E1 | 20 | 19/432 | 449/8478 | 2.4c |
| 6376 | `5f46063c` | `CWnd::WinHelp(DWORD, UINT)` | S | CWnd vtable +0x74, WinHelpA | this | 8 | S30 W29 O32 F17 V2 M10 P8 A4 H6 | 81 | 64/1815 | 448/8458 | 2.5a |
| 6379 | `5f4cd6e8` | `CWnd::wndTop (data)` | R | a CWnd in .data | data | | S2 | | | 0/0 | 2.8a |
| 6453 | `5f411152` | `CWnd::OnDestroy()` | P | CWnd map, WM_DESTROY (0x2); deletes +0x38 | this | 0 | W1 | 14 | 11/304 | 27/438 | 2.5b |
