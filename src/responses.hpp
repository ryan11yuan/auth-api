#pragma once

#include <httplib.h>

#include <nlohmann/json.hpp>
#include <string>

inline void send_json(httplib::Response& res, int status, const nlohmann::json& body) {
    res.status = status;
    res.set_content(body.dump(), "application/json");
}

inline void send_error(httplib::Response& res, int status, const std::string& message) {
    send_json(res, status, {{"error", message}});
}

// Every 401 names the expected scheme, as RFC 9110 requires.
inline void send_unauthorized(httplib::Response& res, const std::string& message) {
    res.set_header("WWW-Authenticate", "Bearer");
    send_error(res, 401, message);
}

inline void send_unavailable(httplib::Response& res) {
    send_error(res, 502, "Auth provider unavailable");
}
