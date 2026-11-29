// Byte-exact tests for the Agent protocol helpers.
// Layouts are taken from the Build 692 client decompilation:
//   FUN_00580c90  0x6103 connect fields
//   FUN_00582d80  0xA103 connect result (vtable slot 0x54)
//   FUN_00fe4a90  0xB007 / 0xB001 reply parsing
//   FUN_00fd8c20  0xB007 per-character record
//   FUN_00d7e690  0x7021 movement writer
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "agent/agent_protocol.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

using namespace isro::server;
using isro::common::u8;
using isro::common::u16;
using isro::common::u32;
using isro::protocol::Packet;

static std::string to_hex(const std::vector<u8>& data) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (auto b : data) {
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 0xF]);
    }
    return out;
}

static std::vector<u8> from_hex(const std::string& hex) {
    std::vector<u8> out;
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2) {
        out.push_back((u8)std::stoul(hex.substr(i, 2), nullptr, 16));
    }
    return out;
}

// Test-only mirror of FUN_00fd8c20. It fails on any short read or trailing byte,
// so a serializer that silently omits +0xEC or adds +0x5C cannot pass.
static void parse_character_list_strict(const std::vector<u8>& payload) {
    std::size_t off = 0;
    auto need = [&](std::size_t n) { assert(off + n <= payload.size()); };
    auto read_u8 = [&]() {
        need(1);
        return payload[off++];
    };
    auto read_u16 = [&]() {
        need(2);
        u16 v = (u16)((u16)payload[off] | ((u16)payload[off + 1] << 8));
        off += 2;
        return v;
    };
    auto read_u32 = [&]() {
        need(4);
        u32 v = (u32)payload[off] | ((u32)payload[off + 1] << 8) |
                ((u32)payload[off + 2] << 16) | ((u32)payload[off + 3] << 24);
        off += 4;
        return v;
    };
    auto read_u64 = [&]() {
        need(8);
        off += 8;
    };
    auto read_string = [&]() {
        u16 n = read_u16();
        need(n);
        off += n;
    };

    assert(read_u8() == 2); // type: character list
    assert(read_u8() == 1); // success
    u8 count = read_u8();
    for (u8 i = 0; i < count; ++i) {
        read_u32();     // model
        read_string();  // name
        read_string();  // guild
        read_u8();      // +0x34
        read_u8();      // level
        read_u64();     // +0x38
        read_u16();     // +0x40
        read_u16();     // +0x42
        read_u16();     // +0x44
        read_u32();     // +0xf4
        read_u32();     // +0x48
        read_u32();     // +0x4c
        read_u16();     // +0xf0
        u8 flag_a = read_u8();
        read_u32();     // +0xEC (unconditional)
        if (flag_a) read_u32(); // +0x54
        read_u8();      // +0x58
        u8 flag_b = read_u8();
        if (flag_b) read_string(); // +0x5C
        read_u8();      // +0x59
        u8 item_count = read_u8();
        for (u8 j = 0; j < item_count; ++j) {
            read_u32();
            read_u8();
        }
        u8 avatar_count = read_u8();
        for (u8 j = 0; j < avatar_count; ++j) {
            read_u32();
            read_u8();
        }
    }
    assert(off == payload.size());
}

