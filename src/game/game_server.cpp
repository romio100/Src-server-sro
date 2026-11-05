#include "game/game_server.hpp"
namespace isro::server {
GameServer::GameServer(isro::common::u16 port) : ServiceBase("GameServer", port) {}
} // namespace isro::server