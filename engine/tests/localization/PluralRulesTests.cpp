#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

#include "haylen/localization/PluralRules.hpp"

namespace haylen::localization {

class PluralRulesTest : public ::testing::Test {
  protected:
    // Returns the categories of the counts as their names, joined by spaces.
    [[nodiscard]] static std::string categories(std::string_view language, const std::vector<double>& counts, bool ordinal = false) {
        std::string names;
        for (const double count : counts) {
            const PluralRuleClient::Category category = ordinal ? PluralRules::selectOrdinal(language, count) : PluralRules::select(language, count);
            names += (names.empty() ? "" : " ") + std::string(core::EnumNames<PluralRuleClient::Category>::name(category));
        }

        return names;
    }
};

TEST_F(PluralRulesTest, PicksTheCategoriesOfEachLanguage) {
    EXPECT_EQ(categories("en", {0, 1, 2, 1.5}), "other one other other");
    EXPECT_EQ(categories("ru", {1, 2, 5, 11, 21, 22, 1.5}), "one few many many one few other");
    EXPECT_EQ(categories("pl", {0, 1, 2, 5, 12, 22, 1.5}), "many one few many many few other");
    EXPECT_EQ(categories("ar", {0, 1, 2, 3, 11, 100, 103}), "zero one two few many other few");
    EXPECT_EQ(categories("cy", {0, 1, 2, 3, 4, 6}), "zero one two few other many");
    EXPECT_EQ(categories("fr", {0, 1, 1.5, 2, 1000000}), "one one one other many");
    EXPECT_EQ(categories("cs", {1, 3, 5, 1.5}), "one few other many");
    EXPECT_EQ(categories("pt-BR", {0, 1, 2}), "one one other");
    EXPECT_EQ(categories("pt-PT", {0, 1, 2}), "other one other");
    EXPECT_EQ(categories("he", {1, 2, 3}), "one two other");
    EXPECT_EQ(categories("ja", {0, 1, 2}), "other other other");
    EXPECT_EQ(categories("xx", {1}), "other");
}

TEST_F(PluralRulesTest, PicksTheCategoryOfCountsWithMoreDigitsThanAnyNumberType) {
    EXPECT_EQ(categories("en", {1e62, 1.2345e70, 1e300}), "other other other");
    EXPECT_EQ(categories("en", {1e62}, true), "other");
}

TEST_F(PluralRulesTest, PicksOrdinalCategories) {
    EXPECT_EQ(categories("en", {1, 2, 3, 4, 11, 12, 13, 21, 22, 23, 101}, true), "one two few other other other other one two few one");
    EXPECT_EQ(categories("fr", {1, 2}, true), "one other");
    EXPECT_EQ(categories("it", {8, 11, 9}, true), "many many other");
    EXPECT_EQ(categories("de", {1}, true), "other");
    EXPECT_EQ(core::EnumNames<PluralRuleClient::Category>::fromName("few"), PluralRuleClient::Category::Few);
    EXPECT_FALSE(core::EnumNames<PluralRuleClient::Category>::fromName("several").has_value());
}

} // namespace haylen::localization