int main() {
    // 1. 0xA103 success: u8 1 followed by the two values FUN_00582d80 reads.
    {
        Packet p = agent_proto::build_connect_result(true);
        assert(p.opcode == 0xA103);
        assert(to_hex(p.payload) == "010000");
        std::printf("PASS: 0xA103 success bytes\n");
    }

    // 2. 0xA103 failure: u8 0 plus one error code in 1..11.
    {
        Packet p = agent_proto::build_connect_result(false, 1);
        assert(to_hex(p.payload) == "0001");
        std::printf("PASS: 0xA103 failure bytes\n");
    }

    // 3. 0x6103 connect info round-trip.
    {
        const std::string hex =
            "44332211" "0300" "616363" "0300" "766572" "05" "a1a2a3a4a5a6";
        agent_proto::ConnectInfo info;
        std::string error;
        assert(agent_proto::parse_connect_info(from_hex(hex), info, error));
        assert(info.session_id == 0x11223344u);
        assert(info.field1 == "acc");
        assert(info.field2 == "ver");
        assert(info.flag == 5);
        assert(info.extra[0] == 0xa1 && info.extra[5] == 0xa6);
        std::printf("PASS: 0x6103 connect info\n");
    }

    // 4. 0x6103 must reject truncated payloads.
    {
        agent_proto::ConnectInfo info;
        std::string error;
        assert(!agent_proto::parse_connect_info(from_hex("44332211"), info, error));
        std::printf("PASS: 0x6103 truncation rejected\n");
    }

    // 5. 0x7007 sub-types.
    {
        agent_proto::CharacterRequest req;
        std::string error;
        assert(agent_proto::parse_character_request(from_hex("02"), req, error));
        assert(req.subtype == 2 && req.text.empty());

        assert(agent_proto::parse_character_request(from_hex("040300616263"), req, error));
        assert(req.subtype == 4 && req.text == "abc");

        agent_proto::CharacterRequest bad;
        assert(!agent_proto::parse_character_request(std::vector<u8>{}, bad, error));
        std::printf("PASS: 0x7007 sub-types\n");
    }

    // 6a. 0xB007 type 2 zero-character list: only type, success, count.
    {
        Packet p = agent_proto::build_character_list({});
        assert(p.opcode == 0xB007);
        assert(p.payload.size() == 3);
        assert(to_hex(p.payload) == "020100");
        parse_character_list_strict(p.payload);
        std::printf("PASS: 0xB007 empty character list bytes (%zu)\n", p.payload.size());
    }

    // 6b. 0xB007 type 2 one-character list with a 5-byte name.
    // The unconditional +0xEC u32 is present; the +0x5C string is absent
    // because flag B is zero (FUN_00fd8c20:114 and :120-122).
    {
        AgentCharacter c;
        c.id = 9;
        c.name = "Test1";
        c.level = 7;
        Packet p = agent_proto::build_character_list({c});
        assert(p.opcode == 0xB007);
        const std::string expected =
            "020101"                          // type, success, count
            "00000000"                        // model
            "0500" "5465737431"               // name
            "0000"                            // guild
            "00"                              // +0x34
            "07"                              // level (+0x35)
            "0000000000000000"                // +0x38
            "000000000000"                    // +0x40/+0x42/+0x44
            "000000000000000000000000"        // +0xf4/+0x48/+0x4c
            "0000"                            // +0xf0
            "00"                              // flag A (+0x50)
            "00000000"                        // +0xEC (unconditional)
            "00"                              // +0x58
            "00"                              // flag B
            "00"                              // +0x59
            "00"                              // item/equipment count
            "00";                             // avatar count
        assert(p.payload.size() == 56);
        assert(to_hex(p.payload) == expected);
        parse_character_list_strict(p.payload);
        std::printf("PASS: 0xB007 5-character list bytes (%zu)\n", p.payload.size());
    }

    // 6c. 0xB007 type 2 one-character list with the live 9-byte name.
    {
        AgentCharacter c;
        c.id = 1005;
        c.name = "romio7877";
        c.level = 1;
        Packet p = agent_proto::build_character_list({c});
        assert(p.opcode == 0xB007);
        const std::string expected =
            "020101"                          // type, success, count
            "00000000"                        // model
            "0900" "726f6d696f37383737"       // name
            "0000"                            // guild
            "00"                              // +0x34
            "01"                              // level (+0x35)
            "0000000000000000"                // +0x38
            "000000000000"                    // +0x40/+0x42/+0x44
            "000000000000000000000000"        // +0xf4/+0x48/+0x4c
            "0000"                            // +0xf0
            "00"                              // flag A (+0x50)
            "00000000"                        // +0xEC (unconditional)
            "00"                              // +0x58
            "00"                              // flag B
            "00"                              // +0x59
            "00"                              // item/equipment count
            "00";                             // avatar count
        assert(p.payload.size() == 60);
        assert(to_hex(p.payload) == expected);
        parse_character_list_strict(p.payload);
        std::printf("PASS: 0xB007 9-character list bytes (%zu)\n", p.payload.size());
    }

    // 7. 0xB001 select result.
    {
        assert(to_hex(agent_proto::build_select_result(true).payload) == "01");
        assert(to_hex(agent_proto::build_select_result(false, 5).payload) == "000500");
        std::printf("PASS: 0xB001 select result bytes\n");
    }

    // 7b. 0xB007 type 1 create result (type, success, optional u16 error).
    {
        assert(to_hex(agent_proto::build_character_create_result(true, 0).payload) == "0101");
        assert(to_hex(agent_proto::build_character_create_result(false, 2).payload) ==
               "01000200");
        std::printf("PASS: 0xB007 create result bytes\n");
    }

    // 7c. 0xB007 type 4 name-check result (type, result, optional u16 error).
    // Type-4 success is 04 01; any non-1 result carries a u16 error code.
    {
        assert(to_hex(agent_proto::build_name_check_result(true, 0).payload) == "0401");
        assert(to_hex(agent_proto::build_name_check_result(false, 0x0411).payload) ==
               "04001104");
        assert(to_hex(agent_proto::build_name_check_result(false, 0x040D).payload) ==
               "04000d04");
        std::printf("PASS: 0xB007 name-check result bytes\n");
    }

    // 8. 0x7001 select request: ANSI and UTF-16LE variants.
    {
        std::string name;
        std::string error;
        assert(agent_proto::parse_select_request(from_hex("0500" "48656c6c6f"), name, error));
        assert(name == "Hello");

        assert(agent_proto::parse_select_request(
            from_hex("0300" "410042004300"), name, error));
        assert(name == "ABC");

        assert(!agent_proto::parse_select_request(from_hex("0500" "41"), name, error));
        std::printf("PASS: 0x7001 select request\n");
    }

    // 9. 0x7021 movement: walking and region forms.
    {
        agent_proto::MoveInfo mv;
        std::string error;
        assert(agent_proto::parse_move(from_hex("00" "00" "3412"), mv, error));
        assert(mv.nav_type == 0 && mv.flag == 0 && mv.angle == 0x1234);

        assert(agent_proto::parse_move(from_hex("00" "07" "00" "3412"), mv, error));
        assert(mv.has_extra && mv.extra == 7 && mv.angle == 0x1234);

        // Region 0x1234 (bit 15 clear): three u16 coordinates.
        assert(agent_proto::parse_move(from_hex("01" "3412" "0100" "0200" "0300"), mv, error));
        assert(!mv.wide && mv.region == 0x1234 && mv.a == 1 && mv.b == 2 && mv.c == 3);

        // Region 0x8001 (bit 15 set): three u32 coordinates.
        assert(agent_proto::parse_move(
            from_hex("01" "0180" "01000000" "02000000" "03000000"), mv, error));
        assert(mv.wide && mv.region == 0x8001 && mv.a == 1 && mv.b == 2 && mv.c == 3);

        assert(!agent_proto::parse_move(from_hex("ff"), mv, error));
        std::printf("PASS: 0x7021 movement forms\n");
    }

    std::printf("ALL AGENT PROTOCOL TESTS PASSED\n");
    return 0;
}
