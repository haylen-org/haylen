#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/SignalledSession.hpp"
#include "net/NetworkEndpoint.hpp"
#include "net/PeerEvents.hpp"
#include "net/RateLimit.hpp"
#include "net/StunMessage.hpp"
#include "net/UdpBacklog.hpp"
#include "net/UdpCipher.hpp"
#include "net/UdpConnection.hpp"
#include "net/UdpHandshake.hpp"
#include "net/UdpProtocol.hpp"

namespace haylen::net {

// The connections of a `DirectSession`, which know no socket and no clock: the session hands them the packets that arrived and the time, and sends the packets that they write. A player first asks its STUN servers which address and port the network outside sees it at, and tells it to the other player in a signal with a new public key. Once both signals arrived, both sides send sealed probes to every address of the other one at once, so the router of each side takes the packets of the other as answers to its own. The player with the lower ID opens the connection on the first path whose probes went both ways, and the other one follows the first message on it. Every packet between two players is sealed under keys that only the two hold, so a packet of anyone else changes nothing.
class DirectExchange final {
  public:
    using Output = core::FunctionRef<void(const NetworkEndpoint&, std::span<const std::byte>)>;
    using Notify = core::FunctionRef<void(const SignalledSession::Event&)>;

    // The most bytes of a message, the seconds without a packet that end a connection, the seconds that a player waits for the signal of the other one, the packets of each player that a connection reads per second and whether the players reach each other through the addresses of their own networks.
    struct Options {
        std::uint64_t maxMessageSize = 0;
        double timeout = 0.0;
        double signalTimeout = 0.0;
        double maxPacketsPerSecond = 0.0;
        bool localAddresses = false;
    };

    // The STUN servers that a player asks at most, and the addresses that a signal names.
    static constexpr std::size_t kMaxServers = 4;
    static constexpr std::size_t kMaxAddresses = 8;

    // The seconds that the probes look for a path.
    static constexpr double kProbeTime = 5.0;

    explicit DirectExchange(const Options& settings) noexcept : options(settings) {}

    // Names the local player, whose ID the connections compare with the one of the other side, and whether it serves the others, whose reliable messages then wait here for a player that is slow to take them.
    void setPlayer(std::uint32_t value, bool serves) noexcept {
        localPlayer = value;
        serving = serves;
    }

    // The STUN servers with their numeric addresses, which a player waits for a moment before it asks.
    void setServers(std::vector<NetworkEndpoint> value);

    // The addresses of the player in its own network, which its signals name only where the options share them.
    void setLocalEndpoints(std::vector<NetworkEndpoint> value);

    // Forgets the addresses that the STUN servers saw, once a socket opened again on another port. A connection on its way starts again with the new ones, and an open one goes on, since the other side follows it.
    void forgetAddresses();

    [[nodiscard]] bool knows(std::uint32_t player) const noexcept {
        return links.contains(player);
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return links.size();
    }

    [[nodiscard]] bool reaches(std::uint32_t player) const noexcept;

    // Starts the connection to a player that the exchange does not know yet.
    void connect(std::uint32_t player);

    // Reads a signal of the player, which starts a connection that answers it for a player that the exchange does not know yet. A signal that breaks the form ends the connection with a notice.
    void signal(std::uint32_t player, std::string_view text);

    // Reads a packet that arrived from the endpoint. A packet of no connection and no STUN server changes nothing.
    void hear(const NetworkEndpoint& from, std::span<const std::byte> packet, double time);

    // Moves every connection on and writes the packets that are due.
    void update(double time, Output output);

    // Writes the messages that the player sent since the last update.
    void flush(double time, Output output);

    void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player) const;

    // Ends the connection to the player, who hears it at once after the messages that wait, and this side hears the player leave.
    void disconnect(std::uint32_t player, double time, Output output);

    // Ends every connection for the reason, without telling the other side.
    void fail(Failure::Code code, const std::string& reason);

    // Tells every player that this one ends, and forgets everything.
    void close(double time, Output output);

    void readEvents(HaylenSink sink) {
        events.read(sink);
    }

    void readNotices(Notify visitor);

    [[nodiscard]] bool hasEvents() const noexcept {
        return !events.empty() || !notices.empty();
    }

  private:
    // A way to an address of the other player: the number of the last probe that arrived from it, and when the last probe left for it.
    struct Path {
        NetworkEndpoint endpoint;
        std::uint8_t heard = 0;
        std::optional<double> probedAt;
    };

    // What one player tells the other one: the number of the attempt, its public key and its addresses.
    struct Signal {
        std::uint32_t attempt = 0;
        UdpHandshake::Key key{};
        std::vector<NetworkEndpoint> endpoints;
    };

