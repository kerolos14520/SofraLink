#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace sofralink {

enum class SmsDriver { Mock, Twilio };

// Application settings. Precedence: command line > environment > .env file > default.
// Empty values count as "not set".
struct Config {
    std::string host = "127.0.0.1";          // APP_HOST
    int port = 8080;                         // APP_PORT
    std::string dataDirectory = "data/runtime"; // APP_DATA_DIR
    std::string frontendDirectory;           // APP_FRONTEND_DIR ("" = serve no files)
    std::string appBaseUrl;                  // APP_BASE_URL
    std::string migrationsDirectory = "db/migrations"; // APP_MIGRATIONS_DIR
    std::optional<std::string> databaseUrl;  // DATABASE_URL (secret, required to run)
    SmsDriver smsDriver = SmsDriver::Mock;   // SMS_DRIVER
    std::string twilioAccountSid;            // TWILIO_ACCOUNT_SID (secret)
    std::string twilioAuthToken;             // TWILIO_AUTH_TOKEN (secret)
    std::string twilioFrom;                  // TWILIO_FROM

    // One line per setting, safe to log: secrets are only shown as set / not set.
    std::string describe() const;
};

using EnvLookup = std::function<std::optional<std::string>(const std::string&)>;

struct ConfigSources {
    std::map<std::string, std::string> overrides; // command line, keyed like the variables
    EnvLookup environment;                        // empty = the process environment
    std::string dotEnvPath = ".env";              // a missing file is not an error
};

struct ConfigResult {
    Config config;
    std::vector<std::string> errors; // never contain configured values

    bool ok() const { return errors.empty(); }
};

ConfigResult loadConfig(const ConfigSources& sources);

} // namespace sofralink
