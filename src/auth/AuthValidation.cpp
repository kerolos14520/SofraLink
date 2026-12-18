#include "sofralink/auth/AuthValidation.hpp"

#include "sofralink/security/CommonPasswords.hpp"
#include "sofralink/security/Phone.hpp"

namespace sofralink {
namespace {

using nlohmann::json;

std::size_t codePoints(const std::string& text) {
    std::size_t count = 0;
    for (const char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++count;
    }
    return count;
}

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(' ');
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

bool hasControlCharacters(const std::string& text) {
    for (const char c : text) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) return true;
    }
    return false;
}

// A missing key, null and "" all mean "not provided".
std::string readString(const json& body, const char* field, std::vector<FieldError>& errors) {
    const auto found = body.find(field);
    if (found == body.end() || found->is_null()) return "";
    if (!found->is_string()) {
        errors.push_back({field, "invalid"});
        return "";
    }
    return found->get<std::string>();
}

bool reported(const std::vector<FieldError>& errors, const char* field) {
    for (const auto& error : errors) {
        if (error.field == field) return true;
    }
    return false;
}

// Trimmed text of min..max characters; nullopt if absent or invalid.
std::optional<std::string> readText(const json& body, const char* field, std::size_t min,
                                    std::size_t max, bool required, std::vector<FieldError>& errors) {
    const std::string value = trim(readString(body, field, errors));
    if (reported(errors, field)) return std::nullopt;
    if (value.empty()) {
        if (required) errors.push_back({field, "required"});
        return std::nullopt;
    }
    if (hasControlCharacters(value)) errors.push_back({field, "invalid"});
    else if (codePoints(value) < min) errors.push_back({field, "too_short"});
    else if (codePoints(value) > max) errors.push_back({field, "too_long"});
    else return value;
    return std::nullopt;
}

std::string readPhone(const json& body, std::vector<FieldError>& errors) {
    const std::string raw = readString(body, "phone", errors);
    if (reported(errors, "phone")) return "";
    if (raw.empty()) {
        errors.push_back({"phone", "required"});
        return "";
    }
    const auto normalized = normalizeEgyptianMobile(raw);
    if (!normalized) errors.push_back({"phone", "invalid"});
    return normalized.value_or("");
}

// "example.org" becomes "https://example.org"; nullopt if it does not look like a web address.
std::optional<std::string> normalizeWebsite(std::string url) {
    if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) {
        if (url.find("://") != std::string::npos) return std::nullopt;
        url = "https://" + url;
    }
    const auto start = url.find("://") + 3;
    const std::string host = url.substr(start, url.find('/', start) - start);
    const auto dot = host.find('.');
    if (dot == std::string::npos || dot == 0 || host.back() == '.' || url.find(' ') != std::string::npos) {
        return std::nullopt;
    }
    return url;
}

int readGovernorate(const json& body, std::vector<FieldError>& errors) {
    const auto found = body.find("governorateId");
    if (found == body.end() || found->is_null()) {
        errors.push_back({"governorateId", "required"});
        return 0;
    }
    if (found->is_number_integer() && found->get<double>() >= 1 && found->get<double>() <= 27) {
        return found->get<int>();
    }
    errors.push_back({"governorateId", "invalid"});
    return 0;
}

std::optional<std::string> readChoice(const json& body, const char* field,
                                      std::initializer_list<const char*> allowed,
                                      std::vector<FieldError>& errors) {
    const std::string value = readString(body, field, errors);
    if (reported(errors, field) || value.empty()) return std::nullopt;
    for (const char* option : allowed) {
        if (value == option) return value;
    }
    errors.push_back({field, "invalid"});
    return std::nullopt;
}

} // namespace

std::optional<std::string> passwordProblem(const std::string& password, const std::string& phone) {
    if (password.empty()) return "required";
    if (codePoints(password) < 10) return "too_short";
    if (codePoints(password) > 128) return "too_long";
    if (isCommonPassword(password)) return "too_common";
    // "+201012345678" -> "1012345678", which also matches the local form 01012345678.
    if (phone.size() == 13 && password.find(phone.substr(3)) != std::string::npos) return "contains_phone";
    return std::nullopt;
}

