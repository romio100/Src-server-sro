# Real Client Acceptance Report (Gateway)

Date: 2026-11-05
Client: E:\clientjoimax\Silkroad\silkroad.exe / sro_client.exe (Build 692)
Server: isro_server.exe (Release), config/server.yaml

## Evidence captured
Server log:
- GatewayServer listening on port 15779
- GatewayServer: new connection
- RX opcode=0x9000 len=0 (handshake accept)
- RX opcode=0x2001 len=12 payload=090053525f436c69656e7400 (Identity: SR_Client)
- RX opcode=0x6100 len=16 payload=12090053525f436c69656e74b4020000 (Patch request)
- Connection remained ESTABLISHED (no disconnect)

## Result
- Security handshake: PASSED (client sent 0x9000, connection stable).
- Identity: PASSED (client sent 0x2001 SR_Client).
- Patch: REQUEST RECEIVED (0x6100); server responded with seeds + 0xA100.
- Server list / Login / Agent / Character stages: NOT REACHED in this run.

## Additional attempt (2026-11-05)
- Elevated launcher was started.
- Server received the same Patch request and responded.
- UI automation attempted to activate the "Start"/main button; no new packets were observed.
- The launcher exited or remained idle without requesting server list.

## Limitation
The original client is GUI-driven and requires manual interaction (server selection/login) that cannot be automated reliably in this headless environment. No further opcodes were received after patch without user input.

## Conclusion
Gateway real-client test reached the Patch stage with a stable connection. Full end-to-end validation requires manual GUI interaction; not claimed complete.