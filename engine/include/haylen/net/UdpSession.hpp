#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/net/ConnectToken.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

class PeerEvents;
class RateLimit;
class UdpBacklog;
class UdpCipher;
class UdpConnection;
class UdpGate;
class UdpSessionPeer;
class UdpSocket;

// A session of players over UDP for native apps and dedicated servers, whose server holds the player with the ID 1 and whose clients join as the next IDs from 2 up. The reliable channels send again what the network lost, the ordered one delivers in order and the unreliable one holds nothing back for a message that the network lost, and a message larger than a packet travels in pieces. Each connection measures its round trip and its loss and sends no more than its congestion window lets it. A client that changes its address, such as a phone that moves from Wi-Fi to mobile data, keeps its connection, since every packet names its connection by an ID that the server picked, and a client that fell silent for longer than the timeout, such as an app that was in the background, joins again as the same player within the window to resume. Every connection is encrypted and authenticated: the handshake agrees the keys of the connection with X25519, every packet after it is sealed with XChaCha20-Poly1305 under a counter that the other side takes once, a stateless cookie proves the address of a client before the server keeps anything of it, and a server may take only the players that bring a connect token of its backend. The packets travel through a `UdpSocket` on the event loop of the job system the session was given, the session reads them when it updates, and the peer keeps the session alive. Browsers open no UDP socket, so a session fails there with a sentence that says so.
class UdpSession final : public std::enable_shared_from_this<UdpSession> {
  public:
    using Key = std::array<std::uint8_t, 32>;

    // The static key of a server: the secret key stays on the server, and the public key goes to its clients, which then know that they reach that server.
    struct KeyPair {
        Key secretKey{};
        Key publicKey{};
    };

    // A server binds `host`, every network of the machine when it is empty, and `port`, where 0 lets the system pick one. A client connects to the server at `host` and `port`. The server tells its clients the largest message, and a client takes the one of its server. A connection that hears nothing of the other side for `timeout` seconds ends, and its player may join again as the same player within `resumeWindow` seconds, where 0 lets no player resume. The failure hint is a sentence that the message of every failure of the socket ends with, such as what the project of the app lacks for network access.
    // A server with a `secretKey` lets its clients check that they reach it, and a client with the `serverKey` of its server, its public key, reaches that server alone. A server with a `tokenKey`, the public key of its backend, takes only the clients that bring a connect token that the backend signed for `serverName`, which a client hands over in `token`. A server takes `maxHandshakesPerSecond` handshakes from each address and every connection takes `maxPacketsPerSecond` packets from the other side, and drops the rest. With `stun` a server also answers the STUN requests that reach its port, `maxHandshakesPerSecond` from each address, so the players of a `DirectSession` learn their addresses from the server that they already know.
    struct Options {
        Peer::Role role = Peer::Role::Client;
        std::string host{};
        int port = 0;
        std::uint64_t maxMessageSize = 262144;
        std::uint32_t maxConnections = 64;
        double timeout = 10.0;
        double resumeWindow = 60.0;
        std::optional<Key> secretKey{};
        std::optional<Key> serverKey{};
        std::optional<ConnectToken::Key> tokenKey{};
        std::string serverName{};
        std::vector<std::byte> token{};
        double maxHandshakesPerSecond = 10.0;
        double maxPacketsPerSecond = 2000.0;
        bool stun = true;
        std::string failureHint{};
    };

    // What the session tells the app besides the events of its peer.
    enum class EventKind : std::uint8_t {
        // The socket or the handshake failed, with the sentence that says why.
        Failed,
        // The server ended the session of this client.
        Closed,
    };

    struct Event {
        EventKind kind = EventKind::Failed;

        // Why the kind `Failed` failed, and the sentence that says what happened.
        Failure::Code code = Failure::Code::Failed;
        std::string_view message;
    };

    static constexpr std::uint32_t kServerPlayer = 1;

    // The largest message of the reliable channels, which fills half of the pieces that a connection keeps until the other side acknowledges them.
    static constexpr std::uint64_t kMaxMessageSize = 563200;

