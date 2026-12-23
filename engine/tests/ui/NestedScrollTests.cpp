#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <string_view>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/UiFixture.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

// A finger over an area that scrolls inside a page along the same axis, tested along both axes.
class NestedScrollTest : public ::testing::TestWithParam<bool>, public test::UiFixture {
  protected:
    using Type = platform::Event::Type;

    // The share of its speed that a fling of the physics `bounce` loses each second as the exponent of a decay, and the speed it stops below.
    static constexpr float kFriction = 2.002002F;
    static constexpr float kStopSpeed = 12.0F;

    // A page of 600 by 600 units that scrolls by `pageRange` along the axis of the test. Its content holds `before` units of space and then an area of 400 by 400 units that scrolls by `innerRange` along the same axis.
    void mountNested(int innerRange, int pageRange, int before = 0) {
        const std::string axis = GetParam() ? "horizontal" : "vertical";
        const std::string stack = GetParam() ? "row" : "column";
        // clang-format off
        gui = mount(R"({"kind": "scroll", "id": "page", "align": "start", "scrollPhysics": "bounce", "axis": ")" + axis + R"(", "width": 600, "height": 600, "children": [{"kind": ")" + stack + R"(", "id": "pageContent", "gap": 0, "children": [)"
            + space(before) + R"(,
            {"kind": "scroll", "id": "inner", "scrollPhysics": "bounce", "axis": ")" + axis + R"(", "width": 400, "height": 400, "children": [{"kind": ")" + stack + R"(", "id": "innerContent", "gap": 0, "children": [)" + space(400 + innerRange) + R"(]}]},
            )" + space(200 + pageRange - before) + "]}]}");
        // clang-format on
        frames();
    }

    // An empty node as long as `length` along the axis of the test.
    [[nodiscard]] static std::string space(int length) {
        return std::string(R"({"kind": "spacer", ")") + (GetParam() ? "width" : "height") + "\": " + std::to_string(length) + "}";
    }

    // Scrolls the area under the center of a node with a trackpad and lets the gesture end.
    void scroll(std::string_view id, float distance) {
        const math::Vec2 motion = along(-distance);
        wheel(getBounds(*gui, id).getCenter(), motion.y, motion.x, true);
        frames(kSettleFrames);
    }

    [[nodiscard]] math::Vec2 along(float distance) const {
        return GetParam() ? math::Vec2{distance, 0.0F} : math::Vec2{0.0F, distance};
    }

    [[nodiscard]] float getStart(std::string_view id) const {
        const math::Rect2D bounds = getBounds(*gui, id);
        return GetParam() ? bounds.x : bounds.y;
    }

    // How far the area inside and the page scrolled, negative while their content stretches past its start.
    [[nodiscard]] float getInnerOffset() const {
        return getStart("inner") - getStart("innerContent");
    }
    [[nodiscard]] float getPageOffset() const {
        return getStart("page") - getStart("pageContent");
    }

    [[nodiscard]] float getSlop() {
        return getUi().getBackend().getScrollArbiter().getDragSlop();
    }

    void press() {
        finger = getBounds(*gui, "inner").getCenter();
        touch(Type::TouchBegan, 1, finger);
        frames();
    }

    // Moves the finger along the axis over some frames, forward through the content when the distance is negative.
    void move(float distance, int steps = 10) {
        for (int step = 0; step < steps; ++step) {
            finger += along(distance / static_cast<float>(steps));
            touch(Type::TouchMoved, 1, finger);
            frames();
        }
    }

    // Lifts the finger at once, with the speed it moves at.
    void lift() {
        touch(Type::TouchEnded, 1, finger);
        frames();
    }

    // Rests the finger until its speed is gone and lifts it, which leaves the content where it is.
    void rest() {
        frames(20);
        lift();
        frames(kSettleFrames);
    }

    std::shared_ptr<Gui> gui;

  private:
    math::Vec2 finger;
};

