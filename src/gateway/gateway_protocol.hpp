#pragma once
#include "common/types.hpp"
#include "protocol/packet.hpp"
#include "agent/session_store2.hpp"
#include <functional>
#include <string>
#include <vector>

namespace isro::server {

// Build 692 sends the login request as 0x610A (raw capture 2026-11-08T23:53:36,
// Ghidra PUSH 0x610A at 0x00570EC7). 0x6102 is kept as a compatibility alias
// and must remain byte-for-byte identical in handling.
inline constexpr isro::common::u16 kLoginOpcodeLegacy = 0x6102;
inline constexpr isro::common::u16 kLoginOpcodeBuild692 = 0x610A;

bool is_login_opcode(isro::common::u16 opcode);

struct LoginRequest {
    isro::common::u8 locale = 0;
    std::string user_id;
    std::string password;
    isro::common::u16 shard = 0;
    // Build 692 appends one flag byte (captured value 0x01) after the shard.
    // Legacy 0x6102 payloads may omit it.
    bool has_trailing = false;
    isro::common::u8 trailing = 0;
};

// One RX log line. Login opcodes never include payload bytes, for either
// 0x6102 or 0x610A; all other opcodes keep the existing debug hexdump.
std::string format_gateway_rx_log(isro::common::u16 opcode,
                                  const std::vector<isro::common::u8>& payload);


// Identity reply captured from the Build 692 flow: u16 len + "GatewayServer" + u8 0.
isro::protocol::Packet build_identity_response();

// 0xA101 bytes captured at 2026-11-07T18:39:03.217:
// 0115120053524f5f476c6f62616c5f5465737442656400014301070050616c6d7972610000e8030100
isro::protocol::Packet build_server_list_response(const ShardInfo& shard);

// Login responses mirror the request opcode with the 0x4000 response bit:
// 0x6102 -> 0xA102 and 0x610A -> 0xA10A. Both response opcodes are registered
// in the Build 692 client message table (FUN_00580210).
isro::common::u16 login_response_opcode(isro::common::u16 request_opcode);

// Original result bytes. Success = 1 is proven by the builder constant at
// GatewayServer.exe 0x1457FA2 and by the Build 692 client test
// (CMP ECX,1 at sro_client.exe 0x005822F3). Failure = 2 is proven by the
// non-success branch of the same builder (0x1458081-0x1458099).
inline constexpr isro::common::u8 kLoginResultSuccess = 0x01;
inline constexpr isro::common::u8 kLoginResultFailure = 0x02;

// Proven original A10A non-success payload [02][06] (GatewayServer.exe
// 0x1458081-0x1458099). Because the original maps invalid credentials inside
// stored procedures that are not available, 0x06 is used here as a generic
// non-success code; it is NOT claimed to be the invalid-password wire code.
inline constexpr isro::common::u8 kGatewayFailureCodeGeneric = 0x06;

// Original success layout (GatewayServer.exe 0x1457EEF-0x14580EF):
//   u8 result(1), u32 session id, u16 len + ASCII host, u16 port,
//   u8 session flag (always present), and only when flag == 2 a u16 len +
//   ASCII string. Payload size = 10 + host_len (+ 2 + string_len if flag == 2),
//   i.e. 19 bytes for "127.0.0.1".
//
// The flag is copied by the original from session object +0x26C
// (write at 0x146B146, zero-initialised at 0x148C369). Its live value comes
// from a certifier result record whose production is outside this project, so
// the concrete value is NOT established; callers must supply it explicitly.
isro::protocol::Packet build_login_success(isro::common::u16 response_opcode, int session_id,
                                           const std::string& agent_host,
                                           isro::common::u16 agent_port,
                                           isro::common::u8 session_flag,
                                           const std::string& session_notice);

// Failure layout proven from the original: u8 result(2) + u8 failure code.
// The client reads payload[1] unconditionally before dispatching, so the code
// byte is mandatory.
isro::protocol::Packet build_login_failure(isro::common::u16 response_opcode,
                                           isro::common::u8 failure_code);

// 0x6102 / 0x610A: u8 locale, u16 len + id, u16 len + password, u16 shard,
// optional u8 trailing flag. Parsing is identical for both opcodes.
bool parse_login_request(const std::vector<isro::common::u8>& payload, LoginRequest& out,
                         std::string& error);

// Injected dependencies so the login flow is testable without SQL or sockets.
struct LoginServices {
    std::function<bool(const std::string&, const std::string&, AccountInfo&, std::string&)>
        authenticate;
    std::function<bool(int, const std::string&, const std::string&, int&, std::string&)>
        create_session;
};

enum class LoginStatus {
    Malformed,
    AuthFailed,
    SessionFailed,
    Accepted,
};

struct LoginOutcome {
    isro::common::u16 opcode = 0;
    LoginStatus status = LoginStatus::Malformed;
    LoginRequest request;
    AccountInfo account;
    int session_id = 0;
    int error_code = 9;
    std::string error;
};

// Single flow shared by 0x6102 and 0x610A: parse -> authenticate -> create
// session. create_session is called at most once. The caller sends the
// response (A102) exactly once based on the outcome.
LoginOutcome process_login(isro::common::u16 opcode,
                           const std::vector<isro::common::u8>& payload,
                           const std::string& remote_ip, const LoginServices& services);

} // namespace isro::server
