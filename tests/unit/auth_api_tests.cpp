// End-to-end tests of /api/auth/* over real HTTP and PostgreSQL.
#include <cassert>
#include <string>
#include <thread>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "Fakes.hpp"
#include "TestDb.hpp"
#include "sofralink/api/ApiServer.hpp"
#include "sofralink/db/MigrationRunner.hpp"
#include "sofralink/db/Sql.hpp"
#include "sofralink/http/AuthRoutes.hpp"
#include "sofralink/repositories/PgRepositories.hpp"
#include "sofralink/services/Validation.hpp"

using namespace sofralink;
using nlohmann::json;

namespace {

// A browser-like client: keeps the session cookie and CSRF token.
struct Browser {
    httplib::Client client;
    std::string cookie;
    std::string csrf;
    std::string origin;

    explicit Browser(int port)
        : client("127.0.0.1", port), origin("http://127.0.0.1:" + std::to_string(port)) {}

    httplib::Headers headers() const {
        return {{"Cookie", cookie}, {"X-CSRF-Token", csrf}, {"Origin", origin}};
    }
    void remember(const httplib::Result& result) {
        assert(result);
        const std::string set = result->get_header_value("Set-Cookie");
        if (!set.empty()) cookie = set.substr(0, set.find(';'));
        const json body = json::parse(result->body, nullptr, false);
        if (body.is_object() && body.contains("data") && body["data"].contains("csrfToken")) {
            csrf = body["data"]["csrfToken"];
        }
    }
    httplib::Result me() {
        auto result = client.Get("/api/auth/me", {{"Cookie", cookie}});
        remember(result);
        return result;
    }
    httplib::Result post(const std::string& path, const json& body) {
        auto result = client.Post(path, headers(), body.dump(), "application/json");
        remember(result);
        return result;
    }
};

std::string errorCode(const httplib::Result& result) {
    return json::parse(result->body)["errors"][0]["code"];
}

} // namespace

