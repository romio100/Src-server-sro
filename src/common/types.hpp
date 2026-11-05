#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace isro::common {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i32 = std::int32_t;

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

enum class LogLevel { Trace, Debug, Info, Warn, Error };

void log(LogLevel level, const std::string& message);

} // namespace isro::common
