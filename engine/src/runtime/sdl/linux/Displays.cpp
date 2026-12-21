#include "runtime/sdl/linux/Displays.hpp"

#include <stdexcept>

#include "runtime/linux/X11Desktop.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/Window.hpp"
#include "runtime/sdl/linux/WaylandDisplays.hpp"

namespace haylen::platform::sdl::linux {

std::vector<Display> Displays::read() {
    if (WaylandDisplays::isSession()) {
        return WaylandDisplays::read();
    }

    return platform::linux::X11Desktop::getDisplays();
}

std::string Displays::getWindowDisplayId() {
    if (!WaylandDisplays::isSession()) {
        return platform::linux::X11Desktop::getWindowDisplayId();
    }

    Runtime* runtime = Runtime::find();
    if (runtime == nullptr) {
        throw std::runtime_error("The app has no window, so no display shows it.");
    }

    return WaylandDisplays::findWindowDisplay(runtime->getWindow().get());
}

SDL_DisplayID Displays::find(const Display& display) {
    if (WaylandDisplays::isSession()) {
        return WaylandDisplays::find(display);
    }

    return Window::findDisplay(display);
}

} // namespace haylen::platform::sdl::linux
