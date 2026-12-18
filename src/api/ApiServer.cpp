#include "sofralink/api/ApiServer.hpp"

#include <iostream>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "sofralink/http/AuthRoutes.hpp"
#include "sofralink/http/HttpUtil.hpp"
#include "sofralink/http/WebRoutes.hpp"

namespace sofralink {
namespace {

constexpr std::size_t kMaxBodyBytes = 64 * 1024;

bool isApi(const httplib::Request& req) { return req.path.rfind("/api/", 0) == 0; }

// Same origin only (no CORS), no inline code and no third parties (docs/PRODUCT_SPEC.md §7).
void addSecurityHeaders(httplib::Server& server) {
    server.set_default_headers(
        {{"Content-Security-Policy",
          "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:; "
          "object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'"},
         {"X-Content-Type-Options", "nosniff"},
         {"X-Frame-Options", "DENY"},
         {"Referrer-Policy", "same-origin"},
         {"Permissions-Policy", "camera=(), microphone=(), geolocation=()"}});
    server.set_post_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        if (isApi(req)) res.set_header("Cache-Control", "no-store");
    });
}

// cpp-httplib's default is SO_REUSEPORT, which lets a second copy listen on the same port and
// splits requests between the two. SO_REUSEADDR still allows an immediate restart.
void claimPortExclusively(httplib::Server& server) {
#ifdef _WIN32
    static_cast<void>(server); // the library default is already exclusive on Windows
#else
    server.set_socket_options([](socket_t sock) {
        const int enabled = 1;
        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));
    });
#endif
}

void addErrorHandlers(httplib::Server& server) {
    server.set_error_handler([](const httplib::Request& req, httplib::Response& res) {
        if (!isApi(req) || !res.body.empty()) return; // pages and filled responses are left alone
        const int status = res.status == 0 ? 404 : res.status;
        if (status == 413) return web::sendError(res, status, "too_large", "The request is too large.");
        if (status == 404) return web::sendError(res, status, "not_found", "Route not found.");
        web::sendError(res, status, "invalid", "Bad request.");
    });
    server.set_exception_handler([](const httplib::Request& req, httplib::Response& res, std::exception_ptr) {
        // The exception text can contain personal data, so only the route is logged.
        std::cerr << "Internal error in " << req.method << " " << req.path << std::endl;
        web::sendError(res, 500, "server", "Internal server error");
    });
}

} // namespace

struct ApiServer::Impl {
    const AuthServices* auth = nullptr;
    httplib::Server server;
};

ApiServer::ApiServer(const AuthServices* auth) : impl_(std::make_unique<Impl>()) {
    impl_->auth = auth;
    httplib::Server& server = impl_->server;
    server.set_payload_max_length(kMaxBodyBytes);
    claimPortExclusively(server);
    addSecurityHeaders(server);
    addErrorHandlers(server);
    server.Get("/api/health", [](const httplib::Request&, httplib::Response& res) {
        web::sendData(res, {{"status", "ok"}, {"service", "SofraLink API"}});
    });
    if (auth != nullptr) registerAuthRoutes(server, *auth);
}

ApiServer::~ApiServer() { stop(); }

bool ApiServer::serveFrontend(const std::string& directory) {
    return impl_->auth != nullptr && registerWebRoutes(impl_->server, *impl_->auth, directory);
}

bool ApiServer::listen(const std::string& host, int port) { return impl_->server.listen(host, port); }
int ApiServer::bindToAnyPort(const std::string& host) { return impl_->server.bind_to_any_port(host); }
bool ApiServer::listenAfterBind() { return impl_->server.listen_after_bind(); }
void ApiServer::waitUntilReady() { impl_->server.wait_until_ready(); }
void ApiServer::stop() { impl_->server.stop(); }

} // namespace sofralink
