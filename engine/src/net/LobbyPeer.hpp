#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/DirectSession.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/SignalledSession.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "net/LobbyProtocol.hpp"
#include "net/PeerEvents.hpp"

namespace haylen::net {

class LobbyConnection;
class LobbyPlace;

// The peer that joins the members of a lobby, whose players are the numbers of the members. Every message starts through the lobby server and goes directly once a direct connection to the player opens. Both ways carry the reliable messages of a channel under one count, so the other side puts those that overtook each other back in order and drops one that comes twice. A message that went directly stays here until the other side confirmed it, so when the direct connection ends, whatever was on its way goes again through the server, and nobody notices more than a moment of delay.
// The players that the server alone reaches leave once either side loses the server, and the ones with a direct connection stay. When the server opens the connection of two players again, each side tells the other whether it kept the earlier one. It goes on only if both did, and otherwise both sides start a new one, whose player joined again.
class LobbyPeer final : public PeerProvider {
  public:
    // The most bytes that the peer writes in front of a message: its epoch and its mark.
    static constexpr std::uint64_t kHeaderSize = 15;

    // The sessions open the direct connections over UDP and over WebRTC, and each one is null where the platform or the options of the connection lack it.
    LobbyPeer(std::shared_ptr<LobbyConnection> owner, LobbyPlace& value, Peer::Role peerRole, std::shared_ptr<DirectSession> udp, std::shared_ptr<WebRtcSession> browser);
    ~LobbyPeer() override;

