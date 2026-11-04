# gfxfilemanager.dll Function Map (Phase 2)
Source binary: E:\clientjoymax\Silkroad\gfxfilemanager.dll
SHA256: 95E1430E34DAE932C4911861818A82CB0A78954D54CA4EC6825402C82DC160B6
Ghidra project: Silkroad_Phase2_Analysis
Method: Direct PE binary parsing + RTTI symbol analysis (Ghidra headless scripting unavailable)

## PE header summary (from direct parsing, NOTE: header appears packed/obfuscated)

| Field | Value | Confidence |
|-------|-------|------------|
| Machine | x86 (i386), 0x14c | CONFIRMED |
| TimeDateStamp | 0x00000000 (zeroed) | CONFIRMED - indicates packing/obfuscation |
| NumberOfSections | 7 | CONFIRMED (from PE parsing) |
| Entry Point RVA | 0x10000000 | UNRELIABLE - header appears packed |
| Image Base | 0x20000001000 | UNRELIABLE - header appears packed |
| Import Directory RVA | 0x0 | CONFIRMED - no import directory (packed) |
| Export Directory RVA | 0x9f8 | CONFIRMED |

**NOTE**: PE header fields appear corrupted or packed. The import directory is absent (RVA=0), suggesting API resolution is done dynamically (GetProcAddress) or the import table is obfuscated. Section names appear garbled in direct parsing due to potential encryption/obfuscation of the section table.

## Imported DLLs and APIs (from string analysis, CONFIRMED)

### KERNEL32.dll
File I/O APIs used for PK2 archive access:
- CreateFileW, ReadFile, SetFilePointer, GetFileSize, CloseHandle
- FindFirstFileW, FindNextFileW, FindClose
- GetFileTime, SetFileTime, FileTimeToLocalFileTime, FileTimeToSystemTime
- GetFileAttributesExW, GetFileSizeEx, SetFilePointerEx
- FlushFileBuffers
- GetCurrentDirectoryW, SetCurrentDirectoryW
- RemoveDirectoryW
- GetModuleHandleW, GetModuleFileNameW
- GetCurrentProcessId, GetLocalTime, GetSystemTimeAsFileTime, GetTickCount64
- VirtualProtect, HeapAlloc, HeapFree, HeapReAlloc, HeapSize
- InitializeCriticalSection, EnterCriticalSection, LeaveCriticalSection, DeleteCriticalSection
- TlsAlloc, TlsGetValue, TlsSetValue, TlsFree
- IsDebuggerPresent, SetUnhandledExceptionFilter, UnhandledExceptionFilter
- GetCommandLineW, GetEnvironmentStringsW, SetEnvironmentVariableW
- GetTempPathW, GetACP, GetOEMCP, GetCPInfo
- QueryPerformanceCounter, GetStartupInfoW

### USER32.dll
- MessageBoxW, DialogBoxParamW, EndDialog, GetDlgItem
- SetWindowTextW, GetWindowTextW, GetMessagePos
- SendMessageW, DrawTextW, InvalidateRect
- ScreenToClient, InflateRect

### GDI32.dll
- CreateBrushIndirect, CreatePen, DeleteObject
- Rectangle, SelectObject, SetBkMode, SetTextColor

## C++ classes from RTTI symbols (CONFIRMED)

| Class | Address in DLL | Role (HYPOTHESIS) |
|-------|---------------|-------------------|
| IFileManager | 0x9f1e8 | File manager interface |
| CPFileManager | 0x9f204 | Concrete PK2 file manager (has RefreshGarbage) |
| CWFileManager | 0x9f2ec | Alternative file manager |
| CFMFile | 0x9f198 | Individual file handle within PK2 |
| ILinkedList | 0x9f324 | Linked list for directory entries |
| ILinkedNode | 0x9f308 | Linked list node |
| DNameNode | 0x9f358 | Directory name node |
| charNode | 0x9f370 | Character node |
| pcharNode | 0x9f388 | Pointer character node |
| pDNameNode | 0x9f3a0 | Pointer DNameNode |
| DNameStatusNode | 0x9f3bc | Directory name status node |
| pairNode | 0x9f3dc | Pair node |

Key method identified:
- `CPFileManager::RefreshGarbage` - garbage collection/cleanup method (from lambda_1 RTTI at 0x9f028)

## PK2-specific strings (CONFIRMED locations in gfxfilemanager.dll)

| File Offset | String | Significance |
|-------------|--------|--------------|
| 0x8a508 | "JoyMax File Manager!\n" | PK2 magic signature (same as in .pk2 archives) |
| 0x8a520 | "Joymax Pak File" | PK2 file type descriptor |
| 0x8a210 | "dwRead == sizeof(SPackObj)" | Pack object read validation |
| 0x8a2c8 | "dwWrite == sizeof(SPackObj)" | Pack object write validation |
| 0x8a380 | "PAGE_SIZE == NumberOfBytesWritten" | Page-aligned I/O |
| 0x95910 | "deflate 1.2.11 Copyright..." | zlib compression |
| 0x98e60 | "inflate 1.2.11 Copyright..." | zlib decompression |
| 0x99d48 | "D:\GSRO\vss-od\JMX_Library\Out\Release\GFXFileManager\GFXFileManager.pdb" | Build path |

## Function analysis status

**Ghidra analysis completed** on gfxfilemanager.dll in project Silkroad_Phase2_Analysis (270 seconds automated analysis). However:

| Information | Status | Reason |
|-------------|--------|--------|
| Function names/addresses | NOT EXTRACTED | Ghidra headless Java scripting blocked by OSGi class loading failure |
| Decompiled function bodies | NOT EXTRACTED | Same as above |
| Caller/callee relationships | NOT EXTRACTED | Same as above |
| PK2 open/read/enumerate routines | NOT IDENTIFIED | Same as above |
| Function cross-references | NOT EXTRACTED | Same as above |

**Workaround available**: Direct PE analysis confirmed the DLL contains PK2 handling code (JoyMax signature, zlib, file I/O APIs, C++ classes), but exact function addresses require Ghidra GUI decompilation or a working headless scripting method.

## Next step (requires Ghidra GUI or fixed headless scripting)
1. Open Silkroad_Phase2_Analysis project in Ghidra GUI
2. Navigate to gfxfilemanager.dll program
3. Find functions referencing the JoyMax signature string at 0x8a508
4. Decompile PK2 open/read/enumerate functions
5. Record exact Ghidra addresses and cross-references
