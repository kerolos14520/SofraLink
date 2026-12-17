#pragma once

#include <string>

namespace sofralink {

// Case-insensitive check against an embedded list of the most used passwords.
bool isCommonPassword(const std::string& password);

} // namespace sofralink
