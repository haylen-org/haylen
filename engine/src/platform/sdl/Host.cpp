#include "platform/sdl/Host.hpp"

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"

#if defined(__APPLE__)
#include "platform/sdl/apple/AppleFramePacer.hpp"
#elif defined(__EMSCRIPTEN__)
#include "platform/web/WebPage.hpp"
#endif

namespace haylen::platform::sdl {

// On Apple platforms the device of every app paces the frames of the window where it can, through the display link of its layer. A page hears when an app starts, fails to start and stops, shows the statistics of each frame, applies the files it edited between frames and hears what every batch of a development server did.
void Host::appStarted([[maybe_unused]] core::Engine& engine, [[maybe_unused]] bool playing) {
#if defined(__APPLE__)
    AppleFramePacer::followDevice(&engine.getGraphics().getGpu());
#elif defined(__EMSCRIPTEN__)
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
#if defined(__APPLE__)
    AppleFramePacer::followDevice(nullptr);
#elif defined(__EMSCRIPTEN__)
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
