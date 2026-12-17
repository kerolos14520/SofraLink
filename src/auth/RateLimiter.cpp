#include "sofralink/auth/RateLimiter.hpp"

#include <algorithm>

namespace sofralink {

RateDecision RateLimiter::hit(const std::string& key, int limit, int windowSeconds) {
    const UnixTime now = clock_();
    const UnixTime windowStart = now - now % windowSeconds;
    if (repository_.increment(key, windowStart) <= limit) return {};
    return {false, static_cast<int>(windowStart + windowSeconds - now)};
}

RateDecision RateLimiter::checkLockout(const std::string& key) {
    const UnixTime now = clock_();
    const auto until = repository_.latestWindow("lock:" + key); // the "window" is the unlock time
    if (!until || *until <= now) return {};
    return {false, static_cast<int>(*until - now)};
}

int RateLimiter::recordFailure(const std::string& key) {
    const int failures = repository_.increment("fail:" + key, 0);
    if (failures % kFailuresPerLockout == 0) {
        const int step = std::min(failures / kFailuresPerLockout - 1, 2);
        repository_.increment("lock:" + key, clock_() + std::min(900 << step, 3600));
    }
    return failures;
}

void RateLimiter::reset(const std::string& key) {
    repository_.clear(key);
    repository_.clear("fail:" + key);
    repository_.clear("lock:" + key);
}

} // namespace sofralink
