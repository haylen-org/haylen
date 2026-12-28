#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Theme.hpp"
#include "runtime/headless/Device.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::ui {

// The messages show over an empty screen, and screen readers read the tree, where each message is an alert whose frame the tests find by what it says.
class MessageTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    MessageTest() {
        getFixture().device().setAccessibilityTreeWanted(true);
        frames(2);
    }

    // The frames of the messages that drew in the last frame, in the points that the pointer takes, the one that says the label or all of them.
    [[nodiscard]] std::optional<haylen::math::Rect2D> findMessage(std::string_view label) {
        for (const haylen::platform::AccessibilityElement& element : getAlerts()) {
            if (element.label == label) {
                return toPoints(element.bounds);
            }
        }

        return std::nullopt;
    }

    // The frame of the message that says the label, which the test needs to have drawn in the last frame.
    [[nodiscard]] haylen::math::Rect2D requireMessage(std::string_view label) {
        const std::optional<haylen::math::Rect2D> found = findMessage(label);
        if (!found) {
            throw std::runtime_error("The message \"" + std::string(label) + "\" did not draw in the last frame.");
        }

        return *found;
    }

    // Runs frames for a number of seconds.
    void wait(float seconds) {
        frames(static_cast<int>(seconds * 60.0F));
    }

  private:
    [[nodiscard]] std::vector<haylen::platform::AccessibilityElement> getAlerts() {
        std::vector<haylen::platform::AccessibilityElement> alerts;
        const std::vector<haylen::platform::headless::Device::AccessibilityTree>& trees = getFixture().device().getAccessibilityTrees();
        if (trees.empty()) {
            return alerts;
        }

        for (const haylen::platform::AccessibilityElement& element : trees.back().elements) {
            if (element.role == haylen::platform::AccessibilityElement::Role::Alert) {
                alerts.push_back(element);
            }
        }

        return alerts;
    }

    [[nodiscard]] haylen::math::Rect2D toPoints(const haylen::math::Rect2D& framebuffer) {
        const haylen::graphics::Viewport& viewport = getEngine().getService<haylen::graphics::Viewport>();
        const haylen::math::Vec2 origin = viewport.getVisibleRect().getMin();
        return haylen::math::Rect2D::fromMinMax(viewport.toDesign(framebuffer.getMin()) - origin, viewport.toDesign(framebuffer.getMax()) - origin);
    }
};

