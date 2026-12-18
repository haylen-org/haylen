#include "platform/sdl/linux/LinuxDisplays.hpp"

#include <stdexcept>

#include "platform/linux/LinuxDesktop.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/Window.hpp"
#include "platform/sdl/linux/WaylandDisplays.hpp"

namespace haylen::platform::sdl {

std::vector<Display> LinuxDisplays::read() {
    if (WaylandDisplays::isSession()) {
        return WaylandDisplays::read();
    }

    return LinuxDesktop::getDisplays();
}

std::string LinuxDisplays::getWindowDisplayId() {
    if (!WaylandDisplays::isSession()) {
        return LinuxDesktop::getWindowDisplayId();
    }

    Runtime* runtime = Runtime::find();
    if (runtime == nullptr) {
        throw std::runtime_error("The app has no window, so no display shows it.");
    }

    return WaylandDisplays::findWindowDisplay(runtime->getWindow().get());
}

SDL_DisplayID LinuxDisplays::find(const Display& display) {
    if (WaylandDisplays::isSession()) {
        return WaylandDisplays::find(display);
    }

    return Window::findDisplay(display);
}

} // namespace haylen::platform::sdl
