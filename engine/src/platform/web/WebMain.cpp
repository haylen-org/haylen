#include "platform/web/WebMain.hpp"

#include <emscripten/emscripten.h>

#include "platform/Player.hpp"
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
    Player::getKernel().refuseExit("A web page ends only when the person closes it.");
    if (haylen_js_hosted_in_worker() != 0) {
        return worker::Runtime::run(argc, argv, WebServices::create());
    }

    return sdl::Runtime::run(argc, argv, WebServices::create());
}

} // namespace haylen::platform

int main(int argc, char* argv[]) {
    return haylen::platform::WebMain::run(argc, argv);
}
