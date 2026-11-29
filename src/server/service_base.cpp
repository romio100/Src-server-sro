#include "server/service_base.hpp"
#include "common/types.hpp"
#include <chrono>
#include <fstream>
#include <thread>

namespace isro::server {

ServiceBase::ServiceBase(std::string name, isro::common::u16 port)
    : name_(std::move(name)), port_(port) {}

ServiceBase::~ServiceBase() { stop(); }

bool ServiceBase::start(std::string& error) {
    if (running_.load()) return true;
    if (!listener_.start(port_, error)) return false;
    running_.store(true);
    thread_ = std::thread(&ServiceBase::run_loop, this);
    isro::common::log(isro::common::LogLevel::Info, name_ + " listening on port " + std::to_string(port_));
    return true;
}

void ServiceBase::stop() {
    running_.store(false);
    if (thread_.joinable()) thread_.join();
    listener_.stop();
    for (auto& s : sessions_) s->close();
    sessions_.clear();
    isro::common::log(isro::common::LogLevel::Info, name_ + " stopped");
}

void ServiceBase::run_loop() {
    while (running_.load()) {
        std::string err;
        SOCKET s = listener_.accept_connection(err);
        if (s != INVALID_SOCKET) {
            auto sess = std::make_shared<isro::network::Session>(s);
            sess->initialize_server_security();
            sessions_.push_back(sess);
            isro::common::log(isro::common::LogLevel::Info, name_ + ": new connection");
        }
        for (auto it = sessions_.begin(); it != sessions_.end();) {
            auto& sess = *it;
            if (!sess->connected()) { it = sessions_.erase(it); continue; }
            std::string e;
            if (!sess->receive_once(e)) {
                isro::common::log(isro::common::LogLevel::Warn, name_ + ": receive error: " + e);
                sess->close();
                it = sessions_.erase(it);
                continue;
            }
            isro::protocol::Packet p;
            std::string fe;
            while (sess->has_packet(p, fe)) {
                on_packet(*sess, p);
            }
            std::string se;
            if (!sess->flush_outgoing(se)) {
                isro::common::log(isro::common::LogLevel::Warn,
                                  name_ + ": send error: " + se);
                sess->close();
                it = sessions_.erase(it);
                continue;
            }
            ++it;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void ServiceBase::on_packet(isro::network::Session& session, const isro::protocol::Packet& packet) {
    isro::common::log(isro::common::LogLevel::Debug, name_ + ": packet opcode=" + std::to_string(packet.opcode) + " len=" + std::to_string(packet.payload.size()));
    std::ofstream packet_log("logs/packets.log", std::ios::app);
    if (packet_log) {
        packet_log << name_ << ": opcode=" << packet.opcode << " len=" << packet.payload.size() << std::endl;
        for (std::size_t i = 0; i < packet.payload.size(); ++i) {
            packet_log << std::hex << static_cast<int>(packet.payload[i]) << " ";
        }
        packet_log << std::dec << std::endl;
    }
    // Intentionally no response: protocol handlers are not yet verified.
}

} // namespace isro::server
