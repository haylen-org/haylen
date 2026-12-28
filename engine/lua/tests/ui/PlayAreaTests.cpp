#include <gtest/gtest.h>

#include <string>

#include "haylen/input/ActionMaps.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::ui {

// A test screen: a Back button, the play area and a panel with two controls, over an app that moves with the arrows, WASD, the d-pad and the left stick, jumps with Space and the south button, shoots with the left mouse button and pauses with Escape.
class PlayAreaTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    PlayAreaTest() {
        // clang-format off
        getEngine().getService<haylen::input::ActionMaps>().getDefault()->load(haylen::core::Json::parse(R"({"actions": [
            {"name": "move", "type": "vector", "left": ["key:left", "key:a", "button:dpadLeft"], "right": ["key:right", "key:d", "button:dpadRight"], "up": ["key:up", "key:w", "button:dpadUp"], "down": ["key:down", "key:s", "button:dpadDown"], "bindings": ["stick:left"]},
            {"name": "jump", "type": "button", "bindings": ["key:space", "button:south"]},
            {"name": "shoot", "type": "button", "bindings": ["mouse:left"]},
            {"name": "pause", "type": "button", "bindings": ["key:escape", "button:east"]}
        ]})"));
        gui = mount(R"({"kind": "column", "id": "screen", "padding": 20, "gap": 20, "children": [
            {"kind": "button", "id": "back", "text": "Back"},
            {"kind": "row", "grow": 1, "gap": 20, "children": [
                {"kind": "playArea", "id": "stage", "grow": 1, "align": "stretch"},
                {"kind": "column", "width": 400, "children": [{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "second", "text": "Second"}]}
            ]}
        ]})");
        // clang-format on
    }

    void focus(const std::string& id) {
        gui->command(getUi().getContext(), id, "focus", haylen::core::Json::object());
        frames(2);
    }

    [[nodiscard]] bool isDown(const char* action) {
        return getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown(action);
    }
    [[nodiscard]] haylen::ui::FocusNavigator::Owner getOwner() {
        return getUi().getFocus().getOwner();
    }

    std::shared_ptr<haylen::ui::Gui> gui;
};

TEST_F(PlayAreaTest, ReportsTheOwnerOfTheFocusToLua) {
    EXPECT_EQ(getFixture().lua("return require('haylen.ui').focusOwner()"), "none");
    focus("stage");
    EXPECT_EQ(getFixture().lua("return require('haylen.ui').focusOwner()"), "playArea");
    focus("back");
    EXPECT_EQ(getFixture().lua("return require('haylen.ui').focusOwner()"), "control");

    stick({1.0F, 0.0F});
    EXPECT_EQ(getFixture().lua("return tostring(require('haylen.input').gamepadAxisCaptured('leftX'))"), "true");
    stick({});
}

} // namespace haylen::lua::ui
