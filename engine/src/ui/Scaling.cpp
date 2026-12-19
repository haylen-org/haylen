#include "haylen/ui/Scaling.hpp"

#include <algorithm>

namespace haylen::ui {

float Scaling::resolve(float pixelsPerUnit, float pixelsPerPoint, math::Vec2 visibleSize) const noexcept {
    if (mode == Mode::Design || pixelsPerUnit <= 0.0F) {
        return factor;
    }

    const float physical = pixelsPerPoint * kPointsPerUnit * factor / pixelsPerUnit;
    return std::min(physical, std::min(visibleSize.x, visibleSize.y) / kMinimumShortSide);
}

} // namespace haylen::ui
