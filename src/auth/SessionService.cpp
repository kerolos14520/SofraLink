#include "sofralink/auth/SessionService.hpp"

#include "sofralink/security/Tokens.hpp"

namespace sofralink {

IssuedSession SessionService::create(std::optional<std::int64_t> userId, const ClientInfo& client) {
    const UnixTime now = clock_();
    if (now >= nextCleanup_.load()) {
        nextCleanup_ = now + 600;
        repository_.removeExpired(now, now - kIdleSeconds);
    }

    IssuedSession issued;
    issued.token = randomToken();
    Session& session = issued.session;
    session.tokenHash = sha256Hex(issued.token);
    session.userId = userId;
    session.kind = userId ? SessionKind::Auth : SessionKind::PreAuth;
    session.csrfToken = randomToken();
    session.createdAt = session.lastSeenAt = now;
    session.expiresAt = now + kAbsoluteSeconds;
    session.ip = client.ip;
    session.userAgent = client.userAgent.substr(0, 200);
    // Cutting at a byte limit can split a UTF-8 character, which the database rejects.
    for (char& c : session.userAgent) {
        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) >= 0x7F) c = '?';
    }
    session.id = repository_.create(session);
    return issued;
}

std::optional<Session> SessionService::resolve(const std::string& token) {
    if (token.empty() || token.size() > 128) return std::nullopt;
    auto session = repository_.findByTokenHash(sha256Hex(token));
    if (!session) return std::nullopt;
    const UnixTime now = clock_();
    if (now >= session->expiresAt || now - session->lastSeenAt >= kIdleSeconds) {
        repository_.remove(session->id);
        return std::nullopt;
    }
    // Writing on every request is wasteful; a minute of precision is enough for a 2 h timeout.
    if (now - session->lastSeenAt >= 60) {
        repository_.touch(session->id, now);
        session->lastSeenAt = now;
    }
    return session;
}

void SessionService::destroy(std::int64_t sessionId) { repository_.remove(sessionId); }

} // namespace sofralink
