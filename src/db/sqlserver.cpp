#include "db/sqlserver.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <sql.h>
#include <sqlext.h>

#include <cstring>
#include <sstream>
#include <vector>

namespace isro::db {

static std::string diag_message(SQLSMALLINT handle_type, SQLHANDLE handle) {
    std::string out;
    SQLCHAR state[6] = {0};
    SQLCHAR text[1024] = {0};
    SQLINTEGER native = 0;
    SQLSMALLINT length = 0;
    for (SQLSMALLINT i = 1; i <= 8; ++i) {
        if (SQLGetDiagRecA(handle_type, handle, i, state, &native, text,
                           (SQLSMALLINT)sizeof(text), &length) != SQL_SUCCESS) {
            break;
        }
        out += "[" + std::string(reinterpret_cast<char*>(state)) + "] " +
               std::string(reinterpret_cast<char*>(text));
        if (i < 8) out += " | ";
    }
    return out;
}

std::string build_connection_string(const SqlConfig& config) {
    if (!config.connection_string.empty()) return config.connection_string;
    std::ostringstream ss;
    ss << "DRIVER={" << config.driver << "};SERVER=" << config.server
       << ";DATABASE=" << config.database << ";";
    if (config.trusted) {
        ss << "Trusted_Connection=yes;";
    } else {
        ss << "UID=" << config.user << ";PWD=" << config.password << ";";
    }
    ss << "Encrypt=no;TrustServerCertificate=yes;";
    return ss.str();
}

SqlConnection::SqlConnection() = default;

SqlConnection::~SqlConnection() { close(); }

bool SqlConnection::open(const SqlConfig& config, std::string& error) {
    close();
    SQLHENV env = SQL_NULL_HENV;
    if (SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env) != SQL_SUCCESS) {
        error = "SQLAllocHandle(ENV) failed";
        return false;
    }
    SQLSetEnvAttr(env, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)SQL_OV_ODBC3, 0);
    SQLHDBC dbc = SQL_NULL_HDBC;
    if (SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc) != SQL_SUCCESS) {
        error = "SQLAllocHandle(DBC) failed";
        SQLFreeHandle(SQL_HANDLE_ENV, env);
        return false;
    }
    env_ = env;
    dbc_ = dbc;

    if (config.connect_timeout_seconds > 0) {
        SQLSetConnectAttr(dbc, SQL_ATTR_LOGIN_TIMEOUT,
                          (SQLPOINTER)(SQLULEN)config.connect_timeout_seconds, 0);
    }

    std::string conn = build_connection_string(config);
    SQLCHAR out_conn[1024] = {0};
    SQLSMALLINT out_len = 0;
    SQLRETURN rc = SQLDriverConnectA(dbc, nullptr, (SQLCHAR*)conn.c_str(), SQL_NTS,
                                     out_conn, (SQLSMALLINT)sizeof(out_conn), &out_len,
                                     SQL_DRIVER_NOPROMPT);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        last_error_ = diag_message(SQL_HANDLE_DBC, dbc);
        error = "ODBC connect failed: " + last_error_;
        close();
        return false;
    }
    return true;
}

void SqlConnection::close() {
    if (dbc_ != nullptr) {
        SQLDisconnect((SQLHDBC)dbc_);
        SQLFreeHandle(SQL_HANDLE_DBC, (SQLHDBC)dbc_);
        dbc_ = nullptr;
    }
    if (env_ != nullptr) {
        SQLFreeHandle(SQL_HANDLE_ENV, (SQLHENV)env_);
        env_ = nullptr;
    }
}

bool SqlConnection::connected() const { return dbc_ != nullptr; }

std::string SqlConnection::server_name() const {
    if (dbc_ == nullptr) return {};
    char buf[256] = {0};
    SQLSMALLINT len = 0;
    if (SQLGetInfoA((SQLHDBC)dbc_, SQL_SERVER_NAME, buf, (SQLSMALLINT)sizeof(buf), &len) == SQL_SUCCESS) {
        return std::string(buf, len);
    }
    return {};
}

bool SqlConnection::begin(std::string& error) {
    if (dbc_ == nullptr) { error = "not connected"; return false; }
    if (SQLSetConnectAttr((SQLHDBC)dbc_, SQL_ATTR_AUTOCOMMIT,
                          (SQLPOINTER)SQL_AUTOCOMMIT_OFF, 0) != SQL_SUCCESS) {
        error = "failed to disable autocommit: " + diag_message(SQL_HANDLE_DBC, dbc_);
        return false;
    }
    return true;
}

