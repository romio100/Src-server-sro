#pragma once
#include "common/types.hpp"
#include "db/sqlserver.hpp"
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

struct AccountInfo {
    int jid = 0;
    std::string username;
};

struct ShardInfo {
    int id = 0;
    std::string name;
    int max_user = 0;
};

class SessionStore {
public:
    // Creates the reconstruction database/tables if missing and keeps the
    // account/certification connection settings for later calls.
    static bool initialize(const isro::db::SqlConfig& account_db, const std::string& session_database,
                           const std::string& certification_database, std::string& error);
    static bool initialized();
    static std::string last_error();

    // Validates against SILKROAD_R_ACCOUNT.dbo._CertifyTB_User with the MD5
    // digest of the password, matching the stored 32-char lowercase hashes.
    static bool authenticate(const std::string& username, const std::string& password,
                             AccountInfo& out, std::string& error);
    static bool load_shard(int shard_id, ShardInfo& out, std::string& error);

    static bool validate_session(int session_id, AgentSession& out);
    static void register_session(int session_id, int account_id, const std::string& username);
    static std::vector<AgentCharacter> load_characters(int account_id);
    static bool save_characters(int account_id, const std::vector<AgentCharacter>& chars);
    static int create_character(int account_id, const std::string& name, AgentCharacter& outc);

private:
    static bool ensure_schema(std::string& error);
};

} // namespace isro::server
