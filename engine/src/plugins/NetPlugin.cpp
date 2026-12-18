#include "haylen/plugins/NetPlugin.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::plugins {

void NetPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net");
    definition.setName("Network");
    definition.provide(*this);
    definition.require(platform::NetworkClient::kName, networkObject, core::PluginDefinition::Need::Optional);
    definition.hook<&NetPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&NetPlugin::beginFrame>(core::Stages::kPreUpdate);
}

void NetPlugin::start(core::Engine& engine) {
    core::TypeRegistry& types = engine.getTypes();
    types.add<WebSocketConnected>();
    types.add<WebSocketDisconnected>();
    types.add<WebSocketReconnecting>();
    events = &engine.getEvents();
    network = platform::NetworkClient(networkObject);
}

std::shared_ptr<net::WebSocket> NetPlugin::connectWebSocket(std::string url, net::WebSocket::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
        options.blockedReason = [service = network](std::intptr_t handle) { return std::string(service.explainBlockedSocket(handle)); };
    }

    auto socket = std::make_shared<net::WebSocket>(std::move(url), std::move(options));
    if (events != nullptr) {
        publishEvents(*socket);
    }

    sockets.push_back(socket);
    return socket;
}

// The socket drops these listeners when it closes, and the plugin drops them when it stops, so they never outlive the event bus.
void NetPlugin::publishEvents(net::WebSocket& socket) {
    core::EventBus* bus = events;
    const std::string url = socket.getUrl();
    socket.opened.connect([bus, url, &socket] { bus->emit(WebSocketConnected{.url = url, .protocol = socket.getProtocol()}); });
    socket.disconnected.connect([bus, url](int code, std::string_view reason) { bus->emit(WebSocketDisconnected{.url = url, .code = code, .reason = reason}); });
    socket.reconnecting.connect([bus, url](int attempt, float delay) { bus->emit(WebSocketReconnecting{.url = url, .attempt = attempt, .delay = delay}); });
}

void NetPlugin::stop(core::Engine&) {
    for (const std::shared_ptr<net::WebSocket>& socket : sockets) {
        socket->dropListeners();
        socket->close();
    }

    sockets.clear();
    events = nullptr;
}

// Listeners run during the pump, so the sockets are pumped from a copy, and sockets they open wait for the next frame. The copy keeps its memory from frame to frame.
// What a socket delivered may change what the app shows, which an app that redraws on change draws in the next frame.
void NetPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    pumping.assign(sockets.begin(), sockets.end());
    bool delivered = false;
    for (const std::shared_ptr<net::WebSocket>& socket : pumping) {
        delivered = socket->pump() || delivered;
    }

    if (delivered) {
        engine.requestRedraw();
    }

    pumping.clear();
    std::erase_if(sockets, [](const std::shared_ptr<net::WebSocket>& socket) { return socket->getState() == net::WebSocket::State::Closed; });
}

void NetPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool NetPlugin::isMoving() const {
    return std::ranges::any_of(sockets, [](const std::shared_ptr<net::WebSocket>& socket) { return socket->getBufferedAmount() > 0; });
}

} // namespace haylen::plugins
