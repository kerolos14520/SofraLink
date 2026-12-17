#include "sofralink/config/Config.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace sofralink {
namespace {

using Values = std::map<std::string, std::string>;

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.rfind(prefix, 0) == 0;
}

// KEY=VALUE lines; "#" starts a comment only at the beginning of a line, so passwords may contain it.
// Errors name the line number only: the line itself may hold a secret.
Values readDotEnv(const std::string& path, std::vector<std::string>& errors) {
    Values values;
    std::error_code code;
    if (!std::filesystem::exists(path, code)) return values;
    std::ifstream file(path);
    if (!std::filesystem::is_regular_file(path, code) || !file) {
        errors.push_back("Cannot read " + path);
        return values;
    }

    std::string line;
    for (int number = 1; std::getline(file, line); ++number) {
        if (number == 1 && startsWith(line, "\xEF\xBB\xBF")) line.erase(0, 3);
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (startsWith(line, "export ")) line = trim(line.substr(7));

        const auto equals = line.find('=');
        const std::string key = equals == std::string::npos ? "" : trim(line.substr(0, equals));
        const std::string where = path + " line " + std::to_string(number) + ": ";
        if (key.empty()) {
            errors.push_back(where + "expected KEY=VALUE");
            continue;
        }
        std::string value = trim(line.substr(equals + 1));
        if (!value.empty() && (value[0] == '"' || value[0] == '\'')) {
            if (value.size() < 2 || value.back() != value[0]) {
                errors.push_back(where + "unterminated quoted value");
                continue;
            }
            value = value.substr(1, value.size() - 2);
        }
        values[key] = value;
    }
    return values;
}

std::optional<std::string> processEnvironment(const std::string& key) {
    const char* value = std::getenv(key.c_str());
    if (value == nullptr) return std::nullopt;
    return std::string(value);
}

bool parsePort(const std::string& text, int& port) {
    if (text.empty() || text.size() > 5 || text.find_first_not_of("0123456789") != std::string::npos) {
        return false;
    }
    const int value = std::stoi(text);
    if (value < 1 || value > 65535) return false;
    port = value;
    return true;
}

} // namespace

ConfigResult loadConfig(const ConfigSources& sources) {
    ConfigResult result;
    Config& config = result.config;
    const Values dotEnv = readDotEnv(sources.dotEnvPath, result.errors);
    const EnvLookup environment = sources.environment ? sources.environment : processEnvironment;

    const auto get = [&](const std::string& key) -> std::string {
        const auto override = sources.overrides.find(key);
        if (override != sources.overrides.end() && !override->second.empty()) return override->second;
        const auto fromEnvironment = environment(key);
        if (fromEnvironment && !fromEnvironment->empty()) return *fromEnvironment;
        const auto fromFile = dotEnv.find(key);
        return fromFile != dotEnv.end() ? fromFile->second : "";
    };
    const auto assignIfSet = [&](const std::string& key, std::string& target) {
        const std::string value = get(key);
        if (!value.empty()) target = value;
    };

    assignIfSet("APP_HOST", config.host);
    assignIfSet("APP_DATA_DIR", config.dataDirectory);
    assignIfSet("APP_MIGRATIONS_DIR", config.migrationsDirectory);

    std::error_code code;
    if (std::filesystem::exists("frontend", code)) config.frontendDirectory = "frontend";
    assignIfSet("APP_FRONTEND_DIR", config.frontendDirectory);

    const std::string port = get("APP_PORT");
    if (!port.empty() && !parsePort(port, config.port)) {
        result.errors.push_back("APP_PORT (--port) must be a whole number from 1 to 65535");
    }

    config.appBaseUrl = "http://localhost:" + std::to_string(config.port);
    assignIfSet("APP_BASE_URL", config.appBaseUrl);
    if (!startsWith(config.appBaseUrl, "http://") && !startsWith(config.appBaseUrl, "https://")) {
        result.errors.push_back("APP_BASE_URL must start with http:// or https://");
    }

    const std::string databaseUrl = get("DATABASE_URL");
    if (!databaseUrl.empty()) {
        if (!startsWith(databaseUrl, "postgresql://") && !startsWith(databaseUrl, "postgres://")) {
            result.errors.push_back("DATABASE_URL must start with postgresql:// or postgres://");
        }
        config.databaseUrl = databaseUrl;
    }

    config.twilioAccountSid = get("TWILIO_ACCOUNT_SID");
    config.twilioAuthToken = get("TWILIO_AUTH_TOKEN");
    config.twilioFrom = get("TWILIO_FROM");

    const std::string driver = get("SMS_DRIVER");
    if (driver == "twilio") {
        config.smsDriver = SmsDriver::Twilio;
        const std::pair<const char*, const std::string*> required[] = {
            {"TWILIO_ACCOUNT_SID", &config.twilioAccountSid},
            {"TWILIO_AUTH_TOKEN", &config.twilioAuthToken},
            {"TWILIO_FROM", &config.twilioFrom}};
        for (const auto& [name, value] : required) {
            if (value->empty()) {
                result.errors.push_back(std::string(name) + " is required when SMS_DRIVER=twilio");
            }
        }
    } else if (!driver.empty() && driver != "mock") {
        result.errors.push_back("SMS_DRIVER must be \"mock\" or \"twilio\"");
    }

    return result;
}

std::string Config::describe() const {
    const auto state = [](bool set) { return set ? "set" : "not set"; };
    std::ostringstream out;
    out << "APP_HOST=" << host << '\n'
        << "APP_PORT=" << port << '\n'
        << "APP_DATA_DIR=" << dataDirectory << '\n'
        << "APP_FRONTEND_DIR=" << frontendDirectory << '\n'
        << "DATABASE_URL: " << state(databaseUrl.has_value()) << '\n'
        << "SMS_DRIVER=" << (smsDriver == SmsDriver::Twilio ? "twilio" : "mock") << '\n'
        << "Twilio credentials: " << state(!twilioAccountSid.empty() && !twilioAuthToken.empty()) << '\n';
    return out.str();
}

} // namespace sofralink
