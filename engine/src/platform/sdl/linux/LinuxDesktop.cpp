#include "platform/sdl/linux/LinuxDesktop.hpp"

#include <stdexcept>

#include "platform/NativeWindow.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/linux/WaylandDisplays.hpp"

namespace haylen::platform::sdl {

void LinuxDesktop::checkStyle(const WindowStyle& value) {
    if (WaylandDisplays::isSession()) {
        WaylandDesktop::checkStyle(value);
    }
}

void LinuxDesktop::applyStyle(const WindowStyle& value) {
    if (WaylandDisplays::isSession()) {
        WaylandDesktop::applyStyle(getWindow(), value);
        return;
    }

    x11.setStyle(value);
}

// A Wayland compositor shows only the frames of the app, so its window has no background of its own.
void LinuxDesktop::setBackground(const math::Color& value) {
    if (!WaylandDisplays::isSession()) {
        X11Desktop::setBackground(value);
    }
}

math::Rect2D LinuxDesktop::getFrame() {
    if (WaylandDisplays::isSession()) {
        return WaylandDesktop::getFrame();
    }

    return X11Desktop::getFrame();
}

void LinuxDesktop::setFrame(const math::Rect2D& value) {
    if (WaylandDisplays::isSession()) {
        WaylandDesktop::setFrame(getWindow(), value);
        return;
    }

    x11.setFrame(value);
}

void LinuxDesktop::setPassthrough(platform::Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) {
    if (WaylandDisplays::isSession()) {
        wayland.setPassthrough(getWindow(), NativeWindow::getScale(), mode, regions);
        return;
    }

    x11.setPassthrough(mode, regions);
}

void LinuxDesktop::startDrag() {
    if (WaylandDisplays::isSession()) {
        wayland.startDrag(getWindow());
        return;
    }

    x11.startDrag();
}

// A Wayland compositor places, raises and lists every window itself, while the window manager of X11 follows what the app asks.
DesktopClient::Limits LinuxDesktop::getLimits() noexcept {
    if (WaylandDisplays::isSession()) {
        return {.placesWindows = true, .choosesLevels = true, .listsEveryWindow = true};
    }

    return {};
}

// SDL reports what a Wayland compositor tells of the window and its outputs, while X11 needs a connection of its own.
void LinuxDesktop::watch() {
    if (!WaylandDisplays::isSession()) {
        x11.watch();
    }
}

void LinuxDesktop::update() {
    if (!WaylandDisplays::isSession()) {
        x11.update();
    }
}

void LinuxDesktop::release() noexcept {
    x11.release();
    wayland.release();
}

SDL_Window* LinuxDesktop::getWindow() {
    Runtime* runtime = Runtime::find();
    if (runtime == nullptr) {
        throw std::runtime_error("The app has no window yet.");
    }

    return runtime->getWindow().get();
}

} // namespace haylen::platform::sdl
