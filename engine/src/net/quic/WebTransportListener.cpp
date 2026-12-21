#include "net/WebTransportListener.hpp"

#include <functional>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "net/quic/Http3Connection.hpp"
#include "net/quic/QuicAddress.hpp"
#include "net/quic/QuicConnection.hpp"
#include "net/quic/QuicTls.hpp"

namespace haylen::net {

// The connections of the server by the IDs that route their datagrams, and their sessions by their players. A session ends inside a call of QUIC, so the pump removes its connection once the connection closed.
struct WebTransportListener::Connections final : public QuicConnection::Routes {
    // One connection of a client, which tells the server about its session once it opened.
    struct Session final : public Http3Connection::Listener {
        explicit Session(Connections& value) noexcept : owner(value) {}

        void sessionOpened() override;
        void sessionData(Http3Connection::Stream stream, std::span<const std::byte> data) override;
        void sessionDatagram(std::span<const std::byte> data) override;
        void sessionClosed(std::string_view reason) override;

        Connections& owner;
        std::unique_ptr<Http3Connection> http;
        std::uint32_t player = 0;
    };

    Connections(WebTransportServer& value, std::unique_ptr<QuicTls> serverTls, std::size_t limit) noexcept : server(value), tls(std::move(serverTls)), maxConnections(limit) {}

    // The connections end before the routes that they remove.
    ~Connections() override {
        sessions.clear();
    }

    Connections(const Connections&) = delete;
    Connections& operator=(const Connections&) = delete;

    void addRoute(std::span<const std::uint8_t> id, QuicConnection& connection) override;
    void removeRoute(std::span<const std::uint8_t> id) override;

    void receive(std::span<const std::uint8_t> datagram, std::string_view host, int port);
    void send(std::string_view host, int port, std::span<const std::byte> packet);
    void flush();
    void removeClosed();
    [[nodiscard]] Session* find(std::uint32_t player) const noexcept;

