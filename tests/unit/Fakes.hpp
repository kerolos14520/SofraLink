// In-memory repositories so that service tests run without a database.
#pragma once

#include <algorithm>
#include <map>
#include <vector>

#include "sofralink/auth/OtpSender.hpp"
#include "sofralink/repositories/Repositories.hpp"

namespace sofralink::test {

struct FakeUsers : UserRepository {
    std::vector<User> rows;
    std::map<std::int64_t, DonorProfile> profiles;
    std::map<std::int64_t, CharityApplication> applications;
    int failedLogins = 0;
    std::optional<UnixTime> lockedUntil;

    std::optional<std::int64_t> create(const User& user, const std::optional<DonorProfile>& profile,
                                       const std::optional<CharityApplication>& application) override {
        if (findByPhone(user.phone)) return std::nullopt;
        rows.push_back(user);
        rows.back().id = static_cast<std::int64_t>(rows.size());
        if (profile) profiles[rows.back().id] = *profile;
        if (application) applications[rows.back().id] = *application;
        return rows.back().id;
    }
    std::optional<User> findByPhone(const std::string& phone) override {
        for (const auto& row : rows) {
            if (row.phone == phone) return row;
        }
        return std::nullopt;
    }
    std::optional<User> findById(std::int64_t id) override {
        for (const auto& row : rows) {
            if (row.id == id) return row;
        }
        return std::nullopt;
    }
    std::optional<DonorProfile> findDonorProfile(std::int64_t id) override {
        const auto found = profiles.find(id);
        if (found == profiles.end()) return std::nullopt;
        return found->second;
    }
    void setPasswordHash(std::int64_t id, const std::string& hash) override { rows.at(id - 1).passwordHash = hash; }
    void setLoginState(std::int64_t, int failures, std::optional<UnixTime> until) override {
        failedLogins = failures;
        lockedUntil = until;
    }
    void setPreferences(std::int64_t id, const std::string& locale, const std::string& theme) override {
        rows.at(id - 1).locale = locale;
        rows.at(id - 1).theme = theme;
    }
    void markPhoneVerified(std::int64_t id, UnixTime) override { rows.at(id - 1).phoneVerified = true; }
};

struct FakeSessions : SessionRepository {
    std::map<std::int64_t, Session> rows;
    std::int64_t nextId = 1;

    std::int64_t create(const Session& session) override {
        rows[nextId] = session;
        rows[nextId].id = nextId;
        return nextId++;
    }
    std::optional<Session> findByTokenHash(const std::string& hash) override {
        for (const auto& [id, row] : rows) {
            if (row.tokenHash == hash) return row;
        }
        return std::nullopt;
    }
    void touch(std::int64_t id, UnixTime at) override { rows.at(id).lastSeenAt = at; }
    void remove(std::int64_t id) override { rows.erase(id); }
    void removeExpired(UnixTime, UnixTime) override {}
};

struct FakeOtps : OtpRepository {
    std::vector<std::pair<std::string, OtpRecord>> rows;

    void create(const std::string& phone, const std::string&, const std::string& hash, UnixTime expires) override {
        rows.push_back({phone, {static_cast<std::int64_t>(rows.size()) + 1, hash, expires, 0, false}});
    }
    std::optional<OtpRecord> latest(const std::string& phone, const std::string&) override {
        for (auto it = rows.rbegin(); it != rows.rend(); ++it) {
            if (it->first == phone) return it->second;
        }
        return std::nullopt;
    }
    bool claimAttempt(std::int64_t id, int max) override {
        OtpRecord& row = rows.at(id - 1).second;
        if (row.consumed || row.attempts >= max) return false;
        ++row.attempts;
        return true;
    }
    bool consume(std::int64_t id, UnixTime) override {
        OtpRecord& row = rows.at(id - 1).second;
        if (row.consumed) return false;
        row.consumed = true;
        return true;
    }
};

struct FakeLimits : RateLimitRepository {
    std::map<std::string, std::map<UnixTime, int>> rows;

    int increment(const std::string& key, UnixTime window) override { return ++rows[key][window]; }
    std::optional<UnixTime> latestWindow(const std::string& key) override {
        const auto found = rows.find(key);
        if (found == rows.end() || found->second.empty()) return std::nullopt;
        return found->second.rbegin()->first;
    }
    void clear(const std::string& key) override { rows.erase(key); }
};

struct FakeAudit : AuditRepository {
    std::vector<AuditEntry> rows;
    void record(const AuditEntry& entry) override { rows.push_back(entry); }
};

struct FakeSender : OtpSender {
    std::string lastCode;
    void send(const std::string&, const std::string& code) override { lastCode = code; }
};

} // namespace sofralink::test
