#include "sofralink/auth/AuthService.hpp"

#include "sofralink/security/Phone.hpp"
#include "sofralink/security/Tokens.hpp"

namespace sofralink {

AuthService::AuthService(UserRepository& users, AuditRepository& audit, RateLimiter& limiter,
                         const PasswordHasher& hasher, Clock clock)
    : users_(users), audit_(audit), limiter_(limiter), hasher_(hasher), clock_(std::move(clock)),
      dummyHash_(hasher.hash(randomToken())) {}

AuthResult AuthService::signup(const SignupInput& input, const ClientInfo& client) {
    const auto rate = limiter_.hit("signup:ip:" + client.ip, 10, 60 * 60);
    if (!rate.allowed) return {AuthStatus::RateLimited, {}, rate.retryAfter};

    User user;
    user.phone = input.phone;
    user.passwordHash = hasher_.hash(input.password);
    user.role = input.role;
    user.displayName = input.displayName;
    user.locale = input.locale;
    user.theme = input.theme;
    const auto id = users_.create(user, input.profile, input.charity);
    if (!id) return {AuthStatus::PhoneTaken, {}, 0};
    user.id = *id;
    return {AuthStatus::Ok, user, 0};
}

AuthResult AuthService::login(const LoginInput& input, const ClientInfo& client) {
    const std::string phoneKey = "login:phone:" + input.phone;
    auto rate = limiter_.hit("login:ip:" + client.ip, 20, 15 * 60);
    if (rate.allowed) rate = limiter_.checkLockout(phoneKey);
    if (rate.allowed) rate = limiter_.hit(phoneKey, 5, 15 * 60);
    if (!rate.allowed) return {AuthStatus::RateLimited, {}, rate.retryAfter};

    auto user = users_.findByPhone(input.phone);
    const bool matches = hasher_.verify(user ? user->passwordHash : dummyHash_, input.password);
    if (!user || !matches) {
        // Counted for unknown phones too, so responses do not reveal which accounts exist.
        const int failures = limiter_.recordFailure(phoneKey);
        if (user) {
            const auto lockout = limiter_.checkLockout(phoneKey);
            std::optional<UnixTime> until;
            if (!lockout.allowed) until = clock_() + lockout.retryAfter;
            users_.setLoginState(user->id, failures, until);
        }
        audit_.record({std::nullopt, "LOGIN_FAILED", "phone", maskPhone(input.phone), "{}", client.ip});
        return {AuthStatus::InvalidCredentials, {}, 0};
    }
    if (user->suspended) {
        audit_.record({user->id, "LOGIN_SUSPENDED", "user", std::to_string(user->id), "{}", client.ip});
        return {AuthStatus::Suspended, {}, 0};
    }

    limiter_.reset(phoneKey);
    users_.setLoginState(user->id, 0, std::nullopt);
    if (hasher_.needsRehash(user->passwordHash)) {
        user->passwordHash = hasher_.hash(input.password);
        users_.setPasswordHash(user->id, user->passwordHash);
    }
    return {AuthStatus::Ok, *user, 0};
}

AuthResult AuthService::createAdmin(const std::string& phone, const std::string& displayName,
                                    const std::string& password) {
    User user;
    user.phone = phone;
    user.passwordHash = hasher_.hash(password);
    user.role = Role::Admin;
    user.displayName = displayName;
    user.phoneVerified = true; // the server owner vouches for it
    const auto id = users_.create(user, std::nullopt);
    if (!id) return {AuthStatus::PhoneTaken, {}, 0};
    user.id = *id;
    audit_.record({user.id, "ADMIN_CREATED", "user", std::to_string(user.id), "{}", ""});
    return {AuthStatus::Ok, user, 0};
}

} // namespace sofralink
