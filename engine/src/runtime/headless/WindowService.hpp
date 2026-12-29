#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/platform/WindowProvider.hpp"

namespace haylen::platform::headless {

class Device;

// The window of the headless device as `haylen.platform.Window` hands it to the engine, which opens for the API `port` alone, whose null devices draw it.
class WindowService final : public WindowProvider {
  public:
    explicit WindowService(Device& owner) noexcept : device(owner) {}

    void openFor(gpu::Api value) override;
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
    Device& device;
};

} // namespace haylen::platform::headless
