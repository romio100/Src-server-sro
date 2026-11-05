#include "agent/agent_server.hpp"
#include "network/session.hpp"
#include "protocol/packet.hpp"
#include "common/types.hpp"
#include <cstdio>
#include <string>

namespace isro::server {
using isro::common::u8;
using isro::common::u16;
using isro::common::u32;
using isro::network::Session;
using isro::protocol::Packet;

static void write_u8(Packet& p, u8 v) { p.payload.push_back(v); }
static void write_u16(Packet& p, u16 v) { p.payload.push_back((u8)(v & 0xFF)); p.payload.push_back((u8)((v>>8)&0xFF)); }
static void write_u32(Packet& p, u32 v) { for (int i=0;i<4;i++) p.payload.push_back((u8)((v>>(8*i))&0xFF)); }
static void write_ascii(Packet& p, const std::string& s) {
    write_u16(p, (u16)s.size());
    for (char c : s) p.payload.push_back((u8)c);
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
            Packet resp(0xA103);
            write_u8(resp, 1); // success
            session.send_packet(resp, err);
            return;
        }
        case 0x7007: { // CHARACTER_SCREEN
            Packet resp(0xB007);
            write_u8(resp, 0); // character count (none yet)
            session.send_packet(resp, err);
            return;
        }
        default:
            isro::common::log(isro::common::LogLevel::Warn, "Agent: unhandled opcode=" + std::to_string(packet.opcode));
            return;
    }
}

} // namespace isro::server