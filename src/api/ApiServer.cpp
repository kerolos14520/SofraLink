#include "sofralink/api/ApiServer.hpp"

#include <iostream>

#include "sofralink/http/AuthRoutes.hpp"
#include "sofralink/http/WebRoutes.hpp"

#include <algorithm>
#include <exception>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "../services/DateUtils.hpp"
#include "sofralink/models/JsonConversion.hpp"

namespace sofralink {
namespace {

using nlohmann::json;

// ---------------------------------------------------------------- responses
void sendJson(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(), "application/json; charset=utf-8");
}

void sendOk(httplib::Response& res, const json& data, int status = 200,
            const std::string& message = "OK") {
    sendJson(res, status, {{"success", true}, {"data", data}, {"message", message}});
}

// Client errors (400/404/422): {"success":false,"errors":[...]} plus a "message" shortcut.
void sendFail(httplib::Response& res, int status, const std::vector<std::string>& errors) {
    sendJson(res, status,
             {{"success", false},
              {"errors", errors},
              {"message", errors.empty() ? std::string("Request failed") : errors.front()}});
}

void sendServerError(httplib::Response& res, const std::string& message = "Internal server error") {
    sendJson(res, 500, {{"success", false}, {"message", message}});
}

// ------------------------------------------------------------------ helpers
std::string trimmed(const std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

bool parseBody(const httplib::Request& req, httplib::Response& res, json& out) {
    out = json::parse(req.body, nullptr, /*allow_exceptions=*/false);
    if (out.is_discarded() || !out.is_object()) {
        sendFail(res, 400, {"Request body must be a valid JSON object."});
        return false;
    }
    return true;
}

// Route regex is (\d+); very long numbers cannot be ids, so treat them as "not found".
bool parseId(const httplib::Request& req, int& id) {
    const std::string text = req.matches[1];
    if (text.empty() || text.size() > 9) {
        return false;
    }
    id = std::stoi(text);
    return true;
}

// Donation workflow, forward only. Cancelling goes through POST /cancel instead.
bool isAllowedDonationTransition(DonationStatus from, DonationStatus to) {
    switch (from) {
        case DonationStatus::Submitted:
            return to == DonationStatus::UnderReview || to == DonationStatus::Accepted ||
                   to == DonationStatus::Rejected;
        case DonationStatus::UnderReview:
            return to == DonationStatus::Accepted || to == DonationStatus::Rejected;
        case DonationStatus::Accepted:
            return to == DonationStatus::Received;
        case DonationStatus::Received:
            return to == DonationStatus::Aggregated;
        case DonationStatus::Aggregated:
            return to == DonationStatus::Packed;
        case DonationStatus::Packed:
            return to == DonationStatus::HandedOver;
        case DonationStatus::HandedOver:
            return to == DonationStatus::Delivered;
        case DonationStatus::Delivered:
        case DonationStatus::Rejected:
        case DonationStatus::Cancelled:
            return false;
    }
    return false;
}

json toJsonArray(const std::vector<Donation>& items) {
    json array = json::array();
    for (const Donation& item : items) {
        array.push_back(toJson(item));
    }
    return array;
}
json toJsonArray(const std::vector<FoodRequest>& items) {
    json array = json::array();
    for (const FoodRequest& item : items) {
        array.push_back(toJson(item));
    }
    return array;
}
json toJsonArray(const std::vector<MatchResult>& items) {
    json array = json::array();
    for (const MatchResult& item : items) {
        array.push_back(toJson(item));
    }
    return array;
}

} // namespace

bool startsWith(const std::string& text, const char* prefix) {
    return text.rfind(prefix, 0) == 0;
}

// The prototype routes keep their open CORS policy and skip CSRF until the old frontend is replaced.
bool isLegacyRoute(const std::string& path) {
    for (const char* prefix : {"/api/health", "/api/donations", "/api/requests", "/api/matches",
                               "/api/reports"}) {
        if (startsWith(path, prefix)) return true;
    }
    return false;
}

void addSecurityHeaders(httplib::Server& server) {
    server.set_default_headers({{"X-Content-Type-Options", "nosniff"},
                                {"X-Frame-Options", "DENY"},
                                {"Referrer-Policy", "same-origin"},
                                {"Permissions-Policy", "camera=(), microphone=(), geolocation=()"}});
    server.set_post_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        if (!startsWith(req.path, "/api/")) {
            return;  // the old static pages use inline scripts and CDNs, which a CSP would break
        }
        res.set_header("Cache-Control", "no-store");
        res.set_header("Content-Security-Policy",
                       "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:; "
                       "object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'");
        if (isLegacyRoute(req.path)) {
            res.set_header("Access-Control-Allow-Origin", "*");
            res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS");
            res.set_header("Access-Control-Allow-Headers", "Content-Type");
        }
    });
}

