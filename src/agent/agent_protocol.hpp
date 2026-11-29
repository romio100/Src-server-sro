#pragma once
#include "common/types.hpp"
#include "protocol/packet.hpp"
#include "agent/session_store2.hpp"
#include <string>
#include <vector>

namespace isro::server {
namespace agent_proto {

// 0x6103 (client -> agent) connect information.
// Evidence: FUN_00580c90 writes u32, string, string, u8 and 6 raw bytes using
// FUN_00585320 / FUN_00585250 / FUN_00575280 / FUN_005751f0 / FUN_005877a0.
struct ConnectInfo {
    isro::common::u32 session_id = 0;
    std::string field1;
    std::string field2;
    isro::common::u8 flag = 0;
    isro::common::u8 extra[6] = {0, 0, 0, 0, 0, 0};
};

bool parse_connect_info(const std::vector<isro::common::u8>& payload, ConnectInfo& out,
                        std::string& error);

// 0xA103 (agent -> client) connect result.
// Evidence: dispatch slot 0x54 = FUN_00582d80 reads u8 result; on 1 it reads
// two more u8 values, otherwise it reads one u8 error code (1..11, asserted).
isro::protocol::Packet build_connect_result(bool ok, isro::common::u8 error_code = 1);

// 0x7007 (client -> agent) is a sub-typed character request.
// Evidence: FUN_00fefd10 writes subtype 2 for the character-list request;
// FUN_00ebd7f0 / FUN_00fcf770 / FUN_00fd56a0 / FUN_00fe7040 and peers use
// 0x7007 for the other character-service requests. Only sub-typed layouts that
// have been verified are interpreted; the rest are reported as unsupported.
struct CharacterRequest {
    isro::common::u8 subtype = 0;
    std::string text;
};

bool parse_character_request(const std::vector<isro::common::u8>& payload,
                             CharacterRequest& out, std::string& error);

// 0xB007 type 2 (character list).
// Evidence: FUN_00fe4a90 (u8 type, u8 success, switch on type),
// FUN_00fefd10 (type 2 succeeds -> u8 count) and FUN_00fd8c20 (per-character
// field order).
isro::protocol::Packet build_character_list(const std::vector<AgentCharacter>& chars);

// 0xB007 type 1 (character create result). The request layout for subtype 1 is
// not established, so this is only provided for the verified response shape.
isro::protocol::Packet build_character_create_result(bool ok, isro::common::u16 error_code);

// 0xB007 type 4 (character name-check result). FUN_00fd7b90 (Europe) and
// FUN_00fd1c70 (China) read u8 type then u8 result; any non-1 result is
// followed by a u16 error code. Type 4 only reports whether a name is
// available and never creates a character.
isro::protocol::Packet build_name_check_result(bool available, isro::common::u16 error_code);

// 0xB001 (character select result).
// Evidence: FUN_00fe4a90 reads u8 ok; on failure it reads u16 error.
isro::protocol::Packet build_select_result(bool ok, isro::common::u16 error_code = 0);

// 0x7001 (client -> agent) character select/join, one string.
// Evidence: FUN_00fdbea0 writes an ANSI string; FUN_00fefd10 writes a
// UTF-16LE string in the quick-start path.
bool parse_select_request(const std::vector<isro::common::u8>& payload, std::string& name,
                          std::string& error);

// 0x7021 (client -> agent) compact movement state.
// Evidence: writer FUN_00d7e690 writes u8 NavType; an optional u8; for
// NavType 0 a u8 plus a u16 angle; otherwise a u16 region followed by three
// u16 values, or three u32 values when region bit 15 is set.
struct MoveInfo {
    isro::common::u8 nav_type = 0;
    bool has_extra = false;
    isro::common::u8 extra = 0;
    isro::common::u8 flag = 0;
    isro::common::u16 angle = 0;
    isro::common::u16 region = 0;
    bool wide = false;
    isro::common::u32 a = 0;
    isro::common::u32 b = 0;
    isro::common::u32 c = 0;
};

bool parse_move(const std::vector<isro::common::u8>& payload, MoveInfo& out, std::string& error);

} // namespace agent_proto
} // namespace isro::server
