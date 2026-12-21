#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "platform/headless/HeadlessDevice.hpp"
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

    void hold(haylen::input::Key code, int count = 3) {
        press(code, true);
        frames(count);
    }
    void press(haylen::input::Key code, bool down) {
        haylen::platform::Event event;
        event.type = down ? haylen::platform::Event::Type::KeyDown : haylen::platform::Event::Type::KeyUp;
        event.key = code;
        getEngine().handleEvent(event);
    }
    void release(haylen::input::Key code) {
        press(code, false);
        frames();
    }

    [[nodiscard]] float getMove() {
        return getEngine().getService<haylen::input::ActionMaps>().getDefault()->getVector("move").x;
    }
    [[nodiscard]] bool isDown(const char* action) {
        return getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown(action);
    }
    [[nodiscard]] haylen::ui::FocusNavigator::Owner getOwner() {
        return getUi().getFocus().getOwner();
    }

    std::shared_ptr<haylen::ui::Gui> gui;
};

TEST_F(PlayAreaTest, GivesTheKeyboardToTheGameWhileItHasTheFocus) {
    focus("stage");
    ASSERT_EQ(getOwner(), haylen::ui::FocusNavigator::Owner::PlayArea);

    hold(haylen::input::Key::Right);
    EXPECT_FLOAT_EQ(getMove(), 1.0F);
    EXPECT_TRUE(isFocused(*gui, "stage"));
    release(haylen::input::Key::Right);

    hold(haylen::input::Key::D);
    EXPECT_FLOAT_EQ(getMove(), 1.0F);
    release(haylen::input::Key::D);

    clearEvents();
    hold(haylen::input::Key::Space, 1);
    EXPECT_TRUE(isDown("jump"));
    release(haylen::input::Key::Space);
    EXPECT_TRUE(getEventNames().empty());

    // Escape stays the way back of the screen, which the game never hears while the play area has the focus.
    hold(haylen::input::Key::Escape, 2);
    EXPECT_FALSE(isDown("pause"));
    release(haylen::input::Key::Escape);
    EXPECT_EQ(findLastEvent("cancel").id, "screen");
}

TEST_F(PlayAreaTest, GivesTheKeyboardToTheControlThatHasTheFocus) {
    focus("first");
    ASSERT_EQ(getOwner(), haylen::ui::FocusNavigator::Owner::Control);

    // The first direction only shows the ring, and the next ones move the focus while the game reads nothing.
    key(haylen::input::Key::Down);
    hold(haylen::input::Key::Down);
    EXPECT_FLOAT_EQ(getEngine().getService<haylen::input::ActionMaps>().getDefault()->getVector("move").y, 0.0F);
    release(haylen::input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "second"));

    clearEvents();
    hold(haylen::input::Key::Space, 1);
    EXPECT_FALSE(isDown("jump"));
    release(haylen::input::Key::Space);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"second:click"}));
}

TEST_F(PlayAreaTest, MovesTheFocusWithTabAndTheFocusAction) {
    focus("stage");
    key(haylen::input::Key::Tab);
    EXPECT_TRUE(isFocused(*gui, "first"));
    key(haylen::input::Key::Tab);
    EXPECT_TRUE(isFocused(*gui, "second"));

    // The focus action goes to the play area and back to the control the player left.
    button(haylen::input::GamepadButton::Back);
    EXPECT_TRUE(isFocused(*gui, "stage"));
    button(haylen::input::GamepadButton::Back);
    EXPECT_TRUE(isFocused(*gui, "second"));

    // An app remaps it like any navigation action, such as to the pause key that the Play/Pause button of a TV remote sends.
    const std::optional<haylen::input::ActionMap::Binding> pause = haylen::input::ActionMap::Binding::parse("key:pause");
    ASSERT_TRUE(pause.has_value());
    getEngine().getService<haylen::input::ActionMaps>().getDefault()->define({.name = "uiFocus", .bindings = {*pause}});
    key(haylen::input::Key::Pause);
    EXPECT_TRUE(isFocused(*gui, "stage"));
    button(haylen::input::GamepadButton::Back);
    EXPECT_TRUE(isFocused(*gui, "stage"));
}

