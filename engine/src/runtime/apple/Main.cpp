#include "runtime/apple/Main.hpp"

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string_view>

#include <TargetConditionals.h>

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/apple/HaylenMain.h"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/apple/Services.hpp"
#include "runtime/sdl/Runtime.hpp"

namespace haylen::platform::apple {

int Main::run(int argc, char** argv) {
    if (const std::optional<std::string_view> missing = Process::start({.name = "sdl", .provide = &Services::provide, .openBundledPackage = &Services::openBundledPackage, .openNotices = &Services::openNotices, .appVariant = Services::getAppVariant()})) {
        std::fprintf(stderr, "%.*s\n", static_cast<int>(missing->size()), missing->data());
        return EXIT_FAILURE;
    }
#if TARGET_OS_IPHONE && !TARGET_OS_MACCATALYST
    Player::getKernel().refuseExit("An app of iOS, iPadOS, tvOS or visionOS ends only when the person or the system ends it.");
#endif
    return sdl::Runtime::run(argc, argv);
}

} // namespace haylen::platform::apple

// Apple apps call this from their main function.
extern "C" int haylen_main(int argc, char** argv) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [&] { return haylen::platform::apple::Main::run(argc, argv); });
}
