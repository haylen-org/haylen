#include "platform/apple/AppleMain.hpp"

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string_view>

#include <TargetConditionals.h>

#include "haylen/platform/apple/HaylenMain.h"
#include "platform/BoundaryGuard.hpp"
#include "platform/CrashReportsService.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/apple/AppleServices.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/apple/AppleApplication.hpp"

namespace haylen::platform {

int AppleMain::run(int argc, char* argv[]) {
    if (const std::optional<std::string_view> missing = Process::start({.name = "sdl", .capabilities = {&CrashReportsService::install}, .createServices = &AppleServices::create})) {
        std::fprintf(stderr, "%.*s\n", static_cast<int>(missing->size()), missing->data());
        return EXIT_FAILURE;
    }
#if TARGET_OS_IPHONE && !TARGET_OS_MACCATALYST
    Player::getKernel().refuseExit("An app of iOS, iPadOS, tvOS or visionOS ends only when the person or the system ends it.");
#endif
    return sdl::Runtime::run(argc, argv, sdl::AppleApplication::getRuntimeParts());
}

} // namespace haylen::platform

// Apple apps call this from their main function after registering their native HaylenBridge handlers.
extern "C" int haylen_main(int argc, char* argv[]) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [&] { return haylen::platform::AppleMain::run(argc, argv); });
}
