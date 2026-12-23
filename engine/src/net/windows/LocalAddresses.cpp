#include "net/LocalAddresses.hpp"

// The headers of Windows need this order.
// clang-format off
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
// clang-format on

#include <cstddef>
#include <cstring>

namespace haylen::net {

bool LocalAddresses::isSupported() noexcept {
    return true;
}

// The list may grow between the call that tells its size and the one that fills it, so the size starts with room and a list that outgrew it asks again.
std::vector<NetworkAddress> LocalAddresses::list() {
    static constexpr ULONG kFlags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_SKIP_FRIENDLY_NAME;
    static constexpr ULONG kFirstCount = 64;
    static constexpr int kTries = 3;

    std::vector<IP_ADAPTER_ADDRESSES> adapters(kFirstCount);
    ULONG result = ERROR_BUFFER_OVERFLOW;
    for (int count = 0; count < kTries && result == ERROR_BUFFER_OVERFLOW; ++count) {
        ULONG size = static_cast<ULONG>(adapters.size() * sizeof(IP_ADAPTER_ADDRESSES));
        result = GetAdaptersAddresses(AF_UNSPEC, kFlags, nullptr, adapters.data(), &size);
        if (result == ERROR_BUFFER_OVERFLOW) {
            adapters.resize((size / sizeof(IP_ADAPTER_ADDRESSES)) + 1);
        }
    }

    std::vector<NetworkAddress> addresses;
    if (result != ERROR_SUCCESS) {
        return addresses;
    }

    for (const IP_ADAPTER_ADDRESSES* adapter = adapters.data(); adapter != nullptr; adapter = adapter->Next) {
        if (adapter->OperStatus != IfOperStatusUp || adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK) {
            continue;
        }

        for (const IP_ADAPTER_UNICAST_ADDRESS* entry = adapter->FirstUnicastAddress; entry != nullptr; entry = entry->Next) {
            NetworkAddress address;
            if (entry->Address.lpSockaddr->sa_family == AF_INET) {
                sockaddr_in system{};
                std::memcpy(&system, entry->Address.lpSockaddr, sizeof(system));
                std::memcpy(address.bytes.data(), &system.sin_addr, sizeof(system.sin_addr));
            } else if (entry->Address.lpSockaddr->sa_family == AF_INET6) {
                sockaddr_in6 system{};
                std::memcpy(&system, entry->Address.lpSockaddr, sizeof(system));
                address.family = NetworkAddress::Family::V6;
                std::memcpy(address.bytes.data(), &system.sin6_addr, sizeof(system.sin6_addr));
            }

            if (address.isHost() && !address.isLink()) {
                addresses.push_back(address);
            }
        }
    }

    return addresses;
}

} // namespace haylen::net
