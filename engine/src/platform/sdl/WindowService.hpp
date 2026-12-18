#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include <SDL3/SDL_video.h>

#include "haylen/platform/Display.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowProvider.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "platform/sdl/FullscreenRequest.hpp"

namespace haylen::platform::sdl {

// Provides `haylen.platform.Window` for the window that SDL opens, which the engine reaches only while the runtime of the process plays.
class WindowService final : public WindowProvider {
  public:
    // A window on a desktop takes its style through the function, which the service holds back while the window fills its screen, while a window without a desktop has none.
    explicit WindowService(std::function<void(const WindowStyle& value)> applyStyle = {});
    ~WindowService() override;

    WindowService(const WindowService&) = delete;
    WindowService& operator=(const WindowService&) = delete;

    // The window service of the process, which the runtime tells when the window entered or left fullscreen.
    [[nodiscard]] static WindowService* find() noexcept {
        return current;
    }

    // Gives the window the style the app asked for, or keeps it for the moment the window leaves fullscreen.
    void setStyle(const WindowStyle& value);

    // Follows the window as SDL reports that it entered or left fullscreen, whoever asked for it, and answers the request of the app that waited for that mode.
    void followFullscreen(bool entered);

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
    using Answer = std::function<void(SystemAnswer answer)>;

    void applyFullscreen(bool value, Answer answer);
    void enterDesktopFullscreen(std::string_view display, const std::optional<Display::Mode>& mode, Answer answer);
    void coverDisplay(const FullscreenRequest::Destination& destination);
    void applyMouseMode(platform::Window::MouseMode value, Answer answer);
    void applyScreenSaver(bool suspended, Answer answer);
    [[nodiscard]] static std::optional<SDL_DisplayMode> findMode(SDL_DisplayID display, const Display::Mode& mode);
    [[nodiscard]] static std::optional<std::string> refuseMouseMode(platform::Window::MouseMode value);
    [[nodiscard]] bool applySdlMouseMode(platform::Window::MouseMode value);
    static void awaitMouseLock(Answer answer);

    static WindowService* current;

    std::function<void(const WindowStyle& value)> styler;
    std::optional<WindowStyle> style;
    FullscreenRequest fullscreenRequest;

    // The mode of the mouse that SDL holds and the count of its changes, which tells an answer of the system that a newer mode came after it.
    platform::Window::MouseMode appliedMouseMode = platform::Window::MouseMode::Normal;
    std::uint64_t mouseModeChange = 0;
};

} // namespace haylen::platform::sdl
