#include "platform/worker/Host.hpp"

#include "platform/web/WebPage.hpp"

namespace haylen::platform::worker {

// The page hears when an app starts, fails to start and stops, shows the statistics of each frame, applies the files it edited between frames and hears what every batch of a development server did.
void Host::appStarted(core::Engine& engine, bool playing) {
    if (playing) {
        WebPage::reportStarted(engine);
    }
}

void Host::appStartFailed(const core::Json& report) {
    WebPage::reportStartFailed(report);
}

void Host::appStopped(bool playing) {
    if (playing) {
        WebPage::reportStopped();
    }
}

void Host::frameFinished(core::Engine& engine) {
    WebPage::reportFrame(engine);
    WebPage::finishFrame();
}

void Host::developmentEnabled(DevelopmentSession& session) {
    session.addReporter(&WebPage::reportReloaded);
}

} // namespace haylen::platform::worker
