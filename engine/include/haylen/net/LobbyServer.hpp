#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::net {

class HostLimits;
class RateLimit;
enum class LobbyRefusal : std::uint8_t;

// The meeting place of the players of a game, which a dedicated server or an app runs over the server peers that it is given, such as the ones of a WebSocket server for pages and of a UDP session for native apps, so players of every platform share its lobbies. A player reaches it with a `LobbyConnection`, hosts a lobby, joins one by its ID or its invite code or searches the public ones by their data. The member that entered first after the owner left owns the lobby, and a lobby that its last member left ends. The server carries the signals of the direct connections between the members of a lobby, and the messages of those that no direct connection joins, within the bytes that each player may send. It keeps everything in memory, holds no account of a player and closes no peer but its own.
class LobbyServer final {
  public:
    // What one server takes: its lobbies, the members of each lobby, the lobbies that one player is in at once, the requests that a player makes in a second, where a search counts as ten, and the bytes that the server carries for a player in a second. A message or a signal counts its bytes and the data of a lobby its bytes for each member. The connections of the players keep to those bytes by themselves. A player that passes them for longer than a few seconds loses its signals and its messages without a guarantee, and leaves its lobby with a reliable message or new data.
    // The joins that name no lobby are counted for each player and for each address, so nobody finds a private lobby by trying invite codes over many connections. Both are the joins at once and those of a minute after, and the server then refuses every join until time makes room. The players behind one router or one proxy share an address.
    // A connection that does not greet the server as a player within `greetingTimeout` seconds ends, so silent ones never fill the places of the peers.
    struct Options {
        std::uint32_t maxLobbies = 1000;
        std::uint32_t maxMembers = 64;
        std::uint32_t maxLobbiesPerPlayer = 4;
        double maxRequestsPerSecond = 100.0;
        double maxBytesPerSecond = 1048576.0;
        double maxFailedJoinsPerMinute = 10.0;
        double maxAddressFailedJoinsPerMinute = 60.0;
        double greetingTimeout = 5.0;
    };

    // The players that are connected, the lobbies with all their members, and the bytes of the messages that the server carried between players since it started.
    struct Stats {
        std::uint32_t players = 0;
        std::uint32_t lobbies = 0;
        std::uint32_t members = 0;
        std::uint64_t relayedBytes = 0;
    };

    // The fewest bytes in a second that a server may take from a player, which are those of the largest message.
    static constexpr double kMinBytesPerSecond = 262144.0;

    // Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] static std::shared_ptr<LobbyServer> create(const Options& options);

    LobbyServer(const LobbyServer&) = delete;
    LobbyServer& operator=(const LobbyServer&) = delete;
    ~LobbyServer();

    // Serves the lobbies to the clients of the peer too, which the server holds until it closes. Throws `std::invalid_argument` for a peer that is not the server of its session, whose largest reliable message is not the one of the other peers or that is too small for the answer of a search, and `std::logic_error` for a server that closed.
    void addPeer(Peer peer);

    // Reads what the players sent and answers it, with the seconds of a steady clock, and tells whether anything arrived. The network plugin calls it at the start of every frame.
    bool update(double now);

    [[nodiscard]] Stats getStats() const noexcept;

    // Ends every lobby and lets go of the peers, which ends the connections of their players.
    void close() noexcept;
    [[nodiscard]] bool isClosed() const noexcept {
        return closed;
    }

  private:
    // The peer of the server that a player reached and its ID there.
    using ClientKey = std::pair<std::size_t, std::uint32_t>;

    // A peer that a member opened in its lobby and the connections of it that either side ended.
    struct Station {
        std::uint32_t number = 0;
        Peer::Role role = Peer::Role::Member;
        std::uint32_t ways = 0;
        std::vector<std::uint32_t> cut;
    };

    struct Member {
        std::uint32_t number = 0;
        ClientKey client;
        std::uint32_t place = 0;
        Station station;
    };

    // The members in the order they entered, whose numbers and stations no later one takes again.
    struct Lobby {
        std::string id;
        std::string code;
        std::uint32_t maxMembers = 0;
        MatchmakerClient::Visibility visibility = MatchmakerClient::Visibility::Public;
        core::Variant data;
        std::vector<Member> members{};
        std::uint32_t owner = 0;
        std::uint32_t nextMember = 1;
        std::uint32_t nextStation = 1;
    };

