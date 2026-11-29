#include "gateway/gateway_server.hpp"
#include "agent/session_store2.hpp"
#include "network/session.hpp"
#include "protocol/packet.hpp"
#include "protocol/massive_message.hpp"
#include "common/types.hpp"

#include <cstring>
#include <cstdio>
#include <string>

namespace isro::server {
using isro::common::u8;
using isro::common::u16;
using isro::common::u32;
using isro::network::Session;
using isro::protocol::Packet;

static u8 read_u8(const std::vector<u8>& p, std::size_t& off) {
    u8 v = p.at(off); off += 1; return v;
}
static u16 read_u16(const std::vector<u8>& p, std::size_t& off) {
    u16 v = p.at(off) | (p.at(off+1) << 8); off += 2; return v;
}
static u32 read_u32(const std::vector<u8>& p, std::size_t& off) {
    u32 v = p.at(off) | (p.at(off+1)<<8) | (p.at(off+2)<<16) | (p.at(off+3)<<24); off += 4; return v;
}
static std::string read_ascii(const std::vector<u8>& p, std::size_t& off) {
    u16 len = read_u16(p, off);
    std::string s;
    if (len > 0) {
        s.assign(reinterpret_cast<const char*>(p.data() + off), len);
        off += len;
    }
    return s;
}
static void write_u8(Packet& p, u8 v) { p.payload.push_back(v); }
static void write_u16(Packet& p, u16 v) { p.payload.push_back((u8)(v & 0xFF)); p.payload.push_back((u8)((v>>8)&0xFF)); }
static void write_u32(Packet& p, u32 v) { for (int i=0;i<4;i++) p.payload.push_back((u8)((v>>(8*i))&0xFF)); }
static void write_ascii(Packet& p, const std::string& s) {
    write_u16(p, (u16)s.size());
    for (char c : s) p.payload.push_back((u8)c);
}

GatewayServer::GatewayServer(isro::common::u16 port, std::string agent_host, isro::common::u16 agent_port)
    : ServiceBase("GatewayServer", port), agent_host_(std::move(agent_host)), agent_port_(agent_port) {}

static std::string hexdump(const std::vector<u8>& data) {
    std::string out;
    for (u8 b : data) {
        char buf[4];
        std::snprintf(buf, sizeof(buf), "%02x", b);
        out += buf;
    }
    return out;
}

void GatewayServer::on_packet(Session& session, const Packet& packet) {
    std::string err;
    if (packet.opcode == 0x6102) {
        isro::common::log(isro::common::LogLevel::Info, "Gateway RX opcode=0x6102 (Login) credentials redacted");
    } else {
        isro::common::log(isro::common::LogLevel::Debug, "Gateway RX opcode=" + std::to_string(packet.opcode) + " len=" + std::to_string(packet.payload.size()) + " payload=" + hexdump(packet.payload));
    }
    switch (packet.opcode) {
        case 0x9000: // handshake accept
            return;
        case 0x2001: { // identity
            std::size_t off = 0;
            std::string name = read_ascii(packet.payload, off);
            if (name == "SR_Client") {
                Packet resp(0x2001);
                write_ascii(resp, "GatewayServer");
                write_u8(resp, 0);
                session.send_packet(resp, err);
            }
            return;
        }
        case 0x2002: // ping
            return;
        case 0x6100: { // patch
            std::size_t off = 0;
            u8 locale = read_u8(packet.payload, off);
            std::string identity = read_ascii(packet.payload, off);
            u32 version = read_u32(packet.payload, off);

            // seeds
            Packet seed1(0x2005);
            const u8 s1[] = {0x01,0x00,0x01,0x47,0x01,0x05,0x00,0x00,0x00,0x02};
            seed1.payload.assign(s1, s1+sizeof(s1));
            session.send_packet(seed1, err);

            Packet seed2(0x6005);
            const u8 s2[] = {0x03,0x00,0x02,0x00,0x02};
            seed2.payload.assign(s2, s2+sizeof(s2));
            session.send_packet(seed2, err);

            // The Build 692 client routes 0xA100 only through the 0x600D gather
            // channel; a standalone 0xA100 CMsg reaches the handler with a null
            // CMassiveMsg and faults at 0x40F682.
            std::vector<Packet> ack;
            std::string ack_err;
            if (!isro::protocol::build_client_module_ack(ack, ack_err)) {
                isro::common::log(isro::common::LogLevel::Error,
                                  "Gateway: failed to build 0xA100 massive ack: " + ack_err);
                return;
            }
            for (const auto& fragment : ack) {
                session.send_packet(fragment, err);
            }
            return;
        }
        case 0x6101: { // server list
            Packet resp(0xA101);
            write_u8(resp, 1);
            write_u8(resp, 0x15);
            write_ascii(resp, "SRO_Global_TestBed");
            write_u8(resp, 0);
            // one shard
            write_u8(resp, 1);
            write_u16(resp, 323);
            write_ascii(resp, "Palmyra");
            write_u16(resp, 0);
            write_u16(resp, 1000);
            write_u8(resp, 1);
            write_u8(resp, 0);
            session.send_packet(resp, err);
            return;
        }
        case 0x6102: { // login
            std::size_t off = 0;
            u8 locale = read_u8(packet.payload, off);
            std::string id = read_ascii(packet.payload, off);
            std::string pw = read_ascii(packet.payload, off);
            u16 server = read_u16(packet.payload, off);
            isro::common::log(isro::common::LogLevel::Info, "Gateway Login attempt user=" + id + " locale=" + std::to_string(locale) + " shard=" + std::to_string(server));

            static int next_session_id = 1;
            int session_id = next_session_id++;
            SessionStore::register_session(session_id, 1, id);

            Packet resp(0xA102);
            write_u8(resp, 1);
            write_u32(resp, (u32)session_id);
            write_ascii(resp, agent_host_);
            write_u16(resp, agent_port_);
            session.send_packet(resp, err);
            session.close(); // reference disconnects after login
            return;
        }
        case 0x6104: { // launcher
            // 0xA104 is a massive-only handler in the Build 692 client; the
            // standalone payload caused a null CMassiveMsg fault at 0x40F682.
            // The payload itself is unchanged: one zero "news count" byte.
            std::vector<Packet> news;
            std::string news_err;
            if (!isro::protocol::build_launcher_news_ack(news, news_err)) {
                isro::common::log(isro::common::LogLevel::Error,
                                  "Gateway: failed to build 0xA104 massive news ack: " + news_err);
                return;
            }
            for (const auto& fragment : news) {
                session.send_packet(fragment, err);
            }
            return;
        }
        default:
            isro::common::log(isro::common::LogLevel::Warn, "Gateway: unhandled opcode=" + std::to_string(packet.opcode));
            return;
    }
}

} // namespace isro::server