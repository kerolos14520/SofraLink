#pragma once
// Single source of truth for how shared models look as JSON:
//   * keys are the exact lowerCamelCase field names of the structs,
//   * enums are UPPER_SNAKE_CASE strings (e.g. "UNDER_REVIEW"), never numbers.
// Used by the HTTP API and available to JsonStorage so both always agree.
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

#include "sofralink/models/Donation.hpp"
#include "sofralink/models/FoodRequest.hpp"
#include "sofralink/models/MatchResult.hpp"
#include "sofralink/models/ReportSummary.hpp"

namespace sofralink {
namespace json_detail {

template <typename Enum>
struct EnumName {
    Enum value;
    const char* name;
};

inline constexpr EnumName<DonationStatus> kDonationStatuses[] = {
    {DonationStatus::Submitted, "SUBMITTED"},     {DonationStatus::UnderReview, "UNDER_REVIEW"},
    {DonationStatus::Accepted, "ACCEPTED"},       {DonationStatus::Received, "RECEIVED"},
    {DonationStatus::Aggregated, "AGGREGATED"},   {DonationStatus::Packed, "PACKED"},
    {DonationStatus::HandedOver, "HANDED_OVER"},  {DonationStatus::Delivered, "DELIVERED"},
    {DonationStatus::Rejected, "REJECTED"},       {DonationStatus::Cancelled, "CANCELLED"},
};

inline constexpr EnumName<RequestStatus> kRequestStatuses[] = {
    {RequestStatus::Pending, "PENDING"},
    {RequestStatus::Approved, "APPROVED"},
    {RequestStatus::PartiallyFulfilled, "PARTIALLY_FULFILLED"},
    {RequestStatus::Fulfilled, "FULFILLED"},
    {RequestStatus::Rejected, "REJECTED"},
    {RequestStatus::Cancelled, "CANCELLED"},
};

inline constexpr EnumName<MatchStatus> kMatchStatuses[] = {
    {MatchStatus::Proposed, "PROPOSED"},   {MatchStatus::Approved, "APPROVED"},
    {MatchStatus::Completed, "COMPLETED"}, {MatchStatus::Rejected, "REJECTED"},
    {MatchStatus::Cancelled, "CANCELLED"},
};

template <typename Enum, std::size_t N>
const char* enumToString(const EnumName<Enum> (&table)[N], Enum value) {
    for (const auto& entry : table) {
        if (entry.value == value) {
            return entry.name;
        }
    }
    return "UNKNOWN";
}

template <typename Enum, std::size_t N>
bool enumFromString(const EnumName<Enum> (&table)[N], const std::string& text, Enum& out) {
    for (const auto& entry : table) {
        if (text == entry.name) {
            out = entry.value;
            return true;
        }
    }
    return false;
}

// ---- field readers: assign only when the key is present; wrong types throw ----
inline void readString(const nlohmann::json& j, const char* key, std::string& out) {
    const auto it = j.find(key);
    if (it == j.end()) {
        return;
    }
    if (!it->is_string()) {
        throw std::invalid_argument(std::string("'") + key + "' must be a string");
    }
    out = it->get<std::string>();
}

inline void readInt(const nlohmann::json& j, const char* key, int& out) {
    const auto it = j.find(key);
    if (it == j.end()) {
        return;
    }
    if (!it->is_number_integer()) {
        throw std::invalid_argument(std::string("'") + key + "' must be an integer");
    }
    const long long value = it->get<long long>();
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
        throw std::invalid_argument(std::string("'") + key + "' is out of range");
    }
    out = static_cast<int>(value);
}

inline void readBool(const nlohmann::json& j, const char* key, bool& out) {
    const auto it = j.find(key);
    if (it == j.end()) {
        return;
    }
    if (!it->is_boolean()) {
        throw std::invalid_argument(std::string("'") + key + "' must be true or false");
    }
    out = it->get<bool>();
}

template <typename Enum, std::size_t N>
void readEnum(const nlohmann::json& j, const char* key, const EnumName<Enum> (&table)[N], Enum& out) {
    const auto it = j.find(key);
    if (it == j.end()) {
        return;
    }
    if (!it->is_string() || !enumFromString(table, it->get<std::string>(), out)) {
        throw std::invalid_argument(std::string("'") + key + "' is not a valid status value");
    }
}

} // namespace json_detail

// ---- enum <-> string ----
inline std::string toString(DonationStatus status) {
    return json_detail::enumToString(json_detail::kDonationStatuses, status);
}
inline std::string toString(RequestStatus status) {
    return json_detail::enumToString(json_detail::kRequestStatuses, status);
}
inline std::string toString(MatchStatus status) {
    return json_detail::enumToString(json_detail::kMatchStatuses, status);
}
inline bool parseDonationStatus(const std::string& text, DonationStatus& out) {
    return json_detail::enumFromString(json_detail::kDonationStatuses, text, out);
}
inline bool parseRequestStatus(const std::string& text, RequestStatus& out) {
    return json_detail::enumFromString(json_detail::kRequestStatuses, text, out);
}
inline bool parseMatchStatus(const std::string& text, MatchStatus& out) {
    return json_detail::enumFromString(json_detail::kMatchStatuses, text, out);
}

