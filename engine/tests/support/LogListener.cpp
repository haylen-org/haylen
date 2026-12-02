#include "support/LogListener.hpp"

#include <utility>

namespace haylen::test {

LogListener::LogListener(core::Log::Listener listener) : id(core::Log::addListener(std::move(listener))) {}

LogListener::~LogListener() {
    stop();
}

void LogListener::stop() {
    if (std::exchange(listening, false)) {
        core::Log::removeListener(id);
    }
}

} // namespace haylen::test
