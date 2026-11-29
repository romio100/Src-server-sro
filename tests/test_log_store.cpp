// SQL Server integration test for LogStore procedure writes and redaction.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "db/log_store.hpp"
#include "db/sqlserver.hpp"
#include <chrono>
#include <cstdio>
#include <string>

using namespace isro::server;

namespace {
int fail(const char* what, const std::string& detail) {
    std::fprintf(stderr, "FAIL: %s: %s\n", what, detail.c_str());
    return 1;
}

int count_rows(isro::db::SqlConnection& conn, const std::string& sql, std::string& error) {
    isro::db::SqlCommand cmd(conn, sql);
    if (!cmd.execute(error)) return -1;
    if (!cmd.next_row()) return cmd.error() ? -1 : 0;
    return cmd.get_int(1);
}
} // namespace

int main() {
    isro::db::SqlConfig cfg;
    cfg.server = "tcp:127.0.0.1,54827";
    cfg.driver = "ODBC Driver 17 for SQL Server";
    cfg.database = "SRO_SHARED_LOG";
    cfg.trusted = true;

    std::string err;
    if (!LogStore::initialize(cfg, err)) return fail("LogStore::initialize", err);
    if (!LogStore::initialized()) return fail("initialized", "store reports not initialized");

    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string marker = "logtest_" + std::to_string(stamp);

    LogStore::login("LOGIN_SUCCESS", "build692test", 6, 424242, "127.0.0.1", 0, marker);
    LogStore::protocol_event("RX", "gateway", 0x6102, 5,
                             std::vector<unsigned char>{1, 2, 3, 4, 5}, 424242, 6, marker);
    LogStore::protocol_event("RX", "gateway", 0x6102, 0, {}, 424242, 6, marker + "_empty");
    LogStore::error("WARN", "test", marker, marker);
    LogStore::operation("test", marker);

    isro::db::SqlConnection conn;
    if (!conn.open(cfg, err)) return fail("open SRO_SHARED_LOG", err);

    const std::string where = " WHERE detail = N'" + marker + "'";
    int n = count_rows(conn, "SELECT COUNT(*) FROM dbo.LoginAudit" + where, err);
    if (n != 1) return fail("LoginAudit row", "count " + std::to_string(n) + " " + err);
    std::printf("PASS: WriteLoginAudit persisted a row\n");

    n = count_rows(conn, "SELECT COUNT(*) FROM dbo.ProtocolEvent" + where +
                             " AND opcode = 0x6102 AND payload_prefix IS NULL", err);
    if (n != 1) return fail("ProtocolEvent redaction", "count " + std::to_string(n) + " " + err);
    std::printf("PASS: WriteProtocolEvent forced payload_prefix NULL for 0x6102\n");

    n = count_rows(conn, "SELECT COUNT(*) FROM dbo.ProtocolEvent WHERE detail = N'" +
                             marker + "_empty' AND payload_prefix IS NULL", err);
    if (n != 1) return fail("ProtocolEvent empty prefix", "count " + std::to_string(n) + " " + err);
    std::printf("PASS: empty payload prefix binds as NULL\n");

    n = count_rows(conn, "SELECT COUNT(*) FROM dbo.ErrorLog WHERE message = N'" + marker + "'", err);
    if (n != 1) return fail("ErrorLog row", "count " + std::to_string(n) + " " + err);
    std::printf("PASS: WriteError persisted a row\n");

    n = count_rows(conn, "SELECT COUNT(*) FROM dbo.OperationalLog" + where, err);
    if (n != 1) return fail("OperationalLog row", "count " + std::to_string(n) + " " + err);
    std::printf("PASS: WriteOperation persisted a row\n");

    if (!isro::db::exec_direct(conn,
            "DELETE FROM dbo.LoginAudit" + where + ";" +
            "DELETE FROM dbo.ProtocolEvent" + where + ";" +
            "DELETE FROM dbo.ProtocolEvent WHERE detail = N'" + marker + "_empty';" +
            "DELETE FROM dbo.ErrorLog WHERE message = N'" + marker + "';" +
            "DELETE FROM dbo.OperationalLog" + where + ";", err)) {
        return fail("cleanup", err);
    }
    conn.close();

    LogStore::shutdown();
    LogStore::operation("test", "after shutdown must be a no-op");
    std::printf("PASS: writes after shutdown are non-fatal no-ops\n");

    std::printf("All SRO_SHARED_LOG tests PASSED\n");
    return 0;
}