// --------------------------------------------------------------------- Impl
struct ApiServer::Impl {
    explicit Impl(Dependencies deps) : dependencies(std::move(deps)) {}

    Dependencies dependencies;
    std::vector<MatchResult> matches;
    httplib::Server server;
    std::mutex mutex;  // the managers are not thread-safe; httplib serves requests on a thread pool

    // Runs `body` under the lock; any exception becomes a 500 JSON response.
    template <typename Fn>
    auto locked(Fn body) {
        return [this, body](const httplib::Request& req, httplib::Response& res) {
            std::lock_guard<std::mutex> guard(mutex);
            try {
                body(req, res);
            } catch (const std::exception&) {
                sendServerError(res);
            }
        };
    }

    // Saves everything via the optional persistence hook. Returns false (and writes a 500) on failure.
    bool persist(httplib::Response& res) {
        if (!dependencies.persist) {
            return true;
        }
        std::string error;
        if (dependencies.persist(dependencies.donations.getAllDonations(),
                                 dependencies.requests.getAllRequests(), matches, error)) {
            return true;
        }
        sendServerError(res, "Change was applied in memory but saving failed: " + error);
        return false;
    }

    void registerRoutes();
    void registerDonationRoutes();
    void registerRequestRoutes();
    void registerMatchAndReportRoutes();
};

void ApiServer::Impl::registerRoutes() {
    server.set_payload_max_length(1024 * 1024);

    addSecurityHeaders(server);
    server.Options(R"(/api/.*)", [](const httplib::Request&, httplib::Response& res) { res.status = 204; });

    server.set_error_handler([](const httplib::Request& req, httplib::Response& res) {
        if (req.path.rfind("/api/", 0) != 0 || !res.body.empty()) {
            return;  // static files / already-filled responses are left alone
        }
        const int status = res.status == 0 ? 404 : res.status;
        std::string message = "Request failed.";
        if (status == 404) {
            message = "Route not found.";
        } else if (status == 405) {
            message = "Method not allowed.";
        } else if (status == 400 || status == 411) {
            message = "Bad request (POST/PUT requests must send a body or Content-Length).";
        }
        sendFail(res, status, {message});
    });
    server.set_exception_handler([](const httplib::Request& req, httplib::Response& res, std::exception_ptr) {
        // The exception text can contain personal data, so only the route is logged.
        std::cerr << "Internal error in " << req.method << " " << req.path << std::endl;
        sendServerError(res);
    });

    server.Get("/api/health", locked([](const httplib::Request&, httplib::Response& res) {
                   sendOk(res, {{"status", "ok"}, {"service", "SofraLink API"}});
               }));

    registerDonationRoutes();
    registerRequestRoutes();
    registerMatchAndReportRoutes();
    if (dependencies.auth != nullptr) {
        registerAuthRoutes(server, *dependencies.auth);
    }
}

