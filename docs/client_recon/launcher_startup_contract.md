# Launcher-to-Client Startup Contract Investigation

Date: 2026-11-05
Launcher: E:\clientjoimax\Silkroad\silkroad.exe (Build 1.3.0.1)
Client: E:\clientjoimax\Silkroad\sro_client.exe (Build 692)

## Evidence gathered
- Launcher imports CreateFileMappingW, MapViewOfFile, CreateProcessW, CreateMutexW, SetEnvironmentVariableW.
- Runtime observation: launcher spawns a child silkroad.exe process with an empty command line.
- The launcher then crashes with access violation 0xc0000005 at offset 0x0000f682.
- No sro_client.exe process is successfully launched.
- No gateway connection is attempted by the original client in this state.
- The independent C++ loader launches sro_client.exe directly, but the client does not connect to the Gateway.

## Status
- Exact startup arguments: NOT FOUND
- Shared memory / IPC structure: NOT FOUND
- Environment variables: NOT FOUND
- Verified launcher-to-client contract: NOT ESTABLISHED

## Blocker
The original launcher is unstable in this environment and crashes before exposing the child-process initialization contract. Without this contract, the independent loader cannot reproduce the required startup sequence.

## Conclusion
No Login, Agent, Character, or World Entry work should proceed. Server List acceptance remains blocked on establishing the original client startup contract.