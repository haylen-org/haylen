#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Presentation.hpp"
#include "platform/NativeOverlays.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/RecordingScreen.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class FocusTest : public ::testing::Test, public test::UiFixture {
  protected:
    [[nodiscard]] bool isRingVisible() {
        return getUi().getFocus().isRingVisible();
    }

    // Presses a button of the gamepad until the focus reaches a node, resting each time until the scroll it started ends, and returns how many presses that took, or 0 when 40 of them never reach it.
    [[nodiscard]] int pressUntilFocused(Gui& gui, const std::string& id, input::GamepadButton direction) {
        for (int presses = 1; presses <= 40; ++presses) {
            button(direction);
            frames(60);
            if (isFocused(gui, id)) {
                return presses;
            }
        }

        return 0;
    }
};

// Native UI that covers the app leaves the GUIs undrawn while it shows, and the control that held the focus keeps it, so the remote of a TV moves on from it once the cover ends.
TEST_F(FocusTest, KeepsTheFocusWhileNativeUiCoversTheApp) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "open", "text": "Open"}, {"kind": "button", "id": "cancel", "text": "Cancel"}]})");
    gui->command(getUi().getContext(), "open", "focus", core::Json::object());
    frames(1);
    key(input::Key::Down);
    ASSERT_TRUE(isRingVisible());
    ASSERT_TRUE(isFocused(*gui, "open"));

    platform::NativeOverlays& views = getFixture().device().getNativeOverlays();
    views.coverApp();
    frames(4);
    views.uncoverApp();
    frames(1);
    EXPECT_TRUE(isFocused(*gui, "open"));
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "cancel"));
}

TEST_F(FocusTest, MovesBetweenNeighborsWithArrowsTheDirectionalPadAndTheStick) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "row", "children": [{"kind": "button", "id": "a", "text": "Alpha", "autofocus": true}, {"kind": "button", "id": "b", "text": "Beta"}]},
        {"kind": "row", "children": [{"kind": "button", "id": "c", "text": "Gamma"}, {"kind": "button", "id": "d", "text": "Delta"}]}
    ]})");
    // clang-format on
    ASSERT_TRUE(isFocused(*gui, "a"));
    EXPECT_FALSE(isRingVisible());

    // The first press of a player who could not see the ring only shows it.
    key(input::Key::Right);
    EXPECT_TRUE(isRingVisible());
    EXPECT_TRUE(isFocused(*gui, "a"));
    key(input::Key::Right);
    EXPECT_TRUE(isFocused(*gui, "b"));
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "d"));
    key(input::Key::Left);
    EXPECT_TRUE(isFocused(*gui, "c"));

    button(input::GamepadButton::DpadUp);
    EXPECT_TRUE(isFocused(*gui, "a"));
    stick({1.0F, 0.0F});
    stick({});
    EXPECT_TRUE(isFocused(*gui, "b"));

    // Nothing lies further right, so the focus stays.
    key(input::Key::Right);
    EXPECT_TRUE(isFocused(*gui, "b"));
}

// The left stick moves the focus up, down, left and right like the directional pad, each lean past the press threshold moving it once.
TEST_F(FocusTest, MovesInEveryDirectionWithTheStick) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "row", "children": [{"kind": "button", "id": "a", "text": "A"}, {"kind": "button", "id": "b", "text": "B"}, {"kind": "button", "id": "c", "text": "C"}]},
        {"kind": "row", "children": [{"kind": "button", "id": "d", "text": "D"}, {"kind": "button", "id": "e", "text": "E", "autofocus": true}, {"kind": "button", "id": "f", "text": "F"}]},
        {"kind": "row", "children": [{"kind": "button", "id": "g", "text": "G"}, {"kind": "button", "id": "h", "text": "H"}, {"kind": "button", "id": "i", "text": "I"}]}
    ]})");
    // clang-format on
    stick({0.0F, -1.0F});
    stick({});
    ASSERT_TRUE(isRingVisible());
    ASSERT_TRUE(isFocused(*gui, "e"));

    const std::vector<std::pair<math::Vec2, const char*>> leans{
        {{0.0F, -1.0F}, "b"}, {{0.0F, 1.0F}, "e"}, {{0.0F, 1.0F}, "h"}, {{0.0F, -1.0F}, "e"}, {{-1.0F, 0.0F}, "d"}, {{1.0F, 0.0F}, "e"}, {{1.0F, 0.0F}, "f"},
    };
    for (const auto& [lean, expected] : leans) {
        stick(lean);
        stick({});
        EXPECT_TRUE(isFocused(*gui, expected)) << "The stick leaned to " << lean.x << ", " << lean.y << ".";
    }
}

// A stick held in one direction repeats the moves as often as the directional pad held as long, and a stick that leans past the threshold mostly up moves only up.
TEST_F(FocusTest, RepeatsWithTheStickAsWithTheDirectionalPad) {
    std::string children;
    for (int index = 0; index < 40; ++index) {
        children += std::string(index == 0 ? "" : ", ") + R"({"kind": "button", "id": "b)" + std::to_string(index) + R"(", "text": "B)" + std::to_string(index) + (index == 0 ? R"(", "autofocus": true})" : "\"}");
    }
    auto gui = mount(R"({"kind": "column", "children": [)" + children + "]}");
    // clang-format off
    const auto heldMoves = [&](const input::GamepadState& held) {
        gui->command(getUi().getContext(), "b0", "focus", core::Json::object());
        getFixture().device().setGamepad(0, input::GamepadState{.connected = true});
        frames(4);
        getFixture().device().setGamepad(0, held);
        frames(90);
        getFixture().device().setGamepad(0, input::GamepadState{.connected = true});
        frames(4);
        for (int index = 0; index < 40; ++index) {
            if (isFocused(*gui, "b" + std::to_string(index))) {
                return index;
            }
        }
        return -1;
    };
    // clang-format on
    button(input::GamepadButton::DpadDown);
    ASSERT_TRUE(isRingVisible());

    input::GamepadState pad{.connected = true};
    pad.buttons[static_cast<std::size_t>(input::GamepadButton::DpadDown)] = true;
    const int padMoves = heldMoves(pad);
    input::GamepadState lean{.connected = true};
    lean.axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)] = 0.7F;
    lean.axes[static_cast<std::size_t>(input::GamepadAxis::LeftY)] = 0.8F;
    const int stickMoves = heldMoves(lean);
    EXPECT_GT(padMoves, 2);
    EXPECT_EQ(stickMoves, padMoves);
}

