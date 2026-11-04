# Client-to-Subsystem Evidence Matrix (Mission 6 - Updated for Phase 2)
Traceability matrix: executable/archive -> internal file/function -> Ghidra address/refs -> runtime observation -> subsystem -> confidence -> missing evidence/next investigation.

Source client: E:\clientjoymax\Silkroad (sro_client.exe Build 692, silkroad.exe launcher, 5 PK2 archives).
Ghidra project: E:\clientjoymax\Silkroad\_server_reconstruction_v2\research\ghidra_phase2 / Silkroad_Phase2_Analysis
Existing project (NOT touched): E:\ghidra_isr_work / isro_ws1.

Confidence scale: CONFIRMED = directly observed; PARTIAL = strong hypothesis with some evidence; UNKNOWN = no evidence yet.

## KEY FINDINGS FROM PHASE 2

### gfxfilemanager.dll is the PK2 archive handler (CONFIRMED)
- JoyMax PK2 signature "JoyMax File Manager!\n" found at DLL file offset 0x8a508
- "Joymax Pak File" string at DLL offset 0x8a520
- zlib 1.2.11 (inflate/deflate) strings at DLL offsets 0x95910 and 0x98e60
- C++ classes: CPFileManager, CWFileManager, IFileManager, CFMFile, ILinkedList, DNameNode, etc.
- PDB path: D:\GSRO\vss-od\JMX_Library\Out\Release\GFXFileManager\GFXFileManager.pdb
- Digitally signed by DigiCert for Wemade Max Co., Ltd.
- File I/O APIs: CreateFileW, ReadFile, SetFilePointer, GetFileSize, CloseHandle, etc.

### Ghidra headless scripting limitation (CONFIRMED)
- Ghidra 12.1.2 headless mode cannot run Java scripts (OSGi class loading failure affects ALL scripts)
- Beanshell (.bsh) scripts not found by analyzeHeadless
- gfxfilemanager.dll WAS analyzed (270 seconds, succeeded) but function addresses/decompilation cannot be extracted through headless
- Ghidra GUI required to extract function-level details

## Traceability matrix

