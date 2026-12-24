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

// One language stands for each form of the rules: single numbers, ranges, lists, remainders, exclusions, fraction digits, conditions joined by "or", rules of a region and languages without rules.
TEST_F(PluralRulesTest, PicksTheCategoriesOfEachFormOfTheRules) {
    EXPECT_EQ(categories("en", {0, 1, 2, 1.5}), "other one other other");
    EXPECT_EQ(categories("ru", {1, 2, 5, 11, 21, 22, 1.5}), "one few many many one few other");
    EXPECT_EQ(categories("ar", {0, 1, 2, 3, 11, 100, 103, 1.5}), "zero one two few many other few other");
    EXPECT_EQ(categories("fr", {0, 1.5, 2, 1000000}), "one one other many");
    EXPECT_EQ(categories("pt-BR", {0, 1, 2}), "one one other");
    EXPECT_EQ(categories("pt-PT", {0, 1, 2}), "other one other");
    EXPECT_EQ(categories("cs", {1, 3, 5, 1.5}), "one few other many");
    EXPECT_EQ(categories("da", {0, 0.5, 1, 1.5, 2}), "other one one one other");
    EXPECT_EQ(categories("hr", {1, 2, 5, 1.1, 1.2, 1.5}), "one few other one few other");
    EXPECT_EQ(categories("lv", {0, 1, 11, 21, 0.1, 0.11, 2.21, 2.5}), "zero one zero one one zero one other");
    EXPECT_EQ(categories("fil", {1, 4, 5, 1.4, 1.5}), "one other one other one");
    EXPECT_EQ(categories("gd", {1, 2, 12, 13, 20}), "one two two few other");
    EXPECT_EQ(categories("ro", {1, 2, 19, 20, 101, 1.5}), "one few few other few few");
    EXPECT_EQ(categories("fa-AF", {0, 0.5, 1, 1.5, 2}), "one one one other other");
    EXPECT_EQ(categories("ja", {0, 1, 2}), "other other other");
    EXPECT_EQ(categories("xx", {1}), "other");

    EXPECT_EQ(categories("en", {1, 2, 3, 4, 11, 12, 13, 21, 22, 23, 101}, true), "one two few other other other other one two few one");
    EXPECT_EQ(categories("az", {0, 1, 3, 6, 100, 1000}, true), "many one few many few other");
    EXPECT_EQ(categories("kk", {0, 6, 10}, true), "other many many");
    EXPECT_EQ(categories("it", {8, 9, 11}, true), "many other many");
    EXPECT_EQ(categories("de", {1}, true), "other");
}

TEST_F(PluralRulesTest, PicksTheCategoryOfCountsWithMoreDigitsThanAnyNumberType) {
    EXPECT_EQ(categories("en", {1e62, 1.2345e70, 1e300}), "other other other");
    EXPECT_EQ(categories("en", {1e62}, true), "other");
}

} // namespace haylen::localization
