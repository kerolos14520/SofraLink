// Strict parsing of auth request bodies. Unknown fields are ignored.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sofralink/auth/Types.hpp"

namespace sofralink {

struct FieldError {
    std::string field;
    std::string code; // required, invalid, too_short, too_long, too_common, contains_phone
};

struct SignupInput {
    std::string phone; // normalized
    std::string password;
    std::string displayName;
    std::string locale = "ar";
    std::string theme = "system";
    Role role = Role::Donor; // never Admin
    std::optional<DonorProfile> profile;        // donors
    std::optional<CharityApplication> charity; // charities
};

struct LoginInput {
    std::string phone; // normalized
    std::string password;
};

std::vector<FieldError> parseSignup(const nlohmann::json& body, SignupInput& out);
struct Preferences {
    std::optional<std::string> locale;
    std::optional<std::string> theme;
};

std::vector<FieldError> parsePreferences(const nlohmann::json& body, Preferences& out);
std::vector<FieldError> parseLogin(const nlohmann::json& body, LoginInput& out);

// Rules for a new password; nullopt means acceptable. `phone` is E.164.
std::optional<std::string> passwordProblem(const std::string& password, const std::string& phone);

// Rules for the values given to --create-admin. Normalizes `phone` and trims `displayName`.
std::vector<FieldError> validateAdmin(std::string& phone, std::string& displayName,
                                      const std::string& password);

} // namespace sofralink
