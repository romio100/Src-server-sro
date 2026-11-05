#include "download/download_manager.hpp"
namespace isro::server {
DownloadManager::DownloadManager(isro::common::u16 port) : ServiceBase("DownloadManager", port) {}
} // namespace isro::server