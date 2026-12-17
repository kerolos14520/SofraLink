#pragma once

#include <string>

#include "sofralink/auth/AuthValidation.hpp"
#include "sofralink/auth/RateLimiter.hpp"
#include "sofralink/security/PasswordHasher.hpp"

namespace sofralink {

enum class AuthStatus { Ok, InvalidCredentials, RateLimited, Suspended, PhoneTaken };

struct AuthResult {
    AuthStatus status = AuthStatus::Ok;
    User user;          // set when Ok
    int retryAfter = 0; // set when RateLimited
};

class AuthService {
public:
    AuthService(UserRepository& users, AuditRepository& audit, RateLimiter& limiter,
                const PasswordHasher& hasher, Clock clock);

    AuthResult signup(const SignupInput& input, const ClientInfo& client);
    AuthResult login(const LoginInput& input, const ClientInfo& client);
    // For the --create-admin command; values must already pass validateAdmin().
    AuthResult createAdmin(const std::string& phone, const std::string& displayName,
                           const std::string& password);

private:
    UserRepository& users_;
    AuditRepository& audit_;
    RateLimiter& limiter_;
    const PasswordHasher& hasher_;
    Clock clock_;
    const std::string dummyHash_; // verified for unknown phones so that timing matches
};

} // namespace sofralink
