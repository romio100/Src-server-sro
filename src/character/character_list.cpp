#include "character/character_list.hpp"
#include <cstring>

namespace isro::character {

std::vector<isro::common::u8> serialize_entry(const CharacterListEntry& e) {
    std::vector<isro::common::u8> out(16, 0);
    auto w16 = [&](std::size_t off, std::uint16_t v) {
        out[off] = static_cast<isro::common::u8>(v & 0xFF);
        out[off+1] = static_cast<isro::common::u8>((v >> 8) & 0xFF);
    };
    auto w32 = [&](std::size_t off, std::uint32_t v) {
        out[off] = static_cast<isro::common::u8>(v & 0xFF);
        out[off+1] = static_cast<isro::common::u8>((v >> 8) & 0xFF);
        out[off+2] = static_cast<isro::common::u8>((v >> 16) & 0xFF);
        out[off+3] = static_cast<isro::common::u8>((v >> 24) & 0xFF);
    };
    w16(0, e.field0);
    w16(2, e.field1);
    w16(4, e.field2);
    w16(6, e.field3);
    w16(8, e.field4);
    w16(10, e.field5);
    w32(12, e.field6);
    return out;
}

bool deserialize_entry(const std::vector<isro::common::u8>& bytes, CharacterListEntry& out, std::string& error) {
    if (bytes.size() != 16) { error = "entry size must be 16"; return false; }
    auto r16 = [&](std::size_t off) {
        return static_cast<std::uint16_t>(bytes[off]) | (static_cast<std::uint16_t>(bytes[off+1]) << 8);
    };
    auto r32 = [&](std::size_t off) {
        return static_cast<std::uint32_t>(bytes[off]) |
               (static_cast<std::uint32_t>(bytes[off+1]) << 8) |
               (static_cast<std::uint32_t>(bytes[off+2]) << 16) |
               (static_cast<std::uint32_t>(bytes[off+3]) << 24);
    };
    out.field0 = static_cast<std::uint16_t>(r16(0));
    out.field1 = static_cast<std::uint16_t>(r16(2));
    out.field2 = static_cast<std::uint16_t>(r16(4));
    out.field3 = static_cast<std::uint16_t>(r16(6));
    out.field4 = static_cast<std::uint16_t>(r16(8));
    out.field5 = static_cast<std::uint16_t>(r16(10));
    out.field6 = r32(12);
    return true;
}

} // namespace isro::character
