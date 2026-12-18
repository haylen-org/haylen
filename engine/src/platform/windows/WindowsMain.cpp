#include "platform/windows/WindowsMain.hpp"

#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>

#include <windows.h>

#include "platform/BoundaryGuard.hpp"
#include "platform/CrashReportsService.hpp"
#include "platform/Process.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/windows/WindowsServices.hpp"

namespace haylen::platform {

int WindowsMain::run(int argc, char* argv[]) {
    if (const std::optional<std::string_view> missing = Process::start({.name = "sdl", .capabilities = {&CrashReportsService::install}, .createServices = &WindowsServices::create})) {
        const std::string text(*missing);
        MessageBoxA(nullptr, text.c_str(), nullptr, MB_OK | MB_ICONERROR);
        return EXIT_FAILURE;
    }

    return sdl::Runtime::run(argc, argv);
}

} // namespace haylen::platform

// Windows apps run in the windows subsystem, and SDL reads their command line as UTF-8.
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [] { return haylen::platform::WindowsMain::run(__argc, __argv); });
}
