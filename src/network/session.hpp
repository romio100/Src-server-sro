#pragma once
#include "common/types.hpp"
#include "protocol/packet.hpp"
#include "security/security.hpp"
#include <winsock2.h>
#include <cstddef>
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
    // Queues security-transformed frames and sends as much as the non-blocking
    // socket accepts, waiting briefly for writability when it would block.
    // Returns true only when every queued byte was accepted by the socket.
    bool flush_outgoing(std::string& error);
    void close();
    bool connected() const { return connected_; }
    std::string peer_ip() const;
    std::size_t total_bytes_sent() const { return total_sent_; }
private:
    bool flush_pending(std::string& error);
    SOCKET sock_;
    isro::security::Security security_;
    bool connected_ = true;
    std::vector<isro::common::u8> pending_out_;
    std::size_t total_sent_ = 0;
};

} // namespace isro::network