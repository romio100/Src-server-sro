#pragma once
#include "common/types.hpp"
#include "common/blowfish.hpp"
#include "protocol/packet.hpp"
#include <vector>
#include <cstdint>
#include <random>
#include <string>

namespace isro::security {
using isro::common::u8;
using isro::common::u16;
using isro::common::u32;
using isro::common::u64;

struct SecurityFlags {
    u8 none = 0;
    u8 blowfish = 0;
    u8 security_bytes = 0;
    u8 handshake = 0;
    u8 handshake_response = 0;
    u8 _6 = 0;
    u8 _7 = 0;
    u8 _8 = 0;
};

class Security {
public:
    Security();
    void generate_security(bool blowfish, bool security_bytes, bool handshake);

    // Feed raw bytes from socket
    void recv(const u8* data, std::size_t len);

    bool has_incoming() const;
    isro::protocol::Packet pop_incoming();

    void send(const isro::protocol::Packet& p);

    // Returns raw byte buffers ready to send (clears queue)
    std::vector<std::vector<isro::common::u8>> transfer_outgoing();

    bool accepted_handshake() const { return accepted_handshake_; }
    bool client_security() const { return client_security_; }

private:
    // Security table
    static std::vector<std::uint32_t> generate_security_table();

    u32 generate_value(u32& val);
    void setup_count_byte(u32 seed);
    u32 g_pow_x_mod_p(u32 P, u32 X, u32 G);
    void key_transform_value(u64& val, u32 key, u8 key_byte);
    u8 generate_count_byte(bool update);
    u8 generate_check_byte(const std::vector<u8>& stream, std::size_t offset, std::size_t length);
    u8 from_security_flags(const SecurityFlags& f);
    SecurityFlags to_security_flags(u8 value);

    void generate_security(const SecurityFlags& flags);
    void handshake(u16 opcode, const std::vector<u8>& frame, bool encrypted);

    // recv parsing state
    std::vector<u8> recv_buffer_;
    std::size_t recv_size_ = 0;
    std::vector<u8> current_;
    std::size_t current_offset_ = 0;
    bool has_current_ = false;

    void process_complete_frame(const std::vector<u8>& frame, bool encrypted);

    // state
    bool client_security_ = false;
    u8 security_flag_ = 0;
    SecurityFlags security_flags_{};
    bool accepted_handshake_ = false;
    bool started_handshake_ = false;
    u8 identity_flag_ = 0;
    std::string identity_name_ = "SR_Client";

    isro::common::Blowfish blowfish_;
    std::vector<u64> count_byte_seeds_ = {0,0,0};
    u32 crc_seed_ = 0;
    u32 seed_count_ = 0;

    u64 initial_blowfish_key_ = 0;
    u64 handshake_blowfish_key_ = 0;
    u32 value_x_ = 0, value_g_ = 0, value_p_ = 0, value_a_ = 0, value_b_ = 0, value_k_ = 0;
    u64 client_key_ = 0;
    u64 challenge_key_ = 0;

    std::vector<std::uint32_t> security_table_;

    std::vector<isro::protocol::Packet> incoming_;
    std::vector<isro::protocol::Packet> outgoing_;

    // enc opcodes
    std::vector<u16> enc_opcodes_ = {0x2001,0x6100,0x6101,0x6102,0x6103,0x6107};

    std::mt19937 rng_{std::random_device{}()};
};

} // namespace isro::security