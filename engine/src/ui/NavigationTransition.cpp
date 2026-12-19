#include "haylen/ui/NavigationTransition.hpp"

#include <algorithm>

namespace haylen::ui {

// Motion across the screen turns into a cross fade, which keeps the change visible without movement.
NavigationTransition NavigationTransition::reduced(bool reducedMotion) const {
    NavigationTransition result = *this;
    if (reducedMotion && (effect == Effect::Slide || effect == Effect::Rise)) {
        result.effect = Effect::Fade;
    }

    return result;
}

} // namespace haylen::ui
