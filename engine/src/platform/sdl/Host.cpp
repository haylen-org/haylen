#include "platform/sdl/Host.hpp"

#include "platform/sdl/Runtime.hpp"

#if defined(__EMSCRIPTEN__)
#include "platform/web/WebPage.hpp"
#endif

namespace haylen::platform::sdl {

std::unique_ptr<gpu::Device> Host::createGpuDevice() {
    return runtime.createDevice();
}

bool Host::prepareGpuDevice() {
    return runtime.prepareDevice();
}

// A page hears when an app starts, fails to start and stops, shows the statistics of each frame, applies the files it edited between frames and hears what every batch of a development server did.
void Host::appStarted([[maybe_unused]] core::Engine& engine, [[maybe_unused]] bool playing) {
#if defined(__EMSCRIPTEN__)
    if (playing) {
        WebPage::reportStarted(engine);
    }
#endif
}

void Host::appStartFailed([[maybe_unused]] const core::Json& report) {
#if defined(__EMSCRIPTEN__)
    WebPage::reportStartFailed(report);
#endif
}

void Host::appStopped([[maybe_unused]] bool playing) {
#if defined(__EMSCRIPTEN__)
    if (playing) {
        WebPage::reportStopped();
    }
#endif
}

void Host::frameFinished([[maybe_unused]] core::Engine& engine) {
#if defined(__EMSCRIPTEN__)
    WebPage::reportFrame(engine);
    WebPage::finishFrame();
#endif
}

void Host::developmentEnabled([[maybe_unused]] DevelopmentSession& session) {
#if defined(__EMSCRIPTEN__)
    session.addReporter(&WebPage::reportReloaded);
#endif
}

} // namespace haylen::platform::sdl
