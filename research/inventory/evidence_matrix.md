# Client-to-Subsystem Evidence Matrix (Mission 6)
Traceability matrix: executable/archive -> internal file/function -> Ghidra address/refs -> runtime observation -> subsystem -> confidence -> missing evidence/next investigation.

Source client: E:\clientjoymax\Silkroad (sro_client.exe Build 692, silkroad.exe launcher, 5 PK2 archives).
Working Ghidra project (NOT modified, NOT reanalyzed in this phase): E:\ghidra_isr_work / isro_ws1.

Confidence scale: CONFIRMED = directly observed; PARTIAL = strong hypothesis with some evidence; UNKNOWN = no evidence yet.

Key limitation (CONFIRMED by Mission 4 PE analysis): the client binaries are packed or otherwise protected against static analysis — PE import/export name recovery failed for all 9 binaries (import table "NOT resolvable"; export names read as obfuscation artifacts such as "System.Object[]"). Therefore Ghidra disassembly of sro_client.exe / silkroad.exe / gfxfilemanager.dll is REQUIRED to recover real function addresses, imports, and PK2 parsing logic. No Ghidra addresses are reported here because the working Ghidra database (isro_ws1) was intentionally not touched per preservation rules.

Key limitation (Mission 5 runtime): only T1 (cold launch of sro_client.exe) was actually performed. T2-T6 (gateway, world entry, PK2 access at runtime, packet capture) require a live Silkroad server and a packet sniffer, neither available. No runtime test is claimed unless performed.

## Traceability matrix

| Subsystem | Executable / archive | Internal file or function | Ghidra address & refs | Runtime observation | Confidence | Missing evidence & next investigation |
|-----------|----------------------|---------------------------|-----------------------|---------------------|------------|---------------------------------------|
| Certification | silkroad.exe / sro_client.exe | auth/cert validation routine | NOT RECOVERED (packed) | None | UNKNOWN | Ghidra disassembly of silkroad.exe/sro_client.exe; locate cert validation + any hardcoded certs/keys. |
| Gateway | sro_client.exe | initial TCP connect to gateway | NOT RECOVERED (packed) | T1: NO outbound TCP from sro_client.exe in 12 s cold launch | PARTIAL (no startup connection observed) | Runtime T3 with live gateway server; Ghidra to find connect() target IP/port resolution. |
| Agent | sro_client.exe | in-game agent / game loop | NOT RECOVERED (packed) | None | UNKNOWN | Ghidra disassembly; locate main loop, update/render. |
| Download / Patch | silkroad.exe (launcher) | patch/download logic, dirlist.txt consumption | NOT RECOVERED (packed) | None (launcher not launched in T1) | UNKNOWN | Launch silkroad.exe (T2), observe patch server connections + dirlist.txt usage; Ghidra. |
| Character Creation | sro_client.exe | char-creation UI + validation | NOT RECOVERED (packed) | None | UNKNOWN | Requires server + runtime T6; Ghidra UI/input handlers. |
| Character Selection | sro_client.exe | char-select UI, server-list fetch | NOT RECOVERED (packed) | None | UNKNOWN | Requires server; Ghidra. |
| World Entry | sro_client.exe | zone load, spawn, PK2 (Map.pk2) load | NOT RECOVERED (packed) | None | UNKNOWN | Requires server; Ghidra + PK2 parser recovery (Mission 4 next step). |
| Character Runtime | sro_client.exe | char state, stats, inventory in memory | NOT RECOVERED (packed) | None | UNKNOWN | Ghidra + runtime memory observation with live server. |
| Movement | sro_client.exe | input handling, position update | NOT RECOVERED (packed) | None | UNKNOWN | Requires server; Ghidra input/movement functions. |
| Multiplayer | sro_client.exe | netcode, socket ops (send/recv) | NOT RECOVERED (packed) | T1: NO outbound TCP at startup | PARTIAL (startup silent) | Runtime T4 with live server; Ghidra ws2_32/socket usage. |
| Inventory | sro_client.exe / Data.pk2 | item data tables, inventory grid | Data.pk2 contents not enumerated | None | UNKNOWN | PK2 parser recovery to enumerate Data.pk2; Ghidra inventory UI. |
| Skills | sro_client.exe / Data.pk2 | skill data, cooldowns | Data.pk2 contents not enumerated | None | UNKNOWN | PK2 parser recovery; Ghidra skill system. |
| NPCs | sro_client.exe / Data.pk2 | NPC data, dialogs | Media.pk2 contains localized UTF-16 text (CONFIRMED content) | Media.pk2 localized text observed (CONFIRMED) | PARTIAL (content exists, structure unknown) | PK2 parser recovery to map text->NPC records; Ghidra NPC system. |
| Monsters | sro_client.exe / Data.pk2 | monster data, spawn | Data.pk2 contents not enumerated | None | UNKNOWN | PK2 parser recovery; Ghidra monster AI/spawn. |
| Combat | sro_client.exe | hit calculation, damage | NOT RECOVERED (packed) | None | UNKNOWN | Requires server; Ghidra combat functions. |
| Maps | Map.pk2 | terrain/navigation/collision data | Map.pk2 contents not enumerated | None | UNKNOWN | PK2 parser recovery for Map.pk2 (1.23 GB); confirm terrain/nav/collision role. |
| Navigation | Map.pk2 | pathfinding/nav mesh | Map.pk2 contents not enumerated | None | UNKNOWN | PK2 parser recovery; Ghidra navigation. |
| Collision | Map.pk2 | collision meshes | Map.pk2 contents not enumerated | None | UNKNOWN | PK2 parser recovery; Ghidra collision. |
| Persistence | sro_client.exe | silkcfg.dat (23 bytes), local state | NOT RECOVERED (packed) | silkcfg.dat exists (23 bytes, SHA256 recorded) | PARTIAL (file exists, role unconfirmed) | Read silkcfg.dat contents; Ghidra to find config read/write. |

