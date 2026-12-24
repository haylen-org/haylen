#pragma once

#include <chrono>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionsProvider.hpp"
#include "net/webrtc/WebRtcConnection.hpp"

namespace haylen::core {
class JobSystem;
class SerialQueue;
} // namespace haylen::core

namespace haylen::net {

// The WebRTC connections of the platforms that open UDP sockets, which the plugin `haylen.net.webrtc` provides as `haylen.platform.PeerConnections`, with the data channels of the page of a browser, so both play together. The plugin pumps them at the start of every frame, which reports what their networks brought.
class WebRtcConnections final : public platform::PeerConnectionsProvider {
  public:
    WebRtcConnections();
    ~WebRtcConnections() override;

    WebRtcConnections(const WebRtcConnections&) = delete;
    WebRtcConnections& operator=(const WebRtcConnections&) = delete;

    // Takes the job system that negotiates the connections, once the engine started, and the lifetime of the process, which ends the threads of the connections once the first connection started them. The failure hint ends the sentence of a connection that finds no way to the other player, such as what the project of the app lacks for network access.
    void attach(core::JobSystem& jobs, core::Lifetime process, std::string hint);

    // The connection starts after the call returns, so a configuration that it refuses reports the failure and the end of the connection through its events.
    [[nodiscard]] platform::PeerConnectionClient open(std::string_view configuration, HaylenCallback events) override;

    // Reports the events of every connection, closes the connections that were released, and returns whether a connection reported an event. A listener that fails keeps no other event from its turn, and its failure is thrown once they all had it.
    bool pump();

    // Closes every connection and waits for the steps that run, which the plugin does when the engine stops.
    void detach();

  private:
    // The threads that carry the connections of the process, which only move bytes between the sockets and the queues of the channels.
    static constexpr unsigned int kThreads = 2;

    // The time that the end of the process gives those threads, which end within milliseconds once every connection closed.
    static constexpr std::chrono::seconds kThreadsEnd{2};

    // Ends the threads that the connections of every engine of the process share, once the last engine closed its connections, since they use the locks of OpenSSL, which frees them as the program exits. Another call finds them ended and waits for nothing.
    static void endThreads() noexcept;

    core::Lifetime processLifetime;
    bool endsThreads = false;
    std::string failureHint;
    std::unique_ptr<core::SerialQueue> steps;
    std::vector<std::unique_ptr<WebRtcConnection>> connections;
};

} // namespace haylen::net
