#pragma once

#include <memory>
#include <string>

namespace sofralink {

struct AuthServices; // sofralink/http/AuthRoutes.hpp

// The HTTP server: security headers, the API (docs/api-contract.md) and the web pages.
// It holds no business rules; the route files translate between HTTP and the services.
class ApiServer {
public:
    // Without `auth` only the health check exists. `auth` must outlive the server.
    explicit ApiServer(const AuthServices* auth = nullptr);
    ~ApiServer();
    ApiServer(const ApiServer&) = delete;
    ApiServer& operator=(const ApiServer&) = delete;

    // Serves the pages and assets from `directory`. False if it is not a frontend folder.
    bool serveFrontend(const std::string& directory);

    bool listen(const std::string& host, int port); // blocks until stop()
    int bindToAnyPort(const std::string& host);     // returns the port, or -1
    bool listenAfterBind();                         // blocks until stop()
    void waitUntilReady();
    void stop();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace sofralink
