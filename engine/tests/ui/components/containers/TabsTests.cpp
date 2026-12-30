#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <string>

#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class TabsTest : public ::testing::Test, public test::UiFixture {
  protected:
    // Twelve tabs in a node 300 units wide, far less than they take, with the direction of its column.
    std::shared_ptr<Gui> mountTabs(const std::string& direction) {
        std::string items;
        for (int index = 1; index <= 12; ++index) {
            const std::string number = std::to_string(index);
            items += (index > 1 ? "," : "") + (R"({"id": "t)" + number + R"(", "text": "Tab )" + number + "\"}");
        }

        auto gui = mount(R"({"kind": "column", "padding": 40, "direction": ")" + direction + R"(", "children": [{"kind": "tabs", "id": "tabs", "width": 300, "align": "start", "items": [)" + items + "]}]}");
        frames(2);
        return gui;
    }

    [[nodiscard]] math::Rect2D getStrip(const Gui& gui) {
        const math::Rect2D& bounds = getBounds(gui, "tabs");
        return {bounds.x, bounds.y, bounds.width, getMetric(Theme::Metric::ControlHeight)};
    }

    [[nodiscard]] bool isShown(const Gui& gui, const std::string& text) {
        const math::Rect2D strip = getStrip(gui);
        const float x = findDrawnText(getUi(), text).origin.x;
        return x > strip.x && x < strip.getRight();
    }

    // Whether the strip fades along its left and its right edge.
    [[nodiscard]] math::Vec2 getFade(const Gui& gui) {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        const auto found = std::ranges::find(drawn.fades, getStrip(gui), &DrawListPlayer::DrawnFade::area);
        return found == drawn.fades.end() ? math::Vec2{} : math::Vec2{found->edges.left, found->edges.right};
    }
};

// Tabs wider than their node scroll under a finger, fade where they continue and bring the tab that the app selects or the focus reaches into view, from the side the UI starts.
TEST_F(TabsTest, ScrollsAStripWiderThanItsNode) {
    auto gui = mountTabs("leftToRight");
    const math::Rect2D strip = getStrip(*gui);
    ASSERT_EQ(strip.width, 300.0F);
    EXPECT_TRUE(isShown(*gui, "Tab 1"));
    EXPECT_FALSE(isShown(*gui, "Tab 12"));
    EXPECT_EQ(getFade(*gui), (math::Vec2{0.0F, 1.0F}));

    swipe(strip.getCenter(), strip.getCenter() - math::Vec2{4000.0F, 0.0F});
    EXPECT_FALSE(isShown(*gui, "Tab 1"));
    EXPECT_TRUE(isShown(*gui, "Tab 12"));
    EXPECT_EQ(getFade(*gui), (math::Vec2{1.0F, 0.0F}));

    gui->set("tabs", {{"selected", "t6"}});
    frames(kSettleFrames);
    EXPECT_TRUE(isShown(*gui, "Tab 6"));

    // The finger that scrolled the strip gave the tabs no focus, which Tab does.
    key(input::Key::Tab);
    for (int press = 0; press < 12; ++press) {
        key(input::Key::Right);
    }

    frames(kSettleFrames);
    EXPECT_TRUE(isShown(*gui, "Tab 12"));

    getUi().unmount(*gui);
    gui = mountTabs("rightToLeft");
    EXPECT_TRUE(isShown(*gui, "Tab 1"));
    EXPECT_FALSE(isShown(*gui, "Tab 12"));
    EXPECT_EQ(getFade(*gui), (math::Vec2{1.0F, 0.0F}));
}

} // namespace haylen::ui
