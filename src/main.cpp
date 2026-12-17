#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "sofralink/api/ApiServer.hpp"
#include "sofralink/config/Config.hpp"
#include "sofralink/services/DonationManager.hpp"
#include "sofralink/services/MatchingEngine.hpp"
#include "sofralink/services/RequestManager.hpp"
#include "sofralink/services/Validation.hpp"

#if SOFRALINK_HAS_JSON_STORAGE
#include "sofralink/storage/JsonStorage.hpp"
#endif
#if SOFRALINK_HAS_REPORT_SERVICE
#include "sofralink/services/ReportService.hpp"
#endif

namespace {

void printUsage() {
    std::cout << "Usage: SofraLink [--port N] [--host H] [--data DIR] [--frontend DIR]\n"
                 "  --port      HTTP port (default 8080)\n"
                 "  --host      bind address (default 127.0.0.1)\n"
                 "  --data      runtime data directory (default data/runtime)\n"
                 "  --frontend  folder served at / (default: ./frontend if it exists)\n";
}

} // namespace

int main(int argc, char** argv) {
    // Flags are the highest-priority configuration layer; see Config.hpp.
    const std::map<std::string, std::string> flags = {
        {"--port", "APP_PORT"}, {"--host", "APP_HOST"}, {"--data", "APP_DATA_DIR"},
        {"--frontend", "APP_FRONTEND_DIR"}};
    sofralink::ConfigSources sources;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        }
        const auto flag = flags.find(arg);
        if (flag == flags.end() || i + 1 >= argc) {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            printUsage();
            return 1;
        }
        sources.overrides[flag->second] = argv[++i];
    }

    const sofralink::ConfigResult loaded = sofralink::loadConfig(sources);
    if (!loaded.ok()) {
        std::cerr << "Invalid configuration:\n";
        for (const auto& error : loaded.errors) {
            std::cerr << "  - " << error << "\n";
        }
        return 1;
    }
    const std::string& host = loaded.config.host;
    const int port = loaded.config.port;
    const std::string& dataDirectory = loaded.config.dataDirectory;
    const std::string& frontendDirectory = loaded.config.frontendDirectory;

    sofralink::Validation validation;
    sofralink::DonationManager donations(validation);
    sofralink::RequestManager requests(validation);
    sofralink::MatchingEngine matchingEngine;

    sofralink::ApiServer::Dependencies dependencies{donations, requests, matchingEngine, nullptr, nullptr};
    std::vector<sofralink::MatchResult> loadedMatches;

#if SOFRALINK_HAS_JSON_STORAGE
    const sofralink::JsonStorage storage{std::filesystem::path(dataDirectory)};
    {
        std::vector<sofralink::Donation> savedDonations;
        std::vector<sofralink::FoodRequest> savedRequests;
        std::string error;
        // A failed load leaves the target untouched; refuse to start rather than overwrite data later.
        if (!storage.loadDonations(savedDonations, error) || !storage.loadRequests(savedRequests, error) ||
            !storage.loadMatches(loadedMatches, error)) {
            std::cerr << "Could not load saved data: " << error << "\n";
            return 1;
        }
        donations.replaceAllDonations(savedDonations);
        requests.replaceAllRequests(savedRequests);
    }
    dependencies.persist = [&storage](const std::vector<sofralink::Donation>& d,
                                      const std::vector<sofralink::FoodRequest>& r,
                                      const std::vector<sofralink::MatchResult>& m, std::string& error) {
        return storage.saveDonations(d, error) && storage.saveRequests(r, error) &&
               storage.saveMatches(m, error);
    };
    std::cout << "Persistence: JSON files in " << dataDirectory << "\n";
#else
    (void)dataDirectory;
    std::cout << "Persistence: OFF (JsonStorage not merged yet) - data is kept in memory only.\n";
#endif

#if SOFRALINK_HAS_REPORT_SERVICE
    const sofralink::ReportService reportService;
    dependencies.summarize = [&reportService](const std::vector<sofralink::Donation>& d,
                                              const std::vector<sofralink::FoodRequest>& r,
                                              const std::vector<sofralink::MatchResult>& m) {
        return reportService.generateSummary(d, r, m);
    };
#else
    std::cout << "Reports: OFF (ReportService not merged yet) - /api/reports/summary returns 501.\n";
#endif

    sofralink::ApiServer server(std::move(dependencies));
    server.setMatches(std::move(loadedMatches));
    if (!frontendDirectory.empty() && server.serveStaticFiles(frontendDirectory)) {
        std::cout << "Frontend: http://" << host << ":" << port << "/  (from " << frontendDirectory << ")\n";
    }
    std::cout << "SofraLink API listening on http://" << host << ":" << port << "/api/health" << std::endl;
    if (!server.listen(host, port)) {
        std::cerr << "Could not start the server on " << host << ":" << port << " (port in use?).\n";
        return 1;
    }
    return 0;
}
