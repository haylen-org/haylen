#pragma once

#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Transform.hpp"

namespace haylen::ui {

// How a screen of the navigation looks at a point of its transition, which `NavigationEffects` keeps by name. The navigation asks it in every frame of a transition for each screen that comes or goes, and draws the screen, with the surface of its presentation, moved by the offset of the transform it returns and scaled around its center, faded and tinted by the rest. The transform of a distance of 0 leaves the screen where it rests.
class NavigationEffect {
  public:
    // Where a screen stands in its transition: its distance from its place, 0 where it rests and 1 out of sight, the offset that takes it out of its area across the reading direction toward the side it comes from or goes to, mirrored in a right to left interface, the distance down that takes it below the screen, whether it is the screen above the other, the one that comes or the one that goes back, which a presentation always is, and whether the system asks for reduced motion.
    struct Frame {
        float distance = 0.0F;
        math::Vec2 across{};
        float below = 0.0F;
        bool above = true;
        bool reducedMotion = false;
    };

    NavigationEffect() = default;
    NavigationEffect(const NavigationEffect&) = delete;
    NavigationEffect& operator=(const NavigationEffect&) = delete;
    virtual ~NavigationEffect() = default;

    [[nodiscard]] virtual Transform pose(const Frame& frame) const = 0;
};

} // namespace haylen::ui
