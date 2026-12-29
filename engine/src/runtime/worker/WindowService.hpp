#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>

#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowProvider.hpp"
#include "runtime/web/Page.hpp"

namespace haylen::platform::worker {

// Provides `haylen.platform.Window` for the Worker mode of the web, whose window is the `OffscreenCanvas` of the worker and whose page owns everything of the document: the cursor, the title, fullscreen, the pointer lock and the wake lock, which the service asks for through the page.
class WindowService final : public WindowProvider {
  public:
    explicit WindowService(std::shared_ptr<platform::web::Page> value);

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
    [[nodiscard]] static std::string_view toCssCursor(platform::Window::Cursor value) noexcept;
    void showCursor();

    std::shared_ptr<platform::web::Page> page;
    platform::Window::Cursor cursor = platform::Window::Cursor::Default;

    // The mode of the mouse that the page holds, whether it reports the raw movement, and the count of its changes, which tells an answer of the browser that a newer mode came after it.
    platform::Window::MouseMode appliedMouseMode = platform::Window::MouseMode::Normal;
    bool appliedMouseRaw = false;
    std::uint64_t mouseModeChange = 0;
};

} // namespace haylen::platform::worker
