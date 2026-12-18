#include <cassert>
#include <string>

#include "TestDb.hpp"
#include "sofralink/db/MigrationRunner.hpp"
#include "sofralink/db/Sql.hpp"
#include "sofralink/repositories/PgRepositories.hpp"

using namespace sofralink;

int main() {
    const test::TempSchema schema;
    Database database(schema.url(), 2, schema.name());
    runMigrations(database, std::string(SOFRALINK_SOURCE_DIR) + "/db/migrations");

    // Users and donor profiles.
    PgUserRepository users(database);
    User user;
    user.phone = "+201012345678";
    user.passwordHash = "hash";
    user.displayName = "مطعم' ); DROP TABLE users; --"; // stored literally, never executed
    DonorProfile profile;
    profile.type = DonorType::Restaurant;
    profile.restaurantName = "Koshary";
    profile.address = "12 Street";
    profile.governorateId = 1;
    const auto id = users.create(user, profile);
    assert(id && !users.create(user, profile)); // duplicate phone
    const auto found = users.findByPhone(user.phone);
    assert(found && found->id == *id && found->displayName == user.displayName);
    assert(found->role == Role::Donor && !found->phoneVerified && !found->suspended);
    assert(users.findById(*id) && !users.findById(*id + 100));
    const auto stored = users.findDonorProfile(*id);
    assert(stored && stored->type == DonorType::Restaurant && stored->restaurantName == "Koshary");
    assert(stored->governorateId == 1 && !stored->city);

    // The user and profile are inserted together or not at all.
    User second = user;
    second.phone = "+201112345678";
    DonorProfile broken = profile;
    broken.governorateId = 99;
    bool threw = false;
    try {
        users.create(second, broken);
    } catch (const pqxx::sql_error&) {
        threw = true;
    }
    assert(threw && !users.findByPhone(second.phone));

    User charityUser = user;
    charityUser.phone = "+201212345678";
    charityUser.role = Role::Charity;
    assert(users.create(charityUser, std::nullopt, CharityApplication{"N", "https://a.org", 2, "Dokki"}));

    users.setPreferences(*id, "en", "dark");
    assert(users.findById(*id)->locale == "en" && users.findById(*id)->theme == "dark");
    users.setPasswordHash(*id, "new-hash");
    users.setLoginState(*id, 5, 2000000000);
    users.setLoginState(*id, 0, std::nullopt);
    users.markPhoneVerified(*id, 1700000000);
    assert(users.findById(*id)->passwordHash == "new-hash" && users.findById(*id)->phoneVerified);

    // Sessions.
    PgSessionRepository sessions(database);
    Session session;
    session.tokenHash = "th1";
    session.csrfToken = "csrf";
    session.createdAt = session.lastSeenAt = 1000;
    session.expiresAt = 5000;
    sessions.create(session);
    session.tokenHash = "th2";
    session.userId = *id;
    session.kind = SessionKind::Auth;
    const auto authId = sessions.create(session);
    auto loaded = sessions.findByTokenHash("th2");
    assert(loaded && loaded->userId == *id && loaded->kind == SessionKind::Auth);
    assert(loaded->createdAt == 1000 && loaded->expiresAt == 5000 && loaded->csrfToken == "csrf");
    sessions.touch(authId, 3000);
    sessions.removeExpired(2000, 2000); // drops the idle PRE_AUTH one only
    assert(!sessions.findByTokenHash("th1") && sessions.findByTokenHash("th2")->lastSeenAt == 3000);
    sessions.remove(authId);
    assert(!sessions.findByTokenHash("th2"));

    // OTP codes.
    PgOtpRepository otps(database);
    assert(!otps.latest(user.phone, "SIGNUP"));
    otps.create(user.phone, "SIGNUP", "old", 2000);
    otps.create(user.phone, "SIGNUP", "new", 2000);
    const auto code = otps.latest(user.phone, "SIGNUP");
    assert(code && code->codeHash == "new" && code->attempts == 0 && !code->consumed);
    assert(otps.claimAttempt(code->id, 2) && otps.claimAttempt(code->id, 2));
    assert(!otps.claimAttempt(code->id, 2));
    assert(otps.consume(code->id, 1500) && !otps.consume(code->id, 1500));

    // Rate limit counters.
    PgRateLimitRepository limits(database);
    assert(!limits.latestWindow("k"));
    assert(limits.increment("k", 900) == 1 && limits.increment("k", 900) == 2);
    assert(limits.increment("k", 1800) == 1 && limits.latestWindow("k") == 1800);
    limits.clear("k");
    assert(!limits.latestWindow("k"));

    // Audit log.
    PgAuditRepository audit(database);
    audit.record({*id, "LOGIN_FAILED", "phone", "+20 10•••••678", "{\"reason\":\"password\"}", "127.0.0.1"});
    assert(database.withTransaction([](pqxx::work& tx) {
        return tx.query_value<std::string>("SELECT details->>'reason' FROM audit_log");
    }) == "password");
    return 0;
}