    WebTransportServer& server;
    std::unique_ptr<QuicTls> tls;
    std::size_t maxConnections = 0;
    std::unique_ptr<UdpSocket> socket;
    std::map<std::string, QuicConnection*, std::less<>> routes;
    std::map<std::uint32_t, Session*> players;
    std::vector<std::unique_ptr<Session>> sessions;
};

WebTransportListener::WebTransportListener(core::JobSystem& jobs, const WebTransportServer::Options& options, WebTransportServer& owner) {
    const bool development = options.certificate == WebTransportServer::Certificate::Development;
    std::unique_ptr<QuicTls> tls = development ? QuicTls::makeDevelopmentServer() : QuicTls::makeServer(options.certificateFile, options.keyFile);
    connections = std::make_unique<Connections>(owner, std::move(tls), options.maxConnections);
    UdpSocket::Options settings;
    settings.host = options.host;
    settings.port = options.port;
    settings.failureHint = options.failureHint;
    connections->socket = std::make_unique<UdpSocket>(jobs, std::move(settings));

    Connections& held = *connections;
    // clang-format off
    std::ignore = held.socket->received.connect([&held](std::span<const std::uint8_t> datagram, std::string_view host, int port) {
        held.receive(datagram, host, port);
    });
    std::ignore = held.socket->failed.connect([&held](std::string_view text) {
        held.server.fail(text);
    });
    // clang-format on
}

// Each client hears its session close, and the socket sends the closes before it ends.
WebTransportListener::~WebTransportListener() {
    if (!connections) {
        return;
    }

    for (const std::unique_ptr<Connections::Session>& session : connections->sessions) {
        session->player = 0;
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
    connections->flush();
    connections->removeClosed();
}

void WebTransportListener::flush() {
    connections->flush();
}

void WebTransportListener::write(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    Connections::Session* session = connections->find(player);
    if (session == nullptr) {
        return;
    }

    switch (channel) {
    case Peer::Channel::ReliableOrdered:
        session->http->write(Http3Connection::Stream::Ordered, data);
        return;
    case Peer::Channel::ReliableUnordered:
        session->http->write(Http3Connection::Stream::Unordered, data);
        return;
    case Peer::Channel::Unreliable:
        session->http->writeDatagram(data);
        return;
    }
}

void WebTransportListener::close(std::uint32_t player, std::string_view reason) {
    Connections::Session* session = connections->find(player);
    if (session == nullptr) {
        return;
    }

    connections->players.erase(player);
    session->player = 0;
    session->http->close(0, reason);
}

double WebTransportListener::getRoundTrip(std::uint32_t player) const noexcept {
    const Connections::Session* session = connections->find(player);
    return session != nullptr ? session->http->getQuic().getRoundTrip() : 0.0;
}

float WebTransportListener::getLoss(std::uint32_t player) const noexcept {
    const Connections::Session* session = connections->find(player);
    return session != nullptr ? session->http->getQuic().getLoss() : 0.0F;
}

void WebTransportListener::detach() noexcept {
    connections->socket->dropListeners();
    connections->socket->detach();
    connections.reset();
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
void WebTransportListener::Connections::receive(std::span<const std::uint8_t> datagram, std::string_view host, int port) {
    const std::span<const std::byte> bytes = std::as_bytes(datagram);
    std::span<const std::uint8_t> id;
    const std::optional<QuicAddress> sender = QuicAddress::parse(host);
    if (!sender || !QuicConnection::readDestination(bytes, id)) {
        return;
    }

    if (const auto found = routes.find(std::string_view(reinterpret_cast<const char*>(id.data()), id.size())); found != routes.end()) {
        found->second->receive(*sender, port, bytes);
        return;
    }

    // Beyond the connections of the options the server lets the first datagrams of new clients go, so a flood of them takes a bounded memory.
    if (sessions.size() >= maxConnections) {
        return;
    }

    auto session = std::make_unique<Session>(*this);
    session->http = Http3Connection::accept(*tls, *sender, port, bytes, *session, *this);
    if (session->http) {
        sessions.push_back(std::move(session));
    }
}

void WebTransportListener::Connections::send(std::string_view host, int port, std::span<const std::byte> packet) {
    if (socket->getState() == UdpSocket::State::Open) {
        socket->send(host, port, std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
    }
}

void WebTransportListener::Connections::flush() {
    for (const std::unique_ptr<Session>& session : sessions) {
        // clang-format off
        session->http->getQuic().flush([this](std::string_view host, int port, std::span<const std::byte> packet) {
            send(host, port, packet);
        });
        // clang-format on
    }
}

void WebTransportListener::Connections::removeClosed() {
    std::erase_if(sessions, [](const std::unique_ptr<Session>& session) { return session->http->getQuic().isClosed(); });
}

WebTransportListener::Connections::Session* WebTransportListener::Connections::find(std::uint32_t player) const noexcept {
    const auto found = players.find(player);
    return found != players.end() ? found->second : nullptr;
}

void WebTransportListener::Connections::Session::sessionOpened() {
    player = owner.server.admit();
    owner.players.emplace(player, this);
    owner.server.join(player, http->getMaxDatagramSize());
}

void WebTransportListener::Connections::Session::sessionData(Http3Connection::Stream stream, std::span<const std::byte> data) {
    if (player != 0) {
        owner.server.hear(player, stream == Http3Connection::Stream::Ordered ? Peer::Channel::ReliableOrdered : Peer::Channel::ReliableUnordered, data);
    }
}

void WebTransportListener::Connections::Session::sessionDatagram(std::span<const std::byte> data) {
    if (player != 0) {
        owner.server.hearDatagram(player, data);
    }
}

// A session that ends takes its connection with it, which the pump removes once its close left.
void WebTransportListener::Connections::Session::sessionClosed(std::string_view reason) {
    http->close(0, reason);
    if (player == 0) {
        return;
    }

    const std::uint32_t leaving = std::exchange(player, 0);
    owner.players.erase(leaving);
    owner.server.leave(leaving);
}

} // namespace haylen::net
