#include "sofralink/services/MatchingEngine.hpp"

#include <cassert>
#include <map>
#include <string>
#include <vector>

using namespace sofralink;

namespace {

Donation makeDonation(int id, const std::string& category, int quantity,
                      const std::string& expiry, const std::string& unit = "kg") {
    Donation d;
    d.id = id;
    d.donorName = "Sample Donor";
    d.category = category;
    d.totalQuantity = quantity;
    d.availableQuantity = quantity;
    d.unit = unit;
    d.expiryDate = expiry;
    d.location = "Sample City";
    d.isSealed = true;
    d.isNonPerishable = true;
    d.status = DonationStatus::Received;
    return d;
}

FoodRequest makeRequest(int id, const std::string& category, int quantity, int urgency,
                        const std::string& neededBy, const std::string& unit = "kg") {
    FoodRequest r;
    r.id = id;
    r.organizationName = "Sample Organization";
    r.category = category;
    r.requestedQuantity = quantity;
    r.remainingQuantity = quantity;
    r.unit = unit;
    r.urgencyLevel = urgency;
    r.location = "Sample City";
    r.neededByDate = neededBy;
    r.status = RequestStatus::Approved;
    return r;
}

// Checks the two safety invariants for any result: no over-allocation on either side.
void checkNoOverAllocation(const std::vector<Donation>& donations,
                           const std::vector<FoodRequest>& requests,
                           const std::vector<MatchResult>& matches) {
    std::map<int, int> perDonation;
    std::map<int, int> perRequest;
    for (const MatchResult& m : matches) {
        assert(m.allocatedQuantity > 0);
        perDonation[m.donationId] += m.allocatedQuantity;
        perRequest[m.requestId] += m.allocatedQuantity;
    }
    for (const Donation& d : donations) {
        assert(perDonation[d.id] <= d.availableQuantity);
    }
    for (const FoodRequest& r : requests) {
        assert(perRequest[r.id] <= r.remainingQuantity);
    }
}

} // namespace

