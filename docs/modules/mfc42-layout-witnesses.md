# Layout witnesses

Where each number of `src/platform/mfc/fs98mfc_layout.h` stands in a retail file: 255 rows, read from the CD's files for Stories 2.2 to 2.4c.
`tools/check_mfc_layout.py` reads every address again, works the number out of what it finds there, and compares it with the row and with
the header. [mfc42.md](mfc42.md) explains them. "Proves" names the size, member or
constant the number belongs to, as the header calls it, so that two of them cannot change places. A size is proven by the class record;
rows from FS98 show where its code relies on it. A vtable ends where the next dword is no longer a relocated pointer into `.text`.

## Sizes

| Item | File | Address | Bytes | Reads | Proves | Note |
|---|---|---|---|---|---|---|
| CObject 0x4 | mfc42.dll | `5f498004` | 04 00 00 00 | `0x4` | `sizeof object` | class record `5f498000`, +4 |
| CGdiObject 0x8 | mfc42.dll | `5f49d754` | 08 00 00 00 | `0x8` | `sizeof gdi_object` | class record `5f49d750`, +4 |
| CPen 0x8 | mfc42.dll | `5f49d76c` | 08 00 00 00 | `0x8` | `sizeof gdi_object` | class record `5f49d768`, +4 |
| CBrush 0x8 | mfc42.dll | `5f49d784` | 08 00 00 00 | `0x8` | `sizeof gdi_object` | class record `5f49d780`, +4 |
| CFont 0x8 | mfc42.dll | `5f49d79c` | 08 00 00 00 | `0x8` | `sizeof gdi_object` | class record `5f49d798`, +4 |
| CBitmap 0x8 | mfc42.dll | `5f49d7b4` | 08 00 00 00 | `0x8` | `sizeof gdi_object` | class record `5f49d7b0`, +4 |
| CPalette 0x8 | mfc42.dll | `5f49d7cc` | 08 00 00 00 | `0x8` | `sizeof gdi_object` | class record `5f49d7c8`, +4 |
| CException 0x8 | mfc42.dll | `5f498024` | 08 00 00 00 | `0x8` | `sizeof exception` | class record `5f498020`, +4 |
| CFileException 0x14 | mfc42.dll | `5f49852c` | 14 00 00 00 | `0x14` | `sizeof file_exception` | class record `5f498528`, +4 |
| CFile 0x10 | mfc42.dll | `5f49824c` | 10 00 00 00 | `0x10` | `sizeof file` | class record `5f498248`, +4 |
| CDC 0x10 | mfc42.dll | `5f49d6f4` | 10 00 00 00 | `0x10` | `sizeof dc` | class record `5f49d6f0`, +4 |
| CClientDC 0x14 | mfc42.dll | `5f49d70c` | 14 00 00 00 | `0x14` | `sizeof client_dc` | class record `5f49d708`, +4 |
| CPaintDC 0x54 | mfc42.dll | `5f49d73c` | 54 00 00 00 | `0x54` | `sizeof paint_dc` | class record `5f49d738`, +4 |
| CObArray 0x14 | mfc42.dll | `5f4c8444` | 14 00 00 00 | `0x14` | `sizeof array` | class record `5f4c8440`, +4 |
| CUIntArray 0x14 | mfc42.dll | `5f498634` | 14 00 00 00 | `0x14` | `sizeof array` | class record `5f498630`, +4 |
| CWnd 0x40 | mfc42.dll | `5f498d44` | 40 00 00 00 | `0x40` | `sizeof wnd` | class record `5f498d40`, +4 |
| CStatic 0x40 | mfc42.dll | `5f49ada4` | 40 00 00 00 | `0x40` | `sizeof wnd` | class record `5f49ada0`, +4 |
| CButton 0x40 | mfc42.dll | `5f49adbc` | 40 00 00 00 | `0x40` | `sizeof wnd` | class record `5f49adb8`, +4 |
| CEdit 0x40 | mfc42.dll | `5f49ae04` | 40 00 00 00 | `0x40` | `sizeof wnd` | class record `5f49ae00`, +4 |
| CListBox 0x40 | mfc42.dll | `5f49add4` | 40 00 00 00 | `0x40` | `sizeof wnd` | class record `5f49add0`, +4 |
| CComboBox 0x40 | mfc42.dll | `5f49adec` | 40 00 00 00 | `0x40` | `sizeof wnd` | class record `5f49ade8`, +4 |
| CScrollBar 0x40 | mfc42.dll | `5f49ae1c` | 40 00 00 00 | `0x40` | `sizeof wnd` | class record `5f49ae18`, +4 |
| CSpinButtonCtrl 0x40 | mfc42.dll | `5f49b474` | 40 00 00 00 | `0x40` | `sizeof wnd` | class record `5f49b470`, +4 |
| CRichEditCtrl 0x40 | mfc42.dll | `5f49b594` | 40 00 00 00 | `0x40` | `sizeof wnd` | class record `5f49b590`, +4 |
| CCheckListBox 0x48 | mfc42.dll | `5f49c2ec` | 48 00 00 00 | `0x48` | `sizeof check_list_box` | class record `5f49c2e8`, +4 |
| CDialog 0x60 | mfc42.dll | `5f49c474` | 60 00 00 00 | `0x60` | `sizeof dialog` | class record `5f49c470`, +4 |
| CWinThread 0x6c | mfc42.dll | `5f49f93c` | 6c 00 00 00 | `0x6c` | `sizeof win_thread` | class record `5f49f938`, +4 |
| CWinApp 0xc4 | mfc42.dll | `5f49fa9c` | c4 00 00 00 | `0xc4` | `sizeof win_app` | class record `5f49fa98`, +4 |
| CDynLinkLibrary 0x40 | mfc42.dll | `5f4a82fc` | 40 00 00 00 | `0x40` | `sizeof dyn_link_library` | class record `5f4a82f8`, +4 |
| CObject 4 | SIMSUI.DLL | `20476b0d` | 89 46 04 | `mov DWORD PTR [esi+0x4],eax` | `sizeof object` | CDIB's first own field |
| CException 8 | SIMSUI.DLL | `204771f6` | c7 44 24 20 00 00 00 00 | `mov DWORD PTR [esp+0x20],0x0` | `sizeof exception` | inline CFileException at esp+0x18 (after a push): cause at +8 |
| CFileException 0x14 | SIMSUI.DLL | `204771d5` | 8d 4c 24 24 | `lea ecx,[esp+0x24]` | `sizeof file_exception` | its CString at +0x10 of esp+0x14, then #540 |
| CWnd 0x40 | SIMSUI.DLL | `2047aff8` | 89 46 40 | `mov DWORD PTR [esi+0x40],eax` | `sizeof wnd` | first own field of a CWnd subclass |
| CButton 0x40 | SIMSUI.DLL | `2047ef8e` | c6 46 40 00 | `mov BYTE PTR [esi+0x40],0x0` | `sizeof wnd` | first own field of a CButton subclass |
| CEdit 0x40 | SIMSUI.DLL | `20478fc4` | 89 46 40 | `mov DWORD PTR [esi+0x40],eax` | `sizeof wnd` | first own field of the edit subclass |
| CListBox 0x40 | SIMSUI.DLL | `2047a4f0` | 89 46 40 | `mov DWORD PTR [esi+0x40],eax` | `sizeof wnd` | CSimsListBox's first own field |
| CComboBox 0x40 | SIMSUI.DLL | `204746d0` | 89 46 40 | `mov DWORD PTR [esi+0x40],eax` | `sizeof wnd` | the combo subclass's first own field |
| CCheckListBox 0x48 | SIMSUI.DLL | `2047aa86` | 89 46 48 | `mov DWORD PTR [esi+0x48],eax` | `sizeof check_list_box` | CSimsCheckListBox's first own field but two (+0x40, +0x44 are cleared too) |
| CDialog 0x60 | SIMSUI.DLL | `20474eba` | 89 7e 60 | `mov DWORD PTR [esi+0x60],edi` | `sizeof dialog` | CSimsDialog's first own field |
| CCmdTarget 0x20 | mfc42.dll | `5f49dc14` | 20 00 00 00 | `0x20` | `sizeof cmd_target` | class record `5f49dc10`, +4 |
| CDynLinkLibrary 0x40 | Sim.DLL | `223c102b` | 6a 40 | `push 0x40` | `sizeof dyn_link_library` | allocation for #342 |
| CDynLinkLibrary 0x40 | Alerts.DLL | `2230105b` | 6a 40 | `push 0x40` | `sizeof dyn_link_library` | the same |
| Thread state 0x118 | mfc42.dll | `5f40957c` | 68 18 01 00 00 | `push 0x118` | `sizeof thread_state` | #2202, `LocalAlloc` |
| Module state 0x1090 | mfc42.dll | `5f40b78c` | 68 90 10 00 00 | `push 0x1090` | `sizeof module_state` | #2188, `LocalAlloc` |
| Module-thread state 0x84 | mfc42.dll | `5f409796` | 68 84 00 00 00 | `push 0x84` | `sizeof module_thread_state` | #2204, `LocalAlloc` |
| Thread data 0x10 | mfc42.dll | `5f409605` | 6a 10 | `push 0x10` | `sizeof thread_data` | #6184, `LocalAlloc` |

