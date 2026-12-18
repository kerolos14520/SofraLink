#include "sofralink/http/AuthRoutes.hpp"

#include <functional>
#include <iostream>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "sofralink/http/HttpUtil.hpp"
#include "sofralink/security/Tokens.hpp"

namespace sofralink {
namespace {

using nlohmann::json;
using web::clientOf;
using web::cookieValue;
using web::sameOrigin;
using web::sendData;
using web::sendError;
using web::sendFieldErrors;
using web::sendRateLimited;

constexpr std::size_t kMaxBodyBytes = 64 * 1024;

json toJson(const User& user, const std::optional<DonorProfile>& profile) {
    const char* role = user.role == Role::Admin ? "ADMIN" : user.role == Role::Charity ? "CHARITY" : "DONOR";
    json result = {{"id", user.id},         {"phone", user.phone},   {"displayName", user.displayName},
                   {"role", role},          {"locale", user.locale}, {"theme", user.theme},
                   {"phoneVerified", user.phoneVerified}};
    if (profile) {
        const auto optional = [](const auto& value) { return value ? json(*value) : json(nullptr); };
        result["donor"] = {{"type", profile->type == DonorType::Restaurant ? "RESTAURANT" : "INDIVIDUAL"},
                           {"restaurantName", optional(profile->restaurantName)},
                           {"governorateId", optional(profile->governorateId)},
                           {"city", optional(profile->city)},
                           {"address", optional(profile->address)}};
    }
    return result;
}

class AuthRoutes {
public:
    explicit AuthRoutes(const AuthServices& services) : services_(services) {}

    void me(const httplib::Request& req, httplib::Response& res) const {
        auto session = services_.sessions.resolve(cookieValue(req, web::kSessionCookie));
        std::optional<User> user;
        if (session && session->userId) {
            user = services_.users.findById(*session->userId);
            if (!user || user->suspended) {
                services_.sessions.destroy(session->id);
                session.reset();
                user.reset();
            }
        }
        std::string csrfToken;
        if (session) {
            csrfToken = session->csrfToken;
        } else {
            const IssuedSession issued = services_.sessions.create(std::nullopt, clientOf(req));
            setCookie(res, issued.token, SessionService::kAbsoluteSeconds);
            csrfToken = issued.session.csrfToken;
        }
        sendData(res, {{"user", user ? userJson(*user) : json(nullptr)}, {"csrfToken", csrfToken}});
    }

    void signup(const httplib::Request& req, httplib::Response& res, const Session& session) const {
        json body;
        if (!readBody(req, res, body)) return;
        SignupInput input;
        const auto errors = parseSignup(body, input);
        if (!errors.empty()) return sendFieldErrors(res, errors);
        const AuthResult result = services_.auth.signup(input, clientOf(req));
        if (result.status == AuthStatus::RateLimited) return sendRateLimited(res, result.retryAfter);
        if (result.status == AuthStatus::PhoneTaken) return sendFieldErrors(res, {{"phone", "taken"}}, 409);
        // The verification code goes out with the sign-up; a failure here must not undo it, and the
        // verification page offers to send it again.
        try {
            services_.otp.send(result.user, clientOf(req));
        } catch (const std::exception&) {
            std::cerr << "Could not send the sign-up verification code." << std::endl;
        }
        startSession(req, res, session, result.user, 201);
    }

    void login(const httplib::Request& req, httplib::Response& res, const Session& session) const {
        json body;
        if (!readBody(req, res, body)) return;
        LoginInput input;
        const auto errors = parseLogin(body, input);
        if (!errors.empty()) return sendFieldErrors(res, errors);
        const AuthResult result = services_.auth.login(input, clientOf(req));
        switch (result.status) {
            case AuthStatus::Ok:
                return startSession(req, res, session, result.user, 200);
            case AuthStatus::RateLimited:
                return sendRateLimited(res, result.retryAfter);
            case AuthStatus::Suspended:
                return sendError(res, 403, "suspended", "This account is suspended.");
            default:
                return sendError(res, 401, "invalid_credentials", "Phone number or password is incorrect");
        }
    }

    void logout(const httplib::Request&, httplib::Response& res, const Session& session) const {
        services_.sessions.destroy(session.id);
        setCookie(res, "", 0);
        sendData(res, json::object());
    }

    void sendOtp(const httplib::Request& req, httplib::Response& res, const Session& session) const {
        const auto user = signedInUser(res, session);
        if (!user) return;
        const OtpResult result = services_.otp.send(*user, clientOf(req));
        if (result.status == OtpStatus::RateLimited) return sendRateLimited(res, result.retryAfter);
        if (result.status == OtpStatus::Unavailable) {
            return sendError(res, 503, "sms_unavailable", "SMS is not available yet.");
        }
        sendData(res, json::object());
    }

