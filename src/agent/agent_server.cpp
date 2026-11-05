#include "agent/agent_server.hpp"
#include "agent/session_store2.hpp"
#include "network/session.hpp"
#include "protocol/packet.hpp"
#include "common/types.hpp"
#include <cstring>
#include <string>
#include <vector>

namespace isro::server {
using isro::common::u8;
using isro::common::u16;
using isro::common::u32;
using isro::common::i32;
using isro::network::Session;
using isro::protocol::Packet;

static void write_u8(Packet& p, u8 v) { p.payload.push_back(v); }
static void write_u16(Packet& p, u16 v) { p.payload.push_back((u8)(v & 0xFF)); p.payload.push_back((u8)((v>>8)&0xFF)); }
static void write_u32(Packet& p, u32 v) { for (int i=0;i<4;i++) p.payload.push_back((u8)((v>>(8*i))&0xFF)); }
static void write_i32(Packet& p, i32 v) { write_u32(p, (u32)v); }
static void write_f32(Packet& p, float v) {
    u32 u; std::memcpy(&u, &v, sizeof(u));
    write_u32(p, u);
}
static void write_ascii(Packet& p, const std::string& s) {
    write_u16(p, (u16)s.size());
    for (char c : s) p.payload.push_back((u8)c);
}
static i32 read_i32(const std::vector<u8>& p, std::size_t& off) {
    u32 v = p.at(off) | (p.at(off+1)<<8) | (p.at(off+2)<<16) | (p.at(off+3)<<24); off += 4; return (i32)v;
}
static float read_f32(const std::vector<u8>& p, std::size_t& off) {
    u32 v = p.at(off) | (p.at(off+1)<<8) | (p.at(off+2)<<16) | (p.at(off+3)<<24); off += 4;
    float f; std::memcpy(&f, &v, sizeof(f)); return f;
}

AgentServer::AgentServer(isro::common::u16 port) : ServiceBase("AgentServer", port) {}

void AgentServer::on_packet(Session& session, const Packet& packet) {
    std::string err;
    isro::common::log(isro::common::LogLevel::Debug, "Agent: opcode=" + std::to_string(packet.opcode) + " len=" + std::to_string(packet.payload.size()));
    switch (packet.opcode) {
        case 0x9000:
            return;
        case 0x2001: {
            Packet resp(0x2001);
            write_ascii(resp, "AgentServer");
            write_u8(resp, 0);
            session.send_packet(resp, err);
            return;
        }
        case 0x6103: { // CONNECTION
            std::size_t off = 0;
            i32 session_id = 0;
            if (packet.payload.size() >= 4) session_id = read_i32(packet.payload, off);
            AgentSession as;
            bool ok = SessionStore::validate_session(session_id, as);
            Packet resp(0xA103);
            if (ok) {
                sessions_[session_id] = as;
                session_ids_[&session] = session_id;
                write_u8(resp, 1);
                write_i32(resp, session_id);
            } else {
                write_u8(resp, 0);
            }
            session.send_packet(resp, err);
            return;
        }
        case 0x7007: { // CHARACTER_SCREEN
            auto it = session_ids_.find(&session);
            if (it == session_ids_.end()) return;
            auto sit = sessions_.find(it->second);
            if (sit == sessions_.end()) return;
            Packet resp(0xB007);
            write_u8(resp, (u8)sit->second.characters.size());
            for (auto& c : sit->second.characters) {
                write_u32(resp, (u32)c.id);
                write_ascii(resp, c.name);
                write_u8(resp, c.level);
                write_u32(resp, c.hp);
                write_u32(resp, c.mp);
                write_f32(resp, c.x);
                write_f32(resp, c.y);
                write_f32(resp, c.z);
            }
            session.send_packet(resp, err);
            return;
        }
        case 0x7001: { // CHARACTER_SELECT / ENTER
            auto it = session_ids_.find(&session);
            if (it == session_ids_.end()) return;
            auto sit = sessions_.find(it->second);
            if (sit == sessions_.end()) return;
            std::size_t off = 0;
            i32 char_id = 0;
            if (packet.payload.size() >= 4) char_id = read_i32(packet.payload, off);
            // if no chars, create one
            if (sit->second.characters.empty()) {
                AgentCharacter c;
                SessionStore::create_character(sit->second.account_id, "Char1", c);
                sit->second.characters.push_back(c);
                char_id = c.id;
            }
            if (char_id == 0 && !sit->second.characters.empty()) char_id = sit->second.characters[0].id;
            sit->second.selected_character_id = char_id;
            // persist
            SessionStore::save_characters(sit->second.account_id, sit->second.characters);

            Packet resp(0xB001);
            write_u8(resp, 1);
            write_i32(resp, char_id);
            session.send_packet(resp, err);
            return;
        }
        case 0x7021: { // MOVEMENT request
            auto it = session_ids_.find(&session);
            if (it == session_ids_.end()) return;
            auto sit = sessions_.find(it->second);
            if (sit == sessions_.end()) return;
            if (sit->second.selected_character_id == 0) return;
            std::size_t off = 0;
            float x=0,y=0,z=0;
            if (packet.payload.size() >= 12) {
                x = read_f32(packet.payload, off);
                y = read_f32(packet.payload, off);
                z = read_f32(packet.payload, off);
            }
            // update selected char
            for (auto& c : sit->second.characters) {
                if (c.id == sit->second.selected_character_id) {
                    c.x = x; c.y = y; c.z = z;
                }
            }
            SessionStore::save_characters(sit->second.account_id, sit->second.characters);

            // broadcast movement to all sessions
            Packet move(0xB021);
            write_i32(move, sit->second.selected_character_id);
            write_f32(move, x);
            write_f32(move, y);
            write_f32(move, z);
            for (auto& s : sessions_) {
                // find session object? We don't have pointer mapping reverse. Skip broadcast to objects; send to current session only for now.
            }
            session.send_packet(move, err);
            return;
        }
        default:
            isro::common::log(isro::common::LogLevel::Warn, "Agent: unhandled opcode=" + std::to_string(packet.opcode));
            return;
    }
}

} // namespace isro::server