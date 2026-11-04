# Runtime Observation Plan (Mission 5)
Source client: E:\clientjoymax\Silkroad\sro_client.exe (Build 692)
Launcher:      E:\clientjoymax\Silkroad\silkroad.exe
Status: PLAN only below. Actual observations are recorded under "Actual observations" and clearly distinguished from the plan. No runtime test is claimed as performed unless it was actually executed.

## Ground rules (preservation)
- Never modify the original client or launcher binaries.
- Do not run destructive analysis.
- Do not claim a runtime test passed unless it was actually performed.
- Prefer launching sro_client.exe directly (not silkroad.exe launcher) to avoid triggering the patch/download path unless the patch path is explicitly under test.
- All runtime tests are time-bounded; the client is terminated after observation.
- Packet capture requires a packet sniffer (Wireshark/tcpdump). None is installed on this host; packet direction/timestamps/lengths/opcodes are therefore NOT capturable with current tooling and are marked as tooling-limited.

## Test cases

### T1 — Cold launch / startup (sro_client.exe direct)
Goal: Observe process creation, initial loaded modules, files opened/read at startup, PK2 archives accessed, and any initial outbound TCP connection attempt.
Steps:
1. Record baseline: running processes, listening/established TCP connections, client directory file listing + hashes.
2. Launch sro_client.exe directly (not the launcher).
3. Observe for a bounded window (e.g., 15-30 s) or until the client reaches a steady state / errors.
4. Capture: process tree, loaded modules (Get-Process modules), open files (if tooling available), TCP connections (netstat / Get-NetTCPConnection), any PK2 file access evidence.
5. Terminate sro_client.exe. Record exit code / client-visible result (error dialog, login screen, hang, crash).
Expected client-visible results: launcher-free client may show login/character-select UI or fail with a connection/graphics error.

### T2 — Launcher-to-client relationship (silkroad.exe)
Goal: Identify how the launcher relates to the client (does it spawn sro_client.exe, does it download/patch first).
Steps: Launch silkroad.exe, observe child process creation and any sro_client.exe spawn, plus any outbound connections from silkroad.exe vs sro_client.exe.
Client-visible result: launcher UI, patch progress, or client spawn.

### T3 — Gateway / initial connection
Goal: Capture the first outbound TCP connection (IP:port), its process owner, direction, and timing; correlate with client-visible stage (e.g., "connecting to gateway").
Tooling-limited: packet contents/opcodes not capturable without a sniffer.

### T4 — Subsequent connections & process ownership
Goal: After initial connection, observe new TCP connections, which process owns each, and correlate with client stages (character selection, world entry).

### T5 — PK2 archives accessed at runtime
Goal: Confirm which PK2 archives (Media.pk2, Data.pk2, Map.pk2, Music.pk2, Particles.pk2) the client opens/reads during startup and world entry.

### T6 — Client-visible results at each stage
Goal: For each connection/stage, record what the client shows (UI screens, error messages, success/failure).

## Observables to record (per test)
- Process tree (parent/child, PIDs)
- Loaded modules per process (DLLs)
- Files opened/read (client dir, PK2s, silkcfg.dat, dirlist.txt)
- PK2 archives accessed
- Outbound TCP connections: local/remote IP:port, process owner, direction, state, timestamp
- Packet direction/timestamps/lengths/opcodes: TOOLING-LIMITED (no sniffer installed)
- Client-visible result (UI stage, error, success, crash, hang)

## Tooling (available on this host)
- PowerShell: Get-Process (modules), Get-NetTCPConnection, Get-Date, file hashing (Get-FileHash / certutil)
- netstat.exe: TCP connections and listening ports
- File system: before/after directory listing + hashes to detect files read/written
- NOT available: packet sniffer (Wireshark/tcpdump), file-monitor (ProcMon/handle), debugger

## Success criteria (what would confirm a subsystem)
- Networking: an established outbound TCP connection from sro_client.exe to a remote IP:port.
- PK2 loading: evidence (file handle / read) that Media.pk2, Data.pk2, or Map.pk2 is opened.
- Launcher-client: silkroad.exe creates sro_client.exe as a child process.

## Actual observations (performed)

### T1 — Cold launch / startup (sro_client.exe direct) — PERFORMED 2026-11-04
See full record: `research/runtime/t1_cold_launch_observation.md`

Honest, unembellished result:
- sro_client.exe launched successfully (PID 4848) and was still running after 12 s; it did not crash immediately.
- Loaded modules at 12 s (only 5): sro_client.exe, ntdll.dll, wow64.dll, wow64win.dll, wow64cpu.dll. Notably the client DLLs (gfxfilemanager.dll, srwb.dll, msvcp60.dll, dbghelp.dll) were NOT yet loaded — the process appears to be in early startup / waiting state.
- Outbound TCP connections from sro_client.exe: NONE observed in the 12 s window (PID 4848 does not appear in the connection table). All observed connections belong to other system/user processes (DNS, HTTPS, etc.).
- No client files were modified.
- Process was terminated cleanly after observation.

Interpretation: the client starts and reaches a steady waiting state without a server, but does not attempt a gateway connection at startup within 12 s. Login / character selection / world entry cannot be reached without a live Silkroad server infrastructure.

### T2–T6 — NOT performed (planned only)
T2 (launcher-client), T3 (gateway/initial connection), T4 (subsequent connections), T5 (PK2 access at runtime), T6 (client-visible results per stage) are NOT performed in Phase 1. They require:
- a live Silkroad server infrastructure (authentication / gateway / agent), which is not available, and
- a packet sniffer (Wireshark/tcpdump) for packet direction/timestamps/lengths/opcodes, which is not installed on this host.

Running sro_client.exe without a server yields only startup behavior (T1). Per the preservation rules, no runtime test is claimed unless actually performed.

