#include "network/session.hpp"
#include "common/types.hpp"
#include <cstring>

namespace isro::network {

Session::Session(SOCKET s) : sock_(s) {}

Session::~Session() { close(); }

void Session::initialize_server_security() {
    security_.generate_security(true, true, false);
    flush_outgoing();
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
    isro::common::log(isro::common::LogLevel::Debug, "TX opcode=" + std::to_string(p.opcode) + " len=" + std::to_string(p.payload.size()));
    security_.send(p);
    flush_outgoing();
    return true;
}

void Session::flush_outgoing() {
    std::string err;
    auto bufs = security_.transfer_outgoing();
    for (auto& b : bufs) {
        send_raw(b, err);
    }
}

bool Session::send_raw(const std::vector<isro::common::u8>& bytes, std::string& error) {
    int sent = 0;
    while (sent < (int)bytes.size()) {
        int n = send(sock_, reinterpret_cast<const char*>(bytes.data() + sent), (int)bytes.size() - sent, 0);
        if (n <= 0) {
            error = "send failed";
            connected_ = false;
            return false;
        }
        sent += n;
    }
    return true;
}

void Session::close() {
    if (sock_ != INVALID_SOCKET) {
        closesocket(sock_);
        sock_ = INVALID_SOCKET;
    }
    connected_ = false;
}

} // namespace isro::network