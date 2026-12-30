#pragma once

#include <atomic>

#include "auth_client.hpp"

// In-memory AuthClient: one user (ada@example.com / correct-horse) and one
// valid token ("good-token"). Set `down` to simulate an unreachable Supabase.
class FakeAuthClient : public AuthClient {
public:
    using Status = AuthResult::Status;
    using json = nlohmann::json;

    AuthResult signUp(const std::string& email, const std::string& password) const override {
        ++calls;
        if (down) return unavailable();
        if (password.size() < 6) return rejected("Password should be at least 6 characters.");
        json new_user = {{"id", "user-2"}, {"email", email}};
        if (confirm_email) return ok(new_user);
        return ok({{"access_token", "good-token"}, {"user", new_user}});
    }

    AuthResult signInWithPassword(const std::string& email, const std::string& password) const override {
        ++calls;
        if (down) return unavailable();
        if (email != "ada@example.com" || password != "correct-horse") return rejected("Invalid login credentials");
        return ok({{"access_token", "good-token"},
                   {"refresh_token", "refresh"},
                   {"expires_in", 3600},
                   {"expires_at", 1767225600},
                   {"token_type", "bearer"},
                   {"user", user()}});
    }

    AuthResult getUser(const std::string& access_token) const override {
        ++calls;
        if (down) return unavailable();
        if (access_token != "good-token") return rejected("invalid JWT");
        return ok(user());
    }

    AuthResult signOut(const std::string& access_token) const override {
        ++calls;
        if (down || sign_out_down) return unavailable();
        signed_out = access_token == "good-token";
        return ok(nullptr);
    }

    static json user() {
        return {{"id", "user-1"},
                {"aud", "authenticated"},
                {"email", "ada@example.com"},
                {"created_at", "2026-01-01T00:00:00Z"},
                {"last_sign_in_at", "2026-01-02T00:00:00Z"}};
    }

    std::atomic<bool> down = false;
    std::atomic<bool> sign_out_down = false;
    std::atomic<bool> confirm_email = false;
    mutable std::atomic<int> calls = 0;
    mutable std::atomic<bool> signed_out = false;

private:
    static AuthResult ok(json body) { return {Status::Ok, std::move(body), "", 200}; }
    static AuthResult rejected(const std::string& why) { return {Status::Rejected, nullptr, why, 400}; }
    static AuthResult unavailable() { return {Status::Unavailable, nullptr, "down", 0}; }
};
