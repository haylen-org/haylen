#include "ui/ScrollStretch.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Transform.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

double ScrollStretch::getShownOffset(const Scroller& scroller) noexcept {
    const double offset = scroller.getOffset();
    if (scroller.getPhysics() != ScrollPhysics::Stretch) {
        return offset;
    }

    return std::clamp(offset, 0.0, scroller.getMaximum());
}

// Content pulled before its start stretches away from the edge where it starts, and content pulled past its end away from the other edge.
bool ScrollStretch::begin(Context& context, const Scroller& scroller, const math::Rect2D& box, bool horizontal, bool mirrored) {
    const double overscroll = scroller.getOverscroll();
    const float view = horizontal ? box.width : box.height;
    if (scroller.getPhysics() != ScrollPhysics::Stretch || overscroll == 0.0 || view <= 0.0F) {
        return false;
    }

    const float stretch = 1.0F + static_cast<float>(std::fabs(overscroll)) / view;
    const math::Vec2 scale = horizontal ? math::Vec2{stretch, 1.0F} : math::Vec2{1.0F, stretch};
    const bool fromLeftOrTop = (overscroll < 0.0) != mirrored;
    const math::Vec2 edge = fromLeftOrTop ? box.getMin() : box.getMax();
    context.pushReshape({.scale = scale}, edge);
    return true;
}

void ScrollStretch::end(Context& context) {
    context.popReshape();
}

} // namespace haylen::ui
