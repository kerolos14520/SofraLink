// PostgreSQL implementations. These classes are the only code that writes SQL for accounts.
#pragma once

#include "sofralink/db/Database.hpp"
#include "sofralink/repositories/Repositories.hpp"

namespace sofralink {

class PgUserRepository : public UserRepository {
public:
    explicit PgUserRepository(Database& database) : database_(database) {}
    std::optional<std::int64_t> create(
        const User& user, const std::optional<DonorProfile>& profile,
        const std::optional<CharityApplication>& application = std::nullopt) override;
    std::optional<User> findByPhone(const std::string& phone) override;
    std::optional<User> findById(std::int64_t id) override;
    std::optional<DonorProfile> findDonorProfile(std::int64_t userId) override;
    void setPasswordHash(std::int64_t userId, const std::string& hash) override;
    void setLoginState(std::int64_t userId, int failedLogins,
                       std::optional<UnixTime> lockedUntil) override;
    void setPreferences(std::int64_t userId, const std::string& locale, const std::string& theme) override;
    void markPhoneVerified(std::int64_t userId, UnixTime at) override;

private:
    Database& database_;
};

class PgSessionRepository : public SessionRepository {
public:
    explicit PgSessionRepository(Database& database) : database_(database) {}
    std::int64_t create(const Session& session) override;
    std::optional<Session> findByTokenHash(const std::string& tokenHash) override;
    void touch(std::int64_t id, UnixTime lastSeenAt) override;
    void remove(std::int64_t id) override;
    void removeExpired(UnixTime now, UnixTime idleBefore) override;

private:
    Database& database_;
};

class PgOtpRepository : public OtpRepository {
public:
    explicit PgOtpRepository(Database& database) : database_(database) {}
    void create(const std::string& phone, const std::string& purpose, const std::string& codeHash,
                UnixTime expiresAt) override;
    std::optional<OtpRecord> latest(const std::string& phone, const std::string& purpose) override;
    bool claimAttempt(std::int64_t id, int maxAttempts) override;
    bool consume(std::int64_t id, UnixTime at) override;

private:
    Database& database_;
};

class PgRateLimitRepository : public RateLimitRepository {
public:
    explicit PgRateLimitRepository(Database& database) : database_(database) {}
    int increment(const std::string& key, UnixTime windowStart) override;
    std::optional<UnixTime> latestWindow(const std::string& key) override;
    void clear(const std::string& key) override;

private:
    Database& database_;
};

class PgAuditRepository : public AuditRepository {
public:
    explicit PgAuditRepository(Database& database) : database_(database) {}
    void record(const AuditEntry& entry) override;

private:
    Database& database_;
};

} // namespace sofralink
