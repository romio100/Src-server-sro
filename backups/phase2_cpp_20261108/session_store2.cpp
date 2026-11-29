#include "agent/session_store2.hpp"
#include "common/md5.hpp"
#include "common/types.hpp"

#include <mutex>
#include <sstream>

namespace isro::server {

namespace {
std::mutex g_mutex;
std::unique_ptr<isro::db::SqlConnection> g_account_db;
std::unique_ptr<isro::db::SqlConnection> g_session_db;
std::unique_ptr<isro::db::SqlConnection> g_cert_db;
std::string g_last_error = "not initialized";

bool ensure_database(const isro::db::SqlConfig& cfg, const std::string& database, std::string& error) {
    isro::db::SqlConfig master = cfg;
    master.database = "master";
    isro::db::SqlConnection conn;
    if (!conn.open(master, error)) return false;
    // Parameterized identifiers are not allowed in DDL, so quote a validated name.
    if (database.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") !=
        std::string::npos) {
        error = "invalid database name: " + database;
        return false;
    }
    std::string sql = "IF DB_ID('" + database + "') IS NULL CREATE DATABASE [" + database + "]";
    return isro::db::exec_direct(conn, sql, error);
}
} // namespace

bool SessionStore::initialized() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_session_db != nullptr && g_session_db->connected();
}

std::string SessionStore::last_error() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_last_error;
}

bool SessionStore::ensure_schema(std::string& error) {
    const char* statements[] = {
        "IF OBJECT_ID('dbo.AgentSession','U') IS NULL "
        "CREATE TABLE dbo.AgentSession ("
        " session_id INT NOT NULL PRIMARY KEY,"
        " account_jid INT NOT NULL,"
        " username VARCHAR(25) NOT NULL,"
        " created_at DATETIME2 NOT NULL CONSTRAINT DF_AgentSession_created DEFAULT SYSUTCDATETIME(),"
        " expires_at DATETIME2 NOT NULL)",
        "IF OBJECT_ID('dbo.AgentCharacter','U') IS NULL "
        "CREATE TABLE dbo.AgentCharacter ("
        " character_id INT IDENTITY(1,1) NOT NULL PRIMARY KEY,"
        " account_jid INT NOT NULL,"
        " name VARCHAR(32) NOT NULL,"
        " level TINYINT NOT NULL DEFAULT 1,"
        " hp INT NOT NULL DEFAULT 100,"
        " mp INT NOT NULL DEFAULT 100,"
        " x FLOAT NOT NULL DEFAULT 0,"
        " y FLOAT NOT NULL DEFAULT 0,"
        " z FLOAT NOT NULL DEFAULT 0,"
        " CONSTRAINT UQ_AgentCharacter_account_name UNIQUE (account_jid, name))",
        "IF NOT EXISTS (SELECT 1 FROM sys.indexes WHERE name='IX_AgentCharacter_account') "
        "CREATE INDEX IX_AgentCharacter_account ON dbo.AgentCharacter(account_jid)",
        "IF NOT EXISTS (SELECT 1 FROM sys.indexes WHERE name='IX_AgentSession_expires') "
        "CREATE INDEX IX_AgentSession_expires ON dbo.AgentSession(expires_at)"};
    for (const char* sql : statements) {
        if (!isro::db::exec_direct(*g_session_db, sql, error)) return false;
    }
    return true;
}

bool SessionStore::initialize(const isro::db::SqlConfig& account_db, const std::string& session_database,
                              const std::string& certification_database, std::string& error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_account_db.reset();
    g_session_db.reset();
    g_cert_db.reset();

    if (!ensure_database(account_db, session_database, error)) {
        g_last_error = error;
        return false;
    }

    isro::db::SqlConfig session_cfg = account_db;
    session_cfg.database = session_database;
    auto session_db = std::make_unique<isro::db::SqlConnection>();
    if (!session_db->open(session_cfg, error)) {
        g_last_error = error;
        return false;
    }

    auto account = std::make_unique<isro::db::SqlConnection>();
    if (!account->open(account_db, error)) {
        g_last_error = error;
        return false;
    }

    isro::db::SqlConfig cert_cfg = account_db;
    cert_cfg.database = certification_database;
    auto cert = std::make_unique<isro::db::SqlConnection>();
    if (!cert->open(cert_cfg, error)) {
        g_last_error = error;
        return false;
    }

    g_account_db = std::move(account);
    g_session_db = std::move(session_db);
    g_cert_db = std::move(cert);

    if (!ensure_schema(error)) {
        g_last_error = error;
        return false;
    }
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
    isro::db::SqlCommand cmd(*g_account_db, "{CALL dbo._CertifyTB_User(?, ?)}");
    std::string hash = isro::common::md5_hex(password);
    if (!cmd.bind_string(1, username, error) || !cmd.bind_string(2, hash, error) ||
        !cmd.execute(error)) {
        g_last_error = error;
        return false;
    }
    if (!cmd.next_row()) {
        error = cmd.error() ? "certification query failed" : "certification returned no row";
        g_last_error = error;
        return false;
    }
    int code = cmd.get_int(1);
    int jid = cmd.get_int(2);
    if (code != 0) {
        // 1 = wrong password, 2 = unknown user, 3 = blocked user
        error = code == 1 ? "invalid password" : (code == 2 ? "unknown account" : "account blocked");
        g_last_error = error;
        return false;
    }
    out.jid = jid;
    out.username = username;
    return true;
}

