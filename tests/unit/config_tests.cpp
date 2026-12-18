#include "sofralink/config/Config.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

using namespace sofralink;

namespace {

const std::string kDotEnv = "config_tests.env";

ConfigResult load(const std::string& dotEnv, const std::map<std::string, std::string>& environment = {},
                  const std::map<std::string, std::string>& overrides = {}) {
    std::ofstream(kDotEnv) << dotEnv;
    ConfigSources sources;
    sources.dotEnvPath = kDotEnv;
    sources.overrides = overrides;
    sources.environment = [environment](const std::string& key) -> std::optional<std::string> {
        const auto it = environment.find(key);
        if (it == environment.end()) return std::nullopt;
        return it->second;
    };
    return loadConfig(sources);
}

bool mentions(const ConfigResult& result, const std::string& text) {
    for (const auto& error : result.errors) {
        if (error.find(text) != std::string::npos) return true;
    }
    return false;
}

} // namespace

int main() {
    // Defaults, including when there is no .env file.
    ConfigSources none;
    none.dotEnvPath = "does-not-exist.env";
    none.environment = [](const std::string&) { return std::optional<std::string>{}; };
    const ConfigResult defaults = loadConfig(none);
    assert(defaults.ok());
    assert(defaults.config.host == "127.0.0.1" && defaults.config.port == 8080);
    assert(defaults.config.migrationsDirectory == "db/migrations");
    assert(defaults.config.appBaseUrl == "http://localhost:8080");
    assert(!defaults.config.databaseUrl);
    assert(defaults.config.smsDriver == SmsDriver::Mock);

    // .env syntax: BOM, comments, blank lines, export, quotes, CRLF, '#' inside values.
    const ConfigResult parsed = load("\xEF\xBB\xBF# comment\r\n\r\nexport APP_PORT = 9000\r\n"
                                     "APP_HOST=\"0.0.0.0\"\r\n"
                                     "DATABASE_URL='postgresql://u:p#w=d@localhost/db'\n"
                                     "APP_MIGRATIONS_DIR=\n");
    assert(parsed.ok());
    assert(parsed.config.port == 9000 && parsed.config.host == "0.0.0.0");
    assert(*parsed.config.databaseUrl == "postgresql://u:p#w=d@localhost/db");
    assert(parsed.config.migrationsDirectory == "db/migrations");
    assert(parsed.config.appBaseUrl == "http://localhost:9000");

    // Precedence: command line > environment > .env; an empty variable does not hide the file.
    assert(load("APP_PORT=1000", {{"APP_PORT", "2000"}}).config.port == 2000);
    assert(load("APP_PORT=1000", {{"APP_PORT", "2000"}}, {{"APP_PORT", "3000"}}).config.port == 3000);
    assert(load("APP_PORT=1000", {{"APP_PORT", ""}}).config.port == 1000);
    assert(load("APP_PORT=oops", {}, {{"APP_PORT", "3000"}}).ok());

    // Invalid values are all reported at once.
    for (const char* port : {"0", "65536", "-1", "80abc", "99999999999"}) {
        assert(mentions(load("", {{"APP_PORT", port}}), "APP_PORT"));
    }
    const ConfigResult bad =
        load("APP_BASE_URL=example.com\nDATABASE_URL=mysql://x\nSMS_DRIVER=pigeon\n");
    assert(bad.errors.size() == 3);
    assert(mentions(load("just a line"), "line 1"));
    assert(mentions(load("=value"), "line 1"));
    assert(mentions(load("\nAPP_HOST=\"open"), "line 2"));

    // Twilio needs all three settings.
    const ConfigResult twilio = load("SMS_DRIVER=twilio\nTWILIO_ACCOUNT_SID=sid\n");
    assert(twilio.errors.size() == 2);
    assert(mentions(twilio, "TWILIO_AUTH_TOKEN") && mentions(twilio, "TWILIO_FROM"));

    // Secrets never appear in the loggable summary or in error messages.
    const ConfigResult secrets = load("SMS_DRIVER=twilio\nTWILIO_ACCOUNT_SID=topsecret-sid\n"
                                      "TWILIO_AUTH_TOKEN=topsecret-token\nTWILIO_FROM=+10000000000\n"
                                      "DATABASE_URL=postgresql://u:topsecret-pw@localhost/db\n");
    assert(secrets.ok());
    assert(secrets.config.describe().find("topsecret") == std::string::npos);
    for (const auto& error :
         load("DATABASE_URL=topsecret\nTWILIO_AUTH_TOKEN=\"topsecret\nSMS_DRIVER=topsecret\n").errors) {
        assert(error.find("topsecret") == std::string::npos);
    }

    std::filesystem::remove(kDotEnv);
    return 0;
}
