#include "sofralink/repositories/PgRepositories.hpp"

#include "sofralink/db/Sql.hpp"

namespace sofralink {
namespace {

const char* roleName(Role role) {
    switch (role) {
        case Role::Donor: return "DONOR";
        case Role::Charity: return "CHARITY";
        case Role::Admin: return "ADMIN";
    }
    return "DONOR";
}

Role parseRole(const std::string& name) {
    if (name == "ADMIN") return Role::Admin;
    return name == "CHARITY" ? Role::Charity : Role::Donor;
}

template <typename T>
std::optional<T> nullable(const pqxx::field& field) {
    if (field.is_null()) return std::nullopt;
    return field.as<T>();
}

const std::string kSelectUser =
    "SELECT id, phone, password_hash, role, display_name, locale, theme, "
    "phone_verified_at IS NOT NULL, status = 'SUSPENDED' FROM users WHERE ";

std::optional<User> toUser(const pqxx::result& rows) {
    if (rows.empty()) return std::nullopt;
    const auto row = rows[0];
    User user;
    user.id = row[0].as<std::int64_t>();
    user.phone = row[1].as<std::string>();
    user.passwordHash = row[2].as<std::string>();
    user.role = parseRole(row[3].as<std::string>());
    user.displayName = row[4].as<std::string>();
    user.locale = row[5].as<std::string>();
    user.theme = row[6].as<std::string>();
    user.phoneVerified = row[7].as<bool>();
    user.suspended = row[8].as<bool>();
    return user;
}

} // namespace

// ------------------------------------------------------------------ users
std::optional<std::int64_t> PgUserRepository::create(const User& user,
                                                     const std::optional<DonorProfile>& profile,
                                                     const std::optional<CharityApplication>& application) {
    return database_.withTransaction([&](pqxx::work& tx) -> std::optional<std::int64_t> {
        const auto rows = execSql(
            tx,
            "INSERT INTO users (phone, password_hash, role, display_name, locale, theme, phone_verified_at) "
            "VALUES ($1, $2, $3, $4, $5, $6, CASE WHEN $7::boolean THEN now() END) "
            "ON CONFLICT (phone) DO NOTHING RETURNING id",
            user.phone, user.passwordHash, roleName(user.role), user.displayName, user.locale,
            user.theme, user.phoneVerified);
        if (rows.empty()) return std::nullopt;
        const auto id = rows[0][0].as<std::int64_t>();
        if (profile) {
            execSql(tx,
                    "INSERT INTO donor_profiles (user_id, donor_type, restaurant_name, governorate_id, "
                    "city, address) VALUES ($1, $2, $3, $4, $5, $6)",
                    id, profile->type == DonorType::Restaurant ? "RESTAURANT" : "INDIVIDUAL",
                    profile->restaurantName, profile->governorateId, profile->city, profile->address);
        }
        if (application) {
            execSql(tx,
                    "INSERT INTO charity_applications (user_id, charity_name, website, governorate_id, city) "
                    "VALUES ($1, $2, $3, $4, $5)",
                    id, application->charityName, application->website, application->governorateId,
                    application->city);
        }
        return id;
    });
}

std::optional<User> PgUserRepository::findByPhone(const std::string& phone) {
    return database_.withTransaction(
        [&](pqxx::work& tx) { return toUser(execSql(tx, kSelectUser + "phone = $1", phone)); });
}

std::optional<User> PgUserRepository::findById(std::int64_t id) {
    return database_.withTransaction(
        [&](pqxx::work& tx) { return toUser(execSql(tx, kSelectUser + "id = $1", id)); });
}

std::optional<DonorProfile> PgUserRepository::findDonorProfile(std::int64_t userId) {
    return database_.withTransaction([&](pqxx::work& tx) -> std::optional<DonorProfile> {
        const auto rows = execSql(tx,
                                  "SELECT donor_type, restaurant_name, governorate_id, city, address "
                                  "FROM donor_profiles WHERE user_id = $1",
                                  userId);
        if (rows.empty()) return std::nullopt;
        DonorProfile profile;
        profile.type = rows[0][0].as<std::string>() == "RESTAURANT" ? DonorType::Restaurant
                                                                    : DonorType::Individual;
        profile.restaurantName = nullable<std::string>(rows[0][1]);
        profile.governorateId = nullable<int>(rows[0][2]);
        profile.city = nullable<std::string>(rows[0][3]);
        profile.address = nullable<std::string>(rows[0][4]);
        return profile;
    });
}

void PgUserRepository::setPasswordHash(std::int64_t userId, const std::string& hash) {
    database_.withTransaction([&](pqxx::work& tx) {
        execSql(tx, "UPDATE users SET password_hash = $2, updated_at = now() WHERE id = $1", userId, hash);
    });
}

void PgUserRepository::setLoginState(std::int64_t userId, int failedLogins,
                                     std::optional<UnixTime> lockedUntil) {
    database_.withTransaction([&](pqxx::work& tx) {
        execSql(tx,
                "UPDATE users SET failed_logins = $2, locked_until = to_timestamp($3), updated_at = now() "
                "WHERE id = $1",
                userId, failedLogins, lockedUntil);
    });
}

void PgUserRepository::setPreferences(std::int64_t userId, const std::string& locale,
                                      const std::string& theme) {
    database_.withTransaction([&](pqxx::work& tx) {
        execSql(tx, "UPDATE users SET locale = $2, theme = $3, updated_at = now() WHERE id = $1", userId,
                locale, theme);
    });
}

void PgUserRepository::markPhoneVerified(std::int64_t userId, UnixTime at) {
    database_.withTransaction([&](pqxx::work& tx) {
        execSql(tx,
                "UPDATE users SET phone_verified_at = to_timestamp($2), updated_at = now() WHERE id = $1",
                userId, at);
    });
}

// --------------------------------------------------------------- sessions
std::int64_t PgSessionRepository::create(const Session& session) {
    return database_.withTransaction([&](pqxx::work& tx) {
        const auto rows = execSql(
            tx,
            "INSERT INTO sessions (token_hash, user_id, kind, csrf_token, created_at, last_seen_at, "
            "expires_at, ip, user_agent) VALUES ($1, $2, $3, $4, to_timestamp($5), to_timestamp($6), "
            "to_timestamp($7), $8, $9) RETURNING id",
            session.tokenHash, session.userId,
            session.kind == SessionKind::Auth ? "AUTH" : "PRE_AUTH", session.csrfToken,
            session.createdAt, session.lastSeenAt, session.expiresAt, session.ip, session.userAgent);
        return rows[0][0].as<std::int64_t>();
    });
}

std::optional<Session> PgSessionRepository::findByTokenHash(const std::string& tokenHash) {
    return database_.withTransaction([&](pqxx::work& tx) -> std::optional<Session> {
        const auto rows = execSql(
            tx,
            "SELECT id, user_id, kind, csrf_token, extract(epoch FROM created_at)::bigint, "
            "extract(epoch FROM last_seen_at)::bigint, extract(epoch FROM expires_at)::bigint, ip, "
            "user_agent FROM sessions WHERE token_hash = $1",
            tokenHash);
        if (rows.empty()) return std::nullopt;
        const auto row = rows[0];
        Session session;
        session.id = row[0].as<std::int64_t>();
        session.tokenHash = tokenHash;
        session.userId = nullable<std::int64_t>(row[1]);
        session.kind = row[2].as<std::string>() == "AUTH" ? SessionKind::Auth : SessionKind::PreAuth;
        session.csrfToken = row[3].as<std::string>();
        session.createdAt = row[4].as<UnixTime>();
        session.lastSeenAt = row[5].as<UnixTime>();
        session.expiresAt = row[6].as<UnixTime>();
        session.ip = row[7].as<std::string>();
        session.userAgent = row[8].as<std::string>();
        return session;
    });
}

void PgSessionRepository::touch(std::int64_t id, UnixTime lastSeenAt) {
    database_.withTransaction([&](pqxx::work& tx) {
        execSql(tx, "UPDATE sessions SET last_seen_at = to_timestamp($2) WHERE id = $1", id, lastSeenAt);
    });
}

void PgSessionRepository::remove(std::int64_t id) {
    database_.withTransaction(
        [&](pqxx::work& tx) { execSql(tx, "DELETE FROM sessions WHERE id = $1", id); });
}

void PgSessionRepository::removeExpired(UnixTime now, UnixTime idleBefore) {
    database_.withTransaction([&](pqxx::work& tx) {
        execSql(tx,
                "DELETE FROM sessions WHERE expires_at <= to_timestamp($1) "
                "OR last_seen_at <= to_timestamp($2)",
                now, idleBefore);
    });
}

// -------------------------------------------------------------------- otp
void PgOtpRepository::create(const std::string& phone, const std::string& purpose,
                             const std::string& codeHash, UnixTime expiresAt) {
    database_.withTransaction([&](pqxx::work& tx) {
        execSql(tx,
                "INSERT INTO otp_codes (phone, purpose, code_hash, expires_at) "
                "VALUES ($1, $2, $3, to_timestamp($4))",
                phone, purpose, codeHash, expiresAt);
    });
}

std::optional<OtpRecord> PgOtpRepository::latest(const std::string& phone, const std::string& purpose) {
    return database_.withTransaction([&](pqxx::work& tx) -> std::optional<OtpRecord> {
        const auto rows = execSql(tx,
                                  "SELECT id, code_hash, extract(epoch FROM expires_at)::bigint, attempts, "
                                  "consumed_at IS NOT NULL FROM otp_codes "
                                  "WHERE phone = $1 AND purpose = $2 ORDER BY id DESC LIMIT 1",
                                  phone, purpose);
        if (rows.empty()) return std::nullopt;
        return OtpRecord{rows[0][0].as<std::int64_t>(), rows[0][1].as<std::string>(),
                         rows[0][2].as<UnixTime>(), rows[0][3].as<int>(), rows[0][4].as<bool>()};
    });
}

bool PgOtpRepository::claimAttempt(std::int64_t id, int maxAttempts) {
    return database_.withTransaction([&](pqxx::work& tx) {
        return !execSql(tx,
                        "UPDATE otp_codes SET attempts = attempts + 1 "
                        "WHERE id = $1 AND attempts < $2 AND consumed_at IS NULL RETURNING id",
                        id, maxAttempts)
                    .empty();
    });
}

bool PgOtpRepository::consume(std::int64_t id, UnixTime at) {
    return database_.withTransaction([&](pqxx::work& tx) {
        return !execSql(tx,
                        "UPDATE otp_codes SET consumed_at = to_timestamp($2) "
                        "WHERE id = $1 AND consumed_at IS NULL RETURNING id",
                        id, at)
                    .empty();
    });
}

// ------------------------------------------------------------ rate limits
int PgRateLimitRepository::increment(const std::string& key, UnixTime windowStart) {
    return database_.withTransaction([&](pqxx::work& tx) {
        return execSql(tx,
                       "INSERT INTO rate_limit_buckets AS b (key, window_start, count) "
                       "VALUES ($1, to_timestamp($2), 1) "
                       "ON CONFLICT (key, window_start) DO UPDATE SET count = b.count + 1 RETURNING count",
                       key, windowStart)[0][0]
            .as<int>();
    });
}

std::optional<UnixTime> PgRateLimitRepository::latestWindow(const std::string& key) {
    return database_.withTransaction([&](pqxx::work& tx) {
        return nullable<UnixTime>(execSql(
            tx, "SELECT extract(epoch FROM max(window_start))::bigint FROM rate_limit_buckets WHERE key = $1",
            key)[0][0]);
    });
}

void PgRateLimitRepository::clear(const std::string& key) {
    database_.withTransaction(
        [&](pqxx::work& tx) { execSql(tx, "DELETE FROM rate_limit_buckets WHERE key = $1", key); });
}

// ------------------------------------------------------------------ audit
void PgAuditRepository::record(const AuditEntry& entry) {
    database_.withTransaction([&](pqxx::work& tx) {
        execSql(tx,
                "INSERT INTO audit_log (actor_user_id, action, target_type, target_id, details, ip) "
                "VALUES ($1, $2, $3, $4, $5::jsonb, $6)",
                entry.actorUserId, entry.action, entry.targetType, entry.targetId, entry.detailsJson,
                entry.ip);
    });
}

} // namespace sofralink
