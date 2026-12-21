#include "net/WebSocketServerPeer.hpp"

#include <utility>

namespace haylen::net {

WebSocketServerPeer::WebSocketServerPeer(std::shared_ptr<WebSocketServer> owner) noexcept : server(std::move(owner)) {}

std::uint32_t WebSocketServerPeer::getLocalPlayer() noexcept {
    return WebSocketServer::kServerPlayer;
}

PeerClient::Role WebSocketServerPeer::getRole() noexcept {
    return PeerClient::Role::Server;
}

std::uint64_t WebSocketServerPeer::getMaxMessageSize(PeerClient::Channel) noexcept {
    return server->options.maxMessageSize;
}

void WebSocketServerPeer::send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) {
    server->send(player, channel, data);
}

void WebSocketServerPeer::receive(HaylenSink events) noexcept {
    server->receive(events);
}

PeerClient::Stats WebSocketServerPeer::getStats(std::uint32_t player) {
    return server->getStats(player);
}

void WebSocketServerPeer::disconnect(std::uint32_t player) {
    server->disconnect(player);
}

// Removing the peer destroys this object, so the server stays alive in a local until the removal returns.
void WebSocketServerPeer::release() noexcept {
    const std::shared_ptr<WebSocketServer> held = server;
    held->remove();
}

} // namespace haylen::net
