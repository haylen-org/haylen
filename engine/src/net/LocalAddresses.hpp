#pragma once

#include <vector>

#include "net/NetworkAddress.hpp"

namespace haylen::net {

// The addresses of this machine in the networks that it is connected to, from the system of the build.
class LocalAddresses final {
  public:
    LocalAddresses() = delete;

    // Whether the system tells the addresses, which a page of a browser never learns.
    [[nodiscard]] static bool isSupported() noexcept;

    // The addresses that another machine may reach, without those of this machine alone and of a single link. A system that fails to tell them answers none.
    [[nodiscard]] static std::vector<NetworkAddress> list();
};

} // namespace haylen::net
