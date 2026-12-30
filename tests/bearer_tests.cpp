#include <gtest/gtest.h>

#include "bearer.hpp"

namespace {

TEST(ParseBearer, RejectsMissingOrMalformedHeaders) {
    for (const char* header : {"", "Bearer", "Bearer ", "Basic x", "abc", "Bearerabc", " Bearer abc", "Bearer  abc",
                               "Bearer abc ", "Bearer a b", "Bearer\tabc", "Bearer a\tb"}) {
        EXPECT_EQ(parse_bearer(header), std::nullopt) << "'" << header << "'";
    }
}

TEST(ParseBearer, SchemeIsCaseInsensitive) {
    EXPECT_EQ(parse_bearer("bearer abc"), "abc");
    EXPECT_EQ(parse_bearer("BEARER abc"), "abc");
}

TEST(ParseBearer, ReturnsTheTokenUnchanged) {
    EXPECT_EQ(parse_bearer("Bearer eyJhbGci.eyJzdWIi.Sig-_="), "eyJhbGci.eyJzdWIi.Sig-_=");
}

}  // namespace
