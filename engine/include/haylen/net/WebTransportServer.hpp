#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/WebTransport.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

class PeerEvents;
class SessionPlayers;
class WebTransportListener;
class WebTransportServerPeer;

// A WebTransport server for a session of players, which a dedicated server or an app on a desktop or a device opens for the `WebTransportSession` of clients of every platform, the page of a browser included. It listens on a UDP port while it holds its peer, the server of the session with the ID 1, and every client that greets it joins the peer as the next ID from 2 up. The first two messages of each side on the ordered stream are the greeting, the same as that of a `WebSocketServer`, so a client whose connection was lost comes back as the same player within the window to resume. Each client reaches it over HTTP/3 in the newest draft of WebTransport that both speak, with the messages of the reliable channels on the two streams of its session and those of the unreliable channel in datagrams, in the form of `MessageFraming`. It shows the certificate of its PEM files, or, only when the options ask for it, a certificate for development that it makes itself and that lasts ten days, whose hash a client trusts through `serverCertificateHashes`. Its plugin pumps it at the start of every frame and flushes it at its end, and the peer keeps the server alive.
class WebTransportServer final : public std::enable_shared_from_this<WebTransportServer> {
  public:
    // Where the certificate that the server shows comes from.
    enum class Certificate : std::uint8_t {
        // The certificate chain and its key in the PEM files of the options.
        Files,
        // A certificate for development of `localhost` and the loopback addresses, which the server makes when it starts and which no browser trusts but through its hash.
        Development,
    };

    // Returns the current time in seconds, which tests replace. Without one, the server reads the steady clock.
    using Clock = std::function<double()>;

    // The address and the port to listen on, where the port 0 lets the system pick one, the largest message of the reliable channels, the most clients connected at once, beyond which the server ignores new ones, where the certificate comes from, the certificate chain and its key in PEM files, the seconds of silence after which the server asks a client for a sign of life, or 0 to never ask, the seconds in which a client whose connection was lost comes back as the same player, where 0 lets nobody come back, and the sentence that ends the failure of the socket, such as what the project of the app lacks for network access.
    struct Options {
        std::string host = "0.0.0.0";
        int port = 0;
        std::uint64_t maxMessageSize = 262144;
        std::uint32_t maxConnections = 1024;
        Certificate certificate = Certificate::Files;
        std::string certificateFile{};
        std::string keyFile{};
        float keepAlive = WebTransport::kDefaultKeepAlive;
        double resumeWindow = 60.0;
        std::string failureHint{};
        Clock clock{};
    };

    // The seconds that a client has to join from its first datagram on. One that says nothing more leaves then, so it never keeps the place of a player.
    static constexpr double kJoinTime = 10.0;

    // What the server tells the app besides the events of its peer.
    enum class EventKind : std::uint8_t {
        // The socket failed, such as on a port that another program holds, with the sentence that says why.
        Failed,
    };

    struct Event {
        EventKind kind = EventKind::Failed;

        // Why the kind `Failed` failed, and the sentence that says what happened.
        Failure::Code code = Failure::Code::Failed;
        std::string_view message;
    };

    static constexpr std::uint32_t kServerPlayer = 1;

    // The largest message of the reliable channels that a server takes, which is the largest message of a `WebTransportSession`.
    static constexpr std::uint64_t kMaxMessageSize = 262144;

    // Throws `std::invalid_argument` for options out of their ranges and for a certificate that the options do not name.
    [[nodiscard]] static std::shared_ptr<WebTransportServer> create(core::JobSystem& jobSystem, const Options& settings);

    WebTransportServer(const WebTransportServer&) = delete;
    WebTransportServer& operator=(const WebTransportServer&) = delete;
    ~WebTransportServer();

    // Starts listening and answers the peer of the server, which ends every session and stops listening once it is released, so a later call starts a new session. Throws `core::ContractError` with `unsupported` on a platform without QUIC, such as the page of a browser, `std::runtime_error` with the reason when the certificate does not load, and `std::logic_error` while the server holds a peer.
    [[nodiscard]] Peer addPeer();

