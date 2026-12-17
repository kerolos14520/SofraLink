#include "sofralink/http/AuthRoutes.hpp"

#include <functional>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "sofralink/security/Tokens.hpp"

namespace sofralink {
namespace {

using nlohmann::json;

constexpr std::size_t kMaxBodyBytes = 64 * 1024;
const std::string kCookie = "sofra_sid";

void sendJson(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(-1, ' ', false, json::error_handler_t::replace),
                    "application/json; charset=utf-8");
}

void sendData(httplib::Response& res, json data, int status = 200) {
    sendJson(res, status, {{"success", true}, {"data", std::move(data)}, {"message", "OK"}});
}

void sendError(httplib::Response& res, int status, const std::string& code, const std::string& message) {
    sendJson(res, status, {{"success", false}, {"errors", {{{"code", code}}}}, {"message", message}});
}

void sendFieldErrors(httplib::Response& res, const std::vector<FieldError>& errors, int status = 422) {
    json list = json::array();
    for (const auto& error : errors) list.push_back({{"field", error.field}, {"code", error.code}});
    sendJson(res, status, {{"success", false}, {"errors", list}, {"message", "Please check the form."}});
}

void sendRateLimited(httplib::Response& res, int retryAfter) {
    res.set_header("Retry-After", std::to_string(retryAfter));
    sendError(res, 429, "rate_limited", "Too many attempts. Please try again later.");
}

std::string cookieValue(const httplib::Request& req, const std::string& name) {
    const std::string header = req.get_header_value("Cookie");
    std::size_t start = 0;
    while (start < header.size()) {
        std::size_t end = header.find(';', start);
        if (end == std::string::npos) end = header.size();
        while (start < end && header[start] == ' ') ++start;
        if (header.compare(start, name.size() + 1, name + "=") == 0) {
            return header.substr(start + name.size() + 1, end - start - name.size() - 1);
        }
        start = end + 1;
    }
    return "";
}

ClientInfo clientOf(const httplib::Request& req) {
    return {req.remote_addr, req.get_header_value("User-Agent")};
}

// "https://host:port/path" -> "https://host:port"
std::string originOf(const std::string& url) {
    const auto scheme = url.find("://");
    if (scheme == std::string::npos) return url;
    return url.substr(0, url.find('/', scheme + 3));
}

// Browsers set these headers themselves; scripts on other sites cannot forge them.
bool sameOrigin(const httplib::Request& req, const std::string& appBaseUrl) {
    const std::string fetchSite = req.get_header_value("Sec-Fetch-Site");
    if (!fetchSite.empty()) return fetchSite == "same-origin";
    const std::string origin = req.get_header_value("Origin");
    const std::string host = req.get_header_value("Host");
    return !origin.empty() && (origin == originOf(appBaseUrl) || origin == "http://" + host ||
                               origin == "https://" + host);
}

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
        auto session = services_.sessions.resolve(cookieValue(req, kCookie));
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
            const auto session = routes.services_.sessions.resolve(cookieValue(req, kCookie));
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
        std::string cookie = kCookie + "=" + value + "; Path=/; HttpOnly; SameSite=Lax; Max-Age=" +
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
}

} // namespace sofralink
