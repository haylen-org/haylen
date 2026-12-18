#include "platform/sdl/Host.hpp"

#include <utility>

namespace haylen::platform::sdl {

Host::Host(DevelopmentSession::Reporter reporter) : batchReporter(std::move(reporter)) {}

void Host::developmentEnabled(DevelopmentSession& session) {
    if (batchReporter) {
        session.addReporter(batchReporter);
    }
}

} // namespace haylen::platform::sdl
