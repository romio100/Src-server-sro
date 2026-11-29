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

    // Microsoft SQL Server (ODBC). Empty strings keep the defaults below.
    std::string sql_server = "tcp:127.0.0.1,54827";
    std::string sql_driver = "ODBC Driver 17 for SQL Server";
    std::string sql_account_db = "SILKROAD_R_ACCOUNT";
    std::string sql_certification_db = "SILKROAD_CERTIFICATION";
    std::string sql_session_db = "ISRO_RECONSTRUCTION";
    bool sql_trusted = true;
    std::string sql_user;
    std::string sql_password;
};

bool load_server_config(const std::string& path, ServerConfig& config, std::string& error);

} // namespace isro::common
