# PK2 Validation Results (Phase 2)
Source archives: E:\clientjoymax\Silkroad\*.pk2
Validation method: Direct binary inspection (read-only, no extraction/repacking)

## Validation 1: PK2 magic signature (CONFIRMED)

All 5 PK2 archives begin with the identical 21-byte signature:

| Archive | Offset 0x00-0x14 | Matches gfxfilemanager.dll signature at 0x8a508 |
|---------|-----------------|--------------------------------------------------|
| Media.pk2 | 4A 6F 79 4D 61 78 20 46 69 6C 65 20 4D 61 6E 61 67 65 72 21 0A | CONFIRMED |
| Data.pk2 | 4A 6F 79 4D 61 78 20 46 69 6C 65 20 4D 61 6E 61 67 65 72 21 0A | CONFIRMED |
| Map.pk2 | 4A 6F 79 4D 61 78 20 46 69 6C 65 20 4D 61 6E 61 67 65 72 21 0A | CONFIRMED |
| Music.pk2 | 4A 6F 79 4D 61 78 20 46 69 6C 65 20 4D 61 6E 61 67 65 72 21 0A | CONFIRMED |
| Particles.pk2 | 4A 6F 79 4D 61 78 20 46 69 6C 65 20 4D 61 6E 61 67 65 72 21 0A | CONFIRMED |

The signature "JoyMax File Manager!\n" (ASCII) is identical in all archives and matches the string embedded in gfxfilemanager.dll at file offset 0x8a508.

## Validation 2: Constant header field (CONFIRMED)

All 5 archives share identical first 64 bytes. The field at offset 0x23-0x26 (uint32 LE) = 0x0030DAD8 (3,204,056) is constant across all archives.

| Archive | Bytes 0x23-0x26 | Value |
|---------|-----------------|-------|
| Media.pk2 | 02 00 00 01 01 D8 DA 30 | 0x30DAD8 |
| Data.pk2 | 02 00 00 01 01 D8 DA 30 | 0x30DAD8 |
| Map.pk2 | 02 00 00 01 01 D8 DA 30 | 0x30DAD8 |
| Music.pk2 | 02 00 00 01 01 D8 DA 30 | 0x30DAD8 |
| Particles.pk2 | 02 00 00 01 01 D8 DA 30 | 0x30DAD8 |

Since this value is identical across archives of different sizes, it is NOT a per-archive file offset or size. It is likely a format version constant, build tag, or fixed header field.

## Validation 3: Media.pk2 content (CONFIRMED)

The tail of Media.pk2 (offsets ~0x37185000-0x3718D000) contains UTF-16LE encoded text:
- Localized game strings (NPC dialogs, item/quest descriptions) in German, Spanish, Turkish
- Markup tags: `<sml2>`, `<strong>`, `<font color="...">`, `<br>`
- TSV-style records: numeric ID \t numeric value \t string key \t localized text
- Example key: `SN_PAYCON_QNO_SD_NO_021`
- Records include EXP/gold amounts, monster names ("Dark Sandman"), quest objectives ("Treasury Boxes")

This confirms Media.pk2 contains game data/text relevant to server emulation (NPC dialogs, quest data, item descriptions).

## Validation 4: zlib compression in PK2 entries (HYPOTHESIS, supported by evidence)

gfxfilemanager.dll contains zlib 1.2.11 (inflate/deflate strings at 0x95910 and 0x98e60). This strongly suggests PK2 file entries are zlib-compressed. However, we have NOT yet:
- Identified which bytes in the PK2 archives are compressed vs. uncompressed
- Located the directory/index section that lists compressed entries
- Successfully decompressed any PK2 entry

**Status**: HYPOTHESIS - strong evidence but not yet validated against actual archive data.

## Validation 5: Directory/index section location (UNKNOWN)

We probed the tail of Media.pk2 and found file content (localized text), NOT a directory index. We probed offset 0x30DAD8 and found encoded/obfuscated data (0xFF patterns, short fragments like "bbi", "bnx", "svs", "PTX").

The directory/index section location and format remain UNKNOWN. We have NOT yet:
- Found where file entries are listed in any PK2 archive
- Determined how file names, offsets, and sizes are stored
- Identified the boundary between header, directory, and file data sections

## Validation 6: Duplicate content detection (PARTIAL)

Top-level client files:
- `search_results.txt` and `search_results_full.txt` share identical SHA256 (C72893B62F1D0B02397ABC00B798FB5643780246E675A8A1C48CA5DB33AF4AA2) - these are client-side files, NOT PK2 members.

PK2 internal duplicate detection: NOT PERFORMED - requires directory enumeration which is not yet possible.

## Validation 7: Server-relevance assessment (HYPOTHESIS)

| Archive | Size | Hypothesized content | Server-relevant? | Confidence |
|---------|------|---------------------|------------------|------------|
| Media.pk2 | 924 MB | Localized text, NPC dialogs, quest data | YES | PARTIAL (content confirmed, structure unknown) |
| Data.pk2 | 3,229 MB | Game data tables | YES | UNKNOWN (not probed internally) |
| Map.pk2 | 1,294 MB | Terrain, navigation, collision | YES | UNKNOWN (not probed internally) |
| Music.pk2 | 72 MB | BGM audio | NO (client-only) | UNKNOWN |
| Particles.pk2 | 175 MB | VFX particles | NO (client-only) | UNKNOWN |

## Validation summary

| Check | Result | Confidence |
|-------|--------|------------|
| PK2 magic signature | CONFIRMED | CONFIRMED |
| All archives share identical header | CONFIRMED | CONFIRMED |
| Constant field 0x30DAD8 at offset 0x23 | CONFIRMED | CONFIRMED |
| gfxfilemanager.dll contains PK2 handler code | CONFIRMED | CONFIRMED |
| zlib compression used in PK2 | HYPOTHESIS | PARTIAL (DLL has zlib, not yet validated against archive data) |
| Media.pk2 contains game-relevant text | CONFIRMED | CONFIRMED |
| Directory/index section located | UNKNOWN | UNKNOWN |
| Individual file entries enumerated | UNKNOWN | UNKNOWN |
| Duplicate internal paths/hashes detected | NOT PERFORMED | UNKNOWN |

## Blocker for further validation

The PK2 directory/index structure has not been deciphered. Direct binary probing of Media.pk2 header and tail did not reveal a recognizable directory table. The gfxfilemanager.dll contains the PK2 parsing code (confirmed by strings and RTTI), but we cannot extract the exact function addresses and logic without Ghidra GUI decompilation (headless scripting is blocked by OSGi limitation).

**Next step**: Open Silkroad_Phase2_Analysis in Ghidra GUI, decompile gfxfilemanager.dll functions referencing the JoyMax signature (0x8a508), and recover the PK2 directory parsing routine.
