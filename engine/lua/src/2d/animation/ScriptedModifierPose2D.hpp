#pragma once

#include "haylen/2d/animation/ModifierPose2D.hpp"
#include "haylen/2d/animation/SkeletonModifier2D.hpp"

namespace haylen::lua::animation2d {

// The pose that the `apply` function of a kind of skeleton modifier of a script moves, which a kind lends its function for the length of one call, with the modifier whose target the function reaches. Both are null outside the call, so a pose that a script keeps refuses every use.
struct ScriptedModifierPose2D {
    haylen::animation2d::ModifierPose2D* pose = nullptr;
    const haylen::animation2d::SkeletonModifier2D* modifier = nullptr;
};

} // namespace haylen::lua::animation2d
