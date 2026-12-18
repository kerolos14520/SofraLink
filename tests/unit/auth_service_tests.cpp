#include <cassert>
#include <string>

#include "Fakes.hpp"
#include "sofralink/auth/AuthService.hpp"
#include "sofralink/auth/OtpService.hpp"
#include "sofralink/auth/SessionService.hpp"

using namespace sofralink;
using nlohmann::json;

namespace {

bool has(const std::vector<FieldError>& errors, const std::string& field, const std::string& code) {
    for (const auto& error : errors) {
        if (error.field == field && error.code == code) return true;
    }
    return false;
}

void validation() {
    SignupInput input;
    const json valid = {{"phone", "01012345678"}, {"password", "correct horse battery"},
                        {"displayName", "  منى  "}, {"role", "DONOR"}, {"donorType", "INDIVIDUAL"},
                        {"governorateId", 1}, {"city", "المعادي"},
                        {"unknown", 1}};
    assert(parseSignup(valid, input).empty());
    assert(input.phone == "+201012345678" && input.displayName == "منى" && input.locale == "ar");
    assert(input.profile && !input.profile->address);

    json restaurant = valid;
    restaurant["donorType"] = "RESTAURANT";
    auto errors = parseSignup(restaurant, input);
    assert(has(errors, "restaurantName", "required") && has(errors, "address", "required"));
    restaurant["restaurantName"] = "Koshary";
    restaurant["address"] = "12 Tahrir Street";
    restaurant["governorateId"] = 27;
    assert(parseSignup(restaurant, input).empty() && input.profile->governorateId == 27);
    for (const json& bad : {json(0), json(28), json("1"), json(1.5), json(18446744073709551615ULL)}) {
        restaurant["governorateId"] = bad;
        assert(has(parseSignup(restaurant, input), "governorateId", "invalid"));
    }

    assert(has(parseSignup({{"role", "DONOR"}}, input), "city", "required"));
    assert(has(parseSignup({{"role", "DONOR"}}, input), "governorateId", "required"));

    json charity = {{"phone", "01112345678"}, {"password", "correct horse battery"}, {"role", "CHARITY"},
                    {"charityName", "جمعية الاختبار"}, {"charityWebsite", "example.org/about"},
                    {"governorateId", 2}, {"city", "Dokki"}, {"theme", "dark"}};
    assert(parseSignup(charity, input).empty());
    assert(input.charity && input.charity->website == "https://example.org/about" && !input.profile);
    assert(input.displayName == "جمعية الاختبار" && input.theme == "dark");
    for (const char* bad : {"javascript://alert(1)", "not a site", "https://nodot", "https://.org"}) {
        charity["charityWebsite"] = bad;
        assert(has(parseSignup(charity, input), "charityWebsite", "invalid"));
    }

    Preferences preferences;
    assert(parsePreferences({{"theme", "light"}}, preferences).empty() && !preferences.locale);
    assert(has(parsePreferences(json::object(), preferences), "body", "required"));
    assert(has(parsePreferences({{"locale", "fr"}}, preferences), "locale", "invalid"));

    errors = parseSignup({{"phone", 5}, {"password", "short"}, {"displayName", "a\nb"}, {"role", "ADMIN"}}, input);
    assert(has(errors, "phone", "invalid") && has(errors, "password", "too_short"));
    assert(has(errors, "displayName", "invalid") && has(errors, "role", "invalid"));
    assert(has(parseSignup(json::array(), input), "body", "invalid"));

    assert(passwordProblem("1234567890", "+201012345678") == "too_common");
    assert(passwordProblem("my01012345678!", "+201012345678") == "contains_phone");
    assert(passwordProblem(std::string(129, 'x'), "") == "too_long");
    std::string arabic;
    for (int i = 0; i < 10; ++i) arabic += "س"; // 10 characters, 20 bytes
    assert(!passwordProblem(arabic, ""));
}

} // namespace