    // The largest message of the unreliable channel, whose pieces fit in the smallest congestion window.
    static constexpr std::uint64_t kMaxUnreliableSize = 4400;

    // Throws `std::invalid_argument` for options out of their ranges, such as a client without the address of its server.
    [[nodiscard]] static std::shared_ptr<UdpSession> create(core::JobSystem& jobSystem, Options options);

    // Makes a static key of a server from random bytes of the system.
    [[nodiscard]] static KeyPair makeKeyPair();

    UdpSession(const UdpSession&) = delete;
    UdpSession& operator=(const UdpSession&) = delete;
    ~UdpSession();

    // Binds the socket and answers the peer of the session: the peer of the server, or the peer of a client that joins once its server accepts it, which knows its ID from then on. The session ends every connection once the peer is released, so a later call starts a new session. Throws `std::logic_error` while the session holds a peer.
    [[nodiscard]] Peer addPeer();

    // The port that the socket bound once it opened, which the system picks when the options name the port 0 or for a client, and 0 otherwise.
    [[nodiscard]] int getPort() const noexcept;

    // Hands every event that the session has for the app since the last call to the visitor, in their order. The text of an event stays valid while the visitor runs.
    void receive(core::FunctionRef<void(const Event&)> visitor);

    // The data of the connect token that a client of this server joined with, which is empty without a token. Throws `core::ContractError` with `notFound` for a player that the peer does not reach.
    [[nodiscard]] std::span<const std::byte> getTokenData(std::uint32_t player);

    // Whether events of the session or of its peer wait for their reader.
    [[nodiscard]] bool hasEvents() const noexcept;

    // Reads the packets that arrived, ends the connections that fell silent, repeats the handshake of a client and writes the packets that are due, with the seconds of a steady clock. The network plugin calls it at the start of every frame of an app in the foreground, so a connection of an app in the background falls silent.
    void update(double now);

    // Writes the messages that the app sent since the last update, which the network plugin does at the end of every frame that draws, so they leave in the frame that sent them.
    void flush(double now);

    // Lets go of the socket and every connection at once, without telling the other side, which the owner of the job system does before the job system ends, such as an engine that stops. The peer reaches no player after.
    void detach() noexcept;

  private:
    friend class UdpSessionPeer;

    // The other side of a connection: a client for a server, or the server for a client. A server keeps the ephemeral key that the client joined with and the accept it answered, which it repeats when the hello comes again.
    struct Remote {
        std::unique_ptr<UdpConnection> connection;
        std::unique_ptr<UdpBacklog> backlog;
        std::unique_ptr<UdpCipher> cipher;
        std::unique_ptr<RateLimit> packets;
        std::uint32_t player = 0;
        Key ephemeral{};
        Key resumeKey{};
        std::vector<std::byte> accept;
        std::vector<std::byte> tokenData;
        std::string host;
        int port = 0;
    };

    // A player whose connection fell silent, which may join again with the key to resume until its window ends.
    struct Parked {
        std::uint32_t player = 0;
        double until = 0.0;
        Key resumeKey{};
        std::vector<std::byte> tokenData;
    };

    struct Notice {
        EventKind kind = EventKind::Failed;
        Failure::Code code = Failure::Code::Failed;
        std::string message;
    };

    enum class Stage : std::uint8_t {
        Idle,
        Connecting,
        Open,
        Ended,
    };

    // The seconds between the requests of a client that waits for its server, and the copies of the packet that ends a connection, since the network may lose one.
    static constexpr double kConnectInterval = 0.25;

    // The requests that one address of a server gets without an answer before the client asks the next one, and the seconds between two lookups of a name that was not found.
    static constexpr int kRequestsPerAddress = 4;
    static constexpr double kLookupInterval = 1.0;
    static constexpr int kDisconnectCopies = 3;

    UdpSession(core::JobSystem& jobSystem, Options settings);

