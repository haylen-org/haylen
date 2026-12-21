#include <gtest/gtest.h>

#include <vector>

#include "runtime/linux/WaylandInputRegion.hpp"

namespace haylen::platform::linux {

TEST(WaylandInputRegionTest, FillsARectangleInThePointsOfTheSurface) {
    const std::vector<math::Polygon2D::Outline> outlines{{{0.0F, 0.0F}, {200.0F, 0.0F}, {200.0F, 100.0F}, {0.0F, 100.0F}}};
    EXPECT_EQ(WaylandInputRegion::fill(outlines, 1.0F), (std::vector<WaylandInputRegion::Rectangle>{{.x = 0, .y = 0, .width = 200, .height = 100}}));
    EXPECT_EQ(WaylandInputRegion::fill(outlines, 2.0F), (std::vector<WaylandInputRegion::Rectangle>{{.x = 0, .y = 0, .width = 100, .height = 50}}));
    EXPECT_TRUE(WaylandInputRegion::fill({}, 1.0F).empty());
}

// Outlines that overlap fill their union, and an outline that runs the other way inside another one cuts a hole, as the nonzero rule of X11 does.
TEST(WaylandInputRegionTest, FillsTheOutlinesByTheNonzeroRule) {
    const std::vector<math::Polygon2D::Outline> overlapping{{{0.0F, 0.0F}, {10.0F, 0.0F}, {10.0F, 10.0F}, {0.0F, 10.0F}}, {{5.0F, 0.0F}, {15.0F, 0.0F}, {15.0F, 10.0F}, {5.0F, 10.0F}}};
    EXPECT_EQ(WaylandInputRegion::fill(overlapping, 1.0F), (std::vector<WaylandInputRegion::Rectangle>{{.x = 0, .y = 0, .width = 15, .height = 10}}));

    const std::vector<math::Polygon2D::Outline> frame{{{0.0F, 0.0F}, {30.0F, 0.0F}, {30.0F, 30.0F}, {0.0F, 30.0F}}, {{10.0F, 10.0F}, {10.0F, 20.0F}, {20.0F, 20.0F}, {20.0F, 10.0F}}};
    const std::vector<WaylandInputRegion::Rectangle> expected{
        {.x = 0, .y = 0, .width = 30, .height = 10},
        {.x = 0, .y = 10, .width = 10, .height = 10},
        {.x = 20, .y = 10, .width = 10, .height = 10},
        {.x = 0, .y = 20, .width = 30, .height = 10},
    };
    EXPECT_EQ(WaylandInputRegion::fill(frame, 1.0F), expected);
}

// A slanted edge moves its span row by row, so each row of a triangle is a rectangle of its own.
TEST(WaylandInputRegionTest, FillsASlantedOutlineRowByRow) {
    const std::vector<math::Polygon2D::Outline> triangle{{{0.0F, 0.0F}, {4.0F, 4.0F}, {0.0F, 4.0F}}};
    const std::vector<WaylandInputRegion::Rectangle> expected{
        {.x = 0, .y = 0, .width = 1, .height = 1},
        {.x = 0, .y = 1, .width = 2, .height = 1},
        {.x = 0, .y = 2, .width = 3, .height = 1},
        {.x = 0, .y = 3, .width = 4, .height = 1},
    };
    EXPECT_EQ(WaylandInputRegion::fill(triangle, 1.0F), expected);
}

} // namespace haylen::platform::linux
