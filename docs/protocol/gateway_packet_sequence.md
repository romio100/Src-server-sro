# Gateway Packet Sequence (Build 692 client)

Verified from SilkroadProject reference + encrypted round-trip tests.

1. Server sends `0x5000` (Security setup: flags=0x06 blowfish+security_bytes, blowfish key u64, count seed u32, crc seed u32).
2. Client sends `0x9000` (handshake accept, unencrypted).
3. Client sends `0x2001` (Identity, encrypted) payload: u16 len + "SR_Client".
4. Server sends `0x2001` (Identity, unencrypted) payload: u16 len + "GatewayServer" + u8 0.
5. Client sends `0x6100` (Patch, encrypted): u8 locale, ascii identity, u32 version.
6. Server sends `0x2005` (seed1), `0x6005` (seed2), `0xA100` (patch response, no patches).
7. Client sends `0x6101` (ServerList, unencrypted/encrypted).
8. Server sends `0xA101` (server list with shard entries).
9. Client sends `0x6102` (Login, encrypted): u8 locale, ascii id, ascii password, u16 shard.
10. Server sends `0xA102` (Login success): u8 1, i32 session id, ascii agent host, u16 agent port. Connection closes.
11. Client connects to Agent endpoint returned in step 10.

Security notes:
- Frames: u16 size (high bit = encrypted), u16 opcode, u8 count, u8 crc, payload.
- Blowfish is little-endian word variant.
- Passwords are never logged.