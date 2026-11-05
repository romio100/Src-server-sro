#pragma once
#include "common/types.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace isro::common {

class Blowfish {
public:
    Blowfish();
    void initialize(const std::vector<u8>& key);
    void initialize(const u8* key, std::size_t length);
    std::vector<u8> encode(const std::vector<u8>& stream) const;
    std::vector<u8> encode(const u8* stream, std::size_t offset, std::size_t length) const;
    std::vector<u8> decode(const std::vector<u8>& stream) const;
    std::vector<u8> decode(const u8* stream, std::size_t offset, std::size_t length) const;
    std::size_t get_output_length(std::size_t length) const;
private:
    void encipher(u32& xl, u32& xr) const;
    void decipher(u32& xl, u32& xr) const;
    u32 f(u32 x) const;
    u32 s(u32 x, int i) const;

    std::array<u32,18> P{};
    std::array<std::array<u32,256>,4> S{};
};

} // namespace isro::common