bool SqlConnection::commit(std::string& error) {
    if (dbc_ == nullptr) { error = "not connected"; return false; }
    SQLRETURN rc = SQLEndTran(SQL_HANDLE_DBC, (SQLHDBC)dbc_, SQL_COMMIT);
    SQLSetConnectAttr((SQLHDBC)dbc_, SQL_ATTR_AUTOCOMMIT,
                      (SQLPOINTER)SQL_AUTOCOMMIT_ON, 0);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        error = "commit failed: " + diag_message(SQL_HANDLE_DBC, dbc_);
        return false;
    }
    return true;
}

bool SqlConnection::rollback(std::string& error) {
    if (dbc_ == nullptr) { error = "not connected"; return false; }
    SQLRETURN rc = SQLEndTran(SQL_HANDLE_DBC, (SQLHDBC)dbc_, SQL_ROLLBACK);
    SQLSetConnectAttr((SQLHDBC)dbc_, SQL_ATTR_AUTOCOMMIT,
                      (SQLPOINTER)SQL_AUTOCOMMIT_ON, 0);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        error = "rollback failed: " + diag_message(SQL_HANDLE_DBC, dbc_);
        return false;
    }
    return true;
}

SqlCommand::SqlCommand(SqlConnection& connection, const std::string& sql)
    : connection_(connection) {
    if (connection_.dbc_ == nullptr) { failed_ = true; error_ = "not connected"; return; }
    SQLHSTMT stmt = SQL_NULL_HSTMT;
    if (SQLAllocHandle(SQL_HANDLE_STMT, (SQLHDBC)connection_.dbc_, &stmt) != SQL_SUCCESS) {
        failed_ = true;
        error_ = "SQLAllocHandle(STMT) failed";
        return;
    }
    stmt_ = stmt;
    SQLRETURN rc = SQLPrepareA((SQLHSTMT)stmt_, (SQLCHAR*)sql.c_str(), SQL_NTS);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        failed_ = true;
        error_ = diag_message(SQL_HANDLE_STMT, stmt_);
        close();
    }
}

SqlCommand::~SqlCommand() { close(); }

void SqlCommand::close() {
    if (stmt_ != nullptr) {
        SQLFreeHandle(SQL_HANDLE_STMT, (SQLHSTMT)stmt_);
        stmt_ = nullptr;
    }
    for (void* p : owned_params_) delete[] static_cast<char*>(p);
    owned_params_.clear();
    string_params_.clear();
    string_lengths_.clear();
    binary_params_.clear();
    binary_lengths_.clear();
}

bool SqlCommand::bind_string(int index, const std::string& value, std::string& error) {
    if (failed_) { error = error_; return false; }
    string_params_.push_back(value);
    string_lengths_.push_back(static_cast<long long>(value.size()));
    const std::string& stored = string_params_.back();
    SQLLEN* length = reinterpret_cast<SQLLEN*>(&string_lengths_.back());
    SQLRETURN rc = SQLBindParameter((SQLHSTMT)stmt_, (SQLUSMALLINT)index, SQL_PARAM_INPUT,
                                    SQL_C_CHAR, SQL_VARCHAR,
                                    (SQLULEN)(stored.size() + 1), 0,
                                    (SQLPOINTER)stored.c_str(),
                                    (SQLLEN)(stored.size() + 1), length);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        failed_ = true;
        error_ = diag_message(SQL_HANDLE_STMT, stmt_);
        error = error_;
        return false;
    }
    return true;
}

bool SqlCommand::bind_int64(int index, long long value, std::string& error) {
    if (failed_) { error = error_; return false; }
    char* raw = new char[16];
    owned_params_.push_back(raw);
    SQLBIGINT* v = (SQLBIGINT*)raw;
    *v = value;
    SQLRETURN rc = SQLBindParameter((SQLHSTMT)stmt_, (SQLUSMALLINT)index, SQL_PARAM_INPUT,
                                    SQL_C_SBIGINT, SQL_BIGINT, 0, 0, v, 0, nullptr);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        failed_ = true;
        error_ = diag_message(SQL_HANDLE_STMT, stmt_);
        error = error_;
        return false;
    }
    return true;
}