// A game that gives the menus to one player reads that gamepad alone in its default map, so the focus follows that gamepad, and the presses of the other players stay with their own maps.
TEST_F(FocusTest, FollowsTheGamepadThatTheDefaultMapReads) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "a", "text": "A", "autofocus": true}, {"kind": "button", "id": "b", "text": "B"}, {"kind": "button", "id": "c", "text": "C"}
    ]})");
    // clang-format on
    getEngine().getService<input::ActionMaps>().getDefault()->define({.name = "jump", .type = input::ActionMap::Action::Type::Button, .bindings = {input::ActionMap::Binding{.source = input::ActionMap::Binding::Source::GamepadButton, .gamepadButton = input::GamepadButton::South}}});
    getEngine().getService<input::ActionMaps>().getDefault()->setDevices({.gamepads = input::ActionMap::Devices::Gamepads::One, .gamepad = 2});
    const std::shared_ptr<input::ActionMap> first = getEngine().getService<input::ActionMaps>().create({.gamepads = input::ActionMap::Devices::Gamepads::One, .gamepad = 0});
    first->define(*getEngine().getService<input::ActionMaps>().getDefault()->findAction("jump"));
    // clang-format off
    const auto press = [&](std::size_t index, input::GamepadButton pressed) {
        input::GamepadState state{.connected = true};
        state.buttons[static_cast<std::size_t>(pressed)] = true;
        getFixture().device().setGamepad(index, state);
        frames();
    };
    const auto release = [&](std::size_t index) {
        getFixture().device().setGamepad(index, input::GamepadState{.connected = true});
        frames();
    };
    // clang-format on
    for (const std::size_t index : {0U, 1U, 2U, 3U}) {
        release(index);
    }

    press(2, input::GamepadButton::DpadDown);
    release(2);
    ASSERT_TRUE(isRingVisible());
    for (const std::size_t index : {0U, 1U, 3U}) {
        press(index, input::GamepadButton::DpadDown);
        release(index);
        EXPECT_TRUE(isFocused(*gui, "a")) << "The gamepad " << index << " moved the focus.";
    }

    press(2, input::GamepadButton::DpadDown);
    release(2);
    EXPECT_TRUE(isFocused(*gui, "b"));

    // The south button of the first player reaches the map of that player while a control has the focus, since the UI does not hear that gamepad.
    press(0, input::GamepadButton::South);
    EXPECT_TRUE(first->isDown("jump"));
    EXPECT_FALSE(getEngine().getService<input::ActionMaps>().getDefault()->isDown("jump"));
    EXPECT_TRUE(isFocused(*gui, "b"));
    release(0);

    press(2, input::GamepadButton::South);
    EXPECT_FALSE(getEngine().getService<input::ActionMaps>().getDefault()->isDown("jump"));
    release(2);
}

// A person who presses quickly while frames come late moves the focus and presses the control once for each press.
TEST_F(FocusTest, AnswersEveryPressOfAGamepadBetweenTwoFrames) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "a", "text": "A", "autofocus": true}, {"kind": "button", "id": "b", "text": "B"},
        {"kind": "button", "id": "c", "text": "C"}, {"kind": "button", "id": "d", "text": "D"}
    ]})");
    input::GamepadState state{.connected = true};
    const auto press = [&](input::GamepadButton button, bool holds) {
        state.buttons[static_cast<std::size_t>(button)] = holds;
        ++state.presses[static_cast<std::size_t>(button)];
        getFixture().device().setGamepad(0, state);
        frames(1);
    };
    // clang-format on
    getFixture().device().setGamepad(0, state);
    frames();

    // The first press shows the ring around the control with the focus, and the next ones move it.
    press(input::GamepadButton::DpadDown, false);
    frames(1);
    ASSERT_TRUE(isRingVisible());
    EXPECT_TRUE(isFocused(*gui, "a"));
    press(input::GamepadButton::DpadDown, false);
    frames(1);
    EXPECT_TRUE(isFocused(*gui, "b"));
    press(input::GamepadButton::DpadDown, true);
    press(input::GamepadButton::DpadDown, false);
    frames(1);
    EXPECT_TRUE(isFocused(*gui, "d"));

    clearEvents();
    press(input::GamepadButton::South, true);
    press(input::GamepadButton::South, true);
    press(input::GamepadButton::South, false);
    frames(1);
    EXPECT_EQ(countEvents("d:click"), 3U);
}

TEST_F(FocusTest, StopsNavigatingWithAKeyHeldWhenTheWindowLostTheFocus) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "a", "text": "A", "autofocus": true}, {"kind": "button", "id": "b", "text": "B"},
        {"kind": "button", "id": "c", "text": "C"}, {"kind": "button", "id": "d", "text": "D"}
    ]})");
    // clang-format on
    key(input::Key::Down);
    ASSERT_TRUE(isRingVisible());

    // An app that is inactive already hears a key of a window without the focus, whose release goes to the window that takes the focus, so the key must not keep moving the focus.
    getEngine().handleEvent({.type = platform::Event::Type::FocusLost});
    getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Down});
    frames();
    ASSERT_TRUE(isFocused(*gui, "b"));
    getEngine().handleEvent({.type = platform::Event::Type::FocusLost});
    frames(120);
    EXPECT_FALSE(getEngine().getService<input::Input>().isKeyDown(input::Key::Down));
    EXPECT_TRUE(isFocused(*gui, "b"));
}

TEST_F(FocusTest, FollowsExplicitNeighborsAndWrapsAround) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "a", "text": "A", "autofocus": true, "focusDown": "c"},
        {"kind": "button", "id": "b", "text": "B"},
        {"kind": "button", "id": "c", "text": "C", "focusDown": "c"},
        {"kind": "row", "focusWrap": "horizontal", "children": [{"kind": "button", "id": "x", "text": "X"}, {"kind": "button", "id": "y", "text": "Y"}, {"kind": "button", "id": "z", "text": "Z"}]}
    ]})");
    // clang-format on
    key(input::Key::Down);
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "c"));

    // A node that names itself keeps the focus in that direction.
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "c"));

    gui->command(getUi().getContext(), "z", "focus", core::Json::object());
    frames(2);
    key(input::Key::Right);
    EXPECT_TRUE(isFocused(*gui, "x"));
    key(input::Key::Left);
    EXPECT_TRUE(isFocused(*gui, "z"));
    key(input::Key::Up);
    EXPECT_TRUE(isFocused(*gui, "c"));
}

TEST_F(FocusTest, KeepsTheFocusInsideScopesAndSendsThemCancel) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "screen", "padding": 20, "children": [
        {"kind": "column", "id": "menu", "focusScope": true, "children": [{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "second", "text": "Second"}]},
        {"kind": "button", "id": "outside", "text": "Outside"}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "first", "focus", core::Json::object());
    frames(2);
    key(input::Key::Down);
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "second"));
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "second"));

    key(input::Key::Escape);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"first:focus", "first:blur", "second:focus", "menu:cancel"}));

    // Navigation never enters a scope from outside, and cancel outside every scope goes to the root.
    gui->command(getUi().getContext(), "outside", "focus", core::Json::object());
    frames(2);
    key(input::Key::Up);
    EXPECT_TRUE(isFocused(*gui, "outside"));
    frames(2);
    clearEvents();
    button(input::GamepadButton::East);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"screen:cancel"}));
}

