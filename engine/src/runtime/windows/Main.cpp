#include "runtime/windows/Main.hpp"

#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <windows.h>

#include "platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"
#include "runtime/sdl/Layer.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/windows/Services.hpp"

namespace haylen::platform::windows {

int Main::run(int argc, char* argv[]) {
    const auto layer = std::make_shared<sdl::Layer>(sdl::Layer{.parts = {.prepare = &Main::prepare}});
    // clang-format off
    const auto provide = [layer](RuntimePlugin& runtime) {
        runtime.addCapability(layer);
        Services::provide(runtime);
    };
    // clang-format on
    if (const std::optional<std::string_view> missing = Process::start({.name = "sdl", .provide = provide, .openBundledPackage = &Services::openBundledPackage})) {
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

} // namespace haylen::platform::windows

// Windows apps run in the windows subsystem, and SDL reads their command line as UTF-8.
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [] { return haylen::platform::windows::Main::run(__argc, __argv); });
}
