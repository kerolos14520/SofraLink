// Page guards and static files, against a small fixture frontend.
#include <cassert>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>

#include <httplib.h>

#include "Fakes.hpp"
#include "sofralink/api/ApiServer.hpp"
#include "sofralink/http/AuthRoutes.hpp"

using namespace sofralink;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& file, const std::string& content) {
    fs::create_directories(file.parent_path());
    std::ofstream(file) << content;
}

} // namespace

int main() {
    const fs::path site = fs::temp_directory_path() / ("sofralink-web-" + std::to_string(systemNow()));
    for (const char* page : {"login", "signup", "verify", "donor", "charity", "admin", "404"}) {
        write(site / "pages" / (std::string(page) + ".html"),
              std::string("<!doctype html>\n<html lang=\"ar\" dir=\"rtl\"><title>") + page + "</title></html>");
    }
    write(site / "assets/js/app.js", "export {};");
    write(site / "assets/css/base.css", "body{}");
    write(site / "assets/.secret", "no");
    write(site / "assets/notes.md", "no");
    write(site / "admin-assets/admin.js", "// admin only");
    write(site / "secret.txt", "outside assets");

    const Clock clock = systemNow;
    test::FakeUsers users;
    test::FakeSessions sessionRows;
    test::FakeOtps codes;
    test::FakeLimits limits;
    test::FakeAudit audit;
    test::FakeSender sender;
    const PasswordHasher hasher(PasswordCost::minimal());
    RateLimiter limiter(limits, clock);
    AuthService auth(users, audit, limiter, hasher, clock);
    SessionService sessions(sessionRows, clock);
    OtpService otp(codes, users, limiter, &sender, clock);
    const AuthServices services{auth, sessions, otp, users, "http://localhost:8080"};

    // name -> session cookie
    std::map<std::string, std::string> cookies = {{"anonymous", ""}};
    const auto addUser = [&](const std::string& name, Role role, bool verified, const std::string& phone) {
        User user;
        user.phone = phone;
        user.role = role;
        user.phoneVerified = verified;
        const auto id = users.create(user, std::nullopt, std::nullopt);
        cookies[name] = "sofra_sid=" + sessions.create(*id, {}).token;
    };
    addUser("donor", Role::Donor, true, "+201000000001");
    addUser("charity", Role::Charity, true, "+201000000002");
    addUser("admin", Role::Admin, true, "+201000000003");
    addUser("unverified", Role::Donor, false, "+201000000004");
    addUser("suspended", Role::Donor, true, "+201000000005");
    users.rows.back().suspended = true;
    users.rows[0].locale = "en";
    users.rows[0].theme = "dark";

    ApiServer server(&services);
    assert(!server.serveFrontend((site / "nowhere").string()));
    assert(server.serveFrontend(site.string()));
    const int port = server.bindToAnyPort("127.0.0.1");
    assert(port > 0);
    std::thread thread([&server] { server.listenAfterBind(); });
    server.waitUntilReady();

    httplib::Client client("127.0.0.1", port);
    const auto get = [&](const std::string& path, const std::string& who) {
        auto result = client.Get(path, {{"Cookie", cookies.at(who)}});
        assert(result);
        return result;
    };
    // "200" or the redirect target or "404".
    const auto outcome = [&](const std::string& path, const std::string& who) {
        const auto result = get(path, who);
        return result->status == 302 ? result->get_header_value("Location") : std::to_string(result->status);
    };

    struct Row {
        const char* who;
        std::map<std::string, std::string> expected;
    };
    const Row rows[] = {
        {"anonymous", {{"/", "/login"}, {"/login", "200"}, {"/signup", "200"}, {"/verify", "/login"},
                       {"/donor", "/login"}, {"/charity", "/login"}, {"/admin", "404"}}},
        {"donor", {{"/", "/donor"}, {"/login", "/donor"}, {"/signup", "/donor"}, {"/verify", "/donor"},
                   {"/donor", "200"}, {"/charity", "/donor"}, {"/admin", "404"}}},
        {"charity", {{"/", "/charity"}, {"/donor", "/charity"}, {"/charity", "200"}, {"/admin", "404"}}},
        {"admin", {{"/", "/admin"}, {"/donor", "/admin"}, {"/charity", "/admin"}, {"/admin", "200"}}},
        {"unverified", {{"/", "/verify"}, {"/donor", "/verify"}, {"/verify", "200"}, {"/admin", "404"}}},
        {"suspended", {{"/", "/login"}, {"/donor", "/login"}, {"/admin", "404"}}},
    };
    for (const auto& row : rows) {
        for (const auto& [path, expected] : row.expected) assert(outcome(path, row.who) == expected);
    }

    // Admin assets: admin only, and indistinguishable from a missing page for everyone else.
    const auto missing = get("/no-such-page", "donor");
    assert(missing->status == 404 && missing->body.find("<title>404</title>") != std::string::npos);
    for (const char* who : {"anonymous", "donor", "charity", "unverified", "suspended"}) {
        for (const char* path : {"/admin", "/admin-assets/admin.js", "/admin-assets/nothing.js"}) {
            const auto result = get(path, who);
            assert(result->status == 404 && result->body == missing->body);
        }
    }
    assert(get("/admin-assets/admin.js", "admin")->body == "// admin only");

    // Static files.
    auto file = get("/assets/js/app.js", "anonymous");
    assert(file->status == 200 && file->get_header_value("Content-Type").find("text/javascript") == 0);
    assert(get("/assets/css/base.css", "anonymous")->get_header_value("Content-Type").find("text/css") == 0);
    for (const char* path : {"/assets/.secret", "/assets/notes.md", "/assets/../secret.txt",
                             "/assets/%2e%2e/secret.txt", "/assets/..%2fsecret.txt", "/assets//js/app.js",
                             "/assets/js/", "/pages/admin.html", "/secret.txt"}) {
        const auto result = get(path, "anonymous");
        assert(result->status != 200);
        assert(result->body.find("outside assets") == std::string::npos);
    }

    // Every response carries the security headers; nothing is shared across origins.
    for (const char* path : {"/login", "/assets/js/app.js", "/no-such-page", "/api/health", "/api/nothing"}) {
        const auto result = get(path, "anonymous");
        assert(result->get_header_value("Content-Security-Policy").find("script-src 'self'") != std::string::npos);
        assert(result->get_header_value("X-Content-Type-Options") == "nosniff");
        assert(!result->has_header("Access-Control-Allow-Origin"));
    }
    assert(get("/api/nothing", "anonymous")->body.find("not_found") != std::string::npos);
    // The prototype's routes are gone.
    for (const char* path : {"/api/donations", "/api/requests", "/api/matches", "/api/reports/summary"}) {
        assert(get(path, "admin")->status == 404);
    }

    // The saved language and theme are in the HTML before any script runs.
    assert(get("/donor", "donor")->body.find(
               "<html lang=\"en\" dir=\"ltr\" data-theme=\"dark\" data-prefs=\"account\">") != std::string::npos);
    assert(get("/login", "anonymous")->body.find("<html lang=\"ar\" dir=\"rtl\">") != std::string::npos);

    server.stop();
    thread.join();
    fs::remove_all(site);
    return 0;
}
