#include "net/WebSocketListener.hpp"

#include <cmath>
#include <map>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "net/PeerBacklog.hpp"
#include "varn/http/HttpTypes.h"
#include "varn/http/drivers/reactor/ReactorHttpServer.h"

namespace haylen::net {

// The HTTP server of Varn, which answers a request that is no WebSocket with 426, and the connections of the players that joined.
struct WebSocketListener::Connections {
    std::unique_ptr<varn::http::ReactorHttpServer> http;
    std::map<std::uint32_t, std::shared_ptr<varn::http::WebSocketConnection>> open;

    // The connections of a flush, which end while it writes when they turn out to be broken, in storage that the next flush reuses.
    std::vector<std::shared_ptr<varn::http::WebSocketConnection>> flushing;
};

WebSocketListener::WebSocketListener(core::JobSystem& jobs, const WebSocketServer::Options& options, std::weak_ptr<WebSocketServer> owner) : connections(std::make_unique<Connections>()) {
    varn::http::HttpServerOptions settings;
    settings.host = options.host;
    settings.port = options.port;
    settings.tls = !options.certificateFile.empty();
    settings.certFile = options.certificateFile;
    settings.keyFile = options.keyFile;
    settings.compress = false;

    // A WebSocket starts with a request without a body, so nobody makes the server hold one.
    settings.maxRequestBodyBytes = 0;

    // clang-format off
    const varn::http::HttpHandler answerUpgrade = [](varn::http::HttpRequest, std::shared_ptr<varn::http::HttpResponse> response) {
        response->setStatus(426);
        response->setHeader("Upgrade", "websocket");
        response->end("This server takes WebSocket connections alone.");
    };
    const varn::http::WebSocketHandler acceptConnection = [owner](const varn::http::HttpRequest& request, std::shared_ptr<varn::http::WebSocketConnection> connection) {
        accept(owner, getHost(request.remoteAddress), connection);
    };
    // clang-format on

    connections->http = std::make_unique<varn::http::ReactorHttpServer>(jobs.getScheduler(), settings, answerUpgrade, acceptConnection);
    connections->http->start();
}

// The connections leave the list before they close, so their closes, which may come at once, find no player.
WebSocketListener::~WebSocketListener() {
    const std::map<std::uint32_t, std::shared_ptr<varn::http::WebSocketConnection>> ending = std::exchange(connections->open, {});
    for (const auto& [player, connection] : ending) {
        connection->close(1001, "The server closed.");
    }

    connections->http->close(false, 0, [] {});
}

int WebSocketListener::getPort() const noexcept {
    return connections->http->port();
}

// A send that finds the connection broken ends it at once, which takes it out of the list, so each send holds the connection until it returns.
void WebSocketListener::sendText(std::uint32_t player, std::string text) {
    const std::shared_ptr<varn::http::WebSocketConnection> connection = connections->open.at(player);
    connection->send(std::make_shared<const std::string>(std::move(text)), false, {});
}

void WebSocketListener::sendBinary(std::uint32_t player, std::span<const std::byte> data) {
    auto message = std::make_shared<const std::string>(reinterpret_cast<const char*>(data.data()), data.size());
    const std::shared_ptr<varn::http::WebSocketConnection> connection = connections->open.at(player);
    connection->send(std::move(message), true, {});
}

void WebSocketListener::flush() {
    for (const auto& [player, connection] : connections->open) {
        if (connection->bufferedAmount() > 0) {
            connections->flushing.push_back(connection);
        }
    }

    for (const std::shared_ptr<varn::http::WebSocketConnection>& connection : connections->flushing) {
        connection->flush();
    }

    connections->flushing.clear();
}

std::uint64_t WebSocketListener::getWaitingBytes(std::uint32_t player) const {
    return connections->open.at(player)->bufferedAmount();
}

void WebSocketListener::close(std::uint32_t player, int code, std::string_view reason) {
    const auto found = connections->open.find(player);
    if (found == connections->open.end()) {
        return;
    }

    const std::shared_ptr<varn::http::WebSocketConnection> connection = found->second;
    connections->open.erase(found);
    connection->close(code, std::string(reason));
}

WebSocketListener* WebSocketListener::findOpen(const std::weak_ptr<WebSocketServer>& owner, std::uint32_t player) {
    const std::shared_ptr<WebSocketServer> server = owner.lock();
    WebSocketListener* listener = server ? server->listener.get() : nullptr;
    return listener != nullptr && listener->connections->open.contains(player) ? listener : nullptr;
}

// A server without its peer holds no listener, so a connection that arrives once it stopped is refused, and so is one beyond the connections of the options.
void WebSocketListener::accept(const std::weak_ptr<WebSocketServer>& owner, std::string_view address, const std::shared_ptr<varn::http::WebSocketConnection>& connection) {
    const std::shared_ptr<WebSocketServer> server = owner.lock();
    WebSocketListener* listener = server ? server->listener.get() : nullptr;
    if (listener == nullptr || listener->connections->open.size() >= server->options.maxConnections) {
        connection->reject(503);
        return;
    }

    const std::uint32_t player = server->admit();
    varn::http::WebSocketOptions settings;
    settings.maxMessageBytes = static_cast<std::size_t>(server->options.maxMessageSize) + MessageFraming::kPacketHeaderSize;
    settings.pingIntervalMs = static_cast<long long>(std::ceil(static_cast<double>(server->options.keepAlive) * 1000.0));

    // The server ends a client whose backlog is full before it sends more, so the largest message always finds room.
    settings.maxQueuedBytes = static_cast<std::size_t>(PeerBacklog::kMaxBytes) + settings.maxMessageBytes;
    connection->accept(settings);
    listener->connections->open.emplace(player, connection);

    // clang-format off
    connection->onMessage([owner, player](const std::string& message, bool binary) {
        deliver(owner, player, message, binary);
    });
    connection->onClose([owner, player](int, const std::string&) {
        end(owner, player);
    });
    // clang-format on

    server->join(player, address);
}

std::string_view WebSocketListener::getHost(std::string_view address) noexcept {
    const std::string_view host = address.substr(0, address.rfind(':'));
    return host.starts_with('[') && host.ends_with(']') ? host.substr(1, host.size() - 2) : host;
}

void WebSocketListener::deliver(const std::weak_ptr<WebSocketServer>& owner, std::uint32_t player, const std::string& message, bool binary) {
    if (findOpen(owner, player) == nullptr) {
        return;
    }

    const std::span<const std::byte> bytes = std::as_bytes(std::span(message.data(), message.size()));
    owner.lock()->hear(player, bytes, binary);
}

void WebSocketListener::end(const std::weak_ptr<WebSocketServer>& owner, std::uint32_t player) {
    WebSocketListener* listener = findOpen(owner, player);
    if (listener == nullptr) {
        return;
    }

    listener->connections->open.erase(player);
    owner.lock()->leave(player);
}

} // namespace haylen::net
