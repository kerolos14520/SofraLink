#pragma once

#include <string>

#include "sofralink/auth/OtpSender.hpp"
#include "sofralink/auth/RateLimiter.hpp"

namespace sofralink {

enum class OtpStatus { Sent, Verified, InvalidCode, RateLimited, Unavailable };

struct OtpResult {
    OtpStatus status = OtpStatus::Sent;
    int retryAfter = 0;
};

// Phone verification codes: 6 digits, 10 minutes, 5 attempts.
class OtpService {
public:
    static constexpr int kMaxAttempts = 5;
    static constexpr UnixTime kLifetimeSeconds = 10 * 60;

    // `sender` may be null when no SMS driver is available.
    OtpService(OtpRepository& codes, UserRepository& users, RateLimiter& limiter, OtpSender* sender,
               Clock clock)
        : codes_(codes), users_(users), limiter_(limiter), sender_(sender), clock_(std::move(clock)) {}

    bool available() const { return sender_ != nullptr; }
    OtpResult send(const User& user, const ClientInfo& client);
    OtpResult verify(const User& user, const std::string& code);

private:
    OtpRepository& codes_;
    UserRepository& users_;
    RateLimiter& limiter_;
    OtpSender* sender_;
    Clock clock_;
};

} // namespace sofralink
