#ifdef NDEBUG
#undef NDEBUG
#endif
// Test: Packet framing (try_extract_frame)
// Tests framing logic: u16 payload_length | u16 opcode | payload bytes
#include "protocol/packet.hpp"
#include "common/types.hpp"
#include <cassert>
#include <iostream>
#include <vector>

int main() {
    using namespace isro::protocol;
    using namespace isro::common;

    // Test 1: Buffer too small (< 4 bytes) should not extract
    {
        std::vector<u8> buf = {0x01, 0x00, 0x00};
        Packet p;
        std::string err;
        bool result = try_extract_frame(buf, p, err);
        assert(result == false);
        std::cout << "PASS: Buffer too small (<4 bytes) returns false" << std::endl;
    }

    // Test 2: Valid frame with empty payload
    {
        std::vector<u8> buf = {0x00, 0x00, 0x01, 0x00}; // len=0, opcode=1
        Packet p;
        std::string err;
        bool result = try_extract_frame(buf, p, err);
        assert(result == true);
        assert(p.opcode == 1);
        assert(p.payload.empty());
        assert(buf.empty());
        std::cout << "PASS: Valid frame with empty payload parsed correctly" << std::endl;
    }

    // Test 3: Valid frame with non-empty payload
    {
        std::vector<u8> payload = {0xDE, 0xAD, 0xBE, 0xEF};
        u16 plen = static_cast<u16>(payload.size());
        u16 opcode = 0x1234;
        std::vector<u8> buf;
        buf.push_back(static_cast<u8>(plen & 0xFF));
        buf.push_back(static_cast<u8>((plen >> 8) & 0xFF));
        buf.push_back(static_cast<u8>(opcode & 0xFF));
        buf.push_back(static_cast<u8>((opcode >> 8) & 0xFF));
        for (auto b : payload) buf.push_back(b);

        Packet p;
        std::string err;
        bool result = try_extract_frame(buf, p, err);
        assert(result == true);
        assert(p.opcode == opcode);
        assert(p.payload.size() == plen);
        assert(p.payload[0] == 0xDE);
        assert(p.payload[1] == 0xAD);
        assert(p.payload[2] == 0xBE);
        assert(p.payload[3] == 0xEF);
        assert(buf.empty());
        std::cout << "PASS: Valid frame with non-empty payload parsed correctly" << std::endl;
    }

    // Test 4: Buffer has extra data after complete frame
    {
        std::vector<u8> buf = {0x02, 0x00, 0x05, 0x00, 0xAA, 0xBB, 0xFF, 0xFF};
        Packet p;
        std::string err;
        bool result = try_extract_frame(buf, p, err);
        assert(result == true);
        assert(p.opcode == 5);
        assert(p.payload.size() == 2);
        assert(p.payload[0] == 0xAA);
        assert(p.payload[1] == 0xBB);
        assert(buf.size() == 2);
        assert(buf[0] == 0xFF);
        assert(buf[1] == 0xFF);
        std::cout << "PASS: Extra data after frame preserved in buffer" << std::endl;
    }

    // Test 5: Buffer has partial frame (not enough bytes yet)
    {
        std::vector<u8> buf = {0x0A, 0x00, 0x01, 0x00, 0xAA};
        Packet p;
        std::string err;
        bool result = try_extract_frame(buf, p, err);
        assert(result == false);
        assert(buf.size() == 5); // buffer unchanged
        std::cout << "PASS: Partial frame leaves buffer unchanged" << std::endl;
    }

    std::cout << "All packet framing tests PASSED" << std::endl;
    return 0;
}