#include "net/ReplayPeer.hpp"

#include <format>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/net/Failure.hpp"

namespace haylen::net {

ReplayPeer::ReplayPeer(std::shared_ptr<MatchReplay> owner) noexcept : replay(std::move(owner)) {}

std::uint32_t ReplayPeer::getLocalPlayer() noexcept {
    return replay->localPlayer;
}

PeerClient::Role ReplayPeer::getRole() noexcept {
    return replay->role;
}

std::uint64_t ReplayPeer::getMaxMessageSize(PeerClient::Channel channel) noexcept {
    return channel == PeerClient::Channel::Unreliable ? replay->maxUnreliableSize : replay->maxReliableSize;
}

void ReplayPeer::send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) {
    PeerClient::Stats& link = getLink(player);
    const std::uint64_t largest = getMaxMessageSize(channel);
    if (data.size() > largest) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    link.sentBytes += data.size();
}

void ReplayPeer::receive(HaylenSink sink) noexcept {
    events.read(sink);
}

PeerClient::Stats ReplayPeer::getStats(std::uint32_t player) {
    return getLink(player);
}

void ReplayPeer::disconnect(std::uint32_t player) {
    static_cast<void>(getLink(player));
}

// Letting go of the peer destroys this object, so the replay stays alive in a local until that returns.
void ReplayPeer::release() noexcept {
    const std::shared_ptr<MatchReplay> held = replay;
    held->peer.reset();
}

void ReplayPeer::hear(Peer::EventKind kind, std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    if (kind == Peer::EventKind::Left) {
        links.erase(player);
    } else {
        links[player].receivedBytes += data.size();
    }

    events.add(kind, player, channel, data);
}

PeerClient::Stats& ReplayPeer::getLink(std::uint32_t player) {
    const auto found = links.find(player);
    if (found == links.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", replay->localPlayer, player));
    }

    return found->second;
}

} // namespace haylen::net
