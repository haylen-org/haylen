#include "platform/web/WebMain.hpp"

#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>

#include <emscripten/emscripten.h>

#include "haylen/core/Log.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/sdl/Layer.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/web/PageModifiers.hpp"
#include "platform/web/WebPage.hpp"
#include "platform/web/WebServices.hpp"
#include "platform/worker/Layer.hpp"
#include "platform/worker/Runtime.hpp"

// clang-format off
EM_JS(int, haylen_js_hosted_in_worker, (), {
    return Module.haylenRuntime.hostedInWorker ? 1 : 0;
});
// clang-format on

namespace haylen::platform {

int WebMain::run(int argc, char* argv[]) {
    WebServices::forwardLog();
    const bool hostedInWorker = haylen_js_hosted_in_worker() != 0;
    // clang-format off
    std::function<void(RuntimePlugin&)> provide = [](RuntimePlugin& runtime) {
        runtime.addCapability(std::make_shared<worker::Layer>());
        WebServices::provideInWorker(runtime);
    };
    if (!hostedInWorker) {
        provide = [](RuntimePlugin& runtime) {
            runtime.addCapability(std::make_shared<sdl::Layer>(sdl::Layer{.parts = getPageParts()}));
            WebServices::provideOnPage(runtime);
        };
    }
    // clang-format on

    if (const std::optional<std::string_view> missing = Process::start({.name = hostedInWorker ? "worker" : "sdl", .provide = provide, .openBundledPackage = &WebServices::openBundledPackage})) {
        core::Log::error("{}", *missing);
        return EXIT_FAILURE;
    }

    Player::getKernel().refuseExit("A web page ends only when the person closes it.");
    if (hostedInWorker) {
        return worker::Runtime::run(argc, argv);
    }

    return sdl::Runtime::run(argc, argv);
}

// A page plays the mix through its own output, shows an app that cannot go on on its error screen and edits every package that it plays file by file, and its one thread delivers every message only once the frame returns, so the debugger never halts inside a frame there. It hears what the player does with its apps and what every batch of a development server did, reads the scrolls over the canvas on its own and keeps the animation frames of the browser.
sdl::Runtime::Parts WebMain::getPageParts() {
    return {.player = {.keepsWindowAfterFailure = true, .overlaysEveryPackage = true, .reportReloaded = &WebPage::reportReloaded}, .playsOnAfterReturn = true, .hearPlayer = &WebPage::hear, .readsWheel = false, .followsAnimationFrames = true, .labelsGamepadsByVendor = true};
}

void WebMain::scroll(math::Vec2 value, bool precise, int modifiers) {
    sdl::Runtime::scroll(value, precise, PageModifiers::read(modifiers));
}

} // namespace haylen::platform

int main(int argc, char* argv[]) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [&] { return haylen::platform::WebMain::run(argc, argv); });
}

// The page reads the scrolls of the wheels and trackpads over the canvas with their units, which SDL leaves out. The modifiers are the bits of shift, control, alt and the super key, from the lowest.
extern "C" EMSCRIPTEN_KEEPALIVE void haylen_web_scroll(float x, float y, int precise, int modifiers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebMain::scroll({x, y}, precise != 0, modifiers); });
}
