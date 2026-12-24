#include "net/webrtc/WebRtcConnections.hpp"

#include <cstddef>
#include <exception>
#include <utility>

#include <rtc/global.hpp>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"

namespace haylen::net {

WebRtcConnections::WebRtcConnections() = default;

WebRtcConnections::~WebRtcConnections() = default;

void WebRtcConnections::attach(core::JobSystem& jobs, std::string hint) {
    rtc::SetThreadPoolSize(kThreads);
    steps = std::make_unique<core::SerialQueue>(jobs, core::JobSystem::Pool::Io);
    failureHint = std::move(hint);
}

platform::PeerConnectionClient WebRtcConnections::open(std::string_view configuration, HaylenCallback events) {
    auto connection = std::make_unique<WebRtcConnection>(*steps, events);
    WebRtcConnection& opened = *connection;
    connections.push_back(std::move(connection));
    opened.start(configuration, failureHint);
    return opened.getClient();
}

// A listener may open another connection while a connection reports, so the loop reaches only the connections that were there before it.
bool WebRtcConnections::pump() {
    bool reported = false;
    core::FailureList failures;
    const std::size_t count = connections.size();
    for (std::size_t index = 0; index < count; ++index) {
        failures.attempt([&] { reported = connections[index]->pump() || reported; });
    }

    // clang-format off
    std::erase_if(connections, [](const std::unique_ptr<WebRtcConnection>& connection) {
        if (!connection->isReleased()) {
            return false;
        }

        connection->close();
        return true;
    });
    // clang-format on
    failures.raise();
    return reported;
}

void WebRtcConnections::detach() {
    for (const std::unique_ptr<WebRtcConnection>& connection : connections) {
        connection->close();
    }

    connections.clear();
    if (const std::exception_ptr failure = std::exchange(steps, nullptr)->drain()) {
        std::rethrow_exception(failure);
    }
}

} // namespace haylen::net
