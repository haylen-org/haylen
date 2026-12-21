#include "net/UdpSessionPeer.hpp"

#include <utility>

namespace haylen::net {

UdpSessionPeer::UdpSessionPeer(std::shared_ptr<UdpSession> owner) noexcept : session(std::move(owner)) {}

std::uint32_t UdpSessionPeer::getLocalPlayer() noexcept {
    return session->getLocalPlayer();
}

PeerClient::Role UdpSessionPeer::getRole() noexcept {
    return session->options.role;
}

std::uint64_t UdpSessionPeer::getMaxMessageSize(PeerClient::Channel channel) noexcept {
    return session->getMaxMessageSize(channel);
}

void UdpSessionPeer::send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) {
    session->send(player, channel, data);
}

void UdpSessionPeer::receive(HaylenSink events) noexcept {
    session->receivePeer(events);
}

PeerClient::Stats UdpSessionPeer::getStats(std::uint32_t player) {
    return session->getStats(player);
}

void UdpSessionPeer::disconnect(std::uint32_t player) {
    session->disconnect(player);
}

// Removing the peer destroys this object, so the session stays alive in a local until the removal returns.
void UdpSessionPeer::release() noexcept {
    const std::shared_ptr<UdpSession> held = session;
    held->remove();
}

} // namespace haylen::net
