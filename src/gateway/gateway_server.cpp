#include "gateway/gateway_server.hpp"
#include "gateway/gateway_protocol.hpp"
#include "agent/session_store2.hpp"
#include "db/log_store.hpp"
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
static std::string opcode_hex(u16 opcode) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%04X", opcode);
    return buf;
}

static void send_login_response(Session& session, const Packet& response) {
    std::string err;
    if (!session.send_packet(response, err)) {
        isro::common::log(isro::common::LogLevel::Warn,
                          "Gateway: response " + opcode_hex(response.opcode) +
                              " was not fully sent: " + err);
        LogStore::error("WARN", "gateway",
                        "response " + opcode_hex(response.opcode) + " send failed", err);
    }
}

GatewayServer::GatewayServer(isro::common::u16 port, std::string agent_host,
                             isro::common::u16 agent_port, isro::common::u8 session_flag,
                             std::string session_notice)
    : ServiceBase("GatewayServer", port),
      agent_host_(std::move(agent_host)),
      agent_port_(agent_port),
      session_flag_(session_flag),
      session_notice_(std::move(session_notice)) {}

void GatewayServer::on_packet(Session& session, const Packet& packet) {
    std::string err;
    isro::common::log(is_login_opcode(packet.opcode) ? isro::common::LogLevel::Info
                                                     : isro::common::LogLevel::Debug,
                      format_gateway_rx_log(packet.opcode, packet.payload));

    if (is_login_opcode(packet.opcode)) {
        LoginServices services;
        services.authenticate = [](const std::string& user, const std::string& password,
                                   AccountInfo& account, std::string& error) {
            return SessionStore::authenticate(user, password, account, error);
        };
        services.create_session = [](int account_id, const std::string& username,
                                     const std::string& remote_ip, int& session_id,
                                     std::string& error) {
            return SessionStore::create_session(account_id, username, remote_ip, session_id, error);
        };

        const std::string remote_ip = session.peer_ip();
        LoginOutcome outcome = process_login(packet.opcode, packet.payload, remote_ip, services);
        if (outcome.status != LoginStatus::Malformed) {
            LogStore::protocol_event("RX", "gateway", packet.opcode, (int)packet.payload.size(),
                                     {}, 0, 0, "login request");
        }
        switch (outcome.status) {
            case LoginStatus::Malformed: {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Gateway Login: malformed " + opcode_hex(packet.opcode) + ": " +
                                      outcome.error);
                LogStore::error("WARN", "gateway", "malformed " + opcode_hex(packet.opcode),
                                outcome.error);
                send_login_response(session,
                                    build_login_failure(login_response_opcode(packet.opcode),
                                                        kGatewayFailureCodeGeneric));
                session.close();
                return;
            }
            case LoginStatus::AuthFailed: {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Gateway Login rejected user=" + outcome.request.user_id + ": " +
                                      outcome.error);
                LogStore::login("LOGIN_FAILURE", outcome.request.user_id, 0, 0, remote_ip,
                                outcome.error_code, outcome.error);
                send_login_response(session,
                                    build_login_failure(login_response_opcode(packet.opcode),
                                                        kGatewayFailureCodeGeneric));
                session.close();
                return;
            }
            case LoginStatus::SessionFailed: {
                isro::common::log(isro::common::LogLevel::Error,
                                  "Gateway Login failed to persist session for user=" +
                                      outcome.request.user_id + ": " + outcome.error);
                LogStore::login("LOGIN_FAILURE", outcome.request.user_id, outcome.account.jid, 0,
                                remote_ip, outcome.error_code,
                                "session persistence failed: " + outcome.error);
                send_login_response(session,
                                    build_login_failure(login_response_opcode(packet.opcode),
                                                        kGatewayFailureCodeGeneric));
                session.close();
                return;
            }
            case LoginStatus::Accepted: {
                isro::common::log(isro::common::LogLevel::Info,
                                  "Gateway Login accepted user=" + outcome.request.user_id +
                                      " jid=" + std::to_string(outcome.account.jid) +
                                      " session=" + std::to_string(outcome.session_id) +
                                      " flag=" + std::to_string((int)session_flag_));
                LogStore::login("LOGIN_SUCCESS", outcome.account.username, outcome.account.jid,
                                outcome.session_id, remote_ip, 0,
                                "shard " + std::to_string(outcome.request.shard));
                send_login_response(
                    session, build_login_success(login_response_opcode(packet.opcode),
                                                 outcome.session_id, agent_host_, agent_port_,
                                                 session_flag_, session_notice_));
                session.close(); // the client reconnects to the Agent endpoint
                return;
            }
        }
        return;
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
            // fields come from SRO_SHARED.dbo.Shard through dbo.GetShard (323).
            ShardInfo shard;
            std::string shard_err;
            if (!SessionStore::load_shard(323, shard, shard_err)) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Gateway: shard lookup failed (" + shard_err +
                                  "); using captured shard 323/Palmyra values");
                LogStore::error("WARN", "gateway", "shard lookup failed", shard_err);
                shard.id = 323;
                shard.name = "Palmyra";
                shard.max_user = 1000;
            }
            Packet resp = build_server_list_response(shard);
            session.send_packet(resp, err);
            return;
        }
        // 0x6102 and 0x610A are handled by the shared login flow above.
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
