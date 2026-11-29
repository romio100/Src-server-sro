#ifdef NDEBUG
#undef NDEBUG
#endif
// Test: Packet serialization (serialize / deserialize)
// Tests the wire format: u16 payload_length | u16 opcode | payload bytes
#include "protocol/packet.hpp"
#include "common/types.hpp"
#include <cassert>
#include <iostream>
#include <vector>

int main() {
    using namespace isro::protocol;
    using namespace isro::common;

    // Test 1: Serialize empty payload
    {
        Packet p;
        p.opcode = 0x0001;
        auto bytes = serialize(p);
        assert(bytes.size() == 4);
        assert(bytes[0] == 0x00); // len low
        assert(bytes[1] == 0x00); // len high
        assert(bytes[2] == 0x01); // opcode low
        assert(bytes[3] == 0x00); // opcode high
        std::cout << "PASS: Serialize empty payload with opcode 0x0001" << std::endl;
    }

    // Test 2: Serialize payload with data
    {
        std::vector<u8> payload = {0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE};
        Packet p;
        p.opcode = 0xABCD;
        p.payload = payload;
        auto bytes = serialize(p);
        assert(bytes.size() == 4 + 6);
        assert(bytes[0] == 0x06); // len low = 6
        assert(bytes[1] == 0x00); // len high = 0
        assert(bytes[2] == 0xCD); // opcode low
        assert(bytes[3] == 0xAB); // opcode high
        assert(bytes[4] == 0xDE);
        assert(bytes[5] == 0xAD);
        assert(bytes[6] == 0xBE);
        assert(bytes[7] == 0xEF);
        assert(bytes[8] == 0xCA);
        assert(bytes[9] == 0xFE);
        std::cout << "PASS: Serialize payload with data and opcode 0xABCD" << std::endl;
    }

    // Test 3: Deserialize round-trip
    {
        Packet original;
        original.opcode = 0x1234;
        original.payload = {0x01, 0x02, 0x03, 0x04, 0x05};
        auto bytes = serialize(original);

        Packet parsed;
        std::string err;
        bool result = deserialize(bytes, parsed, err);
        assert(result == true);
        assert(parsed.opcode == original.opcode);
        assert(parsed.payload.size() == original.payload.size());
        for (size_t i = 0; i < original.payload.size(); ++i) {
            assert(parsed.payload[i] == original.payload[i]);
        }
        std::cout << "PASS: Serialize then deserialize round-trip preserves data" << std::endl;
    }

    // Test 4: Deserialize empty payload
    {
        std::vector<u8> bytes = {0x00, 0x00, 0xFF, 0xFF};
        Packet p;
        std::string err;
        bool result = deserialize(bytes, p, err);
        assert(result == true);
        assert(p.opcode == 0xFFFF);
        assert(p.payload.empty());
        std::cout << "PASS: Deserialize empty payload with opcode 0xFFFF" << std::endl;
    }

    // Test 5: Deserialize too short buffer
    {
        std::vector<u8> bytes = {0x01, 0x00};
        Packet p;
        std::string err;
        bool result = deserialize(bytes, p, err);
        assert(result == false);
        assert(err == "frame too short");
        std::cout << "PASS: Deserialize too short buffer returns error" << std::endl;
    }

    // Test 6: Deserialize length mismatch
    {
        std::vector<u8> bytes = {0x05, 0x00, 0x01, 0x00, 0xAA}; // claims len=5 but only 1 byte payload
        Packet p;
        std::string err;
        bool result = deserialize(bytes, p, err);
        assert(result == false);
        assert(err == "length mismatch");
        std::cout << "PASS: Deserialize length mismatch returns error" << std::endl;
    }

    std::cout << "All packet serialization tests PASSED" << std::endl;
    return 0;
}