#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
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
    // What one server takes: its lobbies, the members of each lobby, the lobbies that one player is in at once, the requests that a player makes in a second, where a search counts as ten, and the bytes that the server carries for a player in a second. A message or a signal counts its bytes, and the data of a lobby or of a member its bytes for each member. The connections of the players keep to those bytes by themselves. A player that passes them for longer than a few seconds loses its signals and its messages without a guarantee, and leaves its lobby with a reliable message or new data.
    // The joins that name no lobby are counted for each player and for each address, so nobody finds a private lobby by trying invite codes over many connections. Both are the joins at once and those of a minute after, and the server then refuses every join until time makes room. The players behind one router or one proxy share an address.
    // A connection that does not greet the server as a player within `greetingTimeout` seconds ends, so silent ones never fill the places of the peers.
    // A player whose connection ends keeps its places for `resumeWindow` seconds and comes back to them with the secret of its greeting, while the other members see that it is away. After them, or at once for 0, it leaves its lobbies. A lobby whose members are all away ends earlier once the server needs its place for another one.
    struct Options {
        std::uint32_t maxLobbies = 1000;
        std::uint32_t maxMembers = 64;
        std::uint32_t maxLobbiesPerPlayer = 4;
        double maxRequestsPerSecond = 100.0;
        double maxBytesPerSecond = 1048576.0;
        double maxFailedJoinsPerMinute = 10.0;
        double maxAddressFailedJoinsPerMinute = 60.0;
        double greetingTimeout = 5.0;
        double resumeWindow = 60.0;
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

    struct Client;

    struct Member {
        std::uint32_t number = 0;
        Client* client = nullptr;
        std::uint32_t place = 0;
        Station station;
        core::Variant data;
    };

    // What a player asks for with a lobby that it hosts or joins, and what it brings into it.
    struct Request {
        std::uint32_t maxMembers = 0;
        MatchmakerClient::Visibility visibility = MatchmakerClient::Visibility::Public;
        core::Variant data{};
        core::Variant memberData{};
        std::string appVersion{};
    };

    // The members in the order they entered, whose numbers and stations no later one takes again.
    struct Lobby {
        std::string id;
        std::string code;
        std::uint32_t maxMembers = 0;
        MatchmakerClient::Visibility visibility = MatchmakerClient::Visibility::Public;
        core::Variant data;

        // The version of the app of its players, and whether its owner lets nobody else join.
        std::string appVersion;
        bool locked = false;
        std::vector<Member> members{};
        std::uint32_t owner = 0;
        std::uint32_t nextMember = 1;
        std::uint32_t nextStation = 1;
        std::uint32_t nextEpoch = 1;
    };

    // A player, whose number and secret bring it back to its places over another connection. It has no key while it is away. A player that the server ended, or whose connection turned out to have ended, keeps its entry until the end of the update, so the rest of its messages change nothing.
    struct Client {
        std::uint32_t number = 0;
        std::string secret;
        std::optional<ClientKey> key;
        std::string name;
        std::string address;
        std::map<std::uint32_t, Lobby*> places;
        std::unique_ptr<RateLimit> requests;
        std::unique_ptr<RateLimit> bytes;
        std::unique_ptr<RateLimit> failedJoins;

        // When the server ends a player that has not greeted it yet, that it refused, which closes the connection itself once it read why, or that is away.
        double deadline = 0.0;
        bool greeted = false;
        bool refused = false;
        bool ended = false;
        bool lost = false;
    };

    // The letters and digits of an invite code, without the ones that look alike, and how many a code has.
    static constexpr std::string_view kCodeLetters = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static constexpr std::size_t kCodeSize = 6;
    static constexpr std::size_t kIdBytes = 8;
    static constexpr std::size_t kSecretBytes = 16;
    static constexpr double kSearchCost = 10.0;
    static constexpr double kSecondsPerMinute = 60.0;
    static constexpr double kMillisecondsPerSecond = 1000.0;

    // The seconds of bytes that a player may send at once, since a network that stood still hands over what it held together.
    static constexpr double kBurstSeconds = 4.0;

    explicit LobbyServer(const Options& value);

    void hear(ClientKey key, const Peer::Event& event);
    void answer(Client& client, std::span<const std::byte> data);
    void greet(Client& client, std::uint32_t version, std::string name, Client* held);
    void host(Client& client, std::uint32_t place, Request request);
    void join(Client& client, std::uint32_t place, std::string_view lobby, Request request);
    void joinOrHost(Client& client, std::uint32_t place, const core::Variant& filter, Request request);
    void replaceData(Client& client, std::uint32_t place, core::Variant data, std::size_t size);
    void replaceMemberData(Client& client, std::uint32_t place, core::Variant data, std::size_t size);
    void removeMember(const Client& client, std::uint32_t place, std::uint32_t number);
    void transferOwnership(const Client& client, std::uint32_t place, std::uint32_t number);
    void setLocked(const Client& client, std::uint32_t place, bool locked);
    void find(Client& client, std::uint32_t request, const core::Variant& filter, std::string_view appVersion);
    void openPeer(Client& client, std::uint32_t place, Peer::Role role, std::uint32_t ways);
    void closePeer(const Client& client, std::uint32_t place);
    void cut(const Client& client, std::uint32_t place, std::uint32_t station);
    void signal(Client& client, std::uint32_t place, std::uint32_t station, std::string text);
    void relay(Client& client, Peer::Channel channel, std::span<const std::byte> data);

    void enter(Client& client, std::uint32_t place, Lobby& lobby, core::Variant memberData);

    // Whether the server has room for another lobby. A lobby whose members are all away gives way to it, the one that waits longest first.
    [[nodiscard]] bool makeRoom();

    // Why the player cannot enter the lobby, or nothing.
    [[nodiscard]] std::optional<LobbyRefusal> findObstacle(const Client& client, const Lobby& lobby, std::string_view appVersion) const;

    // Whether a search for the filter by a player of the version finds the lobby, which somebody who is connected has to attend.
    [[nodiscard]] static bool isFound(const Lobby& lobby, const core::Variant& filter, std::string_view appVersion);

    // The lobby of the place while the player owns it, or null, since the lobby may have changed hands while the request was on its way.
    [[nodiscard]] static Lobby* findOwned(const Client& client, std::uint32_t place);
    void tellOwner(const Lobby& lobby);

    // Takes what new data costs, its bytes for each member up to all that the player may send in a second. A player without room for it leaves the lobby, and the function then answers false.
    [[nodiscard]] bool payForData(Client& client, std::uint32_t place, std::size_t size);
    void leave(Client& client, std::uint32_t place);
    void refuse(Client& client, std::uint32_t place, LobbyRefusal refusal, std::string_view version = {});
    void closeStation(Lobby& lobby, Member& member);

    // Tells the member every member of the lobby, itself among them, and who of them is away.
    void tellMembers(const Lobby& lobby, const Member& member);
    void tellConnection(const Lobby& lobby, const Member& member);

    // Opens the connections between the peer of the member and the ones that it reaches, which each side hears of the other.
    void introduce(Lobby& lobby, const Member& member, bool again);

    // Takes the connection of a player away, which stays in its lobbies for the window or ends.
    void lose(Client& client);
    void leaveAway(Client& client);

    // The player with the number and the secret of a greeting that still holds places, or null.
    [[nodiscard]] Client* findHeld(std::uint32_t number, std::string_view secret);
    void resume(Client& held, Client& fresh);

    // Ends the players whose time ran out, then the connections that broke the protocol or turned out to have ended.
    void endOverdue() noexcept;
    void removeEnded();
    void disconnect(ClientKey key) const;

    [[nodiscard]] static bool reaches(const Station& from, const Station& to) noexcept;
    [[nodiscard]] static Member& getMember(Lobby& lobby, const Client& client);
    [[nodiscard]] static Member* findStation(Lobby& lobby, std::uint32_t station) noexcept;
    [[nodiscard]] Lobby* findLobby(std::string_view name) noexcept;
    [[nodiscard]] std::uint32_t getRate() const noexcept;
    [[nodiscard]] std::uint32_t getWindow() const noexcept;
    [[nodiscard]] std::string makeId() const;
    [[nodiscard]] std::string makeCode() const;

    // Whether the failed joins of the player and of its address leave room for one more, which `countFailedJoin` counts.
    [[nodiscard]] bool canFailJoin(Client& client);
    void countFailedJoin(Client& client);

    // Writes the bytes of the writer to a player that is not away, whose connection may have ended without the server having read it, so the player is then lost at the end of the update.
    void send(Client& client, Peer::Channel channel);

    Options options;
    std::vector<Peer> peers;

    // The players by their numbers and those with a connection by the key of it.
    std::map<std::uint32_t, std::unique_ptr<Client>> clients;
    std::map<ClientKey, Client*> connections;
    std::uint32_t nextClient = 1;

    // The connections that another one of the same player took the place of, which end after the update read every peer.
    std::vector<ClientKey> replaced;

    std::map<std::string, std::unique_ptr<Lobby>, std::less<>> lobbies;
    std::map<std::string, Lobby*, std::less<>> codes;
    std::unique_ptr<HostLimits> addressFailedJoins;
    core::ByteWriter writer;
    double now = 0.0;
    std::uint64_t relayedBytes = 0;
    bool closed = false;
};

} // namespace haylen::net
