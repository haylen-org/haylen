#include "runtime/web/Main.hpp"

#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>

#include <emscripten/emscripten.h>

#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/InputClock.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/sdl/Layer.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/web/Editor.hpp"
#include "runtime/web/Page.hpp"
#include "runtime/web/PageModifiers.hpp"
#include "runtime/web/Services.hpp"
#include "runtime/worker/Layer.hpp"
#include "runtime/worker/Runtime.hpp"

// clang-format off
EM_JS(int, haylen_js_hosted_in_worker, (), {
    return Module.haylenRuntime.hostedInWorker ? 1 : 0;
});
// clang-format on

namespace haylen::platform::web {

int Main::run(int argc, char** argv) {
    Services::forwardLog();
    const bool hostedInWorker = haylen_js_hosted_in_worker() != 0;
    // clang-format off
    std::function<void(RuntimePlugin&)> provide = [](RuntimePlugin& runtime) {
        runtime.addCapability(std::make_shared<worker::Layer>());
        Services::provideInWorker(runtime);
    };
    if (!hostedInWorker) {
        provide = [](RuntimePlugin& runtime) {
            runtime.addCapability(std::make_shared<sdl::Layer>(sdl::Layer{.parts = getPageParts()}));
            Services::provideOnPage(runtime);
        };
    }
    // clang-format on

    if (const std::optional<std::string_view> missing = Process::start({.name = hostedInWorker ? "worker" : "sdl", .provide = provide, .openBundledPackage = &Services::openBundledPackage})) {
        core::Log::error("{}", *missing);
        return EXIT_FAILURE;
    }

    Player::getKernel().refuseExit("A web page ends only when the person closes it.");
    if (hostedInWorker) {
        return worker::Runtime::run(argc, argv);
    }

    return sdl::Runtime::run(argc, argv);
}

// A page draws into the canvas that it names, counts the pixels under it and follows the size of its drawable, plays the mix through its own output, shows an app that cannot go on on its error screen and edits every package that it plays file by file, and its one thread delivers every message only once the frame returns, so the debugger never halts inside a frame there. It hears what the player does with its apps and what every batch of a development server did, reads the scrolls over the canvas on its own and keeps the animation frames of the browser.
sdl::Runtime::Parts Main::getPageParts() {
    return {.player = {.keepsWindowAfterFailure = true, .overlaysEveryPackage = true, .reportReloaded = &Editor::hearReload}, .playsOnAfterReturn = true, .hearPlayer = &Editor::hearPlayer, .readsWheel = false, .readsDrops = false, .followsAnimationFrames = true, .labelsGamepadsByVendor = true, .canvasSelector = Page::getCanvasSelector(), .canvas = {.getPixels = &Page::getCanvasPixels, .resize = &Page::resizeCanvas}, .takeFrameAge = &Page::takeFrameAge, .readyWindow = [](gpu::Api api) { static_cast<void>(Page::readyCanvas(api)); }};
}

// The time stamp of the event counts in the clock of the page, which `emscripten_get_now` reads, so its age there turns it into the clock of the engine.
void Main::scroll(math::Vec2 value, bool precise, int modifiers, double milliseconds) {
    const double age = emscripten_get_now() - milliseconds;
    sdl::Runtime::scroll(value, precise, PageModifiers::read(modifiers), InputClock::ago(static_cast<std::int64_t>(age * 1.0e6)));
}

void Main::followCanvas() {
    if (sdl::Runtime* const runtime = sdl::Runtime::find()) {
        runtime->getWindow().refresh();
    }
}

void Main::correctModifiers(int modifiers) noexcept {
    sdl::Runtime::correctModifiers(PageModifiers::read(modifiers));
}

} // namespace haylen::platform::web

int main(int argc, char** argv) {
    return haylen::platform::BoundaryGuard::run(__func__, EXIT_FAILURE, [&] { return haylen::platform::web::Main::run(argc, argv); });
}
