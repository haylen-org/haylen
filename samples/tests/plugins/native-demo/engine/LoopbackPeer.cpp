#include "LoopbackPeer.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "Contract.hpp"
#include "LoopbackTransport.hpp"

namespace native_demo {

const HaylenNetPeerTable LoopbackPeer::kTable{&LoopbackPeer::getLocalPlayer, &LoopbackPeer::getPeerRole, &LoopbackPeer::getMaxMessageSize, &LoopbackPeer::send, &LoopbackPeer::receive, &LoopbackPeer::getStats, &LoopbackPeer::disconnect, &LoopbackPeer::release};

bool LoopbackPeer::reaches(std::uint32_t other) const noexcept {
    return std::ranges::find(reached, other) != reached.end();
}

void LoopbackPeer::connect(std::uint32_t other) {
    reached.push_back(other);
    arrivals.push_back({.kind = HAYLEN_NET_PEER_EVENT_KIND_JOINED, .player = other});
}

void LoopbackPeer::drop(std::uint32_t other) {
    std::erase(reached, other);
    arrivals.push_back({.kind = HAYLEN_NET_PEER_EVENT_KIND_LEFT, .player = other});
}

void LoopbackPeer::deliver(std::uint32_t from, std::uint32_t channel, HaylenBytes data) {
    const auto* bytes = static_cast<const std::byte*>(data.data);
    arrivals.push_back({.kind = HAYLEN_NET_PEER_EVENT_KIND_RECEIVED, .player = from, .channel = channel, .data = std::vector<std::byte>(bytes, bytes + data.size)});
    traffic[from].received += data.size;
}

std::uint32_t LoopbackPeer::getLocalPlayer(void* self) noexcept {
    return static_cast<const LoopbackPeer*>(self)->player;
}

std::uint32_t LoopbackPeer::getPeerRole(void* self) noexcept {
    return static_cast<const LoopbackPeer*>(self)->role;
}

std::uint64_t LoopbackPeer::getMaxMessageSize(void* self, std::uint32_t channel) noexcept {
    static_cast<void>(self);
    static_cast<void>(channel);
    return kMaxMessageSize;
}

HaylenResult LoopbackPeer::send(void* self, std::uint32_t other, std::uint32_t channel, HaylenBytes data, HaylenError* error) noexcept {
    auto* peer = static_cast<LoopbackPeer*>(self);
    return Contract::guard(error, [&] { return peer->sendTo(other, channel, data, error); });
}

// The events move to a second list before the sink sees them, so the bytes that each event borrows stay put while the sink runs.
void LoopbackPeer::receive(void* self, HaylenSink events) noexcept {
    auto* peer = static_cast<LoopbackPeer*>(self);
    peer->reading.clear();
    std::swap(peer->reading, peer->arrivals);
    for (const Arrival& arrival : peer->reading) {
        HaylenNetPeerEvent event{};
        event.header.type = HAYLEN_NET_PEER_EVENT_TYPE;
        event.kind = arrival.kind;
        event.player = arrival.player;
        event.channel = arrival.channel;
        event.data = {arrival.data.data(), arrival.data.size()};
        events.write(events.user, &event);
    }
}

HaylenResult LoopbackPeer::getStats(void* self, std::uint32_t other, HaylenNetPeerStats* result, HaylenError* error) noexcept {
    const auto* peer = static_cast<const LoopbackPeer*>(self);
    return Contract::guard(error, [&] { return peer->statsOf(other, result, error); });
}

HaylenResult LoopbackPeer::disconnect(void* self, std::uint32_t other, HaylenError* error) noexcept {
    auto* peer = static_cast<LoopbackPeer*>(self);
    return Contract::guard(error, [&] { return peer->disconnectFrom(other, error); });
}

void LoopbackPeer::release(void* self) noexcept {
    auto* peer = static_cast<LoopbackPeer*>(self);
    peer->transport.release(*peer);
}

HaylenResult LoopbackPeer::sendTo(std::uint32_t other, std::uint32_t channel, HaylenBytes data, HaylenError* error) {
    if (!reaches(other)) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, std::format("The peer does not reach the player {}.", other));
    }

    if (data.size > kMaxMessageSize) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, std::format("The message of {} bytes is larger than the {} bytes that the loopback transport carries in one send.", data.size, kMaxMessageSize));
    }

    LoopbackPeer& target = transport.getPeer(other);
    target.deliver(player, channel, data);
    traffic[other].sent += data.size;
    return HAYLEN_RESULT_OK;
}

// The loopback loses nothing and takes no time, so only the bytes that crossed tell the connection apart.
HaylenResult LoopbackPeer::statsOf(std::uint32_t other, HaylenNetPeerStats* result, HaylenError* error) const {
    if (!reaches(other)) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, std::format("The peer does not reach the player {}.", other));
    }

    const auto counted = traffic.find(other);
    const Traffic used = counted != traffic.end() ? counted->second : Traffic{};
    *result = {};
    result->header.type = HAYLEN_NET_PEER_STATS_TYPE;
    result->sentBytes = used.sent;
    result->receivedBytes = used.received;
    return HAYLEN_RESULT_OK;
}

HaylenResult LoopbackPeer::disconnectFrom(std::uint32_t other, HaylenError* error) {
    if (!reaches(other)) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, std::format("The peer does not reach the player {}.", other));
    }

    transport.disconnect(*this, other);
    return HAYLEN_RESULT_OK;
}

} // namespace native_demo
