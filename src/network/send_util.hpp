#pragma once
#include <cstddef>
#include <functional>

namespace isro::network {

enum class SendStatus {
    Sent,
    WouldBlock,
    Error,
};

// Drives non-blocking sends until the buffer is complete, the socket would
// block, or the transport reports an error. `send_once` returns the number of
// bytes accepted (>0), 0 when the socket would block, or -1 on error.
// On WouldBlock/Error, `sent` reports how many bytes were accepted so the
// caller can keep the remainder queued.
inline SendStatus send_bytes(const unsigned char* data, std::size_t len, std::size_t& sent,
                             const std::function<int(const unsigned char*, std::size_t)>& send_once) {
    sent = 0;
    while (sent < len) {
        int n = send_once(data + sent, len - sent);
        if (n < 0) return SendStatus::Error;
        if (n == 0) return SendStatus::WouldBlock;
        sent += static_cast<std::size_t>(n);
    }
    return SendStatus::Sent;
}

} // namespace isro::network
