#pragma once

#include <cstdint>
#include <string>

namespace sofralink {

std::string randomToken();                 // 256 random bits, base64url
std::string randomDigits(int count);       // uniform decimal code, e.g. for SMS
std::string sha256Hex(const std::string& data);
bool constantTimeEquals(const std::string& a, const std::string& b);

} // namespace sofralink