int main() {
    const MatchingEngine engine;

    // Empty inputs.
    assert(engine.generateMatches({}, {}).empty());
    assert(engine.generateMatches({makeDonation(1, "Rice", 10, "2099-01-01")}, {}).empty());
    assert(engine.generateMatches({}, {makeRequest(1, "Rice", 10, 3, "2099-01-01")}).empty());

    // Basic match: proposal fields.
    {
        const std::vector<Donation> donations{makeDonation(1, "Rice", 50, "2099-01-01")};
        const std::vector<FoodRequest> requests{makeRequest(7, "Rice", 20, 4, "2099-02-01")};
        const auto matches = engine.generateMatches(donations, requests);
        assert(matches.size() == 1);
        assert(matches[0].matchId == 1);
        assert(matches[0].donationId == 1 && matches[0].requestId == 7);
        assert(matches[0].allocatedQuantity == 20);
        assert(matches[0].status == MatchStatus::Proposed);
        assert(!matches[0].explanation.empty());
        assert(!matches[0].createdAt.empty());
        checkNoOverAllocation(donations, requests, matches);
    }

    // Expired / invalid-date donations are never matched.
    {
        const std::vector<Donation> donations{makeDonation(1, "Rice", 10, "2000-01-01"),
                                              makeDonation(2, "Rice", 10, "2099-02-30"),
                                              makeDonation(3, "Rice", 10, "")};
        const std::vector<FoodRequest> requests{makeRequest(1, "Rice", 10, 3, "2099-01-01")};
        assert(engine.generateMatches(donations, requests).empty());
    }

    // Different category or unit is never matched; category/unit compare ignores case.
    {
        const std::vector<Donation> donations{makeDonation(1, "Rice", 10, "2099-01-01", "kg")};
        assert(engine.generateMatches(donations, {makeRequest(1, "Pasta", 10, 3, "2099-01-01")}).empty());
        assert(engine.generateMatches(donations, {makeRequest(1, "Rice", 10, 3, "2099-01-01", "box")}).empty());
        const auto matches =
            engine.generateMatches(donations, {makeRequest(1, " rice ", 10, 3, "2099-01-01", "KG")});
        assert(matches.size() == 1);
    }

    // Status filters: donation must be Received; request must be Approved/PartiallyFulfilled.
    {
        Donation submitted = makeDonation(1, "Rice", 10, "2099-01-01");
        submitted.status = DonationStatus::Submitted;
        FoodRequest pending = makeRequest(1, "Rice", 10, 3, "2099-01-01");
        pending.status = RequestStatus::Pending;
        FoodRequest cancelled = makeRequest(2, "Rice", 10, 3, "2099-01-01");
        cancelled.status = RequestStatus::Cancelled;
        FoodRequest fulfilled = makeRequest(3, "Rice", 10, 3, "2099-01-01");
        fulfilled.status = RequestStatus::Fulfilled;
        assert(engine.generateMatches({submitted}, {makeRequest(9, "Rice", 10, 3, "2099-01-01")}).empty());
        assert(engine.generateMatches({makeDonation(1, "Rice", 10, "2099-01-01")},
                                      {pending, cancelled, fulfilled}).empty());
        FoodRequest partial = makeRequest(4, "Rice", 5, 3, "2099-01-01");
        partial.status = RequestStatus::PartiallyFulfilled;
        assert(engine.generateMatches({makeDonation(1, "Rice", 10, "2099-01-01")}, {partial}).size() == 1);
    }

    // Zero stock / zero remaining are skipped.
    {
        Donation empty = makeDonation(1, "Rice", 10, "2099-01-01");
        empty.availableQuantity = 0;
        FoodRequest done = makeRequest(1, "Rice", 10, 3, "2099-01-01");
        done.remainingQuantity = 0;
        assert(engine.generateMatches({empty}, {makeRequest(2, "Rice", 10, 3, "2099-01-01")}).empty());
        assert(engine.generateMatches({makeDonation(2, "Rice", 10, "2099-01-01")}, {done}).empty());
    }

    // Two requests compete for one donation: no over-allocation, higher urgency served first.
    {
        const std::vector<Donation> donations{makeDonation(1, "Rice", 30, "2099-01-01")};
        const std::vector<FoodRequest> requests{makeRequest(1, "Rice", 25, 2, "2099-01-01"),
                                                makeRequest(2, "Rice", 25, 5, "2099-01-01")};
        const auto matches = engine.generateMatches(donations, requests);
        assert(matches.size() == 2);
        assert(matches[0].requestId == 2 && matches[0].allocatedQuantity == 25);
        assert(matches[1].requestId == 1 && matches[1].allocatedQuantity == 5);
        checkNoOverAllocation(donations, requests, matches);
    }

    // Same urgency: earlier neededByDate first; then lower id.
    {
        const std::vector<Donation> donations{makeDonation(1, "Rice", 10, "2099-01-01")};
        const std::vector<FoodRequest> requests{makeRequest(1, "Rice", 10, 3, "2099-06-01"),
                                                makeRequest(2, "Rice", 10, 3, "2099-03-01")};
        const auto matches = engine.generateMatches(donations, requests);
        assert(matches.size() == 1 && matches[0].requestId == 2);
        const std::vector<FoodRequest> tied{makeRequest(5, "Rice", 10, 3, "2099-03-01"),
                                            makeRequest(4, "Rice", 10, 3, "2099-03-01")};
        assert(engine.generateMatches(donations, tied)[0].requestId == 4);
    }

    // One request is served by several donations, earliest expiry first.
    {
        const std::vector<Donation> donations{makeDonation(1, "Rice", 10, "2099-09-01"),
                                              makeDonation(2, "Rice", 10, "2099-02-01"),
                                              makeDonation(3, "Rice", 10, "2099-05-01")};
        const std::vector<FoodRequest> requests{makeRequest(1, "Rice", 25, 3, "2099-01-01")};
        const auto matches = engine.generateMatches(donations, requests);
        assert(matches.size() == 3);
        assert(matches[0].donationId == 2 && matches[0].allocatedQuantity == 10);
        assert(matches[1].donationId == 3 && matches[1].allocatedQuantity == 10);
        assert(matches[2].donationId == 1 && matches[2].allocatedQuantity == 5);
        assert(matches[0].matchId == 1 && matches[1].matchId == 2 && matches[2].matchId == 3);
        checkNoOverAllocation(donations, requests, matches);
    }

    // One donation is split across several requests.
    {
        const std::vector<Donation> donations{makeDonation(1, "Rice", 100, "2099-01-01")};
        const std::vector<FoodRequest> requests{makeRequest(1, "Rice", 30, 5, "2099-01-01"),
                                                makeRequest(2, "Rice", 30, 4, "2099-01-01"),
                                                makeRequest(3, "Rice", 60, 3, "2099-01-01")};
        const auto matches = engine.generateMatches(donations, requests);
        assert(matches.size() == 3);
        assert(matches[2].allocatedQuantity == 40);
        checkNoOverAllocation(donations, requests, matches);
    }

    // Inputs are never modified (pure function), and results are repeatable.
    {
        const std::vector<Donation> donations{makeDonation(1, "Rice", 10, "2099-01-01"),
                                              makeDonation(2, "Rice", 10, "2098-01-01")};
        const std::vector<FoodRequest> requests{makeRequest(1, "Rice", 15, 3, "2099-01-01")};
        const auto donationsBefore = donations;
        const auto requestsBefore = requests;
        const auto first = engine.generateMatches(donations, requests);
        const auto second = engine.generateMatches(donations, requests);
        assert(donations.size() == donationsBefore.size() && requests.size() == requestsBefore.size());
        for (std::size_t i = 0; i < donations.size(); ++i) {
            assert(donations[i].id == donationsBefore[i].id);
            assert(donations[i].availableQuantity == donationsBefore[i].availableQuantity);
            assert(donations[i].status == donationsBefore[i].status);
        }
        assert(requests[0].remainingQuantity == requestsBefore[0].remainingQuantity);
        assert(requests[0].status == requestsBefore[0].status);
        assert(first.size() == second.size());
        for (std::size_t i = 0; i < first.size(); ++i) {
            assert(first[i].donationId == second[i].donationId);
            assert(first[i].requestId == second[i].requestId);
            assert(first[i].allocatedQuantity == second[i].allocatedQuantity);
        }
    }


    // Donor-designated organization: the stock goes to that organization only.
    {
        Donation designated = makeDonation(1, "Rice", 50, "2099-01-01");
        designated.targetOrganization = "Org B";
        FoodRequest orgA = makeRequest(1, "Rice", 20, 5, "2099-01-01");   // more urgent, wrong organization
        orgA.organizationName = "Org A";
        FoodRequest orgB = makeRequest(2, "Rice", 20, 1, "2099-01-01");
        orgB.organizationName = " org b ";                                // case/space-insensitive
        const std::vector<Donation> donations{designated};
        const std::vector<FoodRequest> requests{orgA, orgB};
        const auto matches = engine.generateMatches(donations, requests);
        assert(matches.size() == 1);
        assert(matches[0].requestId == 2 && matches[0].allocatedQuantity == 20);
        assert(matches[0].explanation.find("donor chose this organization") != std::string::npos);
        checkNoOverAllocation(donations, requests, matches);

        // Nobody else may take the rest of a designated donation.
        assert(engine.generateMatches({designated}, {orgA}).empty());

        // An open (undesignated) donation still serves any organization, most urgent first.
        Donation open = makeDonation(3, "Rice", 50, "2099-01-01");
        const auto openMatches = engine.generateMatches({open}, requests);
        assert(openMatches.size() == 2 && openMatches[0].requestId == 1);
        assert(openMatches[0].explanation.find("donor chose") == std::string::npos);

        // Whitespace-only target means "any organization".
        open.targetOrganization = "   ";
        assert(engine.generateMatches({open}, requests).size() == 2);

        // Designated stock and open stock together: the open donation covers the other request.
        const auto mixed = engine.generateMatches({designated, open}, requests);
        int toA = 0, toB = 0;
        for (const MatchResult& m : mixed) {
            (m.requestId == 1 ? toA : toB) += m.allocatedQuantity;
            if (m.donationId == designated.id) assert(m.requestId == 2);
        }
        assert(toA == 20 && toB == 20);
    }

    return 0;
}
