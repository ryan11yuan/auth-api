#include "api.hpp"

#include <exception>
#include <iostream>
#include <optional>
#include <string>

#include "auth_middleware.hpp"
#include "docs.hpp"
#include "responses.hpp"

using httplib::Request;
using httplib::Response;
using nlohmann::json;

namespace {

struct Credentials {
    std::string email;
    std::string password;
};

// Reads {"email","password"} from the body. On any problem it sends the 400
// itself and returns nullopt.
std::optional<Credentials> read_credentials(const Request& req, Response& res) {
    const json body = json::parse(req.body, nullptr, /*allow_exceptions=*/false);
    if (!body.is_object()) {
        send_error(res, 400, "Request body must be a JSON object");
        return std::nullopt;
    }
    const auto text = [&](const char* key) -> std::string {
        const auto it = body.find(key);
        return it != body.end() && it->is_string() ? it->get<std::string>() : "";
    };
    Credentials credentials{text("email"), text("password")};
    if (credentials.email.empty() || credentials.password.empty()) {
        send_error(res, 400, "Email and password are required");
        return std::nullopt;
    }
    return credentials;
}

// value[key], or null when it is absent.
json field(const json& value, const char* key) {
    const auto it = value.find(key);
    return it == value.end() ? json(nullptr) : *it;
}

void add_error_handlers(httplib::Server& server) {
    server.set_exception_handler([](const Request& req, Response& res, std::exception_ptr error) {
        try {
            std::rethrow_exception(error);
        } catch (const std::exception& e) {
            std::cerr << req.method << " " << req.path << " failed: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << req.method << " " << req.path << " failed" << std::endl;
        }
        send_error(res, 500, "Internal server error");
    });
    // Errors raised by the server itself (unknown route, body too large, ...).
    server.set_error_handler([](const Request&, Response& res) {
        if (!res.body.empty()) return;
        send_error(res, res.status, res.status == 404 ? "Not found" : httplib::status_message(res.status));
    });
}

}  // namespace

void register_routes(httplib::Server& server, const AuthClient& auth) {
    server.set_payload_max_length(64 * 1024);
    add_error_handlers(server);
    register_docs(server);

    server.Post("/auth/signup", [&auth](const Request& req, Response& res) {
        const auto credentials = read_credentials(req, res);
        if (!credentials) return;

        const AuthResult result = auth.signUp(credentials->email, credentials->password);
        if (result.unavailable()) return send_unavailable(res);
        if (!result.ok()) return send_error(res, 400, result.error);
        // With "Confirm email" off, Supabase answers with a session that holds
        // the user; with it on, the answer is the user itself.
        const json user = field(result.body, "user");
        send_json(res, 201, user.is_object() ? user : result.body);
    });

    server.Post("/auth/login", [&auth](const Request& req, Response& res) {
        const auto credentials = read_credentials(req, res);
        if (!credentials) return;

        const AuthResult result = auth.signInWithPassword(credentials->email, credentials->password);
        if (result.unavailable()) return send_unavailable(res);
        if (!result.ok()) {
            // The client gets one generic message; the log says why (for
            // example "Email not confirmed").
            std::cerr << "Login rejected by Supabase: " << result.error << std::endl;
            return send_unauthorized(res, "Invalid login credentials");
        }
        json session;
        for (const char* key : {"access_token", "refresh_token", "expires_in", "token_type", "user"}) {
            session[key] = field(result.body, key);
        }
        send_json(res, 200, session);
    });

    server.Get("/public/info", [](const Request&, Response& res) {
        send_json(res, 200, {{"message", "Welcome stranger! This info is public."}});
    });

    server.Post("/auth/logout", require_auth(auth, [&auth](const Request&, Response& res, const AuthenticatedUser& user) {
        const AuthResult result = auth.signOut(user.access_token);
        if (result.unavailable()) return send_unavailable(res);
        // Verified a moment ago but refused now: the session just ended.
        if (!result.ok()) return send_unauthorized(res, "Invalid or expired token");
        res.status = 204;
    }));

    server.Get("/protected/profile", require_auth(auth, [](const Request&, Response& res, const AuthenticatedUser& user) {
        send_json(res, 200, {{"id", user.id},
                             {"email", user.email},
                             {"created_at", user.created_at},
                             {"last_sign_in_at", user.last_sign_in_at}});
    }));

    server.Get("/protected/dashboard", require_auth(auth, [](const Request&, Response& res, const AuthenticatedUser& user) {
        send_json(res, 200, {{"message", "Welcome to your dashboard, " + user.email}, {"user_id", user.id}});
    }));
}
