#include "net/DirectPeer.hpp"

#include <utility>

namespace haylen::net {

DirectPeer::DirectPeer(std::shared_ptr<DirectSession> owner) noexcept : session(std::move(owner)) {}

std::uint32_t DirectPeer::getLocalPlayer() noexcept {
    return session->localPlayer;
}

PeerClient::Role DirectPeer::getRole() noexcept {
    return session->role;
}

std::uint64_t DirectPeer::getMaxMessageSize(PeerClient::Channel channel) noexcept {
    return session->getMaxMessageSize(channel);
}

void DirectPeer::send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) {
    session->send(player, channel, data);
}

void DirectPeer::receive(HaylenSink events) noexcept {
    session->receivePeer(events);
}

PeerClient::Stats DirectPeer::getStats(std::uint32_t player) {
    return session->getStats(player);
}

void DirectPeer::disconnect(std::uint32_t player) {
    session->disconnect(player);
}

// Removing the peer destroys this object, so the session stays alive in a local until the removal returns.
void DirectPeer::release() noexcept {
    const std::shared_ptr<DirectSession> held = session;
    held->remove();
}

} // namespace haylen::net
