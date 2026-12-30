#include "auth_middleware.hpp"

#include <utility>

#include "bearer.hpp"
#include "responses.hpp"

using nlohmann::json;

httplib::Server::Handler require_auth(const AuthClient& auth, ProtectedHandler handler) {
    return [&auth, handler = std::move(handler)](const httplib::Request& req, httplib::Response& res) {
        const auto token = parse_bearer(req.get_header_value("Authorization"));
        if (!token) return send_unauthorized(res, "Access token required");

        const AuthResult result = auth.getUser(*token);
        if (result.unavailable()) return send_unavailable(res);
        if (!result.ok()) return send_unauthorized(res, "Invalid or expired token");

        const auto text = [&](const char* key) -> std::string {
            const auto it = result.body.find(key);
            return it != result.body.end() && it->is_string() ? it->get<std::string>() : "";
        };
        AuthenticatedUser user{text("id"), text("email"), result.body.value("created_at", json()),
                               result.body.value("last_sign_in_at", json()), *token};
        // A success without a user id is not proof of who is calling.
        if (user.id.empty()) return send_unavailable(res);
        handler(req, res, user);
    };
}