// GUIs that share the focus form one navigation space, such as the page of an app and a player bar mounted on its own, while any other GUI keeps the focus inside it.
TEST_F(FocusTest, MovesBetweenGuisThatShareTheFocus) {
    auto page = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "button", "id": "play", "text": "Play", "autofocus": true}]})");
    auto bar = mount(R"({"kind": "row", "anchor": "stretchBottom", "height": 100, "children": [{"kind": "button", "id": "pause", "text": "Pause"}]})", Placement::Screen, 1);
    key(input::Key::Down);
    key(input::Key::Down);
    ASSERT_TRUE(isFocused(*page, "play"));

    page->setSharedFocus(true);
    bar->setSharedFocus(true);
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*bar, "pause"));
    key(input::Key::Up);
    EXPECT_TRUE(isFocused(*page, "play"));
    key(input::Key::Tab);
    EXPECT_TRUE(isFocused(*bar, "pause"));
}

// A list under a page that opened over it gives the focus back to its row once it shows again, also when something else covered the page before both left.
TEST_F(FocusTest, GivesTheFocusBackToAGuiUnderSeveralOthers) {
    auto list = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "second", "text": "Second"}]})");
    list->command(getUi().getContext(), "second", "focus", core::Json::object());
    frames(2);
    button(input::GamepadButton::DpadDown);
    ASSERT_TRUE(isFocused(*list, "second"));

    auto page = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "text": "Play", "autofocus": true}]})");
    list->setVisible(false);
    frames(2);
    ASSERT_TRUE(isFocused(*page, "play"));

    page->setVisible(false);
    frames(2);
    getUi().unmount(*page);
    list->setVisible(true);
    frames(2);
    EXPECT_TRUE(isFocused(*list, "second"));
}

// A page that starts to edit a field as it opens leaves the control under it as every other page does, so the directions go on there once the page closes.
TEST_F(FocusTest, GivesTheFocusBackToAGuiUnderAPageThatOpenedOnATextField) {
    auto list = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "second", "text": "Second"}]})");
    list->command(getUi().getContext(), "first", "focus", core::Json::object());
    frames(2);
    button(input::GamepadButton::DpadUp);
    ASSERT_TRUE(isFocused(*list, "first"));

    for (const char* kind : {"textField", "textArea", "codeEditor", "numberField"}) {
        SCOPED_TRACE(kind);
        auto page = mount(std::string(R"({"kind": "column", "children": [{"kind": "button", "id": "back", "text": "Back"}, {"kind": ")") + kind + R"(", "id": "field"}]})");
        page->command(getUi().getContext(), "field", "focus", core::Json::object());
        list->setVisible(false);
        frames(2);
        ASSERT_TRUE(isFocused(*page, "field"));

        getUi().unmount(*page);
        list->setVisible(true);
        frames(2);
        EXPECT_TRUE(isFocused(*list, "first"));
    }

    button(input::GamepadButton::DpadDown);
    EXPECT_TRUE(isFocused(*list, "second"));
}

// The press of accept that opens another page holds nothing once the page with its button left, so the directions move on the new page also while the button of the device stays down.
TEST_F(FocusTest, MovesOnThePageThatAHeldAcceptOpened) {
    auto list = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "open", "text": "Open", "autofocus": true}]})");
    frames(2);
    getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Enter});
    frames(2);
    ASSERT_EQ(countEvents("open:click"), 1U);

    list->setVisible(false);
    auto page = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "first", "text": "First", "autofocus": true}, {"kind": "button", "id": "second", "text": "Second"}]})");
    frames(2);
    ASSERT_TRUE(isFocused(*page, "first"));
    button(input::GamepadButton::DpadDown);
    EXPECT_TRUE(isFocused(*page, "second"));
    EXPECT_EQ(countEvents("first:click"), 0U);

    getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::Enter});
    frames();
    button(input::GamepadButton::DpadUp);
    EXPECT_TRUE(isFocused(*page, "first"));
}

// A page that shows again while the sheet over it still slides away takes the focus back once the sheet left.
TEST_F(FocusTest, GivesTheFocusBackOnceASheetThatLeavesStopsDrawing) {
    auto page = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "second", "text": "Second"}]})");
    page->command(getUi().getContext(), "second", "focus", core::Json::object());
    frames(2);
    button(input::GamepadButton::DpadDown);
    ASSERT_TRUE(isFocused(*page, "second"));

    page->setVisible(false);
    frames(2);
    auto sheet = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "close", "text": "Close", "autofocus": true}]})", Placement::Screen, 1);
    frames(2);
    page->setVisible(true);
    frames(2);
    ASSERT_TRUE(isFocused(*sheet, "close"));

    getUi().unmount(*sheet);
    frames(2);
    EXPECT_TRUE(isFocused(*page, "second"));
}

// A panel that closes with the focus leaves a player who navigates a way on: the next direction reaches the nearest control of the GUIs that share the focus with it.
TEST_F(FocusTest, GoesOnFromAPanelThatClosedAmongTheGuisThatShareTheFocus) {
    auto dock = mount(R"({"kind": "row", "anchor": "stretchBottom", "height": 100, "children": [{"kind": "button", "id": "home", "text": "Home"}, {"kind": "button", "id": "music", "text": "Music"}]})", Placement::Screen, 1);
    auto panel = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "button", "id": "play", "text": "Play", "autofocus": true}]})");
    dock->setSharedFocus(true);
    panel->setSharedFocus(true);
    button(input::GamepadButton::DpadUp);
    ASSERT_TRUE(isFocused(*panel, "play"));

    getUi().unmount(*panel);
    frames(2);
    EXPECT_EQ(getUi().getFocus().getFocusedGui(), nullptr);
    button(input::GamepadButton::DpadDown);
    EXPECT_TRUE(isFocused(*dock, "home"));
}

// A GUI that went away with the focus is never read again, since the focus keeps with each node whether its GUI shares the focus.
TEST_F(FocusTest, ForgetsAGuiThatWentAwayWithTheFocus) {
    auto first = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "a", "text": "A", "autofocus": true}]})");
    ASSERT_TRUE(isFocused(*first, "a"));
    getUi().unmount(*first);
    first.reset();

    auto second = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "b", "text": "B", "autofocus": true}]})");
    frames();
    EXPECT_TRUE(isFocused(*second, "b"));
    EXPECT_EQ(getUi().getFocus().getFocusedGui(), second.get());
}