// A message from Lua tells its handlers what happened, resolves its result with the reason it left, and leaves at once when its owner ends, which rejects its result with the code `cancelled`.
TEST_F(MessageTest, ShowsMessagesFromLua) {
    // clang-format off
    getFixture().runLua(R"(
        local async = require('async')
        ui = require('haylen.ui')
        heard = {}
        undo = ui.showMessage{style = 'snackbar', text = 'Photo deleted', action = 'Undo', duration = 0,
            onShow = function(event) heard[#heard + 1] = 'show:' .. tostring(event.message == undo) end,
            onAction = function(event) heard[#heard + 1] = 'action' end,
            onDismiss = function(event) heard[#heard + 1] = 'dismiss:' .. event.reason end}
        async.spawn(function() reason = undo.result:await() end)
        upload = ui.showMessage{text = 'Sending', indicator = 'progress', progress = 0.25, duration = 0, position = 'top', onTap = function() heard[#heard + 1] = 'tap' end}
    )");
    // clang-format on
    frames(getTransitionFrames());
    EXPECT_EQ(getFixture().lua("return undo.style .. ' ' .. tostring(undo.shown) .. ' ' .. tostring(undo.dismissed) .. ' ' .. tostring(undo.result == undo.result)"), "snackbar true false true");
    EXPECT_EQ(getFixture().lua("local shown = ui.messages() return #shown .. ' ' .. tostring(shown[1] == undo) .. ' ' .. tostring(shown[2] == upload)"), "2 true true");

    const float padding = getMetric(haylen::ui::Theme::Metric::ControlPaddingX);
    const haylen::math::Rect2D frame = requireMessage("Photo deleted. Undo");
    click({frame.getRight() - padding - 6.0F, frame.getCenter().y});
    frames(getTransitionFrames());
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ') .. ' ' .. tostring(reason)"), "show:true action dismiss:action action");

    getFixture().runLua("upload:update({text = 'Sent', tone = 'success', indicator = 'icon'})");
    frames(2);
    EXPECT_TRUE(findMessage("Sent").has_value());
    click(requireMessage("Sent").getCenter());
    frames(getTransitionFrames());
    EXPECT_EQ(getFixture().lua("return heard[#heard]"), "tap");

    // A message whose owner ends leaves at once without telling the handlers of that owner, and its result rejects, since the person did nothing.
    // clang-format off
    getFixture().runLua(R"(
        local async = require('async')
        hud = ui.mount(ui.label{text = 'Hud'})
        news = ui.showMessage{style = 'banner', title = 'Ana', text = 'See you at six', duration = 0, owner = hud, onDismiss = function() heard[#heard + 1] = 'owned' end}
        async.spawn(function()
            local reason, message, failure = news.result:await()
            left = tostring(reason) .. ' ' .. failure.code .. ' ' .. message
        end)
    )");
    // clang-format on
    frames(getTransitionFrames());
    EXPECT_TRUE(findMessage("Ana. See you at six").has_value());
    getFixture().runLua("hud:close()");
    frames(3);
    EXPECT_FALSE(findMessage("Ana. See you at six").has_value());
    EXPECT_EQ(getFixture().lua("return left .. ' ' .. tostring(news.dismissed) .. ' ' .. heard[#heard]"), "nil cancelled The message ended with its owner. true tap");

    // A message dismissed before it came on screen resolves its result as well.
    getFixture().runLua("late = ui.showMessage{text = 'Later', duration = 0} late:dismiss() require('async').spawn(function() lateReason = late.result:await() end)");
    frames(2);
    EXPECT_EQ(getFixture().lua("return lateReason .. ' ' .. tostring(late.shown)"), "dismissed false");
}

// A style that a script adds places its messages, shows them one at a time for its duration and leaves the messages that show as they are when it ends, while a new message can no longer name it.
TEST_F(MessageTest, ShowsMessagesInAStyleThatAScriptAdds) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        hud = ui.mount(ui.label{text = 'Hud'})
        ui.addMessageStyle('chat.bubble', {position = 'top', duration = 2, limit = 1, replaces = true, fill = true, corners = 'panel', travel = 'height'}, {owner = hud})
        first = ui.showMessage{style = 'chat.bubble', text = 'Ana wrote'}
        second = ui.showMessage{style = 'chat.bubble', text = 'Ben wrote'}
    )");
    // clang-format on
    frames(getTransitionFrames() * 2);

    const haylen::math::Rect2D safe = getUi().getBackend().getLiftedSafeRect();
    const float margin = getMetric(haylen::ui::Theme::Metric::PanelPadding);
    const float width = std::min(getMetric(haylen::ui::Theme::Metric::ToastWidth), safe.width - margin * 2.0F);
    const haylen::math::Rect2D bubble = requireMessage("Ana wrote");
    EXPECT_NEAR(bubble.width, width, 1.0F);
    EXPECT_NEAR(bubble.y, safe.y + margin, 1.0F);
    EXPECT_FALSE(findMessage("Ben wrote").has_value());
    EXPECT_EQ(getFixture().lua("return first.style .. ' ' .. tostring(second.shown)"), "chat.bubble false");

    getFixture().runLua("hud:close()");
    wait(2.0F);
    frames(getTransitionFrames() * 2);
    EXPECT_FALSE(findMessage("Ana wrote").has_value());
    EXPECT_TRUE(findMessage("Ben wrote").has_value());

    EXPECT_NE(getFixture().lua("ui.showMessage{style = 'chat.bubble', text = 'Cy wrote'}").find("No message style is named \"chat.bubble\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.addMessageStyle('chat.slow', {duration = -1})").find("needs durations of zero seconds or more."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.addMessageStyle('chat.loud', {color = 'red'})").find("Unknown option \"color\"."), std::string::npos);
}

// The messages keep inside the area of the app, above its bars, while no modal presentation covers it, and lie in the safe area over a presentation and once the GUI of the area unmounts.
TEST_F(MessageTest, KeepsTheMessagesInsideTheAreaOfTheApp) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        frame = ui.mount(ui.column{gap = 0, ui.column{id = 'middle', grow = 1}, ui.row{id = 'bar', height = 160}})
        ui.setMessageArea{gui = frame, id = 'middle'}
        ui.showMessage{style = 'snackbar', text = 'Photo deleted', duration = 0}
    )");
    // clang-format on
    frames(getTransitionFrames() * 3);
    const haylen::math::Rect2D safe = getUi().getBackend().getLiftedSafeRect();
    const float margin = getMetric(haylen::ui::Theme::Metric::PanelPadding);
    ASSERT_TRUE(findMessage("Photo deleted"));
    EXPECT_NEAR(requireMessage("Photo deleted").getBottom(), safe.getBottom() - 160.0F - margin, 1.0F);

    getFixture().runLua("sheet = ui.present({build = function() return ui.column{ui.label{text = 'Queue'}} end})");
    frames(40);
    EXPECT_NEAR(requireMessage("Photo deleted").getBottom(), safe.getBottom() - margin, 1.0F);

    getFixture().runLua("sheet:dismiss()");
    frames(40);
    EXPECT_NEAR(requireMessage("Photo deleted").getBottom(), safe.getBottom() - 160.0F - margin, 1.0F);

    getFixture().runLua("frame:close()");
    frames(2);
    EXPECT_FALSE(getUi().getNavigation().getMessageArea().has_value());
    EXPECT_NEAR(requireMessage("Photo deleted").getBottom(), safe.getBottom() - margin, 1.0F);

    getFixture().runLua("other = ui.mount(ui.column{ui.label{text = 'Other'}})");
    EXPECT_NE(getFixture().lua("ui.setMessageArea{gui = other, id = 'nowhere'}").find("The GUI of the region has no node with the id \"nowhere\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.setMessageArea{gui = other, node = 'middle'}").find("Unknown option \"node\"."), std::string::npos);
    EXPECT_EQ(getFixture().lua("ui.setMessageArea(nil)").find("error:"), std::string::npos);
}

TEST_F(MessageTest, ReportsMistakesFromLua) {
    getFixture().runLua("ui = require('haylen.ui') shown = ui.showMessage{text = 'Hi'}");
    EXPECT_NE(getFixture().lua("ui.showMessage{text = 'Hi', color = 'red'}").find("Unknown option \"color\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.showMessage{text = 'Hi', style = 'dialog'}").find("No message style is named \"dialog\". Use \"toast\", \"snackbar\", \"banner\" or a style that the app or a plugin added."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.showMessage{text = 'Hi', priority = 'urgent'}").find("must be \"low\", \"normal\" or \"high\""), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.showMessage{duration = 2}").find("A message needs a \"title\" or a \"text\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.showMessage{text = 'Hi', onShow = 5}").find("function expected"), std::string::npos);
    EXPECT_NE(getFixture().lua("shown:update({style = 'banner'})").find("Unknown option \"style\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("shown:update({progress = 3})").find("The property \"progress\" of a \"message\" must be from 0 to 1."), std::string::npos);
}

} // namespace haylen::lua::ui
