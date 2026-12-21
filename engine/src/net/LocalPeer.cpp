#include "net/LocalPeer.hpp"

#include <utility>

namespace haylen::net {

LocalPeer::LocalPeer(std::shared_ptr<LocalNetwork> owner, std::uint32_t id) noexcept : network(std::move(owner)), player(id) {}

std::uint32_t LocalPeer::getLocalPlayer() noexcept {
    return player;
}

PeerClient::Role LocalPeer::getRole() noexcept {
    return network->getNode(player).role;
}

std::uint64_t LocalPeer::getMaxMessageSize(PeerClient::Channel channel) noexcept {
    return network->getMaxMessageSize(channel);
}

void LocalPeer::send(std::uint32_t other, PeerClient::Channel channel, std::span<const std::byte> data) {
    network->send(player, other, channel, data);
}

void LocalPeer::receive(HaylenSink events) noexcept {
    // clang-format off
    network->receive(player, [&events](const Peer::Event& event) {
        const HaylenNetPeerEvent item = PeerClient::Event::toC(event);
        events.write(events.user, &item);
    });
    // clang-format on
}

PeerClient::Stats LocalPeer::getStats(std::uint32_t other) {
    return network->getStats(player, other);
}

void LocalPeer::disconnect(std::uint32_t other) {
    network->disconnect(player, other);
}

// Removing the peer destroys this object, so the network stays alive in a local until the removal returns.
void LocalPeer::release() noexcept {
    const std::shared_ptr<LocalNetwork> held = network;
    held->remove(player);
}

} // namespace haylen::net
