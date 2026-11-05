#include "agent/session_store.hpp"
#include "common/types.hpp"
#include <fstream>
#include <sstream>
#include <filesystem>
#include <cstdlib>

namespace isro::server {
namespace fs = std::filesystem;

static const char* SESSIONS_FILE = "data/sessions.txt";
static const char* CHARACTERS_FILE = "data/characters.txt";

static void ensure_data_dir() {
    fs::create_directories("data");
}

bool SessionStore::validate_session(int session_id, AgentSession& out) {
    ensure_data_dir();
    std::ifstream in(SESSIONS_FILE);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        int sid, aid;
        std::string user;
        if (ss >> sid >> aid >> user) {
            if (sid == session_id) {
                out.session_id = sid;
                out.account_id = aid;
                out.username = user;
                out.characters = load_characters(aid);
                out.authenticated = true;
                return true;
            }
        }
    }
    return false;
}

void SessionStore::register_session(int session_id, int account_id, const std::string& username) {
    ensure_data_dir();
    std::ofstream out(SESSIONS_FILE, std::ios::app);
    if (out) {
        out << session_id << " " << account_id << " " << username << "\n";
    }
}

std::vector<AgentCharacter> SessionStore::load_characters(int account_id) {
    ensure_data_dir();
    std::vector<AgentCharacter> result;
    std::ifstream in(CHARACTERS_FILE);
    if (!in) return result;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        int aid;
        AgentCharacter c;
        if (ss >> aid >> c.id >> c.name >> c.level >> c.hp >> c.mp >> c.x >> c.y >> c.z) {
            if (aid == account_id) {
                result.push_back(c);
            }
        }
    }
    return result;
}

bool SessionStore::save_characters(int account_id, const std::vector<AgentCharacter>& chars) {
    ensure_data_dir();
    // rewrite file preserving other accounts
    std::vector<std::string> lines;
    std::ifstream in(CHARACTERS_FILE);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        int aid;
        if (ss >> aid) {
            if (aid == account_id) continue; // skip old entries for this account
        }
        lines.push_back(line);
    }
    std::ofstream out(CHARACTERS_FILE, std::ios::trunc);
    if (!out) return false;
    for (auto& l : lines) out << l << "\n";
    for (auto& c : chars) {
        out << account_id << " " << c.id << " " << c.name << " " << (int)c.level << " " << c.hp << " " << c.mp << " " << c.x << " " << c.y << " " << c.z << "\n";
    }
    return true;
}

int SessionStore::create_character(int account_id, const std::string& name, AgentCharacter& outc) {
    auto chars = load_characters(account_id);
    int new_id = 1;
    for (auto& c : chars) if (c.id >= new_id) new_id = c.id + 1;
    AgentCharacter c;
    c.id = new_id;
    c.name = name;
    c.level = 1;
    c.hp = 100;
    c.mp = 100;
    c.x = 0; c.y = 0; c.z = 0;
    chars.push_back(c);
    save_characters(account_id, chars);
    outc = c;
    return new_id;
}

} // namespace isro::server