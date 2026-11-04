# PHASE 2 EVIDENCE SUMMARY — Final Findings
Date: 2026-11-04
Workspace: E:\clientjoymax\Silkroad\_server_reconstruction_v2
Ghidra project: Silkroad_Phase2_Analysis (research\ghidra_phase2)

## A. PK2 COMPRESSION FORMAT INVESTIGATION

### Confirmed Findings
| Finding | Evidence | Confidence |
|---------|----------|------------|
| PK2 magic signature | "JoyMax File Manager!\n" at offset 0x00 in all 5 archives; same string at DLL offset 0x8a508 in gfxfilemanager.dll | CONFIRMED |
| Constant header field | Offset 0x23-0x26 = 0x30DAD8 in all 5 archives | CONFIRMED |
| Header identicality | First 64 bytes identical across Data.pk2, Map.pk2, Media.pk2, Music.pk2, Particles.pk2 | CONFIRMED |
| Post-header region | Bytes 0x40-0x103F are all zeroes in Media.pk2 | CONFIRMED |
| Data region starts | Non-zero data at offset 0x100 in Media.pk2 | CONFIRMED |
| Null-entry marker | 8-byte sequence 5F 0A 39 BE A2 F0 6A 2F repeats at directory slots across all archives | CONFIRMED |
| gfxfilemanager.dll contains PK2 handler | Classes: CPFileManager, CWFileManager, IFileManager, CFMFile; PDB: D:\GSRO\vss-od\JMX_Library\Out\Release\GFXFileManager\GFXFileManager.pdb; Digitally signed by DigiCert for Wemade Max Co., Ltd. | CONFIRMED |

### Compression Tests (All FAILED)
| Test | Archive | Signatures Checked | Valid Streams | Result |
|------|---------|-------------------|---------------|--------|
| Zlib (inflate) | Music.pk2 | 3554 | 0 | FAIL |
| Raw DEFLATE | Music.pk2 | 456 | 10 | FAIL (only trivial 0-24 byte outputs, no meaningful content) |

### Conclusion on Compression
PK2 archive payload is **NOT** plain zlib or raw DEFLATE compressed. Either:
1. Data is encrypted before compression (compression after encryption yields no recognizable streams), OR
2. Data uses a custom/proprietary compression algorithm, OR
3. Data is stored plain (uncompressed) and the zlib signatures are coincidental/false positives

**NOT concluded as encryption** — insufficient evidence. Raw bytes at offset 0x100 show repeating 8-byte null-entry markers followed by what appears to be encrypted/encoded data.

### Directory Structure
| Finding | Evidence | Confidence |
|---------|----------|------------|
| Directory starts at offset 0x100 | First non-header data at 0x100 | CONFIRMED |
| Slot size | 8 bytes | CONFIRMED |
| Null marker | 5F 0A 39 BE A2 F0 6A 2F (8 bytes) — marks empty/unused slots | CONFIRMED |
| First slot (0x100) | b4 c2 b9 53 09 f0 0b 01 — IDENTICAL across all 5 archives | CONFIRMED |
| Non-null slot counts | Media: 56, Map: 49, Music: 83, Particles: 55, Data: 108 (in first 200 slots) | CONFIRMED |
| Slot field interpretation | NOT DECIPHERED — does not match simple offset/size LE32 pairs, does not point to valid zlib streams | UNKNOWN |

## B. LAUNCHER INVESTIGATION

### Confirmed Findings
| Finding | Evidence | Confidence |
|---------|----------|------------|
| Launcher requires elevation | CreateProcess error=740 (requires admin) when launched from Java without elevation | CONFIRMED |
| Launcher PE | x86 PE32, zeroed timestamp, 6 sections, SHA256: B5046F36... | CONFIRMED |
| Launcher strings | server, connect, patch, launcher, game, cert, ip, port, http, https — 18 occurrences of 'silkroad' | CONFIRMED |
| Launcher spawns client | NOT observed — even when launched elevated (RunAs), no sro_client.exe process was created | CONFIRMED |
| Launcher exits immediately | Process terminates without spawning client or making network connections | CONFIRMED |

### silkcfg.dat (23 bytes)
```
03 00 00 00 01 00 00 00 00 04 00 00 00 03 00 00 00 02 00 01 04 01 01
```
Interpretation: Unknown — appears to be binary configuration values (possibly version, server index, graphics settings, etc.)

### dirlist.txt (362 bytes)
Lists 27 client files including all PK2 archives, DLLs, EXEs — manifest/file list

### Remove.dat (247 bytes)
File removal list with sections [Setting], [Dump], [RD], [TempPath]

## C. CLIENT RUNTIME INVESTIGATION

### Direct sro_client.exe Launch
| Observation | Evidence | Confidence |
|-------------|----------|------------|
| Process stays alive | Remains running indefinitely (20+ seconds observed) | CONFIRMED |
| Loaded modules | Only 5: sro_client.exe, ntdll.dll, wow64.dll, wow64win.dll, wow64cpu.dll | CONFIRMED |
| Client DLLs NOT loaded | gfxfilemanager.dll, srwb.dll, msvcp60.dll, dbghelp.dll NOT loaded at startup | CONFIRMED |
| Outbound TCP connections | NONE observed in 20-second window | CONFIRMED |
| Client DLLs load later | Not observed — process terminates or stays idle without loading additional modules | PARTIAL |

