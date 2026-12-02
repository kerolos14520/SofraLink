#include "sofralink/storage/JsonStorage.hpp"

#include <fstream>
#include <stdexcept>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

#include "sofralink/models/JsonConversion.hpp"

// NOTE: this file reads the data directory from a private member named
// `dataDirectory_` of JsonStorage (see the constructor at the bottom).

namespace sofralink {
namespace {

constexpr int kSchemaVersion = 1;

// Writes {"schemaVersion":1,"records":[...]} to <directory>/<fileName>.
// The data goes to "<fileName>.tmp" first and is renamed over the real file, so a
// crash or full disk in the middle of a save never leaves a half-written file.
template <typename Record>
bool saveRecords(const std::filesystem::path& directory, const char* fileName,
                 const std::vector<Record>& records, std::string& errorMessage) {
    errorMessage.clear();
    const std::filesystem::path target = directory / fileName;
    std::filesystem::path temp = target;
    temp += ".tmp";
    try {
        std::error_code ec;
        std::filesystem::create_directories(directory, ec);
        if (ec) {
            errorMessage = "Cannot create data directory '" + directory.string() + "': " + ec.message();
            return false;
        }

        nlohmann::json document;
        document["schemaVersion"] = kSchemaVersion;
        document["records"] = nlohmann::json::array();
        for (const auto& record : records) {
            document["records"].push_back(toJson(record));
        }

        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            if (!out) {
                errorMessage = "Cannot open '" + temp.string() + "' for writing";
                return false;
            }
            out << document.dump(2) << '\n';
            out.flush();
            if (!out) {
                out.close();
                std::filesystem::remove(temp, ec);
                errorMessage = "Failed while writing '" + temp.string() + "'";
                return false;
            }
        }

        std::filesystem::rename(temp, target, ec);
        if (ec) {
            std::error_code ignored;
            std::filesystem::remove(temp, ignored);
            errorMessage = "Cannot replace '" + target.string() + "': " + ec.message();
            return false;
        }
        return true;
    } catch (const std::exception& e) {
        std::error_code ignored;
        std::filesystem::remove(temp, ignored);
        errorMessage = "Failed to save '" + target.string() + "': " + e.what();
        return false;
    }
}

// Reads <directory>/<fileName> into `out`.
//  * file missing            -> success, `out` becomes empty (first run)
//  * malformed / wrong schema -> false + message, `out` is left untouched
// Records are parsed into a local vector and moved into `out` only at the very end.
template <typename Record>
bool loadRecords(const std::filesystem::path& directory, const char* fileName,
                 std::vector<Record>& out, std::string& errorMessage) {
    errorMessage.clear();
    const std::filesystem::path path = directory / fileName;

    std::error_code ec;
    const bool present = std::filesystem::exists(path, ec);
    if (ec) {
        errorMessage = "Cannot access '" + path.string() + "': " + ec.message();
        return false;
    }
    if (!present) {
        out.clear();
        return true;
    }

    std::size_t index = 0;
    try {
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            errorMessage = "Cannot open '" + path.string() + "' for reading";
            return false;
        }
        const nlohmann::json document = nlohmann::json::parse(in);

        if (!document.is_object()) {
            errorMessage = "Invalid file '" + path.string() + "': top level must be a JSON object";
            return false;
        }
        const auto version = document.find("schemaVersion");
        if (version == document.end() || !version->is_number_integer() ||
            version->get<long long>() != kSchemaVersion) {
            errorMessage = "Unsupported or missing schemaVersion in '" + path.string() +
                           "' (expected " + std::to_string(kSchemaVersion) + ")";
            return false;
        }
        const auto records = document.find("records");
        if (records == document.end() || !records->is_array()) {
            errorMessage = "Invalid file '" + path.string() + "': 'records' must be an array";
            return false;
        }

        std::vector<Record> loaded;
        loaded.reserve(records->size());
        for (; index < records->size(); ++index) {
            const nlohmann::json& item = (*records)[index];
            if (!item.is_object()) {
                throw std::invalid_argument("record must be a JSON object");
            }
            Record record;
            applyJson(item, record);
            loaded.push_back(std::move(record));
        }

        out = std::move(loaded);
        return true;
    } catch (const nlohmann::json::parse_error& e) {
        errorMessage = "Malformed JSON in '" + path.string() + "': " + e.what();
        return false;
    } catch (const std::invalid_argument& e) {
        errorMessage = "Invalid record #" + std::to_string(index) + " in '" + path.string() + "': " + e.what();
        return false;
    } catch (const std::exception& e) {
        errorMessage = "Failed to load '" + path.string() + "': " + e.what();
        return false;
    }
}

} // namespace

JsonStorage::JsonStorage(std::filesystem::path dataDirectory) : dataDirectory_(std::move(dataDirectory)) {}

bool JsonStorage::saveDonations(const std::vector<Donation>& donations, std::string& errorMessage) const {
    return saveRecords(dataDirectory_, "donations.json", donations, errorMessage);
}
bool JsonStorage::loadDonations(std::vector<Donation>& donations, std::string& errorMessage) const {
    return loadRecords(dataDirectory_, "donations.json", donations, errorMessage);
}
bool JsonStorage::saveRequests(const std::vector<FoodRequest>& requests, std::string& errorMessage) const {
    return saveRecords(dataDirectory_, "requests.json", requests, errorMessage);
}
bool JsonStorage::loadRequests(std::vector<FoodRequest>& requests, std::string& errorMessage) const {
    return loadRecords(dataDirectory_, "requests.json", requests, errorMessage);
}
bool JsonStorage::saveMatches(const std::vector<MatchResult>& matches, std::string& errorMessage) const {
    return saveRecords(dataDirectory_, "matches.json", matches, errorMessage);
}
bool JsonStorage::loadMatches(std::vector<MatchResult>& matches, std::string& errorMessage) const {
    return loadRecords(dataDirectory_, "matches.json", matches, errorMessage);
}

} // namespace sofralink
