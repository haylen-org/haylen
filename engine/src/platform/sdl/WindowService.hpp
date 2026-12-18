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
    using Answer = std::function<void(SystemAnswer answer)>;

    // What the platform does for the window where SDL does not, which the services of each platform hand the window service. A part that a platform leaves empty takes the behavior of SDL.
    struct Parts {
        // Applies the style of a window on a desktop, which the service holds back while the window fills its screen. A window without a desktop has none.
        std::function<void(const WindowStyle& value)> applyStyle{};

        // Reads and changes the fullscreen of a window that the platform puts on a screen itself, such as the element of a page that holds the canvas.
        std::function<bool()> isFullscreen{};
        std::function<void(bool value, std::string_view display, Answer answer)> setFullscreen{};

        // Tells why the platform keeps the mouse out of a mode, or nothing when it takes it.
        std::function<std::optional<std::string>(platform::Window::MouseMode value)> refuseMouseMode{};

        // Answers once the platform settled a lock of the pointer that SDL asked for, where the platform settles it later, such as during an input of the person.
        std::function<void(Answer answer)> awaitMouseLock{};

        // Draws the pointer of the system the way the mouse mode leaves it, where the system draws it itself.
        std::function<void()> refreshPointer{};

        // Takes away the launch screen or the splash that the platform shows over the window.
        std::function<void(float fadeOutSeconds)> endSplashScreen{};

        // Keeps the screen on, or lets it sleep again, where SDL cannot, such as on a page.
        std::function<void(bool value, Answer answer)> keepScreenOn{};

        // Whether the app may end itself, which the apps of phones, tablets, TVs and pages never do.
        bool canQuit = true;
    };

    explicit WindowService(Parts value);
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
    void applyFullscreen(bool value, Answer answer);
    void enterDesktopFullscreen(std::string_view display, const std::optional<Display::Mode>& mode, Answer answer);
    void coverDisplay(const FullscreenRequest::Destination& destination);
    void applyMouseMode(platform::Window::MouseMode value, Answer answer);
    void applyScreenSaver(bool suspended, Answer answer);
    [[nodiscard]] static std::optional<SDL_DisplayMode> findMode(SDL_DisplayID display, const Display::Mode& mode);
    [[nodiscard]] std::optional<std::string> refuseMouseMode(platform::Window::MouseMode value) const;
    [[nodiscard]] bool applySdlMouseMode(platform::Window::MouseMode value);
    void awaitMouseLock(Answer answer) const;

    static WindowService* current;

    Parts parts;
    std::optional<WindowStyle> style;
    FullscreenRequest fullscreenRequest;

    // The mode of the mouse that SDL holds and the count of its changes, which tells an answer of the system that a newer mode came after it.
    platform::Window::MouseMode appliedMouseMode = platform::Window::MouseMode::Normal;
    std::uint64_t mouseModeChange = 0;
};

} // namespace haylen::platform::sdl
