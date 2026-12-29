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

#include "haylen/core/ByteWriter.hpp"
#include "haylen/net/DirectSession.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/SignalledSession.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "net/PeerEvents.hpp"

namespace haylen::net {

class LobbyConnection;
class LobbyPlace;

// The peer that joins the members of a lobby, whose players are the numbers of the members. Every message starts through the lobby server and goes directly once a direct connection to the player opens. Both ways carry the reliable messages of a channel under one count, so the other side puts those that overtook each other back in order and drops one that comes twice. A message that went directly stays here until the other side confirmed it, so when the direct connection ends, whatever was on its way goes again through the server, and nobody notices more than a moment of delay.
class LobbyPeer final : public PeerProvider {
  public:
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
    void join(std::uint32_t other, std::uint32_t otherPlayer, std::uint32_t otherWays);
    void leave(std::uint32_t other);
    void signal(std::uint32_t other, std::string_view text);
    void hear(std::uint32_t other, Peer::Channel channel, std::span<const std::byte> data);

    // Moves the direct connections on and measures the way through the server.
    void update(double now);

    // Every player leaves, since the player is no longer in the lobby.
    void end();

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
        Way* way = nullptr;
        bool sendsDirectly = false;
        bool fellBack = false;
        Stream ordered{};
        Stream unordered{};
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
        double roundTrip = 0.0;
        double pingedAt = 0.0;
        double answeredAt = 0.0;
        double confirmedAt = 0.0;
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
    void writeHeader(Kind kind, std::uint64_t number);
    void relay(const Link& link, Kind kind, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> data);
    void sendDirectly(const Link& link, Kind kind, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> data);
    void deliver(std::uint32_t other, Link& link, Peer::Channel channel, std::span<const std::byte> data);

    // Reads a message that came either way, and tells whether it kept the form that every peer writes.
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

    // Sends everything through the server from now on, with what the direct connection may have lost first.
    void fallBack(Link& link);
    void addLeave(std::uint32_t other);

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
    PeerEvents events;
    core::ByteWriter header;
    double updatedAt = 0.0;

    // The leaves of each player that wait for the reader. A message to that player still belongs to the connection that ended, so it is lost with it.
    std::map<std::uint32_t, std::uint32_t> unreadLeaves;

    // Whether any player ever joined this peer.
    bool reached = false;
};

} // namespace haylen::net
