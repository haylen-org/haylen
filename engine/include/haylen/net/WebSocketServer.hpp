#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/net/Peer.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

class PeerEvents;
class SessionPlayers;
class WebSocketListener;
class WebSocketServerPeer;

// A WebSocket server for a session of players, which a dedicated server or an app on a desktop opens for clients of every platform, the page of a browser included, whose WebSockets join it through `WebSocket::addPeer`. It listens while it holds its peer, the server of the session with the ID 1, and every client that greets it joins the peer as the next ID from 2 up. The client speaks first, with the text `{}`, the server answers with its welcome, `{"player":2,"server":1,"maxMessageSize":262144,"key":"...","returned":false}`, and the client tells with `{}` that it has it. After them every message of a channel is one binary message in the form of `MessageFraming`, so a server or a client of another language reaches it. A client whose connection was lost, and not closed, comes back as the same player within the window to resume, with its ID and the key of its last welcome in its greeting, and the peer hears the player leave and join again. A WebSocket delivers every message once and in order, so the `unreliable` channel arrives as the reliable ones do. Its connections run on the event loop of the job system it was given, and the peer keeps the server alive.
class WebSocketServer final : public std::enable_shared_from_this<WebSocketServer> {
  public:
    // Returns the current time in seconds, which tests replace. Without one, the server reads the steady clock.
    using Clock = std::function<double()>;

    // The address and the port to listen on, where the port 0 lets the system pick one, the largest message of every channel, the most clients connected at once, beyond which the server refuses new ones with the status 503, the certificate and its key in PEM files for `wss://` addresses, and the seconds after which the server asks each client for a sign of life, or 0 to never ask. A client that gave none by the next time leaves, such as a player who lost the network. The window to resume is the time in seconds in which a client whose connection was lost comes back as the same player, where 0 lets nobody come back.
    struct Options {
        std::string host = "0.0.0.0";
        int port = 0;
        std::uint64_t maxMessageSize = 262144;
        std::uint32_t maxConnections = 1024;
        std::string certificateFile{};
        std::string keyFile{};
        float keepAlive = 10.0F;
        double resumeWindow = 60.0;
        Clock clock{};
    };

    // The seconds that a client has to greet the server from its connection on. One that says nothing leaves then, so it never keeps the place of a player.
    static constexpr double kJoinTime = 10.0;

    static constexpr std::uint32_t kServerPlayer = 1;

    // The status of a connection that ended without a close.
    static constexpr int kAbnormalClosure = 1006;

    // The largest message that a server takes, which leaves its channel byte room in the largest message of a WebSocket.
    static constexpr std::uint64_t kMaxMessageSize = 2147483646;

    // The option `keepAlive` stays below this time, as that of a `WebTransportServer`.
    static constexpr float kMaxKeepAlive = 30.0F;

    // Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] static std::shared_ptr<WebSocketServer> create(core::JobSystem& jobSystem, const Options& settings);

    WebSocketServer(const WebSocketServer&) = delete;
    WebSocketServer& operator=(const WebSocketServer&) = delete;
    ~WebSocketServer();

    // Starts listening and answers the peer of the server, which ends every connection and stops listening once it is released, so a later call starts a new session. Throws `core::ContractError` with `unsupported` on a platform that accepts no connections, such as the page of a browser, `std::runtime_error` with the reason when it cannot listen, and `std::logic_error` while the server holds a peer.
    [[nodiscard]] Peer addPeer();

    // The port that the server listens on while it holds its peer, which the system picks when the options name the port 0, and 0 otherwise.
    [[nodiscard]] int getPort() const noexcept;

    // Whether events of the peer wait for its reader.
    [[nodiscard]] bool hasEvents() const noexcept;

    // Hands the system now what waits to be sent, as far as it takes it, instead of in the next turn of the event loop, which is a frame away. The network plugin calls it at the end of every frame.
    void flush();

    // Ends the connections that never greeted the server and the places whose window to resume ended, which the plugin of the server does in every frame.
    void pump();

    // Ends every connection and stops listening at once, without telling the peer, which the owner of the job system does before the job system ends, such as an engine that stops. The peer reaches no player after.
    void detach() noexcept;

  private:
    friend class WebSocketListener;
    friend class WebSocketServerPeer;

    // A connection, whose player is 0 until it greeted the server.
    struct Connection {
        std::string address;
        std::uint32_t player = 0;
        double deadline = 0.0;

        // Whether the client told that it has its key, after which it sends binary messages alone.
        bool ready = false;
    };

    // What the server knows of a player that joined, and the number of its connection.
    struct Client {
        std::uint32_t connection = 0;
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
    };

    WebSocketServer(core::JobSystem& jobSystem, const Options& value);

    [[nodiscard]] Client& getClient(std::uint32_t player);
    [[nodiscard]] double getSeconds() const;

    // The listener tells each connection that opens and its end by the number that it gave it, with what the connection carries.
    [[nodiscard]] std::uint32_t open(std::string_view address);
    void hear(std::uint32_t connection, std::span<const std::byte> message, bool binary);
    void end(std::uint32_t connection, int code, std::string_view reason);

    // Reads the text of a client that has not finished its greeting.
    void hearGreeting(std::uint32_t connection, std::string_view text);
    void join(std::uint32_t connection, std::string_view text);
    void hearMessage(std::uint32_t player, std::span<const std::byte> message);

    // Lets the connection go and tells the peer that its player left, whose place stays for the window to resume when the connection was lost.
    void leave(std::uint32_t connection, bool lost);

    // Closes the connection with the code and the reason, whose player then left.
    void drop(std::uint32_t connection, int code, std::string_view reason, bool lost = false);

    void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);
    void receive(HaylenSink events);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player);
    void disconnect(std::uint32_t player);
    void remove() noexcept;

    core::JobSystem& jobs;
    Options options;
    std::unique_ptr<WebSocketListener> listener;
    std::unique_ptr<WebSocketServerPeer> provider;
    std::unique_ptr<PeerEvents> events;
    std::unique_ptr<SessionPlayers> players;
    std::map<std::uint32_t, Connection> connections;
    std::map<std::uint32_t, Client> clients;
    std::vector<std::byte> packet;
    std::uint32_t nextConnection = 1;
};

} // namespace haylen::net
