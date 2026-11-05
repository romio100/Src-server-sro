#pragma once
#include "common/types.hpp"
#include <cstdint>
#include <vector>
#include <cstddef>

namespace isro::protocol {
using isro::common::u8;
using isro::common::u16;

struct Packet {
    u16 opcode = 0;
    std::vector<u8> payload;
    bool encrypted = false;
    bool massive = false;
};

// Wire format (initial hypothesis, to be verified against client):
// u16 payload_length | u16 opcode | payload bytes
std::vector<u8> serialize(const Packet& p);
bool deserialize(const std::vector<u8>& bytes, Packet& out, std::string& error);

// Framing helpers
bool try_extract_frame(std::vector<u8>& buffer, Packet& out, std::string& error);

} // namespace isro::protocol
