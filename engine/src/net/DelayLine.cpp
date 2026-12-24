#include "net/DelayLine.hpp"

#include <algorithm>
#include <utility>

namespace haylen::net {

// A lost message of an unreliable channel never arrives, and a lost message of a reliable channel arrives once a round trip later for each loss.
std::optional<double> DelayLine::schedule(const NetworkConditions& conditions, double time, Peer::Channel channel, std::size_t size, Track& track) {
    const bool reliable = channel != Peer::Channel::Unreliable;
    double sent = time;
    if (conditions.bandwidth > 0) {
        const double start = std::max(time, track.free);
        if (!reliable && start - time > kMaxQueue) {
            return std::nullopt;
        }

        sent = start + static_cast<double>(size) / static_cast<double>(conditions.bandwidth);
        track.free = sent;
    }

    double arrival = sent + conditions.latency + conditions.jitter * static_cast<double>(random.nextFloat());
    if (!reliable) {
        return random.chance(conditions.loss) ? std::nullopt : std::optional<double>(arrival);
    }

    while (random.chance(conditions.loss)) {
        arrival += 2.0 * conditions.latency;
    }

    if (channel == Peer::Channel::ReliableOrdered) {
        arrival = std::max(arrival, track.orderedArrival);
        track.orderedArrival = arrival;
    }

    return arrival;
}

void DelayLine::add(Packet packet, std::span<const std::byte> data) {
    packet.order = nextOrder;
    packet.offset = bytes.size();
    packet.size = data.size();
    ++nextOrder;
    bytes.insert(bytes.end(), data.begin(), data.end());
    packets.push_back(packet);
}

// The bytes of the packets that arrived stay in the arena that the ones on their way just left.
void DelayLine::take(double time, core::FunctionRef<void(const Packet& packet, std::span<const std::byte> data)> visitor) {
    arrived.clear();
    for (const Packet& packet : packets) {
        if (packet.arrival <= time) {
            arrived.push_back(packet);
        }
    }

    if (arrived.empty()) {
        return;
    }

    // clang-format off
    std::ranges::sort(arrived, [](const Packet& first, const Packet& second) {
        return first.arrival != second.arrival ? first.arrival < second.arrival : first.order < second.order;
    });
    // clang-format on

    keep([time](const Packet& packet) { return packet.arrival > time; });
    for (const Packet& packet : arrived) {
        visitor(packet, std::span<const std::byte>(keptBytes.data() + packet.offset, packet.size));
    }
}

void DelayLine::discardMessages(std::uint32_t player) {
    keep([player](const Packet& packet) { return packet.kind != Peer::EventKind::Received || (packet.from != player && packet.to != player); });
}

void DelayLine::clear() noexcept {
    packets.clear();
    bytes.clear();
}

template <typename Predicate> void DelayLine::keep(Predicate predicate) {
    kept.clear();
    keptBytes.clear();
    for (const Packet& packet : packets) {
        if (!predicate(packet)) {
            continue;
        }

        Packet moved = packet;
        moved.offset = keptBytes.size();
        const auto first = bytes.begin() + static_cast<std::ptrdiff_t>(packet.offset);
        keptBytes.insert(keptBytes.end(), first, first + static_cast<std::ptrdiff_t>(packet.size));
        kept.push_back(moved);
    }

    std::swap(packets, kept);
    std::swap(bytes, keptBytes);
}

} // namespace haylen::net
