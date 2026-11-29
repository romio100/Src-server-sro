#include "agent/agent_server.hpp"
#include "agent/agent_protocol.hpp"
#include "agent/session_store2.hpp"
#include "db/log_store.hpp"
#include "network/session.hpp"
#include "protocol/packet.hpp"
#include "common/types.hpp"
#include <cstdio>
#include <string>
#include <vector>

namespace isro::server {
using isro::common::u8;
using isro::common::u16;
using isro::common::u32;
using isro::network::Session;
using isro::protocol::Packet;

namespace {

std::string hex_prefix(const std::vector<u8>& data, std::size_t max_bytes = 64) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    const std::size_t n = data.size() < max_bytes ? data.size() : max_bytes;
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 0x0F]);
    }
    if (data.size() > n) out += "...";
    return out;
}

} // namespace

AgentServer::AgentServer(isro::common::u16 port) : ServiceBase("AgentServer", port) {}

void AgentServer::on_packet(Session& session, const Packet& packet) {
    std::string err;
    // 0x6103 carries the account name and its password digest; never log it.
    const bool redacted = packet.opcode == 0x6103;
    isro::common::log(isro::common::LogLevel::Debug,
                      "Agent: opcode=" + std::to_string(packet.opcode) + " len=" +
                          std::to_string(packet.payload.size()) +
                          (redacted ? " payload=<redacted>"
                                    : " payload=" + hex_prefix(packet.payload)));
    switch (packet.opcode) {
        case 0x9000:
            return;
        case 0x2001: {
            Packet resp(0x2001);
            const std::string name = "AgentServer";
            resp.payload.push_back((u8)(name.size() & 0xFF));
            resp.payload.push_back((u8)((name.size() >> 8) & 0xFF));
            for (char c : name) resp.payload.push_back((u8)c);
            resp.payload.push_back(0);
            session.send_packet(resp, err);
            return;
        }
        case 0x6103: { // connect information (FUN_00580c90)
            agent_proto::ConnectInfo info;
            std::string perr;
            if (!agent_proto::parse_connect_info(packet.payload, info, perr)) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Agent: malformed 0x6103 (" + perr + ") payload=<redacted>");
                return;
            }
            AgentSession as;
            if (SessionStore::validate_session((int)info.session_id, as)) {
                sessions_[(int)info.session_id] = as;
                session_ids_[&session] = (int)info.session_id;
                isro::common::log(isro::common::LogLevel::Info,
                                  "Agent: session " + std::to_string(info.session_id) +
                                      " accepted for account " + as.username + " (" +
                                      std::to_string(as.characters.size()) + " characters)");
                LogStore::protocol_event("RX", "agent", 0x6103, (int)packet.payload.size(), {},
                                         (int)info.session_id, as.account_id, "session connect");
                Packet resp = agent_proto::build_connect_result(true);
                session.send_packet(resp, err);
            } else {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Agent: session " + std::to_string(info.session_id) +
                                      " rejected: " + SessionStore::last_error());
                LogStore::protocol_event("RX", "agent", 0x6103, (int)packet.payload.size(), {},
                                         (int)info.session_id, 0,
                                         "session connect rejected");
                // FUN_00582d80 asserts unless the failure code is 1..11.
                Packet resp = agent_proto::build_connect_result(false, 1);
                session.send_packet(resp, err);
            }
            return;
        }
        case 0x7007: { // character service request, subtype first
            auto it = session_ids_.find(&session);
            if (it == session_ids_.end()) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Agent: 0x7007 before 0x6103, ignored");
                return;
            }
            auto sit = sessions_.find(it->second);
            if (sit == sessions_.end()) return;

            agent_proto::CharacterRequest req;
            std::string perr;
            if (!agent_proto::parse_character_request(packet.payload, req, perr)) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Agent: malformed 0x7007 (" + perr + ") payload=" +
                                      hex_prefix(packet.payload));
                return;
            }
            if (req.subtype == 2) {
                AgentSession refreshed;
                if (!SessionStore::validate_session(sit->second.session_id, refreshed)) {
                    isro::common::log(isro::common::LogLevel::Error,
                                      "Agent: character list refresh failed: " +
                                          SessionStore::last_error());
                    return;
                }
                sit->second.characters = refreshed.characters;
                Packet resp = agent_proto::build_character_list(sit->second.characters);
                session.send_packet(resp, err);
                isro::common::log(isro::common::LogLevel::Info,
                                  "Agent: character list sent (" +
                                      std::to_string(sit->second.characters.size()) + " entries)");
            } else if (req.subtype == 4) {
                // FUN_00fcf770 / FUN_00fd56a0 send subtype 4 followed by a
                // single length-prefixed name. This is the Check Name button:
                // it only reports availability. It must never create a
                // character; creation is a separate subtype-1 request.
                isro::common::log(isro::common::LogLevel::Info,
                                  "Agent: 0x7007 subtype 4 (name check) name=\"" +
                                      req.text + "\" payload=" + hex_prefix(packet.payload));

                // Server-side validity matching the AgentCharacter constraints:
                // VARCHAR(32) and CHECK (LEN(name) BETWEEN 1 AND 32). The
                // client already enforces its stricter 2..12/allowed-character
                // rule before sending.
                const bool blank = req.text.find_first_not_of(' ') == std::string::npos;
                const bool valid = !blank && req.text.size() <= 32;

                bool available = false;
                bool check_ok = true;
                if (valid) {
                    std::string name_err;
                    if (!SessionStore::character_name_available(
                            sit->second.account_id, req.text, available, name_err)) {
                        isro::common::log(isro::common::LogLevel::Error,
                                          "Agent: name check '" + req.text +
                                              "' failed: " + name_err);
                        // Never report a name as available if the check
                        // could not be performed.
                        check_ok = false;
                    }
                }

                u16 error_code = 0;
                if (!valid) {
                    error_code = 0x040D; // UIO_MSG_ERROR_CHARACTER_NAME_NOT_ALLOWED
                } else if (!check_ok) {
                    error_code = 0x0406; // "failed to create" (name check unavailable)
                } else if (!available) {
                    error_code = 0x0411; // UIO_MSG_ERROR_OVERLAP (name already taken)
                }
                const bool accepted = valid && check_ok && available;
                Packet resp = agent_proto::build_name_check_result(accepted, error_code);
                session.send_packet(resp, err);
                isro::common::log(isro::common::LogLevel::Info,
                                  "Agent: name check '" + req.text + "' -> " +
                                      (accepted ? "available" : "rejected"));
            } else {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Agent: 0x7007 subtype " + std::to_string((int)req.subtype) +
                                      " is not implemented (request layout unverified) payload=" +
                                      hex_prefix(packet.payload));
            }
            return;
        }
        case 0x7001: { // character select/join, one name string
            auto it = session_ids_.find(&session);
            if (it == session_ids_.end()) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Agent: 0x7001 before 0x6103, ignored");
                return;
            }
            auto sit = sessions_.find(it->second);
            if (sit == sessions_.end()) return;

            std::string name;
            std::string perr;
            if (!agent_proto::parse_select_request(packet.payload, name, perr)) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Agent: malformed 0x7001 (" + perr + ") payload=" +
                                      hex_prefix(packet.payload));
                return;
            }
            int character_id = 0;
            for (const auto& c : sit->second.characters) {
                if (c.name == name) {
                    character_id = c.id;
                    break;
                }
            }
            int select_code = 1;
            bool selected = character_id != 0 &&
                            SessionStore::select_character(sit->second.session_id,
                                                           character_id, select_code) &&
                            select_code == 0;
            Packet resp = selected ? agent_proto::build_select_result(true)
                                   : agent_proto::build_select_result(false, 0);
            session.send_packet(resp, err);
            if (selected) {
                sit->second.selected_character_id = character_id;
                isro::common::log(isro::common::LogLevel::Info,
                                  "Agent: character select '" + name + "' -> id " +
                                      std::to_string(character_id));
                LogStore::protocol_event("RX", "agent", 0x7001, (int)packet.payload.size(), {},
                                         sit->second.session_id, sit->second.account_id,
                                         "character select '" + name + "'");
            } else {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Agent: character select '" + name + "' failed (code " +
                                      std::to_string(select_code) + ")");
            }
            return;
        }
        case 0x7021: { // movement state
            auto it = session_ids_.find(&session);
            if (it == session_ids_.end()) return;
            auto sit = sessions_.find(it->second);
            if (sit == sessions_.end()) return;

            agent_proto::MoveInfo mv;
            std::string perr;
            if (!agent_proto::parse_move(packet.payload, mv, perr)) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  "Agent: malformed 0x7021 (" + perr + ") payload=" +
                                      hex_prefix(packet.payload));
                return;
            }
            char detail[160];
            if (mv.nav_type == 0) {
                std::snprintf(detail, sizeof(detail),
                              "nav=0 flag=%u angle=%u has_extra=%d extra=%u", (unsigned)mv.flag,
                              (unsigned)mv.angle, mv.has_extra ? 1 : 0, (unsigned)mv.extra);
            } else {
                std::snprintf(detail, sizeof(detail), "nav=%u region=%u wide=%d a=%u b=%u c=%u",
                              (unsigned)mv.nav_type, (unsigned)mv.region, mv.wide ? 1 : 0,
                              (unsigned)mv.a, (unsigned)mv.b, (unsigned)mv.c);
            }
            // 0xB021 is not a client-received opcode, and position persistence
            // needs a verified region-to-world conversion that does not exist yet.
            isro::common::log(isro::common::LogLevel::Info,
                              std::string("Agent: movement char=") +
                                  std::to_string(sit->second.selected_character_id) + " " +
                                  detail);
            return;
        }
        default:
            isro::common::log(isro::common::LogLevel::Warn,
                              "Agent: unhandled opcode=" + std::to_string(packet.opcode));
            return;
    }
}

} // namespace isro::server
