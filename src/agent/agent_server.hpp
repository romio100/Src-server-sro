#pragma once
#include "server/service_base.hpp"
#include "agent/session_store2.hpp"
#include <map>
#include <vector>

namespace isro::server {
class AgentServer : public ServiceBase {
public:
    AgentServer(isro::common::u16 port);
protected:
    void on_packet(isro::network::Session& session, const isro::protocol::Packet& packet) override;
private:
    std::map<int, AgentSession> sessions_;
    std::map<isro::network::Session*, int> session_ids_;
};
} // namespace isro::server