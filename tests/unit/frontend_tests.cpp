// Static checks on the frontend: both languages are complete and no page breaks the CSP.
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

namespace {

const fs::path kFrontend = fs::path(SOFRALINK_SOURCE_DIR) / "frontend";

std::string read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    assert(file);
    std::ostringstream content;
    content << file.rdbuf();
    return content.str();
}

// Keys of the public and admin dictionaries of one language.
std::set<std::string> keys(const std::string& language) {
    std::set<std::string> result;
    for (const char* folder : {"assets/i18n", "admin-assets/i18n"}) {
        const auto json = nlohmann::json::parse(read(kFrontend / folder / (language + ".json")));
        for (const auto& [key, value] : json.items()) {
            assert(value.is_string() && !value.get<std::string>().empty());
            result.insert(key);
        }
    }
    return result;
}

bool known(const std::set<std::string>& dictionary, const std::string& key, const fs::path& file) {
    if (dictionary.count(key) != 0) return true;
    std::cerr << file.filename().string() << ": missing translation " << key << "\n";
    return false;
}

// Every first-group match of `pattern` in `text`.
std::set<std::string> matches(const std::string& text, const std::regex& pattern) {
    std::set<std::string> found;
    for (std::sregex_iterator it(text.begin(), text.end(), pattern), end; it != end; ++it) {
        found.insert((*it)[1].str());
    }
    return found;
}

} // namespace

int main() {
    const auto arabic = keys("ar");
    assert(arabic == keys("en"));

    const std::regex textKey("data-i18n=\"([^\"]+)\"");
    const std::regex attributeKeys("data-i18n-attr=\"[a-z-]+:([^\";]+)\"");
    const std::regex codeKey("\\bt\\(\"([a-zA-Z0-9_.]+)\"");
    const std::regex inlineStyle("(<style|\\sstyle=|\\son[a-z]+=)");
    const std::regex inlineScript("<script(?![^>]*\\bsrc=)");
    const std::regex externalUrl("(?:src|href)=\"(https?:|//)");

    int pages = 0;
    bool complete = true;
    for (const auto& entry : fs::recursive_directory_iterator(kFrontend)) {
        const std::string extension = entry.path().extension().string();
        if (extension == ".html") {
            ++pages;
            const std::string html = read(entry.path());
            for (const auto& pattern : {textKey, attributeKeys}) {
                for (const auto& key : matches(html, pattern)) complete &= known(arabic, key, entry.path());
            }
            assert(!std::regex_search(html, inlineStyle));
            assert(!std::regex_search(html, inlineScript));
            assert(!std::regex_search(html, externalUrl));
            // The server rewrites this exact tag with the user's preferences.
            assert(html.find("<html lang=\"ar\" dir=\"rtl\">") != std::string::npos);
        } else if (extension == ".js") {
            const std::string script = read(entry.path());
            for (const auto& key : matches(script, codeKey)) complete &= known(arabic, key, entry.path());
            assert(script.find("innerHTML") == std::string::npos ||
                   script.find("never innerHTML") != std::string::npos);
        }
    }
    assert(pages >= 7);

    // Every error code the API can return has a message (docs/api-contract.md).
    for (const char* code : {"required", "invalid", "too_short", "too_long", "too_common", "contains_phone",
                             "taken", "invalid_credentials", "unauthenticated", "csrf", "origin", "suspended",
                             "bad_json", "not_found", "too_large", "rate_limited", "sms_unavailable", "network", "server"}) {
        complete &= known(arabic, std::string("error.") + code, "api-contract.md");
    }

    // Governorate names match the database seed.
    const std::string seed = read(fs::path(SOFRALINK_SOURCE_DIR) / "db/migrations/0001_core_auth.sql");
    const auto ar = nlohmann::json::parse(read(kFrontend / "assets/i18n/ar.json"));
    const auto en = nlohmann::json::parse(read(kFrontend / "assets/i18n/en.json"));
    for (int id = 1; id <= 27; ++id) {
        const std::string key = "gov." + std::to_string(id);
        assert(seed.find("(" + std::to_string(id) + ", '" + en.at(key).get<std::string>() + "', '" +
                         ar.at(key).get<std::string>() + "')") != std::string::npos);
    }
    assert(complete);
    return 0;
}