// A button that its own press disables hands the focus to the control nearest to it, since no direction of a gamepad starts from nothing, while a player of the mouse, who never navigated, only loses it.
TEST_F(FocusTest, MovesTheFocusOfAControlThatGoesAwayToTheNearestOne) {
    auto gui = mount(R"({"kind": "column", "id": "rows", "children": [{"kind": "button", "id": "far", "text": "Far"}, {"kind": "button", "id": "near", "text": "Near"}, {"kind": "button", "id": "buy", "text": "Buy", "autofocus": true}]})");
    button(input::GamepadButton::DpadDown);
    ASSERT_TRUE(isFocused(*gui, "buy"));
    gui->set("buy", {{"enabled", false}});
    frames(2);
    EXPECT_TRUE(isFocused(*gui, "near"));
    button(input::GamepadButton::DpadUp);
    EXPECT_TRUE(isFocused(*gui, "far"));

    // The control that a menu opened from may go away under the menu, which then closes without a control to go back to.
    gui->replaceChildren("rows", core::Json::parse(R"([{"kind": "menuButton", "id": "more", "text": "More", "items": [{"id": "about", "text": "About"}]}, {"kind": "button", "id": "near", "text": "Near"}])"));
    gui->command(getUi().getContext(), "more", "focus", core::Json::object());
    frames(2);
    button(input::GamepadButton::South);
    frames(2);
    gui->set("more", {{"enabled", false}});
    frames(3);
    EXPECT_TRUE(isFocused(*gui, "near"));

    click(*gui, "near");
    ASSERT_FALSE(isRingVisible());
    gui->set("near", {{"visible", false}});
    frames(2);
    EXPECT_EQ(getUi().getFocus().getFocusedGui(), nullptr);
}

// A presentation whose screen asks for no focus gives its first control to a player who navigates, so a gamepad or a remote never faces a screen it cannot use, and a control with autofocus takes it even when it appears later.
TEST_F(FocusTest, GivesTheFirstControlOfAScreenThatComesToAPlayerWhoNavigates) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "open", "text": "Open", "autofocus": true}]})");
    std::vector<std::string> log;
    const std::string body = R"({"kind": "column", "id": "body", "children": [{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "second", "text": "Second"}]})";
    const auto clicked = std::make_shared<test::RecordingScreen>(getUi(), "clicked", log, body);
    const std::shared_ptr<Presentation> pointed = getUi().getNavigation().present(clicked, {});
    frames(40);
    EXPECT_EQ(getUi().getFocus().getFocusedGui(), nullptr);
    button(input::GamepadButton::DpadDown);
    EXPECT_TRUE(isFocused(*clicked->getGui(), "first"));
    pointed->dismiss();
    frames(40);
    const auto screen = std::make_shared<test::RecordingScreen>(getUi(), "screen", log, body);
    const std::shared_ptr<Presentation> sheet = getUi().getNavigation().present(screen, {});
    frames(40);
    EXPECT_TRUE(isFocused(*screen->getGui(), "first"));

    screen->getGui()->replaceChildren("body", core::Json::parse(R"([{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "late", "text": "Late", "autofocus": true}])"));
    frames(2);
    EXPECT_TRUE(isFocused(*screen->getGui(), "late"));
    sheet->dismiss();
    frames(40);
    EXPECT_TRUE(isFocused(*gui, "open"));
}

// A list that loads again shows other controls than the one that had the focus, so nothing holds it any more and a direction takes it back at the control nearest to where it was, unless the app took it away.
TEST_F(FocusTest, TakesALostFocusBackWithADirection) {
    auto menu = mount(R"({"kind": "column", "id": "list", "children": [{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "second", "text": "Second"}]})");
    menu->command(getUi().getContext(), "second", "focus", core::Json::object());
    frames(2);
    button(input::GamepadButton::DpadDown);
    ASSERT_TRUE(isFocused(*menu, "second"));

    menu->replaceChildren("list", core::Json::parse(R"([{"kind": "label", "text": "Loading"}])"));
    frames(2);
    ASSERT_EQ(getUi().getFocus().getFocusedGui(), nullptr);
    menu->replaceChildren("list", core::Json::parse(R"([{"kind": "button", "id": "third", "text": "Third"}, {"kind": "button", "id": "fourth", "text": "Fourth"}])"));
    frames(2);
    ASSERT_EQ(getUi().getFocus().getFocusedGui(), nullptr);
    EXPECT_TRUE(getUi().getFocus().answersDirections());
    button(input::GamepadButton::DpadUp);
    EXPECT_TRUE(isFocused(*menu, "fourth"));

    getUi().clearFocus();
    frames(2);
    EXPECT_FALSE(getUi().getFocus().answersDirections());
    button(input::GamepadButton::DpadUp);
    EXPECT_EQ(getUi().getFocus().getFocusedGui(), nullptr);
}

// A page over the menu asks for the focus on a button that waits disabled for its data. The page gives the player its nearest control until the button is enabled, and the menu gets its focus back once the page is gone, whether the button came or not.
TEST_F(FocusTest, KeepsTheFocusWhileTheControlThatWasAskedForWaitsDisabled) {
    for (const bool comes : {false, true}) {
        auto menu = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "second", "text": "Second"}]})");
        menu->command(getUi().getContext(), "second", "focus", core::Json::object());
        frames(2);
        button(input::GamepadButton::DpadDown);
        ASSERT_TRUE(isFocused(*menu, "second"));

        auto page = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "back", "text": "Back"}, {"kind": "button", "id": "run", "text": "Running", "enabled": false}]})", Placement::Screen, 1);
        page->command(getUi().getContext(), "run", "focus", core::Json::object());
        frames(1);
        EXPECT_TRUE(isFocused(*menu, "second")) << "A control that takes no focus leaves it where it was.";
        menu->setVisible(false);
        frames(2);
        EXPECT_TRUE(isFocused(*page, "back"));
        if (comes) {
            page->set("run", {{"enabled", true}});
            frames(2);
            EXPECT_TRUE(isFocused(*page, "run"));
        }

        getUi().unmount(*page);
        menu->setVisible(true);
        frames(2);
        EXPECT_TRUE(isFocused(*menu, "second")) << comes;
        getUi().unmount(*menu);
        frames(1);
    }
}

// A game without a play area reads the directions itself, so the HUD that never had the focus leaves them alone once the menu over it closed.
TEST_F(FocusTest, LeavesTheDirectionsToTheGameUnderAHudThatNeverHadTheFocus) {
    auto hud = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "bag", "text": "Bag"}]})");
    auto pause = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "resume", "text": "Resume", "autofocus": true}]})", Placement::Screen, 1);
    frames(2);
    button(input::GamepadButton::DpadDown);
    ASSERT_TRUE(isFocused(*pause, "resume"));

    getUi().unmount(*pause);
    frames(2);
    EXPECT_FALSE(getUi().getFocus().answersDirections());
    button(input::GamepadButton::DpadDown);
    EXPECT_FALSE(isFocused(*hud, "bag"));
}

// A keyboard alone enters a GUI that focuses nothing by itself, as a screen reader user does, with Tab at its first control.
TEST_F(FocusTest, TabsIntoAGuiThatFocusesNothing) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "text": "Settings"}, {"kind": "button", "id": "play", "text": "Play"}, {"kind": "button", "id": "quit", "text": "Quit"}]})");
    frames(2);
    EXPECT_EQ(getUi().getFocus().getFocusedGui(), nullptr);
    key(input::Key::Tab);
    EXPECT_TRUE(isFocused(*gui, "play"));
    key(input::Key::Tab);
    EXPECT_TRUE(isFocused(*gui, "quit"));
}

