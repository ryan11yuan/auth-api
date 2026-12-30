#include "supabase_auth_client.hpp"

#include <httplib.h>

#include <utility>

#ifndef CPPHTTPLIB_OPENSSL_SUPPORT
#error "cpp-httplib must be built with CPPHTTPLIB_OPENSSL_SUPPORT to reach Supabase over HTTPS"
#endif

using nlohmann::json;
using Status = AuthResult::Status;

namespace {

// Supabase uses different fields for its message depending on the endpoint and
// on whether the Auth service or the API gateway in front of it answered.
std::string error_message(const json& body, int http_status) {
    if (body.is_object()) {
        for (const char* key : {"msg", "error_description", "message", "error"}) {
            const auto it = body.find(key);
            if (it != body.end() && it->is_string()) return it->get<std::string>();
        }
    }
    return "Supabase returned HTTP " + std::to_string(http_status);
}

std::string credentials(const std::string& email, const std::string& password) {
    return json{{"email", email}, {"password", password}}.dump();
}

// A rate limit says nothing about whether the credentials or token are valid,
// so it must not be reported as "wrong password" or "invalid token".
AuthResult rate_limit_as_unavailable(AuthResult result) {
    if (result.http_status == 429) result.status = Status::Unavailable;
    return result;
}

}  // namespace

SupabaseAuthClient::SupabaseAuthClient(std::string base_url, std::string api_key,
                                       std::chrono::milliseconds connect_timeout,
                                       std::chrono::milliseconds read_timeout)
    : base_url_(std::move(base_url)),
      api_key_(std::move(api_key)),
      connect_timeout_(connect_timeout),
      read_timeout_(read_timeout) {}

AuthResult SupabaseAuthClient::send(const std::string& method, const std::string& path,
                                    const std::string& body, const std::string& access_token) const {
    // One client per call: httplib::Client serialises requests on a shared
    // connection, which would make concurrent requests wait for each other.
    httplib::Client client(base_url_);
    client.set_connection_timeout(connect_timeout_);
    client.set_read_timeout(read_timeout_);
    client.set_write_timeout(read_timeout_);

    httplib::Request request;
    request.method = method;
    request.path = path;
    request.set_header("apikey", api_key_);
    request.set_header("Accept", "application/json");
    if (!access_token.empty()) request.set_header("Authorization", "Bearer " + access_token);
    if (!body.empty()) {
        request.body = body;
        request.set_header("Content-Type", "application/json");
    }

    const auto response = client.send(request);
    if (!response) {
        return {Status::Unavailable, nullptr, "request failed: " + httplib::to_string(response.error()), 0};
    }

    const int http_status = response->status;
    json parsed = json::parse(response->body, nullptr, /*allow_exceptions=*/false);
    if (http_status >= 200 && http_status < 300) {
        if (response->body.empty()) return {Status::Ok, nullptr, "", http_status};  // e.g. logout's 204
        if (!parsed.is_object()) return {Status::Unavailable, nullptr, "unexpected non-JSON response", http_status};
        return {Status::Ok, std::move(parsed), "", http_status};
    }
    // Redirects and 5xx mean the service is misconfigured or down; only a 4xx
    // is a verdict on the request itself.
    const bool rejected = http_status >= 400 && http_status < 500;
    return {rejected ? Status::Rejected : Status::Unavailable, nullptr, error_message(parsed, http_status), http_status};
}

AuthResult SupabaseAuthClient::signUp(const std::string& email, const std::string& password) const {
    return send("POST", "/auth/v1/signup", credentials(email, password), "");
}

AuthResult SupabaseAuthClient::signInWithPassword(const std::string& email, const std::string& password) const {
    return rate_limit_as_unavailable(
        send("POST", "/auth/v1/token?grant_type=password", credentials(email, password), ""));
}

AuthResult SupabaseAuthClient::getUser(const std::string& access_token) const {
    return rate_limit_as_unavailable(send("GET", "/auth/v1/user", "", access_token));
}

AuthResult SupabaseAuthClient::signOut(const std::string& access_token) const {
    return rate_limit_as_unavailable(send("POST", "/auth/v1/logout", "", access_token));
}

AuthResult SupabaseAuthClient::health() const {
    return send("GET", "/auth/v1/health", "", "");
}
