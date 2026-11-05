#include "agent/agent_server.hpp"
namespace isro::server {
AgentServer::AgentServer(isro::common::u16 port) : ServiceBase("AgentServer", port) {}
} // namespace isro::server