| Subsystem | Executable / archive | Internal file or function | Ghidra address & refs | Runtime observation | Confidence | Missing evidence & next investigation |
|-----------|----------------------|---------------------------|-----------------------|---------------------|------------|---------------------------------------|
| Certification | silkroad.exe / sro_client.exe | auth/cert validation routine | NOT RECOVERED (packed) | None | UNKNOWN | Ghidra disassembly of silkroad.exe/sro_client.exe; locate cert validation + any hardcoded certs/keys. DLLs are DigiCert-signed. |
| Gateway | sro_client.exe | initial TCP connect to gateway | NOT RECOVERED (packed) | T1: NO outbound TCP from sro_client.exe in 12 s cold launch | PARTIAL (no startup connection observed) | Runtime T3 with live gateway server; Ghidra to find connect() target IP/port resolution. |
| Agent | sro_client.exe | in-game agent / game loop | NOT RECOVERED (packed) | None | UNKNOWN | Ghidra disassembly; locate main loop, update/render. |
| Download / Patch | silkroad.exe (launcher) | patch/download logic, dirlist.txt consumption | NOT RECOVERED (packed) | None (launcher not launched in T1) | UNKNOWN | Launch silkroad.exe (T2), observe patch server connections + dirlist.txt usage; Ghidra. |
| Character Creation | sro_client.exe | char-creation UI + validation | NOT RECOVERED (packed) | None | UNKNOWN | Requires server + runtime T6; Ghidra UI/input handlers. |
| Character Selection | sro_client.exe | char-select UI, server-list fetch | NOT RECOVERED (packed) | None | UNKNOWN | Requires server; Ghidra. |
| World Entry | sro_client.exe / gfxfilemanager.dll | zone load, spawn, PK2 (Map.pk2) load via gfxfilemanager.dll | gfxfilemanager.dll has PK2 open/read functions (addresses unknown) | None | PARTIAL (PK2 handler identified, not yet mapped to world entry) | Ghidra GUI decompile gfxfilemanager.dll PK2 functions; runtime T5 with live server. |
| Character Runtime | sro_client.exe | char state, stats, inventory in memory | NOT RECOVERED (packed) | None | UNKNOWN | Ghidra + runtime memory observation with live server. |
| Movement | sro_client.exe | input handling, position update | NOT RECOVERED (packed) | None | UNKNOWN | Requires server; Ghidra input/movement functions. |
| Multiplayer | sro_client.exe | netcode, socket ops (send/recv) | NOT RECOVERED (packed) | T1: NO outbound TCP at startup | PARTIAL (startup silent) | Runtime T4 with live server; Ghidra ws2_32/socket usage. |
| Inventory | gfxfilemanager.dll / Data.pk2 | item data tables, inventory grid | CPFileManager/CFMFile classes identified (addresses unknown) | None | PARTIAL (PK2 handler class identified) | Ghidra GUI decompile CPFileManager/CFMFile; enumerate Data.pk2 entries. |
| Skills | gfxfilemanager.dll / Data.pk2 | skill data, cooldowns | CPFileManager class identified (addresses unknown) | None | PARTIAL (PK2 handler class identified) | Ghidra GUI decompile CPFileManager; enumerate Data.pk2 entries. |
| NPCs | gfxfilemanager.dll / Media.pk2 | NPC data, dialogs | Media.pk2 contains localized UTF-16 text (CONFIRMED); CPFileManager handles PK2 access | Media.pk2 localized text observed (CONFIRMED) | PARTIAL (content exists, structure unknown) | Ghidra GUI decompile PK2 directory parser; map text->NPC records. |
| Monsters | gfxfilemanager.dll / Data.pk2 | monster data, spawn | CPFileManager class identified (addresses unknown) | None | PARTIAL (PK2 handler class identified) | Ghidra GUI decompile CPFileManager; enumerate Data.pk2 entries. |
| Combat | sro_client.exe | hit calculation, damage | NOT RECOVERED (packed) | None | UNKNOWN | Requires server; Ghidra combat functions. |
| Maps | Map.pk2 / gfxfilemanager.dll | terrain/navigation/collision data | Map.pk2 contents not enumerated; gfxfilemanager.dll handles PK2 access | None | PARTIAL (PK2 handler identified, Map.pk2 not probed) | Ghidra GUI decompile PK2 directory parser; enumerate Map.pk2 entries. |
| Navigation | Map.pk2 / gfxfilemanager.dll | pathfinding/nav mesh | Map.pk2 contents not enumerated | None | PARTIAL (PK2 handler identified) | Ghidra GUI decompile PK2 directory parser; enumerate Map.pk2 entries. |
| Collision | Map.pk2 / gfxfilemanager.dll | collision meshes | Map.pk2 contents not enumerated | None | PARTIAL (PK2 handler identified) | Ghidra GUI decompile PK2 directory parser; enumerate Map.pk2 entries. |
| Persistence | sro_client.exe | silkcfg.dat (23 bytes), local state | NOT RECOVERED (packed) | silkcfg.dat exists (23 bytes, SHA256 recorded) | PARTIAL (file exists, role unconfirmed) | Read silkcfg.dat contents; Ghidra to find config read/write. |
| PK2 Archive Handling | gfxfilemanager.dll | PK2 open/read/enumerate, zlib decompress | JoyMax signature at DLL 0x8a508; zlib at DLL 0x95910/0x98e60; CPFileManager/CFMFile classes | None | PARTIAL (handler identified, functions not mapped) | **PRIORITY**: Ghidra GUI decompile gfxfilemanager.dll to recover PK2 parser function addresses. |

## File-specific evidence (top-level client files)

