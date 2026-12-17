#pragma once

#include <string>

#include "sofralink/auth/Clock.hpp"
#include "sofralink/repositories/Repositories.hpp"

namespace sofralink {

struct RateDecision {
    bool allowed = true;
    int retryAfter = 0; // seconds, when not allowed
};

// Fixed-window counters plus a growing lockout after repeated failures.
class RateLimiter {
public:
    static constexpr int kFailuresPerLockout = 5;

    RateLimiter(RateLimitRepository& repository, Clock clock)
        : repository_(repository), clock_(std::move(clock)) {}

    // Counts one use of `key`; denies it above `limit` per `windowSeconds`.
    RateDecision hit(const std::string& key, int limit, int windowSeconds);

    RateDecision checkLockout(const std::string& key);
    // Returns the consecutive failures so far. Every 5th locks the key: 15, 30, then 60 minutes.
    int recordFailure(const std::string& key);
    // Forgets the window counters, failures and lockout of `key`.
    void reset(const std::string& key);

private:
    RateLimitRepository& repository_;
    Clock clock_;
};

} // namespace sofralink
