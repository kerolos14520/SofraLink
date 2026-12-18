// Small helpers shared by the HTTP route files.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "sofralink/auth/AuthValidation.hpp"
#include "sofralink/auth/SessionService.hpp"

namespace sofralink::web {

inline const std::string kSessionCookie = "sofra_sid";

void sendData(httplib::Response& res, nlohmann::json data, int status = 200);
void sendError(httplib::Response& res, int status, const std::string& code, const std::string& message);
void sendFieldErrors(httplib::Response& res, const std::vector<FieldError>& errors, int status = 422);
void sendRateLimited(httplib::Response& res, int retryAfter);

std::string cookieValue(const httplib::Request& req, const std::string& name);
ClientInfo clientOf(const httplib::Request& req);

// Browsers set Sec-Fetch-Site / Origin themselves; scripts on other sites cannot forge them.
bool sameOrigin(const httplib::Request& req, const std::string& appBaseUrl);

} // namespace sofralink::web
