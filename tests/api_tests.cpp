// The real routes on a real local server, with a fake auth provider: no
// network and no Supabase project needed.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "api.hpp"
#include "fake_auth_client.hpp"
#include "test_server.hpp"

using nlohmann::json;

namespace {

class ApiTest : public ::testing::Test {
protected:
    void SetUp() override {
        register_routes(api.server, auth);
        api.start();
    }

    httplib::Result post(const std::string& path, const std::string& body) {
        return httplib::Client(api.url()).Post(path, body, "application/json");
    }

    // GET, with an Authorization header unless `authorization` is empty.
    httplib::Result get(const std::string& path, const std::string& authorization = "") {
        httplib::Headers headers;
        if (!authorization.empty()) headers.emplace("Authorization", authorization);
        return httplib::Client(api.url()).Get(path, headers);
    }

    static void expect_error(const httplib::Result& res, int status, const std::string& message) {
        ASSERT_TRUE(res);
        EXPECT_EQ(res->status, status);
        EXPECT_EQ(json::parse(res->body), (json{{"error", message}}));
        EXPECT_EQ(res->get_header_value("WWW-Authenticate"), status == 401 ? "Bearer" : "");
    }

    FakeAuthClient auth;  // declared first: must outlive the server
    TestServer api;
};

const char* const kLogin = R"({"email":"ada@example.com","password":"correct-horse"})";

TEST_F(ApiTest, SignupAndLoginRejectBadBodiesWithoutCallingSupabase) {
    for (const char* path : {"/auth/signup", "/auth/login"}) {
        for (const char* body : {"", "not json", "[]", "\"text\""}) {
            SCOPED_TRACE(std::string(path) + " " + body);
            expect_error(post(path, body), 400, "Request body must be a JSON object");
        }
        for (const char* body : {"{}", R"({"email":"a@b.co"})", R"({"password":"secret1"})",
                                 R"({"email":"","password":"secret1"})", R"({"email":"a@b.co","password":""})",
                                 R"({"email":"a@b.co","password":123456})", R"({"email":null,"password":"secret1"})"}) {
            SCOPED_TRACE(std::string(path) + " " + body);
            expect_error(post(path, body), 400, "Email and password are required");
        }
    }
    EXPECT_EQ(auth.calls, 0);
}

TEST_F(ApiTest, SignupReturnsTheUserWithOrWithoutEmailConfirmation) {
    for (const bool confirm_email : {false, true}) {
        auth.confirm_email = confirm_email;
        const auto res = post("/auth/signup", R"({"email":"new@example.com","password":"secret1"})");
        ASSERT_TRUE(res);
        EXPECT_EQ(res->status, 201);
        EXPECT_EQ(json::parse(res->body), (json{{"id", "user-2"}, {"email", "new@example.com"}}));
    }
}

TEST_F(ApiTest, SignupPassesSupabasesErrorThrough) {
    expect_error(post("/auth/signup", R"({"email":"a@b.co","password":"x"})"), 400,
                 "Password should be at least 6 characters.");
}

TEST_F(ApiTest, LoginReturnsTheSession) {
    const auto res = post("/auth/login", kLogin);
    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 200);
    EXPECT_EQ(json::parse(res->body), (json{{"access_token", "good-token"},
                                            {"refresh_token", "refresh"},
                                            {"expires_in", 3600},
                                            {"token_type", "bearer"},
                                            {"user", FakeAuthClient::user()}}));
}

TEST_F(ApiTest, LoginWithWrongPasswordIs401) {
    expect_error(post("/auth/login", R"({"email":"ada@example.com","password":"nope"})"), 401,
                 "Invalid login credentials");
}

TEST_F(ApiTest, SignupAndLoginAre502WhenSupabaseIsDown) {
    auth.down = true;
    expect_error(post("/auth/signup", kLogin), 502, "Auth provider unavailable");
    expect_error(post("/auth/login", kLogin), 502, "Auth provider unavailable");
}

TEST_F(ApiTest, PublicInfoNeedsNoToken) {
    const auto res = get("/public/info");
    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 200);
    EXPECT_EQ(json::parse(res->body), (json{{"message", "Welcome stranger! This info is public."}}));
}

TEST_F(ApiTest, ProfileWithoutABearerTokenIs401) {
    for (const char* header : {"", "Bearer", "Basic x", "Bearer a b"}) {
        SCOPED_TRACE(header);
        expect_error(get("/protected/profile", header), 401, "Access token required");
    }
    EXPECT_EQ(auth.calls, 0);
}

TEST_F(ApiTest, ProfileWithAValidTokenReturnsTheUser) {
    for (const char* header : {"Bearer good-token", "bearer good-token"}) {
        const auto res = get("/protected/profile", header);
        ASSERT_TRUE(res);
        EXPECT_EQ(res->status, 200);
        EXPECT_EQ(json::parse(res->body), (json{{"id", "user-1"},
                                                {"email", "ada@example.com"},
                                                {"created_at", "2026-01-01T00:00:00Z"},
                                                {"last_sign_in_at", "2026-01-02T00:00:00Z"}}));
    }
}

TEST_F(ApiTest, ProfileWithAnInvalidTokenIs401) {
    expect_error(get("/protected/profile", "Bearer good-tokem"), 401, "Invalid or expired token");
}

TEST_F(ApiTest, ProfileIs502WhenSupabaseIsDown) {
    auth.down = true;
    expect_error(get("/protected/profile", "Bearer good-token"), 502, "Auth provider unavailable");
}

TEST_F(ApiTest, UnknownRouteIsAJson404) {
    expect_error(get("/nope"), 404, "Not found");
}

}  // namespace
