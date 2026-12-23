#pragma once

#include <span>
#include <string>
#include <string_view>

#include <SDL3/SDL_video.h>

#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "runtime/linux/X11Desktop.hpp"
#include "runtime/sdl/linux/WaylandDesktop.hpp"

namespace haylen::platform::sdl::linux {

// The desktop window of a Linux session, which goes to the desktop of X11 or to the one of Wayland as SDL chose the window system. Until SDL started, the window has not opened, and the desktop of X11 keeps what the app asks for its opening.
class Desktop final {
  public:
    // Throws `core::ContractError` with `unsupported` and the reason for a style that the window system keeps from the window.
    static void checkStyle(const WindowStyle& value);
    void applyStyle(const WindowStyle& value);
    static void setBackground(const math::Color& value);
    [[nodiscard]] static math::Rect2D getFrame();
    void setFrame(const math::Rect2D& value);
    void setPassthrough(platform::Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions);
    void startDrag();

    // Brings the window above the others with the keyboard, with the activation token that the desktop gave for it in a Wayland session. Without a token the compositor decides.
    void raise(const std::string& activationToken);
    [[nodiscard]] static DesktopClient::Limits getLimits() noexcept;

    // Why the window of the app takes no child windows of the native views of plugins, which a Wayland compositor places in it only as the subsurfaces of the toolkit that made them, or nothing on X11.
    [[nodiscard]] static std::string_view getChildWindowsMissing() noexcept;
    void watch();
    void update();
    void release() noexcept;

  private:
    static constexpr std::string_view kWaylandChildWindows = "Wayland places no window of a plugin inside the window of the app, so the native views of plugins show on Wayland only as pictures of the stream mode. Use the stream mode, whose frames the plugin draws, or run the app on X11.";

    // Throws `std::runtime_error` while the app has no window.
    [[nodiscard]] static SDL_Window* getWindow();

    platform::linux::X11Desktop x11;
    WaylandDesktop wayland;
};

} // namespace haylen::platform::sdl::linux
