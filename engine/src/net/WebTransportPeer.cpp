#include "net/WebTransportPeer.hpp"

#include <utility>

namespace haylen::net {

WebTransportPeer::WebTransportPeer(std::shared_ptr<WebTransportSession> owner) noexcept : session(std::move(owner)) {}

std::uint32_t WebTransportPeer::getLocalPlayer() noexcept {
    return session->localPlayer;
}

PeerClient::Role WebTransportPeer::getRole() noexcept {
    return PeerClient::Role::Client;
}

std::uint64_t WebTransportPeer::getMaxMessageSize(PeerClient::Channel channel) noexcept {
    return session->getMaxMessageSize(channel);
}

void WebTransportPeer::send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) {
    session->send(player, channel, data);
}

void WebTransportPeer::receive(HaylenSink events) noexcept {
    session->receivePeer(events);
}

PeerClient::Stats WebTransportPeer::getStats(std::uint32_t player) {
    return session->getStats(player);
}

void WebTransportPeer::disconnect(std::uint32_t player) {
    session->disconnect(player);
}

// Removing the peer destroys this object, so the session stays alive in a local until the removal returns.
void WebTransportPeer::release() noexcept {
    const std::shared_ptr<WebTransportSession> held = session;
    held->remove();
}

} // namespace haylen::net
