#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <optional>
#include <span>

#include "haylen/math/Rect2D.hpp"
#include "ui/FocusSearch.hpp"

namespace haylen::ui {

// Fixtures of the layouts that directional moves cross: a grid, a staircase of diagonal targets and irregular shapes, each with the target every move lands on.
class FocusSearchTest : public ::testing::Test {
  protected:
    // A grid of three rows of three cells, numbered by rows from the top left.
    static constexpr std::array<math::Rect2D, 9> kGrid{{
        {0.0F, 0.0F, 100.0F, 40.0F},
        {120.0F, 0.0F, 100.0F, 40.0F},
        {240.0F, 0.0F, 100.0F, 40.0F},
        {0.0F, 60.0F, 100.0F, 40.0F},
        {120.0F, 60.0F, 100.0F, 40.0F},
        {240.0F, 60.0F, 100.0F, 40.0F},
        {0.0F, 120.0F, 100.0F, 40.0F},
        {120.0F, 120.0F, 100.0F, 40.0F},
        {240.0F, 120.0F, 100.0F, 40.0F},
    }};

    [[nodiscard]] static std::optional<std::size_t> findFrom(std::span<const math::Rect2D> targets, std::size_t source, FocusDirection direction) {
        return FocusSearch::find(targets[source], targets, direction);
    }
};

TEST_F(FocusSearchTest, MovesAlongTheRowsAndColumnsOfAGrid) {
    EXPECT_EQ(findFrom(kGrid, 4, FocusDirection::Right), 5U);
    EXPECT_EQ(findFrom(kGrid, 4, FocusDirection::Left), 3U);
    EXPECT_EQ(findFrom(kGrid, 4, FocusDirection::Up), 1U);
    EXPECT_EQ(findFrom(kGrid, 4, FocusDirection::Down), 7U);
    EXPECT_EQ(findFrom(kGrid, 0, FocusDirection::Left), std::nullopt);
    EXPECT_EQ(findFrom(kGrid, 8, FocusDirection::Down), std::nullopt);
}

TEST_F(FocusSearchTest, WrapsAroundToTheFarSideOfTheGrid) {
    const math::Rect2D bounds = math::Rect2D::fromMinMax(kGrid[0].getMin(), kGrid[8].getMax());
    const math::Rect2D wrapped = FocusSearch::wrap(kGrid[5], bounds, FocusDirection::Right);
    EXPECT_EQ(FocusSearch::find(wrapped, kGrid, FocusDirection::Right), 3U);
}

// Targets that only touch at their corners lead one step at a time along the staircase in both directions.
TEST_F(FocusSearchTest, StepsAlongAStaircaseOfDiagonalTargets) {
    const std::array<math::Rect2D, 3> stairs{{{0.0F, 0.0F, 100.0F, 40.0F}, {120.0F, 60.0F, 100.0F, 40.0F}, {240.0F, 120.0F, 100.0F, 40.0F}}};
    EXPECT_EQ(findFrom(stairs, 0, FocusDirection::Right), 1U);
    EXPECT_EQ(findFrom(stairs, 0, FocusDirection::Down), 1U);
    EXPECT_EQ(findFrom(stairs, 2, FocusDirection::Left), 1U);
    EXPECT_EQ(findFrom(stairs, 2, FocusDirection::Up), 1U);
}

// A horizontal move stays in the row of the source however far its next target lies, while a vertical move takes a near target to the side over a far one straight below.
TEST_F(FocusSearchTest, KeepsHorizontalMovesInTheRowAndTakesNearDiagonalsVertically) {
    const std::array<math::Rect2D, 4> targets{{{0.0F, 0.0F, 100.0F, 40.0F}, {400.0F, 0.0F, 100.0F, 40.0F}, {110.0F, 50.0F, 100.0F, 40.0F}, {0.0F, 300.0F, 100.0F, 40.0F}}};
    EXPECT_EQ(findFrom(targets, 0, FocusDirection::Right), 1U);
    EXPECT_EQ(findFrom(targets, 0, FocusDirection::Down), 2U);
}

// Targets of different sizes: a narrow checkbox right under a wide row wins over a control further down, and a tall sidebar lands on the row nearest its middle.
TEST_F(FocusSearchTest, PicksTheNearestOfIrregularTargets) {
    const std::array<math::Rect2D, 3> form{{{0.0F, 0.0F, 400.0F, 40.0F}, {0.0F, 60.0F, 20.0F, 20.0F}, {150.0F, 200.0F, 100.0F, 40.0F}}};
    EXPECT_EQ(findFrom(form, 0, FocusDirection::Down), 1U);
    EXPECT_EQ(findFrom(form, 1, FocusDirection::Down), 2U);

    const std::array<math::Rect2D, 4> sidebar{{{0.0F, 0.0F, 80.0F, 300.0F}, {100.0F, 0.0F, 200.0F, 40.0F}, {100.0F, 60.0F, 200.0F, 40.0F}, {100.0F, 240.0F, 200.0F, 40.0F}}};
    EXPECT_EQ(findFrom(sidebar, 0, FocusDirection::Right), 2U);
    EXPECT_EQ(findFrom(sidebar, 3, FocusDirection::Left), 0U);
}

} // namespace haylen::ui
