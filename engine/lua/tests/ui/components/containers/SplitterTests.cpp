#include <gtest/gtest.h>

#include <string>

#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::ui {

class SplitterTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    // The frames that a test waits for a collapse at most.
    static constexpr int kMaxWait = 5;

    // Runs frames until the handler of the splitter heard a collapse, and fails the test when it did not within a bound.
    void waitForCollapse() {
        for (int frame = 0; frame < kMaxWait; ++frame) {
            if (getFixture().lua("return tostring(heard ~= nil)") == "true") {
                return;
            }

            frames();
        }

        FAIL() << "The splitter reported no collapse.";
    }
};

// The handlers receive the shares of the panes as a list, and the node keeps them as its property.
TEST_F(SplitterTest, HandsTheSizesToLua) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        hud = ui.mount(ui.column{ui.splitter{id = 'split', width = 410, height = 100, sizes = {1, 1}, onResize = function(event) sizes = event.sizes end,
            ui.spacer{id = 'a'}, ui.spacer{id = 'b'},
        }}, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    const float handle = std::stof(getFixture().lua("local b = hud:bounds('a') return b.x + b.width")) + getMetric(haylen::ui::Theme::Metric::SplitterSize) * 0.5F;
    drag({handle, 50.0F}, {handle - 100.0F, 50.0F});
    frames();
    EXPECT_EQ(getFixture().lua("return #sizes .. ' ' .. sizes[1] .. ' ' .. sizes[2]"), "2 0.25 0.75");
    EXPECT_EQ(getFixture().lua("local kept = hud:get('split').sizes return kept[1] .. ' ' .. kept[2]"), "0.25 0.75");
    EXPECT_NE(getFixture().lua("hud:set('split', {sizes = {1, -1}})").find("The property \"sizes\" of a \"splitter\" must be a list of numbers that are not negative, the share of each pane."), std::string::npos);
    EXPECT_NE(getFixture().lua("hud:set('split', {minSizes = {'wide'}})").find("must be a list of lengths that are not negative, the minimum size of each pane."), std::string::npos);
}

// A split of the navigation that follows the collapse of a splitter moves its detail onto the list in the frame its panes change, so no frame shows the list alone in place of the detail.
TEST_F(SplitterTest, MovesTheDetailOfANavigationSplitWhenItsPanesCollapse) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        local function screen(text) return {build = function() return ui.column{ui.label{id = 'title', text = text}} end} end
        frame = ui.mount(ui.column{ui.splitter{id = 'split', width = 600, height = 300, collapse = 500,
            onCollapse = function(event) heard = event.collapsed split.collapsed = event.collapsed end,
            ui.column{id = 'list', align = 'stretch'}, ui.column{id = 'detail', align = 'stretch'},
        }}, {placement = 'screen'})
        chat = screen('Chat')
        split = ui.newNavigationSplit{primary = {gui = frame, id = 'list'}, detail = {gui = frame, id = 'detail'}, root = screen('Inbox')}
        split:showDetail(chat)
    )");
    // clang-format on
    frames(40);
    ASSERT_EQ(getFixture().lua("return tostring(chat.gui ~= nil)"), "true");
    EXPECT_EQ(getFixture().lua("return tostring(chat.gui:bounds('title').x == frame:bounds('detail').x)"), "true");

    getFixture().runLua("frame:set('split', {width = 400})");
    waitForCollapse();
    EXPECT_EQ(getFixture().lua("return tostring(split.collapsed) .. ' ' .. frame:bounds('list').width"), "true 400.0");
    EXPECT_EQ(getFixture().lua("return tostring(chat.gui:bounds('title').x == frame:bounds('list').x)"), "true");
}

} // namespace haylen::lua::ui
