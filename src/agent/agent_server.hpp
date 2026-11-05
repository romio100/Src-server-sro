#pragma once
#include "server/service_base.hpp"
namespace isro::server {
class AgentServer : public ServiceBase {
public:
    AgentServer(isro::common::u16 port);
protected:
    void on_packet(isro::network::Session& session, const isro::protocol::Packet& packet) override;
};
} // namespace isro::server