#include "sofralink/services/ReportService.hpp"

namespace sofralink {

ReportSummary ReportService::generateSummary(const std::vector<Donation>& donations,
                                             const std::vector<FoodRequest>& requests,
                                             const std::vector<MatchResult>& matches) const {
    ReportSummary summary;

    // Donations: count by recorded status.
    // DECISION (approved by the team member): totalAvailableQuantity sums
    // availableQuantity only for donations that are NOT Rejected and NOT Cancelled,
    // because a rejected or cancelled donation can never be given out. To sum every
    // donation instead, remove the status check around the addition below.
    summary.totalDonations = static_cast<int>(donations.size());
    for (const auto& donation : donations) {
        switch (donation.status) {
            case DonationStatus::Accepted:
                ++summary.acceptedDonations;
                break;
            case DonationStatus::Rejected:
                ++summary.rejectedDonations;
                break;
            case DonationStatus::Received:
                ++summary.receivedDonations;
                break;
            default:
                break;
        }
        if (donation.status != DonationStatus::Rejected &&
            donation.status != DonationStatus::Cancelled) {
            summary.totalAvailableQuantity += donation.availableQuantity;
        }
    }

    // Requests: count by recorded status.
    summary.totalRequests = static_cast<int>(requests.size());
    for (const auto& request : requests) {
        if (request.status == RequestStatus::Pending) {
            ++summary.pendingRequests;
        } else if (request.status == RequestStatus::Fulfilled) {
            ++summary.fulfilledRequests;
        }
    }

    // Matches: count by recorded status.
    // DECISION (approved by the team member): totalAllocatedQuantity sums
    // allocatedQuantity only for matches that are NOT Rejected and NOT Cancelled,
    // because those matches no longer reserve any food.
    summary.totalMatches = static_cast<int>(matches.size());
    for (const auto& match : matches) {
        if (match.status == MatchStatus::Proposed) {
            ++summary.proposedMatches;
        } else if (match.status == MatchStatus::Completed) {
            ++summary.completedMatches;
        }
        if (match.status != MatchStatus::Rejected && match.status != MatchStatus::Cancelled) {
            summary.totalAllocatedQuantity += match.allocatedQuantity;
        }
    }

    return summary;
}

} // namespace sofralink