void ApiServer::Impl::registerDonationRoutes() {
    DonationManager& manager = dependencies.donations;

    server.Get("/api/donations", locked([this, &manager](const httplib::Request&, httplib::Response& res) {
                   sendOk(res, toJsonArray(manager.getAllDonations()));
               }));

    server.Post("/api/donations", locked([this, &manager](const httplib::Request& req, httplib::Response& res) {
                    json body;
                    if (!parseBody(req, res, body)) {
                        return;
                    }
                    Donation donation;
                    try {
                        applyJson(body, donation);
                    } catch (const std::invalid_argument& error) {
                        sendFail(res, 400, {error.what()});
                        return;
                    }
                    donation.targetOrganization = trimmed(donation.targetOrganization);
                    // Server-controlled fields: a new donation always starts as Submitted with its
                    // full quantity available; clients cannot choose id, status or createdAt.
                    donation.id = 0;
                    donation.status = DonationStatus::Submitted;
                    donation.availableQuantity = donation.totalQuantity;
                    donation.createdAt = detail::nowIsoTimestamp();

                    Donation created;
                    std::string error;
                    if (!manager.createDonation(donation, created, error)) {
                        sendFail(res, 422, {error});
                        return;
                    }
                    if (persist(res)) {
                        sendOk(res, toJson(created), 201, "Donation created");
                    }
                }));

    server.Get(R"(/api/donations/(\d+))", locked([&manager](const httplib::Request& req, httplib::Response& res) {
                   int id = 0;
                   std::optional<Donation> found;
                   if (parseId(req, id)) {
                       found = manager.getDonationById(id);
                   }
                   if (!found) {
                       sendFail(res, 404, {"Donation not found."});
                       return;
                   }
                   sendOk(res, toJson(*found));
               }));

    server.Put(R"(/api/donations/(\d+))", locked([this, &manager](const httplib::Request& req, httplib::Response& res) {
                   int id = 0;
                   std::optional<Donation> existing;
                   if (parseId(req, id)) {
                       existing = manager.getDonationById(id);
                   }
                   if (!existing) {
                       sendFail(res, 404, {"Donation not found."});
                       return;
                   }
                   json body;
                   if (!parseBody(req, res, body)) {
                       return;
                   }
                   Donation candidate = *existing;
                   try {
                       applyJson(body, candidate);
                   } catch (const std::invalid_argument& error) {
                       sendFail(res, 400, {error.what()});
                       return;
                   }
                   candidate.targetOrganization = trimmed(candidate.targetOrganization);

                   // "status" in the body moves the donation through its workflow. It is checked first so a
                   // rejected status change never leaves the other edits half-applied.
                   const bool statusChanges = body.contains("status") && candidate.status != existing->status;
                   if (statusChanges && !isAllowedDonationTransition(existing->status, candidate.status)) {
                       sendFail(res, 422, {"Status change " + toString(existing->status) + " -> " +
                                           toString(candidate.status) + " is not allowed."});
                       return;
                   }

                   std::string error;
                   if (!manager.updateDonation(id, candidate, error)) {
                       sendFail(res, 422, {error});
                       return;
                   }
                   if (statusChanges && !manager.updateDonationStatus(id, candidate.status, error)) {
                       sendFail(res, 422, {error});
                       return;
                   }
                   if (persist(res)) {
                       sendOk(res, toJson(*manager.getDonationById(id)), 200, "Donation updated");
                   }
               }));

    server.Post(R"(/api/donations/(\d+)/cancel)", locked([this, &manager](const httplib::Request& req, httplib::Response& res) {
                    int id = 0;
                    if (!parseId(req, id) || !manager.getDonationById(id)) {
                        sendFail(res, 404, {"Donation not found."});
                        return;
                    }
                    std::string error;
                    if (!manager.cancelDonation(id, error)) {
                        sendFail(res, 422, {error});
                        return;
                    }
                    if (persist(res)) {
                        sendOk(res, toJson(*manager.getDonationById(id)), 200, "Donation cancelled");
                    }
                }));
}

void ApiServer::Impl::registerRequestRoutes() {
    RequestManager& manager = dependencies.requests;

    server.Get("/api/requests", locked([&manager](const httplib::Request&, httplib::Response& res) {
                   sendOk(res, toJsonArray(manager.getAllRequests()));
               }));

    server.Post("/api/requests", locked([this, &manager](const httplib::Request& req, httplib::Response& res) {
                    json body;
                    if (!parseBody(req, res, body)) {
                        return;
                    }
                    FoodRequest request;
                    try {
                        applyJson(body, request);
                    } catch (const std::invalid_argument& error) {
                        sendFail(res, 400, {error.what()});
                        return;
                    }
                    request.id = 0;  // RequestManager also forces Pending + remainingQuantity = requestedQuantity

                    FoodRequest created;
                    std::string error;
                    if (!manager.createRequest(request, created, error)) {
                        sendFail(res, 422, {error});
                        return;
                    }
                    if (persist(res)) {
                        sendOk(res, toJson(created), 201, "Request created");
                    }
                }));

    server.Get(R"(/api/requests/(\d+))", locked([&manager](const httplib::Request& req, httplib::Response& res) {
                   int id = 0;
                   std::optional<FoodRequest> found;
                   if (parseId(req, id)) {
                       found = manager.getRequestById(id);
                   }
                   if (!found) {
                       sendFail(res, 404, {"Request not found."});
                       return;
                   }
                   sendOk(res, toJson(*found));
               }));

    server.Put(R"(/api/requests/(\d+))", locked([this, &manager](const httplib::Request& req, httplib::Response& res) {
                   int id = 0;
                   std::optional<FoodRequest> existing;
                   if (parseId(req, id)) {
                       existing = manager.getRequestById(id);
                   }
                   if (!existing) {
                       sendFail(res, 404, {"Request not found."});
                       return;
                   }
                   json body;
                   if (!parseBody(req, res, body)) {
                       return;
                   }
                   FoodRequest candidate = *existing;
                   try {
                       applyJson(body, candidate);
                   } catch (const std::invalid_argument& error) {
                       sendFail(res, 400, {error.what()});
                       return;
                   }

                   std::string error;
                   if (!manager.updateRequest(id, candidate, error)) {
                       sendFail(res, 422, {error});
                       return;
                   }
                   // "status" in the body asks RequestManager for a status change (e.g. Pending -> Approved);
                   // the manager decides which transitions are legal.
                   if (body.contains("status") && candidate.status != existing->status &&
                       !manager.updateRequestStatus(id, candidate.status, error)) {
                       sendFail(res, 422, {error});
                       return;
                   }
                   if (persist(res)) {
                       sendOk(res, toJson(*manager.getRequestById(id)), 200, "Request updated");
                   }
               }));

    server.Post(R"(/api/requests/(\d+)/cancel)", locked([this, &manager](const httplib::Request& req, httplib::Response& res) {
                    int id = 0;
                    if (!parseId(req, id) || !manager.getRequestById(id)) {
                        sendFail(res, 404, {"Request not found."});
                        return;
                    }
                    std::string error;
                    if (!manager.cancelRequest(id, error)) {
                        sendFail(res, 422, {error});
                        return;
                    }
                    if (persist(res)) {
                        sendOk(res, toJson(*manager.getRequestById(id)), 200, "Request cancelled");
                    }
                }));
}

