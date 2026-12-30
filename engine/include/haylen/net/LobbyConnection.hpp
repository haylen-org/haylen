#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/DirectSession.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/LobbyClient.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/TransportClient.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"

namespace haylen::net {

class LobbyMatchmaker;
class LobbyOutbox;
class LobbyPeer;
class LobbyPlace;
class LobbyTransport;

// The connection of one player to a `LobbyServer` over a client peer of any transport. It is a matchmaker, whose lobbies are those of the server, and a transport, whose peers join the members of a lobby, so a game that names them reaches the lobbies of its own server as it reaches those of a store. A peer of a lobby reaches the others through the server at once and moves each of them to a direct connection once one opens, without losing or reordering a message, where the networks of the two players allow it.
// A connection whose peer loses the server is `Reconnecting`: it waits for the peer to join again, as the one of a UDP session and of a WebSocket with `reconnect` do, and then takes its lobbies back, which the server keeps for a while. The members that it reaches directly stay all along. Once the server kept them for no longer, the connection closes, and those members stay until the holder of the peer lets it go.
class LobbyConnection final : public std::enable_shared_from_this<LobbyConnection> {
  public:
    // The name that the other members of a lobby see, whether the peers look for direct connections and the STUN and TURN servers that help them. Two apps with UDP sockets connect over UDP, through the STUN servers that both name, and WebRTC reaches a page of a browser. With `localAddresses` the members of a lobby learn the addresses of this player in its own network, over either way, so two players of one house reach each other where their router sends no packet back into its own network. A peer whose own connection fails closes this one at once, and so does a server that the peer did not reach within `timeout` seconds of the first update, over any transport. The network plugin gives what opens the connections: the function that makes a session over UDP, which is empty on a platform without UDP sockets, and the service of the platform for WebRTC.
    struct Options {
        std::string playerName{};
        bool direct = true;
        std::vector<WebRtcSession::IceServer> iceServers{};
        bool localAddresses = false;
        double connectTimeout = 10.0;
        std::function<std::shared_ptr<DirectSession>(DirectSession::Options)> makeDirectSession{};
        platform::PeerConnectionsClient peerConnections{};
    };

    enum class State : std::uint8_t {
        Connecting,
        Open,
        Closed,
        Reconnecting,
    };

    // The largest messages of a peer of a lobby, which leave room for its headers in the largest message of a server and in one packet of a network. A connection whose server carries less carries less too.
    static constexpr std::uint64_t kMaxReliableSize = 262123;
    static constexpr std::uint64_t kMaxUnreliableSize = 1024;

    // Takes the peer over, which may still connect. Throws `std::invalid_argument` for a peer that is not the client of its session, a name that is too long, an ICE server without addresses and a timeout that is not above 0 or not finite.
    [[nodiscard]] static std::shared_ptr<LobbyConnection> create(Peer peer, const Options& options);

    LobbyConnection(const LobbyConnection&) = delete;
    LobbyConnection& operator=(const LobbyConnection&) = delete;
    ~LobbyConnection();

    // The objects that `haylen.net.Matchmakers` and `haylen.net.Transports` take, which stay valid while the connection lives. The transport takes a map of options with the ID of a lobby that the player entered under `lobby`.
    [[nodiscard]] MatchmakerClient getMatchmaker() noexcept;
    [[nodiscard]] TransportClient getTransport() noexcept;

    [[nodiscard]] State getState() const noexcept {
        return state;
    }

    // Why the connection closed by itself, and nothing while it lasts and once the app closed it.
    [[nodiscard]] const std::optional<Failure>& getFailure() const noexcept {
        return failure;
    }

    // Ends once the connection closed, for whoever registered its matchmaker and its transport.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // Reads what the server sent, moves the direct connections on and tells whether anything arrived, with the seconds of a steady clock. The network plugin calls it at the start of every frame.
    bool update(double now);

    // Whether the connection closed and no peer of a lobby still reaches players directly, so nothing is left to update.
    [[nodiscard]] bool isOver() const noexcept {
        return state == State::Closed && lobbyPeers.empty();
    }

    // Whether a peer of a lobby has events that wait for its reader.
    [[nodiscard]] bool hasEvents() const noexcept;

    // Leaves every lobby, whose holders hear that it closed, and ends the connection to the server.
    void close();

  private:
    friend class LobbyMatchmaker;
    friend class LobbyPeer;
    friend class LobbyPlace;
    friend class LobbyTransport;

