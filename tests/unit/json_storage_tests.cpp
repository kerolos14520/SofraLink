#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sofralink/storage/JsonStorage.hpp"

using namespace sofralink;
namespace fs = std::filesystem;

namespace {

fs::path freshDir(const std::string& name) {
    const fs::path dir = fs::temp_directory_path() / "sofralink_json_storage_tests" / name;
    std::error_code ec;
    fs::remove_all(dir, ec);
    return dir;  // intentionally NOT created: JsonStorage must create it itself
}

void writeText(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

std::string readText(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::stringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

bool same(const Donation& a, const Donation& b) {
    return a.id == b.id && a.donorName == b.donorName && a.category == b.category &&
           a.totalQuantity == b.totalQuantity && a.availableQuantity == b.availableQuantity &&
           a.unit == b.unit && a.expiryDate == b.expiryDate && a.location == b.location &&
           a.productBatchNumber == b.productBatchNumber && a.isSealed == b.isSealed &&
           a.isNonPerishable == b.isNonPerishable && a.status == b.status && a.createdAt == b.createdAt &&
           a.targetOrganization == b.targetOrganization;
}
bool same(const FoodRequest& a, const FoodRequest& b) {
    return a.id == b.id && a.organizationName == b.organizationName && a.category == b.category &&
           a.requestedQuantity == b.requestedQuantity && a.remainingQuantity == b.remainingQuantity &&
           a.unit == b.unit && a.urgencyLevel == b.urgencyLevel && a.location == b.location &&
           a.neededByDate == b.neededByDate && a.status == b.status && a.createdAt == b.createdAt;
}
bool same(const MatchResult& a, const MatchResult& b) {
    return a.matchId == b.matchId && a.donationId == b.donationId && a.requestId == b.requestId &&
           a.allocatedQuantity == b.allocatedQuantity && a.explanation == b.explanation &&
           a.status == b.status && a.createdAt == b.createdAt;
}

template <typename T>
bool sameVectors(const std::vector<T>& a, const std::vector<T>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!same(a[i], b[i])) return false;
    }
    return true;
}

std::vector<Donation> sampleDonations() {
    Donation a;
    a.id = 1; a.donorName = "Demo Donor A"; a.category = "Rice"; a.totalQuantity = 100;
    a.availableQuantity = 80; a.unit = "kg"; a.expiryDate = "31-12-2027"; a.location = "Cairo";
    a.productBatchNumber = "B-001"; a.isSealed = true; a.isNonPerishable = true; a.targetOrganization = "Sample Relief Organization";
    a.status = DonationStatus::UnderReview; a.createdAt = "2026-11-30T10:00:00Z";
    Donation b = a;
    b.id = 2; b.donorName = "Demo Donor B"; b.status = DonationStatus::HandedOver;
    b.isSealed = false; b.isNonPerishable = false; b.availableQuantity = 0;
    return {a, b};
}
std::vector<FoodRequest> sampleRequests() {
    FoodRequest a;
    a.id = 1; a.organizationName = "Demo Org"; a.category = "Rice"; a.requestedQuantity = 50;
    a.remainingQuantity = 20; a.unit = "kg"; a.urgencyLevel = 5; a.location = "Giza";
    a.neededByDate = "15-12-2026"; a.status = RequestStatus::PartiallyFulfilled;
    a.createdAt = "2026-11-30T11:00:00Z";
    FoodRequest b = a;
    b.id = 2; b.status = RequestStatus::Pending; b.urgencyLevel = 1;
    return {a, b};
}
std::vector<MatchResult> sampleMatches() {
    MatchResult a;
    a.matchId = 1; a.donationId = 1; a.requestId = 1; a.allocatedQuantity = 30;
    a.explanation = "Same category and city"; a.status = MatchStatus::Proposed;
    a.createdAt = "2026-11-30T12:00:00Z";
    MatchResult b = a;
    b.matchId = 2; b.status = MatchStatus::Completed;
    return {a, b};
}

void testRoundTripAllFields() {
    const fs::path dir = freshDir("roundtrip");
    JsonStorage storage(dir);
    std::string error;

    const auto donations = sampleDonations();
    const auto requests = sampleRequests();
    const auto matches = sampleMatches();
    assert(storage.saveDonations(donations, error) && error.empty());
    assert(storage.saveRequests(requests, error) && error.empty());
    assert(storage.saveMatches(matches, error) && error.empty());

    std::vector<Donation> d;
    std::vector<FoodRequest> r;
    std::vector<MatchResult> m;
    assert(storage.loadDonations(d, error) && error.empty());
    assert(storage.loadRequests(r, error) && error.empty());
    assert(storage.loadMatches(m, error) && error.empty());
    assert(sameVectors(d, donations));
    assert(sameVectors(r, requests));
    assert(sameVectors(m, matches));

    // saving an empty list and loading it back works too
    assert(storage.saveDonations({}, error));
    assert(storage.loadDonations(d, error) && d.empty());
}

void testFileLayoutAndEnumStrings() {
    const fs::path dir = freshDir("layout");
    JsonStorage storage(dir);
    std::string error;
    assert(storage.saveDonations(sampleDonations(), error));
    assert(storage.saveRequests(sampleRequests(), error));
    assert(storage.saveMatches(sampleMatches(), error));

    assert(fs::exists(dir / "donations.json"));
    assert(fs::exists(dir / "requests.json"));
    assert(fs::exists(dir / "matches.json"));
    assert(!fs::exists(dir / "donations.json.tmp"));

    const auto doc = nlohmann::json::parse(readText(dir / "donations.json"));
    assert(doc.at("schemaVersion") == 1);
    assert(doc.at("records").is_array() && doc.at("records").size() == 2);
    assert(doc["records"][0].at("status").is_string());
    assert(doc["records"][0].at("status") == "UNDER_REVIEW");
    assert(doc["records"][1].at("status") == "HANDED_OVER");
    assert(doc["records"][0].contains("donorName"));  // lowerCamelCase keys

    const auto reqDoc = nlohmann::json::parse(readText(dir / "requests.json"));
    assert(reqDoc["records"][0].at("status") == "PARTIALLY_FULFILLED");
    const auto matchDoc = nlohmann::json::parse(readText(dir / "matches.json"));
    assert(matchDoc["records"][1].at("status") == "COMPLETED");
}

void testMissingFileGivesEmptyList() {
    const fs::path dir = freshDir("missing");
    JsonStorage storage(dir);
    std::string error = "old error";
    std::vector<Donation> d = sampleDonations();  // pre-filled: must be cleared
    assert(storage.loadDonations(d, error));
    assert(d.empty() && error.empty());
    std::vector<FoodRequest> r;
    std::vector<MatchResult> m;
    assert(storage.loadRequests(r, error) && r.empty());
    assert(storage.loadMatches(m, error) && m.empty());
}

void testDirectoryCreatedAutomatically() {
    const fs::path dir = freshDir("autocreate") / "a" / "b";
    assert(!fs::exists(dir));
    JsonStorage storage(dir);
    std::string error;
    assert(storage.saveRequests(sampleRequests(), error));
    assert(fs::is_directory(dir));
    assert(fs::exists(dir / "requests.json"));
}

// A failed load must report an error AND leave the caller's vector untouched.
void expectLoadFailure(const std::string& fileText, const std::string& mustMention) {
    const fs::path dir = freshDir("bad");
    writeText(dir / "donations.json", fileText);
    JsonStorage storage(dir);
    std::vector<Donation> d = sampleDonations();
    const auto before = d;
    std::string error;
    assert(!storage.loadDonations(d, error));
    assert(!error.empty());
    assert(error.find(mustMention) != std::string::npos);
    assert(sameVectors(d, before));
}

void testBadFilesAreRejected() {
    expectLoadFailure("{ this is not json", "Malformed JSON");
    expectLoadFailure("", "Malformed JSON");
    expectLoadFailure("[1,2,3]", "JSON object");
    expectLoadFailure(R"({"schemaVersion":2,"records":[]})", "schemaVersion");
    expectLoadFailure(R"({"records":[]})", "schemaVersion");
    expectLoadFailure(R"({"schemaVersion":"1","records":[]})", "schemaVersion");
    expectLoadFailure(R"({"schemaVersion":1})", "records");
    expectLoadFailure(R"({"schemaVersion":1,"records":{}})", "records");
    expectLoadFailure(R"({"schemaVersion":1,"records":[5]})", "record #0");
    // enum stored as a number, or an unknown name, is not accepted
    expectLoadFailure(R"({"schemaVersion":1,"records":[{"id":1,"status":3}]})", "record #0");
    expectLoadFailure(R"({"schemaVersion":1,"records":[{"id":1,"status":"NOT_A_STATUS"}]})", "record #0");
    // first record is valid, second is broken -> nothing may leak into the caller's vector
    expectLoadFailure(
        R"({"schemaVersion":1,"records":[{"id":1,"status":"RECEIVED"},{"id":"x"}]})", "record #1");
}

void testEnumsComeBackAsEnums() {
    const fs::path dir = freshDir("enums");
    writeText(dir / "donations.json",
              R"({"schemaVersion":1,"records":[{"id":9,"status":"RECEIVED"}]})");
    writeText(dir / "requests.json",
              R"({"schemaVersion":1,"records":[{"id":9,"status":"PENDING"}]})");
    writeText(dir / "matches.json",
              R"({"schemaVersion":1,"records":[{"matchId":9,"status":"PROPOSED"}]})");
    JsonStorage storage(dir);
    std::string error;
    std::vector<Donation> d;
    std::vector<FoodRequest> r;
    std::vector<MatchResult> m;
    assert(storage.loadDonations(d, error) && d.size() == 1 && d[0].status == DonationStatus::Received);
    assert(storage.loadRequests(r, error) && r.size() == 1 && r[0].status == RequestStatus::Pending);
    assert(storage.loadMatches(m, error) && m.size() == 1 && m[0].status == MatchStatus::Proposed);
}

} // namespace

int main() {
    testRoundTripAllFields();
    testFileLayoutAndEnumStrings();
    testMissingFileGivesEmptyList();
    testDirectoryCreatedAutomatically();
    testBadFilesAreRejected();
    testEnumsComeBackAsEnums();
    std::error_code ec;
    fs::remove_all(fs::temp_directory_path() / "sofralink_json_storage_tests", ec);
    std::cout << "json_storage_tests: all passed\n";
    return 0;
}
