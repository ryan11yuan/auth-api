#include <gtest/gtest.h>

#include <sstream>
#include <stdexcept>

#include "config.hpp"

namespace {

using Values = std::map<std::string, std::string>;

EnvLookup env_of(Values values) {
    return [values](const std::string& key) -> std::optional<std::string> {
        const auto it = values.find(key);
        return it == values.end() ? std::nullopt : std::optional<std::string>(it->second);
    };
}

std::string config_error(const Values& dotenv) {
    try {
        make_config(dotenv, env_of({}));
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return "";
}

const Values kValid{{"SUPABASE_URL", "https://abc.supabase.co"}, {"SUPABASE_KEY", "key"}};

Values with(Values values, const std::string& key, const std::string& value) {
    values[key] = value;
    return values;
}

TEST(Dotenv, ParsesCommentsQuotesAndExport) {
    std::istringstream in(
        "# comment\n\nA=1\r\n B = two \nexport C=three\nD=\"has # hash\"\nE='x'\nF=v # note\nG=a=b==\nnot a pair\n");
    EXPECT_EQ(parse_dotenv(in), (Values{{"A", "1"}, {"B", "two"}, {"C", "three"}, {"D", "has # hash"},
                                        {"E", "x"}, {"F", "v"}, {"G", "a=b=="}}));
}

TEST(Config, UsesDotenvValuesAndDefaults) {
    const Config config = make_config(kValid, env_of({}));
    EXPECT_EQ(config.supabase_url, "https://abc.supabase.co");
    EXPECT_EQ(config.supabase_key, "key");
    EXPECT_EQ(config.port, 3000);
}

TEST(Config, RealEnvironmentOverridesDotenv) {
    const Config config = make_config(with(kValid, "PORT", "4000"), env_of({{"SUPABASE_KEY", "real"}, {"PORT", "5000"}}));
    EXPECT_EQ(config.supabase_key, "real");
    EXPECT_EQ(config.port, 5000);
}

TEST(Config, NamesEveryMissingValue) {
    EXPECT_NE(config_error({}).find("SUPABASE_URL and SUPABASE_KEY must be set"), std::string::npos);
    EXPECT_EQ(config_error({{"SUPABASE_URL", "https://abc.supabase.co"}}).find("SUPABASE_KEY must be set"), 0u);
    EXPECT_EQ(config_error({{"SUPABASE_KEY", "key"}}).find("SUPABASE_URL must be set"), 0u);
}

TEST(Config, UrlMustBeTheBareProjectUrl) {
    EXPECT_EQ(make_config(with(kValid, "SUPABASE_URL", "https://abc.supabase.co/"), env_of({})).supabase_url,
              "https://abc.supabase.co");
    EXPECT_NE(config_error(with(kValid, "SUPABASE_URL", "https://abc.supabase.co/rest/v1/")), "");
    EXPECT_NE(config_error(with(kValid, "SUPABASE_URL", "abc.supabase.co")), "");
}

TEST(Config, RejectsBadPorts) {
    for (const char* port : {"abc", "0", "65536", "30x", "-1"}) {
        EXPECT_NE(config_error(with(kValid, "PORT", port)), "") << port;
    }
}

}  // namespace
