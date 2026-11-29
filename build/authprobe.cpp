#include "agent/session_store2.hpp"
#include "db/sqlserver.hpp"
#include <cstdio>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: authprobe <username> (password on stdin)\n"); return 2; }
    std::string username = argv[1];
    std::string password;
    std::getline(std::cin, password);

    isro::db::SqlConfig cfg;
    cfg.database = "SRO_ACCOUNT";
    std::string error;
    if (!isro::server::SessionStore::initialize(cfg, "SRO_SHARED", error)) {
        std::printf("INIT_FAIL %s\n", error.c_str());
        return 3;
    }
    isro::server::AccountInfo info;
    bool ok = isro::server::SessionStore::authenticate(username, password, info, error);
    if (ok) {
        std::printf("AUTH_OK jid=%d\n", info.jid);
    } else {
        std::printf("AUTH_FAIL %s\n", error.c_str());
    }
    isro::server::SessionStore::shutdown();
    return ok ? 0 : 1;
}
