#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/platform/WindowProvider.hpp"

namespace haylen::platform {

class AndroidActivity;
class AndroidPointer;
class AndroidRuntime;

// Provides `haylen.platform.Window` for the surface of the `GameActivity` that `AndroidRuntime` runs, with the cursor and the mouse modes of `AndroidPointer`. The window always fills the screen, so it is always fullscreen and has no title and no style.
class AndroidWindowService final : public WindowProvider {
  public:
    AndroidWindowService(std::shared_ptr<AndroidActivity> reporter, std::shared_ptr<AndroidRuntime> frames, std::shared_ptr<AndroidPointer> mouse);

    AndroidWindowService(const AndroidWindowService&) = delete;
    AndroidWindowService& operator=(const AndroidWindowService&) = delete;

    void openFor(GpuApi api) override;
    [[nodiscard]] GpuApi getApi() noexcept override;
    [[nodiscard]] bool hasArea() noexcept override;
    [[nodiscard]] GpuSurface getSurface() override;
    [[nodiscard]] bool isContextLost() noexcept override;
    void renewContext() override;
    void closeSurface() noexcept override;
    [[nodiscard]] math::Vec2 getFramebufferSize() noexcept override;
    [[nodiscard]] float getDpiScale() noexcept override;
    [[nodiscard]] bool isFullscreen() noexcept override;
    void enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) override;
    void leaveFullscreen(HaylenCallback answer) noexcept override;
    void setTitle(std::string_view value) noexcept override;
    void setCursor(WindowClient::Cursor value) noexcept override;
    void setMouseMode(WindowClient::MouseMode mode, HaylenCallback answer) noexcept override;
    [[nodiscard]] bool canBeTransparent() noexcept override;
    [[nodiscard]] bool isTakingFrames() noexcept override;
    void requestClose() noexcept override;
    void close() noexcept override;
    [[nodiscard]] bool canQuit() noexcept override;
    void endSplashScreen(float fadeOutSeconds) noexcept override;
    [[nodiscard]] bool pumpHaltedEvents() noexcept override;
    void setFocusable(bool value) noexcept override;
    void suspendScreenSaver(HaylenCallback answer) noexcept override;
    void resumeScreenSaver(HaylenCallback answer) noexcept override;
    void setFrameRate(std::int32_t framesPerSecond) noexcept override;
    void setMaxPixelDensity(float cap) noexcept override;

  private:
    std::shared_ptr<AndroidActivity> activity;
    std::shared_ptr<AndroidRuntime> runtime;
    std::shared_ptr<AndroidPointer> pointer;
};

} // namespace haylen::platform
