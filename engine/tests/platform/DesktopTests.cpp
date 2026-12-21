#include <gtest/gtest.h>

#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "haylen/platform/native/HaylenNative.h"
#include "platform/ContractDesktop.hpp"
#include "platform/DesktopService.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"

namespace haylen::platform {

class DesktopTest : public ::testing::Test {
  protected:
    // A desktop that records what the app asks of its window.
    struct Desktop {
        WindowStyle style;
        math::Color background;
        math::Rect2D frame;
        Window::Passthrough passthrough = Window::Passthrough::Off;
        std::vector<math::Polygon2D::Outline> regions;
        int drags = 0;
        DesktopClient::Limits limits{.placesWindows = true, .listsEveryWindow = true};
        int updates = 0;
        int handle = 0;

        [[nodiscard]] DesktopService::Functions describe() {
            // clang-format off
            return {
                .style = [this](const WindowStyle& value) { style = value; },
                .background = [this](const math::Color& value) { background = value; },
                .frame = [this](const math::Rect2D& value) { frame = value; },
                .passthrough = [this](Window::Passthrough mode, std::span<const math::Polygon2D::Outline> value) { passthrough = mode; regions.assign(value.begin(), value.end()); },
                .drag = [this] { ++drags; },
                .limits = [this] { return limits; },
                .watch = [] {},
                .update = [this] { ++updates; },
                .nativeWindow = [this] { return HaylenNativeWindow{.handle = &handle, .display = nullptr}; }};
            // clang-format on
        }
    };
};

TEST_F(DesktopTest, HandsWhatTheAppAsksOfItsWindowThroughTheContract) {
    Desktop desktop;
    DesktopService service(desktop.describe());
    const DesktopClient client = service.getClient();

    client.setWindowStyle(ContractDesktop::write(WindowStyle{.transparent = true, .resizable = false, .decorated = false, .alwaysOnTop = true, .shownInTaskbar = false}));
    client.setWindowBackground({0.25F, 0.5F, 0.75F, 1.0F});
    client.setWindowFrame({40.0F, 60.0F, 800.0F, 600.0F});
    client.startWindowDrag();
    client.updateWindow();

    EXPECT_TRUE(desktop.style.transparent);
    EXPECT_FALSE(desktop.style.resizable);
    EXPECT_FALSE(desktop.style.decorated);
    EXPECT_TRUE(desktop.style.alwaysOnTop);
    EXPECT_FALSE(desktop.style.shownInTaskbar);
    EXPECT_EQ(desktop.background, (math::Color{0.25F, 0.5F, 0.75F, 1.0F}));
    EXPECT_EQ(desktop.frame, (math::Rect2D{40.0F, 60.0F, 800.0F, 600.0F}));
    EXPECT_EQ(desktop.drags, 1);
    EXPECT_TRUE(client.getWindowLimits().placesWindows);
    EXPECT_FALSE(client.getWindowLimits().choosesLevels);
    EXPECT_TRUE(client.getWindowLimits().listsEveryWindow);
    EXPECT_EQ(desktop.updates, 1);
    EXPECT_EQ(ContractDesktop::read(client.getNativeWindow()).handle, &desktop.handle);
}

// The regions of a passthrough keep every outline with its own points, and a later passthrough replaces them.
TEST_F(DesktopTest, HandsTheRegionsOfAPassthroughThroughTheContract) {
    Desktop desktop;
    DesktopService service(desktop.describe());
    const DesktopClient client = service.getClient();
    ContractDesktop::Regions regions;
    const std::vector<math::Polygon2D::Outline> outlines{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 50.0F}, {0.0F, 50.0F}}, {{200.0F, 200.0F}, {300.0F, 200.0F}, {250.0F, 280.0F}}};

    client.setMousePassthrough(ContractDesktop::write(Window::Passthrough::Regions), regions.write(outlines));
    EXPECT_EQ(desktop.passthrough, Window::Passthrough::Regions);
    EXPECT_EQ(desktop.regions, outlines);

    client.setMousePassthrough(ContractDesktop::write(Window::Passthrough::Whole), regions.write({}));
    EXPECT_EQ(desktop.passthrough, Window::Passthrough::Whole);
    EXPECT_TRUE(desktop.regions.empty());
}

// A platform without a desktop takes no style of its own and gives native libraries no window.
TEST_F(DesktopTest, AnswersForADesktopThatThePlatformLacks) {
    const DesktopClient client;

    client.updateWindow();

    EXPECT_FALSE(client.isPresent());
    EXPECT_THROW(client.setWindowStyle(ContractDesktop::write(WindowStyle{})), core::ContractError);
    EXPECT_THROW(client.setWindowFrame({40.0F, 60.0F, 800.0F, 600.0F}), core::ContractError);
    EXPECT_THROW(client.setMousePassthrough(ContractDesktop::write(Window::Passthrough::Whole), {}), core::ContractError);
    EXPECT_THROW(client.startWindowDrag(), core::ContractError);
    EXPECT_FALSE(client.getWindowLimits().placesWindows);
    EXPECT_EQ(ContractDesktop::read(client.getNativeWindow()).handle, nullptr);
    EXPECT_EQ(ContractDesktop::read(client.getNativeWindow()).display, nullptr);
}

// A window system that keeps a part of the window to itself, such as a Wayland compositor with the place of the window, refuses it with the reason, which reaches the app.
TEST_F(DesktopTest, HandsTheRefusalOfTheWindowSystemToTheApp) {
    Desktop desktop;
    DesktopService::Functions functions = desktop.describe();
    functions.frame = [](const math::Rect2D&) { throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The compositor places every window itself."); };
    functions.drag = [] { throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The compositor moves a window only from its press."); };
    DesktopService service(std::move(functions));
    const DesktopClient client = service.getClient();

    try {
        client.setWindowFrame({40.0F, 60.0F, 800.0F, 600.0F});
        ADD_FAILURE() << "The frame was not refused.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_STREQ(error.what(), "The compositor places every window itself.");
    }

    try {
        client.startWindowDrag();
        ADD_FAILURE() << "The drag was not refused.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_STREQ(error.what(), "The compositor moves a window only from its press.");
    }
}

// An app whose "haylen.json" asks for what the window system keeps to itself opens with every other option, and the log names what it left out once at the start.
TEST_F(DesktopTest, OpensWithoutTheOptionsThatTheWindowSystemKeeps) {
    test::EngineFixture fixture;
    fixture.device().setWindowLimits({.placesWindows = true, .choosesLevels = true, .listsEveryWindow = true});
    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    });
    // clang-format on

    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest", "window": {"decorated": false, "alwaysOnTop": true, "showInTaskbar": false, "position": {"anchor": "bottom"}}})"}});
    listener.stop();

    EXPECT_FALSE(fixture.device().isDecorated());
    EXPECT_FALSE(fixture.device().isAlwaysOnTop());
    EXPECT_TRUE(fixture.device().isShownInTaskbar());
    ASSERT_EQ(warnings.size(), 1U);
    EXPECT_NE(warnings[0].find("The window system of this session places every window itself, keeps every window at the level it chooses and lists every window in its taskbar, so the window opens without the \"window.position\", \"window.alwaysOnTop\" and \"window.showInTaskbar\" of \"haylen.json\"."), std::string::npos);
}

} // namespace haylen::platform