TEST_P(NestedScrollTest, PassesTheDragPastTheEndOfAnAreaToThePage) {
    mountNested(100, 1000);
    press();
    move(-300.0F);
    EXPECT_NEAR(getInnerOffset(), 100.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), 200.0F - getSlop(), 0.01F);

    // The finger that turns back moves the area inside first and then the page.
    move(60.0F);
    EXPECT_NEAR(getInnerOffset(), 40.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), 200.0F - getSlop(), 0.01F);
    move(100.0F);
    EXPECT_NEAR(getInnerOffset(), 0.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), 140.0F - getSlop(), 0.01F);

    rest();
    EXPECT_NEAR(getInnerOffset(), 0.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), 140.0F - getSlop(), 0.01F);
}

TEST_P(NestedScrollTest, StretchesOnlyThePageOnceEveryAreaIsAtItsEnd) {
    mountNested(100, 50);
    press();
    move(-300.0F);
    EXPECT_NEAR(getInnerOffset(), 100.0F, 0.01F);
    EXPECT_GT(getPageOffset(), 60.0F);
    EXPECT_LT(getPageOffset(), 200.0F - getSlop());

    // The stretched page comes back to its end before the area inside moves the other way.
    const float past = 150.0F - getSlop();
    move(past);
    EXPECT_NEAR(getInnerOffset(), 100.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), 50.0F, 0.01F);
    move(30.0F);
    EXPECT_NEAR(getInnerOffset(), 70.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), 50.0F, 0.01F);

    move(-100.0F);
    EXPECT_GT(getPageOffset(), 60.0F);
    rest();
    EXPECT_NEAR(getInnerOffset(), 100.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), 50.0F, 0.01F);
}

// A fling covers its speed over its friction, so the area and the page together cover as much as one area that never ends.
TEST_P(NestedScrollTest, HandsTheFlingThatReachesTheEndOfAnAreaToThePage) {
    constexpr float kStep = 30.0F;
    constexpr float kReach = (kStep * 60.0F - kStopSpeed) / kFriction;
    mountNested(200, 2000);
    press();
    move(-5.0F * kStep, 5);
    const float dragged = getInnerOffset();
    ASSERT_NEAR(dragged, 5.0F * kStep - getSlop(), 0.01F);
    ASSERT_EQ(getPageOffset(), 0.0F);

    lift();
    frames(360);
    EXPECT_NEAR(getInnerOffset(), 200.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), dragged + kReach - 200.0F, kReach * 0.01F);
}

TEST_P(NestedScrollTest, HandsTheFlingBackToThePageAtTheStartOfAnArea) {
    constexpr float kStep = 30.0F;
    constexpr float kReach = (kStep * 60.0F - kStopSpeed) / kFriction;
    mountNested(200, 2000, 1500);
    scroll("page", 1500.0F);
    scroll("inner", 200.0F);
    ASSERT_NEAR(getPageOffset(), 1500.0F, 0.01F);
    ASSERT_NEAR(getInnerOffset(), 200.0F, 0.01F);

    press();
    move(5.0F * kStep, 5);
    const float left = getInnerOffset();
    ASSERT_NEAR(left, 200.0F - 5.0F * kStep + getSlop(), 0.01F);
    lift();
    frames(360);
    EXPECT_NEAR(getInnerOffset(), 0.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), 1500.0F + left - kReach, kReach * 0.01F);
}

TEST_P(NestedScrollTest, PassesTheDragOfAFingerThatCaughtTheGlideOfAnArea) {
    mountNested(1000, 1000);
    press();
    move(-200.0F, 5);
    lift();
    frames(10);

    press();
    const float caught = getInnerOffset();
    ASSERT_LT(caught, 1000.0F);
    ASSERT_EQ(getPageOffset(), 0.0F);
    frames(2);
    EXPECT_NEAR(getInnerOffset(), caught, 0.01F);

    move(-(1000.0F - caught) - 50.0F, 20);
    EXPECT_NEAR(getInnerOffset(), 1000.0F, 0.01F);
    EXPECT_NEAR(getPageOffset(), 50.0F, 0.01F);
    rest();
    EXPECT_NEAR(getPageOffset(), 50.0F, 0.01F);
}

INSTANTIATE_TEST_SUITE_P(Axes, NestedScrollTest, ::testing::Bool(), [](const ::testing::TestParamInfo<bool>& axis) { return std::string(axis.param ? "Horizontal" : "Vertical"); });

} // namespace haylen::ui
