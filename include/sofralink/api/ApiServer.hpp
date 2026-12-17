#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "sofralink/models/Donation.hpp"
#include "sofralink/models/FoodRequest.hpp"
#include "sofralink/models/MatchResult.hpp"
#include "sofralink/models/ReportSummary.hpp"
#include "sofralink/services/DonationManager.hpp"
#include "sofralink/services/MatchingEngine.hpp"
#include "sofralink/services/RequestManager.hpp"

namespace sofralink {

struct AuthServices; // sofralink/http/AuthRoutes.hpp

// REST API (see docs/api-contract.md). It owns no business rules: every route calls
// DonationManager / RequestManager / Validation / MatchingEngine, and only translates
// between HTTP/JSON and those services.
class ApiServer {
public:
    using PersistFn = std::function<bool(const std::vector<Donation>&, const std::vector<FoodRequest>&,
                                         const std::vector<MatchResult>&, std::string& errorMessage)>;
    using SummaryFn = std::function<ReportSummary(const std::vector<Donation>&, const std::vector<FoodRequest>&,
                                                  const std::vector<MatchResult>&)>;

    struct Dependencies {
        DonationManager& donations;          // must outlive the server
        RequestManager& requests;            // must outlive the server
        const MatchingEngine& matchingEngine;  // must outlive the server
        PersistFn persist;   // optional: called after every successful change (e.g. JsonStorage)
        SummaryFn summarize;  // optional: backs GET /api/reports/summary (e.g. ReportService)
        const AuthServices* auth = nullptr;  // optional: enables /api/auth/*
    };

    explicit ApiServer(Dependencies dependencies);
    ~ApiServer();
    ApiServer(const ApiServer&) = delete;
    ApiServer& operator=(const ApiServer&) = delete;

    // Used at start-up to restore previously saved matches.
    void setMatches(std::vector<MatchResult> matches);

    // Optionally serve the static frontend (index.html, pages/, assets/) from `directory`.
    bool serveStaticFiles(const std::string& directory);

    bool listen(const std::string& host, int port);       // blocks until stop()
    int bindToAnyPort(const std::string& host);           // returns the port, or -1
    bool listenAfterBind();                               // blocks until stop()
    void waitUntilReady();
    void stop();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace sofralink
