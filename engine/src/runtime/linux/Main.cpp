#include "runtime/linux/Main.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/platform/BoundaryGuard.hpp"
#include "platform/NoticesFolder.hpp"
#include "runtime/PluginViews.hpp"
#include "runtime/Process.hpp"
#include "runtime/RuntimeCapabilities.hpp"
#include "runtime/linux/Accessibility.hpp"
#include "runtime/linux/Links.hpp"
#include "runtime/linux/Services.hpp"
#include "runtime/linux/X11ChildWindows.hpp"
#include "runtime/sdl/KnownGamepads.hpp"
#include "runtime/sdl/Layer.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/linux/Desktop.hpp"
#include "runtime/sdl/linux/Displays.hpp"
#include "runtime/sdl/linux/WaylandDisplays.hpp"
#include "runtime/sdl/linux/WaylandFramePacer.hpp"

namespace haylen::platform::linux {

int Main::run(int argc, char** argv) {
    const auto accessibility = std::make_shared<Accessibility>();
    const auto desktop = std::make_shared<platform::sdl::linux::Desktop>();
    // A window of a Wayland session takes its frames by the frame callbacks of its surface and shows at once, since the compositor takes its frames only once it shows, and screen readers follow the focus of the window that is active and read the GUIs on an output in its window.
    const auto layer = std::make_shared<sdl::Layer>(sdl::Layer{.parts = {.mapGamepads = &sdl::KnownGamepads::add, .start = &platform::sdl::linux::WaylandFramePacer::attach, .releaseWindow = [desktop] { desktop->release(); }, .followFocus = [accessibility](bool focused) { accessibility->setActive(focused); }, .findDisplay = &platform::sdl::linux::Displays::find, .followOutputWindow = [accessibility](std::uint32_t output, const sdl::OutputWindows::Followed& window) { followOutputWindow(*accessibility, output, window); }, .releaseOutputWindow = [accessibility](std::uint32_t output) { releaseOutputWindow(*accessibility, output); }, .showsWindowAtOnce = &platform::sdl::linux::WaylandDisplays::isSession, .raiseWindow = [desktop] { desktop->raise(Process::getCurrent().getCapabilities().get<Links>().takeActivationToken()); }}});
    // clang-format off
    const auto provide = [layer, accessibility, desktop](RuntimePlugin& runtime) {
        runtime.addCapability(layer);
        Services::provide(runtime, accessibility, desktop);
    };
    // clang-format on
    if (const std::optional<std::string_view> missing = Process::start({.name = "sdl", .provide = provide, .openBundledPackage = &Services::openBundledPackage, .openNotices = &NoticesFolder::open})) {
        std::fprintf(stderr, "%.*s\n", static_cast<int>(missing->size()), missing->data());
        return EXIT_FAILURE;
    }

    return sdl::Runtime::run(argc, argv);
}

void Main::followOutputWindow(Accessibility& accessibility, std::uint32_t output, const sdl::OutputWindows::Followed& window) {
    const auto handle = reinterpret_cast<std::uintptr_t>(window.handle);
    Process::getCurrent().getCapabilities().get<X11ChildWindows>().followOutput(output, handle);
    accessibility.followOutput(output, handle, window.pixels, window.pixelDensity);
}

void Main::releaseOutputWindow(Accessibility& accessibility, std::uint32_t output) {
    accessibility.releaseOutput(output);
    const RuntimeCapabilities& capabilities = Process::getCurrent().getCapabilities();
    capabilities.get<PluginViews>().closeOutput(output);
    capabilities.get<X11ChildWindows>().closeOutput(output);
}

} // namespace haylen::platform::linux

int main(int argc, char** argv) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [&] { return haylen::platform::linux::Main::run(argc, argv); });
}