    // The connection to one player. Every attempt takes a new key pair, so the counters of its seals never meet keys that were used before.
    struct Link {
        std::uint32_t attempt = 1;
        UdpHandshake::Key secretKey{};
        UdpHandshake::Key publicKey{};
        std::optional<UdpHandshake::Key> otherKey;
        bool signalled = false;
        std::optional<double> startedAt;
        std::optional<double> probingAt;
        std::uint64_t id = 0;
        std::unique_ptr<UdpCipher> cipher;
        RateLimit packets;
        std::vector<NetworkEndpoint> offered;
        std::vector<Path> paths;
        std::unique_ptr<UdpConnection> connection;
        UdpBacklog backlog;
        bool overfull = false;
        NetworkEndpoint endpoint;
    };

    struct Query {
        NetworkEndpoint server;
        StunMessage::Transaction transaction{};
        bool answered = false;
    };

    struct Notice {
        SignalledSession::EventKind kind = SignalledSession::EventKind::Signal;
        std::uint32_t player = 0;
        Failure::Code code = Failure::Code::Failed;
        std::string message{};
        std::string text{};
    };

    using Links = std::map<std::uint32_t, Link>;

    // The paths of a connection, with those that it learned from the probes that arrived.
    static constexpr std::size_t kMaxPaths = 16;
    static constexpr std::uint32_t kMaxAttempts = 1000000;
    static constexpr double kProbeInterval = 0.1;
    static constexpr int kDisconnectCopies = 3;

    // The seconds that the names of the STUN servers take at most, that their answers take, that the player waits for a second answer after the first one and that the answers hold for the connections after it.
    static constexpr double kNameTime = 3.0;
    static constexpr double kAnswerTime = 1.0;
    static constexpr double kLateAnswerTime = 0.3;
    static constexpr double kQueryInterval = 0.25;
    static constexpr double kAnswerLife = 10.0;

    [[nodiscard]] static Link makeLink(std::uint32_t attempt);
    [[nodiscard]] static Signal readSignal(std::string_view text);
    [[nodiscard]] static UdpHandshake::Key readKey(std::string_view text);
    [[nodiscard]] static std::string writeKey(const UdpHandshake::Key& key);
    static void addUnique(std::vector<NetworkEndpoint>& endpoints, const NetworkEndpoint& endpoint);

    // The addresses of the other player that a probe may go to. An address of a private network reaches another player only in the network of this one, so a packet to it would reach a stranger there.
    [[nodiscard]] bool isReachable(const NetworkEndpoint& endpoint) const noexcept;

    // Takes the signal of the player for this attempt or a later one, and tells whether its key agrees one.
    [[nodiscard]] bool take(std::uint32_t player, const Signal& received);
    void restart(std::uint32_t player, std::uint32_t attempt);

    void ask(double time, Output output);
    void finishAsking() noexcept;
    [[nodiscard]] bool knowsAddresses(double time) const noexcept;
    [[nodiscard]] bool hearAnswer(std::span<const std::byte> packet, double time);
    void tell(std::uint32_t player, Link& link);

    void hearProbe(Links::iterator found, const NetworkEndpoint& from, std::span<const std::byte> packet, double time);
    void hearData(Links::iterator found, const NetworkEndpoint& from, const UdpCipher::Opened& opened, double time);
    void open(std::uint32_t player, Link& link, const NetworkEndpoint& endpoint, double time);

    // Starts the search for a path at the addresses that the other player told.
    void beginProbing(Link& link, double time);
    void probe(Link& link, double time, Output output);

    // Ends the connection to a player whose time ran out, and tells whether it did.
    [[nodiscard]] bool expire(std::uint32_t player, Link& link, double time);
    void sendDisconnect(Link& link, Output output);
    void write(Link& link, double time, Output output);
    void leave(std::uint32_t player);
    void giveUp(std::uint32_t player, Failure::Code code, std::string reason);
    [[nodiscard]] const Link& getOpenLink(std::uint32_t player) const;

    Options options;
    std::uint32_t localPlayer = 0;
    bool serving = false;
    Links links;
    PeerEvents events;
    std::vector<Notice> notices;
    core::ByteWriter control;

    std::optional<std::vector<NetworkEndpoint>> servers;
    std::vector<NetworkEndpoint> localEndpoints;
    std::vector<NetworkEndpoint> outerEndpoints;
    std::vector<Query> queries;
    bool asking = false;
    double askedSince = 0.0;
    double askedAt = 0.0;
    std::optional<double> firstAnswerAt;
    std::optional<double> knownSince;
};

} // namespace haylen::net
