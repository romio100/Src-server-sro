# Phase 2 — Ghidra Import Record: sro_client.exe

## Import Summary

| Field | Value |
|-------|-------|
| Project directory | `E:\clientjoymax\Silkroad\_server_reconstruction_v2\research\ghidra_phase2` |
| Project name | `Silkroad_Phase2_Analysis` |
| Input binary | `E:\clientjoymax\Silkroad\sro_client.exe` |
| Program name in project | `/sro_client.exe` |
| Loader | Portable Executable (PE) |
| Language/Compiler | x86:LE:32:default:windows |
| Analysis during import | **DISABLED** (`-noanalysis` flag used) |
| Original SHA256 | `360F12D1DA628CE1107D44994C7938BBDD62A53BCB400842EF21506D8FB50C74` |
| Original size | 20,611,568 bytes |
| MD5 (Ghidra-reported) | `1bcf3fd85d3cec263978d045373bc177` |
| Ghidra install | `E:\ghidra_12.1.2_PUBLIC_20260605\ghidra_12.1.2_PUBLIC` |
| Java runtime | 21.0.12.1 LTS |

## Exact Command Used

```
cmd /c """E:\ghidra_12.1.2_PUBLIC_20260605\ghidra_12.1.2_PUBLIC\support\analyzeHeadless.bat"" ""E:\clientjoymax\Silkroad\_server_reconstruction_v2\research\ghidra_phase2"" Silkroad_Phase2_Analysis -import ""E:\clientjoymax\Silkroad\sro_client.exe"" -noanalysis -overwrite"
```

## Preservation Rules Verified

1. **Original client/launcher unmodified** — SHA256 of `sro_client.exe` verified before and after import: `360F12D1DA628CE1107D44994C7938BBDD62A53BCB400842EF21506D8FB50C74` (matches Phase 1 record)
2. **Legacy reconstruction untouched** — `E:\clientjoymax\Silkroad\_server_reconstruction` never accessed
3. **Existing Ghidra project untouched** — `E:\ghidra_isr_work / isro_ws1` never opened or modified
4. **No existing research overwritten** — All Phase 1 reports intact in `research/inventory/`
5. **No destructive cleanup** — No files deleted
6. **Phase 1 reports preserved** — All inventory/PE/PK2 reports untouched
7. **All new work in `_server_reconstruction_v2`** — Project created under `research/ghidra_phase2/`
8. **Reproducible** — Command, hashes, and import details recorded above
9. **SHA256 recorded** — See `evidence/hashes/phase2_binary_hashes.md`
10. **Confirmed/partial/hypothesis distinguished** — Analysis disabled; no function analysis performed yet

## Ghidra Import Output (Key Lines)

```
INFO  Creating project: E:\clientjoymax\Silkroad\_server_reconstruction_v2\research\ghidra_phase2\Silkroad_Phase2_Analysis
INFO  IMPORTING: file:///E:/clientjoymax/Silkroad/sro_client.exe
INFO  Using Loader: Portable Executable (PE)
INFO  Using Language/Compiler: x86:LE:32:default:windows
INFO  /sro_client.exe: file created (dark) (LocalFileSystem)
INFO  REPORT: Save succeeded for: /sro_client.exe (Silkroad_Phase2_Analysis:/sro_client.exe)
INFO  REPORT: Import succeeded
```

## External Libraries Referenced (not imported into project)

The following DLLs were located for symbol resolution but NOT imported into the project:
advapi32, d3d9, ddraw, dsound, gdi32, imm32, iphlpapi, kernel32, ole32, oleaut32, psapi, shell32, user32, usp10, version, winhttp, wininet, winmm, ws2_32

Exit codes: "not found in project" for all (expected — these are system DLLs, not part of this project).

## Status

- [x] Ghidra project `Silkroad_Phase2_Analysis` created independently
- [x] `sro_client.exe` imported without modification
- [x] Analysis explicitly disabled during import
- [x] Original binary hash verified unchanged
- [ ] Function analysis NOT started (awaiting approval)
- [ ] `gfxfilemanager.dll` NOT imported (awaiting approval)

## Next Step (Pending Approval)

Per the Phase 2 safeguards: **Do not start function analysis yet. Report the results and wait for approval before analyzing gfxfilemanager.dll.**
