#pragma once
#include "server/service_base.hpp"
#include <string>
namespace isro::server {
class GatewayServer : public ServiceBase {
public:
    GatewayServer(isro::common::u16 port, std::string agent_host = "127.0.0.1", isro::common::u16 agent_port = 15780);
protected:
    std::string agent_host_;
    isro::common::u16 agent_port_;
    void on_packet(isro::network::Session& session, const isro::protocol::Packet& packet) override;
};
} // namespace isro::server