#include "haylen/net/NetPlugin.hpp"

#include <algorithm>
#include <chrono>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypesClient.hpp"

namespace haylen::net {

void NetPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net");
    definition.setName("Network");
    definition.provide(*this);
    definition.provide(SocketsClient::kName, getObject());
    definition.require(core::TypesClient::kName, typesObject);
    definition.require(core::EventsClient::kName, eventsObject);
    definition.require(platform::NetworkClient::kName, networkObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::WebSocketsClient::kName, webSocketsObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::PeerConnectionsClient::kName, peerConnectionsObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::WebTransportsClient::kName, webTransportsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&NetPlugin::pumpPlatform>(core::Stages::kPlatform);
    definition.hook<&NetPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&NetPlugin::endFrame>(core::Stages::kEndFrame);
}

void NetPlugin::start(core::Engine& engine) {
    const core::TypesClient types(typesObject);
    connectedType = SocketsClient::WebSocketConnected::addType(types);
    disconnectedType = SocketsClient::WebSocketDisconnected::addType(types);
    reconnectingType = SocketsClient::WebSocketReconnecting::addType(types);
    events = core::EventsClient(eventsObject);
    jobs = &engine.getJobs();
    network = platform::NetworkClient(networkObject);
    webSockets = platform::WebSocketsClient(webSocketsObject);
    peerConnections = platform::PeerConnectionsClient(peerConnectionsObject);
    webTransports = platform::WebTransportsClient(webTransportsObject);
}

std::shared_ptr<WebSocket> NetPlugin::connectWebSocket(std::string url, WebSocket::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    options.platformWebSockets = webSockets;
    auto socket = std::make_shared<WebSocket>(*jobs, std::move(url), std::move(options));
    publishEvents(*socket);
    sockets.push_back(socket);
    return socket;
}

std::shared_ptr<Socket> NetPlugin::connectSocket(std::string host, int port, Socket::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    auto socket = std::make_shared<Socket>(*jobs, std::move(host), port, std::move(options));
    tcpSockets.push_back(socket);
    return socket;
}

std::shared_ptr<UdpSocket> NetPlugin::openUdpSocket(UdpSocket::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    auto socket = std::make_shared<UdpSocket>(*jobs, std::move(options));
    udpSockets.push_back(socket);
    return socket;
}

std::shared_ptr<WebRtcSession> NetPlugin::createWebRtcSession(const WebRtcSession::Options& options) {
    std::shared_ptr<WebRtcSession> session = WebRtcSession::create(peerConnections, options);
    webRtcSessions.push_back(session);
    return session;
}

std::shared_ptr<WebTransportSession> NetPlugin::createWebTransportSession(WebTransportSession::Options options) {
    std::shared_ptr<WebTransportSession> session = WebTransportSession::create(webTransports, std::move(options), [this](const std::string& url) { return connectWebSocket(url); });
    webTransportSessions.push_back(session);
    return session;
}

std::shared_ptr<WebSocketServer> NetPlugin::createWebSocketServer(const WebSocketServer::Options& options) {
    std::shared_ptr<WebSocketServer> server = WebSocketServer::create(*jobs, options);
    webSocketServers.push_back(server);
    return server;
}

std::shared_ptr<WebTransportServer> NetPlugin::createWebTransportServer(WebTransportServer::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    std::shared_ptr<WebTransportServer> server = WebTransportServer::create(*jobs, options);
    webTransportServers.push_back(server);
    return server;
}

std::shared_ptr<UdpSession> NetPlugin::createUdpSession(UdpSession::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    std::shared_ptr<UdpSession> session = UdpSession::create(*jobs, std::move(options));
    udpSessions.push_back(session);
    return session;
}

double NetPlugin::getTime() noexcept {
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now().time_since_epoch();
    return elapsed.count();
}

// The socket drops these listeners when it closes, and the plugin drops them when it stops, so they never outlive the events of the engine.
void NetPlugin::publishEvents(WebSocket& socket) {
    const std::string url = socket.getUrl();
    // clang-format off
    socket.opened.connect([this, url, &socket] {
        (void)SocketsClient::WebSocketConnected::emit(events, connectedType, {.url = url, .protocol = socket.getProtocol(), .next = nullptr}, "");
    });
    socket.disconnected.connect([this, url](int code, std::string_view reason) {
        (void)SocketsClient::WebSocketDisconnected::emit(events, disconnectedType, {.url = url, .code = code, .reason = reason, .next = nullptr}, "");
    });
    socket.reconnecting.connect([this, url](int attempt, float delay) {
        (void)SocketsClient::WebSocketReconnecting::emit(events, reconnectingType, {.url = url, .attempt = attempt, .delay = delay, .next = nullptr}, "");
    });
    // clang-format on
}

void NetPlugin::stop(core::Engine&) {
    for (const std::shared_ptr<WebSocket>& socket : sockets) {
        socket->dropListeners();
        socket->close();
        socket->detach();
    }

    for (const std::shared_ptr<Socket>& socket : tcpSockets) {
        socket->dropListeners();
        socket->detach();
    }

    for (const std::shared_ptr<UdpSocket>& socket : udpSockets) {
        socket->dropListeners();
        socket->detach();
    }

    for (const std::weak_ptr<WebSocketServer>& server : webSocketServers) {
        if (const std::shared_ptr<WebSocketServer> held = server.lock()) {
            held->detach();
        }
    }

    for (const std::weak_ptr<UdpSession>& session : udpSessions) {
        if (const std::shared_ptr<UdpSession> held = session.lock()) {
            held->detach();
        }
    }

    for (const std::weak_ptr<WebTransportServer>& server : webTransportServers) {
        if (const std::shared_ptr<WebTransportServer> held = server.lock()) {
            held->detach();
        }
    }

    sockets.clear();
    tcpSockets.clear();
    udpSockets.clear();
    webRtcSessions.clear();
    webTransportSessions.clear();
    webSocketServers.clear();
    webTransportServers.clear();
    udpSessions.clear();
}

// Listeners run during the pump, so the sockets are pumped from a copy, and sockets they open wait for the next frame. The copy keeps its memory from frame to frame. The UDP sessions run no code of the app while they update, since their events wait for the reader of their peer.
// What a socket delivered may change what the app shows, which an app that redraws on change draws in the next frame.
void NetPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    pumping.assign(sockets.begin(), sockets.end());
    bool delivered = false;
    for (const std::shared_ptr<WebSocket>& socket : pumping) {
        delivered = socket->pump() || delivered;
    }

