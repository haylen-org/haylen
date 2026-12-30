#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/SignalledSession.hpp"
#include "haylen/net/WebRtcSession.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

class DirectExchange;
class DirectPeer;
class UdpSocket;
struct NetworkEndpoint;

// The connections of one player to the other players of a session over UDP, without a server between them, for the apps of every platform but a page of a browser, which `WebRtcSession` reaches. Two players behind the routers of their homes find a way to each other with their signals: each one asks a STUN server, such as a `UdpSession` server, which address the network outside sees it at, tells it to the other one, and both send to each other at once, so each router takes the packets of the other side as answers. Most pairs of networks open such a way, over IPv4 or IPv6. Where both routers give each connection another port, or a company blocks it, none opens, and a server carries the messages instead, as the peers of a `LobbyConnection` do by themselves. A player joins the peer once a way opened. Every packet is sealed with XChaCha20-Poly1305 under keys that the two players agree with X25519 through their signals, so whoever carries the signals vouches for the players. The packets travel through UDP sockets on the event loop of the job system that the session was given, the session reads them when it updates, and the peer keeps the session alive.
class DirectSession final : public SignalledSession, public std::enable_shared_from_this<DirectSession> {
  public:
    // The session asks the STUN servers of the list, whose addresses are such as `stun:lobby.example.com:4000`, where the port 3478 may be left out, and leaves its TURN servers to the sessions of WebRTC, so one list serves both. With `localAddresses` the signals also name the addresses of the player in its own network, so two players of one house reach each other where their router sends no packet back into its own network, and whoever receives the signals then learns those addresses. A connection that hears nothing of the other side for `timeout` seconds ends, one waits `signalTimeout` seconds for the signal of the other player, and every connection takes `maxPacketsPerSecond` packets from the other side and drops the rest. The failure hint is a sentence that the message of every failure of the sockets ends with, such as what the project of the app lacks for network access.
    struct Options {
        std::vector<WebRtcSession::IceServer> iceServers{};
        bool localAddresses = false;
        std::uint64_t maxMessageSize = 262144;
        double timeout = 5.0;
        double signalTimeout = 15.0;
        double maxPacketsPerSecond = 2000.0;
        std::string failureHint{};
    };

    // Whether the platform gives apps the UDP sockets that the session needs.
    [[nodiscard]] static bool isSupported() noexcept;

    // Whether the address names a STUN server that a session takes.
    [[nodiscard]] static bool isStunServer(std::string_view url) noexcept;

    // Throws `core::ContractError` with `unsupported` on a platform without UDP sockets, and `std::invalid_argument` for options out of their ranges, such as an address that names no STUN or TURN server.
    [[nodiscard]] static std::shared_ptr<DirectSession> create(core::JobSystem& jobSystem, Options options);

    ~DirectSession() override;

    [[nodiscard]] Peer addPeer(Peer::Role role, std::uint32_t player) override;
    void connect(std::uint32_t player) override;
    void signal(std::uint32_t player, std::string_view text) override;
    void receive(core::FunctionRef<void(const Event&)> visitor) override;
    [[nodiscard]] bool reaches(std::uint32_t player) const noexcept override;
    [[nodiscard]] bool hasEvents() const noexcept override;

    // Reads the packets that arrived, moves the search for a way to each player on and writes the packets that are due, with the seconds of a steady clock. The network plugin calls it at the start of every frame of an app in the foreground, so a connection of an app in the background falls silent.
    void update(double now);

    // Writes the messages that the app sent since the last update, which the network plugin does at the end of every frame that draws, so they leave in the frame that sent them.
    void flush(double now);

    // Lets go of the sockets and every connection at once, without telling the other side, which the owner of the job system does before the job system ends, such as an engine that stops. The peer reaches no player after.
    void detach() noexcept;

  private:
    friend class DirectPeer;

    // One socket for each family of addresses, since a router maps each socket apart. A machine without a network of the family has no socket of it.
    struct Way {
        std::unique_ptr<UdpSocket> socket;
        bool opened = false;
        bool ended = false;
    };

    // A STUN server as the options name it.
    struct Server {
        std::string host;
        std::uint16_t port = 0;
    };

    static constexpr std::string_view kScheme = "stun:";
    static constexpr std::uint16_t kStunPort = 3478;

    // The largest message of the unreliable channel, whose pieces fit in the smallest congestion window.
    static constexpr std::uint64_t kMaxUnreliableSize = 4400;

    DirectSession(core::JobSystem& jobSystem, Options settings, std::vector<Server> stunServers);

    [[nodiscard]] static std::optional<Server> readServer(std::string_view url);

    void findServers();
    void hearServer(const std::vector<std::string>& addresses, std::uint16_t port);
    void openSocket(std::size_t index);
    [[nodiscard]] bool areSocketsReady() const noexcept;
    void shareLocalAddresses();
    void hear(std::span<const std::uint8_t> bytes, std::string_view host, int port);
    void sendPacket(const NetworkEndpoint& endpoint, std::span<const std::byte> packet);
    [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel channel) const noexcept;
    void checkOpen() const;

    void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);
    void receivePeer(HaylenSink sink);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player) const;
    void disconnect(std::uint32_t player);
    void remove() noexcept;

    core::JobSystem* jobs;
    Options options;
    std::vector<Server> servers;
    std::vector<NetworkEndpoint> foundServers;
    std::size_t searches = 0;
    std::unique_ptr<DirectExchange> exchange;
    std::unique_ptr<DirectPeer> provider;
    std::array<Way, 2> ways;
    std::string failure;
    bool addressesDue = false;
    Peer::Role role = Peer::Role::Member;
    std::uint32_t localPlayer = 0;
    bool added = false;
    double now = 0.0;
    core::LifetimeSource lifetime;
};

} // namespace haylen::net
