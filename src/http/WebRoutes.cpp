#include "sofralink/http/WebRoutes.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>

#include <httplib.h>

#include "sofralink/http/HttpUtil.hpp"

namespace sofralink {
namespace {

namespace fs = std::filesystem;

std::optional<std::string> readFile(const fs::path& path) {
    std::error_code error;
    if (!fs::is_regular_file(path, error)) return std::nullopt;
    std::ifstream file(path, std::ios::binary);
    std::ostringstream content;
    content << file.rdbuf();
    if (!file) return std::nullopt;
    return content.str();
}

const char* contentType(const std::string& extension) {
    if (extension == ".css") return "text/css; charset=utf-8";
    if (extension == ".js") return "text/javascript; charset=utf-8";
    if (extension == ".json") return "application/json; charset=utf-8";
    if (extension == ".svg") return "image/svg+xml";
    if (extension == ".woff2") return "font/woff2";
    if (extension == ".txt") return "text/plain; charset=utf-8";
    if (extension == ".png") return "image/png";
    if (extension == ".ico") return "image/x-icon";
    return nullptr; // other files are not served
}

// Plain names only: no "..", no hidden files, no backslashes, nothing absolute.
bool safeRelativePath(const std::string& path) {
    bool segmentStart = true;
    for (const char c : path) {
        if (c == '/') {
            if (segmentStart) return false;
            segmentStart = true;
            continue;
        }
        if (segmentStart && c == '.') return false;
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_' && c != '.') return false;
        segmentStart = false;
    }
    return !segmentStart;
}

class Site {
public:
    Site(const AuthServices& services, std::string directory)
        : services_(services), directory_(std::move(directory)) {}

    std::optional<User> currentUser(const httplib::Request& req) const {
        const auto session = services_.sessions.resolve(web::cookieValue(req, web::kSessionCookie));
        if (!session || !session->userId) return std::nullopt;
        auto user = services_.users.findById(*session->userId);
        if (!user || user->suspended) return std::nullopt;
        return user;
    }

    std::string homeOf(const User& user) const {
        if (user.role == Role::Admin) return "/admin";
        // Without an SMS driver no code can be sent, so nobody is held at the verification step.
        if (!user.phoneVerified && services_.otp.available()) return "/verify";
        return user.role == Role::Charity ? "/charity" : "/donor";
    }

    // The signed-in user's saved language and theme are written into <html> before first paint.
    void sendPage(httplib::Response& res, const std::string& name, const std::optional<User>& user,
                  int status = 200) const {
        auto html = readFile(fs::path(directory_) / "pages" / (name + ".html"));
        if (!html) {
            res.status = 500;
            res.set_content("Page is missing.", "text/plain; charset=utf-8");
            return;
        }
        const std::string marker = "<html lang=\"ar\" dir=\"rtl\">";
        const auto at = html->find(marker);
        if (user && at != std::string::npos) {
            const bool arabic = user->locale != "en";
            html->replace(at, marker.size(),
                          std::string("<html lang=\"") + (arabic ? "ar" : "en") + "\" dir=\"" +
                              (arabic ? "rtl" : "ltr") + "\" data-theme=\"" + user->theme +
                              "\" data-prefs=\"account\">");
        }
        res.status = status;
        res.set_header("Cache-Control", "no-store");
        res.set_content(*html, "text/html; charset=utf-8");
    }

    void sendFile(const httplib::Request& req, httplib::Response& res, const std::string& folder,
                  const char* cacheControl) const {
        const std::string relative = req.matches[1];
        const fs::path path = fs::path(directory_) / folder / relative;
        const char* type = contentType(path.extension().string());
        std::optional<std::string> content;
        if (type != nullptr && safeRelativePath(relative)) content = readFile(path);
        if (!content) return sendNotFoundPage(res, directory_);
        res.set_header("Cache-Control", cacheControl);
        res.set_content(*content, type);
    }

    void redirect(httplib::Response& res, const std::string& to) const {
        res.set_header("Cache-Control", "no-store");
        res.set_redirect(to);
    }

    const std::string& directory() const { return directory_; }

private:
    const AuthServices services_;
    const std::string directory_;
};

} // namespace

void sendNotFoundPage(httplib::Response& res, const std::string& directory) {
    res.status = 404;
    res.set_header("Cache-Control", "no-store");
    const auto html = readFile(fs::path(directory) / "pages" / "404.html");
    res.set_content(html.value_or("Not found"),
                    html ? "text/html; charset=utf-8" : "text/plain; charset=utf-8");
}

bool registerWebRoutes(httplib::Server& server, const AuthServices& services, const std::string& directory) {
    std::error_code error;
    if (!fs::is_directory(fs::path(directory) / "pages", error)) return false;
    const auto site = std::make_shared<const Site>(services, directory);

    server.Get("/", [site](const httplib::Request& req, httplib::Response& res) {
        const auto user = site->currentUser(req);
        site->redirect(res, user ? site->homeOf(*user) : "/login");
    });

    // Signed-out pages.
    for (const std::string name : {"login", "signup"}) {
        server.Get("/" + name, [site, name](const httplib::Request& req, httplib::Response& res) {
            const auto user = site->currentUser(req);
            if (user) return site->redirect(res, site->homeOf(*user));
            site->sendPage(res, name, user);
        });
    }

    // Signed-in pages: each user can only open the one that is their current home.
    for (const std::string name : {"verify", "donor", "charity"}) {
        server.Get("/" + name, [site, name](const httplib::Request& req, httplib::Response& res) {
            const auto user = site->currentUser(req);
            if (!user) return site->redirect(res, "/login");
            const std::string home = site->homeOf(*user);
            if (home != "/" + name) return site->redirect(res, home);
            site->sendPage(res, name, user);
        });
    }

    server.Get("/admin", [site](const httplib::Request& req, httplib::Response& res) {
        const auto user = site->currentUser(req);
        if (!user || user->role != Role::Admin) return sendNotFoundPage(res, site->directory());
        site->sendPage(res, "admin", user);
    });
    server.Get(R"(/admin-assets/(.*))", [site](const httplib::Request& req, httplib::Response& res) {
        const auto user = site->currentUser(req);
        if (!user || user->role != Role::Admin) return sendNotFoundPage(res, site->directory());
        site->sendFile(req, res, "admin-assets", "no-store");
    });

    server.Get(R"(/assets/(.*))", [site](const httplib::Request& req, httplib::Response& res) {
        site->sendFile(req, res, "assets", "no-cache");
    });

    // Everything else outside the API. Registered last, so the routes above win.
    server.Get(R"(/(?!api/).*)", [site](const httplib::Request&, httplib::Response& res) {
        sendNotFoundPage(res, site->directory());
    });
    return true;
}

} // namespace sofralink
