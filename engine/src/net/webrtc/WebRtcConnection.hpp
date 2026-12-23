#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include <rtc/configuration.hpp>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionProvider.hpp"
#include "net/webrtc/WebRtcWire.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::net {

// One connection of `WebRtcConnections` to another player, which negotiates over its wire on the queue of the connections and reports its events at the start of a frame, through the callback of the one who opened it, until that one releases it.
class WebRtcConnection final : public platform::PeerConnectionProvider {
  public:
    // The seconds between two reports of the round trip of a connection, as the page reports them.
    static constexpr std::chrono::seconds kMeasureInterval{1};

    WebRtcConnection(core::SerialQueue& queue, HaylenCallback events);
    ~WebRtcConnection() override;

    WebRtcConnection(const WebRtcConnection&) = delete;
    WebRtcConnection& operator=(const WebRtcConnection&) = delete;

    // Makes the connection with the JSON of its configuration, and a configuration that it refuses fails the connection.
    void start(std::string_view configuration, std::string hint);

    void offer() override;
    void signal(std::string_view text) override;
    void send(platform::PeerConnectionClient::Channel channel, std::span<const std::byte> data) override;
    void release() noexcept override;

    // Reports what waited, and returns whether it reported anything.
    bool pump();

    // Closes the connection without reporting anything more, on the queue.
    void close();

    [[nodiscard]] bool isReleased() const noexcept {
        return released;
    }

  private:
    [[nodiscard]] static rtc::Configuration readConfiguration(std::string_view text);

    [[nodiscard]] static rtc::IceServer readServer(const std::string& address);

    void run(std::function<void(WebRtcWire&)> step);
    void report(const WebRtcWire::Event& event);
    void measure();

    core::SerialQueue& steps;
    core::ContractCallback listener;
    std::shared_ptr<WebRtcWire> wire;
    WebRtcWire::Inbox inbox;
    std::chrono::steady_clock::time_point nextMeasure;
    bool open = false;
    bool released = false;
};

} // namespace haylen::net
