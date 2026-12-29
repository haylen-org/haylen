#pragma once

#include "haylen/platform/SystemInfo.hpp"

namespace haylen::ui {

// How the lists of the system take a fling: the friction that slows the flings of `ScrollPhysics::Stretch`, and the slowest and the fastest fling in points of the screen per second, where a finger that lifts more slowly than the slowest one flings nothing. The defaults act where the system tells none.
struct FlingLimits {
    static constexpr float kFriction = 0.015F;
    static constexpr float kMinimumSpeed = 12.0F;
    static constexpr float kMaximumSpeed = 12000.0F;

    float friction = kFriction;
    float minimumSpeed = kMinimumSpeed;
    float maximumSpeed = kMaximumSpeed;

    // The limits that the system tells, with the default of each one where it tells none, as a 0 does.
    [[nodiscard]] static FlingLimits choose(const platform::SystemInfo& info) noexcept {
        return {
            .friction = info.scrollFriction > 0.0F ? info.scrollFriction : kFriction,
            .minimumSpeed = info.minimumFlingSpeed > 0.0F ? info.minimumFlingSpeed : kMinimumSpeed,
            .maximumSpeed = info.maximumFlingSpeed > 0.0F ? info.maximumFlingSpeed : kMaximumSpeed,
        };
    }
};

} // namespace haylen::ui