int main() {
    const test::TempSchema schema;
    Database database(schema.url(), 4, schema.name());
    runMigrations(database, std::string(SOFRALINK_SOURCE_DIR) + "/db/migrations");

    const Clock clock = systemNow;
    PgUserRepository users(database);
    PgSessionRepository sessionRows(database);
    PgOtpRepository codes(database);
    PgRateLimitRepository limitRows(database);
    PgAuditRepository audit(database);
    const PasswordHasher hasher(PasswordCost::minimal());
    RateLimiter limiter(limitRows, clock);
    AuthService auth(users, audit, limiter, hasher, clock);
    SessionService sessions(sessionRows, clock);
    test::FakeSender sender;
    MockOtpInbox inbox(&sender);
    OtpService otp(codes, users, limiter, &inbox, clock);
    const AuthServices services{auth, sessions, otp, users, "http://localhost:8080", &inbox};

    Validation validation;
    DonationManager donations(validation);
    RequestManager requests(validation);
    const MatchingEngine matching;
    ApiServer server({donations, requests, matching, nullptr, nullptr, &services});
    const int port = server.bindToAnyPort("127.0.0.1");
    assert(port > 0);
    std::thread thread([&server] { server.listenAfterBind(); });
    server.waitUntilReady();

    Browser browser(port);
    auto result = browser.me();
    assert(result->status == 200 && json::parse(result->body)["data"]["user"].is_null());
    const std::string setCookie = result->get_header_value("Set-Cookie");
    assert(setCookie.find("HttpOnly") != std::string::npos);
    assert(setCookie.find("SameSite=Lax") != std::string::npos);
    assert(setCookie.find("Secure") == std::string::npos); // http base URL
    assert(!browser.csrf.empty());

    // Security headers; CORS only on the legacy routes.
    assert(result->get_header_value("Cache-Control") == "no-store");
    assert(result->get_header_value("X-Content-Type-Options") == "nosniff");
    assert(result->get_header_value("Content-Security-Policy").find("default-src 'self'") == 0);
    assert(!result->has_header("Access-Control-Allow-Origin"));
    assert(browser.client.Get("/api/health")->get_header_value("Access-Control-Allow-Origin") == "*");

    const json account = {{"phone", "010 1234 5678"}, {"password", "correct horse battery"},
                          {"displayName", "Mona"}, {"role", "DONOR"}, {"donorType", "RESTAURANT"},
                          {"restaurantName", "Koshary"}, {"address", "12 Tahrir Street"},
                          {"governorateId", 1}, {"city", "Maadi"}};

    // CSRF token and Origin are both required.
    Browser forged(port);
    forged.me();
    forged.csrf = "wrong";
    result = forged.post("/api/auth/signup", account);
    assert(result->status == 403 && errorCode(result) == "csrf");
    forged.me();
    forged.origin = "https://evil.example";
    result = forged.post("/api/auth/signup", account);
    assert(result->status == 403 && errorCode(result) == "origin");
    forged.origin = "";
    assert(forged.post("/api/auth/signup", account)->status == 403);
    assert(!users.findByPhone("+201012345678"));

    // Bad input.
    result = browser.post("/api/auth/signup", {{"phone", "123"}, {"role", "ADMIN"}});
    assert(result->status == 422 && json::parse(result->body)["errors"].size() == 4);
    result = browser.client.Post("/api/auth/signup", browser.headers(), "{oops", "application/json");
    assert(result->status == 400);
    result = browser.client.Post("/api/auth/signup", browser.headers(), std::string(70000, 'x'),
                                 "application/json");
    assert(result->status == 413);

    const std::string preAuthCookie = browser.cookie;
    result = browser.post("/api/auth/signup", account);
    assert(result->status == 201);
    const json user = json::parse(result->body)["data"]["user"];
    assert(user["phone"] == "+201012345678" && user["role"] == "DONOR");
    assert(user["donor"]["type"] == "RESTAURANT" && user["donor"]["city"] == "Maadi");
    assert(result->body.find("argon2") == std::string::npos);
    assert(browser.cookie != preAuthCookie); // rotated
    assert(json::parse(browser.me()->body)["data"]["user"]["displayName"] == "Mona");

    // Only a hash of the session token is stored.
    const std::string token = browser.cookie.substr(browser.cookie.find('=') + 1);
    assert(!sessionRows.findByTokenHash(token));

    Browser second(port);
    second.me();
    assert(second.post("/api/auth/signup", account)->status == 409);

    // Signing up sends the code; the demo inbox shows it to that user only.
    const std::string signupCode = sender.lastCode;
    assert(signupCode.size() == 6);
    auto box = browser.client.Get("/api/dev/sms-inbox", {{"Cookie", browser.cookie}});
    assert(box->status == 200 && json::parse(box->body)["data"]["messages"][0]["code"] == signupCode);
    assert(browser.client.Get("/api/dev/sms-inbox")->status == 401);

    // Preferences are validated, CSRF protected and persisted.
    const auto patch = [](Browser& who, const json& body) {
        return who.client.Patch("/api/me/preferences", who.headers(), body.dump(), "application/json");
    };
    result = patch(browser, {{"locale", "en"}, {"theme", "dark"}});
    assert(result->status == 200 && json::parse(result->body)["data"]["user"]["theme"] == "dark");
    assert(patch(browser, {{"theme", "neon"}})->status == 422);
    const json me = json::parse(browser.me()->body)["data"]["user"];
    assert(me["locale"] == "en" && me["theme"] == "dark");
    Browser anonymous(port);
    anonymous.me();
    assert(patch(anonymous, {{"theme", "dark"}})->status == 401);
    anonymous.csrf = "wrong";
    assert(patch(anonymous, {{"theme", "dark"}})->status == 403);

    // A charity's declared details are stored with the account.
    Browser charity(port);
    charity.me();
    result = charity.post("/api/auth/signup",
                          {{"phone", "01112345678"}, {"password", "correct horse battery"},
                           {"role", "CHARITY"}, {"charityName", "Test Charity"},
                           {"charityWebsite", "example.org"}, {"governorateId", 2}, {"city", "Dokki"}});
    assert(result->status == 201);
    assert(json::parse(result->body)["data"]["user"]["displayName"] == "Test Charity");
    assert(database.withTransaction([](pqxx::work& tx) {
        return tx.query_value<std::string>("SELECT website FROM charity_applications");
    }) == "https://example.org");

    // Phone verification with the stub sender.
    assert(second.post("/api/auth/otp/send", json::object())->status == 401);
    assert(browser.post("/api/auth/otp/send", json::object())->status == 200);
    assert(browser.post("/api/auth/otp/verify", {{"code", "x"}})->status == 422);
    assert(browser.post("/api/auth/otp/verify", {{"code", sender.lastCode}})->status == 200);
    assert(json::parse(browser.me()->body)["data"]["user"]["phoneVerified"] == true);

    // Logout removes the session on the server.
    const std::string oldCookie = browser.cookie;
    assert(browser.post("/api/auth/logout", json::object())->status == 200);
    browser.cookie = oldCookie;
    assert(json::parse(browser.me()->body)["data"]["user"].is_null());

    // Login, with the same answer for a wrong password and an unknown phone.
    const json good = {{"phone", "01012345678"}, {"password", "correct horse battery"}};
    result = browser.post("/api/auth/login", good);
    assert(result->status == 200);
    const auto wrong = second.post("/api/auth/login",
                                   {{"phone", "01012345678"}, {"password", "not the password"}});
    const auto unknown = second.post("/api/auth/login",
                                     {{"phone", "01199999999"}, {"password", "not the password"}});
    assert(wrong->status == 401 && unknown->status == 401 && wrong->body == unknown->body);

    // Rate limit: five attempts per phone, then 429 with Retry-After.
    for (int i = 0; i < 4; ++i) {
        second.post("/api/auth/login", {{"phone", "01012345678"}, {"password", "not the password"}});
    }
    result = second.post("/api/auth/login", good);
    assert(result->status == 429 && std::stoi(result->get_header_value("Retry-After")) > 0);
    assert(database.withTransaction([](pqxx::work& tx) {
        return tx.query_value<int>("SELECT count(*) FROM audit_log WHERE action = 'LOGIN_FAILED'");
    }) >= 5);

    // A suspended user's session stops working.
    database.withTransaction([](pqxx::work& tx) { tx.exec("UPDATE users SET status = 'SUSPENDED'"); });
    assert(browser.post("/api/auth/otp/send", json::object())->status == 401);
    assert(json::parse(browser.me()->body)["data"]["user"].is_null());

    server.stop();
    thread.join();
    return 0;
}
