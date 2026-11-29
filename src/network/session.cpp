#include "network/session.hpp"
#include "network/send_util.hpp"
#include "common/types.hpp"
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <ws2tcpip.h>

namespace isro::network {

static std::string opcode_text(isro::common::u16 opcode) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%04X", opcode);
    return buf;
}

Session::Session(SOCKET s) : sock_(s) {}

Session::~Session() { close(); }

void Session::initialize_server_security() {
    security_.generate_security(true, true, false);
    std::string err;
    if (!flush_outgoing(err)) {
        isro::common::log(isro::common::LogLevel::Warn,
                          "TX initial security flush failed: " + err);
    }
}

bool Session::receive_once(std::string& error) {
    char tmp[4096];
    int n = recv(sock_, tmp, sizeof(tmp), 0);
    if (n == 0) { connected_ = false; return true; }
    if (n < 0) {
        int e = WSAGetLastError();
        if (e == WSAEWOULDBLOCK) return true;
        error = "recv failed: " + std::to_string(e);
        connected_ = false;
        return false;
    }
    security_.recv(reinterpret_cast<const isro::common::u8*>(tmp), (std::size_t)n);
    return true;
}

bool Session::has_packet(isro::protocol::Packet& out, std::string& error) {
    if (!security_.has_incoming()) return false;
    out = security_.pop_incoming();
    return true;
}

bool Session::send_packet(const isro::protocol::Packet& p, std::string& error) {
    isro::common::log(isro::common::LogLevel::Debug,
                      "TX constructed opcode=" + opcode_text(p.opcode) +
                          " payload_len=" + std::to_string(p.payload.size()) +
                          " wire_len=" + std::to_string(p.payload.size() + 6));
    security_.send(p);
    return flush_outgoing(error);
}

bool Session::flush_outgoing(std::string& error) {
    auto buffers = security_.transfer_outgoing();
    for (auto& b : buffers) {
        pending_out_.insert(pending_out_.end(), b.begin(), b.end());
        isro::common::log(isro::common::LogLevel::Debug,
                          "TX queued frame_bytes=" + std::to_string(b.size()) +
                              " pending_bytes=" + std::to_string(pending_out_.size()));
    }
    return flush_pending(error);
}

bool Session::flush_pending(std::string& error) {
    if (pending_out_.empty()) return true;
    if (sock_ == INVALID_SOCKET) {
        error = "send on closed socket";
        return false;
    }

    // Accepted sockets are non-blocking (TcpListener sets FIONBIO), so a send
    // may accept only part of a frame. Keep the remainder queued and wait for
    // writability instead of treating WSAEWOULDBLOCK as a failure.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!pending_out_.empty()) {
        int last_error = 0;
        std::size_t sent = 0;
        SendStatus status = send_bytes(
            pending_out_.data(), pending_out_.size(), sent,
            [this, &last_error](const unsigned char* data, std::size_t len) -> int {
                int n = ::send(sock_, reinterpret_cast<const char*>(data),
                               static_cast<int>(len), 0);
                if (n == SOCKET_ERROR) {
                    last_error = WSAGetLastError();
                    if (last_error == WSAEWOULDBLOCK) return 0;
                    return -1;
                }
                return n;
            });

        if (sent > 0) {
            pending_out_.erase(pending_out_.begin(),
                               pending_out_.begin() + static_cast<std::ptrdiff_t>(sent));
            total_sent_ += sent;
            isro::common::log(isro::common::LogLevel::Debug,
                              "TX sent bytes=" + std::to_string(sent) +
                                  " pending_bytes=" + std::to_string(pending_out_.size()));
        }
        if (status == SendStatus::Sent) {
            return true;
        }
        if (status == SendStatus::Error) {
            error = "send failed: " + std::to_string(last_error) + " with " +
                    std::to_string(pending_out_.size()) + " bytes unsent";
            connected_ = false;
            return false;
        }

        if (std::chrono::steady_clock::now() >= deadline) {
            error = "send timed out with " + std::to_string(pending_out_.size()) +
                    " bytes unsent";
            connected_ = false;
            return false;
        }

        isro::common::log(isro::common::LogLevel::Debug,
                          "TX would-block: pending_bytes=" + std::to_string(pending_out_.size()) +
                              " waiting for writability");

        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(sock_, &writable);
        timeval tv{0, 200000};
        int ready = select(0, nullptr, &writable, nullptr, &tv);
        if (ready == SOCKET_ERROR) {
            error = "send wait failed: " + std::to_string(WSAGetLastError());
            connected_ = false;
            return false;
        }
    }
    return true;
}

std::string Session::peer_ip() const {
    if (sock_ == INVALID_SOCKET) return {};
    sockaddr_storage addr{};
    int len = sizeof(addr);
    if (getpeername(sock_, reinterpret_cast<sockaddr*>(&addr), &len) != 0) return {};
    char text[INET6_ADDRSTRLEN] = {0};
    if (addr.ss_family == AF_INET) {
        const auto* v4 = reinterpret_cast<const sockaddr_in*>(&addr);
        if (inet_ntop(AF_INET, &v4->sin_addr, text, sizeof(text))) return text;
    } else if (addr.ss_family == AF_INET6) {
        const auto* v6 = reinterpret_cast<const sockaddr_in6*>(&addr);
        if (inet_ntop(AF_INET6, &v6->sin6_addr, text, sizeof(text))) return text;
    }
    return {};
}

void Session::close() {
    if (sock_ != INVALID_SOCKET) {
        closesocket(sock_);
        sock_ = INVALID_SOCKET;
    }
    connected_ = false;
}

} // namespace isro::network