#include "gateway/gateway_server.hpp"
#include "gateway/gateway_protocol.hpp"
#include "agent/session_store2.hpp"
#include "network/session.hpp"
#include "protocol/packet.hpp"
#include "protocol/massive_message.hpp"
#include "common/types.hpp"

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
                Packet resp = build_identity_response();
                session.send_packet(resp, err);
            }
            return;
        }
        case 0x2002:
            // CClientProcess::OnCLIENTNETMSG_TIMER sends an empty 0x2002 every
            // 5000 ms (ClientProcess.cpp, function at RVA 0x00583100). The
            // client has no 0x2002 receive handler in the Gateway dispatch, so
            // the keepalive is consumed without a reply.
            isro::common::log(isro::common::LogLevel::Trace,
                              "Gateway 0x2002 keepalive received (no response by protocol evidence)");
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
        case 0x6101: {
            // CClientNet::RetrieveContentServerList (RVA 0x00571070) sends an
            // empty 0x6101. The reply is the captured 0xA101 payload; shard
            // fields are read from SILKROAD_CERTIFICATION.dbo._Shard (323).
            ShardInfo shard;
            std::string shard_err;
            if (!SessionStore::load_shard(323, shard, shard_err)) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Gateway: certification shard lookup failed (" + shard_err +
                                  "); using captured shard 323/Palmyra values");
                shard.id = 323;
                shard.name = "Palmyra";
                shard.max_user = 1000;
            }
            Packet resp = build_server_list_response(shard);
            session.send_packet(resp, err);
            return;
        }
        case 0x6102: { // login
            LoginRequest req;
            std::string parse_err;
            if (!parse_login_request(packet.payload, req, parse_err)) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Gateway Login: malformed 0x6102: " + parse_err);
                Packet resp = build_login_failure();
                session.send_packet(resp, err);
                session.close();
                return;
            }
            isro::common::log(isro::common::LogLevel::Info,
                              "Gateway Login attempt user=" + req.user_id +
                              " locale=" + std::to_string(req.locale) +
                              " shard=" + std::to_string(req.shard));

            AccountInfo account;
            std::string auth_err;
            if (!SessionStore::authenticate(req.user_id, req.password, account, auth_err)) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Gateway Login rejected user=" + req.user_id + ": " + auth_err);
                Packet resp = build_login_failure();
                session.send_packet(resp, err);
                session.close();
                return;
            }

            static int next_session_id = 1;
            int session_id = next_session_id++;
            SessionStore::register_session(session_id, account.jid, account.username);
            isro::common::log(isro::common::LogLevel::Info,
                              "Gateway Login accepted user=" + req.user_id +
                              " jid=" + std::to_string(account.jid) +
                              " session=" + std::to_string(session_id));

            Packet resp = build_login_success(session_id, agent_host_, agent_port_);
            session.send_packet(resp, err);
            session.close(); // the client reconnects to the Agent endpoint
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
        case 0x6107:
            // CClientNet::RetrieveContentTcpPingServerList (RVA 0x00571270)
            // sends an empty 0x6107. No client-side receive path for its reply
            // has been established yet, so nothing is sent.
            isro::common::log(isro::common::LogLevel::Warn,
                              "Gateway: 0x6107 content TCP ping server list request received; "
                              "response structure not established, no reply sent");
            return;
        default:
            isro::common::log(isro::common::LogLevel::Warn, "Gateway: unhandled opcode=" + std::to_string(packet.opcode));
            return;
    }
}

} // namespace isro::server
