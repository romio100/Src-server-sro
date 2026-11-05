#include "network/tcp_listener.hpp"
#include <cstring>
#include <string>

namespace isro::network {

TcpListener::TcpListener() {}

TcpListener::~TcpListener() { stop(); }

bool TcpListener::start(isro::common::u16 port, std::string& error) {
    sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock_ == INVALID_SOCKET) { error = "socket failed"; return false; }
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);
    if (bind(sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        error = "bind failed";
        stop();
        return false;
    }
    if (listen(sock_, SOMAXCONN) == SOCKET_ERROR) {
        error = "listen failed";
        stop();
        return false;
    }
    u_long mode = 1;
    ioctlsocket(sock_, FIONBIO, &mode);
    return true;
}

void TcpListener::stop() {
    if (sock_ != INVALID_SOCKET) {
        closesocket(sock_);
        sock_ = INVALID_SOCKET;
    }
}

SOCKET TcpListener::accept_connection(std::string& error) {
    sockaddr_in client{};
    int len = sizeof(client);
    SOCKET s = accept(sock_, reinterpret_cast<sockaddr*>(&client), &len);
    if (s == INVALID_SOCKET) {
        int e = WSAGetLastError();
        if (e == WSAEWOULDBLOCK) return INVALID_SOCKET;
        error = "accept failed: " + std::to_string(e);
        return INVALID_SOCKET;
    }
    u_long mode = 1;
    ioctlsocket(s, FIONBIO, &mode);
    return s;
}

} // namespace isro::network