## Fields

| Item | File | Address | Bytes | Reads | Proves | Note |
|---|---|---|---|---|---|---|
| CWnd +0x20 | Flights.DLL | `22318e63` | 8b 55 20 | `mov edx,DWORD PTR [ebp+0x20]` | `wnd.window` |  |
| CWnd +0x20 | mfc42.dll | `5f405ee2` | 89 7e 20 | `mov DWORD PTR [esi+0x20],edi` | `wnd.window` | #1651 |
| CDC +4 | SIMSUI.DLL | `204772cf` | 8b 52 04 | `mov edx,DWORD PTR [edx+0x4]` | `dc.output` | for StretchDIBits |
| CDC +4 | mfc42.dll | `5f40303d` | 89 7e 04 | `mov DWORD PTR [esi+0x4],edi` | `dc.output` | #1640 |
| CDC +8 | SIMSUI.DLL | `2047104f` | 8b 56 08 | `mov edx,DWORD PTR [esi+0x8]` | `dc.attribute` | for GetDeviceCaps |
| CDC +8 | mfc42.dll | `5f413067` | 8b 46 08 | `mov eax,DWORD PTR [esi+0x8]` | `dc.attribute` | #5736 |
| CGdiObject +4 | SIMSUI.DLL | `20472883` | 8b 51 04 | `mov edx,DWORD PTR [ecx+0x4]` | `gdi_object.handle` | then #5789 |
| CGdiObject +4 | mfc42.dll | `5f40ed10` | 89 7e 04 | `mov DWORD PTR [esi+0x4],edi` | `gdi_object.handle` | #1641 |
| CObArray +4 | SIMSUI.DLL | `2047181d` | 8b 0d 94 13 49 20 | `mov ecx,DWORD PTR ds:0x20491394` | `array.data` | the font list at `20491390` |
| CObArray +4 | mfc42.dll | `5f45cb8b` | 8b 47 04 | `mov eax,DWORD PTR [edi+0x4]` | `array.data` | #5859 |
| CObArray +8 | SIMSUI.DLL | `2047174f` | a1 98 13 49 20 | `mov eax,ds:0x20491398` | `array.count` |  |
| CObArray +8 | mfc42.dll | `5f45cb7b` | 3b 77 08 | `cmp esi,DWORD PTR [edi+0x8]` | `array.count` | #5859 |
| CUIntArray +4 | mfc42.dll | `5f45d372` | 8b 47 04 | `mov eax,DWORD PTR [edi+0x4]` | `array.data` | #5862 |
| CUIntArray +4 | SIMSUI.DLL | `20479b2d` | 8b 47 60 | `mov eax,DWORD PTR [edi+0x60]` | `array.data` | the array is at font +0x5c |
| CUIntArray +8 | mfc42.dll | `5f45d362` | 3b 77 08 | `cmp esi,DWORD PTR [edi+0x8]` | `array.count` | #5862 |
| CUIntArray +8 | SIMSUI.DLL | `20479dd9` | 8b 4e 08 | `mov ecx,DWORD PTR [esi+0x8]` | `array.count` | before #5862 |
| CObArray +0xc | mfc42.dll | `5f45c9fe` | 89 7e 0c | `mov DWORD PTR [esi+0xc],edi` | `array.max` | #6141 |
| CUIntArray +0xc | mfc42.dll | `5f45d1e5` | 89 7e 0c | `mov DWORD PTR [esi+0xc],edi` | `array.max` | #6144 |
| CObArray +0x10 | mfc42.dll | `5f45c9b7` | 89 46 10 | `mov DWORD PTR [esi+0x10],eax` | `array.grow` | #6141 |
| CUIntArray +0x10 | mfc42.dll | `5f45d19e` | 89 46 10 | `mov DWORD PTR [esi+0x10],eax` | `array.grow` | #6144 |
| CFileException +8 | SIMSUI.DLL | `204771f6` | c7 44 24 20 00 00 00 00 | `mov DWORD PTR [esp+0x20],0x0` | `file_exception.cause` | see Sizes |
| CFileException +0xc | SIMSUI.DLL | `204771fe` | c7 44 24 24 ff ff ff ff | `mov DWORD PTR [esp+0x24],0xffffffff` | `file_exception.os_error` |  |
| CFileException +0x10 | SIMSUI.DLL | `204771d5` | 8d 4c 24 24 | `lea ecx,[esp+0x24]` | `file_exception.file_name` | then #540 |
| CWinThread +0x20 | FLTSIM98.EXE | `0040175a` | 89 0d e8 85 41 00 | `mov DWORD PTR ds:0x4185e8,ecx` | `win_thread.main_window` | application object `4185c8` |
| CWinThread +0x20 | mfc42.dll | `5f402a1c` | 8b 41 20 | `mov eax,DWORD PTR [ecx+0x20]` | `win_thread.main_window` | #3346 |
| CWinThread +0x34 | FLTSIM98.EXE | `004020c7` | 68 fc 85 41 00 | `push 0x4185fc` | `win_thread.message` |  |
| CWinThread +0x34 | mfc42.dll | `5f4011a4` | 8d 7e 34 | `lea edi,[esi+0x34]` | `win_thread.message` | #5307 |
| CWinApp +0x78 | FLTSIM98.EXE | `00401e16` | 8b 0d 40 86 41 00 | `mov ecx,DWORD PTR ds:0x418640` | `win_app.show_command` |  |
| CWinApp +0x78 | mfc42.dll | `5f40b4e6` | 89 48 78 | `mov DWORD PTR [eax+0x78],ecx` | `win_app.show_command` | #1575 |
| Module state +8 | FLTSIM98.EXE | `00401ab0` | 8b 40 08 | `mov eax,DWORD PTR [eax+0x8]` | `module_state.instance` | after #1168 |
| Module state +8 | mfc42.dll | `5f40b4bf` | 89 70 08 | `mov DWORD PTR [eax+0x8],esi` | `module_state.instance` | #1575 |
| Module state +0xc | SIMSUI.DLL | `20475889` | 8b 78 0c | `mov edi,DWORD PTR [eax+0xc]` | `module_state.resources` | after #1168 |
| Module state +0xc | mfc42.dll | `5f40b4c2` | 89 70 0c | `mov DWORD PTR [eax+0xc],esi` | `module_state.resources` | #1575 |
| Module state +0x14 | FLTSIM98.EXE | `0041501d` | 88 48 14 | `mov BYTE PTR [eax+0x14],cl` | `module_state.is_dll` |  |
| Module state +0x14 | mfc42.dll | `5f40b4f5` | 80 78 14 00 | `cmp BYTE PTR [eax+0x14],0x0` | `module_state.is_dll` | #1575 |
| Module state +0x1040 | FLTSIM98.EXE | `00415020` | 89 90 40 10 00 00 | `mov DWORD PTR [eax+0x1040],edx` | `module_state.version` |  |
| Module state +0x1040 | mfc42.dll | `5f451064` | 81 b8 40 10 00 00 a5 01 00 00 | `cmp DWORD PTR [eax+0x1040],0x1a5` | `module_state.version` |  |
| Module state +0x15 | mfc42.dll | `5f40176f` | 80 78 15 00 | `cmp BYTE PTR [eax+0x15],0x0` | `module_state.resources_late` | #1194 |
| Module state +0x1048 | mfc42.dll | `5f4017bd` | 8b b8 48 10 00 00 | `mov edi,DWORD PTR [eax+0x1048]` | `module_state.libraries` | #1194 |
| Module state +0x1050 | mfc42.dll | `5f4017d1` | 8b b8 50 10 00 00 | `mov edi,DWORD PTR [eax+0x1050]` | `module_state.localised` | #1194 |
| Module state +4 | mfc42.dll | `5f46aae1` | 8b 40 04 | `mov eax,DWORD PTR [eax+0x4]` | `module_state.app` | #1199, after #1168 |
| CCmdTarget +0x4 | mfc42.dll | `5f40146c` | 89 46 04 | `mov DWORD PTR [esi+0x4],eax` | `cmd_target.references` | #290 |
| CCmdTarget +0x10 | mfc42.dll | `5f401475` | 89 7e 10 | `mov DWORD PTR [esi+0x10],edi` | `cmd_target.dispatch` | #290 |
| CCmdTarget +0x1c | mfc42.dll | `5f401468` | 89 46 1c | `mov DWORD PTR [esi+0x1c],eax` | `cmd_target.module_state` | #290 |
| CDynLinkLibrary +0x20 | mfc42.dll | `5f40b735` | 89 4e 20 | `mov DWORD PTR [esi+0x20],ecx` | `dyn_link_library.module` | #342 |
| CDynLinkLibrary +0x28 | mfc42.dll | `5f40b741` | 89 4e 28 | `mov DWORD PTR [esi+0x28],ecx` | `dyn_link_library.first_class` | #342 |
| CDynLinkLibrary +0x30 | mfc42.dll | `5f40b747` | 89 46 30 | `mov DWORD PTR [esi+0x30],eax` | `dyn_link_library.first_factory` | #342 |
| CDynLinkLibrary +0x24 | mfc42.dll | `5f40184d` | 8b 5f 24 | `mov ebx,DWORD PTR [edi+0x24]` | `dyn_link_library.resources` | #1194 |
| CDynLinkLibrary +0x38 | mfc42.dll | `5f401834` | 83 7f 38 00 | `cmp DWORD PTR [edi+0x38],0x0` | `dyn_link_library.is_system` | #1194 |
| CDynLinkLibrary +0x3c | mfc42.dll | `5f40183e` | 8b 7f 3c | `mov edi,DWORD PTR [edi+0x3c]` | `dyn_link_library.next` | #1194 |
| Module-thread state +0x28 | mfc42.dll | `5f41a495` | 8b 70 28 | `mov esi,DWORD PTR [eax+0x28]` | `module_thread_state.new_handler` | #823 |
| Thread state +0x4 | mfc42.dll | `5f401092` | 8b 40 04 | `mov eax,DWORD PTR [eax+0x4]` | `thread_state.module_state` | #1168 |
| Thread state +0xc | mfc42.dll | `5f413987` | 8b 46 0c | `mov eax,DWORD PTR [esi+0xc]` | `thread_state.help_path` | #595 |
| Thread state +0x30 | mfc42.dll | `5f41396f` | 8b 46 30 | `mov eax,DWORD PTR [esi+0x30]` | `thread_state.message_hook` | #595 |
| Thread state +0x2c | mfc42.dll | `5f41397c` | 8b 46 2c | `mov eax,DWORD PTR [esi+0x2c]` | `thread_state.cbt_hook` | #595 |
| Thread state +0xcc | mfc42.dll | `5f413957` | 8b 8e cc 00 00 00 | `mov ecx,DWORD PTR [esi+0xcc]` | `thread_state.tooltip` | #595 |
| Module-thread state +0x14 | mfc42.dll | `5f4139f6` | 8b 7e 14 | `mov edi,DWORD PTR [esi+0x14]` | `module_thread_state.handle_maps` | #601 |
| Module-thread state +0x30 | mfc42.dll | `5f4097da` | 8d 4e 30 | `lea ecx,[esi+0x30]` | `module_thread_state.window_map` | #271 |
| Module-thread state +0x4c | mfc42.dll | `5f4097ed` | 8d 4e 4c | `lea ecx,[esi+0x4c]` | `module_thread_state.menu_map` | #271 |
| Module-thread state +0x68 | mfc42.dll | `5f4097fb` | 8d 4e 68 | `lea ecx,[esi+0x68]` | `module_thread_state.tooltip_list` | #271 |
| CWinThread +0x1c | mfc42.dll | `5f40b337` | 8b 5e 1c | `mov ebx,DWORD PTR [esi+0x1c]` | `win_thread.module_state` | #561 |
| CWinThread +0x24 | mfc42.dll | `5f402a15` | 8b 41 24 | `mov eax,DWORD PTR [ecx+0x24]` | `win_thread.active_window` | #3346 |
| CWinThread +0x28 | mfc42.dll | `5f4184dc` | 83 79 28 00 | `cmp DWORD PTR [ecx+0x28],0x0` | `win_thread.auto_delete` | #2396 |
| CWinThread +0x2c | mfc42.dll | `5f40b353` | 89 46 2c | `mov DWORD PTR [esi+0x2c],eax` | `win_thread.handle` | #561 |
| CWinThread +0x30 | mfc42.dll | `5f40b35f` | 89 46 30 | `mov DWORD PTR [esi+0x30],eax` | `win_thread.thread_id` | #561 |
| CWinThread +0x58 | mfc42.dll | `5f413c5e` | 8b 40 58 | `mov eax,DWORD PTR [eax+0x58]` | `win_thread.library_release` | #1577 |
| CWinThread +0x60 | mfc42.dll | `5f40b42a` | 8d 46 60 | `lea eax,[esi+0x60]` | `win_thread.cursor_position` | #2020 |
| CWinThread +0x68 | mfc42.dll | `5f40b43d` | 89 7e 68 | `mov DWORD PTR [esi+0x68],edi` | `win_thread.last_message` | #2020 |
| CWinApp +0x6c | mfc42.dll | `5f40b4d5` | 89 70 6c | `mov DWORD PTR [eax+0x6c],esi` | `win_app.instance` | #1575 |
| CWinApp +0x70 | mfc42.dll | `5f40b4d8` | 89 48 70 | `mov DWORD PTR [eax+0x70],ecx` | `win_app.previous_instance` | #1575 |
| CWinApp +0x74 | mfc42.dll | `5f40b4df` | 89 48 74 | `mov DWORD PTR [eax+0x74],ecx` | `win_app.command_line` | #1575 |
| CWinApp +0x7c | mfc42.dll | `5f40b334` | 89 7e 7c | `mov DWORD PTR [esi+0x7c],edi` | `win_app.app_name` | #561 |
| CWinApp +0x80 | mfc42.dll | `5f409ed9` | ff b3 80 00 00 00 | `push DWORD PTR [ebx+0x80]` | `win_app.registry_key` | #2890 |
| CWinApp +0x84 | mfc42.dll | `5f413ccd` | 8b 8e 84 00 00 00 | `mov ecx,DWORD PTR [esi+0x84]` | `win_app.document_manager` | #815 |
| CWinApp +0x88 | mfc42.dll | `5f461aae` | 89 87 88 00 00 00 | `mov DWORD PTR [edi+0x88],eax` | `win_app.prompt_context` | #6375 |
| CWinApp +0x8c | mfc42.dll | `5f40b565` | 83 be 8c 00 00 00 00 | `cmp DWORD PTR [esi+0x8c],0x0` | `win_app.exe_name` | #5923 |
| CWinApp +0x90 | mfc42.dll | `5f40b5bf` | 83 be 90 00 00 00 00 | `cmp DWORD PTR [esi+0x90],0x0` | `win_app.help_path` | #5923 |
| CWinApp +0x94 | mfc42.dll | `5f40b5ee` | 83 be 94 00 00 00 00 | `cmp DWORD PTR [esi+0x94],0x0` | `win_app.profile` | #5923 |
| CWinApp +0x98 | mfc42.dll | `5f413d14` | 8b 86 98 00 00 00 | `mov eax,DWORD PTR [esi+0x98]` | `win_app.device_mode` | #815 |
| CWinApp +0x9c | mfc42.dll | `5f413d22` | 8b 86 9c 00 00 00 | `mov eax,DWORD PTR [esi+0x9c]` | `win_app.device_names` | #815 |
| CWinApp +0xa4 | mfc42.dll | `5f40612c` | 01 be a4 00 00 00 | `add DWORD PTR [esi+0xa4],edi` | `win_app.wait_count` | #2554 |
| CWinApp +0xa8 | mfc42.dll | `5f406155` | 89 86 a8 00 00 00 | `mov DWORD PTR [esi+0xa8],eax` | `win_app.wait_cursor` | #2554 |
| CWinApp +0xac | mfc42.dll | `5f40d094` | 83 b9 ac 00 00 00 00 | `cmp DWORD PTR [ecx+0xac],0x0` | `win_app.recent_files` | #1089 |
| CWinApp +0xb0 | mfc42.dll | `5f413bd3` | 8b 86 b0 00 00 00 | `mov eax,DWORD PTR [esi+0xb0]` | `win_app.command_info` | #2725 |
| CWinApp +0xb4 | mfc42.dll | `5f413d30` | 66 8b 86 b4 00 00 00 | `mov ax,WORD PTR [esi+0xb4]` | `win_app.app_atom` | #815 |
| CWinApp +0xb6 | mfc42.dll | `5f413d46` | 66 8b 86 b6 00 00 00 | `mov ax,WORD PTR [esi+0xb6]` | `win_app.system_atom` | #815 |
| CWinApp +0xb8 | mfc42.dll | `5f413c18` | 83 be b8 00 00 00 00 | `cmp DWORD PTR [esi+0xb8],0x0` | `win_app.preview_pages` | #5750 |
| CWinApp +0xc0 | mfc42.dll | `5f413bf3` | 8b 86 c0 00 00 00 | `mov eax,DWORD PTR [esi+0xc0]` | `win_app.unload` | #2725 |
| Module state +0x10 | mfc42.dll | `5f40b5bc` | 89 47 10 | `mov DWORD PTR [edi+0x10],eax` | `module_state.app_name` | #5923 |
| Module state +0x3c | mfc42.dll | `5f413c39` | 83 c5 3c | `add ebp,0x3c` | `module_state.unregister_list` | #1577 |
| Module-thread state +0x4 | mfc42.dll | `5f401119` | 8b 40 04 | `mov eax,DWORD PTR [eax+0x4]` | `module_thread_state.thread` | #1175 |
| Thread data +0x4 | mfc42.dll | `5f41419c` | 8b 76 04 | `mov esi,DWORD PTR [esi+0x4]` | `thread_data.next` | #2854 |
| Thread data +0x8 | mfc42.dll | `5f414180` | 3b 5e 08 | `cmp ebx,DWORD PTR [esi+0x8]` | `thread_data.count` | #2854 |
| Thread data +0xc | mfc42.dll | `5f414185` | 8b 46 0c | `mov eax,DWORD PTR [esi+0xc]` | `thread_data.values` | #2854 |
| Slot data +0x0 | mfc42.dll | `5f40a735` | 89 06 | `mov DWORD PTR [esi],eax` | `slot_data.tls_index` | #546 |
| Slot data +0x4 | mfc42.dll | `5f40a71c` | 89 46 04 | `mov DWORD PTR [esi+0x4],eax` | `slot_data.slots_allocated` | #546 |
| Slot data +0x8 | mfc42.dll | `5f40a71f` | c7 46 08 01 00 00 00 | `mov DWORD PTR [esi+0x8],0x1` | `slot_data.slot_rover` | #546 |
| Slot data +0xc | mfc42.dll | `5f40a726` | 89 46 0c | `mov DWORD PTR [esi+0xc],eax` | `slot_data.slot_count` | #546 |
| Slot data +0x10 | mfc42.dll | `5f40a729` | 89 46 10 | `mov DWORD PTR [esi+0x10],eax` | `slot_data.slots` | #546 |
| Slot data +0x14 | mfc42.dll | `5f40a70f` | 89 46 14 | `mov DWORD PTR [esi+0x14],eax` | `slot_data.threads` | #546 |
| Slot data +0x18 | mfc42.dll | `5f40a712` | 89 46 18 | `mov DWORD PTR [esi+0x18],eax` | `slot_data.next_offset` | #546 |
| Slot data +0x1c | mfc42.dll | `5f40a73d` | 8d 46 1c | `lea eax,[esi+0x1c]` | `slot_data.section` | #546 |
| Module state +0x103c | mfc42.dll | `5f40aa6e` | 89 88 3c 10 00 00 | `mov DWORD PTR [eax+0x103c],ecx` | `module_state.window_procedure` | #270 |
| Module state +0x1060 | mfc42.dll | `5f41411a` | 8b 8e 60 10 00 00 | `mov ecx,DWORD PTR [esi+0x1060]` | `module_state.occupancy` | #600 |
| Module state +0x1088 | mfc42.dll | `5f41412f` | 8b 86 88 10 00 00 | `mov eax,DWORD PTR [esi+0x1088]` | `module_state.thread_values` | #600 |
| Module state +0x108c | mfc42.dll | `5f401102` | 05 8c 10 00 00 | `add eax,0x108c` | `module_state.thread_state_slot` | #1169 |
| Module state +0x20 | Alerts.DLL | `2230100c` | 8b 48 20 | `mov ecx,DWORD PTR [eax+0x20]` | `module_state.classes` | raw DllMain |
| Module state +0x20 | mfc42.dll | `5f40b485` | 8b 48 20 | `mov ecx,DWORD PTR [eax+0x20]` | `module_state.classes` | #1182 |
| Module state +0x2c | Alerts.DLL | `2230100f` | 8b 50 2c | `mov edx,DWORD PTR [eax+0x2c]` | `module_state.factories` |  |
| Module state +0x2c | mfc42.dll | `5f40b491` | 8b 48 2c | `mov ecx,DWORD PTR [eax+0x2c]` | `module_state.factories` | #1182 |
| Module state +0x1c | Alerts.DLL | `22301012` | 89 48 1c | `mov DWORD PTR [eax+0x1c],ecx` | `module_state.saved_classes` |  |
| Module state +0x1c | mfc42.dll | `5f40b48b` | 8b 48 1c | `mov ecx,DWORD PTR [eax+0x1c]` | `module_state.saved_classes` | #1182 |
| Module state +0x28 | Alerts.DLL | `22301017` | 89 50 28 | `mov DWORD PTR [eax+0x28],edx` | `module_state.saved_factories` |  |
| Module state +0x28 | mfc42.dll | `5f40b497` | 8b 48 28 | `mov ecx,DWORD PTR [eax+0x28]` | `module_state.saved_factories` | #1182 |