| File | Role (hypothesis) | SHA256 | Confidence | Notes |
|------|-------------------|--------|------------|-------|
| sro_client.exe | Main client executable | 360F12D1... | PARTIAL | Runs (T1), no startup connection, packed. Imported in Ghidra (no analysis). |
| silkroad.exe | Launcher (patch/download + spawn) | B5046F36... | UNKNOWN | Not launched in T1. |
| gfxfilemanager.dll | PK2 archive loader / file manager | 95E1430E... | PARTIAL | **CONFIRMED PK2 handler**: JoyMax signature, zlib, CPFileManager/CFMFile classes. Ghidra analysis done but functions not extracted. |
| dbghelp.dll | Crash reporting / symbols | C33E7ECB... | PARTIAL | Standard debug DLL. |
| msvcp60.dll | MSVC++ runtime DLL | F1FD0F1A... | CONFIRMED | Genuine system DLL (2104 exports, base 0x780C0000). |
| srwb.dll | Unknown | 3CDF78C2... | UNKNOWN | 76 KB DLL; inspect imports/exports via Ghidra. |
| silkcfg.dat | Client config (connection/graphics) | 0DFBEE18... | PARTIAL | 23 bytes; contents not read. |
| dirlist.txt | File manifest for patching | 08379516... | PARTIAL | 362 bytes; not read. |
| Media.pk2 | Media resource bundle | 33B68AB0... | PARTIAL | Localized UTF-16 text confirmed; internal structure pending PK2 parser. |
| Data.pk2 | Game data tables | 47E01EFE... | UNKNOWN | 3.08 GB; not enumerated. |
| Map.pk2 | Map/terrain/nav/collision | 6F67D9A6... | UNKNOWN | 1.23 GB; not enumerated. |
| Music.pk2 | BGM (client-only) | DAF0668C... | UNKNOWN | Likely client-only, not server-required. |
| Particles.pk2 | VFX (client-only) | D482DDE8... | UNKNOWN | Likely client-only, not server-required. |

## Subsystem coverage summary

| Subsystem | Evidence status |
|-----------|-----------------|
| Certification | UNKNOWN |
| Gateway | PARTIAL (startup silent; no server) |
| Agent | UNKNOWN |
| Download/Patch | UNKNOWN |
| Character Creation | UNKNOWN |
| Character Selection | UNKNOWN |
| World Entry | PARTIAL (gfxfilemanager.dll PK2 handler identified) |
| Character Runtime | UNKNOWN |
| Movement | UNKNOWN |
| Multiplayer | PARTIAL (startup silent) |
| Inventory | PARTIAL (CPFileManager class identified) |
| Skills | PARTIAL (CPFileManager class identified) |
| NPCs | PARTIAL (Media.pk2 text exists; PK2 handler identified) |
| Monsters | PARTIAL (CPFileManager class identified) |
| Combat | UNKNOWN |
| Maps | PARTIAL (gfxfilemanager.dll PK2 handler identified) |
| Navigation | PARTIAL (gfxfilemanager.dll PK2 handler identified) |
| Collision | PARTIAL (gfxfilemanager.dll PK2 handler identified) |
| Persistence | PARTIAL (silkcfg.dat exists) |
| PK2 Archive Handling | PARTIAL (handler identified, functions not mapped) |

## Next investigation (from this matrix)

**PRIORITY 1**: Open Silkroad_Phase2_Analysis in Ghidra GUI. Decompile gfxfilemanager.dll functions referencing the JoyMax signature string (file offset 0x8a508) to recover:
- PK2 open/read/enumerate function addresses
- Directory entry format (name encoding, offset/size fields)
- zlib decompression call sites
- SPackObj structure layout

**PRIORITY 2**: Use recovered PK2 parser to enumerate internal paths/sizes of all 5 PK2s and detect duplicates.

**PRIORITY 3**: Runtime tests T2-T6 require live Silkroad server infrastructure + packet sniffer.

## Phase 2 files created
- `research/ghidra_phase2/IMPORT_RECORD.md` - sro_client.exe import record
- `research/ghidra_phase2/PEAnalyze.java` - standalone PE analysis tool
- `research/ghidra_phase2/PEAnalyze.class` - compiled PE analysis tool
- `research/ghidra_phase2/gfx_pe_analysis.txt` - gfxfilemanager.dll PE analysis results
- `research/ghidra_phase2/PK2_FORMAT_RECOVERY.md` - PK2 format recovery findings
- `research/ghidra_phase2/GFXFILEMANAGER_FUNCTION_MAP.md` - gfxfilemanager.dll function map
- `research/ghidra_phase2/PK2_VALIDATION_RESULTS.md` - PK2 validation against actual archives
- `evidence/hashes/phase2_binary_hashes.md` - updated with gfxfilemanager.dll hash