    // Every sentence of a failure lives as long as the program.
    static constexpr Failure kEnded{.code = Failure::Code::Failed, .message = "The connection to the lobby server ended."};
    static constexpr Failure kForgotten{.code = Failure::Code::SessionExpired, .message = "The lobby server no longer knows the player, so its lobbies ended."};
    static constexpr double kMillisecondsPerSecond = 1000.0;

    LobbyConnection(Peer value, const Options& settings);

    [[nodiscard]] LobbyClient hostLobby(HaylenCallback events, const MatchmakerClient::LobbyOptions& lobby);
    [[nodiscard]] LobbyClient joinLobby(std::string_view lobby, HaylenCallback events, const MatchmakerClient::JoinOptions& join);
    [[nodiscard]] LobbyClient joinOrHostLobby(const core::Variant& filter, HaylenCallback events, const MatchmakerClient::LobbyOptions& lobby);
    void findLobbies(const MatchmakerClient::SearchOptions& search, HaylenCallback done);
    [[nodiscard]] PeerClient openPeer(Peer::Role role, const core::Variant& transportOptions);

    // Makes the session of the direct connections over UDP, or none where nothing would tell the other players an address of this one.
    [[nodiscard]] std::shared_ptr<DirectSession> makeDirectSession() const;

    [[nodiscard]] LobbyPlace& addPlace(core::ContractCallback events, std::string_view appVersion);
    void removePlace(LobbyPlace& place) noexcept;
    void removePeer(LobbyPeer& lobbyPeer) noexcept;

    void hear(const Peer::Event& event);
    void endWait();

    // Greets the server over a connection that opened, with what brings the player back to its places.
    void greet(std::uint32_t server);
    void hearGreeting(std::uint32_t player, std::string value, double window, bool again);

    // Ends what the server alone carried once it is gone, and waits for it to come back.
    void loseServer();
    [[nodiscard]] std::vector<std::uint32_t> getPlaceNumbers() const;
    void read(std::span<const std::byte> data, Peer::Channel channel);
    void answerSearch(std::uint32_t request, std::span<const HaylenNetMatchmakerLobbyInfo> lobbies, const std::optional<Failure>& refused);
    void finish(const Failure& reason);
    void requireOpen() const;

    // Tells whoever holds a place or waits for an answer. A listener that fails keeps neither the rest of the message nor the ones after it from being read, and the update throws its failure once it read them all.
    void report(const core::ContractCallback& listener, const HaylenStruct& arguments);
    void raiseFailures();

    // Sends the message that the writer holds, which waits while no server is there.
    void sendWritten();

    // Sends a message to another peer of the lobby through the server, whose header the peer on the other side reads.
    void relay(std::uint32_t place, std::uint32_t station, Peer::Channel channel, std::span<const std::byte> header, std::span<const std::byte> data);

    // Throws the failure `busy` while more waits for the server than the connection keeps.
    void requireRoom() const;
    [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel channel) const noexcept;

    Options options;
    State state = State::Connecting;
    std::optional<Failure> failure;
    std::unique_ptr<LobbyMatchmaker> matchmaker;
    std::unique_ptr<LobbyTransport> transport;
    std::optional<Peer> peer;
    core::ByteWriter writer;
    std::unique_ptr<LobbyOutbox> outbox;
    double time = 0.0;
    std::optional<double> connectingSince;

    // What the greeting of the server told: the number and the secret of the player, which no log and no event names, and the seconds that the server keeps its places from the loss on.
    std::uint32_t number = 0;
    std::string secret;
    double resumeWindow = 0.0;
    double lostAt = 0.0;
    // Whether the peer said that the server may take the player back, until it is back or gone for good.
    bool serverMayReturn = false;
    std::uint32_t nextNumber = 1;
    std::map<std::uint32_t, std::unique_ptr<LobbyPlace>> places;
    std::map<std::uint32_t, core::ContractCallback> searches;
    std::vector<std::unique_ptr<LobbyPeer>> lobbyPeers;

    // While the connection reads, a callback may let go of what reports to it or close the connection, which then waits until the reading ends.
    bool updating = false;

    // Whether the app itself closes the connection, which also ends the players that its peers reach directly.
    bool closing = false;
    std::optional<Failure> ending;
    std::vector<std::unique_ptr<LobbyPlace>> removedPlaces;
    std::vector<std::unique_ptr<LobbyPeer>> removedPeers;
    std::vector<std::exception_ptr> failures;
    core::LifetimeSource lifetime;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::LobbyConnection::State> : EnumTable<haylen::net::LobbyConnection::State> {
    static constexpr std::array<Entry, 4> kNames{{{"connecting", Value::Connecting}, {"open", Value::Open}, {"closed", Value::Closed}, {"reconnecting", Value::Reconnecting}}};
};

} // namespace haylen::core