## Records

| Item | File | Address | Bytes | Reads | Proves | Note |
|---|---|---|---|---|---|---|
| CString +0 | mfc42.dll | `5f401417` | 89 06 | `mov DWORD PTR [esi],eax` | `string.text`, `sizeof string` | #540 writes one dword |
| String data, length at -8 | SIMSUI.DLL | `204728a2` | 8b 48 f8 | `mov ecx,DWORD PTR [eax-0x8]` | `string_data.length` |  |
| String data 0xc + text + 1 | mfc42.dll | `5f4033b5` | 8d 46 0d | `lea eax,[esi+0xd]` | `sizeof string_data` | #1585 |
| String data 0xc + text + 1 | mfc42.dll | `5f4033be` | c7 00 01 00 00 00 | `mov DWORD PTR [eax],0x1` | `string_data.references` | #1585 |
| String data 0xc + text + 1 | mfc42.dll | `5f4033c9` | 89 70 04 | `mov DWORD PTR [eax+0x4],esi` | `string_data.length` | #1585 |
| String data 0xc + text + 1 | mfc42.dll | `5f4033cc` | 89 70 08 | `mov DWORD PTR [eax+0x8],esi` | `string_data.room` | #1585 |
| String data 0xc + text + 1 | mfc42.dll | `5f4033d0` | 83 c0 0c | `add eax,0xc` | `sizeof string_data` | #1585 |
| String data, locked below 0 | mfc42.dll | `5f405624` | 83 78 f4 00 | `cmp DWORD PTR [eax-0xc],0x0` | `string_data.references` | #535 |
| Empty string | mfc42.dll | `5f40141d` | b8 c4 86 4c 5f | `mov eax,0x5f4c86c4` | `CD_EMPTY_STRING` | #1158 |
| Empty string | mfc42.dll | `5f40289b` | 3b 35 c0 86 4c 5f | `cmp esi,DWORD PTR ds:0x5f4c86c0` | `CD_EMPTY_DATA` | #5514 never frees it |
| Empty string | mfc42.dll | `5f41aea8` | 68 90 be 4c 5f | `push 0x5f4cbe90` | `CD_EMPTY_TEXT` | #2614 of a locked string |
| AFX_CLASSINIT | SIMSUI.DLL | `20476ad0` | 68 b8 00 49 20 | `push 0x204900b8` | - | the class record |
| AFX_CLASSINIT | SIMSUI.DLL | `20476ad5` | b9 d8 13 49 20 | `mov ecx,0x204913d8` | - | the object |
| AFX_CLASSINIT | mfc42.dll | `5f40ab71` | 8b f9 | `mov edi,ecx` | - | #266 keeps `this` |
| AFX_CLASSINIT | mfc42.dll | `5f40ab81` | ff 74 24 0c | `push DWORD PTR [esp+0xc]` | - | the class record |
| AFX_CLASSINIT | mfc42.dll | `5f40ab85` | 8d 4e 20 | `lea ecx,[esi+0x20]` | `module_state.classes` | list in the module state |
| AFX_CLASSINIT | mfc42.dll | `5f40ab94` | 8b c7 | `mov eax,edi` | - | returns `this` |
| AFX_CLASSINIT | mfc42.dll | `5f4096ac` | 89 34 02 | `mov DWORD PTR [edx+eax*1],esi` | - | #1000: old head into the record's next |
| AFX_CLASSINIT | mfc42.dll | `5f4096af` | 89 01 | `mov DWORD PTR [ecx],eax` | - | #1000: record becomes the head |
| AFX_EXTENSION_MODULE +0x0 | mfc42.dll | `5f40b474` | c7 06 01 00 00 00 | `mov DWORD PTR [esi],0x1` | `extension_module.initialized` | #1182 |
| AFX_EXTENSION_MODULE +0x4 | mfc42.dll | `5f40b47a` | 89 46 04 | `mov DWORD PTR [esi+0x4],eax` | `extension_module.module` | #1182 |
| AFX_EXTENSION_MODULE +0x8 | mfc42.dll | `5f40b47d` | 89 46 08 | `mov DWORD PTR [esi+0x8],eax` | `extension_module.resources` | #1182 |
| AFX_EXTENSION_MODULE +0xc | mfc42.dll | `5f40b488` | 89 4e 0c | `mov DWORD PTR [esi+0xc],ecx` | `extension_module.first_class` | #1182 |
| AFX_EXTENSION_MODULE +0x10 | mfc42.dll | `5f40b494` | 89 4e 10 | `mov DWORD PTR [esi+0x10],ecx` | `extension_module.first_factory` | #1182 |
| AFX_EXTENSION_MODULE 0x14 | Sim.DLL | `223c1047` | 68 38 c1 3c 22 | `push 0x223cc138` | - | the record; the next datum is `223cc14c` |
| AFX_EXTENSION_MODULE 0x14 | Sim.DLL | `223c101b` | 68 4c c1 3c 22 | `push 0x223cc14c` | `sizeof extension_module` | the next datum |
| Message map 8 | mfc42.dll | `5f49c390` | d9 18 40 5f | `0x5f4018d9` | `message_map.base_map` | CDialog's map: getter of the base map |
| Message map 8 | mfc42.dll | `5f49c394` | 98 c3 49 5f | `0x5f49c398` | `message_map.entries`, `sizeof message_map` | its entries |
| Message-map entry +0x0 | mfc42.dll | `5f49fa38` | 11 01 00 00 | `0x111` | `message_entry.message` | CWinApp's first entry |
| Message-map entry +0x4 | mfc42.dll | `5f49fa3c` | 00 00 00 00 | `0x0` | `message_entry.code` | CWinApp's first entry |
| Message-map entry +0x8 | mfc42.dll | `5f49fa40` | 41 e1 00 00 | `0xe141` | `message_entry.id` | CWinApp's first entry |
| Message-map entry +0xc | mfc42.dll | `5f49fa44` | 41 e1 00 00 | `0xe141` | `message_entry.last_id` | CWinApp's first entry |
| Message-map entry +0x10 | mfc42.dll | `5f49fa48` | 0c 00 00 00 | `0xc` | `message_entry.signature` | CWinApp's first entry |
| Message-map entry +0x14 | mfc42.dll | `5f49fa4c` | 88 2e 41 5f | `0x5f412e88` | `message_entry.handler` | CWinApp's first entry |
| Message-map entry 0x18 | mfc42.dll | `5f49fa90` | 00 00 00 00 | `0x0` | `sizeof message_entry` | signature 0 ends it: 3 entries after `5f49fa38` |
| Message-map entry 0x18 | mfc42.dll | `5f49fa78` | 02 00 00 00 | `0x2` | `sizeof message_entry` | the entry before has a signature |
| CRuntimeClass +0x0 | SIMSUI.DLL | `204900b8` | d0 00 49 20 | `0x204900d0` | `runtime_class.name`, `sizeof runtime_class` | CDIB: name |
| CRuntimeClass +0x4 | SIMSUI.DLL | `204900bc` | 10 00 00 00 | `0x10` | `runtime_class.object_size` | CDIB: size |
| CRuntimeClass +0x8 | SIMSUI.DLL | `204900c0` | 00 00 00 00 | `0x0` | `runtime_class.schema` | CDIB: schema |
| CRuntimeClass +0xc | SIMSUI.DLL | `204900c4` | 40 6a 47 20 | `0x20476a40` | `runtime_class.create` | CDIB: create |
| CRuntimeClass +0x10 | SIMSUI.DLL | `204900c8` | a0 6a 47 20 | `0x20476aa0` | `runtime_class.base_class` | CDIB: base getter |
| CRuntimeClass +0x14 | SIMSUI.DLL | `204900cc` | 00 00 00 00 | `0x0` | `runtime_class.next` | CDIB: next, filled by #266 |
| ThrowInfo +0xc | mfc42.dll | `5f4b2cb4` | 90 2c 4b 5f | `0x5f4b2c90` | `throw_info.types` | thrown by #470 |
| List of types | mfc42.dll | `5f4b2c90` | 05 00 00 00 | `0x5` | `type_list.count` |  |
| List of types | mfc42.dll | `5f4b2c9c` | 78 fc 4a 5f | `0x5f4afc78` | `type_list.types` | third: CException |
| Catchable type +0x0 | mfc42.dll | `5f4afc78` | 01 00 00 00 | `0x1` | `catchable_type.flags` | flags |
| Catchable type +0x4 | mfc42.dll | `5f4afc7c` | 08 81 4c 5f | `0x5f4c8108` | `catchable_type.type_name` | type name record |
| Catchable type +0x8 | mfc42.dll | `5f4afc80` | 00 00 00 00 | `0x0` | `catchable_type.displacement` | displacement |
| Catchable type +0xc | mfc42.dll | `5f4afc84` | ff ff ff ff | `0xffffffff` | `catchable_type.virtual_base` | virtual base |
| Catchable type +0x10 | mfc42.dll | `5f4afc88` | 00 00 00 00 | `0x0` | `catchable_type.virtual_displacement` |  |
| Catchable type +0x14 | mfc42.dll | `5f4afc8c` | 04 00 00 00 | `0x4` | `catchable_type.object_size` | size |
| Type name record | mfc42.dll | `5f4c8110` | 2e 50 41 56 43 45 78 63 ... | `'.PAVCException@@'` | `type_name.text` | MFC |
| Type name record | World.DLL | `22414150` | 2e 50 41 56 43 45 78 63 ... | `'.PAVCException@@'` | `type_name.text` | World's catch |