    void open();
    void hear(std::span<const std::uint8_t> bytes, std::string_view host, int port);
    void recoverSocket();
    void hearServer(std::span<const std::byte> packet, std::string_view host, int port);
    void hearClient(std::span<const std::byte> packet, std::string_view host, int port);
    void hearHello(std::span<const std::byte> packet, std::string_view host, int port);
    void answerStun(const std::array<std::uint8_t, 12>& transaction, std::string_view host, int port);
    void hearChallenge(std::span<const std::byte> packet);
    void hearAccept(std::span<const std::byte> packet, std::string_view host, int port);
    void hearRefuse(std::span<const std::byte> packet);
    void hearSealed(std::span<const std::byte> packet, std::string_view host, int port);
    void hearData(std::uint64_t id, Remote& remote, std::span<const std::byte> packet, bool newest, std::string_view host, int port);
    void join(const Key& ephemeral, bool staticKey, std::uint32_t player, bool returned, std::vector<std::byte> tokenData, std::string_view host, int port);
    void answer(std::string_view host, int port);
    void startHandshake();
    void lookUpServer();
    void useServer(std::size_t index);
    void requestConnection();
    void sendHello();
    void expire();
    void writeConnection(Remote& remote);
    void writeConnections();
    void sendPacket(std::string_view host, int port, std::span<const std::byte> packet);
    void sendDisconnect(std::uint64_t id, Remote& remote);
    void park(std::uint64_t id);
    void dropPlace(std::map<std::uint64_t, Parked>::iterator place);
    void leave(std::uint64_t id, bool mayReturn);
    void fail(Failure::Code code, std::string text);
    void end(Notice notice);
    void leaveAll();
    [[nodiscard]] std::uint64_t makeId() const;
    [[nodiscard]] std::map<std::uint64_t, Remote>::iterator getPlayer(std::uint32_t player);
    [[nodiscard]] std::string describeServer() const;

    [[nodiscard]] std::uint32_t getLocalPlayer() const noexcept;
    [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel channel) const noexcept;
    void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);
    void receivePeer(HaylenSink sink);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player);
    void disconnect(std::uint32_t player);
    void remove() noexcept;

    core::JobSystem& jobs;
    Options options;
    std::unique_ptr<UdpSessionPeer> provider;
    std::unique_ptr<UdpSocket> socket;
    std::unique_ptr<PeerEvents> events;
    std::vector<Notice> notices;
    std::map<std::uint64_t, Remote> remotes;
    std::map<std::uint64_t, Parked> parked;
    core::ByteWriter control;
    Stage stage = Stage::Idle;
    double now = 0.0;
    bool socketOpened = false;
    bool socketEnded = false;
    int boundPort = 0;
    std::uint32_t nextPlayer = kServerPlayer + 1;

    // What a server keeps against abuse: the cookies, the handshakes of each address and the connect tokens that clients joined with.
    std::unique_ptr<UdpGate> gate;

    // The handshake of a client: its ephemeral key, the cookie of its server, the connection it asks to resume with its key, when it started and when it last asked, the requests that wait for a first answer, whether an accept failed to open, and the ID and the largest message that its server named.
    Key ephemeralSecret{};
    Key ephemeralPublic{};
    Key cookie{};
    std::uint64_t resume = 0;
    Key resumeKey{};
    std::optional<double> connectingSince;
    double lastRequest = 0.0;
    int requests = 0;
    bool unopenedAccept = false;
    std::uint32_t localPlayer = 0;
    std::uint64_t maxMessageSize = 0;

    // The addresses that the name of the server had as the handshake started, the one that the client asks now, whose family its socket has, and why the last lookup found none.
    std::vector<std::string> servers;
    std::size_t server = 0;
    bool overV6 = false;
    bool lookingUp = false;
    double lastLookup = 0.0;
    std::string lookupFailure;
    core::LifetimeSource lookup;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::UdpSession::EventKind> : EnumTable<haylen::net::UdpSession::EventKind> {
    static constexpr std::array<Entry, 2> kNames{{{"failed", Value::Failed}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
