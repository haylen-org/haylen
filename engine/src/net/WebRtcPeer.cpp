#include "net/WebRtcPeer.hpp"

#include <utility>

namespace haylen::net {

WebRtcPeer::WebRtcPeer(std::shared_ptr<WebRtcSession> owner) noexcept : session(std::move(owner)) {}

std::uint32_t WebRtcPeer::getLocalPlayer() noexcept {
    return session->localPlayer;
}

PeerClient::Role WebRtcPeer::getRole() noexcept {
    return session->role;
}

std::uint64_t WebRtcPeer::getMaxMessageSize(PeerClient::Channel channel) noexcept {
    return WebRtcSession::getMaxMessageSize(channel);
}

void WebRtcPeer::send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) {
    session->send(player, channel, data);
}

void WebRtcPeer::receive(HaylenSink events) noexcept {
    // clang-format off
    session->receivePeer([&events](const Peer::Event& event) {
        const HaylenNetPeerEvent item = PeerClient::Event::toC(event);
        events.write(events.user, &item);
    });
    // clang-format on
}

PeerClient::Stats WebRtcPeer::getStats(std::uint32_t player) {
    return session->getStats(player);
}

void WebRtcPeer::disconnect(std::uint32_t player) {
    session->disconnect(player);
}

// Removing the peer destroys this object, so the session stays alive in a local until the removal returns.
void WebRtcPeer::release() noexcept {
    const std::shared_ptr<WebRtcSession> held = session;
    held->remove();
}

} // namespace haylen::net
