#include "common/config.hpp"
#include <fstream>
#include <sstream>

namespace isro::common {

bool load_server_config(const std::string& path, ServerConfig& config, std::string& error) {
    std::ifstream in(path);
    if (!in) { error = "cannot open config file"; return false; }
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find(':');
        if (pos == std::string::npos) continue;
        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);
        // trim
        auto trim = [](std::string s) {
            const char* ws = " \t\r\n";
            s.erase(0, s.find_first_not_of(ws));
            s.erase(s.find_last_not_of(ws) + 1);
            return s;
        };
        key = trim(key);
        value = trim(value);
        if (key == "gateway_port") config.gateway_port = static_cast<u16>(std::stoi(value));
        else if (key == "agent_port") config.agent_port = static_cast<u16>(std::stoi(value));
        else if (key == "download_port") config.download_port = static_cast<u16>(std::stoi(value));
        else if (key == "game_port") config.game_port = static_cast<u16>(std::stoi(value));
        else if (key == "agent_host") config.agent_host = value;
        else if (key == "gateway_session_flag") {
            int flag = std::stoi(value);
            if (flag >= 0 && flag <= 255) config.gateway_session_flag = static_cast<u8>(flag);
        }
        else if (key == "gateway_session_notice") config.gateway_session_notice = value;
        else if (key == "sql_server") config.sql_server = value;
        else if (key == "sql_driver") config.sql_driver = value;
        else if (key == "sql_account_db") config.sql_account_db = value;
        else if (key == "sql_shared_db") config.sql_shared_db = value;
        else if (key == "sql_log_db") config.sql_log_db = value;
        else if (key == "sql_trusted") {
            config.sql_trusted = (value == "1" || value == "true" || value == "yes");
        }
        else if (key == "sql_user") config.sql_user = value;
        else if (key == "sql_password") config.sql_password = value;
    }
    return true;
}

} // namespace isro::common
