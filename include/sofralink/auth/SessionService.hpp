#pragma once

#include <atomic>
#include <optional>
#include <string>

#include "sofralink/auth/Clock.hpp"
#include "sofralink/repositories/Repositories.hpp"

namespace sofralink {

struct IssuedSession {
    std::string token; // goes into the cookie, never stored
    Session session;
};

class SessionService {
public:
    static constexpr UnixTime kIdleSeconds = 2 * 60 * 60;
    static constexpr UnixTime kAbsoluteSeconds = 7 * 24 * 60 * 60;

    SessionService(SessionRepository& repository, Clock clock)
        : repository_(repository), clock_(std::move(clock)) {}

    // A null userId creates a PRE_AUTH session (CSRF protection before login).
    IssuedSession create(std::optional<std::int64_t> userId, const ClientInfo& client);
    // The live session for a cookie value; expired ones are deleted.
    std::optional<Session> resolve(const std::string& token);
    void destroy(std::int64_t sessionId);

private:
    SessionRepository& repository_;
    Clock clock_;
    std::atomic<UnixTime> nextCleanup_{0};
};

} // namespace sofralink
