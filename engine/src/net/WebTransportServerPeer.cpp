#include "net/WebTransportServerPeer.hpp"

#include <utility>

namespace haylen::net {

WebTransportServerPeer::WebTransportServerPeer(std::shared_ptr<WebTransportServer> owner) noexcept : server(std::move(owner)) {}

std::uint32_t WebTransportServerPeer::getLocalPlayer() noexcept {
    return WebTransportServer::kServerPlayer;
}

PeerClient::Role WebTransportServerPeer::getRole() noexcept {
    return PeerClient::Role::Server;
}

std::uint64_t WebTransportServerPeer::getMaxMessageSize(PeerClient::Channel channel) noexcept {
    return server->getMaxMessageSize(channel);
}

void WebTransportServerPeer::send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) {
    server->send(player, channel, data);
}

void WebTransportServerPeer::receive(HaylenSink events) noexcept {
    server->receivePeer(events);
}

PeerClient::Stats WebTransportServerPeer::getStats(std::uint32_t player) {
    return server->getStats(player);
}

void WebTransportServerPeer::disconnect(std::uint32_t player) {
    server->disconnect(player);
}

// Removing the peer destroys this object, so the server stays alive in a local until the removal returns.
void WebTransportServerPeer::release() noexcept {
    const std::shared_ptr<WebTransportServer> held = server;
    held->remove();
}

} // namespace haylen::net
