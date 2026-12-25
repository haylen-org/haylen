#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "core/ErrorScreen.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Version.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

class ErrorScreenTest : public ::testing::Test {
  protected:
    static constexpr std::string_view kBattle = "local function strike(enemy)\n\treturn enemy.health\nend\n\nreturn function()\n\tlocal damage = strike(nil)\n\treturn damage\nend\n";

    // Starts an app whose scene fails on its first update, in the `strike` function on line 2 of `source/scenes/battle.lua`.
    [[nodiscard]] static test::LuaFixture startFailingApp() {
        return test::LuaFixture({{"source/scenes/battle.lua", std::string(kBattle)}, {"source/main.lua", "require('haylen.scene').push({update = require('scenes.battle')})"}});
    }

    static void press(test::LuaFixture& fixture, haylen::input::Key key) {
        haylen::platform::Event event;
        event.type = haylen::platform::Event::Type::KeyDown;
        event.key = key;
        fixture.engine().handleEvent(event);
    }

    // Presses a button of a gamepad, which counts as pressed in the frame it goes down, so each press is one frame down and one frame up. The frames run on the engine itself, so a restart that the press asks for stays for the test to read instead of the player acting on it.
    static void tap(test::LuaFixture& fixture, haylen::input::GamepadButton button) {
        haylen::input::GamepadState state{.connected = true, .name = "Remote"};
        state.buttons[static_cast<std::size_t>(button)] = true;
        fixture.device().setGamepad(0, state);
        fixture.engine().frame(1.0 / 60.0);
        fixture.device().setGamepad(0, {.connected = true, .name = "Remote"});
        fixture.engine().frame(1.0 / 60.0);
    }
};

TEST_F(ErrorScreenTest, ReportsTheWholeErrorAsPlainText) {
    std::vector<std::string> logged;
    test::LogListener listener([&logged](haylen::core::Log::Level, std::string_view line) { logged.emplace_back(line); });
    test::LuaFixture fixture = startFailingApp();
    fixture.frames(1);
    listener.stop();

    ASSERT_NE(fixture.engine().getError(), nullptr);
    const haylen::core::ErrorScreen screen(fixture.engine(), *fixture.engine().getError(), true);
    const std::string& report = screen.getReport();
    EXPECT_TRUE(report.starts_with("The app stopped with an error\nTest App 1.0.0 · headless · Haylen " + std::string(haylen::core::Version::kString) + "\n\nattempt to index")) << report;
    EXPECT_NE(report.find("\nFile \"source/scenes/battle.lua\", line 2\n"), std::string::npos) << report;
    EXPECT_NE(report.find("\n> 2      return enemy.health\n"), std::string::npos) << report;
    EXPECT_NE(report.find("\n  5  return function()\n"), std::string::npos) << report;
    EXPECT_TRUE(report.ends_with("\n\nStack\nsource/scenes/battle.lua:2  upvalue 'strike'\nsource/scenes/battle.lua:6  function <source/scenes/battle.lua:5>")) << report;
    EXPECT_EQ(report.find('\t'), std::string::npos);

    // The log receives the same report once, as the error happens.
    EXPECT_EQ(std::count_if(logged.begin(), logged.end(), [&report](const std::string& line) { return line.find(report) != std::string::npos; }), 1);
}

TEST_F(ErrorScreenTest, CopiesTheReportAndRestartsTheAppFromTheKeyboard) {
    test::LuaFixture fixture = startFailingApp();
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    const std::string report = haylen::core::ErrorScreen(fixture.engine(), *fixture.engine().getError(), true).getReport();

    press(fixture, haylen::input::Key::C);
    EXPECT_EQ(fixture.device().getClipboard(), report);
    EXPECT_FALSE(fixture.engine().isRestartRequested());

    press(fixture, haylen::input::Key::R);
    EXPECT_TRUE(fixture.engine().isRestartRequested());
}

TEST_F(ErrorScreenTest, CopiesAndRestartsWithAGamepadOrATvRemote) {
    test::LuaFixture fixture = startFailingApp();
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    const std::string report = haylen::core::ErrorScreen(fixture.engine(), *fixture.engine().getError(), true).getReport();

    // The focus starts on Restart, and the directional pad moves it to Copy, which the south button presses.
    tap(fixture, haylen::input::GamepadButton::DpadLeft);
    tap(fixture, haylen::input::GamepadButton::South);
    EXPECT_EQ(fixture.device().getClipboard(), report);
    EXPECT_FALSE(fixture.engine().isRestartRequested());

    tap(fixture, haylen::input::GamepadButton::DpadRight);
    tap(fixture, haylen::input::GamepadButton::South);
    EXPECT_TRUE(fixture.engine().isRestartRequested());
}

TEST_F(ErrorScreenTest, FollowsTheArrowKeysAndEnterOfATvRemote) {
    test::LuaFixture fixture = startFailingApp();
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);

    // A keyboard with a pointer leaves the focus alone, since it shows no focus there.
    press(fixture, haylen::input::Key::Left);
    press(fixture, haylen::input::Key::Enter);
    EXPECT_TRUE(fixture.device().getClipboard().empty());
    EXPECT_FALSE(fixture.engine().isRestartRequested());

    // A TV has no pointer, and its remote sends arrow keys and Enter.
    fixture.device().setPointerDevice(false);
    press(fixture, haylen::input::Key::Left);
    press(fixture, haylen::input::Key::Enter);
    EXPECT_FALSE(fixture.device().getClipboard().empty());
    EXPECT_FALSE(fixture.engine().isRestartRequested());
    press(fixture, haylen::input::Key::Right);
    press(fixture, haylen::input::Key::Enter);
    EXPECT_TRUE(fixture.engine().isRestartRequested());
}

