#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::net {

class WebTransportPeer;

// The connection of one player to the server of a session over WebTransport, through the service `haylen.platform.WebTransports` of the platform, which brings messages that may be lost to a page of a browser. The session holds the client peer of its player, whose players are the IDs that the app gives them, such as the IDs of its lobby, and the server joins the peer once the connection opened. The messages of the reliable channels travel on two streams and those of the unreliable channel in datagrams, in the form of `MessageFraming`. The peer keeps the session alive.
class WebTransportSession final : public std::enable_shared_from_this<WebTransportSession> {
  public:
    struct Options {
        std::string url;
        std::uint32_t serverPlayer = 1;
        // The SHA-256 hashes in hexadecimal of the certificates that the connection trusts without a certificate authority, such as the one of a server for development.
        std::vector<std::string> serverCertificateHashes;
    };

    // What the session tells the app.
    enum class EventKind : std::uint8_t {
        // The connection failed, with the sentence of the platform or of the bytes that the server sent.
        Failed,
        // The server closed the session, with its reason.
        Closed,
    };

    struct Event {
        EventKind kind = EventKind::Failed;
        std::string_view text;
    };

    // The largest message of the reliable channels, and the room of a datagram until the connection reports its own.
    static constexpr std::uint64_t kMaxReliableSize = 262144;
    static constexpr std::uint64_t kDefaultDatagramSize = 1200;

    // Throws `core::ContractError` with `unsupported` on a platform without the service, and `std::invalid_argument` for an address that does not start with `https://`, the server ID 0 and a hash that is not 64 hexadecimal digits.
    [[nodiscard]] static std::shared_ptr<WebTransportSession> create(platform::WebTransportsClient service, Options options);

    WebTransportSession(const WebTransportSession&) = delete;
    WebTransportSession& operator=(const WebTransportSession&) = delete;
    ~WebTransportSession();

    // Adds the client peer of the local player with its ID above 0 and other than the one of the server, which a session holds one of, and opens the connection. Throws `std::invalid_argument` for such an ID and `std::logic_error` for a second peer.
    [[nodiscard]] Peer addPeer(std::uint32_t player);

    // Hands every event that the session has for the app since the last call to the visitor, in their order, without allocating once warm. The text of an event stays valid while the visitor runs.
    void receive(core::FunctionRef<void(const Event&)> visitor);

    // Whether events of the session or of its peer wait for their reader.
    [[nodiscard]] bool hasEvents() const noexcept {
        return !notices.waiting.empty() || !arrivals.waiting.empty();
    }

  private:
    friend class WebTransportPeer;

    // An event of the session or of the peer, whose bytes sit in the arena of its list.
    struct Entry {
        Peer::EventKind kind = Peer::EventKind::Received;
        EventKind notice = EventKind::Failed;
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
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
        [[nodiscard]] std::span<const std::byte> getData(const Entry& entry) const noexcept;
    };

    WebTransportSession(platform::WebTransportsClient value, Options settings);

    [[nodiscard]] static platform::WebTransportConnectionClient::Stream toStream(Peer::Channel channel) noexcept;
    [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel channel) const noexcept;

    void open();
    void hear(const platform::WebTransportsClient::Event& event);
    void read(MessageFraming::StreamReader& reader, std::span<const std::byte> data);
    void end(EventKind notice, std::string_view text);
    void releaseClosed();
    void checkJoined(std::uint32_t player) const;

    void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);
    void receivePeer(core::FunctionRef<void(const Peer::Event&)> visitor);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player) const;
    void disconnect(std::uint32_t player);
    void remove();

    platform::WebTransportsClient service;
    Options options;
    std::uint32_t localPlayer = 0;
    bool added = false;
    std::unique_ptr<WebTransportPeer> provider;
    platform::WebTransportConnectionClient connection;
    bool connected = false;
    bool joined = false;
    bool closed = false;
    std::uint64_t datagramSize = kDefaultDatagramSize;
    double roundTrip = 0.0;
    std::uint64_t sentBytes = 0;
    std::uint64_t receivedBytes = 0;
    MessageFraming::StreamReader orderedReader{kMaxReliableSize};
    MessageFraming::StreamReader unorderedReader{kMaxReliableSize};
    std::vector<std::byte> outgoing;
    Entries notices;
    Entries arrivals;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::WebTransportSession::EventKind> : EnumTable<haylen::net::WebTransportSession::EventKind> {
    static constexpr std::array<Entry, 2> kNames{{{"failed", Value::Failed}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