    pumpingTcp.assign(tcpSockets.begin(), tcpSockets.end());
    for (const std::shared_ptr<Socket>& socket : pumpingTcp) {
        delivered = socket->pump() || delivered;
    }

    pumpingUdp.assign(udpSockets.begin(), udpSockets.end());
    for (const std::shared_ptr<UdpSocket>& socket : pumpingUdp) {
        delivered = socket->pump() || delivered;
    }

    const double now = getTime();
    for (const std::weak_ptr<UdpSession>& session : udpSessions) {
        if (const std::shared_ptr<UdpSession> held = session.lock()) {
            held->update(now);
        }
    }

    if (delivered || hasSessionEvents()) {
        engine.requestRedraw();
    }

    pumping.clear();
    pumpingTcp.clear();
    pumpingUdp.clear();
    std::erase_if(sockets, [](const std::shared_ptr<WebSocket>& socket) { return socket->getState() == WebSocket::State::Closed; });
    std::erase_if(tcpSockets, [](const std::shared_ptr<Socket>& socket) { return socket->getState() == Socket::State::Closed; });
    std::erase_if(udpSockets, [](const std::shared_ptr<UdpSocket>& socket) { return socket->getState() == UdpSocket::State::Closed; });
}

void NetPlugin::endFrame(core::Engine&, const core::Plugin::StageContext&) {
    const double now = getTime();
    for (const std::weak_ptr<UdpSession>& session : udpSessions) {
        if (const std::shared_ptr<UdpSession> held = session.lock()) {
            held->flush(now);
        }
    }

    for (const std::weak_ptr<WebTransportServer>& server : webTransportServers) {
        if (const std::shared_ptr<WebTransportServer> held = server.lock()) {
            held->flush();
        }
    }
}

// The servers run no code of the app while they pump, since their events wait for the reader of their peer.
void NetPlugin::pumpPlatform(core::Engine& engine, const core::Plugin::StageContext&) {
    bool heard = false;
    for (const std::weak_ptr<WebTransportServer>& server : webTransportServers) {
        if (const std::shared_ptr<WebTransportServer> held = server.lock()) {
            heard = held->pump() || heard;
        }
    }

    if (heard) {
        engine.requestRedraw();
    }

    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool NetPlugin::hasSessionEvents() {
    std::erase_if(webRtcSessions, [](const std::weak_ptr<WebRtcSession>& session) { return session.expired(); });
    std::erase_if(webTransportSessions, [](const std::weak_ptr<WebTransportSession>& session) { return session.expired(); });
    std::erase_if(webSocketServers, [](const std::weak_ptr<WebSocketServer>& server) { return server.expired(); });
    std::erase_if(webTransportServers, [](const std::weak_ptr<WebTransportServer>& server) { return server.expired(); });
    std::erase_if(udpSessions, [](const std::weak_ptr<UdpSession>& session) { return session.expired(); });
    // clang-format off
    const bool webRtc = std::ranges::any_of(webRtcSessions, [](const std::weak_ptr<WebRtcSession>& session) {
        const std::shared_ptr<WebRtcSession> held = session.lock();
        return held && held->hasEvents();
    });
    const bool webTransport = std::ranges::any_of(webTransportSessions, [](const std::weak_ptr<WebTransportSession>& session) {
        const std::shared_ptr<WebTransportSession> held = session.lock();
        return held && held->hasEvents();
    });
    const bool servers = std::ranges::any_of(webSocketServers, [](const std::weak_ptr<WebSocketServer>& server) {
        const std::shared_ptr<WebSocketServer> held = server.lock();
        return held && held->hasEvents();
    });
    const bool transportServers = std::ranges::any_of(webTransportServers, [](const std::weak_ptr<WebTransportServer>& server) {
        const std::shared_ptr<WebTransportServer> held = server.lock();
        return held && held->hasEvents();
    });
    const bool udp = std::ranges::any_of(udpSessions, [](const std::weak_ptr<UdpSession>& session) {
        const std::shared_ptr<UdpSession> held = session.lock();
        return held && held->hasEvents();
    });
    // clang-format on
    return webRtc || webTransport || servers || transportServers || udp;
}

bool NetPlugin::isMoving() const {
    const bool webSocketsMove = std::ranges::any_of(sockets, [](const std::shared_ptr<WebSocket>& socket) { return socket->getBufferedAmount() > 0; });
    const bool socketsMove = std::ranges::any_of(tcpSockets, [](const std::shared_ptr<Socket>& socket) { return socket->getBufferedAmount() > 0; });
    const bool udpSocketsMove = std::ranges::any_of(udpSockets, [](const std::shared_ptr<UdpSocket>& socket) { return socket->getBufferedAmount() > 0; });
    return webSocketsMove || socketsMove || udpSocketsMove;
}

} // namespace haylen::net
