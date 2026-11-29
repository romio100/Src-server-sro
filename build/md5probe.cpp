#include "common/md5.hpp"
#include <cstdio>
#include <string>
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    std::string s = argv[1];
    std::printf("%s\n", isro::common::md5_hex(s).c_str());
    return 0;
}
