#include "sofralink/auth/OtpService.hpp"

#include "sofralink/security/Tokens.hpp"

namespace sofralink {
namespace {

const std::string kPurpose = "SIGNUP";

std::string hashCode(const std::string& phone, const std::string& code) {
    return sha256Hex(phone + ":" + code);
}

} // namespace

OtpResult OtpService::send(const User& user, const ClientInfo& client) {
    if (sender_ == nullptr) return {OtpStatus::Unavailable, 0};
    auto rate = limiter_.hit("otp:phone:" + user.phone, 3, 60 * 60);
    if (rate.allowed) rate = limiter_.hit("otp:ip:" + client.ip, 10, 24 * 60 * 60);
    if (!rate.allowed) return {OtpStatus::RateLimited, rate.retryAfter};

    const std::string code = randomDigits(6);
    codes_.create(user.phone, kPurpose, hashCode(user.phone, code), clock_() + kLifetimeSeconds);
    sender_->send(user.phone, code);
    return {OtpStatus::Sent, 0};
}

OtpResult OtpService::verify(const User& user, const std::string& code) {
    const auto record = codes_.latest(user.phone, kPurpose);
    if (!record || record->consumed || clock_() >= record->expiresAt ||
        !codes_.claimAttempt(record->id, kMaxAttempts) ||
        !constantTimeEquals(record->codeHash, hashCode(user.phone, code)) ||
        !codes_.consume(record->id, clock_())) {
        return {OtpStatus::InvalidCode, 0};
    }
    users_.markPhoneVerified(user.id, clock_());
    return {OtpStatus::Verified, 0};
}

} // namespace sofralink
