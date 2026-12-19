#include "haylen/ui/motion/Transition.hpp"

#include <algorithm>

namespace haylen::ui {

void Transition::resolveTokens(const Theme& theme) noexcept {
    if (durationToken) {
        duration = theme.getDuration(*durationToken);
    }

    if (delayToken) {
        delay = theme.getDuration(*delayToken);
    }

    if (easingToken) {
        easing = theme.getEasing(*easingToken);
    }

    if (springToken) {
        spring = theme.getSpring(*springToken);
    }
}

// A cross-fade blends linearly, since an easing that speeds up and slows down reads as movement.
Transition Transition::reduced(Property property) const noexcept {
    if (category == Category::Decorative || isGeometry(property) || isInstant()) {
        return {};
    }

    const float shortened = timing == Timing::Spring ? kReducedDuration : std::min(duration, kReducedDuration);
    Transition blend = curve(shortened, Theme::Bezier{.x1 = 0.0F, .y1 = 0.0F, .x2 = 1.0F, .y2 = 1.0F});
    blend.category = Category::Essential;
    return blend;
}

bool Transition::isGeometry(Property property) noexcept {
    switch (property) {
    case Property::Radius:
    case Property::Transform:
    case Property::Padding:
    case Property::Margin:
    case Property::Width:
    case Property::Height:
        return true;
    case Property::Background:
    case Property::Border:
    case Property::Shadows:
    case Property::Outline:
    case Property::Color:
    case Property::Opacity:
    case Property::Tint:
        break;
    }

    return false;
}

} // namespace haylen::ui
