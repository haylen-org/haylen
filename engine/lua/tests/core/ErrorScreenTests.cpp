#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/ErrorScreen.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Version.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "support/DrawingScene.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::core {

class ErrorScreenTest : public ::testing::Test {
  protected:
    // Passes a package through but fails to read one of its files, like a package whose storage went away after the app started.
    class UnreadablePackage final : public haylen::io::Package {
      public:
        UnreadablePackage(std::shared_ptr<const haylen::io::Package> innerPackage, std::string path) : inner(std::move(innerPackage)), unreadable(std::move(path)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return inner->getName();
        }
        [[nodiscard]] bool exists(std::string_view path) const override {
            return inner->exists(path);
        }
        [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override {
            return inner->getFileSize(path);
        }
        [[nodiscard]] std::unique_ptr<haylen::io::PackageReader> openReader(std::string_view path) const override {
            if (path == unreadable) {
                throw std::runtime_error("The storage of the package is gone.");
            }

            return inner->openReader(path);
        }
        [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override {
            return inner->list(directory);
        }

      private:
        std::shared_ptr<const haylen::io::Package> inner;
        std::string unreadable;
    };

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

    // An error raised at a line of a file of the package, split as the runtime of the code that raised it splits it.
    static haylen::core::AppError raiseAt(const std::string& file, int line, const std::string& message) {
        return {file + ":" + std::to_string(line) + ": " + message, {.message = message, .file = file, .line = line}};
    }

    // Sends a mouse or touch event at a point in design units, which the platform reports in framebuffer pixels.
    static void point(test::LuaFixture& fixture, haylen::core::ErrorScreen& screen, haylen::platform::Event::Type type, haylen::math::Vec2 design, haylen::input::MouseButton button = haylen::input::MouseButton::Left) {
        haylen::platform::Event event;
        event.type = type;
        event.mouseButton = button;
        event.position = fixture.engine().getService<haylen::graphics::Viewport>().toFramebuffer(design);
        event.touchCount = 1;
        event.touches[0] = {.id = 1, .position = event.position, .changed = true};
        screen.handleEvent(event);
    }
};

TEST_F(ErrorScreenTest, ShowsTheLinesAroundTheErrorLineOfAPackageFile) {
    test::LuaFixture fixture = startFailingApp();

    const haylen::core::ErrorScreen middle(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    const std::vector<haylen::core::ErrorScreen::SourceLine>& lines = middle.getExcerpt();
    ASSERT_EQ(lines.size(), 6U);
    EXPECT_EQ(lines.front().number, 3);
    EXPECT_EQ(lines.back().number, 8);
    EXPECT_EQ(lines[3].number, 6);
    EXPECT_EQ(lines[3].text, "    local damage = strike(nil)");
    EXPECT_EQ(lines[1].text, "");

    const haylen::core::ErrorScreen first(fixture.engine(), raiseAt("source/scenes/battle.lua", 1, "boom"), true);
    ASSERT_EQ(first.getExcerpt().size(), 4U);
    EXPECT_EQ(first.getExcerpt().front().text, "local function strike(enemy)");

    EXPECT_TRUE(haylen::core::ErrorScreen(fixture.engine(), raiseAt("source/scenes/battle.lua", 40, "past the end"), true).getExcerpt().empty());
    EXPECT_TRUE(haylen::core::ErrorScreen(fixture.engine(), raiseAt("source/scenes/missing.lua", 3, "boom"), true).getExcerpt().empty());
    EXPECT_TRUE(haylen::core::ErrorScreen(fixture.engine(), haylen::core::AppError("The app could not be loaded."), true).getExcerpt().empty());

    // Lines that end with a carriage return show without it.
    fixture.package().setFile("source/scenes/windows.lua", test::TestFiles::bytes("local damage = 1\r\nerror('boom')\r\n"));
    const haylen::core::ErrorScreen windows(fixture.engine(), raiseAt("source/scenes/windows.lua", 2, "boom"), true);
    ASSERT_EQ(windows.getExcerpt().size(), 2U);
    EXPECT_EQ(windows.getExcerpt()[0].text, "local damage = 1");
    EXPECT_EQ(windows.getExcerpt()[1].text, "error('boom')");
}

TEST_F(ErrorScreenTest, ShowsNoExcerptOfAFileThatCannotBeRead) {
    test::EngineFixture fixture({{"source/broken.lua", "error('boom')\n"}}, nullptr, {.wrapPackage = [](const std::shared_ptr<haylen::io::Package>& played) { return std::make_shared<UnreadablePackage>(played, "source/broken.lua"); }});
    std::vector<std::string> lines;
    test::LogListener listener([&lines](haylen::core::Log::Level, std::string_view line) { lines.emplace_back(line); });
    const haylen::core::ErrorScreen screen(fixture.engine(), raiseAt("source/broken.lua", 1, "boom"), true);
    listener.stop();

    // The screen explains an error that already happened, so a file it cannot read only costs it the excerpt.
    EXPECT_TRUE(screen.getExcerpt().empty());
    EXPECT_NE(screen.getReport().find("File \"source/broken.lua\", line 1"), std::string::npos);
    const std::string warning = "The error screen shows no source excerpt, because \"source/broken.lua\" could not be read: The storage of the package is gone.";
    EXPECT_EQ(std::count_if(lines.begin(), lines.end(), [&warning](const std::string& line) { return line.find(warning) != std::string::npos; }), 1);
}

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

TEST_F(ErrorScreenTest, TellsWhetherTheClipboardTookTheReportOnceItAnswers) {
    test::LuaFixture fixture({{"source/main.lua", ""}});
    auto screen = std::make_unique<haylen::core::ErrorScreen>(fixture.engine(), raiseAt("source/main.lua", 1, "attempt to call a nil value"), true);

    // The clipboard answers at the next frame, and a browser may refuse the copy.
    screen->copyReport();
    EXPECT_EQ(screen->getCopyState(), haylen::core::ErrorScreen::CopyState::Idle);
    fixture.frames(1);
    EXPECT_EQ(screen->getCopyState(), haylen::core::ErrorScreen::CopyState::Copied);

    fixture.device().setClipboardAnswer({.state = haylen::platform::SystemAnswer::State::Denied, .message = "The browser refused the copy."});
    screen->copyReport();
    fixture.frames(1);
    EXPECT_EQ(screen->getCopyState(), haylen::core::ErrorScreen::CopyState::Refused);
    EXPECT_EQ(screen->getCopyReason(), "The browser refused the copy.");

    // The screen shows why the copy was refused until a later copy reaches the clipboard.
    fixture.device().setClipboardAnswer({.state = haylen::platform::SystemAnswer::State::Granted});
    screen->copyReport();
    fixture.frames(1);
    EXPECT_EQ(screen->getCopyState(), haylen::core::ErrorScreen::CopyState::Copied);
    EXPECT_TRUE(screen->getCopyReason().empty());

    // An answer that comes after the screen is gone, as after going back to the app, touches nothing.
    screen->copyReport();
    screen.reset();
    fixture.frames(1);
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

TEST_F(ErrorScreenTest, CopiesAndRestartsWithAClickOrATap) {
    test::LuaFixture fixture({{"source/scenes/battle.lua", std::string(kBattle)}, {"source/main.lua", ""}});
    haylen::core::ErrorScreen screen(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "attempt to call a nil value"), true);
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([&screen](haylen::core::Engine&) { screen.render(); }));
    fixture.frames(2);

    // Only the left button clicks, and a press that lifts away from its button runs nothing.
    point(fixture, screen, haylen::platform::Event::Type::MouseDown, screen.getCopyButton().getCenter(), haylen::input::MouseButton::Right);
    point(fixture, screen, haylen::platform::Event::Type::MouseUp, screen.getCopyButton().getCenter(), haylen::input::MouseButton::Right);
    EXPECT_TRUE(fixture.device().getClipboard().empty());
    point(fixture, screen, haylen::platform::Event::Type::MouseDown, screen.getCopyButton().getCenter());
    point(fixture, screen, haylen::platform::Event::Type::MouseUp, screen.getRestartButton().getCenter());
    EXPECT_TRUE(fixture.device().getClipboard().empty());
    EXPECT_FALSE(fixture.engine().isRestartRequested());

    // The action runs as the press lifts over its button, since a browser lets a page write the clipboard only after the lift of a finger.
    point(fixture, screen, haylen::platform::Event::Type::TouchBegan, screen.getCopyButton().getCenter());
    EXPECT_TRUE(fixture.device().getClipboard().empty());
    point(fixture, screen, haylen::platform::Event::Type::TouchEnded, screen.getCopyButton().getCenter());
    EXPECT_EQ(fixture.device().getClipboard(), screen.getReport());

    point(fixture, screen, haylen::platform::Event::Type::MouseDown, screen.getRestartButton().getCenter());
    EXPECT_FALSE(fixture.engine().isRestartRequested());
    point(fixture, screen, haylen::platform::Event::Type::MouseUp, screen.getRestartButton().getCenter());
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

TEST_F(ErrorScreenTest, OffersToGoBackOnlyInARecoverableApp) {
    test::LuaFixture fixture({{"source/scenes/battle.lua", std::string(kBattle)}, {"source/main.lua", ""}});
    haylen::core::ErrorScreen plain(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    fixture.engine().setRecoverable(true);
    haylen::core::ErrorScreen recoverable(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    EXPECT_EQ(plain.getFocusedAction(), haylen::core::ErrorScreen::Action::Restart);
    EXPECT_EQ(recoverable.getFocusedAction(), haylen::core::ErrorScreen::Action::Back);

    // clang-format off
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([&](haylen::core::Engine&) {
        plain.render();
        recoverable.render();
    }));
    // clang-format on

    fixture.frames(2);
    EXPECT_GT(recoverable.getBackButton().getSize().x, 0.0F);

    // Recovery waits for an error that stops the app, and a press that goes back to an app without one changes nothing.
    point(fixture, recoverable, haylen::platform::Event::Type::MouseDown, recoverable.getBackButton().getCenter());
    point(fixture, recoverable, haylen::platform::Event::Type::MouseUp, recoverable.getBackButton().getCenter());
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    fixture.engine().setRecoverable(false);
    EXPECT_FALSE(fixture.engine().isRecoverable());
}

// Only an app that another app launched closes from its error screen, which returns to the app that launched it.
TEST_F(ErrorScreenTest, ClosesAnAppThatAnotherAppLaunched) {
    const std::map<std::string, std::string> files = {{"source/scenes/battle.lua", std::string(kBattle)}, {"source/main.lua", ""}};
    test::LuaFixture fixture(files);
    haylen::core::ErrorScreen plain(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([&plain](haylen::core::Engine&) { plain.render(); }));
    fixture.frames(2);
    EXPECT_EQ(plain.getCloseButton().getSize().x, 0.0F);

    std::map<std::string, std::string> guest = files;
    guest.emplace("haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})");
    fixture.launch(guest);
    haylen::core::ErrorScreen launched(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([&launched](haylen::core::Engine&) { launched.render(); }));
    fixture.frames(2);
    ASSERT_GT(launched.getCloseButton().getSize().x, 0.0F);

    point(fixture, launched, haylen::platform::Event::Type::MouseDown, launched.getCloseButton().getCenter());
    point(fixture, launched, haylen::platform::Event::Type::MouseUp, launched.getCloseButton().getCenter());
    EXPECT_FALSE(fixture.engine().isRunning());

    fixture.frames(1);
    EXPECT_FALSE(fixture.engine().isLaunched());
    EXPECT_TRUE(fixture.engine().isRunning());
}

// A phone held upright is too narrow for every button in one row, and a finger reaches only the ones on the screen.
TEST_F(ErrorScreenTest, KeepsEveryButtonOnANarrowScreen) {
    test::LuaFixture fixture({{"source/scenes/battle.lua", std::string(kBattle)}, {"source/main.lua", "require('haylen').setRecoverable(true)"}});
    fixture.device().resize({360.0F, 800.0F});
    haylen::core::ErrorScreen screen(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([&screen](haylen::core::Engine&) { screen.render(); }));
    fixture.frames(2);

    const haylen::math::Rect2D safe = fixture.engine().getService<haylen::graphics::Viewport>().getSafeRect();
    for (const haylen::math::Rect2D& button : {screen.getCopyButton(), screen.getRestartButton(), screen.getBackButton()}) {
        EXPECT_GT(button.width, 0.0F);
        EXPECT_LE(button.getRight(), safe.getRight());
        EXPECT_LE(button.getBottom(), safe.getBottom());
    }

    EXPECT_FALSE(screen.getCopyButton().intersects(screen.getBackButton()));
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

TEST_F(ErrorScreenTest, ScrollsContentTallerThanTheScreen) {
    test::LuaFixture fixture({{"source/scenes/battle.lua", std::string(kBattle)}, {"source/main.lua", ""}});
    fixture.device().resize({480.0F, 320.0F});
    haylen::core::ErrorScreen screen(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "attempt to call a nil value"), true);
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([&screen](haylen::core::Engine&) { screen.render(); }));
    fixture.frames(2);
    ASSERT_GT(screen.getMaxScroll(), 0.0F);
    const haylen::math::Vec2 content = fixture.engine().getService<haylen::graphics::Viewport>().getSafeRect().getCenter();

    haylen::platform::Event wheel;
    wheel.type = haylen::platform::Event::Type::MouseScroll;
    wheel.scroll = {0.0F, -1.0F};
    screen.handleEvent(wheel);
    const float step = screen.getScroll();
    EXPECT_GT(step, 0.0F);
    wheel.scroll = {0.0F, 1.0F};
    screen.handleEvent(wheel);
    EXPECT_EQ(screen.getScroll(), 0.0F);

    // A trackpad moves the content by its points, where a wheel moves it by forty points for each step.
    wheel.scroll = {0.0F, -10.0F};
    wheel.preciseScroll = true;
    screen.handleEvent(wheel);
    EXPECT_NEAR(screen.getScroll(), step / 4.0F, 1e-3F);
    wheel.scroll = {0.0F, 10.0F};
    screen.handleEvent(wheel);
    wheel.preciseScroll = false;

    // A drag moves the content with the pointer and stops at its end, and a press on a button starts no drag.
    point(fixture, screen, haylen::platform::Event::Type::MouseDown, content);
    point(fixture, screen, haylen::platform::Event::Type::MouseMove, content - haylen::math::Vec2{0.0F, 10.0F});
    EXPECT_NEAR(screen.getScroll(), 10.0F, 0.01F);
    point(fixture, screen, haylen::platform::Event::Type::MouseMove, content - haylen::math::Vec2{0.0F, 10000.0F});
    EXPECT_EQ(screen.getScroll(), screen.getMaxScroll());
    point(fixture, screen, haylen::platform::Event::Type::MouseUp, content);
    point(fixture, screen, haylen::platform::Event::Type::MouseMove, content);
    EXPECT_EQ(screen.getScroll(), screen.getMaxScroll());

    // The first finger drags, and a second finger that lands on a button meanwhile presses nothing.
    point(fixture, screen, haylen::platform::Event::Type::TouchBegan, content);
    haylen::platform::Event second;
    second.type = haylen::platform::Event::Type::TouchBegan;
    second.touchCount = 2;
    second.touches[0] = {.id = 1, .position = fixture.engine().getService<haylen::graphics::Viewport>().toFramebuffer(content)};
    second.touches[1] = {.id = 2, .position = fixture.engine().getService<haylen::graphics::Viewport>().toFramebuffer(screen.getRestartButton().getCenter()), .changed = true};
    screen.handleEvent(second);
    second.type = haylen::platform::Event::Type::TouchEnded;
    screen.handleEvent(second);
    EXPECT_FALSE(fixture.engine().isRestartRequested());
    point(fixture, screen, haylen::platform::Event::Type::TouchMoved, content + haylen::math::Vec2{0.0F, 10000.0F});
    EXPECT_EQ(screen.getScroll(), 0.0F);
    point(fixture, screen, haylen::platform::Event::Type::TouchEnded, content);
    point(fixture, screen, haylen::platform::Event::Type::MouseDown, screen.getCopyButton().getCenter());
    point(fixture, screen, haylen::platform::Event::Type::MouseMove, content - haylen::math::Vec2{0.0F, 10000.0F});
    EXPECT_EQ(screen.getScroll(), 0.0F);

    // The arrow keys move a line, and Home and End jump to the ends.
    for (const auto& [key, expected] : std::vector<std::pair<haylen::input::Key, float>>{{haylen::input::Key::Down, step}, {haylen::input::Key::End, screen.getMaxScroll()}, {haylen::input::Key::Up, screen.getMaxScroll() - step}, {haylen::input::Key::Home, 0.0F}}) {
        screen.handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = key});
        EXPECT_NEAR(screen.getScroll(), expected, 0.01F);
    }

