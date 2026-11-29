#include "common/types.hpp"
#include "common/config.hpp"
#include "common/types.hpp"
#include "gateway/gateway_server.hpp"
#include "agent/agent_server.hpp"
#include "agent/session_store2.hpp"
#include "download/download_manager.hpp"
#include "game/game_server.hpp"
#include "db/sqlserver.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <atomic>
#include <chrono>
#include <csignal>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "ws2_32.lib")

using namespace isro::common;
using namespace isro::server;

static std::atomic<bool> g_running{true};

static void signal_handler(int) {
    g_running.store(false);
}

int main() {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        log(LogLevel::Error, "WSAStartup failed");
        return 1;
    }

    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    ServerConfig config{};
    std::string err;
    if (!load_server_config("config/server.yaml", config, err)) {
        log(LogLevel::Warn, "Config load failed: " + err + "; using defaults");
    }

    isro::db::SqlConfig sql;
    sql.server = config.sql_server;
    sql.driver = config.sql_driver;
    sql.database = config.sql_account_db;
    sql.trusted = config.sql_trusted;
    sql.user = config.sql_user;
    sql.password = config.sql_password;
    if (!SessionStore::initialize(sql, config.sql_session_db, config.sql_certification_db, err)) {
        log(LogLevel::Error, "SQL Server initialization failed: " + err);
        log(LogLevel::Error, "Login will be rejected until the database is reachable");
    } else {
        log(LogLevel::Info, "SQL Server persistence ready (session db " + config.sql_session_db + ")");
    }

    std::vector<std::unique_ptr<ServiceBase>> services;
    services.push_back(std::make_unique<GatewayServer>(config.gateway_port, config.agent_host, config.agent_port));
    services.push_back(std::make_unique<AgentServer>(config.agent_port));
    services.push_back(std::make_unique<DownloadManager>(config.download_port));
    services.push_back(std::make_unique<GameServer>(config.game_port));

    for (auto& service : services) {
        std::string e;
        if (!service->start(e)) {
            log(LogLevel::Error, service->name() + " failed to start: " + e);
        } else {
            log(LogLevel::Info, service->name() + " started");
        }
    }

    while (g_running.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }

    for (auto& service : services) service->stop();

    WSACleanup();
    log(LogLevel::Info, "Server shutdown complete");
    return 0;
}