bool SqlCommand::bind_binary(int index, const std::vector<unsigned char>& value,
                             std::string& error) {
    if (failed_) { error = error_; return false; }
    if (value.empty()) {
        // The SQL Server ODBC driver rejects a binary parameter with ColumnSize 0 (HY104),
        // so bind SQL NULL with a one-byte dummy buffer and a valid column size.
        char* dummy = new char[1];
        owned_params_.push_back(dummy);
        SQLLEN* indicator = reinterpret_cast<SQLLEN*>(&null_indicator_);
        SQLRETURN rc = SQLBindParameter((SQLHSTMT)stmt_, (SQLUSMALLINT)index, SQL_PARAM_INPUT,
                                        SQL_C_BINARY, SQL_BINARY, 1, 0, dummy, 1, indicator);
        if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
            failed_ = true;
            error_ = diag_message(SQL_HANDLE_STMT, stmt_);
            error = error_;
            return false;
        }
        return true;
    }
    binary_params_.push_back(value);
    binary_lengths_.push_back(static_cast<long long>(value.size()));
    const std::vector<unsigned char>& stored = binary_params_.back();
    SQLLEN* length = reinterpret_cast<SQLLEN*>(&binary_lengths_.back());
    SQLRETURN rc = SQLBindParameter((SQLHSTMT)stmt_, (SQLUSMALLINT)index, SQL_PARAM_INPUT,
                                    SQL_C_BINARY, SQL_BINARY,
                                    (SQLULEN)stored.size(), 0,
                                    (SQLPOINTER)stored.data(),
                                    (SQLLEN)stored.size(), length);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        failed_ = true;
        error_ = diag_message(SQL_HANDLE_STMT, stmt_);
        error = error_;
        return false;
    }
    return true;
}

bool SqlCommand::bind_int(int index, int value, std::string& error) {
    if (failed_) { error = error_; return false; }
    char* raw = new char[16];
    owned_params_.push_back(raw);
    SQLINTEGER* v = (SQLINTEGER*)raw;
    *v = value;
    SQLRETURN rc = SQLBindParameter((SQLHSTMT)stmt_, (SQLUSMALLINT)index, SQL_PARAM_INPUT,
                                    SQL_C_SLONG, SQL_INTEGER, 0, 0, v, 0, nullptr);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        failed_ = true;
        error_ = diag_message(SQL_HANDLE_STMT, stmt_);
        error = error_;
        return false;
    }
    return true;
}

bool SqlCommand::bind_double(int index, double value, std::string& error) {
    if (failed_) { error = error_; return false; }
    char* raw = new char[16];
    owned_params_.push_back(raw);
    SQLDOUBLE* v = (SQLDOUBLE*)raw;
    *v = value;
    SQLRETURN rc = SQLBindParameter((SQLHSTMT)stmt_, (SQLUSMALLINT)index, SQL_PARAM_INPUT,
                                    SQL_C_DOUBLE, SQL_FLOAT, 0, 0, v, 0, nullptr);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        failed_ = true;
        error_ = diag_message(SQL_HANDLE_STMT, stmt_);
        error = error_;
        return false;
    }
    return true;
}

bool SqlCommand::bind_null(int index, std::string& error) {
    if (failed_) { error = error_; return false; }
    SQLLEN* indicator = reinterpret_cast<SQLLEN*>(&null_indicator_);
    SQLRETURN rc = SQLBindParameter((SQLHSTMT)stmt_, (SQLUSMALLINT)index, SQL_PARAM_INPUT,
                                    SQL_C_SLONG, SQL_INTEGER, 0, 0, nullptr, 0, indicator);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        failed_ = true;
        error_ = diag_message(SQL_HANDLE_STMT, stmt_);
        error = error_;
        return false;
    }
    return true;
}

bool SqlCommand::execute(std::string& error) {
    if (failed_) { error = error_; return false; }
    SQLRETURN rc = SQLExecute((SQLHSTMT)stmt_);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO && rc != SQL_NO_DATA) {
        failed_ = true;
        error_ = diag_message(SQL_HANDLE_STMT, stmt_);
        error = error_;
        return false;
    }
    return true;
}