TEST_F(PlayAreaTest, GivesTheGamepadToTheGameOrToTheControls) {
    focus("stage");
    stick({1.0F, 0.0F});
    EXPECT_FLOAT_EQ(getMove(), 1.0F);
    stick({});
    button(haylen::input::GamepadButton::DpadLeft);
    EXPECT_TRUE(isFocused(*gui, "stage"));

    // A control with the focus takes the stick, the d-pad and the face buttons from the game.
    focus("first");
    stick({0.0F, 1.0F});
    EXPECT_FLOAT_EQ(getEngine().getService<haylen::input::ActionMaps>().getDefault()->getVector("move").y, 0.0F);
    EXPECT_TRUE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isGamepadAxisCaptured(0, haylen::input::GamepadAxis::LeftY));
    stick({});
    EXPECT_FALSE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isGamepadAxisCaptured(0, haylen::input::GamepadAxis::LeftY));
    stick({0.0F, 1.0F});
    stick({});
    EXPECT_TRUE(isFocused(*gui, "second"));

    clearEvents();
    haylen::input::GamepadState south{.connected = true};
    south.buttons[static_cast<std::size_t>(haylen::input::GamepadButton::South)] = true;
    getFixture().device().setGamepad(0, south);
    frames(2);
    EXPECT_FALSE(isDown("jump"));
    getFixture().device().setGamepad(0, haylen::input::GamepadState{.connected = true});
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"second:click"}));
}

// A direction that the app binds to a whole stick takes both axes of that stick from the game while a control has the focus.
TEST_F(PlayAreaTest, TakesBothAxesOfAStickThatADirectionIsBoundTo) {
    const std::optional<haylen::input::ActionMap::Binding> rightStick = haylen::input::ActionMap::Binding::parse("stick:right");
    ASSERT_TRUE(rightStick.has_value());
    getEngine().getService<haylen::input::ActionMaps>().getDefault()->define({.name = "uiDown", .bindings = {*rightStick}});
    focus("first");
    haylen::input::GamepadState pushed{.connected = true};
    pushed.axes[static_cast<std::size_t>(haylen::input::GamepadAxis::RightX)] = 1.0F;
    pushed.axes[static_cast<std::size_t>(haylen::input::GamepadAxis::RightY)] = 1.0F;
    getFixture().device().setGamepad(0, pushed);
    frames(2);
    EXPECT_TRUE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isGamepadAxisCaptured(0, haylen::input::GamepadAxis::RightX));
    EXPECT_TRUE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isGamepadAxisCaptured(0, haylen::input::GamepadAxis::RightY));
}

TEST_F(PlayAreaTest, TakesTheFocusFromAClickOrATouchThatTheGameAlsoReads) {
    focus("first");
    const haylen::math::Vec2 center = getBounds(*gui, "stage").getCenter();
    pointer(haylen::platform::Event::Type::MouseMove, center);
    frames();
    pointer(haylen::platform::Event::Type::MouseDown, center);
    frames();
    EXPECT_TRUE(isFocused(*gui, "stage"));
    EXPECT_TRUE(isDown("shoot"));
    pointer(haylen::platform::Event::Type::MouseUp, center);
    frames();

    focus("first");
    touch(haylen::platform::Event::Type::TouchBegan, 7, center);
    frames(2);
    touch(haylen::platform::Event::Type::TouchEnded, 7, center);
    frames(2);
    EXPECT_TRUE(isFocused(*gui, "stage"));

    // A click on a control takes the focus to the control.
    click(*gui, "back");
    EXPECT_TRUE(isFocused(*gui, "back"));
}

