#include "haylen/net/NetPlugin.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::net {

void NetPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net");
    definition.setName("Network");
    definition.provide(*this);
    definition.require(platform::NetworkClient::kName, networkObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::WebSocketsClient::kName, webSocketsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&NetPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&NetPlugin::beginFrame>(core::Stages::kPreUpdate);
}

void NetPlugin::start(core::Engine& engine) {
    core::TypeRegistry& types = engine.getTypes();
    types.add<WebSocketConnected>();
    types.add<WebSocketDisconnected>();
    types.add<WebSocketReconnecting>();
    events = &engine.getEvents();
    jobs = &engine.getJobs();
    network = platform::NetworkClient(networkObject);
    webSockets = platform::WebSocketsClient(webSocketsObject);
}

std::shared_ptr<WebSocket> NetPlugin::connectWebSocket(std::string url, WebSocket::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    options.platformWebSockets = webSockets;
    auto socket = std::make_shared<WebSocket>(*jobs, std::move(url), std::move(options));
    if (events != nullptr) {
        publishEvents(*socket);
    }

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

// The socket drops these listeners when it closes, and the plugin drops them when it stops, so they never outlive the event bus.
void NetPlugin::publishEvents(WebSocket& socket) {
    core::EventBus* bus = events;
    const std::string url = socket.getUrl();
    socket.opened.connect([bus, url, &socket] { bus->emit(WebSocketConnected{.url = url, .protocol = socket.getProtocol()}); });
    socket.disconnected.connect([bus, url](int code, std::string_view reason) { bus->emit(WebSocketDisconnected{.url = url, .code = code, .reason = reason}); });
    socket.reconnecting.connect([bus, url](int attempt, float delay) { bus->emit(WebSocketReconnecting{.url = url, .attempt = attempt, .delay = delay}); });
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

    sockets.clear();
    tcpSockets.clear();
    events = nullptr;
}

// Listeners run during the pump, so the sockets are pumped from a copy, and sockets they open wait for the next frame. The copy keeps its memory from frame to frame.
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

    if (delivered) {
        engine.requestRedraw();
    }

    pumping.clear();
    pumpingTcp.clear();
    std::erase_if(sockets, [](const std::shared_ptr<WebSocket>& socket) { return socket->getState() == WebSocket::State::Closed; });
    std::erase_if(tcpSockets, [](const std::shared_ptr<Socket>& socket) { return socket->getState() == Socket::State::Closed; });
}

void NetPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool NetPlugin::isMoving() const {
    const bool webSocketsMove = std::ranges::any_of(sockets, [](const std::shared_ptr<WebSocket>& socket) { return socket->getBufferedAmount() > 0; });
    const bool socketsMove = std::ranges::any_of(tcpSockets, [](const std::shared_ptr<Socket>& socket) { return socket->getBufferedAmount() > 0; });
    return webSocketsMove || socketsMove;
}

} // namespace haylen::net