## Vtables

| Item | File | Address | Bytes | Reads | Proves | Note |
|---|---|---|---|---|---|---|
| CException 7 slots | mfc42.dll | `5f4980a4` | `5f4980a4` to `5f4980bc` | `7 code pointers` | `SLOTS_EXCEPTION` | the dword at `5f4980c0` is not one |
| CFileException 7 slots | mfc42.dll | `5f4982cc` | `5f4982cc` to `5f4982e4` | `7 code pointers` | `SLOTS_FILE_EXCEPTION` | the dword at `5f4982e8` is not one |
| CFile 23 slots | mfc42.dll | `5f49826c` | `5f49826c` to `5f4982c4` | `23 code pointers` | `SLOTS_FILE` | the dword at `5f4982c8` is not one |
| CDC 31 slots | mfc42.dll | `5f49d88c` | `5f49d88c` to `5f49d904` | `31 code pointers` | `SLOTS_DC` | the dword at `5f49d908` is not one |
| CWnd 48 slots | mfc42.dll | `5f498d7c` | `5f498d7c` to `5f498e38` | `48 code pointers` | `SLOTS_WND` | the dword at `5f498e3c` is not one |
| CStatic 48 slots | mfc42.dll | `5f49ae7c` | `5f49ae7c` to `5f49af38` | `48 code pointers` | `SLOTS_STATIC` | the dword at `5f49af3c` is not one |
| CEdit 48 slots | mfc42.dll | `5f49b1e4` | `5f49b1e4` to `5f49b2a0` | `48 code pointers` | `SLOTS_EDIT` | the dword at `5f49b2a4` is not one |
| CScrollBar 48 slots | mfc42.dll | `5f49b2b4` | `5f49b2b4` to `5f49b370` | `48 code pointers` | `SLOTS_SCROLL_BAR` | the dword at `5f49b374` is not one |
| CSpinButtonCtrl 48 slots | mfc42.dll | `5f49bacc` | `5f49bacc` to `5f49bb88` | `48 code pointers` | `SLOTS_SPIN_BUTTON` | the dword at `5f49bb8c` is not one |
| CRichEditCtrl 48 slots | mfc42.dll | `5f49c09c` | `5f49c09c` to `5f49c158` | `48 code pointers` | `SLOTS_RICH_EDIT` | the dword at `5f49c15c` is not one |
| CButton 49 slots | mfc42.dll | `5f49af4c` | `5f49af4c` to `5f49b00c` | `49 code pointers` | `SLOTS_BUTTON` | the dword at `5f49b010` is not one |
| CComboBox 52 slots | mfc42.dll | `5f49b104` | `5f49b104` to `5f49b1d0` | `52 code pointers` | `SLOTS_COMBO_BOX` | the dword at `5f49b1d4` is not one |
| CListBox 54 slots | mfc42.dll | `5f49b01c` | `5f49b01c` to `5f49b0f0` | `54 code pointers` | `SLOTS_LIST_BOX` | the dword at `5f49b0f4` is not one |
| CCheckListBox 55 slots | mfc42.dll | `5f4a83bc` | `5f4a83bc` to `5f4a8494` | `55 code pointers` | `SLOTS_CHECK_LIST_BOX` | the dword at `5f4a8498` is not one |
| CDialog 54 slots | mfc42.dll | `5f49c49c` | `5f49c49c` to `5f49c570` | `54 code pointers` | `SLOTS_DIALOG` | the dword at `5f49c574` is not one |
| CWinApp 41 slots | mfc42.dll | `5f49fac4` | `5f49fac4` to `5f49fb64` | `41 code pointers` | `SLOTS_WIN_APP` | the dword at `5f49fb68` is not one |
| CDialog 54 slots | SIMSUI.DLL | `20485fc4` | e4 2e 48 20 | `0x20482ee4` | `SLOTS_DIALOG` | CSimsDialog: slot 53 is still an import |
| CDialog 54 slots | SIMSUI.DLL | `20485fc8` | 10 16 47 20 | `0x20471610` | `SLOTS_DIALOG` | slot 54 is SIMSUI's first own |
| CDialog 54 slots | Flights.DLL | `22313b18` | ff 97 d8 00 00 00 | `call DWORD PTR [edi+0xd8]` | `SLOTS_DIALOG` | a call of that slot |
| CWnd +4 | Alerts.DLL | `22302598` | ff 50 04 | `call DWORD PTR [eax+0x4]` | `WND_DELETE` |  |
| CWnd +0x60 | FLTSIM98.EXE | `00401ead` | ff 52 60 | `call DWORD PTR [edx+0x60]` | `WND_DESTROY_WINDOW` |  |
| CDialog +0xcc | mpdialog.dll | `22341c12` | ff a0 cc 00 00 00 | `jmp DWORD PTR [eax+0xcc]` | `DIALOG_ON_OK` |  |
| CDialog +0xd0 | Flights.DLL | `22312e72` | ff 92 d0 00 00 00 | `call DWORD PTR [edx+0xd0]` | `DIALOG_ON_CANCEL` |  |
| CDC +0x28 | SIMSUI.DLL | `204799f9` | ff 55 28 | `call DWORD PTR [ebp+0x28]` | `DC_RESTORE` |  |
| CDC +0x2c | SIMSUI.DLL | `204798a9` | ff 55 2c | `call DWORD PTR [ebp+0x2c]` | `DC_SELECT_STOCK_OBJECT` |  |
| CDC +0x30 | SIMSUI.DLL | `20479897` | ff 55 30 | `call DWORD PTR [ebp+0x30]` | `DC_SELECT_FONT` |  |
| CDC +0x34 | SIMSUI.DLL | `204792b3` | ff 53 34 | `call DWORD PTR [ebx+0x34]` | `DC_SET_BACK_COLOUR` |  |
| CDC +0x38 | SIMSUI.DLL | `204792aa` | ff 53 38 | `call DWORD PTR [ebx+0x38]` | `DC_SET_TEXT_COLOUR` |  |
| CDC +0x70 | SIMSUI.DLL | `20479a67` | ff 52 70 | `call DWORD PTR [edx+0x70]` | `DC_DRAW_TEXT` |  |
| CFile +0x14 | SIMSUI.DLL | `20476d92` | ff 56 14 | `call DWORD PTR [esi+0x14]` | `FILE_POSITION` |  |
| CFile +0x30 | SIMSUI.DLL | `20476df9` | ff 56 30 | `call DWORD PTR [esi+0x30]` | `FILE_SEEK` |  |
| CFile +0x3c | SIMSUI.DLL | `20476d95` | 8b 5e 3c | `mov ebx,DWORD PTR [esi+0x3c]` | `FILE_READ` |  |
| CWinApp +0x94 | mfc42.dll | `5f46aaef` | ff 92 94 00 00 00 | `call DWORD PTR [edx+0x94]` | `WIN_APP_DO_MESSAGE_BOX` | #1199 |
| CException +0x14 | mfc42.dll | `5f45efa0` | ff 50 14 | `call DWORD PTR [eax+0x14]` | `EXCEPTION_GET_ERROR_MESSAGE` | #5651 |
| CWinApp +0x70 | FLTSIM98.EXE | `00401131` | ff 50 70 | `call DWORD PTR [eax+0x70]` | `WIN_APP_CALLED_BY_EXE` |  |

