# Phase 8.3 — Recovered OpenCode Session Notes
**Recovery date:** 2026-11-15  
**Session state:** Interrupted by OpenCode Free usage quota (HTTP 429)  
**Scope:** Read-only recovery of the work visible in the supplied OpenCode session excerpt. This is a preservation note, not a completed Phase 8.3 report.

## 1. Interruption point

The OpenCode `build` agent stopped at **2026-11-15 22:12:46 +02:00** with:

- Error: `provider.quota`
- HTTP status: `429`
- Message: Free usage limit reached.

The last completed analysis was examining the original Build 692 client's `CPSMission` process-state object and its event/timer behavior. The final attempted CP949/EUC-KR string decode produced a console encoding error; it did not invalidate the preceding binary observations.

## 2. Phase 6 log cross-check recovered in this session

Evidence file examined:

`E:\clientjoymax\Silkroad\_server_reconstruction_v2\docs\evidence\phase6_live_character_creation_20261115_175834\server_stdout.log`

Recovered log lines:

- Line 1477, 19:38:51: Agent receives opcode `0x7001`, payload `0800726f6d696f333435` (character name `romio345`).
- Line 1478: server constructs opcode `0xB001`, payload length 1, wire length 7.
- Lines 1479–1480: response queued and all 7 bytes sent.
- Line 1481: `Agent: character select 'romio345' -> id 2007`.
- Lines 1482 onward: Agent continues receiving opcode `8194` (`0x2002`) keepalives.

The excerpt's search found no `GameServer: new connection` entry in the inspected log range. This supports the existing Phase 6 finding that the client did not proceed to a GameServer connection after selection. It is not, by itself, a complete socket capture.

## 3. CPSMission vtable investigation

The session examined the `CPSMission` vtable at:

`0x014C66AC`

Relevant recovered observations:

- Vtable `+0x00` target: `0x00FEB110`, returns descriptor address `0x019D85A4`.
- Vtable `+0x14` target: `0x00FE9FC0`.
- Vtable `+0x18` target: `0x00FEBBA0`.
- `0x00FEBBA0` was identified as a virtual message handler. The observed switch handles UI/message values `0x34A5`, `0x34B5`, and `0xB05A`; `0x34A5` can transition to `CPSRestart` (`DAT_019D862C`) under a state condition.
- These observations do **not** establish that `0x4001` is handled by this virtual method.

### CPSMission descriptor initialization

Initializer examined at `0x005015D0`. It passes the following values into the runtime-class descriptor initializer:

- Descriptor: `0x019D85A4`
- Secondary/base-related function: `0x00FEBF10`
- Factory: `0x00FEAD00`
- Name pointer: `0x01432030`
- Object size: `0x124` bytes

The bytes at `0x01432030` decode as UTF-16LE `CPSMission`.

### CPSMission construction

Previously recovered constructor/factory observations:

- Factory: `0x00FEAD00`
- Constructor: `0x00FEA890`
- Object size: `0x124`
- Vtable installed: `0x014C66AC`
- Constructs a subobject at `this+0xD0`.
- Allocates a `0x504`-byte block and initializes ten `0x80`-byte entries; pointer stored at `this+0x118`.
- Registers a timer through `0x01136820(this, 1, 0x7D0)` (interval argument `0x7D0`, i.e. 2000 ms).
- Allocates a `0x228`-byte object and constructs it through `0x00D66130`, storing it at `this+0x108`.

These are process/UI initialization observations. No direct network send/connect was established in the inspected constructor chain.

## 4. Timer callback investigation

`0x00FE9FC0` (CPSMission vtable `+0x14`) was inspected.

Observed behavior includes:

- Compares its argument with `0x4E20` (20000).
- Reads a three-float vector from `CGFXMainFrame` singleton address `DAT_019DEC40 + 0x534`.
- Iterates a collection and calculates/stores distance-related values in object fields, including `+0xC4`.
- Updates additional object flags/state and a map-like structure.

The working interpretation was a periodic distance/visibility/object-update routine. Its exact subsystem identity was **not proven**. It was not shown to perform network handoff or world loading.

## 5. CPSMission message-handler interpretation

`0x00FEBBA0` was observed to handle:

- `0x34A5`: under a state condition, invokes the process dispatcher with `CPSRestart` descriptor `DAT_019D862C`.
- `0x34B5`: updates an internal state flag.
- `0xB05A`: logging/notification behavior.
- Other values: default handling.

This is evidence of UI/process notifications, not proof of a `0x4001` world-entry handler.

## 6. String inspection note

At `0x01432030`, bytes begin:

`43 00 50 00 53 00 4D 00 69 00 73 00 73 00 69 00 6F 00 6E 00`

This is UTF-16LE `CPSMission`.

At `0x014C6750`, bytes begin:

`B5 B7 C8 B2 B4 F8 C1 AF`

A CP949/EUC-KR decode attempt encountered a console encoding error. The string's meaning remains unresolved; do not treat the failed console output as a decoding result.

## 7. Exact continuation point

The next investigation should resume read-only from the existing Ghidra/client analysis, without re-running the already completed searches unnecessarily.

Suggested next tasks:

1. Correctly decode the byte string at `0x014C6750` by writing decoded code points to a Unicode-safe output or inspecting the UTF-16/legacy encoding context.
2. Complete the interpretation of `0x00FE9FC0` and its timer dispatch path, while keeping subsystem labels tentative until corroborated.
3. Continue tracing the actual post-`B001` transition and the origin/dispatch path for event `0x4001`; do not assume `CPSMission` vtable `+0x18` handles it.
4. Keep the distinction between UI process-state changes and network/game-world state explicit.
5. Do not implement changes or run a live client/server test as part of this recovery note.

## 8. Safety and evidence boundaries

- This note preserves only information present in the supplied session excerpt and previously established context.
- It does not claim Phase 8.3 is complete.
- No source, binary, SQL database, configuration, client, server process, or project file was modified by creating this note.
- The protected original client and recovery-freeze locations remain out of scope.
- All future project edits/builds/tests must remain inside the established isolated test environment and require the user's explicit approval.
