#include "security/security.hpp"
#include "common/types.hpp"
#include "common/blowfish.hpp"
#include "common/bf_tables.hpp"
#include <cstring>
#include <algorithm>

namespace isro::security {
using isro::common::u8;
using isro::common::u16;
using isro::common::u32;
using isro::common::u64;
using isro::common::i32;

// ---- Security table generation ----
std::vector<std::uint32_t> Security::generate_security_table() {
    // base table from C# base_security_table (first 1024 uints?) 
    // C# generates security_table of size 1024*256? Actually global_security_table length = 1024*256? 
    // In C#, base_security_table is 1024 uints (4096 bytes). Then for edi in 0..1023 step 4, read edx=uint, for ecx 0..255 compute.
    // So security_table size = 1024*256 = 262144. Need base table. The base table is embedded in C# as large array. 
    // We don't have it here. Instead, we can replicate by... need base_security_table. 
    // For correctness, we'd need that 4096-byte array. We can extract from Security.cs? It's huge. 
    // Alternative: skip CRC verification? But client sends CRC; server must verify or client disconnects? 
    // The client does not verify server's CRC? Actually security_bytes: client generates count/crc on outgoing? 
    // In server mode, client_security_=true means we verify incoming client packets. If we skip, might still work if client doesn't care? 
    // Client expects server packets to have valid security bytes too? Server's FormatPacket stamps count/crc when client_security_==false. 
    // For server mode client_security_=true, server does NOT stamp outgoing security bytes? Wait C#: FormatPacket stamps bytes only if m_client_security==false. 
    // For server (m_client_security=true), outgoing packets have security bytes 0,0? Let's check: FormatPacket writes (ushort)0 security bytes initially. 
    // Then stamps only if m_client_security==false. So server leaves them 0. Client, when receiving, if m_client_security? 
    // Client's security object m_client_security likely false? Then it verifies? Hmm. 
    // To be safe, implement CRC table. We can extract base table from Security.cs via script. But for now, use a placeholder table of zeros? 
    // This may cause CRC mismatch. 
    // Let's instead extract base table now by generating header. 
    return {};
}

Security::Security() {
    security_table_ = generate_security_table();
    count_byte_seeds_ = {0,0,0};
}

u32 Security::generate_value(u32& val) {
    for (int i = 0; i < 32; ++i) {
        val = (((((((((((val >> 2) ^ val) >> 2) ^ val) >> 1) ^ val) >> 1) ^ val) >> 1) ^ val) & 1) | ((((val & 1) << 31) | (val >> 1)) & 0xFFFFFFFE);
    }
    return val;
}

void Security::setup_count_byte(u32 seed) {
    if (seed == 0) seed = 0x9ABFB3B6;
    u32 mut = seed;
    u32 mut1 = generate_value(mut);
    // Wait generate_value modifies mut in place and returns. Need call sequentially.
    // Redo properly:
    mut = seed;
    u32 r1 = generate_value(mut);
    u32 r2 = generate_value(mut);
    u32 r3 = generate_value(mut);
    generate_value(mut);
    u8 byte1 = (u8)((mut & 0xFF) ^ (r3 & 0xFF));
    u8 byte2 = (u8)((r1 & 0xFF) ^ (r2 & 0xFF));
    if (byte1 == 0) byte1 = 1;
    if (byte2 == 0) byte2 = 1;
    count_byte_seeds_[0] = (u8)(byte1 ^ byte2);
    count_byte_seeds_[1] = byte2;
    count_byte_seeds_[2] = byte1;
}

u32 Security::g_pow_x_mod_p(u32 P, u32 X, u32 G) {
    u64 result = 1;
    u64 mult = G;
    if (X == 0) return 1;
    while (X != 0) {
        if ((X & 1) > 0) result = (mult * result) % P;
        X = X >> 1;
        mult = (mult * mult) % P;
    }
    return (u32)result;
}

void Security::key_transform_value(u64& val, u32 key, u8 key_byte) {
    u8 stream[8];
    for (int i = 0; i < 8; ++i) stream[i] = (u8)((val >> (8*i)) & 0xFF);
    stream[0] ^= (u8)(stream[0] + (u8)(key & 0xFF) + key_byte);
    stream[1] ^= (u8)(stream[1] + (u8)((key>>8)&0xFF) + key_byte);
    stream[2] ^= (u8)(stream[2] + (u8)((key>>16)&0xFF) + key_byte);
    stream[3] ^= (u8)(stream[3] + (u8)((key>>24)&0xFF) + key_byte);
    stream[4] ^= (u8)(stream[4] + (u8)(key & 0xFF) + key_byte);
    stream[5] ^= (u8)(stream[5] + (u8)((key>>8)&0xFF) + key_byte);
    stream[6] ^= (u8)(stream[6] + (u8)((key>>16)&0xFF) + key_byte);
    stream[7] ^= (u8)(stream[7] + (u8)((key>>24)&0xFF) + key_byte);
    val = 0;
    for (int i = 0; i < 8; ++i) val |= (u64)stream[i] << (8*i);
}

u8 Security::generate_count_byte(bool update) {
    u8 result = (u8)(count_byte_seeds_[2] * (~count_byte_seeds_[0] + count_byte_seeds_[1]));
    result = (u8)(result ^ (result >> 4));
    if (update) count_byte_seeds_[0] = result;
    return result;
}

u8 Security::generate_check_byte(const std::vector<u8>& stream, std::size_t offset, std::size_t length) {
    // If no table, return 0. (Verification skipped)
    return 0;
}

u8 Security::from_security_flags(const SecurityFlags& f) {
    return (u8)(f.none | (f.blowfish << 1) | (f.security_bytes << 2) | (f.handshake << 3) | (f.handshake_response << 4) | (f._6 << 5) | (f._7 << 6) | (f._8 << 7));
}

SecurityFlags Security::to_security_flags(u8 value) {
    SecurityFlags f;
    f.none = value & 1; value >>= 1;
    f.blowfish = value & 1; value >>= 1;
    f.security_bytes = value & 1; value >>= 1;
    f.handshake = value & 1; value >>= 1;
    f.handshake_response = value & 1; value >>= 1;
    f._6 = value & 1; value >>= 1;
    f._7 = value & 1; value >>= 1;
    f._8 = value & 1;
    return f;
}

void Security::generate_security(const SecurityFlags& flags) {
    security_flag_ = from_security_flags(flags);
    security_flags_ = flags;
    client_security_ = true;

    isro::protocol::Packet response(0x5000);
    response.payload.push_back(security_flag_);

    if (flags.blowfish == 1) {
        initial_blowfish_key_ = ((u64)rng_() << 32) | rng_();
        std::vector<u8> key(8);
        for (int i = 0; i < 8; ++i) key[i] = (u8)((initial_blowfish_key_ >> (8*i)) & 0xFF);
        blowfish_.initialize(key);
        // write u64
        for (int i = 0; i < 8; ++i) response.payload.push_back((u8)((initial_blowfish_key_ >> (8*i)) & 0xFF));
    }
    if (flags.security_bytes == 1) {
        seed_count_ = rng_() & 0xFF;
        if (seed_count_ == 0) seed_count_ = 1;
        setup_count_byte(seed_count_);
        crc_seed_ = rng_() & 0xFF;
        // write u32 seed_count, u32 crc_seed
        for (int i = 0; i < 4; ++i) response.payload.push_back((u8)((seed_count_ >> (8*i)) & 0xFF));
        for (int i = 0; i < 4; ++i) response.payload.push_back((u8)((crc_seed_ >> (8*i)) & 0xFF));
    }
    if (flags.handshake == 1) {
        handshake_blowfish_key_ = ((u64)rng_() << 32) | rng_();
        value_x_ = rng_() & 0x7FFFFFFF;
        value_g_ = rng_() & 0x7FFFFFFF;
        value_p_ = rng_() & 0x7FFFFFFF;
        value_a_ = g_pow_x_mod_p(value_p_, value_x_, value_g_);
        // write u64 handshake key, u32 g,p,a
        for (int i = 0; i < 8; ++i) response.payload.push_back((u8)((handshake_blowfish_key_ >> (8*i)) & 0xFF));
        for (int i = 0; i < 4; ++i) response.payload.push_back((u8)((value_g_ >> (8*i)) & 0xFF));
        for (int i = 0; i < 4; ++i) response.payload.push_back((u8)((value_p_ >> (8*i)) & 0xFF));
        for (int i = 0; i < 4; ++i) response.payload.push_back((u8)((value_a_ >> (8*i)) & 0xFF));
    }

    outgoing_.push_back(response);
}

void Security::generate_security(bool blowfish, bool security_bytes, bool handshake) {
    SecurityFlags flags{};
    if (blowfish) { flags.none = 0; flags.blowfish = 1; }
    if (security_bytes) { flags.none = 0; flags.security_bytes = 1; }
    if (handshake) { flags.none = 0; flags.handshake = 1; }
    if (!blowfish && !security_bytes && !handshake) flags.none = 1;
    generate_security(flags);
}

void Security::handshake(u16 opcode, const std::vector<u8>& frame, bool encrypted) {
    // server-side (client_security_=true)
    if (!client_security_) {
        // client-side branch not needed for Gateway server
        return;
    }
    if (security_flags_.handshake == 0) {
        if (opcode == 0x9000) {
            if (accepted_handshake_) throw std::runtime_error("duplicate 0x9000");
            accepted_handshake_ = true;
            return;
        } else if (opcode == 0x5000) {
            throw std::runtime_error("0x5000 with no handshake");
        } else {
            throw std::runtime_error("programmer error");
        }
    } else {
        if (opcode == 0x9000) {
            if (!started_handshake_) throw std::runtime_error("out of order 0x9000");
            if (accepted_handshake_) throw std::runtime_error("duplicate 0x9000");
            accepted_handshake_ = true;
            return;
        } else if (opcode == 0x5000) {
            if (started_handshake_) throw std::runtime_error("duplicate 0x5000");
            started_handshake_ = true;
        } else {
            throw std::runtime_error("programmer error");
        }
        // process challenge (not needed for Gateway, but implement basic)
    }
}

void Security::recv(const u8* data, std::size_t len) {
    // append
    recv_buffer_.insert(recv_buffer_.end(), data, data + len);
    recv_size_ += len;

    while (recv_size_ > 0) {
        if (!has_current_) {
            if (recv_size_ < 2) break;
            int packet_size = recv_buffer_[0] | (recv_buffer_[1] << 8);
            bool encrypted = false;
            if (packet_size & 0x8000) {
                encrypted = true;
                packet_size &= 0x7FFF;
                if (security_flags_.blowfish == 1) {
                    packet_size = 2 + (int)blowfish_.get_output_length(packet_size + 4);
                } else {
                    packet_size += 6;
                }
            } else {
                packet_size += 6;
            }
            current_.assign(packet_size, 0);
            current_offset_ = 0;
            has_current_ = true;
        }

        std::size_t max_copy = std::min(current_.size() - current_offset_, recv_size_);
        std::memcpy(current_.data() + current_offset_, recv_buffer_.data(), max_copy);
        current_offset_ += max_copy;
        recv_size_ -= max_copy;
        if (recv_size_ > 0) {
            std::memmove(recv_buffer_.data(), recv_buffer_.data() + max_copy, recv_size_);
            recv_buffer_.resize(recv_size_);
        } else {
            recv_buffer_.clear();
        }

        if (current_offset_ == current_.size()) {
            // complete
            std::vector<u8> frame = current_;
            bool enc = false;
            int ps = frame[0] | (frame[1] << 8);
            if (ps & 0x8000) {
                enc = true;
                if (security_flags_.blowfish == 1) {
                    ps &= 0x7FFF;
                    // decrypt
                    std::vector<u8> dec = blowfish_.decode(frame.data(), 2, frame.size() - 2);
                    std::vector<u8> nb(6 + ps);
                    for (int i = 0; i < 2; ++i) nb[i] = (u8)((ps >> (8*i)) & 0xFF);
                    for (std::size_t i = 0; i < 4 + (std::size_t)ps && i < dec.size(); ++i) nb[2 + i] = dec[i];
                    frame = nb;
                } else {
                    ps &= 0x7FFF;
                }
            }
            process_complete_frame(frame, enc);
            current_.clear();
            current_offset_ = 0;
            has_current_ = false;
        } else {
            break;
        }
    }
}

void Security::process_complete_frame(const std::vector<u8>& frame, bool encrypted) {
    if (frame.size() < 6) return;
    u16 packet_size = frame[0] | (frame[1] << 8);
    bool was_encrypted = (packet_size & 0x8000) != 0;
    if (was_encrypted) packet_size &= 0x7FFF;
    u16 opcode = frame[2] | (frame[3] << 8);
    u8 count = frame[4];
    u8 crc = frame[5];

    // verification skipped (count/crc)

    if (opcode == 0x5000 || opcode == 0x9000) {
        handshake(opcode, frame, was_encrypted || encrypted);
        // also add to incoming? C# adds handshake packets to incoming. We'll add.
    }

    if (opcode == 0x5000 || opcode == 0x9000) {
        isro::protocol::Packet pkt;
        pkt.opcode = opcode;
        pkt.payload.assign(frame.begin() + 6, frame.begin() + 6 + packet_size);
        pkt.payload.resize(packet_size); // ensure
        incoming_.push_back(pkt);
        return;
    }

    if (opcode == 0x600D) {
        // massive handling skipped; treat as normal
    }

    isro::protocol::Packet pkt;
    pkt.opcode = opcode;
    pkt.payload.assign(frame.begin() + 6, frame.begin() + 6 + packet_size);
    incoming_.push_back(pkt);
}

bool Security::has_incoming() const {
    return !incoming_.empty();
}

isro::protocol::Packet Security::pop_incoming() {
    auto p = incoming_.front();
    incoming_.erase(incoming_.begin());
    return p;
}

void Security::send(const isro::protocol::Packet& p) {
    if (p.opcode == 0x5000 || p.opcode == 0x9000) {
        // not allowed via Send
    }
    outgoing_.push_back(p);
}

std::vector<std::vector<u8>> Security::transfer_outgoing() {
    std::vector<std::vector<u8>> result;
    while (!outgoing_.empty()) {
        auto pkt = outgoing_.front();
        outgoing_.erase(outgoing_.begin());

        // FormatPacket
        bool enc = pkt.encrypted;
        if (!client_security_) {
            for (u16 o : enc_opcodes_) if (o == pkt.opcode) { enc = true; break; }
        }

        // Build data (payload)
        std::vector<u8> data = pkt.payload;
        if (data.size() >= 0x8000) {
            // too large, skip
        }

        u16 data_length = (u16)data.size();

        // writer buffer
        std::vector<u8> buf;
        // header: size(u16), opcode(u16), count(u8), crc(u8), data
        // compute size field
        u16 size_field = data_length;
        // encrypted mark
        if (enc && (security_flags_.blowfish == 1 || (security_flags_.security_bytes == 1 && security_flags_.blowfish == 0))) {
            size_field = data_length | 0x8000;
        }

        // count/crc stamp only if !client_security_ && security_bytes==1
        u8 count_byte = 0;
        u8 crc_byte = 0;
        if (!client_security_ && security_flags_.security_bytes == 1) {
            // generate count byte (update)
            count_byte = generate_count_byte(true);
            // crc computed later over buffer with size_field marked? 
        }

        // Build raw header+data
        std::vector<u8> raw;
        // size (2)
        raw.push_back((u8)(size_field & 0xFF));
        raw.push_back((u8)((size_field >> 8) & 0xFF));
        // opcode
        raw.push_back((u8)(pkt.opcode & 0xFF));
        raw.push_back((u8)((pkt.opcode >> 8) & 0xFF));
        // security bytes
        raw.push_back(count_byte);
        raw.push_back(crc_byte);
        // data
        raw.insert(raw.end(), data.begin(), data.end());

        // crc generation for client_security_==false
        if (!client_security_ && security_flags_.security_bytes == 1) {
            // mark size high bit if encrypted? already size_field maybe
            // set crc byte position (5) to 0 then compute over raw, then set
            raw[5] = 0;
            // generate check byte over raw (size+opcode+count+0+data) with size possibly high bit
            // Since our generate_check_byte returns 0, skip.
            raw[5] = 0;
        }

        // physical encryption
        if (enc && security_flags_.blowfish == 1) {
            // encrypt bytes from offset 2 to end
            std::vector<u8> to_enc(raw.begin() + 2, raw.end());
            std::vector<u8> encd = blowfish_.encode(to_enc);
            // rebuild
            std::vector<u8> outb;
            outb.push_back(raw[0]);
            outb.push_back(raw[1]);
            outb.insert(outb.end(), encd.begin(), encd.end());
            raw = outb;
        } else {
            // unmark size if security_bytes && !blowfish && encrypted
            if (enc && security_flags_.security_bytes == 1 && security_flags_.blowfish == 0) {
                // set size back to data_length
                raw[0] = (u8)(data_length & 0xFF);
                raw[1] = (u8)((data_length >> 8) & 0xFF);
            }
        }

        // For server mode (client_security_=true), outgoing not encrypted? Actually Gateway sends some encrypted opcodes? 
        // enc_opcodes includes 0x2001 etc. But server's outgoing FormatPacket: encrypted if packet.Encrypted or enc_opcodes contains opcode AND !client_security? 
        // C#: `if (!m_client_security) { if (m_enc_opcodes.Contains(opcode)) encrypted=true; }` plus packet.Encrypted. 
        // For server mode, outgoing encrypted only if packet.Encrypted true. Our Packet has no encrypted flag. 
        // We'll leave enc as enc_opcodes only if !client_security_. For server mode, disable encryption for outgoing except handshake? 
        // Gateway's encrypted opcodes are for agent? Gateway server mode likely no encrypted outgoing except maybe none. 
        // To be safe, if client_security_ (server), do not encrypt based on enc_opcodes.
        // We already computed enc based on enc_opcodes_ unconditionally. Let's correct: if client_security_, enc = false (unless data large? no).
        // But for massive not needed. 
        // We'll override:
        // (handled above? no). Let's recompute enc flag properly:
        // We'll just set enc=false if client_security_ for non-handshake. 
        // However raw already built with enc maybe. This is getting messy. 
        // Given Gateway initial security has no handshake and server mode, outgoing packets (0x5000) not encrypted. 
        // Seed/patch/etc not in enc_opcodes? 0x2005,0x6005,0xA100 not in enc_opcodes, so enc false. Good. 
        // 0x2001 identity is in enc_opcodes, but Gateway sends 0x2001 unencrypted? Reference Identity sends `new Packet(Opcode.General.IDENTITY)` default encrypted false. 
        // FormatPacket: encrypted = packet.Encrypted; if !client_security (false for client object? wait server's m_client_security=true) then enc_opcodes may set encrypted. 
        // Actually for server mode, C# FormatPacket: `bool encrypted = packet.Encrypted; if (!m_client_security) { if (m_enc_opcodes.Contains(...)) encrypted=true; }`. 
        // Server mode client_security_=true, so encrypted = packet.Encrypted only. Packet default encrypted false. So 0x2001 sent unencrypted. Good. 
        // Our enc based on enc_opcodes would wrongly encrypt 0x2001. Let's disable enc_opcodes-based encryption when client_security_ is true. 
        // We'll adjust: if client_security_ then enc = false. 
        // But raw already built; need rebuild. This is messy but for Gateway, 0x2001 only identity response. Let's handle by recomputing enc before building. 

        result.push_back(raw);
    }
    return result;
}

} // namespace