// A node that only screen readers, presses and code reach stays out of the directions and Tab, which move on from it once it has the focus.
TEST_F(FocusTest, LeavesNodesForScreenReadersOutOfTheNavigation) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "button", "id": "first", "text": "First", "autofocus": true},
        {"kind": "button", "id": "note", "text": "Note", "focusMode": "accessibility"},
        {"kind": "button", "id": "last", "text": "Last"}
    ]})");
    // clang-format on
    ASSERT_TRUE(isFocused(*gui, "first"));
    key(input::Key::Down);
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "last"));
    key(input::Key::Tab);
    EXPECT_TRUE(isFocused(*gui, "first"));

    click(*gui, "note");
    ASSERT_TRUE(isFocused(*gui, "note"));
    key(input::Key::Tab);
    EXPECT_TRUE(isFocused(*gui, "last"));
    EXPECT_THROW(gui->set("note", {{"focusMode", "never"}}), std::invalid_argument);
}

// Tab in the frame after the GUI with the focus went away finds nothing of that GUI to move to and leaves the focus alone.
TEST_F(FocusTest, TabsNowhereAfterTheGuiWithTheFocusWentAway) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "a", "text": "A", "autofocus": true}, {"kind": "button", "id": "b", "text": "B"}]})");
    key(input::Key::Tab);
    ASSERT_TRUE(isFocused(*gui, "b"));
    getUi().unmount(*gui);
    gui.reset();
    key(input::Key::Tab);
    EXPECT_EQ(getUi().getFocus().getFocusedGui(), nullptr);
}

// Focusable nodes whose names are longer than a short string and a field that edits a long text draw their frames without allocating once they settled.
TEST_F(FocusTest, FocusesLongNamesAndEditsLongTextsWithoutAllocating) {
    // clang-format off
    const auto measure = [this] {
        frames(5);
        const test::AllocationTracker tracker;
        frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t empty = measure();
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "the-button-with-a-name-longer-than-a-short-string", "text": "Play", "focusDown": "the-field-with-a-name-longer-than-a-short-string"},
        {"kind": "textField", "id": "the-field-with-a-name-longer-than-a-short-string", "value": "A typed text that is longer than a short string"}
    ]})");
    // clang-format on
    click(*gui, "the-field-with-a-name-longer-than-a-short-string");
    ASSERT_TRUE(isFocused(*gui, "the-field-with-a-name-longer-than-a-short-string"));
    frames(30);
    EXPECT_EQ(measure(), empty);
}

TEST_F(FocusTest, SendsCancelToTheTopmostGuiWithoutFocus) {
    mount(R"({"kind": "column", "id": "hud", "children": [{"kind": "label", "text": "HUD"}]})");
    mount(R"({"kind": "column", "id": "pause", "children": [{"kind": "label", "text": "Paused"}]})", Placement::Screen, 1);
    key(input::Key::Escape);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"pause:cancel"}));
}

// The focus goes into an alert, starting on its preferred action, and back to the control that had it once the alert left.
TEST_F(FocusTest, RestoresTheFocusWhenAnAlertLeaves) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "button", "id": "quit", "text": "Quit", "autofocus": true}, {"kind": "button", "id": "stay", "text": "Stay"}]})");
    key(input::Key::Down);
    ASSERT_TRUE(isFocused(*gui, "quit"));
    ASSERT_TRUE(isRingVisible());

    const std::shared_ptr<Presentation> alert = getUi().getNavigation().presentAlert({.title = "Quit?", .actions = {{.id = "no", .text = "No", .role = Navigation::Alert::Role::Cancel}, {.id = "yes", .text = "Yes"}}});
    frames(20);
    EXPECT_TRUE(getEngine().isBackCaptured());
    key(input::Key::Left);
    key(input::Key::Enter);

    // The focus goes back once the alert faded out and left.
    frames(20);
    EXPECT_EQ(alert->getResult(), "no");
    EXPECT_TRUE(isFocused(*gui, "quit"));
    EXPECT_FALSE(getEngine().isBackCaptured());
}

// An alert whose only answer besides cancel destroys something starts the focus on cancel, so an accept pressed without reading keeps what the alert asks about.
TEST_F(FocusTest, StartsTheFocusOfAnAlertAwayFromItsDestructiveAction) {
    mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "button", "id": "remove", "text": "Remove", "autofocus": true}]})");
    key(input::Key::Down);

    const std::shared_ptr<Presentation> alert = getUi().getNavigation().presentAlert({.title = "Remove?", .actions = {{.id = "cancel", .text = "Cancel", .role = Navigation::Alert::Role::Cancel}, {.id = "remove", .text = "Remove", .role = Navigation::Alert::Role::Destructive}}});
    frames(20);
    key(input::Key::Enter);

    frames(20);
    EXPECT_EQ(alert->getResult(), "cancel");
}

// A popover opens with the focus on the control inside it that asks for it, and the back takes it away and gives the focus back to the control it points at.
TEST_F(FocusTest, OpensPopoversWithTheFocusInsideAndTheBackClosesThem) {
    auto gui = mount(R"({"kind": "column", "id": "screen", "padding": 20, "children": [{"kind": "button", "id": "help", "text": "Help", "autofocus": true}]})");
    std::vector<std::string> log;
    const auto inside = std::make_shared<test::RecordingScreen>(getUi(), "inside", log, R"({"kind": "column", "children": [{"kind": "button", "id": "inner", "text": "Inner", "autofocus": true}, {"kind": "button", "id": "more", "text": "More"}]})");
    key(input::Key::Enter);
    const std::shared_ptr<Presentation> popover = getUi().getNavigation().present(inside, {.style = std::string(Presentation::kPopover), .anchor = Region{.gui = gui, .node = "help"}});
    frames(20);
    EXPECT_TRUE(isFocused(*inside->getGui(), "inner"));
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*inside->getGui(), "more"));

    key(input::Key::Escape);
    frames(20);
    EXPECT_TRUE(popover->isDismissed());
    EXPECT_TRUE(isFocused(*gui, "help"));
}