// ---- model -> JSON ----
inline nlohmann::json toJson(const Donation& d) {
    return {{"id", d.id},
            {"donorName", d.donorName},
            {"category", d.category},
            {"totalQuantity", d.totalQuantity},
            {"availableQuantity", d.availableQuantity},
            {"unit", d.unit},
            {"expiryDate", d.expiryDate},
            {"location", d.location},
            {"productBatchNumber", d.productBatchNumber},
            {"isSealed", d.isSealed},
            {"isNonPerishable", d.isNonPerishable},
            {"status", toString(d.status)},
            {"createdAt", d.createdAt},
            {"targetOrganization", d.targetOrganization}};
}

inline nlohmann::json toJson(const FoodRequest& r) {
    return {{"id", r.id},
            {"organizationName", r.organizationName},
            {"category", r.category},
            {"requestedQuantity", r.requestedQuantity},
            {"remainingQuantity", r.remainingQuantity},
            {"unit", r.unit},
            {"urgencyLevel", r.urgencyLevel},
            {"location", r.location},
            {"neededByDate", r.neededByDate},
            {"status", toString(r.status)},
            {"createdAt", r.createdAt}};
}

inline nlohmann::json toJson(const MatchResult& m) {
    return {{"matchId", m.matchId},
            {"donationId", m.donationId},
            {"requestId", m.requestId},
            {"allocatedQuantity", m.allocatedQuantity},
            {"explanation", m.explanation},
            {"status", toString(m.status)},
            {"createdAt", m.createdAt}};
}

inline nlohmann::json toJson(const ReportSummary& s) {
    return {{"totalDonations", s.totalDonations},
            {"acceptedDonations", s.acceptedDonations},
            {"rejectedDonations", s.rejectedDonations},
            {"receivedDonations", s.receivedDonations},
            {"totalRequests", s.totalRequests},
            {"pendingRequests", s.pendingRequests},
            {"fulfilledRequests", s.fulfilledRequests},
            {"totalMatches", s.totalMatches},
            {"proposedMatches", s.proposedMatches},
            {"completedMatches", s.completedMatches},
            {"totalAvailableQuantity", s.totalAvailableQuantity},
            {"totalAllocatedQuantity", s.totalAllocatedQuantity}};
}

// ---- JSON -> model: only keys that are present overwrite `target`. ----
// Throws std::invalid_argument("...") when a present key has the wrong type or
// an unknown enum string. Unknown extra keys are ignored.
inline void applyJson(const nlohmann::json& j, Donation& target) {
    using namespace json_detail;
    readInt(j, "id", target.id);
    readString(j, "donorName", target.donorName);
    readString(j, "category", target.category);
    readInt(j, "totalQuantity", target.totalQuantity);
    readInt(j, "availableQuantity", target.availableQuantity);
    readString(j, "unit", target.unit);
    readString(j, "expiryDate", target.expiryDate);
    readString(j, "location", target.location);
    readString(j, "productBatchNumber", target.productBatchNumber);
    readBool(j, "isSealed", target.isSealed);
    readBool(j, "isNonPerishable", target.isNonPerishable);
    readEnum(j, "status", kDonationStatuses, target.status);
    readString(j, "createdAt", target.createdAt);
    readString(j, "targetOrganization", target.targetOrganization);
}

inline void applyJson(const nlohmann::json& j, FoodRequest& target) {
    using namespace json_detail;
    readInt(j, "id", target.id);
    readString(j, "organizationName", target.organizationName);
    readString(j, "category", target.category);
    readInt(j, "requestedQuantity", target.requestedQuantity);
    readInt(j, "remainingQuantity", target.remainingQuantity);
    readString(j, "unit", target.unit);
    readInt(j, "urgencyLevel", target.urgencyLevel);
    readString(j, "location", target.location);
    readString(j, "neededByDate", target.neededByDate);
    readEnum(j, "status", kRequestStatuses, target.status);
    readString(j, "createdAt", target.createdAt);
}

inline void applyJson(const nlohmann::json& j, MatchResult& target) {
    using namespace json_detail;
    readInt(j, "matchId", target.matchId);
    readInt(j, "donationId", target.donationId);
    readInt(j, "requestId", target.requestId);
    readInt(j, "allocatedQuantity", target.allocatedQuantity);
    readString(j, "explanation", target.explanation);
    readEnum(j, "status", kMatchStatuses, target.status);
    readString(j, "createdAt", target.createdAt);
}

} // namespace sofralink
