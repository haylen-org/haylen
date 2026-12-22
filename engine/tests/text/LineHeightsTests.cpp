#include <gtest/gtest.h>

#include <cstddef>
#include <random>
#include <stdexcept>
#include <vector>

#include "haylen/text/LineHeights.hpp"

namespace haylen::text {

// Checks the tree of sums against a plain list of heights through random measures and splices.
class LineHeightsTest : public ::testing::Test {
  protected:
    static void expectSame(const LineHeights& heights, const std::vector<float>& plain) {
        ASSERT_EQ(heights.size(), plain.size());
        double top = 0.0;
        for (std::size_t line = 0; line < plain.size(); ++line) {
            ASSERT_EQ(heights.get(line), plain[line]);
            ASSERT_DOUBLE_EQ(heights.getTop(line), top);
            if (plain[line] > 0.0F) {
                ASSERT_EQ(heights.findLine(top + plain[line] / 2.0), line);
            }

            top += plain[line];
        }

        EXPECT_DOUBLE_EQ(heights.getTotal(), top);
    }

    std::mt19937 random{3};
};

TEST_F(LineHeightsTest, FollowsRandomMeasuresAndSplices) {
    LineHeights heights(20.0F, 3000);
    std::vector<float> plain(3000, 20.0F);
    for (int step = 0; step < 400; ++step) {
        std::uniform_int_distribution<std::size_t> pick(0, plain.size() - 1);
        const std::size_t line = pick(random);
        if (step % 4 == 0) {
            const std::size_t removed = std::min<std::size_t>(plain.size() - line, static_cast<std::size_t>(step % 9));
            const std::size_t added = static_cast<std::size_t>(step % 700);
            heights.splice(line, removed, added);
            plain.erase(plain.begin() + static_cast<std::ptrdiff_t>(line), plain.begin() + static_cast<std::ptrdiff_t>(line + removed));
            plain.insert(plain.begin() + static_cast<std::ptrdiff_t>(line), added, 20.0F);
            continue;
        }

        const float height = static_cast<float>(10 + step % 50);
        heights.set(line, height);
        plain[line] = height;
    }

    expectSame(heights, plain);
}

TEST_F(LineHeightsTest, KeepsMeasuredLinesWhenTheEstimateChanges) {
    LineHeights heights(10.0F, 4);
    heights.set(1, 30.0F);
    heights.setEstimate(15.0F);
    EXPECT_TRUE(heights.isMeasured(1));
    EXPECT_FALSE(heights.isMeasured(2));
    EXPECT_DOUBLE_EQ(heights.getTotal(), 75.0);
    EXPECT_EQ(heights.findLine(-5.0), 0U);
    EXPECT_EQ(heights.findLine(1000.0), 3U);
    EXPECT_DOUBLE_EQ(heights.getTop(4), 75.0);
    EXPECT_THROW(heights.set(4, 1.0F), std::out_of_range);
    EXPECT_THROW(heights.splice(3, 2, 0), std::out_of_range);
    EXPECT_THROW(heights.set(0, -1.0F), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(LineHeights().findLine(0.0)), std::out_of_range);
}

} // namespace haylen::text