TEST_F(FocusTest, ScrollsTheFocusedControlIntoView) {
    std::string buttons;
    for (int index = 0; index < 12; ++index) {
        buttons += (index > 0 ? ", " : "") + std::string(R"({"kind": "button", "id": "b)") + std::to_string(index) + R"(", "text": "Item"})";
    }

    auto gui = mount(R"({"kind": "scroll", "id": "list", "height": 300, "width": 400, "align": "start", "children": [{"kind": "column", "children": [)" + buttons + R"(]}]})");
    gui->command(getUi().getContext(), "b0", "focus", core::Json::object());
    frames(2);
    key(input::Key::Down);

    for (int index = 0; index < 9; ++index) {
        key(input::Key::Down);
    }

    frames(2);
    ASSERT_TRUE(isFocused(*gui, "b9"));
    const math::Rect2D list = getBounds(*gui, "list");
    const math::Rect2D focused = getBounds(*gui, "b9");
    const float fade = getMetric(Theme::Metric::ScrollFade);
    EXPECT_GE(focused.y, list.y + fade - 0.5F);
    EXPECT_LE(focused.getBottom(), list.getBottom() - fade + 0.5F);

    for (int index = 0; index < 8; ++index) {
        key(input::Key::Up);
    }

    frames(2);
    ASSERT_TRUE(isFocused(*gui, "b1"));
    EXPECT_GE(getBounds(*gui, "b1").y, list.y + fade - 0.5F);

    // The first and the last control rest at the ends, where nothing fades.
    key(input::Key::Up);
    frames(2);
    EXPECT_NEAR(getBounds(*gui, "b0").y, list.y, 0.5F);
}

// A press of a remote that lasts a little long moves the focus once, and one that stays down moves on after 0.4 seconds and then every 0.05, while a key moves it with each repeat of the system alone.
TEST_F(FocusTest, RepeatsAHeldDirectionAsTheSystemDoes) {
    std::string buttons;
    for (int index = 0; index < 40; ++index) {
        buttons += (index > 0 ? ", " : "") + std::string(R"({"kind": "button", "id": "b)") + std::to_string(index) + R"(", "text": "Item"})";
    }

    auto gui = mount(R"({"kind": "scroll", "id": "list", "height": 300, "width": 400, "align": "start", "children": [{"kind": "column", "children": [)" + buttons + R"(]}]})");
    gui->command(getUi().getContext(), "b0", "focus", core::Json::object());
    frames(2);
    key(input::Key::Down);
    gui->command(getUi().getContext(), "b0", "focus", core::Json::object());
    frames(2);

    // The frames last a sixtieth of a second.
    input::GamepadState held{.connected = true};
    held.buttons[static_cast<std::size_t>(input::GamepadButton::DpadDown)] = true;
    getFixture().device().setGamepad(0, held);
    frames(22);
    EXPECT_TRUE(isFocused(*gui, "b1"));
    frames(4);
    EXPECT_TRUE(isFocused(*gui, "b2"));
    frames(30);
    EXPECT_TRUE(isFocused(*gui, "b12"));
    getFixture().device().setGamepad(0, input::GamepadState{.connected = true});
    frames();

    gui->command(getUi().getContext(), "b0", "focus", core::Json::object());
    frames(2);
    getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Down});
    frames(60);
    EXPECT_TRUE(isFocused(*gui, "b1"));
    platform::Event repeat{.type = platform::Event::Type::KeyDown, .key = input::Key::Down};
    repeat.repeat = true;
    getEngine().handleEvent(repeat);
    frames();
    EXPECT_TRUE(isFocused(*gui, "b2"));
}

// A bar that comes takes its room from the areas above it, which keep the focused control in view, while one that the player scrolled away stays away.
TEST_F(FocusTest, KeepsTheFocusedControlInViewWhenItsAreaGetsSmaller) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "height": 500, "gap": 0, "align": "start", "children": [
        {"kind": "scroll", "id": "page", "grow": 1, "height": 0, "children": [{"kind": "column", "gap": 0, "children": [
            {"kind": "spacer", "height": 350},
            {"kind": "button", "id": "name", "text": "Name", "height": 60},
            {"kind": "spacer", "height": 500}
        ]}]},
        {"kind": "spacer", "id": "bar", "height": 250, "visible": false}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "name", "focus", core::Json::object());
    frames(2);

    // clang-format off
    const auto isInPage = [this, &gui] {
        const math::Rect2D page = getBounds(*gui, "page");
        const math::Rect2D name = getBounds(*gui, "name");
        return name.y >= page.y - 0.5F && name.getBottom() <= page.getBottom() + 0.5F;
    };
    // clang-format on
    ASSERT_TRUE(isInPage());

    gui->set("bar", {{"visible", true}});
    frames(4);
    ASSERT_NEAR(getBounds(*gui, "page").height, 250.0F, 0.5F);
    EXPECT_TRUE(isInPage());

    gui->set("bar", {{"visible", false}});
    frames(4);
    wheel(getBounds(*gui, "page").getCenter(), -100.0F);
    frames(120);
    ASSERT_FALSE(isInPage());
    gui->set("bar", {{"visible", true}});
    frames(4);
    EXPECT_FALSE(isInPage());
    EXPECT_TRUE(isFocused(*gui, "name"));
}

// A page of text has no control to move to, so the area takes the focus itself, the directions read it by half of its height, and past its ends they move on.
TEST_F(FocusTest, ReadsAnAreaWithoutControlsWithTheDirections) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 0, "children": [
        {"kind": "button", "id": "top", "text": "Top"},
        {"kind": "scroll", "id": "text", "height": 300, "children": [{"kind": "spacer", "id": "words", "height": 700}]},
        {"kind": "button", "id": "bottom", "text": "Bottom"}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "top", "focus", core::Json::object());
    frames(2);
    button(input::GamepadButton::DpadDown);
    ASSERT_EQ(pressUntilFocused(*gui, "text", input::GamepadButton::DpadDown), 1);

    const float start = getBounds(*gui, "words").y;
    button(input::GamepadButton::DpadDown);
    frames(60);
    EXPECT_TRUE(isFocused(*gui, "text"));
    EXPECT_NEAR(getBounds(*gui, "words").y, start - 150.0F, 1.0F);

    EXPECT_EQ(pressUntilFocused(*gui, "bottom", input::GamepadButton::DpadDown), 3);
    EXPECT_NEAR(getBounds(*gui, "words").getBottom(), getBounds(*gui, "text").getBottom(), 1.0F);

    EXPECT_EQ(pressUntilFocused(*gui, "text", input::GamepadButton::DpadUp), 1);
    EXPECT_EQ(pressUntilFocused(*gui, "top", input::GamepadButton::DpadUp), 4);
    EXPECT_NEAR(getBounds(*gui, "words").y, start, 1.0F);

    // An area that the app keeps out of the navigation is no stop.
    gui->set("text", {{"focusable", false}});
    frames(2);
    EXPECT_EQ(pressUntilFocused(*gui, "bottom", input::GamepadButton::DpadDown), 1);
}

