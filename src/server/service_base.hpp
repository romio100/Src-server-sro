#pragma once
#include "common/types.hpp"
#include "network/tcp_listener.hpp"
#include "network/session.hpp"
#include "protocol/packet.hpp"
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace isro::server {

class ServiceBase {
public:
    ServiceBase(std::string name, isro::common::u16 port);
    virtual ~ServiceBase();

    bool start(std::string& error);
    void stop();
    bool running() const { return running_.load(); }
    const std::string& name() const { return name_; }
    isro::common::u16 port() const { return port_; }

protected:
    virtual void on_packet(isro::network::Session& session, const isro::protocol::Packet& packet);

    void run_loop();
    std::string name_;
    isro::common::u16 port_;
    isro::network::TcpListener listener_;
    std::vector<std::shared_ptr<isro::network::Session>> sessions_;
    std::thread thread_;
    std::atomic<bool> running_{false};
};

} // namespace isro::server
