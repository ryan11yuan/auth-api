#pragma once

#include <httplib.h>

#include <functional>
#include <nlohmann/json.hpp>
#include <string>

#include "auth_client.hpp"

// The user behind a request, as confirmed by the auth provider.
struct AuthenticatedUser {
    std::string id;
    std::string email;
    nlohmann::json created_at;       // timestamp string, or null
    nlohmann::json last_sign_in_at;  // timestamp string, or null
    std::string access_token;        // the verified token, needed to log out
};

using ProtectedHandler =
    std::function<void(const httplib::Request&, httplib::Response&, const AuthenticatedUser&)>;

// Wraps a route handler so that it only runs with a verified user. Answers 401
// if the token is missing, malformed, invalid or expired, and 502 if it cannot
// be verified. `auth` must outlive the returned handler.
httplib::Server::Handler require_auth(const AuthClient& auth, ProtectedHandler handler);
