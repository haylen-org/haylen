#include <gtest/gtest.h>

#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class WheelTest : public ::testing::Test, public test::UiFixture {
  protected:
    // Scrolls over an area, waits until the gesture ends and the content rests, and returns how far the content moved up.
    float scrolled(const Gui& gui, std::string_view area, std::string_view content, float delta, bool precise) {
        const float before = getBounds(gui, content).y;
        wheel(getBounds(gui, area).getCenter(), delta, 0.0F, precise);
        frames(60);
        return before - getBounds(gui, content).y;
    }
};

TEST_F(WheelTest, WheelsScrollByLinesOfTheThemeAndTrackpadsByTheirPoints) {
    // A step of a wheel scrolls by `scrollLine` of the theme or the style of the area, and a trackpad by the points it moved, which are UI units on this screen.
    // clang-format off
    auto gui = mount(R"({"kind": "row", "children": [
        {"kind": "scroll", "id": "plain", "width": 400, "height": 300, "children": [{"kind": "column", "id": "plainContent", "children": [)" +
                     labels(60) + R"(]}]},
        {"kind": "scroll", "id": "styled", "width": 400, "height": 300, "style": {"metrics": {"scrollLine": 20}}, "children": [{"kind": "column", "id": "styledContent", "children": [)" +
                     labels(60) + R"(]}]}
    ]})");
    // clang-format on
    ASSERT_FLOAT_EQ(getUi().getBackend().getPointsPerUnit(), 1.0F);
    EXPECT_NEAR(scrolled(*gui, "plain", "plainContent", -1.0F, false), 64.0F, 0.5F);
    EXPECT_NEAR(scrolled(*gui, "plain", "plainContent", -30.0F, true), 30.0F, 0.5F);
    EXPECT_NEAR(scrolled(*gui, "plain", "plainContent", 2.5F, true), -2.5F, 0.5F);
    EXPECT_NEAR(scrolled(*gui, "styled", "styledContent", -2.0F, false), 40.0F, 0.5F);

    // The scroll speed of the app multiplies both.
    getEngine().getService<input::Input>().setScrollSpeed(0.5F);
    EXPECT_NEAR(scrolled(*gui, "plain", "plainContent", -1.0F, false), 32.0F, 0.5F);
    EXPECT_NEAR(scrolled(*gui, "plain", "plainContent", -30.0F, true), 15.0F, 0.5F);
}

} // namespace haylen::ui
