// Focused tests for the non-blocking send helper: partial sends, would-block
// continuation, and send errors. No socket is created.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "network/send_util.hpp"
#include <cassert>
#include <cstdio>
#include <functional>
#include <vector>

using isro::network::SendStatus;
using isro::network::send_bytes;

int main() {
    std::vector<unsigned char> data(10);
    for (int i = 0; i < 10; ++i) data[(std::size_t)i] = (unsigned char)(0x10 + i);

    // 1. Whole buffer accepted in one call.
    {
        int calls = 0;
        std::size_t sent = 0;
        SendStatus st = send_bytes(data.data(), data.size(), sent,
                                   [&](const unsigned char*, std::size_t len) {
                                       ++calls;
                                       return (int)len;
                                   });
        assert(st == SendStatus::Sent);
        assert(sent == data.size());
        assert(calls == 1);
        std::printf("PASS: complete send\n");
    }

    // 2. Partial sends are continued until the buffer is complete.
    {
        int calls = 0;
        std::size_t sent = 0;
        SendStatus st = send_bytes(data.data(), data.size(), sent,
                                   [&](const unsigned char* p, std::size_t len) {
                                       ++calls;
                                       if (calls == 1) { assert(p[0] == 0x10); return 3; }
                                       if (calls == 2) { assert(p[0] == 0x13); return 5; }
                                       return (int)len;
                                   });
        assert(st == SendStatus::Sent);
        assert(sent == data.size());
        assert(calls == 3);
        std::printf("PASS: partial sends continued to completion\n");
    }

    // 3. Would-block reports the accepted prefix; the caller can resume with
    //    the remainder without losing or duplicating bytes.
    {
        int calls = 0;
        std::size_t sent = 0;
        SendStatus st = send_bytes(data.data(), data.size(), sent,
                                   [&](const unsigned char*, std::size_t) {
                                       ++calls;
                                       return calls == 1 ? 2 : 0;
                                   });
        assert(st == SendStatus::WouldBlock);
        assert(sent == 2);
        std::size_t resumed = 0;
        std::size_t first_byte = 0;
        SendStatus st2 = send_bytes(data.data() + sent, data.size() - sent, resumed,
                                    [&](const unsigned char* p, std::size_t len) {
                                        first_byte = p[0];
                                        return (int)len;
                                    });
        assert(st2 == SendStatus::Sent);
        assert(resumed == data.size() - 2);
        assert(first_byte == 0x12); // first unsent byte, no gap
        std::printf("PASS: would-block prefix resumed without gaps\n");
    }

    // 4. Transport error after a partial accept.
    {
        int calls = 0;
        std::size_t sent = 0;
        SendStatus st = send_bytes(data.data(), data.size(), sent,
                                   [&](const unsigned char*, std::size_t) {
                                       ++calls;
                                       return calls == 1 ? 4 : -1;
                                   });
        assert(st == SendStatus::Error);
        assert(sent == 4);
        assert(calls == 2);
        std::printf("PASS: send error reports bytes accepted before failure\n");
    }

    // 5. Empty buffer is a completed send.
    {
        std::size_t sent = 99;
        SendStatus st = send_bytes(nullptr, 0, sent,
                                   [](const unsigned char*, std::size_t) { return -1; });
        assert(st == SendStatus::Sent);
        assert(sent == 0);
        std::printf("PASS: empty buffer completes immediately\n");
    }

    std::printf("All send-path tests PASSED\n");
    return 0;
}
