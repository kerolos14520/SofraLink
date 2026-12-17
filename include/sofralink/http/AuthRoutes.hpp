#pragma once

#include <string>

#include "sofralink/auth/AuthService.hpp"
#include "sofralink/auth/OtpService.hpp"
#include "sofralink/auth/SessionService.hpp"

namespace httplib {
class Server;
}

namespace sofralink {

// Everything the auth endpoints need. The referenced objects must outlive the server.
struct AuthServices {
    AuthService& auth;
    SessionService& sessions;
    OtpService& otp;
    UserRepository& users;
    std::string appBaseUrl; // decides the Secure cookie flag and the accepted Origin
};

// Registers /api/auth/*. Every state-changing route checks Origin and the CSRF token.
void registerAuthRoutes(httplib::Server& server, const AuthServices& services);

} // namespace sofralink
