#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"

namespace haylen::net {

// How well a network carries messages, which a `LocalNetwork` and a `PeerWatch` simulate, so a match runs on one machine as it does over a bad connection.
struct NetworkConditions {
    // The networks that a person tests a match on, from the one that the machine has to one that barely plays.
    enum class Profile : std::uint8_t { None, Wifi, Mobile, Poor };

    // The seconds that a message takes on top of what the real network takes.
    double latency = 0.0;

    // The most seconds that each message takes on top of the latency, drawn at random.
    double jitter = 0.0;

    // The share of the packets that the network loses, from 0 up to below 1. A lost message of an unreliable channel never arrives, and a lost message of a reliable channel arrives one round trip later for each loss.
    float loss = 0.0F;

    // The bytes of messages that the network carries in a second in each direction, or 0 for no limit. Messages wait for the ones before them, and an unreliable message that would wait too long is lost.
    std::uint64_t bandwidth = 0;

    [[nodiscard]] bool operator==(const NetworkConditions& other) const = default;

    [[nodiscard]] static NetworkConditions get(Profile profile) noexcept;

    // The profile with these conditions, or nothing for conditions of their own.
    [[nodiscard]] std::optional<Profile> findProfile() const noexcept;

    // Throws `std::invalid_argument` for values out of their ranges.
    void validate() const;

    static void describe(core::TypeBuilder<NetworkConditions>& builder) {
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        builder.name("NetworkConditions").field<&NetworkConditions::latency>("latency", {.flags = inspected, .unit = "seconds"}).field<&NetworkConditions::jitter>("jitter", {.flags = inspected, .unit = "seconds"}).field<&NetworkConditions::loss>("loss", {.flags = inspected}).field<&NetworkConditions::bandwidth>("bandwidth", {.flags = inspected, .unit = "bytes per second"}).defaults();
    }
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::NetworkConditions::Profile> : EnumTable<haylen::net::NetworkConditions::Profile> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"wifi", Value::Wifi}, {"mobile", Value::Mobile}, {"poor", Value::Poor}}};
};

} // namespace haylen::core
