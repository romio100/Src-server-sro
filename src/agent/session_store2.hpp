#pragma once
#include "common/types.hpp"
#include <string>
#include <vector>

namespace isro::server {
using isro::common::u8;
using isro::common::u32;

struct AgentCharacter {
    int id = 0;
    std::string name;
    isro::common::u8 level = 1;
    isro::common::u32 hp = 100;
    isro::common::u32 mp = 100;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct AgentSession {
    int session_id = 0;
    int account_id = 0;
    std::string username;
    std::vector<AgentCharacter> characters;
    int selected_character_id = 0;
    bool authenticated = false;
};

class SessionStore {
public:
    static bool validate_session(int session_id, AgentSession& out);
    static std::vector<AgentCharacter> load_characters(int account_id);
    static bool save_characters(int account_id, const std::vector<AgentCharacter>& chars);
    static int create_character(int account_id, const std::string& name, AgentCharacter& out);
    static void register_session(int session_id, int account_id, const std::string& username);
};

} // namespace isro::server