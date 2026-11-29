#ifdef NDEBUG
#undef NDEBUG
#endif
// Tests for the 0x600D massive-message transport.
//
// Expected byte sequences below are derived by hand from the Build 692 client
// assembler at 0x0040D4A0 and the documented 6-byte server frame header
// (u16 size | u16 opcode | u8 count | u8 crc | payload). They are not produced
// by the serializer under test.
#include "protocol/packet.hpp"
#include "protocol/massive_message.hpp"
#include "common/types.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace isro::protocol;
using namespace isro::common;

static int g_failures = 0;

static std::string hex(const std::vector<u8>& v) {
    static const char* digits = "0123456789abcdef";
    std::string s;
    for (u8 b : v) {
        s.push_back(digits[(b >> 4) & 0x0F]);
        s.push_back(digits[b & 0x0F]);
        s.push_back(' ');
    }
    return s;
}

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL line " << __LINE__ << ": " << #cond << std::endl; \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

#define CHECK_BYTES(actual, expected)                                            \
    do {                                                                         \
        if ((actual) != (expected)) {                                            \
            std::cerr << "FAIL line " << __LINE__ << ": bytes [" << hex(actual)  \
                      << "] != [" << hex(expected) << "]" << std::endl;          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// 6-byte server frame header, derived from the documented wire contract.
static std::vector<u8> frame(const Packet& p) {
    std::vector<u8> out;
    u16 len = static_cast<u16>(p.payload.size());
    out.push_back(static_cast<u8>(len & 0xFF));
    out.push_back(static_cast<u8>((len >> 8) & 0xFF));
    out.push_back(static_cast<u8>(p.opcode & 0xFF));
    out.push_back(static_cast<u8>((p.opcode >> 8) & 0xFF));
    out.push_back(0x00); // count (not stamped in server mode)
    out.push_back(0x00); // crc
    out.insert(out.end(), p.payload.begin(), p.payload.end());
    return out;
}

static void test_known_client_module_ack() {
    std::vector<Packet> packets;
    std::string err;
    CHECK(build_massive_message(0xA100, {0x01, 0x01}, kMassiveMaxFragmentData,
                                kMassiveGatherModeRaw, packets, err));
    CHECK(err.empty());
    CHECK(packets.size() == 2);

    CHECK(packets[0].opcode == 0x600D);
    CHECK_BYTES(packets[0].payload, (std::vector<u8>{0x01, 0x01, 0x00, 0x00, 0xA1, 0x00}));
    CHECK(packets[1].opcode == 0x600D);
    CHECK_BYTES(packets[1].payload, (std::vector<u8>{0x00, 0x01, 0x01}));

    // Full wire bytes: 12-byte first fragment, 9-byte continuation.
    CHECK_BYTES(frame(packets[0]),
                (std::vector<u8>{0x06, 0x00, 0x0D, 0x60, 0x00, 0x00,
                                 0x01, 0x01, 0x00, 0x00, 0xA1, 0x00}));
    CHECK_BYTES(frame(packets[1]),
                (std::vector<u8>{0x03, 0x00, 0x0D, 0x60, 0x00, 0x00,
                                 0x00, 0x01, 0x01}));

    std::string verify_err;
    CHECK(validate_massive_sequence(packets, verify_err));
    std::cout << "PASS: known 0xA100 massive sequence and wire bytes" << std::endl;
}

static void test_multiple_fragments() {
    std::vector<Packet> packets;
    std::string err;
    CHECK(build_massive_message(0x1234, {0xAA, 0xBB, 0xCC, 0xDD, 0xEE}, 2,
                                kMassiveGatherModeRaw, packets, err));
    CHECK(packets.size() == 4);

    CHECK_BYTES(packets[0].payload, (std::vector<u8>{0x01, 0x03, 0x00, 0x34, 0x12, 0x00}));
    CHECK_BYTES(packets[1].payload, (std::vector<u8>{0x00, 0xAA, 0xBB}));
    CHECK_BYTES(packets[2].payload, (std::vector<u8>{0x00, 0xCC, 0xDD}));
    CHECK_BYTES(packets[3].payload, (std::vector<u8>{0x00, 0xEE}));

    CHECK_BYTES(frame(packets[0]),
                (std::vector<u8>{0x06, 0x00, 0x0D, 0x60, 0x00, 0x00,
                                 0x01, 0x03, 0x00, 0x34, 0x12, 0x00}));
    CHECK_BYTES(frame(packets[1]),
                (std::vector<u8>{0x03, 0x00, 0x0D, 0x60, 0x00, 0x00, 0x00, 0xAA, 0xBB}));
    CHECK_BYTES(frame(packets[2]),
                (std::vector<u8>{0x03, 0x00, 0x0D, 0x60, 0x00, 0x00, 0x00, 0xCC, 0xDD}));
    CHECK_BYTES(frame(packets[3]),
                (std::vector<u8>{0x02, 0x00, 0x0D, 0x60, 0x00, 0x00, 0x00, 0xEE}));

    std::string verify_err;
    CHECK(validate_massive_sequence(packets, verify_err));
    std::cout << "PASS: multiple continuation fragments" << std::endl;
}

static void test_rejections() {
    std::vector<Packet> packets;
    std::string err;

    CHECK(!build_massive_message(0xA100, {}, kMassiveMaxFragmentData,
                                 kMassiveGatherModeRaw, packets, err));
    CHECK(packets.empty());
    CHECK(!err.empty());

    CHECK(!build_massive_message(0x600D, {0x01}, kMassiveMaxFragmentData,
                                 kMassiveGatherModeRaw, packets, err));
    CHECK(packets.empty());

    CHECK(!build_massive_message(0xA100, {0x01}, kMassiveMaxFragmentData, 1,
                                 packets, err));
    CHECK(packets.empty());
    CHECK(!build_massive_message(0xA100, {0x01}, kMassiveMaxFragmentData, 2,
                                 packets, err));
    CHECK(packets.empty());

    CHECK(!build_massive_message(0xA100, {0x01}, 0, kMassiveGatherModeRaw,
                                 packets, err));
    CHECK(packets.empty());
    CHECK(!build_massive_message(0xA100, {0x01}, kMassiveMaxFragmentData + 1,
                                 kMassiveGatherModeRaw, packets, err));
    CHECK(packets.empty());

    std::cout << "PASS: empty, wrong id, wrong mode, and chunk-size rejection" << std::endl;
}

static void test_boundaries() {
    std::vector<Packet> packets;
    std::string err;

    // Exactly one chunk.
    CHECK(build_massive_message(0x1000, {0x01, 0x02, 0x03, 0x04}, 4,
                                kMassiveGatherModeRaw, packets, err));
    CHECK(packets.size() == 2);
    CHECK_BYTES(packets[0].payload, (std::vector<u8>{0x01, 0x01, 0x00, 0x00, 0x10, 0x00}));

    // One byte over the chunk boundary.
    CHECK(build_massive_message(0x1000, {0x01, 0x02, 0x03, 0x04, 0x05}, 4,
                                kMassiveGatherModeRaw, packets, err));
    CHECK(packets.size() == 3);
    CHECK_BYTES(packets[0].payload, (std::vector<u8>{0x01, 0x02, 0x00, 0x00, 0x10, 0x00}));
    CHECK_BYTES(packets[2].payload, (std::vector<u8>{0x00, 0x05}));

    // 65536 continuation fragments exceed the u16 count field.
    std::vector<u8> too_many(0x10000, 0x7F);
    CHECK(!build_massive_message(0x1000, too_many, 1, kMassiveGatherModeRaw,
                                 packets, err));
    CHECK(packets.empty());

    std::cout << "PASS: chunk and fragment-count boundaries" << std::endl;
}

static void test_sequence_validation() {
    std::vector<Packet> packets;
    std::string err;
    CHECK(build_massive_message(0xA100, {0x01, 0x01}, kMassiveMaxFragmentData,
                                kMassiveGatherModeRaw, packets, err));

    std::string verify_err;
    CHECK(validate_massive_sequence(packets, verify_err));

    {
        std::vector<Packet> empty;
        CHECK(!validate_massive_sequence(empty, verify_err));
    }
    {
        std::vector<Packet> bad = packets;
        bad[0].opcode = 0xA100;
        CHECK(!validate_massive_sequence(bad, verify_err));
    }
    {
        std::vector<Packet> bad = packets;
        bad[0].payload.resize(5);
        CHECK(!validate_massive_sequence(bad, verify_err));
    }
    {
        std::vector<Packet> bad = packets;
        bad[0].payload[1] = 0x02; // count says 2 continuations, only 1 present
        CHECK(!validate_massive_sequence(bad, verify_err));
    }
    {
        std::vector<Packet> bad = packets;
        bad[1].payload[0] = 0x01; // continuation discriminator must be zero
        CHECK(!validate_massive_sequence(bad, verify_err));
    }
    {
        std::vector<Packet> bad = packets;
        bad.pop_back();
        CHECK(!validate_massive_sequence(bad, verify_err));
    }

    std::cout << "PASS: sequence validation accepts good and rejects malformed" << std::endl;
}

static void test_standalone_packet_unchanged() {
    Packet p;
    p.opcode = 0x2001;
    p.payload = {0xAA, 0xBB};
    CHECK_BYTES(serialize(p), (std::vector<u8>{0x02, 0x00, 0x01, 0x20, 0xAA, 0xBB}));

    Packet empty;
    empty.opcode = 0x1234;
    CHECK_BYTES(serialize(empty), (std::vector<u8>{0x00, 0x00, 0x34, 0x12}));

    std::cout << "PASS: standalone packet serialization unchanged" << std::endl;
}

static void test_gateway_ack_uses_massive_path() {
    std::vector<Packet> packets;
    std::string err;
    CHECK(build_client_module_ack(packets, err));
    CHECK(err.empty());
    CHECK(packets.size() == 2);

    for (const auto& p : packets) {
        CHECK(p.opcode == 0x600D);
        CHECK(p.opcode != 0xA100);
    }
    CHECK_BYTES(packets[0].payload, (std::vector<u8>{0x01, 0x01, 0x00, 0x00, 0xA1, 0x00}));
    CHECK_BYTES(packets[1].payload, (std::vector<u8>{0x00, 0x01, 0x01}));

    std::string verify_err;
    CHECK(validate_massive_sequence(packets, verify_err));

    std::cout << "PASS: gateway 0xA100 builder emits only 0x600D envelopes" << std::endl;
}

static void test_launcher_news_ack_uses_massive_path() {
    std::vector<Packet> packets;
    std::string err;
    CHECK(build_launcher_news_ack(packets, err));
    CHECK(err.empty());
    CHECK(packets.size() == 2);

    // The payload must remain the single zero "news count" byte from the
    // previous standalone sender; only the envelope changes.
    for (const auto& p : packets) {
        CHECK(p.opcode == 0x600D);
        CHECK(p.opcode != 0xA104);
    }

    // First fragment: discriminator 0x01, count 1, real id 0xA104, mode 0.
    CHECK_BYTES(packets[0].payload,
                (std::vector<u8>{0x01, 0x01, 0x00, 0x04, 0xA1, 0x00}));
    CHECK_BYTES(frame(packets[0]),
                (std::vector<u8>{0x06, 0x00, 0x0D, 0x60, 0x00, 0x00,
                                 0x01, 0x01, 0x00, 0x04, 0xA1, 0x00}));

    // Continuation: zero discriminator plus the unchanged payload byte 0x00.
    CHECK_BYTES(packets[1].payload, (std::vector<u8>{0x00, 0x00}));
    CHECK_BYTES(frame(packets[1]),
                (std::vector<u8>{0x02, 0x00, 0x0D, 0x60, 0x00, 0x00,
                                 0x00, 0x00}));

    std::string verify_err;
    CHECK(validate_massive_sequence(packets, verify_err));

    std::vector<u8> reassembled;
    for (std::size_t i = 1; i < packets.size(); ++i) {
        reassembled.insert(reassembled.end(), packets[i].payload.begin() + 1,
                           packets[i].payload.end());
    }
    CHECK_BYTES(reassembled, (std::vector<u8>{0x00}));

    std::cout << "PASS: 0xA104 launcher news ack uses 0x600D with unchanged payload"
              << std::endl;
}

int main() {
    test_known_client_module_ack();
    test_multiple_fragments();
    test_rejections();
    test_boundaries();
    test_sequence_validation();
    test_standalone_packet_unchanged();
    test_gateway_ack_uses_massive_path();
    test_launcher_news_ack_uses_massive_path();

    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed" << std::endl;
        return 1;
    }
    std::cout << "All massive-message tests passed" << std::endl;
    return 0;
}