    // A player that the server ended, or that left by itself, keeps its entry until the end of the update, so the rest of its messages change nothing.
    struct Client {
        std::string name;
        std::string address;
        std::map<std::uint32_t, Lobby*> places;
        std::unique_ptr<RateLimit> requests;
        std::unique_ptr<RateLimit> bytes;
        std::unique_ptr<RateLimit> failedJoins;

        // When the server ends a player that has not greeted it yet or that it refused, which closes the connection itself once it read why.
        double deadline = 0.0;
        bool greeted = false;
        bool refused = false;
        bool ended = false;
        bool left = false;
    };

    // The letters and digits of an invite code, without the ones that look alike, and how many a code has.
    static constexpr std::string_view kCodeLetters = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static constexpr std::size_t kCodeSize = 6;
    static constexpr std::size_t kIdBytes = 8;
    static constexpr double kSearchCost = 10.0;
    static constexpr double kSecondsPerMinute = 60.0;

    // The seconds of bytes that a player may send at once, since a network that stood still hands over what it held together.
    static constexpr double kBurstSeconds = 4.0;

    explicit LobbyServer(const Options& value);

    void hear(ClientKey key, const Peer::Event& event);
    void answer(ClientKey key, Client& client, std::span<const std::byte> data);
    void greet(ClientKey key, Client& client, std::uint32_t version, std::string name);
    void host(ClientKey key, Client& client, std::uint32_t place, std::uint32_t maxMembers, MatchmakerClient::Visibility visibility, core::Variant data);
    void join(ClientKey key, Client& client, std::uint32_t place, std::string_view lobby);
    void replaceData(ClientKey key, Client& client, std::uint32_t place, core::Variant data, std::size_t size);
    void find(ClientKey key, std::uint32_t request, const core::Variant& filter);
    void openPeer(ClientKey key, const Client& client, std::uint32_t place, Peer::Role role, std::uint32_t ways);
    void closePeer(ClientKey key, const Client& client, std::uint32_t place);
    void cut(ClientKey key, const Client& client, std::uint32_t place, std::uint32_t station);
    void signal(ClientKey key, Client& client, std::uint32_t place, std::uint32_t station, std::string text);
    void relay(ClientKey key, Client& client, Peer::Channel channel, std::span<const std::byte> data);

    void enter(ClientKey key, Client& client, std::uint32_t place, Lobby& lobby);
    void leave(ClientKey key, Client& client, std::uint32_t place);
    void refuse(ClientKey key, std::uint32_t place, LobbyRefusal refusal);
    void closeStation(Lobby& lobby, Member& member);
    void endOverdue() noexcept;
    void removeEnded();
    void disconnect(ClientKey key) const;

    [[nodiscard]] static bool reaches(const Station& from, const Station& to) noexcept;
    [[nodiscard]] static Member& getMember(Lobby& lobby, ClientKey key);
    [[nodiscard]] static Member* findStation(Lobby& lobby, std::uint32_t station) noexcept;
    [[nodiscard]] Lobby* findLobby(std::string_view name) noexcept;
    [[nodiscard]] std::uint32_t getRate() const noexcept;
    [[nodiscard]] std::string makeId() const;
    [[nodiscard]] std::string makeCode() const;

    // Whether the failed joins of the player and of its address leave room for one more, which `countFailedJoin` counts.
    [[nodiscard]] bool canFailJoin(Client& client);
    void countFailedJoin(Client& client);

    // Writes the bytes of the writer to a player, whose connection may have ended without the server having read it, so the player then leaves at the end of the update.
    void send(ClientKey key, Peer::Channel channel);

    Options options;
    std::vector<Peer> peers;
    std::map<ClientKey, Client> clients;
    std::map<std::string, std::unique_ptr<Lobby>, std::less<>> lobbies;
    std::map<std::string, Lobby*, std::less<>> codes;
    std::unique_ptr<HostLimits> addressFailedJoins;
    core::ByteWriter writer;
    double now = 0.0;
    std::uint64_t relayedBytes = 0;
    bool closed = false;
};

} // namespace haylen::net
