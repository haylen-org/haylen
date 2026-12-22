#include <gtest/gtest.h>

#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/text/HighlightRules.hpp"

namespace haylen::text {

class HighlightRulesTest : public ::testing::Test {
  protected:
    // The message of the failure of reading the rules, or an empty text when they read.
    [[nodiscard]] static std::string failureOf(std::string_view text) {
        try {
            static_cast<void>(HighlightRules::parse(text, "rules.json"));
        } catch (const std::invalid_argument& failure) {
            return failure.what();
        }

        return {};
    }
};

TEST_F(HighlightRulesTest, ReadsTheBuiltInRules) {
    for (const std::string_view name : core::EnumNames<HighlightRules::BuiltIn>::kNames | std::views::keys) {
        const HighlightRules rules = HighlightRules::getBuiltIn(name);
        EXPECT_EQ(rules.getName(), name);
        EXPECT_FALSE(rules.getTokens().empty());
    }

    const HighlightRules lua = HighlightRules::getBuiltIn("lua");
    EXPECT_EQ(lua.findKeyword("local"), lua.findToken("keyword"));
    EXPECT_EQ(lua.matchOperator("...x")->first, 3U);
    EXPECT_TRUE(lua.isIdentifierStart('_'));
    EXPECT_FALSE(lua.isIdentifierStart('1'));
    EXPECT_TRUE(lua.isIdentifierPart('1'));
    EXPECT_TRUE(lua.isIdentifierStart(0xC3));
    EXPECT_THROW(static_cast<void>(HighlightRules::getBuiltIn("cobol")), std::invalid_argument);
}

TEST_F(HighlightRulesTest, NamesTheKeyOfEveryMistake) {
    EXPECT_EQ(failureOf(R"({"name": "x", "colors": {}})"), "Unknown key \"colors\" in the highlight rules \"rules.json\".");
    EXPECT_EQ(failureOf(R"({"keywords": {}})"), "The key \"name\" of the highlight rules \"rules.json\" is missing. Give the rules the name of their language.");
    EXPECT_EQ(failureOf(R"({"name": "x", "regions": [{"name": "a", "token": "t", "begin": "/*", "contains": ["b"]}]})"), "Region 1 of the highlight rules \"rules.json\" contains the region \"b\", which the rules do not have.");
    EXPECT_EQ(failureOf(R"({"name": "x", "regions": [{"name": "a", "token": "t", "begin": "[=[", "end": "]]", "level": "="}]})"), "Region 1 of the highlight rules \"rules.json\" must hold the level character in both \"begin\" and \"end\", or in neither.");
    EXPECT_EQ(failureOf(R"({"name": "x", "regions": [{"name": "a", "token": "t", "begin": "01234567890123456"}]})"), "The key \"begin\" of region 1 of the highlight rules \"rules.json\" must be a text of 1 to 16 bytes.");
    EXPECT_EQ(failureOf(R"({"name": "x", "operators": {"token": "o", "list": [1]}})"), "Each item of the key \"operators.list\" of the highlight rules \"rules.json\" must be a text.");
    EXPECT_NE(failureOf(R"({"name": )").find("rules.json"), std::string::npos);
}

} // namespace haylen::text
