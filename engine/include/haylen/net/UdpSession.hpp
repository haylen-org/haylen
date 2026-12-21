#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

class PeerEvents;
class UdpConnection;
class UdpSessionPeer;
class UdpSocket;

// A session of players over UDP for native apps and dedicated servers, whose server holds the player with the ID 1 and whose clients join as the next IDs from 2 up. The reliable channels send again what the network lost, the ordered one delivers in order and the unreliable one drops what arrives late, and a message larger than a packet travels in pieces. Each connection measures its round trip and its loss and sends no more than its congestion window lets it. A client that changes its address, such as a phone that moves from Wi-Fi to mobile data, keeps its connection, since every packet names its connection by an ID that the server picked, and a client that fell silent for longer than the timeout, such as an app that was in the background, joins again as the same player within the window to resume. The packets travel through a `UdpSocket` on the event loop of the job system the session was given, the session reads them when it updates, and the peer keeps the session alive. Browsers open no UDP socket, so a session fails there with a sentence that says so.
class UdpSession final : public std::enable_shared_from_this<UdpSession> {
  public:
    // A server binds `host`, every network of the machine when it is empty, and `port`, where 0 lets the system pick one. A client connects to the server at `host` and `port`. The server tells its clients the largest message, and a client takes the one of its server. A connection that hears nothing of the other side for `timeout` seconds ends, and its player may join again as the same player within `resumeWindow` seconds, where 0 lets no player resume. The failure hint is a sentence that the message of every failure of the socket ends with, such as what the project of the app lacks for network access.
    struct Options {
        Peer::Role role = Peer::Role::Client;
        std::string host{};
        int port = 0;
        std::uint64_t maxMessageSize = 262144;
        std::uint32_t maxClients = 64;
        double timeout = 10.0;
        double resumeWindow = 60.0;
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
        std::string_view text;
    };

    static constexpr std::uint32_t kServerPlayer = 1;

    // The largest message of the reliable channels, which fills half of the pieces that a connection keeps until the other side acknowledges them.
    static constexpr std::uint64_t kMaxMessageSize = 563200;

    // The largest message of the unreliable channel, whose pieces fit in the smallest congestion window.
    static constexpr std::uint64_t kMaxUnreliableSize = 4400;

    // Throws `std::invalid_argument` for options out of their ranges, such as a client without the address of its server.
    [[nodiscard]] static std::shared_ptr<UdpSession> create(core::JobSystem& jobSystem, Options options);

    UdpSession(const UdpSession&) = delete;
    UdpSession& operator=(const UdpSession&) = delete;
    ~UdpSession();

    // Binds the socket and answers the peer of the session: the peer of the server, or the peer of a client that joins once its server accepts it, which knows its ID from then on. The session ends every connection once the peer is released, so a later call starts a new session. Throws `std::logic_error` while the session holds a peer.
    [[nodiscard]] Peer addPeer();

    // The port that the socket bound once it opened, which the system picks when the options name the port 0 or for a client, and 0 otherwise.
    [[nodiscard]] int getPort() const noexcept;

    // Hands every event that the session has for the app since the last call to the visitor, in their order. The text of an event stays valid while the visitor runs.
    void receive(core::FunctionRef<void(const Event&)> visitor);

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

    // The other side of a connection: a client for a server, or the server for a client.
    struct Remote {
        std::unique_ptr<UdpConnection> connection;
        std::uint32_t player = 0;
        std::uint64_t token = 0;
        std::string host;
        int port = 0;
    };

    // A player whose connection fell silent, which may join again until its window ends.
    struct Parked {
        std::uint32_t player = 0;
        double until = 0.0;
    };

    struct Notice {
        EventKind kind = EventKind::Failed;
        std::string text;
    };

    enum class Stage : std::uint8_t {
        Idle,
        Connecting,
        Open,
        Ended,
    };

    // The seconds between the requests of a client that waits for its server, and the copies of the packet that ends a connection, since the network may lose one.
    static constexpr double kConnectInterval = 0.25;
    static constexpr int kDisconnectCopies = 3;

    UdpSession(core::JobSystem& jobSystem, Options settings);

    void open();
    void hear(std::span<const std::uint8_t> bytes, std::string_view host, int port);
    void recoverSocket();
    void hearServer(std::span<const std::byte> packet, std::string_view host, int port);
    void hearClient(std::span<const std::byte> packet);
    void hearConnect(std::span<const std::byte> packet, std::string_view host, int port);
    void hearAccept(std::span<const std::byte> packet);
    void hearRefuse(std::span<const std::byte> packet);
    void hearData(std::uint64_t id, Remote& remote, std::span<const std::byte> packet, std::string_view host, int port);
    void join(std::uint64_t token, std::uint32_t player, std::string_view host, int port);
    void sendAccept(std::uint64_t id, const Remote& remote);
    void answer(std::string_view host, int port);
    void requestConnection();
    void expire();
    void writeConnections();
    void sendPacket(std::string_view host, int port, std::span<const std::byte> packet);
    void sendDisconnect(std::uint64_t id, const Remote& remote);
    void notify(EventKind kind, std::string text);
    void leave(std::uint64_t id, bool resumable);
    void end(EventKind kind, std::string text);
    [[nodiscard]] std::uint64_t makeId();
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
    std::vector<Notice> reading;
    std::map<std::uint64_t, Remote> remotes;
    std::map<std::uint64_t, Parked> parked;
    std::mt19937_64 random;
    core::ByteWriter control;
    Stage stage = Stage::Idle;
    double now = 0.0;
    bool socketOpened = false;
    bool socketEnded = false;
    int boundPort = 0;
    std::uint32_t nextPlayer = kServerPlayer + 1;

    // The handshake of a client: its token, the connection it asks to resume, when it started and when it last asked, and the ID and the largest message that its server named.
    std::uint64_t token = 0;
    std::uint64_t resume = 0;
    double connectingSince = 0.0;
    double lastRequest = 0.0;
    bool requested = false;
    std::uint32_t localPlayer = 0;
    std::uint64_t maxMessageSize = 0;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::UdpSession::EventKind> : EnumTable<haylen::net::UdpSession::EventKind> {
    static constexpr std::array<Entry, 2> kNames{{{"failed", Value::Failed}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
