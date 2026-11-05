#pragma once
#include "server/service_base.hpp"
namespace isro::server {
class DownloadManager : public ServiceBase {
public:
    DownloadManager(isro::common::u16 port);
};
} // namespace isro::server