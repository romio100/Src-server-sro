#include "agent/session_store2.hpp"
#include "common/md5.hpp"
#include "common/types.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <mutex>

namespace isro::server {

namespace {
std::mutex g_mutex;
std::unique_ptr<isro::db::SqlConnection> g_account_db;
std::unique_ptr<isro::db::SqlConnection> g_shared_db;
std::string g_last_error = "not initialized";

const char* kAccountMigrations[] = {
    "V001__account_schema.sql",
    "V002__account_support.sql",
};

const char* kSharedMigrations[] = {
    "V001__shared_schema.sql",
    "V002__seed_shard.sql",
    "V003__import_schema.sql",
    "V004__media_schema.sql",
    "V005__runtime_state.sql",
    "V006__media_read_procedures.sql",
};

bool read_result_code(isro::db::SqlCommand& cmd, int& code, std::string& error) {
    if (!cmd.next_row()) {
        error = cmd.error() ? "procedure execution failed" : "procedure returned no row";
        return false;
    }
    code = cmd.get_int(1);
    return !cmd.error();
}

// AgentCharacter.name uses SQL_Latin1_General_CP1_CI_AS, so the filtered
// unique index compares names case-insensitively for ASCII. The client sends
// ANSI names; fold ASCII case here to match the database rule. Accents remain
// significant, matching the _AS (accent-sensitive) part of the collation.
bool name_equals_ci(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return true;
}
} // namespace

bool SessionStore::initialized() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_account_db != nullptr && g_account_db->connected() &&
           g_shared_db != nullptr && g_shared_db->connected();
}

void SessionStore::shutdown() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_account_db.reset();
    g_shared_db.reset();
    g_last_error = "shut down";
}

std::string SessionStore::last_error() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_last_error;
}

bool SessionStore::check_versions(isro::db::SqlConnection& conn, const std::string& database,
                                  const std::vector<std::string>& required,
                                  std::string& error) {
    isro::db::SqlCommand cmd(conn, "{CALL dbo.GetSchemaVersion}");
    if (!cmd.execute(error)) {
        error = database + ": dbo.GetSchemaVersion failed: " + error;
        return false;
    }
    std::vector<std::string> found;
    while (cmd.next_row()) {
        found.push_back(cmd.get_string(1));
    }
    if (cmd.error()) {
        error = database + ": reading dbo.SchemaVersion failed";
        return false;
    }
    for (const auto& name : required) {
        if (std::find(found.begin(), found.end(), name) == found.end()) {
            error = database + ": missing migration " + name;
            return false;
        }
    }
    return true;
}

bool SessionStore::initialize(const isro::db::SqlConfig& account_config,
                              const std::string& shared_database, std::string& error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_account_db.reset();
    g_shared_db.reset();

    auto account = std::make_unique<isro::db::SqlConnection>();
    if (!account->open(account_config, error)) {
        g_last_error = error;
        return false;
    }
    if (!check_versions(*account, account_config.database,
                        std::vector<std::string>(std::begin(kAccountMigrations),
                                                 std::end(kAccountMigrations)), error)) {
        g_last_error = error;
        return false;
    }

    isro::db::SqlConfig shared_cfg = account_config;
    shared_cfg.database = shared_database;
    auto shared = std::make_unique<isro::db::SqlConnection>();
    if (!shared->open(shared_cfg, error)) {
        g_last_error = error;
        return false;
    }
    if (!check_versions(*shared, shared_database,
                        std::vector<std::string>(std::begin(kSharedMigrations),
                                                 std::end(kSharedMigrations)), error)) {
        g_last_error = error;
        return false;
    }

    g_account_db = std::move(account);
    g_shared_db = std::move(shared);
    g_last_error.clear();
    return true;
}

bool SessionStore::authenticate(const std::string& username, const std::string& password,
                                AccountInfo& out, std::string& error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_account_db || !g_account_db->connected()) {
        error = "account database not initialized";
        g_last_error = error;
        return false;
    }
    isro::db::SqlCommand cmd(*g_account_db, "{CALL dbo.VerifyAccount(?, ?)}");
    const std::string hash = isro::common::md5_hex(password);
    if (!cmd.bind_string(1, username, error) || !cmd.bind_string(2, hash, error) ||
        !cmd.execute(error)) {
        g_last_error = error;
        return false;
    }

    int code = 0;
    int jid = 0;
    if (!cmd.next_row()) {
        error = cmd.error() ? "account verification failed" : "account verification returned no row";
        g_last_error = error;
        return false;
    }
    code = cmd.get_int(1);
    jid = cmd.get_int(2);
    if (code != 0) {
        error = code == 1 ? "invalid password" : (code == 2 ? "unknown account" : "account blocked");
        g_last_error = error;
        return false;
    }
    out.jid = jid;
    out.username = username;
    g_last_error.clear();
    return true;
}

