#pragma once
#include "common/types.hpp"
#include <string>

namespace isro::common {

struct ServerConfig {
    u16 gateway_port = 15779;
    u16 agent_port = 15780;
    u16 download_port = 15781;
    u16 game_port = 15782;
    std::string agent_host = "127.0.0.1";
};

bool load_server_config(const std::string& path, ServerConfig& config, std::string& error);

} // namespace isro::common