    // The port that the server listens on while it holds its peer, which the system picks when the options name the port 0, and 0 otherwise.
    [[nodiscard]] int getPort() const noexcept;

    // The SHA-256 hash in hexadecimal of the certificate that the server shows while it holds its peer, which a client of a server for development trusts, and empty otherwise.
    [[nodiscard]] std::string getCertificateHash() const;

    // Reads what reached the port, runs the timers of the sessions and sends what waits, and returns whether a player joined, sent or left.
    bool pump();

    // Sends what the peer wrote since the last pump.
    void flush();

    // Hands the visitor the failures since the last call.
    void receive(core::FunctionRef<void(const Event&)> visitor);

    // Whether events of the server or of its peer wait for their reader.
    [[nodiscard]] bool hasEvents() const noexcept;

    // Ends every session and stops listening at once, without telling the clients or the peer, which the owner of the job system does before the job system ends, such as an engine that stops. The peer reaches no player after.
    void detach() noexcept;

  private:
    friend class WebTransportListener;
    friend class WebTransportServerPeer;

    // A session, whose player is 0 until it greeted the server, with the readers of its two streams and the room of its datagrams.
    struct Connection {
        std::string address;
        MessageFraming::StreamReader ordered;
        MessageFraming::StreamReader unordered;
        std::uint64_t datagramSize = 0;
        std::uint32_t player = 0;

        // Whether the client told that it has its key, after which its messages are those of the app.
        bool ready = false;
    };

    // What the server knows of a player that joined, and the number of its session.
    struct Client {
        std::uint32_t connection = 0;
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
    };

    WebTransportServer(core::JobSystem& jobSystem, const Options& value);

    [[nodiscard]] Client& getClient(std::uint32_t player);
    [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel channel) const noexcept;

    [[nodiscard]] double getSeconds() const;

    // The listener tells each session that opens and its end by the number that it gave it, with what the session carries, while it pumps.
    [[nodiscard]] std::uint32_t open(std::uint64_t datagramSize, std::string_view address);
    [[nodiscard]] bool hasJoined(std::uint32_t connection) const;
    void hear(std::uint32_t connection, Peer::Channel stream, std::span<const std::byte> data);
    void hearDatagram(std::uint32_t connection, std::span<const std::byte> datagram);
    void end(std::uint32_t connection, bool lost);
    void fail(std::string_view reason);

    // Reads the messages that the ordered stream holds, the first two of which are the greeting. A message may end the session, which ends the reading.
    void readOrdered(std::uint32_t connection);
    void join(std::uint32_t connection, std::string_view text);
    void take(std::uint32_t player, const MessageFraming::Message& message);

    // Closes the session with the reason, whose player then left, and holds its place for the window to resume when the connection was lost.
    void drop(std::uint32_t connection, std::string_view reason, bool lost = false);

    void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);
    void receivePeer(HaylenSink events);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player);
    void disconnect(std::uint32_t player);
    void remove() noexcept;

    core::JobSystem& jobs;
    Options options;
    std::unique_ptr<WebTransportListener> listener;
    std::unique_ptr<WebTransportServerPeer> provider;
    std::unique_ptr<PeerEvents> events;
    std::unique_ptr<SessionPlayers> players;
    std::map<std::uint32_t, Connection> connections;
    std::map<std::uint32_t, Client> clients;
    std::vector<std::string> failures;
    std::vector<std::byte> packet;
    std::uint32_t nextConnection = 1;
    bool heard = false;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::WebTransportServer::Certificate> : EnumTable<haylen::net::WebTransportServer::Certificate> {
    static constexpr std::array<Entry, 2> kNames{{{"files", Value::Files}, {"development", Value::Development}}};
};

template <> struct EnumNames<haylen::net::WebTransportServer::EventKind> : EnumTable<haylen::net::WebTransportServer::EventKind> {
    static constexpr std::array<Entry, 1> kNames{{{"failed", Value::Failed}}};
};

} // namespace haylen::core
