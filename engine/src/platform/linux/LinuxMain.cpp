#include "platform/linux/LinuxMain.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string_view>

#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#include "platform/linux/LinuxAccessibility.hpp"
#include "platform/linux/LinuxServices.hpp"
#include "platform/sdl/Layer.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/linux/LinuxDesktop.hpp"
#include "platform/sdl/linux/LinuxDisplays.hpp"
#include "platform/sdl/linux/WaylandDisplays.hpp"
#include "platform/sdl/linux/WaylandFramePacer.hpp"

namespace haylen::platform {

int LinuxMain::run(int argc, char* argv[]) {
    const auto accessibility = std::make_shared<LinuxAccessibility>();
    const auto desktop = std::make_shared<sdl::LinuxDesktop>();
    // A window of a Wayland session takes its frames by the frame callbacks of its surface and shows at once, since the compositor takes its frames only once it shows, and screen readers follow the focus of the window that is active.
    const auto layer = std::make_shared<sdl::Layer>(sdl::Layer{.parts = {.start = &sdl::WaylandFramePacer::attach, .releaseWindow = [desktop] { desktop->release(); }, .followFocus = [accessibility](bool focused) { accessibility->setActive(focused); }, .findDisplay = &sdl::LinuxDisplays::find, .showsWindowAtOnce = &sdl::WaylandDisplays::isSession}});
    // clang-format off
    const auto provide = [layer, accessibility, desktop](RuntimePlugin& runtime) {
        runtime.addCapability(layer);
        LinuxServices::provide(runtime, accessibility, desktop);
    };
    // clang-format on
    if (const std::optional<std::string_view> missing = Process::start({.name = "sdl", .provide = provide, .openBundledPackage = &LinuxServices::openBundledPackage})) {
        std::fprintf(stderr, "%.*s\n", static_cast<int>(missing->size()), missing->data());
        return EXIT_FAILURE;
    }

    return sdl::Runtime::run(argc, argv);
}

} // namespace haylen::platform

int main(int argc, char* argv[]) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [&] { return haylen::platform::LinuxMain::run(argc, argv); });
}