bool SessionStore::load_shard(int shard_id, ShardInfo& out, std::string& error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_cert_db || !g_cert_db->connected()) {
        error = "certification database not initialized";
        return false;
    }
    isro::db::SqlCommand cmd(*g_cert_db,
        "SELECT nID, szName, nMaxUser FROM dbo._Shard WHERE nID = ?");
    if (!cmd.bind_int(1, shard_id, error) || !cmd.execute(error)) return false;
    if (!cmd.next_row()) {
        error = "shard not found: " + std::to_string(shard_id);
        return false;
    }
    out.id = cmd.get_int(1);
    out.name = cmd.get_string(2);
    out.max_user = cmd.get_int(3);
    return true;
}

void SessionStore::register_session(int session_id, int account_id, const std::string& username) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_session_db || !g_session_db->connected()) {
        g_last_error = "session database not initialized";
        return;
    }
    isro::db::SqlCommand cmd(*g_session_db,
        "IF EXISTS (SELECT 1 FROM dbo.AgentSession WHERE session_id = ?) "
        "UPDATE dbo.AgentSession SET account_jid = ?, username = ?, "
        " created_at = SYSUTCDATETIME(), expires_at = DATEADD(MINUTE, 10, SYSUTCDATETIME()) "
        "WHERE session_id = ? "
        "ELSE "
        "INSERT INTO dbo.AgentSession (session_id, account_jid, username, expires_at) "
        "VALUES (?, ?, ?, DATEADD(MINUTE, 10, SYSUTCDATETIME()));");
    std::string error;
    if (!cmd.bind_int(1, session_id, error) || !cmd.bind_int(2, account_id, error) ||
        !cmd.bind_string(3, username, error) || !cmd.bind_int(4, session_id, error) ||
        !cmd.bind_int(5, session_id, error) || !cmd.bind_int(6, account_id, error) ||
        !cmd.bind_string(7, username, error) || !cmd.execute(error)) {
        g_last_error = error;
        isro::common::log(isro::common::LogLevel::Error, "SessionStore::register_session: " + error);
    }
}

bool SessionStore::validate_session(int session_id, AgentSession& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_session_db || !g_session_db->connected()) {
        g_last_error = "session database not initialized";
        return false;
    }
    std::string error;
    isro::db::SqlCommand cmd(*g_session_db,
        "SELECT session_id, account_jid, username FROM dbo.AgentSession "
        "WHERE session_id = ? AND expires_at > SYSUTCDATETIME()");
    if (!cmd.bind_int(1, session_id, error) || !cmd.execute(error)) {
        g_last_error = error;
        return false;
    }
    if (!cmd.next_row()) return false;
    out.session_id = cmd.get_int(1);
    out.account_id = cmd.get_int(2);
    out.username = cmd.get_string(3);
    out.characters = load_characters(out.account_id);
    out.authenticated = true;
    return true;
}

std::vector<AgentCharacter> SessionStore::load_characters(int account_id) {
    std::vector<AgentCharacter> result;
    if (!g_session_db || !g_session_db->connected()) return result;
    std::string error;
    isro::db::SqlCommand cmd(*g_session_db,
        "SELECT character_id, name, level, hp, mp, x, y, z FROM dbo.AgentCharacter "
        "WHERE account_jid = ? ORDER BY character_id");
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
        result.push_back(c);
    }
    return result;
}

bool SessionStore::save_characters(int account_id, const std::vector<AgentCharacter>& chars) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_session_db || !g_session_db->connected()) return false;
    std::string error;
    if (!g_session_db->begin(error)) {
        g_last_error = error;
        return false;
    }
    for (const auto& c : chars) {
        isro::db::SqlCommand cmd(*g_session_db,
            "UPDATE dbo.AgentCharacter SET name=?, level=?, hp=?, mp=?, x=?, y=?, z=? "
            "WHERE character_id=? AND account_jid=?");
        if (!cmd.bind_string(1, c.name, error) || !cmd.bind_int(2, c.level, error) ||
            !cmd.bind_int(3, (int)c.hp, error) || !cmd.bind_int(4, (int)c.mp, error) ||
            !cmd.bind_double(5, c.x, error) || !cmd.bind_double(6, c.y, error) ||
            !cmd.bind_double(7, c.z, error) || !cmd.bind_int(8, c.id, error) ||
            !cmd.bind_int(9, account_id, error) || !cmd.execute(error)) {
            g_session_db->rollback(error);
            g_last_error = error;
            return false;
        }
    }
    if (!g_session_db->commit(error)) {
        g_last_error = error;
        return false;
    }
    return true;
}

int SessionStore::create_character(int account_id, const std::string& name, AgentCharacter& outc) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_session_db || !g_session_db->connected()) return 0;
    std::string error;
    isro::db::SqlCommand cmd(*g_session_db,
        "INSERT INTO dbo.AgentCharacter (account_jid, name) "
        "OUTPUT INSERTED.character_id VALUES (?, ?)");
    if (!cmd.bind_int(1, account_id, error) || !cmd.bind_string(2, name, error) ||
        !cmd.execute(error)) {
        g_last_error = error;
        return 0;
    }
    if (!cmd.next_row()) return 0;
    AgentCharacter c;
    c.id = cmd.get_int(1);
    c.name = name;
    c.level = 1;
    c.hp = 100;
    c.mp = 100;
    outc = c;
    return c.id;
}

} // namespace isro::server