// The text above, between and below the controls of an area shows in every press on the way, and only the end of the content lets the focus leave the area.
TEST_F(FocusTest, ReadsTheTextAroundTheControlsOfAnAreaOnTheWay) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 0, "children": [
        {"kind": "button", "id": "before", "text": "Before"},
        {"kind": "scroll", "id": "area", "height": 300, "children": [{"kind": "column", "gap": 0, "children": [
            {"kind": "spacer", "id": "words", "height": 880},
            {"kind": "button", "id": "first", "text": "First", "height": 50},
            {"kind": "spacer", "height": 880},
            {"kind": "button", "id": "second", "text": "Second", "height": 50},
            {"kind": "spacer", "id": "last", "height": 580}
        ]}]},
        {"kind": "button", "id": "after", "text": "After"}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "before", "focus", core::Json::object());
    frames(2);
    button(input::GamepadButton::DpadDown);
    const float start = getBounds(*gui, "words").y;

    // A control up to half a view past what shows takes the focus and comes into view.
    button(input::GamepadButton::DpadDown);
    frames(60);
    EXPECT_NEAR(getBounds(*gui, "words").y, start - 150.0F, 1.0F);
    EXPECT_EQ(pressUntilFocused(*gui, "first", input::GamepadButton::DpadDown), 3);
    EXPECT_EQ(pressUntilFocused(*gui, "second", input::GamepadButton::DpadDown), 6);
    EXPECT_EQ(pressUntilFocused(*gui, "after", input::GamepadButton::DpadDown), 5);
    EXPECT_NEAR(getBounds(*gui, "last").getBottom(), getBounds(*gui, "area").getBottom(), 1.0F);

    // A turn on the way brings the control back that the directions scrolled away.
    EXPECT_GT(pressUntilFocused(*gui, "second", input::GamepadButton::DpadUp), 1);
    for (int press = 0; press < 3; ++press) {
        button(input::GamepadButton::DpadUp);
        frames(60);
    }

    EXPECT_TRUE(isFocused(*gui, "second"));
    EXPECT_FALSE(getBounds(*gui, "area").intersects(getBounds(*gui, "second")));
    for (int press = 0; press < 2; ++press) {
        button(input::GamepadButton::DpadDown);
        frames(60);
    }

    EXPECT_TRUE(isFocused(*gui, "second"));
    EXPECT_TRUE(getBounds(*gui, "area").intersects(getBounds(*gui, "second")));
}

// The toggle at the end of a row lies to the side of a button at the start of the page, while the slider under it spans the row.
TEST_F(FocusTest, StopsAtEveryRowOfSettingsOnTheWayDown) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "width": 800, "children": [
        {"kind": "button", "id": "top", "text": "Top", "align": "start", "autofocus": true},
        {"kind": "settingsRow", "label": "Subtitles", "children": [{"kind": "toggle", "id": "subtitles"}]},
        {"kind": "settingsRow", "label": "Volume", "children": [{"kind": "slider", "id": "volume"}]}
    ]})");
    // clang-format on
    button(input::GamepadButton::DpadDown);
    button(input::GamepadButton::DpadDown);
    EXPECT_TRUE(isFocused(*gui, "subtitles"));
    button(input::GamepadButton::DpadDown);
    EXPECT_TRUE(isFocused(*gui, "volume"));
}

// The row that an area hides lies under the control after the area, which is nearer on the screen and still waits until the last row had the focus.
TEST_F(FocusTest, ReachesTheHiddenRowsOfAnAreaBeforeTheControlAfterIt) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 0, "children": [
        {"kind": "scroll", "id": "area", "height": 150, "children": [{"kind": "column", "gap": 30, "children": [
            {"kind": "button", "id": "one", "text": "One", "height": 60, "autofocus": true},
            {"kind": "button", "id": "two", "text": "Two", "height": 60},
            {"kind": "button", "id": "three", "text": "Three", "height": 60}
        ]}]},
        {"kind": "button", "id": "after", "text": "After"}
    ]})");
    // clang-format on
    button(input::GamepadButton::DpadDown);
    for (const std::string expected : {"two", "three", "after"}) {
        button(input::GamepadButton::DpadDown);
        frames(60);
        EXPECT_TRUE(isFocused(*gui, expected)) << expected;
    }
}

// A gamepad has no keys to leave a field with, so up and down take the focus on and keep the text, while the arrow keys stay with the field.
TEST_F(FocusTest, LeavesAFieldOfOneLineWithTheDirectionsOfAGamepad) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "textField", "id": "name"},
        {"kind": "button", "id": "save", "text": "Save"}
    ]})");
    // clang-format on
    click(*gui, "name");
    type(U"Ana");
    key(input::Key::Down);
    ASSERT_TRUE(getUi().getFocus().isEditing());

    button(input::GamepadButton::DpadDown);
    frames(2);
    EXPECT_FALSE(getUi().getFocus().isEditing());
    EXPECT_TRUE(isFocused(*gui, "save"));
    EXPECT_EQ(gui->getProperties("name")->at("value"), "Ana");
}

TEST_F(FocusTest, MovesSlidersWithLeftAndRight) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "slider", "id": "volume", "value": 0.5, "step": 0.1, "autofocus": true},
        {"kind": "button", "id": "done", "text": "Done"}
    ]})");
    // clang-format on
    key(input::Key::Right);
    key(input::Key::Right);
    EXPECT_NEAR(findLastEvent("change").value.at("value").get<double>(), 0.6, 1e-9);
    key(input::Key::Left);
    key(input::Key::Left);
    EXPECT_NEAR(findLastEvent("change").value.at("value").get<double>(), 0.4, 1e-9);
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "done"));
}

TEST_F(FocusTest, TabsFromFieldToFieldWhileTyping) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "textField", "id": "name"},
        {"kind": "textField", "id": "city"}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "name", "focus", core::Json::object());
    frames(2);
    type(U"ab");
    key(input::Key::Tab);
    frames();
    type(U"cd");
    frames();
    EXPECT_TRUE(isFocused(*gui, "city"));
    EXPECT_EQ(findLastEvent("change").id, "city");
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "cd"}}));
}

// A keyboard that types faster than the frames come, such as a scanner of codes that ends each code with Tab, loses no letter of the field that the Tab leaves.
TEST_F(FocusTest, KeepsTheLettersTypedInTheFrameThatTabLeavesTheField) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "textField", "id": "code"},
        {"kind": "textField", "id": "amount"}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "code", "focus", core::Json::object());
    frames(2);
    for (const char32_t character : std::u32string_view(U"A17")) {
        getFixture().handleEvent({.type = platform::Event::Type::Character, .character = character});
    }

    key(input::Key::Tab);
    frames();
    EXPECT_TRUE(isFocused(*gui, "amount"));
    EXPECT_EQ(findLastEvent("change").id, "code");
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "A17"}}));
}

TEST_F(FocusTest, TakesAcceptFromTheActionMapWhenTheAppRemapsIt) {
    getEngine().getService<input::ActionMaps>().getDefault()->load(core::Json::parse(R"({"actions": [{"name": "uiAccept", "type": "button", "bindings": ["key:x"]}]})"));
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "text": "Play", "autofocus": true}]})");
    key(input::Key::Enter);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"play:focus"}));
    key(input::Key::X);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"play:focus", "play:click"}));
    EXPECT_TRUE(isFocused(*gui, "play"));
}

