#include "runtime/sdl/linux/Desktop.hpp"

#include <stdexcept>

#include "runtime/NativeWindow.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/linux/WaylandDisplays.hpp"

namespace haylen::platform::sdl::linux {

void Desktop::checkStyle(const WindowStyle& value) {
    if (WaylandDisplays::isSession()) {
        WaylandDesktop::checkStyle(value);
    }
}

void Desktop::applyStyle(const WindowStyle& value) {
    if (WaylandDisplays::isSession()) {
        WaylandDesktop::applyStyle(getWindow(), value);
        return;
    }

    x11.setStyle(value);
}

// A Wayland compositor shows only the frames of the app, so its window has no background of its own.
void Desktop::setBackground(const math::Color& value) {
    if (!WaylandDisplays::isSession()) {
        platform::linux::X11Desktop::setBackground(value);
    }
}

math::Rect2D Desktop::getFrame() {
    if (WaylandDisplays::isSession()) {
        return WaylandDesktop::getFrame();
    }

    return platform::linux::X11Desktop::getFrame();
}

void Desktop::setFrame(const math::Rect2D& value) {
    if (WaylandDisplays::isSession()) {
        WaylandDesktop::setFrame(getWindow(), value);
        return;
    }

    x11.setFrame(value);
}

void Desktop::setPassthrough(platform::Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) {
    if (WaylandDisplays::isSession()) {
        wayland.setPassthrough(getWindow(), NativeWindow::getScale(), mode, regions);
        return;
    }

    x11.setPassthrough(mode, regions);
}

void Desktop::startDrag() {
    if (WaylandDisplays::isSession()) {
        wayland.startDrag(getWindow());
        return;
    }

    x11.startDrag();
}

// A Wayland compositor tells no app that it minimized its window and restores the window that it activates, while SDL would take a maximized or fullscreen window out of that state.
void Desktop::raise(const std::string& activationToken) {
    SDL_Window* window = getWindow();
    if (WaylandDisplays::isSession()) {
        if (activationToken.empty() || !wayland.activate(window, activationToken)) {
            SDL_RaiseWindow(window);
        }

        return;
    }

    if ((SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) != 0) {
        SDL_RestoreWindow(window);
    }

    SDL_RaiseWindow(window);
}

// A Wayland compositor places, raises and lists every window itself, while the window manager of X11 follows what the app asks.
DesktopClient::Limits Desktop::getLimits() noexcept {
    if (WaylandDisplays::isSession()) {
        return {.placesWindows = true, .choosesLevels = true, .listsEveryWindow = true};
    }

    return {};
}

std::string_view Desktop::getChildWindowsMissing() noexcept {
    return WaylandDisplays::isSession() ? kWaylandChildWindows : std::string_view();
}

// SDL reports what a Wayland compositor tells of the window and its outputs, while X11 needs a connection of its own.
void Desktop::watch() {
    if (!WaylandDisplays::isSession()) {
        x11.watch();
    }
}

void Desktop::update() {
    if (!WaylandDisplays::isSession()) {
        x11.update();
    }
}

void Desktop::release() noexcept {
    x11.release();
    wayland.release();
}

SDL_Window* Desktop::getWindow() {
    Runtime* runtime = Runtime::find();
    if (runtime == nullptr) {
        throw std::runtime_error("The app has no window yet.");
    }

    return runtime->getWindow().get();
}

} // namespace haylen::platform::sdl::linux