void ApiServer::Impl::registerMatchAndReportRoutes() {
    // Proposals only: nothing is reserved, allocated, approved or delivered by running the engine.
    server.Post("/api/matches/run", locked([this](const httplib::Request&, httplib::Response& res) {
                    std::vector<MatchResult> proposals = dependencies.matchingEngine.generateMatches(
                        dependencies.donations.getAllDonations(), dependencies.requests.getAllRequests());

                    // A new run replaces the previous (unreviewed) proposals; any non-proposed match is kept.
                    int maxId = 0;
                    std::vector<MatchResult> kept;
                    for (const MatchResult& match : matches) {
                        maxId = std::max(maxId, match.matchId);
                        if (match.status != MatchStatus::Proposed) {
                            kept.push_back(match);
                        }
                    }
                    for (MatchResult& proposal : proposals) {
                        proposal.matchId = ++maxId;  // unique across the whole stored history
                    }
                    matches = kept;
                    matches.insert(matches.end(), proposals.begin(), proposals.end());

                    if (persist(res)) {
                        sendOk(res, toJsonArray(proposals), 200,
                               std::to_string(proposals.size()) + " proposed match(es) generated");
                    }
                }));

    server.Get("/api/matches", locked([this](const httplib::Request&, httplib::Response& res) {
                   sendOk(res, toJsonArray(matches));
               }));

    server.Get("/api/reports/summary", locked([this](const httplib::Request&, httplib::Response& res) {
                   if (!dependencies.summarize) {
                       sendJson(res, 501, {{"success", false},
                                           {"message", "Report service is not available in this build yet."}});
                       return;
                   }
                   sendOk(res, toJson(dependencies.summarize(dependencies.donations.getAllDonations(),
                                                             dependencies.requests.getAllRequests(), matches)));
               }));
}

// ---------------------------------------------------------------- ApiServer
ApiServer::ApiServer(Dependencies dependencies) : impl_(std::make_unique<Impl>(std::move(dependencies))) {
    impl_->registerRoutes();
}

ApiServer::~ApiServer() {
    stop();
}

void ApiServer::setMatches(std::vector<MatchResult> matches) {
    std::lock_guard<std::mutex> guard(impl_->mutex);
    impl_->matches = std::move(matches);
}

bool ApiServer::serveStaticFiles(const std::string& directory) {
    if (impl_->dependencies.auth == nullptr) return false;
    return registerWebRoutes(impl_->server, *impl_->dependencies.auth, directory);
}

bool ApiServer::listen(const std::string& host, int port) {
    return impl_->server.listen(host, port);
}

int ApiServer::bindToAnyPort(const std::string& host) {
    return impl_->server.bind_to_any_port(host);
}

bool ApiServer::listenAfterBind() {
    return impl_->server.listen_after_bind();
}

void ApiServer::waitUntilReady() {
    impl_->server.wait_until_ready();
}

void ApiServer::stop() {
    impl_->server.stop();
}

} // namespace sofralink
