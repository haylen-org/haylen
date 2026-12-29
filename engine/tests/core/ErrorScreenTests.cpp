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
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Shaper.hpp"
#include "haylen/text/Shapers.hpp"
#include "haylen/text/SystemFonts.hpp"
#include "haylen/text/Typesetter.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::core {

class ErrorScreenTest : public ::testing::Test {
  protected:
    // Passes a package through but fails to read one of its files, like a package whose storage went away after the app started.
    class UnreadablePackage final : public io::Package {
      public:
        UnreadablePackage(std::shared_ptr<const io::Package> innerPackage, std::string path) : inner(std::move(innerPackage)), unreadable(std::move(path)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return inner->getName();
        }
        [[nodiscard]] bool exists(std::string_view path) const override {
            return inner->exists(path);
        }
        [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override {
            return inner->getFileSize(path);
        }
        [[nodiscard]] std::unique_ptr<io::PackageReader> openReader(std::string_view path) const override {
            if (path == unreadable) {
                throw std::runtime_error("The storage of the package is gone.");
            }

            return inner->openReader(path);
        }
        [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override {
            return inner->list(directory);
        }

      private:
        std::shared_ptr<const io::Package> inner;
        std::string unreadable;
    };

    // Sets every letter of the Han script as one glyph, as the shaper of a plugin that brings its own rules does, and counts the runs that it hears of.
    class HanShaper final : public text::Shaper {
      public:
        [[nodiscard]] bool shape(const Source& font, const text::Font::Run& run, std::vector<Glyph>& glyphs) override {
            ++runs;
            for (std::size_t index = run.begin; index < run.end; ++index) {
                glyphs.push_back({.index = kGlyph, .cluster = index, .advance = static_cast<float>(font.unitsPerEm)});
            }

            return run.script == kHan;
        }
        void releaseFont(std::uint64_t) noexcept override {}

        static constexpr std::uint32_t kGlyph = 7;
        static constexpr std::uint32_t kHan = 0x48616E69U;
        int runs = 0;
    };

    static constexpr std::string_view kBattle = "local function strike(enemy)\n\treturn enemy.health\nend\n\nreturn function()\n\tlocal damage = strike(nil)\n\treturn damage\nend\n";

    // An error raised at a line of a file of the package, split as the runtime of the code that raised it splits it.
    static AppError raiseAt(const std::string& file, int line, const std::string& message) {
        return {file + ":" + std::to_string(line) + ": " + message, {.message = message, .file = file, .line = line}};
    }

    // Sends a mouse or touch event at a point in design units, which the platform reports in framebuffer pixels.
    static void point(test::EngineFixture& fixture, ErrorScreen& screen, platform::Event::Type type, math::Vec2 design, input::MouseButton button = input::MouseButton::Left) {
        platform::Event event;
        event.type = type;
        event.mouseButton = button;
        event.position = fixture.engine().getService<graphics::Viewport>().toFramebuffer(design);
        event.touchCount = 1;
        event.touches[0] = {.id = 1, .position = event.position, .changed = true};
        screen.handleEvent(event);
    }
};

TEST_F(ErrorScreenTest, ShowsTheLinesAroundTheErrorLineOfAPackageFile) {
    test::EngineFixture fixture({{"source/scenes/battle.lua", std::string(kBattle)}});

    const ErrorScreen middle(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    const std::vector<ErrorScreen::SourceLine>& lines = middle.getExcerpt();
    ASSERT_EQ(lines.size(), 6U);
    EXPECT_EQ(lines.front().number, 3);
    EXPECT_EQ(lines.back().number, 8);
    EXPECT_EQ(lines[3].number, 6);
    EXPECT_EQ(lines[3].text, "    local damage = strike(nil)");
    EXPECT_EQ(lines[1].text, "");

    const ErrorScreen first(fixture.engine(), raiseAt("source/scenes/battle.lua", 1, "boom"), true);
    ASSERT_EQ(first.getExcerpt().size(), 4U);
    EXPECT_EQ(first.getExcerpt().front().text, "local function strike(enemy)");

    EXPECT_TRUE(ErrorScreen(fixture.engine(), raiseAt("source/scenes/battle.lua", 40, "past the end"), true).getExcerpt().empty());
    EXPECT_TRUE(ErrorScreen(fixture.engine(), raiseAt("source/scenes/missing.lua", 3, "boom"), true).getExcerpt().empty());
    EXPECT_TRUE(ErrorScreen(fixture.engine(), AppError("The app could not be loaded."), true).getExcerpt().empty());

    // Lines that end with a carriage return show without it.
    fixture.package().setFile("source/scenes/windows.lua", test::TestFiles::bytes("local damage = 1\r\nerror('boom')\r\n"));
    const ErrorScreen windows(fixture.engine(), raiseAt("source/scenes/windows.lua", 2, "boom"), true);
    ASSERT_EQ(windows.getExcerpt().size(), 2U);
    EXPECT_EQ(windows.getExcerpt()[0].text, "local damage = 1");
    EXPECT_EQ(windows.getExcerpt()[1].text, "error('boom')");
}

TEST_F(ErrorScreenTest, ShowsNoExcerptOfAFileThatCannotBeRead) {
    test::EngineFixture fixture({{"source/broken.lua", "error('boom')\n"}}, nullptr, {.wrapPackage = [](const std::shared_ptr<io::Package>& played) { return std::make_shared<UnreadablePackage>(played, "source/broken.lua"); }});
    std::vector<std::string> lines;
    test::LogListener listener([&lines](Log::Level, std::string_view line) { lines.emplace_back(line); });
    const ErrorScreen screen(fixture.engine(), raiseAt("source/broken.lua", 1, "boom"), true);
    listener.stop();

    // The screen explains an error that already happened, so a file it cannot read only costs it the excerpt.
    EXPECT_TRUE(screen.getExcerpt().empty());
    EXPECT_NE(screen.getReport().find("File \"source/broken.lua\", line 1"), std::string::npos);
    const std::string warning = "The error screen shows no source excerpt, because \"source/broken.lua\" could not be read: The storage of the package is gone.";
    EXPECT_EQ(std::count_if(lines.begin(), lines.end(), [&warning](const std::string& line) { return line.find(warning) != std::string::npos; }), 1);
}

TEST_F(ErrorScreenTest, TellsWhetherTheClipboardTookTheReportOnceItAnswers) {
    test::EngineFixture fixture;
    auto screen = std::make_unique<ErrorScreen>(fixture.engine(), raiseAt("source/main.lua", 1, "attempt to call a nil value"), true);

    // The clipboard answers at the next frame, and a browser may refuse the copy.
    screen->copyReport();
    EXPECT_EQ(screen->getCopyState(), ErrorScreen::CopyState::Idle);
    fixture.frames(1);
    EXPECT_EQ(screen->getCopyState(), ErrorScreen::CopyState::Copied);

    fixture.device().setClipboardAnswer({.state = platform::SystemAnswer::State::Denied, .message = "The browser refused the copy."});
    screen->copyReport();
    fixture.frames(1);
    EXPECT_EQ(screen->getCopyState(), ErrorScreen::CopyState::Refused);
    EXPECT_EQ(screen->getCopyReason(), "The browser refused the copy.");

    // The screen shows why the copy was refused until a later copy reaches the clipboard.
    fixture.device().setClipboardAnswer({.state = platform::SystemAnswer::State::Granted});
    screen->copyReport();
    fixture.frames(1);
    EXPECT_EQ(screen->getCopyState(), ErrorScreen::CopyState::Copied);
    EXPECT_TRUE(screen->getCopyReason().empty());

    // An answer that comes after the screen is gone, as after going back to the app, touches nothing.
    screen->copyReport();
    screen.reset();
    fixture.frames(1);
}

TEST_F(ErrorScreenTest, CopiesAndRestartsWithAClickOrATap) {
    test::EngineFixture fixture({{"source/scenes/battle.lua", std::string(kBattle)}});
    ErrorScreen screen(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "attempt to call a nil value"), true);
    fixture.engine().getService<SceneManager>().push(std::make_shared<test::DrawingScene>([&screen](Engine&) { screen.render(); }));
    fixture.frames(2);

    // Only the left button clicks, and a press that lifts away from its button runs nothing.
    point(fixture, screen, platform::Event::Type::MouseDown, screen.getCopyButton().getCenter(), input::MouseButton::Right);
    point(fixture, screen, platform::Event::Type::MouseUp, screen.getCopyButton().getCenter(), input::MouseButton::Right);
    EXPECT_TRUE(fixture.device().getClipboard().empty());
    point(fixture, screen, platform::Event::Type::MouseDown, screen.getCopyButton().getCenter());
    point(fixture, screen, platform::Event::Type::MouseUp, screen.getRestartButton().getCenter());
    EXPECT_TRUE(fixture.device().getClipboard().empty());
    EXPECT_FALSE(fixture.engine().isRestartRequested());

    // The action runs as the press lifts over its button, since a browser lets a page write the clipboard only after the lift of a finger.
    point(fixture, screen, platform::Event::Type::TouchBegan, screen.getCopyButton().getCenter());
    EXPECT_TRUE(fixture.device().getClipboard().empty());
    point(fixture, screen, platform::Event::Type::TouchEnded, screen.getCopyButton().getCenter());
    EXPECT_EQ(fixture.device().getClipboard(), screen.getReport());

    point(fixture, screen, platform::Event::Type::MouseDown, screen.getRestartButton().getCenter());
    EXPECT_FALSE(fixture.engine().isRestartRequested());
    point(fixture, screen, platform::Event::Type::MouseUp, screen.getRestartButton().getCenter());
    EXPECT_TRUE(fixture.engine().isRestartRequested());
}

TEST_F(ErrorScreenTest, OffersToGoBackOnlyInARecoverableApp) {
    test::EngineFixture fixture({{"source/scenes/battle.lua", std::string(kBattle)}});
    ErrorScreen plain(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    fixture.engine().setRecoverable(true);
    ErrorScreen recoverable(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    EXPECT_EQ(plain.getFocusedAction(), ErrorScreen::Action::Restart);
    EXPECT_EQ(recoverable.getFocusedAction(), ErrorScreen::Action::Back);

    // clang-format off
    fixture.engine().getService<SceneManager>().push(std::make_shared<test::DrawingScene>([&](Engine&) {
        plain.render();
        recoverable.render();
    }));
    // clang-format on

    fixture.frames(2);
    EXPECT_GT(recoverable.getBackButton().getSize().x, 0.0F);

    // Recovery waits for an error that stops the app, and a press that goes back to an app without one changes nothing.
    point(fixture, recoverable, platform::Event::Type::MouseDown, recoverable.getBackButton().getCenter());
    point(fixture, recoverable, platform::Event::Type::MouseUp, recoverable.getBackButton().getCenter());
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    fixture.engine().setRecoverable(false);
    EXPECT_FALSE(fixture.engine().isRecoverable());
}

// Only an app that another app launched closes from its error screen, which returns to the app that launched it.
TEST_F(ErrorScreenTest, ClosesAnAppThatAnotherAppLaunched) {
    const std::map<std::string, std::string> files = {{"source/scenes/battle.lua", std::string(kBattle)}};
    test::EngineFixture fixture(files);
    ErrorScreen plain(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    fixture.engine().getService<SceneManager>().push(std::make_shared<test::DrawingScene>([&plain](Engine&) { plain.render(); }));
    fixture.frames(2);
    EXPECT_EQ(plain.getCloseButton().getSize().x, 0.0F);

    std::map<std::string, std::string> guest = files;
    guest.emplace("haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})");
    fixture.launch(guest);
    ErrorScreen launched(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    fixture.engine().getService<SceneManager>().push(std::make_shared<test::DrawingScene>([&launched](Engine&) { launched.render(); }));
    fixture.frames(2);
    ASSERT_GT(launched.getCloseButton().getSize().x, 0.0F);

    point(fixture, launched, platform::Event::Type::MouseDown, launched.getCloseButton().getCenter());
    point(fixture, launched, platform::Event::Type::MouseUp, launched.getCloseButton().getCenter());
    EXPECT_FALSE(fixture.engine().isRunning());

    fixture.frames(1);
    EXPECT_FALSE(fixture.engine().isLaunched());
    EXPECT_TRUE(fixture.engine().isRunning());
}

// A phone held upright is too narrow for every button in one row, and a finger reaches only the ones on the screen.
TEST_F(ErrorScreenTest, KeepsEveryButtonOnANarrowScreen) {
    test::EngineFixture fixture({{"source/scenes/battle.lua", std::string(kBattle)}});
    fixture.engine().setRecoverable(true);
    fixture.device().resize({360.0F, 800.0F});
    ErrorScreen screen(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "boom"), true);
    fixture.engine().getService<SceneManager>().push(std::make_shared<test::DrawingScene>([&screen](Engine&) { screen.render(); }));
    fixture.frames(2);

    const math::Rect2D safe = fixture.engine().getService<graphics::Viewport>().getSafeRect();
    for (const math::Rect2D& button : {screen.getCopyButton(), screen.getRestartButton(), screen.getBackButton()}) {
        EXPECT_GT(button.width, 0.0F);
        EXPECT_LE(button.getRight(), safe.getRight());
        EXPECT_LE(button.getBottom(), safe.getBottom());
    }

    EXPECT_FALSE(screen.getCopyButton().intersects(screen.getBackButton()));
}

// The error of an app that writes in another script shows at once in the font of the engine, and its letters arrive from the fonts of the system, while a system that hands over no font leaves the screen as it is.
TEST_F(ErrorScreenTest, ShowsAMessageInAScriptThatTheFontOfTheEngineLacks) {
    for (const bool readable : {true, false}) {
        test::EngineFixture fixture;
        fixture.device().addSystemFont(U"世", (test::TestPaths::getData() / "fonts" / (readable ? "mplus-1p-regular.ttf" : "missing.ttf")).string());
        fixture.engine().getService<SceneManager>().push(std::make_shared<test::DrawingScene>([](Engine&) { throw std::runtime_error("世"); }));
        ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.engine().getError() != nullptr; }));
        fixture.frames(1);
        EXPECT_GT(fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites, 0U);

        const text::SystemFonts& fonts = *fixture.engine().getService<text::FontLibrary>().getSystemFonts();
        ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.device().getSystemFontLookups() > 0; }));
        ASSERT_TRUE(fixture.frameUntil([&fonts] { return !fonts.isWaiting(); }));
        EXPECT_EQ(fonts.getFaces().size(), readable ? 1U : 0U);
        fixture.frames(1);
        EXPECT_GT(fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites, 0U);
    }
}

