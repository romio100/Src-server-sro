#include "db/log_store.hpp"
#include "common/types.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <mutex>

namespace isro::server {

namespace {
std::mutex g_mutex;
std::unique_ptr<isro::db::SqlConnection> g_log_db;
std::string g_last_error = "not initialized";

const char* kLogMigrations[] = {
    "V001__log_schema.sql",
    "V002__log_hardening.sql",
};

void report_failure(const char* operation, const std::string& error) {
    g_last_error = std::string(operation) + ": " + error;
    isro::common::log(isro::common::LogLevel::Warn,
                      std::string("SRO_SHARED_LOG ") + operation + " failed: " + error);
}
} // namespace

bool LogStore::initialized() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_log_db != nullptr && g_log_db->connected();
}

void LogStore::shutdown() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_log_db.reset();
    g_last_error = "shut down";
}

std::string LogStore::last_error() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_last_error;
}

bool LogStore::check_versions(isro::db::SqlConnection& conn, std::string& error) {
    isro::db::SqlCommand cmd(conn, "{CALL dbo.GetSchemaVersion}");
    if (!cmd.execute(error)) return false;
    std::vector<std::string> found;
    while (cmd.next_row()) found.push_back(cmd.get_string(1));
    if (cmd.error()) {
        error = "reading dbo.SchemaVersion failed";
        return false;
    }
    for (const char* name : kLogMigrations) {
        if (std::find(found.begin(), found.end(), name) == found.end()) {
            error = std::string("missing migration ") + name;
            return false;
        }
    }
    return true;
}

bool LogStore::initialize(const isro::db::SqlConfig& log_config, std::string& error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_log_db.reset();
    auto log_db = std::make_unique<isro::db::SqlConnection>();
    if (!log_db->open(log_config, error)) {
        g_last_error = error;
        return false;
    }
    if (!check_versions(*log_db, error)) {
        error = log_config.database + ": " + error;
        g_last_error = error;
        return false;
    }
    g_log_db = std::move(log_db);
    g_last_error.clear();
    return true;
}

void LogStore::login(const std::string& event_type, const std::string& username,
                     int account_id, int session_id, const std::string& remote_ip,
                     int result_code, const std::string& detail) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_log_db || !g_log_db->connected()) return;
    std::string error;
    isro::db::SqlCommand cmd(*g_log_db, "{CALL dbo.WriteLoginAudit(?, ?, ?, ?, ?, ?, ?)}");
    bool ok = cmd.bind_string(1, event_type, error);
    if (ok) ok = username.empty() ? cmd.bind_string(2, std::string(), error)
                                  : cmd.bind_string(2, username, error);
    if (ok) ok = account_id > 0 ? cmd.bind_int(3, account_id, error) : cmd.bind_null(3, error);
    if (ok) ok = session_id > 0 ? cmd.bind_int(4, session_id, error) : cmd.bind_null(4, error);
    if (ok) ok = remote_ip.empty() ? cmd.bind_string(5, std::string(), error)
                                   : cmd.bind_string(5, remote_ip, error);
    if (ok) ok = cmd.bind_int(6, result_code, error);
    if (ok) ok = cmd.bind_string(7, detail, error);
    if (ok) ok = cmd.execute(error);
    if (!ok) report_failure("WriteLoginAudit", error);
}

void LogStore::protocol_event(const std::string& direction, const std::string& service,
                              int opcode, int payload_length,
                              const std::vector<unsigned char>& payload_prefix,
                              int session_id, int account_id, const std::string& detail) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_log_db || !g_log_db->connected()) return;
    std::string error;
    isro::db::SqlCommand cmd(*g_log_db,
        "{CALL dbo.WriteProtocolEvent(?, ?, ?, ?, ?, ?, ?, ?)}");
    bool ok = cmd.bind_string(1, direction, error);
    if (ok) ok = cmd.bind_string(2, service, error);
    if (ok) ok = cmd.bind_int(3, opcode, error);
    if (ok) ok = cmd.bind_int(4, payload_length, error);
    if (ok) {
        ok = payload_prefix.empty() ? cmd.bind_binary(5, std::vector<unsigned char>(), error)
                                    : cmd.bind_binary(5, payload_prefix, error);
    }
    if (ok) ok = session_id > 0 ? cmd.bind_int(6, session_id, error) : cmd.bind_null(6, error);
    if (ok) ok = account_id > 0 ? cmd.bind_int(7, account_id, error) : cmd.bind_null(7, error);
    if (ok) ok = cmd.bind_string(8, detail, error);
    if (ok) ok = cmd.execute(error);
    if (!ok) report_failure("WriteProtocolEvent", error);
}

void LogStore::error(const std::string& severity, const std::string& source,
                     const std::string& message, const std::string& context) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_log_db || !g_log_db->connected()) return;
    std::string error;
    isro::db::SqlCommand cmd(*g_log_db, "{CALL dbo.WriteError(?, ?, ?, ?)}");
    bool ok = cmd.bind_string(1, severity, error);
    if (ok) ok = cmd.bind_string(2, source, error);
    if (ok) ok = cmd.bind_string(3, message, error);
    if (ok) ok = cmd.bind_string(4, context, error);
    if (ok) ok = cmd.execute(error);
    if (!ok) report_failure("WriteError", error);
}

void LogStore::operation(const std::string& category, const std::string& detail) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_log_db || !g_log_db->connected()) return;
    std::string error;
    isro::db::SqlCommand cmd(*g_log_db, "{CALL dbo.WriteOperation(?, ?)}");
    bool ok = cmd.bind_string(1, category, error);
    if (ok) ok = cmd.bind_string(2, detail, error);
    if (ok) ok = cmd.execute(error);
    if (!ok) report_failure("WriteOperation", error);
}

} // namespace isro::server