    [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override;
    [[nodiscard]] PeerClient::Role getRole() noexcept override;
    [[nodiscard]] std::uint64_t getMaxMessageSize(PeerClient::Channel channel) noexcept override;
    void send(std::uint32_t to, PeerClient::Channel channel, std::span<const std::byte> data) override;
    void receive(HaylenSink sink) noexcept override;
    [[nodiscard]] PeerClient::Stats getStats(std::uint32_t other) override;
    void disconnect(std::uint32_t other) override;
    void release() noexcept override;

    // What the server tells: the station of this peer, the peers that it reaches, the signals of their direct connections and the messages that it carried.
    void open(std::uint32_t value);
    void join(const LobbyProtocol::Message& opened);
    void leave(std::uint32_t other);
    void signal(std::uint32_t other, std::string_view text);
    void hear(std::uint32_t other, Peer::Channel channel, std::span<const std::byte> data);

    // Moves the direct connections on and measures the way through the server.
    void update(double now);

    // Either this side or a member lost the server, so only a direct connection still reaches it.
    void loseServer();
    void loseMember(std::uint32_t other);

    // Ends the players that neither came back with the server nor are away themselves, once the server told all.
    void endUntold(core::FunctionRef<bool(std::uint32_t)> isAway);

    // Every player leaves, since the player is no longer in the lobby.
    void end();

    // The server is gone for good, and the peer keeps the players that it reaches directly.
    void detach();

    // The ways of `LobbyProtocol` that this side opens direct connections over.
    [[nodiscard]] std::uint32_t getWays() const noexcept;

    [[nodiscard]] bool isOpen() const noexcept {
        return station != 0;
    }

    [[nodiscard]] bool hasEvents() const noexcept {
        return !events.empty();
    }

    [[nodiscard]] LobbyPlace* getPlace() const noexcept {
        return place;
    }

  private:
    // What a message is, in the low bits of the integer in front of its bytes, whose high bits hold the count of a reliable message.
    enum class Kind : std::uint8_t {
        Message,
        // The counts up to which every reliable message arrived.
        Confirmation,
        // The direct connection ended, and everything goes through the server.
        Fallback,
        Ping,
        Pong,
        // Whether the side kept the connection that the server opened again.
        Reopened,
    };

    struct KeptMessage {
        std::uint64_t number = 0;
        std::vector<std::byte> data;
    };

    // One reliable channel to a player and back: the messages that went directly and wait for a confirmation, and those that arrived before an earlier one, whose bytes an unordered channel handed over at once.
    struct Stream {
        std::uint64_t sent = 0;
        std::deque<KeptMessage> kept;
        std::size_t keptBytes = 0;
        std::uint64_t arrived = 0;
        std::uint64_t confirmed = 0;
        std::map<std::uint64_t, std::vector<std::byte>> ahead;
        std::size_t aheadBytes = 0;
    };

    // One way to open direct connections, with the session that opens them and the peer of this player there.
    struct Way {
        std::uint32_t bit = 0;
        std::shared_ptr<SignalledSession> session;
        std::optional<Peer> peer;
    };

    // The connection to a player: its station, the way that both sides open direct connections over, which is null where they share none, whether this side sends directly and whether the one direct connection of the two ended.
    struct Link {
        std::uint32_t station = 0;
        std::uint32_t ways = 0;
        Way* way = nullptr;
        bool sendsDirectly = false;
        bool fellBack = false;

        // The number that the server gave the connection, whether either side lost the server meanwhile, so nothing goes through it, and whether the answer of the other side to a new number is still on its way.
        std::uint32_t epoch = 0;
        bool away = false;
        bool settling = false;
        Stream ordered{};
        Stream unordered{};
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
        double roundTrip = 0.0;
        double pingedAt = 0.0;
        double answeredAt = 0.0;
        double confirmedAt = 0.0;
    };

    // A connection that the server opened again and that this side did not keep, which joins once the other side answered.
    struct Opening {
        std::uint32_t player = 0;
        std::uint32_t epoch = 0;
        std::uint32_t ways = 0;
    };

    // A message through the server that overtook the answer of the other side.
    struct EarlyMessage {
        std::uint32_t station = 0;
        std::uint32_t epoch = 0;
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        std::vector<std::byte> data;
    };

    // The events that a reading hands over, with the peer that follows them.
    struct Reading {
        HaylenSink sink{};
        LobbyPeer* peer = nullptr;
    };

    static constexpr std::uint32_t kKindBits = 3;

    // The most that the messages which wait for an earlier one take, and the ones that wait for a confirmation, where each one counts at least the cost of its entry, and the seconds between two pings and two confirmations. A player that goes past either bound does not follow the protocol, so its connection ends.
    static constexpr std::size_t kBytesPerMegabyte = 1024U * 1024U;
    static constexpr std::size_t kMaxAheadBytes = 8U * kBytesPerMegabyte;
    static constexpr std::size_t kMaxKeptBytes = 64U * kBytesPerMegabyte;
    static constexpr std::size_t kEntryCost = 64;
    static constexpr double kPingInterval = 1.0;
    static constexpr double kConfirmationInterval = 0.25;

    static void forward(void* user, const void* item);
    void followRead(const Peer::Event& event);

    [[nodiscard]] std::map<std::uint32_t, Link>::iterator findStation(std::uint32_t other) noexcept;
    [[nodiscard]] bool isLeaving(std::uint32_t other) const noexcept;
    [[nodiscard]] Link& getLink(std::uint32_t other);
    void sendReliable(Link& link, Peer::Channel channel, std::span<const std::byte> data);
    void writeMark(Kind kind, std::uint64_t number);
    void relay(const Link& link, Kind kind, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> data);
    void sendDirectly(const Link& link, Kind kind, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> data);
    void deliver(std::uint32_t other, Link& link, Peer::Channel channel, std::span<const std::byte> data);

    // Reads a message that came through the server, which belongs to the connection of its epoch, and one that came either way, and tells whether it kept the form that every peer writes.
    [[nodiscard]] bool readRelayed(std::uint32_t otherStation, Peer::Channel channel, std::span<const std::byte> data);
    [[nodiscard]] bool read(std::uint32_t other, Link& link, Peer::Channel channel, std::span<const std::byte> data);
    void answerPing(Link& link, std::span<const std::byte> content);
    [[nodiscard]] static double readTime(std::span<const std::byte> content);
    [[nodiscard]] bool take(std::uint32_t other, Link& link, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> content);
    static void confirm(Stream& stream, std::uint64_t arrived);

    // Starts the direct connection of the link, or hands it a signal, which a platform may refuse.
    static void connectDirectly(const Link& link, std::optional<std::string_view> text);
    [[nodiscard]] static bool reachesDirectly(const Link& link) noexcept;
    void listen(Way& way);
    void hearSession(const Way& way, const Peer::Event& event);
    void measure(Link& link, double now);
    void sendConfirmation(Link& link, double now);

    // Ends the direct connection and sends everything through the server from now on, with what it may have lost first, or ends the player where no server is there.
    void fallBack(std::uint32_t other, Link& link);
    void relayKept(Link& link);

    // Ends the player on this side alone, whose place in the lobby may still wait for it or for this side.
    void endLink(std::uint32_t other, bool mayReturn);

    // Leaves the players that a direct connection reaches, which the server carries nothing of meanwhile, and ends the others.
    void keepDirect(std::uint32_t other);
    void endAwaited(core::FunctionRef<bool(std::uint32_t station, std::uint32_t other)> isGone);
    [[nodiscard]] std::vector<std::uint32_t> getPlayers() const;

    void addLink(std::uint32_t other, std::uint32_t otherStation, std::uint32_t otherWays, std::uint32_t epoch);
    void tellReopened(std::uint32_t otherStation, std::uint32_t epoch, bool kept);

    // Reads whether the other side kept the connection, which both sides then go on with or start over.
    void hearReopened(std::uint32_t otherStation, std::uint32_t epoch, core::ByteReader& reader);
    void readEarly(std::uint32_t otherStation, std::uint32_t epoch);
    void addLeave(std::uint32_t other, bool mayReturn);

    // The ID that names no player, for the server of a lobby that never joined.
    static constexpr std::uint32_t kNoPlayer = 0;

    std::shared_ptr<LobbyConnection> connection;
    LobbyPlace* place;
    std::uint32_t placeNumber = 0;
    std::uint32_t player = 0;
    Peer::Role role = Peer::Role::Member;
    std::uint32_t station = 0;

    // The session over WebRTC among the ways, which the peer moves on, while the network plugin moves the sessions over UDP on.
    std::shared_ptr<WebRtcSession> webRtc;

    // The ways in the order that two players who both offer them take: UDP reaches the other player without the handshakes of WebRTC, which a page of a browser alone needs.
    std::array<Way, 2> ways;
    std::map<std::uint32_t, Link> links;

    // The connections that wait for the answer of the other side by their stations, and what came through the server before it.
    std::map<std::uint32_t, Opening> openings;
    std::vector<EarlyMessage> early;
    std::size_t earlyBytes = 0;
    PeerEvents events;
    core::ByteWriter header;
    double updatedAt = 0.0;

    // The leaves of each player that wait for the reader. A message to that player still belongs to the connection that ended, so it is lost with it.
    std::map<std::uint32_t, std::uint32_t> unreadLeaves;

    // The players that left while their places in the lobby waited, by their stations, so the join of the same station is their return.
    std::map<std::uint32_t, std::uint32_t> awaited;

    // Whether any player ever joined this peer.
    bool reached = false;
};

} // namespace haylen::net
