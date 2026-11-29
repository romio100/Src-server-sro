#include "agent/agent_protocol.hpp"
#include "protocol/packet.hpp"

#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace isro::server {
namespace agent_proto {

namespace {

using isro::common::u8;
using isro::common::u16;
using isro::common::u32;

void write_u8(isro::protocol::Packet& p, u8 v) { p.payload.push_back(v); }

void write_u16(isro::protocol::Packet& p, u16 v) {
    p.payload.push_back((u8)(v & 0xFF));
    p.payload.push_back((u8)((v >> 8) & 0xFF));
}

void write_u32(isro::protocol::Packet& p, u32 v) {
    for (int i = 0; i < 4; ++i) p.payload.push_back((u8)((v >> (8 * i)) & 0xFF));
}

void write_u64(isro::protocol::Packet& p, isro::common::u64 v) {
    for (int i = 0; i < 8; ++i) p.payload.push_back((u8)((v >> (8 * i)) & 0xFF));
}

// FUN_00a647c0: u16 length + raw ANSI bytes.
void write_ansi(isro::protocol::Packet& p, const std::string& s) {
    write_u16(p, (u16)s.size());
    for (char c : s) p.payload.push_back((u8)c);
}

bool read_u8(const std::vector<u8>& p, std::size_t& off, u8& out) {
    if (off + 1 > p.size()) return false;
    out = p[off++];
    return true;
}

bool read_u16(const std::vector<u8>& p, std::size_t& off, u16& out) {
    if (off + 2 > p.size()) return false;
    out = (u16)(p[off] | ((u16)p[off + 1] << 8));
    off += 2;
    return true;
}

bool read_u32(const std::vector<u8>& p, std::size_t& off, u32& out) {
    if (off + 4 > p.size()) return false;
    out = (u32)p[off] | ((u32)p[off + 1] << 8) | ((u32)p[off + 2] << 16) |
          ((u32)p[off + 3] << 24);
    off += 4;
    return true;
}

// FUN_006d19e0 reads a u16 unit count and copies that many raw bytes. The
// 0x6103 writer uses the same length-prefixed shape for both strings; the
// client stores them with ANSI/wide variants depending on the member.
bool read_prefixed_string(const std::vector<u8>& p, std::size_t& off, std::string& out,
                          std::string& error) {
    u16 n = 0;
    if (!read_u16(p, off, n)) {
        error = "truncated string length";
        return false;
    }
    if (off + n > p.size()) {
        error = "truncated string bytes";
        return false;
    }
    out.assign(reinterpret_cast<const char*>(p.data() + off), n);
    off += n;
    return true;
}

} // namespace

bool parse_connect_info(const std::vector<u8>& payload, ConnectInfo& out, std::string& error) {
    std::size_t off = 0;
    if (!read_u32(payload, off, out.session_id)) {
        error = "0x6103 truncated session id";
        return false;
    }
    if (!read_prefixed_string(payload, off, out.field1, error)) return false;
    if (!read_prefixed_string(payload, off, out.field2, error)) return false;
    if (!read_u8(payload, off, out.flag)) {
        error = "0x6103 truncated flag";
        return false;
    }
    if (off + sizeof(out.extra) > payload.size()) {
        error = "0x6103 truncated trailing bytes";
        return false;
    }
    std::memcpy(out.extra, payload.data() + off, sizeof(out.extra));
    off += sizeof(out.extra);
    if (off != payload.size()) {
        error = "0x6103 trailing bytes after connect info";
        return false;
    }
    return true;
}

isro::protocol::Packet build_connect_result(bool ok, u8 error_code) {
    isro::protocol::Packet p(0xA103);
    write_u8(p, ok ? 1 : 0);
    if (ok) {
        // FUN_00582d80 success path reads two further u8 values.
        write_u8(p, 0);
        write_u8(p, 0);
    } else {
        // FUN_00582d80 failure path reads one error code and asserts outside 1..11.
        write_u8(p, error_code);
    }
    return p;
}

bool parse_character_request(const std::vector<u8>& payload, CharacterRequest& out,
                             std::string& error) {
    std::size_t off = 0;
    if (!read_u8(payload, off, out.subtype)) {
        error = "0x7007 missing subtype";
        return false;
    }
    if (!payload.empty() && off < payload.size()) {
        // Only the string sub-type (4, verified by FUN_00fd56a0) is parsed;
        // other sub-types carry request-specific field layouts.
        if (out.subtype == 4 || out.subtype == 3 || out.subtype == 5) {
            return read_prefixed_string(payload, off, out.text, error);
        }
    }
    return true;
}

isro::protocol::Packet build_character_list(const std::vector<AgentCharacter>& chars) {
    isro::protocol::Packet p(0xB007);
    if (chars.size() > 255) {
        throw std::logic_error("build_character_list: character count exceeds the u8 wire field");
    }
    write_u8(p, 2); // type: character list (FUN_00fefd10 requires type 2)
    write_u8(p, 1); // success
    write_u8(p, (u8)chars.size());

    // The current SQL rows do not require either conditional field. Keep the
    // conditions explicit so the wire shape follows FUN_00fd8c20 exactly.
    const u8 flag_a = 0;
    const u8 flag_b = 0;
    std::size_t expected = 3; // type, success, count

    for (const auto& c : chars) {
        // Field order from FUN_00fd8c20.
        write_u32(p, 0);                 // model
        write_ansi(p, c.name);           // name (FUN_006d19e0)
        write_ansi(p, std::string());    // guild
        write_u8(p, 0);                  // +0x34
        write_u8(p, c.level);            // +0x35
        write_u64(p, 0);                 // +0x38
        write_u16(p, 0);                 // +0x40
        write_u16(p, 0);                 // +0x42
        write_u16(p, 0);                 // +0x44
        write_u32(p, 0);                 // +0xf4
        write_u32(p, 0);                 // +0x48
        write_u32(p, 0);                 // +0x4c
        write_u16(p, 0);                 // +0xf0
        write_u8(p, flag_a);             // +0x50 flag A
        write_u32(p, 0);                 // +0xEC unconditional
        if (flag_a) write_u32(p, 0);     // +0x54 only when flag A is set
        write_u8(p, 0);                  // +0x58
        write_u8(p, flag_b);             // flag B
        if (flag_b) write_ansi(p, std::string()); // +0x5C only when flag B is set
        write_u8(p, 0);                  // +0x59
        write_u8(p, 0);                  // item/equipment count
        write_u8(p, 0);                  // avatar count

        expected += 4;                   // model
        expected += 2 + c.name.size();   // name
        expected += 2;                   // guild
        expected += 30;                  // +0x34..+0xf0 fixed numeric block
        expected += 1;                   // flag A
        expected += 4;                   // +0xEC
        if (flag_a) expected += 4;       // +0x54
        expected += 1;                   // +0x58
        expected += 1;                   // flag B
        if (flag_b) expected += 2;       // empty +0x5C string
        expected += 1;                   // +0x59
        expected += 1;                   // item/equipment count
        expected += 1;                   // avatar count
    }

    if (p.payload.size() != expected) {
        throw std::logic_error(
            "build_character_list: payload length does not match the Build 692 layout");
    }
    return p;
}

isro::protocol::Packet build_character_create_result(bool ok, u16 error_code) {
    isro::protocol::Packet p(0xB007);
    write_u8(p, 1); // type: create
    write_u8(p, ok ? 1 : 0);
    if (!ok) write_u16(p, error_code);
    return p;
}

isro::protocol::Packet build_name_check_result(bool available, u16 error_code) {
    isro::protocol::Packet p(0xB007);
    write_u8(p, 4); // type: name check (FUN_00fd7b90 / FUN_00fd1c70)
    write_u8(p, available ? 1 : 0);
    if (!available) write_u16(p, error_code);
    return p;
}

isro::protocol::Packet build_select_result(bool ok, u16 error_code) {
    isro::protocol::Packet p(0xB001);
    write_u8(p, ok ? 1 : 0);
    if (!ok) write_u16(p, error_code);
    return p;
}

bool parse_select_request(const std::vector<u8>& payload, std::string& name, std::string& error) {
    std::size_t off = 0;
    u16 n = 0;
    if (!read_u16(payload, off, n)) {
        error = "0x7001 truncated length";
        return false;
    }
    const std::size_t remain = payload.size() - off;
    if (remain == n) {
        name.assign(reinterpret_cast<const char*>(payload.data() + off), n);
        return true;
    }
    if (remain == static_cast<std::size_t>(n) * 2) {
        // FUN_00fefb40: u16 character count followed by UTF-16LE code units.
        name.clear();
        for (u16 i = 0; i < n; ++i) {
            const u16 ch = (u16)(payload[off + i * 2] | ((u16)payload[off + i * 2 + 1] << 8));
            if (ch < 0x80) {
                name.push_back((char)ch);
            } else {
                name.push_back('?');
            }
        }
        return true;
    }
    error = "0x7001 string length does not match payload size";
    return false;
}

bool parse_move(const std::vector<u8>& payload, MoveInfo& out, std::string& error) {
    std::size_t off = 0;
    if (!read_u8(payload, off, out.nav_type)) {
        error = "0x7021 empty payload";
        return false;
    }
    if (out.nav_type == 0xFF) {
        error = "0x7021 invalid NavType 0xFF";
        return false;
    }
    if (out.nav_type == 0) {
        // FUN_00d7e690: u8 NavType, optional u8, u8 flag, u16 angle.
        const std::size_t remain = payload.size() - off;
        if (remain == 3) {
            out.has_extra = false;
            (void)read_u8(payload, off, out.flag);
            (void)read_u16(payload, off, out.angle);
            return true;
        }
        if (remain == 4) {
            out.has_extra = true;
            (void)read_u8(payload, off, out.extra);
            (void)read_u8(payload, off, out.flag);
            (void)read_u16(payload, off, out.angle);
            return true;
        }
        error = "0x7021 unexpected walking move size";
        return false;
    }
    {
        const std::size_t remain = payload.size() - off;
        if (remain != 8 && remain != 9 && remain != 14 && remain != 15) {
            error = "0x7021 unexpected region move size";
            return false;
        }
        out.has_extra = remain == 9 || remain == 15;
        if (out.has_extra) (void)read_u8(payload, off, out.extra);
    }
    if (!read_u16(payload, off, out.region)) {
        error = "0x7021 truncated region";
        return false;
    }
    out.wide = (out.region & 0x8000) != 0;
    const std::size_t need = out.wide ? 12 : 6;
    if (payload.size() - off != need) {
        error = "0x7021 coordinate size does not match region encoding";
        return false;
    }
    for (int i = 0; i < 3; ++i) {
        u32 v = 0;
        if (out.wide) {
            read_u32(payload, off, v);
        } else {
            u16 s = 0;
            read_u16(payload, off, s);
            v = s;
        }
        if (i == 0) out.a = v;
        else if (i == 1) out.b = v;
        else out.c = v;
    }
    return true;
}

} // namespace agent_proto
} // namespace isro::server
