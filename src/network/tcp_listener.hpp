#pragma once
#include "common/types.hpp"
#include <winsock2.h>

namespace isro::network {

class TcpListener {
public:
    TcpListener();
    ~TcpListener();
    bool start(isro::common::u16 port, std::string& error);
    void stop();
    SOCKET accept_connection(std::string& error);
private:
    SOCKET sock_ = INVALID_SOCKET;
};

} // namespace isro::network
