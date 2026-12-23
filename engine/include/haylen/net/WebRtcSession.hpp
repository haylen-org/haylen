#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"

namespace haylen::net {

class WebRtcPeer;

// The connections of one player to the other players of a session over the data channels of WebRTC, which reach a page of a browser as well as an app, through the service `haylen.platform.PeerConnections` of the platform. The session holds the peer of its player, whose players are the IDs that the app gives them, such as the IDs of its lobby. Two players find each other through signals, which the session hands the app with `receive` and the app carries to the other player, such as through its server or a WebSocket, which hands them to its session with `signal`. A player joins the peer once every channel of its connection opened. The peer keeps the session alive.
class WebRtcSession final : public std::enable_shared_from_this<WebRtcSession> {
  public:
    // A STUN or TURN server, which finds the way between the networks of two players or carries their bytes where no direct way exists.
    struct IceServer {
        std::vector<std::string> urls{};
        std::string username{};
        std::string credential{};
    };

    struct Options {
        std::vector<IceServer> iceServers;
    };

    // What the session asks of the app.
    enum class EventKind : std::uint8_t {
        // A signal for a player, which the app carries to that player as it is.
        Signal,
        // The connection to a player failed, with the sentence of the platform.
        Failed,
    };

    struct Event {
        EventKind kind = EventKind::Signal;
        std::uint32_t player = 0;
        std::string_view text;

        // Why the kind `Failed` failed.
        Failure::Code code = Failure::Code::Failed;
    };

    // The largest message of the reliable channels, which every browser carries, and of the unreliable channel, which fits in one packet of a network.
    static constexpr std::uint64_t kMaxReliableSize = 262144;
    static constexpr std::uint64_t kMaxUnreliableSize = 1200;

    // Throws `core::ContractError` with `unsupported` on a platform without the service, and `std::invalid_argument` for a server without addresses.
    [[nodiscard]] static std::shared_ptr<WebRtcSession> create(platform::PeerConnectionsClient service, const Options& options);

    WebRtcSession(const WebRtcSession&) = delete;
    WebRtcSession& operator=(const WebRtcSession&) = delete;
    ~WebRtcSession();

    // Adds the peer of the local player with its ID above 0, which a session holds one of. A client connects to its server alone, while a server and members connect to any number of players. Throws `std::invalid_argument` for the ID 0 and `std::logic_error` for a second peer.
    [[nodiscard]] Peer addPeer(Peer::Role role, std::uint32_t player);

    // Starts the connection to the player, whose signals then reach `receive`. Throws `std::invalid_argument` for a player that the peer cannot connect to, such as one it connects to already.
    void connect(std::uint32_t player);

    // Hands the connection to the player a signal that the player sent. The first signal of a player that the peer does not connect to yet starts a connection that answers it.
    void signal(std::uint32_t player, std::string_view text);

    // Hands every event that the session has for the app since the last call to the visitor, in their order, without allocating once warm. The text of an event stays valid while the visitor runs.
    void receive(core::FunctionRef<void(const Event&)> visitor);

    // Whether the connection to the player is open now, even while events of its end wait for their reader.
    [[nodiscard]] bool reaches(std::uint32_t player) const noexcept;

    // Whether events of the session or of its peer wait for their reader.
    [[nodiscard]] bool hasEvents() const noexcept {
        return !notices.waiting.empty() || !arrivals.waiting.empty();
    }

  private:
    friend class WebRtcPeer;

    // An event of the session or of the peer, whose bytes sit in the arena of its list.
    struct Entry {
        Peer::EventKind kind = Peer::EventKind::Received;
        EventKind notice = EventKind::Signal;
        std::uint32_t player = 0;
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

    // The connection to one player. A connection that closed stays until the next call of the session or the peer, since it reported its end from inside its own call.
    struct Link {
        platform::PeerConnectionClient connection;
        bool joined = false;
        bool closed = false;
        double roundTrip = 0.0;
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
    };

    WebRtcSession(platform::PeerConnectionsClient value, std::string json);

    [[nodiscard]] static std::string writeConfiguration(const Options& options);
    [[nodiscard]] static std::uint64_t getMaxMessageSize(Peer::Channel channel) noexcept;
    [[nodiscard]] static platform::PeerConnectionClient::Channel toConnection(Peer::Channel channel) noexcept;
    [[nodiscard]] static Peer::Channel toPeer(platform::PeerConnectionClient::Channel channel) noexcept;

    [[nodiscard]] Link& open(std::uint32_t player);
    [[nodiscard]] Link& getJoinedLink(std::uint32_t player);
    void hear(std::uint32_t player, const platform::PeerConnectionsClient::Event& event);
    void releaseClosed();

    void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);
    void receivePeer(core::FunctionRef<void(const Peer::Event&)> visitor);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player);
    void disconnect(std::uint32_t player);
    void remove();

    platform::PeerConnectionsClient service;
    std::string configuration;
    Peer::Role role = Peer::Role::Member;
    std::uint32_t localPlayer = 0;
    bool added = false;
    std::unique_ptr<WebRtcPeer> provider;
    std::map<std::uint32_t, Link> links;
    Entries notices;
    Entries arrivals;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::WebRtcSession::EventKind> : EnumTable<haylen::net::WebRtcSession::EventKind> {
    static constexpr std::array<Entry, 2> kNames{{{"signal", Value::Signal}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
