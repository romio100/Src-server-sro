#include "common/types.hpp"
#include <iostream>
#include <chrono>
#include <ctime>

namespace isro::common {

void log(LogLevel level, const std::string& message) {
    const char* name = "INFO";
    switch (level) {
        case LogLevel::Trace: name = "TRACE"; break;
        case LogLevel::Debug: name = "DEBUG"; break;
        case LogLevel::Info: name = "INFO"; break;
        case LogLevel::Warn: name = "WARN"; break;
        case LogLevel::Error: name = "ERROR"; break;
    }
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
    std::cout << "[" << buf << "] [" << name << "] " << message << std::endl;
}

} // namespace isro::common
