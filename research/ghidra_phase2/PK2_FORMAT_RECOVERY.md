# PK2 Format Recovery Report (Phase 2)
Source binary: E:\clientjoymax\Silkroad\gfxfilemanager.dll
SHA256: 95E1430E34DAE932C4911861818A82CB0A78954D54CA4EC6825402C82DC160B6
Ghidra project: Silkroad_Phase2_Analysis
Analysis: Direct PE binary parsing (Ghidra headless scripting unavailable due to OSGi limitation)

## CONFIRMED: gfxfilemanager.dll is the PK2 archive handler

### JoyMax signature embedded in DLL
At file offset 0x8a508, the DLL contains the exact PK2 magic signature:
```
JoyMax File Manager!\n
```
Followed immediately by:
```
Joymax Pak File
```
This confirms gfxfilemanager.dll is the PK2 archive reader/writer. The same signature appears at the start of every .pk2 archive (Media.pk2, Data.pk2, Map.pk2, Music.pk2, Particles.pk2).

### Compression: zlib 1.2.11 (CONFIRMED)
The DLL contains zlib 1.2.11 strings:
- `0x95910`: "deflate 1.2.11 Copyright 1995-2017 Jean-loup Gailly and Mark Adler"
- `0x98e60`: "inflate 1.2.11 Copyright 1995-2017 Mark Adler"

This means PK2 file entries are compressed using zlib deflate/inflate. The server reconstruction will need zlib decompression to read PK2 contents.

### PK2 file I/O API usage (CONFIRMED from import strings)
The DLL imports/uses these Windows file APIs:
- CreateFileW, ReadFile, SetFilePointer, GetFileSize, CloseHandle
- FindFirstFileW, FindNextFileW, FindClose
- GetFileTime, SetFileTime, FileTimeToLocalFileTime
- GetFileAttributesExW, GetFileSizeEx, SetFilePointerEx
- FlushFileBuffers

These are used for opening PK2 archives, reading headers, traversing entries, and extracting files.

### Pack object structure hints
Strings at:
- `0x8a210`: "dwRead == sizeof(SPackObj)"
- `0x8a2c8`: "dwWrite == sizeof(SPackObj)"
- `0x8a380`: "PAGE_SIZE == NumberOfBytesWritten"

These reference an `SPackObj` structure, suggesting the PK2 format uses a pack object with read/write operations and page-aligned I/O.

### C++ class hierarchy (from RTTI symbols, CONFIRMED)
The DLL contains RTTI type information for these classes:
- `IFileManager` - file manager interface
- `CPFileManager` - concrete file manager (has `RefreshGarbage` method)
- `CWFileManager` - another concrete file manager
- `CFMFile` - file class
- `ILinkedList`, `ILinkedNode` - linked list for directory traversal
- `DNameNode`, `charNode`, `pcharNode`, `pDNameNode`, `DNameStatusNode`, `pairNode` - name/node structures for directory entries

This confirms an object-oriented design: file manager opens PK2 archives, traverses directory entries (linked list), and extracts individual files.

### Build provenance (CONFIRMED)
PDB path string at `0x99d48`:
```
D:\GSRO\vss-od\JMX_Library\Out\Release\GFXFileManager\GFXFileManager.pdb
```
This confirms the DLL was built by JoyMax/Wemade as part of the JMX_Library project, in the GFXFileManager component.

### Digital signature (CONFIRMED)
The DLL is digitally signed by DigiCert for "Wemade Max Co., Ltd." - confirming it's an official JoyMax/Wemade component.

## PK2 format hypothesis (UNVERIFIED - needs Ghidra decompilation)

Based on the evidence above, the PK2 format likely has:
1. **Header**: "JoyMax File Manager!\n" magic (21 bytes) + fixed fields (including 0x30DAD8 constant at offset 0x23 observed in Phase 1)
2. **Directory/index section**: Contains file entries with names, offsets, sizes (stored as linked list of DNameNode structures)
3. **File data section**: Individual files compressed with zlib deflate
4. **SPackObj structure**: Pack object for read/write operations

## What still needs Ghidra decompilation (BLOCKED - see below)
- Exact PK2 header structure (all fields and their meanings)
- Directory entry format (name encoding, offset/size fields, compression flags)
- SPackObj structure layout
- The actual PK2 open/read/enumerate function addresses
- Whether entries are individually compressed or the whole archive is compressed

## Ghidra analysis status
- gfxfilemanager.dll imported and analyzed in Ghidra project Silkroad_Phase2_Analysis
- Analysis completed successfully (270 seconds of automated analysis)
- **Cannot extract function addresses, decompilation, or caller/callee maps** because Ghidra 12.1.2 headless mode cannot run Java scripts (OSGi class loading failure affects ALL Java scripts, including built-in ones)
- Beanshell (.bsh) scripts are not found by analyzeHeadless
- The Ghidra GUI would be needed to manually inspect functions and decompile them