TEST_F(PlayAreaTest, KeepsAPressWithTheSideThatTookItUntilItIsReleased) {
    focus("stage");
    hold(haylen::input::Key::Right);
    ASSERT_FLOAT_EQ(getMove(), 1.0F);

    // The press that started in the game keeps moving it, and the controls never see it, however long it repeats.
    key(haylen::input::Key::Tab);
    frames(60);
    EXPECT_TRUE(isFocused(*gui, "first"));
    EXPECT_FLOAT_EQ(getMove(), 1.0F);
    release(haylen::input::Key::Right);
    EXPECT_FLOAT_EQ(getMove(), 0.0F);

    // A press that started on a control stays with the controls once the focus moved to the game.
    hold(haylen::input::Key::Down);
    button(haylen::input::GamepadButton::Back);
    ASSERT_TRUE(isFocused(*gui, "stage"));
    EXPECT_FLOAT_EQ(getEngine().getService<haylen::input::ActionMaps>().getDefault()->getVector("move").y, 0.0F);
    release(haylen::input::Key::Down);
}

TEST_F(PlayAreaTest, NavigatesWithATelevisionRemote) {
    getFixture().device().setPointerDevice(false);
    focus("stage");
    EXPECT_TRUE(getUi().getFocus().isRingVisible());

    // The remote moves the game while the play area has the focus, and the focus action takes it to the first control of the screen, which select presses.
    button(haylen::input::GamepadButton::DpadRight);
    EXPECT_TRUE(isFocused(*gui, "stage"));
    button(haylen::input::GamepadButton::Back);
    EXPECT_TRUE(isFocused(*gui, "back"));
    button(haylen::input::GamepadButton::South);
    EXPECT_EQ(findLastEvent("click").id, "back");
}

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

// A rounded play area covers the corners of the game outside its curve with the color around it, and only inside its bounds.
TEST_F(PlayAreaTest, CoversTheCornersOfARoundedPlayArea) {
    getUi().unmount(*gui);
    auto rounded = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "playArea", "id": "stage", "width": 600, "height": 400, "radius": 16, "cornerColor": "#FF101418"}]})");
    frames();
    const haylen::math::Rect2D stage = getBounds(*rounded, "stage");
    const std::optional<haylen::math::Color> parsed = haylen::math::Color::parse("#FF101418");
    ASSERT_TRUE(parsed.has_value());
    const haylen::math::Color corner = *parsed;
    bool covered = false;
    const haylen::ui::DrawListPlayer::Drawn drawn = inspect(getUi());
    for (const haylen::graphics2d::Shape& shape : drawn.shapes) {
        if (shape.borderColor == corner) {
            covered = true;
            const haylen::math::Rect2D inner = shape.bounds.inset(haylen::math::Insets::uniform(shape.borderWidth));
            EXPECT_NEAR(inner.x, stage.x, 0.01F);
            EXPECT_NEAR(inner.y, stage.y, 0.01F);
            EXPECT_NEAR(inner.width, stage.width, 0.01F);
            EXPECT_NEAR(inner.height, stage.height, 0.01F);
            EXPECT_FLOAT_EQ(shape.radii[0] - shape.borderWidth, 16.0F);
            EXPECT_EQ(shape.color.a, 0.0F);
        }
    }

    EXPECT_TRUE(covered);
}

// Without a corner color the corners take the background of the theme, the color of the screen behind the GUIs, which a theme or a style changes.
TEST_F(PlayAreaTest, CoversTheCornersWithTheBackgroundOfTheTheme) {
    getUi().unmount(*gui);
    mount(R"({"kind": "column", "padding": 40, "style": {"colors": {"background": "#FFE9DCC0"}}, "children": [{"kind": "playArea", "width": 600, "height": 400, "radius": 16}]})");
    frames();
    const std::optional<haylen::math::Color> parsed = haylen::math::Color::parse("#FFE9DCC0");
    ASSERT_TRUE(parsed.has_value());
    const haylen::math::Color background = *parsed;
    const haylen::ui::DrawListPlayer::Drawn drawn = inspect(getUi());
    EXPECT_TRUE(std::ranges::any_of(drawn.shapes, [&background](const haylen::graphics2d::Shape& shape) { return shape.borderColor == background && shape.borderWidth == 16.0F; }));
}

} // namespace haylen::lua::ui
