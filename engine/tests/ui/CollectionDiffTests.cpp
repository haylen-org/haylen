#include <gtest/gtest.h>

#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/ui/CollectionDiff.hpp"

namespace haylen::ui {

TEST(CollectionDiffTest, ReportsInsertionsRemovalsAndTheItemsThatStay) {
    const std::vector<std::string_view> before{"a", "b", "c", "d"};
    const std::vector<std::string_view> after{"d", "a", "c", "e"};
    const CollectionDiff::Result result = CollectionDiff::compare(before, after, "list");
    EXPECT_EQ(result.previous, (std::vector<std::size_t>{3, 0, 2, CollectionDiff::kNew}));
    EXPECT_EQ(result.inserted, 1U);
    EXPECT_EQ(result.removed, 1U);
}

TEST(CollectionDiffTest, RejectsRepeatedIds) {
    const std::vector<std::string_view> before{"x"};
    const std::vector<std::string_view> after{"x", "y", "x"};
    try {
        static_cast<void>(CollectionDiff::compare(before, after, "list"));
        FAIL() << "A repeated id was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The items of the collection \"list\" use the id \"x\" more than once.");
    }
}

TEST(CollectionDiffTest, NeverMatchesItemsThatDidNotLoad) {
    const std::vector<std::string_view> before{"a", "", ""};
    const std::vector<std::string_view> after{"", "", "a"};
    const CollectionDiff::Result result = CollectionDiff::compare(before, after, "pages");
    EXPECT_EQ(result.previous, (std::vector<std::size_t>{CollectionDiff::kNew, CollectionDiff::kNew, 0}));
    EXPECT_EQ(result.removed, 0U);
}

} // namespace haylen::ui
