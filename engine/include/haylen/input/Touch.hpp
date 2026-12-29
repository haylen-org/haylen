#pragma once

#include <cstdint>

#include "haylen/input/TouchPhase.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// A finger on the screen in design coordinates. The previous position is where the finger was when the frame started. The duration counts from the moment at which the system felt the finger, and a finger that lifted gives the time that the system measured, so a tap is as short and a long press comes as soon in an app of slow frames. The travel is the farthest that the finger was from where it landed, also between two frames. A finger `began` in the frame that it landed in, also when it lifted before that frame came, where its phase tells the lift alone. After the window changed, such as with a device that turns, a finger that has not moved yet is not `reported`: its position is where it would be if it had kept its place in the window, so a drag waits for the report and goes on from there.
struct Touch {
    std::uint64_t id = 0;
    math::Vec2 position{};
    math::Vec2 startPosition{};
    math::Vec2 previousPosition{};
    TouchPhase phase = TouchPhase::Began;
    float duration = 0.0F;
    float travel = 0.0F;

    // The moments at which the system took the landing and the last report of the finger, in nanoseconds of `platform::InputClock`.
    std::uint64_t startTime = 0;
    std::uint64_t time = 0;
    bool reported = true;
    bool began = true;

    [[nodiscard]] constexpr bool isActive() const noexcept {
        return phase != TouchPhase::Ended && phase != TouchPhase::Cancelled;
    }
};

} // namespace haylen::input
