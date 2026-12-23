#include "net/LocalAddresses.hpp"

namespace haylen::net {

bool LocalAddresses::isSupported() noexcept {
    return false;
}

std::vector<NetworkAddress> LocalAddresses::list() {
    return {};
}

} // namespace haylen::net
