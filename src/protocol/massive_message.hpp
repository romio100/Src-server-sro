#pragma once
#include "protocol/packet.hpp"
#include "common/types.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace isro::protocol {
using isro::common::u8;
using isro::common::u16;

// 0x600D gather envelope, as implemented by the Build 692 client assembler at
// 0x0040D4A0 (CMassiveMsg). The envelope is carried as one first fragment plus
// `count` continuation fragments, all with wire opcode 0x600D.
inline constexpr u16 kMassiveEnvelopeOpcode = 0x600D;
inline constexpr std::size_t kMassiveFirstFragmentHeaderSize = 6;
inline constexpr std::size_t kMassiveMaxFragmentData = 0x7FFE; // 0x7FFF size field minus 1 discriminator byte
inline constexpr std::size_t kMassiveMaxFragmentCount = 0xFFFF;
inline constexpr u8 kMassiveGatherModeRaw = 0x00;
inline constexpr u16 kClientModuleAckOpcode = 0xA100;
inline constexpr u16 kLauncherNewsAckOpcode = 0xA104;

// Builds a 0x600D gather sequence for `real_id`.
//
// First fragment payload (6 bytes, data after it is ignored by the client):
//   +0 u8  nonzero first-fragment discriminator
//   +1 u16 continuation fragment count (little-endian)
//   +3 u16 real message id (little-endian)
//   +5 u8  gather mode (0 = raw fragments)
//
// Each continuation fragment payload is:
//   +0 u8  0x00 continuation discriminator
//   +1 ... fragment data chunk
//
// The client appends only continuation fragments to its CMassiveMsg list, so
// `count` is the number of continuation fragments, not including the first.
// Only gather mode 0 is emitted: modes 1 and 2 require packed/decompressed
// formats that are not established by the available evidence.
bool build_massive_message(u16 real_id,
                           const std::vector<u8>& payload,
                           std::size_t max_fragment_data,
                           u8 gather_mode,
                           std::vector<Packet>& out,
                           std::string& error);

// Structural validation of an already-built 0x600D sequence.
bool validate_massive_sequence(const std::vector<Packet>& packets, std::string& error);

// Certificate/client-module ACK (0xA100). Payload is two bytes: mode 1 plus a
// status value. The client handler reads both bytes unconditionally on the
// mode-1 branch, so a one-byte payload would exhaust the fragment list.
bool build_client_module_ack(std::vector<Packet>& out, std::string& error);

// Launcher news acknowledgement (0xA104). The gateway payload is unchanged
// from the previous standalone sender: a single zero count byte meaning "no
// news entries". The Build 692 handler at 0x0040D5D0 reads that count with
// CMassiveMsg::Read and only enters its per-entry loop when it is nonzero, so
// the one-byte payload is complete. The client dispatches 0xA104 only through
// the massive channel, hence the 0x600D envelope.
bool build_launcher_news_ack(std::vector<Packet>& out, std::string& error);

} // namespace isro::protocol
