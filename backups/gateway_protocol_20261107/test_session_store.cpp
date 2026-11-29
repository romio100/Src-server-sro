#include "agent/session_store2.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>

int main() {
    // clean
    std::filesystem::remove("data/sessions.txt");
    std::filesystem::remove("data/characters.txt");

    isro::server::SessionStore::register_session(42, 7, "tester");
    isro::server::AgentSession s;
    bool ok = isro::server::SessionStore::validate_session(42, s);
    assert(ok);
    assert(s.account_id == 7);
    assert(s.username == "tester");

    isro::server::AgentCharacter c;
    int id = isro::server::SessionStore::create_character(7, "Hero", c);
    assert(id == 1);
    assert(c.name == "Hero");

    auto chars = isro::server::SessionStore::load_characters(7);
    assert(chars.size() == 1);
    assert(chars[0].hp == 100);

    std::cout << "test_session_store passed\n";
    return 0;
}