// Exact-byte tests for Gateway responses and the 0x6102/0x610A login parser.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "gateway/gateway_protocol.hpp"
#include "protocol/packet.hpp"
#include <cassert>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace isro::server;
using isro::protocol::Packet;

static std::vector<isro::common::u8> from_hex(const std::string& hex) {
    std::vector<isro::common::u8> out;
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2) {
        out.push_back((isro::common::u8)std::stoul(hex.substr(i, 2), nullptr, 16));
    }
    return out;
}

static std::string to_hex(const std::vector<isro::common::u8>& data) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (auto b : data) {
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 0xF]);
    }
    return out;
}

int main() {
    // 1. Identity response is unchanged (captured 2026-11-07T18:33:19.947).
    {
        Packet p = build_identity_response();
        assert(p.opcode == 0x2001);
        assert(to_hex(p.payload) == "0d004761746577617953657276657200");
        std::printf("PASS: 0x2001 identity bytes\n");
    }

    // 2. A101 server list: ANSI group name, UTF-16LE shard name, max users u16.
    {
        ShardInfo shard{323, "Palmyra", 1000};
        Packet p = build_server_list_response(shard);
        assert(p.opcode == 0xA101);
        const std::string expected =
            "01151200" "53524f5f476c6f62616c5f54657374426564" "0001"
            "4301" "0700"
            "500061006c006d00790072006100"
            "e803" "00";
        assert(to_hex(p.payload) == expected);
        std::printf("PASS: 0xA101 server-list bytes\n");
    }

    // 3. Login response opcode maps request + 0x4000 for both login opcodes.
    {
        assert(login_response_opcode(0x6102) == 0xA102);
        assert(login_response_opcode(0x610A) == 0xA10A);
        std::printf("PASS: login response opcodes are 0xA102 for 0x6102, 0xA10A for 0x610A\n");
    }

    // 4. Corrected success/failure layouts for both response opcodes.
    {
        Packet legacy = build_login_success(login_response_opcode(0x6102), 7, "127.0.0.1", 15780,
                                            0, "");
        const std::string expected = "010700000009003132372e302e302e31a43d00";
        assert(legacy.opcode == 0xA102);
        assert(legacy.payload.size() == 19);
        assert(to_hex(legacy.payload) == expected);
        Packet build692 = build_login_success(login_response_opcode(0x610A), 7, "127.0.0.1",
                                              15780, 0, "");
        assert(build692.opcode == 0xA10A);
        assert(build692.payload.size() == 19);
        assert(to_hex(build692.payload) == expected);
        Packet fail_legacy = build_login_failure(login_response_opcode(0x6102),
                                                 kGatewayFailureCodeGeneric);
        Packet fail_build692 = build_login_failure(login_response_opcode(0x610A),
                                                   kGatewayFailureCodeGeneric);
        assert(fail_legacy.opcode == 0xA102 && to_hex(fail_legacy.payload) == "0206");
        assert(fail_build692.opcode == 0xA10A && to_hex(fail_build692.payload) == "0206");
        assert(fail_legacy.payload.size() == 2 && fail_build692.payload.size() == 2);
        std::printf("PASS: 19-byte success and 2-byte failure for 0xA102 and 0xA10A\n");
    }

    // 4b. Success field offsets and the mandatory trailing flag.
    {
        Packet p = build_login_success(0xA10A, 0x01020304, "127.0.0.1", 15780, 0, "");
        assert(p.payload.size() == 19);
        assert(p.payload[0] == 0x01);                       // result
        assert(p.payload[1] == 0x04 && p.payload[2] == 0x03 &&
               p.payload[3] == 0x02 && p.payload[4] == 0x01); // session LE
        assert(p.payload[5] == 0x09 && p.payload[6] == 0x00); // host length
        assert(std::string(p.payload.begin() + 7, p.payload.begin() + 16) == "127.0.0.1");
        assert(p.payload[16] == 0xA4 && p.payload[17] == 0x3D); // port 15780 LE
        assert(p.payload[18] == 0x00);                       // mandatory flag
        std::printf("PASS: success offsets and mandatory trailing flag\n");
    }

    // 4c. Optional u16-length-prefixed string only when flag == 2.
    {
        Packet with_notice = build_login_success(0xA10A, 7, "127.0.0.1", 15780, 2, "notice");
        const std::string expected =
            "010700000009003132372e302e302e31a43d02" "0600" "6e6f74696365";
        assert(with_notice.payload.size() == 27);
        assert(to_hex(with_notice.payload) == expected);
        assert(with_notice.payload[18] == 0x02);
        assert(with_notice.payload[19] == 0x06 && with_notice.payload[20] == 0x00);
        Packet flag_not_two =
            build_login_success(0xA10A, 7, "127.0.0.1", 15780, 1, "notice");
        assert(flag_not_two.payload.size() == 19); // notice is not appended
        assert(flag_not_two.payload[18] == 0x01);
        std::printf("PASS: optional string appended only when flag == 2\n");
    }

    // 4d. A10A framing: u16 payload length + u16 opcode + payload.
    {
        Packet p = build_login_success(0xA10A, 7, "127.0.0.1", 15780, 0, "");
        std::vector<isro::common::u8> wire = isro::protocol::serialize(p);
        assert(wire.size() == 4 + 19);
        assert(wire[0] == 0x13 && wire[1] == 0x00);          // payload length 19
        assert(wire[2] == 0x0A && wire[3] == 0xA1);          // opcode 0xA10A LE
        Packet round;
        std::string err;
        std::vector<isro::common::u8> buffer = wire;
        assert(isro::protocol::try_extract_frame(buffer, round, err));
        assert(buffer.empty());
        assert(round.opcode == 0xA10A && round.payload == p.payload);
        std::printf("PASS: A10A wire framing\n");
    }

    // 5. 0x6102 parser: exact valid payload.
    {
        std::vector<isro::common::u8> payload = from_hex(
            "00" "0800" "7465737475736572" "0600" "736563726574" "4301");
        LoginRequest req;
        std::string err;
        assert(parse_login_request(payload, req, err));
        assert(req.locale == 0);
        assert(req.user_id == "testuser");
        assert(req.password == "secret");
        assert(req.shard == 323);
        std::printf("PASS: 0x6102 login parser valid payload\n");
    }

    // 6. 0x6102 parser: invalid payloads.
    {
        LoginRequest req;
        std::string err;
        assert(!parse_login_request(from_hex(""), req, err));
        assert(!parse_login_request(from_hex("0008007465737475736572"), req, err));
        std::vector<isro::common::u8> empty_user =
            from_hex("00" "0000" "0600" "736563726574" "4301");
        assert(!parse_login_request(empty_user, req, err));
        std::printf("PASS: 0x6102 login parser rejects invalid payloads\n");
    }

    // 7. Dispatch: both login opcodes are recognized, others are not.
    {
        assert(is_login_opcode(0x6102));
        assert(is_login_opcode(0x610A));
        assert(!is_login_opcode(0x6100));
        assert(!is_login_opcode(0x6101));
        assert(!is_login_opcode(0x6104));
        assert(!is_login_opcode(0x2001));
        std::printf("PASS: 0x6102 and 0x610A dispatch as login, other opcodes do not\n");
    }

    // 8. Captured Build 692 payload layout: locale 18, 12-char id, 8-char
    //    password, shard 323, trailing 0x01 (28 bytes total; password here is
    //    a placeholder of the same length, not the captured credential).
    {
        std::vector<isro::common::u8> payload = from_hex(
            "12" "0c00" "6275696c6436393274657374" "0800" "3132333435363738" "4301" "01");
        assert(payload.size() == 28);
        LoginRequest req;
        std::string err;
        assert(parse_login_request(payload, req, err));
        assert(req.locale == 18);
        assert(req.user_id == "build692test");
        assert(req.password == "12345678");
        assert(req.shard == 323);
        assert(req.has_trailing);
        assert(req.trailing == 0x01);
        std::printf("PASS: captured Build 692 payload layout with trailing 0x01\n");
    }

    // 9. Legacy 0x6102 payload without the trailing flag still parses.
    {
        std::vector<isro::common::u8> payload = from_hex(
            "00" "0800" "7465737475736572" "0600" "736563726574" "4301");
        LoginRequest req;
        std::string err;
        assert(parse_login_request(payload, req, err));
        assert(!req.has_trailing);
        std::printf("PASS: legacy 0x6102 payload without trailing flag parses\n");
    }

    // 10. Credential redaction for both login opcodes.
    {
        std::vector<isro::common::u8> payload = from_hex(
            "12" "0c00" "6275696c6436393274657374" "0800" "7365637265747077" "4301" "01");
        for (auto op : {0x6102u, 0x610Au}) {
            std::string line = format_gateway_rx_log((isro::common::u16)op, payload);
            assert(line.find("credentials redacted") != std::string::npos);
            assert(line.find("payload=") == std::string::npos);
            assert(line.find("secretpw") == std::string::npos);
            assert(line.find("736563726574") == std::string::npos);
            assert(line.find("12 0c 00") == std::string::npos);
        }
        std::string non_login = format_gateway_rx_log(0x6100, payload);
        assert(non_login.find("payload=") != std::string::npos);
        assert(non_login.find("120c00") != std::string::npos);
        std::printf("PASS: 0x6102/0x610A RX log redacts credentials, other opcodes keep hexdump\n");
    }

    // 11. Valid credentials: one create_session call, A102 success response.
    {
        std::vector<isro::common::u8> payload = from_hex(
            "12" "0c00" "6275696c6436393274657374" "0800" "3132333435363738" "4301" "01");
        int auth_calls = 0;
        int create_calls = 0;
        LoginServices services;
        services.authenticate = [&](const std::string& user, const std::string& password,
                                    AccountInfo& account, std::string& error) {
            ++auth_calls;
            if (user != "build692test" || password != "12345678") {
                error = "invalid password";
                return false;
            }
            account.jid = 6;
            account.username = user;
            return true;
        };
        services.create_session = [&](int account_id, const std::string& username,
                                      const std::string& remote_ip, int& session_id,
                                      std::string& error) {
            ++create_calls;
            if (account_id != 6 || username != "build692test" || remote_ip != "127.0.0.1") {
                error = "unexpected session arguments";
                return false;
            }
            session_id = 7;
            return true;
        };
        LoginOutcome outcome = process_login(0x610A, payload, "127.0.0.1", services);
        assert(outcome.status == LoginStatus::Accepted);
        assert(outcome.opcode == 0x610A);
        assert(outcome.session_id == 7);
        assert(outcome.error_code == 0);
        assert(auth_calls == 1);
        assert(create_calls == 1);
        assert(outcome.request.trailing == 0x01);
        Packet resp = build_login_success(login_response_opcode(0x610A), outcome.session_id,
                                              "127.0.0.1", 15780, 0, "");
        assert(resp.opcode == 0xA10A);
        assert(to_hex(resp.payload) == "010700000009003132372e302e302e31a43d00");
        std::printf("PASS: valid 0x610A login authenticates and creates one session\n");
    }

    // 12. Invalid credentials: no session creation, A102 failure response.
    {
        std::vector<isro::common::u8> payload = from_hex(
            "12" "0c00" "6275696c6436393274657374" "0800" "77726f6e67707721" "4301" "01");
        int auth_calls = 0;
        int create_calls = 0;
        LoginServices services;
        services.authenticate = [&](const std::string&, const std::string&, AccountInfo&,
                                    std::string& error) {
            ++auth_calls;
            error = "invalid password";
            return false;
        };
        services.create_session = [&](int, const std::string&, const std::string&, int&,
                                      std::string&) {
            ++create_calls;
            return true;
        };
        LoginOutcome outcome = process_login(0x610A, payload, "127.0.0.1", services);
        assert(outcome.status == LoginStatus::AuthFailed);
        assert(outcome.error == "invalid password");
        assert(outcome.error_code == 1);
        assert(auth_calls == 1);
        assert(create_calls == 0);
        assert(to_hex(build_login_failure(login_response_opcode(0x610A),
                                          kGatewayFailureCodeGeneric).payload) == "0206");
        assert(build_login_failure(login_response_opcode(0x610A),
                                   kGatewayFailureCodeGeneric).opcode == 0xA10A);
        assert(build_login_failure(login_response_opcode(0x6102),
                                   kGatewayFailureCodeGeneric).opcode == 0xA102);
        std::printf("PASS: invalid credentials rejected with no session creation\n");
    }

    // 13. Malformed login never reaches authentication or session creation.
    {
        int auth_calls = 0;
        int create_calls = 0;
        LoginServices services;
        services.authenticate = [&](const std::string&, const std::string&, AccountInfo&,
                                    std::string&) { ++auth_calls; return true; };
        services.create_session = [&](int, const std::string&, const std::string&, int&,
                                      std::string&) { ++create_calls; return true; };
        LoginOutcome outcome = process_login(0x6102, from_hex("120c00"), "127.0.0.1", services);
        assert(outcome.status == LoginStatus::Malformed);
        assert(auth_calls == 0);
        assert(create_calls == 0);
        std::printf("PASS: malformed login makes no auth or session calls\n");
    }

    // 14. Both login opcodes produce identical outcomes and exactly one
    //     session creation each (no duplicate session per login).
    {
        std::vector<isro::common::u8> payload = from_hex(
            "12" "0c00" "6275696c6436393274657374" "0800" "3132333435363738" "4301" "01");
        int total_create_calls = 0;
        LoginServices services;
        services.authenticate = [](const std::string&, const std::string&, AccountInfo& account,
                                   std::string&) {
            account.jid = 6;
            account.username = "build692test";
            return true;
        };
        services.create_session = [&](int, const std::string&, const std::string&, int& session_id,
                                      std::string&) {
            ++total_create_calls;
            session_id = 100 + total_create_calls;
            return true;
        };
        LoginOutcome legacy = process_login(0x6102, payload, "127.0.0.1", services);
        LoginOutcome build692 = process_login(0x610A, payload, "127.0.0.1", services);
        assert(legacy.status == LoginStatus::Accepted);
        assert(build692.status == LoginStatus::Accepted);
        assert(legacy.request.user_id == build692.request.user_id);
        assert(legacy.request.shard == build692.request.shard);
        assert(legacy.request.trailing == build692.request.trailing);
        assert(legacy.account.jid == build692.account.jid);
        assert(total_create_calls == 2); // one per login call, never two for one call
        assert(legacy.session_id == 101);
        assert(build692.session_id == 102);
        assert(login_response_opcode(legacy.opcode) == 0xA102);
        assert(login_response_opcode(build692.opcode) == 0xA10A);
        std::printf("PASS: 0x6102 and 0x610A share identical handling, one session each\n");
    }

    std::printf("All gateway packet tests PASSED\n");
    return 0;
}
