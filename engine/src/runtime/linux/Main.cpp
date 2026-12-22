#include "runtime/linux/Main.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string_view>

#include "platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"
#include "runtime/linux/Accessibility.hpp"
#include "runtime/linux/Services.hpp"
#include "runtime/sdl/Layer.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/linux/Desktop.hpp"
#include "runtime/sdl/linux/Displays.hpp"
#include "runtime/sdl/linux/WaylandDisplays.hpp"
#include "runtime/sdl/linux/WaylandFramePacer.hpp"

namespace haylen::platform::linux {

int Main::run(int argc, char* argv[]) {
    const auto accessibility = std::make_shared<Accessibility>();
    const auto desktop = std::make_shared<platform::sdl::linux::Desktop>();
    // A window of a Wayland session takes its frames by the frame callbacks of its surface and shows at once, since the compositor takes its frames only once it shows, and screen readers follow the focus of the window that is active and read the GUIs on an output in its window.
    const auto layer = std::make_shared<sdl::Layer>(sdl::Layer{.parts = {.start = &platform::sdl::linux::WaylandFramePacer::attach, .releaseWindow = [desktop] { desktop->release(); }, .followFocus = [accessibility](bool focused) { accessibility->setActive(focused); }, .findDisplay = &platform::sdl::linux::Displays::find, .followOutputWindow = [accessibility](std::uint32_t output, const sdl::OutputWindows::Followed& window) { accessibility->followOutput(output, reinterpret_cast<std::uintptr_t>(window.handle), window.pixels, window.pixelDensity); }, .releaseOutputWindow = [accessibility](std::uint32_t output) { accessibility->releaseOutput(output); }, .showsWindowAtOnce = &platform::sdl::linux::WaylandDisplays::isSession}});
    // clang-format off
    const auto provide = [layer, accessibility, desktop](RuntimePlugin& runtime) {
        runtime.addCapability(layer);
        Services::provide(runtime, accessibility, desktop);
    };
    // clang-format on
    if (const std::optional<std::string_view> missing = Process::start({.name = "sdl", .provide = provide, .openBundledPackage = &Services::openBundledPackage})) {
        std::fprintf(stderr, "%.*s\n", static_cast<int>(missing->size()), missing->data());
        return EXIT_FAILURE;
    }

    return sdl::Runtime::run(argc, argv);
}

} // namespace haylen::platform::linux

int main(int argc, char* argv[]) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [&] { return haylen::platform::linux::Main::run(argc, argv); });
}
