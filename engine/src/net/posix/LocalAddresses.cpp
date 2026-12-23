#include "net/LocalAddresses.hpp"

#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cstring>
#include <memory>

namespace haylen::net {

bool LocalAddresses::isSupported() noexcept {
    return true;
}

std::vector<NetworkAddress> LocalAddresses::list() {
    ifaddrs* first = nullptr;
    if (getifaddrs(&first) != 0) {
        return {};
    }

    const std::unique_ptr<ifaddrs, decltype(&freeifaddrs)> interfaces(first, &freeifaddrs);
    std::vector<NetworkAddress> addresses;
    for (const ifaddrs* entry = interfaces.get(); entry != nullptr; entry = entry->ifa_next) {
        const bool running = (entry->ifa_flags & IFF_UP) != 0 && (entry->ifa_flags & IFF_LOOPBACK) == 0;
        if (!running || entry->ifa_addr == nullptr) {
            continue;
        }

        NetworkAddress address;
        if (entry->ifa_addr->sa_family == AF_INET) {
            sockaddr_in system{};
            std::memcpy(&system, entry->ifa_addr, sizeof(system));
            std::memcpy(address.bytes.data(), &system.sin_addr, sizeof(system.sin_addr));
        } else if (entry->ifa_addr->sa_family == AF_INET6) {
            sockaddr_in6 system{};
            std::memcpy(&system, entry->ifa_addr, sizeof(system));
            address.family = NetworkAddress::Family::V6;
            std::memcpy(address.bytes.data(), &system.sin6_addr, sizeof(system.sin6_addr));
        }

        if (address.isHost() && !address.isLink()) {
            addresses.push_back(address);
        }
    }

    return addresses;
}

} // namespace haylen::net