bool SessionStore::load_shard(int shard_id, ShardInfo& out, std::string& error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_shared_db || !g_shared_db->connected()) {
        error = "shared database not initialized";
        return false;
    }
    isro::db::SqlCommand cmd(*g_shared_db, "{CALL dbo.GetShard(?)}");
    if (!cmd.bind_int(1, shard_id, error) || !cmd.execute(error)) return false;
    if (!cmd.next_row()) {
        error = "shard not found: " + std::to_string(shard_id);
        return false;
    }
    out.id = cmd.get_int(1);
    out.name = cmd.get_string(2);
    out.max_user = cmd.get_int(3);
    return !cmd.error();
}

bool SessionStore::create_session(int account_id, const std::string& username,
                                  const std::string& remote_ip, int& session_id,
                                  std::string& error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_shared_db || !g_shared_db->connected()) {
        error = "shared database not initialized";
        g_last_error = error;
        return false;
    }
    isro::db::SqlCommand cmd(*g_shared_db, "{CALL dbo.CreateSession(?, ?, ?, ?)}");
    if (!cmd.bind_int(1, account_id, error) ||
        !cmd.bind_string(2, username, error) ||
        !cmd.bind_string(3, remote_ip, error) ||
        !cmd.bind_int(4, 10, error) ||
        !cmd.execute(error)) {
        g_last_error = error;
        return false;
    }
    if (!cmd.next_row()) {
        error = cmd.error() ? "session creation failed" : "session creation returned no row";
        g_last_error = error;
        return false;
    }
    session_id = cmd.get_int(1);
    if (cmd.error() || session_id <= 0) {
        error = "session creation returned an invalid id";
        g_last_error = error;
        return false;
    }
    g_last_error.clear();
    return true;
}

bool SessionStore::validate_session(int session_id, AgentSession& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_shared_db || !g_shared_db->connected()) {
        g_last_error = "shared database not initialized";
        return false;
    }
    std::string error;
    isro::db::SqlCommand cmd(*g_shared_db, "{CALL dbo.ValidateSession(?)}");
    if (!cmd.bind_int(1, session_id, error) || !cmd.execute(error)) {
        g_last_error = error;
        return false;
    }
    if (!cmd.next_row()) {
        g_last_error = cmd.error() ? "session validation failed"
                                   : "session not found or expired";
        return false;
    }
    out.session_id = cmd.get_int(1);
    out.account_id = cmd.get_int(2);
    out.username = cmd.get_string(3);
    out.selected_character_id = cmd.get_int(4);
    out.state = cmd.get_string(5);
    // Release the open result before the next command: one active result per non-MARS connection.
    cmd.close();
    out.characters = load_characters_locked(out.account_id);
    out.authenticated = true;
    g_last_error.clear();
    return true;
}

bool SessionStore::close_session(int session_id, bool& closed) {
    std::lock_guard<std::mutex> lock(g_mutex);
    closed = false;
    if (!g_shared_db || !g_shared_db->connected()) {
        g_last_error = "shared database not initialized";
        return false;
    }
    std::string error;
    isro::db::SqlCommand cmd(*g_shared_db, "{CALL dbo.CloseSession(?, ?)}");
    if (!cmd.bind_int(1, session_id, error) || !cmd.bind_string(2, "logout", error) ||
        !cmd.execute(error)) {
        g_last_error = error;
        return false;
    }
    if (!cmd.next_row()) {
        g_last_error = cmd.error() ? "session close failed" : "session close returned no row";
        return false;
    }
    closed = cmd.get_bool(1);
    g_last_error.clear();
    return true;
}

bool SessionStore::select_character(int session_id, int character_id, int& result_code) {
    std::lock_guard<std::mutex> lock(g_mutex);
    result_code = 1;
    if (!g_shared_db || !g_shared_db->connected()) {
        g_last_error = "shared database not initialized";
        return false;
    }
    std::string error;
    isro::db::SqlCommand cmd(*g_shared_db, "{CALL dbo.SelectCharacter(?, ?)}");
    if (!cmd.bind_int(1, session_id, error) || !cmd.bind_int(2, character_id, error) ||
        !cmd.execute(error)) {
        g_last_error = error;
        return false;
    }
    if (!cmd.next_row()) {
        g_last_error = cmd.error() ? "character selection failed"
                                   : "character selection returned no row";
        return false;
    }
    result_code = cmd.get_int(1);
    g_last_error.clear();
    return true;
}

std::vector<AgentCharacter> SessionStore::load_characters(int account_id) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return load_characters_locked(account_id);
}

