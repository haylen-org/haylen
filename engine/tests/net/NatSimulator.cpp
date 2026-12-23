#include "net/NatSimulator.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/ByteWriter.hpp"
#include "net/StunMessage.hpp"

namespace haylen::net {

NetworkAddress NatSimulator::makeOuter(Kind kind) {
    ++networks;
    if (kind == Kind::Firewall) {
        return {.family = NetworkAddress::Family::V6, .bytes = {0x20, 0x01, 0x0D, 0xB8, 0, networks, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2}};
    }

    return {.family = NetworkAddress::Family::V4, .bytes = {203, 0, 113, networks}};
}

std::size_t NatSimulator::addHost(Kind kind) {
    const NetworkAddress outer = makeOuter(kind);
    const bool routed = kind != Kind::Open && kind != Kind::Firewall;
    const NetworkAddress inner = routed ? NetworkAddress{.family = NetworkAddress::Family::V4, .bytes = {192, 168, networks, 2}} : outer;
    routers.push_back({.kind = kind, .outer = outer});
    machines.push_back({.inner = {.address = inner, .port = kPort}, .router = routers.size() - 1});
    return machines.size() - 1;
}

std::size_t NatSimulator::addNeighbor(std::size_t host) {
    Machine neighbor = machines.at(host);
    ++neighbor.inner.address.bytes[3];
    machines.push_back(neighbor);
    return machines.size() - 1;
}

const NetworkEndpoint& NatSimulator::getInner(std::size_t host) const {
    return machines.at(host).inner;
}

NetworkEndpoint NatSimulator::getServer(std::size_t host) const {
    if (getInner(host).address.family == NetworkAddress::Family::V6) {
        return {.address = {.family = NetworkAddress::Family::V6, .bytes = {0x20, 0x01, 0x0D, 0xB8, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}}, .port = kServerPort};
    }

    return {.address = {.family = NetworkAddress::Family::V4, .bytes = {198, 51, 100, 1}}, .port = kServerPort};
}

void NatSimulator::move(std::size_t host) {
    const Kind kind = routers.at(machines.at(host).router).kind;
    routers.push_back({.kind = kind, .outer = makeOuter(kind)});
    machines.at(host).router = routers.size() - 1;
    std::erase_if(mappings, [host](const Mapping& mapping) { return mapping.host == host; });
}

NatSimulator::Mapping& NatSimulator::findMapping(std::size_t host, const NetworkEndpoint& to) {
    const Machine& machine = machines.at(host);
    const Router& router = routers.at(machine.router);
    const std::optional<NetworkEndpoint> destination = router.kind == Kind::Symmetric ? std::optional(to) : std::nullopt;
    const auto found = std::ranges::find_if(mappings, [host, &destination](const Mapping& mapping) { return mapping.host == host && mapping.destination == destination; });
    if (found != mappings.end()) {
        return *found;
    }

    const bool routed = router.kind != Kind::Open && router.kind != Kind::Firewall;
    const std::uint16_t port = routed ? ++ports : machine.inner.port;
    return mappings.emplace_back(Mapping{.host = host, .destination = destination, .outer = {.address = router.outer, .port = port}, .contacted = {}});
}

bool NatSimulator::admits(const Mapping& mapping, const NetworkEndpoint& from) const {
    const Kind kind = routers.at(machines.at(mapping.host).router).kind;
    if (kind == Kind::Open || kind == Kind::FullCone) {
        return true;
    }

    // clang-format off
    return std::ranges::any_of(mapping.contacted, [kind, &from](const NetworkEndpoint& contacted) {
        return kind == Kind::AddressRestricted ? contacted.address == from.address : contacted == from;
    });
    // clang-format on
}

void NatSimulator::send(std::size_t host, const NetworkEndpoint& to, std::span<const std::byte> bytes) {
    if (to.address.isPrivate()) {
        sendInside(host, to, bytes);
        return;
    }

    if (to.address.family != getInner(host).address.family) {
        return;
    }

    Mapping& mapping = findMapping(host, to);
    mapping.contacted.push_back(to);
    if (to == getServer(host)) {
        answer(mapping, to, bytes);
        return;
    }

    const std::size_t router = machines.at(host).router;
    const NetworkEndpoint from = mapping.outer;
    for (const Mapping& other : mappings) {
        if (other.outer == to && machines.at(other.host).router != router && admits(other, from)) {
            arrivals.push_back({.host = other.host, .from = from, .bytes = {bytes.begin(), bytes.end()}});
        }
    }
}

void NatSimulator::sendInside(std::size_t host, const NetworkEndpoint& to, std::span<const std::byte> bytes) {
    const Machine& sender = machines.at(host);
    const auto found = std::ranges::find_if(machines, [&](const Machine& machine) { return machine.router == sender.router && machine.inner == to; });
    if (found == machines.end()) {
        ++strays;
        return;
    }

    arrivals.push_back({.host = static_cast<std::size_t>(found - machines.begin()), .from = sender.inner, .bytes = {bytes.begin(), bytes.end()}});
}

void NatSimulator::answer(const Mapping& mapping, const NetworkEndpoint& server, std::span<const std::byte> request) {
    const std::optional<StunMessage::Transaction> transaction = StunMessage::readRequest(request);
    if (!transaction) {
        return;
    }

    core::ByteWriter writer;
    StunMessage::writeAnswer(writer, *transaction, mapping.outer);
    const std::span<const std::byte> bytes = writer.getBytes();
    arrivals.push_back({.host = mapping.host, .from = server, .bytes = {bytes.begin(), bytes.end()}});
}

std::vector<NatSimulator::Arrival> NatSimulator::takeArrivals() {
    return std::exchange(arrivals, {});
}

} // namespace haylen::net
