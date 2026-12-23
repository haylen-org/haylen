#include "haylen/net/LocalNetwork.hpp"

#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/net/Failure.hpp"
#include "net/DelayLine.hpp"
#include "net/LocalPeer.hpp"
#include "net/PeerEvents.hpp"

namespace haylen::net {

// What one peer knows of another.
struct LocalNetwork::Link {
    // Whether the player sends to the other one, which it does until it hears that the other one left.
    bool reached = false;

    // Whether one of the two ended the connection, which loses every message that has not arrived.
    bool ended = false;
    DelayLine::Track track{};
    std::uint64_t sentBytes = 0;
    std::uint64_t receivedBytes = 0;
};

// One peer of the network, with the events that arrived for it.
struct LocalNetwork::Node {
    Peer::Role role = Peer::Role::Member;
    std::unique_ptr<LocalPeer> provider;
    std::vector<Link> links;
    PeerEvents inbox;
};

std::shared_ptr<LocalNetwork> LocalNetwork::create(const Options& options) {
    if (!std::isfinite(options.latency) || !std::isfinite(options.jitter) || options.latency < 0.0 || options.jitter < 0.0) {
        throw std::invalid_argument("A local network needs a latency and a jitter of 0 seconds or more.");
    }

    if (!std::isfinite(options.loss) || options.loss < 0.0F || options.loss >= 1.0F) {
        throw std::invalid_argument("A local network needs a loss from 0 up to below 1.");
    }

    if (options.maxReliableSize == 0 || options.maxUnreliableSize == 0) {
        throw std::invalid_argument("A local network needs messages of 1 byte or more on every channel.");
    }

    return std::shared_ptr<LocalNetwork>(new LocalNetwork(options));
}

LocalNetwork::LocalNetwork(const Options& value) : options(value), conditions{.latency = value.latency, .jitter = value.jitter, .loss = value.loss, .bandwidth = value.bandwidth}, line(std::make_unique<DelayLine>(value.seed)) {}

LocalNetwork::~LocalNetwork() = default;

Peer LocalNetwork::addPeer(Peer::Role role) {
    checkRole(role);

    const auto player = static_cast<std::uint32_t>(nodes.size() + 1);
    auto node = std::make_unique<Node>();
    node->role = role;
    node->provider = std::make_unique<LocalPeer>(shared_from_this(), player);
    node->links.resize(player + 1);
    for (const std::unique_ptr<Node>& other : nodes) {
        other->links.resize(player + 1);
    }

    const PeerClient client = node->provider->getClient();
    nodes.push_back(std::move(node));

    // Every peer that the new one reaches hears it join, and the new one hears each of them, one latency later.
    for (std::uint32_t other = 1; other < player; ++other) {
        Node& existing = getNode(other);
        if (!existing.provider || !reaches(role, existing.role)) {
            continue;
        }

        existing.links[player].reached = true;
        getNode(player).links[other].reached = true;
        post(player, other, Peer::EventKind::Joined);
        post(other, player, Peer::EventKind::Joined);
    }

    return Peer(client);
}

void LocalNetwork::advance(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        throw std::invalid_argument("A local network advances by a finite step of 0 seconds or more.");
    }

    time += seconds;
    line->take(time, [this](const DelayLine::Packet& packet, std::span<const std::byte> data) { deliver(packet.from, packet.to, packet.kind, packet.channel, data); });
}

bool LocalNetwork::reaches(Peer::Role from, Peer::Role to) noexcept {
    if (from == Peer::Role::Member || to == Peer::Role::Member) {
        return from == to;
    }

    return from != to;
}

LocalNetwork::Node& LocalNetwork::getNode(std::uint32_t player) {
    return *nodes.at(player - 1);
}

LocalNetwork::Link& LocalNetwork::getReachedLink(std::uint32_t player, std::uint32_t other) {
    Node& node = getNode(player);
    if (other == 0 || other >= node.links.size() || !node.links[other].reached) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", player, other));
    }

    return node.links[other];
}

Peer::Role LocalNetwork::getRole(std::uint32_t player) {
    return getNode(player).role;
}