## File-specific evidence (top-level client files)

| File | Role (hypothesis) | SHA256 | Confidence | Notes |
|------|-------------------|--------|------------|-------|
| sro_client.exe | Main client executable | 360F12D1... | PARTIAL | Runs (T1), no startup connection, packed. |
| silkroad.exe | Launcher (patch/download + spawn) | B5046F36... | UNKNOWN | Not launched in T1. |
| gfxfilemanager.dll | PK2 archive loader / file manager | 95E1430E... | PARTIAL | Hypothesized PK2 loader; exports not recovered (packed). |
| srwb.dll | Unknown | 3CDF78C2... | UNKNOWN | 76 KB DLL; inspect imports/exports via Ghidra. |
| dbghelp.dll | Crash reporting / symbols | C33E7ECB... | PARTIAL | Standard debug DLL. |
| msvcp60.dll | MSVC runtime | F1FD0F1A... | CONFIRMED | Genuine system DLL (2104 exports, base 0x780C0000). |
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
| World Entry | UNKNOWN |
| Character Runtime | UNKNOWN |
| Movement | UNKNOWN |
| Multiplayer | PARTIAL (startup silent) |
| Inventory | UNKNOWN |
| Skills | UNKNOWN |
| NPCs | PARTIAL (Media.pk2 text exists) |
| Monsters | UNKNOWN |
| Combat | UNKNOWN |
| Maps | UNKNOWN |
| Navigation | UNKNOWN |
| Collision | UNKNOWN |
| Persistence | PARTIAL (silkcfg.dat exists) |

## Next investigation (from this matrix)
1. Ghidra disassembly of sro_client.exe, silkroad.exe, gfxfilemanager.dll (working project isro_ws1 must NOT be modified — create analysis notes only; do not overwrite existing Ghidra evidence).
2. Recover PK2 parser routine to enumerate internal paths/sizes of all 5 PK2s (Data.pk2, Map.pk2, Media.pk2, Music.pk2, Particles.pk2) and detect duplicates.
3. Runtime tests T2-T6 require live Silkroad server infrastructure + packet sniffer — stand those up before claiming any gateway/world-entry/packet observations.
