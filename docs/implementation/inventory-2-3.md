# Internal functions of 2.3: one owner each

Replaces the owner column of Story 2.1's `inventory-2-8.md` for its 111 rows marked 2.3a or 2.3b. Addresses are in `cd/mfc42.dll`. Ordinals of the 240 keep the owner in `docs/modules/mfc42.md`. Vtables, class records and storage stay the CD copy's until 2.8, whoever writes the functions they point at.

| New owner | Functions | Instructions |
|---|---|---|
| 2.3a | 29 | 694 |
| 2.3b | 28 | 190 |
| 2.4a | 42 | 378 |
| 2.8a | 12 | 121 |
| all | 111 | 1383 |

| Address | CD ordinal | Instructions | Was | Owner | Reason |
|---|---|---|---|---|---|
| `5f4010fd` | #1169 | 6 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f40141d` | #1158 | 2 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f401423` |  | 1 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f401731` | #501 | 11 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f401754` | #1194 | 145 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f401dfe` | #2827 | 272 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f402896` | #5514 | 14 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f4028e3` | #2068 | 21 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f40297a` | #4045 | 12 | 2.3b | 2.3b | called directly by a 2.3b ordinal |
| `5f402c46` | #5513 | 21 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f4033a5` | #1585 | 22 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f40365d` | #1636 | 18 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f40368a` | #1584 | 17 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f40978b` | #2204 | 16 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f4097bf` | #271 | 31 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f40bde4` |  | 2 | 2.3a | 2.3b | CObject: vtable, destructor, delete or base getter, shared by every class |
| `5f40e7a9` | #2027 | 26 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f40e7e8` | #2028 | 39 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f40f803` | #1589 | 32 | 2.3a | 2.3a | called directly by a 2.3a ordinal |
| `5f410c0f` | #5600 | 14 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f410c2f` | #773 | 15 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f410d92` | #2851 | 8 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f4139af` | #826 | 5 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f4139c3` |  | 10 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f4139de` | #601 | 81 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f413ab0` | #696 | 15 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f413ae3` |  | 19 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f413b81` |  | 10 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f413b9c` |  | 2 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f414822` |  | 39 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f414895` |  | 12 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f416204` | #5621 | 15 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f417349` |  | 24 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f41f6d0` |  | 3 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f4219d7` |  | 12 | 2.3a | 2.3b | CObject: vtable, destructor, delete or base getter, shared by every class |
| `5f4219f9` | #1635 | 1 | 2.3a | 2.3b | CObject: vtable, destructor, delete or base getter, shared by every class |
| `5f4219fa` | #2596 | 1 | 2.3a | 2.3b | CObject: vtable, destructor, delete or base getter, shared by every class |
| `5f4219fd` |  | 11 | 2.3b | 2.3b | CException: vtable or class-record function |
| `5f421a51` | #827 | 4 | 2.3b | 2.3b | CObject: vtable, destructor, delete or base getter, shared by every class |
| `5f421cce` |  | 10 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f45a2b4` |  | 11 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f45a3dd` |  | 30 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f45a41d` |  | 5 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f45a42a` |  | 10 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f45a447` |  | 7 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f45a47b` |  | 1 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f45a481` |  | 1 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f45a487` |  | 1 | 2.3a | 2.8a | compiler or C runtime support (import thunks, array unwinding, type_info): our compiler supplies its own; never a private row |
| `5f45ef64` | #3126 | 13 | 2.3b | 2.3b | CException: vtable or class-record function |
| `5f45efea` | #1201 | 3 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f46aaae` | #1199 | 32 | 2.3b | 2.3b | called directly by a 2.3b ordinal |
| `5f473d21` |  | 2 | 2.3b | 2.3b | CException: vtable or class-record function |
| `5f473d27` | #3613 | 2 | 2.3b | 2.3b | CException: vtable or class-record function |
| `5f473e4b` | #2225 | 17 | 2.3b | 2.3b | CObArray or CUIntArray: vtable or class-record function |
| `5f473e7d` |  | 2 | 2.3b | 2.3b | CObArray or CUIntArray: vtable or class-record function |
| `5f473e83` | #3662 | 2 | 2.3b | 2.3b | CObArray or CUIntArray: vtable or class-record function |
| `5f473efd` |  | 2 | 2.3b | 2.3b | CObArray or CUIntArray: vtable or class-record function |
| `5f473f03` | #3735 | 2 | 2.3b | 2.3b | CObArray or CUIntArray: vtable or class-record function |
| `5f473fbd` |  | 2 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f473fc3` | #3702 | 2 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f474024` |  | 2 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f47402a` | #3643 | 2 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f48decb` |  | 24 | 2.3a | 2.4a | CPtrList and CMapPtrToPtr: first used by the thread state |
| `5f48e0e7` |  | 24 | 2.3b | 2.3b | CObArray or CUIntArray: vtable or class-record function |
| `5f48e4b0` |  | 24 | 2.3b | 2.3b | CObArray or CUIntArray: vtable or class-record function |
| `5f48f186` | #664 | 2 | 2.3b | 2.3b | CObject: vtable, destructor, delete or base getter, shared by every class |
| `5f48f1d2` | #714 | 2 | 2.3a | 2.3b | CObject: vtable, destructor, delete or base getter, shared by every class |
| `5f48f43b` |  | 2 | 2.3b | 2.3b | unwind code of `5f45c970`: part of its body, never a private row |
| `5f48f443` |  | 3 | 2.3b | 2.3b | unwind code of `5f45c970`: part of its body, never a private row |
| `5f48f44d` |  | 3 | 2.3b | 2.3b | unwind code of `5f473e4b`: part of its body, never a private row |
| `5f48f456` |  | 3 | 2.3b | 2.3b | unwind code of `5f473e4b`: part of its body, never a private row |
| `5f48f49f` |  | 2 | 2.3b | 2.3b | unwind code of `5f416e64`: part of its body, never a private row |
| `5f48f4a7` |  | 3 | 2.3b | 2.3b | unwind code of `5f416e64`: part of its body, never a private row |
| `5f48f4fb` |  | 2 | 2.3a | 2.4a | unwind code of `5f410c2f`: part of its body, never a private row |
| `5f48f503` |  | 3 | 2.3a | 2.4a | unwind code of `5f410c2f`: part of its body, never a private row |
| `5f48f58e` |  | 2 | 2.3a | 2.4a | unwind code of `5f413ab0`: part of its body, never a private row |
| `5f48f596` |  | 3 | 2.3a | 2.4a | unwind code of `5f413ab0`: part of its body, never a private row |
| `5f48f696` |  | 2 | 2.3a | 2.3a | unwind code of `5f416463`: part of its body, never a private row |
| `5f48f69e` |  | 7 | 2.3a | 2.3a | unwind code of `5f416463`: part of its body, never a private row |
| `5f48f6b1` |  | 3 | 2.3a | 2.3a | unwind code of `5f416463`: part of its body, never a private row |
| `5f48f705` |  | 2 | 2.3a | 2.3a | unwind code of `5f45a69a`: part of its body, never a private row |
| `5f48f70d` |  | 7 | 2.3a | 2.3a | unwind code of `5f45a69a`: part of its body, never a private row |
| `5f48f720` |  | 3 | 2.3a | 2.3a | unwind code of `5f45a69a`: part of its body, never a private row |
| `5f48f72a` |  | 2 | 2.3a | 2.3a | unwind code of `5f40f772`: part of its body, never a private row |
| `5f48f732` |  | 7 | 2.3a | 2.3a | unwind code of `5f40f772`: part of its body, never a private row |
| `5f48f745` |  | 3 | 2.3a | 2.3a | unwind code of `5f40f772`: part of its body, never a private row |
| `5f48f74f` |  | 2 | 2.3a | 2.3a | unwind code of `5f45a6fc`: part of its body, never a private row |
| `5f48f757` |  | 7 | 2.3a | 2.3a | unwind code of `5f45a6fc`: part of its body, never a private row |
| `5f48f76a` |  | 3 | 2.3a | 2.3a | unwind code of `5f45a6fc`: part of its body, never a private row |
| `5f48f774` |  | 2 | 2.3a | 2.3a | unwind code of `5f40f83e`: part of its body, never a private row |
| `5f48f77c` |  | 7 | 2.3a | 2.3a | unwind code of `5f40f83e`: part of its body, never a private row |
| `5f48f78f` |  | 3 | 2.3a | 2.3a | unwind code of `5f40f83e`: part of its body, never a private row |
| `5f48f799` |  | 2 | 2.3a | 2.3a | unwind code of `5f45a811`: part of its body, never a private row |
| `5f48f7a1` |  | 3 | 2.3a | 2.3a | unwind code of `5f45a811`: part of its body, never a private row |
| `5f48f82f` | #712 | 2 | 2.3a | 2.4a | thread state and its base class (CNoTrackObject): accessor, constructor, destructor, delete |
| `5f48f87a` |  | 2 | 2.3a | 2.4a | unwind code of `5f4097bf`: part of its body, never a private row |
| `5f48f87f` |  | 3 | 2.3a | 2.4a | unwind code of `5f4097bf`: part of its body, never a private row |
| `5f48f88a` |  | 3 | 2.3a | 2.4a | unwind code of `5f4097bf`: part of its body, never a private row |
| `5f48f895` |  | 3 | 2.3a | 2.4a | unwind code of `5f4097bf`: part of its body, never a private row |
| `5f48f89f` |  | 2 | 2.3a | 2.4a | unwind code of `5f4139de`: part of its body, never a private row |
| `5f48f8a4` |  | 3 | 2.3a | 2.4a | unwind code of `5f4139de`: part of its body, never a private row |
| `5f48f8af` |  | 3 | 2.3a | 2.4a | unwind code of `5f4139de`: part of its body, never a private row |
| `5f48f8ba` |  | 3 | 2.3a | 2.4a | unwind code of `5f4139de`: part of its body, never a private row |
| `5f48f8c5` |  | 3 | 2.3a | 2.4a | unwind code of `5f4139de`: part of its body, never a private row |
| `5f48f8f4` |  | 3 | 2.3a | 2.4a | unwind code of `5f40978b`: part of its body, never a private row |
| `5f48f8fd` |  | 3 | 2.3a | 2.4a | unwind code of `5f40978b`: part of its body, never a private row |
| `5f48f907` |  | 2 | 2.3a | 2.4a | unwind code of `5f413ae3`: part of its body, never a private row |
| `5f48f90f` |  | 3 | 2.3a | 2.4a | unwind code of `5f413ae3`: part of its body, never a private row |
| `5f48f91a` |  | 3 | 2.3a | 2.4a | unwind code of `5f413ae3`: part of its body, never a private row |
| `5f491387` |  | 2 | 2.3b | 2.3b | unwind code of `5f46aaae`: part of its body, never a private row |
| `5f49138f` |  | 3 | 2.3b | 2.3b | unwind code of `5f46aaae`: part of its body, never a private row |