TEST_F(ErrorScreenTest, GoesBackToARecoverableAppAfterItsListenersRan) {
    // clang-format off
    test::LuaFixture fixture({{"source/main.lua", R"(
        local events = require('haylen.events')
        local haylen = require('haylen')
        local scene = require('haylen.scene')
        log = {}
        haylen.setRecoverable(true)
        events.on('appErrorRaised', function(error) log[#log + 1] = 'error ' .. error.message .. ' ' .. tostring(scene.size()) end)
        events.on('appRecovered', function(error)
            log[#log + 1] = 'recovered ' .. error.message
            scene.clear()
            scene.push({update = function() log[#log + 1] = 'menu' end})
        end)
        scene.push({update = function() error('broken scene', 0) end})
    )"}});
    // clang-format on

    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_TRUE(fixture.engine().isBackCaptured());
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "error broken scene 1");

    // The listeners of appRecovered run before the app updates again, so the failing scene never runs once more.
    press(fixture, haylen::input::Key::Escape);
    EXPECT_NE(fixture.engine().getError(), nullptr);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "error broken scene 1, recovered broken scene, menu");
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').recoverable())"), "true");
}

TEST_F(ErrorScreenTest, GoesBackWithTheButtonsOfAGamepad) {
    test::LuaFixture fixture({{"source/main.lua", "require('haylen').setRecoverable(true) require('haylen.scene').push({update = function() error('broken', 0) end})"}});
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);

    // The scene fails again once the app runs on, which shows the screen again.
    tap(fixture, haylen::input::GamepadButton::East);
    EXPECT_NE(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.device().getErrorReports().size(), 2U);

    // The focus of a recoverable app starts on going back, which the south button presses.
    tap(fixture, haylen::input::GamepadButton::South);
    EXPECT_NE(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.device().getErrorReports().size(), 3U);
    EXPECT_FALSE(fixture.engine().isRestartRequested());
}

// clang-format off
// The error screen draws without the UI, so it describes itself to screen readers, which read its texts and press its buttons.
TEST_F(ErrorScreenTest, ReadsToScreenReadersAndTakesTheirActions) {
    using Element = haylen::platform::AccessibilityElement;
    test::LuaFixture fixture = startFailingApp();
    fixture.device().setAccessibilityTreeWanted(true);
    fixture.frames(3);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    ASSERT_FALSE(fixture.device().getAccessibilityTrees().empty());

    const std::vector<Element>& elements = fixture.device().getAccessibilityTrees().back().elements;
    ASSERT_GE(elements.size(), 2U);
    EXPECT_EQ(elements[0].role, Element::Role::Dialog);
    EXPECT_EQ(elements[0].label, haylen::core::ErrorScreen::kTitle);
    EXPECT_EQ(elements[1].role, Element::Role::Heading);
    EXPECT_EQ(elements[1].label, haylen::core::ErrorScreen::kTitle);
    EXPECT_NE(std::ranges::find(elements, "File \"source/scenes/battle.lua\", line 2", &Element::label), elements.end());
    EXPECT_NE(std::ranges::find(elements, fixture.engine().getError()->getMessage(), &Element::label), elements.end());

    const auto restart = std::ranges::find(elements, "Restart app", &Element::label);
    const auto copy = std::ranges::find(elements, "Copy report", &Element::label);
    ASSERT_NE(restart, elements.end());
    ASSERT_NE(copy, elements.end());
    EXPECT_EQ(restart->role, Element::Role::Button);
    EXPECT_TRUE(restart->can(Element::Activate));
    EXPECT_FALSE(restart->bounds.isEmpty());
    const std::uint64_t restartId = restart->id;
    const std::uint64_t copyId = copy->id;

    fixture.engine().getAccessibility().perform({.element = copyId, .action = Element::Activate});
    fixture.frames(2);
    EXPECT_EQ(fixture.device().getClipboard(), haylen::core::ErrorScreen(fixture.engine(), *fixture.engine().getError(), true).getReport());
    EXPECT_FALSE(fixture.engine().isRestartRequested());

    // The frame runs on the engine itself, so the restart that the action asks for stays for the test to read.
    fixture.engine().getAccessibility().perform({.element = restartId, .action = Element::Activate});
    fixture.engine().frame(1.0 / 60.0);
    EXPECT_TRUE(fixture.engine().isRestartRequested());
}

TEST_F(ErrorScreenTest, TellsWhichErrorsAFixCanResume) {
    const std::map<std::string, bool> cases{
        {"require('haylen.scene').push({update = function() error('update', 0) end})", true},
        {"require('haylen.timer').after(0, function() error('timer', 0) end)", true},
        {"require('haylen.events').on('ping', function() error('listener', 0) end) require('haylen.events').post('ping')", true},
        {"require('haylen.scene').push({enter = function() error('enter', 0) end})", false},
        {"require('async').spawn(function() error('task', 0) end)", false},
        {"error('main', 0)", false},
    };

    for (const auto& [source, resumable] : cases) {
        test::LuaFixture fixture({{"source/main.lua", source}});
        fixture.frames(3);
        ASSERT_NE(fixture.engine().getError(), nullptr) << source;
        EXPECT_EQ(fixture.engine().isErrorResumable(), resumable) << source;
        EXPECT_EQ(fixture.engine().clearError(), resumable) << source;
        EXPECT_EQ(fixture.engine().getError() == nullptr, resumable) << source;
    }
}

// clang-format on

} // namespace haylen::lua::core