## Module state +0x20 in the other raw DllMains

| Item | File | Address | Bytes | Reads | Proves | Note |
|---|---|---|---|---|---|---|
| Module state +0x20 | SIMSUI.DLL | `2047167c` | 8b 48 20 | `mov ecx,DWORD PTR [eax+0x20]` | `module_state.classes` |  |
| Module state +0x20 | World.DLL | `223f100c` | 8b 48 20 | `mov ecx,DWORD PTR [eax+0x20]` | `module_state.classes` |  |
| Module state +0x20 | Options.DLL | `2239100c` | 8b 48 20 | `mov ecx,DWORD PTR [eax+0x20]` | `module_state.classes` |  |
| Module state +0x20 | Flights.DLL | `2231100c` | 8b 48 20 | `mov ecx,DWORD PTR [eax+0x20]` | `module_state.classes` |  |
| Module state +0x20 | Views.DLL | `223e100c` | 8b 48 20 | `mov ecx,DWORD PTR [eax+0x20]` | `module_state.classes` |  |
| Module state +0x20 | mpdialog.dll | `2234100c` | 8b 48 20 | `mov ecx,DWORD PTR [eax+0x20]` | `module_state.classes` |  |
| Module state +0x20 | Help.DLL | `2233100c` | 8b 48 20 | `mov ecx,DWORD PTR [eax+0x20]` | `module_state.classes` |  |
