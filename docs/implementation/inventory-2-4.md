# Internal functions of 2.4: one owner each

Replaces the owner column of Story 2.1's `inventory-2-8.md` for its rows marked 2.4a (95) and 2.4b (156), and `inventory-2-3.md` for the 42 rows it moved to 2.4a. Addresses are in `cd/mfc42.dll`. Ordinals of the 240 keep the owner in `docs/modules/mfc42.md`, renamed as below. Vtables, class records, message maps and storage stay the CD copy's until 2.8, whoever writes the functions that use them. Made by `work/gen.py`; static reading.

`#2427` and `#2428` are 2.4b's: 2.4a's harness cleaned up with the CD copy's `#2428`, and since 2.4b takes `#2428` by side. Storage and code addresses each slice reads are in `trace.md` 3b.

Callable alone (without unwind funclets, handler thunks, `5f41a43f`, `5f41a455`): 2.4a 54 of 87, 2.4b 31 of 41, 2.4c 28 of 42, 2.4d 26 of 26. The rest are parts of their parents.

Slices: the epic's 2.4a is split into 2.4a and 2.4b, its 2.4b into 2.4c and 2.4d. Function ordinals: 2.4a 1 (#1168), 2.4b 21, 2.4c 14, 2.4d 7.

| New owner | Functions | Instructions (sum of rows) |
|---|---|---|
| 2.4a | 87 | 1277 |
| 2.4b | 41 | 500 |
| 2.4c | 42 | 886 |
| 2.4d | 26 | 759 |
| 2.5a | 72 | 757 |
| 2.5b | 21 | 541 |
| 2.8a | 4 | 4 |
| all | 293 | 4724 |

