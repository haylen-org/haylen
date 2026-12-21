#pragma once

#include <span>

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
    [[nodiscard]] static DesktopClient::Limits getLimits() noexcept;
    void watch();
    void update();
    void release() noexcept;

  private:
    // Throws `std::runtime_error` while the app has no window.
    [[nodiscard]] static SDL_Window* getWindow();

    platform::linux::X11Desktop x11;
    WaylandDesktop wayland;
};

} // namespace haylen::platform::sdl::linux
