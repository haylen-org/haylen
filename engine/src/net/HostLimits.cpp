#include "net/HostLimits.hpp"

#include <optional>

#include "net/NetworkAddress.hpp"

namespace haylen::net {

bool HostLimits::hasRoom(std::string_view host, double now) {
    const auto found = hosts.find(getNetwork(host));
    if (found != hosts.end()) {
        return found->second.hasRoom(now);
    }

    if (hosts.size() >= kMaxHosts) {
        std::erase_if(hosts, [now](auto& entry) { return entry.second.isFull(now); });
    }

    return hosts.size() < kMaxHosts;
}

void HostLimits::take(std::string_view host, double now) {
    hosts.try_emplace(getNetwork(host), RateLimit::withBurst(perSecond, burst, now)).first->second.take();
}

std::string HostLimits::getNetwork(std::string_view host) {
    const std::optional<NetworkAddress> address = NetworkAddress::parse(host);
    return address ? address->getNetwork().toText() : std::string(host);
}

} // namespace haylen::net