int main() {
    validation();

    UnixTime now = 900000; // on a 15-minute boundary
    const Clock clock = [&now] { return now; };
    test::FakeUsers users;
    test::FakeAudit audit;
    test::FakeLimits limits;
    const PasswordHasher hasher(PasswordCost::minimal());
    RateLimiter limiter(limits, clock);
    AuthService auth(users, audit, limiter, hasher, clock);
    const ClientInfo client{"10.0.0.1", "test"};

    SignupInput signup;
    signup.phone = "+201012345678";
    signup.password = "correct horse battery";
    signup.displayName = "Mona";
    const AuthResult created = auth.signup(signup, client);
    assert(created.status == AuthStatus::Ok);
    assert(users.rows[0].passwordHash != signup.password);
    assert(auth.signup(signup, client).status == AuthStatus::PhoneTaken);

    const LoginInput good{signup.phone, signup.password};
    const LoginInput bad{signup.phone, "wrong password!"};
    assert(auth.login(good, client).status == AuthStatus::Ok);
    assert(auth.login(bad, client).status == AuthStatus::InvalidCredentials);
    assert(auth.login({"+201199999999", "whatever!!"}, client).status == AuthStatus::InvalidCredentials);
    assert(users.failedLogins == 1 && audit.rows.size() == 2);
    assert(audit.rows[0].targetId.find("01012345678") == std::string::npos);

    // A success clears the phone's counter; five failures then lock it for 15 minutes.
    assert(auth.login(good, client).status == AuthStatus::Ok);
    for (int i = 0; i < 5; ++i) assert(auth.login(bad, client).status == AuthStatus::InvalidCredentials);
    assert(users.lockedUntil == now + 900);
    AuthResult blocked = auth.login(good, client);
    assert(blocked.status == AuthStatus::RateLimited && blocked.retryAfter == 900);
    now += 900;
    for (int i = 0; i < 5; ++i) assert(auth.login(bad, client).status == AuthStatus::InvalidCredentials);
    assert(auth.login(good, client).retryAfter == 1800); // the lockout grows
    now += 1800;
    assert(auth.login(good, client).status == AuthStatus::Ok);

    // 20 attempts per IP across different phones.
    now += 900;
    const ClientInfo attacker{"10.0.0.2", "test"};
    for (int i = 0; i < 20; ++i) {
        const LoginInput other{"+2010000000" + std::to_string(10 + i), "wrong password!"};
        assert(auth.login(other, attacker).status == AuthStatus::InvalidCredentials);
    }
    assert(auth.login(good, attacker).status == AuthStatus::RateLimited);

    // Suspended accounts learn it only with the right password.
    users.rows[0].suspended = true;
    assert(auth.login(bad, client).status == AuthStatus::InvalidCredentials);
    assert(auth.login(good, client).status == AuthStatus::Suspended);
    users.rows[0].suspended = false;

    // Old hashes are upgraded on login.
    now += 900;
    const PasswordHasher costlier({3, 16 * 1024});
    AuthService upgraded(users, audit, limiter, costlier, clock);
    assert(costlier.needsRehash(users.rows[0].passwordHash));
    assert(upgraded.login(good, client).status == AuthStatus::Ok);
    assert(!costlier.needsRehash(users.rows[0].passwordHash));

    const AuthResult admin = auth.createAdmin("+201212345678", "Owner", "another long secret");
    assert(admin.status == AuthStatus::Ok && admin.user.role == Role::Admin && admin.user.phoneVerified);

    // Sessions: hashed token, idle and absolute expiry.
    test::FakeSessions sessionRows;
    SessionService sessions(sessionRows, clock);
    const IssuedSession issued = sessions.create(created.user.id, client);
    assert(issued.session.kind == SessionKind::Auth && issued.session.tokenHash != issued.token);
    assert(sessions.create(std::nullopt, client).session.kind == SessionKind::PreAuth);
    now += SessionService::kIdleSeconds - 1;
    assert(sessions.resolve(issued.token));
    now += SessionService::kIdleSeconds - 1;
    assert(sessions.resolve(issued.token)); // activity extends the idle timeout
    now += SessionService::kIdleSeconds;
    assert(!sessions.resolve(issued.token) && !sessionRows.rows.count(issued.session.id));
    const IssuedSession longLived = sessions.create(created.user.id, client);
    for (UnixTime t = 0; t < SessionService::kAbsoluteSeconds - 3600; t += 3600) {
        now += 3600;
        assert(sessions.resolve(longLived.token));
    }
    now += 3600;
    assert(!sessions.resolve(longLived.token));
    assert(!sessions.resolve("") && !sessions.resolve("unknown"));

    // OTP.
    test::FakeOtps codes;
    test::FakeSender sender;
    OtpService otp(codes, users, limiter, &sender, clock);
    const User user = users.rows[0];
    assert(otp.verify(user, "000000").status == OtpStatus::InvalidCode);
    assert(otp.send(user, client).status == OtpStatus::Sent && sender.lastCode.size() == 6);
    assert(codes.rows.back().second.codeHash != sender.lastCode);
    const std::string wrong = sender.lastCode == "000000" ? "000001" : "000000";
    for (int i = 0; i < OtpService::kMaxAttempts; ++i) {
        assert(otp.verify(user, wrong).status == OtpStatus::InvalidCode);
    }
    assert(otp.verify(user, sender.lastCode).status == OtpStatus::InvalidCode); // used up
    assert(otp.send(user, client).status == OtpStatus::Sent);
    now += OtpService::kLifetimeSeconds;
    assert(otp.verify(user, sender.lastCode).status == OtpStatus::InvalidCode); // expired
    assert(otp.send(user, client).status == OtpStatus::Sent);
    assert(otp.verify(user, sender.lastCode).status == OtpStatus::Verified && users.rows[0].phoneVerified);
    assert(otp.verify(user, sender.lastCode).status == OtpStatus::InvalidCode); // single use
    assert(otp.send(user, client).status == OtpStatus::RateLimited); // 3 per hour
    OtpService unavailable(codes, users, limiter, nullptr, clock);
    assert(unavailable.send(user, client).status == OtpStatus::Unavailable);
    return 0;
}
