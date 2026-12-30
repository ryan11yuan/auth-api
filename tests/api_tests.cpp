// The real routes on a real local server, with a fake auth provider: no
// network and no Supabase project needed.
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>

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

    // An empty `authorization` sends no Authorization header.
    httplib::Result get(const std::string& path, const std::string& authorization = "") {
        return httplib::Client(api.url()).Get(path, headers(authorization));
    }
    httplib::Result post(const std::string& path, const std::string& body, const std::string& authorization = "") {
        return httplib::Client(api.url()).Post(path, headers(authorization), body, "application/json");
    }
    static httplib::Headers headers(const std::string& authorization) {
        return authorization.empty() ? httplib::Headers{} : httplib::Headers{{"Authorization", authorization}};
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

// Every protected route must be behind the middleware.
class ProtectedRouteTest : public ApiTest, public ::testing::WithParamInterface<std::pair<const char*, const char*>> {
protected:
    httplib::Result call(const std::string& authorization) {
        const auto [method, path] = GetParam();
        return std::string(method) == "POST" ? post(path, "", authorization) : get(path, authorization);
    }
};

TEST_P(ProtectedRouteTest, MissingOrMalformedTokenIs401) {
    for (const char* header : {"", "Bearer", "Basic x", "Bearer a b"}) {
        SCOPED_TRACE(header);
        expect_error(call(header), 401, "Access token required");
    }
    EXPECT_EQ(auth.calls, 0);
}

TEST_P(ProtectedRouteTest, InvalidTokenIs401) {
    expect_error(call("Bearer good-tokem"), 401, "Invalid or expired token");
    EXPECT_FALSE(auth.signed_out);
}

TEST_P(ProtectedRouteTest, SupabaseDownIs502) {
    auth.down = true;
    expect_error(call("Bearer good-token"), 502, "Auth provider unavailable");
}

INSTANTIATE_TEST_SUITE_P(Routes, ProtectedRouteTest,
                         ::testing::Values(std::pair{"GET", "/protected/profile"},
                                           std::pair{"GET", "/protected/dashboard"},
                                           std::pair{"POST", "/auth/logout"}));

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

TEST_F(ApiTest, DashboardGreetsTheUser) {
    const auto res = get("/protected/dashboard", "Bearer good-token");
    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 200);
    EXPECT_EQ(json::parse(res->body),
              (json{{"message", "Welcome to your dashboard, ada@example.com"}, {"user_id", "user-1"}}));
}

TEST_F(ApiTest, LogoutEndsTheSessionWithAnEmpty204) {
    const auto res = post("/auth/logout", "", "Bearer good-token");
    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 204);
    EXPECT_EQ(res->body, "");
    EXPECT_TRUE(auth.signed_out);
}

TEST_F(ApiTest, LogoutIs502IfSupabaseGoesDownAfterVerification) {
    auth.sign_out_down = true;
    expect_error(post("/auth/logout", "", "Bearer good-token"), 502, "Auth provider unavailable");
}

TEST_F(ApiTest, OpenApiSpecCoversEveryRouteAndMarksTheProtectedOnes) {
    const auto res = get("/openapi.json");
    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 200);
    const json spec = json::parse(res->body);
    EXPECT_EQ(spec["components"]["securitySchemes"]["bearerAuth"],
              (json{{"type", "http"}, {"scheme", "bearer"}, {"bearerFormat", "JWT"}}));

    const std::map<std::string, bool> is_protected{
        {"/auth/signup", false},      {"/auth/login", false},        {"/auth/logout", true},
        {"/public/info", false},      {"/protected/profile", true},  {"/protected/dashboard", true}};
    EXPECT_EQ(spec["paths"].size(), is_protected.size());
    for (const auto& [path, needs_token] : is_protected) {
        SCOPED_TRACE(path);
        ASSERT_TRUE(spec["paths"].contains(path));
        const json& operation = *spec["paths"][path].begin();
        EXPECT_EQ(operation.contains("security"), needs_token);
        EXPECT_EQ(operation["responses"].contains("401"), needs_token || path == "/auth/login");
    }
}

TEST_F(ApiTest, DocsServesSwaggerUi) {
    const auto res = get("/docs");
    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 200);
    EXPECT_TRUE(res->get_header_value("Content-Type").starts_with("text/html"));
    EXPECT_NE(res->body.find("/openapi.json"), std::string::npos);
}

TEST_F(ApiTest, UnknownRouteIsAJson404) {
    expect_error(get("/nope"), 404, "Not found");
}

}  // namespace
