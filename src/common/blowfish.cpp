#include "common/blowfish.hpp"
#include "common/bf_tables.hpp"
#include <cstring>

namespace isro::common {

Blowfish::Blowfish() {
    for (int i = 0; i < 18; ++i) P[i] = BF_P[i];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 256; ++j) S[i][j] = BF_S[i][j];
}

u32 Blowfish::s(u32 x, int i) const {
    if (i < 0 || i > 3) return 0;
    x >>= (24 - (8 * i));
    x &= 0xFF;
    return S[i][x];
}

u32 Blowfish::f(u32 x) const {
    return (((s(x,0) + s(x,1)) ^ s(x,2)) + s(x,3));
}

void Blowfish::encipher(u32& xl, u32& xr) const {
    u32 Xl = xl;
    u32 Xr = xr;
    Xl ^= P[0];
    // rounds
    auto ROUND = [&](u32& a, u32 b, int n){ a ^= (f(b) ^ P[n]); };
    ROUND(Xr, Xl, 1); ROUND(Xl, Xr, 2);
    ROUND(Xr, Xl, 3); ROUND(Xl, Xr, 4);
    ROUND(Xr, Xl, 5); ROUND(Xl, Xr, 6);
    ROUND(Xr, Xl, 7); ROUND(Xl, Xr, 8);
    ROUND(Xr, Xl, 9); ROUND(Xl, Xr, 10);
    ROUND(Xr, Xl, 11); ROUND(Xl, Xr, 12);
    ROUND(Xr, Xl, 13); ROUND(Xl, Xr, 14);
    ROUND(Xr, Xl, 15); ROUND(Xl, Xr, 16);
    Xr ^= P[17];
    xr = Xl;
    xl = Xr;
}

void Blowfish::decipher(u32& xl, u32& xr) const {
    u32 Xl = xl;
    u32 Xr = xr;
    Xl ^= P[17];
    auto ROUND = [&](u32& a, u32 b, int n){ a ^= (f(b) ^ P[n]); };
    ROUND(Xr, Xl, 16); ROUND(Xl, Xr, 15);
    ROUND(Xr, Xl, 14); ROUND(Xl, Xr, 13);
    ROUND(Xr, Xl, 12); ROUND(Xl, Xr, 11);
    ROUND(Xr, Xl, 10); ROUND(Xl, Xr, 9);
    ROUND(Xr, Xl, 8); ROUND(Xl, Xr, 7);
    ROUND(Xr, Xl, 6); ROUND(Xl, Xr, 5);
    ROUND(Xr, Xl, 4); ROUND(Xl, Xr, 3);
    ROUND(Xr, Xl, 2); ROUND(Xl, Xr, 1);
    Xr ^= P[0];
    xl = Xr;
    xr = Xl;
}

void Blowfish::initialize(const std::vector<u8>& key) {
    initialize(key.data(), key.size());
}

void Blowfish::initialize(const u8* key, std::size_t length) {
    if (length == 0) return;
    for (int i = 0; i < 18; ++i) P[i] = BF_P[i];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 256; ++j) S[i][j] = BF_S[i][j];

    u32 j = 0;
    for (u32 i = 0; i < 18; ++i) {
        u32 data = 0;
        for (int k = 0; k < 4; ++k) {
            data = (data << 8) | key[(j + k) % length];
        }
        P[i] ^= data;
        j = (j + 4) % (u32)length;
    }

    u32 datal = 0;
    u32 datar = 0;
    for (int i = 0; i < 18; i += 2) {
        encipher(datal, datar);
        P[i] = datal;
        P[i+1] = datar;
    }
    for (int i = 0; i < 4; ++i) {
        for (int j2 = 0; j2 < 256; j2 += 2) {
            encipher(datal, datar);
            S[i][j2] = datal;
            S[i][j2+1] = datar;
        }
    }
}

std::size_t Blowfish::get_output_length(std::size_t length) const {
    return (length % 8) == 0 ? length : length + (8 - (length % 8));
}

std::vector<u8> Blowfish::encode(const std::vector<u8>& stream) const {
    return encode(stream.data(), 0, stream.size());
}

std::vector<u8> Blowfish::encode(const u8* stream, std::size_t offset, std::size_t length) const {
    if (length == 0) return {};
    std::vector<u8> workspace(get_output_length(length));
    for (std::size_t i = 0; i < length; ++i) workspace[i] = stream[offset + i];
    for (std::size_t i = length; i < workspace.size(); ++i) workspace[i] = 0;
    for (std::size_t x = 0; x < workspace.size(); x += 8) {
        u32 l = workspace[x] | (workspace[x+1]<<8) | (workspace[x+2]<<16) | (workspace[x+3]<<24);
        u32 r = workspace[x+4] | (workspace[x+5]<<8) | (workspace[x+6]<<16) | (workspace[x+7]<<24);
        encipher(l, r);
        for (int k = 0; k < 4; ++k) workspace[x+k] = (u8)((l >> (8*k)) & 0xFF);
        for (int k = 0; k < 4; ++k) workspace[x+4+k] = (u8)((r >> (8*k)) & 0xFF);
    }
    return workspace;
}

std::vector<u8> Blowfish::decode(const std::vector<u8>& stream) const {
    return decode(stream.data(), 0, stream.size());
}

std::vector<u8> Blowfish::decode(const u8* stream, std::size_t offset, std::size_t length) const {
    if (length == 0 || length % 8 != 0) return {};
    std::vector<u8> workspace(length);
    for (std::size_t i = 0; i < length; ++i) workspace[i] = stream[offset + i];
    for (std::size_t x = 0; x < workspace.size(); x += 8) {
        u32 l = workspace[x] | (workspace[x+1]<<8) | (workspace[x+2]<<16) | (workspace[x+3]<<24);
        u32 r = workspace[x+4] | (workspace[x+5]<<8) | (workspace[x+6]<<16) | (workspace[x+7]<<24);
        decipher(l, r);
        for (int k = 0; k < 4; ++k) workspace[x+k] = (u8)((l >> (8*k)) & 0xFF);
        for (int k = 0; k < 4; ++k) workspace[x+4+k] = (u8)((r >> (8*k)) & 0xFF);
    }
    return workspace;
}

} // namespace isro::common
