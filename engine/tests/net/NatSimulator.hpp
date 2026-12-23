#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "net/NetworkEndpoint.hpp"

namespace haylen::net {

// The internet in memory, with machines behind routers of every kind and a STUN server that every machine reaches. A router gives its machines a port of its public address and lets in what its kind lets in, and it sends nothing back into its own network, as many routers of homes do not.
class NatSimulator final {
  public:
    enum class Kind : std::uint8_t {
        // A machine with a public address and no router.
        Open,
        // One public port for each socket, which anyone reaches once it opened.
        FullCone,
        // One public port, which the addresses that the socket sent to reach.
        AddressRestricted,
        // One public port, which the addresses and ports that the socket sent to reach.
        PortRestricted,
        // Another public port for each address and port that the socket sends to, which only that one reaches.
        Symmetric,
        // A machine with a public IPv6 address behind a firewall, which lets in the answers of whom the machine sent to.
        Firewall,
    };

    // A packet that reached a machine.
    struct Arrival {
        std::size_t host = 0;
        NetworkEndpoint from;
        std::vector<std::byte> bytes;
    };

    // Adds a machine behind a router of its own, or behind the router of another machine, and returns its number.
    std::size_t addHost(Kind kind);
    std::size_t addNeighbor(std::size_t host);

    // The address of the machine in its own network, and the STUN server that it reaches.
    [[nodiscard]] const NetworkEndpoint& getInner(std::size_t host) const;
    [[nodiscard]] NetworkEndpoint getServer(std::size_t host) const;

    // Moves the machine to another network, such as a phone that leaves the Wi-Fi, so its next packets come from an address that nobody knows.
    void move(std::size_t host);

    void send(std::size_t host, const NetworkEndpoint& to, std::span<const std::byte> bytes);

    // Returns what arrived since the last call.
    [[nodiscard]] std::vector<Arrival> takeArrivals();

    // The packets that went to an address of a private network where no machine has it.
    [[nodiscard]] std::size_t getStrayCount() const noexcept {
        return strays;
    }

  private:
    struct Machine {
        NetworkEndpoint inner;
        std::size_t router = 0;
    };

    struct Router {
        Kind kind = Kind::Open;
        NetworkAddress outer;
    };

    // A public port of a router, with the machine behind it, whom it stands for alone at a symmetric router, and whom the machine sent to through it.
    struct Mapping {
        std::size_t host = 0;
        std::optional<NetworkEndpoint> destination;
        NetworkEndpoint outer;
        std::vector<NetworkEndpoint> contacted;
    };

    static constexpr std::uint16_t kPort = 4000;
    static constexpr std::uint16_t kServerPort = 3478;

    [[nodiscard]] NetworkAddress makeOuter(Kind kind);
    [[nodiscard]] Mapping& findMapping(std::size_t host, const NetworkEndpoint& to);
    [[nodiscard]] bool admits(const Mapping& mapping, const NetworkEndpoint& from) const;
    void sendInside(std::size_t host, const NetworkEndpoint& to, std::span<const std::byte> bytes);
    void answer(const Mapping& mapping, const NetworkEndpoint& server, std::span<const std::byte> request);

    std::vector<Machine> machines;
    std::vector<Router> routers;
    std::vector<Mapping> mappings;
    std::vector<Arrival> arrivals;
    std::uint8_t networks = 0;
    std::uint16_t ports = 20000;
    std::size_t strays = 0;
};

} // namespace haylen::net
