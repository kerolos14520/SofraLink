// End-to-end tests: a real ApiServer on a loopback port, called through a real HTTP client.
#include <cassert>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "sofralink/api/ApiServer.hpp"
#include "sofralink/models/JsonConversion.hpp"
#include "sofralink/services/Validation.hpp"

using namespace sofralink;
using nlohmann::json;

namespace {

struct Fixture {
    Validation validation;
    DonationManager donations{validation};
    RequestManager requests{validation};
    MatchingEngine engine;
    int persistCalls{0};
    bool persistShouldFail{false};
    std::unique_ptr<ApiServer> server;
    std::thread thread;
    std::unique_ptr<httplib::Client> client;

    explicit Fixture(bool withSummary) {
        ApiServer::Dependencies deps{donations, requests, engine, nullptr, nullptr};
        deps.persist = [this](const std::vector<Donation>&, const std::vector<FoodRequest>&,
                              const std::vector<MatchResult>&, std::string& error) {
            ++persistCalls;
            if (persistShouldFail) {
                error = "disk full";
                return false;
            }
            return true;
        };
        if (withSummary) {
            deps.summarize = [](const std::vector<Donation>& d, const std::vector<FoodRequest>& r,
                                const std::vector<MatchResult>& m) {
                ReportSummary summary;
                summary.totalDonations = static_cast<int>(d.size());
                summary.totalRequests = static_cast<int>(r.size());
                summary.totalMatches = static_cast<int>(m.size());
                return summary;
            };
        }
        server = std::make_unique<ApiServer>(std::move(deps));
        const int port = server->bindToAnyPort("127.0.0.1");
        assert(port > 0);
        thread = std::thread([this] { server->listenAfterBind(); });
        server->waitUntilReady();
        client = std::make_unique<httplib::Client>("127.0.0.1", port);
    }

    ~Fixture() {
        server->stop();
        thread.join();
    }

    json call(const char* method, const std::string& path, const std::string& body, int expectedStatus) {
        httplib::Result result{nullptr, httplib::Error::Unknown};
        const std::string m = method;
        if (m == "GET") {
            result = client->Get(path);
        } else if (m == "POST") {
            result = client->Post(path, body, "application/json");
        } else {
            result = client->Put(path, body, "application/json");
        }
        assert(result);
        assert(result->status == expectedStatus);
        json parsed = json::parse(result->body, nullptr, false);
        assert(!parsed.is_discarded());
        // Contract envelope: success flag always present; data on success, errors on client failure.
        assert(parsed.contains("success"));
        assert(parsed["success"].get<bool>() == (expectedStatus < 400));
        return parsed;
    }
};

std::string donationBody(const std::string& category = "Rice", int quantity = 50,
                         const std::string& expiry = "2099-01-01") {
    return json{{"donorName", "Sample Donor"}, {"category", category}, {"totalQuantity", quantity},
                {"unit", "kg"}, {"expiryDate", expiry}, {"location", "Sample City"},
                {"productBatchNumber", "B-1"}, {"isSealed", true}, {"isNonPerishable", true}}
        .dump();
}

std::string requestBody(const std::string& category = "Rice", int quantity = 30, int urgency = 3) {
    return json{{"organizationName", "Sample Organization"}, {"category", category},
                {"requestedQuantity", quantity}, {"unit", "kg"}, {"urgencyLevel", urgency},
                {"location", "Sample City"}, {"neededByDate", "2099-02-01"}}
        .dump();
}

void moveDonationToReceived(Fixture& f, int id) {
    const std::string path = "/api/donations/" + std::to_string(id);
    f.call("PUT", path, R"({"status":"ACCEPTED"})", 200);
    const json received = f.call("PUT", path, R"({"status":"RECEIVED"})", 200);
    assert(received["data"]["status"] == "RECEIVED");
}

} // namespace

