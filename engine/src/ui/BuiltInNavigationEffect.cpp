#include "ui/BuiltInNavigationEffect.hpp"

namespace haylen::ui {

Transform BuiltInNavigationEffect::pose(const Frame& frame) const {
    const Transform faded{.opacity = 1.0F - frame.distance};
    switch (kind) {
    case Kind::None:
        return {};
    case Kind::Fade:
        return faded;
    case Kind::Slide:
        return frame.reducedMotion ? faded : Transform{.offset = frame.across * frame.distance};
    case Kind::Rise:
        return frame.reducedMotion || !frame.above ? faded : Transform{.offset = {0.0F, frame.below * frame.distance}};
    }

    return {};
}

} // namespace haylen::ui
