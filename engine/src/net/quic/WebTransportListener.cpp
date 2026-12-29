#include "net/WebTransportListener.hpp"

#include <algorithm>
#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "net/NetworkAddress.hpp"
#include "net/quic/Http3Connection.hpp"
#include "net/quic/QuicConnection.hpp"
#include "net/quic/QuicRetry.hpp"
#include "net/quic/QuicTls.hpp"

namespace haylen::net {

// The connections of the server by the IDs that route their datagrams, and their sessions by their numbers. A session ends inside a call of QUIC, so the pump removes its connection once the connection closed.
struct WebTransportListener::Connections final : public QuicConnection::Routes {
    // One connection of a client, which opens at the server once the two bidirectional streams of its session arrived. The network may bring the second one first, so the one with the lower ID carries the ordered messages, and the bytes that arrive before both did wait for it.
    struct Session final : public Http3Connection::Listener {
        Session(Connections& value, double now) noexcept : owner(value), acceptedAt(now) {}

        void sessionOpened() override;
        void streamOpened(std::int64_t stream, bool bidirectional) override;
        void streamData(std::int64_t stream, std::span<const std::byte> data) override;
        void streamFinished(std::int64_t stream) override;
        void streamReset(std::int64_t stream, std::uint32_t code) override;
        void streamStopped(std::int64_t stream, std::uint32_t code) override;
        void sessionDatagram(std::span<const std::byte> data) override;
        void sessionClosed(std::uint32_t code, std::string_view reason) override;
        void sessionFailed(std::string_view reason) override;

        void hear(std::int64_t stream, std::span<const std::byte> data);
        void loseStream(std::int64_t stream);
        void end(std::string_view reason, bool lost);

        Connections& owner;
        std::unique_ptr<Http3Connection> http;
        double acceptedAt = 0.0;
        std::uint32_t number = 0;
        std::int64_t orderedStream = -1;
        std::int64_t unorderedStream = -1;
        std::vector<std::byte> early;
    };

    Connections(core::JobSystem& jobSystem, WebTransportServer& value, std::unique_ptr<QuicTls> serverTls, const WebTransportServer::Options& options) : jobs(jobSystem), server(value), tls(std::move(serverTls)), maxConnections(options.maxConnections), keepAlive(options.keepAlive), clock(options.clock ? options.clock : &WebTransportListener::getSteadySeconds), host(options.host), port(options.port), failureHint(options.failureHint) {}

    // The connections end before the routes that they remove.
    ~Connections() override {
        sessions.clear();
    }

    Connections(const Connections&) = delete;
    Connections& operator=(const Connections&) = delete;

    void addRoute(std::span<const std::uint8_t> id, QuicConnection& connection) override;
    void removeRoute(std::span<const std::uint8_t> id) override;

    void open();
    void recover();
    void receive(std::span<const std::uint8_t> datagram, std::string_view from, int fromPort);
    void send(std::string_view to, int toPort, std::span<const std::byte> packet);
    void flush();
    void endLate();
    void removeClosed();
    [[nodiscard]] Session* find(std::uint32_t number) const noexcept;

    // Whether the server asks a new client to confirm its address before it takes a place.
    [[nodiscard]] bool isCrowded() const noexcept;

