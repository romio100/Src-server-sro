#include "protocol/packet.hpp"
#include <cstring>
using isro::common::u8;
using isro::common::u16;

namespace isro::protocol {

std::vector<u8> serialize(const Packet& p) {
    std::vector<u8> out;
    out.resize(4 + p.payload.size());
    u16 len = static_cast<u16>(p.payload.size());
    out[0] = static_cast<u8>(len & 0xFF);
    out[1] = static_cast<u8>((len >> 8) & 0xFF);
    out[2] = static_cast<u8>(p.opcode & 0xFF);
    out[3] = static_cast<u8>((p.opcode >> 8) & 0xFF);
    if (!p.payload.empty()) {
        std::memcpy(out.data() + 4, p.payload.data(), p.payload.size());
    }
    return out;
}

bool deserialize(const std::vector<u8>& bytes, Packet& out, std::string& error) {
    if (bytes.size() < 4) {
        error = "frame too short";
        return false;
    }
    u16 len = static_cast<u16>(bytes[0]) | (static_cast<u16>(bytes[1]) << 8);
    u16 op = static_cast<u16>(bytes[2]) | (static_cast<u16>(bytes[3]) << 8);
    if (bytes.size() != 4 + len) {
        error = "length mismatch";
        return false;
    }
    out.opcode = op;
    out.payload.assign(bytes.begin() + 4, bytes.end());
    return true;
}

bool try_extract_frame(std::vector<u8>& buffer, Packet& out, std::string& error) {
    if (buffer.size() < 4) return false;
    u16 len = static_cast<u16>(buffer[0]) | (static_cast<u16>(buffer[1]) << 8);
    if (buffer.size() < static_cast<std::size_t>(4 + len)) return false;
    std::vector<u8> frame(buffer.begin(), buffer.begin() + 4 + len);
    buffer.erase(buffer.begin(), buffer.begin() + 4 + len);
    return deserialize(frame, out, error);
}

} // namespace isro::protocol
