# PK2 Archive Inventory Report (Mission 3)
Source: E:\clientjoymax\Silkroad
Tooling: read-only binary inspection (PowerShell/.NET). No PK2 modified, extracted, or repacked.

## PK2 archives discovered (top-level client directory)

| Archive | Size (bytes) | Size (MB) | SHA256 | Format | Internal inventory |
|---------|--------------|-----------|--------|--------|--------------------|
| Data.pk2 | 3,229,474,816 | 3,079.8 | 47E01EFEE869F48642A1983464F87C4926FE7FA4DC74879A602A79BB667A3619 | JoyMax PK2 | PENDING (parser recovery) |
| Map.pk2 | 1,294,790,656 | 1,234.8 | 6F67D9A686D2EBEA44178C0E535B00114E8C2D630FF33B17D8E052AB9F524B12 | JoyMax PK2 | PENDING (parser recovery) |
| Media.pk2 | 924,352,512 | 881.5 | 33B68AB04676339C24C6DE3AD7370FEA2F95CEE6A72C2F9B9038BEA9F3A913DA | JoyMax PK2 | PARTIAL (see below) |
| Music.pk2 | 72,212,480 | 68.9 | DAF0668C5841863210C278004D24FE3F8B46DC9AED28881AC347EA97F9DFA6C5 | JoyMax PK2 | PENDING (parser recovery) |
| Particles.pk2 | 175,304,704 | 167.2 | D482DDE8A4FEFC18E5546770ED0B6BD51ECC715B758CCC5827DDA304851643D4 | JoyMax PK2 | PENDING (parser recovery) |

## PK2 format identification (CONFIRMED)

- Magic signature (offset 0x00, 21 bytes): `JoyMax File Manager!\n` (ASCII: 4A 6F 79 4D 61 78 20 46 69 6C 65 20 4D 61 6E 61 67 65 72 21 0A).
- All 5 archives share an IDENTICAL first 64 bytes, indicating a fixed header layout produced by the same "JoyMax File Manager" tool.
- Header field at offset 0x23-0x26 (uint32 LE) = `0x0030DAD8` (3,204,056) — constant across all 5 archives. Meaning not yet determined (candidate: fixed header/index region size, version constant, or build tag). NOT a per-archive file offset (would differ by size).
- Detected via magic bytes, not extension. All `.pk2` files match.

## Internal structure — findings

### Media.pk2 (PARTIAL)
- Near the tail (last ~16 KB, offsets ~0x37185000–0x3718D000), UTF-16LE encoded text content was observed:
  - Localized game strings (NPC dialogs, item/quest descriptions) in German, Spanish, Turkish, etc.
  - Markup tags: `<sml2>`, `<strong>`, `<font color="...">`, `<br>`.
  - TSV-style records: numeric ID \t numeric value \t string key \t localized text. Example key observed: `SN_PAYCON_QNO_SD_NO_021`.
  - Records include EXP/gold amounts, monster names, quest objectives (e.g., "Dark Sandman", "Treasury Boxes").
- This is FILE CONTENT (a localization/data text file stored inside Media.pk2), NOT a directory index.
- The archive ENDS at offset 0x3718D000 with this content; no directory table was found at the tail.
- At offset 0x30DAD8 (the constant header field), data with repeating `0xFF` byte patterns and short fragments (`bbi`, `bnx`, `svs`, `PTX`) was observed — consistent with encoded/obfuscated or compressed file data, not a plaintext directory.

### Other PK2s (Data.pk2, Map.pk2, Music.pk2, Particles.pk2)
- Not yet probed internally. Same magic/header confirmed.

## Duplicate detection
- Duplicate internal paths / duplicate content hashes: NOT YET DETERMINED. Requires the PK2 directory parser to enumerate internal entries. Cross-archive top-level files are distinct (different SHA256).
- `search_results.txt` and `search_results_full.txt` (top-level client files, NOT inside a PK2) share SHA256 `C72893B6...` — duplicate content, but these are client-side files, not PK2 members.

## Configuration / connection-related files
- None found inside inspected PK2 regions. Client config/connection files live OUTSIDE the PK2s in the client root:
  - `silkcfg.dat` (23 bytes) — client config (connection/graphics settings — HYPOTHESIS).
  - `dirlist.txt` (362 bytes) — directory/file manifest (HYPOTHESIS: patch/download file list).
  - `silkroad.exe` (launcher) — likely holds patch/download and connect logic (Mission 4).

## Gameplay data vs client-only resources (HYPOTHESIS)
- Media.pk2 contains localized text/game data → could include NPC, item, skill, quest data relevant to server emulation (PARTIAL).
- Map.pk2 (1.23 GB) hypothesized: terrain/navigation/collision map data (UNVERIFIED).
- Music.pk2 / Particles.pk2 hypothesized: client-only audio/VFX (likely NOT server-required).
- Data.pk2 (3.08 GB) hypothesized: bulk game data tables (UNVERIFIED).

## Extraction determination
- Full internal PK2 inventory (paths, names, sizes, metadata, duplicates) REQUIRES the PK2 parsing routine.
- Blind binary probing is inconclusive; the directory table location/format is not yet determined.
- Per the recovery plan, the PK2 parser will be recovered via Ghidra static analysis of `gfxfilemanager.dll` (hypothesized PK2 archive loader) and `sro_client.exe` (Mission 4).
- NO extraction, modification, or repacking of PK2 archives has been performed (preservation rule).
- Extraction into a separate research directory (with source-archive + internal-path provenance) will be performed only after the parser is understood, and only if needed for further inspection.

## Confidence
- Format identification: CONFIRMED (magic + identical headers).
- Media.pk2 content type (UTF-16 localized text): CONFIRMED.
- Internal directory structure / per-file paths & sizes: UNKNOWN (pending Ghidra parser recovery).
- Whether each PK2 is server-required: UNKNOWN (hypothesis only).

## Next investigation (Mission 4)
- Analyze `gfxfilemanager.dll` and `sro_client.exe` in Ghidra (working project `E:\ghidra_isr_work` / `isro_ws1`) to recover the PK2 open/read/enumerate routine.
- Use recovered parser to enumerate internal paths/sizes, detect duplicates, and decide on extraction.