TEST_F(FocusTest, ShowsTheRingFromTheStartWithoutAPointerDevice) {
    getFixture().device().setPointerDevice(false);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "text": "Play", "autofocus": true}]})");
    frames();
    EXPECT_TRUE(isFocused(*gui, "play"));
    EXPECT_TRUE(isRingVisible());
}

TEST_F(FocusTest, DrivesCollectionsAndChoicesWithoutAPointer) {
    getFixture().device().setPointerDevice(false);
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "tabs", "id": "tabs", "items": [{"id": "one", "text": "One"}, {"id": "two", "text": "Two"}], "children": [{"kind": "label", "text": "1"}, {"kind": "label", "text": "2"}]},
        {"kind": "list", "id": "list", "items": [{"id": "a", "text": "Alpha"}, {"id": "b", "text": "Beta"}]},
        {"kind": "tree", "id": "tree", "items": [{"id": "root", "text": "Root", "children": [{"id": "leaf", "text": "Leaf"}]}]},
        {"kind": "checkbox", "id": "music", "text": "Music"},
        {"kind": "splitter", "id": "split", "height": 60, "children": [{"kind": "spacer"}, {"kind": "spacer"}]}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "list", "focus", core::Json::object());
    frames(2);
    key(input::Key::Down);
    button(input::GamepadButton::South);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "b");

    // Right opens a tree row and left closes it, while up and down walk the rows.
    key(input::Key::Down);
    key(input::Key::Right);
    EXPECT_EQ(findLastEvent("toggle").value, (core::Json{{"item", "root"}, {"expanded", true}}));
    key(input::Key::Down);
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "leaf");
    key(input::Key::Up);
    key(input::Key::Left);
    EXPECT_EQ(findLastEvent("toggle").value, (core::Json{{"item", "root"}, {"expanded", false}}));

    key(input::Key::Down);
    button(input::GamepadButton::South);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"checked", true}}));
    key(input::Key::Down);
    key(input::Key::Right);
    EXPECT_NEAR(findLastEvent("resize").value.at("sizes").at(0).get<double>(), 0.55, 0.01);

    // The tabs above the list take the focus and switch with accept.
    gui->command(getUi().getContext(), "list", "focus", core::Json::object());
    frames(2);
    key(input::Key::Up);
    key(input::Key::Up);
    key(input::Key::Left);
    key(input::Key::Right);
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("change").value.at("selected"), "two");
    EXPECT_EQ(findLastEvent("change").id, "tabs");
}

TEST_F(FocusTest, SkipsControlsThatCannotTakeTheFocus) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "a", "text": "A", "autofocus": true},
        {"kind": "row", "focusable": false, "children": [{"kind": "button", "id": "pause", "text": "Pause"}]},
        {"kind": "button", "id": "c", "text": "C"}
    ]})");
    // clang-format on
    key(input::Key::Down);
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "c"));

    // A click presses the control without taking the focus, so a key that also plays the game never presses it again.
    click(*gui, "pause");
    EXPECT_EQ(getLastEvent().name, "click");
    EXPECT_TRUE(isFocused(*gui, "c"));
}

// A finger that scrolls an area from a control in it leaves the focus where it was, so the next key still acts there, and a tap on that control takes the focus without the ring of the keyboard.
TEST_F(FocusTest, LeavesTheFocusToAFingerThatScrollsFromAControl) {
    for (const std::string& control : {R"({"kind": "button", "id": "target", "text": "Go", "width": 300, "height": 100})", R"({"kind": "checkbox", "id": "target", "text": "Option", "width": 300, "height": 100})", R"({"kind": "list", "id": "target", "width": 300, "items": [{"id": "a", "text": "A"}]})"}) {
        SCOPED_TRACE(control);
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "home", "text": "Home"}, {"kind": "scroll", "id": "area", "width": 400, "height": 300, "children": [{"kind": "column", "id": "content", "children": [{"kind": "spacer", "height": 150}, )" + control + R"(, {"kind": "spacer", "height": 1500}]}]}]})");
        gui->command(getUi().getContext(), "home", "focus", core::Json::object());
        frames();
        const float top = getBounds(*gui, "content").y;
        const math::Vec2 from = getBounds(*gui, "target").getCenter();
        touch(platform::Event::Type::TouchBegan, 1, from);
        frames();
        EXPECT_TRUE(isFocused(*gui, "home")) << "The finger may still scroll.";
        touch(platform::Event::Type::TouchMoved, 1, from - math::Vec2{0.0F, 60.0F});
        frames(20);
        touch(platform::Event::Type::TouchEnded, 1, from - math::Vec2{0.0F, 60.0F});
        frames(kSettleFrames);
        EXPECT_LT(getBounds(*gui, "content").y, top - 30.0F);
        EXPECT_TRUE(isFocused(*gui, "home"));

        const math::Vec2 place = getBounds(*gui, "target").getCenter();
        touch(platform::Event::Type::TouchBegan, 1, place);
        frames();
        touch(platform::Event::Type::TouchEnded, 1, place);
        frames(2);
        EXPECT_FALSE(isFocused(*gui, "home"));
        EXPECT_EQ(getUi().getFocus().getFocusedGui(), gui.get());
        EXPECT_FALSE(getUi().getFocus().isRingVisible());
        getUi().unmount(*gui);
        frames(2);
    }
}

// A slider holds the finger from its press on, and the mouse and a finger outside an area that scrolls press at once, so each of them gives the focus as it goes down.
TEST_F(FocusTest, TakesTheFocusAtThePressThatNoAreaMayTake) {
    using Type = platform::Event::Type;
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "home", "text": "Home"}, {"kind": "button", "id": "outside", "text": "Outside"}, {"kind": "scroll", "id": "area", "width": 400, "height": 300, "children": [{"kind": "column", "children": [{"kind": "slider", "id": "volume", "width": 300, "value": 0.5}, {"kind": "button", "id": "inside", "text": "Inside"}, {"kind": "spacer", "height": 1500}]}]}]})");
    for (const std::string& id : {"volume", "outside"}) {
        SCOPED_TRACE(id);
        gui->command(getUi().getContext(), "home", "focus", core::Json::object());
        frames();
        const math::Vec2 place = getBounds(*gui, id).getCenter();
        touch(Type::TouchBegan, 1, place);
        frames();
        EXPECT_TRUE(isFocused(*gui, id));
        touch(Type::TouchEnded, 1, place);
        frames(2);
    }

    gui->command(getUi().getContext(), "home", "focus", core::Json::object());
    frames();
    const math::Vec2 place = getBounds(*gui, "inside").getCenter();
    pointer(Type::MouseMove, place);
    frames();
    pointer(Type::MouseDown, place);
    frames();
    EXPECT_TRUE(isFocused(*gui, "inside"));
    pointer(Type::MouseUp, place);
    frames(2);
}

} // namespace haylen::ui
