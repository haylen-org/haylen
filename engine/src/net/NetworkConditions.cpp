#include "haylen/net/NetworkConditions.hpp"

#include <cmath>
#include <stdexcept>

namespace haylen::net {

NetworkConditions NetworkConditions::get(Profile profile) noexcept {
    switch (profile) {
    case Profile::Wifi:
        return {.latency = 0.01, .jitter = 0.015, .loss = 0.005F, .bandwidth = 2500000};
    case Profile::Mobile:
        return {.latency = 0.04, .jitter = 0.03, .loss = 0.01F, .bandwidth = 500000};
    case Profile::Poor:
        return {.latency = 0.12, .jitter = 0.08, .loss = 0.05F, .bandwidth = 64000};
    case Profile::None:
        break;
    }

    return {};
}

std::optional<NetworkConditions::Profile> NetworkConditions::findProfile() const noexcept {
    for (const auto& [name, profile] : core::EnumNames<Profile>::kNames) {
        if (get(profile) == *this) {
            return profile;
        }
    }

    return std::nullopt;
}

void NetworkConditions::validate() const {
    if (!std::isfinite(latency) || !std::isfinite(jitter) || latency < 0.0 || jitter < 0.0) {
        throw std::invalid_argument("The conditions of a network need a latency and a jitter of 0 seconds or more.");
    }

    if (!std::isfinite(loss) || loss < 0.0F || loss >= 1.0F) {
        throw std::invalid_argument("The conditions of a network need a loss from 0 up to below 1.");
    }
}

} // namespace haylen::net
