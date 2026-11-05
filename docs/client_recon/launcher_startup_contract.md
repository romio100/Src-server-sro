# Launcher-to-Client Startup Contract Investigation

Date: 2026-11-05
Launcher: E:\clientjoimax\Silkroad\silkroad.exe (Build 1.3.0.1)
Client: E:\clientjoimax\Silkroad\sro_client.exe (Build 692)

## Debugger evidence
- Exception: `0xc0000005` (access violation)
- Faulting address: `0x008DF682` (RVA `0xF682` in `silkroad.exe`, base `0x008D0000`)
- Faulting instruction: `mov ecx, dword ptr [edi + 0x1c]` with `EDI = 0`
- Call chain return addresses include `0x008DEC7F`, `0x008DBF2F`, `0x008DAF97`
- The crashing function reads fields from an object whose pointer is null.

## Likely cause
The launcher expects resource/data files under a `Launcher` directory (for example `scroll_back_03.dat`). That directory is absent from the current client installation. The launcher crashes before it can initialize its file manager and launch `sro_client.exe`.

## Evidence table
| Finding | Exact evidence | Source/function/address | Runtime verification | Confidence | Remaining unknowns |
|---|---|---|---|---|---|
| Launcher imports shared-memory APIs | `CreateFileMappingW`, `MapViewOfFile`, `CreateProcessW` imported by `silkroad.exe` | PE import table | Static PE parse | High | Names/values of mappings |
| Launcher crashes | Access violation `0xc0000005` at `0x008DF682` | Debugger capture | Reproduced | High | Exact missing file/resource |
| Null object dereference | `mov ecx, [edi+0x1c]`, `EDI=0` | Disassembly at `0x008DF682` | Debugger | High | Which object is null |
| Missing Launcher data | No `Launcher` directory or `scroll_back_03.dat` in client root | Filesystem inspection | Reproduced | Medium | Whether PK2 contains them |
| Independent loader cannot connect | `sro_client.exe` starts but sends no Gateway packets | Loader runtime test | Reproduced | High | Required startup contract |

## Status
- Exact startup arguments: NOT FOUND
- Shared memory / IPC structure: NOT FOUND
- Environment variables: NOT FOUND
- Verified launcher-to-client contract: NOT ESTABLISHED

## Blocker
The original launcher is unusable in this environment because it crashes before creating the game client. The independent loader cannot reproduce the required initialization without knowing the launcher's shared-memory/file contract, and the launcher does not expose it.

## Conclusion
No Login, Agent, Character, or World Entry work should proceed. Gateway real-client acceptance remains blocked on establishing a usable original-client startup path.
## Missing launcher resources
No local backup or alternate installation containing the `Launcher` directory was found.
Expected resource path referenced by the launcher includes:
- `Launcher\Launcher\scroll_back_03.dat`
- Additional launcher data files referenced by the FileManager initialization code.

## Source status
- Official/trustworthy source for the matching Build 692 launcher installation: not identified in the current environment.
- No untrusted downloads were performed.
- The current client directory remains untouched.

## Separation of status
- Completed analysis: launcher crash root cause, Gateway protocol implementation, AgentServer baseline, session/character persistence, movement baseline.
- Implemented code: GatewayServer, AgentServer, SessionStore, loader, security, tests.
- Verified with original client: NOT VERIFIED beyond launcher/Gateway packet receipt; launcher cannot initialize due to missing resources.