    void verifyOtp(const httplib::Request& req, httplib::Response& res, const Session& session) const {
        const auto user = signedInUser(res, session);
        if (!user) return;
        json body;
        if (!readBody(req, res, body)) return;
        const auto code = body.is_object() ? body.find("code") : body.end();
        if (code == body.end() || !code->is_string()) return sendFieldErrors(res, {{"code", "required"}});
        if (services_.otp.verify(*user, code->get<std::string>()).status != OtpStatus::Verified) {
            return sendFieldErrors(res, {{"code", "invalid"}});
        }
        sendData(res, {{"phoneVerified", true}});
    }

    void preferences(const httplib::Request& req, httplib::Response& res, const Session& session) const {
        auto user = signedInUser(res, session);
        if (!user) return;
        json body;
        if (!readBody(req, res, body)) return;
        Preferences wanted;
        const auto errors = parsePreferences(body, wanted);
        if (!errors.empty()) return sendFieldErrors(res, errors);
        if (wanted.locale) user->locale = *wanted.locale;
        if (wanted.theme) user->theme = *wanted.theme;
        services_.users.setPreferences(user->id, user->locale, user->theme);
        sendData(res, {{"user", userJson(*user)}});
    }

    void smsInbox(const httplib::Request& req, httplib::Response& res) const {
        const auto session = services_.sessions.resolve(cookieValue(req, web::kSessionCookie));
        if (!session) return sendError(res, 401, "unauthenticated", "Please sign in.");
        const auto user = signedInUser(res, *session);
        if (!user) return;
        json messages = json::array();
        for (const auto& message : services_.mockInbox->messagesFor(user->phone)) {
            messages.push_back({{"code", message.code}, {"sentAt", message.sentAt}});
        }
        sendData(res, {{"messages", messages}});
    }

    // Wraps a state-changing handler with the body limit, Origin and CSRF checks.
    template <typename Handler>
    httplib::Server::Handler guarded(Handler handler) const {
        return [routes = *this, handler](const httplib::Request& req, httplib::Response& res) {
            if (req.body.size() > kMaxBodyBytes) {
                return sendError(res, 413, "too_large", "The request is too large.");
            }
            if (!sameOrigin(req, routes.services_.appBaseUrl)) {
                return sendError(res, 403, "origin", "Cross-site requests are not allowed.");
            }
            const auto session = routes.services_.sessions.resolve(cookieValue(req, web::kSessionCookie));
            if (!session || !constantTimeEquals(req.get_header_value("X-CSRF-Token"), session->csrfToken)) {
                return sendError(res, 403, "csrf", "Your session expired. Reload the page and try again.");
            }
            (routes.*handler)(req, res, *session);
        };
    }

private:
    static bool readBody(const httplib::Request& req, httplib::Response& res, json& body) {
        body = json::parse(req.body, nullptr, false);
        if (!body.is_discarded()) return true;
        sendError(res, 400, "bad_json", "The request body is not valid JSON.");
        return false;
    }

    std::optional<User> signedInUser(httplib::Response& res, const Session& session) const {
        std::optional<User> user;
        if (session.userId) user = services_.users.findById(*session.userId);
        if (user && !user->suspended) return user;
        sendError(res, 401, "unauthenticated", "Please sign in.");
        return std::nullopt;
    }

    json userJson(const User& user) const {
        return toJson(user, services_.users.findDonorProfile(user.id));
    }

    void setCookie(httplib::Response& res, const std::string& value, UnixTime maxAge) const {
        std::string cookie = web::kSessionCookie + "=" + value + "; Path=/; HttpOnly; SameSite=Lax; Max-Age=" +
                             std::to_string(maxAge);
        if (services_.appBaseUrl.rfind("https://", 0) == 0) cookie += "; Secure";
        res.set_header("Set-Cookie", cookie);
    }

    // Rotates the session: a token seen before sign-in is never valid after it.
    void startSession(const httplib::Request& req, httplib::Response& res, const Session& previous,
                      const User& user, int status) const {
        services_.sessions.destroy(previous.id);
        const IssuedSession issued = services_.sessions.create(user.id, clientOf(req));
        setCookie(res, issued.token, SessionService::kAbsoluteSeconds);
        sendData(res, {{"user", userJson(user)}, {"csrfToken", issued.session.csrfToken}}, status);
    }

    AuthServices services_;
};

} // namespace

void registerAuthRoutes(httplib::Server& server, const AuthServices& services) {
    const AuthRoutes routes(services);
    server.Get("/api/auth/me", [routes](const httplib::Request& req, httplib::Response& res) {
        routes.me(req, res);
    });
    server.Post("/api/auth/signup", routes.guarded(&AuthRoutes::signup));
    server.Post("/api/auth/login", routes.guarded(&AuthRoutes::login));
    server.Post("/api/auth/logout", routes.guarded(&AuthRoutes::logout));
    server.Post("/api/auth/otp/send", routes.guarded(&AuthRoutes::sendOtp));
    server.Post("/api/auth/otp/verify", routes.guarded(&AuthRoutes::verifyOtp));
    server.Patch("/api/me/preferences", routes.guarded(&AuthRoutes::preferences));
    if (services.mockInbox != nullptr) {
        server.Get("/api/dev/sms-inbox", [routes](const httplib::Request& req, httplib::Response& res) {
            routes.smsInbox(req, res);
        });
    }
}

} // namespace sofralink
