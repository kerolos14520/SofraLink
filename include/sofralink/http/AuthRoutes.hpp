#pragma once

#include <string>

#include "sofralink/auth/AuthService.hpp"
#include "sofralink/auth/OtpService.hpp"
#include "sofralink/auth/SessionService.hpp"

namespace httplib {
class Server;
struct Response;
}

namespace sofralink {

// Everything the auth endpoints need. The referenced objects must outlive the server.
struct AuthServices {
    AuthService& auth;
    SessionService& sessions;
    OtpService& otp;
    UserRepository& users;
    std::string appBaseUrl; // decides the Secure cookie flag and the accepted Origin
    const MockOtpInbox* mockInbox = nullptr; // set only with SMS_DRIVER=mock
};

// Registers /api/auth/*, /api/me/preferences and (mock SMS only) /api/dev/sms-inbox. Every state-changing route checks Origin and the CSRF token.
void registerAuthRoutes(httplib::Server& server, const AuthServices& services);

} // namespace sofralink
