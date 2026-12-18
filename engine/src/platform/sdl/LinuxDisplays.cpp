#include "platform/sdl/LinuxDisplays.hpp"

#include <stdexcept>

#include "platform/linux/LinuxDesktop.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/WaylandDisplays.hpp"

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

} // namespace haylen::platform::sdl
