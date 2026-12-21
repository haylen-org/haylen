#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/gpu/Device.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/FullscreenTarget.hpp"
#include "haylen/platform/GpuApi.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "haylen/platform/WindowProvider.hpp"
#include "platform/ContractAnswers.hpp"
#include "platform/ContractWindow.hpp"

namespace haylen::platform {

class WindowContractTest : public ::testing::Test {
  protected:
    // A window that records what the engine asks of it and answers every request with the answer that the test gives it.
    class Recorder final : public WindowProvider {
      public:
        void openFor(GpuApi value) override {
            api = value;
        }

        [[nodiscard]] GpuApi getApi() noexcept override {
            return api;
        }

        [[nodiscard]] bool hasArea() noexcept override {
            return true;
        }

        [[nodiscard]] GpuSurface getSurface() override {
            return {.kind = GpuSurfaceKind::Gl, .width = 1280, .height = 720, .windowWidth = 1280, .windowHeight = 720, .sampleCount = 4, .vsync = true, .detached = true};
        }

        [[nodiscard]] bool isContextLost() noexcept override {
            return false;
        }

        void renewContext() override {
            ++renewals;
        }

        void closeSurface() noexcept override {
            api = GpuApi::None;
        }

        [[nodiscard]] math::Vec2 getFramebufferSize() noexcept override {
            return {1280.0F, 720.0F};
        }

        [[nodiscard]] float getDpiScale() noexcept override {
            return 2.0F;
        }

        [[nodiscard]] bool isFullscreen() noexcept override {
            return false;
        }

        void enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) override {
            display = std::string(target.display);
            mode = ContractWindow::readMode(target);
            ContractAnswers::hold(answer)(reply);
        }

        void leaveFullscreen(HaylenCallback answer) noexcept override {
            ContractAnswers::hold(answer)(reply);
        }

        void setTitle(std::string_view value) noexcept override {
            title = std::string(value);
        }

        void setCursor(WindowClient::Cursor value) noexcept override {
            cursor = ContractWindow::read(value);
        }

        void setMouseMode(WindowClient::MouseMode value, const WindowClient::MouseModeOptions& options, HaylenCallback answer) noexcept override {
            mouseMode = ContractWindow::read(value);
            mouseRaw = options.raw;
            ContractAnswers::hold(answer)(reply);
        }

        [[nodiscard]] bool canBeTransparent() noexcept override {
            return true;
        }

        [[nodiscard]] bool isTakingFrames() noexcept override {
            return true;
        }

        void requestClose() noexcept override {}

        void close() noexcept override {}

        [[nodiscard]] bool canQuit() noexcept override {
            return true;
        }

        void endSplashScreen(float) noexcept override {}

        [[nodiscard]] bool pumpHaltedEvents() noexcept override {
            return false;
        }

        void setFocusable(bool) noexcept override {}

        void suspendScreenSaver(HaylenCallback answer) noexcept override {
            ContractAnswers::hold(answer)(reply);
        }

        void resumeScreenSaver(HaylenCallback answer) noexcept override {
            ContractAnswers::hold(answer)(reply);
        }

        void setFrameRate(std::int32_t value) noexcept override {
            frameRate = value;
        }

        void setMaxPixelDensity(float) noexcept override {}

        SystemAnswer reply{.state = SystemAnswer::State::Granted};
        std::string display;
        std::optional<Display::Mode> mode;
        std::string title;
        Window::Cursor cursor = Window::Cursor::Default;
        Window::MouseMode mouseMode = Window::MouseMode::Normal;
        bool mouseRaw = false;
        std::int32_t frameRate = 0;
        GpuApi api = GpuApi::None;
        int renewals = 0;
    };

    Recorder window;
    WindowClient client = window.getClient();
    std::optional<SystemAnswer> heard;
};

TEST_F(WindowContractTest, HandsTheDisplayAndTheModeOfAFullscreenThroughTheContract) {
    const Display::Mode exclusive{.width = 2560, .height = 1440, .refreshRate = 120.0F, .scale = 2.0F};
    const FullscreenTarget target{.display = {.id = "side-id", .bounds = {}, .workArea = {}}, .mode = exclusive};

    client.enterFullscreen(ContractWindow::write(target), ContractAnswers::make([this](SystemAnswer value) { heard = value; }));

    EXPECT_EQ(window.display, "side-id");
    ASSERT_TRUE(window.mode.has_value());
    EXPECT_EQ(*window.mode, exclusive);
    ASSERT_TRUE(heard.has_value());
    EXPECT_EQ(heard->state, SystemAnswer::State::Granted);
}

TEST_F(WindowContractTest, LeavesTheModeToTheSystemForAFullscreenWithoutOne) {
    client.enterFullscreen(ContractWindow::write(FullscreenTarget{.display = {.id = "main-id", .bounds = {}, .workArea = {}}}), ContractAnswers::make([this](SystemAnswer value) { heard = value; }));

    EXPECT_EQ(window.display, "main-id");
    EXPECT_FALSE(window.mode.has_value());
}

TEST_F(WindowContractTest, HandsTheRefusalOfAMouseModeBackToTheEngine) {
    window.reply = {.state = SystemAnswer::State::Unsupported, .message = "The window has no pointer to lock."};

    client.setMouseMode(ContractWindow::write(Window::MouseMode::Locked), {.raw = true}, ContractAnswers::make([this](SystemAnswer value) { heard = value; }));

    EXPECT_EQ(window.mouseMode, Window::MouseMode::Locked);
    EXPECT_TRUE(window.mouseRaw);
    ASSERT_TRUE(heard.has_value());
    EXPECT_EQ(heard->state, SystemAnswer::State::Unsupported);
    EXPECT_EQ(heard->message, "The window has no pointer to lock.");
}

TEST_F(WindowContractTest, KeepsEveryCursorThroughTheContract) {
    for (const auto& [name, cursor] : core::EnumNames<Window::Cursor>::kNames) {
        client.setCursor(ContractWindow::write(cursor));

        EXPECT_EQ(window.cursor, cursor) << name;
    }
}

TEST_F(WindowContractTest, HandsTheWindowItselfThroughTheContract) {
    client.setTitle("Board");
    client.setFrameRate(30);

    EXPECT_EQ(window.title, "Board");
    EXPECT_EQ(window.frameRate, 30);
    EXPECT_EQ(client.getFramebufferSize(), (math::Vec2{1280.0F, 720.0F}));
    EXPECT_FLOAT_EQ(client.getDpiScale(), 2.0F);
    EXPECT_TRUE(client.canBeTransparent());
}

TEST_F(WindowContractTest, OpensTheSurfaceOfEveryGraphicsApiThroughTheContract) {
    for (const auto& [name, api] : core::EnumNames<gpu::Device::Api>::kNames) {
        client.openFor(ContractWindow::write(api));

        EXPECT_EQ(ContractWindow::read(client.getApi()), api) << name;
    }

    client.closeSurface();

    EXPECT_EQ(window.api, GpuApi::None);
}

TEST_F(WindowContractTest, HandsTheSurfaceOfTheWindowWithoutItsDrawableThroughTheContract) {
    client.openFor(ContractWindow::write(gpu::Device::Api::OpenGlEs));
    client.renewContext();

    const GpuSurface surface = client.getSurface();

    EXPECT_EQ(window.renewals, 1);
    EXPECT_EQ(surface.kind, GpuSurfaceKind::Gl);
    EXPECT_EQ(surface.sampleCount, 4);
    EXPECT_TRUE(surface.detached);
}

} // namespace haylen::platform
