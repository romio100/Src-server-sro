#pragma once
#include "db/sqlserver.hpp"
#include <string>
#include <vector>

namespace isro::server {

// Writes audit/error rows to SRO_SHARED_LOG through stored procedures.
// Every method is non-fatal: a logging failure is reported to stdout and
// never interrupts gameplay or login persistence.
class LogStore {
public:
    static bool initialize(const isro::db::SqlConfig& log_config, std::string& error);
    static void shutdown();
    static bool initialized();
    static std::string last_error();

    static void login(const std::string& event_type, const std::string& username,
                      int account_id, int session_id, const std::string& remote_ip,
                      int result_code, const std::string& detail);
    static void protocol_event(const std::string& direction, const std::string& service,
                               int opcode, int payload_length,
                               const std::vector<unsigned char>& payload_prefix,
                               int session_id, int account_id, const std::string& detail);
    static void error(const std::string& severity, const std::string& source,
                      const std::string& message, const std::string& context);
    static void operation(const std::string& category, const std::string& detail);

private:
    static bool check_versions(isro::db::SqlConnection& conn, std::string& error);
};

} // namespace isro::server