std::vector<AgentCharacter> SessionStore::load_characters_locked(int account_id) {
    std::vector<AgentCharacter> result;
    if (!g_shared_db || !g_shared_db->connected()) return result;
    std::string error;
    isro::db::SqlCommand cmd(*g_shared_db, "{CALL dbo.LoadCharacters(?)}");
    if (!cmd.bind_int(1, account_id, error) || !cmd.execute(error)) {
        g_last_error = error;
        return result;
    }
    while (cmd.next_row()) {
        AgentCharacter c;
        c.id = cmd.get_int(1);
        c.name = cmd.get_string(2);
        c.level = (isro::common::u8)cmd.get_int(3);
        c.hp = (isro::common::u32)cmd.get_int(4);
        c.mp = (isro::common::u32)cmd.get_int(5);
        c.x = (float)cmd.get_double(6);
        c.y = (float)cmd.get_double(7);
        c.z = (float)cmd.get_double(8);
        c.row_version = cmd.get_binary(13);
        result.push_back(c);
    }
    if (cmd.error()) {
        g_last_error = "character load failed";
        return {};
    }
    return result;
}

bool SessionStore::save_characters(int account_id, const std::vector<AgentCharacter>& chars) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_shared_db || !g_shared_db->connected()) {
        g_last_error = "shared database not initialized";
        return false;
    }
    std::string error;
    if (!g_shared_db->begin(error)) {
        g_last_error = error;
        return false;
    }
    for (const auto& c : chars) {
        if (c.row_version.size() != 8) {
            g_shared_db->rollback(error);
            g_last_error = "character " + std::to_string(c.id) + " has no row_version";
            return false;
        }
        isro::db::SqlCommand cmd(*g_shared_db, "{CALL dbo.SaveCharacter(?, ?, ?, ?, ?, ?, ?, ?, ?, ?)}");
        if (!cmd.bind_int(1, c.id, error) ||
            !cmd.bind_int(2, account_id, error) ||
            !cmd.bind_string(3, c.name, error) ||
            !cmd.bind_int(4, c.level, error) ||
            !cmd.bind_int(5, (int)c.hp, error) ||
            !cmd.bind_int(6, (int)c.mp, error) ||
            !cmd.bind_double(7, c.x, error) ||
            !cmd.bind_double(8, c.y, error) ||
            !cmd.bind_double(9, c.z, error) ||
            !cmd.bind_binary(10, c.row_version, error) ||
            !cmd.execute(error)) {
            g_shared_db->rollback(error);
            g_last_error = error;
            return false;
        }
        int code = 0;
        if (!read_result_code(cmd, code, error)) {
            g_shared_db->rollback(error);
            g_last_error = error;
            return false;
        }
        if (code != 0) {
            g_shared_db->rollback(error);
            g_last_error = code == 1 ? "character not found for the account"
                                     : "character was modified by another session";
            return false;
        }
    }
    if (!g_shared_db->commit(error)) {
        g_last_error = error;
        return false;
    }
    g_last_error.clear();
    return true;
}

int SessionStore::create_character(int account_id, const std::string& name, AgentCharacter& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_shared_db || !g_shared_db->connected()) {
        g_last_error = "shared database not initialized";
        return 0;
    }
    std::string error;
    isro::db::SqlCommand cmd(*g_shared_db, "{CALL dbo.CreateCharacter(?, ?)}");
    if (!cmd.bind_int(1, account_id, error) || !cmd.bind_string(2, name, error) ||
        !cmd.execute(error)) {
        g_last_error = error;
        return 0;
    }
    if (!cmd.next_row()) {
        g_last_error = cmd.error() ? "character creation failed"
                                   : "character creation returned no row";
        return 0;
    }
    const int id = cmd.get_int(1);
    if (id <= 0) {
        g_last_error = "character creation returned an invalid id";
        return 0;
    }
    out = AgentCharacter{};
    out.id = id;
    out.name = name;
    g_last_error.clear();
    return id;
}

bool SessionStore::character_name_available(int account_id, const std::string& name,
                                            bool& available, std::string& error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    available = false;
    if (!g_shared_db || !g_shared_db->connected()) {
        error = "shared database not initialized";
        g_last_error = error;
        return false;
    }
    // Read-only: dbo.LoadCharacters returns only non-deleted rows, matching
    // UQ_AgentCharacter_account_name_active. Nothing is inserted or updated.
    isro::db::SqlCommand cmd(*g_shared_db, "{CALL dbo.LoadCharacters(?)}");
    if (!cmd.bind_int(1, account_id, error) || !cmd.execute(error)) {
        g_last_error = error;
        return false;
    }
    available = true;
    while (cmd.next_row()) {
        if (name_equals_ci(cmd.get_string(2), name)) {
            available = false;
            break;
        }
    }
    if (cmd.error()) {
        error = "character name availability query failed";
        g_last_error = error;
        available = false;
        return false;
    }
    g_last_error.clear();
    return true;
}

} // namespace isro::server