std::vector<FieldError> parseSignup(const json& body, SignupInput& out) {
    std::vector<FieldError> errors;
    if (!body.is_object()) return {{"body", "invalid"}};

    out.phone = readPhone(body, errors);
    out.password = readString(body, "password", errors);
    if (!reported(errors, "password")) {
        if (const auto problem = passwordProblem(out.password, out.phone)) {
            errors.push_back({"password", *problem});
        }
    }
    out.locale = readChoice(body, "locale", {"ar", "en"}, errors).value_or("ar");
    out.theme = readChoice(body, "theme", {"light", "dark", "system"}, errors).value_or("system");

    const std::string role = readString(body, "role", errors);
    if (role == "DONOR") out.role = Role::Donor;
    else if (role == "CHARITY") out.role = Role::Charity;
    else errors.push_back({"role", role.empty() ? "required" : "invalid"});

    out.profile.reset();
    out.charity.reset();
    if (role == "CHARITY") {
        // The account is shown under the organization's name until it is linked to a charity.
        CharityApplication charity;
        charity.charityName = readText(body, "charityName", 2, 60, true, errors).value_or("");
        const auto website = readText(body, "charityWebsite", 4, 200, true, errors);
        if (website) {
            const auto normalized = normalizeWebsite(*website);
            if (normalized) charity.website = *normalized;
            else errors.push_back({"charityWebsite", "invalid"});
        }
        charity.governorateId = readGovernorate(body, errors);
        charity.city = readText(body, "city", 2, 60, true, errors).value_or("");
        out.displayName = charity.charityName;
        out.charity = charity;
        return errors;
    }

    out.displayName = readText(body, "displayName", 2, 60, true, errors).value_or("");
    if (role != "DONOR") return errors;

    DonorProfile profile;
    const std::string type = readString(body, "donorType", errors);
    if (type == "RESTAURANT") profile.type = DonorType::Restaurant;
    else if (type != "INDIVIDUAL") errors.push_back({"donorType", type.empty() ? "required" : "invalid"});
    const bool restaurant = profile.type == DonorType::Restaurant;

    if (restaurant) {
        profile.restaurantName = readText(body, "restaurantName", 2, 80, true, errors);
    }
    profile.address = readText(body, "address", 5, 200, restaurant, errors);
    profile.city = readText(body, "city", 2, 60, true, errors);
    const int governorate = readGovernorate(body, errors);
    if (governorate != 0) profile.governorateId = governorate;
    out.profile = profile;
    return errors;
}

std::vector<FieldError> parsePreferences(const json& body, Preferences& out) {
    std::vector<FieldError> errors;
    if (!body.is_object()) return {{"body", "invalid"}};
    out.locale = readChoice(body, "locale", {"ar", "en"}, errors);
    out.theme = readChoice(body, "theme", {"light", "dark", "system"}, errors);
    if (errors.empty() && !out.locale && !out.theme) errors.push_back({"body", "required"});
    return errors;
}

std::vector<FieldError> parseLogin(const json& body, LoginInput& out) {
    std::vector<FieldError> errors;
    if (!body.is_object()) return {{"body", "invalid"}};
    out.phone = readPhone(body, errors);
    out.password = readString(body, "password", errors);
    if (!reported(errors, "password")) {
        if (out.password.empty()) errors.push_back({"password", "required"});
        else if (out.password.size() > 512) errors.push_back({"password", "too_long"});
    }
    return errors;
}

std::vector<FieldError> validateAdmin(std::string& phone, std::string& displayName,
                                      const std::string& password) {
    SignupInput input;
    // Borrows the sign-up rules; the placeholder profile is discarded.
    auto errors = parseSignup({{"phone", phone}, {"password", password}, {"displayName", displayName},
                               {"role", "DONOR"}, {"donorType", "INDIVIDUAL"}, {"city", "Cairo"},
                               {"governorateId", 1}},
                              input);
    if (errors.empty()) {
        phone = input.phone;
        displayName = input.displayName;
    }
    return errors;
}

} // namespace sofralink
