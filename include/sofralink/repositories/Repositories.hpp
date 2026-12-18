// Storage interfaces used by the services. PostgreSQL implementations are in PgRepositories.hpp.
#pragma once

#include <optional>
#include <string>

#include "sofralink/auth/Types.hpp"

namespace sofralink {

class UserRepository {
public:
    virtual ~UserRepository() = default;
    // Inserts the user and what came with the sign-up atomically. Returns nullopt if the phone is
    // already used.
    virtual std::optional<std::int64_t> create(
        const User& user, const std::optional<DonorProfile>& profile,
        const std::optional<CharityApplication>& application = std::nullopt) = 0;
    virtual std::optional<User> findByPhone(const std::string& phone) = 0;
    virtual std::optional<User> findById(std::int64_t id) = 0;
    virtual std::optional<DonorProfile> findDonorProfile(std::int64_t userId) = 0;
    virtual void setPasswordHash(std::int64_t userId, const std::string& hash) = 0;
    virtual void setLoginState(std::int64_t userId, int failedLogins,
                               std::optional<UnixTime> lockedUntil) = 0;
    virtual void setPreferences(std::int64_t userId, const std::string& locale, const std::string& theme) = 0;
    virtual void markPhoneVerified(std::int64_t userId, UnixTime at) = 0;
};

class SessionRepository {
public:
    virtual ~SessionRepository() = default;
    virtual std::int64_t create(const Session& session) = 0;
    virtual std::optional<Session> findByTokenHash(const std::string& tokenHash) = 0;
    virtual void touch(std::int64_t id, UnixTime lastSeenAt) = 0;
    virtual void remove(std::int64_t id) = 0;
    virtual void removeExpired(UnixTime now, UnixTime idleBefore) = 0;
};

class OtpRepository {
public:
    virtual ~OtpRepository() = default;
    virtual void create(const std::string& phone, const std::string& purpose,
                        const std::string& codeHash, UnixTime expiresAt) = 0;
    virtual std::optional<OtpRecord> latest(const std::string& phone, const std::string& purpose) = 0;
    // Atomically counts one attempt; false if the code is used up or consumed.
    virtual bool claimAttempt(std::int64_t id, int maxAttempts) = 0;
    // True only for the first caller.
    virtual bool consume(std::int64_t id, UnixTime at) = 0;
};

// Counters keyed by (key, window start). Used for rate limits and login lockouts.
class RateLimitRepository {
public:
    virtual ~RateLimitRepository() = default;
    virtual int increment(const std::string& key, UnixTime windowStart) = 0; // returns the new count
    virtual std::optional<UnixTime> latestWindow(const std::string& key) = 0;
    virtual void clear(const std::string& key) = 0;
};

class AuditRepository {
public:
    virtual ~AuditRepository() = default;
    virtual void record(const AuditEntry& entry) = 0;
};

} // namespace sofralink
