#include <gtest/gtest.h>

#include <cstddef>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"

namespace haylen::text {

class ChangeSetTest : public ::testing::Test {
  protected:
    // Random changes of a text of ASCII, sorted and apart.
    [[nodiscard]] ChangeSet randomChanges(std::size_t length) {
        std::vector<ChangeSet::Change> list;
        std::uniform_int_distribution<std::size_t> step(0, 6);
        std::size_t position = step(random);
        while (position <= length && list.size() < 5) {
            const std::size_t end = std::min(length, position + step(random) % 3);
            list.push_back({.from = position, .to = end, .text = std::string(step(random) % 3, static_cast<char>('a' + list.size()))});
            position = end + 1 + step(random);
        }

        return {length, std::move(list)};
    }

    std::mt19937 random{7};
};

TEST_F(ChangeSetTest, MapsPositionsToTheSideOfInsertions) {
    const ChangeSet changes(10, {{.from = 2, .to = 2, .text = "xyz"}, {.from = 5, .to = 8, .text = "q"}});
    EXPECT_EQ(changes.getNewLength(), 11U);
    EXPECT_EQ(changes.map(1), 1U);
    EXPECT_EQ(changes.map(2, ChangeSet::Side::Before), 2U);
    EXPECT_EQ(changes.map(2, ChangeSet::Side::After), 5U);
    EXPECT_EQ(changes.map(6, ChangeSet::Side::Before), 8U);
    EXPECT_EQ(changes.map(6, ChangeSet::Side::After), 9U);
    EXPECT_EQ(changes.map(8), 9U);
    EXPECT_EQ(changes.map(10), 11U);
}

TEST_F(ChangeSetTest, ComposesAndInvertsLikeTheEditsTheyHold) {
    for (int round = 0; round < 300; ++round) {
        const Document start(std::string(20, '.'));
        const ChangeSet first = randomChanges(start.size());
        const Document middle = first.apply(start);
        const ChangeSet second = randomChanges(middle.size());
        const Document end = second.apply(middle);

        const ChangeSet composed = first.compose(second);
        ASSERT_EQ(composed.apply(start).getText(), end.getText());
        ASSERT_EQ(first.invert(start).apply(middle).getText(), start.getText());
        ASSERT_EQ(composed.invert(start).apply(end).getText(), start.getText());
    }
}

TEST_F(ChangeSetTest, JoinsTouchingChangesAndRefusesOverlaps) {
    const ChangeSet joined(6, {{.from = 1, .to = 2, .text = "a"}, {.from = 2, .to = 3, .text = "b"}, {.from = 4, .to = 4, .text = ""}});
    ASSERT_EQ(joined.getChanges().size(), 1U);
    EXPECT_EQ(joined.getChanges().front(), (ChangeSet::Change{.from = 1, .to = 3, .text = "ab"}));
    EXPECT_THROW(ChangeSet(6, {{.from = 1, .to = 4, .text = ""}, {.from = 3, .to = 5, .text = ""}}), std::invalid_argument);
    EXPECT_THROW(ChangeSet(6, {{.from = 5, .to = 9, .text = ""}}), std::out_of_range);
    EXPECT_THROW(static_cast<void>(joined.compose(ChangeSet(3))), std::invalid_argument);
}

} // namespace haylen::text
