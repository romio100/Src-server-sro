# Gateway Manual Acceptance Procedure (Original Client Build 692)

Prerequisites:
- Build Release: `cmake --build build --config Release`
- Config `config/server.yaml`: gateway_port=15779, agent_host/agent_port set.
- Server running: `build\Release\isro_server.exe`

Steps:
1. Start server; verify log "GatewayServer listening on port 15779".
2. Launch `sro_client.exe` from `E:\clientjoimax\Silkroad`.
3. Observe client reaches login UI without connection error.
4. Log in with any test credentials.
5. Confirm server log shows:
   - new connection
   - 0x6100 Patch
   - 0x6101 ServerList
   - 0x6102 Login (credentials redacted)
6. Confirm client transitions to Agent connection (may fail if AgentServer not implemented).
7. Capture logs/packets.log and server stdout as evidence.

Pass criteria:
- Handshake completes (no immediate disconnect).
- Identity accepted.
- Patch/ServerList/Login responses accepted by client (no protocol error).
- Agent endpoint returned matches config.

Fail indicators:
- Client disconnects immediately after 0x5000.
- "Unhandled" opcodes or exceptions in server log.
- Mismatched payload lengths.