// The app and the error screen draw the same letters with the same font of the system, which the shaper of a plugin shapes for the app and never for the error screen, whichever drew them first.
TEST_F(ErrorScreenTest, KeepsTheShapersOfPluginsAwayInTheFontsOfTheSystem) {
    for (const bool appFirst : {true, false}) {
        test::EngineFixture fixture;
        fixture.device().addSystemFont(U"世", (test::TestPaths::getData() / "fonts" / "mplus-1p-regular.ttf").string());
        text::FontLibrary& fonts = fixture.engine().getService<text::FontLibrary>();
        static_cast<void>(fonts.getEngineFamily()->layout("世", {.size = 10.0F}));
        ASSERT_TRUE(fixture.frameUntil([&fonts] { return !fonts.getSystemFonts()->getFaces().empty(); }));

        const auto shaper = std::make_shared<HanShaper>();
        static_cast<void>(fonts.getTypesetter()->getShapers().add(shaper, {}));
        ErrorScreen screen(fixture.engine(), AppError("世"), true);
        const text::Font* const face = fonts.getSystemFonts()->getFaces()[0].font.get();
        // clang-format off
        const auto showApp = [&fonts, face] {
            const std::shared_ptr<const text::Layout> drawn = fonts.getDefaultFamily()->layout("世", {.size = 10.0F});
            ASSERT_EQ(drawn->glyphs.size(), 1U);
            EXPECT_EQ(drawn->looks[drawn->glyphs[0].look].font, face);
            EXPECT_EQ(drawn->glyphs[0].index, HanShaper::kGlyph);
        };
        // clang-format on
        if (appFirst) {
            showApp();
        }

        const int heard = shaper->runs;
        fixture.engine().getService<SceneManager>().push(std::make_shared<test::DrawingScene>([&screen](Engine&) { screen.render(); }));
        fixture.frames(2);
        EXPECT_EQ(shaper->runs, heard);
        const std::shared_ptr<const text::Layout> drawn = fonts.getEngineFamily()->layout("世", {.size = 10.0F});
        ASSERT_EQ(drawn->glyphs.size(), 1U);
        EXPECT_EQ(drawn->looks[drawn->glyphs[0].look].font, face);
        EXPECT_NE(drawn->glyphs[0].index, HanShaper::kGlyph);
        showApp();
    }
}