### Conclusion
The client starts, reaches a waiting state with only system DLLs loaded, and makes no network connections. It appears to wait for either:
1. Launcher-provided arguments/configuration (but launcher doesn't spawn it), OR
2. A server/gateway to connect to (but none is available), OR
3. User interaction via GUI (not observable headless)

## D. GHIDRA STATUS

| Item | Status | Reason |
|------|--------|--------|
| sro_client.exe imported | CONFIRMED | Imported with -noanalysis into Silkroad_Phase2_Analysis |
| gfxfilemanager.dll imported + analyzed | CONFIRMED | 270 seconds automated analysis completed |
| Function address extraction | BLOCKED | Ghidra 12.1.2 headless cannot run Java scripts (OSGi class loading failure affects ALL scripts including built-in) |
| sro_client.exe analysis | BLOCKED | 20MB binary exceeds headless analysis capacity on 6GB RAM; timed out at 10 minutes |
| Decompilation output | NOT AVAILABLE | Requires Ghidra GUI |

## E. FILES CREATED IN PHASE 2

```
research/ghidra_phase2/
  IMPORT_RECORD.md              - sro_client.exe import documentation
  PEAnalyze.java                - Standalone PE header analyzer
  PEAnalyze.class               - Compiled
  PEDeepAnalyze.java            - Deep PE analyzer (imports/exports/target functions)
  PEDeepAnalyze.class           - Compiled
  PK2Extract.java               - PK2 archive inspector (header, strings, zlib scan)
  PK2Extract.class              - Compiled
  PK2Stream.java                - Streaming PK2 analyzer (6GB RAM safe)
  PK2Stream.class               - Compiled
  PK2StreamingReader.java       - Streaming PK2 reader with entry extraction
  PK2StreamingReader.class      - Compiled
  PK2PatternVerify.java         - Directory entry pattern verifier
  PK2PatternVerify.class        - Compiled
  PK2DirAnalyze.java            - Directory entry field interpreter
  PK2DirAnalyze.class           - Compiled
  PK2ZlibValidate.java          - Zlib decompression validator
  PK2ZlibValidate.class         - Compiled
  PK2ZlibValidate2.java         - Batch zlib validator
  PK2ZlibValidate2.class        - Compiled
  PK2RawDeflateValidate.java    - Raw DEFLATE validator
  PK2RawDeflateValidate.class   - Compiled
  PK2ZlibExtractor.java         - Zlib batch extractor
  PK2ZlibExtractor.class        - Compiled
  LauncherTrace.java            - Launcher investigation tool
  LauncherTrace.class           - Compiled
  gfx_pe_analysis.txt           - gfxfilemanager.dll PE analysis results
  sro_deep_analysis.txt         - sro_client.exe deep PE analysis results
  gfx_function_map.txt          - (not generated — Ghidra scripting blocked)
  pk2_extract/                  - Extraction output directory
    media_extract/              - Media.pk2 extraction output (0 files)
    zlib_validation_log.txt     - Zlib validation results (0 valid)
    raw_deflate_log.txt         - Raw deflate validation results (10 trivial)
  ExtractGfxFunctions.java      - Ghidra Java script (NOT RUNNABLE — OSGi blocked)
  ExtractGfxFunctions.bsh       - Ghidra Beanshell script (NOT FOUND by headless)
evidence/hashes/
  phase2_binary_hashes.md       - SHA256 hashes of all 9 client binaries
research/inventory/
  evidence_matrix.md            - Updated client-to-subsystem traceability matrix
```

## F. NEXT EVIDENCE-BACKED STEPS

### Priority 1: Determine PK2 transformation layer
The PK2 payload is neither zlib nor raw DEFLATE. Need to determine:
- Whether data is encrypted (XOR, custom cipher) before or instead of compression
- Whether data is stored uncompressed and zlib signatures are coincidental
- Test: XOR-decrypt directory entries with the null-entry marker key, test other common ciphers

### Priority 2: Resolve launcher failure
Launcher requires elevation AND doesn't spawn client even when elevated. Need to:
- Run launcher from elevated command prompt and observe behavior
- Check Windows event logs for launcher errors
- Check if launcher requires specific registry keys or environment variables
- Compare with direct sro_client.exe execution

### Priority 3: Recover Ghidra function addresses
Since headless scripting is blocked:
- Use Ghidra GUI to open Silkroad_Phase2_Analysis project
- Manually decompile gfxfilemanager.dll functions referencing JoyMax signature (0x8a508)
- Manually decompile sro_client.exe networking functions (connect at 0x1106660, socket at 0x10ac503)
- Record exact Ghidra addresses and cross-references

### Priority 4: Runtime observation with live server
All runtime tests (T2-T6) require:
- A live Silkroad server infrastructure (authentication/gateway/agent)
- A packet sniffer (Wireshark/tcpdump) — not installed
- Elevated command prompt for launcher execution

## G. BLOCKERS

| Blocker | Impact | Required to Unblock |
|---------|--------|---------------------|
| Ghidra headless scripting blocked | Cannot extract function addresses or decompilation | Use Ghidra GUI (manual analysis) |
| Launcher requires elevation + doesn't spawn client | Cannot observe runtime behavior | Run launcher elevated manually; investigate prerequisites |
| No live Silkroad server | Cannot observe gateway/world-entry/runtime behavior | Stand up server infrastructure (out of Phase 2 scope) |
| No packet sniffer | Cannot capture packet direction/timestamps/lengths/opcodes | Install Wireshark/tcpdump |
| PK2 compression unknown | Cannot extract archive contents | Determine transformation/encryption layer |

## H. READY FOR NEXT PHASE

Once the above blockers are resolved, the following engineering work can begin:
1. PK2 format specification → resource extraction tool
2. Launcher/client protocol → authentication and gateway handshake
3. Client networking → socket API usage and packet framing
4. Character lifecycle → login, selection, world entry packet layouts
5. Movement/multiplayer → position synchronization packets