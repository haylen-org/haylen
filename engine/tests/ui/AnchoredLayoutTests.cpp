#include <gtest/gtest.h>

#include <limits>
#include <numbers>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/AnchoredLayout.hpp"
#include "haylen/ui/GuiAnchor.hpp"

namespace haylen::ui {

// Lays out GUIs that anchors place, against a safe area from (100, 50) to (900, 450), whose middle is (500, 250).
class AnchoredLayoutTest : public ::testing::Test {
  protected:
    static constexpr math::Rect2D kSafe{100.0F, 50.0F, 800.0F, 400.0F};
    static constexpr math::Vec2 kSize{100.0F, 40.0F};

    [[nodiscard]] static GuiAnchor::Spot clamped(math::Vec2 point) {
        return {.visible = true, .point = point, .clampToScreen = true, .arrow = true};
    }
};

TEST_F(AnchoredLayoutTest, PutsThePivotOnThePointAtTheScale) {
    const AnchoredLayout::Result placed = AnchoredLayout::place({.visible = true, .point = {300.0F, 200.0F}, .scale = 2.0F}, kSize, kSafe);
    EXPECT_EQ(placed.bounds, (math::Rect2D{200.0F, 120.0F, 200.0F, 80.0F}));
    EXPECT_EQ(placed.pivot, math::Vec2(300.0F, 200.0F));
    EXPECT_FALSE(placed.clamped);

    // A GUI that does not keep to the screen goes wherever its point is, even outside the safe area.
    const AnchoredLayout::Result outside = AnchoredLayout::place({.visible = true, .point = {2000.0F, 200.0F}, .pivot = {0.0F, 0.0F}}, kSize, kSafe);
    EXPECT_EQ(outside.bounds, (math::Rect2D{2000.0F, 200.0F, 100.0F, 40.0F}));
}

// A GUI whose point lies inside the safe area slides back inside it without an arrow, and one larger than the area keeps its top-left corner inside.
TEST_F(AnchoredLayoutTest, SlidesAGuiWhosePointIsInsideBackIntoTheSafeArea) {
    const AnchoredLayout::Result placed = AnchoredLayout::place(clamped({880.0F, 200.0F}), kSize, kSafe);
    EXPECT_EQ(placed.bounds, (math::Rect2D{800.0F, 160.0F, 100.0F, 40.0F}));
    EXPECT_EQ(placed.pivot, math::Vec2(850.0F, 200.0F));
    EXPECT_FALSE(placed.clamped);

    const AnchoredLayout::Result wide = AnchoredLayout::place(clamped({500.0F, 250.0F}), {1000.0F, 40.0F}, kSafe);
    EXPECT_EQ(wide.bounds.getMin(), math::Vec2(100.0F, 210.0F));
}

// A point outside the safe area puts the GUI on the line from the middle toward it, as far as the area lets it with the room of the arrow, whose tip touches the edge.
TEST_F(AnchoredLayoutTest, KeepsAGuiWhosePointLeftTheScreenOnTheEdgeWithAnArrow) {
    const AnchoredLayout::Result right = AnchoredLayout::place(clamped({2000.0F, 250.0F}), kSize, kSafe);
    EXPECT_TRUE(right.clamped);
    EXPECT_EQ(right.bounds, (math::Rect2D{786.0F, 230.0F, 100.0F, 40.0F}));
    EXPECT_EQ(right.pivot, math::Vec2(836.0F, 270.0F));
    EXPECT_FLOAT_EQ(right.angle, 0.0F);
    EXPECT_EQ(right.arrow[0], math::Vec2(900.0F, 250.0F));
    EXPECT_FLOAT_EQ(right.arrow[1].x, 886.0F);
    EXPECT_FLOAT_EQ(right.arrow[2].x, 886.0F);

    const AnchoredLayout::Result below = AnchoredLayout::place(clamped({500.0F, 5000.0F}), kSize, kSafe);
    EXPECT_EQ(below.bounds, (math::Rect2D{450.0F, 396.0F, 100.0F, 40.0F}));
    EXPECT_FLOAT_EQ(below.angle, std::numbers::pi_v<float> * 0.5F);
    EXPECT_EQ(below.arrow[0], math::Vec2(500.0F, 450.0F));

    // A corner far away keeps the GUI on the diagonal, inside the area on both axes.
    const AnchoredLayout::Result corner = AnchoredLayout::place(clamped({-5000.0F, -5000.0F}), kSize, kSafe);
    EXPECT_TRUE(kSafe.contains(corner.bounds));

    // Without an arrow the GUI reaches the edge itself.
    GuiAnchor::Spot plain = clamped({2000.0F, 250.0F});
    plain.arrow = false;
    EXPECT_EQ(AnchoredLayout::place(plain, kSize, kSafe).bounds.getRight(), 900.0F);
}

// A point that is no number, such as one an anchor could not place, keeps the GUI on the edge below the middle.
TEST_F(AnchoredLayoutTest, KeepsAGuiWithoutADirectionBelowTheMiddle) {
    const float nothing = std::numeric_limits<float>::quiet_NaN();
    const AnchoredLayout::Result placed = AnchoredLayout::place(clamped({nothing, nothing}), kSize, kSafe);
    EXPECT_TRUE(placed.clamped);
    EXPECT_EQ(placed.bounds, (math::Rect2D{450.0F, 396.0F, 100.0F, 40.0F}));
}

// A spot with an area of its own, such as the half of a split screen that a camera covers, keeps the GUI inside the part of that area within the safe area, and inside the area alone when the two do not meet.
TEST_F(AnchoredLayoutTest, KeepsAGuiInsideTheAreaOfItsSpot) {
    GuiAnchor::Spot left = clamped({2000.0F, 250.0F});
    left.area = {0.0F, 0.0F, 500.0F, 500.0F};
    const AnchoredLayout::Result placed = AnchoredLayout::place(left, kSize, kSafe);
    EXPECT_TRUE(placed.clamped);
    EXPECT_EQ(placed.bounds, (math::Rect2D{386.0F, 230.0F, 100.0F, 40.0F}));
    EXPECT_EQ(placed.arrow[0], math::Vec2(500.0F, 250.0F));

    GuiAnchor::Spot apart = clamped({1100.0F, 195.0F});
    apart.area = {1000.0F, 0.0F, 200.0F, 200.0F};
    EXPECT_EQ(AnchoredLayout::place(apart, kSize, kSafe).bounds, (math::Rect2D{1050.0F, 155.0F, 100.0F, 40.0F}));
}

} // namespace haylen::ui
