#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebTransport.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::net {

class PeerEvents;
class WebTransportPeer;

// The connection of one player to the server of a session over WebTransport, through the service `haylen.platform.WebTransports` of the platform, which brings messages that may be lost to a page of a browser. The session holds the client peer of its player, greets the server once the connection opened, as a `WebSocket` with a peer does, and joins it with the welcome of the server, which names the IDs of both. A session that reconnects comes back after a lost connection, as the same player while the server holds its place and as a new one after that. The messages of the reliable channels travel on the two bidirectional streams that the session opens once it is ready, the ordered ones on the first and the unordered ones on the second, and those of the unreliable channel in datagrams, in the form of `MessageFraming`. The peer keeps the session alive. Where the platform has no WebTransport client, such as a browser without WebTransport, a session with a fallback address carries its peer over a WebSocket to a `WebSocketServer` in the same form instead, whose unreliable channel delivers every message once and in order, and tells the app so.
class WebTransportSession final : public std::enable_shared_from_this<WebTransportSession> {
  public:
    struct Options {
        std::string url;
        // The SHA-256 hashes in hexadecimal of the certificates that the connection trusts without a certificate authority, such as the one of a server for development.
        std::vector<std::string> serverCertificateHashes{};
        // The `ws://` or `wss://` address of the WebSocket server of the same session, which the session reaches where the platform has no WebTransport client.
        std::string fallbackUrl{};
        // The seconds of silence after which the connection asks the server for a sign of life, as `WebTransport::Options` describes, or 0 to never ask.
        float keepAlive = WebTransport::kDefaultKeepAlive;
        // When the session connects again after a connection that ended or an attempt that failed, as a `WebSocket` does.
        WebSocket::Reconnect reconnect{};
    };

    // Connects the WebSocket of the fallback to its address, which reconnects as the session would, as `NetPlugin::connectWebSocket` does for a socket that it pumps in every frame.
    using ConnectFallback = std::function<std::shared_ptr<WebSocket>(const std::string& url, const WebSocket::Reconnect& reconnect)>;

    // What the session tells the app.
    enum class EventKind : std::uint8_t {
        // The connection failed, with the sentence of the platform or of the bytes that the server sent.
        Failed,
        // The server closed the session, with its reason.
        Closed,
        // The connection ended or an attempt failed, with the reason, and the session connects again after a wait.
        Reconnecting,
        // The platform has no WebTransport client, so the session reaches the fallback address over a WebSocket, with the sentence that says so.
        Fallback,
    };

    struct Event {
        EventKind kind = EventKind::Failed;

        // Why the kind `Failed` failed, and the sentence that says what happened.
        Failure::Code code = Failure::Code::Failed;
        std::string_view message;
    };

    // The largest message of the reliable channels, and the room of a datagram until the connection reports its own.
    static constexpr std::uint64_t kMaxReliableSize = 262144;
    static constexpr std::uint64_t kDefaultDatagramSize = 1200;
    // The largest datagram that either side takes, which is the largest of UDP, since each side measures the room of the datagrams that it sends alone.
    static constexpr std::uint64_t kMaxDatagramSize = 65535;

    // Connects through the function of the fallback where the service is absent and the options name a fallback address. Throws `core::ContractError` with `unsupported` on a platform without the service and without a fallback address, `std::invalid_argument` for an address that does not start with `https://`, a fallback address that does not start with `ws://` or `wss://`, a hash that is not 64 hexadecimal digits and a keep-alive that does not come before the idle timeout of `WebTransport`, and `std::logic_error` for a fallback that it needs without the function that connects it.
    [[nodiscard]] static std::shared_ptr<WebTransportSession> create(platform::WebTransportsClient service, Options options, const ConnectFallback& connectFallback = {});

    WebTransportSession(const WebTransportSession&) = delete;
    WebTransportSession& operator=(const WebTransportSession&) = delete;
    ~WebTransportSession();

    // Adds the client peer of the local player, which a session holds one of, and opens the connection. The local player is 0 until the welcome of the server names it. Throws `std::logic_error` for a second peer.
    [[nodiscard]] Peer addPeer();

    // Connects again once the wait after a lost connection is over, by the time in seconds, which the plugin of the session does in every frame.
    void pump(double seconds);