    // The directional pad of a gamepad moves a line too, while other keys and events leave the screen alone.
    for (const auto& [button, expected] : std::vector<std::pair<haylen::input::GamepadButton, float>>{{haylen::input::GamepadButton::DpadDown, step}, {haylen::input::GamepadButton::DpadUp, 0.0F}}) {
        haylen::input::GamepadState state{.connected = true};
        state.buttons[static_cast<std::size_t>(button)] = true;
        fixture.device().setGamepad(0, state);
        fixture.frames(1);
        screen.update();
        fixture.device().setGamepad(0, {.connected = true});
        fixture.frames(1);
        EXPECT_NEAR(screen.getScroll(), expected, 0.01F);
    }

    screen.handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::A});
    screen.handleEvent({.type = haylen::platform::Event::Type::KeyUp, .key = haylen::input::Key::Down});
    EXPECT_EQ(screen.getScroll(), 0.0F);
    EXPECT_FALSE(fixture.engine().isRestartRequested());
}

TEST_F(ErrorScreenTest, DrawsAndScrollsInTheHeadlessEngine) {
    test::LuaFixture fixture = startFailingApp();
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites, 0U);

    // A small window makes the content taller than the screen, and every way of scrolling it keeps drawing.
    fixture.device().resize({480.0F, 320.0F});

    for (const haylen::input::Key key : {haylen::input::Key::Down, haylen::input::Key::PageDown, haylen::input::Key::End, haylen::input::Key::Up, haylen::input::Key::PageUp, haylen::input::Key::Home}) {
        press(fixture, key);
        fixture.frames(1);
    }

    haylen::platform::Event wheel;
    wheel.type = haylen::platform::Event::Type::MouseScroll;
    wheel.scroll = {0.0F, -3.0F};
    fixture.engine().handleEvent(wheel);

    haylen::platform::Event mouse;
    mouse.type = haylen::platform::Event::Type::MouseDown;
    mouse.position = {240.0F, 120.0F};
    fixture.engine().handleEvent(mouse);
    mouse.type = haylen::platform::Event::Type::MouseMove;
    mouse.position = {240.0F, 40.0F};
    fixture.engine().handleEvent(mouse);
    mouse.type = haylen::platform::Event::Type::MouseUp;
    fixture.engine().handleEvent(mouse);
    fixture.frames(1);

    haylen::platform::Event touch;
    touch.type = haylen::platform::Event::Type::TouchBegan;
    touch.touchCount = 1;
    touch.touches[0] = {.id = 1, .position = {240.0F, 100.0F}, .changed = true};
    fixture.engine().handleEvent(touch);
    touch.type = haylen::platform::Event::Type::TouchMoved;
    touch.touches[0].position = {240.0F, 20.0F};
    fixture.engine().handleEvent(touch);
    touch.type = haylen::platform::Event::Type::TouchEnded;
    fixture.engine().handleEvent(touch);
    fixture.frames(2);

    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites, 0U);
    EXPECT_FALSE(fixture.engine().isRestartRequested());
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "source/scenes/battle.lua:2: attempt to index a nil value (local 'enemy')");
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
