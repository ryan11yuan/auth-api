#pragma once

#include <functional>
#include <istream>
#include <map>
#include <optional>
#include <string>

struct Config {
    std::string supabase_url;  // scheme://host[:port], no trailing slash
    std::string supabase_key;  // never log this
    std::string host = "127.0.0.1";
    int port = 3000;
};

// Parses KEY=VALUE lines. Supports blank lines, # comments, an optional
// "export " prefix and single- or double-quoted values.
std::map<std::string, std::string> parse_dotenv(std::istream& in);

// Looks up a real environment variable; nullopt if it is not set.
using EnvLookup = std::function<std::optional<std::string>(const std::string&)>;

// Builds the configuration. Real environment variables override .env values.
// Throws std::runtime_error with a readable message if anything is missing or
// invalid.
Config make_config(const std::map<std::string, std::string>& dotenv, const EnvLookup& env);

// make_config() with the given .env file (which may not exist) and the process
// environment.
Config load_config(const std::string& dotenv_path);
