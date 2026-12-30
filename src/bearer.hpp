#pragma once

#include <optional>
#include <string>
#include <string_view>

// Extracts the token from an Authorization header value. The value must be
// "Bearer <token>": "Bearer" in any case, exactly one space, and a non-empty
// token without whitespace. Returns nullopt for anything else.
std::optional<std::string> parse_bearer(std::string_view header);
