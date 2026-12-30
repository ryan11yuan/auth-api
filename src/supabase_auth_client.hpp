#pragma once

#include <chrono>
#include <string>

#include "auth_client.hpp"

// Calls the Supabase Auth REST API directly (there is no C++ SDK).
class SupabaseAuthClient : public AuthClient {
public:
    // base_url is scheme://host[:port] without a trailing slash.
    SupabaseAuthClient(std::string base_url, std::string api_key,
                       std::chrono::milliseconds connect_timeout = std::chrono::seconds(5),
                       std::chrono::milliseconds read_timeout = std::chrono::seconds(10));

    AuthResult signUp(const std::string& email, const std::string& password) const override;
    AuthResult signInWithPassword(const std::string& email, const std::string& password) const override;
    AuthResult getUser(const std::string& access_token) const override;
    AuthResult signOut(const std::string& access_token) const override;

    // GET /auth/v1/health: is the URL right, the key accepted, the service up?
    AuthResult health() const;

private:
    AuthResult send(const std::string& method, const std::string& path, const std::string& body,
                    const std::string& access_token) const;

    std::string base_url_;
    std::string api_key_;
    std::chrono::milliseconds connect_timeout_;
    std::chrono::milliseconds read_timeout_;
};
