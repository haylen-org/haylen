#include "platform/web/WebMain.hpp"

#include <cstdlib>
#include <optional>
#include <string_view>

#include <emscripten/emscripten.h>

#include "haylen/core/Log.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/web/WebServices.hpp"
#include "platform/worker/Runtime.hpp"

// clang-format off
EM_JS(int, haylen_js_hosted_in_worker, (), {
    return Module.haylenRuntime.hostedInWorker ? 1 : 0;
});
// clang-format on

namespace haylen::platform {

int WebMain::run(int argc, char* argv[]) {
    const bool hostedInWorker = haylen_js_hosted_in_worker() != 0;
    if (const std::optional<std::string_view> missing = Process::start({.name = hostedInWorker ? "worker" : "sdl", .capabilities = {}, .createServices = hostedInWorker ? &WebServices::createInWorker : &WebServices::createOnPage})) {
        core::Log::error("{}", *missing);
        return EXIT_FAILURE;
    }

    Player::getKernel().refuseExit("A web page ends only when the person closes it.");
    if (hostedInWorker) {
        return worker::Runtime::run(argc, argv);
    }

    return sdl::Runtime::run(argc, argv);
}

} // namespace haylen::platform

int main(int argc, char* argv[]) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [&] { return haylen::platform::WebMain::run(argc, argv); });
}