    core::JobSystem& jobs;
    WebTransportServer& server;
    QuicRetry retry;
    std::unique_ptr<QuicTls> tls;
    std::size_t maxConnections = 0;
    float keepAlive = 0.0F;
    WebTransportServer::Clock clock;
    std::string host;
    int port = 0;
    std::string failureHint;
    std::unique_ptr<UdpSocket> socket;
    bool socketOpened = false;
    bool socketEnded = false;
    std::map<std::string, QuicConnection*, std::less<>> routes;
    std::map<std::uint32_t, Session*> opened;
    std::vector<std::unique_ptr<Session>> sessions;
};

WebTransportListener::WebTransportListener(core::JobSystem& jobs, const WebTransportServer::Options& options, WebTransportServer& owner) {
    const bool development = options.certificate == WebTransportServer::Certificate::Development;
    std::unique_ptr<QuicTls> tls = development ? QuicTls::makeDevelopmentServer() : QuicTls::makeServer(options.certificateFile, options.keyFile);
    connections = std::make_unique<Connections>(jobs, owner, std::move(tls), options);
    connections->open();
}

double WebTransportListener::getSteadySeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Each client hears its session close, and the socket sends the closes before it ends.
WebTransportListener::~WebTransportListener() {
    if (!connections) {
        return;
    }

    for (const std::unique_ptr<Connections::Session>& session : connections->sessions) {
        session->number = 0;
        session->http->close(0, "The server closed the session.");
    }

    connections->flush();
    connections->socket->dropListeners();
    connections->socket->close();
}

int WebTransportListener::getPort() const noexcept {
    return connections ? connections->socket->getPort() : 0;
}

std::string WebTransportListener::getCertificateHash() const {
    return connections ? connections->tls->getCertificateHash() : std::string();
}

void WebTransportListener::pump() {
    connections->socket->pump();
    connections->recover();
    connections->endLate();
    connections->flush();
    connections->removeClosed();
}

void WebTransportListener::flush() {
    connections->flush();
}

void WebTransportListener::write(std::uint32_t number, Peer::Channel channel, std::span<const std::byte> data) {
    Connections::Session* session = connections->find(number);
    if (session == nullptr) {
        return;
    }

    switch (channel) {
    case Peer::Channel::ReliableOrdered:
        session->http->write(session->orderedStream, data);
        return;
    case Peer::Channel::ReliableUnordered:
        session->http->write(session->unorderedStream, data);
        return;
    case Peer::Channel::Unreliable:
        session->http->writeDatagram(data);
        return;
    }
}

std::uint64_t WebTransportListener::getWaitingBytes(std::uint32_t number) const noexcept {
    const Connections::Session* session = connections->find(number);
    return session != nullptr ? session->http->getQuic().getBufferedAmount() : 0;
}

void WebTransportListener::close(std::uint32_t number, std::string_view reason) {
    Connections::Session* session = connections->find(number);
    if (session == nullptr) {
        return;
    }

    connections->opened.erase(number);
    session->number = 0;
    session->http->close(0, reason);
}

double WebTransportListener::getRoundTrip(std::uint32_t number) const noexcept {
    const Connections::Session* session = connections->find(number);
    return session != nullptr ? session->http->getQuic().getRoundTrip() : 0.0;
}

float WebTransportListener::getLoss(std::uint32_t number) const noexcept {
    const Connections::Session* session = connections->find(number);
    return session != nullptr ? session->http->getQuic().getLoss() : 0.0F;
}

void WebTransportListener::detach() noexcept {
    connections->socket->dropListeners();
    connections->socket->detach();
    connections.reset();
}

void WebTransportListener::Connections::open() {
    UdpSocket::Options settings;
    settings.host = host;
    settings.port = port;
    settings.receiveBuffer = UdpSocket::kServerReceiveBuffer;
    settings.failureHint = failureHint;
    socketOpened = false;
    socketEnded = false;
    socket = std::make_unique<UdpSocket>(jobs, std::move(settings));

    // clang-format off
    std::ignore = socket->opened.connect([this] {
        socketOpened = true;
        port = socket->getPort();
    });
    std::ignore = socket->received.connect([this](std::span<const std::uint8_t> datagram, std::string_view sender, int senderPort) {
        receive(datagram, sender, senderPort);
    });
    std::ignore = socket->failed.connect([this](const Failure& failure) {
        server.fail(failure.message);
    });
    std::ignore = socket->closed.connect([this] {
        socketEnded = true;
    });
    // clang-format on
}

// A socket that failed to receive opens again on its port, and its connections go on, since QUIC names them by their IDs and not by the socket, while a socket that never bound told the server why.
void WebTransportListener::Connections::recover() {
    if (socketEnded && socketOpened) {
        open();
    }
}

void WebTransportListener::Connections::addRoute(std::span<const std::uint8_t> id, QuicConnection& connection) {
    routes.insert_or_assign(std::string(reinterpret_cast<const char*>(id.data()), id.size()), &connection);
}

void WebTransportListener::Connections::removeRoute(std::span<const std::uint8_t> id) {
    if (const auto found = routes.find(std::string_view(reinterpret_cast<const char*>(id.data()), id.size())); found != routes.end()) {
        routes.erase(found);
    }
}

// A datagram goes to the connection that its destination ID names, and the first datagram of a client starts a connection. A datagram that names no connection and starts none, such as one of a connection that ended, is let go, as QUIC asks.
void WebTransportListener::Connections::receive(std::span<const std::uint8_t> datagram, std::string_view from, int fromPort) {
    const std::span<const std::byte> bytes = std::as_bytes(datagram);
    std::span<const std::uint8_t> id;
    const std::optional<NetworkAddress> sender = NetworkAddress::parse(from);
    if (!sender || !QuicConnection::readDestination(bytes, id)) {
        return;
    }

    if (const auto found = routes.find(std::string_view(reinterpret_cast<const char*>(id.data()), id.size())); found != routes.end()) {
        found->second->receive(*sender, fromPort, bytes);
        return;
    }

    // Beyond the connections of the options the server lets the first datagrams of new clients go, so its memory stays bounded.
    if (sessions.size() >= maxConnections) {
        return;
    }

    const std::optional<QuicRetry::Reading> reading = retry.read(*sender, fromPort, bytes);
    if (!reading || reading->token == QuicRetry::Reading::Token::Refused) {
        return;
    }

    const bool confirmed = reading->token == QuicRetry::Reading::Token::Confirmed;
    if (!confirmed && isCrowded()) {
        send(from, fromPort, retry.write(*sender, fromPort, bytes));
        return;
    }

    auto session = std::make_unique<Session>(*this, clock());
    session->http = Http3Connection::accept(*tls, *sender, fromPort, bytes, *session, *this, confirmed ? &reading->original : nullptr);
    if (session->http) {
        session->http->getQuic().setKeepAlive(keepAlive);
        sessions.push_back(std::move(session));
    }
}

// Clients whose addresses nobody confirmed yet take at most half of the places that the others leave, so first datagrams from false addresses never keep the players out, who then confirm their address first at the price of one round trip.
bool WebTransportListener::Connections::isCrowded() const noexcept {
    const auto unconfirmed = static_cast<std::size_t>(std::ranges::count_if(sessions, [](const std::unique_ptr<Session>& session) { return !session->http->getQuic().hasConfirmedAddress(); }));
    return 2 * unconfirmed + 1 >= maxConnections - (sessions.size() - unconfirmed);
}

void WebTransportListener::Connections::send(std::string_view to, int toPort, std::span<const std::byte> packet) {
    if (socket->getState() == UdpSocket::State::Open) {
        socket->send(to, toPort, std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
    }
}

void WebTransportListener::Connections::flush() {
    for (const std::unique_ptr<Session>& session : sessions) {
        // clang-format off
        session->http->getQuic().flush([this](std::string_view to, int toPort, std::span<const std::byte> packet) {
            send(to, toPort, packet);
        });
        // clang-format on
    }

    socket->flush();
}

// A session that ended closes already, so ending it again changes nothing.
void WebTransportListener::Connections::endLate() {
    const double now = clock();
    for (const std::unique_ptr<Session>& session : sessions) {
        if (now - session->acceptedAt > WebTransportServer::kJoinTime && !server.hasJoined(session->number)) {
            session->end("The client did not greet the server in time.", false);
        }
    }
}

void WebTransportListener::Connections::removeClosed() {
    std::erase_if(sessions, [](const std::unique_ptr<Session>& session) { return session->http->getQuic().isClosed(); });
}

WebTransportListener::Connections::Session* WebTransportListener::Connections::find(std::uint32_t number) const noexcept {
    const auto found = opened.find(number);
    return found != opened.end() ? found->second : nullptr;
}

// The session opens at the server with its streams, which a client of the game opens right after it.
void WebTransportListener::Connections::Session::sessionOpened() {}

// The clients of the game open two bidirectional streams and no other, so any other stream is given up.
void WebTransportListener::Connections::Session::streamOpened(std::int64_t stream, bool bidirectional) {
    if (!bidirectional || unorderedStream >= 0) {
        http->reset(stream, 0);
        return;
    }

    if (orderedStream < 0) {
        orderedStream = stream;
        return;
    }

    const std::int64_t first = orderedStream;
    unorderedStream = std::max(first, stream);
    orderedStream = std::min(first, stream);
    number = owner.server.open(http->getMaxDatagramSize(), http->getQuic().getRemoteHost());
    owner.opened.emplace(number, this);
    if (!early.empty()) {
        hear(first, early);
        early = {};
    }
}

void WebTransportListener::Connections::Session::streamData(std::int64_t stream, std::span<const std::byte> data) {
    if (number != 0) {
        hear(stream, data);
        return;
    }

    if (early.size() + data.size() > Http3Connection::kMaxEarlyBytes) {
        loseStream(stream);
        return;
    }

    early.insert(early.end(), data.begin(), data.end());
}

void WebTransportListener::Connections::Session::hear(std::int64_t stream, std::span<const std::byte> data) {
    owner.server.hear(number, stream == orderedStream ? Peer::Channel::ReliableOrdered : Peer::Channel::ReliableUnordered, data);
}

void WebTransportListener::Connections::Session::streamFinished(std::int64_t stream) {
    loseStream(stream);
}

void WebTransportListener::Connections::Session::streamReset(std::int64_t stream, std::uint32_t) {
    loseStream(stream);
}

void WebTransportListener::Connections::Session::streamStopped(std::int64_t stream, std::uint32_t) {
    loseStream(stream);
}

// The messages after the end of a stream can no longer arrive, so the player leaves.
void WebTransportListener::Connections::Session::loseStream(std::int64_t stream) {
    if (stream == orderedStream || stream == unorderedStream) {
        sessionClosed(0, "The client ended a stream of its session.");
    }
}

void WebTransportListener::Connections::Session::sessionDatagram(std::span<const std::byte> data) {
    if (number != 0) {
        owner.server.hearDatagram(number, data);
    }
}

// A connection that failed, such as one whose client fell silent, was lost, so its player may come back.
void WebTransportListener::Connections::Session::sessionFailed(std::string_view reason) {
    end(reason, true);
}

void WebTransportListener::Connections::Session::sessionClosed(std::uint32_t, std::string_view reason) {
    end(reason, false);
}

// A session that ends takes its connection with it, which the pump removes once its close left.
void WebTransportListener::Connections::Session::end(std::string_view reason, bool lost) {
    http->close(0, reason);
    if (number == 0) {
        return;
    }

    const std::uint32_t ending = std::exchange(number, 0);
    owner.opened.erase(ending);
    owner.server.end(ending, lost);
}

} // namespace haylen::net
