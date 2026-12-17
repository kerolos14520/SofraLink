#pragma once

#include <optional>
#include <string>

namespace sofralink {

// Accepts Egyptian mobile numbers as people type them (010..., +20 10..., 0020..., Arabic
// digits, spaces or dashes) and returns E.164 (+201XXXXXXXXX), or nullopt if not valid.
std::optional<std::string> normalizeEgyptianMobile(const std::string& input);

// "+20 10•••••123": safe for logs and the audit trail.
std::string maskPhone(const std::string& e164);

} // namespace sofralink
