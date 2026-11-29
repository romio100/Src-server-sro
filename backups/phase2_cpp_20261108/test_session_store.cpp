// SQL Server integration test for SessionStore and _CertifyTB_User.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "agent/session_store2.hpp"
#include "db/sqlserver.hpp"
#include <cassert>
#include <cstdio>
#include <string>

using namespace isro::server;

int main() {
    isro::db::SqlConfig cfg;
    cfg.server = "tcp:127.0.0.1,54827";
    cfg.driver = "ODBC Driver 17 for SQL Server";
    cfg.database = "SILKROAD_R_ACCOUNT";
    cfg.trusted = true;

    std::string err;
    if (!SessionStore::initialize(cfg, "ISRO_RECONSTRUCTION", "SILKROAD_CERTIFICATION", err)) {
        std::fprintf(stderr, "FAIL: SQL Server initialization: %s\n", err.c_str());
        return 1;
    }

    const int account_jid = 999001;
    const int session_id = 990001;
    isro::db::SqlConfig session_cfg = cfg;
    session_cfg.database = "ISRO_RECONSTRUCTION";
    isro::db::SqlConnection cleanup;
    assert(cleanup.open(session_cfg, err));
    assert(isro::db::exec_direct(cleanup,
        "DELETE FROM dbo.AgentCharacter WHERE account_jid=999001;"
        "DELETE FROM dbo.AgentSession WHERE session_id=990001;", err));

    // 1. Real certification procedure: unknown account must be rejected.
    {
        AccountInfo info;
        bool ok = SessionStore::authenticate("__isro_nonexistent__", "not-a-password", info, err);
        assert(!ok);
        if (err != "unknown account") {
            std::fprintf(stderr, "FAIL: unexpected auth error: %s\n", err.c_str());
            return 1;
        }
        std::printf("PASS: _CertifyTB_User rejects unknown account\n");
    }

    // 2. Session persistence and validation.
    {
        SessionStore::register_session(session_id, account_jid, "tester");
        AgentSession session;
        bool ok = SessionStore::validate_session(session_id, session);
        assert(ok);
        assert(session.account_id == account_jid);
        assert(session.username == "tester");
        assert(session.authenticated);
        std::printf("PASS: session validated from SQL Server\n");
    }

    // 3. Character creation and load.
    std::string name = "TestHero" + std::to_string(account_jid);
    AgentCharacter created;
    int char_id = SessionStore::create_character(account_jid, name, created);
    assert(char_id > 0);
    assert(created.name == name);
    assert(created.hp == 100);
    {
        auto chars = SessionStore::load_characters(account_jid);
        assert(chars.size() == 1);
        assert(chars[0].id == char_id);
        assert(chars[0].name == name);
        std::printf("PASS: character persisted in SQL Server\n");
    }

    // 4. Character update persistence.
    {
        auto chars = SessionStore::load_characters(account_jid);
        chars[0].hp = 321;
        assert(SessionStore::save_characters(account_jid, chars));
        auto reloaded = SessionStore::load_characters(account_jid);
        assert(reloaded.size() == 1);
        assert(reloaded[0].hp == 321);
        std::printf("PASS: character update persisted\n");
    }

    // 5. Invalid session id is rejected.
    {
        AgentSession session;
        assert(!SessionStore::validate_session(987654321, session));
        std::printf("PASS: unknown session rejected\n");
    }

    assert(isro::db::exec_direct(cleanup,
        "DELETE FROM dbo.AgentCharacter WHERE account_jid=999001;"
        "DELETE FROM dbo.AgentSession WHERE session_id=990001;", err));
    cleanup.close();

    std::printf("All SQL Server session store tests PASSED\n");
    return 0;
}
