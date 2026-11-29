// MD5 test vectors for the certification password digest.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "common/md5.hpp"
#include <cassert>
#include <cstdio>

int main() {
    assert(isro::common::md5_hex("") == "d41d8cd98f00b204e9800998ecf8427e");
    assert(isro::common::md5_hex("abc") == "900150983cd24fb0d6963f7d28e17f72");
    assert(isro::common::md5_hex("The quick brown fox jumps over the lazy dog") ==
           "9e107d9d372bb6826bd81d3542a419d6");
    std::printf("All MD5 tests PASSED\n");
    return 0;
}
