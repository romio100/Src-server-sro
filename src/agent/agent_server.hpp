#pragma once
#include "server/service_base.hpp"
namespace isro::server {
class AgentServer : public ServiceBase {
public:
    AgentServer(isro::common::u16 port);
};
} // namespace isro::server