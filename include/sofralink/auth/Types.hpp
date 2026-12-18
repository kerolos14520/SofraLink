// Account domain types shared by repositories, services and HTTP handlers.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace sofralink {

using UnixTime = std::int64_t; // seconds, UTC

enum class Role { Donor, Charity, Admin };
enum class DonorType { Individual, Restaurant };
enum class SessionKind { PreAuth, Auth };

struct User {
    std::int64_t id = 0;
    std::string phone; // E.164
    std::string passwordHash;
    Role role = Role::Donor;
    std::string displayName;
    std::string locale = "ar";
    std::string theme = "system";
    bool phoneVerified = false;
    bool suspended = false;
};

struct DonorProfile {
    DonorType type = DonorType::Individual;
    std::optional<std::string> restaurantName;
    std::optional<int> governorateId;
    std::optional<std::string> city;
    std::optional<std::string> address;
};

struct CharityApplication {
    std::string charityName;
    std::string website;
    int governorateId = 0;
    std::string city;
};

struct Session {
    std::int64_t id = 0;
    std::string tokenHash; // SHA-256 of the cookie value; the token itself is never stored
    std::optional<std::int64_t> userId;
    SessionKind kind = SessionKind::PreAuth;
    std::string csrfToken;
    UnixTime createdAt = 0;
    UnixTime lastSeenAt = 0;
    UnixTime expiresAt = 0;
    std::string ip;
    std::string userAgent;
};

struct OtpRecord {
    std::int64_t id = 0;
    std::string codeHash;
    UnixTime expiresAt = 0;
    int attempts = 0;
    bool consumed = false;
};

struct AuditEntry {
    std::optional<std::int64_t> actorUserId;
    std::string action;
    std::string targetType;
    std::string targetId;
    std::string detailsJson = "{}";
    std::string ip;
};

struct ClientInfo {
    std::string ip;
    std::string userAgent;
};

} // namespace sofralink
