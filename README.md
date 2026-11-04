# _server_reconstruction_v2 — C++ Silkroad Server Reconstruction

Independent C++ Silkroad server reconstruction — Phase 1 baseline.

## Scope (Phase 1)
Clean project foundation + full Silkroad client reconnaissance.
- No protocol handlers.
- No gameplay implementations.
- No fake server implementations or empty service shells.
- Documentation and research directories only.

## Workspace structure
- `docs/client_recon/` — Client reconnaissance documentation
- `docs/protocol/` — Protocol documentation (hypothesis-marked)
- `research/inventory/` — Client file / PK2 / EXE-DLL inventories
- `research/ghidra/` — Ghidra analysis notes (read-only reference)
- `research/runtime/` — Runtime observation plan and actual observations
- `evidence/hashes/` — SHA256 hashes of evidence files
- `evidence/manifest/` — File manifests

## Source client (read-only, never modified)
- `E:\clientjoymax\Silkroad\sro_client.exe` (Build 692)
- `E:\clientjoymax\Silkroad\silkroad.exe` (launcher)
- `E:\clientjoymax\Silkroad\Media.pk2`, `Data.pk2`, `Map.pk2`, `Music.pk2`, `Particles.pk2`
- Full directory enumerated under `research/inventory/`

## Legacy project (never touched)
- `E:\clientjoymax\Silkroad\_server_reconstruction`

## Ghidra (never modified)
- Working project: `E:\ghidra_isr_work` / `isro_ws1`
- Install: `E:\ghidra_12.1.2_PUBLIC_20260605\ghidra_12.1.2_PUBLIC`

## Preservation rules
- Never modify the original client or launcher.
- Never modify the legacy reconstruction.
- Never overwrite existing research outputs.
- Never reanalyze or modify the working Ghidra database.
- Preserve all logs, backups, and Git dirty/untracked files.
- Research scripts may use tooling; generated evidence must be reproducible.
- Do not replace C++ with Python for server implementation.
