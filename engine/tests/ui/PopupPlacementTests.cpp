#include <gtest/gtest.h>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/PopupPlacement.hpp"

namespace haylen::ui {

class PopupPlacementTest : public ::testing::Test {
  protected:
    using Side = PopupPlacement::Side;
    using Align = PopupPlacement::Align;

    static constexpr math::Rect2D kArea{0.0F, 0.0F, 1000.0F, 800.0F};

    [[nodiscard]] static PopupPlacement::Placement place(const math::Rect2D& anchor, math::Vec2 size, Side side = Side::Bottom, Align align = Align::Start, const math::Rect2D& area = kArea) {
        return PopupPlacement::place({.anchor = anchor, .size = size, .area = area, .side = side, .align = align, .gap = 4.0F});
    }
};

TEST_F(PopupPlacementTest, KeepsThePreferredSideWhereTheContentFits) {
    const PopupPlacement::Placement below = place({100.0F, 100.0F, 200.0F, 40.0F}, {240.0F, 300.0F});
    EXPECT_EQ(below.side, Side::Bottom);
    EXPECT_EQ(below.frame, (math::Rect2D{100.0F, 144.0F, 240.0F, 300.0F}));

    const PopupPlacement::Placement above = place({100.0F, 500.0F, 200.0F, 40.0F}, {240.0F, 300.0F}, Side::Top);
    EXPECT_EQ(above.side, Side::Top);
    EXPECT_EQ(above.frame, (math::Rect2D{100.0F, 196.0F, 240.0F, 300.0F}));
}

TEST_F(PopupPlacementTest, FlipsToTheOppositeSideWhenOnlyItHasRoom) {
    const PopupPlacement::Placement placement = place({100.0F, 600.0F, 200.0F, 40.0F}, {240.0F, 300.0F});
    EXPECT_EQ(placement.side, Side::Top);
    EXPECT_EQ(placement.frame, (math::Rect2D{100.0F, 296.0F, 240.0F, 300.0F}));

    const PopupPlacement::Placement beside = place({850.0F, 100.0F, 100.0F, 40.0F}, {200.0F, 100.0F}, Side::Right);
    EXPECT_EQ(beside.side, Side::Left);
    EXPECT_EQ(beside.frame, (math::Rect2D{646.0F, 100.0F, 200.0F, 100.0F}));
}

// Content that fits on neither side takes the side with more room and shrinks to it, so it scrolls inside the popup.
TEST_F(PopupPlacementTest, ShrinksToTheSideWithMoreRoomWhenNeitherFits) {
    const PopupPlacement::Placement placement = place({100.0F, 300.0F, 200.0F, 40.0F}, {240.0F, 1200.0F});
    EXPECT_EQ(placement.side, Side::Bottom);
    EXPECT_EQ(placement.frame, (math::Rect2D{100.0F, 344.0F, 240.0F, 456.0F}));

    const PopupPlacement::Placement higher = place({100.0F, 500.0F, 200.0F, 40.0F}, {240.0F, 1200.0F});
    EXPECT_EQ(higher.side, Side::Top);
    EXPECT_EQ(higher.frame, (math::Rect2D{100.0F, 0.0F, 240.0F, 496.0F}));
}

TEST_F(PopupPlacementTest, ShiftsAlongItsSideToStayInsideTheArea) {
    EXPECT_EQ(place({900.0F, 100.0F, 80.0F, 40.0F}, {240.0F, 100.0F}).frame.x, 760.0F);
    EXPECT_EQ(place({-50.0F, 100.0F, 80.0F, 40.0F}, {240.0F, 100.0F}, Side::Bottom, Align::End).frame.x, 0.0F);
    EXPECT_EQ(place({100.0F, 760.0F, 80.0F, 40.0F}, {200.0F, 300.0F}, Side::Right).frame.y, 500.0F);
}

TEST_F(PopupPlacementTest, ShrinksToTheAreaAlongItsSide) {
    const PopupPlacement::Placement placement = place({100.0F, 100.0F, 80.0F, 40.0F}, {1400.0F, 100.0F});
    EXPECT_EQ(placement.frame, (math::Rect2D{0.0F, 144.0F, 1000.0F, 100.0F}));
}

TEST_F(PopupPlacementTest, LinesUpWithTheStartTheMiddleOrTheEndOfTheAnchor) {
    const math::Rect2D anchor{400.0F, 100.0F, 200.0F, 40.0F};
    EXPECT_EQ(place(anchor, {100.0F, 50.0F}, Side::Bottom, Align::Start).frame.x, 400.0F);
    EXPECT_EQ(place(anchor, {100.0F, 50.0F}, Side::Bottom, Align::Center).frame.x, 450.0F);
    EXPECT_EQ(place(anchor, {100.0F, 50.0F}, Side::Bottom, Align::End).frame.x, 500.0F);
}

TEST_F(PopupPlacementTest, PointsItsArrowAtTheMiddleOfTheAnchor) {
    EXPECT_EQ(place({400.0F, 100.0F, 200.0F, 40.0F}, {100.0F, 50.0F}, Side::Bottom, Align::Center).arrow, 50.0F);
    EXPECT_EQ(place({950.0F, 100.0F, 40.0F, 40.0F}, {200.0F, 50.0F}).arrow, 170.0F);
    EXPECT_EQ(place({400.0F, 300.0F, 40.0F, 100.0F}, {200.0F, 50.0F}, Side::Right, Align::Center).arrow, 25.0F);
}

// The area of a phone with the on-screen keyboard open ends at the top of the keyboard, so a list under a field low on the screen opens above it.
TEST_F(PopupPlacementTest, StaysAboveTheKeyboardOfAPhone) {
    const math::Rect2D aboveKeyboard{0.0F, 40.0F, 390.0F, 420.0F};
    const PopupPlacement::Placement placement = place({20.0F, 380.0F, 350.0F, 44.0F}, {350.0F, 240.0F}, Side::Bottom, Align::Start, aboveKeyboard);
    EXPECT_EQ(placement.side, Side::Top);
    EXPECT_LE(placement.frame.getBottom(), 380.0F);
    EXPECT_TRUE(aboveKeyboard.contains(placement.frame));
}

} // namespace haylen::ui
