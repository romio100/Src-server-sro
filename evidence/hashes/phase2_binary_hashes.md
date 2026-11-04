# Phase 2 — Binary Hash Manifest
Source: E:\clientjoymax\Silkroad (original client, read-only)
Generated: 2026-11-04
Tool: PowerShell Get-FileHash -Algorithm SHA256

Purpose: Record SHA256 hashes of all binaries imported into the independent
Ghidra project `Silkroad_Phase2_Analysis` for integrity verification. These
hashes must match before and after any Ghidra import/analysis to prove the
originals were never modified.

| Binary | Size (bytes) | SHA256 | Ghidra import status |
|--------|--------------|--------|----------------------|
| sro_client.exe | 20,611,568 | 360F12D1DA628CE1107D44994C7938BBDD62A53BCB400842EF21506D8FB50C74 | IMPORTED (analysis disabled) |
| silkroad.exe | 3,070,448 | B5046F3605BE8108ADC5B3D8F27588D54D0CF7AF9D6D3EA24290ADD4D288E8CA | PENDING |
| gfxfilemanager.dll | 966,576 | 95E1430E34DAE932C4911861818A82CB0A78954D54CA4EC6825402C82DC160B6 | PENDING |
| srwb.dll | 76,216 | 3CDF78C29F45C46AE6A7A0F313CB7239A55E00072035A6013B420FCB0CC93145 | PENDING |
| dbghelp.dll | 894,464 | C33E7ECBF0903FA279DD7EC6B0395E33568B2581D8D5D2797839D876B6E1EF81 | PENDING |
| msvcp60.dll | 401,462 | F1FD0F1A54F196B19A6F21044092C89C02353DAD173C236D80F6474CB8A7EA7F | PENDING |
| sro_ad.exe | 903,608 | B88E6E7AADAE83675F157C269A6708BF4D2AFA4A16465302A62F065FA8A5FDC1 | PENDING |
| Remove.Exe | 3,306,864 | 5B077CD5510D568ECC8B275C124C128E478000070A89C1E12784C31501921131 | PENDING |
| replacer.exe | 3,513,840 | F27064F6C7E971384FA0D8410762538FFF4A37B9810714FEBA60703DE9F0C733 | PENDING |

Preservation rules:
- Originals in E:\clientjoymax\Silkroad are never modified.
- Ghidra project is independent (E:\clientjoymax\Silkroad\_server_reconstruction_v2\research\ghidra_phase2 / Silkroad_Phase2_Analysis).
- Existing project E:\ghidra_isr_work / isro_ws1 is never opened for modification.
- Hashes must match pre-import and post-analysis to confirm no modification.
