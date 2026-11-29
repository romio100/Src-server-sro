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
    // Opaque ROWVERSION used by dbo.SaveCharacter for optimistic concurrency.
    std::vector<unsigned char> row_version;
};

struct AgentSession {
    int session_id = 0;
    int account_id = 0;
    std::string username;
    std::vector<AgentCharacter> characters;
    int selected_character_id = 0;
    std::string state;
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

// SQL-backed session store. Every runtime operation is a stored-procedure
// call; this layer never creates schema, executes DDL, or references a legacy
// database.
class SessionStore {
public:
    // Opens SRO_ACCOUNT and SRO_SHARED and verifies the expected migration
    // ledger rows. The SRO_SHARED_LOG connection is owned by LogStore, which
    // performs the same check for that database.
    static bool initialize(const isro::db::SqlConfig& account_config,
                           const std::string& shared_database, std::string& error);
    static void shutdown();
    static bool initialized();
    static std::string last_error();

    static bool authenticate(const std::string& username, const std::string& password,
                             AccountInfo& out, std::string& error);
    static bool load_shard(int shard_id, ShardInfo& out, std::string& error);

    static bool create_session(int account_id, const std::string& username,
                               const std::string& remote_ip, int& session_id,
                               std::string& error);
    static bool validate_session(int session_id, AgentSession& out);
    static bool close_session(int session_id, bool& closed);

    static bool select_character(int session_id, int character_id, int& result_code);
    static std::vector<AgentCharacter> load_characters(int account_id);
    static bool save_characters(int account_id, const std::vector<AgentCharacter>& chars);
    static int create_character(int account_id, const std::string& name, AgentCharacter& out);

    // Read-only character-name availability check for the account. Calls
    // dbo.LoadCharacters, which returns only non-deleted rows, so the result
    // matches the filtered unique index UQ_AgentCharacter_account_name_active.
    // AgentCharacter.name is case-insensitive under its collation, so the
    // comparison folds ASCII case. Never inserts or updates a character.
    static bool character_name_available(int account_id, const std::string& name,
                                         bool& available, std::string& error);

private:
    static bool check_versions(isro::db::SqlConnection& conn, const std::string& database,
                               const std::vector<std::string>& required, std::string& error);
    static std::vector<AgentCharacter> load_characters_locked(int account_id);
};

} // namespace isro::server
