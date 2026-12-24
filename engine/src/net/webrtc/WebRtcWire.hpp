#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <rtc/configuration.hpp>
#include <rtc/datachannel.hpp>
#include <rtc/peerconnection.hpp>

#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"

namespace haylen::net {

// The connection of the library of data channels behind a `WebRtcConnection`. The library reports on threads of its own, so the wire keeps what it reports until the frame takes it, while the messages wait in the bounded queue of their channel, which holds back the other side once it is full. The steps that make, negotiate and close the connection run one after another on a queue of the engine, since they generate a certificate and open sockets, and each step holds the wire while it runs.
class WebRtcWire final : public std::enable_shared_from_this<WebRtcWire> {
  public:
    // An event that waits for the frame, whose message or text lies in the bytes of its inbox.
    struct Event {
        platform::PeerConnectionsClient::EventKind kind{};
        platform::PeerConnectionClient::Channel channel{};
        std::size_t offset = 0;
        std::size_t size = 0;
    };

    struct Inbox {
        std::vector<Event> events;
        std::vector<std::byte> bytes;

        void add(platform::PeerConnectionsClient::EventKind kind, platform::PeerConnectionClient::Channel channel, std::span<const std::byte> data);
        void add(platform::PeerConnectionsClient::EventKind kind, std::string_view text = {});
        void clear() noexcept;
    };

    // The hint ends the sentence of a connection that finds no way to the other player, such as what the project of the app lacks for network access.
    WebRtcWire(rtc::Configuration value, std::string hint);

    WebRtcWire(const WebRtcWire&) = delete;
    WebRtcWire& operator=(const WebRtcWire&) = delete;

    // The steps of the queue. A step that fails throws, and one that comes after the end of the connection does nothing.
    void open();
    void offer();
    void signal(std::string_view text);
    void close();

    // Sends a message of the open connection. A message for a channel that closed meanwhile is dropped, since the end of the connection follows, and a channel that refuses a message fails the connection.
    void send(platform::PeerConnectionClient::Channel channel, std::span<const std::byte> data);

    // The seconds of the round trip that the connection measured last, or none before its first measure.
    [[nodiscard]] std::optional<double> getRoundTrip() const;

    // Moves what the connection reported and the messages that arrived into an empty inbox, with the end of the connection last.
    void take(Inbox& target);

    // Reports the failure and the end of the connection, unless it ended already.
    void fail(std::string_view reason);

  private:
    using EventKind = platform::PeerConnectionsClient::EventKind;
    using Channel = platform::PeerConnectionClient::Channel;

    // How the data channel of a channel of the contract delivers.
    struct Delivery {
        Channel channel{};
        bool ordered = true;
        bool repeated = true;
    };

    // Both sides make the channels with the same ids in this order, as `HaylenPeerConnections` of the page does, so neither announces them.
    static constexpr std::size_t kChannels = 3;
    static const std::array<Delivery, kChannels> kDeliveries;

    static constexpr std::string_view kSignal = "signal of the WebRTC connection";

    [[nodiscard]] std::shared_ptr<rtc::DataChannel> makeChannel(std::size_t index);
    void hearChannelOpened();
    void hearSignal(std::string text);
    void hearState(rtc::PeerConnection::State state);
    [[nodiscard]] bool hasOpened();

    // Reports the end of the connection once, with the sentence of its failure when it failed.
    void end(std::string failure = {});

    void takeMessages(Inbox& target);

    rtc::Configuration configuration;
    std::string failureHint;

    // The steps of the queue make the connection and its channels, and the frame reaches them only once the connection reported that it opened.
    std::unique_ptr<rtc::PeerConnection> connection;
    std::array<std::shared_ptr<rtc::DataChannel>, kChannels> channels;

    // Guards what the threads of the library report.
    std::mutex reporting;
    Inbox waiting;
    std::size_t openChannels = 0;
    bool ended = false;
    std::string failure;

    // Whether the frame took the end of the connection.
    bool finished = false;
};

} // namespace haylen::net