std::uint64_t LocalNetwork::getMaxMessageSize(Peer::Channel channel) const noexcept {
    return channel == Peer::Channel::Unreliable ? options.maxUnreliableSize : options.maxReliableSize;
}

void LocalNetwork::checkRole(Peer::Role role) const {
    bool server = false;
    bool client = false;
    bool member = false;
    for (const std::unique_ptr<Node>& node : nodes) {
        if (node->provider) {
            server = server || node->role == Peer::Role::Server;
            client = client || node->role == Peer::Role::Client;
            member = member || node->role == Peer::Role::Member;
        }
    }

    const bool mixed = role == Peer::Role::Member ? server || client : member;
    if (mixed) {
        throw std::invalid_argument("A local network holds a server with its clients or members, never both.");
    }

    if (role == Peer::Role::Server && server) {
        throw std::invalid_argument("A local network holds one server at most.");
    }

    if (role == Peer::Role::Client && !server) {
        throw std::invalid_argument("A client joins a local network that holds a server, so add the server first.");
    }
}

void LocalNetwork::post(std::uint32_t from, std::uint32_t to, Peer::EventKind kind) {
    line->add({.arrival = time + options.latency, .from = from, .to = to, .kind = kind}, {});
}

void LocalNetwork::send(std::uint32_t from, std::uint32_t to, Peer::Channel channel, std::span<const std::byte> data) {
    Link& link = getReachedLink(from, to);
    const std::uint64_t largest = getMaxMessageSize(channel);
    if (data.size() > largest) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    link.sentBytes += data.size();
    if (link.ended) {
        return;
    }

    if (const std::optional<double> arrival = line->schedule(conditions, time, channel, data.size(), link.track)) {
        line->add({.arrival = *arrival, .from = from, .to = to, .kind = Peer::EventKind::Received, .channel = channel}, data);
    }
}

void LocalNetwork::receive(std::uint32_t player, HaylenSink events) {
    getNode(player).inbox.read(events);
}

Peer::Stats LocalNetwork::getStats(std::uint32_t player, std::uint32_t other) {
    const Link& link = getReachedLink(player, other);
    return Peer::Stats{.roundTrip = 2.0 * options.latency + options.jitter, .loss = options.loss, .sentBytes = link.sentBytes, .receivedBytes = link.receivedBytes};
}

void LocalNetwork::endLinks(std::uint32_t player, std::uint32_t other) {
    getNode(player).links[other].ended = true;
    getNode(other).links[player].ended = true;
}

void LocalNetwork::disconnect(std::uint32_t player, std::uint32_t other) {
    Link& link = getReachedLink(player, other);
    link.reached = false;

    // The other one left before, and the news of it is still on its way.
    if (link.ended) {
        return;
    }

    endLinks(player, other);
    post(player, other, Peer::EventKind::Left);
    post(other, player, Peer::EventKind::Left);
}

// Every peer that the leaving one reaches hears it leave, and destroying its provider ends the peer, which makes no call after that.
void LocalNetwork::remove(std::uint32_t player) {
    Node& node = getNode(player);
    for (std::uint32_t other = 1; other < node.links.size(); ++other) {
        if (!node.links[other].reached || node.links[other].ended) {
            continue;
        }

        endLinks(player, other);
        post(player, other, Peer::EventKind::Left);
    }

    node.inbox.clear();
    node.provider.reset();
}

// A message reaches its peer only while neither of the two ended the connection, and a join or a leave reaches a peer that is still in the network.
void LocalNetwork::deliver(std::uint32_t from, std::uint32_t to, Peer::EventKind kind, Peer::Channel channel, std::span<const std::byte> data) {
    Node& node = getNode(to);
    if (!node.provider) {
        return;
    }

    Link& link = node.links[from];
    if (kind == Peer::EventKind::Received) {
        if (link.ended) {
            return;
        }

        link.receivedBytes += data.size();
    }

    if (kind == Peer::EventKind::Left) {
        link.reached = false;
    }

    node.inbox.add(kind, from, channel, data);
}

} // namespace haylen::net
