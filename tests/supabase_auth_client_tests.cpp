// SupabaseAuthClient against a local stand-in for Supabase: checks the exact
// requests it sends and how it classifies the answers.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "supabase_auth_client.hpp"
#include "test_server.hpp"

using nlohmann::json;
using Status = AuthResult::Status;

namespace {

class SupabaseAuthClientTest : public ::testing::Test {
protected:
    void SetUp() override {
        const auto handler = [this](const httplib::Request& req, httplib::Response& res) {
            seen = req;
            res.status = reply_status;
            res.set_content(reply_body, "application/json");
        };
        supabase.server.Get(".*", handler);
        supabase.server.Post(".*", handler);
        supabase.start();
    }

    SupabaseAuthClient client() const { return {supabase.url(), "test-key"}; }

    int reply_status = 200;
    std::string reply_body = "{}";
    httplib::Request seen;
    TestServer supabase;
};

TEST_F(SupabaseAuthClientTest, SignUpSendsCredentialsAndApiKey) {
    reply_body = R"({"id":"u1"})";
    const AuthResult result = client().signUp("a@b.co", "pa\"ss");
    EXPECT_TRUE(result.ok());
    EXPECT_EQ(result.body["id"], "u1");
    EXPECT_EQ(seen.method, "POST");
    EXPECT_EQ(seen.path, "/auth/v1/signup");
    EXPECT_EQ(seen.get_header_value("apikey"), "test-key");
    EXPECT_EQ(json::parse(seen.body), (json{{"email", "a@b.co"}, {"password", "pa\"ss"}}));
}

TEST_F(SupabaseAuthClientTest, SignInUsesThePasswordGrant) {
    EXPECT_TRUE(client().signInWithPassword("a@b.co", "pw").ok());
    EXPECT_EQ(seen.method, "POST");
    EXPECT_EQ(seen.target, "/auth/v1/token?grant_type=password");
    EXPECT_EQ(json::parse(seen.body), (json{{"email", "a@b.co"}, {"password", "pw"}}));
}

TEST_F(SupabaseAuthClientTest, GetUserSendsTheBearerToken) {
    EXPECT_TRUE(client().getUser("tok").ok());
    EXPECT_EQ(seen.method, "GET");
    EXPECT_EQ(seen.path, "/auth/v1/user");
    EXPECT_EQ(seen.get_header_value("Authorization"), "Bearer tok");
    EXPECT_EQ(seen.get_header_value("apikey"), "test-key");
}

TEST_F(SupabaseAuthClientTest, SignOutAcceptsAnEmpty204) {
    reply_status = 204;
    reply_body = "";
    EXPECT_TRUE(client().signOut("tok").ok());
    EXPECT_EQ(seen.method, "POST");
    EXPECT_EQ(seen.path, "/auth/v1/logout");
    EXPECT_EQ(seen.get_header_value("Authorization"), "Bearer tok");
}

TEST_F(SupabaseAuthClientTest, HealthSendsTheApiKey) {
    EXPECT_TRUE(client().health().ok());
    EXPECT_EQ(seen.path, "/auth/v1/health");
    EXPECT_EQ(seen.get_header_value("apikey"), "test-key");
}

TEST_F(SupabaseAuthClientTest, ClientErrorsAreRejectedWithSupabasesMessage) {
    reply_status = 422;
    reply_body = R"({"code":422,"error_code":"weak_password","msg":"Password should be at least 6 characters."})";
    const AuthResult result = client().signUp("a@b.co", "x");
    EXPECT_EQ(result.status, Status::Rejected);
    EXPECT_EQ(result.error, "Password should be at least 6 characters.");
}

TEST_F(SupabaseAuthClientTest, ServerErrorsAndNonJsonAreUnavailable) {
    reply_status = 503;
    EXPECT_TRUE(client().getUser("tok").unavailable());
    reply_status = 200;
    reply_body = "<html>captive portal</html>";
    EXPECT_TRUE(client().getUser("tok").unavailable());
}

TEST_F(SupabaseAuthClientTest, RateLimitIsNotAVerdictOnTokenOrPassword) {
    reply_status = 429;
    EXPECT_TRUE(client().getUser("tok").unavailable());
    EXPECT_TRUE(client().signInWithPassword("a@b.co", "pw").unavailable());
    EXPECT_EQ(client().signUp("a@b.co", "pw").status, Status::Rejected);
}

TEST(SupabaseAuthClient, UnreachableIsUnavailable) {
    // Port 1 on localhost: nothing listens there, so the connection is refused.
    const SupabaseAuthClient client("http://127.0.0.1:1", "test-key");
    EXPECT_TRUE(client.getUser("tok").unavailable());
}

TEST(SupabaseAuthClient, SlowResponseTimesOutAsUnavailable) {
    TestServer slow;
    slow.server.Get(".*", [](const httplib::Request&, httplib::Response&) {
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
    });
    slow.start();
    const SupabaseAuthClient client(slow.url(), "test-key", std::chrono::milliseconds(200), std::chrono::milliseconds(200));
    EXPECT_TRUE(client.getUser("tok").unavailable());
}

}  // namespace
