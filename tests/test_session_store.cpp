// SQL Server integration test for the stored-procedure backed SessionStore.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "agent/session_store2.hpp"
#include "common/md5.hpp"
#include "db/sqlserver.hpp"
#include <cassert>
#include <cstdio>
#include <string>

using namespace isro::server;

namespace {
int fail(const char* what, const std::string& detail) {
    std::fprintf(stderr, "FAIL: %s: %s\n", what, detail.c_str());
    return 1;
}
} // namespace

int main() {
    isro::db::SqlConfig cfg;
    cfg.server = "tcp:127.0.0.1,54827";
    cfg.driver = "ODBC Driver 17 for SQL Server";
    cfg.database = "SRO_ACCOUNT";
    cfg.trusted = true;

    std::string err;
    if (!SessionStore::initialize(cfg, "SRO_SHARED", err)) {
        return fail("SessionStore::initialize", err);
    }

    // The genuine Build 692 test account; created through the account
    // procedure when the database is fresh.
    const std::string username = "build692test";
    const std::string password = "Test692!";
    const std::string hash = isro::common::md5_hex(password);

    isro::db::SqlConnection account_conn;
    if (!account_conn.open(cfg, err)) return fail("open SRO_ACCOUNT", err);
    const std::string ensure_account =
        "IF NOT EXISTS (SELECT 1 FROM dbo.Account WHERE username = '" + username + "') "
        "EXEC dbo.CreateAccount @username = '" + username + "', "
        "@password_hash = '" + hash + "', @status = 0;";
    if (!isro::db::exec_direct(account_conn, ensure_account, err)) {
        return fail("ensure test account", err);
    }

    AccountInfo account;
    if (!SessionStore::authenticate(username, password, account, err)) {
        return fail("authenticate", err);
    }
    assert(account.jid > 0);
    assert(account.username == username);
    std::printf("PASS: VerifyAccount accepts %s (jid %d)\n", username.c_str(), account.jid);

    {
        AccountInfo rejected;
        if (SessionStore::authenticate("__isro_nonexistent__", "not-a-password", rejected, err)) {
            return fail("unknown account accepted", "unexpected success");
        }
        if (err != "unknown account") return fail("unknown account error", err);
        std::printf("PASS: VerifyAccount rejects unknown account\n");
    }

    {
        ShardInfo shard;
        if (!SessionStore::load_shard(323, shard, err)) return fail("GetShard", err);
        assert(shard.id == 323);
        assert(shard.name == "Palmyra");
        assert(shard.max_user == 1000);
        std::printf("PASS: GetShard returns 323/Palmyra/1000\n");
    }

    int session_id = 0;
    if (!SessionStore::create_session(account.jid, account.username, "127.0.0.1",
                                      session_id, err)) {
        return fail("CreateSession", err);
    }
    assert(session_id > 0);
    std::printf("PASS: CreateSession returned SQL session id %d\n", session_id);

    {
        AgentSession session;
        if (!SessionStore::validate_session(session_id, session)) {
            return fail("ValidateSession", SessionStore::last_error());
        }
        assert(session.account_id == account.jid);
        assert(session.username == username);
        assert(session.state == "active");
        assert(session.authenticated);
        std::printf("PASS: ValidateSession returned active session (%zu characters)\n",
                    session.characters.size());
    }

    {
        int code = 0;
        if (!SessionStore::select_character(session_id, 987654321, code)) {
            return fail("SelectCharacter", SessionStore::last_error());
        }
        assert(code == 2); // not a character of this account
        std::printf("PASS: SelectCharacter rejects foreign character (code 2)\n");
    }

    {
        bool closed = false;
        if (!SessionStore::close_session(session_id, closed)) {
            return fail("CloseSession", SessionStore::last_error());
        }
        assert(closed);
        AgentSession session;
        assert(!SessionStore::validate_session(session_id, session));
        std::printf("PASS: CloseSession closed the session and validation now fails\n");
    }

    {
        AgentSession session;
        assert(!SessionStore::validate_session(987654321, session));
        std::printf("PASS: unknown session id rejected\n");
    }

    {
        isro::db::SqlConfig shared_cfg = cfg;
        shared_cfg.database = "SRO_SHARED";
        isro::db::SqlConnection cleanup;
        if (!cleanup.open(shared_cfg, err)) return fail("open SRO_SHARED", err);
        if (!isro::db::exec_direct(cleanup,
                "DELETE FROM dbo.AgentSession WHERE session_id = " +
                    std::to_string(session_id) + ";", err)) {
            return fail("session cleanup", err);
        }
        cleanup.close();
    }

    SessionStore::shutdown();
    std::printf("All SQL Server session store tests PASSED\n");
    return 0;
}
