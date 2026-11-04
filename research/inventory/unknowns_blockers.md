# Unknowns and Blockers (Deliverable 7) & Recommended Next Analysis Task (Deliverable 8)

## Unknowns

### Client binaries (packed/obfuscated) — CONFIRMED limitation
- PE static import/export recovery FAILED for all 9 binaries (Mission 4). Import tables "NOT resolvable"; export names read as obfuscation artifacts (e.g., "System.Object[]").
- Therefore: real function addresses, import DLLs/functions (winsock, crypt32, etc.), and the PK2 parsing routine are NOT known from static PE analysis alone.
- Ghidra working project exists (E:\ghidra_isr_work / isro_ws1) but was intentionally NOT touched per preservation rules, so no Ghidra addresses are available yet.

### PK2 archives — internal structure unknown
- Format identified: JoyMax "JoyMax File Manager!\n" magic; identical headers across all 5 archives; constant field 0x30DAD8 at offset 0x23.
- Media.pk2 confirmed to contain UTF-16LE localized text (NPC/quest/item dialogs) near its tail; encoded/obfuscated data regions exist (0xFF patterns).
- NOT known: internal directory layout, per-file paths, sizes, metadata, duplicates, or which archive holds which gameplay data.
- Full enumeration requires the PK2 parser routine (recover via Ghidra) — see recommended next task.

### Which PK2s are server-required — UNKNOWN
- Hypothesis: Data.pk2 (game data), Map.pk2 (terrain/nav/collision) may be server-relevant; Music.pk2/Particles.pk2 likely client-only. NOT verified.

### Client config — UNKNOWN
- silkcfg.dat (23 bytes) and dirlist.txt (362 bytes) exist but contents not read; roles are hypotheses.

### Runtime behavior — mostly unknown
- Only T1 (cold launch) performed: sro_client.exe starts, loads 5 modules (exe+ntdll+wow64*), makes NO outbound TCP in 12 s, no client files modified.
- T2-T6 (launcher-client, gateway, world entry, PK2 access at runtime, packets) NOT performed — require live Silkroad server + packet sniffer.

## Blockers

| Blocker | Impact | Required to unblock |
|---------|--------|---------------------|
| No Ghidra reanalysis allowed (preservation rule) | Cannot recover function addresses / imports from isro_ws1 | Either obtain permission to analyze in isro_ws1, OR set up a separate Ghidra project for read-only disassembly (does not modify isro_ws1). |
| Packed/obfuscated client binaries | Static API identification blocked | Ghidra disassembly + possibly unpacking/deobfuscation research (read-only, on copies if ever made — never on originals). |
| No live Silkroad server | Gateway/world-entry/multiplayer/runtime behavior cannot be observed | Stand up authentication/gateway/agent server infrastructure (out of scope for Phase 1). |
| No packet sniffer | Packet direction/timestamps/lengths/opcodes not capturable | Install Wireshark/tcpdump or equivalent (read-only capture). |
| PK2 parser not recovered | Internal archive contents not enumerable | Recover PK2 parser via Ghidra (gfxfilemanager.dll / sro_client.exe). |

## Recommended next analysis task (Deliverable 8)

**Recover the PK2 archive parser and client networking entry points via Ghidra disassembly.**

Rationale: Phase 1 is reconnaissance; no protocol handlers or gameplay implementations are to be built yet. The highest-value next step that respects all preservation rules is:

1. In Ghidra (working within the constraints — do NOT modify/reset isro_ws1; prefer a separate analysis project or read-only notes), disassemble `gfxfilemanager.dll` (hypothesized PK2 archive loader) and `sro_client.exe`.
2. Recover the PK2 open/read/enumerate routine; use it to enumerate internal paths, names, sizes, metadata for all 5 PK2s, and detect duplicate paths/content hashes. Determine whether extraction is needed.
3. Recover socket/connect usage (ws2_32) to identify the gateway connection target and initial outbound connection logic — this feeds Mission 5 runtime test T3/T4 once a server is available.
4. Document all findings as Ghidra address + reference notes (read-only evidence), update the evidence matrix, and record confidence levels.

Do NOT implement server services or protocol handlers in this phase. Do NOT run the client against a live server or claim any runtime test unless actually performed.