int main() {
    // ---- health, unknown routes, CORS ----
    {
        Fixture f(false);
        assert(f.call("GET", "/api/health", "", 200)["data"]["status"] == "ok");
        f.call("GET", "/api/does-not-exist", "", 404);
        const auto preflight = f.client->Options("/api/donations");
        assert(preflight && preflight->status == 204);
        assert(preflight->get_header_value("Access-Control-Allow-Origin") == "*");
    }

    // ---- donations: create / read / validation / errors ----
    {
        Fixture f(false);
        assert(f.call("GET", "/api/donations", "", 200)["data"].empty());

        // Clients cannot choose status / availableQuantity / id.
        json cheat = json::parse(donationBody());
        cheat["status"] = "RECEIVED";
        cheat["availableQuantity"] = 999;
        cheat["id"] = 77;
        const json created = f.call("POST", "/api/donations", cheat.dump(), 201)["data"];
        assert(created["id"] == 1);
        assert(created["status"] == "SUBMITTED");
        assert(created["availableQuantity"] == 50 && created["totalQuantity"] == 50);
        assert(!created["createdAt"].get<std::string>().empty());
        assert(f.persistCalls == 1);

        assert(f.call("GET", "/api/donations/1", "", 200)["data"]["donorName"] == "Sample Donor");
        assert(f.call("GET", "/api/donations", "", 200)["data"].size() == 1);
        f.call("GET", "/api/donations/99", "", 404);
        f.call("GET", "/api/donations/99999999999999", "", 404);

        // Validation failures -> 422 with an errors array; nothing is stored or persisted.
        json unsealed = json::parse(donationBody());
        unsealed["isSealed"] = false;
        const json bad = f.call("POST", "/api/donations", unsealed.dump(), 422);
        assert(!bad["errors"].empty());
        json expired = json::parse(donationBody("Rice", 10, "2000-01-01"));
        f.call("POST", "/api/donations", expired.dump(), 422);
        assert(f.call("GET", "/api/donations", "", 200)["data"].size() == 1);
        assert(f.persistCalls == 1);

        // Malformed input -> 400.
        f.call("POST", "/api/donations", "not json", 400);
        f.call("POST", "/api/donations", "[1,2]", 400);
        f.call("POST", "/api/donations", R"({"totalQuantity":"ten"})", 400);
        f.call("POST", "/api/donations", R"({"isSealed":"yes"})", 400);
        f.call("POST", "/api/donations", R"({"status":"NOT_A_STATUS"})", 400);
        f.call("POST", "/api/donations", R"({"totalQuantity":99999999999})", 400);
    }

    // ---- donations: update, workflow, cancel ----
    {
        Fixture f(false);
        f.call("POST", "/api/donations", donationBody(), 201);

        // Partial update keeps untouched fields.
        const json updated = f.call("PUT", "/api/donations/1", R"({"location":"New City"})", 200)["data"];
        assert(updated["location"] == "New City" && updated["donorName"] == "Sample Donor");
        f.call("PUT", "/api/donations/1", R"({"isSealed":false})", 422);
        f.call("PUT", "/api/donations/1", R"({"totalQuantity":"x"})", 400);
        f.call("PUT", "/api/donations/42", R"({"location":"x"})", 404);

        // Workflow only moves forward, one allowed step at a time; the failed attempt changes nothing.
        f.call("PUT", "/api/donations/1", R"({"status":"RECEIVED","location":"Edited"})", 422);
        assert(f.call("GET", "/api/donations/1", "", 200)["data"]["location"] == "New City");
        f.call("PUT", "/api/donations/1", R"({"status":"DELIVERED"})", 422);
        moveDonationToReceived(f, 1);
        f.call("PUT", "/api/donations/1", R"({"status":"ACCEPTED"})", 422);  // no going back

        // Cancel keeps the record; cancelled donations are final.
        assert(f.call("POST", "/api/donations/1/cancel", "", 200)["data"]["status"] == "CANCELLED");
        assert(f.call("GET", "/api/donations", "", 200)["data"].size() == 1);
        f.call("POST", "/api/donations/1/cancel", "", 422);
        f.call("PUT", "/api/donations/1", R"({"location":"x"})", 422);
        f.call("POST", "/api/donations/9/cancel", "", 404);
    }

    // ---- requests ----
    {
        Fixture f(false);
        const json created = f.call("POST", "/api/requests", requestBody(), 201)["data"];
        assert(created["id"] == 1 && created["status"] == "PENDING");
        assert(created["remainingQuantity"] == 30 && created["requestedQuantity"] == 30);
        f.call("POST", "/api/requests", requestBody("Rice", 30, 9), 422);   // urgency out of range
        f.call("POST", "/api/requests", requestBody("Rice", 0, 3), 422);    // quantity not positive
        f.call("POST", "/api/requests", R"({"urgencyLevel":"high"})", 400);
        f.call("GET", "/api/requests/5", "", 404);
        assert(f.call("GET", "/api/requests/1", "", 200)["data"]["organizationName"] == "Sample Organization");

        const json edited = f.call("PUT", "/api/requests/1", R"({"urgencyLevel":5})", 200)["data"];
        assert(edited["urgencyLevel"] == 5 && edited["category"] == "Rice");
        assert(f.call("PUT", "/api/requests/1", R"({"status":"APPROVED"})", 200)["data"]["status"] == "APPROVED");
        f.call("PUT", "/api/requests/1", R"({"status":"FULFILLED"})", 422);  // only allocation can fulfil
        f.call("PUT", "/api/requests/8", R"({"urgencyLevel":2})", 404);

        assert(f.call("POST", "/api/requests/1/cancel", "", 200)["data"]["status"] == "CANCELLED");
        f.call("POST", "/api/requests/1/cancel", "", 422);
        f.call("POST", "/api/requests/8/cancel", "", 404);
        assert(f.call("GET", "/api/requests", "", 200)["data"].size() == 1);
    }

    // ---- matching through the API ----
    {
        Fixture f(false);
        f.call("POST", "/api/donations", donationBody("Rice", 50, "2099-03-01"), 201);   // id 1
        f.call("POST", "/api/donations", donationBody("Rice", 20, "2099-01-01"), 201);   // id 2 (expires first)
        f.call("POST", "/api/donations", donationBody("Pasta", 10), 201);                // id 3 (other category)
        f.call("POST", "/api/requests", requestBody("Rice", 30, 2), 201);                // id 1
        f.call("POST", "/api/requests", requestBody("Rice", 30, 5), 201);                // id 2 (most urgent)

        // Nothing is Received/Approved yet -> no proposals.
        assert(f.call("POST", "/api/matches/run", "", 200)["data"].empty());

        moveDonationToReceived(f, 1);
        moveDonationToReceived(f, 2);
        moveDonationToReceived(f, 3);
        f.call("PUT", "/api/requests/1", R"({"status":"APPROVED"})", 200);
        f.call("PUT", "/api/requests/2", R"({"status":"APPROVED"})", 200);

        const json run = f.call("POST", "/api/matches/run", "", 200)["data"];
        assert(run.size() == 3);
        int fromDonation1 = 0, fromDonation2 = 0, toRequest1 = 0, toRequest2 = 0;
        for (const json& m : run) {
            assert(m["status"] == "PROPOSED");
            assert(m["donationId"] != 3);
            assert(!m["explanation"].get<std::string>().empty());
            (m["donationId"] == 1 ? fromDonation1 : fromDonation2) += m["allocatedQuantity"].get<int>();
            (m["requestId"] == 1 ? toRequest1 : toRequest2) += m["allocatedQuantity"].get<int>();
        }
        assert(fromDonation1 <= 50 && fromDonation2 <= 20);
        assert(toRequest1 <= 30 && toRequest2 <= 30);
        assert(run[0]["requestId"] == 2 && run[0]["donationId"] == 2);  // urgent request + earliest expiry first

        // Running the engine reserves nothing and changes no records.
        assert(f.call("GET", "/api/donations/1", "", 200)["data"]["availableQuantity"] == 50);
        assert(f.call("GET", "/api/requests/2", "", 200)["data"]["remainingQuantity"] == 30);

        // Stored list: re-running replaces the old proposals and never reuses a matchId.
        const json firstStored = f.call("GET", "/api/matches", "", 200)["data"];
        assert(firstStored.size() == 3);
        const json second = f.call("POST", "/api/matches/run", "", 200)["data"];
        assert(second.size() == 3 && second[0]["matchId"].get<int>() > run[2]["matchId"].get<int>());
        assert(f.call("GET", "/api/matches", "", 200)["data"].size() == 3);
    }

    // ---- persistence hook and report summary ----
    {
        Fixture f(true);
        const int before = f.persistCalls;
        f.call("POST", "/api/donations", donationBody(), 201);
        assert(f.persistCalls == before + 1);
        f.call("GET", "/api/donations", "", 200);
        assert(f.persistCalls == before + 1);  // reads never save

        const json summary = f.call("GET", "/api/reports/summary", "", 200)["data"];
        assert(summary["totalDonations"] == 1 && summary["totalRequests"] == 0);
        assert(summary.contains("totalAllocatedQuantity") && summary.contains("proposedMatches"));

        f.persistShouldFail = true;
        const json failure = f.call("POST", "/api/requests", requestBody(), 500);
        assert(failure["message"].get<std::string>().find("disk full") != std::string::npos);
    }
    {
        Fixture f(false);
        f.call("GET", "/api/reports/summary", "", 501);  // ReportService not wired yet
    }

    // ---- donor chooses a specific organization ----
    {
        Fixture f(false);
        json body = json::parse(donationBody("Rice", 40, "2099-03-01"));
        body["targetOrganization"] = "  Org B  ";
        const json created = f.call("POST", "/api/donations", body.dump(), 201)["data"];
        assert(created["targetOrganization"] == "Org B");  // trimmed
        assert(json::parse(f.client->Get("/api/donations/1")->body)["data"]["targetOrganization"] == "Org B");
        // A donation without the field is open to any organization.
        assert(f.call("POST", "/api/donations", donationBody("Rice", 40, "2099-03-01"), 201)["data"]["targetOrganization"] == "");
        f.call("POST", "/api/donations", R"({"targetOrganization":5})", 400);
        // It can be changed later (partial update keeps everything else).
        const json changed = f.call("PUT", "/api/donations/2", R"({"targetOrganization":"Org A"})", 200)["data"];
        assert(changed["targetOrganization"] == "Org A" && changed["category"] == "Rice");

        moveDonationToReceived(f, 1);
        moveDonationToReceived(f, 2);
        json orgA = json::parse(requestBody("Rice", 30, 5)); orgA["organizationName"] = "Org A";
        json orgB = json::parse(requestBody("Rice", 30, 1)); orgB["organizationName"] = "Org B";
        f.call("POST", "/api/requests", orgA.dump(), 201);
        f.call("POST", "/api/requests", orgB.dump(), 201);
        f.call("PUT", "/api/requests/1", R"({"status":"APPROVED"})", 200);
        f.call("PUT", "/api/requests/2", R"({"status":"APPROVED"})", 200);
        const json run = f.call("POST", "/api/matches/run", "", 200)["data"];
        assert(run.size() == 2);
        for (const json& m : run) {
            // donation 1 -> request 2 (Org B) only; donation 2 -> request 1 (Org A) only
            assert((m["donationId"] == 1) == (m["requestId"] == 2));
        }
    }

    // ---- JSON conversion round trip (shared with JsonStorage) ----
    {
        Donation d;
        d.id = 3; d.targetOrganization = "Org Z"; d.donorName = "A"; d.category = "Rice"; d.totalQuantity = 9; d.availableQuantity = 4;
        d.expiryDate = "2099-01-01"; d.status = DonationStatus::HandedOver;
        Donation back;
        applyJson(toJson(d), back);
        assert(back.id == 3 && back.availableQuantity == 4 && back.status == DonationStatus::HandedOver);
        assert(back.targetOrganization == "Org Z" && toJson(d)["targetOrganization"] == "Org Z");
        assert(toJson(d)["status"] == "HANDED_OVER");
        MatchResult m;
        m.status = MatchStatus::Proposed;
        assert(toJson(m)["status"] == "PROPOSED");
        FoodRequest r;
        r.status = RequestStatus::PartiallyFulfilled;
        assert(toJson(r)["status"] == "PARTIALLY_FULFILLED");
    }

    return 0;
}
