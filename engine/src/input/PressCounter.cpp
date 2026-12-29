#include "haylen/input/PressCounter.hpp"

#include <algorithm>

namespace haylen::input {

int PressCounter::press(double seconds, math::Vec2 position, const PressSeries::Limits& limits) noexcept {
    const bool stayed = count > 0 && travelSquared <= limits.distance * limits.distance;
    count = stayed && limits.joins(seconds - pressed, position - start) ? count + 1 : 1;
    start = position;
    travelSquared = 0.0F;
    pressed = seconds;
    return count;
}

void PressCounter::move(math::Vec2 position) noexcept {
    travelSquared = std::max(travelSquared, (position - start).getLengthSquared());
}

} // namespace haylen::input
