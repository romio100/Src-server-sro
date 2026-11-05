#pragma once
#include "common/types.hpp"
#include "protocol/packet.hpp"
#include "security/security.hpp"
#include <winsock2.h>
#include <vector>
#include <string>

namespace isro::network {

class Session {
public:
    Session(SOCKET s);
    ~Session();
    SOCKET socket() const { return sock_; }
    void initialize_server_security();
    bool receive_once(std::string& error);
    bool send_packet(const isro::protocol::Packet& p, std::string& error);
    bool has_packet(isro::protocol::Packet& out, std::string& error);
    void flush_outgoing();
    void close();
    bool connected() const { return connected_; }
private:
    SOCKET sock_;
    isro::security::Security security_;
    bool connected_ = true;
    bool send_raw(const std::vector<isro::common::u8>& bytes, std::string& error);
};

} // namespace isro::network