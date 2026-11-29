#pragma once
#include <string>

namespace isro::common {

// Lowercase 32-character MD5 hex digest, as stored in SRO_ACCOUNT.dbo.Account.password_hash.
std::string md5_hex(const std::string& input);

} // namespace isro::common
