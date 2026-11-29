#pragma once
#include "server/service_base.hpp"
#include <string>
namespace isro::server {
class GatewayServer : public ServiceBase {
public:
    // session_flag is sent unconditionally in the A10A success payload and
    // session_notice is appended only when session_flag == 2, matching the
    // original builder. The original's live flag value is not established
    // (it comes from a certifier record outside this project); the
    // constructor-initialised value 0 is the default.
    GatewayServer(isro::common::u16 port, std::string agent_host = "127.0.0.1",
                  isro::common::u16 agent_port = 15780,
                  isro::common::u8 session_flag = 0,
                  std::string session_notice = {});
protected:
    std::string agent_host_;
    isro::common::u16 agent_port_;
    isro::common::u8 session_flag_;
    std::string session_notice_;
    void on_packet(isro::network::Session& session, const isro::protocol::Packet& packet) override;
};
} // namespace isro::server