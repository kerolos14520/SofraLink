#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

#include "sofralink/api/ApiServer.hpp"
#include "sofralink/config/Config.hpp"
#include "sofralink/db/MigrationRunner.hpp"
#include "sofralink/http/AuthRoutes.hpp"
#include "sofralink/repositories/PgRepositories.hpp"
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
                 "       SofraLink --migrate\n"
                 "       SofraLink --create-admin --phone NUMBER --name NAME\n"
                 "  --migrate       apply database migrations and exit\n"
                 "  --create-admin  add an administrator; the password is asked for, or read from\n"
                 "                  SOFRALINK_ADMIN_PASSWORD\n"
                 "  --port      HTTP port (default 8080)\n"
                 "  --host      bind address (default 127.0.0.1)\n"
                 "  --data      runtime data directory (default data/runtime)\n"
                 "  --frontend  folder served at / (default: ./frontend if it exists)\n";
}

// Reads a line without showing it on screen.
std::string readSecret(const std::string& prompt) {
    std::cout << prompt << std::flush;
    std::string value;
#ifdef _WIN32
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    const bool console = GetConsoleMode(input, &mode) != 0;
    if (console) SetConsoleMode(input, mode & ~ENABLE_ECHO_INPUT);
    std::getline(std::cin, value);
    if (console) SetConsoleMode(input, mode);
#else
    termios original{};
    const bool terminal = tcgetattr(STDIN_FILENO, &original) == 0;
    if (terminal) {
        termios hidden = original;
        hidden.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &hidden);
    }
    std::getline(std::cin, value);
    if (terminal) tcsetattr(STDIN_FILENO, TCSAFLUSH, &original);
#endif
    std::cout << "\n";
    return value;
}

int createAdmin(sofralink::AuthService& auth, std::string phone, std::string name) {
    std::string password;
    if (const char* fromEnvironment = std::getenv("SOFRALINK_ADMIN_PASSWORD")) {
        password = fromEnvironment;
    } else {
        password = readSecret("Admin password (10+ characters): ");
        if (readSecret("Repeat the password: ") != password) {
            std::cerr << "The passwords do not match.\n";
            return 1;
        }
    }
    const auto errors = sofralink::validateAdmin(phone, name, password);
    if (!errors.empty()) {
        for (const auto& error : errors) {
            std::cerr << "Invalid " << error.field << ": " << error.code << "\n";
        }
        return 1;
    }
    if (auth.createAdmin(phone, name, password).status != sofralink::AuthStatus::Ok) {
        std::cerr << "An account with this phone number already exists.\n";
        return 1;
    }
    std::cout << "Administrator created.\n";
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    // Flags are the highest-priority configuration layer; see Config.hpp.
    const std::map<std::string, std::string> flags = {
        {"--port", "APP_PORT"}, {"--host", "APP_HOST"}, {"--data", "APP_DATA_DIR"},
        {"--frontend", "APP_FRONTEND_DIR"}};
    sofralink::ConfigSources sources;
    bool migrateOnly = false;
    bool adminCommand = false;
    std::string adminPhone;
    std::string adminName;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        }
        if (arg == "--migrate") {
            migrateOnly = true;
            continue;
        }
        if (arg == "--create-admin") {
            adminCommand = true;
            continue;
        }
        if ((arg == "--phone" || arg == "--name") && i + 1 < argc) {
            (arg == "--phone" ? adminPhone : adminName) = argv[++i];
            continue;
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

    if (!loaded.config.databaseUrl) {
        std::cerr << "DATABASE_URL is not set. Copy .env.example to .env and fill it in (see README).\n";
        return 1;
    }

    sofralink::Database database(*loaded.config.databaseUrl);
    try {
        for (const auto& version : sofralink::runMigrations(database, loaded.config.migrationsDirectory)) {
            std::cout << "Applied migration " << version << "\n";
        }
    } catch (const pqxx::broken_connection&) {
        // libpq's message can include connection details.
        std::cerr << "Cannot connect to the database. Check DATABASE_URL and that PostgreSQL is running.\n";
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "Database migration failed: " << error.what() << "\n";
        return 1;
    }
    if (migrateOnly) {
        std::cout << "Database is up to date.\n";
        return 0;
    }

    const sofralink::Clock clock = sofralink::systemNow;
    sofralink::PgUserRepository users(database);
    sofralink::PgSessionRepository sessionRows(database);
    sofralink::PgOtpRepository otpRows(database);
    sofralink::PgRateLimitRepository limitRows(database);
    sofralink::PgAuditRepository audit(database);
    const sofralink::PasswordHasher hasher;
    sofralink::RateLimiter limiter(limitRows, clock);
    sofralink::AuthService auth(users, audit, limiter, hasher, clock);
    if (adminCommand) {
        try {
            return createAdmin(auth, adminPhone, adminName);
        } catch (const std::exception&) {
            std::cerr << "Could not create the administrator (database error).\n";
            return 1;
        }
    }
    sofralink::SessionService sessions(sessionRows, clock);
    // The console sender prints codes, so it is never used when a real driver is selected.
    sofralink::ConsoleOtpSender consoleSender;
    const bool mockSms = loaded.config.smsDriver == sofralink::SmsDriver::Mock;
    sofralink::MockOtpInbox inbox(&consoleSender);
    sofralink::OtpService otp(otpRows, users, limiter, mockSms ? &inbox : nullptr, clock);
    const sofralink::AuthServices authServices{auth, sessions, otp, users, loaded.config.appBaseUrl,
                                               mockSms ? &inbox : nullptr};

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

    dependencies.auth = &authServices;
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
