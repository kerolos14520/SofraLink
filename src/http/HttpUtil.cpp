#include "sofralink/http/HttpUtil.hpp"

namespace sofralink::web {
namespace {

using nlohmann::json;

void sendJson(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(-1, ' ', false, json::error_handler_t::replace),
                    "application/json; charset=utf-8");
}

// "https://host:port/path" -> "https://host:port"
std::string originOf(const std::string& url) {
    const auto scheme = url.find("://");
    if (scheme == std::string::npos) return url;
    return url.substr(0, url.find('/', scheme + 3));
}

} // namespace

void sendData(httplib::Response& res, json data, int status) {
    sendJson(res, status, {{"success", true}, {"data", std::move(data)}, {"message", "OK"}});
}

void sendError(httplib::Response& res, int status, const std::string& code, const std::string& message) {
    sendJson(res, status, {{"success", false}, {"errors", {{{"code", code}}}}, {"message", message}});
}

void sendFieldErrors(httplib::Response& res, const std::vector<FieldError>& errors, int status) {
    json list = json::array();
    for (const auto& error : errors) list.push_back({{"field", error.field}, {"code", error.code}});
    sendJson(res, status, {{"success", false}, {"errors", list}, {"message", "Please check the form."}});
}

void sendRateLimited(httplib::Response& res, int retryAfter) {
    res.set_header("Retry-After", std::to_string(retryAfter));
    sendError(res, 429, "rate_limited", "Too many attempts. Please try again later.");
}

std::string cookieValue(const httplib::Request& req, const std::string& name) {
    const std::string header = req.get_header_value("Cookie");
    std::size_t start = 0;
    while (start < header.size()) {
        std::size_t end = header.find(';', start);
        if (end == std::string::npos) end = header.size();
        while (start < end && header[start] == ' ') ++start;
        if (header.compare(start, name.size() + 1, name + "=") == 0) {
            return header.substr(start + name.size() + 1, end - start - name.size() - 1);
        }
        start = end + 1;
    }
    return "";
}

ClientInfo clientOf(const httplib::Request& req) {
    return {req.remote_addr, req.get_header_value("User-Agent")};
}

bool sameOrigin(const httplib::Request& req, const std::string& appBaseUrl) {
    const std::string fetchSite = req.get_header_value("Sec-Fetch-Site");
    if (!fetchSite.empty()) return fetchSite == "same-origin";
    const std::string origin = req.get_header_value("Origin");
    const std::string host = req.get_header_value("Host");
    return !origin.empty() && (origin == originOf(appBaseUrl) || origin == "http://" + host ||
                               origin == "https://" + host);
}

} // namespace sofralink::web
