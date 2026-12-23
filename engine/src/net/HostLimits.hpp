#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>

#include "net/RateLimit.hpp"

namespace haylen::net {

// The rate of the events of each address, for the work that a server does for whoever reaches it, such as a handshake or a guessed invite code. The addresses of one IPv6 network of 64 bits share their rate, since one customer holds a whole network of them, and an IPv4 address counts the same whichever way a socket writes it.
class HostLimits final {
  public:
    // The addresses that it counts at most. It then forgets the ones whose rate filled up again, and an address that it does not count finds no room while it counts as many as it may.
    static constexpr std::size_t kMaxHosts = 4096;

    HostLimits(double eventsPerSecond, double burstSize) noexcept : perSecond(eventsPerSecond), burst(burstSize) {}

    [[nodiscard]] bool hasRoom(std::string_view host, double now);

    // Counts an event of the address, which found room for it.
    void take(std::string_view host, double now);

  private:
    [[nodiscard]] static std::string getNetwork(std::string_view host);

    double perSecond;
    double burst;
    std::unordered_map<std::string, RateLimit> hosts;
};

} // namespace haylen::net
