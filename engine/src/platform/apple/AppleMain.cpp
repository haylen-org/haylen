#include "platform/apple/AppleMain.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string_view>

#include <TargetConditionals.h>

#include "haylen/platform/apple/HaylenMain.h"
#include "platform/BoundaryGuard.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/apple/AppleServices.hpp"
#include "platform/sdl/Layer.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/apple/AppleApplication.hpp"

namespace haylen::platform {

int AppleMain::run(int argc, char* argv[]) {
    const auto layer = std::make_shared<sdl::Layer>(sdl::Layer{.parts = sdl::AppleApplication::getRuntimeParts()});
    // clang-format off
    const auto provide = [layer](RuntimePlugin& runtime) {
        runtime.addCapability(layer);
        AppleServices::provide(runtime);
    };
    // clang-format on
    if (const std::optional<std::string_view> missing = Process::start({.name = "sdl", .provide = provide, .openBundledPackage = &AppleServices::openBundledPackage})) {
        std::fprintf(stderr, "%.*s\n", static_cast<int>(missing->size()), missing->data());
        return EXIT_FAILURE;
    }
#if TARGET_OS_IPHONE && !TARGET_OS_MACCATALYST
    Player::getKernel().refuseExit("An app of iOS, iPadOS, tvOS or visionOS ends only when the person or the system ends it.");
#endif
    return sdl::Runtime::run(argc, argv);
}

} // namespace haylen::platform

// Apple apps call this from their main function after registering their native HaylenBridge handlers.
extern "C" int haylen_main(int argc, char* argv[]) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [&] { return haylen::platform::AppleMain::run(argc, argv); });
}
