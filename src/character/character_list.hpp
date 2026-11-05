#pragma once
#include "common/types.hpp"
#include <vector>
#include <cstdint>

namespace isro::character {

// Verified layout from Ghidra lead FUN_00585F90:
// six u16 values at offsets +0x0..+0xA, then one u32 at +0xC.
// Total 16 bytes per entry. Endianness and field semantics remain to be verified.
struct CharacterListEntry {
    std::uint16_t field0 = 0; // +0x0
    std::uint16_t field1 = 0; // +0x2
    std::uint16_t field2 = 0; // +0x4
    std::uint16_t field3 = 0; // +0x6
    std::uint16_t field4 = 0; // +0x8
    std::uint16_t field5 = 0; // +0xA
    std::uint32_t field6 = 0; // +0xC
};

std::vector<isro::common::u8> serialize_entry(const CharacterListEntry& e);
bool deserialize_entry(const std::vector<isro::common::u8>& bytes, CharacterListEntry& out, std::string& error);

} // namespace isro::character
