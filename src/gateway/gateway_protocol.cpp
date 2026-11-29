#include "gateway/gateway_protocol.hpp"
#include <cstdio>

namespace isro::server {
using isro::common::u8;
using isro::common::u16;
using isro::common::u32;
using isro::protocol::Packet;

static void write_u8(Packet& p, u8 v) { p.payload.push_back(v); }
static void write_u16(Packet& p, u16 v) {
    p.payload.push_back((u8)(v & 0xFF));
    p.payload.push_back((u8)((v >> 8) & 0xFF));
}
static void write_u32(Packet& p, u32 v) {
    for (int i = 0; i < 4; ++i) p.payload.push_back((u8)((v >> (8 * i)) & 0xFF));
}
static void write_ascii(Packet& p, const std::string& s) {
    write_u16(p, (u16)s.size());
    for (char c : s) p.payload.push_back((u8)c);
}

static bool read_u8(const std::vector<u8>& p, std::size_t& off, u8& out) {
    if (off + 1 > p.size()) return false;
    out = p[off++];
    return true;
}
static bool read_u16(const std::vector<u8>& p, std::size_t& off, u16& out) {
    if (off + 2 > p.size()) return false;
    out = (u16)(p[off] | (p[off + 1] << 8));
    off += 2;
    return true;
}
static bool read_ascii(const std::vector<u8>& p, std::size_t& off, std::string& out) {
    u16 len = 0;
    if (!read_u16(p, off, len)) return false;
    if (off + len > p.size()) return false;
    out.assign(reinterpret_cast<const char*>(p.data() + off), len);
    off += len;
    return true;
}

// Internal diagnostic code only (persisted/logged). It is NOT the original
// A10A wire code: the original resolves credentials inside stored procedures
// that are unavailable, so no internal code is sent on the wire.
static int internal_auth_code(const std::string& error) {
    if (error == "invalid password") return 1;
    if (error == "unknown account") return 2;
    if (error == "account blocked") return 3;
    return 9;
}

bool is_login_opcode(u16 opcode) {
    return opcode == kLoginOpcodeLegacy || opcode == kLoginOpcodeBuild692;
}

std::string format_gateway_rx_log(u16 opcode, const std::vector<u8>& payload) {
    if (is_login_opcode(opcode)) {
        char op[8];
        std::snprintf(op, sizeof(op), "0x%04X", opcode);
        return std::string("Gateway RX opcode=") + op + " (Login) credentials redacted";
    }
    static const char* digits = "0123456789abcdef";
    std::string hex;
    hex.reserve(payload.size() * 2);
    for (u8 b : payload) {
        hex.push_back(digits[b >> 4]);
        hex.push_back(digits[b & 0x0F]);
    }
    return "Gateway RX opcode=" + std::to_string(opcode) +
           " len=" + std::to_string(payload.size()) + " payload=" + hex;
}

Packet build_identity_response() {
    Packet p(0x2001);
    write_ascii(p, "GatewayServer");
    write_u8(p, 0);
    return p;
}

Packet build_server_list_response(const ShardInfo& shard) {
    Packet p(0xA101);
    write_u8(p, 1);
    write_u8(p, 0x15);
    write_ascii(p, "SRO_Global_TestBed");
    write_u8(p, 0);
    write_u8(p, 1);
    write_u16(p, (u16)shard.id);
    // The normal login parser reads the shard name through FUN_006f23d0
    // (u16 character count, then count*2 bytes of UTF-16LE), unlike the
    // ANSI group name. The old ANSI name made the parser walk off the frame,
    // which is why the client retried 0x6101.
    write_u16(p, (u16)shard.name.size());
    for (char c : shard.name) {
        p.payload.push_back((u8)c);
        p.payload.push_back(0);
    }
    write_u16(p, (u16)shard.max_user);
    write_u8(p, 0);
    return p;
}

u16 login_response_opcode(u16 request_opcode) {
    return request_opcode == kLoginOpcodeBuild692 ? (u16)0xA10A : (u16)0xA102;
}

Packet build_login_success(u16 response_opcode, int session_id, const std::string& agent_host,
                           u16 agent_port, u8 session_flag, const std::string& session_notice) {
    Packet p(response_opcode);
    write_u8(p, kLoginResultSuccess);
    write_u32(p, (u32)session_id);
    write_ascii(p, agent_host);
    write_u16(p, agent_port);
    // The original appends the flag unconditionally and only reads the
    // optional string from the session when the flag equals 2.
    write_u8(p, session_flag);
    if (session_flag == 2) {
        write_ascii(p, session_notice);
    }
    return p;
}

Packet build_login_failure(u16 response_opcode, u8 failure_code) {
    Packet p(response_opcode);
    write_u8(p, kLoginResultFailure);
    write_u8(p, failure_code);
    return p;
}

bool parse_login_request(const std::vector<u8>& payload, LoginRequest& out, std::string& error) {
    std::size_t off = 0;
    if (!read_u8(payload, off, out.locale)) {
        error = "missing locale";
        return false;
    }
    if (!read_ascii(payload, off, out.user_id)) {
        error = "truncated user id";
        return false;
    }
    if (!read_ascii(payload, off, out.password)) {
        error = "truncated password";
        return false;
    }
    if (!read_u16(payload, off, out.shard)) {
        error = "missing shard id";
        return false;
    }
    if (out.user_id.empty()) {
        error = "empty user id";
        return false;
    }
    if (off < payload.size()) {
        out.has_trailing = true;
        out.trailing = payload[off++];
    }
    // Any further bytes are ignored, matching the original client parser.
    return true;
}

LoginOutcome process_login(u16 opcode, const std::vector<u8>& payload,
                           const std::string& remote_ip, const LoginServices& services) {
    LoginOutcome outcome;
    outcome.opcode = opcode;

    std::string parse_err;
    if (!parse_login_request(payload, outcome.request, parse_err)) {
        outcome.status = LoginStatus::Malformed;
        outcome.error = parse_err;
        outcome.error_code = 9;
        return outcome;
    }

    std::string auth_err;
    if (!services.authenticate || !services.authenticate(outcome.request.user_id,
                                                         outcome.request.password,
                                                         outcome.account, auth_err)) {
        outcome.status = LoginStatus::AuthFailed;
        outcome.error = auth_err.empty() ? "authenticate service unavailable" : auth_err;
        outcome.error_code = internal_auth_code(auth_err);
        return outcome;
    }

    int session_id = 0;
    std::string create_err;
    if (!services.create_session ||
        !services.create_session(outcome.account.jid, outcome.account.username, remote_ip,
                                 session_id, create_err)) {
        outcome.status = LoginStatus::SessionFailed;
        outcome.error = create_err.empty() ? "session store unavailable" : create_err;
        outcome.error_code = 9;
        return outcome;
    }

    outcome.status = LoginStatus::Accepted;
    outcome.session_id = session_id;
    outcome.error_code = 0;
    return outcome;
}

} // namespace isro::server
