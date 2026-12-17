#pragma once

#include <chrono>
#include <functional>

#include "sofralink/auth/Types.hpp"

namespace sofralink {

using Clock = std::function<UnixTime()>; // injected so that tests control time

inline UnixTime systemNow() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace sofralink
