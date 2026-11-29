#include "protocol/massive_message.hpp"

#include <algorithm>
#include <utility>

namespace isro::protocol {

bool build_massive_message(u16 real_id,
                           const std::vector<u8>& payload,
                           std::size_t max_fragment_data,
                           u8 gather_mode,
                           std::vector<Packet>& out,
                           std::string& error) {
    out.clear();
    error.clear();

    if (gather_mode != kMassiveGatherModeRaw) {
        error = "unsupported gather mode: only raw mode 0 is defined by client evidence";
        return false;
    }
    if (real_id == kMassiveEnvelopeOpcode) {
        error = "real message id must not be the 0x600D envelope opcode";
        return false;
    }
    if (payload.empty()) {
        error = "empty massive payload";
        return false;
    }
    if (max_fragment_data == 0 || max_fragment_data > kMassiveMaxFragmentData) {
        error = "fragment chunk size out of range";
        return false;
    }

    std::size_t fragment_count = payload.size() / max_fragment_data;
    if (payload.size() % max_fragment_data != 0) ++fragment_count;
    if (fragment_count == 0 || fragment_count > kMassiveMaxFragmentCount) {
        error = "fragment count out of range";
        return false;
    }

    Packet first(kMassiveEnvelopeOpcode);
    first.payload.reserve(kMassiveFirstFragmentHeaderSize);
    first.payload.push_back(0x01); // nonzero: first fragment
    first.payload.push_back(static_cast<u8>(fragment_count & 0xFF));
    first.payload.push_back(static_cast<u8>((fragment_count >> 8) & 0xFF));
    first.payload.push_back(static_cast<u8>(real_id & 0xFF));
    first.payload.push_back(static_cast<u8>((real_id >> 8) & 0xFF));
    first.payload.push_back(kMassiveGatherModeRaw);
    out.push_back(std::move(first));

    std::size_t offset = 0;
    while (offset < payload.size()) {
        std::size_t n = std::min(max_fragment_data, payload.size() - offset);
        Packet fragment(kMassiveEnvelopeOpcode);
        fragment.payload.reserve(1 + n);
        fragment.payload.push_back(0x00); // continuation
        fragment.payload.insert(fragment.payload.end(),
                                payload.begin() + static_cast<std::ptrdiff_t>(offset),
                                payload.begin() + static_cast<std::ptrdiff_t>(offset + n));
        out.push_back(std::move(fragment));
        offset += n;
    }

    return true;
}

bool validate_massive_sequence(const std::vector<Packet>& packets, std::string& error) {
    error.clear();

    if (packets.empty()) {
        error = "empty massive sequence";
        return false;
    }

    const Packet& first = packets.front();
    if (first.opcode != kMassiveEnvelopeOpcode) {
        error = "first packet is not a 0x600D envelope";
        return false;
    }
    if (first.payload.size() < kMassiveFirstFragmentHeaderSize) {
        error = "first fragment shorter than 6 bytes";
        return false;
    }
    if (first.payload[0] == 0) {
        error = "first fragment discriminator is zero";
        return false;
    }

    u16 count = static_cast<u16>(first.payload[1] | (first.payload[2] << 8));
    u16 real_id = static_cast<u16>(first.payload[3] | (first.payload[4] << 8));
    u8 mode = first.payload[5];

    if (count == 0) {
        error = "fragment count is zero";
        return false;
    }
    if (real_id == kMassiveEnvelopeOpcode) {
        error = "real message id equals the 0x600D envelope opcode";
        return false;
    }
    if (mode != kMassiveGatherModeRaw) {
        error = "unsupported gather mode";
        return false;
    }
    if (packets.size() - 1 != static_cast<std::size_t>(count)) {
        error = "fragment count does not match sequence length";
        return false;
    }

    for (std::size_t i = 1; i < packets.size(); ++i) {
        const Packet& fragment = packets[i];
        if (fragment.opcode != kMassiveEnvelopeOpcode) {
            error = "continuation packet is not a 0x600D envelope";
            return false;
        }
        if (fragment.payload.empty()) {
            error = "continuation fragment is empty";
            return false;
        }
        if (fragment.payload[0] != 0) {
            error = "continuation discriminator is not zero";
            return false;
        }
    }

    return true;
}

bool build_client_module_ack(std::vector<Packet>& out, std::string& error) {
    // Mode 1 selects the acknowledgement branch in the client handler; the
    // handler then reads a second byte into CClientProcess+0x24D. One byte is
    // not sufficient and would exhaust the fragment list.
    const std::vector<u8> payload = {0x01, 0x01};
    return build_massive_message(kClientModuleAckOpcode,
                                 payload,
                                 kMassiveMaxFragmentData,
                                 kMassiveGatherModeRaw,
                                 out,
                                 error);
}

bool build_launcher_news_ack(std::vector<Packet>& out, std::string& error) {
    // Unchanged payload: one count byte, zero news entries. At 0x0040D5D0 the
    // client reads that byte and skips the per-entry reads when it is zero.
    const std::vector<u8> payload = {0x00};
    return build_massive_message(kLauncherNewsAckOpcode,
                                 payload,
                                 kMassiveMaxFragmentData,
                                 kMassiveGatherModeRaw,
                                 out,
                                 error);
}

} // namespace isro::protocol
