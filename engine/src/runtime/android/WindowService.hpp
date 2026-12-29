#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/platform/WindowProvider.hpp"

namespace haylen::platform::android {

class Activity;
class Pointer;
class Runtime;

// Provides `haylen.platform.Window` for the surface of the `GameActivity` that `Runtime` runs, with the cursor and the mouse modes of `Pointer`. The window always fills the screen, so it is always fullscreen and has no title and no style.
class WindowService final : public WindowProvider {
  public:
    WindowService(std::shared_ptr<Activity> reporter, std::shared_ptr<Runtime> frames, std::shared_ptr<Pointer> mouse);

    WindowService(const WindowService&) = delete;
    WindowService& operator=(const WindowService&) = delete;

    void openFor(gpu::Api api) override;
    [[nodiscard]] gpu::Api getApi() noexcept override;
    [[nodiscard]] bool hasArea() noexcept override;
    [[nodiscard]] GpuSurface getSurface() override;
    [[nodiscard]] bool isContextLost() noexcept override;
    void renewContext() override;
    void closeSurface() noexcept override;
    [[nodiscard]] math::Vec2 getFramebufferSize() noexcept override;
    [[nodiscard]] float getPixelDensity() noexcept override;
    [[nodiscard]] bool isFullscreen() noexcept override;
    void enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) override;
    void leaveFullscreen(HaylenCallback answer) noexcept override;
    void setTitle(std::string_view value) noexcept override;
    void setCursor(WindowClient::Cursor value) noexcept override;
    void setMouseMode(WindowClient::MouseMode mode, const WindowClient::MouseModeOptions& options, HaylenCallback answer) noexcept override;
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
    void setVsync(bool value) noexcept override;
    void setMaxPixelDensity(float cap) noexcept override;

  private:
    std::shared_ptr<Activity> activity;
    std::shared_ptr<Runtime> runtime;
    std::shared_ptr<Pointer> pointer;
};

} // namespace haylen::platform::android