    // Hands every event that the session has for the app since the last call to the visitor, in their order, without allocating once warm. The text of an event stays valid while the visitor runs.
    void receive(core::FunctionRef<void(const Event&)> visitor);

    // Whether events of the session or of its peer wait for their reader.
    [[nodiscard]] bool hasEvents() const noexcept;

    // Lets go of the connection at once, which the owner of the service does before the service ends, such as an engine that stops. The peer reaches no player after.
    void detach() noexcept;

  private:
    friend class WebTransportPeer;

    // An event of the session, whose bytes sit in the arena of its list.
    struct Entry {
        EventKind kind = EventKind::Failed;
        Failure::Code code = Failure::Code::Failed;
        std::size_t offset = 0;
        std::size_t size = 0;
    };

    // The events that wait for their reader and the copy of them that a reading walks.
    struct Entries {
        std::vector<Entry> waiting;
        std::vector<std::byte> waitingBytes;
        std::vector<Entry> reading;
        std::vector<std::byte> readingBytes;

        void add(Entry entry, std::span<const std::byte> data);
        void swap();

        // Drops the events that wait, while a reading goes on with its own.
        void clear() noexcept;
        [[nodiscard]] std::span<const std::byte> getData(const Entry& entry) const noexcept;
    };

    WebTransportSession(platform::WebTransportsClient value, Options settings);

    [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel channel) const noexcept;

    void open();
    [[nodiscard]] bool openStreams();
    void greet();

    // Takes the welcome of the server, after which the messages of the server reach the peer.
    void join(std::string_view text);
    void loseStream(std::int64_t stream);
    void write(Peer::Channel channel, std::span<const std::byte> data) const;
    void fallBack(const ConnectFallback& connectFallback);
    void hear(const platform::WebTransportsClient::Event& event);
    void read(std::int64_t stream, std::span<const std::byte> data);
    void writeText(std::string_view text);
    void leave();
    void readDatagram(std::span<const std::byte> data);
    // Ends the session for good, since the server broke the form of the messages.
    void refuse(std::string_view text);

    // The connection ended with the notice, which the app hears unless the session connects again.
    void end(const Entry& notice, std::string_view text);
    void finish(const Entry& notice, std::string_view text);
    [[nodiscard]] bool canReconnect() const noexcept;
    void releaseClosed();
    void checkJoined(std::uint32_t player) const;

    void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);
    void receivePeer(HaylenSink sink);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player) const;
    void disconnect(std::uint32_t player);
    void remove();

    platform::WebTransportsClient service;
    Options options;
    std::uint32_t localPlayer = 0;
    std::uint32_t serverPlayer = 0;

    // What brings the player back after a lost connection, which only the server and this session know and which nothing logs.
    std::string key;
    bool added = false;
    std::unique_ptr<WebTransportPeer> provider;
    platform::WebTransportConnectionClient connection;
    bool connected = false;
    bool joined = false;
    bool left = false;
    bool mayReturn = false;

    // Whether the connection ended, which the session lets go of outside of the call that told it, and whether the session ended with it for good.
    bool closed = false;
    bool ended = false;
    int attempt = 0;
    double now = 0.0;
    std::optional<double> nextAttemptAt;
    math::Random random;
    std::uint64_t maxMessageSize = kMaxReliableSize;
    std::uint64_t datagramSize = kDefaultDatagramSize;
    double roundTrip = 0.0;
    std::uint64_t sentBytes = 0;
    std::uint64_t receivedBytes = 0;
    std::int64_t orderedStream = -1;
    std::int64_t unorderedStream = -1;
    MessageFraming::StreamReader orderedReader{kMaxReliableSize};
    MessageFraming::StreamReader unorderedReader{kMaxReliableSize};
    std::vector<std::byte> outgoing;
    Entries notices;
    std::unique_ptr<PeerEvents> events;
    std::shared_ptr<WebSocket> fallback;
    std::optional<Peer> fallbackPeer;
    core::LifetimeSource lifetime;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::WebTransportSession::EventKind> : EnumTable<haylen::net::WebTransportSession::EventKind> {
    static constexpr std::array<Entry, 4> kNames{{{"failed", Value::Failed}, {"closed", Value::Closed}, {"reconnecting", Value::Reconnecting}, {"fallback", Value::Fallback}}};
};

} // namespace haylen::core
