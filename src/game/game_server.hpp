#pragma once
#include "server/service_base.hpp"
namespace isro::server {
class GameServer : public ServiceBase {
public:
    GameServer(isro::common::u16 port);
};
} // namespace isro::server