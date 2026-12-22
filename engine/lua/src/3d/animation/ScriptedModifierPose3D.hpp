#pragma once

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"

namespace haylen::lua::animation3d {

// The pose that the `apply` function of a kind of skeleton modifier of a script moves, which a kind lends its function for the length of one call, with the modifier whose target the function reaches. Both are null outside the call, so a pose that a script keeps refuses every use.
struct ScriptedModifierPose3D {
    haylen::animation3d::ModifierPose3D* pose = nullptr;
    const haylen::animation3d::SkeletonModifier3D* modifier = nullptr;
};

} // namespace haylen::lua::animation3d
