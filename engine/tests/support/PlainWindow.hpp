#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/GpuApi.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/GpuSurfaceKind.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/WindowProvider.hpp"
#include "platform/ContractAnswers.hpp"

namespace haylen::test {

// A window of a port that shows nothing and has no input or sound, with a framebuffer of 64 pixels on each side that every graphics API opens as a surface of the kind `port`, and that refuses fullscreen, the modes of the mouse and keeping the screen on. A test derives from it to record what it asks of the window.
class PlainWindow : public platform::WindowProvider {
  public:
    static constexpr std::int32_t kSide = 64;

    void openFor(platform::GpuApi value) override {
        api = value;
    }

    [[nodiscard]] platform::GpuApi getApi() noexcept override {
        return api;
    }

    [[nodiscard]] bool hasArea() noexcept override {
        return true;
    }

    [[nodiscard]] platform::GpuSurface getSurface() override {
        return {.kind = platform::GpuSurfaceKind::Port, .width = kSide, .height = kSide, .windowWidth = kSide, .windowHeight = kSide, .sampleCount = 1, .vsync = true};
    }

    [[nodiscard]] bool isContextLost() noexcept override {
        return false;
    }

    void renewContext() override {}

    void closeSurface() noexcept override {
        api = platform::GpuApi::None;
    }

    [[nodiscard]] math::Vec2 getFramebufferSize() noexcept override {
        return {static_cast<float>(kSide), static_cast<float>(kSide)};
    }

    [[nodiscard]] float getDpiScale() noexcept override {
        return 1.0F;
    }

    [[nodiscard]] bool isFullscreen() noexcept override {
        return false;
    }

    void enterFullscreen(const platform::WindowClient::FullscreenTarget&, HaylenCallback answer) override {
        platform::ContractAnswers::hold(answer)({.state = platform::SystemAnswer::State::Unsupported});
    }

    void leaveFullscreen(HaylenCallback answer) noexcept override {
        platform::ContractAnswers::hold(answer)({.state = platform::SystemAnswer::State::Granted});
    }

    void setTitle(std::string_view) noexcept override {}

    void setCursor(platform::WindowClient::Cursor) noexcept override {}

    void setMouseMode(platform::WindowClient::MouseMode, const platform::WindowClient::MouseModeOptions&, HaylenCallback answer) noexcept override {
        platform::ContractAnswers::hold(answer)({.state = platform::SystemAnswer::State::Unsupported});
    }

    [[nodiscard]] bool canBeTransparent() noexcept override {
        return false;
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
        platform::ContractAnswers::hold(answer)({.state = platform::SystemAnswer::State::Unsupported});
    }

    void resumeScreenSaver(HaylenCallback answer) noexcept override {
        platform::ContractAnswers::hold(answer)({.state = platform::SystemAnswer::State::Granted});
    }

    void setFrameRate(std::int32_t) noexcept override {}

    void setMaxPixelDensity(float) noexcept override {}

  private:
    platform::GpuApi api = platform::GpuApi::None;
};

} // namespace haylen::test
