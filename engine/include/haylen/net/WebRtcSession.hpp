#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/SignalledSession.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"

namespace haylen::net {

class PeerEvents;
class WebRtcPeer;

// The connections of one player to the other players of a session over the data channels of WebRTC, which reach a page of a browser as well as an app, through the service `haylen.platform.PeerConnections` of the platform. The session holds the peer of its player, whose players are the IDs that the app gives them, such as the numbers that its server picked. A player joins the peer once every channel of its connection opened. The peer keeps the session alive.
class WebRtcSession final : public SignalledSession, public std::enable_shared_from_this<WebRtcSession> {
  public:
    // A STUN or TURN server, which finds the way between the networks of two players or carries their bytes where no direct way exists.
    struct IceServer {
        std::vector<std::string> urls{};
        std::string username{};
        std::string credential{};
    };

    // The servers of the session and whether its signals name the addresses of the player inside its own network and take those of the other players, so two players of one network reach each other. A page of a browser hides its own behind random names. A connection waits `signalTimeout` seconds for the answer of the other player.
    struct Options {
        std::vector<IceServer> iceServers{};
        bool localAddresses = false;
        double signalTimeout = 15.0;
    };

    // The largest message of the reliable channels, which every browser carries, and of the unreliable channel, which fits in one packet of a network.
    static constexpr std::uint64_t kMaxReliableSize = 262144;
    static constexpr std::uint64_t kMaxUnreliableSize = 1200;

    // Throws `core::ContractError` with `unsupported` on a platform without the service, and `std::invalid_argument` for a server without addresses or a wait that is not above 0.
    [[nodiscard]] static std::shared_ptr<WebRtcSession> create(platform::PeerConnectionsClient service, const Options& options);

    ~WebRtcSession() override;

    [[nodiscard]] Peer addPeer(Peer::Role role, std::uint32_t player) override;
    void connect(std::uint32_t player) override;
    void signal(std::uint32_t player, std::string_view text) override;
    void receive(core::FunctionRef<void(const Event&)> visitor) override;
    [[nodiscard]] bool reaches(std::uint32_t player) const noexcept override;

    [[nodiscard]] bool hasEvents() const noexcept override;

    // Ends the connections that did not open in time, with the seconds of a steady clock. The network plugin calls it in every frame of an app in the foreground.
    void update(double now);

    // Lets go of every connection at once, which the owner of the service does before the service ends, such as an engine that stops. The peer reaches no player after.
    void detach() noexcept;

  private:
    friend class WebRtcPeer;

    // An event of the session or of the peer, whose bytes sit in the arena of its list.
    struct Entry {
        EventKind kind = EventKind::Signal;
        std::uint32_t player = 0;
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

    // The seconds that a connection looks for a way once both players signalled, which gives the browser and the library time to find out by themselves that none opens.
    static constexpr double kOpenTime = 30.0;

    // The connection to one player. The player who offers it picks the number of its attempt, which every signal of both sides carries, so a signal of an attempt that ended reaches no later one. A connection that closed stays until the next call of the session or the peer, since it reported its end from inside its own call.
    struct Link {
        platform::PeerConnectionClient connection;
        std::uint32_t attempt = 0;
        bool offered = false;
        bool answered = false;
        std::optional<double> startedAt{};
        std::optional<double> answeredAt{};
        bool joined = false;
        bool failed = false;
        bool closed = false;
        double roundTrip = 0.0;
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
    };

    WebRtcSession(platform::PeerConnectionsClient value, std::string json, const Options& settings);

    [[nodiscard]] static std::string writeConfiguration(const Options& options);
    [[nodiscard]] static std::uint64_t getMaxMessageSize(Peer::Channel channel) noexcept;
    [[nodiscard]] static platform::PeerConnectionClient::Channel toConnection(Peer::Channel channel) noexcept;
    [[nodiscard]] static Peer::Channel toPeer(platform::PeerConnectionClient::Channel channel) noexcept;

    [[nodiscard]] Link& open(std::uint32_t player, std::uint32_t attempt);
    void offer(std::uint32_t player);
    void answer(std::uint32_t player, std::uint32_t attempt, std::string_view text);
    void drop(std::uint32_t player);
    void giveUp(std::uint32_t player, Failure::Code code, const std::string& reason);
    [[nodiscard]] Link& getJoinedLink(std::uint32_t player);
    void hear(std::uint32_t player, const platform::PeerConnectionsClient::Event& event);
    void releaseClosed();

    void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);
    void receivePeer(HaylenSink sink);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player);
    void disconnect(std::uint32_t player);
    void remove();

    platform::PeerConnectionsClient service;
    std::string configuration;
    bool localAddresses = false;
    double signalTimeout = 0.0;
    Peer::Role role = Peer::Role::Member;
    std::uint32_t localPlayer = 0;
    bool added = false;
    std::unique_ptr<WebRtcPeer> provider;
    std::map<std::uint32_t, Link> links;
    Entries notices;
    std::unique_ptr<PeerEvents> events;
};

} // namespace haylen::net