TEST_F(ErrorScreenTest, ScrollsContentTallerThanTheScreen) {
    test::EngineFixture fixture({{"source/scenes/battle.lua", std::string(kBattle)}});
    fixture.device().resize({480.0F, 320.0F});
    ErrorScreen screen(fixture.engine(), raiseAt("source/scenes/battle.lua", 6, "attempt to call a nil value"), true);
    fixture.engine().getService<SceneManager>().push(std::make_shared<test::DrawingScene>([&screen](Engine&) { screen.render(); }));
    fixture.frames(2);
    ASSERT_GT(screen.getMaxScroll(), 0.0F);
    const math::Vec2 content = fixture.engine().getService<graphics::Viewport>().getSafeRect().getCenter();

    platform::Event wheel;
    wheel.type = platform::Event::Type::MouseScroll;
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
    point(fixture, screen, platform::Event::Type::MouseDown, content);
    point(fixture, screen, platform::Event::Type::MouseMove, content - math::Vec2{0.0F, 10.0F});
    EXPECT_NEAR(screen.getScroll(), 10.0F, 0.01F);
    point(fixture, screen, platform::Event::Type::MouseMove, content - math::Vec2{0.0F, 10000.0F});
    EXPECT_EQ(screen.getScroll(), screen.getMaxScroll());
    point(fixture, screen, platform::Event::Type::MouseUp, content);
    point(fixture, screen, platform::Event::Type::MouseMove, content);
    EXPECT_EQ(screen.getScroll(), screen.getMaxScroll());

    // The first finger drags, and a second finger that lands on a button meanwhile presses nothing.
    point(fixture, screen, platform::Event::Type::TouchBegan, content);
    platform::Event second;
    second.type = platform::Event::Type::TouchBegan;
    second.touchCount = 2;
    second.touches[0] = {.id = 1, .position = fixture.engine().getService<graphics::Viewport>().toFramebuffer(content)};
    second.touches[1] = {.id = 2, .position = fixture.engine().getService<graphics::Viewport>().toFramebuffer(screen.getRestartButton().getCenter()), .changed = true};
    screen.handleEvent(second);
    second.type = platform::Event::Type::TouchEnded;
    screen.handleEvent(second);
    EXPECT_FALSE(fixture.engine().isRestartRequested());
    point(fixture, screen, platform::Event::Type::TouchMoved, content + math::Vec2{0.0F, 10000.0F});
    EXPECT_EQ(screen.getScroll(), 0.0F);
    point(fixture, screen, platform::Event::Type::TouchEnded, content);
    point(fixture, screen, platform::Event::Type::MouseDown, screen.getCopyButton().getCenter());
    point(fixture, screen, platform::Event::Type::MouseMove, content - math::Vec2{0.0F, 10000.0F});
    EXPECT_EQ(screen.getScroll(), 0.0F);

    // The arrow keys move a line, and Home and End jump to the ends.
    for (const auto& [key, expected] : std::vector<std::pair<input::Key, float>>{{input::Key::Down, step}, {input::Key::End, screen.getMaxScroll()}, {input::Key::Up, screen.getMaxScroll() - step}, {input::Key::Home, 0.0F}}) {
        screen.handleEvent({.type = platform::Event::Type::KeyDown, .key = key});
        EXPECT_NEAR(screen.getScroll(), expected, 0.01F);
    }

    // A page moves further than a line, and back.
    screen.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::PageDown});
    EXPECT_GT(screen.getScroll(), step);
    screen.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::PageUp});
    EXPECT_EQ(screen.getScroll(), 0.0F);

    // The directional pad of a gamepad moves a line too, while other keys and events leave the screen alone.
    for (const auto& [button, expected] : std::vector<std::pair<input::GamepadButton, float>>{{input::GamepadButton::DpadDown, step}, {input::GamepadButton::DpadUp, 0.0F}}) {
        input::GamepadState state{.connected = true};
        state.buttons[static_cast<std::size_t>(button)] = true;
        fixture.device().setGamepad(0, state);
        fixture.frames(1);
        screen.update();
        fixture.device().setGamepad(0, {.connected = true});
        fixture.frames(1);
        EXPECT_NEAR(screen.getScroll(), expected, 0.01F);
    }

    screen.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::A});
    screen.handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::Down});
    EXPECT_EQ(screen.getScroll(), 0.0F);
    EXPECT_FALSE(fixture.engine().isRestartRequested());
}

} // namespace haylen::core
