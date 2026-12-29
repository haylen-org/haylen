#include "runtime/windows/Main.hpp"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <windows.h>

#include <objbase.h>

#include "haylen/platform/BoundaryGuard.hpp"
#include "platform/NoticesFolder.hpp"
#include "runtime/PluginViews.hpp"
#include "runtime/Process.hpp"
#include "runtime/RuntimeCapabilities.hpp"
#include "runtime/sdl/KnownGamepads.hpp"
#include "runtime/sdl/Layer.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/windows/Accessibility.hpp"
#include "runtime/windows/ChildWindows.hpp"
#include "runtime/windows/Desktop.hpp"
#include "runtime/windows/Services.hpp"

namespace haylen::platform::windows {

// The frame thread, which is the thread of the window, is a single-threaded apartment of COM from the start of the process until it ends, so SDL, the services of the platform and the engine parts of plugins call COM and the Windows Runtime there without joining one, and the messages that SDL takes in every frame deliver the calls that reach its objects.
int Main::run(int argc, char** argv) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) {
        MessageBoxA(nullptr, "Windows could not prepare the thread of the window of the app.", nullptr, MB_OK | MB_ICONERROR);
        return EXIT_FAILURE;
    }

    const auto layer = std::make_shared<sdl::Layer>(sdl::Layer{.parts = {.prepare = &Main::prepare, .mapGamepads = &sdl::KnownGamepads::add, .followOutputWindow = &Main::followOutputWindow, .releaseOutputWindow = &Main::releaseOutputWindow, .raiseWindow = &Desktop::raise}});
    // clang-format off
    const auto provide = [layer](RuntimePlugin& runtime) {
        runtime.addCapability(layer);
        Services::provide(runtime);
    };
    // clang-format on
    if (const std::optional<std::string_view> missing = Process::start({.name = "sdl", .provide = provide, .openBundledPackage = &Services::openBundledPackage, .openNotices = &NoticesFolder::open})) {
        const std::string text(*missing);
        MessageBoxA(nullptr, text.c_str(), nullptr, MB_OK | MB_ICONERROR);
        return EXIT_FAILURE;
    }

    return sdl::Runtime::run(argc, argv);
}

// SDL makes the process aware of the DPI of each monitor as it starts, while the player reads the monitors before, so the process is aware from the start and the monitors have the coordinates of the window.
void Main::prepare() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
}

// The window of an output holds the native views and the elements of the GUIs on the output for UI Automation while it lives, and the views end before it goes.
void Main::followOutputWindow(std::uint32_t output, const sdl::OutputWindows::Followed& window) {
    const RuntimeCapabilities& capabilities = Process::getCurrent().getCapabilities();
    capabilities.get<ChildWindows>().followOutput(output, static_cast<HWND>(window.handle));
    capabilities.get<Accessibility>().addOutputWindow(output, static_cast<HWND>(window.handle));
}

void Main::releaseOutputWindow(std::uint32_t output) {
    const RuntimeCapabilities& capabilities = Process::getCurrent().getCapabilities();
    capabilities.get<Accessibility>().removeOutputWindow(output);
    capabilities.get<PluginViews>().closeOutput(output);
    capabilities.get<ChildWindows>().closeOutput(output);
}

} // namespace haylen::platform::windows

// Windows apps run in the windows subsystem, and SDL reads their command line as UTF-8.
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [] { return haylen::platform::windows::Main::run(__argc, __argv); });
}
