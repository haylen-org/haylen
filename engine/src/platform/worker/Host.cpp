#include "platform/worker/Host.hpp"

#include "platform/web/WebPage.hpp"

namespace haylen::platform::worker {

void Host::developmentEnabled(DevelopmentSession& session) {
    session.addReporter(&WebPage::reportReloaded);
}

} // namespace haylen::platform::worker
