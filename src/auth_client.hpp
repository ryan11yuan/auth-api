#pragma once

#include <nlohmann/json.hpp>
#include <string>

// Outcome of a call to the auth provider.
struct AuthResult {
    enum class Status {
        Ok,           // the provider accepted the request; see body
        Rejected,     // the provider answered with an error; see error
        Unavailable,  // unreachable, timed out, rate limited or failing itself
    };

    Status status = Status::Unavailable;
    nlohmann::json body;  // provider's JSON response (Ok only)
    std::string error;    // human-readable reason (not Ok)
    int http_status = 0;  // provider's HTTP status, 0 if it never answered

    bool ok() const { return status == Status::Ok; }
    bool unavailable() const { return status == Status::Unavailable; }
};

// What the routes need from an auth provider. The server uses
// SupabaseAuthClient; the tests use a fake. Implementations must be safe to
// call from several threads at once.
class AuthClient {
public:
    virtual ~AuthClient() = default;

    virtual AuthResult signUp(const std::string& email, const std::string& password) const = 0;
    virtual AuthResult signInWithPassword(const std::string& email, const std::string& password) const = 0;
    virtual AuthResult getUser(const std::string& access_token) const = 0;
    virtual AuthResult signOut(const std::string& access_token) const = 0;
};
