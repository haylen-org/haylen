#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::debug {

class DebugWindowTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    [[nodiscard]] std::shared_ptr<haylen::ui::Gui> findWindow() {
        return getEngine().getService<haylen::debug::DebugPlugin>().findWindow("Routes");
    }

    [[nodiscard]] std::string readCount() {
        const std::shared_ptr<haylen::ui::Gui> gui = findWindow();
        const std::optional<haylen::core::Json> count = gui ? gui->getProperties("count") : std::nullopt;
        return count.has_value() ? count->at("text").get<std::string>() : std::string();
    }
};

// A script shows a window of the debug tools whose body its function builds, hears the events of its nodes, builds the body again on `refresh` and takes the window out with `remove`, after which the handle reads as released.
TEST_F(DebugWindowTest, ShowsTheWindowOfAScriptAndHearsItsNodes) {
    // clang-format off
    getFixture().runLua(R"(
        count = 1
        window = require('haylen.debug').addWindow({
            title = 'Routes',
            body = function() return {{kind = 'label', id = 'count', text = 'Routes ' .. count}, {kind = 'button', id = 'add', text = 'Add'}} end,
            on = function(event)
                if event.id == 'add' and event.name == 'click' then
                    count = count + 1
                    window:refresh()
                end
            end,
        })
    )");
    // clang-format on
    frames(2);
    const std::shared_ptr<haylen::ui::Gui> gui = findWindow();
    ASSERT_NE(gui, nullptr);
    EXPECT_EQ(readCount(), "Routes 1");

    click(*gui, "add");
    EXPECT_EQ(readCount(), "Routes 2");

    getFixture().runLua("window:remove()");
    frames();
    EXPECT_EQ(findWindow(), nullptr);
    EXPECT_NE(getFixture().lua("return window.shown").find("This \"haylen.DebugWindow\" was already released."), std::string::npos);
}

// After a click on a window of the debug tools, the accept button of a gamepad presses its control and the directions move among its controls.
TEST_F(DebugWindowTest, AnswersAGamepadOnceItHoldsTheFocus) {
    // clang-format off
    getFixture().runLua(R"(
        count = 0
        window = require('haylen.debug').addWindow({
            title = 'Routes',
            body = function() return {{kind = 'button', id = 'add', text = 'Add'}, {kind = 'button', id = 'take', text = 'Take'}} end,
            on = function(event)
                if event.name == 'click' then
                    count = count + (event.id == 'add' and 1 or 10)
                end
            end,
        })
    )");
    // clang-format on
    frames(2);
    const std::shared_ptr<haylen::ui::Gui> gui = findWindow();
    ASSERT_NE(gui, nullptr);

    click(*gui, "add");
    EXPECT_EQ(getFixture().lua("return count"), "1");
    button(haylen::input::GamepadButton::South);
    EXPECT_EQ(getFixture().lua("return count"), "2");

    button(haylen::input::GamepadButton::DpadDown);
    button(haylen::input::GamepadButton::South);
    EXPECT_EQ(getFixture().lua("return count"), "12");
}

// A window without a title or a body function is refused with the field it lacks.
TEST_F(DebugWindowTest, RefusesAWindowWithoutItsTitleOrBody) {
    EXPECT_NE(getFixture().lua("require('haylen.debug').addWindow({title = 'Routes'})").find("A debug window needs a \"body\" function that returns the node tables of its body."), std::string::npos);
    EXPECT_NE(getFixture().lua("require('haylen.debug').addWindow({title = '', body = function() return {} end})").find("A debug window needs a \"title\"."), std::string::npos);
}

} // namespace haylen::lua::debug
