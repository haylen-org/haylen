#include "platform/sdl/linux/LinuxDesktop.hpp"

#include <stdexcept>

#include "platform/NativeWindow.hpp"
#include "platform/linux/X11Desktop.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/linux/WaylandDesktop.hpp"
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

    X11Desktop::setStyle(value);
}

// A Wayland compositor shows only the frames of the app, so its window has no background of its own.
void LinuxDesktop::setBackground(const math::Color& value) {
    if (!WaylandDisplays::isSession()) {
        X11Desktop::setBackground(value);
    }
}

math::Rect LinuxDesktop::getFrame() {
    if (WaylandDisplays::isSession()) {
        return WaylandDesktop::getFrame();
    }

    return X11Desktop::getFrame();
}

void LinuxDesktop::setFrame(const math::Rect& value) {
    if (WaylandDisplays::isSession()) {
        WaylandDesktop::setFrame(getWindow(), value);
        return;
    }

    X11Desktop::setFrame(value);
}

void LinuxDesktop::setPassthrough(platform::Window::Passthrough mode, std::span<const math::Polygon::Outline> regions) {
    if (WaylandDisplays::isSession()) {
        WaylandDesktop::setPassthrough(getWindow(), NativeWindow::getScale(), mode, regions);
        return;
    }

    X11Desktop::setPassthrough(mode, regions);
}

void LinuxDesktop::startDrag() {
    if (WaylandDisplays::isSession()) {
        WaylandDesktop::startDrag(getWindow());
        return;
    }

    X11Desktop::startDrag();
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
        X11Desktop::watch();
    }
}

void LinuxDesktop::update() {
    if (!WaylandDisplays::isSession()) {
        X11Desktop::update();
    }
}

void LinuxDesktop::release() noexcept {
    X11Desktop::release();
    WaylandDesktop::release();
}

SDL_Window* LinuxDesktop::getWindow() {
    Runtime* runtime = Runtime::find();
    if (runtime == nullptr) {
        throw std::runtime_error("The app has no window yet.");
    }

    return runtime->getWindow().get();
}

} // namespace haylen::platform::sdl
