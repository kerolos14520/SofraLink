#include "sofralink/services/MatchingEngine.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "DateUtils.hpp"

namespace sofralink {
namespace {

// ASCII-only, trimmed, case-insensitive text used for category/unit comparison.
std::string normalized(const std::string& value) {
    std::size_t begin = 0;
    std::size_t end = value.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(value[begin]))) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
        --end;
    }
    std::string result = value.substr(begin, end - begin);
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return result;
}

bool sameText(const std::string& left, const std::string& right) {
    return normalized(left) == normalized(right);
}

// A donation can be matched only when it was Received, still has stock, and has a
// real expiry date that is today or later. Records with an invalid date are skipped.
bool isEligibleDonation(const Donation& donation, const std::string& today) {
    return donation.status == DonationStatus::Received && donation.availableQuantity > 0 &&
           detail::isValidIsoDate(donation.expiryDate) && donation.expiryDate >= today;
}

// A request can be matched only while it is Approved or PartiallyFulfilled and still needs stock.
bool isEligibleRequest(const FoodRequest& request) {
    return (request.status == RequestStatus::Approved ||
            request.status == RequestStatus::PartiallyFulfilled) &&
           request.remainingQuantity > 0;
}

// Working copies: the engine never touches the caller's vectors, it only tracks how
// much of each record has been proposed during this run.
struct DonationSlot {
    const Donation* donation;
    int remaining;
};

struct RequestSlot {
    const FoodRequest* request;
    int remaining;
};

} // namespace

std::vector<MatchResult> MatchingEngine::generateMatches(
    const std::vector<Donation>& donations,
    const std::vector<FoodRequest>& requests) const {
    const std::string today = detail::todayIsoDate();
    const std::string createdAt = detail::nowIsoTimestamp();

    std::vector<DonationSlot> donationSlots;
    for (const Donation& donation : donations) {
        if (isEligibleDonation(donation, today)) {
            donationSlots.push_back({&donation, donation.availableQuantity});
        }
    }
    std::vector<RequestSlot> requestSlots;
    for (const FoodRequest& request : requests) {
        if (isEligibleRequest(request)) {
            requestSlots.push_back({&request, request.remainingQuantity});
        }
    }

    // Donations: earliest expiry first (ties: lower id first, so the result is deterministic).
    std::stable_sort(donationSlots.begin(), donationSlots.end(),
                     [](const DonationSlot& left, const DonationSlot& right) {
                         if (left.donation->expiryDate != right.donation->expiryDate) {
                             return left.donation->expiryDate < right.donation->expiryDate;
                         }
                         return left.donation->id < right.donation->id;
                     });

    // Requests: highest urgency first, then earliest neededByDate (invalid dates last),
    // then lower id.
    std::stable_sort(requestSlots.begin(), requestSlots.end(),
                     [](const RequestSlot& left, const RequestSlot& right) {
                         const FoodRequest& a = *left.request;
                         const FoodRequest& b = *right.request;
                         if (a.urgencyLevel != b.urgencyLevel) {
                             return a.urgencyLevel > b.urgencyLevel;
                         }
                         const bool aValid = detail::isValidIsoDate(a.neededByDate);
                         const bool bValid = detail::isValidIsoDate(b.neededByDate);
                         if (aValid != bValid) {
                             return aValid;
                         }
                         if (aValid && a.neededByDate != b.neededByDate) {
                             return a.neededByDate < b.neededByDate;
                         }
                         return a.id < b.id;
                     });

    std::vector<MatchResult> matches;
    int nextMatchId = 1;

    for (RequestSlot& requestSlot : requestSlots) {
        const FoodRequest& request = *requestSlot.request;
        for (DonationSlot& donationSlot : donationSlots) {
            if (requestSlot.remaining == 0) {
                break;
            }
            const Donation& donation = *donationSlot.donation;
            if (donationSlot.remaining == 0 || !sameText(donation.category, request.category) ||
                !sameText(donation.unit, request.unit)) {
                continue;
            }
            // A donor may choose one specific organization: that stock is offered to it only.
            const bool designated = !normalized(donation.targetOrganization).empty();
            if (designated && !sameText(donation.targetOrganization, request.organizationName)) {
                continue;
            }

            // Never allocate more than what is left on either side.
            const int quantity = std::min(requestSlot.remaining, donationSlot.remaining);
            requestSlot.remaining -= quantity;
            donationSlot.remaining -= quantity;

            MatchResult match;
            match.matchId = nextMatchId++;
            match.donationId = donation.id;
            match.requestId = request.id;
            match.allocatedQuantity = quantity;
            match.status = MatchStatus::Proposed;  // a proposal only: not approval or delivery
            match.createdAt = createdAt;
            match.explanation = "Proposed " + std::to_string(quantity) + " " + request.unit +
                                " of " + request.category + " from donation #" +
                                std::to_string(donation.id) + " (expires " + donation.expiryDate +
                                ") to request #" + std::to_string(request.id) + " (urgency " +
                                std::to_string(request.urgencyLevel) + ", needed by " +
                                request.neededByDate + "). Same category and unit; earliest-expiry " +
                                "stock is used first and the most urgent requests are served first." +
                                (designated ? " The donor chose this organization." : "");
            matches.push_back(std::move(match));
        }
    }

    return matches;
}

} // namespace sofralink
