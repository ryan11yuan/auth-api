#include "config.hpp"

#include <charconv>
#include <cstdlib>
#include <fstream>
#include <regex>
#include <stdexcept>

namespace {

std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    const auto first = s.find_first_not_of(ws);
    if (first == std::string::npos) return "";
    return s.substr(first, s.find_last_not_of(ws) - first + 1);
}

std::string parse_value(const std::string& raw) {
    std::string value = trim(raw);
    if (!value.empty() && (value[0] == '"' || value[0] == '\'')) {
        const auto close = value.find(value[0], 1);
        if (close != std::string::npos) return value.substr(1, close - 1);
    }
    // Unquoted: " #" starts a trailing comment.
    const auto comment = value.find(" #");
    return comment == std::string::npos ? value : trim(value.substr(0, comment));
}

int parse_port(const std::string& text) {
    int port = 0;
    const char* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, port);
    if (ec != std::errc{} || ptr != end || port < 1 || port > 65535) {
        throw std::runtime_error("PORT must be a number from 1 to 65535.");
    }
    return port;
}

}  // namespace

std::map<std::string, std::string> parse_dotenv(std::istream& in) {
    std::map<std::string, std::string> values;
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (line.starts_with("export ")) line = trim(line.substr(7));
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim(line.substr(0, eq));
        if (!key.empty()) values[key] = parse_value(line.substr(eq + 1));
    }
    return values;
}

Config make_config(const std::map<std::string, std::string>& dotenv, const EnvLookup& env) {
    const auto get = [&](const std::string& key) -> std::string {
        if (const auto value = env(key)) return *value;
        const auto it = dotenv.find(key);
        return it == dotenv.end() ? "" : it->second;
    };

    Config config;
    config.supabase_url = get("SUPABASE_URL");
    config.supabase_key = get("SUPABASE_KEY");

    std::string missing;
    if (config.supabase_url.empty()) missing = "SUPABASE_URL";
    if (config.supabase_key.empty()) missing += missing.empty() ? "SUPABASE_KEY" : " and SUPABASE_KEY";
    if (!missing.empty()) {
        throw std::runtime_error(missing + " must be set. Copy .env.example to .env and fill in your values.");
    }

    while (config.supabase_url.ends_with('/')) config.supabase_url.pop_back();
    static const std::regex base_url(R"(https?://[^/\s?#@]+)");
    if (!std::regex_match(config.supabase_url, base_url)) {
        throw std::runtime_error(
            "SUPABASE_URL must be only the project URL, like https://your-project-ref.supabase.co "
            "(no path such as /rest/v1).");
    }

    if (const auto host = get("HOST"); !host.empty()) config.host = host;
    if (const auto port = get("PORT"); !port.empty()) config.port = parse_port(port);
    return config;
}

Config load_config(const std::string& dotenv_path) {
    std::ifstream file(dotenv_path);  // a missing file just yields no values
    return make_config(parse_dotenv(file), [](const std::string& key) -> std::optional<std::string> {
        const char* value = std::getenv(key.c_str());
        return value ? std::optional<std::string>(value) : std::nullopt;
    });
}
