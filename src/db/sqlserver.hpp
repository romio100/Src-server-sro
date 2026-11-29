#pragma once
#include <deque>
#include <string>
#include <vector>

namespace isro::db {

// Connection settings for Microsoft SQL Server over the Windows ODBC driver.
// Connection string is built from these fields unless a full override is given.
struct SqlConfig {
    std::string connection_string;
    std::string server = "tcp:127.0.0.1,54827";
    std::string database = "SRO_ACCOUNT";
    std::string driver = "ODBC Driver 17 for SQL Server";
    bool trusted = true;
    std::string user;
    std::string password;
    int connect_timeout_seconds = 5;
};

std::string build_connection_string(const SqlConfig& config);

class SqlConnection;
class SqlCommand;

class SqlConnection {
public:
    SqlConnection();
    ~SqlConnection();
    SqlConnection(const SqlConnection&) = delete;
    SqlConnection& operator=(const SqlConnection&) = delete;

    bool open(const SqlConfig& config, std::string& error);
    void close();
    bool connected() const;
    const std::string& last_error() const { return last_error_; }
    std::string server_name() const;

    bool begin(std::string& error);
    bool commit(std::string& error);
    bool rollback(std::string& error);

private:
    friend class SqlCommand;
    void* env_ = nullptr;
    void* dbc_ = nullptr;
    std::string last_error_;
};

// Prepared statement with typed positional parameters (1-based).
class SqlCommand {
public:
    SqlCommand(SqlConnection& connection, const std::string& sql);
    ~SqlCommand();
    SqlCommand(const SqlCommand&) = delete;
    SqlCommand& operator=(const SqlCommand&) = delete;

    bool bind_string(int index, const std::string& value, std::string& error);
    bool bind_int(int index, int value, std::string& error);
    bool bind_int64(int index, long long value, std::string& error);
    bool bind_double(int index, double value, std::string& error);
    bool bind_binary(int index, const std::vector<unsigned char>& value, std::string& error);
    // Binds SQL NULL to an integer parameter.
    bool bind_null(int index, std::string& error);
    bool execute(std::string& error);
    bool next_row(); // false on SQL_NO_DATA; error() reports failures
    bool error() const { return failed_; }
    std::string get_string(int column);
    int get_int(int column);
    long long get_int64(int column);
    double get_double(int column);
    std::vector<unsigned char> get_binary(int column);
    bool get_bool(int column);
    bool is_null(int column);
    void close();

private:
    SqlConnection& connection_;
    void* stmt_ = nullptr;
    bool failed_ = false;
    std::string error_;
    std::deque<std::string> string_params_;
    std::deque<long long> string_lengths_;
    std::deque<std::vector<unsigned char>> binary_params_;
    std::deque<long long> binary_lengths_;
    long long null_indicator_ = -1; // SQL_NULL_DATA
    std::vector<void*> owned_params_;
};

bool exec_direct(SqlConnection& connection, const std::string& sql, std::string& error);

} // namespace isro::db
