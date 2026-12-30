#include "bearer.hpp"

#include <strings.h>

std::optional<std::string> parse_bearer(std::string_view header) {
    constexpr std::string_view scheme = "Bearer ";
    if (header.size() <= scheme.size()) return std::nullopt;
    if (strncasecmp(header.data(), scheme.data(), scheme.size()) != 0) return std::nullopt;

    const std::string_view token = header.substr(scheme.size());
    if (token.find_first_of(" \t\r\n") != std::string_view::npos) return std::nullopt;
    return std::string(token);
}