bool SqlCommand::next_row() {
    if (failed_) return false;
    SQLRETURN rc = SQLFetch((SQLHSTMT)stmt_);
    if (rc == SQL_NO_DATA) return false;
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
        failed_ = true;
        error_ = diag_message(SQL_HANDLE_STMT, stmt_);
        return false;
    }
    return true;
}

std::string SqlCommand::get_string(int column) {
    if (failed_) return {};
    std::string out;
    char buf[512];
    SQLLEN indicator = 0;
    while (true) {
        SQLRETURN rc = SQLGetData((SQLHSTMT)stmt_, (SQLUSMALLINT)column, SQL_C_CHAR,
                                  buf, (SQLLEN)sizeof(buf), &indicator);
        if (rc == SQL_NO_DATA) break;
        if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
            failed_ = true;
            error_ = diag_message(SQL_HANDLE_STMT, stmt_);
            return out;
        }
        if (indicator == SQL_NULL_DATA) return out;
        if (indicator == SQL_NO_TOTAL) {
            out.append(buf, strlen(buf));
        } else if (indicator >= (SQLLEN)sizeof(buf)) {
            out.append(buf, sizeof(buf) - 1);
        } else {
            out.append(buf, (size_t)indicator);
        }
        if (rc == SQL_SUCCESS) break;
    }
    return out;
}

int SqlCommand::get_int(int column) {
    if (failed_) return 0;
    SQLINTEGER v = 0;
    SQLLEN indicator = 0;
    SQLRETURN rc = SQLGetData((SQLHSTMT)stmt_, (SQLUSMALLINT)column, SQL_C_SLONG,
                              &v, 0, &indicator);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) return 0;
    if (indicator == SQL_NULL_DATA) return 0;
    return (int)v;
}

double SqlCommand::get_double(int column) {
    if (failed_) return 0.0;
    SQLDOUBLE v = 0.0;
    SQLLEN indicator = 0;
    SQLRETURN rc = SQLGetData((SQLHSTMT)stmt_, (SQLUSMALLINT)column, SQL_C_DOUBLE,
                              &v, 0, &indicator);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) return 0.0;
    if (indicator == SQL_NULL_DATA) return 0.0;
    return v;
}

long long SqlCommand::get_int64(int column) {
    if (failed_) return 0;
    SQLBIGINT v = 0;
    SQLLEN indicator = 0;
    SQLRETURN rc = SQLGetData((SQLHSTMT)stmt_, (SQLUSMALLINT)column, SQL_C_SBIGINT,
                              &v, 0, &indicator);
    if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) return 0;
    if (indicator == SQL_NULL_DATA) return 0;
    return (long long)v;
}

std::vector<unsigned char> SqlCommand::get_binary(int column) {
    std::vector<unsigned char> out;
    if (failed_) return out;
    unsigned char buf[256];
    while (true) {
        SQLLEN indicator = 0;
        SQLRETURN rc = SQLGetData((SQLHSTMT)stmt_, (SQLUSMALLINT)column, SQL_C_BINARY,
                                  buf, (SQLLEN)sizeof(buf), &indicator);
        if (rc == SQL_NO_DATA) break;
        if (rc != SQL_SUCCESS && rc != SQL_SUCCESS_WITH_INFO) {
            failed_ = true;
            error_ = diag_message(SQL_HANDLE_STMT, stmt_);
            return {};
        }
        if (indicator == SQL_NULL_DATA) return {};
        if (indicator == SQL_NO_TOTAL || indicator > (SQLLEN)sizeof(buf)) {
            out.insert(out.end(), buf, buf + sizeof(buf));
        } else {
            out.insert(out.end(), buf, buf + (size_t)indicator);
        }
        if (rc == SQL_SUCCESS) break;
    }
    return out;
}

bool SqlCommand::get_bool(int column) { return get_int(column) != 0; }

bool SqlCommand::is_null(int column) {
    if (failed_) return true;
    char buf[8];
    SQLLEN indicator = 0;
    SQLRETURN rc = SQLGetData((SQLHSTMT)stmt_, (SQLUSMALLINT)column, SQL_C_CHAR,
                              buf, (SQLLEN)sizeof(buf), &indicator);
    if (rc == SQL_NO_DATA) return true;
    return indicator == SQL_NULL_DATA;
}

bool exec_direct(SqlConnection& connection, const std::string& sql, std::string& error) {
    SqlCommand cmd(connection, sql);
    return cmd.execute(error);
}

} // namespace isro::db
