#include <cassert>
#include <iostream>
#include <limits>
#include <vector>

#include "sofralink/services/ReportService.hpp"

using namespace sofralink;

namespace {

Donation donation(int id, DonationStatus status, int available) {
    Donation d;
    d.id = id;
    d.status = status;
    d.availableQuantity = available;
    return d;
}

FoodRequest request(int id, RequestStatus status) {
    FoodRequest r;
    r.id = id;
    r.status = status;
    return r;
}

MatchResult match(int id, MatchStatus status, int allocated) {
    MatchResult m;
    m.matchId = id;
    m.status = status;
    m.allocatedQuantity = allocated;
    return m;
}

void testEmptyInputGivesAllZeros() {
    const ReportSummary s = ReportService{}.generateSummary({}, {}, {});
    assert(s.totalDonations == 0 && s.acceptedDonations == 0 && s.rejectedDonations == 0);
    assert(s.receivedDonations == 0 && s.totalRequests == 0 && s.pendingRequests == 0);
    assert(s.fulfilledRequests == 0 && s.totalMatches == 0 && s.proposedMatches == 0);
    assert(s.completedMatches == 0);
    assert(s.totalAvailableQuantity == 0 && s.totalAllocatedQuantity == 0);
}

void testKnownDataset() {
    const std::vector<Donation> donations = {
        donation(1, DonationStatus::Submitted, 10),
        donation(2, DonationStatus::Accepted, 20),
        donation(3, DonationStatus::Accepted, 30),
        donation(4, DonationStatus::Received, 40),
        donation(5, DonationStatus::Rejected, 50),   // not counted as available
        donation(6, DonationStatus::Cancelled, 60),  // not counted as available
        donation(7, DonationStatus::Delivered, 5),
    };
    const std::vector<FoodRequest> requests = {
        request(1, RequestStatus::Pending),   request(2, RequestStatus::Pending),
        request(3, RequestStatus::Approved),  request(4, RequestStatus::PartiallyFulfilled),
        request(5, RequestStatus::Fulfilled), request(6, RequestStatus::Fulfilled),
        request(7, RequestStatus::Rejected),
    };
    const std::vector<MatchResult> matches = {
        match(1, MatchStatus::Proposed, 5),   match(2, MatchStatus::Proposed, 7),
        match(3, MatchStatus::Approved, 11),  match(4, MatchStatus::Completed, 13),
        match(5, MatchStatus::Completed, 17), match(6, MatchStatus::Rejected, 100),
        match(7, MatchStatus::Cancelled, 200),
    };

    const ReportSummary s = ReportService{}.generateSummary(donations, requests, matches);
    assert(s.totalDonations == 7);
    assert(s.acceptedDonations == 2);
    assert(s.rejectedDonations == 1);
    assert(s.receivedDonations == 1);
    assert(s.totalAvailableQuantity == 10 + 20 + 30 + 40 + 5);
    assert(s.totalRequests == 7);
    assert(s.pendingRequests == 2);
    assert(s.fulfilledRequests == 2);
    assert(s.totalMatches == 7);
    assert(s.proposedMatches == 2);
    assert(s.completedMatches == 2);
    assert(s.totalAllocatedQuantity == 5 + 7 + 11 + 13 + 17);
}

void testQuantitiesUseLongLong() {
    const int big = std::numeric_limits<int>::max();
    const std::vector<Donation> donations = {donation(1, DonationStatus::Accepted, big),
                                             donation(2, DonationStatus::Accepted, big)};
    const std::vector<MatchResult> matches = {match(1, MatchStatus::Approved, big),
                                              match(2, MatchStatus::Approved, big)};
    const ReportSummary s = ReportService{}.generateSummary(donations, {}, matches);
    assert(s.totalAvailableQuantity == 2LL * big);
    assert(s.totalAllocatedQuantity == 2LL * big);
}

} // namespace

int main() {
    testEmptyInputGivesAllZeros();
    testKnownDataset();
    testQuantitiesUseLongLong();
    std::cout << "report_service_tests: all passed\n";
    return 0;
}
