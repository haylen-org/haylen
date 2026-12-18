#include <gtest/gtest.h>

#include <span>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "haylen/platform/native/HaylenNative.h"
#include "platform/ContractDesktop.hpp"
#include "platform/DesktopService.hpp"

namespace haylen::platform {

class DesktopTest : public ::testing::Test {
  protected:
    // A desktop that records what the app asks of its window.
    struct Desktop {
        WindowStyle style;
        math::Color background;
        math::Rect frame;
        Window::Passthrough passthrough = Window::Passthrough::Off;
        std::vector<math::Polygon::Outline> regions;
        int drags = 0;
        int updates = 0;
        int handle = 0;

        [[nodiscard]] DesktopService::Functions describe() {
            // clang-format off
            return {
                .style = [this](const WindowStyle& value) { style = value; },
                .background = [this](const math::Color& value) { background = value; },
                .frame = [this](const math::Rect& value) { frame = value; },
                .passthrough = [this](Window::Passthrough mode, std::span<const math::Polygon::Outline> value) { passthrough = mode; regions.assign(value.begin(), value.end()); },
                .drag = [this] { ++drags; },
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
    EXPECT_EQ(desktop.frame, (math::Rect{40.0F, 60.0F, 800.0F, 600.0F}));
    EXPECT_EQ(desktop.drags, 1);
    EXPECT_EQ(desktop.updates, 1);
    EXPECT_EQ(ContractDesktop::read(client.getNativeWindow()).handle, &desktop.handle);
}

// The regions of a passthrough keep every outline with its own points, and a later passthrough replaces them.
TEST_F(DesktopTest, HandsTheRegionsOfAPassthroughThroughTheContract) {
    Desktop desktop;
    DesktopService service(desktop.describe());
    const DesktopClient client = service.getClient();
    ContractDesktop::Regions regions;
    const std::vector<math::Polygon::Outline> outlines{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 50.0F}, {0.0F, 50.0F}}, {{200.0F, 200.0F}, {300.0F, 200.0F}, {250.0F, 280.0F}}};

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
    EXPECT_EQ(ContractDesktop::read(client.getNativeWindow()).handle, nullptr);
    EXPECT_EQ(ContractDesktop::read(client.getNativeWindow()).display, nullptr);
}

// A window system that keeps a part of the window to itself, such as a Wayland compositor with the place of the window, refuses it with the reason, which reaches the app.
TEST_F(DesktopTest, HandsTheRefusalOfTheWindowSystemToTheApp) {
    Desktop desktop;
    DesktopService::Functions functions = desktop.describe();
    functions.frame = [](const math::Rect&) { throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The compositor places every window itself."); };
    DesktopService service(std::move(functions));

    try {
        service.getClient().setWindowFrame({40.0F, 60.0F, 800.0F, 600.0F});
        ADD_FAILURE() << "The frame was not refused.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_STREQ(error.what(), "The compositor places every window itself.");
    }
}

} // namespace haylen::platform