| Address | CD ordinal | Instructions | Was | Owner | Reason |
|---|---|---|---|---|---|
| `5f401000` | #3030 | 46 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f40107d` |  | 1 | 2.4a | 2.8a | compiler or C runtime support (a jump to an import): never a private row |
| `5f4010ab` | #3028 | 32 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4010fd` | #1169 | 6 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f401114` | #1175 | 8 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40112b` |  | 39 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f40124d` |  | 1 | 2.4a | 2.8a | compiler or C runtime support (a jump to an import): never a private row |
| `5f401253` | #1243 | 8 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f401271` | #1196 | 38 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4012e2` | #1569 | 8 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f401338` | #599 | 9 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4013c5` | #614 | 21 | 2.4b | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f401407` |  | 1 | 2.4a | 2.8a | compiler or C runtime support (a jump to an import): never a private row |
| `5f401429` | #2841 | 13 | 2.4b | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f401441` | #290 | 27 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f4014dc` | #1176 | 4 | 2.4b | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4015fd` | #1244 | 6 | 2.4b | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f401697` | #1191 | 68 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f40170a` | #394 | 11 | 2.4b | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f401731` | #501 | 11 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f401a50` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f402180` | #3848 | 23 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4021b3` | #2867 | 10 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4021cf` | #1579 | 26 | 2.4a | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f402227` | #1578 | 17 | 2.4a | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f402255` | #1109 | 76 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f40278f` | #1145 | 27 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f4027d5` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f402801` | #3495 | 30 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f4028f6` |  | 39 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f402995` | #3813 | 32 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f4029fb` |  | 10 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f402b4a` | #6367 | 30 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f402b8e` | #3815 | 22 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f402bba` | #1171 | 25 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f402bff` |  | 8 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f402dc9` | #3935 | 31 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f402e08` | #1743 | 33 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f402eb2` |  | 28 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f402f6e` | #2237 | 17 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f4033da` | #5805 | 50 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f403459` |  | 39 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f403533` | #4699 | 98 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f4036e4` | #2222 | 10 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4037f3` |  | 96 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f4038a1` |  | 39 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f403c0d` |  | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f403cfa` | #3353 | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f4044ec` | #1160 | 42 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f405166` | #4115 | 12 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f4060ab` | #2207 | 17 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4092e2` | #2420 | 43 | 2.4b | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f409347` | #5590 | 17 | 2.4b | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f409374` | #3435 | 53 | 2.4b | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f409571` | #2202 | 16 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4095a5` | #824 | 12 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4095c2` | #262 | 5 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4095d9` | #6184 | 75 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4096a2` | #1000 | 8 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f40978b` | #2204 | 16 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4097bf` | #271 | 31 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4099c4` |  | 24 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4099ef` | #704 | 15 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409a22` | #2438 | 8 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409b68` |  | 24 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409b93` | #677 | 15 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409bc6` | #1197 | 3 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f409bcf` | #1570 | 91 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f409ca8` | #2422 | 8 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409cbc` | #2421 | 8 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409cd0` | #2424 | 8 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409ce4` | #2425 | 8 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409cf8` | #2423 | 8 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409d09` |  | 39 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f409e51` | #3761 | 33 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f409e97` | #2890 | 61 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40a58b` | #5714 | 15 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f40a5ab` | #5715 | 63 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f40a633` | #377 | 32 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f40a6a5` | #2214 | 10 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f40a6c7` | #1118 | 21 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f40a70a` | #546 | 22 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f40a74b` | #1599 | 102 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f40aa0f` | #270 | 33 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f40b3e7` | #565 | 20 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40b424` | #2020 | 19 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40b4a4` | #1575 | 32 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40b507` | #5923 | 87 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40b780` | #2188 | 24 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f40b7cc` | #269 | 39 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f40b8ae` | #1184 | 28 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40b906` | #2191 | 8 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40b91c` | #2201 | 8 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40baab` | #2194 | 8 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f40bc02` | #1455 | 12 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f40bc36` | #478 | 6 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f40bdd8` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f40bdde` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f40c123` | #1768 | 162 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f40c72a` | #1152 | 77 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40c7c3` | #1174 | 91 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f40f1ff` | #1469 | 20 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f410c0f` | #5600 | 14 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f410c2f` | #773 | 15 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f410c62` | #5589 | 36 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f410d92` | #2851 | 8 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f41156a` | #3744 | 70 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f4115fb` | #1203 | 3 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f4122d4` | #5130 | 12 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f412e88` | #4357 | 7 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f4137f2` | #817 | 25 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f413841` | #2428 | 35 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f41389a` | #2427 | 58 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f413924` |  | 10 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f41393f` | #595 | 48 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4139af` | #826 | 5 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4139c3` |  | 10 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4139de` | #601 | 81 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f413ab0` | #696 | 15 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f413ae3` |  | 19 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f413b24` |  | 10 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f413b3f` | #586 | 22 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f413b81` |  | 10 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f413b9c` |  | 2 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f413c06` | #5750 | 19 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f413c27` | #1577 | 71 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f413e69` |  | 11 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f413e85` | #655 | 24 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f413f17` | #1254 | 7 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f413f31` | #1235 | 6 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f413faf` | #805 | 13 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f414100` | #600 | 60 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f414160` | #2854 | 39 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4141e5` |  | 10 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f414200` | #585 | 26 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f414276` |  | 10 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f414291` | #590 | 49 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4143c1` |  | 10 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f414a7e` |  | 11 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f414aa1` |  | 44 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f4154c0` | #2629 | 19 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f416204` | #5621 | 15 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f417349` |  | 24 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f4173b8` | #1465 | 19 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f4173fb` | #1457 | 23 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f4184ee` |  | 11 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f4188f1` | #1178 | 23 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f418c1b` | #6402 | 44 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f41a43f` |  | 7 | 2.4a | 2.4a | catch(.PAVCException@@) handler of `5f4010ab`: part of its body, never a private row |
| `5f41a455` |  | 14 | 2.4a | 2.4a | continuation of the catch of `5f4010ab`: part of its body |
| `5f41a93f` |  | 13 | 2.4a | 2.5b | catch(.PAVCException@@) handler of `5f402255`: part of its body, never a private row |
| `5f41a966` |  | 15 | 2.4a | 2.5b | continuation of the catch of `5f402255`: part of its body |
| `5f421cce` |  | 10 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f422183` | #2442 | 24 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f423a17` | #384 | 4 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f423a24` | #686 | 15 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f423a57` | #2453 | 19 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f423a81` | #2408 | 8 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f45a2d2` |  | 1 | 2.4a | 2.8a | compiler or C runtime support (a jump to an import): never a private row |
| `5f45a505` | #1265 | 10 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f45ef52` | #2393 | 8 | 2.4a | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f45efea` | #1201 | 3 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f461514` | #2455 | 19 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f46153e` | #2584 | 1 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f461541` | #4220 | 1 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f461878` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f461881` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f4618bc` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f4618cf` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f461998` | #3954 | 2 | 2.4b | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f46199b` | #2726 | 2 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f4619ab` | #6423 | 57 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f461a24` | #5303 | 13 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f461a49` |  | 29 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f461a94` | #3401 | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f463353` | #1119 | 35 | 2.4a | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f46ab67` | #4862 | 21 | 2.4b | 2.4d | message pump, message filter, idle, DoMessageBox |
| `5f473d2d` |  | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f473fbd` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f473fc3` | #3702 | 2 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f474024` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f47402a` | #3643 | 2 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f474165` |  | 10 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f474195` | #6309 | 23 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f4741ca` | #1637 | 26 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f47420b` | #1183 | 6 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f47469a` | #2215 | 17 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4746cc` |  | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4746d2` | #3634 | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f474bb9` | #1334 | 12 | 2.4b | 2.5b | AfxCallWndProc, AfxWndProc, CenterWindow, the DLL loader stubs: window dispatch |
| `5f475360` |  | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f47536c` |  | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f47539c` |  | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4753f0` |  | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4753f6` | #3654 | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4754fc` | #3579 | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f475713` |  | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f475719` | #3741 | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f47571f` |  | 11 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f47573b` | #3953 | 3 | 2.4b | 2.4c | CWinApp and CWinThread objects, AfxWinInit and AfxWinTerm, the message-filter hook |
| `5f4757fd` |  | 2 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f4784b7` |  | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f4784bd` | #3609 | 2 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f48dc31` |  | 24 | 2.4a | 2.4b | extension-DLL init, CCmdTarget, class list, AfxMessageBox |
| `5f48decb` |  | 24 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f48e870` |  | 24 | 2.4b | 2.5a | handle maps and temporary objects: CWnd state, first testable with CWnd fixtures |
| `5f48f0fc` |  | 3 | 2.4a | 2.4a | unwind code of `5f409571`: part of its body, never a private row |
| `5f48f105` |  | 3 | 2.4a | 2.4a | handler thunk of `5f409571`: part of its body, never a private row |
| `5f48f2b7` |  | 2 | 2.4b | 2.4c | unwind code of `5f40c72a`: part of its body, never a private row |
| `5f48f2bf` |  | 3 | 2.4b | 2.4c | handler thunk of `5f40c72a`: part of its body, never a private row |
| `5f48f4fb` |  | 2 | 2.4a | 2.4a | unwind code of `5f410c2f`: part of its body, never a private row |
| `5f48f503` |  | 3 | 2.4a | 2.4a | handler thunk of `5f410c2f`: part of its body, never a private row |
| `5f48f58e` |  | 2 | 2.4a | 2.4a | unwind code of `5f413ab0`: part of its body, never a private row |
| `5f48f596` |  | 3 | 2.4a | 2.4a | handler thunk of `5f413ab0`: part of its body, never a private row |
| `5f48f82c` |  | 3 | 2.4a | 2.4a | unwind code of `5f41393f`: part of its body, never a private row |
| `5f48f82f` | #712 | 2 | 2.4a | 2.4a | thread-local storage, locks, module / thread / module-thread state and the collections their objects hold |
| `5f48f836` |  | 3 | 2.4a | 2.4a | handler thunk of `5f41393f`: part of its body, never a private row |
| `5f48f840` |  | 2 | 2.4a | 2.4a | unwind code of `5f40b7cc`: part of its body, never a private row |
| `5f48f845` |  | 3 | 2.4a | 2.4a | unwind code of `5f40b7cc`: part of its body, never a private row |
| `5f48f853` |  | 3 | 2.4a | 2.4a | handler thunk of `5f40b7cc`: part of its body, never a private row |
| `5f48f85d` |  | 2 | 2.4a | 2.4a | unwind code of `5f414100`: part of its body, never a private row |
| `5f48f862` |  | 3 | 2.4a | 2.4a | unwind code of `5f414100`: part of its body, never a private row |
| `5f48f870` |  | 3 | 2.4a | 2.4a | handler thunk of `5f414100`: part of its body, never a private row |
| `5f48f87a` |  | 2 | 2.4a | 2.4a | unwind code of `5f4097bf`: part of its body, never a private row |
| `5f48f87f` |  | 3 | 2.4a | 2.4a | unwind code of `5f4097bf`: part of its body, never a private row |
| `5f48f88a` |  | 3 | 2.4a | 2.4a | unwind code of `5f4097bf`: part of its body, never a private row |
| `5f48f895` |  | 3 | 2.4a | 2.4a | handler thunk of `5f4097bf`: part of its body, never a private row |
| `5f48f89f` |  | 2 | 2.4a | 2.4a | unwind code of `5f4139de`: part of its body, never a private row |
| `5f48f8a4` |  | 3 | 2.4a | 2.4a | unwind code of `5f4139de`: part of its body, never a private row |
| `5f48f8af` |  | 3 | 2.4a | 2.4a | unwind code of `5f4139de`: part of its body, never a private row |
| `5f48f8ba` |  | 3 | 2.4a | 2.4a | unwind code of `5f4139de`: part of its body, never a private row |
| `5f48f8c5` |  | 3 | 2.4a | 2.4a | handler thunk of `5f4139de`: part of its body, never a private row |
| `5f48f8cf` |  | 2 | 2.4a | 2.5b | unwind code of `5f4021cf`: part of its body, never a private row |
| `5f48f8d7` |  | 3 | 2.4a | 2.5b | handler thunk of `5f4021cf`: part of its body, never a private row |
| `5f48f8e1` |  | 3 | 2.4a | 2.4a | unwind code of `5f40b780`: part of its body, never a private row |
| `5f48f8ea` |  | 3 | 2.4a | 2.4a | handler thunk of `5f40b780`: part of its body, never a private row |
| `5f48f8f4` |  | 3 | 2.4a | 2.4a | unwind code of `5f40978b`: part of its body, never a private row |
| `5f48f8fd` |  | 3 | 2.4a | 2.4a | handler thunk of `5f40978b`: part of its body, never a private row |
| `5f48f907` |  | 2 | 2.4a | 2.4a | unwind code of `5f413ae3`: part of its body, never a private row |
| `5f48f90f` |  | 3 | 2.4a | 2.4a | unwind code of `5f413ae3`: part of its body, never a private row |
| `5f48f91a` |  | 3 | 2.4a | 2.4a | handler thunk of `5f413ae3`: part of its body, never a private row |
| `5f48f924` |  | 3 | 2.4a | 2.4a | handler thunk of `5f4010ab`: part of its body, never a private row |
| `5f48f976` |  | 3 | 2.4a | 2.5b | handler thunk of `5f402255`: part of its body, never a private row |
| `5f48f980` |  | 4 | 2.4a | 2.5a | unwind code of `5f40112b`: part of its body, never a private row |
| `5f48f98a` |  | 3 | 2.4a | 2.5a | handler thunk of `5f40112b`: part of its body, never a private row |
| `5f48fa37` |  | 3 | 2.4a | 2.4b | unwind code of `5f402f6e`: part of its body, never a private row |
| `5f48fa40` |  | 3 | 2.4a | 2.4b | handler thunk of `5f402f6e`: part of its body, never a private row |
| `5f48fca3` |  | 2 | 2.4b | 2.5a | unwind code of `5f409b93`: part of its body, never a private row |
| `5f48fcab` |  | 3 | 2.4b | 2.5a | handler thunk of `5f409b93`: part of its body, never a private row |
| `5f48fcc7` |  | 2 | 2.4a | 2.5a | unwind code of `5f40a633`: part of its body, never a private row |
| `5f48fccf` |  | 3 | 2.4a | 2.5a | unwind code of `5f40a633`: part of its body, never a private row |
| `5f48fcda` |  | 3 | 2.4a | 2.5a | handler thunk of `5f40a633`: part of its body, never a private row |
| `5f49021c` |  | 2 | 2.4b | 2.5a | unwind code of `5f423a24`: part of its body, never a private row |
| `5f490224` |  | 3 | 2.4b | 2.5a | handler thunk of `5f423a24`: part of its body, never a private row |
| `5f49022e` |  | 4 | 2.4b | 2.5a | unwind code of `5f409d09`: part of its body, never a private row |
| `5f490238` |  | 3 | 2.4b | 2.5a | handler thunk of `5f409d09`: part of its body, never a private row |
| `5f490242` |  | 3 | 2.4b | 2.5a | unwind code of `5f47469a`: part of its body, never a private row |
| `5f49024b` |  | 3 | 2.4b | 2.5a | handler thunk of `5f47469a`: part of its body, never a private row |
| `5f490741` |  | 2 | 2.4b | 2.5a | unwind code of `5f414291`: part of its body, never a private row |
| `5f490749` |  | 3 | 2.4b | 2.5a | handler thunk of `5f414291`: part of its body, never a private row |
| `5f490765` |  | 4 | 2.4b | 2.5a | unwind code of `5f4038a1`: part of its body, never a private row |
| `5f49076f` |  | 3 | 2.4b | 2.5a | handler thunk of `5f4038a1`: part of its body, never a private row |
| `5f4907f7` |  | 4 | 2.4b | 2.5a | unwind code of `5f4028f6`: part of its body, never a private row |
| `5f490801` |  | 3 | 2.4b | 2.5a | handler thunk of `5f4028f6`: part of its body, never a private row |
| `5f490865` |  | 3 | 2.4b | 2.5a | unwind code of `5f4060ab`: part of its body, never a private row |
| `5f49086e` |  | 3 | 2.4b | 2.5a | handler thunk of `5f4060ab`: part of its body, never a private row |
| `5f4908e4` |  | 4 | 2.4b | 2.5a | unwind code of `5f403459`: part of its body, never a private row |
| `5f4908ee` |  | 3 | 2.4b | 2.5a | handler thunk of `5f403459`: part of its body, never a private row |
| `5f4908f8` |  | 2 | 2.4b | 2.5a | unwind code of `5f4099ef`: part of its body, never a private row |
| `5f490900` |  | 3 | 2.4b | 2.5a | handler thunk of `5f4099ef`: part of its body, never a private row |
| `5f49090a` |  | 2 | 2.4b | 2.5b | unwind code of `5f401697`: part of its body, never a private row |
| `5f490912` |  | 2 | 2.4b | 2.5b | unwind code of `5f401697`: part of its body, never a private row |
| `5f49091a` |  | 3 | 2.4b | 2.5b | handler thunk of `5f401697`: part of its body, never a private row |
| `5f490924` |  | 2 | 2.4a | 2.4b | unwind code of `5f401441`: part of its body, never a private row |
| `5f49092c` |  | 3 | 2.4a | 2.4b | handler thunk of `5f401441`: part of its body, never a private row |
| `5f490936` |  | 2 | 2.4a | 2.4b | unwind code of `5f4013c5`: part of its body, never a private row |
| `5f49093e` |  | 3 | 2.4a | 2.4b | handler thunk of `5f4013c5`: part of its body, never a private row |
| `5f4912b3` |  | 2 | 2.4b | 2.4c | unwind code of `5f40b3e7`: part of its body, never a private row |
| `5f4912bb` |  | 3 | 2.4b | 2.4c | handler thunk of `5f40b3e7`: part of its body, never a private row |
| `5f4912c5` |  | 2 | 2.4b | 2.4c | unwind code of `5f4137f2`: part of its body, never a private row |
| `5f4912cd` |  | 3 | 2.4b | 2.4c | handler thunk of `5f4137f2`: part of its body, never a private row |
| `5f4912e9` |  | 2 | 2.4b | 2.4c | unwind code of `5f40b308`: part of its body, never a private row |
| `5f4912f1` |  | 3 | 2.4b | 2.4c | handler thunk of `5f40b308`: part of its body, never a private row |
| `5f491375` |  | 2 | 2.4b | 2.4c | unwind code of `5f413cb4`: part of its body, never a private row |
| `5f49137d` |  | 3 | 2.4b | 2.4c | handler thunk of `5f413cb4`: part of its body, never a private row |
| `5f491417` |  | 2 | 2.4b | 2.4c | unwind code of `5f414200`: part of its body, never a private row |
| `5f49141f` |  | 3 | 2.4b | 2.4c | handler thunk of `5f414200`: part of its body, never a private row |
| `5f491429` |  | 2 | 2.4b | 2.4c | unwind code of `5f413b3f`: part of its body, never a private row |
| `5f491431` |  | 3 | 2.4b | 2.4c | handler thunk of `5f413b3f`: part of its body, never a private row |
| `5f496b3f` |  | 2 | 2.4a | 2.4b | unwind code of `5f40b6f6`: part of its body, never a private row |
| `5f496b47` |  | 3 | 2.4a | 2.4b | handler thunk of `5f40b6f6`: part of its body, never a private row |
| `5f496b51` |  | 2 | 2.4a | 2.4b | unwind code of `5f413e85`: part of its body, never a private row |
| `5f496b59` |  | 3 | 2.4a | 2.4b | handler thunk of `5f413e85`: part of its body, never a private row |
